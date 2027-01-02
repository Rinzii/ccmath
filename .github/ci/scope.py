import json
import os
import subprocess
import sys
from pathlib import Path, PurePosixPath


DIFF_EVENTS = {"pull_request", "push", "merge_group"}
CPP_SUFFIXES = {
    ".c", ".cc", ".cpp", ".cxx", ".c++", ".cppm", ".ixx", ".mpp",
    ".h", ".hh", ".hpp", ".hxx", ".h++", ".inc", ".inl", ".ipp", ".tpp",
}
BUILD_FILES = {
    "CMakeLists.txt", "CMakePresets.json", "CMakeUserPresets.json",
    "compile_flags.txt", "ccmath.props", "meson.build", "meson.options", "meson_options.txt",
    "premake5.lua", "BUILD.bazel", "MODULE.bazel", "ccmath.bzl", "vcpkg.json", "vcpkg-configuration.json",
}
NATIVE_WORKFLOWS = {
    "architectures.yml", "ci.yml", "ci-extended.yml", "ci-integration.yml", "ci-linux.yml", "ci-macos.yml",
    "ci-rigorous.yml", "ci-windows.yml", "compiler-coverage.yml", "deterministic.yml", "fuzz.yml",
    "native.yml",
}
DEPENDENCY_MANIFEST = "tests/cmake/dependencies.txt"
BUILD_PATHS = {
    ".github/ci/arch-linux.sh", ".github/ci/build-programs.sh", ".github/ci/check-oracles.py",
    ".github/ci/compare-main.py", ".github/ci/download.sh", ".github/ci/install-apt.sh",
    ".github/ci/quality-fuzz.py", ".github/ci/vm-consumer.sh",
    DEPENDENCY_MANIFEST, "tools/ccmath_api.py", "tools/ccmath_sources.py",
    "tools/generate.py", "tools/generation.py", "tools/check_module.py",
    "fuzzing/scripts/generate_seeds.py", "pyproject.toml", "uv.lock",
}
BUILD_PATH_PREFIXES = (
    "include/", "cmake/", "thirdparty/", "tests/independence/", "tools/coremath/", "tools/templates/", "packaging/",
    ".github/ci/compiler-", ".github/ci/native-", ".github/ci/native_",
    ".github/ci/quality-consumer",
)
LINT_INPUTS = {
    ".clang-format", ".clang-format-ignore", ".clang-tidy", ".github/workflows/lint.yml",
    ".github/ci/quality-llvm.sh", "tools/run_clang_tidy.sh",
    "tools/clang_format_version", "tools/clang_tidy_version", "tools/ensure_format.sh",
}


def changed_paths(event):
    if event not in DIFF_EVENTS:
        return None

    if event == "pull_request":
        base = "HEAD^1"
    else:
        try:
            payload = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text(encoding="utf-8"))
            base = payload["before"] if event == "push" else payload["merge_group"]["base_sha"]
        except (KeyError, OSError, TypeError, ValueError):
            return None

        if not isinstance(base, str) or len(base) != 40 or base == "0" * 40:
            return None

        if any(digit not in "0123456789abcdef" for digit in base):
            return None

    diff = subprocess.run(
        ["git", "diff", "--name-only", "--no-renames", "-z", base, "HEAD"],
        stdout=subprocess.PIPE,
    )
    paths = [os.fsdecode(path) for path in diff.stdout.split(b"\0") if path]

    if diff.returncode or not paths:
        return None

    return paths


def cpp_build_input(path):
    file = PurePosixPath(path)
    suffix = file.suffix.lower()

    return (
        suffix in CPP_SUFFIXES
        or suffix == ".cmake"
        or file.name in BUILD_FILES
        or path in BUILD_PATHS
        or (file.parent == PurePosixPath(".github/workflows") and file.name in NATIVE_WORKFLOWS)
        or (path.startswith(BUILD_PATH_PREFIXES) and suffix not in {".md", ".rst", ".png", ".svg"})
    )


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
    build_changes = [path for path in changes if cpp_build_input(path)]
    proofs = ("tests/proofs/", "tools/proofs/", "docs/proofs/", "tools/ccmath_cpp.py",
              ".github/ci/requirements-cpp.txt",
              ".github/ci/requirements-accuracy.txt", ".github/ci/requirements-proofs.txt")
    numerical = ("include/", "tests/", "fuzzing/", *proofs)
    scoped = numerical + ("examples/", "benchmarks/", "showcase/")

    full = paths is None or DEPENDENCY_MANIFEST in changes or any(not path.startswith(scoped) for path in build_changes)

    def affected(*prefixes):
        return full or any(path.startswith(prefixes) for path in build_changes)

    cpp = full or bool(build_changes)
    math = affected(*numerical)
    codeql = cpp or any(
        PurePosixPath(path).suffix.lower() in {".py", ".pyw"}
        or path == ".github/workflows/codeql.yml"
        or path.startswith(".github/codeql/")
        for path in changes
    )

    return {
        "code": full or bool(changes),
        "cpp": cpp,
        "codeql": codeql,
        "lint": cpp or any(path in LINT_INPUTS for path in changes),
        "full": full,
        "math": math,
        "proofs": math or any(path.startswith(proofs) for path in changes),
        "compilers": affected("include/"),
        "native": math,
        "examples": affected("include/", "examples/"),
        "benchmarks": affected("include/", "benchmarks/"),
        "showcase": affected("include/", "showcase/", "benchmarks/shared/", "tests/shared/"),
    }


if __name__ == "__main__":
    release = os.environ.get("CCMATH_RELEASE") == "true"
    outputs = classify(None if release else changed_paths(sys.argv[1]))
    outputs["release"] = release
    for name, enabled in outputs.items():
        print(f"{name}={str(enabled).lower()}")
