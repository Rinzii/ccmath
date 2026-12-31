# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from ccmath_proofs import gappa, generate

CHECK = Path(__file__).resolve().parents[1] / "check_gappa.py"


class GappaReplayTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)

    def replay(self, path, **options):
        return subprocess.run(
            [sys.executable, CHECK, path],
            cwd=self.root,
            capture_output=True,
            text=True,
            check=False,
            **options,
        )

    @unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
    def test_native_assertion(self):
        goal = self.root / "one.g"
        goal.write_text("{ 1 in [1,1] }", encoding="utf-8")
        result = self.replay(goal)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("one.g: PASS", result.stdout)
        self.assertEqual(list(self.root.iterdir()), [goal])

    @unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
    def test_nested_tree_discovers_goals_in_order(self):
        nested = self.root / "geometry" / "norm bounds"
        nested.mkdir(parents=True)
        last = self.root / "offset.g"
        last.write_text("{ x in [3,5] -> x-3 in [0,2] }", encoding="utf-8")
        template = nested / "template.g.in"
        template.write_text("{ 1 in [@lower@,1] }", encoding="utf-8")
        first = nested / "magnitude.g"
        first.write_text("{ x in [-2,2] -> |x| in [0,2] }", encoding="utf-8")
        before = set(self.root.rglob("*"))
        result = self.replay(self.root)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(
            result.stdout.splitlines(), [f"{goal}: PASS" for goal in [first, last]]
        )
        self.assertEqual(set(self.root.rglob("*")), before)

        bad = nested / "overclaim.g"
        bad.write_text("{ x in [0,2] -> x in [0,1] }", encoding="utf-8")
        result = self.replay(self.root)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn(str(bad), result.stderr)
        self.assertIn("BND(x)", result.stderr)

    def test_requires_native_goals(self):
        template = self.root / "template.g.in"
        template.write_text("{ 1 in [1,1] }", encoding="utf-8")

        for path in [self.root, template]:
            with self.subTest(path=path):
                result = self.replay(path)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(".g", result.stderr)
                self.assertNotIn("Traceback", result.stderr)

    def test_missing_solver(self):
        goal = self.root / "one.g"
        goal.write_text("{ 1 in [1,1] }", encoding="utf-8")
        result = self.replay(goal, env=dict(os.environ, PATH=str(self.root)))
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("gappa", result.stderr)
        self.assertNotIn("Traceback", result.stderr)

    @unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
    def test_empty_and_query_inputs(self):
        goal = self.root / "input.g"

        for source, diagnostic in [
            ("", "syntax error"),
            ("{ x in [0,2] -> x+x in ? }", "explicit bounds"),
        ]:
            with self.subTest(source=source):
                goal.write_text(source, encoding="utf-8")
                result = self.replay(goal)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(diagnostic, result.stderr)
                self.assertNotIn("PASS", result.stdout)

    def test_incomplete_certificates(self):
        section = "Require Import Gappa.Gappa_library.\nSection Generated_by_Gappa.\n"
        end = "End Generated_by_Gappa.\n"

        for fragment in [
            section + end,
            "Proof.\nQed.\n" + end,
            section + "Qed.\n" + end,
            section + "Proof.\nQed.\n",
        ]:
            with self.subTest(fragment=fragment):
                result = subprocess.CompletedProcess([], 0, fragment.encode(), b"")
                solver = patch.object(subprocess, "run", return_value=result)

                with solver, self.assertRaisesRegex(ValueError, "certificate"):
                    gappa.gappa_certificate("{ 1 in [1,1] }")

    def test_preserves_certificate_line_endings(self):
        lines = [
            "Require Import Gappa.Gappa_library.",
            "Section Generated_by_Gappa.",
            "Lemma one : True.",
            "Proof.",
            " exact I.",
            "Qed.",
            "End Generated_by_Gappa.",
            "",
        ]

        for separator in ("\n", "\r\n"):
            with self.subTest(separator=separator):
                certificate = separator.join(lines)
                proof = subprocess.CompletedProcess([], 0, certificate.encode(), b"")

                with patch.object(subprocess, "run", return_value=proof):
                    self.assertEqual(gappa.gappa_certificate("{ 1 in [1,1] }"), certificate)

    def test_solver_diagnostics_are_fatal(self):
        certificate = (
            "Require Import Gappa.Gappa_library.\nSection Generated_by_Gappa.\n"
            "Lemma one : True.\nProof.\n exact I.\nQed.\nEnd Generated_by_Gappa.\n"
        )

        for status, stdout, stderr in [
            (0, certificate, "Warning: questionable hint"),
            (0, "Error: unexpected output\n" + certificate, ""),
            (1, certificate, ""),
        ]:
            with self.subTest(status=status, stdout=stdout, stderr=stderr):
                result = subprocess.CompletedProcess(
                    [], status, stdout.encode(), stderr.encode()
                )
                solver = patch.object(subprocess, "run", return_value=result)

                with solver, self.assertRaises(ValueError):
                    gappa.gappa_certificate("{ 1 in [1,1] }")

    def test_generator_shares_certificate_validator(self):
        self.assertIs(generate.gappa_certificate, gappa.gappa_certificate)


if __name__ == "__main__":
    unittest.main()
