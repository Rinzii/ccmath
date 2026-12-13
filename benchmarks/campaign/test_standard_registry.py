from pathlib import Path
import json
import math
import struct
import sys
from tempfile import TemporaryDirectory
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src" / "standard"))
from native_kernels import PROVIDERS, native_call
from prepare_corpus import prepare
from registry import CPP_TYPES, generate_kernels, load_families


class StandardRegistryTest(unittest.TestCase):
    def setUp(self):
        self.rows = {row["name"]: row for rows in load_families().values() for row in rows}

    def test_library_classifier_follows_the_openlibm_header_abi(self):
        row = self.rows["fpclassify_ld"]
        for width, symbol, parameter in [(8, "__fpclassifyd", "double"), (10, "__fpclassifyl", "long double"),
                                         (16, "__fpclassifyl", "long double")]:
            with self.subTest(width=width):
                call = native_call(row, CPP_TYPES, "openlibm", width)
                self.assertEqual((call.symbol, call.result, call.parameters), (symbol, "int", [parameter]))
        self.assertEqual(native_call(self.rows["isfinite_f32"], CPP_TYPES, "amd_libm", 8).symbol, "finitef")

    def test_runtime_comparison_symbols_match_the_native_exports(self):
        prefixes = {"amd_libm": "", "openlibm": "", "intel_libm": "", "musl": "",
                    "llvm_libc": "ccm_llvm_", "glibc_libm": "", "core_math": "cr_", "arm_libm": ""}
        self.assertEqual(tuple(prefixes), PROVIDERS)
        for provider, prefix in prefixes.items():
            for operation in ("pow", "sqrt", "sin", "cos"):
                for workload, scalar, suffix in ((operation, "double", ""), (operation + "_f32", "float", "f")):
                    with self.subTest(provider=provider, workload=workload):
                        call = native_call(self.rows[workload], CPP_TYPES, provider, 10)
                        arity = 2 if operation == "pow" else 1
                        self.assertEqual(call.symbol, prefix + operation + suffix)
                        self.assertEqual(call.result, scalar)
                        self.assertEqual(call.parameters, [scalar] * arity)

        mixed = self.rows["pow_f64_f32"]
        for provider in prefixes:
            with self.subTest(provider=provider, workload=mixed["name"]):
                self.assertIsNone(native_call(mixed, CPP_TYPES, provider, 10))

        for provider, prefix in prefixes.items():
            with self.subTest(provider=provider):
                self.assertEqual(native_call(self.rows["log1p"], CPP_TYPES, provider, 10).symbol, prefix + "log1p")

    def test_exact_symbol_keeps_all_matching_overloads_and_peers(self):
        for symbol in ("ccm::sin", "ccm::sinf", "ccm::remquo"):
            with self.subTest(symbol=symbol):
                rows = [row for family in load_families(function=symbol).values() for row in family]
                self.assertTrue(rows)
                self.assertEqual(rows, [row for row in self.rows.values() if row["symbol"] == symbol])
        for symbol in ("sin", "ccm::si", "ccm::sin*", "ccm::missing", "ccm::ext::clamp"):
            with self.subTest(symbol=symbol), self.assertRaisesRegex(ValueError, "fully qualified"):
                load_families(function=symbol)

    def test_cached_function_change_replaces_corpus_and_generated_sources(self):
        platform = {"ld_digits": 53, "ld_width": 8, "long_width": 8, "fp_constants": {}}
        with TemporaryDirectory() as directory:
            corpus = Path(directory) / "corpus"
            generated = Path(directory) / "generated"
            corpus.mkdir()
            unrelated = corpus / "other_ordinary.bin"
            unrelated.write_bytes(b"retained")

            def generate(symbol):
                prepare(corpus, generated, platform, function=symbol)
                datasets = json.loads((corpus / "corpus.json").read_text())["datasets"]
                self.assertEqual({row["symbol"] for row in datasets}, {symbol})
                self.assertEqual({row["binary_file"] for row in datasets} | {unrelated.name},
                                 {p.name for p in corpus.glob("*.bin")})
                self.assertEqual(unrelated.read_bytes(), b"retained")
                self.assertEqual({row["family"] for row in datasets}, {p.stem for p in generated.glob("*.cpp")})
                return datasets

            first = generate("ccm::sin")
            generate("ccm::trunc")
            self.assertEqual(generate("ccm::sin"), first)

    def test_deterministic_hard_profiles_have_distinct_in_domain_batches(self):
        platform = {"ld_digits": 53, "ld_width": 8, "long_width": 8, "fp_constants": {}}
        with TemporaryDirectory() as directory:
            root = Path(directory)
            cases = ["sin", "sqrt_f32", "log", "exp", "pow", "fma", "hypot", "abs"]

            def build(name):
                corpus = root / name
                prepare(corpus, root / "generated", platform, False, cases=cases)
                manifest = json.loads((corpus / "corpus.json").read_text())
                return {row["profile"]: (row, (corpus / row["binary_file"]).read_bytes())
                        for row in manifest["datasets"]}

            profiles = build("first")
            self.assertEqual(profiles, build("second"))
            self.assertNotIn("abs_hard", profiles)
            for case in cases[:-1]:
                ordinary, hard = (profiles[case + suffix] for suffix in ("_ordinary", "_hard"))
                self.assertEqual(hard[0]["n"], 4096)
                self.assertNotEqual(ordinary[0]["binary_sha256"], hard[0]["binary_sha256"])
                self.assertNotEqual(ordinary[0]["seed"], hard[0]["seed"])
                scalar = "f" if case == "sqrt_f32" else "d"
                axes = struct.unpack("<" + scalar * (hard[0]["n"] * hard[0]["arity"]), hard[1])
                self.assertTrue(all(map(math.isfinite, axes)))
                self.assertGreater(len(set(axes[:4096])), 256)

            angles = struct.unpack("<4096d", profiles["sin_hard"][1])
            self.assertTrue(min(angles) < -2**40 and max(angles) > 2**40)
            roots = struct.unpack("<4096f", profiles["sqrt_f32_hard"][1])
            self.assertTrue(all(0 < value < 2**-126 for value in roots))
            log_inputs = struct.unpack("<4096d", profiles["log_hard"][1])
            self.assertTrue(all(value > 0 for value in log_inputs))
            self.assertTrue(any(value < 2**-1022 for value in log_inputs))
            self.assertTrue(any(abs(value - 1) < 1e-12 for value in log_inputs))
            exp_inputs = struct.unpack("<4096d", profiles["exp_hard"][1])
            self.assertTrue(all(0 < math.exp(value) < math.inf for value in exp_inputs))
            self.assertTrue(any(math.exp(value) < 2**-1022 for value in exp_inputs))
            self.assertTrue(any(math.exp(value) > 2**1022 for value in exp_inputs))
            power = struct.unpack("<8192d", profiles["pow_hard"][1])
            self.assertTrue(all(base > 0 and 0 < math.pow(base, exponent) < math.inf
                                for base, exponent in zip(power[:4096], power[4096:], strict=True)))

    def test_expanded_workload_ids_from_separate_catalogs(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            corpus, generated = root / "corpus", root / "generated"
            platform = {"ld_digits": 53, "ld_width": 8, "long_width": 8, "fp_constants": {}}
            row = {"symbol": "ccm::sin", "ccm": "r0 = ccm::sin(x);", "expand": ["f64", "f32"],
                   "inputs": ["T"], "outputs": ["T"], "domains": ["signed"]}
            for family in ("old", "new"):
                catalog = root / family
                catalog.mkdir()
                (catalog / f"{family}.json").write_text(json.dumps([dict(row, name=family)]))
                selection = [family + "_f32"]
                self.assertEqual([r["name"] for r in load_families(families_dir=catalog)[family]], [family, *selection])
                prepare(corpus, generated, platform, False, families_dir=catalog, cases=selection)
                datasets = json.loads((corpus / "corpus.json").read_text())["datasets"]
                self.assertEqual([r["profile"] for r in datasets], [selection[0] + "_ordinary", selection[0] + "_edges"])
                self.assertEqual({p.name for p in corpus.glob("*.bin")}, {r["binary_file"] for r in datasets})
                self.assertEqual([p.stem for p in generated.glob("*.cpp")], [family])
                for invalid in ([], [""], [family, family], [family, "missing"], ["ccm::sin"]):
                    with self.subTest(cases=invalid), self.assertRaisesRegex(ValueError, "[Ww]orkload"):
                        load_families(families_dir=catalog, cases=invalid)

    def test_direct_operation_and_output_planes(self):
        row = self.rows["remquo"]
        call = native_call(row, CPP_TYPES, "openlibm", 8)
        self.assertEqual(call.parameters, ["double", "double", "std::int32_t *"])
        self.assertEqual(call.arguments, ["x", "y", "&r1"])
        self.assertIsNone(native_call(self.rows["hypot3"], CPP_TYPES, "openlibm", 8))

    def test_pow_comparison_keeps_public_and_generic_kernels(self):
        with TemporaryDirectory() as directory:
            output = Path(directory)
            generate_kernels({"power": [self.rows["pow"]]}, output, {"f64": 8, "ld": 8})
            source = (output / "power.cpp").read_text()
            table = (output / "kernel_table.inc").read_text()

        self.assertIn("ccm::pow(x, y)", source)
        self.assertIn("ccm::_internal::gen::pow_gen(x, y)", source)
        self.assertIn("measure_pow_ccmath_public", table)
        self.assertIn("measure_pow_ccmath_generic", table)
        for name in ("builtin", "mpfr", "gcem"):
            self.assertNotIn(name, source + table)

    def test_generic_path_and_native_aliases_for_exp(self):
        rows = [self.rows[name] for name in ("exp_f32", "exp_i32", "exp_ld")]
        with TemporaryDirectory() as directory:
            output = Path(directory)
            generate_kernels({"expo": rows}, output, {"f32": 4, "f64": 8, "i32": 4, "ld": 10})
            source = (output / "expo.cpp").read_text()
            table = (output / "kernel_table.inc").read_text()

        self.assertNotIn("builtin", source + table)
        self.assertIn("ccm::_internal::gen::exp_gen(static_cast<double>(x))", source)
        self.assertIn("measure_exp_f32_ccmath_generic", table)
        self.assertNotIn("measure_exp_ld_ccmath_generic", table)
        self.assertEqual(table.count("Outside the scalar runtime comparison scope."), 1)
        self.assertEqual(native_call(rows[0], CPP_TYPES, "intel_libm", 10).symbol, "expf")

    def test_checkout_only_generation_has_no_reference_dependencies(self):
        rows = load_families()
        with TemporaryDirectory() as directory:
            output = Path(directory)
            generate_kernels({"basic": [rows["basic"][0]]}, output, {"f64": 8}, comparisons=False)
            source = (output / "basic.cpp").read_text() + (output / "kernel_table.inc").read_text()
            self.assertIn("ccmath_public", source)
            for name in ("mpfr", "boost", "gcem", "libm", "resolve_native"):
                self.assertNotIn(name, source)

    def test_gcem_runtime_registration_is_opt_in(self):
        families = {"trig": [self.rows["sin"]]}
        with TemporaryDirectory() as directory:
            output = Path(directory)
            for comparisons, enabled in ((False, False), (True, False), (False, True), (True, True)):
                with self.subTest(comparisons=comparisons, enabled=enabled):
                    generate_kernels(families, output, {"f64": 8, "ld": 8}, comparisons, gcem=enabled)
                    source = (output / "trig.cpp").read_text() + (output / "kernel_table.inc").read_text()
                    self.assertIn("measure_sin_ccmath_public", source)
                    self.assertEqual("measure_sin_ccmath_generic" in source, comparisons)
                    self.assertNotIn("builtin", source)
                    self.assertEqual("gcem::sin(x)" in source, comparisons and enabled)
                    self.assertEqual("CCM_BENCH_HAS_GCEM_KERNEL" in source, comparisons and enabled)
                    self.assertNotIn("mpfr", source)

    def test_historical_extensions_cannot_register_or_leave_stale_inputs(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            catalog, generated, corpus = root / "catalog", root / "generated", root / "corpus"
            for path in (catalog, generated, corpus):
                path.mkdir()
            standard = {"name": "sin", "symbol": "ccm::sin", "ccm": "r0 = ccm::sin(x);",
                        "inputs": ["f64"], "outputs": ["f64"], "domains": ["signed"]}
            retired = dict(standard, name="reciprocal", symbol="ccm::ext::rcp", ccm="r0 = ccm::ext::rcp(x);")
            nested = dict(standard, name="reciprocal_sine", ccm="r0 = ccm::sin(ccm :: ext :: rcp(x));")
            (catalog / "trig.json").write_text(json.dumps([standard, nested]))
            (catalog / "historical.json").write_text(json.dumps([retired]))
            families = load_families(families_dir=catalog)
            self.assertEqual({key: [r["name"] for r in rows] for key, rows in families.items()}, {"trig": ["sin"]})
            with self.assertRaisesRegex(ValueError, "Unknown benchmark workload IDs"):
                load_families(families_dir=catalog, cases=["reciprocal"])
            with self.assertRaisesRegex(ValueError, "Unknown public benchmark function"):
                load_families("ccm::ext::rcp", families_dir=catalog)

            for comparisons in (False, True):
                with self.assertRaisesRegex(ValueError, "Extension workloads"):
                    generate_kernels({"historical": [retired]}, generated, {"f64": 8}, comparisons)

            stale = {"binary_file": "f64_reciprocal_ordinary.bin", "family": "historical"}
            (corpus / "corpus.json").write_text(json.dumps({"datasets": [stale]}))
            (corpus / stale["binary_file"]).touch()
            (generated / "historical.cpp").touch()
            platform = {"ld_digits": 53, "ld_width": 8, "long_width": 8, "fp_constants": {}}
            prepare(corpus, generated, platform, False, families_dir=catalog)
            self.assertFalse((generated / "historical.cpp").exists())
            self.assertFalse((corpus / stale["binary_file"]).exists())


if __name__ == "__main__":
    unittest.main()
