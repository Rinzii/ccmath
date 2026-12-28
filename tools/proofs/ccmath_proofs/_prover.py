# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import subprocess


def run_prover(command, *, encoding="utf-8", **options):
    try:
        return subprocess.run(command, encoding=encoding, check=False, **options)
    except FileNotFoundError as error:
        # Windows can omit the executable name from the process creation error.
        raise FileNotFoundError(f"Cannot start {command[0]} ({error})") from error
