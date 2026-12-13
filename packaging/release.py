import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
from tempfile import TemporaryDirectory
import zipfile

import prepare


PROJECT = prepare.ROOT.parent
TEMPLATES = prepare.ROOT / "release"


def tracked_sources(pattern):
    names = subprocess.check_output(["git", "ls-files", "-z", "--", pattern], cwd=PROJECT)
    return {name: (PROJECT / name).read_bytes() for name in names.decode().split("\0") if name}


def secondary_builds(version, work):
    build = work / "cmake"
    subprocess.run([
        "cmake", "-S", PROJECT, "-B", build,
        "-DCCMATH_BUILD_EXAMPLES=OFF", "-DCCMATH_BUILD_TESTS=OFF",
    ], check=True)

    manifest = json.loads((build / "ccmath-build-manifest.json").read_bytes())
    manifest["version"] = version
    release_manifest = work / "manifest.json"
    release_manifest.write_text(json.dumps(manifest), encoding="utf-8")

    wrappers = work / "wrappers"
    template = Path(manifest["version_template"])
    (wrappers / template).parent.mkdir(parents=True)
    shutil.copyfile(PROJECT / template, wrappers / template)

    subprocess.run([
        sys.executable, PROJECT / "tools/gen_secondary_builds.py",
        "--source-dir", wrappers, "--output-dir", work / "generated",
        "--manifest", release_manifest, "--update-root",
    ], check=True)
    return wrappers


def cmake_sources(version):
    cmake = tracked_sources("cmake/features/*.cmake")
    for name in ("BuildManifest", "InstallRules", "ProjectCompileDefinitions", "ProjectIsTopLevel", "ProjectOptions"):
        path = f"cmake/config/{name}.cmake"
        cmake[path] = (PROJECT / path).read_bytes()

    for name in ("ccmath-config.cmake.in", "version.hpp.in"):
        path = f"cmake/in/{name}"
        cmake[path] = (PROJECT / path).read_bytes()

    template = (TEMPLATES / "CMakeLists.txt.in").read_text(encoding="utf-8")
    cmake["CMakeLists.txt"] = template.replace("@VERSION@", version).encode()
    return cmake


def write_tar(path, prefix, files):
    with path.open("xb") as output, gzip.GzipFile(filename="", mode="wb", fileobj=output, mtime=0, compresslevel=6) as compressed:
        with tarfile.open(fileobj=compressed, mode="w") as archive:
            for name, contents in sorted(files.items()):
                member = tarfile.TarInfo(f"{prefix}/{name}")
                member.size = len(contents)
                archive.addfile(member, io.BytesIO(contents))


def write_zip(path, prefix, files):
    with zipfile.ZipFile(path, "x") as archive:
        for name, contents in sorted(files.items()):
            member = zipfile.ZipInfo(f"{prefix}/{name}")
            member.create_system = 3
            member.external_attr = 0o100644 << 16
            archive.writestr(member, contents, compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)


def build_release(version, output):
    output = output.resolve()
    if output.exists() or prepare.ROOT in output.parents:
        raise ValueError("Choose a new output directory outside packaging")

    prefix = f"ccmath-{version}"
    sources = tracked_sources("include/ccmath/*.hpp")
    sources["LICENSE"] = (PROJECT / "LICENSE").read_bytes()

    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent) as temporary:
        work = Path(temporary)
        wrappers = secondary_builds(version, work)
        meson = {name: (wrappers / name).read_bytes() for name in (
            "meson.build", "meson_options.txt", "cmake/in/version.hpp.in",
            "cmake/gen/meson.build", "cmake/gen/ccmath/meson.build",
        )}
        premake = {"premake5.lua": (wrappers / "premake5.lua").read_bytes()}
        cmake = cmake_sources(version)

        release = work / "release"
        assets = release / "assets"
        assets.mkdir(parents=True)
        archive = assets / f"{prefix}.tar.gz"
        write_tar(archive, prefix, sources | cmake | meson | premake)

        registries = release / "registries"
        prepare.prepare(registries, archive, version)

        header = "include/ccmath/version.hpp"
        headers = sources | {header: (work / "generated" / header).read_bytes()}
        bazel = {
            "BUILD.bazel": (TEMPLATES / "BUILD.bazel").read_bytes(),
            "MODULE.bazel": (registries / prepare.BAZEL / version / "MODULE.bazel").read_bytes(),
        }

        write_zip(assets / f"{prefix}-headers.zip", prefix, headers)
        write_zip(assets / f"{prefix}-cmake.zip", prefix, sources | cmake)
        write_zip(assets / f"{prefix}-meson.zip", prefix, sources | meson)
        write_zip(assets / f"{prefix}-premake.zip", prefix, sources | premake)
        write_zip(assets / f"{prefix}-bazel.zip", prefix, headers | bazel)

        checksums = [f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in sorted(assets.iterdir())]
        (assets / "SHA256SUMS").write_bytes("".join(checksums).encode())
        release.rename(output)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Build CCMath source archives and registry entries.")
    parser.add_argument("version", type=prepare.release_version)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()

    try:
        build_release(args.version, args.output)
    except (OSError, KeyError, ValueError, tarfile.TarError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")
