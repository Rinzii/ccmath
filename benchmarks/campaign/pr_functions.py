from collections import defaultdict
from io import BytesIO
from pathlib import Path, PurePosixPath
import posixpath
import subprocess
import sys

sys.path.append(str(Path(__file__).resolve().parents[2] / "tools"))
import ccmath_cpp as cpp


PREFIX = "include/ccmath/"
MATH_PATHS = (PREFIX + "math/", PREFIX + "__internal/math/")
HEADERS = (".h", ".hh", ".hpp", ".inl", ".inc")
BEGIN_NAMESPACES = {"CCM_BEGIN_NAMESPACE", "CCM_BEGIN_INTERNAL_NAMESPACE"}
END_NAMESPACES = {name.replace("_BEGIN_", "_END_") for name in BEGIN_NAMESPACES}


def git(root, *args, stdin=None):
    return subprocess.run(["git", "-C", root, *args], input=stdin, stdout=subprocess.PIPE, check=True).stdout


def read_headers(root, revision):
    paths = {}

    for record in git(root, "ls-tree", "-rz", revision, "--", *MATH_PATHS).split(b"\0"):
        if not record:
            continue

        meta, raw_path = record.split(b"\t", 1)
        mode, kind, oid = meta.split()
        path = raw_path.decode(errors="surrogateescape")

        if mode in (b"100644", b"100755") and kind == b"blob" and path.endswith(HEADERS):
            paths[path] = oid

    blobs = BytesIO(git(root, "cat-file", "--batch", stdin=b"".join(oid + b"\n" for oid in paths.values())))
    headers = {}

    for path in paths:
        size = int(blobs.readline().split()[2])
        headers[path] = tokens(blobs.read(size))
        blobs.read(1)

    return headers


def tokens(source):
    stream = cpp.tokens(cpp.parse_spliced(source))
    words = []
    directive = None

    for node in stream:
        word = cpp.text(node).strip()

        if not word:
            continue

        if node.start_point.row == directive:
            words[-1] += " " + word
        elif word.startswith("#"):
            directive = node.start_point.row
            words.append("#" + word[1:].lstrip())
        elif word in BEGIN_NAMESPACES:
            words.extend(("namespace", "ccm"))

            if "_INTERNAL_" in word:
                words.extend(("::", "_internal"))

            words.append("{")
        elif word in END_NAMESPACES:
            words.append("}")
        else:
            words.append(word)

    return words


def public_header(path):
    parts = PurePosixPath(path.removeprefix(PREFIX)).parts

    return parts[0] == "math" and not any(p.startswith("__") or p == "detail" for p in parts)


def function_name(signature):
    declaration = " ".join(t for t in signature if t not in ("CCM_NEVER_INLINE", "CCM_ALWAYS_INLINE"))

    for definition in cpp.find(cpp.parse(declaration + " {}"), "function_definition"):
        for declarator in cpp.find(definition, "function_declarator"):
            if name := cpp.identifier(declarator):
                return name

    return None


def declarations(stream):
    pairs, opens = {}, []

    for i, token in enumerate(stream):
        if token == "{":
            opens.append(i)
        elif token == "}" and opens:
            pairs[opens.pop()] = i

    functions = defaultdict(list)
    bodies = defaultdict(list)
    outer = []

    def scan(start, stop, scope):
        begin = i = start
        parens = 0

        while i < stop:
            if stream[i] == "(":
                parens += 1
            elif stream[i] == ")" and parens:
                parens -= 1
            elif stream[i] == ";" and not parens:
                outer.extend(stream[begin:i + 1])
                begin = i + 1
            elif stream[i] == "{" and not parens and i in pairs:
                end = pairs[i]
                signature = [t for t in stream[begin:i] if not t.startswith("#")]

                if "namespace" in signature:
                    names = [t for t in signature[signature.index("namespace") + 1:] if t != "::"]
                    outer.extend(stream[begin:stream.index("namespace", begin, i)])

                    if names:
                        nested = scope + names

                        if nested[:2] != ["ccm", "ext"]:
                            scan(i + 1, end, nested)
                    else:
                        outer.extend(stream[i:end + 1])
                else:
                    name = function_name(signature)

                    if name:
                        symbol = "::".join([*scope, name])
                        functions[symbol].append(tuple(stream[begin:end + 1]))
                        bodies[symbol].append(tuple(stream[i + 1:end]))
                    else:
                        outer.extend(stream[begin:end + 1])

                i = end
                begin = end + 1

            i += 1

        outer.extend(stream[begin:stop])

    scan(0, len(stream), [])

    return functions, bodies, outer


def include_parents(headers):
    parents = defaultdict(set)

    for path, stream in headers.items():
        for directive in stream:
            if not directive.startswith("#include "):
                continue

            operand = directive[len("#include "):]

            if operand.startswith('"') and operand.endswith('"'):
                include = operand[1:-1]
            elif operand.startswith("<") and operand.endswith(">"):
                include = operand[1:-1].replace(" ", "")
            else:
                continue

            target = "include/" + include if include.startswith("ccmath/") else posixpath.normpath(
                posixpath.join(posixpath.dirname(path), include))

            if target in headers:
                parents[target].add(path)

    return parents


def calls(body, scope, symbols, leaves):
    imports = [{}]

    for i, name in enumerate(body):
        if name == "{":
            imports.append({})
        elif name == "}" and len(imports) > 1:
            imports.pop()

        if name not in leaves:
            continue

        start = i

        while start >= 2 and body[start - 1] == "::" and body[start - 2].isidentifier() and body[start - 2] not in {"return", "throw", "using"}:
            start -= 2

        qualifier = "".join(body[start:i + 1])
        previous = body[start - 1] if start else ""

        if previous == "using" and body[i + 1:i + 2] == (";",):
            imports[-1][name] = qualifier
            continue

        if previous in (".", "->"):
            continue

        end = i + 1

        if body[end:end + 1] == ("<",):
            depth = 1
            end += 1

            while end < len(body) and depth and body[end] != ";":
                depth += (body[end] == "<") - (body[end] == ">")
                end += 1

        if body[end:end + 1] != ("(",) and not (start != i and end < len(body) and body[end] in (",", ")")):
            continue

        if start == i:
            qualifier = next((frame[name] for frame in reversed(imports) if name in frame), name)

        namespaces = [[]] if previous == "::" else [scope[:n] for n in range(len(scope), -1, -1)]

        for namespace in namespaces:
            target = "::".join([*namespace, qualifier])

            if target in symbols:
                yield target
                break


def callers(index):
    symbols = {symbol for functions, _, _ in index.values() for symbol in functions}
    leaves = {symbol.rsplit("::", 1)[-1] for symbol in symbols}
    reverse = defaultdict(set)

    for _, bodies, _ in index.values():
        for symbol, overloads in bodies.items():
            scope = symbol.split("::")[:-1]

            for body in overloads:
                for target in calls(body, scope, symbols, leaves):
                    reverse[target].add(symbol)

    return reverse


def value_names(outer):
    names = set()
    depth = 0

    for i, token in enumerate(outer):
        if token == "{":
            depth += 1
        elif token == "}" and depth:
            depth -= 1
        elif depth:
            continue
        elif token.startswith("#define "):
            names.add(token.split()[1])
        elif token.isidentifier() and i and i + 1 < len(outer) and outer[i - 1] != "=":
            if outer[i + 1] in ("=", "{", "[") or (outer[i - 1] in ("struct", "class", "enum") and outer[i + 1] == ":"):
                names.add(token)

    return names


def value_users(path, index, parents):
    pending, seen, users = [path], set(), set()

    while pending:
        current = pending.pop()

        if current in seen or current not in index:
            continue

        seen.add(current)
        names = value_names(index[current][2])

        if names:
            for consumer in (parents[current] | {current}) & index.keys():
                functions, _, outer = index[consumer]
                users.update(name for name, overloads in functions.items() if any(names.intersection(f) for f in overloads))

                if consumer != current and names.intersection(outer):
                    pending.append(consumer)

    return users


def index_math(headers):
    return {path: declarations(stream) for path, stream in headers.items()
            if path.startswith(MATH_PATHS)}


def public_symbols(index):
    return {s for path, (functions, _, _) in index.items() if public_header(path) for s in functions
            if s.startswith("ccm::") and not any(n.startswith("_") or n == "detail" for n in s.split("::"))}


def changed_functions(base_root, pr_root, merge_base, head):
    old_tree, new_tree = (git(pr_root, "rev-parse", "--verify", "--end-of-options", ref + "^{tree}").strip().decode()
                          for ref in (merge_base, head))
    paths = {p.decode(errors="surrogateescape") for p in git(pr_root, "diff", "--no-ext-diff", "--no-renames",
             "--name-only", "-z", old_tree, new_tree, "--", *MATH_PATHS).split(b"\0") if p}
    paths = {p for p in paths if p.endswith(HEADERS)}

    if not paths:
        return set(), set()

    before, after = (read_headers(pr_root, tree) for tree in (old_tree, new_tree))
    old_index, new_index = (index_math(headers) for headers in (before, after))
    old_parents, new_parents = (include_parents(headers) for headers in (before, after))
    selected = set()
    empty = ({}, {}, [])

    for path in paths:
        if before.get(path) == after.get(path):
            continue

        a, _, outer_a = old_index.get(path, empty)
        b, _, outer_b = new_index.get(path, empty)
        selected.update(name for name in a.keys() | b.keys() if a.get(name) != b.get(name))

        if [t for t in outer_a if not t.startswith("#include ")] != [t for t in outer_b if not t.startswith("#include ")]:
            selected.update(value_users(path, old_index, old_parents))
            selected.update(value_users(path, new_index, new_parents))

    affected = set()

    for index in (old_index, new_index):
        reverse = callers(index)
        reached = set(selected)
        pending = list(reached)

        while pending:
            fresh = reverse[pending.pop()] - reached
            pending.extend(fresh)
            reached.update(fresh)

        affected.update(reached)

    base_tree = git(base_root, "rev-parse", "HEAD^{tree}").strip().decode()
    base_index = old_index if base_tree == old_tree else index_math(read_headers(base_root, base_tree))

    return affected & public_symbols(base_index), affected & public_symbols(new_index)
