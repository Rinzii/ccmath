import argparse
import csv
import hashlib
import io
import json
import math
from pathlib import Path
from tempfile import NamedTemporaryFile

import numpy as np
from scipy import stats


UNIT_NS = {"ns": 1, "us": 1000, "ms": 1000000, "s": 1000000000}
MOVING_LENGTHS = (3, 5)


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(contents):
    return hashlib.sha256(contents).hexdigest()


def positive_integer(value):
    return type(value) is int and value > 0


def positive_number(value):
    return type(value) in (int, float) and math.isfinite(value) and value > 0


def declared_members(record):
    members = record.get("family_members")
    require(isinstance(members, list) and members and all(isinstance(m, str) and m.strip() for m in members),
            "The confirmatory family requires a nonempty list of member IDs")
    require(len(set(members)) == len(members), "Duplicate member in the declared confirmatory family")
    require(record.get("family_member") in members, "The current member is absent from the confirmatory family")

    return set(members)


def read_plan(directory):
    contents = (directory / "plan.json").read_bytes()
    plan = json.loads(contents)
    require(plan["schema_version"] == 1, "Unsupported plan schema")
    require(plan["phase"] in ("pilot", "confirmatory"), "Unknown measurement phase")

    if plan["phase"] == "confirmatory":
        declared_members(plan)

    require(positive_integer(plan["blocks"]), "Invalid block count")
    require(plan["groups"], "No comparison groups in plan")

    for field, filename in (("host_sha256", "host.json"), ("model_sha256", "model.json"),
                            ("build_evidence_sha256", "evidence/build.json"),
                            ("validation_manifest_sha256", "validation-manifest.json")):
        require(plan[field] == digest((directory / filename).read_bytes()), f"Frozen {filename} changed")

    groups = set()
    names = {}

    for group in plan["groups"]:
        group_id = group["id"]
        require(group_id and group_id not in groups, f"Duplicate or empty group {group_id!r}")
        groups.add(group_id)
        corpus = group["corpus_sha256"]
        require(isinstance(corpus, str) and len(corpus) == 64 and
                all(c in "0123456789abcdef" for c in corpus), f"Invalid corpus digest in {group_id}")

        labels = set()
        sizes = set()

        for case in group["cases"]:
            name, label = case["name"], case["implementation"]
            require(name and name not in names, f"Duplicate or empty case {name!r}")
            require(label and label not in labels, f"Duplicate or empty implementation in {group_id}")
            require(positive_integer(case["items_per_iteration"]), f"Invalid batch size for {name}")
            labels.add(label)
            sizes.add(case["items_per_iteration"])
            names[name] = group, case

        require(len(sizes) == 1, f"Missing cases or unequal batch sizes in {group_id}")
        pairs = set()

        for contrast in group["contrasts"]:
            first, second = contrast["candidate"], contrast["reference"]
            require(first != second and {first, second} <= labels,
                    f"Invalid contrast {first}/{second} in {group_id}")
            pair = frozenset((first, second))
            require(pair not in pairs, f"Duplicate contrast {first}/{second} in {group_id}")
            require(isinstance(contrast.get("test", True), bool), f"Invalid test flag in {group_id}")
            pairs.add(pair)

    return plan, digest(contents), names


def normalize(block, group, case, row):
    name = case["name"]
    require(not row.get("error_occurred") and not row.get("skipped") and not row.get("error_message") and not row.get("skip_message"),
            f"Block {block} failed or skipped {name}")
    require(row.get("repetitions", 1) == 1 and row.get("repetition_index", 0) == 0 and
            row.get("threads", 1) == 1, f"Unexpected repetition or thread count for {name}")
    require(positive_integer(row["iterations"]), f"Invalid iteration count for {name}")
    unit = row["time_unit"]
    require(unit in UNIT_NS, f"Unknown time unit {unit!r} for {name}")
    require(positive_number(row["real_time"]) and positive_number(row["cpu_time"]),
            f"Nonpositive or nonfinite timing for {name}")

    batch = case["items_per_iteration"]
    factor = UNIT_NS[unit] / batch
    elapsed, cpu = row["real_time"] * factor, row["cpu_time"] * factor
    require(positive_number(elapsed) and positive_number(cpu), f"Invalid normalized timing for {name}")
    rate = row["items_per_second"]
    require(positive_number(rate) and math.isclose(rate, 1e9 / elapsed, rel_tol=1e-5),
            f"Google Benchmark work rate disagrees with the planned batch for {name}")

    if "per_call" in row:
        inverse_rate = row["per_call"]
        require(positive_number(inverse_rate) and math.isclose(inverse_rate * 1e9, elapsed, rel_tol=1e-5),
                f"Inverse-rate counter disagrees with elapsed time for {name}")

    return {
        "block": block, "group": group["id"], "precision": group["precision"],
        "workload": group["workload"], "implementation": case["implementation"],
        "name": name, "corpus_sha256": group["corpus_sha256"], "items_per_iteration": batch,
        "iterations": row["iterations"], "items_per_second": rate, "time_unit": unit, "real_time": row["real_time"],
        "cpu_time": row["cpu_time"], "ns_per_result": elapsed, "cpu_ns_per_result": cpu,
        "measured_interval_seconds": row["iterations"] * row["real_time"] * UNIT_NS[unit] / 1e9,
    }


def observations(directory, plan, plan_hash, names):
    status_bytes = (directory / "run.json").read_bytes()
    status = json.loads(status_bytes)
    blocks = list(range(1, plan["blocks"] + 1))
    require(status["status"] == "complete" and status["completed_blocks"] == blocks,
            "The measurement campaign has incomplete blocks")
    require(status["plan_sha256"] == plan_hash, "The measurement plan changed after collection")

    raw = directory / "raw"
    expected = [f"block-{block:04}.json" for block in blocks]
    require(set(expected) == {path.name for path in raw.glob("block-*.json")},
            "Raw block files differ from the frozen plan")

    rows = []
    hashes = {}
    require([entry["block_id"] for entry in plan["schedule"]] == blocks,
            "The schedule must contain every block in chronological order")

    for block, filename, entry in zip(blocks, expected, plan["schedule"]):
        order = entry["order"]
        require(len(order) == len(names) and set(order) == names.keys(),
                f"Schedule for block {block} is not a permutation of its planned cases")

        contents = (raw / filename).read_bytes()
        hashes[filename] = digest(contents)
        require(status["raw_sha256"].get(f"raw/{filename}") == hashes[filename],
                f"Raw {filename} changed after collection")
        record = json.loads(contents)
        context = record["context"]
        require(context.get("plan_sha256") == plan_hash and str(context.get("block_id")) == str(block),
                f"{filename} has a different plan or block ID")
        require(context.get("block_stage", "measurement") == "measurement", f"{filename} is not a measurement block")
        require(context.get("library_build_type") != "debug" and "dry_run" not in context,
                f"{filename} was collected with a debug or dry-run configuration")

        by_name = {}

        for row in record["benchmarks"]:
            if row["run_type"] == "aggregate":
                continue

            require(row["run_type"] == "iteration", f"Unknown observation type in {filename}")
            name = row["name"]
            require(name in names and name not in by_name, f"Unexpected or repeated {name} in {filename}")
            group, case = names[name]
            by_name[name] = normalize(block, group, case, row)

        require(by_name.keys() == names.keys(), f"Missing cases in {filename}: {sorted(names.keys() - by_name.keys())}")
        require(list(by_name) == order, f"Observed case order differs from the frozen schedule in {filename}")

        for position, name in enumerate(order, 1):
            rows.append(by_name[name] | {"scheduled_position": position})

    return rows, hashes, digest(status_bytes)


def bootstrap_weights(blocks, resamples, length, rng):
    starts = rng.integers(blocks, size=(resamples, math.ceil(blocks / length)))
    indices = (starts[:, :, None] + np.arange(length)) % blocks
    indices = indices.reshape(resamples, -1)[:, :blocks]
    offsets = blocks * np.arange(resamples)[:, None]
    counts = np.bincount((indices + offsets).ravel(), minlength=resamples * blocks)

    return counts.reshape(resamples, blocks) / blocks


def interval(values):
    return np.quantile(values, (0.025, 0.975)).tolist()


def serial_stats(values):
    split = len(values) // 2
    lag = None

    if len(values) >= 3 and np.ptp(values[:-1]) and np.ptp(values[1:]):
        lag = float(np.corrcoef(values[:-1], values[1:])[0, 1])

    return {
        "lag1": lag,
        "sd_ns": float(values.std(ddof=1)) if len(values) > 1 else None,
        "first_half_mean_ns": float(values[:split].mean()) if split else None,
        "second_half_mean_ns": float(values[split:].mean()) if split else None,
    }


def summarize_group(group, rows, weights, phase, precision_target):
    cases = group["cases"]
    labels = [case["implementation"] for case in cases]
    by_case = {name: [] for name in labels}

    for row in rows:
        by_case[row["implementation"]].append((row["ns_per_result"], row["cpu_ns_per_result"]))

    elapsed, cpu = np.array([by_case[name] for name in labels]).T
    means = elapsed.mean(axis=0)
    boot = {k: w @ elapsed for k, w in weights.items()}
    cpu_boot = weights[1] @ cpu if 1 in weights else None
    timings = []

    for n, case in enumerate(cases):
        bounds = interval(boot[1][:, n]) if 1 in boot else None
        width = float(50 * (bounds[1] - bounds[0]) / means[n]) if bounds else None
        timings.append({
            **case, "mean_ns": float(means[n]), "ci_ns": bounds,
            "moving_ci_ns": {str(k): interval(boot[k][:, n]) if k in boot else None for k in MOVING_LENGTHS},
            "mean_cpu_ns": float(cpu[:, n].mean()),
            "ci_cpu_ns": interval(cpu_boot[:, n]) if cpu_boot is not None else None,
            "relative_half_width_pct": width,
            "time_order": serial_stats(elapsed[:, n]),
        })

    contrasts = []

    for contrast in group["contrasts"]:
        a, b = labels.index(contrast["candidate"]), labels.index(contrast["reference"])
        differences = elapsed[:, a] - elapsed[:, b]
        changes = {k: interval(100 * (sample[:, a] / sample[:, b] - 1)) for k, sample in boot.items()}
        ns = {k: interval(sample[:, a] - sample[:, b]) for k, sample in boot.items()}
        widths = {k: (bounds[1] - bounds[0]) / 2 for k, bounds in changes.items()}
        p, test_status = None, "pilot" if phase == "pilot" else "descriptive"

        if phase == "confirmatory" and contrast.get("test", True):
            test_status = "insufficient blocks"

        if phase == "confirmatory" and contrast.get("test", True) and len(differences) > 1:
            if np.all(differences == 0):
                p, test_status = 1.0, "all paired differences are zero"
            elif np.ptp(differences) > 0:
                p = float(stats.ttest_rel(elapsed[:, a], elapsed[:, b], alternative="two-sided").pvalue)
                require(math.isfinite(p), "Paired t-test failed on finite observations")
                test_status = "tested"
            else:
                test_status = "nonzero differences have zero sample variance"

        contrasts.append({
            **contrast, "test": contrast.get("test", True), "test_status": test_status,
            "p_raw": p, "p_holm": None, "direction": None,
            "change_pct": float(100 * (means[a] / means[b] - 1)), "ci_pct": changes.get(1),
            "moving_ci_pct": {str(k): changes.get(k) for k in MOVING_LENGTHS},
            "half_width_pct_points": widths.get(1),
            "moving_half_width_pct_points": {str(k): widths.get(k) for k in MOVING_LENGTHS},
            "precision_target_met": widths[1] <= precision_target if 1 in widths else None,
            "sensitivity_precision_target_met": max(widths.values()) <= precision_target if len(widths) == 3 else None,
            "difference_ns": float(differences.mean()), "difference_ci_ns": ns.get(1),
            "moving_difference_ci_ns": {str(k): ns.get(k) for k in MOVING_LENGTHS},
            "difference_time_order": serial_stats(differences),
        })

    return {k: v for k, v in group.items() if k not in ("cases", "contrasts")} | {
        "timings": timings, "contrasts": contrasts,
    }


def summarize(directory):
    plan, plan_hash, names = read_plan(directory)
    rows, hashes, run_hash = observations(directory, plan, plan_hash, names)
    blocks = plan["blocks"]
    seed = plan.get("bootstrap_seed", 2026120561)
    resamples = plan.get("bootstrap_resamples", 20000)
    require(positive_integer(resamples), "Invalid bootstrap resample count")
    precision_target = plan["target_relative_ci_half_width_pct"]
    require(positive_number(precision_target), "Invalid planned precision target")
    rng = np.random.default_rng(seed)
    weights = {k: bootstrap_weights(blocks, resamples, k, rng)
               for k in (1, *MOVING_LENGTHS) if blocks > k}
    groups = [summarize_group(g, [r for r in rows if r["group"] == g["id"]], weights, plan["phase"], precision_target)
              for g in plan["groups"]]
    summary = {
        "schema_version": 1, "phase": plan["phase"], "blocks": blocks, "plan_sha256": plan_hash,
        "raw_sha256": hashes, "run_sha256": run_hash, "bootstrap_seed": seed, "bootstrap_resamples": resamples,
        "target_relative_ci_half_width_pct": precision_target,
        "intervals": "Pointwise 95% percentile intervals. Moving blocks are circular and truncated to the planned block count.",
        "groups": groups,
    }

    if plan["phase"] == "confirmatory":
        summary.update(family_members=plan["family_members"], family_member=plan["family_member"])

    if "min_time_seconds" in plan:
        minimum = plan["min_time_seconds"]
        require(positive_number(minimum), "Invalid planned minimum timing interval")
        intervals = [row["measured_interval_seconds"] for row in rows]
        summary["calibration"] = {"planned_minimum_seconds": minimum, "shortest_measured_seconds": min(intervals),
                                  "observations_below_minimum": sum(value < minimum for value in intervals)}

    return summary, rows


def family_metadata(summaries):
    require(len({s["phase"] for s in summaries}) == 1, "Every member of a family must have the same phase")
    plans = [s["plan_sha256"] for s in summaries]
    require(len(set(plans)) == len(plans), "The same frozen plan appears twice in the Holm family")
    total = sum(c["test"] for s in summaries for g in s["groups"] for c in g["contrasts"])

    if summaries[0]["phase"] == "pilot":
        return {"planned_tests": total, "plan_sha256": plans}

    members = declared_members(summaries[0])
    require(all(declared_members(s) == members for s in summaries), "Inconsistent confirmatory family declarations")
    observed = [s["family_member"] for s in summaries]
    require(len(set(observed)) == len(observed), "Duplicate confirmatory family member supplied")
    require(set(observed) == members, "Supply exactly the members of the declared confirmatory family")
    by_member = dict(zip(observed, plans))

    return {"planned_tests": total, "members": sorted(members), "plan_sha256": [by_member[m] for m in sorted(members)]}


def validate_family(summaries):
    expected = family_metadata(summaries)
    require(all(s.get("family") == expected for s in summaries), "Summary family metadata differs from the frozen family")


def correct_family(summaries):
    metadata = family_metadata(summaries)

    for summary in summaries:
        summary["family"] = metadata

    if summaries[0]["phase"] != "confirmatory":
        return

    family = [c for s in summaries for g in s["groups"] for c in g["contrasts"] if c["test"]]
    previous = 0.0

    for index, contrast in enumerate(sorted(family, key=lambda c: c["p_raw"] if c["p_raw"] is not None else 1)):
        if contrast["p_raw"] is None:
            continue

        previous = min(1.0, max(previous, (len(family) - index) * contrast["p_raw"]))
        contrast["p_holm"] = previous
        bounds = [contrast["difference_ci_ns"], *contrast["moving_difference_ci_ns"].values()]

        if previous < 0.05 and all(bounds):
            if all(upper < 0 for _, upper in bounds):
                contrast["direction"] = "lower"
            elif all(lower > 0 for lower, _ in bounds):
                contrast["direction"] = "higher"


def publish(path, contents):
    with NamedTemporaryFile(dir=path.parent, delete=False) as f:
        f.write(contents)
        staged = Path(f.name)

    staged.replace(path)


def analyze(directories):
    require(len(set(d.resolve() for d in directories)) == len(directories), "Repeated campaign directory")
    campaigns = [summarize(d) for d in directories]
    correct_family([summary for summary, _ in campaigns])

    for directory, (summary, rows) in zip(directories, campaigns):
        output = directory / "analysis"
        output.mkdir(exist_ok=True)

        with io.StringIO(newline="") as stream:
            writer = csv.DictWriter(stream, fieldnames=rows[0].keys())
            writer.writeheader()
            writer.writerows(rows)
            csv_bytes = stream.getvalue().encode("utf-8")

        summary["observations_sha256"] = digest(csv_bytes)
        encoded = (json.dumps(summary, indent=2, allow_nan=False) + "\n").encode("utf-8")
        publish(output / "observations.csv", csv_bytes)
        publish(output / "summary.json", encoded)
        publish(output / "summary.sha256", (digest(encoded) + "\n").encode("ascii"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Analyze complete native benchmark blocks with paired pointwise intervals.")
    parser.add_argument("campaign", type=Path, nargs="+", help="Run directories in one prespecified Holm family")
    args = parser.parse_args()

    try:
        analyze(args.campaign)
    except (ValueError, OSError, KeyError, TypeError) as error:
        parser.exit(1, f"Analysis failed: {error}\n")
