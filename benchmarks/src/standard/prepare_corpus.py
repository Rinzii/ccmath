import hashlib
import itertools
import json
import random
import struct
import sys
from fractions import Fraction
from pathlib import Path

from hard_inputs import hard_values
from registry import FAMILIES_DIR, FLOATS, TOKENS, generate_kernels, load_families, metadata


COUNT = 4096
LEGACY = ("abs", "fdim", "fma", "sqrt", "trunc")
EDGE_BITS = (
    0x0000000000000000, 0x8000000000000000, 0x0000000000000001,
    0x8000000000000001, 0x000FFFFFFFFFFFFF, 0x0010000000000000,
    0x3FEFFFFFFFFFFFFF, 0x3FF0000000000000, 0x3FF0000000000001,
    0xBFF0000000000000, 0xBFE0000000000000, 0x3FE0000000000000,
    0x4000000000000000, 0x7FEFFFFFFFFFFFFF, 0xFFEFFFFFFFFFFFFF,
    0x7FF0000000000000, 0xFFF0000000000000, 0x7FF8000000000001,
)
DOMAINS = {
    "signed": (-8, 8), "positive": (0.25, 8), "unit": (-1, 1), "unit_positive": (0, 1),
    "above_one": (1, 8), "bounded_int": (-16, 16), "degree_uint": (0, 8), "exponent_int": (-8, 8),
    "token": (0, len(TOKENS)-1),
}


def fp_word(value, p, exp_bits, explicit):
    sign_shift = p - 1 + explicit + exp_bits
    infinity = ((1 << exp_bits) - 1) << (p - 1 + explicit)
    normal_bit = (1 << (p-1)) if explicit else 0

    if isinstance(value, str):
        sign = value.startswith("-")
        word = value.lstrip("-")
        patterns = {"0": 0, "inf": infinity | normal_bit, "nan": infinity | normal_bit | (1 << (p-2)) | 1,
                    "denorm_min": 1, "min": (1 << (p-1 + explicit)) | normal_bit,
                    "max": infinity - 1}

        if word in patterns:
            return (int(sign) << sign_shift) | patterns[word]

        value = Fraction(value)

    value = Fraction(value)

    if not value:
        return 0

    sign = value < 0
    value = abs(value)
    e = value.numerator.bit_length() - value.denominator.bit_length()

    if value < Fraction(2) ** e:
        e -= 1

    bias = (1 << (exp_bits - 1)) - 1
    emin = 1 - bias
    exponent = max(e, emin)
    significand = round(value * Fraction(2) ** (p - 1 - exponent))

    if significand == 1 << p:
        significand >>= 1
        exponent += 1

    if exponent > bias:
        return (int(sign) << sign_shift) | infinity | normal_bit

    field = (exponent + bias) if significand >= (1 << (p - 1)) else 0

    if field and not explicit:
        significand -= 1 << (p - 1)

    return (int(sign) << sign_shift) | (field << (p - 1 + explicit)) | significand


def encode(value, typ, specs):
    width = specs["wire_bytes"][typ]

    if typ in FLOATS:
        if not isinstance(value, str) and typ != "ld":
            return struct.pack("<f" if typ == "f32" else "<d", value)

        if typ == "ld" and width == 8 and not isinstance(value, str):
            return struct.pack("<d", value)

        p = {"f32": 24, "f64": 53, "ld": specs["long_double"]["mant_dig"]}[typ]
        word = fp_word(value, p, 8 if p == 24 else 11 if p == 53 else 15, p == 64)

        return word.to_bytes(width, "little")

    signed = typ.startswith("i") or typ in {"long", "llong"}
    minimum = -(1 << (width*8-1)) if signed else 0
    maximum = (1 << (width*8-int(signed))) - 1

    if isinstance(value, str):
        if value in {"min", "max"}:
            value = {"min": minimum, "max": maximum}[value]
        else:
            value = int(value, 0)

    if typ == "bool" and int(value) not in (0, 1):
        raise ValueError(f"Invalid boolean corpus value {value}")

    return int(value).to_bytes(width, "little", signed=signed)


def interval(domain):
    return DOMAINS[domain] if isinstance(domain, str) else domain


def ordinary_seed(row):
    name = row.get("input_source", row["name"])

    if name in LEGACY:
        return 2026120500 + LEGACY.index(name)

    return int.from_bytes(hashlib.sha256(name.encode()).digest()[:8], "little")


def ordinary(row, specs, rng):
    planes = []

    for typ, domain in zip(row["inputs"], row["domains"]):
        lo, hi = interval(domain)

        if typ not in FLOATS:
            if typ != "bool" and (lo < 0 and (typ.startswith("u") or typ == "ulong")):
                raise ValueError(f"Unsigned domain in {row['name']} contains negative values")

            values = (rng.randint(int(lo), int(hi)) for _ in range(COUNT))
        elif typ == "ld" and specs["long_double"]["mant_dig"] > 53:
            p = specs["long_double"]["mant_dig"]
            lo, hi = Fraction(lo), Fraction(hi)
            values = (lo + (hi-lo) * Fraction(rng.getrandbits(p), 1 << p) for _ in range(COUNT))
        else:
            values = (lo + (hi-lo) * (rng.getrandbits(53) * 2.0**-53) for _ in range(COUNT))

        planes.append(b"".join(encode(x, typ, specs) for x in values))

    return b"".join(planes), COUNT


def hard(row, specs, rng):
    samples = [hard_values(row, specs, rng) for _ in range(COUNT)]

    return encode_samples(row, specs, samples)


def encode_samples(row, specs, samples):
    planes = (b"".join(encode(value, typ, specs) for value in plane)
              for typ, plane in zip(row["inputs"], zip(*samples), strict=True))

    return b"".join(planes), len(samples)


def legacy_edges(function, arity):
    rows = list(itertools.product(EDGE_BITS, repeat=arity))

    if function == "fma":
        cancellation = (1.0 + 2.0**-27, 1.0 - 2.0**-27, -1.0)
        rows.append(tuple(struct.unpack("<Q", struct.pack("<d", x))[0] for x in cancellation))

    return b"".join(struct.pack("<Q", bits) for plane in zip(*rows) for bits in plane), len(rows)


def edges(row, specs):
    if row["name"] in LEGACY and all(t == "f64" for t in row["inputs"]):
        return legacy_edges(row["name"], len(row["inputs"]))

    if "edge_rows" in row:
        rows = row["edge_rows"]
    else:
        axes = []

        for domain, typ in zip(row["domains"], row["inputs"]):
            lo, hi = interval(domain)

            if typ in FLOATS:
                candidates = [lo, (lo + hi) / 2, hi - (hi-lo) / 64]
            else:
                candidates = [int(lo), (int(lo)+int(hi))//2, int(hi)]

            axes.append(list(dict.fromkeys(candidates)))

        centers = [axis[len(axis)//2] for axis in axes]
        rows = [centers] + [[v if i == k else x for i, x in enumerate(centers)]
                            for k, axis in enumerate(axes) for v in axis if v != centers[k]]

    if not rows or any(len(values) != len(row["inputs"]) for values in rows):
        raise ValueError(f"Invalid edge profile for {row['name']}")

    return b"".join(encode(x, typ, specs) for plane, typ in zip(zip(*rows), row["inputs"]) for x in plane), len(rows)


def prepare(directory, output, platform, comparisons=True, function="", *, families_dir=FAMILIES_DIR, cases=None,
            gcem=False, suite=False):
    families = load_families(function, families_dir=families_dir, cases=cases)

    if not families:
        raise ValueError("No public benchmark descriptors")

    digits, long_width, ld_width = (platform[k] for k in ("ld_digits", "long_width", "ld_width"))
    float_wire = {53: 8, 64: 10, 113: 16}[digits]
    wire = {"f32": 4, "f64": 8, "ld": float_wire, "bool": 1, "long": long_width,
            "ulong": long_width, "llong": 8, "ullong": 8}
    wire.update({prefix + str(width): width//8 for prefix in ("i", "u") for width in (8, 16, 32, 64)})
    specs = {"long_double": {"mant_dig": digits, "max_exp": 1024 if digits == 53 else 16384,
                             "wire_bytes": float_wire, "native_bytes": ld_width},
             "wire_bytes": wire, "tokens": TOKENS, "fp_constants": platform["fp_constants"]}
    directory.mkdir(parents=True, exist_ok=True)
    output.mkdir(parents=True, exist_ok=True)
    unavailable = {}

    if suite:
        from suite_inputs import draw_seed, primary, stress_samples
        from suite_kernels import applications, constant_result, controls, extra_profiles, generate_suite

        for family, rows in families.items():
            for row in rows:
                if constant_result(row):
                    unavailable[row["name"]] = {"symbol": row["symbol"], "signature": row["name"],
                                                "reason": "The input types determine a constant result."}

            families[family] = [row for row in rows if row["name"] not in unavailable]

        if not function and not cases:
            families["application"] = list(applications())
            families["control"] = list(controls())

    for rows in families.values():
        for row in rows:
            for entry in row.get("unavailable_overloads", []):
                item = {"symbol": row["symbol"], **entry}
                unavailable[json.dumps(item, sort_keys=True)] = item

    specs["unavailable"] = list(unavailable.values())

    datasets = []
    filenames = set()

    def save(row, profile, contents, n, seed, selection):
        workload = f"{row['name']}_{profile}"
        filename = f"{row['precision']}_{workload}.bin"

        if filename in filenames:
            raise ValueError(f"Duplicate benchmark corpus: {filename}")

        filenames.add(filename)
        (directory / filename).write_bytes(contents)
        datasets.append({"precision": row["precision"], "profile": workload, "arity": len(row["inputs"]),
                         "n": n, "binary_file": filename, "binary_sha256": hashlib.sha256(contents).hexdigest(),
                         **selection, "seed": seed, **metadata(row)})

        if profile != "edges":
            row.setdefault("profiles", []).append((profile, n))

    for rows in families.values():
        for row in rows:
            name = row["name"]
            seed = ordinary_seed(row)
            profiles = ("ordinary", "edges", "hard") if row["hard_profile"] else ("ordinary", "edges")

            for profile in profiles:
                workload = f"{name}_{profile}"
                profile_seed = seed
                selection = {"domains": row["domains"]}

                try:
                    if profile == "ordinary":
                        contents, n = ordinary(row, specs, random.Random(profile_seed))
                        common = contents
                    elif profile == "edges":
                        contents, n = edges(row, specs)
                    else:
                        profile_seed = int.from_bytes(hashlib.sha256(workload.encode()).digest()[:8], "little")
                        selection = {"hard_profile": row["hard_profile"]}
                        contents, n = hard(row, specs, random.Random(profile_seed))
                except (ValueError, TypeError, KeyError, OverflowError) as error:
                    raise ValueError(f"Invalid corpus for {workload}: {error}") from error

                save(row, profile, contents, n, profile_seed, selection)

            if suite and not cases:
                if primary(row):
                    second_seed = draw_seed(name, "holdout")
                    contents, n = ordinary(row, specs, random.Random(second_seed))
                    save(row, "holdout", contents, n, second_seed, {"domains": row["domains"]})

                for profile, profile_seed, focus, samples in stress_samples(row, specs, COUNT):
                    values = list(samples)

                    if profile != "structured":
                        random.Random(profile_seed).shuffle(values)

                    contents, n = encode_samples(row, specs, values)
                    save(row, profile, contents, n, profile_seed, {"distribution": profile, "focus": focus})

                for profile, contents, n in extra_profiles(row, specs, seed, COUNT, common):
                    save(row, profile, contents, n, seed, {"distribution": profile})

    if suite:
        if "simd" in platform:
            specs["simd"] = platform["simd"]

        specs["simd_cases"] = generate_suite(families, output, wire, comparisons, gcem, platform.get("simd"))
    else:
        generate_kernels(families, output, wire, comparisons, gcem=gcem)

    legacy = {r["profile"]: r for r in json.loads(Path(__file__).with_name("corpus.json").read_text())["datasets"]}

    for entry in datasets:
        expected = legacy.get(entry["profile"])

        if expected and expected["binary_sha256"] != entry["binary_sha256"]:
            raise ValueError(f"Changed predeclared binary64 corpus: {entry['profile']}")

    manifest = directory / "corpus.json"

    if manifest.exists():
        previous = json.loads(manifest.read_text())["datasets"]
        stale_files = {row["binary_file"] for row in previous} - {row["binary_file"] for row in datasets}

        for path in directory.glob("*.bin"):
            if path.name in stale_files:
                path.unlink()

        stale_families = {row.get("family") for row in previous} - families.keys()

        for path in output.glob("*.cpp"):
            if path.stem in stale_families:
                path.unlink()

    manifest.write_text(json.dumps({"datasets": datasets, **specs}, indent=2) + "\n")
    platform_fields = {key: value for key, value in specs.items() if key != "fp_constants"}
    (directory / "platform.json").write_text(json.dumps(platform_fields, separators=(",", ":")))

    return families.keys()


if __name__ == "__main__":
    families = prepare(Path(sys.argv[1]), Path(sys.argv[2]), json.loads(sys.argv[3]),
                       len(sys.argv) == 4 or sys.argv[4].upper() in ("ON", "TRUE", "1", "YES"),
                       sys.argv[5] if len(sys.argv) > 5 else "",
                       families_dir=Path(sys.argv[6]) if len(sys.argv) > 6 else FAMILIES_DIR,
                       cases=sys.argv[7].split(";") if len(sys.argv) > 7 and sys.argv[7] else None,
                       gcem=len(sys.argv) > 8 and sys.argv[8].upper() in ("ON", "TRUE", "1", "YES"),
                       suite=len(sys.argv) > 9 and sys.argv[9] == "ON")
    print(";".join(families))
