from collections import Counter
from copy import deepcopy
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from xml.etree import ElementTree

import numpy as np

import environment
import kernel_audit
import pdf_report
import report_accuracy
import report_data
import suite
import suite_accuracy
from prepare_corpus import prepare
from registry import load_families
from suite_kernels import applications, constant_result, controls, generic_call, mode_rows, platform_call


class KernelTests(unittest.TestCase):
    def test_independent_builds_and_paired_inputs(self):
        platform = {"ld_digits": 64, "ld_width": 16, "long_width": 8, "fp_constants": {}}

        with TemporaryDirectory() as scratch:
            source = Path(scratch) / "generated"
            corpus = Path(scratch) / "corpus"
            prepare(corpus, source, platform, function="ccm::sin", suite=True, comparisons=False)

            for variant, call in [(suite.DEFAULT, "ccm::sin(x)"), ("ccmath_generic", "gen::sin_gen(x)"),
                                  ("ccmath_deterministic", "ccm::sin(x)"), ("platform", "std::sin(x)")]:
                kernel = (source / variant / "trig.cpp").read_text()
                self.assertIn(call, kernel)
                self.assertIn(f"measure_sin_{variant}_latency", kernel)
                self.assertIn(f"measure_sin_{variant}(", kernel)
                self.assertIn("index ^ dependency", kernel)
                self.assertIn("sizeof(r0)>>(r0)[0] & mask", kernel)
                self.assertEqual("gen::sin_gen" in kernel, variant == "ccmath_generic")

            grouped = np.fromfile(corpus / "f64_sin_grouped.bin", dtype="<u8")
            shuffled = np.fromfile(corpus / "f64_sin_shuffled.bin", dtype="<u8")
            np.testing.assert_array_equal(np.sort(grouped), np.sort(shuffled))
            self.assertFalse(np.array_equal(grouped, shuffled))
            self.assertEqual(len(np.unique(np.fromfile(corpus / "f64_sin_repeated.bin", dtype="<u8"))), 1)
            self.assertTrue((corpus / "f64_sin_edge_heavy.bin").exists())
            self.assertEqual((corpus / "ld_sin_ld_ordinary.bin").stat().st_size, 4096 * 10)

    def test_standard_expressions_come_from_the_measured_kernels(self):
        calls = {}

        for rows in [*load_families().values(), applications()]:
            for kernel in mode_rows(rows, "platform"):
                self.assertEqual(kernel["source_expression"], "\n".join(kernel["body"]))
                calls[kernel["name"]] = report_data.standard_call(kernel)

        self.assertEqual(calls["gamma"], "std::tgamma(x)")
        self.assertEqual(calls["hypot3"], "std::hypot(x, y, z)")
        self.assertEqual(calls["app_rotate_3d_f64"], "std::cos, std::sin")
        self.assertEqual(calls["app_squared_distance_f64"], "Arithmetic")

    def test_direct_calls_and_matched_native_loops(self):
        platform = {"ld_digits": 64, "ld_width": 16, "long_width": 8, "fp_constants": {}}

        with TemporaryDirectory() as scratch:
            source = Path(scratch) / "generated"
            prepare(Path(scratch) / "corpus", source, platform, function="ccm::sin", suite=True, comparisons=True)
            public = (source / suite.DEFAULT / "trig.cpp").read_text()
            standard = (source / "platform/trig.cpp").read_text()
            table = (source / suite.DEFAULT / "kernel_table.inc").read_text()

            for suffix in ("", "_latency"):
                def loop(code, variant):
                    start = f"void measure_sin_{variant}{suffix}("

                    return code.split(start, 1)[1].split("\n}", 1)[0]

                direct = loop(public, suite.DEFAULT)
                self.assertIn("r0 = ccm::sin(x);", direct)
                self.assertEqual(loop(standard, "platform"), direct.replace("ccm::sin", "std::sin"))
                self.assertNotIn("input->address", direct)
                self.assertIn("r0 = call(x);", loop(public, "native_scalar_0"))
                self.assertIn("resolve_native<double (*)(double), scalar_sin_0>,measure_sin_native_scalar_0" + suffix, table)

            self.assertEqual(public.count("double scalar_sin_0(double x)"), 1)
            self.assertIn("return ccm::sin(x);", public)

    def test_ordinary_overloads_preserve_argument_and_result_types(self):
        cases = {row["name"]: row for family in load_families().values() for row in family}
        self.assertEqual({row["symbol"] for row in cases.values() if row.get("unavailable_overloads")}, {"ccm::abs"})

        for name in ("fma_i32", "fmin_i32", "fmax_integer", "nextafter_f32_f64", "nexttoward_integer",
                     "cbrt_i32", "hypot_i32", "hypot_f32_f64", "hypot3_i32", "hypot3_f32_i32_f32",
                     "atan2_i32", "atan2_f32_f64", "fmod_mixed", "min_i32_f64", "remquo_integer"):
            case = cases[name]
            self.assertEqual(case["outputs"][0], "f64")
            kernel = next(mode_rows([case], "ccmath_generic"))
            self.assertEqual(kernel["kernel_inputs"][0], "f64")
            self.assertEqual(kernel["inputs"], case["inputs"])

        self.assertEqual(platform_call(cases["nextafter_f32_f64"]), "r0 = std::nextafter(x, y);")
        self.assertEqual(platform_call(cases["fabs_integer"]), "r0 = std::fabs(x);")
        self.assertEqual(platform_call(cases["scalbn_integer_long_exponent"]), "r0 = std::scalbln(x, y);")

        for op in ("isless", "islessequal", "isgreater", "isgreaterequal", "islessgreater"):
            self.assertEqual(cases[op + "_integer"]["inputs"], ["i32", "i32"])

    def test_archive_uses_only_the_compiled_standard_kernels(self):
        with TemporaryDirectory() as scratch:
            build = Path(scratch)
            source = build / "benchmarks/standard/generated/platform"
            source.mkdir(parents=True)

            for name in ("power.cpp", "trig.cpp", "kernel_table.inc"):
                (source / name).write_text(name)

            compilation = [{"file": str(source / "power.cpp"), "command": "clang++ power.cpp"}]
            destination = build / "standard-library-sources"
            suite.archive_kernel_sources(source, compilation, destination)
            self.assertEqual({file.name: file.read_text() for file in destination.iterdir()},
                             {"power.cpp": "power.cpp", "kernel_table.inc": "kernel_table.inc"})

    def test_inlining_and_builtin_flags(self):
        flags = ["-O3", "-arch", "arm64", "-fno-lto", "-std=c++20"]
        self.assertEqual(suite.optimization_flags("clang++ -DSOURCE='a b' " + " ".join(flags)), flags)
        msvc = ["/O2", "/Ob2", "/Oi", "/fp:precise", "/std:c++20"]
        self.assertEqual(suite.optimization_flags("cl.exe " + " ".join(msvc)), msvc)

        for option in ("-fno-inline", "-fno-builtin-sin", "-ffreestanding", "/Ob0", "/Oi-", "/Od", "-O0"):
            with self.assertRaisesRegex(ValueError, "Inlining"):
                suite.optimization_flags("clang++ -O3 " + option)

    def test_standard_library_must_match_across_builds(self):
        model = {"rounding": "nearest", "ftz": False, "daz": False, "long_double": {},
                 "standard_library": "libc++ 220106", "cases": []}
        models = [json.dumps(model), json.dumps(dict(model, standard_library="libstdc++ 13"))]

        with patch("suite.subprocess.check_output", side_effect=models):
            with self.assertRaisesRegex(ValueError, "Inconsistent standard library"):
                suite.registrations_for({suite.DEFAULT: "default", "platform": "platform"},
                                        {"datasets": [], "long_double": {}})

    def test_execution_target_belongs_to_the_timed_binary(self):
        host = {"system": "Darwin", "machine": "arm64"}
        manifest = {"host": host, "compiler": "AppleClang", "flags": ["-arch", "x86_64"]}
        self.assertEqual(report_data.build_name(manifest), "macOS x64, AppleClang")
        host.update(target_arch="x64", rosetta=True)
        self.assertEqual(report_data.build_name(manifest), "macOS x64 via Rosetta, AppleClang")
        model = {"rounding": "nearest", "ftz": False, "daz": False, "long_double": {}, "standard_library": "libc++",
                 "target_arch": "x64", "rosetta": True, "cases": []}

        for change in ({"target_arch": "arm64"}, {"rosetta": False}):
            with patch("suite.subprocess.check_output", side_effect=[json.dumps(model), json.dumps(dict(model, **change))]):
                with self.assertRaisesRegex(ValueError, "Inconsistent execution target"):
                    suite.registrations_for({suite.DEFAULT: "default", "platform": "platform"},
                                            {"datasets": [], "long_double": {}})

    def test_generic_kernels_cover_oracle_operations(self):
        families = load_families()

        for typ in ("f32", "f64", "ld"):
            selected = {}

            for rows in families.values():
                for row in rows:
                    if row["precision"] != typ or not report_data.canonical(dict(row, case_id=row["name"])):
                        continue

                    case = dict(row, operation=row["oracle"], workload=row["name"] + "_ordinary",
                                input_types=row["inputs"], output_types=row["outputs"])

                    if report_accuracy.eligible(case, None, suite=True):
                        selected[row["oracle"]] = row

                        for width in (8, 10, 16):
                            with self.subTest(name=row["name"], width=width):
                                if row["oracle"] in ("acosh", "asinh", "atanh", "tanh"):
                                    self.assertEqual(generic_call(row, width), row["ccm"])
                                else:
                                    self.assertIn("ccm::_internal::", generic_call(row, width))

            self.assertGreaterEqual(len(selected), 47)
            self.assertIn("support::fp::generic_fma(", generic_call(selected["fma"]))
            self.assertIn("impl::atan2_impl(", generic_call(selected["atan2"]))
            self.assertIn("gen::lerp_gen(", generic_call(selected["lerp"]))

            if typ == "ld":
                self.assertIn("gamma_double_impl(static_cast<double>(x))", generic_call(selected["gamma"], 8))

                for width in (10, 16):
                    self.assertIn("ExtendedGamma<long double>::evaluate<false>(x)", generic_call(selected["gamma"], width))
                    self.assertIn("impl::hypot3(x, y, z)", generic_call(selected["hypot3"], width))

    def test_all_nonconstant_signatures_have_isolated_generic_kernels(self):
        rows = [r for family in load_families().values() for r in family if not constant_result(r)]
        cases = {row["name"] for row in rows}

        for width in (8, 10, 16):
            kernels = list(mode_rows(rows, "ccmath_generic", width))

            for chain in (False, True):
                measured = [row["name"] for row in kernels if bool(row.get("latency")) == chain]
                self.assertCountEqual(measured, cases)

        self.assertIn("fpclassify_integer", cases)
        self.assertIsNone(platform_call(next(row for row in rows if row["name"] == "logaddexp")))

    def test_constants_and_controls(self):
        omitted = {r["name"] for rows in load_families().values() for r in rows if constant_result(r)}
        self.assertEqual(omitted, {"isfinite_integer", "isinf_integer", "isnan_integer", "isunordered_integer", "signbit_unsigned"})
        self.assertEqual(len(list(mode_rows(controls(), suite.DEFAULT))), 6)
        self.assertFalse(list(mode_rows(controls(), "ccmath_generic")))
        self.assertFalse(any(report_data.canonical(dict(row, case_id=row["name"])) for row in controls()))

    def test_applications_keep_one_algorithm(self):
        cases = list(applications())
        self.assertEqual(Counter(row["precision"] for row in cases), {"f32": 6, "f64": 6, "ld": 6})

        for row in cases:
            self.assertEqual(platform_call(row).replace("std::", "ccm::"), row["ccm"])
            self.assertEqual(generic_call(row).replace("ccm::_internal::gen::", "ccm::").replace("_gen(", "("), row["ccm"])

        packed = list(mode_rows(cases, "ccmath_simd", simd={"f32": 4, "f64": 2, "fma": False}))
        self.assertEqual({case["precision"] for case in packed}, {"f32", "f64"})
        self.assertTrue(all(case["packed"] and "latency" not in case for case in packed))

    def test_native_packs_and_runtime_switch(self):
        backend = {"backend": "NEON", "f32": 4, "f64": 2, "fma": True}
        basic = load_families()["basic"]
        packs = list(mode_rows(basic, "ccmath_simd", simd=backend))
        self.assertCountEqual([row["name"] for row in packs], ["abs", "abs_f32", "fabs", "fabs_f32", "fma", "fma_f32"])

        for row in packs:
            code = "\n".join(row["body"])
            self.assertIn(f"Pack::lanes == {backend[row['precision']]}", code)
            self.assertIn(row["source_expression"], code)
            self.assertEqual("static_assert(Pack::has_fma)" in code, row["oracle"] == "fma")
            self.assertNotIn("latency", row)

        with patch.dict(backend, fma=False):
            self.assertNotIn("fma", [row["oracle"] for row in mode_rows(basic, "ccmath_simd", simd=backend)])

        with patch.dict(basic[0], profiles=[("ordinary", 4095)]):
            with self.assertRaisesRegex(ValueError, "Invalid pack width"):
                list(mode_rows(basic, "ccmath_simd", simd=backend))

        platform = {"ld_digits": 64, "ld_width": 16, "long_width": 8, "fp_constants": {}, "simd": backend}

        with TemporaryDirectory() as scratch:
            source, corpus = Path(scratch) / "generated", Path(scratch) / "corpus"
            prepare(corpus, source, platform, function="ccm::fma", suite=True, comparisons=False)
            manifest = json.loads((corpus / "corpus.json").read_bytes())
            self.assertEqual(manifest["simd"], backend)
            self.assertCountEqual(manifest["simd_cases"], ["ccmath_simd", "ccmath_no_simd"])

            for key, names in manifest["simd_cases"].items():
                self.assertCountEqual(names, ["fma", "fma_f32"])
                code = (source / key / "basic.cpp").read_text()
                self.assertEqual("index ^ dependency" in code, key == "ccmath_no_simd")


class MeasurementTests(unittest.TestCase):
    def setUp(self):
        self.directory = TemporaryDirectory()
        self.addCleanup(self.directory.cleanup)
        self.root = Path(self.directory.name)
        self.cases = {}
        self.registration = {}

        for provider in (suite.DEFAULT, "ccmath_generic", "ccmath_deterministic"):
            rows = []

            for mode in report_data.MODES:
                prefix = "standard" if mode == "throughput" else "latency"
                name = f"{prefix}/f64/abs_ordinary/{provider}/real_time"
                row = {"name": name, "workload": "abs_ordinary", "case_id": "abs", "family": "basic",
                       "measurement": mode, "precision": "f64", "symbol": "ccm::abs", "variant": provider,
                       "profile": "ordinary", "input_sha256": "a" * 64, "input_types": ["f64"], "output_types": ["f64"],
                       "operation": "abs", "batch_size": 8}
                rows.append(row)
                self.cases[name] = row

            self.registration[provider] = {"cases": rows, "standard_library": "libc++ 220106"}

    def test_misplaced_or_missing_generic_build_is_rejected(self):
        binary = self.root / "ccm_benchmark_generic"
        binary.touch()
        (self.root / "benchmarks").mkdir()
        environment.write_json(self.root / "benchmarks/kernel-references.json", {})
        output = self.root / "evidence"
        output.mkdir()

        for mode, flags in (("ccmath_deterministic", ""), ("ccmath_generic", "-DCCM_CONFIG_DETERMINISTIC"),
                            ("ccmath_no_simd", ""), (suite.DEFAULT, "-DCCM_CONFIG_DISABLE_RUNTIME_SIMD")):
            source = {"file": f"benchmarks/standard/generated/{mode}/compare.cpp", "command": f"clang++ {flags} compare.cpp"}
            environment.write_json(self.root / "compile_commands.json", [source])

            with self.assertRaisesRegex(ValueError, f"compile definitions for {mode}"):
                suite.collect_build(self.root, output, {mode: binary}, {})

        sources = [{"file": f"benchmarks/standard/generated/platform/{family}.cpp", "command": f"clang++ {flag} {family}.cpp"}
                   for family, flag in (("trig", "-O3"), ("expo", "-O2"))]
        environment.write_json(self.root / "compile_commands.json", sources)

        with self.assertRaisesRegex(ValueError, "Different optimization flags"):
            suite.collect_build(self.root, output, {"platform": binary}, {})

        inputs = self.root / "f64_abs_ordinary.bin"
        inputs.write_bytes(bytes(64))
        digest = environment.sha256(inputs)

        for model in self.registration.values():
            model.update(rounding="nearest", ftz=False, daz=False, long_double={})

            for row in model["cases"]:
                row.update(input_file=str(inputs), input_sha256=digest, channels=["value"])

        dataset = dict(next(iter(self.cases.values())), profile="abs_ordinary", binary_sha256=digest, n=8)
        corpus = {"datasets": [dataset], "long_double": {}}
        binaries = {key: key for key in self.registration}

        with patch("suite.subprocess.check_output", side_effect=lambda args: json.dumps(self.registration[args[0]])):
            self.assertEqual(suite.registrations_for(binaries, corpus), self.registration)

            for mode in ("ccmath_simd", "ccmath_no_simd"):
                with patch.dict(corpus, simd_cases={mode: ["abs"]}):
                    with self.assertRaisesRegex(ValueError, mode + " workloads"):
                        suite.registrations_for(binaries, corpus)

            with self.assertRaisesRegex(ValueError, "core_math, musl"):
                suite.registrations_for(binaries, corpus, ["musl", "core_math"])

            cases = self.registration[suite.DEFAULT]["cases"]
            direct = cases.copy()

            for provider in ("musl", suite.POINTER):
                cases.extend(dict(r, name=r["name"].replace(suite.DEFAULT, provider), variant=provider,
                                  adapter="measure_abs_" + r["measurement"]) for r in direct)

            self.assertEqual(suite.registrations_for(binaries, corpus, ["musl"]), self.registration)

            with patch.dict(cases[2], source_symbol="fabs", source_expression="r0 = ccm::abs(x);"):
                with self.assertRaisesRegex(ValueError, "Ambiguous call metadata"):
                    suite.registrations_for(binaries, corpus)

            with patch.dict(cases[2], adapter="other"):
                with self.assertRaisesRegex(ValueError, "Mismatched scalar loops"):
                    suite.registrations_for(binaries, corpus)

            with patch.dict(cases[0], adapter="measure_abs_throughput"):
                with self.assertRaisesRegex(ValueError, "Unexpected function pointer"):
                    suite.registrations_for(binaries, corpus)

            cases.pop()

            with self.assertRaisesRegex(ValueError, "matched CCMath function pointer"):
                suite.registrations_for(binaries, corpus)

            cases.pop(3)

            with self.assertRaisesRegex(ValueError, "Missing dependency-chain"):
                suite.registrations_for(binaries, corpus, ["musl"])

            cases[:] = direct
            del binaries["ccmath_generic"]

            with self.assertRaisesRegex(ValueError, "Missing ccmath_generic"):
                suite.registrations_for(binaries, corpus)

    def test_schedule_is_reproducible_complete_and_rotated(self):
        plan = list(suite.schedule(self.registration, 6, 1))
        self.assertEqual(plan, list(suite.schedule(self.registration, 6, 1)))
        self.assertNotEqual(plan, list(suite.schedule(self.registration, 6, 2)))
        self.assertEqual(Counter(row["mode"] for row in plan[::3]), {key: 2 for key in self.registration})

        for block in range(6):
            observed = [name for job in plan if job["block"] == block for name in job["cases"]]
            self.assertCountEqual(observed, self.cases.keys())

    def test_native_comparisons_rotate_and_use_the_same_pointer_loop(self):
        direct = next(iter(self.cases.values()))
        names = [suite.DEFAULT, suite.POINTER, "glibc_libm", "core_math"]
        rows = [dict(direct, name=name, variant=name) for name in names]
        jobs = list(suite.schedule({suite.DEFAULT: {"cases": rows}}, 12, 25))

        for column in zip(*(job["cases"] for job in jobs), strict=True):
            self.assertEqual(Counter(column), dict.fromkeys(names, 3))

        samples = dict(zip(names, [[1] * 4, [4] * 4, [2] * 4, [8] * 4], strict=True))
        results = suite.summarize(dict(zip(names, rows, strict=True)), samples, {}, {}, 1000, 25)
        self.assertEqual([r["baseline"] for r in results], [suite.DEFAULT, suite.POINTER, suite.POINTER, suite.POINTER])
        self.assertEqual([r["speedup"][0] for r in results], [1, 1, 2, 0.5])

    def test_swapping_providers_inverts_the_paired_estimate_and_interval(self):
        example = next(iter(self.cases.values()))
        direct = {key: dict(example, name=key, variant=key) for key in (suite.DEFAULT, "platform")}

        def compare(left, right):
            samples = {suite.DEFAULT: left, "platform": right}

            return suite.summarize(direct, samples, {}, {}, 1000, 23)[1]["speedup"]

        left = [1, 4, 2, 8, 1, 6]
        right = [4, 2, 5, 3, 6, 1]
        middle, low, high = compare(left, right)
        np.testing.assert_allclose(compare(right, left), [1 / middle, 1 / high, 1 / low])

    def test_paired_speedup_uses_matched_blocks_and_modes(self):
        samples = {name: [1, 10, 100] if row["variant"] == suite.DEFAULT else [9, 1, 11] for name, row in self.cases.items()}

        for name, row in self.cases.items():
            if row["measurement"] == "latency":
                samples[name] = [10, 10, 10]

        estimates = suite.summarize(self.cases, samples, {}, {}, 1000, 21)

        for row in estimates:
            if row["variant"] == suite.DEFAULT or row["measurement"] == "latency":
                self.assertEqual(row["speedup"], [1, 1, 1])
            else:
                self.assertAlmostEqual(row["speedup"][0], 100 / 11)
                self.assertEqual(row["calls_per_second"], 1e9 / 9)
                self.assertEqual(row["ns"], [9, 1, 11])

    def test_counter_diagnostics_are_normalized_per_call(self):
        (self.root / "raw").mkdir()
        name = next(iter(self.cases))
        case = {name: self.cases[name]}
        job = {"block": 0, "cases": [name]}
        values = {"name": name, "real_time": 0.016, "time_unit": "us", "items_per_second": 5e8,
                  "CYCLES": 32, "INSTRUCTIONS": 80, "BRANCH-MISSES": 0}
        environment.write_json(self.root / "raw/0.json", {"benchmarks": [values]})
        times, counts = suite.observations(self.root, [job], case, 1, suite.COUNTERS)
        self.assertEqual(times[name], [2])
        self.assertEqual(counts[name], {"cycles": [4], "instructions": [10], "branch_misses": [0]})

        with self.assertRaisesRegex(ValueError, "Incomplete"):
            suite.observations(self.root, [job], case, 2, [])

        values["items_per_second"] *= 8
        environment.write_json(self.root / "raw/0.json", {"benchmarks": [values]})

        with self.assertRaisesRegex(ValueError, "normalization"):
            suite.observations(self.root, [job], case, 1, [])

    def test_accuracy_classes_distinguish_numerical_disagreements(self):
        pair = {"max_ulp": 0, "signed_zero_mismatches": 0, "nonfinite_class_mismatches": 0, "noncanonical_pairs": 0}

        for value, expected in [(0, "exact"), (1, "within 1 ULP"), (2, "over 1 ULP"), (None, "no finite pairs")]:
            self.assertEqual(suite_accuracy.classification(dict(pair, max_ulp=value)), expected)

        for key in pair.keys() - {"max_ulp"}:
            self.assertEqual(suite_accuracy.classification(dict(pair, **{key: 1})), "disagreement")

    def test_both_modf_channels_contribute_to_report(self):
        case = {"precision": "ld", "workload": "modf_ld_ordinary", "input_sha256": "d" * 64,
                "operation": "modf", "input_types": ["ld"], "output_types": ["ld", "ld"]}
        self.assertTrue(report_accuracy.eligible(case, None, suite=True))
        pair = {"right": suite.DEFAULT, "noncanonical_pairs": 0, "max_ulp": 2, "p99_ulp": 1,
                "signed_zero_mismatches": 1, "nonfinite_class_mismatches": 0}
        fraction = dict(case, channel="fraction", pairs=[pair])
        integer = dict(case, channel="integral", pairs=[dict(pair, p99_ulp=0, max_ulp=9, signed_zero_mismatches=2)])
        comparison, = suite_accuracy.quality_by_case({"cases": [fraction, integer]}).values()
        self.assertEqual(comparison["channels"], ["fraction", "integral"])
        self.assertEqual((comparison["p99_ulp"], comparison["max_ulp"]), (1, 9))
        self.assertEqual(comparison["signed_zero_mismatches"], 3)
        self.assertEqual(comparison["class"], "disagreement")

        with self.assertRaisesRegex(ValueError, "Conflicting"):
            suite_accuracy.quality_by_case({"cases": [fraction, fraction]})

    def test_scalar_and_packed_instruction_evidence(self):
        code = ["100: fsqrt d0, d1", "104: fsqrt v2.2d, v3.2d", "108: fsqrt.2d v0, v0",
                "10c: sqrtss %xmm0, %xmm1", "110: vfmadd213pd %ymm0, %ymm1, %ymm2",
                "114: fsqrt d0, d1", "118: movsd %xmm0, %xmm1", "11c: andps %xmm1, %xmm0", "120: vpandd %xmm1, %xmm0, %xmm2"]
        kernel = kernel_audit.details((1, "sqrt"), list(enumerate(code, 2)), {}, {})
        sites = kernel["math_instruction_sites"]
        self.assertEqual(set(sites), {"fsqrt", "fsqrt.2d", "sqrtss", "vfmadd213pd", "andps", "vpandd"})
        self.assertEqual(sites["fsqrt"], {"sites": 2, "first_line": 2})
        self.assertEqual(sites["fsqrt.2d"], {"sites": 2, "first_line": 3})
        self.assertEqual(pdf_report.emitted_code({"targets": ["sqrt@plt"], "instructions": ["fsqrt"]}), "sqrt@plt, fsqrt")
        self.assertEqual(pdf_report.emitted_code({"targets": None, "instructions": []}), pdf_report.ABSENT)

    def test_windows_link_map_recovers_a_loop_and_an_external_call(self):
        (self.root / "link-map.txt").write_text(
            " 0001:00000000 ?measure_sin_ccmath_public@standard@bench@ccm@@YAXPEAN0I@Z 0000000180001000 f trig.obj\n"
            " 0001:00000120 sin 0000000180001120 f libm.obj\n")
        (self.root / "disassembly.txt").write_text(
            "0000000180001000 <.text>:\n"
            "180001000: f2 0f 59 c1 mulsd %xmm1,%xmm0\n"
            "180001004: e8 17 01 00 00 callq 0x180001120 <.text+0x120>\n"
            "180001009: 75 f5 jne 0x180001000 <.text>\n"
            "180001120: c3 retq\n")
        kernel, = kernel_audit.audit(self.root)["kernels"]
        self.assertEqual(kernel["symbol"], "ccm::bench::standard::measure_sin_ccmath_public")
        self.assertEqual(kernel["calls_and_tail_jumps"][0]["target"], "sin")
        self.assertEqual(kernel["calls_and_tail_jumps"][0]["within_backward_branches"], [4])

    def test_windows_import_loads_are_distinct_from_indirect_calls(self):
        symbols = {0x180002088: "__imp_remainder", 0x180002090: "__imp_sin", 0x180002000: "__real@3ff8000000000000"}

        for code, target, imported in [
            (["180001021: movsd 0xfd7(%rip), %xmm6 # 0x180002000", "180001029: movq 0x1060(%rip), %r15 # 0x180002090",
              "180001039: callq *%r15"], "*%r15", "__imp_sin"),
            (["180001010: adrp x21, 0x180002000", "180001014: mov x19, x1", "18000101c: ldr x21, [x21, #0x88]",
              "18000102c: blr x21"], "x21", "__imp_remainder"),
        ]:
            kernel = kernel_audit.details((1, "measure"), list(enumerate(code, 2)), {}, symbols)
            self.assertEqual(kernel["calls_and_tail_jumps"][0]["target"], target)
            self.assertEqual(list(kernel["import_loads"]), [imported])
            rendered = pdf_report.emitted_code({"targets": [target], "instructions": [], "imports": [imported]})
            self.assertIn(imported, rendered)

        for clobber in ["mov w21, w1", "bl 0x180001040", "b.ne 0x180001018"]:
            code = ["180001010: adrp x21, 0x180002000", "180001014: " + clobber, "18000101c: ldr x21, [x21, #0x88]"]
            kernel = kernel_audit.details((1, "measure"), list(enumerate(code, 2)), {}, symbols)
            self.assertFalse(kernel["import_loads"])

    def test_incomplete_or_tampered_runs_are_rejected(self):
        path = self.root / "corpus.json"
        environment.write_json(path, {})
        digest = environment.sha256(path)
        manifest = {"version": suite.VERSION, "files": {path.name: digest}, "corpus_sha256": digest}

        with self.assertRaisesRegex(ValueError, "incomplete"):
            report_data.check_files(self.root, manifest)

        manifest["completed"] = "2026-12-20"
        report_data.check_files(self.root, manifest)
        environment.write_json(path, {"changed": True})

        with self.assertRaisesRegex(ValueError, "Changed"):
            report_data.check_files(self.root, manifest)

    def test_output_checks_include_both_nested_manifests(self):
        manifest = {"version": suite.VERSION, "shard": 1}
        environment.write_json(self.root / "manifest.json", manifest)
        paths = [self.root / "path-checks" / mode / "manifest.json" for mode in report_data.MODES]

        for path in paths:
            path.parent.mkdir(parents=True)
            environment.write_json(path, {"mode": path.parent.name})

        suite.finish(self.root, manifest)
        recorded = json.loads((self.root / "manifest.json").read_bytes())
        self.assertEqual(recorded["files"], {p.relative_to(self.root).as_posix(): environment.sha256(p) for p in paths})
        report_data.check_files(self.root, recorded)
        environment.write_json(paths[1], {"changed": True})

        with self.assertRaisesRegex(ValueError, "Changed"):
            report_data.check_files(self.root, recorded)

    def test_interrupted_measurements_repeat_the_whole_pair(self):
        for model in self.registration.values():
            model.update(timing_backend="google_benchmark", rounding="nearest", ftz=False, daz=False)

        plan = list(suite.schedule(self.registration, 2, 21))
        binaries = {mode: mode for mode in self.registration}
        calls = []

        def measure(folder, cpu):
            calls.clear()
            folder.mkdir()

            def invoke(command, **options):
                calls.append(command[0])
                path = Path(next(arg.split("=", 1)[1] for arg in command if arg.startswith("--benchmark_out=")))
                names = Path(options["env"]["CCMATH_BENCHMARK_ORDER"]).read_text().splitlines()
                context = {"compiler": "MSVC", "library_version": "1.9", "library_build_type": "release",
                           "rounding": "nearest", "timing_backend": "google_benchmark", "ftz": "false", "daz": "false",
                           "plan_sha256": environment.sha256(folder / "schedule.json"), "block_id": plan[int(path.stem)]["block"]}
                rows = [{"name": name, "threads": 1, "iterations": 2_000_000, "run_type": "iteration", "time_unit": "ns",
                         "real_time": 16, "items_per_second": 5e8, "cpu_time": cpu(len(calls))} for name in names]
                path.write_text(json.dumps({"context": context, "benchmarks": rows}))

            with patch("suite.subprocess.run", side_effect=invoke):
                return suite.measure(binaries, self.registration, plan, folder, [], 0.032, 0.003)

        folder = self.root / "recovered"
        self.assertEqual(measure(folder, lambda index: 0 if index == 2 else 16), ("MSVC", "1.9"))
        order = [job["mode"] for job in plan]
        self.assertEqual(calls, order[:3] + order)
        rejected = folder / "rejected" / "0-1"
        self.assertEqual(sorted(p.name for p in rejected.iterdir()), ["0.json", "1.json", "2.json"])
        self.assertEqual(json.loads((rejected / "1.json").read_bytes())["benchmarks"][0]["cpu_time"], 0)
        self.assertEqual(json.loads((folder / "raw/1.json").read_bytes())["benchmarks"][0]["cpu_time"], 16)
        manifest = {"configuration": {"blocks": 2, "resamples": 1000, "seed": 21, "counters": []},
                    "files": {"schedule.json": environment.sha256(folder / "schedule.json")},
                    "compiler": "MSVC", "google_benchmark": "1.9", "standard_library": "libc++ 220106"}

        for row in self.cases.values():
            row["operation"] = "identity"

        checks = [{"precision": "f64", "workload": "abs_ordinary", "variant": mode, "outputs": ["b" * 64],
                   "checked_latency": True} for mode in self.registration]
        environment.write_json(folder / "checksums.json", checks)
        metrics = suite.summarize(self.cases, {key: [2, 2] for key in self.cases}, {}, {}, 1000, 21)

        def validate():
            return report_data.verify_metrics(folder, manifest, self.registration, metrics, {})[0]

        self.assertEqual(validate(), {"observations": 12, "over_10_percent": 0, "max_gap_seconds": 0, "rejected_blocks": 1})
        skipped = rejected.with_name("0-2")
        rejected.rename(skipped)

        with self.assertRaisesRegex(ValueError, "skipped attempt"):
            validate()

        skipped.rename(rejected)
        (rejected / "1.json").rename(folder / "interruption.json")

        with self.assertRaisesRegex(ValueError, "Incomplete rejected"):
            validate()

        (rejected / "1.json").write_bytes((folder / "raw/1.json").read_bytes())

        with self.assertRaisesRegex(ValueError, "valid paired block"):
            validate()

        with self.assertRaisesRegex(ValueError, "CPU time"):
            measure(self.root / "repeated", lambda _: 0)

        self.assertEqual(calls, order[:3] * 3)

        for number, bad in enumerate([-1, False, None, float("nan")]):
            with self.subTest(cpu=bad), self.assertRaisesRegex(ValueError, "invalid cpu_time"):
                measure(self.root / str(number), lambda _: bad)

            self.assertEqual(calls, order[:1])

    def test_report_recomputes_intervals_and_rejects_incomplete_output_checks(self):
        for row in self.cases.values():
            row["operation"] = "identity"

        for entry in self.registration.values():
            entry.update(ftz=False, daz=False)

        config = {"blocks": 3, "resamples": 1000, "seed": 21, "counters": []}
        schedule = list(suite.schedule(self.registration, 3, 21))
        environment.write_json(self.root / "schedule.json", schedule)
        digest = environment.sha256(self.root / "schedule.json")
        manifest = {"configuration": config, "files": {"schedule.json": digest}, "compiler": "Clang",
                    "google_benchmark": "1.9", "standard_library": "libc++ 220106"}
        (self.root / "raw").mkdir()

        for index, job in enumerate(schedule):
            context = {"compiler": "Clang", "library_version": "1.9", "rounding": "nearest", "timing_backend": "google_benchmark",
                       "ftz": "false", "daz": "false", "plan_sha256": digest, "block_id": job["block"], "library_build_type": "release"}
            rows = [{"name": name, "real_time": 16, "cpu_time": 16, "time_unit": "ns", "items_per_second": 5e8,
                     "threads": 1, "iterations": 50, "run_type": "iteration"} for name in job["cases"]]
            environment.write_json(self.root / "raw" / f"{index}.json", {"context": context, "benchmarks": rows})

        checks = [{"precision": "f64", "workload": "abs_ordinary", "variant": mode, "outputs": ["b" * 64],
                   "checked_latency": True} for mode in self.registration]
        environment.write_json(self.root / "checksums.json", checks)
        metrics = suite.summarize(self.cases, {key: [2, 2, 2] for key in self.cases}, {}, {}, 1000, 21)

        def validate():
            return report_data.verify_metrics(self.root, manifest, self.registration, metrics, {})[0]

        self.assertEqual(validate(), {"observations": 18, "over_10_percent": 0, "max_gap_seconds": 0})
        _, effects, traces = report_data.verify_metrics(self.root, manifest, self.registration, metrics, {})
        self.assertFalse(effects)

        for block in range(config["blocks"]):
            order = [name for job in schedule if job["block"] == block for name in job["cases"]]

            for i, name in enumerate(order, 1):
                row = self.cases[name]
                trace = traces[row["precision"], row["workload"], row["measurement"], row["variant"]]
                self.assertEqual(trace["wall"][block], 2)
                self.assertEqual(trace["cpu"][block], 2)
                self.assertEqual(trace["iterations"][block], 50)
                self.assertEqual(trace["position"][block], i)

        first = self.root / "raw" / "0.json"
        observations = json.loads(first.read_bytes())
        observations["benchmarks"][0]["cpu_time"] = 12
        observations["benchmarks"][1]["cpu_time"] = 15
        environment.write_json(first, observations)
        self.assertEqual(validate(), {"observations": 18, "over_10_percent": 1, "max_gap_seconds": 200e-9})

        for index, job in enumerate(schedule):
            path = self.root / "raw" / f"{index}.json"
            block = json.loads(path.read_bytes())

            for sample in block["benchmarks"]:
                sample["iterations"] = 2_000_000
                sample["cpu_time"] = (2 + job["block"] % 2) * 15_625_000 / sample["iterations"]

            environment.write_json(path, block)

        self.assertEqual(validate()["cpu_step_ms"], 15.625)

        with patch.dict(manifest, standard_library="libstdc++ 13"):
            with self.assertRaisesRegex(ValueError, "Inconsistent standard library"):
                validate()

        metrics[0]["speedup"][2] = 1.0 + 2 * np.spacing(1.0)
        validate()
        self.assertEqual(metrics[0]["speedup"], [1.0, 1.0, 1.0])
        metrics[0]["ns"][0] = np.nextafter(2.0, 3.0)

        with self.assertRaisesRegex(ValueError, "Summary disagrees"):
            validate()

        metrics[0]["ns"][0] = 2.0
        metrics[0]["speedup"][2] = 1.0 + 1e-12

        with self.assertRaisesRegex(ValueError, "Summary disagrees"):
            validate()

        metrics[0]["speedup"][2] = 1.0
        environment.write_json(self.root / "checksums.json", checks[:-1])

        with self.assertRaisesRegex(ValueError, "Incomplete output"):
            validate()

        checks[0]["checked_latency"] = False
        environment.write_json(self.root / "checksums.json", checks)

        with self.assertRaisesRegex(ValueError, "Unmatched output"):
            validate()

        environment.write_json(self.root / "schedule.json", schedule[::-1])

        with self.assertRaisesRegex(ValueError, "Schedule differs"):
            validate()

    def test_history_is_only_joined_with_compatible_results(self):
        info = {"version": suite.VERSION, "compiler": "Clang", "runtime_library": "glibc", "flags": ["-O3"],
                "configuration": {}, "runner": "local", "corpus_sha256": "a" * 64, "google_benchmark": "1.9",
                "host": {"cpu_model": "M1 Max"}, "started": "2026-12-19", "commit": "b" * 40,
                "dirty": False, "workflow": None, "attempt": None}
        first = {"manifest": info, "name": "Clang", "groups": {}}
        previous = self.root / "history.json"
        environment.write_json(previous, report_data.history_for([first], None))
        second = deepcopy(first)
        second["manifest"]["started"] = "2026-12-20"
        report_data.history_for([second], previous)
        self.assertEqual(len(second["history"]), 2)

        with self.assertRaisesRegex(ValueError, "Duplicate"):
            report_data.check_runs([first, second])

        second["manifest"]["host"]["guest_host"] = "Apple M1 Max via QEMU HVF"
        report_data.history_for([second], previous)
        self.assertEqual(len(second["history"]), 1)
        self.assertEqual(report_data.cpu_label(second["manifest"]["host"]), "Apple M1 Max via QEMU HVF (guest)")
        self.assertEqual(report_data.cpu_label(info["host"]), "M1 Max")
        report_data.check_runs([first, second])
        del second["manifest"]["host"]["guest_host"]

        second["manifest"]["host"]["rosetta"] = True
        report_data.history_for([second], previous)
        self.assertEqual(len(second["history"]), 1)
        del second["manifest"]["host"]["rosetta"]

        second["manifest"]["standard_library"] = "libstdc++ 13"
        report_data.history_for([second], previous)
        self.assertEqual(len(second["history"]), 1)
        del second["manifest"]["standard_library"]

        second["manifest"]["flags"] = ["-O2"]
        report_data.history_for([second], previous)
        self.assertEqual(len(second["history"]), 1)
        second["manifest"]["attempt"] = "2"

        with self.assertRaisesRegex(ValueError, "different revisions or attempts"):
            report_data.check_runs([first, second])

    def test_local_runs_must_measure_the_same_source_changes(self):
        sources = {"tracked_changes": {"sha256": "f" * 64}, "untracked_sources": {"suite.py": "9" * 64}}
        manifest = {"version": suite.VERSION, "commit": "c" * 40, "dirty": True, "workflow": None, "attempt": None,
                    "sources": sources, "host": {"cpu_model": "Apple M1 Max"}}
        runs = [{"name": "GCC", "manifest": manifest}, {"name": "Clang", "manifest": deepcopy(manifest)}]
        report_data.check_runs(runs)

        with patch.dict(sources["tracked_changes"], sha256="0" * 64):
            with self.assertRaisesRegex(ValueError, "source changes"):
                report_data.check_runs(runs)

        with patch.dict(sources["untracked_sources"], {"suite.py": "8" * 64}):
            with self.assertRaisesRegex(ValueError, "source changes"):
                report_data.check_runs(runs)

    def test_output_differences_require_a_reference(self):
        identity = "f64", "abs_ordinary", suite.DEFAULT

        with patch("suite_accuracy.checked_dump", side_effect=[({}, {identity: ["a"]}), ({}, {identity: ["b"]})]):
            with self.assertRaisesRegex(ValueError, "changed outputs"):
                suite_accuracy.collect({suite.DEFAULT: Path("ccm_benchmark_standard")}, self.registration, self.root)

    def test_independent_batch_and_chain_oracles(self):
        inputs = np.array([.5, 1.5, 2.5, -.5], dtype="<f4")
        dataset = {"precision": "f32", "workload": "round_f32_shuffled", "operation": "round", "symbol": "ccm::round",
                   "channels": ["value"], "arity": 1, "count": len(inputs), "inputs": "inputs.bin", "input_types": ["f32"],
                   "output_types": ["f32"], "output_planes": {"platform": ["round.bin"]}}
        rows = [dict(dataset, variant="platform", measurement=mode, batch_size=len(inputs), input_sha256=sha256(inputs).hexdigest())
                for mode in report_data.MODES]

        def emit(command, **kwargs):
            _, action, folder = command
            folder.mkdir()
            values = np.rint(inputs) if action == "--dump" else np.array([1, 2, 3, -1], dtype="<f4")
            inputs.tofile(folder / "inputs.bin")
            values.tofile(folder / "round.bin")
            environment.write_json(folder / "manifest.json", {"rounding": "nearest", "ftz": False, "daz": False, "datasets": [dataset]})

        with patch("suite_accuracy.subprocess.run", side_effect=emit) as execution:
            comparisons = suite_accuracy.collect({"platform": Path("ccm_benchmark_platform")}, {"platform": {"cases": rows}}, self.root)
            self.assertEqual(execution.call_count, 4)

        batch, chain = [suite_accuracy.quality_for(comparisons, row) for row in rows]
        self.assertEqual(batch["class"], "over 1 ULP")
        self.assertEqual(chain["class"], "exact")
        self.assertEqual(batch["different_outputs"], 3)
        self.assertEqual(chain["different_outputs"], 3)
        evidence = json.loads((self.root / "accuracy.json").read_bytes())
        entry, = json.loads((self.root / "checksums.json").read_bytes())
        key = "f32", "round_f32_shuffled", "throughput", "platform"
        args = self.root, evidence, {key: rows[0]}, {key: entry}
        suite_accuracy.verify_paths(*args)

        with patch.dict(entry, latency_outputs=entry["outputs"]):
            with self.assertRaisesRegex(ValueError, "path checksum"):
                suite_accuracy.verify_paths(*args)

        with patch.dict(evidence, path_checks=[]):
            with self.assertRaisesRegex(ValueError, "Path evidence"):
                suite_accuracy.verify_paths(*args)

        with patch.dict(rows[0], channels=["value", "other"]):
            with patch.dict(entry, outputs=entry["outputs"] * 2, latency_outputs=entry["latency_outputs"] * 2):
                with self.assertRaisesRegex(ValueError, "Incomplete path"):
                    suite_accuracy.verify_paths(*args)

        with patch.dict(rows[0], operation="floor"):
            with patch("suite_accuracy.subprocess.run", side_effect=emit), self.assertRaisesRegex(ValueError, "timing inputs"):
                suite_accuracy.collect({"platform": Path("ccm_benchmark_platform")}, {"platform": {"cases": rows}}, self.root)

        root = self.root / "path-checks"

        with patch("suite_accuracy.report_accuracy.read_planes", return_value=((inputs,), "")):
            with self.assertRaisesRegex(ValueError, "Identical outputs"):
                suite_accuracy.check_paths(root)

    def test_unstable_results_stop_the_campaign(self):
        row = self.registration[suite.DEFAULT]["cases"][0]
        key = row["precision"], row["workload"], row["variant"]
        batch = ({"datasets": [row]}, {key: ["a"]})
        chain = ({}, {key: ["b"]})

        for repeats in ([chain], [batch, batch]):
            with patch("suite_accuracy.checked_dump", side_effect=[batch, chain, *repeats]):
                with self.assertRaisesRegex(ValueError, "Unstable"):
                    suite_accuracy.collect({suite.DEFAULT: Path("ccm_benchmark_standard")}, self.registration, self.root)


class NavigationTests(unittest.TestCase):
    def test_library_versions_use_the_build_and_registered_symbols(self):
        settings = {"CCMATH_BENCH_CORE_MATH_REVISION": "1.2.0", "CCMATH_BENCH_MUSL_REVISION": "1.2.5",
                    "CCMATH_BENCH_LLVM_LIBC_REVISION": "20.1.2", "CCMATH_BENCH_ARM_LIBM_REVISION": "a" * 40}
        providers = ["glibc_libm", "llvm_libc", "musl", "arm_libm", "core_math"]
        build = {"settings": settings, "references": {key: {"sha256": "e" * 64} for key in providers}}
        cases = [{"variant": key, "source_symbol": symbol} for key in providers for symbol in ("exp", "exp", "expf")]
        args = build, {"runtime_library": "glibc 2.39"}, {suite.DEFAULT: {"cases": cases}}
        records = report_data.library_info(*args)

        for key, label in zip(providers, ("glibc 2.39", "20.1.2", "1.2.5", "a" * 12, "core-math-sys 1.2.0"), strict=True):
            self.assertEqual(records[key], {"version": label, "symbols": 2, "sha256": "e" * 64})

        settings["CCM_BENCH_LLVM_LIBC"] = "libcustom.so"
        settings["FETCHCONTENT_SOURCE_DIR_CCM_BENCH_CORE_MATH_SOURCE"] = "local"

        for key in ("llvm_libc", "core_math"):
            self.assertEqual(report_data.library_info(*args)[key]["version"], "Local override")

    def test_chart_panels_preserve_all_available_libraries_and_the_baseline(self):
        libraries = ["glibc_libm", "llvm_libc", "musl", "core_math", "arm_libm", "amd_libm", "intel_libm", "openlibm"]

        for count in range(len(libraries) + 1):
            keys = [*report_data.COMPARISONS, *libraries[:count]]
            panels = list(pdf_report.chart_panels({"exp": dict.fromkeys([*keys, suite.POINTER])}))
            self.assertCountEqual([key for _, providers in panels for key in providers[1:]], keys[1:])

            for _, providers in panels:
                self.assertEqual({suite.baseline_for(key) for key in providers}, {providers[0]})
                self.assertLessEqual(len(providers), 7)

            self.assertEqual(len(panels), 1 + (count > 0) + (count > 6))

    def test_cover_links_each_library_to_its_first_chart(self):
        keys = ["glibc_libm", "llvm_libc", "arm_libm", "musl", "core_math"]
        measurements = dict.fromkeys([*report_data.COMPARISONS, suite.POINTER, *keys, "openlibm"])
        run = {"sections": {}, "manifest": {"long_double": {"mant_dig": 113}}}

        with (patch("pdf_report.Canvas") as pdf,
              patch("pdf_report.display_rows", return_value=[("f64", "sin", "ordinary", measurements)]),
              patch("pdf_report.page"), patch("pdf_report.chart_grid"), patch("pdf_report.text"), patch("pdf_report.link")):
            pdf.getPageNumber.side_effect = [5, 11]
            pdf_report.paired_chart(pdf, run)

        self.assertEqual(run["library_pages"], dict.fromkeys([*keys, "openlibm"], 6))

    def test_timing_and_accuracy_markers(self):
        batch = {"ns": [3, 2, 4], "speedup": [1.2, 1.01, 1.5]}
        chain = {"ns": [9, 8, 12], "speedup": [0.6, 0.5, 0.99]}
        pair = pdf_report.duration_pair({"throughput": batch, "latency": chain})
        self.assertEqual([value.tone for value in pair], ["faster", "slower"])
        self.assertEqual([value.delta for value in pair], ["+20%", "−40%"])
        self.assertEqual(pdf_report.row_lines([pair]), 2)
        self.assertEqual(pdf_report.reading(dict(batch, variant=suite.DEFAULT, speedup=[1, 1, 1])), "3.00")
        self.assertEqual(pdf_report.comparison(batch["speedup"]).value, "+20%  [+1%, +50%]")
        neutral = pdf_report.reading(dict(batch, speedup=[1.05, 0.92, 1.15]))
        self.assertEqual((neutral.delta, neutral.tone), ("+5%", ""))
        self.assertEqual(report_data.speed_change(0.9998), "0%")
        self.assertEqual(report_data.speed_change(0.0001), "≈−100%")
        self.assertEqual(report_data.speed_change(2.376), "+137.6%")
        self.assertEqual(pdf_report.duration_pair({"throughput": batch})[1], pdf_report.ABSENT)
        self.assertEqual(pdf_report.comparison(batch["speedup"]).tone, "faster")
        self.assertEqual(pdf_report.comparison(chain["speedup"]).tone, "slower")

        for lower, upper in [(0.9, 1.1), (1, 1.2), (0.8, 1), (1.0002, 1.01), (0.98, 0.9998)]:
            self.assertIsInstance(pdf_report.comparison([(lower + upper) / 2, lower, upper]), str)

        self.assertEqual(pdf_report.ulps(1), "1")
        self.assertEqual(pdf_report.ulps(2).tone, "warning")
        self.assertEqual(pdf_report.mismatches(0), "0")
        self.assertEqual(pdf_report.mismatches(1).tone, "warning")

    def test_scale_fits_the_interval_with_four_equal_steps(self):
        for limit in (0.053, 0.54, 1, 3.3, 7.6, 18, 186.9, 1234.2, 123456.5):
            ticks = report_data.scale_ticks(limit)
            self.assertEqual(len(ticks), 5)
            self.assertEqual(ticks[0], 0)
            self.assertGreaterEqual(ticks[-1], limit)
            self.assertLess(ticks[-1], limit * 1.4)
            np.testing.assert_allclose(np.diff(ticks), ticks[1])

    def test_identity_chain_preserves_the_selected_units(self):
        host = {"cpu_model": "M1 Max"}
        manifest = dict(host=host, started="2026-12-20", commit="a" * 40, dirty=False, runner="local", workflow=None,
                        runtime_library="Apple libSystem", flags=[], long_double={"mant_dig": 53}, configuration={"blocks": 12})
        latency = {"ns": [4, 3, 5], "counters": {}}
        control = {suite.DEFAULT: {"throughput": {"family": "control"}, "latency": latency}}
        run = {"name": "macOS arm64", "manifest": manifest, "groups": {("f64", "identity_f64", "ordinary"): control}}
        self.assertEqual(report_data.snapshot(run)["identity"], {"f64": 4})
        self.assertEqual(report_data.snapshot(run)["identityCycles"], {})
        latency["counters"]["cycles"] = 12.5
        self.assertEqual(report_data.snapshot(run)["identityCycles"], {"f64": 12.5})

    def test_call_tables_accept_every_standard_overload(self):
        groups = {}

        for family in load_families().values():
            for kernel in mode_rows(family, "platform"):
                if kernel.get("latency") or constant_result(kernel):
                    continue

                row = dict(kernel, input_types=kernel["inputs"], output_types=kernel["outputs"], targets=[], instructions=[])
                groups[kernel["precision"], kernel["name"], "ordinary"] = {
                    "platform": {"throughput": row}, suite.DEFAULT: {"throughput": row}}

        run = {"manifest": {"standard_library": "libc++", "runtime_library": "Apple libSystem"},
               "groups": groups, "sections": {}, "standard_pages": {}}

        with patch("pdf_report.table") as table, patch("pdf_report.Canvas") as canvas:
            pdf_report.standard_calls(canvas, run)

        calls = [row for call in table.call_args_list for row in call.args[6]]
        self.assertEqual(len(calls), len(groups))
        args = {(row[0], row[1]) for row in calls}
        self.assertIn(("llabs", "long long"), args)
        self.assertIn(("frexp", "double, int&"), args)
        self.assertIn(("frexp", "double, int*"), args)
        self.assertIn(("nan", "const char*"), args)

    def test_svg_tooltip_leaves_bar_rendering_unchanged(self):
        from matplotlib.figure import Figure
        from svg_tooltip import SVGTooltip

        fig = Figure()
        bar = fig.subplots().bar(0, 1)[0]
        original = BytesIO()
        fig.savefig(original, format="png")

        title = "sin / A & B <C> / 1 ns"
        bar.set_path_effects([SVGTooltip(title)])
        svg = BytesIO()
        fig.savefig(svg, format="svg")
        self.assertEqual(ElementTree.fromstring(svg.getvalue()).findtext(".//{*}g/{*}title"), title)

        raster = BytesIO()
        fig.savefig(raster, format="png")
        self.assertEqual(raster.getvalue(), original.getvalue())

    def test_front_page_chart_shows_both_measurements(self):
        timings = {"throughput": [1.25, 1.2, 1.3, 1, 1, 1], "latency": [3.5, 3.4, 3.6, 1, 1, 1]}
        series = {"f64": {"ordinary": {"sin": {key: timings for key in (*report_data.COMPARISONS, suite.POINTER, "glibc_libm")}}}}
        view = {"runs": [{"name": "Linux x64, GCC", "cpu": "Xeon", "runtime": "glibc", "series": series, "standardLibrary": "libstdc++ 13 (20240904)",
                          "date": "2026-12-19", "blocks": 12, "commit": "a" * 40, "dirty": False}]}

        with TemporaryDirectory() as scratch:
            chart = Path(scratch) / "comparison.svg"
            report_data.preview(chart, view)
            elements = ElementTree.parse(chart).getroot()
            bars = {group.get("id"): group for group in elements.iterfind(".//{*}g") if group.get("id", "").startswith("bar-")}
            self.assertEqual(len(bars), 12)
            self.assertEqual(len(elements.findall(".//{*}pattern")), 5)
            self.assertEqual(bars["bar-throughput-sin-ccmath_public"].findtext("{*}title"), "sin / CCMath default / 1.25 ns")
            self.assertEqual(bars["bar-latency-sin-ccmath_pointer"].findtext("{*}title"), "sin / CCMath (indirect call) / 3.5 ns")

            for bar in bars.values():
                self.assertEqual(len(bar.findall("{*}title")), 1)
                self.assertIsNotNone(bar.find("{*}path"))

            labels = [node.text for node in elements.findall(".//{*}text")]
            self.assertIn("libstdc++ 13", labels)
            self.assertIn("CCMath (indirect call)", labels)
            self.assertEqual(sum("GNU libm" in label and "CCMath" in label for label in labels), 1)
            self.assertEqual(labels.count("0"), 2)
            self.assertEqual(sum("ns/call" in label for label in labels), 1)
            self.assertEqual(labels.count("Lower is faster"), 1)

            platform = dict(timings, call="std::sin(x)", direction={"throughput": "faster", "latency": "slower"},
                            throughput=[1.0, 0.9, 1.1, 1.25, 1.1, 1.3], latency=[7, 6.7, 7.3, 0.5, 0.4, 0.6],
                            accuracy=[0, 2, 0, 0, "over 1 ULP"])
            series["f64"]["ordinary"]["sin"]["platform"] = platform
            report_data.preview(chart, view)
            self.assertNotIn("std::sin", chart.read_text())
            elements = ElementTree.parse(chart).getroot()
            self.assertEqual(elements.findtext(".//{*}g[@id='bar-throughput-sin-platform']/{*}title"), "sin / libstdc++ 13 / 1 ns / +25%")
            self.assertEqual(elements.findtext(".//{*}g[@id='bar-latency-sin-platform']/{*}title"), "sin / libstdc++ 13 / 7 ns / −50%")
            self.assertIn("Sampled error above 1 ULP", chart.read_text())
            self.assertEqual(pdf_report.library_label({"manifest": {"standard_library": "libc++ 220106"}}, "platform"), "libc++ 220106")

            series["f64"]["ordinary"]["sin"] = {suite.DEFAULT: timings, "platform": platform}
            report_data.preview(chart, view)
            self.assertNotIn("indirect call", chart.read_text())
            self.assertIn("relative to CCMath default", chart.read_text())

    def test_pages_preserve_comparison_groups(self):
        rows = ["a"] * 7 + ["b"] * 5 + ["c"] * 4
        self.assertEqual(list(pdf_report.chunks(rows, 10, str)), [rows[:7], rows[7:]])

        wrapped = [["cos", ["cos@plt"]], ["hypot", ["hypot@plt"]], ["hypot", ["__addtf3@plt,", "__multf3@plt"]]]
        self.assertEqual(list(pdf_report.chunks(wrapped, 3, lambda row: row[0])), [wrapped[:1], wrapped[1:]])

        with self.assertRaisesRegex(ValueError, "hypot"):
            list(pdf_report.chunks(wrapped, 2, lambda row: row[0]))

        pages = list(pdf_report.chunks(wrapped, 2, lambda row: row[0], split_overloads=True))
        self.assertEqual(pages, [[row] for row in wrapped])

    def test_function_index_keeps_four_digit_section_links(self):
        names = ["Build", "Runners", "Throughput", "Latency", "Accuracy", "Output differences", "SIMD packs",
                 "Runtime SIMD", "Speed and accuracy", "Input order", "Difficult inputs", "Applications", "Input sets",
                 "Second draw", "Libraries", "History", "Overloads", "C++ calls", "Compilation", "Code", "Counters"]
        sections = dict(zip(names, range(2017, 2017 + len(names))))
        run = {"index": "index0", "sections": sections}

        def draw(pdf, runs):
            with patch.object(pdf, "drawString") as labels, patch.object(pdf, "linkRect") as links:
                pdf_report.function_index(pdf, run, {})

            self.assertEqual([call.args[2] for call in labels.call_args_list], [f"{k}  {n}" for k, n in sections.items()])
            right = {}

            for call, number in zip(links.call_args_list, sections.values(), strict=True):
                self.assertEqual(call.args[1], f"p{number}")
                x, y, end, _ = call.args[2]
                self.assertGreaterEqual(x, right.get(y, pdf_report.LEFT))
                self.assertLessEqual(end, pdf_report.RIGHT)
                right[y] = end

        with TemporaryDirectory() as folder, patch("pdf_report.document", draw), patch("pdf_report.page"):
            pdf_report.render([run], Path(folder) / "index.pdf")

    def test_linked_names_preserve_c_symbols_and_shorten_recognized_cpp_names(self):
        for symbol, label in (
                ("??$_Common_lerp@N@std@@YANNNN@Z", "_Common_lerp"),
                ("?exp2_double_impl@impl@_internal@ccm@@YANN@Z", "exp2_double_impl"),
                ("_ZN3ccm9_internal3gen10remquo_genIdTnNSt9enable_ifIXntsr3stdE13is_integral_vIT_EEbE4typeELb1EEES4_S4_S4_Pi", "remquo_gen"),
                ("sin@plt", "sin@plt"), ("__imp_roundf", "__imp_roundf"), ("_ZN3ccm42bad", "_ZN3ccm42bad"),
                ("_ZN3ccm3%abI", "_ZN3ccm3%abI"), ("??0vector@std@@", "??0vector@std@@")):
            self.assertEqual(report_data.target_label(symbol), label)
            self.assertEqual(pdf_report.call_targets([symbol]), label)

    def test_family_index_links_each_page_number_once(self):
        run = {"pages": {"cos": 45, "sin": 47}}
        rows = [["cos", "double"], ["cos", "float"], ["sin", "double"]]

        with (patch("pdf_report.Canvas") as pdf, patch("pdf_report.page"), patch("pdf_report.text") as text,
              patch("pdf_report.line"), patch("pdf_report.fill")):
            pdf.getPageNumber.return_value = 39
            pdf_report.table(pdf, run, "Trigonometry", "", ["Function", "Type"], [90, 100], rows,
                             labels=2, index=True, group=lambda row: row[0])

        self.assertEqual([call.args[1] for call in pdf.linkRect.call_args_list], ["p45", "p47"])
        self.assertEqual([call.args[3] for call in text.call_args_list if isinstance(call.args[3], int)], [45, 47])
        positions = {call.args[1] for call in text.call_args_list if call.args[3] in ("Type", "double", "float")}
        self.assertEqual(len(positions), 1)

    def test_input_notes_follow_the_rows_on_each_page(self):
        run = {"pages": {}, "standard_pages": {}, "inputs": {"sin_hard": {"focus": "large angles"}}}
        batch = {"variant": suite.DEFAULT, "ns": [2], "speedup": [1, 1, 1], "calls_per_second": 5e8,
                 "accuracy": None, "workload": "sin_hard"}
        providers = {suite.DEFAULT: {"throughput": batch, "latency": batch}}

        with patch("pdf_report.table") as table, patch("pdf_report.Canvas") as pdf:
            pdf_report.performance(pdf, run, "sin", {("f64", "ordinary"): providers, ("f64", "hard"): providers})

        notes = table.call_args.kwargs["note"]
        rows = table.call_args.args[6]
        self.assertEqual(notes(rows[:1]), "")
        self.assertEqual(notes(rows[1:]), "Hard (large angles)")

    def test_pdf_keeps_large_times_and_binary128_calls_in_full(self):
        opaque = "unrecognized_" + "linked_symbol_" * 6
        targets = [f"__{op}tf3@plt" for op in ("add", "sub", "mul", "div")] + ["__extenddftf2@plt", "__netf2@plt", "sqrtl@plt", opaque]
        batch = {"symbol": "ccm::hypot", "case_id": "hypot3_ld", "family": "power", "input_types": ["ld"] * 3,
                 "output_types": ["ld"], "targets": targets, "instructions": []}
        run = {"manifest": {"standard_library": "libstdc++ 13", "runtime_library": "glibc 2.39"}, "sections": {},
               "standard_pages": {}, "groups": {("ld", "hypot3_ld", "ordinary"): {
                   "platform": {"throughput": batch}, suite.DEFAULT: {"throughput": dict(batch, targets=[], instructions=["fsqrt"])}}}}
        cell = pdf_report.reading({"ns": [14852], "speedup": [0.15, 0.13, 0.17]})
        interval = pdf_report.comparison([117.853, 117.711, 118.409])
        self.assertEqual(pdf_report.row_lines([interval]), 2)
        drawn = []

        def draw(pdf, runs):
            with patch.object(pdf, "drawString") as left, patch.object(pdf, "drawRightString") as right:
                pdf_report.standard_calls(pdf, run)
                pdf_report.number_cell(pdf, 0, 20, 37, 27, cell)
                pdf_report.number_cell(pdf, 0, 60, 122, 27, interval)
                drawn.extend(call.args[2] for call in left.call_args_list + right.call_args_list)

        with TemporaryDirectory() as folder, patch("pdf_report.document", draw), patch("pdf_report.page"):
            pdf_report.render([run], Path(folder) / "large.pdf")

        self.assertNotIn("…", "".join(drawn))
        self.assertIn("14852", drawn)
        self.assertIn("CCMath / fsqrt", drawn)
        self.assertIn("−85%", drawn)
        self.assertIn("+11685.3%", drawn)
        self.assertIn("[+11671.1%, +11740.9%]", drawn)
        self.assertEqual(pdf_report.fmt(0.000024), "2.4e-5")
        self.assertEqual(pdf_report.fmt(234567), "2.3e5")

        for target in targets:
            self.assertIn(target, "".join(drawn))

    def test_library_colors_are_shared_and_distinct(self):
        self.assertEqual(report_data.PALETTE.keys(), report_data.PROVIDERS.keys())

        for column in (0, 1):
            self.assertEqual(len({style[column] for style in report_data.PALETTE.values()}), len(report_data.PROVIDERS))

        self.assertEqual(len({style[2] for style in list(report_data.PALETTE.values())[:5]}), 5)


if __name__ == "__main__":
    unittest.main()
