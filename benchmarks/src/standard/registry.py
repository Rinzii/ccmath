import json
from pathlib import Path

from hard_inputs import hard_profile
import native_kernels

CPP_TYPES = {
    "f32": "float", "f64": "double", "ld": "long double", "bool": "bool",
    "i8": "std::int8_t", "u8": "std::uint8_t", "i16": "std::int16_t", "u16": "std::uint16_t",
    "i32": "std::int32_t", "u32": "std::uint32_t", "i64": "std::int64_t", "u64": "std::uint64_t",
    "long": "long", "ulong": "unsigned long", "llong": "long long", "ullong": "unsigned long long",
}
FLOATS = {"f32", "f64", "ld"}
OPERANDS = ("x", "y", "z", "w", "u", "v")
TOKENS = ["", "0", "1", "42"]
FAMILIES_DIR = Path(__file__).with_name("families")
CCMATH_PATH_ARITIES = {
    **dict.fromkeys(("cbrt", "cos", "exp", "exp2", "expm1", "floor", "log", "log10", "log1p", "log2", "logb",
                    "sin", "sqrt", "tan", "trunc"), 1),
    **dict.fromkeys(("copysign", "fmod", "hypot", "pow"), 2),
}


ROUNDING_KERNELS = {"ceil": "eUpward", "floor": "eDownward", "round": "eToNearestFromZero", "trunc": "eTowardZero"}


def generic_symbol(op):
    if op in ROUNDING_KERNELS:
        fp = "ccm::_internal::support::fp"

        return f"{fp}::directional_round<{fp}::rounding_mode::{ROUNDING_KERNELS[op]}>"

    if op == "fmod":
        return "ccm::_internal::impl::remainder_kernel<false>"

    if op == "logb":
        return "ccm::_internal::impl::logb_impl"

    return f"ccm::_internal::gen::{op}_gen"


def generic_header(family, op):
    if op in ROUNDING_KERNELS:
        return "ccmath/__internal/math/nearest/integral_round.hpp"

    header = f"{op}_impl" if op in ("fmod", "logb") else "kernel"

    return f"ccmath/math/{family}/__{op}/{header}.hpp"


def expand_value(value, typ):
    if isinstance(value, list):
        return [expand_value(item, typ) for item in value]

    if isinstance(value, dict):
        return {key: expand_value(item, typ) for key, item in value.items()}

    if isinstance(value, str):
        if value == "T":
            return typ

        return value.replace("$type", typ).replace("$T", CPP_TYPES[typ])

    return value


def extension_workload(row):
    return row.get("symbol", "").startswith("ccm::ext::") or "ccm::ext::" in "".join(row["ccm"].split())


def load_families(function="", *, families_dir=FAMILIES_DIR, cases=None):
    families = {}
    names = set()
    selected = set(cases) if cases is not None else None

    if selected is not None and (not selected or "" in selected or len(selected) != len(cases)):
        raise ValueError("Workload IDs must be nonempty and unique")

    directory = Path(families_dir)

    if not directory.is_dir():
        raise ValueError(f"Missing benchmark descriptor directory: {directory}")

    for path in sorted(directory.glob("*.json")):
        rows = []

        for raw in json.loads(path.read_text()):
            if extension_workload(raw):
                continue

            for index, typ in enumerate(raw.get("expand", [None])):
                row = expand_value(raw, typ) if typ else dict(raw)
                row.setdefault("symbol", "ccm::" + row["name"])
                row.pop("expand", None)

                if index and "$type" not in raw["name"]:
                    row["name"] += "_" + typ

                name = row["name"]

                if (function and row["symbol"] != function) or (selected is not None and name not in selected):
                    continue

                if not name.isidentifier() or not name.isascii() or name in names:
                    raise ValueError(f"Invalid or duplicate campaign ID {name} in {path}")

                names.add(name)
                symbol = row["symbol"]
                tail = row["ccm"].partition(symbol)[2].lstrip()

                if not symbol.startswith("ccm::") or not tail.startswith(("(", "<")):
                    raise ValueError(f"Expression for {name} does not call its public symbol {symbol}")

                if not (1 <= len(row["inputs"]) <= 6 and 1 <= len(row["outputs"]) <= 6):
                    raise ValueError(f"Unsupported operand count in {name}")

                if not set(row["inputs"] + row["outputs"]) <= CPP_TYPES.keys():
                    raise ValueError(f"Unsupported types in {name}")

                if len(row["inputs"]) != len(row["domains"]):
                    raise ValueError(f"Missing operand domains for {name}")

                row.setdefault("channels", ["value"] if len(row["outputs"]) == 1 else [f"r{i}" for i in range(len(row["outputs"]))])
                row.setdefault("precision", next((t for t in row["inputs"] + row["outputs"] if t in FLOATS), row["inputs"][0]))
                row.setdefault("oracle", name)
                row["family"] = path.stem
                row["hard_profile"] = hard_profile(row)
                rows.append(row)

        if rows:
            families[path.stem] = rows

    if selected is not None and selected - names:
        raise ValueError(f"Unknown benchmark workload IDs: {sorted(selected - names)}")

    if function and not families:
        raise ValueError(f"Unknown public benchmark function {function!r}. Use its fully qualified name.")

    return families


def metadata(row):
    info = {
        "operation": row["oracle"], "symbol": row["symbol"], "family": row["family"], "input_types": row["inputs"],
        "output_types": row["outputs"], "channels": row["channels"],
    }

    for key in ("unavailable_overloads", "known_limitations"):
        if key in row:
            info[key] = row[key]

    return info


def ccmath_path_operation(row):
    operation = row["oracle"]
    arity = CCMATH_PATH_ARITIES.get(operation)

    if arity is None or row["symbol"] != f"ccm::{operation}" or len(row["outputs"]) != 1:
        return None

    result = row["outputs"][0]

    if result not in {"f32", "f64"}:
        return None

    inputs = row["inputs"]

    if inputs == [result] * arity:
        return operation

    if result == "f64" and ((arity == 1 and inputs == ["i32"]) or (operation == "pow" and inputs == ["f64", "f32"])):
        return operation

    return None


def write_kernel(row, variant, body, prelude=()):
    native_kernel = variant.startswith("native_")
    batch = "NativeBatch" if native_kernel else "Planes"
    native = "input->planes" if native_kernel else "(*input)"
    chain = row.get("latency")
    offset = "index ^ dependency" if chain else "index"
    arguments = row.get("kernel_inputs", row["inputs"])
    input_vars = []

    for i, (var, typ) in enumerate(zip(OPERANDS, row["inputs"])):
        value = f"static_cast<const {CPP_TYPES[typ]} *>({native}[{i}])[{offset}]"

        if arguments[i] != typ:
            value = f"static_cast<{CPP_TYPES[arguments[i]]}>({value})"

        input_vars.append(f"const auto {var} = {value};")

    result_vars = [f"{CPP_TYPES[typ]} r{i}{{}};" for i, typ in enumerate(row["outputs"])]
    stores = [f"static_cast<{CPP_TYPES[typ]} *>((*output)[{i}])[index] = r{i};" for i, typ in enumerate(row["outputs"])]

    if chain:
        prelude = [*prelude, "const auto mask = dependency_mask;", "std::size_t dependency = 0;"]
        stores.append("dependency = std::bit_cast<std::array<unsigned char, sizeof(r0)>>(r0)[0] & mask;")

    declaration = f"void measure_{row['name']}_{variant}(const {batch} *input, Planes *output, std::size_t count)"

    if row.get("packed"):
        return declaration + ";", "\n".join([declaration, "{", *body, "}"])

    implementation = "\n".join([declaration, "{", *["    " + s for s in prelude],
                                "    for (std::size_t index = 0; index < count; ++index)", "    {",
                                *["        " + s for s in input_vars + result_vars + body + stores], "    }", "}"])

    return declaration + ";", implementation


def scalar_entry(row, api, name):
    names = list(OPERANDS[:len(row["inputs"])])

    if len(row["outputs"]) == 2:
        names.append("out")

    parameters = ", ".join(f"{typ} {var}" for typ, var in zip(api.parameters, names, strict=True))
    declaration = f"{api.result} {name}({parameters})"
    call = row["ccm"].removeprefix("r0 = ").replace("tokens[x]", "x").replace("&r1", "out").replace(", r1)", ", *out)")

    if api.arguments == ["static_cast<double>(x)"]:
        call = call.replace("(x)", "(static_cast<long double>(x))")

    return declaration + ";", "\n".join([declaration, "{", "    return " + call, "}"])


def generate_kernels(families, directory, wire_sizes, comparisons=True, *, gcem=False, mode=None):
    if comparisons:
        from header_kernels import header_call

    entries = []
    declarations = []
    header_libraries = (("boost_math", "CCM_BENCH_HAS_BOOST"),)

    if gcem:
        header_libraries += (("gcem", "CCM_BENCH_HAS_GCEM"),)

    for family, rows in families.items():
        if any(extension_workload(row) for row in rows):
            raise ValueError(f"Extension workloads are outside the public math benchmark catalog: {family}")

        includes = {"algorithm", "bit", "cfenv", "cmath", "cstdint", "cstdlib",
                    "limits", "numeric", "type_traits", "utility"}

        if mode != "platform":
            includes.add("ccmath/ccmath.hpp")

        for row in rows:
            includes.update(row.get("headers", []))

        header_calls = {}
        header_includes = []

        if comparisons:
            for variant, macro in header_libraries:
                headers = set()

                for row in rows:
                    entry = header_call(row, variant, CPP_TYPES)
                    header_calls[row["name"], variant] = entry
                    headers.update(entry[2])

                header_includes.extend([f"#ifdef {macro}", *[f"#include <{h}>" for h in sorted(headers)], "#endif"])

        text = ['#include "kernels.hpp"', *header_includes,
                *[f"#include <{h}>" for h in sorted(includes)],
                "namespace ccm::bench::standard {",
                '[[maybe_unused]] static constexpr const char *tokens[] = {"", "0", "1", "42"};']

        for row in rows:
            def emit(variant, body, prelude=()):
                if row.get("latency"):
                    variant += "_latency"

                declaration, implementation = write_kernel(row, variant, body, prelude)
                declarations.append(declaration)
                text.append(implementation)

                return f"measure_{row['name']}_{variant}"

            def specs(types):
                return "{{" + ",".join(f"{{sizeof({CPP_TYPES[t]}), {wire_sizes[t]}}}" for t in types) + "}}"

            variant = mode or "ccmath_public"
            category = {"ccmath_public": "public API", "platform": "standard library"}.get(variant, "CCMath implementation")

            if family in ("application", "control"):
                category = family

            body = row.get("body", [row["ccm"]])

            if mode in ("ccmath_public", "ccmath_deterministic", "ccmath_no_simd", "platform") and family not in ("application", "control"):
                call = body[0].removeprefix("r0 = ").removesuffix(";")
                body = [f"static_assert(std::is_same_v<decltype(r0), decltype({call})>);", *body]

            kernels = [emit(variant, body)]
            profiles = row.get("profiles", [("ordinary", 4096)] + ([("hard", 4096)] if row.get("hard_profile") else []))
            profile_table = "profiles_" + row["name"]

            if not row.get("latency"):
                entries_cpp = ",".join(f'{{"{key}",{count}}}' for key, count in profiles)
                declarations.append(f"constexpr Profile {profile_table}[] = {{{entries_cpp}}};")

            expression = json.dumps(json.dumps(row["source_expression"])) if "source_expression" in row else "nullptr"
            fields = [json.dumps(row["name"]), json.dumps(row["precision"]),
                      json.dumps(json.dumps(metadata(row), ensure_ascii=True, separators=(",", ":"))[1:-1]),
                      expression, str(len(row["inputs"])), str(len(row["outputs"])), specs(row["inputs"]), specs(row["outputs"]),
                      profile_table, json.dumps(variant), json.dumps(category), json.dumps(bool(row.get("latency")))]

            if not comparisons:
                entries.append("{" + ",".join(fields + kernels) + "}")
                continue

            native_peers = []
            adapters = {}

            for provider in native_kernels.PROVIDERS:
                api = None if family in ("application", "control") else native_kernels.native_call(row, CPP_TYPES, provider, wire_sizes["ld"])

                if api:
                    pointer = f"{api.result} (*)({', '.join(api.parameters)})"
                    operands = ", ".join(api.arguments)

                    if (pointer, operands) not in adapters:
                        adapter = f"native_scalar_{len(adapters)}" if mode else "native_" + provider
                        kernel = emit(adapter, [f"r0 = call({operands});"],
                                      [f"const auto call = reinterpret_cast<{pointer}>(input->address);"])
                        name = ""

                        if mode == "ccmath_public":
                            name = f"scalar_{row['name']}_{len(adapters)}"

                            if not row.get("latency"):
                                declaration, implementation = scalar_entry(row, api, name)
                                declarations.append(declaration)
                                text.append(implementation)

                        baseline = ", " + name if name else ""
                        adapters[pointer, operands] = [f"resolve_native<{pointer}{baseline}>", kernel,
                                                       json.dumps(kernel), json.dumps(name)]

                    spec = [json.dumps(api.symbol), '""', *adapters[pointer, operands]]
                else:
                    spec = ['""', json.dumps(native_kernels.unavailable(row)), "nullptr", "nullptr"]

                native_peers.append("{" + ",".join(spec) + "}")

            kernels.append("{{" + ",".join(native_peers) + "}}")

            header_peers = []

            for variant, macro in header_libraries:
                symbol, body, _, reason = header_calls[row["name"], variant]
                fn = "nullptr"

                if symbol:
                    text.append(f"#ifdef {macro}")
                    fn = emit(variant, body)
                    text.append("#endif")
                    fn = f"{macro}_KERNEL({fn})"

                header_peers.append("{" + ",".join([json.dumps(symbol), json.dumps(reason), fn]) + "}")

            op = ccmath_path_operation(row) if not mode else None

            if op:
                result = row["outputs"][0]
                arguments = ", ".join(var if typ == result else f"static_cast<{CPP_TYPES[result]}>({var})"
                                      for var, typ in zip(OPERANDS, row["inputs"]))
                symbol = generic_symbol(op)
                measured = emit("ccmath_generic", [f"r0 = {symbol}({arguments});"])
                header_peers.append("{" + ", ".join([json.dumps(symbol), '""', measured]) + "}")
            elif not mode:
                header_peers.append('{"", "Outside the scalar runtime comparison scope.", nullptr}')

            kernels.append("{{" + ",".join(header_peers) + "}}")
            entries.append("{" + ",".join(fields + kernels) + "}")

        (directory / f"{family}.cpp").write_text("\n".join(text + ["}"]) + "\n")

    guards = []

    if comparisons:
        for _, macro in header_libraries:
            guards.extend([f"#ifdef {macro}", f"#define {macro}_KERNEL(fn) fn", "#else",
                           f"#define {macro}_KERNEL(fn) nullptr", "#endif"])

    (directory / "kernel_table.inc").write_text("\n".join(guards + declarations + [
        "const Function functions[] = {", ",\n".join(entries), "};",
        "const std::size_t function_count = sizeof(functions) / sizeof(functions[0]);"
    ]) + "\n")
