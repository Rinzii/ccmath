import argparse
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

from jinja2 import TemplateError

from . import generate_builds as builds
from .library import HEADERS, PACKAGING, ROOT, library_version, release_version
from .prepare import prepare
from .release import build_release
from .verify import verify, verify_bazel, verify_msbuild


def generate_files(args: argparse.Namespace) -> None:
    systems = builds.SYSTEMS if args.all else args.systems or ["cmake"]
    version = library_version()

    if args.examples is not None:
        output = args.output_dir or ROOT / "out/examples"
        files = builds.example_files(version, systems, args.examples)
    else:
        output = args.output_dir or ROOT
        files = builds.combined_files(builds.build_files(version, systems, with_tests=args.output_dir is None))

        if args.output_dir is None:
            files[f"{HEADERS}/__internal/config/configuration.hpp"] = builds.render_template(
                PACKAGING / "configuration.hpp.in", {}
            )

    builds.update_files(output, files, args.check)


def verify_files(args: argparse.Namespace) -> None:
    if args.bazel_consumer:
        verify_bazel(args.bazel_consumer, library_version())
    elif args.msbuild_consumer:
        verify_msbuild(args.msbuild_consumer)
    else:
        verify(args.release.resolve())


def check_ruff(directory: Path) -> None:
    for options in (["check"], ["format", "--check"]):
        command = ["ruff", *options, "--quiet", "--config", "pyproject.toml", directory]
        subprocess.run(command, cwd=PACKAGING, check=True)


def check() -> None:
    check_ruff(PACKAGING)
    subprocess.run(["ty", "check"], cwd=PACKAGING, check=True)
    subprocess.run([sys.executable, "-m", "unittest", "discover"], cwd=PACKAGING, check=True)


def command_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Generate build files, check packaging or build and verify a release.")
    commands = parser.add_subparsers(required=True)

    generate = commands.add_parser("generate", help="Generate build files", description="Defaults to CMake.")
    generate.set_defaults(run=generate_files)

    for system in builds.SYSTEMS:
        generate.add_argument(
            f"--{system}", dest="systems", action="append_const", const=system, help=f"Generate {system} files"
        )

    generate.add_argument("--all", action="store_true", help="Generate every build system")
    generate.add_argument("--check", action="store_true", help="Report stale files without writing them")
    generate.add_argument("--output-dir", type=Path, help="Write build files or example projects to this directory")
    generate.add_argument(
        "--examples", nargs="*", action="extend", metavar="NAME", help="Create one project per example (default: all)"
    )

    checks = commands.add_parser("check", help="Check Python, generated files and packaging tests")
    checks.set_defaults(run=lambda _: check())

    package = commands.add_parser("release", help="Build source archives and registry entries")
    package.set_defaults(run=lambda args: build_release(release_version(args.version), args.output))
    package.add_argument("version", nargs="?", help="Release version (default: version.hpp)")
    package.add_argument("output", type=Path)

    entries = commands.add_parser("prepare", help="Prepare registry entries from a release tarball")
    entries.set_defaults(run=lambda args: prepare(args.output, args.archive, release_version(args.version)))
    entries.add_argument("output", type=Path, help="New directory for the registry entries")
    entries.add_argument("--version", help="Release version (default: version.hpp)")
    entries.add_argument("--archive", type=Path, help="Local tarball (default: download from GitHub)")

    test = commands.add_parser("verify", help="Build and run release consumers")
    test.set_defaults(run=verify_files)
    inputs = test.add_mutually_exclusive_group(required=True)
    inputs.add_argument("release", nargs="?", type=Path)
    inputs.add_argument("--bazel-consumer", type=Path, help="Check a prepared Bazel consumer")
    inputs.add_argument("--msbuild-consumer", type=Path, help="Check a prepared MSBuild consumer")

    return parser


def main() -> None:
    parser = command_parser()
    args = parser.parse_args()

    try:
        args.run(args)
    except subprocess.CalledProcessError as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
    except (OSError, EOFError, KeyError, ValueError, tarfile.TarError, zipfile.BadZipFile, TemplateError) as error:
        parser.error(str(error))
