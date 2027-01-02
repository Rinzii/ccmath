import argparse
import subprocess
import sys

from ccmath_api import ccm_namespaces, public_declarations, public_headers
from ccmath_sources import INCLUDE, ROOT

PUBLIC_KINDS = {"FunctionDecl", "FunctionTemplateDecl", "VarDecl", "VarTemplateDecl", "EnumDecl"}


def module_exports(compiler, *flags):
    groups = {
        "ccmath": ["ccmath/ccmath.hpp", *public_headers(INCLUDE)],
        "ccmath.ext": public_headers(INCLUDE, "ext"),
        "ccmath.numbers": ["ccmath/math/numbers.hpp"],
    }
    headers = {(INCLUDE / header).relative_to(ROOT).as_posix(): module
               for module, paths in groups.items() for header in paths}
    fragments = {f"modules/{module}.inc": module for module in groups}
    expected = set()
    actual = set()

    for path, node in ccm_namespaces(compiler, ROOT, [*headers, *fragments], "-std=c++20", f"-I{INCLUDE}", *flags):
        if path not in headers and path not in fragments:
            continue

        module = fragments.get(path) or headers[path]
        symbols = actual if path in fragments else expected

        for scope, declaration in public_declarations(node, "ccm"):
            kind = declaration["kind"]
            name = declaration["name"]

            if kind == "NamespaceAliasDecl":
                symbols.add((module, scope, name, declaration["aliasedNamespace"]["name"]))
            elif path in fragments:
                if kind != "UsingDecl":
                    raise ValueError(f"{path}: unexpected {kind} {name}")

                target, _, member = name.removeprefix("::").rpartition("::")

                if target != scope:
                    raise ValueError(f"{path}: {name} exported in {scope}")

                actual.add((module, scope, member, ""))
            elif kind in PUBLIC_KINDS:
                expected.add((module, scope, name, ""))

    for module in groups:
        if not any(entry[0] == module for entry in expected):
            raise ValueError(f"Clang reported no public declarations for {module}")

    compare(expected, actual, "module exports")

    return actual


def compare(expected, actual, label):
    errors = []

    for kind, changes in (("missing", expected - actual), ("unexpected", actual - expected)):
        for module, scope, name, alias in sorted(changes):
            target = f" alias of {alias}" if alias else ""
            errors.append(f"{module}: {kind} {scope}::{name}{target}")

    if errors:
        raise ValueError(f"Inconsistent {label}\n" + "\n".join(errors))


def main():
    parser = argparse.ArgumentParser(description="Check CCMath module exports against the public headers.")
    parser.add_argument("--compiler", default="clang++")
    compiler = parser.parse_args().compiler
    default = module_exports(compiler)
    configured = module_exports(compiler, "-DCCM_CONFIG_NONSTANDARD_EXTENSIONS", "-DCCM_CONFIG_DETERMINISTIC")
    compare(default, configured, "configured exports")
    print(f"Checked {len(default)} module exports in both configurations")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
