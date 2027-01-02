# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import shutil
import unittest
from fractions import Fraction

from ccmath_proofs.gappa_intervals import query_intervals


@unittest.skipUnless(shutil.which("gappa"), "requires Gappa")
class IntervalTest(unittest.TestCase):
    goal = "v = 2*x; { x in [-3b-12,1b-200] -> v in ? }"

    def test_exact_signed_endpoints(self):
        self.assertEqual(
            query_intervals(self.goal, ("v",)),
            {"v": (Fraction(-3, 2**11), Fraction(1, 2**199))},
        )

    def test_missing_result(self):
        with self.assertRaisesRegex(ValueError, "missing"):
            query_intervals(self.goal, ("v", "other"))

    def test_partial_result_with_failed_goal(self):
        with self.assertRaisesRegex(ValueError, "not satisfied"):
            query_intervals(
                self.goal.replace("v in ?", r"v in ? /\ v in [0,1]"), ("v",)
            )
