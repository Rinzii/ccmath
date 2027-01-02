# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import os
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

CHECK = Path(__file__).resolve().parents[1] / "check_lean.cmake"


@unittest.skipUnless(
    shutil.which("cmake") and shutil.which("lean"), "requires CMake and Lean"
)
class LeanReplayTest(unittest.TestCase):
    def test_directory_discovers_modules_and_theorems(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp) / "proof sources"
            nested = root / "Bounds"
            nested.mkdir(parents=True)
            (nested / "Limit.lean").write_text(
                "namespace Limit\n"
                "def cap (n : Nat) := min n n\n"
                "theorem self (n : Nat) : cap n = n := Nat.min_self n\n"
                "end Limit\n",
                encoding="utf-8",
            )
            other = root / "Another.lean"
            other.write_text(
                "import Bounds.Limit\n"
                "namespace Elsewhere\n"
                "theorem capped (n : Nat) : Limit.cap n = n := Limit.self n\n"
                "end Elsewhere\n",
                encoding="utf-8",
            )

            def replay():
                return subprocess.run(
                    ["cmake", "-P", CHECK, root],
                    cwd=tmp,
                    env=dict(os.environ, TMPDIR=tmp),
                    capture_output=True,
                    text=True,
                    check=False,
                )

            good = replay()
            self.assertEqual(good.returncode, 0, good.stdout + good.stderr)
            self.assertIn("Limit.self", good.stdout)
            self.assertIn("Elsewhere.capped", good.stdout)
            self.assertFalse(list(root.rglob("*.olean")))

            (root / "Third.lean").write_text(
                "axiom unproved : False\ntheorem late : False := unproved\n",
                encoding="utf-8",
            )
            bad = replay()
            self.assertNotEqual(bad.returncode, 0)
            self.assertIn("unproved", bad.stdout + bad.stderr)

    def test_named_roots(self):
        with tempfile.TemporaryDirectory() as tmp:
            work = Path(tmp)
            source = work / "Ceiling.lean"
            source.write_text(
                "namespace Ceiling\n"
                "def clamp (x limit : Nat) := min x limit\n"
                "theorem bounded (x limit : Nat) : clamp x limit ≤ limit := Nat.min_le_right ..\n"
                "axiom unchecked : False\n"
                "theorem bogus : False := unchecked\n"
                "end Ceiling\n",
                encoding="utf-8",
            )

            for roots, ok in [
                (["Ceiling.bounded"], True),
                (["Ceiling.bounded", "Ceiling.missing"], False),
                (["Nat.min_le_right"], False),
                (["Ceiling.bogus"], False),
                (["Ceiling.clamp"], False),
                ([], False),
            ]:
                with self.subTest(roots=roots):
                    result = subprocess.run(
                        ["cmake", "-P", CHECK, source, *roots],
                        cwd=work,
                        env=dict(os.environ, TMPDIR=tmp),
                        capture_output=True,
                        text=True,
                        check=False,
                    )
                    self.assertEqual(
                        result.returncode == 0, ok, result.stdout + result.stderr
                    )

                    if ok:
                        self.assertIn("Ceiling.bounded", result.stdout)
                        self.assertIn("declarations with no errors", result.stdout)


if __name__ == "__main__":
    unittest.main()
