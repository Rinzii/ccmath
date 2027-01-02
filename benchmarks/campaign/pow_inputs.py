import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

import numpy as np

from function_inputs import uniform_samples


SOURCE = Path(__file__).resolve().parents[1] / "src" / "math" / "power" / "pow"
RUNTIME = {
    "repository": "Repository mix",
    "generic": "Noninteger mix",
    "ordinary": "Fresh ordinary",
    "rare": "2% squares or roots",
}
CONTROLS = {"grouped": "Grouped control", "shuffled": "Shuffled control"}
FIXED = {"square": ("Squares only", 2.0), "sqrt": ("Square roots", 0.5)}
REPOSITORY = {
    "stock": ("Ordinary", "ordinary"),
    "wide": ("Wide range", "wide_range"),
    "large": ("Large exponents", "large_exponents"),
    "integers": ("Integer exponents", "integer_exponents"),
}
HARD_INPUTS = {
    "near_one": ("Bases near one", "near_one", "e86513f44d76df347e1e4b9adc9c59fe37a5d961ba90c32b1e61a2edb00f76f2"),
    "subnormal": ("Subnormal outputs", "subnormal", "d7d492fb732b13101df2f634125594c975752bbeb408b7fe2164dd09f4df284f"),
    "ties": ("Exact ties", "exact_tie", "c544c93adc54cc0f32bf44759aa493d15f49bbaf01fd77d4ddc2d02651c99eec"),
    "midpoints": ("Near midpoints", "near_midpoint", "d4dd69e47a478b2093f08b26a36efa6ff3cbc9551698582b3ee3b28dee330ace"),
}
COMMON = (*RUNTIME, *CONTROLS, *FIXED, *REPOSITORY)
HARD = ("difficult", *HARD_INPUTS)
PROFILES = {"all": COMMON + HARD, "common": COMMON, "hard": HARD}
SCHEDULE_ORDER = (*RUNTIME, "difficult", *CONTROLS, *REPOSITORY, *FIXED, *HARD_INPUTS)
DATASETS = 12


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
                    for name, (_, file, digest) in HARD_INPUTS.items()}

        yield from hard.items()
        yield "difficult", np.concatenate(list(hard.values()))

    if input_profile == "hard":
        return

    manifest = json.loads((SOURCE / "corpus.json").read_bytes())
    entries = {row["profile"]: row for row in manifest["datasets"] if row["precision"] == "f64"}

    with ZipFile(SOURCE / "corpus.zip") as archive:
        original = {}

        for name, (_, profile) in REPOSITORY.items():
            row = entries[profile]
            values = verified(archive, row["binary_file"], row["binary_sha256"])
            original[name] = values.reshape(2, row["n"]).T

    yield "repository", np.concatenate(list(original.values()))
    yield from original.items()

    bases = original["stock"][:, 0]

    for name, (_, exponent) in FIXED.items():
        yield name, np.column_stack((bases, np.full_like(bases, exponent)))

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
