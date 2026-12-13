import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

import numpy as np

from function_inputs import uniform_samples


SOURCE = Path(__file__).resolve().parents[1] / "src" / "math" / "power" / "pow"
COMMON = ("repository", "generic", "ordinary", "rare", "grouped", "shuffled", "square", "sqrt", "stock", "wide", "large", "integers")
HARD = ("difficult", "near_one", "subnormal", "ties", "midpoints")
PROFILES = {"all": COMMON + HARD, "common": COMMON, "hard": HARD}
HARD_INPUTS = {
    "near_one": ("near_one", "e86513f44d76df347e1e4b9adc9c59fe37a5d961ba90c32b1e61a2edb00f76f2"),
    "subnormal": ("subnormal", "d7d492fb732b13101df2f634125594c975752bbeb408b7fe2164dd09f4df284f"),
    "ties": ("exact_tie", "c544c93adc54cc0f32bf44759aa493d15f49bbaf01fd77d4ddc2d02651c99eec"),
    "midpoints": ("near_midpoint", "d4dd69e47a478b2093f08b26a36efa6ff3cbc9551698582b3ee3b28dee330ace"),
}
DATASETS = 12
SCHEDULE_ORDER = ("repository", "generic", "ordinary", "rare", "difficult", "grouped", "shuffled", "stock",
                  "wide", "large", "integers", "square", "sqrt", "near_one", "subnormal", "ties", "midpoints")


def verified(archive, name, digest):
    contents = archive.read(name)
    if hashlib.sha256(contents).hexdigest() != digest:
        raise ValueError(f"Unexpected input digest for {name}")

    return np.frombuffer(contents, dtype="<f8")


def ordinary(rng, count):
    return np.column_stack((uniform_samples(rng, 0.25, 4, count), uniform_samples(rng, -4, 4, count)))


def corpora(input_profile):
    if input_profile != "common":
        with ZipFile(SOURCE / "hard" / "corpus.zip") as archive:
            hard = {name: verified(archive, file + ".pairs", digest).reshape(-1, 2)
                    for name, (file, digest) in HARD_INPUTS.items()}
        yield from hard.items()
        yield "difficult", np.concatenate(list(hard.values()))

    if input_profile == "hard":
        return

    manifest = json.loads((SOURCE / "corpus.json").read_bytes())
    entries = {row["profile"]: row for row in manifest["datasets"] if row["precision"] == "f64"}

    with ZipFile(SOURCE / "corpus.zip") as archive:
        original = []
        for profile in ("ordinary", "wide_range", "large_exponents", "integer_exponents"):
            row = entries[profile]
            original.append(verified(archive, row["binary_file"], row["binary_sha256"]).reshape(2, 4096).T)

    yield "repository", np.concatenate(original)
    yield from zip(("stock", "wide", "large", "integers"), original, strict=True)

    for name, exponent in (("square", 2.0), ("sqrt", 0.5)):
        yield name, np.column_stack((original[0][:, 0], np.full(4096, exponent)))

    engine = np.random.default_rng(0x155FACED)
    holdout = np.random.default_rng(0xCEC41673)
    for index in range(DATASETS):
        common = ordinary(engine, 10000)
        base = np.ldexp(uniform_samples(engine, 1, 2, 5000), engine.integers(-100, 101, 5000))
        wide = np.column_stack((base, uniform_samples(engine, -8, 8, 5000)))
        large = np.column_stack((uniform_samples(engine, 1, 1.001, 5000), uniform_samples(engine, 700, 5000, 5000)))
        yield f"generic{index}", np.concatenate((common, wide, large))
        yield f"ordinary{index}", ordinary(holdout, 20000)

        rare = ordinary(engine, 20000)
        rare[-400:-200, 1] = 2.0
        rare[-200:, 1] = 0.5
        yield f"rare{index}", rare

        control = ordinary(engine, 20000)
        control[10000:15000, 1] = 2.0
        control[15000:, 1] = 0.5
        yield f"control{index}", control
