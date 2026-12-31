# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import unittest

from ccmath_proofs import compile_template


class NativeTemplateTest(unittest.TestCase):
    def test_gappa_alias_and_trailing_comment(self):
        source = "@rnd = float<ieee_64,@mode@>; # @scale@\ny = @op@(x * @scale@);"
        template = compile_template(
            source, "gappa", choices={"mode": ("ne", "up"), "op": ("", "rnd")}
        )

        for op in ("", "rnd"):
            self.assertEqual(
                template.render({"mode": "ne", "op": op, "scale": "-3b-9"}),
                f"@rnd = float<ieee_64,ne>; # @scale@\ny = {op}(x * -3b-9);",
            )

    def test_closed_choices(self):
        source = "@rnd = float<ieee_64,@mode@>;"

        for choices in (
            {"mode": ()},
            {"mode": ("ne", "x + 1")},
            {"missing": ("ne",)},
        ):
            with self.subTest(choices=choices), self.assertRaises(ValueError):
                compile_template(source, "gappa", choices=choices)

        template = compile_template(source, "gappa", choices={"mode": ("ne", "up")})

        with self.assertRaises(TypeError):
            compile_template(source, "gappa", choices={"mode": "ne"})

        for value in ("", "dn", "0", "up>;"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                template.render({"mode": value})

    def test_unbound_and_unused(self):
        source = "{ @x@ in [@x@,@x@] } # @documentation@"
        template = compile_template(source, "gappa")

        for values in ({}, {"x": "1", "documentation": "10"}, {"x": "1 + 2"}):
            with self.subTest(values=values), self.assertRaises(ValueError):
                template.render(values)

        self.assertEqual(
            template.render({"x": "1"}), "{ 1 in [1,1] } # @documentation@"
        )

    def test_omit_only_a_call_operator(self):
        with self.assertRaises(ValueError):
            compile_template("x = @op@ + 2;", "gappa", choices={"op": ("", "rnd")})

    def test_plain_sources(self):
        with self.assertRaises(ValueError):
            compile_template("", "sollya")

        source = "@rnd = float<ieee_64,ne>;\r\n# @comment@"
        self.assertEqual(compile_template(source, "gappa").render({}), source)

    def test_dyadic_subtraction_is_not_an_exponent(self):
        source = "{ size-@n@ in [-@n@,0] }"
        self.assertEqual(
            compile_template(source, "gappa").render({"n": "3b-2"}),
            "{ size-3b-2 in [-3b-2,0] }",
        )

    def test_lean_remainder_separates_operands(self):
        source = "example : (@n@%2 : Nat) = 1 := by decide"
        self.assertEqual(
            compile_template(source, "lean").render({"n": "5"}),
            source.replace("@n@", "5"),
        )

    def test_identifier_ending_in_exponent_marker(self):
        for lang in ("gappa", "lean"):
            with self.subTest(language=lang):
                source = "size1e-@n@"
                self.assertEqual(
                    compile_template(source, lang).render({"n": "3"}), "size1e-3"
                )

                with self.assertRaisesRegex(ValueError, "whole operand"):
                    compile_template("1e-@n@", lang)


if __name__ == "__main__":
    unittest.main()
