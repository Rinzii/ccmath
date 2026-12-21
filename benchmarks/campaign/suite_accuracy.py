import json
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from environment import sha256, write_json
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
    for case in accuracy.get("cases", []):
        for pair in case["pairs"]:
            key = case["precision"], case["workload"], pair["right"]
            summary = comparisons.setdefault(key, {"input_sha256": case["input_sha256"], "channels": []})
            if case["input_sha256"] != summary["input_sha256"] or case["channel"] in summary["channels"]:
                raise ValueError(f"Conflicting accuracy channel for {key}")

            summary["channels"].append(case["channel"])
            for field in ("p99_ulp", "max_ulp"):
                summary[field] = max((x for x in (summary.get(field), pair[field]) if x is not None), default=None)

            for field in ("nonfinite_class_mismatches", "signed_zero_mismatches", "noncanonical_pairs"):
                summary[field] = summary.get(field, 0) + pair[field]

            summary["class"] = classification(summary)

    return comparisons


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
                    or len(planes) != len(case["output_types"])):
                raise ValueError(f"Dump disagrees with timing inputs for {key}")

            observed[key] = [sha256(folder / name) for name in planes]

    if observed.keys() != expected.keys():
        raise ValueError(f"Incomplete output for {binary.name}")

    return manifest, observed


def collect(binaries, registrations, output, *, subset=False):
    with TemporaryDirectory() as scratch:
        directory = Path(scratch)
        combined = {}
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
                _, latency = checked_dump(binary, Path(workspace) / (mode + "-latency"), cases, "latency", order)
                for key, hashes in latency.items():
                    if hashes != throughput[key]:
                        raise ValueError(f"Dependency chain changed outputs for {key}")

                for key, hashes in throughput.items():
                    fingerprints.append({"precision": key[0], "workload": key[1], "variant": key[2],
                                         "outputs": hashes, "checked_latency": key in latency})

                for dataset in manifest["datasets"]:
                    if not report_accuracy.eligible(dataset, None, suite=True):
                        continue

                    key = dataset["precision"], dataset["workload"]
                    if key not in combined:
                        combined[key] = dict(dataset, output_planes={})
                        (directory / dataset["inputs"]).hardlink_to(folder / dataset["inputs"])

                    for variant, planes in dataset["output_planes"].items():
                        if variant in combined[key]["output_planes"]:
                            raise ValueError(f"Duplicate provider for {key}")

                        combined[key]["output_planes"][variant] = planes
                        for plane in planes:
                            (directory / plane).hardlink_to(folder / plane)

        write_json(output / "checksums.json", fingerprints)
        if not combined:
            return {}

        write_json(directory / "manifest.json", dict(manifest, datasets=list(combined.values())))
        accuracy = report_accuracy.analyze(directory, suite=True)
        write_json(output / "accuracy.json", accuracy)

    return quality_by_case(accuracy)
