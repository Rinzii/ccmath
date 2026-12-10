#!/usr/bin/env bash
set -euo pipefail
shopt -s nullglob

directory=$(realpath "$1")
layout=$2
binaries=("$directory"/ccm_benchmark_*)
if (( ${#binaries[@]} == 0 )); then
  echo "No benchmark executables in $directory" >&2
  exit 1
fi

libraries=("$directory"/libms/*/lib/*.so*)
corpora=("$directory"/*/corpus)
runtime_files() {
  /usr/bin/python3 /usr/bin/lddtree --list /bin/sh "${binaries[@]}" "${libraries[@]}" || return 1

  for corpus in "${corpora[@]}"; do
    printf '%s\n' "$corpus"
  done
}

umoci init --layout "$layout"
umoci new --image "$layout:benchmarks"

runtime_files | sort -u | while IFS= read -r path; do
  if [[ $path != /* || ! -e $path ]]; then
    echo "Missing benchmark runtime dependency: $path" >&2
    exit 1
  fi

  printf '%s\n' "${path#/}"
done | tar -C / --create --file=- --owner=0 --group=0 --dereference --hard-dereference --no-recursion tmp --recursion --files-from=- |
  umoci raw add-layer --image "$layout:benchmarks" /dev/stdin
