import string


FLOAT_OPS = {"fsqrt", "fabs", "fneg", "fmadd", "fmsub", "fnmadd", "fnmsub", "fmul", "fmla", "fmls", "fadd",
             "fsub", "fdiv", "fmin", "fmax", "fminnm", "fmaxnm", "fscale", "fsin", "fcos", "fyl2x", "f2xm1",
             "fprem", "fprem1", "frint", "frinta", "frinti", "frintm", "frintn", "frintp", "frintx", "frintz"}
X86_OPS = {"sqrt", "rsqrt", "round", "rndscale", "fmadd", "fmsub", "fnmadd", "fnmsub", "add", "sub", "mul",
           "div", "min", "max", "and", "andn"}


def address(token):
    token = token.removeprefix("0x")

    if not token or any(c not in string.hexdigits for c in token):
        return None

    return int(token, 16)


def macho_stubs(path):
    stubs = {}

    if not path.is_file():
        return stubs

    for line in path.read_text().splitlines():
        fields = line.split()

        if len(fields) >= 3 and fields[0].startswith("0x") and fields[1].isdigit():
            stubs[int(fields[0], 16)] = fields[2]

    return stubs


def instruction(line):
    at, colon, rest = line.strip().partition(":")

    if not colon or address(at) is None:
        return None

    fields = rest.split()

    while fields and len(fields[0]) in {2, 8} and all(c in string.hexdigits for c in fields[0]):
        fields.pop(0)

    if not fields:
        return None

    return address(at), fields[0], " ".join(fields[1:])


def linked_symbols(path):
    symbols = {}

    if not path.is_file():
        return symbols

    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        fields = line.split()

        if len(fields) < 3 or ":" not in fields[0] or address(fields[2]) is None:
            continue

        symbol = fields[1]

        if symbol.startswith("?measure_") and "@standard@bench@ccm@@" in symbol:
            symbol = "ccm::bench::standard::" + symbol[1:].partition("@")[0]

        symbols[address(fields[2])] = symbol

    return symbols


def import_slot(mnemonic, operands, pages):
    if "(%rip)" in operands and mnemonic in ("mov", "movq"):
        return address(operands.partition(" # ")[2].partition(" ")[0])

    register, _, source = operands.partition(", ")

    if mnemonic == "adrp":
        pages[register] = address(source.partition(" ")[0])

        return None

    slot = None

    if mnemonic == "ldr" and source.startswith("[") and source.endswith("]"):
        base, _, offset = source[1:-1].partition(", #")
        page = pages.get(base)

        if page is not None and (not offset or offset.isdecimal() or (offset.startswith("0x") and address(offset) is not None)):
            slot = page + int(offset or "0", 0)

    if register.startswith(("w", "x")):
        pages.pop("x" + register[1:], None)

    return slot


def details(symbol, rows, stubs, symbols=None):
    first, name = symbol
    calls = []
    loops = []
    multiplies = {}
    math_sites = {}
    pages = {}
    imports = {}

    for number, line in rows:
        decoded = instruction(line)

        if decoded is None:
            continue

        at, mnemonic, operands = decoded
        stem = mnemonic.removeprefix("v")
        x86 = stem.endswith(("sd", "ss", "pd", "ps", "sh", "ph")) and stem[:-2].rstrip("123") in X86_OPS

        if x86 or stem in ("pand", "pandd", "pandq") or stem.partition(".")[0] in FLOAT_OPS:
            register, _, lanes = operands.partition(",")[0].partition(".")
            op = mnemonic + ("." + lanes if lanes and register.startswith("v") else "")
            record = math_sites.setdefault(op, {"sites": 0, "first_line": number})
            record["sites"] += 1

        if stem in {"mulsd", "mulss", "mulpd", "mulps"} or stem.split(".")[0] == "fmul":
            vector = stem in {"mulpd", "mulps"} or "." in mnemonic or any(
                "." in part and part.startswith("v") for part in operands.split())
            form = mnemonic + (" packed" if vector else " scalar")
            record = multiplies.setdefault(form, {"sites": 0, "first_line": number})
            record["sites"] += 1

        branch = mnemonic.startswith(("j", "b.")) or mnemonic in {"b", "br", "cbz", "cbnz", "tbz", "tbnz"}
        is_call = mnemonic in {"call", "callq", "bl", "blr", "blx"}

        if symbols:
            if branch or is_call:
                pages.clear()
            else:
                slot = import_slot(mnemonic, operands, pages)
                imported = symbols.get(slot, "")

                if imported.startswith("__imp_"):
                    imports.setdefault(imported, {"first_line": number, "address": hex(slot)})

        if not branch and not is_call:
            continue

        before, _, label = operands.partition("<")
        label = label.rsplit(">", 1)[0] if label else None
        target = None

        for word in reversed(before.replace(",", " ").split()):
            target = address(word)

            if target is not None:
                break

        internal = label == name or (label is not None and label.startswith(name + "+0x"))

        if symbols and target is not None:
            if target in symbols:
                label = symbols[target]

            internal = address(rows[0][1].partition(":")[0].strip()) <= target <= address(rows[-1][1].partition(":")[0].strip())

        if branch and internal and target is not None and target < at:
            loops.append((target, at, number))

        tail = mnemonic in {"b", "br", "jmp", "jmpq"}

        if (is_call or (tail and not internal)) and not internal:
            resolved = stubs.get(target, label)
            calls.append({"line": number, "address": hex(at), "instruction": mnemonic,
                          "target": resolved or before.strip(),
                          "source": "Mach-O indirect symbol" if target in stubs else "disassembly"})

    for call in calls:
        at = int(call["address"], 16)
        call["within_backward_branches"] = [line for start, end, line in loops if start <= at <= end]

    return {"symbol": name, "first_line": first, "last_line": rows[-1][0] if rows else first,
            "calls_and_tail_jumps": calls,
            "backward_branches": [{"from": hex(end), "to": hex(start), "line": line} for start, end, line in loops],
            "floating_multiply_sites": multiplies, "math_instruction_sites": math_sites, "import_loads": imports}


def audit(directory):
    stubs = macho_stubs(directory / "indirect-symbols.txt")
    symbols = linked_symbols(directory / "link-map.txt")
    kernels = []
    current = None
    rows = []

    with (directory / "disassembly.txt").open(encoding="utf-8") as assembly:
        for number, line in enumerate(assembly, 1):
            if symbols:
                position = address(line.partition(":")[0].strip())

                if position is None:
                    continue

                if position in symbols:
                    if current:
                        kernels.append(details(current, rows, stubs, symbols))

                    name = symbols[position]
                    current = (number, name) if name.startswith("ccm::bench::standard::measure_") else None
                    rows = []

                if current:
                    rows.append((number, line))

                continue

            at, separator, rest = line.strip().partition(" <")

            if separator and rest.endswith(">:") and address(at) is not None:
                if current:
                    kernels.append(details(current, rows, stubs))

                name = rest[:-2]
                batch = "ccm::bench::power::" in name and "::batch<" in name
                standard = any(prefix in name for prefix in ("ccm::bench::standard::measure_", "ccm::bench::standard::transform<"))
                current = (number, name) if batch or standard else None
                rows = []
            elif current:
                rows.append((number, line))

    if current:
        kernels.append(details(current, rows, stubs, symbols))

    return {"assembly": "disassembly.txt", "scope": "Static call sites and instructions, including fallback and tail paths. "
            "Backward branch spans are candidate loops. Instruction counts are static sites, not dynamic operation counts.",
            "status": "located" if kernels else "no matching linked kernel symbols", "kernels": kernels}
