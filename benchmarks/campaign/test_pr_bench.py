import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

from pr_bench import compare, plan


class PrPlanTest(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.main, self.pr = (Path(directory.name) / side for side in ("main", "pr"))
        self.family = Path("benchmarks/src/standard/families/power.json")
        self.row = {"name": "sqrt", "symbol": "ccm::sqrt", "ccm": "r0 = ccm::sqrt(x);",
                    "inputs": ["f64"], "outputs": ["f64"], "domains": ["positive"]}

        for root in (self.main, self.pr):
            (root / self.family).parent.mkdir(parents=True)
            (root / self.family).write_text(json.dumps([self.row]))

    def select(self, main, pr):
        with patch("pr_bench.revision", side_effect=["main-sha", "pr-sha"]), \
                patch("pr_bench.changed_functions", return_value=(main, pr)):
            return plan(self.main, self.pr)

    def test_skip_build_for_empty_selection(self):
        planned = self.select(set(), set())
        self.assertEqual(planned, {})

        with patch("pr_bench.build") as build:
            self.assertIn("No public function", compare(planned, self.pr))
            build.assert_not_called()

    def test_measure_on_quiet_cpu_after_both_builds(self):
        planned = self.select({"ccm::sqrt"}, {"ccm::sqrt"})
        evidence = self.pr / "paired"
        evidence.mkdir()
        order = []

        def build(side, path):
            order.append(side["revision"])
            path.mkdir(parents=True)
            (path / "compile_commands.json").write_text("[]")

            return self.pr / self.family

        def settle(cpu):
            order.append("pin")

            return {"selected_cpu": 2, "stability": {"before_percent": 1.0}}

        with patch("pr_bench.revision", side_effect=["main-sha", "pr-sha"]), patch("pr_bench.build", build), \
             patch("stability.stable_host", settle), patch("pr_bench.measure", side_effect=lambda *a, **kw: order.append("time") or ""):
            compare(planned, self.pr / "build", evidence=evidence, stabilize=True)

        self.assertEqual(order, ["main-sha", "pr-sha", "pin", "time"])
        self.assertEqual(json.loads((evidence / "environment.json").read_bytes())["host"]["selected_cpu"], 2)

    def test_addition_and_missing_descriptor(self):
        planned = self.select(set(), {"ccm::sqrt"})
        self.assertEqual(planned["main"]["cases"], [])
        self.assertEqual(planned["pr"]["cases"], ["sqrt"])

        with self.assertRaisesRegex(ValueError, "ccm::cbrt"):
            self.select(set(), {"ccm::cbrt"})

    def test_pre_catalog_revisions_report_unmeasured_functions(self):
        self.main, self.pr = self.main.parent / "old-main", self.pr.parent / "old-pr"

        for root in (self.main, self.pr):
            root.mkdir()

        symbol = "ccm::former_math_function"
        planned = self.select({symbol}, {symbol})
        self.assertTrue(all(side["cases"] == [] and side["unmeasured"] == [symbol] for side in planned.values()))

        with patch("pr_bench.revision", side_effect=["main-sha", "pr-sha"]), patch("pr_bench.measure") as measure:
            report = compare(planned, self.pr)
            self.assertIn(f"`{symbol}` (main, PR)", report)
            measure.assert_not_called()

    def test_extension_changes_and_saved_extension_only_plan_skip_comparison(self):
        for root in (self.main, self.pr):
            row = dict(self.row, name="helper", symbol="ccm::ext::helper", ccm="r0 = ccm::ext::helper(x);")
            (root / self.family.with_name("ext.json")).write_text(json.dumps([row]))

        ext = {"ccm::ext::helper", "ccm::ext::safe::former_helper"}
        self.assertEqual(self.select(ext, ext), {})
        side = {"symbols": ["ccm::ext::helper"], "unmeasured": ["ccm::ext::safe::former_helper"], "cases": ["helper"]}

        with patch("pr_bench.build") as build, patch("pr_bench.measure") as measure:
            self.assertIn("No public function", compare({"main": side, "pr": side}, self.pr))
            build.assert_not_called()
            measure.assert_not_called()

        planned = self.select(ext | {"ccm::sqrt"}, ext | {"ccm::sqrt"})
        self.assertTrue(all(s["cases"] == ["sqrt"] and s["symbols"] == ["ccm::sqrt"] for s in planned.values()))

        for s in planned.values():
            s["symbols"].append("ccm::ext::helper")
            s["cases"].append("helper")
            s["unmeasured"].append("ccm::ext::safe::former_helper")

        with patch("pr_bench.revision", side_effect=["main-sha", "pr-sha"]), patch("pr_bench.build") as build, \
                patch("pr_bench.measure", return_value="Measured sqrt.") as measure:
            report = compare(planned, self.pr)

        self.assertTrue(all(call.args[0]["cases"] == ["sqrt"] for call in build.call_args_list))
        self.assertEqual(measure.call_args.args[2:], ({"ccm::sqrt"}, {"ccm::sqrt"}))
        self.assertNotIn("ccm::ext", report)

    def test_modified_workload_requires_a_distinct_id(self):
        row = dict(self.row, domains=["unit"])
        (self.pr / self.family).write_text(json.dumps([row]))

        with self.assertRaisesRegex(ValueError, "sqrt changed its domains"):
            self.select({"ccm::sqrt"}, {"ccm::sqrt"})

    def test_replaced_workload_is_never_built_with_stale_result_type(self):
        old = dict(self.row, name="sqrt_old", outputs=["f32"])
        (self.main / self.family).write_text(json.dumps([old]))
        planned = self.select({"ccm::sqrt"}, {"ccm::sqrt"})
        self.assertEqual(planned["main"]["cases"], [])
        self.assertEqual(planned["main"]["symbols"], [])
        self.assertEqual(planned["pr"]["cases"], ["sqrt"])

        with patch("pr_bench.revision", side_effect=["main-sha", "pr-sha"]), \
                patch("pr_bench.build", side_effect=[None, self.pr]), patch("pr_bench.measure", return_value="") as measured:
            report = compare(planned, self.pr)

        self.assertIn("sqrt_old", report)
        self.assertEqual(measured.call_args.args[2:], (set(), {"ccm::sqrt"}))

    def test_removed_function_keeps_base_workloads(self):
        planned = self.select({"ccm::sqrt"}, set())
        self.assertEqual(planned["main"]["cases"], ["sqrt"])
        self.assertEqual(planned["main"]["symbols"], ["ccm::sqrt"])

    def test_revision_drift_stops_before_build(self):
        planned = self.select({"ccm::sqrt"}, {"ccm::sqrt"})

        with patch("pr_bench.revision", side_effect=["main-sha", "other-sha"]), patch("pr_bench.build") as build:
            with self.assertRaisesRegex(ValueError, "revision changed"):
                compare(planned, self.pr)

            build.assert_not_called()
