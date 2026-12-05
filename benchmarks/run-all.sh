#!/usr/bin/env sh
# Runs every ccm_benchmark_* executable of a CMake build directory (default: build-codspeed).
# Under CodSpeed: codspeed run -m simulation -- sh benchmarks/run-all.sh build-codspeed
set -eu

build_dir=${1:-build-codspeed}
found=0
for bench in "$build_dir"/benchmarks/ccm_benchmark_*; do
	if [ -f "$bench" ] && [ -x "$bench" ]; then
		found=1
		"$bench"
	fi
done

if [ "$found" -eq 0 ]; then
	echo "No ccm_benchmark_* executables in $build_dir/benchmarks. Build the ccm_benchmark_all target first." >&2
	exit 1
fi
