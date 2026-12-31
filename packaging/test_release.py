import base64
import hashlib
import json
import os
import subprocess
import unittest
import zipfile
from pathlib import Path
from tempfile import TemporaryDirectory

from ccmath_packaging.cli import check_ruff
from ccmath_packaging.library import (
    HEADERS,
    PACKAGING,
    ROOT,
    VERSION_HEADER,
    header_version,
    library_files,
    library_version,
    release_version,
    versioned_header,
)
from ccmath_packaging.prepare import prepare
from ccmath_packaging.release import build_release


class ReleaseTest(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.output = Path(directory.name) / "release"

    def test_versions(self):
        self.assertEqual(release_version(None), library_version())
        self.assertEqual(release_version("v0.42.999"), "0.42.999")

        for version in ("", "1.2", "1.2.3.4", "01.2.3", "1.2.1000", "1.2.-1", "1.2.３", "1.2.3-rc1"):
            with self.subTest(version=version), self.assertRaises(ValueError):
                release_version(version)

    def test_header(self):
        header = (ROOT / VERSION_HEADER).read_bytes()
        tagged = versioned_header(header, "1.42.507")
        self.assertEqual(header_version(tagged.replace(b"#define ", b"#define\t")), "1.42.507")

        with self.assertRaises(ValueError):
            header_version(tagged.replace(b"#define CCMATH_VERSION_PATCH 507", b""))

        with self.assertRaises(ValueError):
            header_version(tagged + b"#define CCMATH_VERSION_MINOR 42\n")

    def test_release(self):
        original = (ROOT / VERSION_HEADER).read_bytes()
        env = dict(os.environ, GIT_INDEX_FILE=str(self.output.parent / "headers.index"))
        subprocess.run(["git", "add", "--intent-to-add", "--", HEADERS], cwd=ROOT, env=env, check=True)
        command = ["ccmath", "release", "--", "v1.42.507", self.output]
        subprocess.run(command, cwd=ROOT, env=env, check=True)
        self.assertEqual((ROOT / VERSION_HEADER).read_bytes(), original)

        assets = self.output / "assets"

        with zipfile.ZipFile(assets / "ccmath-1.42.507-headers.zip") as headers:
            self.assertEqual(set(headers.namelist()), {f"ccmath-1.42.507/{name}" for name in library_files()})
            self.assertEqual(header_version(headers.read(f"ccmath-1.42.507/{VERSION_HEADER}")), "1.42.507")

        registries = self.output / "registries"
        check_ruff(registries)
        module = registries / "bazel-central-registry/modules/ccmath/1.42.507"
        metadata = json.loads((module / "source.json").read_bytes())
        archive = assets / "ccmath-1.42.507.tar.gz"
        overlay = module / "overlay"
        checksums = {overlay / name: digest for name, digest in metadata["overlay"].items()}
        self.assertEqual(set(checksums), {path for path in overlay.rglob("*") if path.is_file()})
        checksums[archive] = metadata["integrity"]

        for path, checksum in checksums.items():
            expected = base64.b64encode(hashlib.sha256(path.read_bytes()).digest()).decode()
            self.assertEqual(checksum, f"sha256-{expected}")

        for example in (
            overlay / "bcr_test/ccmath_test.cpp",
            registries / "conan-center-index/recipes/ccmath/all/test_package/test_package.cpp",
            registries / "staged-recipes/recipes/ccmath/test/main.cpp",
        ):
            self.assertEqual(example.read_bytes(), (PACKAGING / "registry_test.cpp").read_bytes())

    def test_failed_prepare_leaves_no_output(self):
        with self.assertRaises(FileNotFoundError):
            prepare(self.output, self.output.parent / "missing.tar.gz", "1.2.3")

        self.assertEqual(list(self.output.parent.iterdir()), [])

    def test_existing_directories_are_preserved(self):
        self.output.mkdir()

        with self.assertRaises(ValueError):
            build_release("1.2.3", self.output)

        with self.assertRaises(ValueError):
            prepare(PACKAGING / "registries" / "new-output", self.output / "archive", "1.2.3")
