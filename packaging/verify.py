import argparse
from pathlib import Path
import shutil
import subprocess
import tarfile
from tempfile import TemporaryDirectory
import zipfile

import prepare


PROJECT = prepare.ROOT.parent
CI = PROJECT / ".github/ci"


def run_consumer(mode, workspace):
    subprocess.run(["bash", CI / "quality-consumers.sh", mode, workspace], cwd=PROJECT, check=True)


def verify_bazel(consumer, version, release):
    module = f'bazel_dep(name = "ccmath", version = "{version}")\n'
    override = 'local_path_override(module_name = "ccmath", path = "subprojects/ccmath")\n'
    rules = 'bazel_dep(name = "rules_cc", version = "0.2.30")\n'
    (consumer / "MODULE.bazel").write_text(module + rules + override, encoding="utf-8")
    (consumer / "BUILD.bazel").write_text(
        'load("@rules_cc//cc:cc_test.bzl", "cc_test")\n'
        'cc_test(name = "consumer", srcs = ["main.cpp"], deps = ["@ccmath"])\n',
        encoding="utf-8",
    )
    bazel = ["bazel", "--batch", "test", "--cxxopt=-std=c++17", "--lockfile_mode=off"]
    subprocess.run([*bazel, "//:consumer"], cwd=consumer, check=True)

    registry = release / "registries/bazel-central-registry"
    registered = consumer.parent / "registered"
    registered.mkdir()
    (registered / "MODULE.bazel").write_text(module, encoding="utf-8")
    subprocess.run([
        *bazel, f"--registry={registry.as_uri()}", "--registry=https://bcr.bazel.build",
        f"--distdir={release / 'assets'}", "@ccmath//:ccmath_test",
    ], cwd=registered, check=True)


def verify(release):
    assets = release / "assets"
    archive, = assets.glob("ccmath-*.tar.gz")
    prefix = archive.name.removesuffix(".tar.gz")
    version = prepare.release_version(prefix.removeprefix("ccmath-"))
    components = ", ".join(version.split("."))
    source = (PROJECT / "integration/vendored-consumer/main.cpp").read_text(encoding="utf-8")
    source = f"#include <ccmath/version.hpp>\nstatic_assert(CCMATH_VERSION == CCMATH_TO_VERSION({components}));\n" + source

    with TemporaryDirectory() as temporary:
        work = Path(temporary)
        with tarfile.open(archive, "r:gz") as tar:
            tar.extractall(work, filter="data")

        library = work / "cmake/library"
        subprocess.run(["cmake", "-S", work / prefix, "-B", library, "-G", "Ninja"], check=True)
        subprocess.run(["cmake", "--build", library], check=True)

        for tool in ("headers", "cmake", "meson", "premake", "bazel", "wrapdb"):
            workspace = work / tool
            consumer = workspace / "consumer"
            vendor = consumer / "subprojects/ccmath"
            vendor.parent.mkdir(parents=True)
            if tool == "wrapdb":
                cache = vendor.parent / "packagecache"
                cache.mkdir()
                shutil.copy2(archive, cache)
                shutil.copy2(release / "registries/wrapdb/subprojects/ccmath.wrap", vendor.parent)
            else:
                with zipfile.ZipFile(assets / f"{prefix}-{tool}.zip") as bundle:
                    bundle.extractall(workspace)
                (workspace / prefix).rename(vendor)

            (consumer / "main.cpp").write_text(source, encoding="utf-8")
            if tool == "headers":
                subprocess.run([
                    "c++", "-std=c++17", "-I", vendor / "include", "main.cpp", "-o", "consumer",
                ], cwd=consumer, check=True)
                subprocess.run([consumer / "consumer"], check=True)
            elif tool == "bazel":
                verify_bazel(consumer, version, release)
            else:
                shutil.copytree(CI / "quality-consumer", consumer, dirs_exist_ok=True)
                if tool == "cmake":
                    run_consumer("installed", workspace)
                    run_consumer("vendored", workspace)
                else:
                    run_consumer("meson" if tool == "wrapdb" else tool, workspace)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description="Compile and run C++17 consumers against the release archives.")
    parser.add_argument("release", type=Path)
    verify(parser.parse_args().release.resolve())
