# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
"""Instantiate a trusted native proof template. Bind @name@ slots with name=literal.

    generate.py template.lean.in Witness.lean name=literal ...
    generate.py template.g.in goal.g name=literal ...
    generate.py goal.g Proof.v

Write each slot as a separate numeric operand. Slots in comments and quoted text stay literal. Lean checks the destination module with warnings as errors. Gappa can emit a .v certificate directly from .g.in.
"""

import argparse
import subprocess
import tempfile
from pathlib import Path

from .gappa import gappa_certificate
from .native_template import compile_template


def parse_bindings(bindings):
    values = {}
    for binding in bindings:
        name, sep, value = binding.partition("=")
        if not sep:
            raise ValueError(f"expected name=literal binding, got {binding!r}")

        if name in values:
            raise ValueError(f"duplicate binding: {name!r}")

        values[name] = value

    return values


def generate(source, output, bindings):
    lean = source.name.endswith(".lean.in") and output.suffix == ".lean"
    text = source.read_bytes().decode("utf-8")
    if lean or (source.name.endswith(".g.in") and output.suffix in (".g", ".v")):
        template = compile_template(text, "lean" if lean else "gappa")
        text = template.render(parse_bindings(bindings))
    elif source.suffix == ".g" and output.suffix == ".v":
        if bindings:
            raise ValueError("native .g input does not accept bindings; use .g.in")
    else:
        raise ValueError("expected .lean.in to .lean, .g.in to .g or .v, or .g to .v")

    output = output.parent.resolve() / output.name
    root = Path.cwd() if lean and output.is_relative_to(Path.cwd()) else output.parent
    with tempfile.TemporaryDirectory(dir=output.parent) as work:
        # Private Lean names depend on the destination module name.
        temp = Path(work) / output.relative_to(root)
        temp.parent.mkdir(parents=True, exist_ok=True)
        if lean:
            temp.write_bytes(text.encode("utf-8"))
            checked = subprocess.run(
                [
                    "lean",
                    "-DwarningAsError=true",
                    "-DautoImplicit=false",
                    "-R",
                    work,
                    temp,
                ],
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                encoding="utf-8",
                check=False,
            )

            if checked.returncode:
                raise ValueError(
                    checked.stdout.strip()
                    or f"Lean exited with status {checked.returncode}"
                )

            print(checked.stdout, end="")
        else:
            certificate = gappa_certificate(text)
            temp.write_bytes(
                (certificate if output.suffix == ".v" else text).encode("utf-8")
            )

        temp.replace(output)


def main():
    parser = argparse.ArgumentParser(
        description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter
    )
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("bindings", metavar="name=literal", nargs="*")
    args = parser.parse_args()
    try:
        generate(args.source, args.output, args.bindings)
    except (ValueError, OSError) as error:
        parser.exit(1, f"{parser.prog}: {error}\n")


if __name__ == "__main__":
    main()
