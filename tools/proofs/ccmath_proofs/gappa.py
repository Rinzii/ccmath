# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from ._prover import run_prover


def gappa_certificate(goal: str) -> str:
    # Read bytes so the generated file can reproduce Gappa's output exactly.
    proof = run_prover(
        ["gappa", "-Bcoq"], input=goal.encode("utf-8"), capture_output=True, encoding=None
    )
    diagnostic = proof.stderr.decode("utf-8")

    if diagnostic.startswith("Results:"):
        raise ValueError(
            f"use explicit bounds instead of interval queries:\n{diagnostic.strip()}"
        )

    if proof.returncode or diagnostic:
        raise ValueError(
            diagnostic.strip() or f"Gappa exited with status {proof.returncode}"
        )

    certificate = proof.stdout.decode("utf-8")
    lines = certificate.replace("\r\n", "\n")

    # Gappa also closes the section when it fails to prove the goal.
    header = "Require Import Gappa.Gappa_library.\nSection Generated_by_Gappa.\n"

    if not (
        lines.startswith(header)
        and "\nProof.\n" in lines
        and lines.rstrip().endswith("\nQed.\nEnd Generated_by_Gappa.")
    ):
        raise ValueError("Gappa returned no complete certificate")

    return certificate
