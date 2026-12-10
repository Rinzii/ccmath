from collections import Counter
import json
from pathlib import Path
import sys

import mpfr_kernels
import native_kernels

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "campaign"))
from function_labels import function_label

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


def load_families(comparisons=True, function="", *, families_dir=FAMILIES_DIR, cases=None):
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
        signatures = Counter()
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
                signature = function_label(row["symbol"], name, row["inputs"], row["outputs"]).partition(" → ")[0]
                row["display_name"] = signature.removeprefix("ccm::").replace("::", ".")
                signatures[row["display_name"]] += 1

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
                if comparisons:
                    row["mpfr_function"], row["mpfr_unavailable"] = mpfr_kernels.comparator(row)
                rows.append(row)

        if rows:
            for row in rows:
                if signatures[row["display_name"]] > 1:
                    row["display_name"] += " (" + row["name"].replace("_", " ") + ")"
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
    for key in ("unavailable_overloads", "known_limitations", "deprecated"):
        if key in row:
            info[key] = row[key]
    if "mpfr_function" in row:
        if row["mpfr_function"]:
            info["mpfr_function"] = row["mpfr_function"]
        else:
            info["comparison_unavailable"] = row["mpfr_unavailable"]
    return info


def write_kernel(row, variant, body, prelude=()):
    native_kernel = variant.startswith("native_")
    batch = "NativeBatch" if native_kernel else "MpfrBatch" if variant == "mpfr" else "Planes"
    native = "input->planes" if native_kernel else "(*input)"
    input_vars = []
    for i, (var, typ) in enumerate(zip(OPERANDS, row["inputs"])):
        if variant == "mpfr":
            if row["oracle"] in ("scalbn", "scalbln", "ldexp") and i == 1:
                continue
            input_vars.append(f"const auto {var} = input->operands[{i}][index].get();")
        else:
            input_vars.append(f"const auto {var} = static_cast<const {CPP_TYPES[typ]} *>({native}[{i}])[index];")
    result_vars = [f"{CPP_TYPES[typ]} r{i}{{}};" for i, typ in enumerate(row["outputs"])]
    stores = [f"static_cast<{CPP_TYPES[typ]} *>((*output)[{i}])[index] = r{i};" for i, typ in enumerate(row["outputs"])]

    declaration = f"void measure_{row['name']}_{variant}(const {batch} *input, Planes *output, std::size_t count)"
    implementation = "\n".join([declaration, "{", *["    " + s for s in prelude],
                                "    for (std::size_t index = 0; index < count; ++index)", "    {",
                                *["        " + s for s in input_vars + result_vars + body + stores], "    }", "}"])
    return declaration + ";", implementation


def generate_kernels(families, directory, wire_sizes, comparisons=True):
    if comparisons:
        from header_kernels import header_call
    entries = []
    declarations = []
    for family, rows in families.items():
        if any(extension_workload(row) for row in rows):
            raise ValueError(f"Extension workloads are outside the public math benchmark catalog: {family}")

        registration = family if (FAMILIES_DIR / f"{family}.json").is_file() else "historical_catalog"
        declarations.append(f"extern const FamilyRegistration {registration}_benchmarks;")
        includes = {"ccmath/ccmath.hpp", "algorithm", "bit", "cfenv", "cmath", "cstdint", "cstdlib",
                    "limits", "numeric", "type_traits", "utility"}
        for row in rows:
            includes.update(row.get("headers", []))
        header_libraries = (("boost_math", "CCM_BENCH_HAS_BOOST"), ("gcem", "CCM_BENCH_HAS_GCEM"))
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
        text = ['#include "mpfr_batch.hpp"' if comparisons else '#include "kernels.hpp"', *header_includes,
                *[f"#include <{h}>" for h in sorted(includes)],
                "namespace ccm::bench::standard {",
                '[[maybe_unused]] static constexpr const char *tokens[] = {"", "0", "1", "42"};']
        for row in rows:
            def emit(variant, body, prelude=()):
                declaration, implementation = write_kernel(row, variant, body, prelude)
                declarations.append(declaration)
                text.append(implementation)
                return f"measure_{row['name']}_{variant}"

            kernels = [emit("ccmath_public", [row["ccm"]])]
            def specs(types):
                return "{{" + ",".join(f"{{sizeof({CPP_TYPES[t]}), {wire_sizes[t]}}}" for t in types) + "}}"
            fields = [f"{registration}_benchmarks", json.dumps(row["name"]), json.dumps(row["display_name"]), json.dumps(row["precision"]),
                      json.dumps(json.dumps(metadata(row), ensure_ascii=True, separators=(",", ":"))[1:-1]),
                      str(len(row["inputs"])), str(len(row["outputs"])), specs(row["inputs"]), specs(row["outputs"])]
            if not comparisons:
                entries.append("{" + ",".join(fields + kernels) + "}")
                continue
            kernels.extend([json.dumps(row["mpfr_function"] or ""), json.dumps(row["mpfr_unavailable"])])
            if row["mpfr_function"]:
                target = next((t for t in row["outputs"] + row["inputs"] if t in FLOATS), row["inputs"][0])
                type_args = ", ".join(CPP_TYPES[t] for t in [target, *row["inputs"]])
                kernels.extend([f"prepare_mpfr<{type_args}>", emit("mpfr", mpfr_kernels.body(row, CPP_TYPES),
                                ["[[maybe_unused]] const auto value = input->value.get();"])])
            else:
                kernels.extend(["nullptr", "nullptr"])
            native_peers = []
            adapters = {}
            for provider in ("amd_libm", "openlibm"):
                api = native_kernels.native_call(row, CPP_TYPES, provider, wire_sizes["ld"])
                if api:
                    pointer = f"{api.result} (*)({', '.join(api.parameters)})"
                    operands = ", ".join(api.arguments)
                    if (pointer, operands) not in adapters:
                        adapters[pointer, operands] = emit("native_" + provider, [f"r0 = call({operands});"],
                                [f"const auto call = reinterpret_cast<{pointer}>(input->address);"])
                    spec = [json.dumps(api.symbol), '""', f"resolve_native<{pointer}>", adapters[pointer, operands]]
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
