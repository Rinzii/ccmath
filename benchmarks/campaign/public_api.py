import argparse
import json
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryFile


ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "benchmarks" / "src" / "standard"))
from native_kernels import PROVIDERS as NATIVE_LIBRARIES


def public_headers(include):
    directory = include / "ccmath" / "math"
    return sorted(path.relative_to(include).as_posix() for path in directory.rglob("*.hpp")
                  if not any(part.startswith("__") or part == "detail" for part in path.relative_to(directory).parts))


def namespace_functions(node, namespace):
    for child in node.get("inner", ()):
        name = child.get("name")
        if child["kind"] == "NamespaceDecl" and name and not name.startswith("_") and name not in {"detail", "ext"}:
            yield from namespace_functions(child, f"{namespace}::{name}")
        elif child["kind"] in ("FunctionDecl", "FunctionTemplateDecl") and name and not child.get("explicitlyDeleted"):
            yield f"{namespace}::{name}"


def inventory(compiler):
    include = ROOT / "include"
    headers = public_headers(include)
    include_source = "".join(f'#include "{header}"\n' for header in headers)
    options = [compiler, "-std=c++23", "-fsyntax-only", f"-I{include}", "-Xclang",
               "-ast-dump=json", "-Xclang", "-ast-dump-filter=ccm", "-x", "c++", "-"]
    functions = {}
    with TemporaryFile(mode="w+b") as ast:
        subprocess.run(options, input=include_source.encode(), stdout=ast, check=True)
        ast.seek(0)
        lines = []
        for line in ast:
            lines.append(line)
            if line.strip(b"\r\n") != b"}":
                continue

            node = json.loads(b"".join(lines))
            lines.clear()
            if node.get("kind") != "NamespaceDecl" or node.get("name") != "ccm":
                continue

            origin = Path(node["loc"].get("file", "")).resolve()
            if not origin.is_relative_to(include):
                continue

            header = origin.relative_to(include).as_posix()
            if header in headers:
                for name in namespace_functions(node, "ccm"):
                    functions.setdefault(name, set()).add(header)

        if lines and b"".join(lines).strip():
            raise ValueError("Incomplete Clang AST output")

    if not functions:
        raise ValueError("Clang reported no public CCMath functions")

    return {"compiler": subprocess.check_output([compiler, "--version"], text=True).splitlines()[0],
            "headers": headers, "functions": {k: sorted(v) for k, v in sorted(functions.items())}}


def select_functions(declarations, function):
    if function is None:
        return declarations

    if function not in declarations:
        raise ValueError(f"Unknown public CCMath function: {function}")

    return {function: declarations[function]}


def timing_libraries(model):
    libraries = model.get("timing_references")
    enabled = model.get("comparisons_enabled")
    if "comparisons_enabled" in model and (type(enabled) is not bool or not isinstance(libraries, list) or enabled != bool(libraries)):
        raise ValueError("Timing reference library inventory disagrees with comparisons_enabled")
    if libraries is not None and (not isinstance(libraries, list) or
            not all(isinstance(lib, str) and lib.strip() and lib != "ccmath_public" for lib in libraries) or
            len(set(libraries)) != len(libraries)):
        raise ValueError("Invalid timing reference library inventory")
    return libraries


def check_math_scope(records):
    for record in records:
        symbol = record.get("symbol", "")
        if symbol.startswith("ccm::ext::"):
            raise ValueError(f"Extension function is outside the math benchmark scope: {symbol}")


def reference_signatures(cases, libraries):
    if libraries is None:
        if any("references" in case or case["variant"] in ("mpfr", *NATIVE_LIBRARIES) for case in cases):
            raise ValueError("Missing timing reference library inventory")
        return None
    expected = set(libraries)
    groups = {}
    for case in cases:
        key = case["precision"], case["workload"]
        variants = groups.setdefault(key, {})
        variant = case["variant"]
        if (variant != "ccmath_public" and variant not in expected) or variant in variants:
            raise ValueError(f"Unexpected or duplicate timing variant for {key}: {variant}")
        variants[variant] = case

    signatures = {}
    for key, variants in groups.items():
        if "ccmath_public" not in variants:
            raise ValueError(f"Timing case has no public CCMath case: {key}")
        public = variants["ccmath_public"]
        fields = ("symbol", "operation", "input_types", "output_types", "channels")
        signature = {field: public[field] for field in fields}
        signature.update(case=public["name"], precision=key[0], workload=key[1])
        references = public.get("references")
        if not isinstance(references, dict) or references.keys() != expected:
            raise ValueError(f"Incomplete reference library inventory for {key}")
        signature["references"] = {}
        for library in libraries:
            details = references[library]
            peer = variants.get(library)
            field, excluded = ("function", "unavailable") if peer else ("unavailable", "function")
            value = details.get(field) if isinstance(details, dict) else None
            if not isinstance(value, str) or not value.strip() or excluded in details:
                raise ValueError(f"Expected {field} for {library} timing registration in {key}")
            entry = dict(details)
            if peer:
                if peer.get("references") != references or any(peer.get(f) != public[f] for f in fields):
                    raise ValueError(f"{library} timing signature differs from the public case for {key}")
                owner = details.get("library")
                if (not isinstance(owner, str) or not owner.strip() or peer.get("source_library") != owner or
                        peer.get("source_symbol") != value):
                    raise ValueError(f"{library} timing provider differs from the declared library or symbol for {key}")
                entry["case"] = peer["name"]
            signature["references"][library] = entry
        signatures[key] = signature
    return signatures


def compare(declarations, cases, timing_references=None):
    check_math_scope(cases)
    observed = {}
    for case in cases:
        if case["variant"] == "ccmath_public":
            observed.setdefault(case["symbol"], []).append(case["name"])

    missing = declarations.keys() - observed.keys()
    extra = observed.keys() - declarations.keys()
    if missing or extra:
        raise ValueError(f"Public benchmark coverage mismatch. Missing {sorted(missing)}. Unexpected {sorted(extra)}.")

    coverage = {name: {"headers": headers, "cases": sorted(observed[name])} for name, headers in declarations.items()}
    signatures = reference_signatures(cases, timing_references)
    if signatures is not None:
        for _, signature in sorted(signatures.items()):
            coverage[signature["symbol"]].setdefault("timing_references", []).append(signature)
    return coverage


def expected_coverage(cases):
    expected = {}
    for case in cases:
        key = (case["precision"], case["workload"])
        variants = expected.setdefault(key, set())
        if case["variant"] in variants:
            raise ValueError(f"duplicate registered case {key}: {case['variant']}")
        variants.add(case["variant"])

    if not expected:
        raise ValueError("empty benchmark registry")

    for (precision, workload), variants in list(expected.items()):
        if workload == "ordinary":
            edge = "accuracy_edges"
        elif workload in {"fixed_3", "fixed_7"}:
            edge = workload + "_edges"
        elif workload.endswith("_ordinary"):
            edge = workload.removesuffix("_ordinary") + "_edges"
        else:
            continue
        expected[precision, edge] = variants

    return expected


def coverage_report(declarations, model):
    check_math_scope(model["unavailable"])
    cases = [case for case in model["cases"]
             if case.get("family") not in ("application", "control") and case.get("measurement") != "latency"]
    return {"functions": compare(declarations, cases, timing_libraries(model)), "unavailable": model["unavailable"]}


def main():
    parser = argparse.ArgumentParser(description="Compare actual public declarations with the built benchmark registrations.")
    parser.add_argument("--compiler", default="clang++")
    parser.add_argument("--function", help="Fully qualified public function to check")
    parser.add_argument("--binary", type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = inventory(args.compiler)
    if args.function is not None:
        report["functions"] = select_functions(report["functions"], args.function)
        report["function"] = args.function

    if args.binary:
        model = json.loads(subprocess.check_output([args.binary.resolve(), "--describe"]))
        report.update(coverage_report(report["functions"], model))

    content = json.dumps(report, indent=2) + "\n"
    if args.output:
        with args.output.open("x", encoding="utf-8") as stream:
            stream.write(content)
    else:
        sys.stdout.write(content)


if __name__ == "__main__":
    main()
