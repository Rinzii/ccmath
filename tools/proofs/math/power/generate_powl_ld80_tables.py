#!/usr/bin/env python3
# Copyright (c) Ian Pike
# Copyright (c) CCMath contributors
#
# CCMath is provided under the Apache-2.0 License WITH LLVM-exception.
# See LICENSE for more information.
#
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from cpp_source import children, initializer, numbers, parse
from proof_sources import generation, regenerate, sources

HEADER = sources.generated_header("powl_ld80_tables.hpp", "powl_ld80_kernel.hpp")


def words(tokens, count, width=1):
    if len(tokens) != count:
        raise ValueError(f"Expected {count} long double words, found {len(tokens)}")

    literals = [("0.0" if x == "0" else x) + "L," for x in tokens]

    return "\n".join("\t\t" + " ".join(literals[i:i + width]) for i in range(0, count, width))


def triples(root, name):
    rows = children(initializer(root, name, array=True))
    low, mid, high = zip(*(numbers(row) for row in rows), strict=True)

    return low, mid, high


def generated_files():
    fit = regenerate("generate_powl_ld80_tables.sollya")
    common = parse(sources.header("common_math_constants.hpp"))
    log_lo, log_mid, log_hi = triples(parse(sources.header("powf_data.hpp")), "LOG2_R_TD")
    _, exp_mid, exp_hi = triples(common, "EXP2_MID1")

    return {HEADER: generation.render_table(
        HEADER, __file__,
        log_coeffs=words([x for label, x in fit if label == "LOG"], 8),
        exp_coeffs=words([x for label, x in fit if label == "EXP"], 7),
        rd=words(numbers(initializer(common, "RD", array=True)), 128, 8),
        cd=words(numbers(initializer(common, "CD", array=True)), 128, 8),
        exp_hi=words(exp_hi, 64), exp_mid=words(exp_mid, 64),
        log_hi=words(log_hi, 128, 8), log_mid=words(log_mid, 128), log_lo=words(log_lo, 128),
    )}


if __name__ == "__main__":
    generation.update(generated_files(), check=True)
