import argparse
import json
from pathlib import Path
import subprocess
import sys

from environment import host_info, sha256, write_json
from pr_functions import changed_functions
from pr_measure import measure


BENCHMARKS = Path(__file__).resolve().parents[1]
STANDARD = BENCHMARKS / "src" / "standard"
sys.path.insert(0, str(STANDARD))
from registry import load_families


def revision(root):
    return subprocess.check_output(["git", "-C", root, "rev-parse", "HEAD"], text=True).strip()


def math_symbols(names):
    return {name for name in names if not name.startswith("ccm::ext::")}


def selection(root, sha, symbols, fallback):
    catalog = root / "benchmarks/src/standard/families"
    has_catalog = catalog.is_dir()

    if not has_catalog:
        catalog = fallback

    rows = {row["name"]: row for family in load_families(families_dir=catalog).values()
            for row in family if row["symbol"] in symbols}
    missing = symbols - {row["symbol"] for row in rows.values()}

    if missing and has_catalog:
        raise ValueError("Missing public benchmark descriptors for " + ", ".join(sorted(missing)))

    return {"source": str(root), "revision": sha, "families": str(catalog),
            "symbols": sorted(symbols - missing), "cases": sorted(rows), "unmeasured": sorted(missing)}, rows


def plan(main, pr):
    main, pr = main.resolve(), pr.resolve()
    base_sha, pr_sha = revision(main), revision(pr)
    base_names, pr_names = map(math_symbols, changed_functions(main, pr, base_sha, pr_sha))

    if not base_names and not pr_names:
        return {}

    fallback = pr / "benchmarks/src/standard/families"

    if not fallback.is_dir():
        fallback = STANDARD / "families"

    base, base_rows = selection(main, base_sha, base_names, fallback)
    candidate, pr_rows = selection(pr, pr_sha, pr_names, fallback)
    retired = [name for name in base["cases"] if name not in pr_rows and base_rows[name]["symbol"] in candidate["symbols"]]

    if retired:
        base["retired"] = retired
        base["cases"] = sorted(base_rows.keys() - set(retired))
        base["symbols"] = sorted({base_rows[name]["symbol"] for name in base["cases"]})

    for name in base_rows.keys() & pr_rows.keys():
        for field in ("symbol", "ccm", "inputs", "outputs", "domains", "channels"):
            if base_rows[name][field] != pr_rows[name][field]:
                raise ValueError(f"Benchmark {name} changed its {field} definition. Give the new workload a distinct name.")

    return {"main": base, "pr": candidate}


def build(side, directory):
    if not side["cases"]:
        return None

    subprocess.run(["cmake", "-S", BENCHMARKS / "pr", "-B", directory, "-G", "Ninja",
                    "-DCMAKE_BUILD_TYPE=Release", "-DCCM_PR_SOURCE_DIR=" + side["source"],
                    "-DCCM_PR_FAMILIES_DIR=" + side["families"], "-DCCM_PR_CASES=" + ";".join(side["cases"])], check=True)
    subprocess.run(["cmake", "--build", directory, "--target", "ccm_benchmark_standard", "--parallel", "4"], check=True)

    return directory / "ccm_benchmark_standard"


def comparison_side(side):
    if revision(side["source"]) != side["revision"]:
        raise ValueError("Benchmark source revision changed after selection")

    symbols = set(side["symbols"] + side["unmeasured"])
    retained = math_symbols(symbols)

    if retained == symbols:
        return side

    if not retained:
        return {**side, "symbols": [], "cases": [], "unmeasured": []}

    return selection(Path(side["source"]), side["revision"], retained, Path(side["families"]))[0]


def compare(planned, directory, *, evidence=None, stabilize=False):
    if not planned or not any(math_symbols(side["symbols"] + side["unmeasured"]) for side in planned.values()):
        return "No public function benchmarks were affected.\n"

    main, pr = comparison_side(planned["main"]), comparison_side(planned["pr"])

    base_binary = build(main, directory / "main")
    pr_binary = build(pr, directory / "pr")

    if base_binary or pr_binary:
        if stabilize:
            from stability import stable_host

            host = stable_host(None)
        elif evidence is not None:
            host = host_info(None)

        report = measure(base_binary, pr_binary, set(main["symbols"]), set(pr["symbols"]), evidence=evidence)

        if evidence is not None:
            builds = {}

            for side, binary, config in (("main", base_binary, main), ("pr", pr_binary, pr)):
                if binary:
                    commands = json.loads((directory / side / "compile_commands.json").read_bytes())
                    builds[side] = {"revision": config["revision"], "binary_sha256": sha256(binary), "compilation": commands}

            write_json(evidence / "environment.json", {"host": host, "builds": builds})
    else:
        report = "No timings are available for the selected functions.\n"

    if main.get("retired"):
        report += "\nRetired workloads excluded from comparison\n\n"
        report += "".join(f"- {name}\n" for name in main["retired"])

    unmeasured = sorted(set(main["unmeasured"]) | set(pr["unmeasured"]))

    if unmeasured:
        report += "\nFunctions without workloads on revisions that predate the benchmark catalog\n\n"

        for symbol in unmeasured:
            sides = ", ".join(label for label, side in (("main", main), ("PR", pr)) if symbol in side["unmeasured"])
            report += f"- `{symbol}` ({sides})\n"

    return report + f"\nBase {main['revision'][:12]}, candidate {pr['revision'][:12]}.\n"


def main():
    parser = argparse.ArgumentParser()
    commands = parser.add_subparsers(dest="command", required=True)
    select = commands.add_parser("select")
    select.add_argument("main_tree", type=Path)
    select.add_argument("pr_tree", type=Path)
    run = commands.add_parser("compare")
    run.add_argument("plan", type=Path)
    run.add_argument("build_directory", type=Path)
    run.add_argument("summary", type=Path)
    run.add_argument("--evidence", type=Path)
    run.add_argument("--stabilize", action="store_true")
    args = parser.parse_args()

    if args.command == "select":
        print(json.dumps(plan(args.main_tree, args.pr_tree)))
    else:
        report = compare(json.loads(args.plan.read_text()), args.build_directory, evidence=args.evidence, stabilize=args.stabilize)

        with args.summary.open("a", encoding="utf-8") as summary:
            summary.write(report)


if __name__ == "__main__":
    main()
