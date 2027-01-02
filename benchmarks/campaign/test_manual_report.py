import csv
from hashlib import sha256
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch
from uuid import UUID

from matplotlib.figure import Figure
from matplotlib.text import Text

from bencher_report import check_accuracy, check_index, compile_registry, function_index, generate, read_evidence
import paired_profiles
from registry import CCMATH_PATH_ARITIES, ccmath_path_operation, load_families, metadata
from report_accuracy import eligible
from report_files import prepare_pull_request, replace_report
from report_profiles import check_campaign, expected_corpora, expected_schedule, load, read_timings, render
from test_bencher_report import BRANCH, CLANG, COMMIT, GCC, REPORT, entry, evidence


WORKFLOW = {
    "GITHUB_SERVER_URL": "https://github.com", "GITHUB_REPOSITORY": "Rinzii/ccmath",
    "GITHUB_RUN_ID": "48858433480", "GITHUB_RUN_ATTEMPT": "1", "GITHUB_EVENT_NAME": "workflow_dispatch",
    "GITHUB_SHA": COMMIT, "GITHUB_REF_NAME": BRANCH,
}


def registration(vendor, operations):
    cases = []

    for rows in load_families().values():
        for row in rows:
            operation = ccmath_path_operation(row)

            if operation not in operations:
                continue

            providers = ["ccmath_generic", "glibc_libm", "llvm_libc"]

            if operation != "sqrt" or vendor != "arm":
                providers.append(vendor + "_libm")

            if row["name"] == "sin":
                providers.append("gcem")

            for profile in (("ordinary", "hard") if row["hard_profile"] else ("ordinary",)):
                workload = f"{row['name']}_{profile}"

                for provider in providers:
                    name = f"standard/{row['precision']}/{workload}/{provider}/real_time"
                    cases.append(dict(metadata(row), name=name, variant=provider, precision=row["precision"], workload=workload))

    return sorted(cases, key=lambda case: case["name"])


def accuracy_cases(cases):
    measurements = []

    for case in cases:
        if case["variant"] != "ccmath_generic" or not eligible(case, None):
            continue

        providers = [row["variant"] for row in cases if row["workload"] == case["workload"] and row["precision"] == case["precision"]]
        measurements.append({
            "function": case["symbol"], "operation": case["operation"], "family": case["family"],
            "precision": case["precision"], "workload": case["workload"], "input_types": case["input_types"],
            "sample_class": case["workload"].rsplit("_", 1)[1], "channel": "value", "count": 4096,
            "providers": [{"id": name} for name in providers],
            "pairs": [{"left": "mpfr", "right": name, "p99_ulp": 0, "max_ulp": 1,
                       "ulp_distance_counts": {"1": 7, "2-15": 0, "16+": 0},
                       "nonfinite_class_mismatches": 0, "signed_zero_mismatches": 0} for name in providers],
        })

    return {"reference": {"id": "mpfr", "version": "MPFR"}, "cases": measurements}


def compile_probes(operations):
    probes = {}

    for key, case in compile_registry().items():
        if case["symbol"].removeprefix("ccm::") not in operations:
            continue

        supported = key != "exp_hard"
        timings = []

        for name, mean in (("ccmath_generic", 80_000_000), ("gcc_builtin", 45_000_000), ("control", 42_000_000)):
            if name == "gcc_builtin" and not supported:
                continue

            parameters = {"compiler": GCC, "inputs": 64, "implementation": name}

            if name == "ccmath_generic":
                parameters["gcc_builtin_supported"] = "yes" if supported else "no"

            timings.append({"parameters": parameters, "measures": {"latency": {"mean": mean, "std_dev": 1000}}})

        probes[f"compile/constant-init/{key}"] = timings

    return probes


def runtime_batches(cases):
    for suffix in ("_ordinary", "_hard"):
        group = [case for case in cases if case["workload"].endswith(suffix)]
        yield "peers", [case for case in group if case["variant"] != "gcem"]
        isolated = {case["workload"] for case in group if case["variant"] == "gcem"}

        if isolated:
            yield "gcem", [case for case in group if case["workload"] in isolated and case["variant"] in ("ccmath_generic", "gcem")]


def bencher(directory, cases, probes, accuracy):
    captures = []

    for scope, batch in runtime_batches(cases):
        entries = [entry(case["variant"], 40960) | {"benchmark": {"name": case["name"]}} for case in batch]
        captures.append(evidence(entries, "intel-v1-gcem" if scope == "gcem" else "intel-v1"))

    entries = []

    for name, measurements in probes.items():
        for measurement in measurements:
            parameters = measurement["parameters"]
            row = entry(parameters["implementation"], measurement["measures"]["latency"]["mean"])
            row["benchmark"]["name"] = name
            row["variant"]["parameters"] = parameters
            entries.append(row)

    compiler = evidence(entries, "intel-v1-compile-gcc")
    compiler.update(kind="compile", compiler=GCC, repetitions=7)
    compiler["report"]["adapter"] = "json"
    captures.append(compiler)

    entries = [{"benchmark": {"name": f"accuracy/{case['sample_class']}/{case['workload']}/value"},
                "measures": [{"measure": {"slug": "input-count"}, "metrics": [{"name": "value", "value": case["count"]}]}]}
               for case in accuracy["cases"]]
    oracle = evidence(entries, "intel-v1-clang-accuracy")
    oracle.update(kind="accuracy", accuracy=accuracy)
    oracle["report"]["adapter"] = "json"
    captures.append(oracle)

    for index, capture in enumerate(captures):
        report_id = str(UUID(int=UUID(REPORT).int + index))
        capture["report"]["uuid"] = report_id
        (directory / f"report-{report_id}.json").write_text(json.dumps(capture))


class ManualReportTests(unittest.TestCase):
    def setUp(self):
        self.root = Path(self.enterContext(TemporaryDirectory()))
        self.enterContext(patch.dict(os.environ, WORKFLOW))
        self.output = self.root / "charts"
        self.host = {
            "architecture": "aarch64", "platform": "Linux", "compiler": CLANG, "cpus": ["ARM Neoverse"],
            "branch": BRANCH, "commit": COMMIT, "collected": "2026-12-12 00:00 UTC",
            "runUrl": "https://github.com/Rinzii/ccmath/actions/runs/48858433480/attempts/1",
        }

    def native(self, directory, cases, probes, accuracy):
        batches = []

        for scope, batch in runtime_batches(cases):
            rows = []

            for case in batch:
                mean = 40960 if case["variant"] == "ccmath_generic" else 81920

                for key, time in (("mean", mean), ("stddev", 4096), ("cv", .01)):
                    rows.append({"run_name": case["name"], "aggregate_name": key, "time_unit": "ns", "real_time": time, "repetitions": 9})

            filename = f"runtime-{len(batches)}.json"
            (directory / filename).write_text(json.dumps({"context": {"compiler": CLANG}, "benchmarks": rows}))
            batches.append({"file": filename, "scope": scope, "cases": [case["name"] for case in batch]})

        (directory / "compile.json").write_text(json.dumps(probes))
        (directory / "accuracy.json").write_text(json.dumps(accuracy))
        manifest = dict(self.host, runtimeRepetitions=9, compileRepetitions=7, runtime=batches,
                        compile=["compile.json"], accuracy=["accuracy.json"])
        (directory / "native.json").write_text(json.dumps(manifest))

    def campaign(self, architecture, selection="all", operations=CCMATH_PATH_ARITIES):
        directory = self.root / architecture
        directory.mkdir()
        vendor = "arm" if architecture == "arm64" else "amd"
        cases = registration(vendor, operations)
        (directory / "registration.json").write_text(json.dumps({"batch_size": 4096, "cases": cases}))
        collect = self.native if architecture == "arm64" else bencher
        collect(directory, cases, compile_probes(operations), accuracy_cases(cases))

        for operation, providers in paired_profiles.selected_functions(directory / "registration.json").items():
            vendor = paired_profiles.registered_vendor(architecture, operation, providers)
            self.profiles(directory, selection, architecture, operation, vendor)

        return directory

    def profiles(self, directory, selection, architecture, operation, vendor):
        folder = directory / "profiles" / operation
        folder.mkdir(parents=True)
        names = paired_profiles.profile_names(operation, selection)
        offset = 2 + sorted(CCMATH_PATH_ARITIES).index(operation)
        kernels = paired_profiles.kernel_order(vendor)
        path = folder / "timings.csv"

        with path.open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(["profile", "kernel", "median_ns", "ci_low_ns", "ci_high_ns",
                             "ccmath_vs_kernel_time_pct", "ci_low_pct", "ci_high_pct"])

            for index, name in enumerate(names):
                baseline = offset + index / 10

                for kernel, factor in zip(kernels, (1, 2, 4, 8)):
                    time = baseline * factor
                    change = 100 * (1 / factor - 1)
                    writer.writerow([name, kernel, time, time - .1, time + .1, change, change, change])

        metadata = dict(self.host, operation=operation, binary_sha256="a" * 64,
                        architecture=architecture, vendor=vendor, kernels=list(kernels),
                        owners={"glibc_libm": "/lib/libm.so.6", "llvm_libc": "/lib/libllvmlibc.so"},
                        schedule_sha256=expected_schedule(operation, selection, len(kernels)),
                        corpus_sha256=expected_corpora(operation, selection),
                        input_profile=selection, profiles=list(names), blocks=288, bootstrap_samples=10000,
                        minimum_calls=262144, timings_sha256=sha256(path.read_bytes()).hexdigest())

        if architecture == "x64":
            metadata["cpus"] = ["AMD EPYC"]

        (folder / "manifest.json").write_text(json.dumps(metadata))

        return folder, metadata

    def prior_report(self):
        for name in ("clang-intel-v1", "clang-arm64"):
            folder = self.output / name
            folder.mkdir(parents=True)
            (folder / "README.md").write_text(name)

        (self.output / "README.md").write_text("Previous benchmarks")

    def test_install_failure_restores_the_previous_directory(self):
        self.prior_report()
        staged = self.root / "staged"
        staged.mkdir()
        rename = Path.rename

        def fail_install(source, destination):
            if source == staged:
                raise OSError("Cannot install the staged report")

            return rename(source, destination)

        with patch.object(Path, "rename", fail_install), self.assertRaisesRegex(OSError, "Cannot install"):
            replace_report(staged, self.output)

        self.assertEqual((self.output / "README.md").read_text(), "Previous benchmarks")

        for name in ("clang-intel-v1", "clang-arm64"):
            self.assertEqual((self.output / name / "README.md").read_text(), name)

        unrelated = self.output / "measurements.csv"
        unrelated.write_text("latency")

        with self.assertRaises(FileExistsError):
            replace_report(staged, self.output)

        self.assertEqual(unrelated.read_text(), "latency")

    def test_new_destination_and_incomplete_chart_index(self):
        staged = self.root / "staged"
        staged.mkdir()
        (staged / "README.md").write_text("Full report")
        replace_report(staged, self.output)
        self.assertEqual((self.output / "README.md").read_text(), "Full report")

        with self.assertRaisesRegex(ValueError, "Runtime"):
            check_index({}, CCMATH_PATH_ARITIES.keys())

    def test_both_reports_replace_the_previous_campaign_together(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        self.prior_report()
        native_labels = []

        def save(figure, path, **kwargs):
            if isinstance(path, Path):
                path.touch()
            elif Path(path.name).stem == "pow" and "clang-arm64" in Path(path.name).parts:
                labels = [label.get_text() for label in figure.findobj(Text)]
                native_labels.extend(labels)

        with patch.object(Figure, "savefig", save):
            generate([x64, arm64], self.output)

        self.assertIn("+38.00 ms", native_labels)
        self.assertIn("GCC builtin", native_labels)
        self.assertIn("+3.00 ms", native_labels)
        self.assertIn("Arm Optimized Routines", native_labels)
        self.assertNotIn("Guest CPU", "".join(native_labels))
        self.assertNotIn("AMD LibM", native_labels)
        overview = (self.output / "README.md").read_text()
        self.assertIn(self.host["runUrl"], overview)

        for directory, target, source in ((x64, "clang-intel-v1", "Bencher Intel v1"), (arm64, "clang-arm64", "Native Linux AArch64")):
            output = self.output / target
            self.assertIn(f"({target}/README.md)", overview)
            text = (output / "README.md").read_text()
            self.assertIn(f"{source} | LLVM Clang 18.1.3", text)
            self.assertIn("GCC 13.3.0", text)
            self.assertIn(f"/blob/{COMMIT}/benchmarks/campaign/compile_bench.py", text)
            self.assertIn(self.host["runUrl"], text)
            self.assertIn("[Detailed workloads](#detailed-workloads)", text)
            self.assertIn("[MPFR accuracy](#mpfr-accuracy)", text)
            methodology, details = text.split("## Detailed workloads\n", 1)
            self.assertEqual(methodology.count("### Input mixes\n"), 1)
            self.assertIn("[Input mixes](#input-mixes)", methodology)

            for recipe in (f"/blob/{COMMIT}/benchmarks/campaign/paired_profiles.py", f"/blob/{COMMIT}/benchmarks/campaign/pow_inputs.py", "For the hard mix"):
                self.assertEqual(methodology.count(recipe), 1)
                self.assertNotIn(recipe, details)

            index = text.split("## Index\n", 1)[1].split("\n## ", 1)[0]

            for operation in CCMATH_PATH_ARITIES:
                with self.subTest(target=target, operation=operation):
                    self.assertIn(f"({target}/README.md#detailed-{operation}-workloads)", overview)
                    self.assertIn(f"### Detailed {operation} workloads\n", text)
                    row, = [line for line in index.splitlines() if line.startswith(f"| {operation} |")]
                    self.assertIn(f"(#runtime-for-{operation})", row)
                    self.assertIn(f"(#compile-time-initialization-for-{operation})", row)
                    self.assertIn(f"(runtime/{operation}.png)", text)
                    self.assertIn(f"(constant-initialization/{operation}.png)", text)

                    for chart, anchor in (("mixes", "input-mixes"), ("diagnostics", "individual-workloads")):
                        self.assertIn(f"(#{operation}-{anchor})", row)
                        self.assertIn(f"#### {operation} {anchor.replace('-', ' ')}\n", text)
                        image = f"profiles/{operation}/{chart}.png"
                        self.assertIn(f"({image})", text)
                        self.assertTrue((output / image).is_file())

                    timings = f"profiles/{operation}/timings.csv"
                    self.assertIn(f"({timings}) | [Input mixes](#input-mixes)", details)
                    self.assertEqual((output / timings).read_bytes(), (directory / timings).read_bytes())

    def test_report_pr_replaces_both_reports_and_links_the_exact_attempt(self):
        benchmarks = self.root / "benchmarks"
        benchmarks.mkdir()
        self.prior_report()
        self.output.rename(benchmarks / "reports")
        obsolete = benchmarks / "reports" / "clang-arm64" / "old.png"
        obsolete.touch()

        readme = benchmarks / "README.md"
        readme.write_text("Index | [Workflow run 1](old)\n\nMethods\n")

        def save(figure, path, **kwargs):
            if isinstance(path, Path):
                path.touch()

        with patch.object(Figure, "savefig", save):
            generate([self.campaign("x64"), self.campaign("arm64")], self.output)

        with patch.dict(os.environ, GITHUB_RUN_ATTEMPT="2"), self.assertRaisesRegex(ValueError, "index"):
            prepare_pull_request(self.output, benchmarks)

        native = self.output / "clang-arm64" / "README.md"
        current = native.read_text()
        native.write_text(current.replace(COMMIT[:12], "0" * 12))

        with self.assertRaisesRegex(ValueError, "clang-arm64"):
            prepare_pull_request(self.output, benchmarks)

        native.write_text(current)

        chart = self.output / "clang-intel-v1" / "runtime-means.png"
        missing = chart.rename(self.root / chart.name)

        with self.assertRaisesRegex(ValueError, "runtime-means"):
            prepare_pull_request(self.output, benchmarks)

        missing.rename(chart)

        self.assertTrue(obsolete.exists())
        self.assertEqual(readme.read_text(), "Index | [Workflow run 1](old)\n\nMethods\n")

        prepare_pull_request(self.output, benchmarks)
        self.assertFalse(obsolete.exists())
        self.assertEqual(readme.read_text(), f"Index | [Workflow run 48858433480]({self.host['runUrl']})\n\nMethods\n")

        for folder in ("clang-intel-v1", "clang-arm64"):
            self.assertIn(self.host["runUrl"], (benchmarks / "reports" / folder / "README.md").read_text())

    def test_corrupt_final_timings_leave_both_previous_reports_intact(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        self.prior_report()
        timings = arm64 / "profiles" / max(CCMATH_PATH_ARITIES) / "timings.csv"
        timings.write_bytes(timings.read_bytes()[:-1])

        def snapshot():
            return {path.relative_to(self.output): path.read_bytes() for path in self.output.rglob("*") if path.is_file()}

        previous = snapshot()

        with patch.object(Figure, "savefig"), self.assertRaisesRegex(ValueError, "timings"):
            generate([x64, arm64], self.output)

        self.assertEqual(snapshot(), previous)

    def test_missing_or_duplicate_architecture_is_rejected(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")

        for directories in ([x64], [arm64], [x64, x64], [arm64, arm64]):
            with self.subTest(directories=directories), self.assertRaises(ValueError):
                generate(directories, self.output)

            self.assertFalse(self.output.exists())

    def test_evidence_must_match_the_current_dispatch(self):
        directories = [self.campaign("x64"), self.campaign("arm64")]

        for key, value in (("GITHUB_RUN_ATTEMPT", "2"), ("GITHUB_RUN_ID", "48858433481"), ("GITHUB_SHA", "0" * 40),
                           ("GITHUB_REF_NAME", "main"), ("GITHUB_EVENT_NAME", "push")):
            with self.subTest(key=key), patch.dict(os.environ, {key: value}), self.assertRaises(ValueError):
                generate(directories, self.output)

        self.assertFalse(self.output.exists())

    def test_every_batch_must_match_the_workflow_attempt(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        path = x64 / f"report-{REPORT}.json"
        capture = json.loads(path.read_bytes())
        capture["runUrl"] = self.host["runUrl"][:-1] + "2"
        path.write_text(json.dumps(capture))

        with self.assertRaises(ValueError):
            generate([x64, arm64], self.output)

    def test_partial_profiles_or_a_filtered_function_set_are_rejected(self):
        arm64 = self.campaign("arm64")

        for selection, operations in (("common", CCMATH_PATH_ARITIES), ("hard", CCMATH_PATH_ARITIES), ("all", ("pow",))):
            with self.subTest(selection=selection):
                self.root = Path(self.enterContext(TemporaryDirectory()))
                x64 = self.campaign("x64", selection, operations)

                with self.assertRaises(ValueError):
                    generate([x64, arm64], self.output)

                self.assertFalse(self.output.exists())

    def test_missing_runtime_compile_or_accuracy_measurements_are_rejected(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        manifest = arm64 / "native.json"
        complete = json.loads(manifest.read_bytes())
        batches = complete["runtime"]

        for change, message in (({"runtime": batches[1:]}, "Incomplete peers"), ({"runtime": batches[:-1]}, "Incomplete gcem"),
                                ({"compile": []}, "full report"), ({"accuracy": []}, "full report")):
            manifest.write_text(json.dumps(complete | change))

            with self.subTest(message=message), self.assertRaisesRegex(ValueError, message):
                generate([x64, arm64], self.output)

            self.assertFalse(self.output.exists())

    def test_one_missing_workload_invalidates_the_campaign(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")

        for filename, message in (("registration", "generic runtime registration"), ("compile", "constant initialization"),
                                  ("accuracy", "MPFR workload coverage")):
            path = arm64 / f"{filename}.json"
            original = path.read_bytes()
            batch = json.loads(original)

            if filename == "compile":
                batch["compile/constant-init/pow_hard"].pop()
            else:
                batch["cases"] = [case for case in batch["cases"] if case["workload"] != "pow_hard"]

            path.write_text(json.dumps(batch))

            with self.subTest(section=filename), self.assertRaisesRegex(ValueError, message):
                generate([x64, arm64], self.output)

            path.write_bytes(original)

    def test_gcc_builtin_evidence_must_match_support_on_both_runners(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        self.prior_report()
        intel = next(path for path in x64.glob("report-*.json") if json.loads(path.read_bytes())["kind"] == "compile")

        for path in (intel, arm64 / "compile.json"):
            original = path.read_bytes()

            for change in ("omitted", "unexpected", "unreported"):
                batch = json.loads(original)

                if path == intel:
                    rows = batch["report"]["results"][0]
                    workload = [row for row in rows if row["benchmark"]["name"] == "compile/constant-init/pow_hard"]
                    baseline = workload[0]["variant"]["parameters"]
                else:
                    rows = workload = batch["compile/constant-init/pow_hard"]
                    baseline = workload[0]["parameters"]

                if change == "omitted":
                    rows.remove(workload[1])
                elif change == "unexpected":
                    baseline["gcc_builtin_supported"] = "no"
                else:
                    del baseline["gcc_builtin_supported"]

                path.write_text(json.dumps(batch))

                with self.subTest(source=path.name, change=change), self.assertRaisesRegex(ValueError, "GCC builtin"):
                    generate([x64, arm64], self.output)

                self.assertEqual((self.output / "README.md").read_text(), "Previous benchmarks")
                path.write_bytes(original)

    def test_report_rejects_changed_inputs_or_schedule_on_either_runner(self):
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")

        for directory in (x64, arm64):
            path = directory / "profiles" / "pow" / "manifest.json"
            original = path.read_bytes()

            for mismatch in ("inputs", "schedule"):
                manifest = json.loads(original)

                if mismatch == "inputs":
                    manifest["corpus_sha256"]["ordinary0.pairs"] = "0" * 64
                else:
                    manifest["schedule_sha256"] = "0" * 64

                path.write_text(json.dumps(manifest))

                with self.subTest(runner=directory.name, mismatch=mismatch), self.assertRaisesRegex(ValueError, f"workload {mismatch} for pow"):
                    generate([x64, arm64], self.output)

                self.assertFalse(self.output.exists())

            path.write_bytes(original)

    def test_missing_vendor_accuracy_preserves_both_reports(self):
        self.prior_report()
        x64 = self.campaign("x64")
        arm64 = self.campaign("arm64")
        intel = next(path for path in x64.glob("report-*.json") if json.loads(path.read_bytes())["kind"] == "accuracy")

        for path, vendor in ((intel, "amd_libm"), (arm64 / "accuracy.json", "arm_libm")):
            original = path.read_bytes()
            batch = json.loads(original)
            case = next(row for row in batch.get("accuracy", batch)["cases"] if row["workload"] == "pow_hard")
            case["pairs"] = [pair for pair in case["pairs"] if pair["right"] != vendor]
            case["providers"] = [provider for provider in case["providers"] if provider["id"] != vendor]
            path.write_text(json.dumps(batch))

            with self.subTest(vendor=vendor), self.assertRaisesRegex(ValueError, "MPFR comparison"):
                generate([x64, arm64], self.output)

            self.assertEqual((self.output / "README.md").read_text(), "Previous benchmarks")
            path.write_bytes(original)

    def test_accuracy_requires_each_registered_comparison_once(self):
        cases = registration("arm", ("pow",))
        registered = {row["name"]: row for row in cases}
        accuracy = accuracy_cases(cases)
        capture = {"accuracy": accuracy}
        check_accuracy([capture], registered, 4096)

        with self.assertRaisesRegex(ValueError, "MPFR workload coverage"):
            check_accuracy([capture], {}, 4096)

        with self.assertRaisesRegex(ValueError, "duplicate MPFR workload"):
            check_accuracy([capture, capture], registered, 4096)

        case = accuracy["cases"][0]

        for field in ("providers", "pairs"):
            entries = case[field]

            for changed in (entries[1:], entries + entries[:1]):
                case[field] = changed

                with self.subTest(field=field, size=len(changed)), self.assertRaisesRegex(ValueError, "MPFR comparison"):
                    check_accuracy([capture], registered, 4096)

            case[field] = entries

    def test_native_manifest_rejects_mismatched_measurements(self):
        directory = self.campaign("arm64", operations=("pow",))
        manifest = directory / "native.json"
        complete = json.loads(manifest.read_bytes())

        for change in ({"platform": "Darwin"}, {"architecture": "x64"}, {"runtimeRepetitions": 7}, {"compiler": "clang 20.1.0"},
                       {"accuracy": ["../accuracy.json"]}, {"compile": [], "runtime": [], "accuracy": []}):
            manifest.write_text(json.dumps(complete | change))

            with self.subTest(change=change), self.assertRaises(ValueError):
                read_evidence(directory)

        for change in ({"cases": []}, {"scope": "unknown"}):
            batch = complete["runtime"][0] | change
            manifest.write_text(json.dumps(complete | {"runtime": [batch]}))

            with self.subTest(change=change), self.assertRaises(ValueError):
                read_evidence(directory)

        manifest.write_text(json.dumps(complete))
        (directory / f"report-{REPORT}.json").write_text(json.dumps(evidence([entry("arm_libm", 40)])))

        with self.assertRaises(ValueError):
            read_evidence(directory)

    def test_native_batches_reject_duplicate_measurements_and_compiler_mismatches(self):
        directory = self.campaign("arm64", operations=("pow",))
        runtime = directory / "runtime-0.json"
        raw = json.loads(runtime.read_bytes())
        runtime.write_text(json.dumps(raw | {"benchmarks": raw["benchmarks"] * 2}))

        with self.assertRaisesRegex(ValueError, "Duplicate mean"):
            read_evidence(directory)

        runtime.write_text(json.dumps(raw))
        probes = directory / "compile.json"
        batch = json.loads(probes.read_bytes())
        batch["compile/constant-init/pow"][0]["parameters"]["compiler"] = "clang 19"
        probes.write_text(json.dumps(batch))

        with self.assertRaisesRegex(ValueError, "one compiler"):
            read_evidence(directory)

    def test_paired_pow_sections_follow_the_manual_profile(self):
        for architecture, selection in (("arm64", "all"), ("x64", "all"), ("x64", "common"), ("arm64", "hard")):
            with self.subTest(architecture=architecture, selection=selection):
                self.root = Path(self.enterContext(TemporaryDirectory()))
                directory = self.campaign(architecture, selection, ("pow",))
                profiles = load(directory)
                folder = directory / "profiles" / "pow"
                manifest = profiles["measurements"]["pow"]
                output = self.root / "report"
                notes, index, sections = render(profiles, output)
                text = "\n".join([*notes, function_index(index), *sections])
                self.assertEqual("[Mixes, squares and roots](#pow-input-mixes)" in text, selection != "hard")
                self.assertIn("[Individual workloads](#pow-individual-workloads)", text)
                self.assertIn("paired bootstrap samples", text)
                self.assertIn("AMD EPYC" if architecture == "x64" else "ARM Neoverse", text)
                self.assertEqual("Squares only" in text, selection != "hard")
                self.assertEqual("Near midpoints" in text, selection != "common")
                self.assertEqual((output / "profiles/pow/mixes.png").is_file(), selection != "hard")
                self.assertTrue((output / "profiles/pow/diagnostics.png").is_file())
                self.assertEqual((folder / "timings.csv").read_bytes(), (output / "profiles/pow/timings.csv").read_bytes())

                changes = [{"commit": "0" * 40}, {"branch": "main"}, {"compiler": "gcc 18.1.3"},
                           {"runUrl": manifest["runUrl"][:-1] + "2"}, {"platform": "Darwin"}, {"architecture": "other"}]

                if architecture == "arm64":
                    changes.append({"cpus": ["Another CPU"]})

                for change in changes:
                    with self.subTest(change=change), self.assertRaisesRegex(ValueError, "different campaign"):
                        check_campaign(manifest | change, read_evidence(directory)[0])

    def test_filtered_reports_describe_only_measured_inputs(self):
        for selection in ("common", "hard"):
            with self.subTest(selection=selection), TemporaryDirectory() as directory, patch.object(Figure, "savefig"):
                self.root = Path(directory)
                directory = self.campaign("arm64", selection, ("sqrt", "log"))
                notes, entries, sections = render(load(directory), self.root / "report")
                index = function_index(entries)
                text = "\n".join(sections)
                self.assertNotIn("integer squares", text)
                self.assertEqual("exact squares" in text.lower(), selection == "common")
                self.assertEqual("subnormal" in text.lower(), selection == "hard")
                self.assertEqual("Near powers of two" in text, selection == "hard")
                self.assertEqual("[Input mixes](#log-input-mixes)" in index, selection == "common")
                self.assertEqual("For the hard mix" in " ".join(notes), selection == "hard")
                self.assertNotIn("For the hard mix", text)

    def test_per_function_mixes_cases_and_vendor_availability(self):
        directory = self.campaign("arm64", operations=("sqrt", "log"))
        registration = directory / "registration.json"
        cases = json.loads(registration.read_bytes())["cases"]
        labels = {}

        def capture(figure, path, **kwargs):
            if isinstance(path, Path) and path.parent.parent.name == "profiles":
                labels[path.parent.name, path.stem] = [item.get_text() for item in figure.findobj(Text)]

        with patch.object(Figure, "savefig", capture):
            _, entries, sections = render(load(directory), self.output)

        text = "\n".join([function_index(entries), *sections])
        self.assertIn("[Input mixes](#sqrt-input-mixes)", text)
        self.assertIn("[Individual workloads](#log-individual-workloads)", text)
        self.assertIn("Exact squares", labels["sqrt", "diagnostics"])
        self.assertIn("Near powers of two", labels["log", "diagnostics"])

        for chart in labels.values():
            self.assertIn("GNU libm", chart)
            self.assertIn("LLVM libm", chart)
            self.assertNotIn("std::", "".join(chart))
            self.assertNotIn("The common mix", "".join(chart))

        self.assertNotIn("Arm Optimized Routines", labels["sqrt", "mixes"])
        self.assertIn("Arm Optimized Routines", labels["log", "mixes"])
        self.assertIn("50.0% less time", labels["sqrt", "mixes"])
        self.assertIn("75.0% less time", labels["log", "diagnostics"])
        self.assertEqual(text.count("[Back to top]"), 4)

        folder = directory / "profiles" / "log"
        manifest = json.loads((folder / "manifest.json").read_bytes())

        for change in ({"operation": "sqrt"}, {"binary_sha256": "b" * 64}, {"cpus": ["another host"]}, {"vendor": "none"},
                       {"owners": manifest["owners"] | {"llvm_libc": "/other/libllvmlibc.so"}}):
            (folder / "manifest.json").write_text(json.dumps(manifest | change))

            with self.subTest(change=change), self.assertRaises(ValueError):
                load(directory)

        generic = next(case for case in cases if case["variant"] == "ccmath_generic" and case["precision"] == "f64")
        registration.write_text(json.dumps({"cases": [dict(generic, symbol="ccm::nextafter")]}))

        with self.assertRaisesRegex(ValueError, "Missing paired workloads"):
            load(directory)

        registration.write_text(json.dumps({"cases": [generic]}))

        with self.assertRaisesRegex(ValueError, "registered generic functions"):
            load(directory)

    def test_rejects_wrong_vendor_incomplete_and_inconsistent_pow_evidence(self):
        folder, manifest = self.profiles(self.root, "hard", "arm64", "pow", "arm")
        path = folder / "timings.csv"

        for change in ({"vendor": "amd"}, {"profiles": []}, {"timings_sha256": ""}, {"kernels": ["ccmath", "std", "arm"]}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                read_timings(path, manifest | change)

        with path.open() as stream:
            header, *rows = csv.reader(stream)

        legacy = [[row[0], "std" if row[1] == "glibc_libm" else row[1], *row[2:]] for row in rows]

        for invalid in (legacy, rows[:-1], rows + rows[:1], [[*rows[0][:2], "0", *rows[0][3:]], *rows[1:]],
                        [[*rows[0][:5], "20", *rows[0][6:]], *rows[1:]]):
            with path.open("w", newline="") as stream:
                csv.writer(stream).writerows([header, *invalid])

            with self.assertRaises(ValueError):
                read_timings(path, manifest | {"timings_sha256": sha256(path.read_bytes()).hexdigest()})


if __name__ == "__main__":
    unittest.main()
