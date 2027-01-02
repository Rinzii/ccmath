import unittest
from dataclasses import replace
from unittest.mock import patch

from ccmath_packaging.generate_builds import abi_features, render_template
from ccmath_packaging.library import OPTIONS, PACKAGING


class ConfigurationTest(unittest.TestCase):
    def test_operator_keyword_tag(self):
        features = [("defined(CCM_CONFIG_EXPERIMENT)", "xor")]
        header = render_template(PACKAGING / "configuration.hpp.in", {"target_features": features}).decode()
        self.assertIn("CCM_DETAIL_TAG_XOR _xor", header)
        self.assertIn("## tag_xor ##", header)

    def test_invalid_tags(self):
        for tag in ("", "bad_tag", "Det", "det", "p53", "p113"):
            with self.subTest(tag=tag), self.assertRaisesRegex(ValueError, "ABI tag"):
                abi_features([("defined(__SSE2__)", tag)])

    def test_duplicate_definition(self):
        alias = replace(OPTIONS["deterministic"], name="other", macro="DETERMINISTIC", abi="other")

        with patch.dict(OPTIONS, other=alias), self.assertRaisesRegex(ValueError, "DETERMINISTIC"):
            abi_features([])

    def test_invalid_definition(self):
        for macro in ("3D", "NOT-VALID", "lowercase"):
            option = replace(OPTIONS["deterministic"], macro=macro)
            with patch.dict(OPTIONS, deterministic=option), self.assertRaisesRegex(ValueError, macro):
                abi_features([])

    def test_missing_condition(self):
        with self.assertRaisesRegex(ValueError, "Missing condition"):
            abi_features([("  ", "empty")])

    def test_implementation_only_option(self):
        option = replace(OPTIONS["deterministic"], name="diagnostics", abi=None)

        with patch.dict(OPTIONS, diagnostics=option):
            self.assertEqual(len(abi_features([])), len(OPTIONS) - 1)
