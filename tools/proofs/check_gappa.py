# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Replay native Gappa assertions with explicit bounds."""

import argparse
from pathlib import Path

from ccmath_proofs.gappa import gappa_certificate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("path", type=Path)
    path = parser.parse_args().path

    if path.is_dir():
        goals = sorted(goal for goal in path.rglob("*.g") if goal.is_file())

        if not goals:
            parser.exit(1, f"{path}: no native .g files found\n")
    elif path.suffix == ".g":
        goals = [path]
    else:
        parser.exit(1, f"{path}: expected a native .g file or directory\n")

    for goal in goals:
        try:
            gappa_certificate(goal.read_text(encoding="utf-8"))
        except (ValueError, OSError) as error:
            parser.exit(1, f"{goal}: {error}\n")

        print(f"{goal}: PASS")


if __name__ == "__main__":
    main()
