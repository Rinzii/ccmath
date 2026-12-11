#!/usr/bin/env bash
set -euo pipefail

campaign=benchmarks/campaign
hardware_report=$(realpath "$campaign/bencher_hardware.sh")
run_tag="$GITHUB_RUN_ID-$GITHUB_RUN_ATTEMPT-clang"

publish_image() {
  skopeo copy "oci:$1:benchmarks" "docker://registry.bencher.dev/$2"
}

capture() {
  local kind=$1 testbed=$2 adapter=$3 repetitions=$4 image=$5 output=$6
  shift 6

  local options=(--image "$image" --job-timeout 300 --entrypoint /bin/sh --file "$output")
  if [[ $kind != accuracy ]]; then
    options+=(--measure latency --threshold-measure latency --threshold-metric median --threshold-test t_test
      --threshold-max-sample-size 30 --threshold-upper-boundary 0.99)
  fi

  local log job
  log=$(mktemp "$BENCHER_EVIDENCE/batch.XXXXXXXX")
  {
    job=$(bencher run --project "$BENCHER_PROJECT" --branch "$GITHUB_REF_NAME" --hash "$GITHUB_SHA" \
      --testbed "$testbed" --spec intel-v1 --adapter "$adapter" --detach --format json --quiet \
      "${options[@]}" -- "$@" |
      jq -er '.job | strings | select(length == 36)')
    printf 'Submitted Bencher job %s\n' "$job"
    bencher run --project "$BENCHER_PROJECT" --job "$job" --job-timeout 3600 --job-poll-interval 15
  } 2>&1 | tee "$log"

  python3 "$campaign/bencher_evidence.py" "$log" "$BENCHER_EVIDENCE" \
    --project "$BENCHER_PROJECT" --branch "$GITHUB_REF_NAME" --commit "$GITHUB_SHA" \
    --kind "$kind" --testbed "$testbed" --adapter "$adapter" --repetitions "$repetitions" \
    --compiler "$BENCHER_COMPILER"
}

run_runtime() {
  local image=$1 output=/tmp/benchmark.json
  local batch binary filter scope testbed
  while IFS= read -r batch; do
    binary=$(jq -r '.binary' <<< "$batch")
    filter=$(jq -r '.filter' <<< "$batch")
    scope=$(jq -r '.scope' <<< "$batch")
    testbed=intel-v1-clang
    if [[ $scope == gcem ]]; then
      testbed+=-gcem
    fi

    capture runtime "$testbed" cpp_google 9 "$image" "$output" \
      "$hardware_report" --google-benchmark "$BUILD_DIR/benchmarks/$binary" \
      "--benchmark_filter=$filter" --benchmark_min_time=0.05s --benchmark_min_warmup_time=0.01 \
      --benchmark_repetitions=9 --benchmark_enable_random_interleaving=true \
      --benchmark_display_aggregates_only=true "--benchmark_out=$output" --benchmark_out_format=json
  done < "$RUNNER_TEMP/batches.jsonl"
}

run_accuracy() {
  local image=$1
  local binary="$BUILD_DIR/benchmarks/ccm_benchmark_standard"
  local accuracy="$BENCHER_ACCURACY_DIR"
  local profiles=() profile eligibility
  if [[ $INPUT_PROFILE != hard ]]; then
    profiles+=(ordinary)
  fi

  if [[ $INPUT_PROFILE != common ]]; then
    profiles+=(hard)
  fi

  for profile in "${profiles[@]}"; do
    eligibility=$(PYTHONPATH="$accuracy/dependencies" python "$campaign/report_accuracy.py" \
      --eligible "$BENCHER_EVIDENCE/registration.json" --profile "$profile")

    if [[ $eligibility == false ]]; then
      continue
    fi

    capture accuracy intel-v1-clang-accuracy json 1 "$image" /tmp/accuracy.json \
      "$hardware_report" /bin/sh "$accuracy/bencher_accuracy.sh" "$binary" "$BENCHER_ACCURACY_PYTHON" "$accuracy" "$profile"
  done
}

run_constant_init() {
  local catalog function
  catalog=$(python3 "$campaign/compile_bench.py" --list-functions --input-profile "$INPUT_PROFILE")
  if [[ -z $catalog ]]; then
    return 0
  fi

  if [[ -n $FUNCTION ]]; then
    if ! grep -Fx -- "$FUNCTION" <<< "$catalog" > /dev/null; then
      return 0
    fi
    catalog=$FUNCTION
  fi

  local layout="$RUNNER_TEMP/compiler-image"
  local image="$BENCHER_PROJECT:compile-$run_tag"
  bash "$campaign/bencher_compiler_image.sh" "$layout" "$RUNNER_TEMP/compiler-bundle"
  publish_image "$layout" "$image"

  local source=/opt/ccmath/benchmarks/campaign
  local results=/tmp/compile-benchmark.json
  while IFS= read -r function; do
    capture compile intel-v1-compile-clang json 7 "$image" "$results" \
      "$source/bencher_hardware.sh" /usr/bin/python3 "$source/compile_bench.py" \
      --compiler /usr/bin/clang++-18 --output "$results" --mode constant-init --repetitions 7 \
      --input-profile "$INPUT_PROFILE" --gcem-include /opt/ccmath/third-party/gcem/include \
      --direct-ccmath-paths --function "$function"
  done <<< "$catalog"
}

python3 "$campaign/bencher.py" "$BUILD_DIR/benchmarks" --suite standard \
  --input-profile "$INPUT_PROFILE" --provider-scope "$RUNTIME_PROVIDERS" |
  jq -c '.[]' > "$RUNNER_TEMP/batches.jsonl"

printf '%s' "$BENCHER_API_KEY" | skopeo login --username "$BENCHER_PROJECT" --password-stdin registry.bencher.dev
runtime_image="$BENCHER_PROJECT:run-$run_tag"
publish_image "$RUNNER_TEMP/bencher-image" "$runtime_image"

printf 'Running Clang runtime benchmarks\n'
run_runtime "$runtime_image"

printf 'Comparing results against MPFR\n'
run_accuracy "$runtime_image"

printf 'Measuring Clang constant initialization\n'
run_constant_init

printf 'Rendering benchmark PDF\n'
unset BENCHER_API_KEY
python "$campaign/report.py" --evidence "$BENCHER_EVIDENCE" --output "$RUNNER_TEMP/ccmath-benchmarks.pdf"
