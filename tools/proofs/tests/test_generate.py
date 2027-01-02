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

from ccmath_proofs.generate import generate

TOOL = Path(__file__).resolve().parents[1] / "generate.py"
TEMPLATES = TOOL.parent / "templates"


class GenerateTest(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.work = Path(work.name)

    def generate(self, source, output, *bindings, env=None):
        return subprocess.run(
            [sys.executable, TOOL, source, output, *bindings],
            cwd=self.work,
            env=env,
            capture_output=True,
            text=True,
            check=False,
        )

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_generic_lean_module(self):
        folder = self.work / "Nested"
        folder.mkdir()
        source = self.work / "anything.lean.in"
        source.write_text(
            "import Lean\nopen Lean Elab Command\n"
            "run_cmd do unless (← getMainModule) == `Nested.Clamp do "
            'throwError "unexpected module {← getMainModule}"\n'
            "private def cap (x : Nat) := min x x\n"
            "theorem cap_self (x : Nat) : cap x = x := Nat.min_self x\n",
            encoding="utf-8",
        )
        output = Path("Nested/Clamp.lean")
        result = self.generate(source, output)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        self.assertEqual((self.work / output).read_bytes(), source.read_bytes())
        subprocess.run(["lean", output], cwd=self.work, check=True)

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_exact_fourth_root(self):
        source = TEMPLATES / "DyadicPower.lean.in"
        output = self.work / "Root.lean"
        args = ("base=81", "numerator=3", "shift=2")
        good = self.generate(source, output, *args, "result=27")
        self.assertEqual(good.returncode, 0, good.stderr)
        proof = output.read_text(encoding="utf-8")
        self.assertIn("(27 : Nat) ^ (2 ^ 2 : Nat) = 81 ^ 3", proof)
        replay = subprocess.check_output(
            ["lean", "-DwarningAsError=true", "-DautoImplicit=false", output],
            cwd=self.work,
            text=True,
        )
        self.assertEqual(
            replay.strip(), "'DyadicPower.witness' does not depend on any axioms"
        )
        bad = self.generate(source, output, *args, "result=28")
        self.assertNotEqual(bad.returncode, 0)
        self.assertIn("error", bad.stdout + bad.stderr)
        self.assertEqual(output.read_text(encoding="utf-8"), proof)

    @unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
    def test_generic_absolute_value(self):
        source = self.work / "Abs.g.in"
        source.write_text(
            "{ x in [-3,@upper@] -> |x| in [0,@upper@] }\n", encoding="utf-8"
        )
        goal = self.work / "abs.g"
        certificate = self.work / "Abs.v"
        result = self.generate(source, goal, "upper=0x1.8p1")
        self.assertEqual(result.returncode, 0, result.stderr)

        with goal.open("a", encoding="utf-8") as native:
            native.write("# A native goal may mention @anything@ in a comment.\n")

        replay = subprocess.check_output(["gappa", "-Bcoq", goal])
        result = self.generate(goal, certificate)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(certificate.read_bytes(), replay)
        bad = self.generate(goal, certificate, "anything=1")
        self.assertNotEqual(bad.returncode, 0)
        self.assertEqual(certificate.read_bytes(), replay)

    def test_gappa_refuses_empty_section(self):
        source = self.work / "goal.g"
        source.write_text("{ 1 in [1,1] }", encoding="utf-8")
        output = self.work / "Prior.v"
        output.write_bytes(b"prior")
        empty = "Section Generated_by_Gappa.\nEnd Generated_by_Gappa.\n"
        response = subprocess.CompletedProcess([], 0, empty.encode(), b"")
        no_proof = patch.object(subprocess, "run", return_value=response)

        with no_proof, self.assertRaisesRegex(ValueError, "certificate"):
            generate(source, output, [])

        self.assertEqual(output.read_bytes(), b"prior")

    @unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
    def test_binary64_tie(self):
        source = TEMPLATES / "round_binary64.g.in"
        args = (
            "input=9007199254740993",
            "down=9007199254740992",
            "zero=9007199254740992",
            "up=9007199254740994",
        )
        goal = self.work / "tie.g"
        good = self.generate(source, goal, *args, "nearest=9007199254740992")
        self.assertEqual(good.returncode, 0, good.stderr)
        certificate = self.work / "Tie.v"
        result = self.generate(goal, certificate)
        self.assertEqual(result.returncode, 0, result.stderr)
        replay = subprocess.check_output(["gappa", "-Bcoq", goal])
        self.assertEqual(certificate.read_bytes(), replay)
        self.assertIn(b"Qed.", replay)

        for output in (goal, certificate):
            with self.subTest(output=output):
                prior = output.read_bytes()
                bad = self.generate(source, output, *args, "nearest=9007199254740994")
                self.assertNotEqual(bad.returncode, 0)
                self.assertIn("Error", bad.stderr)
                self.assertEqual(output.read_bytes(), prior)

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_sorry_does_not_replace_prior_output(self):
        source = self.work / "Any.lean.in"
        source.write_text("theorem invalid : False := by sorry\n", encoding="utf-8")
        output = self.work / "Prior.lean"
        output.write_bytes(b"prior")
        result = self.generate(source, output)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("sorry", result.stderr)
        self.assertEqual(output.read_bytes(), b"prior")

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_dyadic_witness_requires_naturals(self):
        source = TEMPLATES / "DyadicPower.lean.in"
        output = self.work / "Nat.lean"
        natural = {"base": "0x1", "numerator": "0o1", "shift": "0b0", "result": "1"}
        good = self.generate(source, output, *(f"{k}={v}" for k, v in natural.items()))
        self.assertEqual(good.returncode, 0, good.stdout + good.stderr)
        prior = output.read_bytes()

        for key, bad in (
            ("base", "-1"),
            ("result", "1.0"),
            ("shift", "-1"),
            ("numerator", "1e0"),
        ):
            with self.subTest(slot=key, value=bad):
                values = {**natural, key: bad}
                result = self.generate(
                    source, output, *(f"{k}={v}" for k, v in values.items())
                )
                self.assertNotEqual(result.returncode, 0)
                self.assertEqual(output.read_bytes(), prior)

    def test_missing_prover_preserves_prior_output(self):
        env = {**os.environ, "PATH": str(self.work)}

        for ext, suffix, tool, contents in (
            ("lean.in", "lean", "lean", "example : True := True.intro"),
            ("g.in", "v", "gappa", "{ 0 in [0,0] }"),
        ):
            with self.subTest(prover=tool):
                source = self.work / f"src.{ext}"
                source.write_text(contents, encoding="utf-8")
                output = self.work / f"Prior.{suffix}"
                output.write_bytes(b"prior")
                result = self.generate(source, output, env=env)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(tool, result.stderr)
                self.assertNotIn("Traceback", result.stderr)
                self.assertEqual(output.read_bytes(), b"prior")

    def test_launch_error_identifies_the_prover_without_an_os_filename(self):
        for ext, suffix, prover, text in (
            ("lean.in", "lean", "lean", "example : True := True.intro"),
            ("g.in", "v", "gappa", "{ 0 in [0,0] }"),
        ):
            with self.subTest(prover=prover):
                source = self.work / f"src.{ext}"
                source.write_text(text, encoding="utf-8")
                output = self.work / f"Prior.{suffix}"

                with patch.object(subprocess, "run", side_effect=FileNotFoundError()):
                    with self.assertRaisesRegex(FileNotFoundError, prover):
                        generate(source, output, [])

                self.assertFalse(output.exists())

    def test_unsupported_conversion(self):
        output = self.work / "Prior.sollya"
        output.write_bytes(b"prior")
        result = self.generate(TEMPLATES / "round_binary64.g.in", output)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("expected .lean.in", result.stderr)
        self.assertEqual(output.read_bytes(), b"prior")

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_signed_lean_operand(self):
        source = self.work / "opposite.lean.in"
        source.write_text("example : -@x@ = (1 : Int) := rfl\n", encoding="utf-8")
        output = self.work / "Opposite.lean"
        result = self.generate(source, output, "x=-1")
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        subprocess.run(["lean", output], cwd=self.work, check=True)

    @unittest.skipUnless(shutil.which("lean"), "requires Lean")
    def test_lean_binding_is_not_field_notation(self):
        source = self.work / "numeric.lean.in"
        source.write_text(
            "def Nat.dead (_ : Nat) : Nat := 777\n"
            "example : (@value@ : Nat) = 777 := rfl\n",
            encoding="utf-8",
        )
        output = self.work / "Number.lean"
        result = self.generate(source, output, "value=0x1.dead")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("literal", result.stderr)
        self.assertFalse(output.exists())

    def test_slot_must_be_a_whole_operand(self):
        for language in ("lean", "g"):
            for term in (
                "2@n@",
                "@n@3",
                "n@n@",
                "@n@.1",
                "@n@@m@",
                "1e-@n@",
                "0x1.fp+@n@",
                "α@n@",
            ):
                with self.subTest(language=language, term=term):
                    source = self.work / f"joined.{language}.in"
                    text = (
                        f"-- position\nexample : ({term} : Nat) = 23 := rfl\n"
                        if language == "lean"
                        else f"# position\n{{ {term} in [23,23] }}\n"
                    )
                    source.write_text(text, encoding="utf-8")
                    output = self.work / f"Prior.{language}"
                    output.write_bytes(b"prior")
                    result = self.generate(source, output, "n=3")
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn("whole operand", result.stderr)
                    self.assertIn("2:", result.stderr)
                    self.assertEqual(output.read_bytes(), b"prior")

    def test_slots_in_prose_are_literal(self):
        for ext, contents in (
            ("g", "# spelling: @only_here@ and @n@\n{ @n@ in [3,3] } # @tail@"),
            (
                "lean",
                '/- @only_here@ /- @nested@ -/ -/\ndef caption := "@n@"\nexample : (@n@ : Nat) = 3 := rfl -- @tail@',
            ),
        ):
            with self.subTest(ext=ext):
                if not shutil.which("gappa" if ext == "g" else "lean"):
                    self.skipTest(f"requires prover for {ext}")

                source = self.work / f"text.{ext}.in"
                source.write_text(contents, encoding="utf-8")
                output = self.work / f"Literal.{ext}"
                good = self.generate(source, output, "n=3")
                self.assertEqual(good.returncode, 0, good.stderr)
                expected = contents.replace("{ @n@", "{ 3").replace(
                    "(@n@ : Nat)", "(3 : Nat)"
                )
                self.assertEqual(output.read_text(encoding="utf-8"), expected)
                bad = self.generate(source, output, "n=3", "only_here=1")
                self.assertNotEqual(bad.returncode, 0)
                self.assertIn("unknown binding", bad.stderr)
                self.assertEqual(output.read_text(encoding="utf-8"), expected)

    def test_invalid_bindings(self):
        template = TEMPLATES / "DyadicPower.lean.in"

        for bindings, diagnostic in [
            ((), "missing bindings"),
            (("unknown=1",), "unknown binding"),
            (("base=1", "base=2"), "duplicate binding"),
            (("base",), "name=literal"),
            (("base=1\naxiom fake : False",), "invalid numeric literal"),
            (("base=１２",), "invalid numeric literal"),
        ]:
            with self.subTest(bindings=bindings):
                output = self.work / "Bad.lean"
                result = self.generate(template, output, *bindings)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(diagnostic, result.stderr)
                self.assertFalse(output.exists())


if __name__ == "__main__":
    unittest.main()
