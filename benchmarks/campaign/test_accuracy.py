import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest

from accuracy import FORMATS, expected_coverage, operation_for, optional_zero_signs, reference_values, summarize, typed_reference, validate
from accuracy_types import IntegerFormat, wire_format


class ReferenceTest(unittest.TestCase):
    def test_integer_input_neighbors_use_output_precision(self):
        fmt = FORMATS["f64"]
        integer = IntegerFormat(4, True)

        for operation, operands, expected in (("nextup", [15], 0x402e000000000001), ("nextdown", [-8], 0xc020000000000001),
                                              ("nexttoward", [15, 19], 0x402e000000000001), ("nextafter", [-8, -12], 0xc020000000000001)):
            with self.subTest(operation=operation):
                actual, _ = typed_reference(operation, [[x] for x in operands], [integer] * len(operands), [fmt], {})
                self.assertEqual(actual, [[expected]])

    def test_extended_formats_preserve_excess_precision_and_subnormal_steps(self):
        for name in ("f80", "f128"):
            fmt = FORMATS[name]

            with self.subTest(precision=name):
                one = fmt.bits(1)
                tiny = fmt.bits(fmt.value(1))
                minimum = (1 << (fmt.fraction_bits + fmt.explicit_bit)) | (1 << fmt.fraction_bits if fmt.explicit_bit else 0)

                for word in [0, fmt.sign, 1, fmt.sign | 1, one - 2, one + 1, one + 17, minimum, fmt.sign | minimum]:
                    if fmt.explicit_bit and word == one - 2:
                        word -= 1 << fmt.fraction_bits

                    self.assertEqual(fmt.bits(fmt.value(word)), word)

                self.assertEqual(tiny, 1)
                self.assertEqual(fmt.rank(minimum) - fmt.rank((1 << fmt.fraction_bits) - 1), 1)
                actual, _ = reference_values(fmt, "nextup", [[one + 1]])
                self.assertEqual(actual, [one + 2])

    def test_multi_output_and_integer_rounding_policies(self):
        fmt = FORMATS["f64"]
        integer = IntegerFormat(4, True)

        for operation, operands, outputs, expected in (
            ("frexp", [12.0], [fmt, integer], [fmt.bits(0.75), 4]),
            ("frexp", [math.inf], [fmt, integer], [fmt.bits(math.inf), None]),
            ("modf", [-0.25], [fmt, fmt], [fmt.bits(-0.25), fmt.sign]),
            ("remquo", [-3.5, 1.0], [fmt, integer], [fmt.bits(0.5), -4]),
            ("rint", [2.5], [fmt], [fmt.bits(2.0)]), ("round", [2.5], [fmt], [fmt.bits(3)]),
            ("lround", [math.inf], [integer], [None]), ("lround", [2.0**31], [integer], [None]),
            ("hypot3", [3, 4, 12], [fmt], [fmt.bits(13)]),
            ("lerp", [-1, 5, 0.5], [fmt], [fmt.bits(2)]),
        ):
            with self.subTest(operation=operation, operands=operands):
                result, _ = typed_reference(operation, [[fmt.bits(x)] for x in operands], [fmt] * len(operands), outputs, {})
                self.assertEqual([channel[0] for channel in result], expected)

        wide = IntegerFormat(8, True)
        result, _ = typed_reference("fma", [[2**55], [3], [1]], [wide] * 3, [wide], {})
        self.assertEqual(result, [[3 * 2**55 + 1]])

    def test_classification_and_long_double_wire_formats(self):
        for name in FORMATS:
            fmt = FORMATS[name]
            model = {"long_double": {"mant_dig": fmt.precision, "max_exp": fmt.bias + 1, "wire_bytes": fmt.size}}

            if name != "f32":
                self.assertEqual(wire_format("ld", model), fmt)

            nan = fmt.bits(math.nan) | fmt.sign
            words = [nan, fmt.bits(-math.inf), fmt.sign, 1, fmt.bits(1)]
            constants = {"FP_NAN": 17, "FP_INFINITE": 8, "FP_ZERO": 2, "FP_SUBNORMAL": -8, "FP_NORMAL": 3}

            for op, expected in (("fpclassify", [17, 8, 2, -8, 3]), ("isnormal", [0, 0, 0, 0, 1]),
                                 ("signbit", [1, 1, 1, 0, 0])):
                result, _ = typed_reference(op, [words], [fmt], [IntegerFormat(4, True)], constants)
                self.assertEqual(result, [expected])

        with self.assertRaises(ValueError):
            FORMATS["f80"].value(1 << 64)

    def test_quotient_uses_portable_low_bits_and_defined_sign(self):
        fmt = IntegerFormat(4, True)
        expected = [25, -25, -25, -16, None, 0]
        actual = [1, -1, 1, 0, 7, 8]
        summary = summarize(fmt, expected, actual, [actual], range(len(actual)), quotient=True)
        self.assertEqual(summary["exact"], 3)
        self.assertEqual(summary["integer_mismatches"], 2)
        self.assertEqual(summary["unspecified"], 1)
        self.assertIsNone(summary["max_ulp"])

    def test_pow_at_binary32_and_binary64_limits(self):
        for precision, lower, upper in (("f32", -149, 128), ("f64", -1074, 1024)):
            with self.subTest(precision=precision):
                fmt = FORMATS[precision]
                bases = [2, 2, 2, fmt.value(fmt.sign | 1), -0.0, -0.0, -1, math.nan]
                powers = [lower, lower - 1, upper, 1, 3, -3, 0.5, 0]
                planes = [[fmt.bits(x) for x in bases], [fmt.bits(y) for y in powers]]
                actual, flags = reference_values(fmt, "pow", planes)
                self.assertEqual(actual[:6], [1, 0, fmt.bits(math.inf), fmt.sign | 1, fmt.sign, fmt.bits(-math.inf)])
                self.assertEqual(fmt.category(actual[6]), "nan")
                self.assertEqual(actual[7], fmt.bits(1))
                self.assertEqual(flags, {"overflow": 1, "inexact_underflow": 1, "division_by_zero": 1})

    def test_subnormalization_uses_rounding_direction(self):
        for fmt in FORMATS.values():
            with self.subTest(width=fmt.width):
                half = fmt.bits(0.5)
                below_half = half - 1 - ((1 << fmt.fraction_bits) if fmt.explicit_bit else 0)
                actual, _ = reference_values(fmt, "fma", [[1, 1, 1], [below_half, half, half + 1], [1, 1, 1]])
                self.assertEqual(actual, [1, 2, 2])

    def test_operation_specific_reference(self):
        fmt = FORMATS["f64"]
        ulp = 2.0 ** -52
        cases = [
            ("fma", [1 + ulp, 1 - ulp, -1], -(ulp * ulp)),
            ("fdim", [math.inf, math.inf], 0.0), ("fdim", [0.5, 0.75], 0.0), ("fdim", [2, 0.25], 1.75),
            ("abs", [-0.0], 0.0), ("sqrt", [-0.0], -0.0), ("trunc", [-0.125], -0.0), ("add", [1, -1], 0.0),
            ("logaddexp", [0, 0], 0.693147180559945309417232), ("logaddexp", [-1000, -1000], -999.306852819440054690582768),
            ("logaddexp", [0, -745], 5e-324), ("logaddexp", [-2000, 1], 1.0), ("logaddexp", [-math.inf, -0.0], -0.0),
            ("logaddexp", [math.inf, -math.inf], math.inf), ("logaddexp", [-math.inf, -math.inf], -math.inf),
        ]

        for operation, operands, expected in cases:
            with self.subTest(operation=operation, operands=operands):
                actual, _ = reference_values(fmt, operation, [[fmt.bits(x)] for x in operands])
                self.assertEqual(actual, [fmt.bits(expected)])

        for operation, operands in (("sqrt", [-1]), ("fdim", [math.nan, 2]), ("fdim", [2, math.nan]),
                                    ("logaddexp", [math.inf, math.nan])):
            actual, _ = reference_values(fmt, operation, [[fmt.bits(x)] for x in operands])
            self.assertEqual(fmt.category(actual[0]), "nan")

    def test_distance_excludes_class_and_zero_sign_mismatches(self):
        fmt = FORMATS["f32"]
        one, minus_one = fmt.bits(1), fmt.bits(-1)
        largest_subnormal = (1 << 23) - 1
        wanted = [one, minus_one, fmt.sign, fmt.bits(-math.inf), largest_subnormal, fmt.bits(math.nan)]
        actual = [one + 1, minus_one + 3, 0, fmt.bits(math.inf), largest_subnormal + 1, fmt.bits(math.nan) | 1]
        check = summarize(fmt, wanted, actual, [wanted], range(len(wanted)))
        self.assertEqual(check["exact"], 1)
        self.assertEqual(check["finite_count"], 2)
        self.assertEqual(check["classification_mismatches"], 2)
        self.assertEqual(check["signed_zero_mismatches"], 1)
        self.assertEqual(check["max_ulp"], 3)
        self.assertEqual(check["worst_finite"]["index"], 1)
        self.assertEqual(check["first_class_mismatch"]["index"], 3)
        self.assertEqual(check["first_signed_zero_mismatch"]["index"], 2)

    def test_no_finite_pairs_is_missing_not_zero(self):
        fmt = FORMATS["f64"]
        wanted, actual = [fmt.bits(math.inf)], [fmt.bits(-math.inf)]
        check = summarize(fmt, wanted, actual, [wanted], range(len(wanted)))
        self.assertIsNone(check["max_ulp"])
        self.assertEqual(check["finite_count"], 0)

    def test_noncanonical_x87_output_is_a_class_mismatch_but_input_is_invalid(self):
        fmt = FORMATS["f80"]
        invalid = int("ffff7fffffffffffffff", 16)
        pseudo_denormal = 1 << 63
        one = fmt.bits(1)
        changed = set()
        metrics = summarize(fmt, [one] * 3, [0, invalid, pseudo_denormal], [[one] * 3], range(3), mismatch_indices=changed)
        self.assertEqual(metrics["classification_changes"], {"normal to zero": 1, "normal to noncanonical": 2})
        self.assertEqual(metrics["observed_classes"], {"zero": 1, "noncanonical": 2})
        self.assertEqual(metrics["first_noncanonical_output"], {"index": 1, "input_bits": [fmt.hex(one)],
                         "expected_bits": fmt.hex(one), "observed_bits": "ffff7fffffffffffffff"})
        self.assertEqual(changed, {0, 1, 2})
        self.assertEqual(metrics["finite_count"], 0)
        self.assertIsNone(metrics["max_ulp"])

        for word in (invalid, pseudo_denormal):
            with self.assertRaisesRegex(ValueError, "noncanonical binary80 encoding"):
                reference_values(fmt, "abs", [[word]])

    def test_permitted_zero_signs_are_reported_separately(self):
        fmt = FORMATS["f64"]
        planes = [[0, 0], [fmt.sign, 0]]

        for operation, count in (("fmin", 1), ("fmax", 1), ("min", 0), ("max", 0), ("lerp", 2), ("fmod", 0)):
            with self.subTest(operation=operation):
                permitted = optional_zero_signs(operation, [fmt, fmt], planes, 2)
                metrics = summarize(fmt, [0, 0], [fmt.sign, fmt.sign], planes, range(2), optional_zero_sign=permitted)
                self.assertEqual(metrics["permitted_zero_sign_differences"], count)
                self.assertEqual(metrics["signed_zero_mismatches"], 2 - count)


class CoverageTest(unittest.TestCase):
    def setUp(self):
        self.temp = TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.campaign = Path(self.temp.name)
        self.dump = self.campaign / "validation"
        self.dump.mkdir()
        self.case = {"precision": "f64", "workload": "abs_ordinary", "variant": "std"}
        self.model = {"cases": [self.case]}
        self.hashes = {"inputs": {}, "outputs": {}, "binary_sha256": "f" * 64}
        self.corpus = {"datasets": []}
        self.manifest = {"datasets": [], "rounding": "nearest", "ftz": False, "daz": None}

        for profile, scope, count in (("abs_ordinary", "timed", 4096), ("abs_edges", "edge", 1)):
            inputs = profile + ".inputs.bin"
            out = profile + ".std.outputs.bin"
            self.manifest["datasets"].append({"precision": "f64", "workload": profile, "count": count,
                                               "scope": scope, "inputs": inputs, "outputs": {"std": out}})
            self.write_blob(inputs, struct.pack("<d", -2.0) * count, "inputs")
            self.write_blob(out, struct.pack("<d", 2.0) * count, "outputs")
            self.corpus["datasets"].append({"precision": "f64", "profile": profile, "n": count,
                                            "binary_sha256": self.hashes["inputs"][inputs]})

    def write_blob(self, name, contents, group):
        (self.dump / name).write_bytes(contents)
        self.hashes[group][name] = hashlib.sha256(contents).hexdigest()

    def check(self):
        (self.dump / "manifest.json").write_text(json.dumps(self.manifest))
        self.hashes["dump_manifest_sha256"] = hashlib.sha256((self.dump / "manifest.json").read_bytes()).hexdigest()
        plan = {"binary_sha256": "f" * 64}

        for name, key, value in (("model", "model", self.model), ("corpus", "corpus_manifest", self.corpus),
                                 ("validation-manifest", "validation_manifest", self.hashes)):
            frozen = json.dumps(value).encode()
            (self.campaign / (name + ".json")).write_bytes(frozen)
            plan[key + "_sha256"] = hashlib.sha256(frozen).hexdigest()

        (self.campaign / "plan.json").write_text(json.dumps(plan))

        return validate(self.dump)

    def test_complete_and_numerically_exact_are_independent(self):
        self.write_blob("abs_edges.std.outputs.bin", struct.pack("<d", math.nan), "outputs")
        report = self.check()
        self.assertTrue(report["complete"])
        self.assertEqual(report["rows"][0]["exact"], 4096)
        self.assertEqual(report["rows"][1]["classification_mismatches"], 1)
        self.assertIsNone(report["rows"][1]["max_ulp"])

    def timing_model(self, operation, operand_values, references, output="f64"):
        fields = {"operation": operation, "input_types": ["f64"] * len(operand_values),
                  "output_types": [output], "channels": ["value"]}
        variants = ["ccmath_public", *(name for name, entry in references.items() if "function" in entry)]
        self.model = {"timing_references": list(references), "cases": []}

        for variant in variants:
            case = dict(self.case, name=f"{operation}/{variant}", variant=variant, symbol="ccm::" + operation,
                        workload=operation + "_ordinary", references=references, **fields)

            if variant != "ccmath_public":
                case.update(source_library=references[variant]["library"], source_symbol=references[variant]["function"])

            self.model["cases"].append(case)

        self.hashes["inputs"].clear()
        self.hashes["outputs"].clear()

        for dataset, entry in zip(self.manifest["datasets"], self.corpus["datasets"], strict=True):
            profile = operation + ("_edges" if dataset["scope"] == "edge" else "_ordinary")
            count = dataset["count"]
            dataset.update(workload=profile, inputs=profile + ".bin", outputs={}, **fields)
            contents = b"".join(struct.pack("<d", value) * count for value in operand_values)
            self.write_blob(dataset["inputs"], contents, "inputs")
            entry.update(profile=profile, binary_sha256=self.hashes["inputs"][dataset["inputs"]], **fields)

            for variant in variants:
                filename = f"{profile}.{variant}.outputs.bin"
                dataset["outputs"][variant] = filename
                self.write_blob(filename, struct.pack("<d" if output == "f64" else "<i", 2) * count, "outputs")

    def test_timing_library_outputs_are_independently_checked(self):
        refs = {"mpfr": {"function": "mpfr_abs", "library": "GNU MPFR"},
                "amd_libm": {"function": "amd_fabs", "library": "libalm.so"},
                "openlibm": {"function": "fabs", "library": "libopenlibm.so"}}
        self.timing_model("abs", [-2], refs)
        self.write_blob("abs_ordinary.mpfr.outputs.bin", struct.pack("<d", 3) * 4096, "outputs")

        for variant in ["ccmath_public", *refs]:
            self.write_blob(f"abs_edges.{variant}.outputs.bin", struct.pack("<d", 3), "outputs")

        rows = {(r["scope"], r["variant"]): r for r in self.check()["rows"]}
        self.assertEqual(rows["timed", "ccmath_public"]["all_outputs_exact"], 4096)
        self.assertEqual(rows["timed", "mpfr"]["output_mismatches"], 4096)

        for variant, entry in refs.items():
            self.assertEqual(rows["timed", variant]["source_symbol"], entry["function"])
            self.assertEqual(rows["timed", variant]["source_library"], entry["library"])

        self.assertEqual([rows["edge", v]["output_mismatches"] for v in ["ccmath_public", *refs]], [1] * 4)

        self.manifest["datasets"][0]["operation"] = self.corpus["datasets"][0]["operation"] = "sqrt"

        with self.assertRaisesRegex(ValueError, "registered signature"):
            self.check()

    def test_single_arm_signature_has_an_independent_accuracy_reference(self):
        refs = {lib: {"unavailable": "hypot takes two arguments."} for lib in ("mpfr", "amd_libm", "openlibm")}
        self.timing_model("hypot3", [0, -2, 0], refs)
        self.write_blob("hypot3_edges.ccmath_public.outputs.bin", struct.pack("<d", 3), "outputs")
        rows = self.check()["rows"]
        self.assertEqual([row["all_outputs_exact"] for row in rows], [4096, 0])
        self.assertEqual(rows[1]["output_mismatches"], 1)
        self.assertIn("sum of squares", rows[1]["reference_kind"])

    def test_provider_classification_constants_apply_only_to_that_output(self):
        host = {"FP_INFINITE": 1, "FP_NAN": 0, "FP_NORMAL": 2, "FP_SUBNORMAL": 3, "FP_ZERO": 4}
        provider = {"FP_INFINITE": 1, "FP_NAN": 2, "FP_NORMAL": 4, "FP_SUBNORMAL": 8, "FP_ZERO": 16}
        refs = {"openlibm": {"function": "__fpclassifyd", "library": "libopenlibm.so", "fp_constants": provider}}
        self.timing_model("fpclassify", [-2], refs, "i32")
        self.model["fp_constants"] = self.manifest["fp_constants"] = self.corpus["fp_constants"] = host
        self.write_blob("fpclassify_ordinary.openlibm.outputs.bin", struct.pack("<i", 4) * 4096, "outputs")
        rows = {(r["scope"], r["variant"]): r for r in self.check()["rows"]}

        for variant in ("ccmath_public", "openlibm"):
            self.assertEqual(rows["timed", variant]["all_outputs_exact"], 4096)

        self.assertEqual(rows["edge", "openlibm"]["first_integer_mismatch"]["expected_integer"], 4)
        provider["FP_NAN"] = provider["FP_NORMAL"]

        with self.assertRaisesRegex(ValueError, "classification constants"):
            self.check()

    def test_cli_writes_checksum_and_preserves_existing_outputs(self):
        expected = self.check()
        command = [sys.executable, Path(__file__).with_name("accuracy.py"), self.dump, "--output"]
        output = self.campaign / "accuracy.json"
        checksum = self.campaign / "accuracy.json.sha256"
        subprocess.run([*command, output], check=True, capture_output=True)
        report_bytes = output.read_bytes()
        self.assertEqual(json.loads(report_bytes), expected)
        self.assertEqual(checksum.read_bytes(), (hashlib.sha256(report_bytes).hexdigest() + "\n").encode("ascii"))

        for filename in ("existing.report", "existing.checksum"):
            with self.subTest(filename=filename):
                report = self.campaign / filename
                sidecar = self.campaign / (filename + ".sha256")
                existing, absent = (report, sidecar) if filename.endswith("report") else (sidecar, report)
                existing.write_bytes(b"previous file")
                self.assertNotEqual(subprocess.run([*command, report], capture_output=True).returncode, 0)
                self.assertEqual(existing.read_bytes(), b"previous file")
                self.assertFalse(absent.exists())

    def test_missing_edge_invalidates_campaign(self):
        self.manifest["datasets"].pop()

        with self.assertRaises(ValueError):
            self.check()

    def test_missing_variant_invalidates_campaign(self):
        self.model["cases"].append({**self.case, "variant": "ccmath_public"})

        with self.assertRaises(ValueError):
            self.check()

    def test_changed_corpus_even_with_new_validation_hash_is_rejected(self):
        self.write_blob("abs_edges.inputs.bin", struct.pack("<d", 4.0), "inputs")

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("source corpus", str(error.exception))

    def test_validation_executable_matches_timing_plan(self):
        self.hashes["binary_sha256"] = "a" * 64

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("different binaries", str(error.exception))

    def test_evidence_changed_after_plan_is_rejected(self):
        self.check()
        (self.campaign / "corpus.json").write_text("{}")

        with self.assertRaises(ValueError) as error:
            validate(self.dump)

        self.assertIn("timing plan", str(error.exception))

    def test_dump_kernel_mapping_is_frozen(self):
        self.check()
        self.manifest["datasets"][0]["outputs"]["std"] = "abs_edges.std.outputs.bin"
        (self.dump / "manifest.json").write_text(json.dumps(self.manifest))

        with self.assertRaisesRegex(ValueError, "manifest.json differs"):
            validate(self.dump)

    def test_operation_is_bound_to_frozen_corpus(self):
        self.manifest["datasets"][0].update(operation="sqrt", input_types=["f64"], output_types=["f64"], channels=["value"])

        with self.assertRaisesRegex(ValueError, "operation differs"):
            self.check()

    def test_changed_input_or_output_is_rejected(self):
        for name in ("abs_ordinary.inputs.bin", "abs_ordinary.std.outputs.bin"):
            with self.subTest(name=name):
                path = self.dump / name
                original = path.read_bytes()
                path.write_bytes(original[::-1])

                with self.assertRaises(ValueError) as error:
                    self.check()

                self.assertIn("checksum mismatch", str(error.exception))
                path.write_bytes(original)

    def test_padding_is_excluded(self):
        self.write_blob("abs_edges.std.outputs.bin", struct.pack("<dd", 2.0, 2.0), "outputs")

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("wrong byte count", str(error.exception))

    def test_invalid_mode_is_rejected(self):
        for key, value in (("ftz", True), ("daz", True), ("rounding", "upward")):
            with self.subTest(key=key):
                original = self.manifest[key]
                self.manifest[key] = value

                with self.assertRaises(ValueError):
                    self.check()

                self.manifest[key] = original

    def test_duplicate_registrations_are_rejected(self):
        with self.assertRaises(ValueError):
            expected_coverage([self.case, self.case])

    def test_unknown_operations_are_rejected(self):
        for workload, variant in (("exp_ordinary", "std"), ("ordinary", "multiply_control")):
            with self.assertRaises(ValueError):
                operation_for(workload, variant)

    def test_new_accuracy_reports_exclude_extensions_but_frozen_inventory_stays_intact(self):
        case = self.case | {"symbol": "ccm::ext::abs", "workload": "ext_abs_ordinary"}
        self.assertEqual(set(expected_coverage([case])), {("f64", "ext_abs_ordinary"), ("f64", "ext_abs_edges")})

        for record in (self.case, self.corpus["datasets"][0], self.manifest["datasets"][0]):
            with self.subTest(record=record):
                record["symbol"] = case["symbol"]

                with self.assertRaisesRegex(ValueError, "outside the math benchmark scope"):
                    self.check()

                del record["symbol"]

    def populate_fixed_edges(self, variant="std"):
        self.corpus = {"datasets": []}
        self.hashes["inputs"].clear()
        self.hashes["outputs"].clear()
        self.manifest["datasets"].clear()
        self.model["cases"] = [{"precision": "f32", "workload": p, "variant": variant} for p in ("ordinary", "fixed_3")]

        for profile, x, y in (
            ("ordinary", [1.0] * 4096, [0.5] * 4096),
            ("fixed_3", [1.0] * 4096, [3.0] * 4096),
            ("accuracy_edges", [0.0, -0.0, 0.0], [3.0, 3.0, 1.0]),
            ("fixed_3_edges", [0.0, -0.0], [3.0, 3.0]),
        ):
            count = len(x)
            inputs, outputs = profile + ".inputs.bin", f"{profile}.{variant}.outputs.bin"
            self.write_blob(inputs, struct.pack(f"<{count * 2}f", *x, *y), "inputs")
            self.write_blob(outputs, struct.pack(f"<{count}f", *x), "outputs")
            dataset = {"precision": "f32", "workload": profile, "count": count, "inputs": inputs,
                       "scope": "edge" if profile.endswith("_edges") else "timed", "outputs": {variant: outputs}}
            self.manifest["datasets"].append(dataset)

            if profile == "fixed_3_edges":
                continue

            source = {"precision": "f32", "profile": profile, "n": count, "binary_sha256": self.hashes["inputs"][inputs]}
            self.corpus["datasets"].append(source)

            if profile == "accuracy_edges":
                dataset["categories"] = "f32_accuracy_edges.categories.txt"
                contents = b"odd\nodd\none\n"
                (self.dump / dataset["categories"]).write_bytes(contents)
                source.update(categories_file=dataset["categories"], categories_sha256=hashlib.sha256(contents).hexdigest(),
                              category_counts={"odd": 2, "one": 1})

    def test_fixed_edges_preserve_distinct_signed_zero_bits(self):
        self.populate_fixed_edges()
        report = self.check()
        general = next(row for row in report["rows"] if row["workload"] == "accuracy_edges")
        self.assertEqual(general["by_category"]["odd"]["exact"], 2)
        self.write_blob("fixed_3_edges.inputs.bin", struct.pack("<4f", 0, 0, 3, 3), "inputs")

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("unique base bits", str(error.exception))

    def test_pow_providers_follow_general_and_fixed_edge_cases(self):
        self.populate_fixed_edges("mpfr")
        self.model.update(timing_references=["mpfr"], comparisons_enabled=True)

        for case in self.model["cases"]:
            case.update(source_library="MPFR 4.2", source_symbol="mpfr_pow" if case["workload"] == "ordinary" else "mpfr_pow_ui")

        rows = {r["workload"]: r for r in self.check()["rows"]}
        self.assertEqual(rows["accuracy_edges"]["source_symbol"], "mpfr_pow")
        self.assertEqual(rows["fixed_3_edges"]["source_symbol"], "mpfr_pow_ui")
        del self.model["cases"][1]["source_library"]

        with self.assertRaisesRegex(ValueError, "timing provider"):
            self.check()

        self.model["timing_references"] = ["gcem"]

        with self.assertRaisesRegex(ValueError, "Undeclared"):
            self.check()

        self.model["cases"][0]["variant"] = "arm_libm"

        with self.assertRaisesRegex(ValueError, "Undeclared arm_libm"):
            self.check()

        self.model.update(timing_references=[], comparisons_enabled=False)

        with self.assertRaisesRegex(ValueError, "CCMath-only"):
            self.check()

        self.populate_fixed_edges("ccmath_public")
        self.assertEqual(len(self.check()["rows"]), 4)

    def test_fixed_exponent_matches_kernel_and_categories_match_source(self):
        self.populate_fixed_edges()
        self.write_blob("fixed_3_edges.inputs.bin", struct.pack("<4f", 0, -0.0, 3, 7), "inputs")

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("fixed exponent", str(error.exception))

        (self.dump / "f32_accuracy_edges.categories.txt").write_bytes(b"odd\none\nodd\n")

        with self.assertRaises(ValueError) as error:
            self.check()

        self.assertIn("category checksum", str(error.exception))


if __name__ == "__main__":
    unittest.main()
