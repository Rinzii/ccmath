import os
from pathlib import Path
import sys


REPORT_FOLDERS = {"x64": "clang-intel-v1", "arm64": "clang-arm64"}


def workflow_identity():
    required = ("GITHUB_SERVER_URL", "GITHUB_REPOSITORY", "GITHUB_RUN_ID", "GITHUB_RUN_ATTEMPT", "GITHUB_SHA", "GITHUB_REF_NAME")

    if os.environ.get("GITHUB_EVENT_NAME") != "workflow_dispatch" or not all(os.environ.get(key) for key in required):
        raise ValueError("A complete manual GitHub Actions run is required")

    server, repository, run, attempt, commit, branch = (os.environ[key] for key in required)

    return commit, branch, f"{server}/{repository}/actions/runs/{run}/attempts/{attempt}"


def replace_report(staged, output):
    if not output.exists() and not output.is_symlink():
        staged.rename(output)

        return

    if (output.is_symlink() or not (output / REPORT_FOLDERS["x64"] / "README.md").is_file()
            or any(path.name not in {"README.md", *REPORT_FOLDERS.values()} for path in output.iterdir())):
        raise FileExistsError(output)

    previous = staged.with_name("previous")
    output.rename(previous)

    try:
        staged.rename(output)
    except BaseException:
        previous.rename(output)

        raise


def prepare_pull_request(staged, benchmarks):
    commit, branch, url = workflow_identity()
    identity = f"{commit[:12]} | [GitHub Actions run]({url})"

    if f"{branch} | {identity}" not in (staged / "README.md").read_text(encoding="utf-8"):
        raise ValueError("The report index does not match this workflow attempt")

    for folder in REPORT_FOLDERS.values():
        report = staged / folder

        if identity not in (report / "README.md").read_text(encoding="utf-8"):
            raise ValueError(f"{folder} does not match this workflow attempt")

        for chart in ("runtime-means.png", "constant-initialization-means.png"):
            if not (report / chart).is_file():
                raise ValueError(f"Missing {folder}/{chart}")

    readme = benchmarks / "README.md"
    before, link = readme.read_text(encoding="utf-8").split("[Workflow run ")
    _, after = link.split(")", 1)
    updated = f"{before}[Workflow run {os.environ['GITHUB_RUN_ID']}]({url}){after}"

    replace_report(staged, benchmarks / "reports")
    readme.write_text(updated, encoding="utf-8")


if __name__ == "__main__":
    prepare_pull_request(Path(sys.argv[1]), Path("benchmarks"))
