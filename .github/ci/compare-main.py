import json
import os
import shutil
import subprocess
import sys
import tempfile
from collections import Counter
from pathlib import Path


def failures(report):
    if not report.is_file():
        return Counter()

    entries = json.loads(report.read_text(encoding="utf-8"))

    if not isinstance(entries, list) or not all(isinstance(entry, str) and entry.strip() for entry in entries):
        raise ValueError(f"Invalid test failure report: {report}")

    return Counter(entries)


def main(driver, *arguments):
    if driver not in {"native-unit.py", "native-oracles.py"}:
        raise ValueError(f"Unknown CI driver: {driver}")

    command = [sys.executable, Path(".github/ci") / driver, *arguments]
    base = os.environ.get("CI_MAIN_BASE")

    if not base:
        return subprocess.run(command, check=False).returncode

    workspace = Path.cwd()

    with tempfile.TemporaryDirectory(prefix="ccm-", dir=os.environ.get("RUNNER_TEMP")) as temporary:
        directory = Path(temporary).resolve()
        report = directory / "pr.json"
        candidate = subprocess.run(command, check=False, env={**os.environ, "CI_FAILURE_REPORT": str(report)})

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
            dependencies = ["tools/coremath", "tests/cmake/coremath"]

            if os.name == "nt":
                dependencies.append("cmake/vcpkg")

            if subprocess.run(["git", "diff", "--quiet", base, "HEAD", "--", *dependencies], check=False).returncode:
                print("The PR changed the oracle dependencies. Its installation cannot validate main.")

                return 1

            command[2:2] = ["--coremath-root", workspace / "coremath-prefix"]

        print(f"Replaying {driver} against main at {base}.", flush=True)
        checkout = directory / "main"
        subprocess.run(["git", "worktree", "add", "--quiet", "--detach", checkout, base], check=True,
                       env={**os.environ, "GIT_LFS_SKIP_SMUDGE": "1"})

        try:
            baseline_report = report.with_name(f"main-{parent}.json")
            baseline = subprocess.run([*command, "--build-dir", directory / "build"], check=False, cwd=checkout,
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
                print(f"  {count} x {signature!a}")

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
