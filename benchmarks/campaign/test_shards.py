from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import Mock, patch

import environment
import report_data
import shards
import stability
import suite


class AssignmentTests(unittest.TestCase):
    def setUp(self):
        self.models = {mode: {"cases": [{"symbol": symbol, "profile": profile, "measurement": measurement}
                                       for symbol in ("ccm::sin", "ccm::cos", "ccm::pow", "ccm::sqrt")
                                       for profile in ("ordinary", "hard", "shuffled", "grouped")
                                       for measurement in ("throughput", "latency")]}
                       for mode in (suite.DEFAULT, "ccmath_generic", "ccmath_deterministic", "platform")}
        self.models["ccmath_simd"] = {"cases": [{"symbol": "ccm::sqrt", "measurement": "throughput"}]}

    def test_keep_comparisons_together(self):
        assignment = shards.assignment(self.models, 2)
        self.assertEqual(assignment, shards.assignment(dict(reversed(self.models.items())), 2))
        workers = [shards.select(self.models, assignment, i) for i in (1, 2)]
        self.assertCountEqual([sum(len(m["cases"]) for m in worker.values()) for worker in workers], [64, 65])

        for mode, model in self.models.items():
            cases = [row for worker in workers if mode in worker for row in worker[mode]["cases"]]
            self.assertCountEqual(cases, model["cases"])

        for i, worker in enumerate(workers, 1):
            for model in worker.values():
                self.assertTrue(all(assignment[row["symbol"]] == i for row in model["cases"]))

    def test_empty_assignments(self):
        for count in (0, 5):
            with self.assertRaisesRegex(ValueError, "Cannot divide"):
                shards.assignment(self.models, count)

        with self.assertRaisesRegex(ValueError, "unknown shard"):
            shards.select(self.models, shards.assignment(self.models, 2), 3)

    def test_recombine_only_matching_shards(self):
        manifest = dict(version=suite.VERSION, parts=2, placement=shards.assignment(self.models, 2),
                        configuration={"blocks": 12, "counters": []}, workflow="314", attempt="1", commit="abc",
                        flags=["-O3"], runtime_library="glibc", standard_library="libstdc++", simd=None, long_double={},
                        dirty=False, files={}, corpus_sha256="123", runner="github-hosted", compile_compiler=None,
                        compile_repetitions=7, completed=True)

        with TemporaryDirectory() as scratch:
            root = Path(scratch)
            base = root / "build"
            base.mkdir()
            environment.write_json(base / "manifest.json", manifest)
            digest = environment.sha256(base / "manifest.json")

            def read():
                return list(report_data.measurement_directories(base, manifest, self.models))

            for i in (1, 2):
                with self.assertRaisesRegex(ValueError, "Missing or unexpected"):
                    read()

                folder = root / f"build-part-{i}"
                folder.mkdir()
                worker = dict(manifest, shard=i, parent=digest)
                environment.write_json(folder / "manifest.json", worker)

            self.assertEqual([m["shard"] for path, m, selected in read()], [1, 2])

            for changes, message in [({"parent": "different"}, "Wrong build"), ({"shard": 1}, "duplicate shard"),
                                     ({"flags": ["-O0"]}, "settings differ"), ({"attempt": "2"}, "settings differ"),
                                     ({"configuration": {"blocks": 8}}, "settings differ"), ({"files": {"raw": ""}}, "missing evidence")]:
                with self.subTest(changes=changes), self.assertRaisesRegex(ValueError, message):
                    environment.write_json(folder / "manifest.json", dict(worker, **changes))
                    read()

            manifest["placement"]["ccm::sqrt"] = 3

            with self.assertRaisesRegex(ValueError, "assignment differs"):
                read()

    def test_compilation_coverage(self):
        shards.verify_probes(None, {"identity"}, 3)

        with self.assertRaisesRegex(ValueError, "assigned functions"):
            shards.verify_probes(None, {"ccm::sin"}, 3)

        names = [f"compile/{mode}/{function}{profile}" for function in ("sin", "sin_f32")
                 for mode, profile in (("constant-init", ""), ("constant-init", "_hard"), ("runtime", ""))]
        implementations = ["ccmath", "ccmath_generic", "control"]
        probe = {"summary": {name: [{"parameters": {"implementation": key}} for key in implementations] for name in names},
                 "measurements": {name: {key: [1, 2, 3] for key in implementations} for name in names},
                 "repetitions": 3, "compiler": "GCC", "flags": [], "inputs": 64, "omissions": []}
        shards.verify_probes(probe, {"ccm::sin"}, 3)
        self.assertEqual(shards.merge_probes([probe]), probe)

        with self.assertRaisesRegex(ValueError, "Duplicate"):
            shards.merge_probes([probe, probe])

        with self.assertRaisesRegex(ValueError, "Inconsistent"):
            shards.merge_probes([probe, dict(probe, flags=["-O0"])])

        probe["measurements"][names[0]]["ccmath"].pop()

        with self.assertRaisesRegex(ValueError, "repetitions"):
            shards.verify_probes(probe, {"ccm::sin"}, 3)

        del probe["measurements"][names[0]]["ccmath"]

        with self.assertRaisesRegex(ValueError, "comparison"):
            shards.verify_probes(probe, {"ccm::sin"}, 3)


class StabilityTests(unittest.TestCase):
    def test_avoid_busy_smt_siblings(self):
        self.assertEqual(stability.quiet_cpu([[0, 2, 90, 4]] * 3, {0: 5, 1: 10, 2: 5, 3: 10}), (1, 4))

        with patch.object(stability, "optional_text", return_value="1,00000001"):
            self.assertEqual(stability.sibling_mask(0), 2**32 + 1)

    def test_select_and_verify_core(self):
        process = Mock()
        process.cpu_affinity.side_effect = [[0, 1], None, [1]]
        process.nice.return_value = -10

        with patch.object(stability.psutil, "Process", return_value=process), patch.object(stability, "optional_text", return_value=None), \
             patch.object(stability.psutil, "cpu_percent", side_effect=[[90, 90]] + [[40, 2]] * 3), \
             patch.object(stability.platform, "system", return_value="Linux"):
            settings = stability.settle(None)

        process.cpu_affinity.assert_any_call([1])
        self.assertEqual((settings["cpu"], settings["before_percent"], settings["wait_seconds"]), (1, 2, 2))
        self.assertTrue(settings["quiet"])
        self.assertEqual(settings["nice"], -10)

    def test_no_affinity_waits_for_startup_activity_to_subside(self):
        process = Mock(spec=["nice"])
        readings = [[92, 92]] * 40 + [[2, 2]] * 10

        with patch.object(stability.psutil, "Process", return_value=process), \
             patch.object(stability.psutil, "cpu_percent", side_effect=readings), \
             patch.object(stability.platform, "system", return_value="Darwin"):
            settings = stability.settle(None)

        self.assertTrue(settings["quiet"])
        self.assertEqual((settings["before_percent"], settings["wait_seconds"]), (2, 25))

    def test_no_affinity_and_busy_host(self):
        process = Mock(spec=["nice"])

        with patch.object(stability.psutil, "Process", return_value=process), \
             patch.object(stability.psutil, "cpu_percent", return_value=[10, 30]), \
             patch.object(stability.platform, "system", return_value="Darwin"):
            settings = stability.settle(None)

            with self.assertRaisesRegex(ValueError, "not available"):
                stability.settle(0)

        self.assertIsNone(settings["cpu"])
        self.assertEqual(settings["wait_seconds"], 120)
        self.assertEqual(settings["before_percent"], 20)
        self.assertFalse(settings["quiet"])

    def test_windows_controls(self):
        process = Mock()
        process.cpu_affinity.side_effect = [[0, 1], None, [0], [0, 1], None, [0, 1]]

        with patch.object(stability.psutil, "Process", return_value=process), patch.object(stability, "optional_text", return_value=None), \
             patch.object(stability.psutil, "cpu_percent", return_value=[3, 0]), \
             patch.object(stability.platform, "system", return_value="Windows"), \
             patch.object(stability.subprocess, "check_output", return_value="Power Scheme (High performance)"):
            settings = stability.settle(0)

            with self.assertRaisesRegex(ValueError, "did not take effect"):
                stability.settle(0)

        self.assertEqual(settings["cpu"], 0)
        self.assertIn("High performance", settings["power_scheme"])

        with patch.object(stability.os, "name", "nt"), patch.object(stability.subprocess, "ABOVE_NORMAL_PRIORITY_CLASS", 32768, create=True):
            self.assertEqual(stability.worker_options(), {"creationflags": 32768})
