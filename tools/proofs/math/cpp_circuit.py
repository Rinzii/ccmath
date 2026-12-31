# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from collections import defaultdict
from functools import lru_cache

from tree_sitter import Node

from cpp_source import checked, children, find, identifier, parse, preprocess, shape, text


@lru_cache(maxsize=None)
def pattern(operation):
    prefix = "if (true) {} " if operation.startswith("else ") else ""

    for suffix in ("", ";"):
        model = parse(f"void model() {{ {prefix}{operation}{suffix} }}")

        if not model.has_error:
            break
    else:
        raise ValueError(f"Invalid C++ operation: {operation}")

    block, = children(model)
    steps = children(block.child_by_field_name("body"))

    if prefix:
        steps[0] = steps[0].child_by_field_name("alternative")

    if len(steps) == 1 and steps[0].type == "declaration" and suffix:
        expr = parse(f"void model() {{ return ({operation}); }}")

        if not expr.has_error:
            statement, = find(expr, "return_statement")

            return (shape(children(statement)[0]),)

    if steps and steps[0].type == "expression_statement":
        steps[0] = children(steps[0])[0]

    if not steps:
        raise ValueError(f"Empty C++ operation: {operation}")

    return tuple(shape(s) for s in steps)


def projections(node):
    key = shape(node)
    yield key, node

    if node.type == "if_statement":
        if node.child_by_field_name("alternative"):
            key = key[:-1]
            yield key, node.child_by_field_name("consequence")

        yield (*key[:-1], ("expression_statement", ";")), node.child_by_field_name("condition")

    if node.type in ("while_statement", "for_statement"):
        yield (*key[:-1], ("expression_statement", ";")), node.child_by_field_name("condition")

    if node.type == "field_initializer":
        name, args = children(node)
        yield ("call_expression", ("identifier", text(name)), shape(args)), node

    if node.type in ("init_declarator", "field_declaration"):
        decl = node.child_by_field_name("declarator")
        value = node.child_by_field_name("value") or node.child_by_field_name("default_value")

        if decl and value:
            if decl.type in ("pointer_declarator", "reference_declarator"):
                decl = children(decl)[-1]

            target = ("identifier", text(decl)) if decl.type == "field_identifier" else shape(decl)
            yield ("assignment_expression", target, "=", shape(value)), node


class Circuit:
    def __init__(self, source, *defines):
        self.root = source if isinstance(source, Node) else preprocess(source, *defines)
        self.obligations = []
        self.by_function = defaultdict(list)

        for f in find(self.root, "function_definition"):
            self.by_function[identifier(f)].append(f)

    def require(self, name, operations, *, ordered=False):
        bodies = self.by_function.get(name, []) if name else [self.root]

        if not bodies:
            raise ArithmeticError(f"Missing function {name}")

        matched = 0

        for body in bodies:
            index = index_body(checked(body))
            pos = 0

            for step, op in enumerate(operations):
                hits = matches(index, pattern(op), pos)
                hit = next(hits, None)

                if hit is None:
                    matched = max(matched, step)
                    break

                if ordered:
                    pos = hit[-1].end_byte
            else:
                self.obligations.append((name, operations, ordered))

                return

        raise ArithmeticError(f"{name or 'header'} needs {operations[matched]}")

    def reject(self, expression, replacement):
        edited = mutate(self.root, expression, replacement)
        control = Circuit(edited)

        try:
            for name, ops, ordered in self.obligations:
                control.require(name, ops, ordered=ordered)
        except ArithmeticError:
            return

        raise ArithmeticError(f"Accepted change from {expression} to {replacement}")


def mutate(root, expression, replacement):
    expected, = pattern(expression)
    targets = index_body(root).get(expected, ())

    if not targets:
        raise ValueError(f"Missing negative control operand: {expression}")

    return replace_nodes(root, targets, replacement)


def replace_nodes(root, targets, replacement):
    modified = bytearray(root.text)

    for node in reversed(targets):
        lo, hi = node.byte_range
        modified[lo-root.start_byte:hi-root.start_byte] = replacement.encode()

    return checked(parse(modified))


@lru_cache(maxsize=96)
def index_body(body):
    index = defaultdict(list)
    todo = [body]

    while todo:
        n = todo.pop()

        if n.type not in ("parenthesized_expression", "compound_statement"):
            for key, target in projections(n):
                index[key].append(target)

        todo.extend(reversed(children(n)))

    return index


def matches(index, steps, start=0):
    for first in index.get(steps[0], ()):
        if first.start_byte < start:
            continue

        group = [first]

        for step in steps[1:]:
            previous = group[-1]

            if previous.type == "init_declarator" or previous.parent.type == "expression_statement":
                previous = previous.parent

            nxt = previous.next_named_sibling

            while nxt and nxt.is_extra:
                nxt = nxt.next_named_sibling

            if not nxt or all(key != step for key, _ in projections(nxt)):
                break

            group.append(nxt)
        else:
            yield group
