from __future__ import annotations

import json
import sys
from collections.abc import Collection, Iterator, Mapping
from pathlib import Path
from uuid import NAMESPACE_URL, uuid5

from jinja2 import Environment, FileSystemLoader, StrictUndefined, TemplateError

from .library import LIBRARY, OPTIONS, PACKAGING, ROOT, Files, library_files

Builds = dict[str, Files]

EXAMPLES = ROOT / "examples"
MODULE_FILES = tuple(
    path.relative_to(ROOT).as_posix()
    for extension in ("cppm", "cpp", "inc")
    for path in sorted((ROOT / "modules").glob(f"ccmath*.{extension}"))
    if path.is_file()
)
TEMPLATES = PACKAGING / "templates"
SYSTEMS = sorted(folder.name for folder in TEMPLATES.iterdir() if folder.is_dir())

DEFAULTS = {**LIBRARY, "options": OPTIONS.values()}
ENGINE = Environment(
    loader=FileSystemLoader(PACKAGING),
    variable_start_string="[[",
    variable_end_string="]]",
    undefined=StrictUndefined,
    trim_blocks=True,
    lstrip_blocks=True,
    keep_trailing_newline=True,
)


def abi_features(targets: list[tuple[str, str]]) -> list[tuple[str, str]]:
    features = list(targets)
    definitions = set()

    for option in sorted(OPTIONS.values(), key=lambda option: option.abi or ""):
        macro = option.definition

        if not (macro.isascii() and macro.isidentifier() and macro.isupper()) or macro in definitions:
            raise ValueError(f"Invalid or duplicate configuration macro: {macro!r}")

        definitions.add(macro)

        if option.abi is not None:
            features.append((f"defined(CCM_CONFIG_{macro})", option.abi))

    used = set()
    for condition, tag in features:
        valid = tag.isascii() and tag.isalnum() and tag.islower() and tag[0].isalpha()
        if not valid or (tag.startswith("p") and tag[1:].isdigit()) or tag in used:
            raise ValueError(f"Invalid or duplicate ABI tag: {tag!r}")

        if not condition.strip():
            raise ValueError(f"Missing condition for ABI tag: {tag}")

        used.add(tag)

    return features


def macro_arguments(arguments: list[str], prefix: str) -> str:
    tabs, spaces = divmod(len(prefix.expandtabs(4)), 4)
    indent = "\t" * tabs + " " * spaces

    return prefix + (",\n" + indent).join(arguments)


def continued_macro(body: str) -> str:
    lines = body.strip().splitlines()
    continued = [line + " " * max(1, 159 - len(line.expandtabs(4))) + "\\" for line in lines[:-1]]

    return "\n".join([*continued, lines[-1]]) + "\n"


ENGINE.filters["abi_features"] = abi_features
ENGINE.filters["macro_arguments"] = macro_arguments
ENGINE.filters["continued_macro"] = continued_macro
ENGINE.filters["quote"] = json.dumps
ENGINE.filters["guid"] = lambda name: uuid5(NAMESPACE_URL, f"urn:ccmath:example:{name}")


def render_template(path: Path, values: Mapping[str, object]) -> bytes:
    name = path.relative_to(PACKAGING).as_posix()

    try:
        return ENGINE.get_template(name).render({**DEFAULTS, **values}).encode()
    except TemplateError as error:
        raise ValueError(f"{name}: {error}") from error


def template_paths(
    folder: Path, values: Mapping[str, object], *, sources: dict[str, Path] | None = None
) -> Iterator[tuple[str, Path]]:
    if sources is None:
        sources = {}

    for path in sorted(folder.rglob("*.in")):
        filename = path.relative_to(folder).with_suffix("").as_posix()
        name = ENGINE.from_string(filename).render({**DEFAULTS, **values})

        if name in sources:
            raise ValueError(f"{sources[name]} and {path} both generate {name}")

        sources[name] = path
        yield name, path


def render_systems(templates: Path, systems: Collection[str], values: Mapping[str, object]) -> Builds:
    builds = {}
    sources = {}

    for system in sorted(set(systems)):
        folder = templates / system
        paths = template_paths(folder, values, sources=sources)
        files = {name: render_template(path, values) for name, path in paths}

        if not files:
            raise ValueError(f"No templates in {folder}")

        builds[system] = files

    return builds


def build_files(version: str, systems: Collection[str], *, with_tests: bool = False) -> Builds:
    values = {"version": version, "target": "ccmath", "module_files": MODULE_FILES}

    builds = render_systems(TEMPLATES, systems, values)

    if "cmake" in builds:
        for module in MODULE_FILES:
            builds["cmake"][module] = (ROOT / module).read_bytes()

    if with_tests and "cmake" in systems:
        name = "cmake/LibraryOptions.cmake"
        options = render_template(TEMPLATES / "cmake" / f"{name}.in", values | {"target": "ccmath-test-headers"})
        builds["tests"] = {
            f"tests/{name}": options,
            "tests/cmake/ccmath-arch.cmake": builds["cmake"]["cmake/ccmath-arch.cmake"],
        }

    return builds


def combined_files(builds: Builds) -> Files:
    return {name: contents for files in builds.values() for name, contents in files.items()}


def example_files(version: str, systems: Collection[str], names: Collection[str]) -> Files:
    sources = {path.stem: path for path in sorted((EXAMPLES / "src").glob("*.cpp"))}
    unknown = set(names) - sources.keys()

    if unknown:
        raise ValueError(f"Unknown examples: {', '.join(sorted(unknown))}. Choose from {', '.join(sources)}")

    library = library_files() | combined_files(build_files(version, systems))
    shared = {f"subprojects/ccmath/{path}": contents for path, contents in library.items()}

    for header in sorted((EXAMPLES / "common").rglob("*.hpp")):
        shared[header.relative_to(EXAMPLES).as_posix()] = header.read_bytes()

    projects = {}

    for name in sorted(set(names) or sources):
        source = sources[name]
        values = {"version": version, "example": name}
        files = combined_files(render_systems(PACKAGING / "examples", systems, values))
        files[source.name] = source.read_bytes()

        for path, contents in (files | shared).items():
            projects[f"{name}/{path}"] = contents

    return projects


def update_files(output: Path, files: Files, check: bool) -> None:
    changed = []

    for name, contents in files.items():
        path = output / name

        if path.is_file() and path.read_bytes().replace(b"\r\n", b"\n") == contents.replace(b"\r\n", b"\n"):
            continue

        changed.append(name)

        if not check:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(contents)

    if check and changed:
        sys.exit(f"Out of date: {', '.join(changed)}. Run again without --check.")

    if len(changed) == 1:
        print(f"Updated {output / changed[0]}")
    elif changed:
        print(f"Updated {len(changed)} files in {output}")
