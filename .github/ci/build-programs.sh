set -euo pipefail

targets=()
if [[ $EXAMPLES == true ]]; then
  targets+=(ccmath-example-all)
fi

if [[ $BENCHMARKS == true ]]; then
  bash .github/ci/pull-benchmarks.sh src
  targets+=(ccm_benchmark_all)
fi

if [[ $SHOWCASE == true ]]; then
  targets+=(showcase/all showcase_accuracy)
fi

if (( ${#targets[@]} == 0 )); then
  echo "No program targets selected" >&2
  exit 1
fi

configure=()
if [[ $BENCHMARKS == true ]]; then
  configure+=(-DCCM_BENCH_ALL=ON -DCCM_BENCHMARK_COMPARISONS=OFF)
fi

cmake -S . -B build-programs -G Ninja -DCMAKE_BUILD_TYPE=Release "${configure[@]}" \
  -DCCMATH_BUILD_TESTS=OFF -DCCMATH_BUILD_EXAMPLES="$EXAMPLES" \
  -DCCMATH_BUILD_BENCHMARKS="$BENCHMARKS" \
  -DCCMATH_BUILD_SHOWCASE="$SHOWCASE" -DCCMATH_SHOWCASE_ENABLE_GCEM="$SHOWCASE" \
  -DCCMATH_SHOWCASE_ENABLE_MPFR="$SHOWCASE"
cmake --build build-programs --parallel 4 --target "${targets[@]}" -- -k 0
