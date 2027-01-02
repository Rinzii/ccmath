from __future__ import annotations

import base64
import hashlib
import io
import os
import shutil
import subprocess
import tarfile
from collections.abc import Generator
from contextlib import contextmanager
from pathlib import Path
from tempfile import TemporaryDirectory
from urllib.request import urlopen

from .generate_builds import render_template, template_paths
from .library import PACKAGING, VERSION_HEADER, header_version

REGISTRIES = PACKAGING / "registries"


@contextmanager
def new_directory(output: Path) -> Generator[Path, None, None]:
    output = output.resolve()

    if output.exists() or PACKAGING in output.parents:
        raise ValueError("Choose a new output directory outside packaging")

    output.parent.mkdir(parents=True, exist_ok=True)

    with TemporaryDirectory(dir=output.parent) as temporary:
        staging = Path(temporary) / output.name
        staging.mkdir()
        yield staging
        staging.rename(output)


def archive_url(version: str) -> str:
    return f"https://github.com/Rinzii/ccmath/releases/download/v{version}/ccmath-{version}.tar.gz"


def check_version(archive: bytes, version: str) -> None:
    declarations = {
        VERSION_HEADER: version,
        "meson.build": f"version: '{version}',",
        "CMakeLists.txt": f"project(ccmath VERSION {version} LANGUAGES CXX)",
    }

    with tarfile.open(fileobj=io.BytesIO(archive), mode="r:gz") as tar:
        for name, expected in declarations.items():
            member = tar.getmember(f"ccmath-{version}/{name}")
            contents = tar.extractfile(member) if member.isfile() else None

            if contents is None:
                raise ValueError(f"{name} must be a regular file")

            if name == VERSION_HEADER:
                matches = header_version(contents.read()) == expected
            else:
                matches = any(line.decode().strip() == expected for line in contents)

            if not matches:
                raise ValueError(f"{name} must declare CCMath {version}")


def integrity(contents: bytes) -> str:
    digest = hashlib.sha256(contents).digest()

    return "sha256-" + base64.b64encode(digest).decode("ascii")


def port_tree(port: Path) -> str:
    environment = {name: value for name, value in os.environ.items() if not name.startswith("GIT_")}
    environment.update(GIT_CONFIG_GLOBAL=os.devnull, GIT_CONFIG_NOSYSTEM="1", GIT_ATTR_NOSYSTEM="1")

    with TemporaryDirectory() as repository:
        git = ["git", "-C", repository]
        subprocess.run([*git, "init", "--quiet", "--object-format=sha1"], env=environment, check=True)

        shutil.copytree(port, repository, dirs_exist_ok=True)
        subprocess.run([*git, "add", "--force", "."], env=environment, check=True)

        return subprocess.check_output([*git, "write-tree"], env=environment, text=True).strip()


def write_registries(entries: Path, archive: bytes, version: str) -> None:
    check_version(archive, version)
    major, minor, patch = map(int, version.split("."))
    values = {
        "version": version,
        "packed_version": major * 1000000 + minor * 1000 + patch,
        "archive_url": archive_url,
        "archive_sha256": hashlib.sha256(archive).hexdigest(),
        "archive_sha512": hashlib.sha512(archive).hexdigest(),
        "archive_sri": integrity(archive),
    }

    module = entries / "bazel-central-registry/modules/ccmath" / version
    manifests = (module / "source.json", entries / "vcpkg/versions/c-/ccmath.json")
    templates = {entries / name: template for name, template in template_paths(REGISTRIES, values)}

    for path, template in templates.items():
        path.parent.mkdir(parents=True, exist_ok=True)

        if path not in manifests:
            path.write_bytes(render_template(template, values))

    overlay = module / "overlay"
    values["overlay"] = {
        path.relative_to(overlay).as_posix(): integrity(path.read_bytes())
        for path in templates
        if path.is_relative_to(overlay)
    }
    values["vcpkg_tree"] = port_tree(entries / "vcpkg/ports/ccmath")

    for path in manifests:
        path.write_bytes(render_template(templates[path], values))


def prepare(output: Path, archive_file: Path | None, version: str) -> None:
    with new_directory(output) as entries:
        if archive_file is None:
            url = archive_url(version)

            try:
                with urlopen(url, timeout=60) as release:
                    archive = release.read()
            except OSError as error:
                raise ValueError(f"Could not download {url}: {error}") from error
        else:
            archive = archive_file.read_bytes()

        write_registries(entries, archive, version)
