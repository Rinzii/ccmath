# Copyright (c) CCMath contributors
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Numeric operands in trusted Lean and Gappa source templates."""

import re

from .lean_lex import lean_regions

SLOT = re.compile(r"@[A-Za-z_][A-Za-z_0-9]*@")
NUMBER = {
    "lean": re.compile(
        r"-?(?:0[xX][0-9a-fA-F]+|0[oO][0-7]+|0[bB][01]+|[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)"
    ),
    "gappa": re.compile(
        r"[+-]?(?:[0-9]+(?:\.[0-9]+)?(?:[eE][+-]?[0-9]+)?|[0-9]+[bBpP][+-]?[0-9]+|0x[0-9a-fA-F]+(?:\.[0-9a-fA-F]*)?(?:[pP][+-]?[0-9]+)?)"
    ),
}

# Consume the exponent sign even if a slot follows where the digits should be.
_EXPONENT = r"(?:(?:[0-9][0-9_.]*|\.[0-9]+)[eEbBpP]|0[xX][0-9a-fA-F_.]+[pP])[+-][0-9_]*"
_TOKENS = {
    language: re.compile(
        comment
        + rf"(?P<slot>{SLOT.pattern})|(?P<number>{_EXPONENT}|[0-9][\w.]*)|(?P<word>\w+)|"
        rf"(?P<sep>[ \t\r\n]+|[{re.escape('()[]{},:;|+*/^-<=>' + operators)}])|(?P<other>.)",
        re.DOTALL,
    )

    for language, operators, comment in (
        ("lean", "%≤≥≠∧∨∈→↔×", ""),
        ("gappa", "", r"(?P<comment>\#[^\n]*)|"),
    )
}


def _tokens(source, language):
    if language == "lean":
        regions = lean_regions(source)
    else:
        regions = (("code", 0, len(source)),)

    for kind, start, end in regions:
        if kind == "code":
            for token in _TOKENS[language].finditer(source, start, end):
                yield token.lastgroup, token.start(), token.end()
        else:
            yield kind, start, end


def _choices(spec):
    result = {}

    for name, values in spec.items():
        if isinstance(values, str):
            raise TypeError(f"expected a collection of choices for {name!r}")

        allowed = frozenset(values)

        if not allowed or any(
            value != "" and not re.fullmatch(r"[A-Za-z][A-Za-z_0-9]*", value)
            for value in allowed
        ):
            raise ValueError(f"expected identifier choices for {name!r}")

        result[name] = allowed

    return result


def _slots(source, language):
    tokens = [
        ("sep", 0, 0),
        *_tokens(source, language),
        ("sep", len(source), len(source)),
    ]

    for i, (kind, start, end) in enumerate(tokens):
        if kind != "slot":
            continue

        if tokens[i - 1][0] not in ("sep", "comment") or tokens[i + 1][0] not in (
            "sep",
            "comment",
        ):
            line = source.count("\n", 0, start) + 1
            column = start - source.rfind("\n", 0, start)

            raise ValueError(
                f"{line}:{column}: {source[start:end]} must be a whole operand"
            )

        yield start, end, source[start + 1 : end - 1]


class NativeTemplate:
    def __init__(self, language, parts, names, choices):
        self.language = language
        self.parts = parts
        self.names = names
        self.slots = frozenset(names)
        self.choices = choices

    def render(self, bindings):
        if extra := bindings.keys() - self.slots:
            raise ValueError("unknown binding: " + ", ".join(sorted(extra)))

        values = {}

        for name, value in bindings.items():
            if name in self.choices:
                if value not in self.choices[name]:
                    raise ValueError(f"invalid choice for {name!r}: {value!r}")
            elif not NUMBER[self.language].fullmatch(value):
                raise ValueError(
                    f"invalid numeric literal for binding {name!r}: {value!r}"
                )
            elif self.language == "lean" and value.startswith("-"):
                # Parentheses keep a preceding minus from starting a Lean line comment.
                value = f"({value})"

            values[name] = value

        if missing := self.slots - bindings.keys():
            raise ValueError("missing bindings: " + ", ".join(sorted(missing)))

        return (
            "".join(part + values[name] for part, name in zip(self.parts, self.names))
            + self.parts[-1]
        )


def compile_template(source, language, *, choices=None):
    if language not in NUMBER:
        raise ValueError(f"unknown proof language: {language!r}")

    choices = _choices(choices or {})

    if choices and language != "gappa":
        raise ValueError("identifier choices require a Gappa template")

    parts, names = [], []
    last = 0

    if SLOT.search(source):
        for start, end, name in _slots(source, language):
            if "" in choices.get(name, ()) and not source.startswith("(", end):
                raise ValueError(f"optional operator @{name}@ must be followed by '('")

            parts.append(source[last:start])
            names.append(name)
            last = end

    if unused := choices.keys() - set(names):
        raise ValueError("unused choice declarations: " + ", ".join(sorted(unused)))

    parts.append(source[last:])

    return NativeTemplate(language, tuple(parts), tuple(names), choices)
