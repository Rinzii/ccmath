# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import argparse
from functools import lru_cache
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE.parent), str(HERE.parents[1])]
from ccmath_proofs.gappa import gappa_certificate
from cpp_circuit import pattern
from cpp_source import children, initializer, numbers, parse, scalar, shape, text, type_shape, value
from proof_sources import sources
import power_circuits as circuits
from power_special_cases import special_cases
from power_witness import check_guard, doubling_witness, gappa_model, observe, residual_witness


@lru_cache(None)
def header(name):
    return parse(sources.header(name))


def array(source, name, count, element="double"):
    body = initializer(source, name, array=True, extent=count, element=element)
    rows = children(body)
    width = {"DoubleDouble": 2, "TripleDouble": 3, "types::TripleDouble": 3}.get(element, 1)

    if body.type != "initializer_list" or len(rows) != count:
        raise ValueError(f"Expected {count} rows for {name}")

    items = []

    for row in rows:
        if width == 1:
            if row.type != "number_literal":
                raise ValueError(f"Expected a literal in {name}")
        elif row.type != "compound_literal_expression" or shape(row.child_by_field_name("type")) != type_shape(element):
            raise ValueError(f"Expected a {element} initializer in {name}")

        words = numbers(row)

        if len(words) != width:
            raise ValueError(f"Expected {width} words per row of {name}")

        for word in words:
            if word.endswith("L") != (element == "long double"):
                raise ValueError(f"Wrong precision in {name}")

            items.append(word.removesuffix("L"))

    return items


def emit(name, items, *, separate=False):
    for item in items:
        value(item)

    print(name + "=" + (" " if separate else ",").join(items))


def evaluation(precision, kind, coefficients, bound, replay):
    filename = f"pow_{precision}_{kind}_eval.g.in"
    template = gappa_model(filename)
    terms = {f"a{i}": word for i, word in enumerate(coefficients)}

    if precision == "double" and kind == "exp" and value(terms.pop("a0")) != 1:
        raise ValueError("The double exponential folds a unit constant into reconstruction")

    goal = template.render({**terms, "lower": "-" + bound, "upper": bound})

    if replay:
        gappa_certificate(goal)

    print(f"{precision}_{kind}_bound={bound}")


def coefficients(extended, replay):
    if extended:
        extended_power = header("powl_ld80_tables.hpp")
        emit("POW_LOG2_COEFFS", array(extended_power, "POW_LOG2_COEFFS", 8, "long double"))
        emit("POW_EXP2_COEFFS", array(extended_power, "POW_EXP2_COEFFS", 7, "long double"))

        return

    circuits.polynomial()
    power = header("pow_impl.hpp")
    common = header("common_math_constants.hpp")
    log32 = array(header("powf_impl.hpp"), "COEFFS", 6)
    log64 = array(power, "POW_LOG2_COEFFS", 7)
    exp = array(power, "POW_EXP2_COEFFS", 6)
    evaluation("float", "log", log32, "577604123977524393b-111", replay)
    evaluation("double", "log", log64, "584853814232881131b-119", replay)
    evaluation("float", "exp", exp, "577595370471038973b-111", replay)
    evaluation("double", "exp", exp, "577027980704685549b-118", replay)
    emit("POW_EXP2_COEFFS", exp)
    emit("POW_LOG2_COEFFS", log64)
    emit("POW_DD_LOG2P_COEFFS", array(power, "POW_DD_LOG2P_COEFFS", 6, "DoubleDouble"))
    emit("POW_DD_EXP2_COEFFS", array(power, "POW_DD_EXP2_COEFFS", 10, "DoubleDouble"))
    emit("R", array(common, "R", 128, "float"))

    for name in ("RD", "CD", "LOG2_R", "R2"):
        emit(name, array(common, name, 193 if name == "R2" else 128))


def exact_fma():
    circuits.exact_fma()
    source = header("double_double.hpp")
    bounds = [scalar(source, "EXACT_FMA_CT_" + key) for key in ("MIN_OPERAND_EXPONENT", "MIN_TERM_EXPONENT", "MAX_EXPONENT")]
    factor = initializer(source, "C", element="double")
    left, right = children(factor)

    if text(factor.child_by_field_name("operator")) != "+" or value(text(right)) != 1:
        raise ValueError("Expected a power of two plus one as the split factor")

    shift = value(text(left)).numerator.bit_length() - 1

    if value(text(left)) != 1 << shift:
        raise ValueError("Invalid Dekker shift")

    emit("bounds", [*bounds, str(shift)], separate=True)


def wide_log(power):
    sign, exponent, mantissa = children(initializer(power, "ln2", element="Wide"))
    limbs = numbers(mantissa)

    if (shape(sign) != pattern("types::Sign::POS")[0] or value(text(exponent)) != -256
            or shape(mantissa.child_by_field_name("type")) != type_shape("types::UInt<256>")):
        raise ValueError("Expected a positive 256-bit ln2 with exponent -256")

    if len(limbs) != 4 or not all(word.endswith("ULL") for word in limbs):
        raise ValueError("Invalid ln2 limbs")

    words = [int(word.removesuffix("ULL"), 0) for word in limbs]

    if any(word < 0 or word >= 1 << 64 for word in words):
        raise ValueError("Invalid ln2 word")

    return "0x" + "".join(f"{word:016x}" for word in reversed(words)) + "p-256"


def reduction(stage):
    common = header("common_math_constants.hpp")
    power = header("pow_impl.hpp")
    tables = header("powf_data.hpp")

    for name in ("RD", "CD"):
        emit(name, array(common, name, 128), separate=stage != "first_reduction")

    if stage == "first_reduction":
        circuits.first_reduction()

        return

    emit("POW_LOG2_COEFFS", array(power, "POW_LOG2_COEFFS", 7), separate=True)
    high, low = numbers(initializer(power, "POW_FAST_EXP2_C1", element="DoubleDouble"))
    emit("POW_FAST_EXP2_C1", [high, low], separate=True)
    emit("POW_FAST_EXP2_COEFFS", array(power, "POW_FAST_EXP2_COEFFS", 5), separate=True)
    emit("LOG2_R_TD", array(tables, "LOG2_R_TD", 128, "TripleDouble"), separate=True)
    emit("EXP2_MID1", array(common, "EXP2_MID1", 64, "types::TripleDouble"), separate=True)

    for name in ("POW_FAST_ERR_BASE", "POW_FAST_ERR_PER_Y6", "POW_FAST_Y6_LIMIT"):
        emit(name, [scalar(power, name)])

    if stage == "fast":
        circuits.fast()

        return

    emit("POW_DD_EXP2_COEFFS", array(power, "POW_DD_EXP2_COEFFS", 10, "DoubleDouble"))

    if stage == "exp_residual":
        circuits.exp_residual()

        return

    margin = int(scalar(power, "error_log2_ulps"))
    circuits.accurate(margin)
    emit("wide_margin", [str(margin)])
    emit("wide_ln2", [wide_log(power)])
    emit("LOG2_R2_DD", array(tables, "LOG2_R2_DD", 193, "DoubleDouble"))
    emit("R2", array(common, "R2", 193))
    emit("POW_DD_LOG2P_COEFFS", array(power, "POW_DD_LOG2P_COEFFS", 6, "DoubleDouble"))


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("stage", choices=("polynomial", "ld80", "exact_fma", "first_reduction", "fast",
                                          "exp_residual", "accurate", "special_cases", "negative_control", "half_integer_guard"))
    parser.add_argument("--preprocessed", type=Path)
    parser.add_argument("--observe", type=Path)
    parser.add_argument("--gappa", action="store_true")
    args = parser.parse_args()
    stage = args.stage

    if stage in ("polynomial", "ld80"):
        coefficients(stage == "ld80", args.gappa)
    elif stage == "exact_fma":
        exact_fma()
    elif stage in ("special_cases", "negative_control"):
        emit("cutoff", [special_cases(stage == "negative_control")])
    elif stage == "half_integer_guard":
        if not args.preprocessed:
            parser.error("Expected the preprocessed witness")

        check_guard(header("pow_impl.hpp"))
        check_guard(parse(args.preprocessed))
        doubling_witness()
    else:
        reduction(stage)

        if args.observe:
            observe(args.observe)
            residual_witness()


if __name__ == "__main__":
    main()
