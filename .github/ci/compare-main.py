from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def failures(report):
    if not report.is_file():
        return Counter()

    entries = json.loads(report.read_text(encoding="utf-8"))
    if not isinstance(entries, list) or not all(isinstance(entry, str) and entry.strip() for entry in entries):
        raise ValueError(f"Invalid test failure report: {report}")

    return Counter(entries)


DIAGNOSTICS = {
    "native-unit.py": (
        ("tests/shared/utils/ulp_suite.hpp",
         "d902bccb3af27c918d43486ede50de614c6011b841dbf1031d408a936a46c65c",
         "0d9c5e4b34f3473f1be4439900478259616d547ffa176bbf98e4080d9ef17134"),
        ("tests/shared/utils/std_compare.hpp",
         "5740faed6a20077c68561dd2ba0f90dae33d27d83f506f68d3f6e617f5e688e8",
         "483136ea83e9b436acf665769df1c8c5f0d1213ea8ae8d4971d661004d627b33"),
        ("tests/src/math/power/powl_ld80_special_cases_test.cpp",
         "4ee6e5f2fd9baf0c87a32af8d839477a4a942d23cbbd8c8022604cf9d9f1daad",
         "335a30e382810a84f01a4c96ef5da0dd853efeaaa92e0e2bb91407a3e79398eb"),
        ("tests/src/math/power/powl_ld80_bounded_int_test.cpp",
         "f9a59230ac75123fde31fcc1103f471b4ea40eed2cfd1d4563b3effd2e68ce16",
         "61b47cf9358695033189576f47cf019eee85d83f3911d5326e1452ce4c0647e2"),
        ("tests/src/math/power/powl_ld80_general_finite_test.cpp",
         "aadbd0a1925d49d3566ea5574cdb6d6d871bd0314ffdeb866ba162567e2e1c91",
         "7dec7df34647d1e4086e0080b58f42b6f8408fd0eeb429593b62aea7ce73e71d"),
        ("tests/src/math/power/pow_integer_boundary_test.cpp",
         "033b83ee659c9566afe4023b6704f39d77cf231c4d99dc67a9eea38ce45e88c2",
         "1c894c633e593ebf8b1f59ad7aba44f61b737a756b0ce9605f972c132ab487f0"),
    ),
    "native-oracles.py": (
        ("tests/shared/oracle/mpfr_unary_common.hpp",
         "85400e2026084ec2676a726df9cc8138a41c4eecb5f24bf73173b3885b9cf604",
         "36883eb0bc35d0878064d46d6e29492f72cd13b678499f9f19a8da1d081bcde5"),
        ("tests/shared/oracle/unary_failure_log.hpp",
         None,
         "3d23bb21b082a9730aa209c0acbac8294b528c3a7918e4d3705d2b7103a92e4a"),
    ),
}


def diagnostic_digest(path):
    if path.is_file():
        return hashlib.sha256(path.read_bytes().replace(b"\r\n", b"\n")).hexdigest()

    return None


def enable_failure_diagnostics(workspace, checkout, driver):
    files = DIAGNOSTICS[driver]
    if any(diagnostic_digest(workspace / name) != updated or diagnostic_digest(checkout / name) != original
           for name, original, updated in files):
        return

    for name, _, _ in files:
        shutil.copyfile(workspace / name, checkout / name)


def main(driver, *arguments):
    if driver not in {"native-unit.py", "native-oracles.py"}:
        raise ValueError(f"Unknown CI driver: {driver}")

    command = [sys.executable, Path(__file__).with_name(driver).resolve(), *arguments]
    base = os.environ.get("CI_MAIN_BASE")
    if not base:
        return subprocess.run(command).returncode

    workspace = Path.cwd()
    with tempfile.TemporaryDirectory(prefix="ccm-", dir=os.environ.get("RUNNER_TEMP")) as temporary:
        directory = Path(temporary).resolve()
        report = directory / "pr.json"
        candidate = subprocess.run(command, env={**os.environ, "CI_FAILURE_REPORT": str(report)})
        if candidate.returncode == 0:
            return 0

        if report.is_file() and (build := os.environ.get("CI_COMPARISON_BUILD_DIR")):
            archive = Path(tempfile.mkdtemp(prefix="main-comparison-", dir=Path(build).resolve()))
            shutil.copyfile(report, archive / report.name)
            report = archive / report.name
            if output := os.environ.get("GITHUB_OUTPUT"):
                with open(output, "a", encoding="utf-8") as stream:
                    print(f"comparison_dir={archive.as_posix()}", file=stream)

        observed = failures(report)
        if candidate.returncode != 1 or not observed:
            print("PR validation failed without a complete test failure report.", flush=True)
            return 1

        parent = subprocess.check_output(["git", "rev-parse", "--verify", "HEAD^1"], text=True).strip()
        if parent != base:
            raise ValueError(f"Merge parent {parent} differs from the expected main commit {base}")

        if driver == "native-oracles.py":
            dependencies = ["cmake/vcpkg"] if os.name == "nt" else ["tools/coremath", "cmake/coremath"]
            if subprocess.run(["git", "diff", "--quiet", base, "HEAD", "--", *dependencies]).returncode:
                print("The PR changed the oracle dependencies. Its installation cannot validate main.")
                return 1

            if os.name != "nt":
                command[2:2] = ["--coremath-root", workspace / "coremath-prefix"]

        print(f"Replaying {driver} against main at {base}.", flush=True)
        checkout = directory / "main"
        subprocess.run(["git", "worktree", "add", "--quiet", "--detach", checkout, base], check=True)
        try:
            enable_failure_diagnostics(workspace, checkout, driver)

            baseline_report = report.with_name(f"main-{parent}.json")
            baseline = subprocess.run([*command, "--build-dir", directory / "build"], cwd=checkout,
                                      env={**os.environ, "CI_FAILURE_REPORT": str(baseline_report)})
        finally:
            subprocess.run(["git", "worktree", "remove", "--force", checkout], check=True)

        if baseline.returncode == 0:
            if not baseline_report.exists():
                baseline_report.write_text("[]\n", encoding="utf-8")
            print("The same validation passed on main. The PR introduced a failure.")
            return 1

        inherited = failures(baseline_report)
        if baseline.returncode != 1 or not inherited:
            print("The main run could not supply comparable test failures.")
            return 1

        added = observed - inherited
        if added:
            print(f"{sum(added.values())} failure(s) on the PR were not reproduced on main:")
            for signature, count in added.most_common(10):
                print(f"  {count} x {ascii(signature)}")

            return 1

        message = f"All {sum(observed.values())} PR test failure(s) also occurred on main at {base}."
        print(message)
        if summary := os.environ.get("GITHUB_STEP_SUMMARY"):
            with open(summary, "a", encoding="utf-8") as stream:
                print(message, file=stream)

        if output := os.environ.get("GITHUB_OUTPUT"):
            with open(output, "a", encoding="utf-8") as stream:
                print("inherited=true", file=stream)

        return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
