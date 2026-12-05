# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Run the existing CI job's polynomial proofs, not the optional proof suite."""

import subprocess
import sys
from pathlib import Path

if __name__ == "__main__":
    if sys.argv[1:] != ["--full", "--require-tools"]:
        sys.exit("usage: proof_freshness_check.py --full --require-tools")

    runner = Path(__file__).resolve().parent / "polynomial" / "check.cmake"
    sys.exit(subprocess.call(["cmake", "-P", str(runner)]))