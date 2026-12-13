#!/bin/sh
set -eu

binary=$1
python=$2
accuracy=$3
profile=$4
shift 4

export PYTHONPATH="$accuracy/dependencies"
"$binary" --dump /tmp/values
export LD_LIBRARY_PATH="${python%/bin/*}/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$python" "$accuracy/report_accuracy.py" /tmp/values \
  --profile "$profile" --bencher-output /tmp/accuracy.json "$@"
