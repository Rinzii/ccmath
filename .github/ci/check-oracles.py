import argparse
import json
from pathlib import Path
import subprocess
import sys
import tempfile

from native_cmake import executable_path, test_executables


PREFIX = "ccmath-rigorous-"


def campaigns(no_builtin, coremath, cross_libm):
    expected = {}

    def add(name, args="", *, target=None):
        expected[name] = (target or name, args.split())

    path = "runtime_no_builtin,generic_modeled_domain" if no_builtin else "public_default"
    double_suffix = "nobuiltin" if no_builtin else "public_default"
    add("mpfr-big-int")
    add("mpfr-pow-nobuiltin" if no_builtin else "mpfr-pow",
        f"--mode=quick --path={path} --log-output=mpfr-pow-double-{double_suffix}.json", target="mpfr-pow")
    add("mpfr-powf", "--mode=quick --path=public_default --log-output=mpfr-powf-public_default.json")
    add("mpfr-powf-reduced", "--mode=quick --path=public_default --domain=mantissa-sweep,subnormal-x "
        "--log-output=mpfr-powf-reduced-domains.json", target="mpfr-powf")
    if no_builtin:
        add("mpfr-powf-nobuiltin", f"--mode=quick --path={path} --log-output=mpfr-powf-nobuiltin.json", target="mpfr-powf")
    for target, log_name in (("mpfr-fma", "mpfr-fma-double"), ("mpfr-fmaf", "mpfr-fmaf")):
        add(target, f"--mode=quick --path=public_default,software_fallback,quiet_generic --rounding-modes=all --log-output={log_name}.json")
    add("mpfr-powl", "--mode=quick --json-output=mpfr-powl.json")
    add("powl-characterization", "--json-output=powl-platform.json")
    add("pow-search-smoke", "--mode=near-one --count=256 --path=public_default", target="pow-search")
    if cross_libm:
        add("cross-libm-pow-smoke", "--corpus=quick --format=json --output=cross-libm-pow-quick.json", target="cross-libm-pow")
    for precision, functions in (
        ("double", "exp exp2 expm1 log log1p log2 log10 sin cos tan asin acos atan cbrt sqrt tgamma lgamma"),
        ("float", "exp log sin sqrt tgamma"),
    ):
        for fn in functions.split():
            add(f"mpfr-unary-{fn}-{precision}", f"--function={fn} --type={precision} --mode=quick --count=20000 --rounding-modes=all", target="mpfr-unary")
    if coremath:
        for target, log_name in (("coremath-pow", "coremath-pow-double"), ("coremath-powf", "coremath-powf")):
            add(target, f"--mode=quick --path=generic_runtime --rounding-modes=all --log-output={log_name}-generic_runtime.json")
        add("coremath-powf-reduced", "--mode=quick --path=generic_runtime --rounding-modes=all "
            "--domain=mantissa-sweep,subnormal-x --log-output=coremath-powf-reduced-domains.json", target="coremath-powf")
    return expected


def extended_campaigns(expected, no_builtin):
    for name, (target, args) in expected.items():
        if target in ("mpfr-pow", "mpfr-powf", "coremath-pow", "coremath-powf", "mpfr-fma", "mpfr-fmaf") and not name.endswith("-reduced"):
            yield name + "-extended", target, ["--mode=extended" if arg == "--mode=quick" else arg for arg in args]
    path = "runtime_no_builtin" if no_builtin else "public_default"
    for precision in ("float", "double"):
        yield f"pow-search-regressions-{precision}", "pow-search", [
            "--mode=nextafter-neighborhood", f"--type={precision}", f"--path={path}",
        ]


def run_direct(build, executables, name, target, args, failed_targets):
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
            run = subprocess.run([executable, *args], cwd=directory, stdout=stream, stderr=subprocess.STDOUT, timeout=1800)
        if run.returncode:
            print(f"{name}: exit {run.returncode}", file=sys.stderr)
            return False
        with output.open(errors="replace") as stream:
            for line in stream:
                if line.startswith("SKIP path="):
                    print(f"{name}: {line.rstrip()}", file=sys.stderr)
                    return False
        if target == "pow-search":
            events = json.loads((directory / "pow-search-results.json").read_text())
            failures = sum(event["event_kind"] == "mpfr_hard_failure" for event in events)
            if failures:
                print(f"{name}: {failures} MPFR hard failures", file=sys.stderr)
                return False
    except (OSError, subprocess.TimeoutExpired, ValueError, KeyError) as error:
        print(f"{name}: {error}", file=sys.stderr)
        return False
    return True


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("build", type=Path)
    parser.add_argument("--config", default="Release")
    parser.add_argument("--no-builtin", action="store_true")
    parser.add_argument("--coremath", action="store_true")
    parser.add_argument("--cross-libm", action="store_true")
    parser.add_argument("--extended", action="store_true")
    parser.add_argument("--failed-targets", nargs="+", default=[])
    args = parser.parse_args()
    build = args.build.resolve()
    executables = {name: executable_path(build, target).resolve()
                   for name, target in test_executables(build, args.config, PREFIX).items()}
    discovery = subprocess.check_output(["ctest", "--test-dir", build, "-C", args.config, "-L", "rigorous", "--show-only=json-v1"], text=True)
    tests = {test["name"]: test for test in json.loads(discovery)["tests"]}
    expected = campaigns(args.no_builtin, args.coremath, args.cross_libm)
    expected_names = {PREFIX + name for name in expected}
    ok = not args.failed_targets
    for name, (target, command_args) in expected.items():
        test = tests.get(PREFIX + name, {})
        properties = {p["name"]: p["value"] for p in test.get("properties", [])}
        backend = "coremath" if name.startswith("coremath-") else "mpfr"
        command = test.get("command", [])
        if (not command or Path(command[0]).resolve() != executables.get(PREFIX + target) or command[1:] != command_args
                or not Path(command[0]).is_file() or properties.get("DISABLED")
                or backend not in properties.get("LABELS", [])):
            print(f"{PREFIX + name}: missing or incorrect CTest registration", file=sys.stderr)
            ok = False
            run_direct(build, executables, name, target, command_args, args.failed_targets)
    for test in tests.values():
        labels = next((p["value"] for p in test["properties"] if p["name"] == "LABELS"), [])
        if {"mpfr", "coremath"}.intersection(labels) and test["name"] not in expected_names:
            print(f"{test['name']}: unexpected oracle registration", file=sys.stderr)
            ok = False
    if ok:
        print(f"Verified {len(expected)} registered oracle commands.", flush=True)
    if args.extended:
        for name, target, command_args in extended_campaigns(expected, args.no_builtin):
            if not run_direct(build, executables, name, target, command_args, args.failed_targets):
                ok = False
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
