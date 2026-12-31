from collections import defaultdict
from hashlib import sha256
import json
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo

import function_inputs
from function_labels import TYPE_NAMES, signature_types
import pow_inputs
from report_data import PROFILES, canonical
from suite import DEFAULT, bootstrap_draws


def distribution_labels(name):
    labels = dict(PROFILES)

    if name == "pow":
        labels.update(pow_inputs.RUNTIME)
        labels.update({key: item[0] for section in (pow_inputs.FIXED, pow_inputs.REPOSITORY, pow_inputs.HARD_INPUTS)
                       for key, item in section.items()})
        labels.update(ordinary="Common", stock="Original sample", fresh="Fresh sample")
    else:
        labels.update(pair for panel in function_inputs.WORKLOADS.get(name, ()) for pair in panel)

    return labels


def descriptor(row):
    args, outputs = signature_types(row["symbol"], row["workload"], row["input_types"], row["output_types"])
    typ = row["precision"]

    if row["family"] in ("application", "control"):
        signature = TYPE_NAMES[typ]
    else:
        signature = f"({', '.join(args)}) returns {outputs[0]}"

    return {"id": row["case_id"], "name": row["symbol"].removeprefix("ccm::"), "family": row["family"],
            "precision": typ, "signature": signature, "primary": canonical(row)}


def measurements(modes):
    provider = {}

    for mode, row in modes.items():
        quality = row["accuracy"]

        if quality and (mode == "throughput" or "different_outputs" in quality):
            record = {key: quality[key] for key in (
                "class", "nonfinite_class_mismatches", "noncanonical_pairs", "signed_zero_mismatches", "different_outputs")
                if key in quality}

            for key in ("p99_ulp", "max_ulp"):
                record[key] = str(quality[key]) if quality[key] is not None else None

            provider["accuracy" if mode == "throughput" else "latencyAccuracy"] = record

        item = {**row["blocks"], "median": row["ns"], "counters": row["counters"], "speedup": row["speedup"]}

        if "input_change" in row:
            item["inputChange"] = row["input_change"]

        provider[mode] = item

    return provider


def write_json(archive, path, contents):
    blob = json.dumps(contents, allow_nan=False, separators=(",", ":")).encode()
    archive.writestr(ZipInfo(path), blob, compress_type=ZIP_DEFLATED)


def write_observations(path, runs, view):
    catalog = {key: view[key] for key in ("version", "providers", "order", "baselines", "palette", "types", "families")}
    catalog["summarySha256"] = sha256(json.dumps(view, allow_nan=False, separators=(",", ":")).encode()).hexdigest()
    catalog["families"] = dict(catalog["families"], control="Loop controls")
    catalog["runs"] = []

    with ZipFile(path, "w") as archive:
        for index, (run, summary) in enumerate(zip(runs, view["runs"], strict=True)):
            manifest = run["manifest"]
            config = manifest["configuration"]
            info = {key: value for key, value in summary.items() if key not in ("series", "samples", "families")}
            info.update(configuration=config, started=manifest["started"], corpus=manifest["corpus_sha256"],
                        reference=run["reference"], cases=[], units={"wall": "ns/result", "cpu": "ns/result",
                                                                      "iterations": "batches", "position": "order in block, from 1"})
            catalog["runs"].append(info)
            draws = bootstrap_draws(config["blocks"], config["resamples"], config["seed"])
            write_json(archive, f"{index}/draws.json", draws.tolist())
            families = defaultdict(dict)

            for (_, case, profile), providers in run["groups"].items():
                primary = providers[DEFAULT]["throughput"]
                family = families[primary["family"]]

                if case not in family:
                    info["cases"].append(descriptor(primary))
                    family[case] = {"calls": {}, "profiles": {}}

                entry = family[case]
                sample = run["inputs"][primary["workload"]]
                label = distribution_labels(primary["symbol"].removeprefix("ccm::"))[profile]

                if primary["family"] == "application":
                    label = "Independent inputs" if profile == "ordinary" else "Correlated inputs"

                item = dict(sample, label=label, seed=str(sample["seed"]), providers={})
                entry["profiles"][profile] = item

                for key, modes in providers.items():
                    if key not in entry["calls"]:
                        entry["calls"][key] = {mode: {field: row[field] for field in (
                            "symbol", "source_symbol", "source_expression", "targets", "instructions", "imports") if field in row}
                            for mode, row in modes.items()}

                    item["providers"][key] = measurements(modes)

            for family, section in families.items():
                write_json(archive, f"{index}/{family}.json", section)

        write_json(archive, "index.json", catalog)
