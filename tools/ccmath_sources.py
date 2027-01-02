# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Locate CCMath sources by filename and, for shared names, their owning directory."""

import argparse
from functools import lru_cache
from pathlib import Path

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
INCLUDE = ROOT / "include"
HEADERS = INCLUDE / "ccmath"
TESTS = ROOT / "tests"


@lru_cache(maxsize=None)
def _index(directory):
    files = {}

    for path in directory.rglob("*"):
        if path.suffix in {".hpp", ".cpp", ".cppm", ".h", ".c", ".py", ".sollya", ".in", ".symbols"} and path.is_file():
            files.setdefault(path.name, []).append(path)

    return files


def _source(directory, name, owner):
    paths = _index(directory).get(name, ())

    if owner is not None:
        paths = [path for path in paths if path.parent.name == owner]

    if len(paths) != 1:
        matches = ", ".join(sorted(path.relative_to(ROOT).as_posix() for path in paths))
        key = f"{owner}/{name}" if owner else name

        raise ValueError(f"Expected one {key} under {directory}, found {matches or 'none'}")

    return paths[0]


def header(name, owner=None):
    return _source(HEADERS, name, owner)


def generated_header(name, sibling, owner=None):
    if name in _index(HEADERS):
        return header(name)

    return header(sibling, owner).with_name(name)


def proof(name):
    return _source(TOOLS / "proofs", name, None)


def test_source(name, owner=None):
    return _source(TESTS, name, owner)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("kind", choices=("header", "test"))
    parser.add_argument("name")
    parser.add_argument("--owner")
    args = parser.parse_args()
    lookup = header if args.kind == "header" else test_source

    try:
        print(lookup(args.name, args.owner))
    except ValueError as error:
        parser.error(str(error))
