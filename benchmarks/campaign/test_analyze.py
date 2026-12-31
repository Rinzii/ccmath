import csv
import json
import math
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest

import numpy as np

import analyze


def write_json(path, value):
    path.write_text(json.dumps(value), encoding="utf-8")


def write_campaign(directory, elapsed, phase="confirmatory", member="standalone", members=None):
    group = {
        "id": "f64/ordinary", "precision": "f64", "workload": "ordinary",
        "corpus_sha256": "a" * 64,
        "cases": [{"name": label + "/real_time", "implementation": label, "items_per_iteration": 4}
                  for label in ("candidate", "reference")],
        "contrasts": [{"candidate": "candidate", "reference": "reference", "test": True}],
    }
    names = [case["name"] for case in group["cases"]]
    blocks = list(range(1, len(elapsed) + 1))
    plan = {
        "schema_version": 1, "phase": phase, "blocks": len(blocks), "groups": [group],
        "schedule": [{"block_id": b, "order": names if b % 2 else names[::-1]} for b in blocks],
        "bootstrap_seed": 42, "bootstrap_resamples": 1000, "target_relative_ci_half_width_pct": 5,
        "min_time_seconds": 1e-6,
    }

    if phase == "confirmatory":
        plan.update(family_member=member, family_members=[member] if members is None else members)

    (directory / "evidence").mkdir()

    for key, filename in (("host_sha256", "host.json"), ("model_sha256", "model.json"),
                          ("build_evidence_sha256", "evidence/build.json"),
                          ("validation_manifest_sha256", "validation-manifest.json")):
        write_json(directory / filename, {"description": filename})
        plan[key] = analyze.digest((directory / filename).read_bytes())

    write_json(directory / "plan.json", plan)
    plan_hash = analyze.digest((directory / "plan.json").read_bytes())
    raw_hashes = {}
    raw = directory / "raw"
    raw.mkdir()
    units = list(analyze.UNIT_NS)

    for b, pair in zip(blocks, elapsed):
        rows = []
        unit = units[(b - 1) % len(units)]

        for col, ns in enumerate(pair):
            reported = ns * 4 / analyze.UNIT_NS[unit]
            rows.append({
                "name": names[col], "run_type": "iteration", "real_time": reported, "cpu_time": reported * 0.75,
                "time_unit": unit, "iterations": (b + col) * 123, "items_per_second": 1e9 / ns, "per_call": ns / 1e9,
            })

        if not b % 2:
            rows.reverse()

        rows.append({"name": "candidate/real_time_mean", "run_type": "aggregate", "real_time": 1e20})
        raw_block = {"context": {"block_id": str(b), "plan_sha256": plan_hash, "block_stage": "measurement"},
                     "benchmarks": rows}
        path = raw / f"block-{b:04}.json"
        write_json(path, raw_block)
        raw_hashes[f"raw/{path.name}"] = analyze.digest(path.read_bytes())

    write_json(directory / "run.json", {"status": "complete", "completed_blocks": blocks,
                                        "plan_sha256": plan_hash, "raw_sha256": raw_hashes})


class AnalysisTests(unittest.TestCase):
    def test_units_unequal_iterations_and_ratio_of_means(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            write_campaign(path, [(1, 10), (3, 2), (1, 10), (3, 2)])
            analyze.analyze([path])
            summary = json.loads((path / "analysis/summary.json").read_bytes())
            timing = summary["groups"][0]["timings"][0]
            self.assertEqual(timing["mean_ns"], 2)
            self.assertEqual(timing["mean_cpu_ns"], 1.5)
            contrast = summary["groups"][0]["contrasts"][0]
            self.assertAlmostEqual(contrast["change_pct"], -200 / 3)
            self.assertEqual(contrast["difference_ns"], -4)
            self.assertIsNone(contrast["moving_ci_pct"]["5"])
            self.assertIsNone(contrast["direction"])

            csv_path = path / "analysis/observations.csv"
            self.assertEqual(summary["observations_sha256"], analyze.digest(csv_path.read_bytes()))
            self.assertEqual(summary["run_sha256"], analyze.digest((path / "run.json").read_bytes()))
            summary_bytes = (path / "analysis/summary.json").read_bytes()
            self.assertEqual((path / "analysis/summary.sha256").read_text(), analyze.digest(summary_bytes) + "\n")

            with csv_path.open(newline="") as f:
                rows = list(csv.DictReader(f))

            self.assertEqual(len(rows), 8)
            self.assertAlmostEqual(float(rows[0]["measured_interval_seconds"]), 492e-9)
            self.assertEqual(summary["calibration"]["observations_below_minimum"], 1)
            self.assertAlmostEqual(summary["calibration"]["shortest_measured_seconds"], 492e-9)
            self.assertEqual([r["implementation"] for r in rows[2:4]], ["reference", "candidate"])
            self.assertEqual([r["scheduled_position"] for r in rows[2:4]], ["1", "2"])

    def test_bootstrap_preserves_pairs_and_reproducibility(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            write_campaign(path, [(v * 2, v) for v in range(1, 11)])
            first, _ = analyze.summarize(path)
            second, _ = analyze.summarize(path)
            self.assertEqual(first, second)
            analyze.correct_family([first])
            contrast = first["groups"][0]["contrasts"][0]

            for bounds in [contrast["ci_pct"], *contrast["moving_ci_pct"].values()]:
                np.testing.assert_allclose(bounds, [100, 100])

            self.assertAlmostEqual(contrast["half_width_pct_points"], 0)
            self.assertTrue(contrast["precision_target_met"])
            self.assertTrue(contrast["sensitivity_precision_target_met"])
            self.assertEqual(contrast["direction"], "higher")

    def test_resamples_preserve_adjacent_blocks(self):
        class Starts:
            def integers(self, blocks, size):
                self.arguments = blocks, size

                return np.array([[4, 1], [1, 2]])

        starts = Starts()
        weights = analyze.bootstrap_weights(5, 2, 3, starts)
        self.assertEqual(starts.arguments, (5, (2, 2)))
        np.testing.assert_allclose(weights, np.array([[1, 2, 1, 0, 1], [0, 1, 2, 2, 0]]) / 5)

    def test_t_test_uses_within_block_differences(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            write_campaign(path, [(50, 50), (2, 1), (32, 30)])
            summary, _ = analyze.summarize(path)
            contrast = summary["groups"][0]["contrasts"][0]
            self.assertAlmostEqual(contrast["p_raw"], 1 - math.sqrt(3 / 5))

    def test_pilot_and_degenerate_differences(self):
        for phase, pair, p in (("pilot", (5, 7), None), ("confirmatory", (2, 4), None),
                               ("confirmatory", (7, 7), 1.0)):
            with self.subTest(phase=phase, pair=pair), TemporaryDirectory() as tmp:
                path = Path(tmp)
                write_campaign(path, [pair] * 7, phase)
                summary, _ = analyze.summarize(path)
                analyze.correct_family([summary])
                contrast = summary["groups"][0]["contrasts"][0]
                self.assertEqual(contrast["p_holm"], p)
                self.assertIsNone(contrast["direction"])

        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            write_campaign(path, [(1, 2)], "pilot")
            summary, _ = analyze.summarize(path)
            self.assertIsNone(summary["groups"][0]["timings"][0]["ci_ns"])

    def test_holm_across_plans_and_direction_sensitivity(self):
        def contrast(p):
            return {
                "test": True, "p_raw": p, "p_holm": None, "direction": None,
                "difference_ci_ns": [-2, -1], "moving_difference_ci_ns": {"3": [-3, -1], "5": [-2, -1]},
            }

        tests = [contrast(p) for p in (0.02, 0.001, 0.011, None)]
        tests[0]["moving_difference_ci_ns"]["3"] = [-2, 1]
        summaries = [{"phase": "confirmatory", "family_member": str(i), "family_members": ["0", "1"],
                      "plan_sha256": str(i), "groups": [{"contrasts": pair}]}
                     for i, pair in enumerate((tests[:2], tests[2:]))]
        analyze.correct_family(summaries)
        np.testing.assert_allclose([c["p_holm"] for c in tests[:3]], [0.04, 0.004, 0.033])
        self.assertEqual([c["direction"] for c in tests], [None, "lower", "lower", None])

    def test_reanalysis_requires_the_predeclared_compiler_family(self):
        with TemporaryDirectory() as tmp:
            clang, gcc, other, duplicate = [Path(tmp) / name for name in ("clang", "gcc", "other", "duplicate")]

            for path in (clang, gcc, other, duplicate):
                path.mkdir()

            pairs = [(d + 1, 1) for d in (0, 1, 1, 1, 2, 3)]
            write_campaign(clang, pairs, member="clang", members=["clang", "gcc"])
            write_campaign(gcc, [(1, 1)] * 6, member="gcc", members=["gcc", "clang"])
            write_campaign(other, pairs, member="other")
            write_campaign(duplicate, pairs, member="clang", members=["gcc", "clang"])
            analyze.analyze([gcc, clang])

            paths = [directory / "analysis" / filename for directory in (clang, gcc)
                     for filename in ("observations.csv", "summary.json", "summary.sha256")]
            original = [path.read_bytes() for path in paths]
            summaries = [json.loads((path / "analysis/summary.json").read_bytes()) for path in (clang, gcc)]
            analyze.validate_family(summaries)
            first = summaries[0]["groups"][0]["contrasts"][0]
            self.assertAlmostEqual(first["p_raw"], 0.025031015818452948)
            self.assertAlmostEqual(first["p_holm"], 2 * first["p_raw"])
            self.assertIsNone(first["direction"])
            self.assertEqual(summaries[0]["family"], {"members": ["clang", "gcc"], "planned_tests": 2,
                                                    "plan_sha256": [s["plan_sha256"] for s in summaries]})

            for documents in ([clang], [gcc], [gcc, clang, other], [clang, duplicate], [clang, other]):
                with self.subTest(documents=documents), self.assertRaisesRegex(ValueError, "family"):
                    analyze.analyze(documents)

                self.assertEqual(original, [path.read_bytes() for path in paths])

            analyze.analyze([clang, gcc])
            self.assertEqual(original, [path.read_bytes() for path in paths])

            for key in ("members", "planned_tests", "plan_sha256"):
                with self.subTest(key=key):
                    previous = summaries[0]["family"].pop(key)

                    with self.assertRaisesRegex(ValueError, "family"):
                        analyze.validate_family(summaries)

                    summaries[0]["family"][key] = previous

    def test_reject_invalid_raw_before_publishing(self):
        changes = [
            ("Missing cases", lambda record: record["benchmarks"].pop(0)),
            ("repeated", lambda record: record["benchmarks"].append(record["benchmarks"][0])),
            ("case order", lambda record: record["benchmarks"].reverse()),
            ("failed or skipped", lambda record: record["benchmarks"][0].update(error_occurred=True)),
            ("failed or skipped", lambda record: record["benchmarks"][0].update(skipped=True)),
            ("failed or skipped", lambda record: record["benchmarks"][0].update(skip_message="unavailable")),
            ("time unit", lambda record: record["benchmarks"][0].update(time_unit="seconds")),
            ("nonfinite", lambda record: record["benchmarks"][0].update(real_time=float("nan"))),
            ("work rate", lambda record: record["benchmarks"][0].update(items_per_second=1)),
            ("Inverse-rate", lambda record: record["benchmarks"][0].update(per_call=1)),
            ("different plan or block", lambda record: record["context"].update(block_id="2")),
            ("different plan or block", lambda record: record["context"].update(plan_sha256="other")),
            ("not a measurement block", lambda record: record["context"].update(block_stage="warmup")),
            ("debug or dry-run", lambda record: record["context"].update(dry_run=True)),
        ]

        for expected, change in changes:
            with self.subTest(change=change), TemporaryDirectory() as tmp:
                path = Path(tmp)
                write_campaign(path, [(1, 2)])
                block = path / "raw/block-0001.json"
                record = json.loads(block.read_bytes())
                change(record)
                write_json(block, record)
                status = path / "run.json"
                run = json.loads(status.read_bytes())
                run["raw_sha256"]["raw/block-0001.json"] = analyze.digest(block.read_bytes())
                write_json(status, run)

                with self.assertRaises(ValueError) as error:
                    analyze.analyze([path])

                self.assertIn(expected, str(error.exception))
                self.assertFalse((path / "analysis/summary.json").exists())

    def test_reject_edited_plan_and_incomplete_run(self):
        with TemporaryDirectory() as tmp:
            path = Path(tmp)
            write_campaign(path, [(1, 2)])
            plan = path / "plan.json"
            original = plan.read_bytes()
            plan.write_bytes(original + b" ")

            with self.assertRaises(ValueError):
                analyze.summarize(path)

            plan.write_bytes(original)
            status = path / "run.json"
            record = json.loads(status.read_bytes())
            record["status"] = "failed"
            write_json(status, record)

            with self.assertRaises(ValueError):
                analyze.summarize(path)

    def test_detect_changed_evidence(self):
        for filename in ("raw/block-0001.json", "host.json", "model.json",
                         "evidence/build.json", "validation-manifest.json"):
            with self.subTest(filename=filename), TemporaryDirectory() as tmp:
                path = Path(tmp)
                write_campaign(path, [(1, 2)])
                evidence = path / filename

                with evidence.open("ab") as stream:
                    stream.write(b"\n")

                with self.assertRaises(ValueError) as error:
                    analyze.summarize(path)

                self.assertIn("changed", str(error.exception))

    def test_reject_ambiguous_plan(self):
        changes = [
            ("Duplicate or empty group", lambda p: p["groups"].extend(p["groups"])),
            ("Duplicate or empty case", lambda p: p["groups"][0]["cases"].append(p["groups"][0]["cases"][0])),
            ("Invalid batch size", lambda p: p["groups"][0]["cases"][0].update(items_per_iteration=0)),
            ("unequal batch sizes", lambda p: p["groups"][0]["cases"][0].update(items_per_iteration=5)),
            ("Invalid contrast", lambda p: p["groups"][0]["contrasts"][0].update(reference="missing")),
            ("Duplicate contrast", lambda p: p["groups"][0]["contrasts"].append(
                {"candidate": "reference", "reference": "candidate"})),
            ("Invalid corpus digest", lambda p: p["groups"][0].update(corpus_sha256="missing")),
            ("Unsupported plan schema", lambda p: p.update(schema_version=2)),
            ("Unknown measurement phase", lambda p: p.update(phase="unknown")),
            ("Invalid block count", lambda p: p.update(blocks=False)),
            ("family", lambda p: p.pop("family_members")),
            ("family", lambda p: p.pop("family_member")),
            ("family", lambda p: p.update(family_members="standalone")),
            ("family", lambda p: p.update(family_members=[])),
            ("family", lambda p: p.update(family_members=["standalone", " "])),
            ("family", lambda p: p.update(family_members=["standalone", 2])),
            ("family", lambda p: p.update(family_members=["standalone", "standalone"])),
            ("family", lambda p: p.update(family_member="outside")),
        ]

        for expected, change in changes:
            with self.subTest(reason=expected), TemporaryDirectory() as tmp:
                path = Path(tmp)
                write_campaign(path, [(1, 2)])
                plan_path = path / "plan.json"
                plan = json.loads(plan_path.read_bytes())
                change(plan)
                write_json(plan_path, plan)

                with self.assertRaises(ValueError) as error:
                    analyze.read_plan(path)

                self.assertIn(expected, str(error.exception))


if __name__ == "__main__":
    unittest.main()
