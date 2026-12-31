# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

import re

_COMMENT_DELIMITER = re.compile(r"/-|-/")
_RAW = re.compile(r'r(#*)"')
_FIELD = re.compile(r"""\{(?:[^{}"'`«\\/-]|/(?!-)|-(?!-))*\}""")
_CHAR = re.compile(r"'(?:[^'\\]|\\(?:[\\\"'rnt]|x[0-9a-fA-F]{2}|u[0-9a-fA-F]{4}))'")

# Lean's isIdFirst and isIdRest include symbols outside Unicode letter categories.
_LETTERS = (
    r"A-Za-z_\u00c0-\u00d6\u00d8-\u00f6\u00f8-\u017f"
    r"\u0391-\u039f\u03a1-\u03a2\u03a4-\u03a9\u03b1-\u03ba\u03bc-\u03fb"
    r"\u1f00-\u1ffe\u2100-\u214f\U0001d49c-\U0001d59f"
)
_SUBSCRIPTS = r"\u2080-\u2089\u2090-\u209c\u1d62-\u1d6a\u2c7c"
_IDENT = re.compile(f"[{_LETTERS}][{_LETTERS}{_SUBSCRIPTS}0-9'!?]*")
_NUMERAL = re.compile(
    r"0[xX][0-9a-fA-F_]+|0[oO][0-7_]+|0[bB][01_]+|"
    r"[0-9][0-9_]*(?:\.[0-9_]*)?(?:[eE][+-]?[0-9][0-9_]*)?"
)


def _comment_end(source, start):
    depth = 1
    body = start + (3 if source.startswith(("/--", "/-!"), start) else 2)

    for match in _COMMENT_DELIMITER.finditer(source, body):
        depth += 1 if match[0] == "/-" else -1

        if not depth:
            return match.end()

    raise ValueError("unterminated Lean block comment")


def _delimited_end(source, start, closer, kind):
    end = source.find(closer, start)

    if end < 0:
        raise ValueError(f"unterminated Lean {kind}")

    return end + len(closer)


def _string_end(source, i):
    i += 1

    while i < len(source):
        if source[i] == '"':
            return i + 1

        # Lean commands can request interpolation without an s! prefix.
        if source[i] == "{":
            field = _FIELD.match(source, i)

            if not field:
                raise ValueError(
                    "unsupported Lean string interpolation in proof template"
                )

            i = field.end()
            continue

        i += 2 if source[i] == "\\" else 1

    raise ValueError("unterminated Lean string")


def lean_regions(source):
    """Yield (kind, start, end) for code, comments and quoted text."""
    start = i = 0
    ident_end = None

    while i < len(source):
        kind = "literal"

        if source.startswith("/-", i):
            kind = "comment"
            end = _comment_end(source, i)
        elif source.startswith("--", i):
            kind = "comment"
            end = source.find("\n", i + 2)

            if end < 0:
                end = len(source)
        elif source[i] == "«":
            end = _delimited_end(source, i + 1, "»", "quoted identifier")
            ident_end = end
        elif source[i] == '"':
            end = _string_end(source, i)
        elif source[i] == "'":
            char = _CHAR.match(source, i)

            if not char:
                raise ValueError("unsupported or unterminated Lean character literal")

            end = char.end()
        elif raw := _RAW.match(source, i):
            previous = source[max(0, i - 1) : i]

            if previous == "." and ident_end != i - 1:
                raise ValueError("ambiguous Lean .r before a string in proof template")

            if previous in ("`", "."):
                ident_end = i = i + 1
                continue

            end = _delimited_end(source, raw.end(), '"' + raw[1], "raw string")

            if not raw[1] and _string_end(source, raw.end() - 1) != end:
                raise ValueError("ambiguous Lean raw string, use a hash delimiter")
        elif name := _IDENT.match(source, i):
            ident_end = i = name.end()
            continue
        elif numeral := _NUMERAL.match(source, i):
            i = numeral.end()
            continue
        else:
            i += 1
            continue

        if start < i:
            yield "code", start, i

        yield kind, i, end
        start = i = end

    if start < i:
        yield "code", start, i
