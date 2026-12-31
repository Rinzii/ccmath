import json
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory

from environment import sha256, write_json
from accuracy_types import wire_format
import report_accuracy


def classification(pair):
    if pair["nonfinite_class_mismatches"] or pair["noncanonical_pairs"] or pair["signed_zero_mismatches"]:
        return "disagreement"

    error = pair["max_ulp"]

    if error is None:
        return "no finite pairs"

    return "exact" if not error else "within 1 ULP" if error == 1 else "over 1 ULP"


def quality_by_case(accuracy):
    comparisons = {}

    for case in [*accuracy.get("cases", []), *accuracy.get("path_checks", [])]:
        for pair in case["pairs"]:
            key = case["precision"], case["workload"], pair["right"], case.get("measurement", "throughput")
            summary = comparisons.setdefault(key, {"input_sha256": case["input_sha256"], "channels": []})

            if case["input_sha256"] != summary["input_sha256"] or case["channel"] in summary["channels"]:
                raise ValueError(f"Conflicting accuracy channel for {key}")

            summary["channels"].append(case["channel"])

            if "measurement" in case:
                summary["different_outputs"] = case["different_outputs"][pair["right"]]

            for field in ("p99_ulp", "max_ulp"):
                summary[field] = max((x for x in (summary.get(field), pair[field]) if x is not None), default=None)

            for field in ("nonfinite_class_mismatches", "signed_zero_mismatches", "noncanonical_pairs"):
                summary[field] = summary.get(field, 0) + pair[field]

            summary["class"] = classification(summary)

    return comparisons


def quality_for(comparisons, case):
    key = case["precision"], case["workload"], case["variant"]

    return comparisons.get((*key, case["measurement"]), comparisons.get((*key, "throughput")))


def checked_dump(binary, folder, cases, measurement, order=None):
    command = "--dump" if measurement == "throughput" else "--dump-latency"
    env = os.environ.copy()
    env.pop("CCMATH_BENCHMARK_ORDER", None)

    if order:
        env["CCMATH_BENCHMARK_ORDER"] = str(order)

    subprocess.run([binary, command, folder], check=True, env=env)
    manifest = json.loads((folder / "manifest.json").read_bytes())
    expected = {(case["precision"], case["workload"], case["variant"]): case for case in cases
                if case["measurement"] == measurement}
    observed = {}

    for dataset in manifest["datasets"]:
        for provider, planes in dataset["output_planes"].items():
            key = dataset["precision"], dataset["workload"], provider

            if key not in expected or key in observed:
                raise ValueError(f"Unexpected output for {key}")

            case = expected[key]

            if (dataset["count"] != case["batch_size"] or sha256(folder / dataset["inputs"]) != case["input_sha256"]
                    or any(case[field] != dataset[field] for field in ("input_types", "output_types", "channels", "operation"))
                    or len(planes) != len(case["output_types"])):
                raise ValueError(f"Dump disagrees with timing inputs for {key}")

            observed[key] = [sha256(folder / name) for name in planes]

    if observed.keys() != expected.keys():
        raise ValueError(f"Incomplete output for {binary.name}")

    return manifest, observed


def retain_planes(target, datasets, folder, dataset, variant, *, copy=False):
    key = dataset["precision"], dataset["workload"]

    def retain(name):
        if copy:
            shutil.copyfile(folder / name, target / name)
        else:
            (target / name).hardlink_to(folder / name)

    if key not in datasets:
        datasets[key] = dict(dataset, output_planes={})
        datasets[key].pop("outputs", None)
        retain(dataset["inputs"])

    outputs = datasets[key]["output_planes"]

    if variant in outputs:
        raise ValueError(f"Duplicate provider for {key}")

    outputs[variant] = dataset["output_planes"][variant]

    for plane in outputs[variant]:
        retain(plane)


def check_paths(directory):
    directory = directory.resolve()
    batch = directory / "throughput"
    chain = directory / "latency"
    manifest = json.loads((batch / "manifest.json").read_bytes())
    differences = {}

    for dataset in manifest["datasets"]:
        counts = {}

        for variant, planes in dataset["output_planes"].items():
            indices = set()

            for name, kind in zip(planes, dataset["output_types"], strict=True):
                fmt = wire_format(kind, manifest)
                (left,), _ = report_accuracy.read_planes(batch, name, [fmt], dataset["count"])
                (right,), _ = report_accuracy.read_planes(chain, name, [fmt], dataset["count"])
                indices.update(i for i, (x, y) in enumerate(zip(left, right, strict=True)) if x != y)

            if not indices:
                raise ValueError(f"Identical outputs in path comparison for {variant}")

            counts[variant] = len(indices)

        differences[dataset["precision"], dataset["workload"]] = counts

    cases = []

    for path in (batch, chain):
        analysis = report_accuracy.analyze(path, suite=True, all_profiles=True)

        for case in analysis["cases"]:
            counts = differences[case["precision"], case["workload"]]
            cases.append(dict(case, measurement=path.name, different_outputs=counts))

    return cases, analysis["reference"]


def verify_paths(directory, accuracy, registration, checked):
    changed = {key for key, entry in checked.items() if "latency_outputs" in entry}

    if not changed and "path_checks" not in accuracy:
        return

    path_checks, _ = check_paths(directory / "path-checks")

    if not changed or json.loads(json.dumps(path_checks)) != accuracy.get("path_checks"):
        raise ValueError("Path evidence disagrees with recorded accuracy")

    verified = set()

    for case in path_checks:
        mode = case["measurement"]

        for provider in case["providers"]:
            key = case["precision"], case["workload"], "throughput", provider["id"]
            source = registration[key]
            field = "latency_outputs" if mode == "latency" else "outputs"
            channel = source["channels"].index(case["channel"])

            if (key not in changed or not checked[key]["checked_latency"] or
                    len(checked[key][field]) != len(source["channels"]) or
                    checked[key][field][channel] != provider["output_sha256"]):
                raise ValueError(f"Mismatched path checksum for {key}")

            verified.add((key, mode, case["channel"]))

    if verified != {(key, mode, channel) for key in changed for mode in ("throughput", "latency")
                    for channel in registration[key]["channels"]}:
        raise ValueError("Incomplete path checks")


def collect(binaries, registrations, output, *, subset=False):
    with TemporaryDirectory() as scratch:
        directory = Path(scratch)
        combined = {}
        changed = {}
        fingerprints = []

        for mode, binary in binaries.items():
            with TemporaryDirectory(dir=directory) as workspace:
                cases = registrations[mode]["cases"]
                folder = Path(workspace) / mode
                order = None

                if subset:
                    order = Path(workspace) / "cases.txt"
                    order.write_text("".join(row["name"] + "\n" for row in cases))

                manifest, throughput = checked_dump(binary, folder, cases, "throughput", order)
                chain = Path(workspace) / (mode + "-latency")
                _, latency = checked_dump(binary, chain, cases, "latency", order)
                mismatches = {key for key, hashes in latency.items() if hashes != throughput[key]}

                if mismatches:
                    datasets = {(d["precision"], d["workload"]): d for d in manifest.get("datasets", [])}

                    for key in mismatches:
                        dataset = datasets.get(key[:2])

                        if (not dataset or not report_accuracy.eligible(dataset, None, suite=True, all_profiles=True)
                                or not set(dataset["output_types"]) <= {"f32", "f64", "ld"}):
                            raise ValueError(f"Dependency chain changed outputs without a reference for {key}")

                    for measurement, hashes in (("throughput", throughput), ("latency", latency)):
                        replay = Path(workspace) / ("replay-" + measurement)

                        if checked_dump(binary, replay, cases, measurement, order)[1] != hashes:
                            raise ValueError(f"Unstable {measurement} outputs for {mode}")

                for key, hashes in throughput.items():
                    entry = {"precision": key[0], "workload": key[1], "variant": key[2],
                             "outputs": hashes, "checked_latency": key in latency}

                    if key in mismatches:
                        entry["latency_outputs"] = latency[key]

                    fingerprints.append(entry)

                for dataset in manifest["datasets"]:
                    for variant in dataset["output_planes"]:
                        if (dataset["precision"], dataset["workload"], variant) in mismatches:
                            for measurement, source in (("throughput", folder), ("latency", chain)):
                                destination = output / "path-checks" / measurement
                                destination.mkdir(parents=True, exist_ok=True)
                                retain_planes(destination, changed.setdefault(measurement, {}), source, dataset, variant, copy=True)
                        elif report_accuracy.eligible(dataset, None, suite=True):
                            retain_planes(directory, combined, folder, dataset, variant)

        write_json(output / "checksums.json", fingerprints)

        if not combined and not changed:
            return {}

        accuracy = {}

        if combined:
            write_json(directory / "manifest.json", dict(manifest, datasets=list(combined.values())))
            accuracy = report_accuracy.analyze(directory, suite=True)

        if changed:
            for measurement, datasets in changed.items():
                path = output / "path-checks" / measurement
                write_json(path / "manifest.json", dict(manifest, datasets=list(datasets.values())))

            accuracy["path_checks"], reference = check_paths(output / "path-checks")
            accuracy.setdefault("reference", reference)

        write_json(output / "accuracy.json", accuracy)

    return quality_by_case(accuracy)
