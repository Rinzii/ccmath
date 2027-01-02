from dataclasses import dataclass
import struct

import gmpy2


@dataclass(frozen=True)
class BinaryFormat:
    width: int
    precision: int
    exp_bits: int
    explicit_bit: bool = False

    @property
    def size(self):
        return self.width // 8

    @property
    def sign(self):
        return 1 << (self.width - 1)

    @property
    def fraction_bits(self):
        return self.precision - 1

    @property
    def bias(self):
        return (1 << (self.exp_bits - 1)) - 1

    def context(self):
        if self.width == 80:
            return gmpy2.context(precision=64, emin=-16444, emax=16384, subnormalize=True, round=gmpy2.RoundToNearest)

        return gmpy2.ieee(self.width)

    def category(self, bits):
        magnitude = bits & (self.sign - 1)
        exponent = magnitude >> (self.fraction_bits + self.explicit_bit)
        fraction = magnitude & ((1 << self.fraction_bits) - 1)

        if self.explicit_bit and bool(magnitude & (1 << self.fraction_bits)) != bool(exponent):
            return "noncanonical"

        if exponent == (1 << self.exp_bits) - 1:
            if fraction:
                return "nan"

            return "-inf" if bits & self.sign else "+inf"

        if not exponent:
            return "subnormal" if fraction else "zero"

        return "normal"

    def rank(self, bits):
        magnitude = bits & (self.sign - 1)

        if self.explicit_bit:
            fraction = magnitude & ((1 << self.fraction_bits) - 1)
            magnitude = (magnitude >> self.precision << self.fraction_bits) | fraction

        return -magnitude if bits & self.sign else magnitude

    def bits(self, value):
        if self.width in (32, 64):
            word, scalar = ("I", "f") if self.width == 32 else ("Q", "d")

            return struct.unpack("<" + word, struct.pack("<" + scalar, float(value)))[0]

        with self.context():
            value = gmpy2.mpfr(value)

        sign = self.sign if value.is_signed() else 0
        special = ((1 << self.exp_bits) - 1) << (self.fraction_bits + self.explicit_bit)

        if self.explicit_bit:
            special |= 1 << self.fraction_bits

        if value.is_nan():
            return sign | special | (1 << (self.fraction_bits - 1))

        if value.is_infinite():
            return sign | special

        if value.is_zero():
            return sign

        mantissa, shift = value.as_mantissa_exp()
        mantissa = abs(int(mantissa))
        top = mantissa.bit_length() - 1 + int(shift)
        exponent = max(0, top + self.bias)
        scale = int(shift) + self.fraction_bits + self.bias - max(1, exponent)
        significand = mantissa << scale if scale >= 0 else mantissa >> -scale

        if not self.explicit_bit and exponent:
            significand -= 1 << self.fraction_bits

        return sign | (exponent << (self.fraction_bits + self.explicit_bit)) | significand

    def value(self, bits):
        if self.width in (32, 64):
            word, scalar = ("I", "f") if self.width == 32 else ("Q", "d")

            return struct.unpack("<" + scalar, struct.pack("<" + word, bits))[0]

        category = self.category(bits)

        if category == "noncanonical":
            raise ValueError(f"noncanonical binary80 encoding {self.hex(bits)}")

        if category == "nan":
            return gmpy2.mpfr("-nan" if bits & self.sign else "nan")

        if category in {"+inf", "-inf"}:
            return gmpy2.mpfr(category)

        if category == "zero":
            return gmpy2.mpfr("-0" if bits & self.sign else "0")

        exponent = (bits & (self.sign - 1)) >> (self.fraction_bits + self.explicit_bit)
        significand = bits & ((1 << self.fraction_bits) - 1)

        if exponent:
            significand |= 1 << self.fraction_bits

        if bits & self.sign:
            significand = -significand

        with self.context() as ctx:
            return ctx.mul_2exp(gmpy2.mpfr(significand), max(1, exponent) - self.bias - self.fraction_bits)

    def hex(self, bits):
        return format(bits, f"0{self.width // 4}x")

    def words(self, contents):
        if self.width in (32, 64):
            code = "I" if self.width == 32 else "Q"

            return struct.unpack(f"<{len(contents) // self.size}{code}", contents)

        return tuple(int.from_bytes(contents[i:i + self.size], "little") for i in range(0, len(contents), self.size))


@dataclass(frozen=True)
class IntegerFormat:
    size: int
    signed: bool

    def words(self, contents):
        return tuple(int.from_bytes(contents[i:i + self.size], "little", signed=self.signed)
                     for i in range(0, len(contents), self.size))

    def hex(self, value):
        return format(value % (1 << (self.size * 8)), f"0{self.size * 2}x")

    def value(self, value):
        return value

    def bits(self, value):
        return int(value)


FORMATS = {
    "f32": BinaryFormat(32, 24, 8), "f64": BinaryFormat(64, 53, 11),
    "f80": BinaryFormat(80, 64, 15, True), "f128": BinaryFormat(128, 113, 15),
}


def wire_format(name, model):
    if name == "ld":
        layout = model["long_double"]
        precisions = {(53, 1024): "f64", (64, 16384): "f80", (113, 16384): "f128"}
        fmt = FORMATS[precisions[layout["mant_dig"], layout["max_exp"]]]

        if fmt.size != layout["wire_bytes"]:
            raise ValueError("unsupported long double wire layout")

        return fmt

    if name in FORMATS:
        return FORMATS[name]

    if name == "bool":
        return IntegerFormat(1, False)

    if name in {"long", "ulong", "llong", "ullong"}:
        return IntegerFormat(model["wire_bytes"][name], not name.startswith("u"))

    if name in {"i8", "u8", "i16", "u16", "i32", "u32", "i64", "u64"}:
        return IntegerFormat(int(name[1:]) // 8, name.startswith("i"))

    raise ValueError(f"unknown wire type {name}")
