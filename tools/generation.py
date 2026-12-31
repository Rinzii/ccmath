# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from difflib import unified_diff
from itertools import islice
from os.path import relpath
from pathlib import Path
from string import Template
import sys
from textwrap import dedent, indent

from ccmath_sources import ROOT, TOOLS, header

TEMPLATES = TOOLS / "templates"
TABLES = {
    "asin": "asin_table.py",
    "atan": "atan_table.py",
    "erf": "erf.py",
    "gamma": "gamma.py",
    "powl": "generate_powl_ld80_tables.py",
    "sincos": "sincos_grid.py",
    "tan": "tan_table.py",
}


def render(name, /, **sections):
    path = TEMPLATES / (name + ".in")
    template = Template(path.read_text(encoding="utf-8"))
    names = {match["named"] or match["braced"] for match in template.pattern.finditer(template.template)}
    unused = sections.keys() - names

    if unused:
        raise ValueError(f"Unused sections in {path}: {', '.join(sorted(unused))}")

    try:
        lines = []

        for line in template.template.splitlines(keepends=True):
            prefix, marker, section = line.partition("$")
            key = section.rstrip()

            if marker and not prefix.strip() and key in sections:
                lines.append(indent(dedent(sections[key]), prefix) + section[len(key):])
            else:
                lines.append(Template(line).substitute(sections))

        return "".join(lines)
    except (KeyError, ValueError) as error:
        raise ValueError(f"{path}: {error}") from error


def render_table(path, script, /, **sections):
    target, = (name for name, filename in TABLES.items() if filename == Path(script).name)
    config = Path(relpath(header("abi.hpp").parent, path.parent)).as_posix()
    command = f"python3 {TOOLS.relative_to(ROOT).as_posix()}/generate.py {target}"

    return render(path.name, preamble=render("table.hpp").rstrip(), config=config,
                  command=command, **sections)


def show_diff(before, after, old_name, new_name):
    changes = unified_diff(before.splitlines(True), after.splitlines(True), old_name, new_name)
    sys.stderr.writelines(islice(changes, 50))


def update(files, *, check):
    stale = []

    for path, source in files.items():
        current = path.read_text(encoding="utf-8") if path.exists() else ""

        if current == source:
            continue

        name = path.relative_to(ROOT).as_posix()

        if check:
            show_diff(current, source, name, "generated")
            stale.append(name)
        else:
            path.write_bytes(source.encode("utf-8"))
            print(f"Updated {name}")

    if stale:
        raise ValueError(f"Outdated files: {', '.join(stale)}")
