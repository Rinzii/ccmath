from fractions import Fraction
import hashlib
import random

from hard_inputs import binary_power, limits, normal, signed, subnormal


PI = Fraction("3.141592653589793238462643383279502884197169399375105820974944")
FULL_RANGE = {"abs", "atan", "cbrt", "frexp", "ilogb", "log", "log2", "log10", "logb", "modf", "sqrt"}
BOUNDARIES = {
    "fmod": "integer quotients", "remainder": "half-integer quotients", "remquo": "half-integer quotients",
    "atan2": "coordinate axes", "hypot3": "extreme magnitudes", "lerp": "cancellation",
    **dict.fromkeys(("ceil", "floor", "nearbyint", "rint", "round", "trunc"), "integers and half-integers"),
    **dict.fromkeys(("sin", "cos", "tan"), "multiples of pi/2"),
    **dict.fromkeys(("ldexp", "scalbn", "scalbln"), "extreme exponents"),
    **dict.fromkeys(("gamma", "lgamma"), "negative integer poles"),
    **dict.fromkeys(("nextafter", "nexttoward", "nextup", "nextdown"), "normal and subnormal transition"),
    **dict.fromkeys(("fmax", "fmin", "fdim", "copysign"), "equal magnitudes and signed zeros"),
    "pow": "negative bases and integer exponents",
}


def primary(row):
    suffix = {"f32": "_f32", "f64": "", "ld": "_ld"}.get(row["precision"])

    if suffix is None or row["inputs"][0] != row["precision"] or row["family"] in ("control", "application"):
        return False

    return row["name"] in (row["symbol"].removeprefix("ccm::") + suffix, "hypot3" + suffix)


def draw_seed(name, profile):
    return int.from_bytes(hashlib.sha256(f"{name}_{profile}".encode()).digest()[:8], "little")


def stratified(operation, digits, max_exp, count, rng):
    for i in range(count):
        exponent = 2 - max_exp + (2 * max_exp - 3) * i // (count - 1)
        value = normal(digits, exponent, rng)
        yield (value if operation in ("log", "log2", "log10", "sqrt") else signed(value, rng),)


def classified(arity, digits, max_exp, count, rng):
    for i in range(count):
        case = i % 8
        x = signed(normal(digits, rng.randint(-8, 8), rng), rng)

        if case == 0:
            x = rng.choice(("0", "-0"))
        elif case == 1:
            x = signed(subnormal(digits, max_exp, rng), rng)
        elif case == 2:
            x = rng.choice(("inf", "-inf"))
        elif case == 3:
            x = rng.choice(("nan", "-nan"))

        if arity == 1:
            yield (x,)
        else:
            y = x if case == 4 else signed(normal(digits, rng.randint(-8, 8), rng), rng)
            yield (x, y) if rng.getrandbits(1) else (y, x)


def neighbor(value, digits, offset):
    exponent = value.numerator.bit_length() - value.denominator.bit_length()

    if value < binary_power(exponent) or (value == binary_power(exponent) and offset < 0):
        exponent -= 1

    return value + offset * binary_power(exponent + 1 - digits)


def boundary(operation, digits, max_exp, i, rng):
    if operation in ("fmod", "remainder", "remquo"):
        scale = binary_power(rng.randint(4 - max_exp, max_exp - 16))
        quotient = Fraction(rng.randint(1, 4096)) + (0 if operation == "fmod" else Fraction(1, 2))
        dividend = neighbor(quotient * scale, digits, i % 3 - 1)

        return signed(dividend, rng), signed(scale, rng)

    if operation == "atan2":
        small = signed(subnormal(digits, max_exp, rng), rng) if i % 4 < 2 else rng.choice(("0", "-0"))
        large = signed(normal(digits, rng.randint(-8, 8), rng), rng)

        return (small, large) if i % 2 else (large, small)

    if operation == "hypot3":
        exponent = max_exp - 3 if i % 2 else 2 - max_exp

        return tuple(signed(normal(digits, exponent, rng), rng) for _ in range(3))

    if operation == "lerp":
        x = signed(normal(digits, max_exp - 1, rng), rng)

        return x, -x, neighbor(Fraction(1, 2), digits, i % 3 - 1)

    if operation in ("sin", "cos", "tan"):
        multiple = (i + 1) * PI / 2

        return (signed(neighbor(multiple, digits, rng.randint(-1, 1)), rng),)

    if operation in ("ldexp", "scalbn", "scalbln"):
        exponent = (3 - max_exp - digits, 1 - max_exp, 2 - max_exp, max_exp - 1)[i % 4]

        return signed(normal(digits, 0, rng), rng), exponent

    if operation in ("gamma", "lgamma"):
        return (-neighbor(Fraction(rng.randint(1, 32)), digits, signed(rng.randint(1, 64), rng)),)

    if operation in ("nextafter", "nexttoward", "nextup", "nextdown"):
        step = rng.randint(-2048, 2047)
        x = signed(((1 << (digits - 1)) + step) * binary_power(3 - max_exp - digits), rng)

        return (x,) if operation in ("nextup", "nextdown") else (x, signed(1, rng))

    if operation in ("fmax", "fmin", "fdim", "copysign"):
        if i % 4 == 0:
            return ("-0", "0") if i % 8 else ("0", "-0")

        x = signed(normal(digits, rng.randint(-8, 8), rng), rng)

        return x, x if i % 2 else -x

    if operation == "pow":
        return -normal(digits, -1 if i % 2 else 0, rng), rng.randint(-64, 64)

    if operation in ("ceil", "floor", "nearbyint", "rint", "round", "trunc"):
        value = Fraction(rng.randint(1, 4096)) + Fraction(i % 2, 2)

        return (signed(neighbor(value, digits, i % 3 - 1), rng),)

    raise ValueError(f"Unknown boundary workload for {operation}")


def structured(operation, count, rng):
    for i in range(count):
        frame = i % 64

        if not frame:
            center = [rng.uniform(-4, 4) for _ in range(3)]
            gains = [rng.uniform(-1, 1) for _ in range(3)]
            angle = rng.uniform(-1, 1)
            speed = rng.uniform(-12, 12)
            drag = rng.uniform(0.01, 0.5)

        if operation == "rotate_3d":
            yield *center, angle + frame / 32, angle / 2 + frame / 64
        elif operation in ("distance_3d", "squared_distance"):
            scale = 2.0 ** (-12 if i % 2 else 1)
            yield *center, *(x + scale * rng.uniform(-1, 1) for x in center)
        elif operation == "harmonics":
            yield PI * (frame - 32) / 32, *gains
        elif operation == "drag_step":
            step = 1 / 60
            t = frame * step
            yield center[0] + speed * t - 4.905 * t * t, speed - 9.81 * t, drag, step
        elif operation == "log_sum_exp":
            gap = rng.uniform(-0.01, 0.01) if i % 2 else rng.uniform(-64, 64)
            yield center[0], center[0] + gap
        else:
            raise ValueError(f"Unknown application workload for {operation}")


def stress_samples(row, specs, count):
    operation = row["oracle"]
    name = row["name"]

    if row["family"] == "application":
        seed = draw_seed(row["input_source"], "structured")
        yield "structured", seed, operation, structured(operation, count, random.Random(seed))

        return

    if not primary(row):
        return

    digits, max_exp = limits(row["precision"], specs)

    if row["family"] == "compare":
        seed = draw_seed(name, "classes")
        samples = classified(len(row["inputs"]), digits, max_exp, count, random.Random(seed))
        yield "classes", seed, "floating-point classes", samples
    elif operation in FULL_RANGE:
        seed = draw_seed(name, "stratified")
        yield "stratified", seed, "normal exponents", stratified(operation, digits, max_exp, count, random.Random(seed))
    elif operation in BOUNDARIES:
        seed = draw_seed(name, "transition")
        rng = random.Random(seed)
        samples = (boundary(operation, digits, max_exp, i, rng) for i in range(count))
        yield "transition", seed, BOUNDARIES[operation], samples
