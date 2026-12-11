#!/bin/sh
set -eu

model=
vendor=
family=
model_number=
stepping=
cpu_count=0
if [ -r /proc/cpuinfo ]; then
  while IFS=: read -r name value; do
    name=${name%"${name##*[![:space:]]}"}
    value=${value#"${value%%[![:space:]]*}"}
    case "$name" in
      'model name') model=${model:-$value} ;;
      vendor_id) vendor=${vendor:-$value} ;;
      'cpu family') family=${family:-$value} ;;
      model) model_number=${model_number:-$value} ;;
      stepping) stepping=${stepping:-$value} ;;
      processor) cpu_count=$((cpu_count + 1)) ;;
    esac
  done < /proc/cpuinfo
fi

memory=
if [ -r /proc/meminfo ] && IFS=' ' read -r field amount unit < /proc/meminfo && [ "$field" = MemTotal: ]; then
  memory="$amount $unit"
fi
if [ "$cpu_count" -eq 0 ]; then
  cpu_count=unreported
fi

printf 'Benchmark guest CPU: %s (%s)\n' "${model:-unreported}" "${vendor:-unreported}"
if [ -n "$family" ] && [ -n "$model_number" ] && [ -n "$stepping" ]; then
  printf 'Benchmark guest CPU signature: family %s, model %s, stepping %s\n' "$family" "$model_number" "$stepping"
fi

printf 'Benchmark guest CPU count: %s\n' "$cpu_count"
printf 'Benchmark guest memory: %s\n' "${memory:-unreported}"
printf 'Benchmark guest kernel: %s\n' "$(uname -srm)"

if [ "${1:-}" = "--google-benchmark" ]; then
  shift
  cases=$("$1" "$2" --benchmark_list_tests=true)
  if [ -z "$cases" ]; then
    printf 'No benchmarks registered in the guest\n' >&2
    exit 1
  fi

  while IFS= read -r benchmark; do
    printf 'Benchmark guest case: %s\n' "$benchmark"
  done <<EOF
$cases
EOF
fi

exec "$@"
