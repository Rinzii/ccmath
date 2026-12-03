import os
import subprocess
import sys
from pathlib import PurePosixPath


def changed_paths(event):
    if event != "pull_request":
        return None

    diff = subprocess.run(
        ["git", "diff", "--name-only", "--no-renames", "-z", "HEAD^1", "HEAD"],
        stdout=subprocess.PIPE,
    )
    paths = [os.fsdecode(path) for path in diff.stdout.split(b"\0") if path]
    if diff.returncode or not paths:
        return None
    return paths


def classify(paths):
    def documentation(path):
        if path in {"README.md", "CONTRIBUTING.md", "CONVENTIONS.md", "CODE_OF_CONDUCT.md", "SECURITY.md", "LICENSE"}:
            return True

        return (
            path.startswith("docs/")
            and not path.startswith("docs/proofs/")
            and PurePosixPath(path).suffix.lower() in {".md", ".png", ".svg"}
        )

    changes = [path for path in (paths or []) if not documentation(path)]
    numerical = ("include/", "tests/", "fuzzing/", "tools/proofs/", "docs/proofs/")
    scoped = numerical + ("integration/", "examples/", "benchmarks/", "showcase/")

    full = paths is None or any(not path.startswith(scoped) for path in changes)

    def affected(*prefixes):
        return full or any(path.startswith(prefixes) for path in changes)

    return {
        "code": full or bool(changes),
        "full": full,
        "math": affected(*numerical),
        "compilers": affected("include/"),
        "native": affected(*numerical, "integration/"),
        "examples": affected("include/", "examples/"),
        "benchmarks": affected("include/", "benchmarks/"),
        "showcase": affected("include/", "showcase/", "benchmarks/shared/", "tests/shared/"),
    }


if __name__ == "__main__":
    for name, enabled in classify(changed_paths(sys.argv[1])).items():
        print(f"{name}={str(enabled).lower()}")
