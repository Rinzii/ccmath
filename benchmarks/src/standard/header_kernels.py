import math


GCEM_FUNCTIONS = {
    "abs", "acos", "asin", "atan", "atan2", "ceil", "copysign", "cos", "exp", "expm1",
    "floor", "fmod", "hypot", "lgamma", "log", "log10", "log1p", "log2", "pow",
    "round", "signbit", "sin", "sqrt", "tan", "trunc", "fabs", "tgamma", "min", "max",
}

BOOST_HEADERS = {
    "cbrt": "cbrt", "copysign": "sign", "float_next": "next", "float_prior": "next",
    "hypot": "hypot", "lgamma": "gamma", "modf": "modf", "nextafter": "next", "expm1": "expm1", "log1p": "log1p",
    "round": "round", "tgamma": "gamma", "trunc": "trunc",
}

BOOST_POLICY = "boost::math::policies::policy<" + ", ".join(
    f"boost::math::policies::{error}_error<boost::math::policies::ignore_error>"
    for error in ("domain", "pole", "overflow", "underflow", "evaluation", "rounding")
) + ">{}"


def unavailable(reason):
    return "", [], [], reason


def positive_gamma_corpus(row):
    domain = row["domains"][0]
    positive = domain == "positive" or (isinstance(domain, list) and 0 < domain[0] <= domain[1] and math.isfinite(domain[1]))

    return positive and all(isinstance(x, (int, float)) and x > 0 and math.isfinite(x)
                            for (x,) in row.get("edge_rows", []))


def header_call(row, variant, cpp_types):
    operation = row["oracle"]
    inputs = row["inputs"]
    output = row["outputs"][0]
    floating = {"f32", "f64", "ld"}
    arguments = list(("x", "y", "z", "w", "u", "v")[:len(inputs)])

    if output in floating:
        for i, typ in enumerate(inputs):
            if typ != output:
                arguments[i] = f"static_cast<{cpp_types[output]}>({arguments[i]})"

    if variant == "gcem":
        function = "tgamma" if operation == "gamma" else operation

        if operation == "abs" and row["symbol"].startswith("ccm::fabs"):
            function = "fabs"

        if operation in ("fmin", "fmax"):
            if output in floating:
                return unavailable("GCEM min/max use ordinary comparisons, without floating fmin/fmax NaN semantics")

            function = operation[1:]

        if function not in GCEM_FUNCTIONS:
            return unavailable("GCEM has no matching public operation for this signature")

        if function == "tgamma" and not positive_gamma_corpus(row):
            return unavailable("GCEM tgamma requires a positive finite campaign here because it recurses indefinitely at negative infinity")

        if operation == "pow" and inputs[1] not in floating:
            arguments[1] = "y"

        if operation == "signbit" and inputs[0] not in floating:
            arguments[0] = "static_cast<double>(x)"

        entry = "gcem::" + function

        return entry, [f"r0 = {entry}({', '.join(arguments)});"], ["gcem.hpp"], ""

    if variant != "boost_math":
        raise ValueError(f"Unknown header comparator {variant}")

    if operation == "sqrt" and inputs[0] not in floating:
        entry = "boost::math::ccmath::sqrt"

        return entry, [f"r0 = {entry}(x);"], ["boost/math/ccmath/sqrt.hpp"], ""

    function = {"gamma": "tgamma", "nextup": "float_next", "nextdown": "float_prior",
                "hypot3": "hypot", "nexttoward": "nextafter"}.get(operation, operation)

    if operation == "nexttoward" and inputs[0] != inputs[1]:
        return unavailable("Boost.Math nextafter steps in the promoted type, not the narrower source type")

    if function not in BOOST_HEADERS:
        if operation == "pow":
            return unavailable("Boost.Math pow<N> requires a compile-time exponent")

        return unavailable("Boost.Math has no independent runtime implementation for this signature")

    if operation == "modf":
        arguments.append("&r1")

    headers = ["boost/math/special_functions/" + BOOST_HEADERS[function] + ".hpp"]

    if function != "copysign":
        arguments.append(BOOST_POLICY)
        headers.append("boost/math/policies/policy.hpp")

    entry = "boost::math::" + function

    if operation in ("expm1", "log1p"):
        entry += f"<{cpp_types[output]}>"

    return entry, [f"r0 = {entry}({', '.join(arguments)});"], headers, ""
