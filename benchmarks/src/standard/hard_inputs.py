from fractions import Fraction


LN2 = Fraction("0.6931471805599453094172321214581765680755001343602552")
PROFILES = {
    "sin": "large_angles", "cos": "large_angles", "tan": "large_angles",
    "asin": "unit_boundary", "acos": "unit_boundary",
    "exp": "exp_limits", "exp2": "exp2_limits", "expm1": "expm1_limits",
    "log": "small_positive_and_near_one", "log2": "small_positive_and_near_one", "log10": "small_positive_and_near_one",
    "log1p": "log1p_boundary",
    "pow": "pow_limits",
    "sqrt": "positive_subnormals", "cbrt": "signed_subnormals",
    "hypot": "hypot_scaling",
    "fma": "fma_cancellation",
}
FORMATS = {"f32": (24, 128), "f64": (53, 1024)}


def hard_profile(row):
    profile = PROFILES.get(row["oracle"])
    outputs = row["outputs"]

    if not profile or len(outputs) != 1 or outputs[0] not in (*FORMATS, "ld"):
        return None

    inputs = row["inputs"]

    if profile == "pow_limits":
        return profile if len(inputs) == 2 and all(typ in (*FORMATS, "ld") for typ in inputs) else None

    arity = {"hypot_scaling": 2, "fma_cancellation": 3}.get(profile, 1)

    return profile if inputs == outputs * arity else None


def limits(typ, specs):
    if typ == "ld":
        fmt = specs["long_double"]

        return fmt["mant_dig"], fmt["max_exp"]

    return FORMATS[typ]


def binary_power(exponent):
    if exponent >= 0:
        return Fraction(1 << exponent)

    return Fraction(1, 1 << -exponent)


def normal(digits, exponent, rng):
    leading = 1 << (digits - 1)

    return rng.randrange(leading, 2 * leading) * binary_power(exponent + 1 - digits)


def subnormal(digits, max_exp, rng):
    return rng.randrange(1, 1 << (digits - 1)) * binary_power(3 - max_exp - digits)


def signed(value, rng):
    return -value if rng.getrandbits(1) else value


def near_one(digits, rng):
    step = rng.randrange(1, 4097)

    if rng.getrandbits(1):
        return 1 + step * binary_power(1 - digits)

    return 1 - step * binary_power(-digits)


def exponential_limit(digits, max_exp, rng, high=False):
    fraction = Fraction(rng.randrange(1, 1024), 1024)

    if high or rng.getrandbits(1):
        return max_exp - 1 + fraction

    return 4 - max_exp - digits + fraction


def hard_values(row, specs, rng):
    profile = row["hard_profile"]
    digits, max_exp = limits(row["outputs"][0], specs)

    if profile == "large_angles":
        exponent = rng.randrange(20 if digits == 24 else 40, max_exp - 1)

        return (signed(normal(digits, exponent, rng), rng),)

    if profile == "unit_boundary":
        distance = rng.randrange(1, 4097) * binary_power(-digits)

        return (signed(1 - distance, rng),)

    if profile == "expm1_limits" and rng.getrandbits(1):
        return (signed(normal(digits, -digits, rng), rng),)

    if profile in ("exp_limits", "exp2_limits", "expm1_limits"):
        exponent = exponential_limit(digits, max_exp, rng, high=profile == "expm1_limits")

        return (exponent if profile == "exp2_limits" else exponent * LN2,)

    if profile == "small_positive_and_near_one":
        value = near_one(digits, rng) if rng.getrandbits(1) else subnormal(digits, max_exp, rng)

        return (value,)

    if profile == "log1p_boundary":
        if rng.getrandbits(1):
            return (-1 + rng.randrange(1, 4097) * binary_power(-digits),)

        return (signed(normal(digits, -digits, rng), rng),)

    if profile == "pow_limits":
        base_digits, _ = limits(row["inputs"][0], specs)

        if rng.getrandbits(1):
            exp_digits, _ = limits(row["inputs"][1], specs)
            exponent = signed(normal(exp_digits, base_digits - 7, rng), rng)

            return near_one(base_digits, rng), exponent

        base = 2 - rng.randrange(1, 4097) * binary_power(1 - base_digits)

        return base, exponential_limit(digits, max_exp, rng)

    if profile in ("positive_subnormals", "signed_subnormals"):
        value = subnormal(digits, max_exp, rng)

        return (value if profile == "positive_subnormals" else signed(value, rng),)

    if profile == "hypot_scaling":
        if rng.getrandbits(1):
            return tuple(signed(normal(digits, max_exp - 3, rng), rng) for _ in range(2))

        return tuple(signed(subnormal(digits, max_exp, rng), rng) for _ in range(2))

    if profile == "fma_cancellation":
        offset = rng.randrange(1, 1 << (digits // 2)) * binary_power(1 - digits)

        return 1 + offset, 1 - offset, Fraction(-1)

    raise ValueError(f"Unknown hard profile: {profile}")
