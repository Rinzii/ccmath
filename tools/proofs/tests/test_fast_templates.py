# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import unittest
from pathlib import Path
from runpy import run_path
from unittest.mock import Mock, patch

SWEEP = Path(__file__).resolve().parents[3] / "tests/proofs/math/power/fast/sweep.py"
ARGS = ("0x1.0000001p-1", "1b-40", [str(i) for i in range(13)])


class FastTemplateTest(unittest.TestCase):
    def test_every_mask_preserves_the_native_circuit_text(self):
        sweep = run_path(str(SWEEP))
        sources = [
            SWEEP.with_name(name).read_text(encoding="utf-8")
            for name in ("log.g.in", "exp.g.in")
        ]

        for quick, expected_counts in ((True, [8, 48]), (False, [256, 12288])):
            counts = [0, 0]

            for template, bindings, _, bucket in sweep["cases"](quick, *ARGS):
                exp = bucket is not None
                counts[exp] += 1
                expected = sources[exp]

                for slot, value in bindings.items():
                    expected = expected.replace(f"@{slot}@", value)

                self.assertEqual(template.render(bindings), expected)

            self.assertEqual(counts, expected_counts)

    @patch("ccmath_proofs.gappa_intervals.query_intervals")
    def test_invalid_slot_values_never_reach_gappa(self, query):
        sweep = run_path(str(SWEEP))
        jobs = sweep["cases"](True, *ARGS)
        log = next(jobs)
        exp = next(job for job in jobs if job[3] is not None)

        for job, slot, value in (
            (log, "I0", "ne"),
            (log, "mode", "rnd"),
            (exp, "I6", "re"),
            (exp, "I7", "rq"),
            (exp, "mode_e", ""),
            (log, "C1", "1; injected = 2"),
            (exp, "zmax", "0x1p"),
        ):
            template, bindings, names, bucket = job

            with self.subTest(slot=slot, value=value), self.assertRaises(ValueError):
                sweep["run"]((template, {**bindings, slot: value}, names, bucket))

        query.assert_not_called()

    @patch("ccmath_proofs.gappa_intervals.query_intervals", return_value={})
    @patch("ccmath_proofs.compile_template")
    def test_reuses_shared_templates_and_queries_rendered_goals(
        self, compile_template, query
    ):
        log, exp = Mock(), Mock()
        compile_template.side_effect = (log, exp)
        sweep = run_path(str(SWEEP))

        for job in sweep["cases"](True, *ARGS):
            template, bindings, names, bucket = job
            self.assertIs(template, log if bucket is None else exp)
            sweep["run"](job)
            template.render.assert_called_with(bindings)
            query.assert_called_with(template.render.return_value, names)

        self.assertEqual(compile_template.call_count, 2)
