import argparse
import base64
import hashlib
import io
import os
from pathlib import Path
import shutil
import subprocess
import tarfile
from tempfile import TemporaryDirectory
from urllib.request import urlopen


ROOT = Path(__file__).resolve().parent
PORT = Path("vcpkg/ports/ccmath")
BAZEL = Path("bazel-central-registry/modules/ccmath")
CONAN = Path("conan-center-index/recipes/ccmath")
CONDA = Path("staged-recipes/recipes/ccmath")


def release_version(value):
    version = value.removeprefix("v")
    parts = version.split(".")
    if len(parts) != 3 or not all(
        part.isascii() and part.isdecimal() and len(part) <= 3 and str(int(part)) == part for part in parts
    ):
        raise argparse.ArgumentTypeError("Expected a version like 0.4.0 with up to three digits per component")

    return version


def check_version(archive, version):
    prefix = f"ccmath-{version}"
    declarations = {
        "CMakeLists.txt": f"set(CCMATH_BUILD_VERSION {version})",
        "meson.build": f"version: '{version}',",
    }

    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        for name, declaration in declarations.items():
            member = tar.getmember(f"{prefix}/{name}")
            if not member.isfile() or declaration.encode() not in map(bytes.strip, tar.extractfile(member)):
                raise ValueError(f"{name} must declare CCMath {version}")


def integrity(contents):
    digest = hashlib.sha256(contents).digest()
    return "sha256-" + base64.b64encode(digest).decode("ascii")


def port_tree(port):
    environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    environment.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1", GIT_ATTR_NOSYSTEM="1")

    with TemporaryDirectory() as repository:
        git = ["git", "-C", repository]
        subprocess.run([*git, "init", "--quiet", "--object-format=sha1"], env=environment, check=True)

        shutil.copytree(port, repository, dirs_exist_ok=True)
        subprocess.run([*git, "add", "--force", "."], env=environment, check=True)
        return subprocess.check_output([*git, "write-tree"], env=environment, text=True).strip()


def write_entry(relative, entries, values):
    contents = (ROOT / relative).read_text(encoding="utf-8")
    if relative.suffix == ".in":
        parts = contents.split("@")
        if len(parts) % 2 == 0:
            raise ValueError(f"Unclosed substitution in {relative}")

        parts[1::2] = [values[name] if name else "@" for name in parts[1::2]]
        contents = "".join(parts)
        relative = relative.with_suffix("")

    destination = entries / relative
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(contents.encode("utf-8"))


def prepare(output, archive_file, version="0.4.0"):
    output = output.resolve()
    if output.exists() or ROOT in output.parents:
        raise ValueError("Choose a new output directory outside packaging")

    if archive_file is None:
        url = f"https://github.com/Rinzii/ccmath/releases/download/v{version}/ccmath-{version}.tar.gz"
        try:
            with urlopen(url, timeout=60) as release:
                archive = release.read()
        except OSError as error:
            raise ValueError(f"Could not download {url}: {error}") from error
    else:
        archive = archive_file.read_bytes()

    check_version(archive, version)
    major, minor, patch = version.split(".")
    values = {
        "VERSION": version,
        "MAJOR": major,
        "MINOR": minor,
        "PATCH": patch,
        "PACKED_VERSION": str(int(major) * 1000000 + int(minor) * 1000 + int(patch)),
        "ARCHIVE_SHA256": hashlib.sha256(archive).hexdigest(),
        "ARCHIVE_SHA512": hashlib.sha512(archive).hexdigest(),
        "ARCHIVE_SRI": integrity(archive),
    }

    module = BAZEL / "release"
    files = {
        PORT: ("vcpkg.json.in", "portfile.cmake.in"),
        Path("vcpkg"): ("baseline.patch.in",),
        CONAN: ("config.yml.in", "all/conandata.yml.in", "all/conanfile.py"),
        CONAN / "all/test_package": ("CMakeLists.txt", "conanfile.py", "test_package.cpp"),
        CONDA: ("recipe.yaml.in", "test/CMakeLists.txt", "test/main.cpp"),
        Path("wrapdb"): ("releases.patch.in", "subprojects/ccmath.wrap.in"),
        BAZEL: ("metadata.json.in",),
        module: ("MODULE.bazel.in", "presubmit.yml", "overlay/BUILD.bazel.in", "overlay/bcr_test/ccmath_test.cpp"),
    }

    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as temporary:
        entries = Path(temporary) / "entries"
        for directory, filenames in files.items():
            for filename in filenames:
                write_entry(directory / filename, entries, values)

        values["VCPKG_TREE"] = port_tree(entries / PORT)
        write_entry(Path("vcpkg/versions/c-/ccmath.json.in"), entries, values)

        overlay = entries / module / "overlay"
        values["BUILD_SRI"] = integrity((overlay / "BUILD.bazel").read_bytes())
        values["TEST_SRI"] = integrity((overlay / "bcr_test/ccmath_test.cpp").read_bytes())
        write_entry(module / "source.json.in", entries, values)
        (entries / module).rename(entries / BAZEL / version)

        entries.rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Prepare the CCMath registry entries from a release archive.")
    parser.add_argument("output", type=Path, help="new directory for the five registry entries")
    parser.add_argument("--version", type=release_version, default="0.4.0")
    parser.add_argument("--archive", type=Path, help="local copy of the release tarball (defaults to GitHub)")
    args = parser.parse_args()

    try:
        prepare(args.output, args.archive, args.version)
    except (OSError, EOFError, KeyError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
