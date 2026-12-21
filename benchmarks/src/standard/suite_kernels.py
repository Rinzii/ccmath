from pathlib import Path
import sys

from registry import CCMATH_PATH_ARITIES, CPP_TYPES, FLOATS, OPERANDS, generate_kernels
from suite_inputs import primary


APPLICATIONS = {
    "rotate_3d": (["signed", "signed", "signed", [-3.14, 3.14], [-1.57, 1.57]], [
        "const auto horizontal = x * ccm::cos(w) - y * ccm::sin(w);",
        "r0 = horizontal * ccm::cos(u) + z * ccm::sin(u);",
        "r1 = x * ccm::sin(w) + y * ccm::cos(w);",
        "r2 = z * ccm::cos(u) - horizontal * ccm::sin(u);",
    ], 3),
    "distance_3d": (["signed"] * 6, [
        "const auto dx = x - w, dy = y - u, dz = z - v;",
        "r0 = ccm::sqrt(dx * dx + dy * dy + dz * dz);",
    ], 1),
    "harmonics": ([[-3.14, 3.14], "unit", "unit", "unit"], [
        "r0 = y * ccm::sin(x) + z * ccm::cos(2 * x) + w * ccm::sin(3 * x);",
    ], 1),
    "drag_step": (["signed", [-60, 60], [0.01, 1], [0.001, 0.04]], [
        "r1 = y * ccm::exp(-z * w) - static_cast<decltype(y)>(9.81) * w;",
        "r0 = x + r1 * w;",
    ], 2),
    "log_sum_exp": ([[-80, 80], [-80, 80]], [
        "const auto peak = x > y ? x : y;",
        "r0 = peak + ccm::log(ccm::exp(x - peak) + ccm::exp(y - peak));",
    ], 1),
    "squared_distance": (["signed"] * 6, [
        "const auto dx = x - w, dy = y - u, dz = z - v;",
        "r0 = dx * dx + dy * dy + dz * dz;",
    ], 1),
}
DIRECT_BASIC = {"abs": ("fabs", "abs"), "fdim": ("fdim", "fdim"), "fmin": ("min", "min"), "fmax": ("max", "max")}


def constant_result(row):
    if row["oracle"] == "signbit":
        return row["inputs"][0].startswith("u")

    return row["oracle"] in ("isfinite", "isinf", "isnan", "isunordered") and not FLOATS.intersection(row["inputs"])


def controls():
    for typ in ("f32", "f64", "ld"):
        yield {"name": f"identity_{typ}", "symbol": "identity", "family": "control", "oracle": "identity",
               "precision": typ, "inputs": [typ], "outputs": [typ], "domains": ["signed"], "hard_profile": None,
               "ccm": "r0 = x;", "channels": ["value"]}


def applications():
    for name, (domains, body, outputs) in APPLICATIONS.items():
        for typ in ("f32", "f64", "ld"):
            source = "distance_3d" if name == "squared_distance" else name
            yield {"name": f"app_{name}_{typ}", "symbol": name, "family": "application", "oracle": name,
                   "input_source": f"app_{source}_{typ}",
                   "precision": typ, "inputs": [typ] * len(domains), "outputs": [typ] * outputs,
                   "domains": domains, "hard_profile": None, "ccm": "\n".join(body),
                   "channels": [f"r{i}" for i in range(outputs)]}


def detailed_profiles(operation, arity, seed, ordinary):
    import numpy as np

    campaign = str(Path(__file__).resolve().parents[2] / "campaign")
    if campaign not in sys.path:
        sys.path.insert(0, campaign)

    import paired_profiles

    groups = {}
    for name, pairs in paired_profiles.corpora(operation, "all"):
        groups.setdefault(name.rstrip("0123456789"), []).append(pairs)

    rng = np.random.default_rng(seed)
    for name, batches in groups.items():
        if name == "control":
            grouped = np.concatenate([batch[start:end] for start, end in ((0, 10000), (10000, 15000), (15000, 20000))
                                      for batch in batches])
            yield "grouped", grouped[:, :arity].T.astype("<f8", copy=False).tobytes(), len(grouped)
            pairs = rng.permutation(grouped)
            name = "shuffled"
        else:
            pairs = np.concatenate(batches)
            rng.shuffle(pairs)
            if name == "ordinary":
                name = "fresh"

        if name == "difficult":
            common = np.frombuffer(ordinary, dtype="<f8").reshape(arity, -1).T
            boundary = common.copy()
            count = len(common) * 9 // 10
            boundary[:count] = pairs[rng.integers(len(pairs), size=count), :arity]
            rng.shuffle(boundary)
            yield "edge_heavy", boundary.T.tobytes(), len(boundary)

        yield name, pairs[:, :arity].T.astype("<f8", copy=False).tobytes(), len(pairs)


def extra_profiles(row, specs, seed, count, ordinary):
    typ = row["precision"]
    if not primary(row) or row["oracle"] not in CCMATH_PATH_ARITIES:
        return

    arity = len(row["inputs"])
    width = specs["wire_bytes"][typ]
    plane = count * width
    repeated = b"".join(ordinary[i:i + width] * count for i in range(0, len(ordinary), plane))
    yield "repeated", repeated, count

    if typ == "f64":
        yield from detailed_profiles(row["oracle"], arity, seed, ordinary)


SCALAR_CALLS = {
    "acos": "impl::acos_impl(x)",
    "asin": "impl::asin_impl(x)",
    "atan": "impl::atan_impl(x)",
    "atan2": "impl::atan2_impl(x, y)",
    "ceil": "rt::detail::ceil_scalar(x)",
    "fma": "support::fp::generic_fma(x, y, z)",
    "ldexp": "impl::ldexp_impl(x, y)",
    "lerp": "gen::lerp_gen(x, y, z)",
    "nearbyint": "support::fp::directional_round(x, ccm::_internal::support::fenv::get_rounding_mode())",
    "nextdown": "gen::nextafter_gen(x, -std::numeric_limits<decltype(r0)>::infinity())",
    "nexttoward": "gen::nextafter_gen(x, y)",
    "nextup": "gen::nextafter_gen(x, std::numeric_limits<decltype(r0)>::infinity())",
    "rint": "support::fp::directional_round(x, ccm::_internal::support::fenv::get_rounding_mode())",
    "round": "support::fp::directional_round(x, ccm::_internal::support::fp::rounding_mode::eToNearestFromZero)",
    "scalbln": "impl::ldexp_impl(x, y)",
}


def kernel_inputs(row):
    inputs, output = row["inputs"], row["outputs"][0]
    if output not in FLOATS or row["oracle"] == "nan":
        return inputs

    if row["oracle"] in ("ldexp", "scalbn", "scalbln", "nexttoward"):
        return [output, *inputs[1:]]

    return [output] * len(inputs)


def generic_call(row, long_double_bytes=8):
    op = row["oracle"]
    if row["family"] == "application":
        expression = row["ccm"]
        for name in CCMATH_PATH_ARITIES:
            expression = expression.replace(f"ccm::{name}(", f"ccm::_internal::gen::{name}_gen(")

        return expression

    if op == "nan":
        return f"r0 = ccm::_internal::gen::nan_gen<{CPP_TYPES[row['outputs'][0]]}>(tokens[x]);"

    inputs = kernel_inputs(row)
    typ = inputs[0]
    if row["family"] == "compare" or (op == "abs" and typ not in FLOATS):
        return row["ccm"]

    if op in SCALAR_CALLS:
        return f"r0 = ccm::_internal::{SCALAR_CALLS[op]};"

    if op == "remainder":
        return "int quotient{};\nr0 = ccm::_internal::gen::remquo_gen(x, y, &quotient);"

    if op == "hypot3":
        if typ == "ld" and long_double_bytes > 8:
            return "r0 = ccm::_internal::impl::hypot_extended(x, y, z);"

        return "r0 = ccm::_internal::gen::hypot_gen(ccm::_internal::gen::hypot_gen(x, y), z);"

    if op in ("gamma", "lgamma"):
        suffix = {"f32": "float", "f64": "double", "ld": "wide" if long_double_bytes > 8 else "double"}[typ]
        arg = "static_cast<double>(x)" if typ == "ld" and suffix == "double" else "x"
        return f"r0 = ccm::_internal::{op}_{suffix}({arg});"

    if op in DIRECT_BASIC:
        _, name = DIRECT_BASIC[op]
        return row["ccm"].replace(row["symbol"], f"ccm::_internal::gen::{name}")

    if op in CCMATH_PATH_ARITIES or op in ("ilogb", "frexp", "scalbn", "modf", "remquo", "nextafter"):
        expression = row["ccm"].replace(row["symbol"], f"ccm::_internal::gen::{op}_gen")
        return expression.replace("frexp_gen(x, &r1)", "frexp_gen(x, r1)")

    return None


def platform_call(row):
    if row["family"] == "application":
        return row["ccm"].replace("ccm::", "std::")

    op = row["oracle"]
    if op == "nan":
        return row["ccm"].replace("ccm::", "std::")

    if op in ("nextup", "nextdown") or row["symbol"] in ("ccm::min", "ccm::max"):
        return None

    if op == "abs" and row["symbol"] in ("ccm::fabs", "ccm::labs", "ccm::llabs"):
        return row["ccm"].replace("ccm::", "std::")

    function = {"gamma": "tgamma", "hypot3": "hypot"}.get(op, op)
    if op == "scalbn" and row["inputs"][1] == "long":
        function = "scalbln"

    expression = row["ccm"].replace(row["symbol"], f"std::{function}")
    return expression.replace("(x, r1)", "(x, &r1)") if op == "frexp" else expression


def packed_body(row, simd):
    typ = row["precision"]
    if typ not in ("f32", "f64") or any(t != typ for t in row["inputs"]):
        return None

    if row["symbol"] == "squared_distance":
        calculation = "(x - w) * (x - w) + (y - u) * (y - u) + (z - v) * (z - v)"
    elif primary(row) and row["oracle"] == "abs":
        calculation = "abs(x)"
    elif primary(row) and row["oracle"] == "fma" and simd["fma"]:
        calculation = "multiply_add(x, y, z)"
    else:
        return None

    lanes = simd[typ]
    if lanes < 2 or any(n % lanes for _, n in row.get("profiles", [])):
        raise ValueError(f"Invalid pack width for {row['name']}")

    scalar = CPP_TYPES[typ]
    loads = [f"    const auto {var} = Pack::load(static_cast<const {scalar} *>((*input)[{i}]) + index);"
             for i, var in enumerate(OPERANDS[:len(row["inputs"])])]
    return calculation, [f"using Pack = ccm::_internal::simd::NativePack<{scalar}>;",
            f"static_assert(Pack::lanes == {lanes});",
            *(["static_assert(Pack::has_fma);"] if row["oracle"] == "fma" else []),
            "for (std::size_t index = 0; index < count; index += Pack::lanes)", "{", *loads,
            f"    ({calculation}).store(static_cast<{scalar} *>((*output)[0]) + index);", "}"]


def mode_rows(rows, mode, long_double_bytes=8, simd=None):
    for row in rows:
        if row["family"] == "control" and mode != "ccmath_public":
            continue

        if mode == "ccmath_simd":
            packed = packed_body(row, simd)
            if packed:
                calculation, body = packed
                yield dict(row, body=body, source_expression=calculation, packed=True, headers=["ccmath/__internal/math/accel/simd.hpp"])

            continue

        if mode == "ccmath_no_simd" and (row["precision"] not in ("f32", "f64")
                                        or (row["family"] != "application" and not primary(row))):
            continue

        call = row["ccm"]
        if mode == "ccmath_generic":
            call = generic_call(row, long_double_bytes)
        elif mode == "platform":
            call = platform_call(row)

        if call:
            headers = list(row.get("headers", []))
            op = row["oracle"]
            if (mode == "ccmath_generic" and row["family"] not in ("application", "compare") and op not in SCALAR_CALLS
                    and op not in ("remainder", "hypot3", "gamma", "lgamma")):
                folder = DIRECT_BASIC[op][0] if op in DIRECT_BASIC else op
                headers.append(f"ccmath/math/{row['family']}/__{folder}/kernel.hpp")

            kernel = dict(row, body=call.splitlines(), headers=headers, source_expression=call)
            if mode == "ccmath_generic":
                kernel["kernel_inputs"] = kernel_inputs(row)

            yield kernel
            if row["family"] != "application":
                yield dict(kernel, latency=True)


def generate_suite(families, output, wire, comparisons, gcem, simd):
    modes = ["ccmath_public", "ccmath_generic", "ccmath_deterministic", "platform"]
    if simd:
        modes.extend(("ccmath_simd", "ccmath_no_simd"))

    simd_cases = {}
    targets = []
    for mode in modes:
        grouped = {family: list(mode_rows(rows, mode, wire["ld"], simd)) for family, rows in families.items()}
        selected = {key: rows for key, rows in grouped.items() if rows}
        if not selected:
            continue

        if mode in ("ccmath_simd", "ccmath_no_simd"):
            simd_cases[mode] = [row["name"] for rows in selected.values() for row in rows if not row.get("latency")]

        directory = output / mode
        directory.mkdir(exist_ok=True)
        peers = comparisons and mode == "ccmath_public"
        generate_kernels(selected, directory, wire, peers, gcem=gcem and peers, mode=mode)
        targets.append(f"add_suite_binary({mode} {' '.join(selected)})")

    (output / "suite.cmake").write_text("\n".join(targets) + "\n")
    return simd_cases
