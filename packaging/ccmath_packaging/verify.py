import json
import os
import shutil
import subprocess
import tarfile
import zipfile
from pathlib import Path
from tempfile import TemporaryDirectory
from typing import TYPE_CHECKING

from .generate_builds import SYSTEMS, render_template
from .library import CPP_STANDARD, INCLUDE, OPTIONS, PACKAGING, ROOT, release_version

if not TYPE_CHECKING and not hasattr(tarfile, "data_filter"):
    from backports import tarfile

CI = ROOT / ".github/ci"
CONSUMER = CI / "quality-consumer"
BAZEL = ["bazel", "--batch", "--ignore_all_rc_files"]
BAZEL_OPTIONS = [f"--cxxopt=-std=c++{CPP_STANDARD}"]
FP_FLAG = OPTIONS["deterministic"].non_msvc_flag


def run_consumer(mode: str, workspace: Path, *args: Path) -> None:
    subprocess.run(["bash", CI / "quality-consumers.sh", mode, workspace, *args], cwd=ROOT, check=True)


def verify_msbuild(consumer: Path) -> None:
    project = ["dotnet", "msbuild", "msbuild.proj", "-nologo", "-t:ClCompile", "-p:Platform=x64"]
    include = consumer / "subprojects/ccmath" / INCLUDE
    cases = (
        ("v143", "", "Precise", False),
        ("v143", "", "Precise", True),
        ("v143", "stdcpp20", "", True),
        ("v143", "stdcpp20", "Strict", True),
        ("v143", "stdcpp20", "Fast", False),
        ("ClangCL", "Default", "", False),
        ("ClangCL", "stdcpp20", "Precise", True),
    )

    for toolset, standard, model, deterministic in cases:
        options = [f"-p:PlatformToolset={toolset}", f"-p:ConsumerStandard={standard}", f"-p:ConsumerFP={model}"]

        if deterministic:
            options.append("-p:CCMATH_DETERMINISTIC=true")

        output = subprocess.check_output([*project, "-getItem:ClCompile", *options], cwd=consumer)
        (item,) = json.loads(output)["Items"]["ClCompile"]
        directory, inherited = item["AdditionalIncludeDirectories"].split(";")

        if not include.samefile(directory) or inherited != "common":
            raise ValueError(f"{toolset} did not preserve the include directories")

        definitions = "CCMATH_CONFIGURED;CONSUMER"
        if deterministic:
            definitions = f"CCM_CONFIG_DETERMINISTIC;CCMATH_TARGET_DETERMINISTIC;{definitions}"

        expected = {
            "LanguageStandard": f"stdcpp{CPP_STANDARD}" if standard in ("", "Default") else standard,
            "PreprocessorDefinitions": definitions,
            "AdditionalOptions": f"/W3 /clang:{FP_FLAG}" if deterministic and toolset == "ClangCL" else "/W3",
            "EnableEnhancedInstructionSet": None,
            "FloatingPointModel": "Strict" if deterministic and toolset != "ClangCL" else model or None,
        }

        for key, value in expected.items():
            if item.get(key) != value:
                raise ValueError(f"{toolset} {key}: expected {value}, got {item.get(key)}")

    output = subprocess.check_output([*project, "-getItem:ClCompile", "-p:CCMATH_SIMD_PREFER=AVX2"], cwd=consumer)
    (item,) = json.loads(output)["Items"]["ClCompile"]
    if item.get("EnableEnhancedInstructionSet") != "AdvancedVectorExtensions2":
        raise ValueError("CCMATH_SIMD_PREFER=AVX2 did not enable AVX2")

    for setting, diagnostic in (
        ("ConsumerStandard=stdcpp14", f"CCMath requires C++{CPP_STANDARD}"),
        ("ConsumerFP=Fast", "CCMath deterministic mode requires /fp:strict"),
    ):
        command = [*project, "-p:PlatformToolset=v143", "-p:CCMATH_DETERMINISTIC=true", f"-p:{setting}"]
        run = subprocess.run(command, cwd=consumer, capture_output=True, text=True, check=False)

        if run.returncode == 0 or diagnostic not in run.stdout + run.stderr:
            raise ValueError(f"Expected a CCMath diagnostic for {setting}")


def verify_bazel(consumer: Path, version: str) -> None:
    template = PACKAGING / "examples/bazel/MODULE.bazel.in"
    (consumer / "MODULE.bazel").write_bytes(render_template(template, {"version": version}))

    flags = "providers(target)['TemplateVariableInfo'].variables['CCMATH_CXXOPTS']"
    query = [
        *BAZEL,
        "cquery",
        *BAZEL_OPTIONS,
        "@ccmath//:ccmath_cxxopts",
        "--output=starlark",
        f"--starlark:expr={flags}",
    ]
    defaults = subprocess.check_output(query, cwd=consumer, text=True).strip()
    if defaults:
        raise ValueError(f"Unexpected default CCMath compiler options: {defaults}")

    for enabled in (False, True):
        options = [*BAZEL_OPTIONS, "--define", f"ccmath_deterministic={str(enabled).lower()}"]
        query = [*BAZEL, "aquery", *options, "--output=jsonproto", 'mnemonic("CppCompile", //:consumer)']
        (action,) = json.loads(subprocess.check_output(query, cwd=consumer))["actions"]

        for expected in ("-DCCM_CONFIG_DETERMINISTIC", FP_FLAG):
            if (expected in action["arguments"]) != enabled:
                raise ValueError(f"Unexpected {expected} setting with ccmath_deterministic={enabled}")

        subprocess.run([*BAZEL, "test", *options, "//:consumer", "//:direct"], cwd=consumer, check=True)


def verify_registry(registered: Path, version: str, release: Path) -> None:
    registry = release / "registries/bazel-central-registry"
    registered.mkdir()
    (registered / "MODULE.bazel").write_text(f'bazel_dep(name = "ccmath", version = "{version}")\n', encoding="utf-8")
    subprocess.run(
        [
            *BAZEL,
            "test",
            *BAZEL_OPTIONS,
            f"--registry={registry.as_uri()}",
            "--registry=https://bcr.bazel.build",
            f"--distdir={release / 'assets'}",
            "@ccmath//:ccmath_test",
        ],
        cwd=registered,
        check=True,
    )


def unpack_consumer(release: Path, archive: Path, workspace: Path) -> Path:
    consumer = workspace / "consumer"
    shutil.copytree(CONSUMER, consumer)
    projects = consumer / "subprojects"
    projects.mkdir()

    if workspace.name == "wrapdb":
        cache = projects / "packagecache"
        cache.mkdir()
        shutil.copy2(archive, cache)
        shutil.copy2(release / "registries/wrapdb/subprojects/ccmath.wrap", projects)
    else:
        prefix = archive.name.removesuffix(".tar.gz")

        with zipfile.ZipFile(archive.with_name(f"{prefix}-{workspace.name}.zip")) as bundle:
            bundle.extractall(workspace)

        (workspace / prefix).rename(projects / "ccmath")

    return consumer


def verify(release: Path) -> None:
    (archive,) = (release / "assets").glob("ccmath-*.tar.gz")
    prefix = archive.name.removesuffix(".tar.gz")
    version = release_version(prefix.removeprefix("ccmath-"))
    components = ", ".join(version.split("."))
    source = (CONSUMER / "main.cpp").read_text(encoding="utf-8")
    assertion = f"#include <ccmath/version.hpp>\nstatic_assert(CCMATH_VERSION == CCMATH_TO_VERSION({components}));\n"

    with TemporaryDirectory() as temporary:
        work = Path(temporary)

        with tarfile.open(archive, "r:gz") as tar:
            tar.extractall(work, filter="data")

        for tool in ("headers", *SYSTEMS, "wrapdb"):
            workspace = work / tool
            consumer = unpack_consumer(release, archive, workspace)
            (consumer / "main.cpp").write_text(assertion + source, encoding="utf-8")

            if tool == "headers":
                compiler = os.environ.get("CXX", "c++")
                include = consumer / "subprojects/ccmath" / INCLUDE
                command = [compiler, f"-std=c++{CPP_STANDARD}", "-I", include, "main.cpp", "-o", "consumer"]
                subprocess.run(command, cwd=consumer, check=True)
                subprocess.run([consumer / "consumer"], check=True)
                run_consumer("headers", workspace)
            elif tool == "bazel":
                verify_bazel(consumer, version)
                verify_registry(workspace / "registered", version, release)
            elif tool == "msbuild":
                verify_msbuild(consumer)
            else:
                if tool == "cmake":
                    run_consumer("installed", workspace, work / prefix)

                run_consumer("meson" if tool == "wrapdb" else tool, workspace)
