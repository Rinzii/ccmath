# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from fractions import Fraction as Q
from functools import lru_cache
import os
import shlex
import subprocess

from proof_sources import sources
from ccmath_cpp import checked, children, find, identifier, parse, source_bytes, text


def preprocess(source, *defines):
    return _preprocess(source_bytes(source), defines)


@lru_cache(maxsize=32)
def _preprocess(source, defines):
    header = bytearray(source)

    for directive in reversed(find(parse(source), "preproc_include")):
        header[directive.start_byte:directive.end_byte] = b"\n"

    cxx = shlex.split(os.environ.get("CXX") or "c++")
    flags = ("CCM_ALWAYS_INLINE=", "CCM_NEVER_INLINE=", "CCM_ATTR_CONST=", "CCM_ATTR_PURE=",
             "CCM_IF_CONSTEVAL=if (__builtin_is_constant_evaluated())",
             "CCM_X86_TARGET(target)=", "CCM_HAS_BUILTIN(x)=CCM_BUILTIN_ ## x", *defines)
    command = [*cxx, "-E", "-x", "c++", "-std=c++17", "-P", "-undef", "-nostdinc",
               "-Wno-pragma-once-outside-header", *("-D" + flag for flag in flags),
               "-imacros", sources.header("abi.hpp"), "-imacros", sources.header("inline_asm.hpp"), "-"]
    process = subprocess.run(command, input=header, capture_output=True)

    if process.returncode:
        raise ValueError(process.stderr.decode())

    return parse(process.stdout)


def function(root, name):
    matches = []

    for node in find(root, "function_definition"):
        decl = node.child_by_field_name("declarator")
        symbol = identifier(decl)

        if symbol == name:
            matches.append(node)
        elif symbol in ("TEST", "TEST_F", "TEST_P"):
            params = children(decl.child_by_field_name("parameters"))

            if params and text(params[-1]) == name:
                matches.append(node)

    if len(matches) != 1:
        raise ValueError(f"Expected one definition of {name}, found {len(matches)}")

    return matches[0].child_by_field_name("body")


@lru_cache(maxsize=32768)
def shape(node):
    if node.type == "parenthesized_expression":
        return shape(children(node)[0])

    if not node.child_count:
        return (node.type, text(node)) if node.is_named else node.type

    parts = tuple(shape(c) for c in node.children if not c.is_extra)

    if node.type == "compound_statement" and len(parts) == 3:
        return parts[1]

    return (node.type, *parts)


@lru_cache(None)
def type_shape(name):
    declaration, = children(checked(parse(f"{name} variable;")))

    return shape(declaration.child_by_field_name("type"))


def initializers(root, name, *, array=False, element=None, extent=None):
    for node in find(root, "init_declarator", "field_declaration"):
        decl = node.child_by_field_name("declarator")

        if identifier(decl) != name or (array and decl.type != "array_declarator"):
            continue

        if extent is not None:
            size = decl.child_by_field_name("size")

            if size is None or size.type != "number_literal" or int(text(size), 0) != extent:
                raise ValueError(f"Expected {name}[{extent}]")

        owner = node.parent if node.type == "init_declarator" else node

        if element and shape(owner.child_by_field_name("type")) != type_shape(element):
            continue

        value = node.child_by_field_name("value") or node.child_by_field_name("default_value")

        if value is not None:
            yield checked(value)


def initializer(root, name, *, index=None, **filters):
    values = list(initializers(root, name, **filters))

    if index is None and len(values) == 1:
        return values[0]

    if index is not None and 0 <= index < len(values):
        return values[index]

    raise ValueError(f"Unexpected number of initializers for {name}: {len(values)}")


def numbers(node):
    checked(node)

    if node.type == "number_literal":
        return [text(node)]

    if node.type == "compound_literal_expression":
        node = node.child_by_field_name("value")

    if node.type != "initializer_list":
        raise ValueError(f"Expected a numeric initializer at {node.start_point}, found {node.type}")

    return [word for item in children(node) for word in numbers(item)]


def value(token):
    token = token.strip().rstrip("L")

    if "0x" not in token:
        return Q(token)

    mantissa, exponent = token.split("p")
    places = len(mantissa.partition(".")[2])

    return int(mantissa.replace(".", ""), 16) * Q(2) ** (int(exponent) - 4 * places)


def numeric_rows(root, name, record, count, fields, element="double"):
    definition, = [s for s in find(root, "struct_specifier") if identifier(s) == record]
    layout = []

    for field in find(checked(definition), "field_declaration"):
        if shape(field.child_by_field_name("type")) != type_shape(element):
            raise ValueError(f"Expected {element} in {record}")

        for decl in field.children_by_field_name("declarator"):
            size = decl.child_by_field_name("size")
            layout.append((identifier(decl), int(text(size))) if size else identifier(decl))

    if tuple(layout) != fields:
        raise ValueError(f"Unexpected layout of {record}: {layout}")

    rows = children(initializer(root, name, array=True, element=record))

    if len(rows) != count:
        raise ValueError(f"Expected {count} rows of {name}, found {len(rows)}")

    sizes = [f[1] if isinstance(f, tuple) else 1 for f in fields]
    values = []

    for index, row in enumerate(rows):
        entries = [numbers(c) for c in children(row)]

        if list(map(len, entries)) != sizes:
            raise ValueError(f"Invalid fields in {name}[{index}]")

        words = [word for entry in entries for word in entry]
        exact = [value(word) for word in words]

        if element == "double" and any(Q(float(x)) != x for x in exact):
            raise ValueError(f"Inexact binary64 value in {name}[{index}]")

        values.append(exact)

    return values


def scalar(root, name):
    value, = numbers(initializer(root, name))

    return value
