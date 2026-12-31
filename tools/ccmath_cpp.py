# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from functools import lru_cache
from pathlib import Path

from tree_sitter import Language, Parser, Query, QueryCursor
import tree_sitter_cpp

CPP = Language(tree_sitter_cpp.language())
PARSER = Parser(CPP)


def source_bytes(source):
    if isinstance(source, Path):
        return source.read_bytes()

    return source.encode() if isinstance(source, str) else source


def parse(source):
    return PARSER.parse(source_bytes(source)).root_node


def text(node):
    return node.text.decode()


def children(node):
    return [child for child in node.named_children if not child.is_extra]


@lru_cache(None)
def query(kinds):
    return Query(CPP, "[" + " ".join(f"({kind})" for kind in kinds) + "] @node")


def find(root, *kinds):
    matches = QueryCursor(query(kinds)).captures(root).get("node", [])

    return sorted(matches, key=lambda node: node.start_byte)


def checked(node):
    if node.has_error:
        raise ValueError(f"Could not parse {node.type} at {node.start_point}")

    return node


def identifier(node):
    while node is not None:
        if node.type in ("identifier", "field_identifier", "type_identifier"):
            return text(node)

        node = node.child_by_field_name("declarator") or node.child_by_field_name("name")

    return None


def qualified_name(node):
    parts = []

    while node is not None and node.type == "qualified_identifier":
        scope = node.child_by_field_name("scope")

        if scope is not None:
            parts.append(text(scope))

        node = node.child_by_field_name("name")

    return (*parts, identifier(node))


def parse_spliced(source):
    return parse(source_bytes(source).replace(b"\\\r\n", b"").replace(b"\\\n", b""))


def with_macros(source):
    root = parse_spliced(source)
    yield root

    for macro in find(root, "preproc_def", "preproc_function_def"):
        replacement = macro.child_by_field_name("value")

        if replacement is not None:
            yield parse(replacement.text)


def tokens(node):
    if node.type == "comment":
        return

    if not node.child_count or node.type in ("string_literal", "system_lib_string"):
        yield node
    else:
        for child in node.children:
            yield from tokens(child)


def header_paths(root):
    for include in find(root, "preproc_include", "preproc_call"):
        if include.type == "preproc_include":
            path = include.child_by_field_name("path")
        elif text(include.child_by_field_name("directive")) == "#include_next":
            path = include.child_by_field_name("argument")
        else:
            continue

        if path is not None:
            yield path, text(path).strip().strip('<>"').replace("\\", "/")

    stream = tokens(root)

    for node in stream:
        if node.type != "identifier" or node.text != b"__has_include":
            continue

        opening = next(stream, None)

        if opening is None or opening.type != "(":
            continue

        path = []

        for token in stream:
            if token.type == ")":
                break

            path.append(text(token))

        yield node, "".join(path).strip('<>"').replace("\\", "/")
