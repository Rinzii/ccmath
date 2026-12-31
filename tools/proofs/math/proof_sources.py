# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Shared inputs and output format for CCMath's numerical proofs."""

from pathlib import Path
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
import ccmath_sources as sources
import generation


def sollya(name):
    command = ["sollya", "--warnonstderr", "--noprompt", sources.proof(name)]

    return subprocess.run(command, stdout=subprocess.PIPE, text=True, check=True).stdout


def regenerate(name):
    return [line.split() for line in sollya(name).splitlines() if line.strip()]


def hex_words(values):
    return ", ".join(float(x).hex() for x in values)


def inverse_cells(rows, count, degree, label):
    lines = []
    end = 2 + degree

    for i, row in enumerate(rows):
        if i % count == 0:
            lines.append("\t\t// " + label(i // count))

        lines.extend((
            "\t\t{" + hex_words(row[:2]) + ",",
            "\t\t {" + hex_words(row[2:6]) + ",",
            "\t\t  " + hex_words(row[6:end]) + "}, " + hex_words(row[end:]) + "},",
        ))

    return "\n".join(lines)
