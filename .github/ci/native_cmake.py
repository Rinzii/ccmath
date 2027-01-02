import json
from pathlib import Path
import re


def request_codemodel(build):
    query = build / ".cmake/api/v1/query"
    query.mkdir(parents=True, exist_ok=True)

    for name in ("codemodel-v2", "toolchains-v1"):
        (query / name).touch()


def reply(build, name):
    directory = build / ".cmake/api/v1/reply"
    index = json.loads(next(directory.glob("index-*.json")).read_text())

    return json.loads((directory / index["reply"][name]["jsonFile"]).read_text())


def test_executables(build, profile, prefix):
    configurations = reply(build, "codemodel-v2")["configurations"]
    targets = next(c["targets"] for c in configurations if c["name"] == profile)
    directory = build / ".cmake/api/v1/reply"
    executables = {}

    for target in targets:
        if target["name"].startswith(prefix):
            metadata = json.loads((directory / target["jsonFile"]).read_text())

            if metadata["type"] == "EXECUTABLE":
                executables[target["name"]] = metadata

    if not executables:
        raise ValueError(f"No {prefix} test executables in the {profile} build")

    return executables


def executable_path(build, target):
    return next(build / a["path"] for a in target["artifacts"] if Path(a["path"]).name == target["nameOnDisk"])


def unbuilt_tests(tests, targets, failed):
    binaries = {targets[name]["nameOnDisk"] for name in failed if name in targets}
    excluded = set(failed)

    for test in tests:
        required = next((prop["value"] for prop in test.get("properties", []) if prop["name"] == "REQUIRED_FILES"), [])

        if any(Path(arg).name in binaries for arg in [*test.get("command", []), *required]):
            excluded.add(test["name"])

    return excluded


def test_pattern(names):
    return "^(" + "|".join(re.escape(name) for name in sorted(names)) + ")$"
