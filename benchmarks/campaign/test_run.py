import json
import random
import unittest
from collections import Counter
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest.mock import patch

from environment import cgroup_limits
from kernel_audit import audit
from run import comparison_family, contrasts, group_cases, main, schedule, verify_block


class BlockTests(unittest.TestCase):
    def setUp(self):
        self.environment = {"timing_backend": "google_benchmark", "rounding": "nearest", "ftz": "false", "daz": "false"}
        self.context = {"plan_sha256": "digest", "block_id": "1", "library_build_type": "release", **self.environment}
        self.cases = [{"precision": "f64", "workload": "ordinary", "variant": name, "category": "strict",
                       "name": f"pow/f64/ordinary/{name}/real_time"} for name in ("ccmath_generic", "openlibm")]
        self.model = {"cases": self.cases, "batch_size": 4096, "timing_backend": "google_benchmark"}
        self.inputs = {"f64_ordinary.inputs.bin": "sha"}

    def test_seeded_complete_schedule(self):
        groups = group_cases(self.model, self.inputs, ["f64"], ["ordinary"])
        names = {case["name"] for case in self.cases}
        blocks = schedule(groups, 10, random.Random(5))
        self.assertEqual(blocks, schedule(groups, 10, random.Random(5)))
        self.assertEqual([b["block_id"] for b in blocks], list(range(1, 11)))
        self.assertTrue(all(set(b["order"]) == names and len(b["order"]) == 2 for b in blocks))
        self.assertEqual(len({tuple(b["order"]) for b in blocks}), 2)
        self.assertEqual(groups[0]["contrasts"], [{"candidate": "ccmath_generic", "reference": "openlibm", "test": True}])

    def test_balanced_positions_and_predecessors(self):
        for size in range(1, 7):
            with self.subTest(size=size):
                groups = [{"cases": [{"name": (group, case)} for case in range(size)]} for group in range(size)]
                cycle = size if size % 2 == 0 else 2 * size
                blocks = schedule(groups, cycle + size - 1, random.Random(42))
                orders = [b["order"] for b in blocks]
                group_orders = [[group for group, _ in row[::size]] for row in orders]
                case_orders = [[[case for group, case in row if group == index] for row in orders] for index in range(size)]

                for rows in [group_orders, *case_orders]:
                    for row in rows:
                        self.assertCountEqual(row, range(size))

                    for column in zip(*rows):
                        self.assertEqual(set(Counter(column[:cycle]).values()), {cycle // size})
                        counts = Counter(column)
                        self.assertLessEqual(max(counts.values()) - min(counts.values()), 1)

                    pairs = Counter(pair for row in rows[:cycle] for pair in zip(row, row[1:]))
                    self.assertEqual(pairs, {(i, j): cycle // size for i in range(size) for j in range(size) if i != j})

    def test_incompatible_cases_cannot_share_a_group(self):
        for field in ("operation", "symbol", "input_types", "output_types", "channels"):
            with self.subTest(field=field):
                cases = [self.cases[0], {**self.cases[1], field: "different"}]

                with self.assertRaisesRegex(ValueError, "signature"):
                    group_cases({**self.model, "cases": cases}, self.inputs, None, None)

    def test_checkout_pow_contrasts(self):
        for control in ("multiply", "add_control"):
            with self.subTest(control=control):
                checkouts = ("ccmath_generic", "ccmath_public")
                libraries = ("amd_libm", "arm_libm", "openlibm", "boost_math")
                comparisons = contrasts([*checkouts, *libraries, control])
                formal = {(pair["candidate"], pair["reference"]) for pair in comparisons if pair["test"]}
                strict = {("ccmath_public", "ccmath_generic")}
                strict.update((checkout, library) for checkout in checkouts for library in libraries)
                self.assertEqual(formal, strict)
                self.assertIn({"candidate": "ccmath_generic", "reference": control, "test": False}, comparisons)

    def test_public_comparisons_use_available_libraries(self):
        variants = ["ccmath_public", "openlibm", "amd_libm", "musl", "glibc_libm", "boost_math"]

        for names in (variants, variants[:2], variants[:1], ["ccmath_public", "amd_libm"]):
            with self.subTest(names=names):
                self.assertEqual(contrasts([*names, "ccmath_builtin", "mpfr"]), contrasts(names))
                self.assertEqual({(p["candidate"], p["reference"]) for p in contrasts(names) if p["test"]},
                                 {("ccmath_public", other) for other in names[1:]})

    def test_enabled_gcem_is_scheduled_without_formal_contrasts(self):
        peers = [{**self.cases[0], "variant": name, "name": f"pow/f64/ordinary/{name}/real_time"}
                 for name in ("mpfr", "ccmath_builtin", "gcem", "gcem_integer")]
        group, = group_cases({**self.model, "cases": self.cases + peers}, self.inputs, None, None)
        self.assertEqual([case["implementation"] for case in group["cases"]],
                         ["ccmath_generic", "openlibm", "gcem", "gcem_integer"])
        self.assertEqual({pair["reference"] for pair in group["contrasts"] if pair["test"]}, {"openlibm"})
        public_pairs = contrasts(["ccmath_public", "ccmath_generic", "gcem"])
        self.assertIn({"candidate": "ccmath_public", "reference": "gcem", "test": False}, public_pairs)

    def test_disabled_comparisons_preserve_both_checkout_rows(self):
        cases = [{**case, "variant": name, "name": name + "/real_time"}
                 for case, name in zip(self.cases, ["ccmath_public", "ccmath_generic"])]
        group, = group_cases({**self.model, "cases": cases, "comparisons_enabled": False}, self.inputs, None, None)
        self.assertEqual(len(group["cases"]), 2)
        self.assertEqual(group["contrasts"], [])

    def test_frozen_family_membership(self):
        first, second = "1" * 64, "2" * 64
        self.assertEqual(comparison_family(first, None), {"family_member": first, "family_members": [first]})
        self.assertEqual(comparison_family(second, [second, first])["family_members"], [first, second])

        for members in ([first], [second, second], [second, "unrecognized"]):
            with self.subTest(members=members), self.assertRaises(ValueError):
                comparison_family(second, members)

    def test_invalid_registry_and_selection(self):
        singleton = group_cases({**self.model, "cases": self.cases[:1]}, self.inputs, None, None)
        self.assertEqual(singleton[0]["contrasts"], [])
        self.assertTrue(singleton[0]["comparison_unavailable"])

        for changes, workloads in (({"timing_backend": "simulation"}, None),
                                   ({"cases": self.cases * 2}, None),
                                   ({"batch_size": 0}, None), ({}, ["missing"])):
            with self.subTest(changes=changes, workloads=workloads), self.assertRaises(ValueError):
                group_cases({**self.model, **changes}, self.inputs, None, workloads)

    def test_raw_observations_and_invalid_blocks(self):
        names = [case["name"] for case in self.cases]
        rows = [{"name": name, "run_type": "iteration", "time_unit": "ns", "real_time": 2, "cpu_time": 1,
                 "iterations": 30, "threads": 1, "items_per_second": 2e12} for name in names]

        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "block-0001.json"
            path.write_text(json.dumps({"context": self.context, "benchmarks": [*rows, {"run_type": "aggregate"}]}))
            verify_block(path, names, 1, "digest", self.environment)

            for context, observations in (({"block_id": "2"}, rows), ({"plan_sha256": ""}, rows),
                                          ({"ftz": "true"}, rows), ({"dry_run": "true"}, rows),
                                          ({}, rows[:1]), ({}, rows[::-1]), ({}, rows * 2),
                                          ({}, [rows[0], {**rows[1], "error_occurred": True}]),
                                          ({}, [rows[0], {**rows[1], "skip_message": "unavailable"}]),
                                          ({}, [rows[0], {**rows[1], "error_message": "failed"}]),
                                          ({}, [rows[0], {**rows[1], "repetitions": 2}]),
                                          ({}, [rows[0], {**rows[1], "repetition_index": 1}]),
                                          ({}, [rows[0], {**rows[1], "iterations": 1.5}]),
                                          ({}, [rows[0], {**rows[1], "cpu_time": True}]),
                                          ({}, [rows[0], {**rows[1], "time_unit": "cycles"}]),
                                          ({}, [rows[0], {**rows[1], "real_time": 0}])):
                with self.subTest(context=context, observations=observations), self.assertRaises(ValueError):
                    path.write_text(json.dumps({"context": {**self.context, **context}, "benchmarks": observations}))
                    verify_block(path, names, 1, "digest", self.environment)

    def test_interrupted_timing_rejects_the_block(self):
        name = self.cases[0]["name"]

        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "block.json"

            for unit, scale in (("ns", 1e9), ("us", 1e6), ("ms", 1e3), ("s", 1)):
                for wall, cpu, interrupted in ((2.01, 0.015, True), (1.01, 0.015, False), (4, 2.5, False)):
                    with self.subTest(unit=unit, wall=wall, cpu=cpu):
                        row = {"name": name, "run_type": "iteration", "threads": 1, "iterations": 590,
                               "time_unit": unit, "real_time": wall * scale / 590, "cpu_time": cpu * scale / 590,
                               "items_per_second": 590 * 4096 / wall}
                        path.write_text(json.dumps({"context": self.context, "benchmarks": [row]}))

                        if interrupted:
                            with self.assertRaisesRegex(ValueError, "interrupted"):
                                verify_block(path, [name], 1, "digest", self.environment)
                        else:
                            verify_block(path, [name], 1, "digest", self.environment)

    def test_failure_retains_status_and_refuses_overwrite(self):
        with TemporaryDirectory() as tmp, patch("run.tempfile.gettempdir", return_value=tmp):
            destination = Path(tmp) / "pilot"
            args = ["--output", str(destination), "--build-dir", tmp, "--binary", __file__, "--phase", "pilot"]

            with patch("run.collect", side_effect=ValueError("broken measurement")), self.assertRaises(ValueError):
                main(args)

            record = json.loads((destination / "run.json").read_text())
            self.assertEqual(record["status"], "failed")
            self.assertIn("broken measurement", record["error"])

            with self.assertRaises(FileExistsError):
                main(args)

    def test_cgroup_limits_include_ancestor_and_namespace(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp).resolve()
            unit = root / "unit"
            unit.mkdir()
            (root / "cpu.max").write_text("200000 100000")
            (unit / "cpu.max").write_text("max 100000")
            mount = f"15 4 0:28 /tenant {root} ro - cgroup2 cgroup rw"
            limits = cgroup_limits("0::/tenant/unit", mount)["visible_ancestors"]
            self.assertEqual(limits[str(root)]["cpu.max"], "200000 100000")
            self.assertEqual(limits[str(unit)]["cpu.max"], "max 100000")
            namespaced = cgroup_limits("0::/unit", mount)["visible_ancestors"]
            self.assertEqual(namespaced, limits)

            (unit / "cpu.cfs_quota_us").write_text("150000")
            mount = f"15 4 0:28 /tenant {root} ro - cgroup cgroup rw,cpu,cpuacct"
            limits = cgroup_limits("4:cpu,cpuacct:/tenant/unit", mount)["visible_ancestors"]
            self.assertEqual(limits[str(unit)]["cpu.cfs_quota_us"], "150000")
            self.assertIsNone(limits[str(root)]["cpu.cfs_quota_us"])

    def test_linked_call_sites_and_backedges(self):
        with TemporaryDirectory() as tmp:
            directory = Path(tmp)
            name = "void ccm::bench::power::std_batch::batch<double, 0>()"
            assembly = (f"00001000 <{name}>:\n"
                        "1000: 94000000 bl 0x2000 <_strlen+0x18>\n"
                        "1004: 1e670808 fmul d8, d0, d7\n"
                        f"1008: 54ffffc1 b.ne 0x1000 <{name}>\n")
            (directory / "disassembly.txt").write_text(assembly)
            (directory / "indirect-symbols.txt").write_text("0x00002000 340 _pow\n")
            kernel, = audit(directory)["kernels"]
            call, = kernel["calls_and_tail_jumps"]
            self.assertEqual((call["target"], call["within_backward_branches"]), ("_pow", [4]))
            self.assertEqual(kernel["floating_multiply_sites"]["fmul scalar"]["sites"], 1)

            assembly = (f"00001000 <{name}>:\n"
                        "1000: e8 10 01 00 00 callq 0x1115 <_ZGVdN4vv_pow@plt>\n"
                        "1005: c5 fd 59 c2 vmulpd %ymm2,%ymm0,%ymm0\n")
            (directory / "disassembly.txt").write_text(assembly)
            kernel, = audit(directory)["kernels"]
            self.assertEqual(kernel["calls_and_tail_jumps"][0]["target"], "_ZGVdN4vv_pow@plt")
            self.assertEqual(kernel["floating_multiply_sites"]["vmulpd packed"]["sites"], 1)


if __name__ == "__main__":
    unittest.main()
