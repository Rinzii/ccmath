#!/usr/bin/env bash
# Validate powl ld80 kernel approximations with sollya before ULP tests.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
SCRIPT="${ROOT}/tools/proofs/math/power/validate_powl_ld80_kernel.sollya"

if ! command -v sollya >/dev/null 2>&1; then
  echo "error: sollya not found on PATH" >&2
  exit 1
fi

python3 - "${ROOT}" "${SCRIPT}" <<'PY'
import sys
from pathlib import Path

root = Path(sys.argv[1])
validator = Path(sys.argv[2])
sys.path.insert(0, str(validator.parent))
from generate_powl_ld80_tables import extract_braced_array

header = root / "include/ccmath/math/power/__pow/powl_ld80_tables.hpp"
tables = header.read_text()

assignments = dict(line.rstrip(";").split(" = ", 1) for line in validator.read_text().splitlines() if " = " in line)

for table, prefix, size in (("POW_LOG2_COEFFS", "L", 8), ("POW_EXP2_COEFFS", "C", 7)):
    literals = extract_braced_array(tables, table)
    if len(literals) != size:
        sys.exit(f"{table} must contain {size} coefficients")

    for index, literal in enumerate(literals):
        name = f"{prefix}{index}"
        if assignments.get(name) != literal.removesuffix("L"):
            sys.exit(f"{validator.name}: {name} differs from {table}[{index}]")
PY

echo "Running ${SCRIPT}..."
sollya "${SCRIPT}"
