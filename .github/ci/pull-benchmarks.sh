set -euo pipefail

git lfs install --local --skip-repo
git lfs pull --include="benchmarks/${1:?}/**"
