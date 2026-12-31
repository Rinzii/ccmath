import operator

import gmpy2


DIRECT = {
    "abs": "abs", "fabs": "abs", "add": "add", "pow": "pow", "fma": "fma", "sqrt": "sqrt",
    "cbrt": "cbrt", "hypot": "hypot", "fmod": "fmod", "remainder": "remainder",
    "ceil": "rint_ceil", "floor": "rint_floor", "trunc": "rint_trunc", "round": "rint_round",
    "nearbyint": "rint", "rint": "rint", "lround": "rint_round", "llround": "rint_round",
    "lrint": "rint", "llrint": "rint", "exp": "exp", "exp2": "exp2", "expm1": "expm1",
    "log": "log", "log2": "log2", "log10": "log10", "log1p": "log1p",
    "sin": "sin", "cos": "cos", "tan": "tan", "asin": "asin", "acos": "acos", "atan": "atan",
    "atan2": "atan2", "sinh": "sinh", "cosh": "cosh", "tanh": "tanh", "asinh": "asinh",
    "erf": "erf", "erfc": "erfc", "acosh": "acosh", "atanh": "atanh", "gamma": "gamma", "tgamma": "gamma",
    "fmax": "maxnum", "fmin": "minnum",
}


def positive_difference(x, y):
    if gmpy2.is_nan(x) or gmpy2.is_nan(y):
        return gmpy2.nan()

    if x <= y:
        return gmpy2.mpfr(0)

    return x - y


def hypot3(ctx, x, y, z):
    if any(gmpy2.is_infinite(v) for v in (x, y, z)):
        return gmpy2.inf()

    if any(gmpy2.is_nan(v) for v in (x, y, z)):
        return gmpy2.nan()

    squares = sum(gmpy2.mpq(v) ** 2 for v in (x, y, z))

    with gmpy2.context(precision=max(2, squares.numerator.bit_length()), emin=gmpy2.get_emin_min(), emax=gmpy2.get_emax_max()):
        exact = gmpy2.mpfr(squares)

    return ctx.sqrt(exact)


def logaddexp(ctx, x, y):
    if gmpy2.is_nan(x) or gmpy2.is_nan(y):
        return gmpy2.nan()

    lo, hi = min(x, y), max(x, y)

    if gmpy2.is_infinite(lo) or gmpy2.is_infinite(hi):
        return hi

    directed = ctx.round in (gmpy2.RoundDown, gmpy2.RoundUp)
    precision = 2 * ctx.precision + 64

    while True:
        bounds = []

        for direction in (ctx.round,) if directed else (gmpy2.RoundDown, gmpy2.RoundUp):
            with gmpy2.context(precision=precision, round=direction, emin=gmpy2.get_emin_min(), emax=gmpy2.get_emax_max()) as wide:
                bounds.append(wide.add(hi, wide.log1p(wide.exp(wide.sub(lo, hi)))))

        lower, upper = ctx.plus(bounds[0]), ctx.plus(bounds[-1])

        if lower == upper:
            return lower

        precision *= 2


def lerp(a, b, t):
    if not all(gmpy2.is_finite(v) for v in (a, b, t)):
        return None

    if t == 0:
        return a

    if t == 1:
        return b

    a, b, t = map(gmpy2.mpq, (a, b, t))

    return gmpy2.mpfr(a + t * (b - a))


def evaluate_with(operation, ctx, arithmetic_format, constants):
    if operation in DIRECT:
        return getattr(ctx, DIRECT[operation])

    if operation == "fdim":
        return positive_difference

    if operation == "hypot3":
        return lambda x, y, z: hypot3(ctx, x, y, z)

    if operation == "logaddexp":
        return lambda x, y: logaddexp(ctx, x, y)

    if operation == "lerp":
        return lerp

    if operation == "lgamma":
        return lambda x: ctx.lgamma(x)[0]

    if operation == "nan":
        return lambda token: gmpy2.nan()

    if operation == "copysign":
        return lambda x, y: gmpy2.copy_sign(gmpy2.mpfr(x), gmpy2.mpfr(y))

    if operation in {"scalbn", "scalbln", "ldexp"}:
        return lambda x, n: ctx.mul_2exp(x, int(n))

    if operation == "modf":
        return lambda x: tuple(reversed(ctx.modf(x)))

    if operation == "frexp":
        def frexp(x):
            exponent, fraction = ctx.frexp(x)

            return fraction, exponent if gmpy2.is_finite(x) else None

        return frexp

    if operation == "remquo":
        def remquo(x, y):
            remainder = ctx.remainder(x, y)

            if not gmpy2.is_finite(x) or gmpy2.is_nan(y) or not y:
                return remainder, None

            if gmpy2.is_infinite(y):
                return remainder, 0

            return remainder, round(gmpy2.mpq(x) / gmpy2.mpq(y))

        return remquo

    if operation in {"logb", "ilogb"}:
        def exponent(x):
            if not x:
                return constants.get("FP_ILOGB0") if operation == "ilogb" else -gmpy2.inf()

            if gmpy2.is_nan(x):
                return constants.get("FP_ILOGBNAN") if operation == "ilogb" else gmpy2.nan()

            if gmpy2.is_infinite(x):
                return constants.get("INT_MAX") if operation == "ilogb" else gmpy2.inf()

            return gmpy2.get_exp(gmpy2.mpfr(x)) - 1

        return exponent

    if operation in {"nextafter", "nexttoward"}:
        def next_toward(x, y):
            if gmpy2.is_nan(x) or gmpy2.is_nan(y):
                return gmpy2.nan()

            if x == y:
                return y

            start = gmpy2.mpfr(x, ctx.precision)

            return ctx.next_above(start) if x < y else ctx.next_below(start)

        return next_toward

    if operation == "nextup":
        return lambda x: ctx.next_above(gmpy2.mpfr(x, ctx.precision))

    if operation == "nextdown":
        return lambda x: ctx.next_below(gmpy2.mpfr(x, ctx.precision))

    comparisons = {"isgreater": operator.gt, "isgreaterequal": operator.ge, "isless": operator.lt,
                   "islessequal": operator.le}

    if operation in comparisons:
        return comparisons[operation]

    if operation == "islessgreater":
        return lambda x, y: x < y or x > y

    if operation == "isunordered":
        return lambda x, y: gmpy2.is_nan(x) or gmpy2.is_nan(y)

    if operation in {"fpclassify", "isnormal"}:
        def classify(x):
            if gmpy2.is_nan(x):
                return "FP_NAN"

            if gmpy2.is_infinite(x):
                return "FP_INFINITE"

            if not x:
                return "FP_ZERO"

            return "FP_SUBNORMAL" if gmpy2.get_exp(gmpy2.mpfr(x)) < 2 - arithmetic_format.bias else "FP_NORMAL"

        if operation == "fpclassify":
            return lambda x: constants[classify(x)]

        return lambda x: classify(x) == "FP_NORMAL"

    if operation == "isnan":
        return gmpy2.is_nan

    if operation == "isfinite":
        return gmpy2.is_finite

    if operation == "isinf":
        return gmpy2.is_infinite

    if operation == "signbit":
        return gmpy2.is_signed

    raise ValueError(f"no independent reference for operation {operation!r}")
