#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import argparse
from importlib import import_module
import subprocess
import sys

from ccmath_sources import proof
from generation import TABLES, update


def main():
    parser = argparse.ArgumentParser(description="Reproduce a numerical table or check the stored coefficients.")
    parser.add_argument("table", nargs="?", choices=TABLES)
    parser.add_argument("--check", action="store_true", help="Check one table or all tables without writing")
    args = parser.parse_args()

    if not args.table and not args.check:
        parser.error("Name the table to reproduce or use --check")

    scripts = [TABLES[args.table]] if args.table else TABLES.values()
    for filename in scripts:
        script = proof(filename)
        sys.path.insert(0, str(script.parent))
        files = import_module(script.stem).generated_files()
        update(files, check=args.check)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, ImportError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
