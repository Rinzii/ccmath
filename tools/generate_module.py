import argparse
import subprocess
import sys
from collections import defaultdict
from difflib import unified_diff
from pathlib import Path

from ccmath_api import ccm_namespaces, public_declarations, public_headers

ROOT = Path(__file__).resolve().parents[1]
INCLUDE = ROOT / "include"
UMBRELLA = "ccmath/ccmath.hpp"
NUMBERS = "ccmath/math/numbers.hpp"
EXPORTED_KINDS = {"FunctionDecl", "FunctionTemplateDecl", "VarDecl", "VarTemplateDecl", "EnumDecl"}


def module_exports(compiler: str, module: str, headers: list[str], *flags: str) -> str:
    public = set(headers)
    if module == "ccmath":
        public.update(public_headers(INCLUDE))
        public.discard(NUMBERS)

    exports = defaultdict(set)
    for header, node in ccm_namespaces(compiler, INCLUDE, headers, "-std=c++20", *flags):
        if header not in public:
            continue

        for scope, declaration in public_declarations(node, "ccm"):
            name = declaration["name"]
            if declaration["kind"] in EXPORTED_KINDS:
                exports[scope].add(f"using ::{scope}::{name}")
            elif declaration["kind"] == "NamespaceAliasDecl":
                exports[scope].add(f"namespace {name} = {declaration['aliasedNamespace']['name']}")

    if not exports:
        raise ValueError(f"Clang reported no public declarations for {module}")

    lines = []
    for scope, declarations in sorted(exports.items()):
        lines.extend(["", f"export namespace {scope}", "{"])
        lines.extend(f"\t{declaration};" for declaration in sorted(declarations))
        lines.append("}")

    return "\n".join(lines) + "\n"


def interfaces(compiler: str, *flags: str) -> dict[Path, str]:
    modules = {
        "ccmath": [UMBRELLA],
        "ccmath.ext": public_headers(INCLUDE, "ext"),
        "ccmath.numbers": [NUMBERS],
    }

    directory = ROOT / "modules"
    exports = {name: module_exports(compiler, name, headers, *flags) for name, headers in modules.items()}
    sources = {
        directory / f"{name}.cppm": f"export module {name};\nimport ccmath.all;\n{declarations}"
        for name, declarations in exports.items()
    }

    includes = "\n".join(f"#include <{header}>" for headers in modules.values() for header in headers)
    declarations = "".join(exports.values())
    sources[directory / "ccmath.all.cppm"] = f"module;\n\n{includes}\n\nexport module ccmath.all;\n{declarations}"
    return sources


def show_diff(before: str, after: str, old_name: str, new_name: str) -> None:
    sys.stderr.writelines(unified_diff(before.splitlines(True), after.splitlines(True), old_name, new_name))


def main() -> None:
    parser = argparse.ArgumentParser(description="Generate CCMath module interfaces from the public headers.")
    parser.add_argument("--compiler", default="clang++")
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()

    sources = interfaces(args.compiler)
    configured = interfaces(args.compiler, "-DCCM_CONFIG_NONSTANDARD_EXTENSIONS", "-DCCM_CONFIG_DETERMINISTIC")
    for path, source in sources.items():
        if source != configured[path]:
            show_diff(source, configured[path], f"{path.name} (default)", f"{path.name} (configured)")
            sys.exit("CCMath options changed the exported names. Resolve the differences before regenerating.")

    stale = False
    for path, source in sources.items():
        current = path.read_text(encoding="utf-8") if path.exists() else ""
        if current == source:
            continue

        if args.check:
            stale = True
            show_diff(current, source, str(path), "generated")
        else:
            path.write_text(source, encoding="utf-8")

    if stale:
        sys.exit("Run tools/generate_module.py with Clang to update the module interfaces.")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
