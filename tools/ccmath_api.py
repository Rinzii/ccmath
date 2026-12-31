import json
import subprocess
from collections.abc import Iterable, Iterator
from pathlib import Path
from typing import cast


def public_headers(include: Path, folder: str = "math") -> list[str]:
    directory = include / "ccmath" / folder

    return sorted(
        path.relative_to(include).as_posix()
        for path in directory.rglob("*.hpp")
        if not any(part.startswith("__") or part == "detail" for part in path.relative_to(directory).parts)
    )


def ast_nodes(lines: Iterable[bytes]) -> Iterator[dict]:
    document = bytearray()

    for line in lines:
        document.extend(line)

        if line.rstrip(b"\r\n") == b"}":
            yield json.loads(document)
            document.clear()

    if document.strip():
        raise ValueError("Incomplete Clang AST output")


def ccm_namespaces(compiler: str, include: Path, headers: Iterable[str], *flags: str) -> Iterator[tuple[str, dict]]:
    include = include.resolve()
    command = [
        compiler,
        *flags,
        "-fsyntax-only",
        f"-I{include}",
        "-Xclang",
        "-ast-dump=json",
        "-Xclang",
        "-ast-dump-filter=ccm",
        "-x",
        "c++",
    ]

    for header in headers:
        command.extend(["-include", str(include / header)])

    command.append("-")

    with subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE) as clang:
        for node in ast_nodes(cast(Iterable[bytes], clang.stdout)):
            if node.get("kind") != "NamespaceDecl" or node.get("name") != "ccm":
                continue

            location = node["loc"]
            origin = Path(location.get("expansionLoc", location).get("file", "")).resolve()

            if origin.is_relative_to(include):
                yield origin.relative_to(include).as_posix(), node

        if clang.wait():
            raise subprocess.CalledProcessError(clang.returncode, command)


def public_declarations(node: dict, namespace: str) -> Iterator[tuple[str, dict]]:
    for child in node.get("inner", ()):
        name = child.get("name")

        if not name or name.startswith("_") or name == "detail" or child.get("explicitlyDeleted"):
            continue

        if child["kind"] == "NamespaceDecl":
            scope = namespace if child.get("isInline") else f"{namespace}::{name}"
            yield from public_declarations(child, scope)
        else:
            yield namespace, child
