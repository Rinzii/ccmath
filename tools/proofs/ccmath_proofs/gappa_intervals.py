# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Read exact dyadic endpoints from named Gappa interval queries."""

import re
import subprocess
from fractions import Fraction

_DYADIC = r"(-?\d+(?:b[+-]?\d+)?)"
_NOTE = r"(?: \{[^}]*\})?"
_INTERVAL = re.compile(rf"(\w+) in \[{_DYADIC}{_NOTE}, {_DYADIC}{_NOTE}\]")


def _endpoint(token):
    mantissa, _, exponent = token.partition("b")
    return int(mantissa) * Fraction(2) ** int(exponent or 0)


def query_intervals(goal, names):
    proc = subprocess.run(
        ["gappa"], input=goal, capture_output=True, text=True, check=False
    )

    if proc.returncode:
        raise ValueError(proc.stderr.strip() or f"Gappa exited with {proc.returncode}")

    expected = set(names)
    bounds = {}
    for line in (proc.stdout + "\n" + proc.stderr).splitlines():
        line = line.strip()
        if not line or line == "Results:":
            continue

        match = _INTERVAL.fullmatch(line)
        if not match or match[1] not in expected or match[1] in bounds:
            raise ValueError(f"Unexpected Gappa output: {line}")

        bounds[match[1]] = _endpoint(match[2]), _endpoint(match[3])

    if missing := expected - bounds.keys():
        raise ValueError(f"Gappa results missing: {', '.join(sorted(missing))}")

    if not bounds:
        raise ValueError("No interval results")

    return bounds
