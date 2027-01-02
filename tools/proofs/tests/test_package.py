# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path


class ProofPackageTest(unittest.TestCase):
    def test_import_from_outside_checkout(self):
        tools = Path(__file__).resolve().parents[1]

        with tempfile.TemporaryDirectory() as work:
            subprocess.run(
                [
                    sys.executable,
                    "-B",
                    "-c",
                    "from ccmath_proofs import compile_template; assert compile_template('@n@', 'lean').render({'n': '3'}) == '3'",
                ],
                cwd=work,
                env={**os.environ, "PYTHONPATH": str(tools)},
                check=True,
            )
