# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import unittest

from ccmath_proofs.lean_lex import lean_regions


class LeanLexTest(unittest.TestCase):
    def code(self, source):
        return [source[a:b] for kind, a, b in lean_regions(source) if kind == "code"]

    def test_comments(self):
        source = 'α /-! @a@ /- "-/ @b@ -/ @n@ -- /- @c@\r\n/-- @d@ -//- @e@ -/@m@-- @f@'
        self.assertEqual(self.code(source), ["α ", " @n@ ", "\n", "@m@"])

    def test_strings_and_quoted_names(self):
        source = 'def «Nat.@n@/--"» := "\\"@n@ /-\\n\n--"\n' + "#check @id @n@"
        self.assertEqual(self.code(source), ["def ", " := ", "\n#check @id @n@"])

    def test_unterminated_quotes(self):
        for source, kind in [('"@n@\\"', "string"), ("`Leaf.«@n@", "identifier")]:
            with self.subTest(source=source), self.assertRaisesRegex(ValueError, kind):
                self.code(source)

    def test_characters_and_identifier_primes(self):
        source = r"α₁' a?'' '@' '\'' '\\' '\u03bb' '«' @n@"
        self.assertEqual(self.code(source), ["α₁' a?'' ", " ", " ", " ", " ", " @n@"])
        self.assertEqual(self.code("a'\"'@s@\" @n@"), ["a'", " @n@"])

    def test_unclosed_character(self):
        with self.assertRaisesRegex(ValueError, "character"):
            self.code("#check '@n@")

    def test_raw_strings(self):
        source = r'r##"@a@ "# @b@ /-"## @n@ r"\n" @m@'
        self.assertEqual(self.code(source), [" @n@ ", " @m@"])

        for name in ["folder", "α.r", "`r", "α₁r", "«α».r"]:
            with self.subTest(name=name):
                source = name + r'"\" @text@" @n@'
                self.assertEqual(self.code(source)[-1], " @n@")

    def test_numerals_do_not_absorb_following_literals(self):
        for numeral in ["0xff", "0B10", "0o7", "2.5e3"]:
            with self.subTest(numeral=numeral):
                source = numeral + 'r##"first "@hidden@" second"## @n@'
                self.assertEqual(self.code(source), [numeral, " @n@"])
                self.assertEqual(self.code(numeral + "'\"' @n@"), [numeral, " @n@"])

    def test_projection_or_raw_prefix(self):
        for prefix in [".", "(2)."]:
            with (
                self.subTest(prefix=prefix),
                self.assertRaisesRegex(ValueError, "ambiguous"),
            ):
                self.code(prefix + r'r"\" @hidden@" @n@')

    def test_raw_or_identifier_before_a_string(self):
        with self.assertRaisesRegex(ValueError, "raw string"):
            self.code(r'probe r"\" @hidden@ --" "end"')

    def test_unclosed_raw_string(self):
        with self.assertRaisesRegex(ValueError, "raw string"):
            self.code('r###"@n@"##')

    def test_simple_interpolation_is_opaque(self):
        source = r'#eval s!"\{ @skip@ {Nat.succ n} {@x@} {xs[i]! % (n - 1)}" ++ @n@'
        self.assertEqual(self.code(source), ["#eval s!", " ++ @n@"])

    def test_ambiguous_string_boundaries(self):
        for body in ['{"@n@"}', '{1 /- } -/ ++ "@n@"}', "{'}'}", "{«}»}", "{n"]:
            for prefix in ["s!", "dbg_trace "]:
                with (
                    self.subTest(body=body, prefix=prefix),
                    self.assertRaisesRegex(ValueError, "interpolat"),
                ):
                    self.code(f'{prefix}"{body}"')

    def test_doc_opener_does_not_supply_the_closing_dash(self):
        self.assertEqual(self.code("/--/ @hidden@ -/ def n := @n@"), [" def n := @n@"])

    def test_unterminated_nested_comment(self):
        with self.assertRaisesRegex(ValueError, "unterminated.*comment"):
            self.code("/- @a@ /- @b@ -/")
