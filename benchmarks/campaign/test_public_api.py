from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

from public_api import compare, coverage_report, namespace_functions, public_headers, reference_signatures, select_functions, timing_libraries


class PublicCoverage(unittest.TestCase):
    def test_inventory_uses_public_math_headers(self):
        with TemporaryDirectory() as directory:
            include = Path(directory)

            for path in ("math/power/pow.hpp", "math/power/__pow/kernel.hpp", "math/detail/helper.hpp", "ext/pow.hpp"):
                header = include / "ccmath" / path
                header.parent.mkdir(parents=True, exist_ok=True)
                header.touch()

            self.assertEqual(public_headers(include), ["ccmath/math/power/pow.hpp"])

    def test_namespace_and_deleted_overloads(self):
        function = {"kind": "FunctionDecl", "name": "fabs"}
        unsafe = {"kind": "NamespaceDecl", "name": "unsafe", "inner": [{"kind": "FunctionTemplateDecl", "name": "remap"}]}
        extension = {"kind": "NamespaceDecl", "name": "ext", "inner": [{"kind": "FunctionTemplateDecl", "name": "clamp"}, unsafe]}
        private = {"kind": "NamespaceDecl", "name": "_internal", "inner": [function]}
        deleted = {"kind": "FunctionDecl", "name": "invalid", "explicitlyDeleted": True}
        actual = list(namespace_functions({"inner": [function, extension, private, deleted]}, "ccm"))
        self.assertEqual(actual, ["ccm::fabs"])

    def test_exact_selection_keeps_aliases_distinct(self):
        headers = {name: ["sqrt.hpp"] for name in ("ccm::sqrt", "ccm::sqrtf")}

        for symbol in headers:
            with self.subTest(symbol=symbol):
                self.assertEqual(select_functions(headers, symbol), {symbol: ["sqrt.hpp"]})

        self.assertEqual(select_functions(headers, None), headers)

        for invalid in ("", "sqrt", "ccm::ext::sqrt"):
            with self.subTest(invalid=invalid), self.assertRaisesRegex(ValueError, "Unknown public CCMath function"):
                select_functions(headers, invalid)

    def test_missing_alias_and_mislabeled_entry_fail_coverage(self):
        headers = {"ccm::sqrt": ["sqrt.hpp"], "ccm::sqrtf": ["sqrt.hpp"]}
        case = {"name": "sqrt", "variant": "ccmath_public", "symbol": "ccm::sqrt"}
        other = {"name": "sqrtf", "variant": "std", "symbol": "ccm::sqrtf"}

        with self.assertRaisesRegex(ValueError, "Missing.*sqrtf"):
            compare(headers, [case, other])

        other["variant"] = "ccmath_public"
        self.assertEqual(compare(headers, [case, other])["ccm::sqrtf"]["cases"], ["sqrtf"])
        other["symbol"] = "ccm::abs"

        with self.assertRaisesRegex(ValueError, "Unexpected.*abs"):
            compare(headers, [case, other])

        with self.assertRaisesRegex(ValueError, "outside the math benchmark scope"):
            compare(headers, [case, other | {"symbol": "ccm::ext::sqrt"}])

    def test_unavailable_overloads_follow_the_same_scope(self):
        case = {"name": "sqrt", "variant": "ccmath_public", "symbol": "ccm::sqrt"}
        unavailable = {"symbol": "ccm::sqrt", "signature": "sqrt(unsigned int)", "reason": "Unavailable in this build"}
        model = {"cases": [case], "unavailable": [unavailable]}
        headers = {"ccm::sqrt": ["sqrt.hpp"]}
        self.assertEqual(coverage_report(headers, model), {"functions": compare(headers, [case]), "unavailable": [unavailable]})
        unavailable["symbol"] = "ccm::ext::sqrt"

        with self.assertRaisesRegex(ValueError, "outside the math benchmark scope"):
            coverage_report(headers, model)

    def test_timing_coverage_distinguishes_signatures_and_missing_peers(self):
        headers = {"ccm::hypot": ["hypot.hpp"]}
        libraries = ["mpfr", "amd_libm", "openlibm", "boost_math", "gcem"]
        refs = {"mpfr": {"function": "mpfr_hypot", "library": "GNU MPFR"},
                "amd_libm": {"unavailable": "AOCL-LibM is unavailable on this platform."},
                "openlibm": {"function": "hypotf", "library": "/usr/lib/libopenlibm.so"},
                "boost_math": {"function": "boost::math::hypot", "library": "Boost.Math"},
                "gcem": {"unavailable": "No matching callable is registered."}}
        pair = {"symbol": "ccm::hypot", "operation": "hypot", "precision": "f32", "workload": "hypot_ordinary",
                "references": refs, "input_types": ["f32", "f32"], "output_types": ["f32"],
                "channels": ["value"], "name": "hypot/ccmath_public", "variant": "ccmath_public"}
        peer = pair | {"name": "hypot/mpfr", "variant": "mpfr", "source_symbol": "mpfr_hypot", "source_library": "GNU MPFR"}
        openlibm = pair | {"name": "hypot/openlibm", "variant": "openlibm", "source_symbol": "hypotf", "source_library": "/usr/lib/libopenlibm.so"}
        boost = pair | {"name": "hypot/boost_math", "variant": "boost_math", "source_symbol": "boost::math::hypot", "source_library": "Boost.Math"}
        triple = pair | {"operation": "hypot3", "name": "hypot3/ccmath_public", "workload": "hypot3_ordinary",
                         "input_types": ["f32"] * 3, "references": {lib: {"unavailable": "hypot takes two arguments."} for lib in libraries}}
        report = compare(headers, [pair, peer, openlibm, boost, triple], libraries)["ccm::hypot"]
        timed = {entry["operation"]: entry for entry in report["timing_references"]}
        self.assertEqual(timed["hypot"]["references"]["mpfr"]["case"], peer["name"])
        self.assertEqual(timed["hypot"]["references"]["mpfr"]["function"], "mpfr_hypot")
        self.assertEqual(timed["hypot"]["references"]["openlibm"]["case"], openlibm["name"])
        self.assertEqual(timed["hypot"]["references"]["amd_libm"], refs["amd_libm"])
        self.assertEqual(timed["hypot3"]["input_types"], ["f32"] * 3)
        self.assertEqual(timed["hypot3"]["references"], triple["references"])
        off = timing_libraries({"timing_references": [], "comparisons_enabled": False})
        off_signature, = compare(headers, [pair | {"references": {}}], off)["ccm::hypot"]["timing_references"]
        self.assertEqual(off_signature["references"], {})

        with self.assertRaisesRegex(ValueError, "library inventory"):
            reference_signatures([pair, peer, openlibm], None)

        with self.assertRaisesRegex(ValueError, "library inventory"):
            reference_signatures([{"variant": "arm_libm"}], None)

        for invalid in ([], ["mpfr", "mpfr"], "mpfr", ["ccmath_public"]):
            with self.subTest(libraries=invalid), self.assertRaisesRegex(ValueError, "library inventory"):
                timing_libraries({"timing_references": invalid, "comparisons_enabled": True})

        missing = refs | {"mpfr": {"unavailable": ""}}

        for invalid in ([peer], [pair], [pair, peer, peer], [pair, openlibm, peer | {"output_types": ["f64"]}],
                        [pair, peer, openlibm | {"source_library": "/usr/lib/libm.so"}],
                        [pair, peer, openlibm | {"source_symbol": "hypot"}],
                        [pair, openlibm, peer | {"references": triple["references"]}], [triple | {"references": missing}],
                        [pair | {"references": {"mpfr": refs["mpfr"]}}, peer], [pair, peer | {"variant": "std"}]):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                reference_signatures(invalid, libraries)
