import argparse
import datetime
import json
import math
import os
import random
import subprocess
import sys
import tempfile
from pathlib import Path

from environment import build_evidence, host_info, sha256, write_json
from public_api import NATIVE_LIBRARIES


EXCLUDED_VARIANTS = {"mpfr", "ccmath_builtin"}
SAMPLE_SECONDS = 0.01
WARMUP_SECONDS = 0.003
UNITS_PER_SECOND = {"ns": 1e9, "us": 1e6, "ms": 1e3, "s": 1}


def now():
    return datetime.datetime.now(datetime.timezone.utc).isoformat()


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def speed_tenths(ratio):
    return math.floor(ratio * 1000 + 0.5) - 1000


def speed_change(ratio):
    tenths = speed_tenths(ratio)

    if not tenths:
        return "0%"

    if tenths == -1000:
        return "≈−100%"

    sign = "+" if tenths > 0 else "−"
    amount = abs(tenths) / 10

    return f"{sign}{amount:g}%"


def options(argv):
    parser = argparse.ArgumentParser(description="Collect sequential randomized complete Google Benchmark blocks.")
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True, help="New campaign directory")
    parser.add_argument("--phase", choices=["pilot", "confirmatory"], required=True)
    parser.add_argument("--blocks", type=int)
    parser.add_argument("--warmup-blocks", type=int)
    parser.add_argument("--min-time", type=float, default=0.5, help="Google Benchmark calibration duration in seconds")
    parser.add_argument("--warmup", type=float, default=0.25, help="Per-case warmup duration in seconds")
    parser.add_argument("--cpu", type=int)
    parser.add_argument("--seed", type=int)
    parser.add_argument("--bootstrap-seed", type=int, default=2026120561)
    parser.add_argument("--precision", nargs="+")
    parser.add_argument("--workload", nargs="+")
    parser.add_argument("--no-comparisons", action="store_true", help="Require an executable built with CCM_BENCHMARK_COMPARISONS=OFF")
    parser.add_argument("--pilot", type=Path)
    parser.add_argument("--family-members", nargs="+", help="Pilot plan digests for the full confirmatory family (binary digests for runs without pilots)")
    parser.add_argument("--sample-size-rationale")
    parser.add_argument("--target-relative-ci-half-width-pct", type=float)
    args = parser.parse_args(argv)

    if args.seed is None:
        args.seed = 2026120573 if args.phase == "pilot" else 2026120574

    if args.phase == "confirmatory":
        if args.blocks is None or not (args.sample_size_rationale or "").strip():
            parser.error("a confirmatory campaign needs --blocks and --sample-size-rationale")

        if args.pilot is None and args.target_relative_ci_half_width_pct is None:
            parser.error("supply the --pilot directory or a prospective --target-relative-ci-half-width-pct")
    elif args.pilot or args.family_members:
        parser.error("--pilot and --family-members apply to confirmatory runs")

    if args.blocks is None:
        args.blocks = 10

    if args.warmup_blocks is None:
        args.warmup_blocks = 2 if args.phase == "confirmatory" else 0

    if args.blocks < (6 if args.phase == "confirmatory" else 1) or args.warmup_blocks < 0:
        parser.error("invalid number of blocks for the selected phase")

    if args.target_relative_ci_half_width_pct is None:
        args.target_relative_ci_half_width_pct = 5.0

    for value in (args.min_time, args.warmup, args.target_relative_ci_half_width_pct):
        if not math.isfinite(value) or value <= 0:
            parser.error("durations and precision target must be finite and positive")

    args.binary = args.binary.resolve(strict=True)
    args.build_dir = args.build_dir.resolve(strict=True)
    args.output = args.output.resolve()

    return args


def contrasts(implementations):
    peers = (*NATIVE_LIBRARIES, "boost_math")
    reference = "ccmath_public"
    planned = [(reference, peer) for peer in peers]

    if "ccmath_generic" in implementations:
        reference = "ccmath_generic"
        planned.extend((reference, peer) for peer in peers)
        planned.append(("ccmath_public", reference))

    pairs = {(a, b): True for a, b in planned if a in implementations and b in implementations}

    if reference in implementations:
        for other in implementations:
            if other not in EXCLUDED_VARIANTS and other != reference and (other, reference) not in pairs:
                pairs.setdefault((reference, other), False)

    if "ccmath_public" in implementations:
        for peer in ("gcem", "gcem_integer"):
            if peer in implementations:
                pairs.setdefault(("ccmath_public", peer), False)

    return [{"candidate": a, "reference": b, "test": formal} for (a, b), formal in pairs.items()]


def group_cases(model, inputs, precisions, workloads):
    if model["timing_backend"] != "google_benchmark":
        raise ValueError("native timing requires a Google Benchmark build")

    for field, requested in (("precision", precisions), ("workload", workloads)):
        unknown = set(requested or ()) - {case[field] for case in model["cases"]}

        if unknown:
            raise ValueError(f"unknown {field}: {sorted(unknown)}")

    grouped = {}
    signatures = {}
    seen = set()

    for case in model["cases"]:
        precision, workload, name = case["precision"], case["workload"], case["name"]

        if case["variant"] in EXCLUDED_VARIANTS:
            continue

        if (precisions and precision not in precisions) or (workloads and workload not in workloads):
            continue

        if name in seen or not name.endswith("/real_time"):
            raise ValueError(f"invalid or duplicate elapsed-time case {name!r}")

        seen.add(name)
        key = (precision, workload)
        signature = tuple(case.get(field) for field in ("operation", "symbol", "input_types", "output_types", "channels"))

        if signatures.setdefault(key, signature) != signature:
            raise ValueError(f"Different typed signatures in {precision}/{workload}")

        batch_size = case.get("batch_size", model["batch_size"])

        if type(batch_size) is not int or batch_size <= 0:
            raise ValueError(f"invalid batch size for {name}")

        identity = {field: case[field] for field in ("operation", "symbol", "comparison_unavailable", "source_library", "source_symbol") if field in case}
        grouped.setdefault(key, []).append({"name": name, "implementation": case["variant"],
                                            "items_per_iteration": batch_size, "category": case["category"], **identity})

    groups = []

    for (precision, workload), cases in grouped.items():
        implementations = [c["implementation"] for c in cases]

        if len(set(implementations)) != len(cases) or len({case["items_per_iteration"] for case in cases}) != 1:
            raise ValueError(f"duplicate implementations or unequal batch sizes in {precision}/{workload}")

        group = {"id": f"{precision}/{workload}", "precision": precision, "workload": workload,
                 "corpus_sha256": inputs[f"{precision}_{workload}.inputs.bin"], "cases": cases,
                 "contrasts": contrasts(implementations) if model.get("comparisons_enabled", True) else []}

        if len(cases) == 1:
            group["comparison_unavailable"] = cases[0].get("comparison_unavailable", "No second implementation registered")

        groups.append(group)

    if not groups:
        raise ValueError("no complete comparison groups selected")

    return groups


def comparison_family(member, members):
    members = sorted(members or [member])

    if any(len(value) != 64 or any(c not in "0123456789abcdef" for c in value) for value in members):
        raise ValueError("Comparison family members must be SHA-256 digests")

    if member not in members or len(members) != len(set(members)):
        raise ValueError("The comparison family must include this acquisition exactly once and have unique members")

    return {"family_member": member, "family_members": members}


def balanced_orders(items, rng):
    size = len(items)
    offsets = [i // 2 if i % 2 == 0 else -(i + 1) // 2 for i in range(size)]

    while size:
        shuffled = rng.sample(items, size)

        for shifts in (offsets, offsets[::-1]) if size % 2 else (offsets,):
            for start in rng.sample(range(size), size):
                yield [shuffled[(start + shift) % size] for shift in shifts]


def schedule(groups, count, rng):
    group_orders = balanced_orders(range(len(groups)), rng)
    case_orders = [balanced_orders(group["cases"], rng) for group in groups]
    blocks = []

    for number in range(1, count + 1):
        order = []

        for index in next(group_orders):
            order.extend(case["name"] for case in next(case_orders[index]))

        blocks.append({"block_id": number, "order": order})

    return blocks


class InterruptedMeasurement(ValueError):
    pass


def wall_gap_seconds(row):
    return (row["real_time"] - row["cpu_time"]) * row["iterations"] / UNITS_PER_SECOND[row["time_unit"]]


def verify_block(path, order, block_id, plan_hash, expected_environment, *, library_build_types=("release",)):
    document = read_json(path)
    context = document["context"]

    if context.get("plan_sha256") != plan_hash or str(context.get("block_id")) != str(block_id):
        raise ValueError(f"{path.name}: wrong block or plan identity")

    if context.get("library_build_type") not in library_build_types or "dry_run" in context:
        raise ValueError(f"{path.name}: expected native measurement with Google Benchmark library mode {library_build_types}")

    for name, value in expected_environment.items():
        if context.get(name) != value:
            raise ValueError(f"{path.name}: {name} differs from the validated executable environment")

    iterations = [r for r in document["benchmarks"] if r.get("run_type") == "iteration"]

    if [r["name"] for r in iterations] != order:
        raise ValueError(f"{path.name}: missing, repeated, or out-of-order observation")

    interruption = None

    for row in iterations:
        if row.get("error_occurred") or row.get("skipped") or row.get("error_message") or row.get("skip_message"):
            raise ValueError(f"{path.name}: failed or skipped case {row['name']}")

        if row.get("threads") != 1 or row.get("repetitions", 1) != 1 or row.get("repetition_index", 0) != 0:
            raise ValueError(f"{path.name}: unexpected threads or repetitions for {row['name']}")

        if row.get("time_unit") not in UNITS_PER_SECOND or type(row.get("iterations")) is not int or row["iterations"] < 1:
            raise ValueError(f"{path.name}: invalid timing unit or iteration count")

        for field in ("real_time", "cpu_time", "items_per_second"):
            value = row.get(field)

            if type(value) not in (float, int) or not math.isfinite(value) or value < 0 or (value == 0 and field != "cpu_time"):
                raise ValueError(f"{path.name}: {row['name']} has invalid {field} {value!r}")

        gap = wall_gap_seconds(row)

        if row["cpu_time"] == 0:
            interruption = f"{path.name}: no recorded CPU time for {row['name']}"
        elif gap > 1 and row["real_time"] > 2 * row["cpu_time"]:
            interruption = f"{path.name}: interrupted measurement for {row['name']} ({gap:.2f} s off CPU)"

    if interruption:
        raise InterruptedMeasurement(interruption)

    return document


def collect(args, state):
    root = args.output
    host = host_info(args.cpu)
    host["compiler"] = build_evidence(args.binary, args.build_dir, root / "evidence")
    write_json(root / "host.json", host)

    environment = {k: v for k, v in os.environ.items() if not k.startswith(("BENCHMARK_", "CCMATH_BENCHMARK_ORDER"))}
    describe = subprocess.run([args.binary, "--describe"], check=True, capture_output=True, env=environment)
    (root / "model.json").write_bytes(describe.stdout)
    model = read_json(root / "model.json")
    comparisons_enabled = model.get("comparisons_enabled", model.get("timing_references") != [])

    if args.no_comparisons and comparisons_enabled:
        raise ValueError("--no-comparisons requires a benchmark built with -DCCM_BENCHMARK_COMPARISONS=OFF")

    libraries = {case["source_library"] for case in model["cases"] if case["variant"] in NATIVE_LIBRARIES}
    external_libraries = {path: sha256(Path(path)) for path in sorted(libraries)}
    fp_flags = (model["ftz"], model["daz"])

    if model["timing_backend"] != "google_benchmark" or model["rounding"] != "nearest" or any(v is True for v in fp_flags):
        raise ValueError("native timing requires nearest rounding with FTZ/DAZ disabled")

    if args.phase == "confirmatory" and any(v is not False for v in fp_flags):
        raise ValueError("confirmatory timing requires observable disabled FTZ and DAZ")

    expected_environment = {"timing_backend": model["timing_backend"], "rounding": model["rounding"],
                            "ftz": json.dumps(model["ftz"]), "daz": json.dumps(model["daz"])}
    corpus_manifest = Path(model["corpus_directory"]) / "corpus.json"
    (root / "corpus.json").write_bytes(corpus_manifest.read_bytes())
    validation = root / "validation"
    binary_hash = sha256(args.binary)

    with (root / "validation.log").open("wb") as log:
        subprocess.run([args.binary, "--dump", validation], check=True, stdout=log, stderr=subprocess.STDOUT, env=environment)

    manifest = {"binary_sha256": binary_hash, "dump_manifest_sha256": sha256(validation / "manifest.json"),
                "inputs": {p.name: sha256(p) for p in sorted(validation.glob("*.inputs.bin"))},
                "outputs": {p.name: sha256(p) for p in sorted(validation.glob("*.bin"))
                            if not p.name.endswith(".inputs.bin")}}

    if not manifest["outputs"]:
        raise ValueError("validation dump contains no kernel outputs")

    for dataset in read_json(root / "corpus.json")["datasets"]:
        filename = f"{dataset['precision']}_{dataset['profile']}.inputs.bin"

        if manifest["inputs"].get(filename) != dataset["binary_sha256"]:
            raise ValueError(f"saved input bytes disagree with the corpus specification: {filename}")

    write_json(root / "validation-manifest.json", manifest)
    groups = group_cases(model, manifest["inputs"], args.precision, args.workload)
    corpus_paths = {}

    for case in model["cases"]:
        source = case.get("input_file")

        if not source and model.get("corpus_directory"):
            source = Path(model["corpus_directory"]) / f"{case['precision']}_{case['workload']}.bin"

        if source:
            corpus_paths[Path(source)] = manifest["inputs"][f"{case['precision']}_{case['workload']}.inputs.bin"]

    pilot_hash = None

    if args.pilot:
        pilot_plan = read_json(args.pilot / "plan.json")
        pilot_run = read_json(args.pilot / "run.json")
        pilot_host = read_json(args.pilot / "host.json")
        pilot_hash = sha256(args.pilot / "plan.json")

        if (pilot_plan["phase"] != "pilot" or pilot_run["status"] != "complete" or pilot_run["plan_sha256"] != pilot_hash
                or sha256(args.pilot / "host.json") != pilot_plan["host_sha256"]
                or pilot_plan["binary_sha256"] != binary_hash or pilot_plan["groups"] != groups
                or pilot_plan.get("external_libraries", {}) != external_libraries):
            raise ValueError("pilot must be complete and match this executable, corpus and comparison matrix")

        host_keys = ("system", "kernel", "cpu_model", "machine", "selected_cpu", "compiler")

        if any(host[key] != pilot_host[key] for key in host_keys):
            raise ValueError("pilot must use the same host configuration, compiler and CPU placement")

    rng = random.Random(args.seed)
    warmups = schedule(groups, args.warmup_blocks, rng)
    measured = schedule(groups, args.blocks, rng)
    plan = {"schema_version": 1, "phase": args.phase, "created_at": now(), "binary": args.binary.name,
            "binary_sha256": binary_hash, "comparisons_enabled": comparisons_enabled, "external_libraries": external_libraries,
            "blocks": args.blocks, "warmup_blocks": args.warmup_blocks,
            "min_time_seconds": args.min_time, "warmup_seconds": args.warmup,
            "randomization_seed": args.seed, "bootstrap_seed": args.bootstrap_seed, "bootstrap_resamples": 20000,
            "target_relative_ci_half_width_pct": args.target_relative_ci_half_width_pct,
            "sample_size_rationale": args.sample_size_rationale, "pilot_plan_sha256": pilot_hash,
            "host_sha256": sha256(root / "host.json"), "model_sha256": sha256(root / "model.json"),
            "corpus_manifest_sha256": sha256(root / "corpus.json"),
            "floating_point_controls": "observed" if all(v is False for v in fp_flags) else "partially unobservable",
            "validation_manifest_sha256": sha256(root / "validation-manifest.json"),
            "build_evidence_sha256": sha256(root / "evidence/build.json"),
            "groups": groups, "warmup_schedule": warmups, "schedule": measured}

    if args.phase == "confirmatory":
        plan.update(comparison_family(pilot_hash or binary_hash, args.family_members))

    write_json(root / "plan.json", plan)
    plan_hash = sha256(root / "plan.json")
    state["plan_sha256"] = plan_hash
    write_json(root / "run.json", state)

    for directory, blocks in (("warmup", warmups), ("raw", measured)):
        (root / directory).mkdir()
        stage = "warmup" if directory == "warmup" else "measurement"

        for block in blocks:
            for source, expected in corpus_paths.items():
                if sha256(source) != expected:
                    raise ValueError(f"corpus differs from the validation dump: {source}")

            if sha256(args.binary) != binary_hash:
                raise ValueError("benchmark executable changed during collection")

            number = block["block_id"]
            path = root / directory / f"block-{number:04d}.json"
            order_path = path.with_suffix(".order")
            order_path.write_text("\n".join(block["order"]) + "\n", encoding="utf-8")
            command = [str(args.binary), "--benchmark_repetitions=1", "--benchmark_enable_random_interleaving=false",
                       "--benchmark_report_aggregates_only=false", f"--benchmark_min_time={args.min_time:.12f}s",
                       f"--benchmark_min_warmup_time={args.warmup:.12f}", "--benchmark_out_format=json",
                       f"--benchmark_out={path}",
                       f"--benchmark_context=plan_sha256={plan_hash},block_id={number},block_stage={stage}"]
            environment["CCMATH_BENCHMARK_ORDER"] = str(order_path)
            evidence = {"block_id": number, "section": directory, "started_at": now(), "command": command}
            state["invocations"].append(evidence)
            write_json(root / "run.json", state)

            with path.with_suffix(".log").open("wb") as log:
                completed = subprocess.run(command, stdout=log, stderr=subprocess.STDOUT, env=environment)

            evidence.update(returncode=completed.returncode, ended_at=now())
            completed.check_returncode()
            verify_block(path, block["order"], number, plan_hash, {**expected_environment, "block_stage": stage})

            if directory == "raw":
                state["completed_blocks"].append(number)
                state["raw_sha256"][str(path.relative_to(root))] = sha256(path)

            write_json(root / "run.json", state)

    for source, expected in corpus_paths.items():
        if sha256(source) != expected:
            raise ValueError(f"corpus changed during final block: {source}")

    if sha256(args.binary) != binary_hash:
        raise ValueError("benchmark executable changed during final block")

    for path, digest in external_libraries.items():
        if sha256(Path(path)) != digest:
            raise ValueError(f"external math library changed during the campaign: {path}")

    state["status"] = "complete"


def main(argv=None):
    import fcntl

    args = options(argv)
    args.output.mkdir(parents=True, exist_ok=False)
    state = {"status": "running", "started_at": now(), "completed_blocks": [], "raw_sha256": {}, "invocations": []}
    write_json(args.output / "run.json", state)

    try:
        lock_path = Path(tempfile.gettempdir()) / f"ccmath-benchmark-{os.getuid()}.lock"

        with lock_path.open("a") as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            collect(args, state)
    except (Exception, KeyboardInterrupt) as exc:
        state.update(status="failed", error=f"{type(exc).__name__}: {exc}")

        raise
    finally:
        state["ended_at"] = now()
        write_json(args.output / "run.json", state)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
