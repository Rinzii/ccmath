set -euo pipefail

if [[ "$RUNNER_OS" == Linux ]]; then
  for policy in /sys/devices/system/cpu/cpufreq/policy*; do
    if [[ -r "$policy/scaling_available_governors" ]] && grep -qw performance "$policy/scaling_available_governors"; then
      echo performance | sudo -n tee "$policy/scaling_governor" || echo "Governor is read-only"
    fi
  done
fi

sudo -n renice -10 -p "$$" || echo "Priority unchanged"
export OMP_NUM_THREADS=1 OPENBLAS_NUM_THREADS=1 VECLIB_MAXIMUM_THREADS=1
exec "$@"
