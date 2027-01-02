from collections import Counter
import hashlib

import numpy as np


def classifications(plane):
    width = plane.shape[1]
    bits = {4: 8, 8: 11, 10: 15, 16: 15}[width]
    top = (plane[:, -1].astype(np.uint16) << 8) | plane[:, -2]
    exponent = (top & 0x7fff) >> (15 - bits)
    nonfinite = exponent == (1 << bits) - 1

    if width == 10:
        if np.any((plane[:, -3] >> 7) != (exponent != 0)):
            raise ValueError("Noncanonical x87 input")

        fraction = ((plane[:, -3] & 127) != 0) | plane[:, :-3].any(axis=1)
    else:
        fraction = ((top & ((1 << (15 - bits)) - 1)) != 0) | plane[:, :-2].any(axis=1)

    normal = (exponent != 0) & ~nonfinite
    counts = {"zero": int(((exponent == 0) & ~fraction).sum()),
              "subnormal": int(((exponent == 0) & fraction).sum()),
              "normal": int(normal.sum()), "infinite": int((nonfinite & ~fraction).sum()),
              "nan": int((nonfinite & fraction).sum())}

    return counts, exponent[normal], (1 << bits) - 2


def inspect_inputs(directory, corpus):
    evidence = {}

    for row in corpus["datasets"]:
        workload = row["profile"]

        if workload.endswith("_edges"):
            continue

        profile = row.get("distribution") or workload.rsplit("_", 1)[-1]
        case = workload.removesuffix("_" + profile)
        count = row["n"]
        raw = (directory / row["binary_file"]).read_bytes()

        if hashlib.sha256(raw).hexdigest() != row["binary_sha256"]:
            raise ValueError(f"Input digest mismatch for {workload}")

        stride = sum(corpus["wire_bytes"][typ] for typ in row["input_types"])

        if len(raw) != count * stride:
            raise ValueError(f"Wrong operand widths for {workload}")

        planes = []
        classes = Counter()
        offset = 0

        for typ in row["input_types"]:
            width = corpus["wire_bytes"][typ]
            plane = np.frombuffer(raw, np.uint8, count * width, offset).reshape(count, width)
            offset += count * width
            planes.append(plane)

            if typ in ("f32", "f64", "ld"):
                counts, exponents, maximum = classifications(plane)
                classes.update(counts)

                if profile == "stratified":
                    expected = 1 + (maximum - 1) * np.arange(count, dtype=np.int64) // (count - 1)

                    if not np.array_equal(np.sort(exponents), expected):
                        raise ValueError(f"Incomplete exponent strata for {workload}")

        tuples = np.column_stack(planes).view(f"V{stride}").ravel()
        ordered = np.sort(tuples)
        distinct = 1 + int(np.count_nonzero(ordered[1:] != ordered[:-1]))
        item = {"precision": row["precision"], "case": case, "profile": profile, "count": count,
                "distinct": distinct, "operands": dict(classes), "sha256": row["binary_sha256"],
                "multiset_sha256": hashlib.sha256(ordered.tobytes()).hexdigest(), "seed": row["seed"]}

        if "focus" in row:
            item["focus"] = row["focus"]
        elif "hard_profile" in row:
            item["focus"] = row["hard_profile"].replace("_", " ")

        if profile == "classes":
            if any(classes[key] != count // 8 for key in ("zero", "subnormal", "infinite", "nan")):
                raise ValueError(f"Unbalanced floating-point classes for {workload}")
        elif classes["infinite"] or classes["nan"]:
            raise ValueError(f"Unexpected non-finite operand for {workload}")

        if profile == "repeated" and distinct != 1:
            raise ValueError(f"Repeated input changed for {workload}")

        if workload in evidence:
            raise ValueError(f"Duplicate input workload {workload}")

        evidence[workload] = item

    for workload, item in evidence.items():
        case = item["case"]

        if item["profile"] in ("grouped", "shuffled"):
            other = evidence.get(case + ("_grouped" if item["profile"] == "shuffled" else "_shuffled"))

            if not other or item["multiset_sha256"] != other["multiset_sha256"] or item["sha256"] == other["sha256"]:
                raise ValueError(f"Expected a different order of the same tuples for {case}")
        elif item["profile"] == "holdout":
            ordinary = evidence[case + "_ordinary"]

            if (ordinary["seed"] == item["seed"] or ordinary["multiset_sha256"] == item["multiset_sha256"]
                    or ordinary["count"] != item["count"] or min(ordinary["distinct"], item["distinct"]) < 0.95 * item["count"]):
                raise ValueError(f"Missing independent input diversity for {case}")
        elif case.startswith("app_squared_distance_"):
            distance = evidence[workload.replace("squared_distance", "distance_3d")]

            if distance["sha256"] != item["sha256"]:
                raise ValueError(f"Distance control inputs differ for {case}")

    return evidence
