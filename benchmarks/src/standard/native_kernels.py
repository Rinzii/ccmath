from dataclasses import dataclass


CLASSIFICATION_PROVIDERS = ("amd_libm", "openlibm")
PROVIDERS = (*CLASSIFICATION_PROVIDERS, "intel_libm", "musl", "llvm_libc", "glibc_libm", "core_math", "arm_libm")
SYMBOL_PREFIXES = {"core_math": "cr_"}


@dataclass
class NativeCall:
    symbol: str
    result: str
    parameters: list
    arguments: list


def native_call(row, cpp_types, provider, long_double_bytes):
    op = row["oracle"]
    inputs = row["inputs"]
    outputs = row["outputs"]
    floating = {"f32": "f", "f64": "", "ld": "l"}
    types = [cpp_types[t] for t in inputs]
    args = list("xyz")[:len(inputs)]
    ret = cpp_types[outputs[0]]

    if op == "nan":
        symbol = "nan" + floating[outputs[0]]

        return NativeCall(symbol, ret, ["const char *"], ["tokens[x]"])

    if op in ("lerp", "hypot3", "logaddexp"):
        return None

    if inputs[0] not in floating:
        if provider in CLASSIFICATION_PROVIDERS and op == "abs" and outputs == inputs and inputs[0] in ("i32", "long", "llong"):
            symbol = {"i32": "abs", "long": "labs", "llong": "llabs"}[inputs[0]]

            return NativeCall(symbol, ret, types, args)

        return None

    first = inputs[0]
    suffix = floating[first]

    if op in ("fpclassify", "isfinite", "isinf", "isnan", "isnormal", "signbit"):
        if provider not in CLASSIFICATION_PROVIDERS:
            return None

        if provider == "amd_libm":
            symbol = ("finite" if op == "isfinite" else op) + suffix

            return NativeCall(symbol, "int", types, args)

        if first == "ld" and long_double_bytes == 8:
            suffix = ""
            types = ["double"]
            args = ["static_cast<double>(x)"]

        if op == "fpclassify":
            openlibm = "__fpclassify" + (suffix or "d")
        elif not suffix and op in ("isinf", "isnan"):
            openlibm = op
        else:
            openlibm = "__" + op + suffix

        return NativeCall(openlibm, "int", types, args)

    if outputs[0] == "bool":
        return None

    if op in ("scalbn", "scalbln", "ldexp"):
        if inputs[1] == "long" and op == "scalbn":
            op = "scalbln"
    elif op == "nexttoward":
        if inputs[1] != "ld":
            return None
    elif any(t != first for t in inputs):
        return None

    name = SYMBOL_PREFIXES.get(provider, "") + {"gamma": "tgamma", "abs": "fabs"}.get(op, op) + suffix

    if len(outputs) == 2:
        types.append(cpp_types[outputs[1]] + " *")
        args.append("&r1")

    return NativeCall(name, ret, types, args)


def unavailable(row):
    return f"No direct scalar C function matches {row['symbol']} with these operand and result types."
