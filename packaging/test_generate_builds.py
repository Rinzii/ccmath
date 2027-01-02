import subprocess
import unittest
import xml.etree.ElementTree as ET
from dataclasses import replace
from pathlib import Path
from tempfile import TemporaryDirectory

from ccmath_packaging import generate_builds
from ccmath_packaging.library import OPTIONS, ROOT

MSBUILD = {"ms": "http://schemas.microsoft.com/developer/msbuild/2003"}


class GenerateBuildsTest(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.output = Path(directory.name)

    def generate(self, *options, status=0):
        command = ["ccmath", "generate", *options]
        run = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, check=False)
        self.assertEqual(run.returncode, status, run.stderr)

        return run.stderr

    def test_checked_in_files(self):
        self.generate("--all", "--check")

    def test_default_and_selected_systems(self):
        self.generate("--output-dir", self.output / "default")
        self.generate("--cmake", "--output-dir", self.output / "explicit")

        for name in ("default", "explicit"):
            directory = self.output / name
            self.assertTrue((directory / "CMakeLists.txt").is_file())
            self.assertTrue((directory / "cmake/LibraryOptions.cmake").is_file())
            self.assertFalse((directory / "meson.build").exists())
            self.assertFalse((directory / "ccmath.props").exists())

        selected = self.output / "selected"
        self.generate("--meson", "--premake", "--output-dir", selected)
        self.assertTrue((selected / "meson.build").is_file())
        self.assertTrue((selected / "premake5.lua").is_file())
        self.assertFalse((selected / "CMakeLists.txt").exists())

        self.generate("--meson", "--check", "--output-dir", selected)
        stale = self.generate("--all", "--check", "--output-dir", selected, status=1)
        self.assertIn("BUILD.bazel", stale)
        self.assertFalse((selected / "BUILD.bazel").exists())

    def test_export_build_files(self):
        self.generate("--all", "--output-dir", self.output)
        self.generate("--all", "--output-dir", self.output, "--check")

        for name in ("CMakeLists.txt", "meson.build", "premake5.lua", "BUILD.bazel", "ccmath.props"):
            self.assertTrue((self.output / name).is_file(), name)

        for name in ("include", "LICENSE", "tests"):
            self.assertFalse((self.output / name).exists(), name)

    def test_configured_options(self):
        self.generate("--all", "--output-dir", self.output)
        cmake = (self.output / "cmake/LibraryOptions.cmake").read_text(encoding="utf-8")
        arch = (self.output / "cmake/ccmath-arch.cmake").read_text(encoding="utf-8")
        meson = (self.output / "meson.build").read_text(encoding="utf-8")
        bazel = (self.output / "ccmath.bzl").read_text(encoding="utf-8")
        premake = (self.output / "premake5.lua").read_text(encoding="utf-8")
        props = ET.parse(self.output / "ccmath.props")
        definitions = {
            group.get("Condition"): group.findtext("ms:ClCompile/ms:PreprocessorDefinitions", namespaces=MSBUILD)
            for group in props.findall("ms:ItemDefinitionGroup", MSBUILD)
        }

        for build in (cmake, meson, bazel, premake):
            self.assertIn("CCMATH_CONFIGURED", build)

        self.assertIn("CCM_CONFIG_${definition}", cmake)
        self.assertIn("CCMATH_TARGET_${CMAKE_MATCH_1}", arch)
        self.assertIn('"CCM_CONFIG_" + macro, "CCMATH_TARGET_" + macro', bazel)
        self.assertIn('"CCM_CONFIG_" .. option.define', premake)
        self.assertIn('"CCMATH_TARGET_" .. option.define', premake)
        self.assertEqual(definitions[None], "CCMATH_CONFIGURED;%(PreprocessorDefinitions)")

        for option in OPTIONS.values():
            macro = option.definition
            name = option.inverse or option.name
            self.assertIn(f"ccmath_option({(option.cmake or option.name).upper()} {macro}\n", cmake)
            condition = f"if {'not ' if option.inverse else ''}get_option('{name}')"
            self.assertIn(f"{condition}\n    ccmath_args += ['-DCCM_CONFIG_{macro}', '-DCCMATH_TARGET_{macro}']", meson)
            self.assertIn(f'"{option.name}": ("{macro}",', bazel)
            self.assertIn(f'name = "ccmath-{name.replace("_", "-")}",\n        define = "{macro}"', premake)
            property_enabled = f"'$(CCMATH_{option.name.upper()})' == 'true'"
            self.assertEqual(
                definitions[property_enabled], f"CCM_CONFIG_{macro};CCMATH_TARGET_{macro};%(PreprocessorDefinitions)"
            )

    def test_installed_cmake_flags(self):
        option = replace(OPTIONS["disable_errno"], non_msvc_flag="-fno-math-errno")
        template = generate_builds.TEMPLATES / "cmake/cmake/ccmath-config.cmake.in"
        config = generate_builds.render_template(template, {"options": [option]}).decode()
        self.assertIn(f'"CCM_CONFIG_{option.definition}" IN_LIST _ccmath_definitions', config)
        self.assertIn(f"/clang:{option.non_msvc_flag}", config)
        self.assertIn(f":{option.non_msvc_flag}>", config)

    def test_msbuild(self):
        directory = self.output / "consumer project"
        self.generate("--msbuild", "--output-dir", directory)
        self.assertFalse((directory / "CMakeLists.txt").exists())

        names = ("unit_circle", "hypot_distance")
        projects = self.output / "projects"
        self.generate("--msbuild", "--examples", *names, "--output-dir", projects)
        self.generate("--msbuild", "--examples", *names, "--output-dir", projects, "--check")

        guids = set()

        for name in names:
            project = projects / name
            xml = ET.parse(project / f"{name}.vcxproj")
            guids.add(xml.findtext(".//ms:ProjectGuid", namespaces=MSBUILD))
            configs = xml.findall("ms:PropertyGroup[@Label='Configuration']", MSBUILD)
            self.assertTrue(configs)

            for config in configs:
                self.assertEqual(config.findtext("ms:PlatformToolset", namespaces=MSBUILD), "$(DefaultPlatformToolset)")

            sources = xml.findall("ms:ItemGroup/ms:ClCompile", MSBUILD)
            self.assertEqual([item.get("Include") for item in sources], [f"{name}.cpp"])
            self.assertTrue((project / "subprojects/ccmath/ccmath.props").is_file())

        self.assertNotIn(None, guids)
        self.assertEqual(len(guids), 2)

    def test_separate_projects(self):
        names = ("unit_circle", "hypot_distance")
        projects = self.output / "projects"
        self.generate("--examples", *names, "--bazel", "--output-dir", projects)
        self.assertEqual({path.name for path in projects.iterdir()}, set(names))

        for name in names:
            project = projects / name
            self.assertEqual(list(project.glob("*.cpp")), [project / f"{name}.cpp"])
            self.assertTrue((project / "BUILD.bazel").is_file())
            self.assertTrue((project / "subprojects/ccmath/MODULE.bazel").is_file())
            self.assertFalse((project / "CMakeLists.txt").exists())

    def test_all_examples(self):
        projects = self.output / "projects"
        self.generate("--all", "--examples", "--output-dir", projects)

        names = {source.stem for source in (generate_builds.EXAMPLES / "src").glob("*.cpp")}
        self.assertEqual({path.name for path in projects.iterdir()}, names)

        for project in projects.iterdir():
            library = project / "subprojects/ccmath"
            self.assertTrue((library / "include/ccmath/ccmath.hpp").is_file())
            self.assertTrue((library / "LICENSE").is_file())

            for name in ("CMakeLists.txt", "meson.build", "premake5.lua", "BUILD.bazel", f"{project.name}.vcxproj"):
                self.assertTrue((project / name).is_file(), name)

    def test_invalid_selection_writes_nothing(self):
        projects = self.output / "projects"
        self.generate("--examples", "unit_circle", "missing_example", "--output-dir", projects, status=2)
        self.assertEqual(list(self.output.iterdir()), [])

    def test_conflicting_templates(self):
        (self.output / "1.2.3.txt.in").touch()
        (self.output / "[[ version ]].txt.in").touch()

        with self.assertRaises(ValueError) as error:
            dict(generate_builds.template_paths(self.output, {"version": "1.2.3"}))

        self.assertIn("both generate 1.2.3.txt", str(error.exception))

    def test_windows_line_endings(self):
        contents = {"main.cpp": b"int main() {}\r\n"}
        (self.output / "main.cpp").write_bytes(contents["main.cpp"])
        generate_builds.update_files(self.output, contents, check=True)
        generate_builds.update_files(self.output, {"main.cpp": b"int main() {}\n"}, check=True)
