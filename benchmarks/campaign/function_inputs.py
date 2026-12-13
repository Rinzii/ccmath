import math

import numpy as np


COUNT = 4096
LN2 = float.fromhex("0x1.62e42fefa39efp-1")
ANGLES = (
    (("small", "Small angles"), ("octant", "Within pi/4"), ("turn", "One turn"), ("turns", "Many turns")),
    (("near_pi", "Near k pi"), ("near_half_pi", "Near odd pi/2"), ("huge", "Huge angles"), ("tiny", "Tiny angles")),
)
ROUNDING = (
    (("positive", "Positive fractions"), ("negative", "Negative fractions"), ("integral", "Whole numbers"), ("halves", "Half integers")),
    (("neighbors", "Near integers"), ("unit", "Inside (-1, 1)"), ("limit", "Around 2^52"), ("subnormal", "Subnormal inputs")),
)


def root_cases(power):
    return (
        (("unit", "Magnitude below 1"), ("moderate", "Moderate values"), ("perfect", f"Exact {power}"), ("powers", "Powers of two")),
        (("neighbors", f"Near {power}"), ("subnormal", "Subnormal inputs"), ("low", "Smallest normals"), ("high", "Largest normals")),
    )


def exponential_cases(scale, negative):
    return (
        (("unit", "Inside (-1, 1)"), ("decay", "Decay"), ("growth", "Growth"), ("steps", scale)),
        (("tiny", "Near zero"), ("reduction", "Half-step neighbors"), ("high", "Near overflow"), ("low", negative)),
    )


def logarithm_cases(base):
    return (
        (("fractions", "Fractions"), ("moderate", "Moderate values"), ("powers", f"Powers of {base}"), ("wide", "Wide exponents")),
        (("near_one", "Magnitude near 1"), ("neighbors", f"Near powers of {base}"), ("subnormal", "Subnormal inputs"), ("high", "Largest normals")),
    )


WORKLOADS = {
    "sqrt": root_cases("squares"),
    "cbrt": root_cases("cubes"),
    "sin": ANGLES,
    "cos": ANGLES,
    "tan": ANGLES,
    "trunc": ROUNDING,
    "floor": ROUNDING,
    "exp": exponential_cases("Multiples of ln 2", "Subnormal results"),
    "exp2": exponential_cases("Integer exponents", "Subnormal results"),
    "expm1": exponential_cases("Multiples of ln 2", "Rounding to -1"),
    "log": logarithm_cases("two"),
    "log2": logarithm_cases("two"),
    "log10": logarithm_cases("ten"),
    "logb": logarithm_cases("two"),
    "log1p": (
        (("negative", "Negative changes"), ("positive", "Positive changes"), ("small", "Small changes"), ("steps", "1+x powers of two")),
        (("boundary", "Just above -1"), ("tiny", "Rounding 1+x to 1"), ("subnormal", "Subnormal changes"), ("large", "Loss of the +1")),
    ),
    "copysign": (
        (("positive", "Positive sign"), ("negative", "Negative sign"), ("same", "Matching signs"), ("opposite", "Opposite signs")),
        (("zero_sign", "Signed zero donor"), ("zero_value", "Zero magnitude"), ("subnormal", "Subnormal values"), ("high", "Largest normals")),
    ),
    "fmod": (
        (("smaller", "Smaller dividend"), ("period", "Unit period"), ("multiples", "Exact multiples"), ("signed", "Mixed signs")),
        (("neighbors", "Near multiples"), ("equal", "Near equal size"), ("gap", "Wide exponent gap"), ("subnormal", "Subnormal operands")),
    ),
    "hypot": (
        (("vectors", "Signed vectors"), ("equal", "Equal magnitudes"), ("triples", "3-4-5 triangles"), ("axes", "On an axis")),
        (("gap", "Wide exponent gap"), ("neighbors", "Near equal size"), ("subnormal", "Subnormal operands"), ("high", "Large operands")),
    ),
}

DESCRIPTIONS = {
    "sqrt": "Positive inputs include integer squares, their immediate neighbors, and powers of two. The extremes cover subnormals and both ends of the normal range.",
    "cbrt": "Inputs of both signs include exact integer cubes and their immediate neighbors. The extremes cover subnormals and both ends of the normal range.",
    "log1p": "The changes include values for which 1+x is a power of two. The hard cases approach -1 or lose a term when forming 1+x.",
    "copysign": "The sign donor can preserve or reverse the original sign. The boundary cases include signed zeros in either position and extreme magnitudes.",
    "fmod": "The exact multiples use integer operands. Their neighbors straddle a change in quotient, while large exponent gaps require more reduction.",
    "hypot": "The vectors include axis points and scaled 3-4-5 triangles. The hard cases test disparate lengths and magnitudes where direct squaring underflows or overflows.",
    "logb": "We extract exponents from both signs. Adjacent values around powers of two cross exponent boundaries and subnormal inputs require normalization.",
    "expm1": "Small changes stress cancellation. The negative tail straddles the point where the result rounds to -1.",
}

for operation in ("exp", "exp2"):
    DESCRIPTIONS[operation] = "Decay and growth cover opposite signs. Hard inputs include half steps in the binary exponent, subnormal results, and the approach to overflow."

for operation in ("log", "log2", "log10"):
    DESCRIPTIONS[operation] = "Positive inputs span the binary64 exponent range. The hard cases include values near one and immediate neighbors of the sampled powers."

for operation in ("sin", "cos", "tan"):
    DESCRIPTIONS[operation] = "Angles in radians range from tiny inputs to large arguments requiring range reduction. We also sample neighbors of multiples of pi and odd multiples of pi/2."

for operation in ("floor", "trunc"):
    DESCRIPTIONS[operation] = "Signed fractions, whole numbers, and half integers cover common rounding cases. The hard sets include adjacent values around integers and the loss of fractional bits at 2^52."


def uniform_samples(rng, low, high, count):
    width = high - low
    return np.fromiter((math.fma(value, width, low) for value in rng.random(count)), dtype=np.float64, count=count)


def workloads(operation):
    rng = np.random.default_rng(0xBA5E64)

    def uniform(low, high):
        return uniform_samples(rng, low, high, COUNT)

    def signed(values):
        return np.where(rng.integers(2, size=COUNT), values, -values)

    def normal(low, high):
        return np.ldexp(uniform(1, 2), rng.integers(low, high + 1, COUNT))

    def subnormal():
        return rng.integers(1, 1 << 52, COUNT, dtype=np.uint64).view(np.float64)

    def adjacent(values):
        return np.nextafter(values, signed(np.inf))

    def unary(values):
        return np.column_stack((values, np.zeros(COUNT)))

    indices = np.arange(1, COUNT + 1, dtype=np.float64)
    if operation in ("sqrt", "cbrt"):
        cubes = operation == "cbrt"
        perfect = indices * indices
        if cubes:
            perfect *= indices

        inputs = (uniform(0, 1), uniform(1, 4096), perfect, np.ldexp(1.0, rng.integers(-100, 101, COUNT)),
                  adjacent(perfect), subnormal(), normal(-1022, -1022), normal(1023, 1023))
        pairs = [unary(signed(x) if cubes else x) for x in inputs]
    elif operation in ("sin", "cos", "tan"):
        multiple = signed(indices)
        pairs = [unary(x) for x in (
            uniform(-0.1, 0.1), uniform(-np.pi / 4, np.pi / 4), uniform(0, 2 * np.pi), uniform(-10000, 10000),
            adjacent(multiple * np.pi), adjacent((2 * multiple + 1) * (np.pi / 2)),
            signed(normal(40, 1022)), signed(normal(-64, -28)),
        )]
    elif operation in ("floor", "trunc"):
        whole = signed(indices)
        pairs = [unary(x) for x in (
            uniform(1, 4096), uniform(-4096, -1), whole, whole + 0.5,
            adjacent(whole), uniform(-1, 1), signed(2.0**52 + signed(indices * 0.5)), signed(subnormal()),
        )]
    elif operation in ("exp", "exp2", "expm1"):
        scale = 1.0 if operation == "exp2" else LN2
        steps = rng.integers(-64, 65, COUNT)
        low = uniform(-55, -53) if operation == "expm1" else uniform(-1074, -1023)
        pairs = [unary(x) for x in (
            uniform(-1, 1), uniform(-16, -1), uniform(1, 16), steps * scale,
            signed(normal(-65, -54)), adjacent((steps + 0.5) * scale),
            uniform(1023, 1024 - 2**-14) * scale, low * scale,
        )]
    elif operation in ("log", "log2", "log10", "logb"):
        if operation == "log10":
            powers = np.array([float(f"1e{e}") for e in rng.integers(-300, 301, COUNT)])
        else:
            powers = np.ldexp(1.0, rng.integers(-1000, 1001, COUNT))

        inputs = (uniform(0.01, 1), uniform(1, 4096), powers, normal(-1022, 1023),
                  1 + signed(indices * 2**-52), adjacent(powers), subnormal(), normal(1023, 1023))
        pairs = [unary(signed(x) if operation == "logb" else x) for x in inputs]
    elif operation == "log1p":
        pairs = [unary(x) for x in (
            uniform(-0.9, 0), uniform(0, 16), uniform(-0.01, 0.01), np.ldexp(1.0, rng.integers(-40, 41, COUNT)) - 1,
            -1 + indices * 2**-53, signed(normal(-80, -55)), signed(subnormal()), normal(54, 1022),
        )]
    elif operation == "copysign":
        x, y = signed(uniform(0, 4096)), uniform(0, 4096)
        zero = signed(0.0)
        pairs = [np.column_stack(case) for case in (
            (x, y), (x, -y), (x, np.copysign(y, x)), (x, np.copysign(y, -x)),
            (x, zero), (zero, signed(y)), (signed(subnormal()), signed(subnormal())), (signed(normal(1023, 1023)), signed(y)),
        )]
    elif operation == "fmod":
        divisor = signed(rng.integers(1, 4097, COUNT).astype(np.float64))
        multiples = signed(indices) * divisor
        pairs = [np.column_stack(case) for case in (
            (uniform(-1, 1), divisor), (uniform(-4096, 4096), np.ones(COUNT)), (multiples, divisor),
            (uniform(-4096, 4096), signed(uniform(1, 64))), (adjacent(multiples), divisor),
            (adjacent(divisor), divisor), (signed(normal(64, 127)), signed(uniform(1, 2))), (signed(subnormal()), signed(subnormal())),
        )]
    elif operation == "hypot":
        x = signed(uniform(1, 4096))
        pairs = [np.column_stack(case) for case in (
            (x, uniform(-4096, 4096)), (x, signed(x)), (signed(3 * indices), signed(4 * indices)), (x, signed(0.0)),
            (x, signed(normal(-100, -56))), (x, signed(adjacent(x))), (signed(subnormal()), signed(subnormal())),
            (signed(normal(1022, 1022)), signed(normal(1022, 1022))),
        )]
    else:
        raise ValueError(f"No binary64 input profiles for {operation}")

    names = [key for panel in WORKLOADS[operation] for key, _ in panel]
    return dict(zip(names, pairs, strict=True))
