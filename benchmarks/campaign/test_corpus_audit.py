from fractions import Fraction
import hashlib
import random
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import numpy as np

from corpus_audit import classifications, inspect_inputs
import pdf_report
from prepare_corpus import encode, encode_samples, ordinary, ordinary_seed
from report_data import checked_inputs
from suite_inputs import boundary, classified, stratified, stress_samples
from suite_kernels import applications


FORMATS = (("f32", 24, 128, 4), ("f64", 53, 1024, 8), ("ld", 64, 16384, 10), ("ld", 113, 16384, 16))


class CorpusTests(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.directory = Path(directory.name)
        self.corpus = {"wire_bytes": {"f32": 4, "f64": 8}, "datasets": []}

    def add(self, name, inputs, raw, count, seed=0):
        path = self.directory / (name + ".bin")
        path.write_bytes(raw)
        row = {"precision": inputs[0], "input_types": inputs, "profile": name, "binary_file": path.name,
               "binary_sha256": hashlib.sha256(raw).hexdigest(), "n": count, "seed": seed}
        self.corpus["datasets"].append(row)

        return row

    def audit(self):
        return inspect_inputs(self.directory, self.corpus)

    def test_classes_and_exponent_strata_on_wire(self):
        for typ, digits, limit, width in FORMATS:
            with self.subTest(digits=digits):
                self.corpus["datasets"].clear()
                self.corpus["wire_bytes"][typ] = width
                self.corpus["long_double"] = {"mant_dig": digits}
                values = list(stratified("log", digits, limit, 256, random.Random(12)))
                raw, n = encode_samples({"inputs": [typ]}, self.corpus, values)
                self.add(f"log{digits}_stratified", [typ], raw, n)
                counts, exponents, last = classifications(np.frombuffer(raw, np.uint8).reshape(n, width))
                self.assertEqual((counts["normal"], min(exponents), max(exponents)), (n, 1, last))
                self.assertEqual(len(set(exponents)), min(last, n))
                samples = list(classified(2, digits, limit, 256, random.Random(36)))
                raw, n = encode_samples({"inputs": [typ] * 2}, self.corpus, samples)
                self.add(f"comparison{digits}_classes", [typ] * 2, raw, n)

                self.assertEqual(self.audit()[f"comparison{digits}_classes"]["operands"],
                                 {"normal": 384, "zero": 32, "subnormal": 32, "infinite": 32, "nan": 32})

        with self.assertRaisesRegex(ValueError, "Noncanonical"):
            classifications(np.array([[0] * 7 + [128, 0, 0]], dtype=np.uint8))

    def test_near_quotients_survive_target_rounding(self):
        for typ, digits, limit, width in FORMATS:
            for operation in ("fmod", "remainder", "remquo"):
                self.corpus["wire_bytes"][typ] = width
                self.corpus["long_double"] = {"mant_dig": digits}
                triplet = [boundary(operation, digits, limit, i, random.Random(44)) for i in range(3)]
                ratios = [abs(x / y) for x, y in triplet]
                self.assertEqual(ratios[1] % 1, 0 if operation == "fmod" else Fraction(1, 2))
                self.assertTrue(ratios[0] < ratios[1] < ratios[2])
                words = [int.from_bytes(encode(abs(x), typ, self.corpus), "little") for x, _ in triplet]
                self.assertEqual([words[1] - words[0], words[2] - words[1]], [1, 1])

    def test_correlated_applications_and_matching_control(self):
        for row in applications():
            if row["precision"] != "f64":
                continue

            if row["oracle"] in ("distance_3d", "squared_distance"):
                seed = ordinary_seed(row)
                uniform, count = ordinary(row, self.corpus, random.Random(seed))
                self.add(row["name"] + "_ordinary", row["inputs"], uniform, count, seed)

            profile, seed, _, samples = next(stress_samples(row, self.corpus, 128))
            values = list(samples)
            self.assertEqual(profile, "structured")
            self.assertEqual(values, list(next(stress_samples(row, self.corpus, 128))[3]))
            self.assertEqual(len(set(values)), 128)
            raw, n = encode_samples(row, self.corpus, values)
            self.add(row["name"] + "_structured", row["inputs"], raw, n, seed)

        self.assertEqual(len(self.audit()), 8)
        squared = next(r for r in self.corpus["datasets"] if "squared" in r["profile"])
        squared["binary_file"] = "other-points.bin"
        replaced = bytes(squared["n"] * 8 * 6)
        (self.directory / squared["binary_file"]).write_bytes(replaced)
        squared["binary_sha256"] = hashlib.sha256(replaced).hexdigest()

        with self.assertRaisesRegex(ValueError, "control inputs"):
            self.audit()

    def test_shuffling_preserves_pairs_and_signed_zero(self):
        x = np.array([0., -0., 1., 1.], dtype="<f8")
        y = np.array([2., 3., 4., 4.], dtype="<f8")
        self.add("pow_grouped", ["f64"] * 2, x.tobytes() + y.tobytes(), 4)
        self.add("pow_shuffled", ["f64"] * 2, x[::-1].tobytes() + y[::-1].tobytes(), 4)
        self.assertEqual(self.audit()["pow_shuffled"]["distinct"], 3)

        for raw in (x.tobytes() + y.tobytes(), x.tobytes() + y[::-1].tobytes(), abs(x).tobytes() + y.tobytes()):
            self.corpus["datasets"].pop()
            self.add("pow_shuffled", ["f64"] * 2, raw, 4)

            with self.assertRaisesRegex(ValueError, "different order"):
                self.audit()

    def test_second_draw_excludes_reordered_or_collapsed_inputs(self):
        first = np.arange(100, dtype="<f8")
        self.add("sin_ordinary", ["f64"], first.tobytes(), 100)

        for values, seed in ((first[::-1], 1), (first + 1, 0), (first * 0, 1)):
            self.add("sin_holdout", ["f64"], values.tobytes(), 100, seed)

            with self.assertRaisesRegex(ValueError, "independent"):
                self.audit()

            self.corpus["datasets"].pop()

    def test_rejects_invalid_inputs(self):
        for name, values, message in (
                ("sin_repeated", [1, 2], "Repeated input"),
                ("sin_ordinary", [1, np.inf], "non-finite"),
                ("log_stratified", [1, 16], "exponent strata"),
                ("isnan_classes", [1] * 8, "Unbalanced"),
                ("sin_holdout", [1], "operand widths"),
                ("sin_holdout", [1, 2, 3], "operand widths")):
            self.add(name, ["f64"], np.array(values, dtype="<f8").tobytes(), 2 if name == "sin_holdout" else len(values))

            with self.assertRaisesRegex(ValueError, message):
                self.audit()

            self.corpus["datasets"].pop()

        sample = self.add("cos_ordinary", ["f64"], bytes(32), 4)
        self.corpus["datasets"].append(sample)

        with self.assertRaisesRegex(ValueError, "Duplicate"):
            self.audit()

        sample["binary_sha256"] = "0" * 64

        with self.assertRaisesRegex(ValueError, "digest"):
            self.audit()

    def test_audit_is_bound_to_timed_bytes(self):
        entry = self.add("sin_repeated", ["f64"], bytes(32), 4)
        row = {"workload": "sin_repeated", "input_sha256": entry["binary_sha256"], "batch_size": 4,
               "profile": "repeated", "case_id": "sin", "precision": "f64"}
        self.assertEqual(checked_inputs(self.audit(), [row])["sin_repeated"]["distinct"], 1)

        with self.assertRaisesRegex(ValueError, "cover"):
            checked_inputs(self.audit(), [])

        with self.assertRaisesRegex(ValueError, "disagrees"):
            checked_inputs(self.audit(), [dict(row, batch_size=3)])

    def test_second_draw_directions(self):
        run = {"groups": {}}

        for index, pair in enumerate(((1.5, 2), (0.9, 0.8), (0.8, 1.2), (1, 1.3), (1.1, 1))):
            for profile, ratio in zip(("ordinary", "holdout"), pair):
                case = {"platform": {"throughput": {"speedup": [ratio] * 3}}}
                run["groups"]["f64", str(index), profile] = case

        self.assertEqual(pdf_report.draw_counts(run, "platform", "throughput"), (1, 1, 1, 2))
        self.assertFalse(any(pdf_report.draw_counts(run, "platform", "latency")))
