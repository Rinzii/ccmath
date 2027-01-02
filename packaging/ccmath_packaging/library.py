from __future__ import annotations

import json
import subprocess
import sys
from dataclasses import dataclass
from pathlib import Path

Files = dict[str, bytes]


def project_root() -> Path:
    cwd = Path.cwd()

    for root in (Path(__file__).resolve().parents[2], cwd, *cwd.parents):
        if (root / "packaging/library.json").is_file():
            return root

    sys.exit("Run ccmath from a CCMath checkout containing packaging/library.json.")


@dataclass(frozen=True)
class Option:
    name: str
    help: str
    abi: str | None
    macro: str = ""
    cmake: str = ""
    inverse: str = ""
    inverse_help: str = ""
    non_msvc_flag: str = ""

    @property
    def definition(self) -> str:
        return self.macro or self.name.upper()


ROOT = project_root()
PACKAGING = ROOT / "packaging"

try:
    LIBRARY = json.loads((PACKAGING / "library.json").read_text(encoding="utf-8"))
    INCLUDE = LIBRARY["include_dir"]
    CPP_STANDARD = LIBRARY["cpp_standard"]
    OPTIONS = {name: Option(name, **settings) for name, settings in LIBRARY["options"].items()}
except (OSError, KeyError, TypeError, ValueError) as error:
    sys.exit(f"packaging/library.json: {error}")

HEADERS = f"{INCLUDE}/ccmath"
VERSION_HEADER = f"{HEADERS}/version.hpp"
VERSION_MACROS = ("CCMATH_VERSION_MAJOR", "CCMATH_VERSION_MINOR", "CCMATH_VERSION_PATCH")


def library_files(*, tracked: bool = False) -> Files:
    if tracked:
        paths = subprocess.check_output(["git", "ls-files", "-z", "--", f"{HEADERS}/*.hpp"], cwd=ROOT)
        headers = [name for name in paths.decode().split("\0") if name]
    else:
        headers = [path.relative_to(ROOT).as_posix() for path in sorted((ROOT / HEADERS).rglob("*.hpp"))]

    return {name: (ROOT / name).read_bytes() for name in ["LICENSE", *headers]}


def checked_version(version: str) -> str:
    parts = version.split(".")

    if len(parts) != 3 or not all(
        part.isascii() and part.isdecimal() and len(part) <= 3 and str(int(part)) == part for part in parts
    ):
        raise ValueError("Expected a version like 0.4.0 with up to three digits per component")

    return version


def version_line_numbers(lines: list[str]) -> dict[str, int]:
    indices = {}

    for index, line in enumerate(lines):
        fields = line.split(maxsplit=2)

        if len(fields) == 3 and fields[0] == "#define" and fields[1] in VERSION_MACROS:
            name = fields[1]

            if name in indices:
                raise ValueError(f"{VERSION_HEADER} defines {name} twice")

            indices[name] = index

    if indices.keys() != set(VERSION_MACROS):
        raise ValueError(f"{VERSION_HEADER} must define major, minor and patch versions")

    return indices


def header_version(header: bytes) -> str:
    lines = header.decode().splitlines()
    indices = version_line_numbers(lines)
    numbers = [lines[indices[name]].split(maxsplit=2)[2].strip() for name in VERSION_MACROS]

    return checked_version(".".join(numbers))


def library_version() -> str:
    return header_version((ROOT / VERSION_HEADER).read_bytes())


def release_version(value: str | None) -> str:
    return library_version() if value is None else checked_version(value.removeprefix("v"))


def versioned_header(header: bytes, version: str) -> bytes:
    lines = header.decode().splitlines(keepends=True)
    indices = version_line_numbers(lines)

    for name, value in zip(VERSION_MACROS, version.split(".")):
        lines[indices[name]] = f"#define {name} {value}\n"

    return "".join(lines).encode()
