TYPE_NAMES = {
    "f32": "float", "f64": "double", "ld": "long double", "bool": "bool",
    "i8": "int8_t", "u8": "uint8_t", "i16": "int16_t", "u16": "uint16_t",
    "i32": "int32_t", "u32": "uint32_t", "i64": "int64_t", "u64": "uint64_t",
    "long": "long", "ulong": "unsigned long", "llong": "long long", "ullong": "unsigned long long",
}


def signature_types(symbol, workload, input_types, output_types):
    args = [TYPE_NAMES.get(typ, typ) for typ in input_types]
    outputs = [TYPE_NAMES.get(typ, typ) for typ in output_types]
    leaf = symbol.rsplit("::", 1)[-1]

    if leaf in {"nan", "nanf", "nanl"}:
        args = ["const char*"]
    elif leaf in {"frexp", "frexpf", "frexpl"} and len(outputs) == 2:
        args.append("int&" if "_reference" in (workload or "") else "int*")
    elif leaf in {"remquo", "remquof", "remquol"} and len(outputs) == 2:
        args.append("int*")
    elif leaf in {"modf", "modff", "modfl"} and len(outputs) == 2:
        args.append(outputs[1] + "*")

    return args, outputs


def function_label(symbol, workload, input_types, output_types):
    if not symbol or not input_types or not output_types:
        return symbol

    args, outputs = signature_types(symbol, workload, input_types, output_types)

    if len(outputs) > 1 and len(args) == len(input_types):
        return f"{symbol} [inputs: {', '.join(args)}] returns {', '.join(outputs)}"

    return f"{symbol}({', '.join(args)}) returns {outputs[0]}"
