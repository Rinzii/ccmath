# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

CHECK = Path(__file__).resolve().parents[1] / "check.cmake"


@unittest.skipUnless(
    all(map(shutil.which, ("cmake", "gappa", "lean"))), "requires CMake, Gappa and Lean"
)
class ReplayTest(unittest.TestCase):
    def test_mixed_directory(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / "Identity.lean").write_text(
                "theorem identityNat (n : Nat) : n = n := rfl\n", encoding="utf-8"
            )
            nested = root / "bounds"
            nested.mkdir()
            goal = nested / "absolute.g"
            goal.write_text("{ x in [-2,2] -> |x| in [0,2] }\n", encoding="utf-8")
            cmd = ["cmake", "-P", CHECK, root]
            good = subprocess.run(cmd, capture_output=True, text=True, check=False)
            self.assertEqual(good.returncode, 0, good.stdout + good.stderr)
            self.assertIn("identityNat", good.stdout)
            self.assertIn(goal.name, good.stdout)
            goal.write_text("{ x in [-2,2] -> |x| in [0,1] }\n", encoding="utf-8")
            bad = subprocess.run(cmd, capture_output=True, text=True, check=False)
            self.assertNotEqual(bad.returncode, 0)
            self.assertIn(goal.name, bad.stdout + bad.stderr)
