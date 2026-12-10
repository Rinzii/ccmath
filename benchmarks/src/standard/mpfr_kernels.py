ROUNDED = {
    name: "mpfr_" + name for name in (
        "abs", "fma", "fmod", "remainder", "sqrt", "cbrt", "hypot", "pow", "exp", "exp2", "expm1",
        "log", "log2", "log10", "log1p", "sin", "cos", "tan", "atan", "atan2", "acos", "asin", "gamma",
        "copysign", "rint",
    )
}
ROUNDED.update(fdim="mpfr_dim", fmin="mpfr_min", fmax="mpfr_max", nearbyint="mpfr_rint")
PREDICATES = {
    "isfinite": "mpfr_number_p", "isinf": "mpfr_inf_p", "isnan": "mpfr_nan_p", "signbit": "mpfr_signbit",
    "isgreater": "mpfr_greater_p", "isgreaterequal": "mpfr_greaterequal_p", "isless": "mpfr_less_p",
    "islessequal": "mpfr_lessequal_p", "islessgreater": "mpfr_lessgreater_p", "isunordered": "mpfr_unordered_p",
}
SPECIAL = {
    "ldexp": "mpfr_mul_2si", "scalbn": "mpfr_mul_2si", "scalbln": "mpfr_mul_2si",
    "frexp": "mpfr_frexp", "remquo": "mpfr_remquo", "modf": "mpfr_modf", "lgamma": "mpfr_lgamma",
    "ilogb": "mpfr_get_exp", "logb": "mpfr_get_exp", "nextafter": "mpfr_nexttoward", "nexttoward": "mpfr_nexttoward",
    "nextup": "mpfr_nextabove", "nextdown": "mpfr_nextbelow",
}
INTEGRAL = {name: "mpfr_" + name for name in ("round", "trunc", "ceil", "floor")}
NO_EQUIVALENT = {
    "fpclassify": "MPFR has no classification function returning the five native floating-point classes.",
    "isnormal": "MPFR's regular-number predicate includes native subnormals.",
    "nan": "MPFR's NaN setter does not accept payload tokens.",
    "hypot3": "MPFR provides a two-operand hypotenuse but no direct three-operand norm.",
    "lerp": "MPFR has no direct affine interpolation function.",
}


def comparator(row):
    op = row["oracle"]
    if op == "isnormal" and all(t not in ("f32", "f64", "ld") for t in row["inputs"]):
        return "mpfr_regular_p", ""
    for mapping in (ROUNDED, PREDICATES, SPECIAL, INTEGRAL):
        if op in mapping:
            return mapping[op], ""
    if op in NO_EQUIVALENT:
        return None, NO_EQUIVALENT[op]
    raise ValueError(f"Missing MPFR comparison policy for {op}")


def body(row, types):
    op, api = row["oracle"], row["mpfr_function"]
    arguments = "xyz"[:len(row["inputs"])]
    args = ", ".join(arguments)
    destination = types[row["outputs"][0]]
    get = f"get_mpfr<{destination}>(value)"
    opening = []
    if op in PREDICATES or op == "isnormal":
        return [f"r0 = static_cast<{destination}>({api}({args}));"]
    if op in ROUNDED:
        call = f"{api}(value, {args}, MPFR_RNDN)"
    elif op in INTEGRAL:
        call = f"{api}(value, x)"
    elif op in ("ldexp", "scalbn", "scalbln"):
        native_type = types[row["inputs"][1]]
        call = f"{api}(value, x, static_cast<const {native_type} *>(input->native[1])[index], MPFR_RNDN)"
    elif op == "remquo":
        opening = ["long quotient = 0;"]
        call = f"{api}(value, &quotient, x, y, MPFR_RNDN)"
    elif op == "frexp":
        opening = ["mpfr_exp_t exponent = 0;"]
        call = f"{api}(&exponent, value, x, MPFR_RNDN)"
    elif op == "lgamma":
        opening = ["int sign = 0;"]
        call = f"{api}(value, &sign, x, MPFR_RNDN)"
    elif op == "modf":
        return [f"{api}(input->integral.get(), value, x, MPFR_RNDN);", f"r0 = {get};",
                f"r1 = get_mpfr<{destination}>(input->integral.get());"]
    elif op in ("ilogb", "logb"):
        if op == "ilogb":
            return [f"r0 = mpfr_regular_p(x) ? static_cast<int>({api}(x) - 1) :",
                    "     mpfr_zero_p(x) ? FP_ILOGB0 : mpfr_nan_p(x) ? FP_ILOGBNAN : std::numeric_limits<int>::max();"]
        return [f"r0 = mpfr_regular_p(x) ? static_cast<{destination}>({api}(x) - 1) :",
                f"     mpfr_zero_p(x) ? -std::numeric_limits<{destination}>::infinity() :",
                f"     mpfr_nan_p(x) ? std::numeric_limits<{destination}>::quiet_NaN() : std::numeric_limits<{destination}>::infinity();"]
    elif op in ("nextafter", "nexttoward"):
        return ["mpfr_set(value, x, MPFR_RNDN);", f"{api}(value, y);",
                "mpfr_subnormalize(value, 0, mpfr_less_p(x, y) ? MPFR_RNDU : MPFR_RNDD);",
                f"r0 = mpfr_equal_p(x, y) ? get_mpfr<{destination}>(y) : {get};"]
    elif op in ("nextup", "nextdown"):
        direction = "MPFR_RNDU" if op == "nextup" else "MPFR_RNDD"
        return ["mpfr_set(value, x, MPFR_RNDN);", f"{api}(value);",
                f"mpfr_subnormalize(value, 0, {direction});", f"r0 = {get};"]
    else:
        raise ValueError(f"Missing timed call for {op}")

    lines = opening + [f"const int ternary = {call};", "mpfr_subnormalize(value, ternary, MPFR_RNDN);", f"r0 = {get};"]
    if op == "remquo":
        lines.append("r1 = static_cast<int>(quotient % 8);")
    if op == "frexp":
        lines.append("r1 = static_cast<int>(exponent);")
    return lines
