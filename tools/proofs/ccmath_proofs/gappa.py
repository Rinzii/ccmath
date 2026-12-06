# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import subprocess


def gappa_certificate(goal: str) -> str:
    proof = subprocess.run(
        ["gappa", "-Bcoq"],
        input=goal,
        capture_output=True,
        encoding="utf-8",
        check=False,
    )
    if proof.stderr.startswith("Results:"):
        raise ValueError(
            f"use explicit bounds instead of interval queries:\n{proof.stderr.strip()}"
        )

    if proof.returncode or proof.stderr:
        raise ValueError(
            proof.stderr.strip() or f"Gappa exited with status {proof.returncode}"
        )

    # Gappa also closes the section when it fails to prove the goal.
    header = "Require Import Gappa.Gappa_library.\nSection Generated_by_Gappa.\n"
    if not (
        proof.stdout.startswith(header)
        and "\nProof.\n" in proof.stdout
        and proof.stdout.rstrip().endswith("\nQed.\nEnd Generated_by_Gappa.")
    ):
        raise ValueError("Gappa returned no complete certificate")

    return proof.stdout
