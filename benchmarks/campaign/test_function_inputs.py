import hashlib
from pathlib import Path
import sys
import unittest

import numpy as np

from function_inputs import DESCRIPTIONS, WORKLOADS, workloads

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "src" / "standard"))
from registry import CCMATH_PATH_ARITIES


class FunctionInputsTest(unittest.TestCase):
    def test_every_generic_function_except_pow_has_two_panels(self):
        self.assertEqual(set(WORKLOADS), set(CCMATH_PATH_ARITIES) - {"pow"})
        self.assertEqual(set(DESCRIPTIONS), set(WORKLOADS))
        reserved = {"grouped", "shuffled", "mix", "rare", "difficult", "control"}

        for operation, panels in WORKLOADS.items():
            with self.subTest(operation=operation):
                self.assertTrue(DESCRIPTIONS[operation].strip())
                self.assertEqual(tuple(map(len, panels)), (4, 4))
                names, labels = zip(*panels[0], *panels[1])
                self.assertEqual(len(set(names)), 8)
                self.assertEqual(len(set(labels)), 8)
                self.assertTrue(all(key.isascii() and key.isidentifier() for key in names))
                self.assertTrue(reserved.isdisjoint(names))
                self.assertEqual(tuple(workloads(operation)), names)

        with self.assertRaises(ValueError):
            workloads("pow")

    def test_binary64_pairs_are_repeatable_and_shuffle_changes_each_hash(self):
        order = np.random.default_rng(17).permutation(4096)

        for operation in WORKLOADS:
            repeated = workloads(operation)
            digests = set()

            for key, pairs in workloads(operation).items():
                with self.subTest(operation=operation, key=key):
                    self.assertEqual(pairs.shape, (4096, 2))
                    self.assertEqual(pairs.dtype, np.float64)
                    self.assertTrue(pairs.flags.c_contiguous)
                    self.assertTrue(np.isfinite(pairs).all())
                    digest = hashlib.sha256(pairs).digest()
                    self.assertEqual(digest, hashlib.sha256(repeated[key]).digest())
                    self.assertNotEqual(digest, hashlib.sha256(pairs[order]).digest())
                    self.assertNotIn(digest, digests)
                    digests.add(digest)

    def test_inputs_have_finite_outputs_in_the_function_domain(self):
        for operation in WORKLOADS:
            arity = CCMATH_PATH_ARITIES[operation]

            for key, pairs in workloads(operation).items():
                with self.subTest(operation=operation, key=key), np.errstate(all="raise", under="ignore"):
                    if arity == 1:
                        self.assertFalse(pairs[:, 1].view(np.uint64).any())

                    if key == "subnormal":
                        magnitudes = np.abs(pairs[:, :arity])
                        self.assertTrue(((magnitudes > 0) & (magnitudes < np.finfo(float).tiny)).all())

                    if operation == "logb":
                        self.assertTrue((pairs[:, 0] != 0).all())
                    else:
                        values = getattr(np, operation)(*pairs[:, :arity].T)
                        self.assertTrue(np.isfinite(values).all())

    def test_exact_powers_and_their_neighbors(self):
        indices = np.arange(1, 4097)

        for operation, exponent in (("sqrt", 2), ("cbrt", 3)):
            inputs = workloads(operation)
            np.testing.assert_array_equal(np.abs(inputs["perfect"][:, 0]), indices**exponent)

        for operation in ("sqrt", "cbrt", "log", "log2", "log10", "logb"):
            inputs = workloads(operation)
            powers = np.abs(inputs["perfect" if "perfect" in inputs else "powers"][:, 0])
            adjacent = np.abs(inputs["neighbors"][:, 0])
            self.assertTrue((adjacent != powers).all())
            np.testing.assert_array_equal(np.nextafter(powers, adjacent), adjacent)

    def test_exponential_and_logarithm_rounding_boundaries(self):
        for operation in ("exp", "exp2"):
            values = getattr(np, operation)(workloads(operation)["low"][:, 0])
            self.assertTrue(((values > 0) & (values < np.finfo(float).tiny)).all())

        tail = np.expm1(workloads("expm1")["low"][:, 0])
        self.assertTrue((tail == -1).any() and (tail > -1).any())
        changes = workloads("log1p")
        self.assertEqual(changes["boundary"][0, 0], np.nextafter(-1.0, 0.0))
        np.testing.assert_array_equal(1 + changes["tiny"][:, 0], 1)
        np.testing.assert_array_equal(1 + changes["large"][:, 0], changes["large"][:, 0])

    def test_argument_reduction_and_fractional_bits(self):
        for operation in ("sin", "cos", "tan"):
            angles = workloads(operation)
            self.assertTrue((np.abs(angles["octant"][:, 0]) <= np.pi / 4).all())
            self.assertTrue((np.abs(angles["huge"][:, 0]) >= 2**40).all())
            self.assertTrue((np.abs(np.cos(angles["near_half_pi"][:, 0])) < 1e-11).all())
            self.assertTrue((np.abs(np.sin(angles["near_pi"][:, 0])) < 1e-11).all())

        for operation in ("floor", "trunc"):
            inputs = workloads(operation)
            np.testing.assert_array_equal(inputs["halves"][:, 0] % 1, 0.5)
            fractions = inputs["limit"][:, 0] % 1
            self.assertEqual(set(fractions), {0.0, 0.5})

    def test_binary_operand_relationships(self):
        signs = workloads("copysign")
        donor = signs["zero_sign"][:, 1]
        np.testing.assert_array_equal(donor, 0.0)
        self.assertEqual(set(np.signbit(donor)), {False, True})
        self.assertTrue((np.signbit(signs["opposite"][:, 0]) != np.signbit(signs["opposite"][:, 1])).all())

        remainders = workloads("fmod")
        np.testing.assert_array_equal(np.fmod(*remainders["multiples"].T), 0.0)
        self.assertTrue((np.fmod(*remainders["neighbors"].T) != 0).all())

        np.testing.assert_array_equal(np.hypot(*workloads("hypot")["triples"].T), 5 * np.arange(1, 4097))


if __name__ == "__main__":
    unittest.main()
