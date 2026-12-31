import argparse
import json
import subprocess
import sys
import tempfile
from pathlib import Path

from native_cmake import executable_path, test_executables
from oracle_failures import mismatch_signatures, write_report

PREFIX = "ccmath-rigorous-"


def campaigns(coremath, cross_libm):
    expected = {}

    def add(name, args="", *, target=None):
        expected[name] = (target or name, args.split())

    add("mpfr-references")
    add("mpfr-reductions")

    for name in (
        "user-loops", "sqrt-extended", "packed-sqrt", "packed-remainders",
        "tangent", "atan", "erf", "sincos", "asin", "small-correction",
        "small-powers", "common-fma", "exact-fma",
        "rounding",
        "hypot",
    ):
        add("mpfr-" + name)

    add("mpfr-public")
    add("mpfr-logaddexp")
    add("mpfr-big-int")
    add("mpfr-pow", "--mode=quick --path=public_default --log-output=mpfr-pow-double-public_default.json")
    add("mpfr-pow-generic", "--mode=quick --path=generic_runtime,generic_modeled_domain "
        "--log-output=mpfr-pow-double-generic.json", target="mpfr-pow")
    add("mpfr-powf", "--mode=quick --path=public_default --log-output=mpfr-powf-public_default.json")
    add("mpfr-powf-reduced", "--mode=quick --path=public_default --domain=mantissa-sweep,subnormal-x "
        "--log-output=mpfr-powf-reduced-domains.json", target="mpfr-powf")
    add("mpfr-powf-generic", "--mode=quick --path=generic_runtime,generic_modeled_domain "
        "--log-output=mpfr-powf-generic.json", target="mpfr-powf")

    for target, log_name in (("mpfr-fma", "mpfr-fma-double"), ("mpfr-fmaf", "mpfr-fmaf")):
        add(target, f"--mode=quick --path=public_default,software_fallback,quiet_generic --rounding-modes=all --log-output={log_name}.json")

    add("mpfr-powl", "--mode=quick --json-output=mpfr-powl.json")
    add("mpfr-extended")
    add("powl-characterization", "--json-output=powl-platform.json")
    add("pow-search-smoke", "--mode=near-one --count=256 --path=public_default", target="pow-search")

    if cross_libm:
        add("cross-libm-pow-smoke", "--corpus=quick --format=json --output=cross-libm-pow-quick.json", target="cross-libm-pow")

    for precision, functions in (
        ("double", "exp exp2 expm1 log log1p log2 log10 sin cos tan asin acos atan cbrt sqrt tgamma lgamma"),
        ("float", "exp log sin cos tan sqrt tgamma lgamma"),
    ):
        for fn in functions.split():
            add(f"mpfr-unary-{fn}-{precision}", f"--function={fn} --type={precision} --mode=quick --count=20000 --rounding-modes=all", target="mpfr-unary")

    if coremath:
        for target, log_name in (("coremath-pow", "coremath-pow-double"), ("coremath-powf", "coremath-powf")):
            add(target, f"--mode=quick --path=generic_runtime --rounding-modes=all --log-output={log_name}-generic_runtime.json")

        add("coremath-powf-reduced", "--mode=quick --path=generic_runtime --rounding-modes=all "
            "--domain=mantissa-sweep,subnormal-x --log-output=coremath-powf-reduced-domains.json", target="coremath-powf")

    return expected


def extended_campaigns(expected):
    for name, (target, args) in expected.items():
        if target in ("mpfr-pow", "mpfr-powf", "coremath-pow", "coremath-powf", "mpfr-fma", "mpfr-fmaf") and not name.endswith("-reduced"):
            yield name + "-extended", target, ["--mode=extended" if arg == "--mode=quick" else arg for arg in args]

    for precision in ("float", "double"):
        for path in ("public_default", "generic_runtime"):
            yield f"pow-search-regressions-{precision}-{path}", "pow-search", [
                "--mode=nextafter-neighborhood", f"--type={precision}", f"--path={path}",
            ]


def run_direct(build, executables, name, target, args, failed_targets, signatures=None):
    if PREFIX + target in failed_targets:
        print(f"{name}: skipping unbuilt target {PREFIX}{target}", file=sys.stderr)

        return False

    executable = executables.get(PREFIX + target)

    if executable is None or not executable.is_file():
        print(f"{name}: executable for {PREFIX}{target} is missing", file=sys.stderr)

        return False

    logs = build / "oracle-runs"
    logs.mkdir(exist_ok=True)
    directory = Path(tempfile.mkdtemp(prefix=name + "-", dir=logs))
    output = directory / "output.log"
    print(f"{name}: {executable} {' '.join(args)} (log {output})", flush=True)

    try:
        with output.open("w") as stream:
            run = subprocess.run([executable, *args], cwd=directory, stdout=stream, stderr=subprocess.STDOUT, timeout=1800, check=False)

        if run.returncode and not (target == "pow-search" and run.returncode == 1):
            print(f"{name}: exit {run.returncode}", file=sys.stderr)

            if signatures is not None and run.returncode == 1:
                with output.open(encoding="utf-8") as stream:
                    signatures.extend(mismatch_signatures(name, stream))

            return False

        with output.open(errors="replace") as stream:
            for line in stream:
                if line.startswith("SKIP path="):
                    print(f"{name}: {line.rstrip()}", file=sys.stderr)

                    return False

        if target == "pow-search":
            events = json.loads((directory / "pow-search-results.json").read_text())
            hard = [event for event in events if event["event_kind"] in ("mpfr_hard_failure", "no_majority")]
            failures = len(hard)

            if failures:
                print(f"{name}: {failures} oracle hard failures", file=sys.stderr)

                if signatures is not None and all(e["event_kind"] == "mpfr_hard_failure" for e in hard):
                    required = ("base_bits", "exponent_bits", "actual_bits", "expected_bits", "rounding_mode")

                    if all(all(e.get(key) for key in required) for e in hard):
                        signatures.extend(name + " " + json.dumps({k: v for k, v in e.items() if k != "timestamp"}, sort_keys=True)
                                          for e in hard)

                return False
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError) as error:
        print(f"{name}: {error}", file=sys.stderr)

        return False

    return run.returncode == 0


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--coremath", action="store_true")
    parser.add_argument("--cross-libm", action="store_true")
    parser.add_argument("--extended", action="store_true")
    parser.add_argument("--only", nargs="+")
    parser.add_argument("--failure-report", type=Path)
    parser.add_argument("--failed-targets", nargs="+", default=[])
    args = parser.parse_args()
    build = args.build.resolve()
    executables = {name: executable_path(build, target).resolve()
                   for name, target in test_executables(build, args.config, PREFIX).items()}
    discovery = subprocess.check_output(["ctest", "--test-dir", build, "-C", args.config, "-L", "rigorous", "--show-only=json-v1"], text=True)
    tests = {test["name"]: test for test in json.loads(discovery)["tests"]}
    expected = campaigns(args.coremath, args.cross_libm)

    if args.only:
        expected = {name: command for name, command in expected.items() if PREFIX + name in args.only}

        if len(expected) != len(args.only):
            raise ValueError("Selected oracle is not a campaign in this configuration")

    expected_names = {PREFIX + name for name in expected}
    ok = not args.failed_targets

    for name, (target, command_args) in expected.items():
        if PREFIX + target in args.failed_targets:
            continue

        test = tests.get(PREFIX + name, {})
        properties = {p["name"]: p["value"] for p in test.get("properties", [])}
        backend = "coremath" if name.startswith("coremath-") else "mpfr"
        command = test.get("command", [])

        if (not command or Path(command[0]).resolve() != executables.get(PREFIX + target) or command[1:] != command_args
                or not Path(command[0]).is_file() or properties.get("DISABLED")
                or not {"rigorous", backend}.issubset(properties.get("LABELS", []))):
            print(f"{PREFIX + name}: missing or incorrect CTest registration", file=sys.stderr)
            ok = False
            run_direct(build, executables, name, target, command_args, args.failed_targets)

    for test in tests.values():
        labels = next((p["value"] for p in test["properties"] if p["name"] == "LABELS"), [])

        if not args.only and {"mpfr", "coremath"}.intersection(labels) and test["name"] not in expected_names:
            print(f"{test['name']}: unexpected oracle registration", file=sys.stderr)
            ok = False

    if ok:
        print(f"Verified {len(expected)} registered oracle commands.", flush=True)

    reportable = ok
    signatures = []

    if args.extended:
        for name, target, command_args in extended_campaigns(expected):
            observed = [] if args.failure_report and reportable else None

            if not run_direct(build, executables, name, target, command_args, args.failed_targets, observed):
                ok = False

                if observed:
                    signatures.extend(observed)
                else:
                    reportable = False

    if args.failure_report and reportable and signatures:
        write_report(args.failure_report, signatures)

    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
