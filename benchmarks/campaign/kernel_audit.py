import string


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


def details(symbol, rows, stubs):
    first, name = symbol
    calls = []
    loops = []
    multiplies = {}
    for number, line in rows:
        decoded = instruction(line)
        if decoded is None:
            continue

        at, mnemonic, operands = decoded
        stem = mnemonic.removeprefix("v")
        if stem in {"mulsd", "mulss", "mulpd", "mulps"} or stem.split(".")[0] == "fmul":
            vector = stem in {"mulpd", "mulps"} or "." in mnemonic or any(
                "." in part and part.startswith("v") for part in operands.split())
            form = mnemonic + (" packed" if vector else " scalar")
            record = multiplies.setdefault(form, {"sites": 0, "first_line": number})
            record["sites"] += 1

        branch = mnemonic.startswith(("j", "b.")) or mnemonic in {"b", "br", "cbz", "cbnz", "tbz", "tbnz"}
        is_call = mnemonic in {"call", "callq", "bl", "blr", "blx"}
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
            "floating_multiply_sites": multiplies}


def audit(directory):
    stubs = macho_stubs(directory / "indirect-symbols.txt")
    kernels = []
    current = None
    rows = []
    with (directory / "disassembly.txt").open(encoding="utf-8") as assembly:
        for number, line in enumerate(assembly, 1):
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
        kernels.append(details(current, rows, stubs))

    return {"assembly": "disassembly.txt", "scope": "Static call sites and instructions, including fallback and tail paths. "
            "Backward branch spans are candidate loops. Instruction counts are static sites, not dynamic operation counts.",
            "status": "located" if kernels else "no matching linked kernel symbols", "kernels": kernels}
