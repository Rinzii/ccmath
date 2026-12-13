from collections import Counter, defaultdict
import hashlib
import itertools
import json
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import numpy as np

import function_inputs
import paired_profiles as profiles
import pow_inputs


ARM_PROVIDERS = {"ccmath_generic", "glibc_libm", "llvm_libc", "arm_libm"}


class PairedProfilesTests(unittest.TestCase):
    def test_all_binary64_workloads_match_the_shared_inputs(self):
        digests = {}
        for operation in sorted([*function_inputs.WORKLOADS, "pow"]):
            digests[operation] = {f"{name}.pairs": hashlib.sha256(pairs.astype("<f8", copy=False).tobytes()).hexdigest()
                                  for name, pairs in profiles.corpora(operation, "all")}

        contents = json.dumps(digests, sort_keys=True).encode()
        self.assertEqual(hashlib.sha256(contents).hexdigest(), "6da5fcf6b0b325cd34761444cf0509f5e95bdcd010eff45212e857dec4dddbfa")

    def test_corpora_reproduce_the_binary64_study(self):
        corpora = dict(profiles.corpora("pow", "all"))
        self.assertEqual(len(corpora), 60)
        digests = {name: hashlib.sha256(pairs.astype("<f8", copy=False).tobytes()).hexdigest()
                   for name, pairs in corpora.items()}
        self.assertEqual(hashlib.sha256(str(sorted(digests.items())).encode()).hexdigest(),
                         "bb5c67f9de09675ffbb552e86737ac950b6f5f41721d5068d981ef1a2c5da2ee")
        self.assertEqual([len(corpora[name]) for name in pow_inputs.HARD], [13292, 4096, 4096, 4400, 700])
        self.assertEqual(set(dict(profiles.corpora("pow", "hard"))), set(pow_inputs.HARD))
        self.assertEqual(set(dict(profiles.corpora("pow", "common"))), corpora.keys() - set(pow_inputs.HARD))

    def test_functions_mix_real_common_and_hard_inputs(self):
        for operation, (common, hard) in function_inputs.WORKLOADS.items():
            with self.subTest(operation=operation):
                samples = dict(profiles.corpora(operation, "all"))
                self.assertEqual(len(profiles.profile_names(operation, "all")), 13)
                ordinary = [samples[name] for name, _ in common]
                difficult = [samples[name] for name, _ in hard]
                np.testing.assert_array_equal(samples["mix"], np.concatenate(ordinary))
                np.testing.assert_array_equal(samples["difficult"], np.concatenate(difficult))
                self.assertEqual(set(dict(profiles.corpora(operation, "hard"))),
                                 set(profiles.profile_names(operation, "hard")))
                self.assertEqual(set(dict(profiles.corpora(operation, "common"))),
                                 samples.keys() - set(profiles.profile_names(operation, "hard")))

        samples = dict(profiles.corpora("sqrt", "common"))
        for name, breaks in (("rare", [19600, 19800]), ("control", [10000, 15000])):
            for index in range(profiles.DATASETS):
                pairs = samples[f"{name}{index}"]
                self.assertEqual(len(pairs), 20000)
                groups = np.split(pairs, breaks)
                for group, key in zip(groups, ("unit", "moderate", "perfect"), strict=True):
                    self.assertTrue(np.isin(group[:, 0], samples[key][:, 0]).all())

    def test_balanced_permutations_and_positions_for_every_selection(self):
        for operation, selection, count in itertools.product(("pow", "sqrt"), ("all", "common", "hard"), (3, 4)):
            with self.subTest(operation=operation, selection=selection, count=count):
                names = profiles.profile_names(operation, selection)
                plan = list(profiles.schedule(operation, names, count))
                self.assertEqual(len(plan), 288)
                self.assertEqual(plan, list(profiles.schedule(operation, names, count)))
                expected = Counter({order: 1 if count == 4 else 4 for order in itertools.permutations(range(count))})
                positions = defaultdict(Counter)
                permutations = defaultdict(Counter)
                for start in range(0, len(plan), 12):
                    self.assertCountEqual([dataset for dataset, _ in plan[start:start + 12]], range(12))

                for dataset, cases in plan:
                    self.assertCountEqual([case[0] for case in cases], names)
                    for position, (name, file, _, *order) in enumerate(cases):
                        positions[name][position] += 1
                        permutations[name, dataset][tuple(order)] += 1
                        if name in ("grouped", "shuffled"):
                            self.assertEqual(file, f"control{dataset}")

                for name in names:
                    self.assertEqual(set(positions[name]), set(range(len(names))))
                    self.assertLessEqual(max(positions[name].values()) - min(positions[name].values()), 1)
                    for dataset in range(12):
                        self.assertEqual(permutations[name, dataset], expected)

    def test_binary64_provider_requirements(self):
        required = {"ccmath_generic", "glibc_libm", "llvm_libc"}
        for architecture, vendor in (("x64", "amd"), ("arm64", "arm")):
            providers = required | {vendor + "_libm"}
            self.assertEqual(profiles.registered_vendor(architecture, "sqrt", required), "none")
            self.assertEqual(profiles.registered_vendor(architecture, "pow", providers), vendor)
            for name in providers:
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, name):
                    profiles.registered_vendor(architecture, "pow", providers - {name})

    def test_rejects_duplicate_or_non_binary64_providers(self):
        generic = {"workload": "pow_ordinary", "precision": "f64", "symbol": "ccm::pow", "variant": "ccmath_generic",
                   "input_types": ["f64", "f64"], "output_types": ["f64"]}
        with TemporaryDirectory() as directory:
            path = Path(directory) / "registration.json"
            mixed = dict(generic, input_types=["f64", "f32"], variant="llvm_libc")
            ternary = dict(generic, symbol="ccm::hypot", workload="hypot3_ordinary", input_types=["f64"] * 3)
            path.write_text(json.dumps({"cases": [generic, mixed, ternary]}))
            self.assertEqual(profiles.selected_functions(path), {"pow": {"ccmath_generic"}})
            path.write_text(json.dumps({"cases": [generic, generic]}))
            with self.assertRaisesRegex(ValueError, "Duplicate binary64 provider"):
                profiles.selected_functions(path)

    def test_provider_paths_are_required_distinct_and_stable(self):
        header = "architecture=aarch64 operation=pow compiler=Clang 23.1.1 nearest-even gradual-underflow vendor=arm"
        paths = "glibc_libm=/lib/libm.so.6 llvm_libc=/lib/libllvmlibc.so"
        for changed in ("", "glibc_libm=/lib/libm.so.6", "glibc_libm=/lib/libm.so.6 llvm_libc=/lib/libm.so.6", paths.replace("/lib/", ""),
                        paths + " llvm_libc=/lib/other.so", paths.replace("/lib/", "/opt/")):
            def capture(command, cwd, stdin, stdout, stderr, check):
                owners = paths if command[2] == "--check" else changed
                stderr.write(f"{header} {owners}\n".encode())

            with (self.subTest(owners=changed), TemporaryDirectory() as directory,
                  patch("subprocess.run", side_effect=capture), self.assertRaisesRegex(ValueError, "provider")):
                profiles.collect(Path(__file__), Path(directory), "pow", "hard",
                                 {"architecture": "arm64", "compiler": "clang 23.1.1"}, ARM_PROVIDERS)

    def test_paired_rounds_and_checksum_validation(self):
        kernels = ("ccmath", "glibc_libm", "llvm_libc", "arm")
        counts = {}

        def capture(command, cwd, stdin, stdout, stderr, check):
            self.assertTrue(check)
            stderr.write(b"architecture=aarch64 operation=pow compiler=Clang 23.1.1 nearest-even gradual-underflow vendor=arm glibc_libm=/lib/libm.so.6 llvm_libc=/lib/libllvmlibc.so\n")
            if command[2] == "--check":
                stdout.write(b"file,kernel,count,checksum\n")
                for file in (Path(cwd) / "corpus").glob("*.pairs"):
                    counts[file.stem] = file.stat().st_size // 16
                    for kernel in kernels:
                        stdout.write(f"{file.stem},{kernel},{counts[file.stem]},19\n".encode())
                return

            block = int(command[2])
            fields = stdin.read().decode().splitlines()[block].split()
            stdout.write(b"block,profile,file,position,kernel,calls,repeats,elapsed_ns,input_hash,output_hash\n")
            for index in range(2, len(fields), 7):
                name, file, seed, *order = fields[index:index + 7]
                repeats = (262144 + counts[file] - 1) // counts[file]
                calls = repeats * counts[file]
                for position, key in enumerate(map(int, order)):
                    elapsed = calls * (key + 1) * (block + 1)
                    stdout.write(f"{block},{name},{file},{position},{kernels[key]},{calls},{repeats},{elapsed},{seed},{19 * repeats}\n".encode())

        with TemporaryDirectory() as directory:
            root = Path(directory)
            metadata = {"architecture": "arm64", "compiler": "clang 23.1.1"}
            with patch("subprocess.run", side_effect=capture):
                profiles.collect(Path(__file__), root, "pow", "all", metadata, ARM_PROVIDERS)

            manifest = json.loads((root / "manifest.json").read_bytes())
            self.assertEqual(manifest["profiles"], list(pow_inputs.COMMON + pow_inputs.HARD))
            self.assertEqual(len(manifest["corpus_sha256"]), 60)
            self.assertFalse((root / "corpus").exists())
            timings = profiles.read_rows(root / "timings.csv")
            self.assertEqual(len(timings), 68)
            self.assertEqual(manifest["kernels"], list(kernels))
            self.assertEqual(manifest["blocks"], 288)
            self.assertEqual(manifest["owners"]["glibc_libm"], "/lib/libm.so.6")
            self.assertEqual(len(profiles.read_rows(root / "order-effect.csv")), 4)
            for row in timings:
                scale = kernels.index(row["kernel"]) + 1
                self.assertEqual(float(row["median_ns"]), 144.5 * scale)
                for field in ("ccmath_vs_kernel_time_pct", "ci_low_pct", "ci_high_pct"):
                    self.assertAlmostEqual(float(row[field]), 100 * (1 / scale - 1))

            checks = profiles.read_rows(root / "check.csv")
            rows = profiles.read_rows(root / "raw" / "00.csv")
            names = pow_inputs.PROFILES["all"]
            plan = list(profiles.schedule("pow", names, 4))
            for field, message in (("position", "order"), ("calls", "timing"), ("elapsed_ns", "timing"),
                                   ("input_hash", "Unpaired"), ("output_hash", "checksum")):
                changed = [dict(row) for row in rows]
                changed[1][field] = "0"
                with (self.subTest(field=field), patch("paired_profiles.read_rows", side_effect=[checks, changed]),
                      self.assertRaises(ValueError) as error):
                    profiles.timings(root, plan, counts, kernels, names)
                self.assertIn(message, str(error.exception))

            with self.assertRaises(FileExistsError):
                profiles.collect(Path(__file__), root, "pow", "all", metadata, ARM_PROVIDERS)

    def test_rejects_mismatched_compiler_architecture_and_vendor(self):
        for architecture, compiler, vendor in (("x86_64", "23.1.1", "arm"), ("aarch64", "18.1.3", "arm"), ("aarch64", "23.1.1", "amd")):
            def capture(command, cwd, stdin, stdout, stderr, check):
                stderr.write(f"architecture={architecture} operation=pow compiler=Clang {compiler} nearest-even gradual-underflow vendor={vendor} glibc_libm=/lib/libm.so.6 llvm_libc=/lib/libllvmlibc.so\n".encode())

            with (self.subTest(architecture=architecture, compiler=compiler, vendor=vendor), TemporaryDirectory() as directory,
                  patch("subprocess.run", side_effect=capture)):
                with self.assertRaises(ValueError) as error:
                    profiles.collect(Path(__file__), Path(directory), "pow", "hard",
                                     {"architecture": "arm64", "compiler": "clang 23.1.1"}, ARM_PROVIDERS)

                self.assertIn("compiler" if compiler != "23.1.1" else "provider", str(error.exception))
                self.assertFalse((Path(directory) / "manifest.json").exists())


if __name__ == "__main__":
    unittest.main()
