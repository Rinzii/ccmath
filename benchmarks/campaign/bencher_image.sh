#!/usr/bin/env bash
set -euo pipefail
shopt -s nullglob

directory=$(realpath "$1")
layout=$2
shift 2
hardware_report=$(realpath "$(dirname "$0")/bencher_hardware.sh")
uname_binary=$(command -v uname)
binaries=("$directory"/ccm_benchmark_*)
if (( ${#binaries[@]} == 0 )); then
  echo "No benchmark executables in $directory" >&2
  exit 1
fi

libraries=("$directory"/libms/*/lib/*.so*)
notices=("$directory"/libms/*/lib/{COPYRIGHT,LICENSE,LICENSE.md,NOTICE,NOTICES})
corpora=("$directory"/*/corpus)
python_files=()
if [[ -n ${BENCHER_ACCURACY_PYTHON:-} ]]; then
  python_prefix=$("$BENCHER_ACCURACY_PYTHON" -c 'import sys; print(sys.base_prefix)')
  python_extensions=$("$BENCHER_ACCURACY_PYTHON" -c '
import report_accuracy
import sys

for module in tuple(sys.modules.values()):
    path = getattr(module, "__file__", "")
    if path and path.endswith(".so"):
        print(path)
')
  python_files=("$BENCHER_ACCURACY_PYTHON")
  while IFS= read -r extension; do
    if [[ -n $extension ]]; then
      python_files+=("$extension")
    fi
  done <<< "$python_extensions"
fi

runtime_files() {
  local intel_libdir="$directory/libms/intel_libm/lib"
  LD_LIBRARY_PATH="$intel_libdir${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
    /usr/bin/python3 /usr/bin/lddtree --list /bin/sh "$uname_binary" "${binaries[@]}" "${libraries[@]}" "${python_files[@]}" || return 1
  printf '%s\n' "$hardware_report"

  if (( ${#python_files[@]} )); then
    printf '%s\n' "$python_prefix"/lib/python*/
  fi

  for path in "${corpora[@]}" "${notices[@]}" "$@"; do
    printf '%s\n' "$path"
  done
}

umoci init --layout "$layout"
umoci new --image "$layout:benchmarks"

runtime_files "$@" | sort -u | while IFS= read -r path; do
  if [[ $path != /* || ! -e $path ]]; then
    echo "Missing benchmark runtime dependency: $path" >&2
    exit 1
  fi

  printf '%s\n' "${path#/}"
done | tar -C / --create --file=- --owner=0 --group=0 --dereference --hard-dereference --no-recursion tmp --recursion --files-from=- |
  umoci raw add-layer --image "$layout:benchmarks" /dev/stdin
