#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

"""Check the installed header surface and the code emitted for public functions."""

import argparse
import concurrent.futures
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
from ccmath_sources import INCLUDE as HEADERS, ROOT, test_source

PROBE = test_source("probe.cpp")
LOOPS = test_source("user_loops.cpp")
MATH_HEADERS = ("cmath", "math.h", "ctgmath", "tgmath.h", "corecrt_math.h", "corecrt_math_defines.h")
OPERATIONS = """
    abs labs llabs acos acosh asin asinh atan atan2 atanh cbrt ceil copysign cos cosh cospi erf erfc
    exp exp2 exp10 expm1 fabs fdim floor fma fmax fmin fmod fpclassify frexp gamma hypot
    ilogb isfinite isgreater isgreaterequal isinf isless islessequal islessgreater isnan
    isnormal isunordered j0 j1 jn ldexp lerp lgamma llrint llround log log10 log1p log2 logb
    lrint lround modf nan nearbyint nextafter nexttoward pow remainder remquo rint round
    roundeven scalb scalbln scalbn signbit sin sincos sinh sinpi sqrt tan tanh tanpi tgamma
    trunc y0 y1 yn exp10m1 exp2m1 log10p1 log2p1 sincospi rsqrt hypot3 cabs
""".split()
SUFFIXES = ("f", "l", "q", *(f"f{bits}{ext}" for bits in (16, 32, 64, 128) for ext in ("", "x")))
MATH_NAMES = {name + suffix for name in OPERATIONS for suffix in ("", *SUFFIXES)}
FUNCTION = "(?:" + "|".join(OPERATIONS) + ")(?:" + "|".join(SUFFIXES) + ")?"
HEADER_PATH = re.compile(r'[/\\](?:' + "|".join(map(re.escape, MATH_HEADERS)) + r')\s*$', re.I | re.M)

# A builtin that folds a constant can still call libm for a variable argument.
PRIMITIVE = re.compile(r"__builtin_(?:add_overflow|sub_overflow|(?:add|sub)c(?:b|s|l|ll)?|assume|bit_cast|"
                       r"(?:clz|ctz|popcount)(?:g|l|ll)?|expect|flt_rounds|is_constant_evaluated|"
                       r"ia32_xgetbv|arm_rsr64|aarch64_get_fpcr|memcpy|memset|strncmp|unreachable)$")

# MSVC can lower _mm256_fmod_ps to a call to __vdecl_fmodf8.
VECTOR_MATH = (r"mm(?:256|512)?_(?:maskz?_)?(?:a?(?:sin|cos|tan)(?:h|d|pi)?|atan2d?|sincos(?:d|pi)?|"
               r"fmod|remainder|remquo|exp(?:2|10|m1)?|log(?:1p|2|10|b)?|pow|hypot|cbrt|invcbrt|"
               r"erfc?(?:inv)?|tgamma|lgamma)_p[sdh]")
VECTOR_INTRINSIC = re.compile(r"\b_" + VECTOR_MATH + r"\b")
MATH_SYMBOL = re.compile(r"(?:" + VECTOR_MATH + r"|(?:ci)?" + FUNCTION + r"(?:_finite|_r|_ieee|_(?:sse2|avx2?)(?:_.*)?)?|"
                         r"(?:sincos(?:pi)?f?_stret|libm_|svml_|vdecl_|zgv|amd_|intel_fast_|ieee754_).*|"
                         r"(?:sse2_|sse4_|avx_|avx2_)" + FUNCTION + r"(?:_.*)?|"
                         r"powi(?:sf|df|xf|tf)2|v(?:sin|cos|tan|exp|log|pow|sqrt|fmod)[a-z0-9_]*)$", re.I)
FUSED_INSTRUCTION = re.compile(r"^[ \t]*[\da-f]+:[ \t]+(?:[\da-f]{2,8}[ \t]+)+"
                               r"(v?f(?:n?m(?:add(?:sub)?|sub(?:add)?)|n?ml[as])(?:\d+[ps][sd]|[.][sd])?)[ \t]",
                               re.I | re.M)


FP_MACROS = {"FP_ILOGB0", "FP_ILOGBNAN", "FP_NAN", "FP_NORMAL", "FP_INFINITE", "FP_ZERO", "FP_SUBNORMAL", "math_errhandling"}


def violations(source):
    from ccmath_cpp import find, header_paths, identifier, qualified_name, text, with_macros

    for root in with_macros(source):
        for _, path in header_paths(root):
            if path.rsplit("/", 1)[-1].lower() in MATH_HEADERS:
                yield path

        for node in find(root, "identifier", "type_identifier", "field_identifier"):
            name = text(node)

            if name in FP_MACROS or VECTOR_INTRINSIC.fullmatch(name):
                yield name
            elif name.startswith("__builtin_") and not PRIMITIVE.fullmatch(name):
                yield name

        for node in find(root, "qualified_identifier"):
            if node.parent.type == "qualified_identifier":
                continue

            *scope, name = qualified_name(node)

            if scope and (scope[0] != "std" or any(not part.startswith("__") for part in scope[1:])):
                continue

            if name in MATH_NAMES:
                yield text(node)

        for linkage in find(root, "linkage_specification"):
            if text(linkage.child_by_field_name("value")) != '"C"':
                continue

            for decl in find(linkage, "function_declarator"):
                name = identifier(decl)

                if name in MATH_NAMES:
                    yield name


def math_symbol(symbol):
    name = symbol.partition("@")[0].lstrip("_")

    if name.startswith("imp_"):
        name = name[4:].lstrip("_")

    # Itanium guard variables share the ZGV prefix with vector functions such as ZGVbN2v_sin.
    if re.fullmatch(r"ZGVZN\d+\w+E\w*E\d+\w+", name):
        return False

    if MATH_SYMBOL.fullmatch(name):
        return True

    cpp = symbol.lstrip("_")

    if cpp.startswith("imp_"):
        cpp = cpp[4:].lstrip("_")

    if re.match(r"\?(?:\?\$)?" + FUNCTION + r"@(?:[^@]+@)?(?:std|__llvm_libc(?:_msvc)?)@@", cpp):
        return True

    match = re.match(r"Z(?:St|NSt(?:\d+__\w+?)?)(\d+)([A-Za-z]\w*)", cpp)

    return bool(match and match[2][:int(match[1])] in MATH_NAMES)


# Preprocessing would include private definitions from the public headers.
PRIVATE_USE = re.compile(
    r"\b(?:_internal|ccm\s*::\s*detail|ccm\s*::\s*test|ccm\s*::\s*bench)\b"
    r"|(?:^|[/'\"<])__\w+[/\\]"
    r"|#\s*include\s*[\"<](?:[^>\"\n]*/)?(?:tests|benchmarks|oracle|utils|shared)/", re.M)


def private_line(source, cpp):
    if not cpp:
        match = PRIVATE_USE.search(source)

        return source.count("\n", 0, match.start()) + 1 if match else None

    from ccmath_cpp import find, header_paths, qualified_name, with_macros

    for root in with_macros(source):
        for node, include in header_paths(root):
            if any(part.startswith("__") or part in {"tests", "benchmarks", "oracle", "utils", "shared"}
                   for part in include.split("/")[:-1]):
                return node.start_point.row + 1

        for node in find(root, "qualified_identifier", "namespace_identifier", "identifier"):
            if node.text == b"_internal" or qualified_name(node)[:2] in (("ccm", "detail"), ("ccm", "test"), ("ccm", "bench")):
                return node.start_point.row + 1

    return None


def check_examples():
    for example, cpp in (('#include <ccmath/math/power/__sqrt/kernel.hpp>', True),
                         ('ccm::_internal::gen::sin_gen(x)', True),
                         ('"include": "ccmath/__internal/support/bit_cast.hpp"', False),
                         ('#include "utils/test_runtime.hpp"', True)):
        if not private_line(example, cpp):
            raise RuntimeError("Missed private example use " + example)

    for folder in (ROOT / "examples", ROOT / "showcase", ROOT / "packaging/examples"):
        for file in folder.rglob("*"):
            if not file.is_file() or file.suffix not in {".cpp", ".cxx", ".hpp", ".h", ".in", ".py", ".json", ".md"}:
                continue

            if file.relative_to(folder).parts[0] in ("reports", "compile_time"):
                continue

            cpp = file.suffix in {".cpp", ".cxx", ".hpp", ".h"} or file.name.endswith(".cpp.in")
            line = private_line(file.read_text(encoding="utf-8"), cpp)

            if line:
                raise RuntimeError(f"{file.relative_to(ROOT)}:{line}: private CCMath use in a consumer example")


def check_binary_patterns():
    for line in ("  0000000000000034: C4 E2 69 A9 DC     vfmadd213ss xmm3,xmm2,xmm4",
                 "       0: 1f410800      fmadd d0, d0, d1, d2", "  38: 4e22cc20  fmla v0.4s, v1.4s, v2.4s"):
        if not FUSED_INSTRUCTION.search(line):
            raise RuntimeError("undetected fused instruction " + line)

    if FUSED_INSTRUCTION.search("   50: 94000000  bl fmadd"):
        raise RuntimeError("mistook a branch target for a fused instruction")

    for symbol in ("__expf128", "sinf64x", "sqrtq", "__pow_avx2", "__imp_exp2f", "___sincos_stret", "__imp__log10", "_CIfmod", "__libm_sse2_cos_precise",
                   "?fmodf@__llvm_libc_msvc@@YAMMM@Z", "?sqrt@__llvm_libc_msvc@@YANN@Z",
                   "__vdecl_fmodf8", "sinf@GLIBC_2.2.5", "__pow_finite", "_ZGVbN2v_sin", "__svml_tan4", "__powidf2", "_sqrt@8",
                   "_ZGVdN4vv_pow", "_ZGVsMxv_sinf", "_ZGVnN2v_log", "_ZGVbN2v___log_finite",
                   "_ZSt3sind", "__ZNSt3__14fabsEf", "__imp_?sqrt@std@@YANN@Z", "__sse2_log10f",
                   "_mm_fmod_pd", "__imp__mm256_log_ps", "_mm512_mask_pow_pd"):
        if not math_symbol(symbol):
            raise RuntimeError("undetected math dependency " + symbol)

    for symbol in ("__errno_location", "__imp_fegetround", "feraiseexcept", "__ftol3", "memcpy", "__addtf3",
                   "_ZGVZN3ccm9_internal12cpu_featuresEvE8features", "__cxa_guard_acquire", "__cxa_guard_release"):
        if math_symbol(symbol):
            raise RuntimeError("false positive " + symbol)



def check_sources():
    check_examples()

    for text in ("# include <cmath>", "return FP_ILOGB0;", "if (math_errhandling) {}", '#include "math.h"', "std::pow(x,y)", "::sin(x)", "::std :: cos (x)",
                 "std::__1::sqrt(x)", "__builtin_log(x)", "__builtin_arm_sin(x)", "__builtin_aarch64_fmod(x,y)", "#include <corecrt_math.h>", "#include <tgmath.h>", r"#include <ucrt\math.h>",
                 'extern "C" double sin(double);', 'extern "C" { int svc(); float cosf(float); }',
                 "_mm_fmod_ps(x,y)", "_mm256_acos_pd(x)", "_mm512_mask_exp2_ps(src, mask, x)"):
        if not list(violations(text)):
            raise RuntimeError("undetected math source " + text)

    for name in ("__builtin_ia32_xgetbv", "__builtin_arm_rsr64", "__builtin_aarch64_get_fpcr",
                 "_mm_sqrt_ss", "_mm256_sqrt_pd", "_mm_rsqrt_ps", "_mm512_exp2a23_ps", "_mm_fmadd_sd"):
        if list(violations(name)) or math_symbol(name):
            raise RuntimeError("rejected hardware instruction " + name)

    failures = []
    headers = [p for p in HEADERS.rglob("*") if p.suffix in (".hpp", ".h", ".inc", ".ipp", ".inl", ".hh", ".hxx")]

    for path in sorted(headers):
        for match in violations(path.read_text(encoding="utf-8")):
            failures.append(f"{path.relative_to(ROOT)}: {match}")

    if failures:
        raise RuntimeError("\n".join(failures))

    print(f"Source audit passed for {len(headers)} shipped headers", flush=True)


def check_public_index(index):
    """Use the same public Doxygen inventory as the documentation checker."""
    from xml.etree import ElementTree

    from ccmath_cpp import children, find, parse, qualified_name, text

    calls = set()

    for node in find(parse(PROBE), "call_expression"):
        callee = qualified_name(node.child_by_field_name("function"))

        if callee[0] == "ccm" and callee[-1]:
            calls.add("::".join(callee))
        elif callee == ("CCM_CHECK_ALIAS",):
            base = text(children(node.child_by_field_name("arguments"))[0])
            calls.update(("ccm::" + base + "f", "ccm::" + base + "l"))

    public = set()

    for ns in ElementTree.parse(index).findall("compound[@kind='namespace']"):
        name = ns.findtext("name")

        if name == "ccm" or name.startswith("ccm::"):
            public.update(name + "::" + f.text for f in ns.findall("member[@kind='function']/name"))

    if not public:
        raise RuntimeError("The public Doxygen index contains no CCMath functions")

    if public - calls:
        raise RuntimeError("Add calls to probe.cpp for " + ", ".join(sorted(public - calls)))

    print(f"The probe covers all {len(public)} documented public function names", flush=True)


def run(args, work):
    result = subprocess.run([str(a) for a in args], cwd=work, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, errors="replace")

    if result.returncode:
        raise RuntimeError(f"{' '.join(str(a) for a in args)} failed ({result.returncode})\n{result.stdout}")

    return result.stdout


def symbols(path, linked):
    if os.name == "nt":
        if shutil.which("dumpbin"):
            output = run(["dumpbin", "/nologo", "/imports" if linked else "/symbols", path], path.parent)

            if linked:
                # Skip the section sizes in the dumpbin summary.
                return re.findall(r"^[ \t]+[0-9A-Fa-f]+[ \t]+([^\s.]\S*)[ \t]*$", output, flags=re.M)

            return re.findall(r"\bUNDEF\b[^\n]*\|\s+(\S+)", output)

        if linked:
            output = run(["llvm-readobj", "--coff-imports", path], path.parent)

            return re.findall(r"\bSymbol: (\S+)", output)

    nm = os.environ.get("NM") or shutil.which("llvm-nm") or "nm"
    flags = ["-D"] if linked and sys.platform != "darwin" else []
    output = run([nm, *flags, "-u", path], path.parent)

    return [line.split()[-1] for line in output.splitlines() if line.split()]


def relocation_targets(path):
    if os.name == "nt" and shutil.which("dumpbin"):
        table = run(["dumpbin", "/nologo", "/relocations", path], path.parent)

        # ADDR64 has one more word under Applied To than REL32.
        targets = re.findall(r"^[ \t]*[0-9a-f]{8}[ \t]+\w+[ \t]+(?:[0-9a-f]{8}[ \t]+)?"
                             r"[0-9a-f]+[ \t]+[0-9a-f]+[ \t]+(\S+)", table, flags=re.M | re.I)
    else:
        tool = os.environ.get("OBJDUMP") or shutil.which("llvm-objdump") or "objdump"
        table = run([tool, "-r", path], path.parent)
        targets = re.findall(r"^\s*[0-9a-fA-F]+\s+\S+\s+(\S+)", table, flags=re.M)

    return [re.sub(r"[+-]0x[0-9a-fA-F]+$", "", name) for name in targets]


def check_packed_roots(assembly, isa):
    if isa in ("AVX2", "SSE2"):
        reg = "ymm" if isa == "AVX2" else "xmm"

        for op in ("sqrtps", "sqrtpd"):
            if not re.search(r"\bv?" + op + r"\s+[^\n]*\b" + reg + r"\d+", assembly, re.I):
                raise RuntimeError(f"Expected {op} on {reg} registers for {isa}")
    elif isa == "NEON64":
        shapes = set()

        for line in assembly.lower().splitlines():
            fields = line.partition(",")[0].split()

            if len(fields) < 2:
                continue

            op, _, suffix = fields[-2].partition(".")
            reg, _, lanes = fields[-1].partition(".")

            if op == "fsqrt" and reg.startswith("v") and reg[1:].isdigit():
                shapes.add(suffix or lanes)

        for shape in ("4s", "2d"):
            if shape not in shapes:
                raise RuntimeError(f"Expected packed Arm square root for {shape}")
    elif isa != "SCALAR":
        raise RuntimeError(f"Unknown packed root configuration {isa}")

    print(f"Square-root instruction check passed for {isa}", flush=True)


def audit_binary(path, linked=False, evidence=None, no_contraction=False, forbid_cpu_probe=False,
                 root_isa=None, remainder_isa=None):
    names = symbols(path, linked)
    targets = [] if linked else relocation_targets(path)
    bad = sorted({s for group in (names, targets) for s in group if math_symbol(s)})

    if bad:
        raise RuntimeError(f"External math references in {path.name}: {', '.join(bad)}")

    if evidence:
        evidence.mkdir(parents=True, exist_ok=True)
        listing = evidence / (path.stem + (".imports" if linked else ".undefined"))
        listing.write_text("".join(s + "\n" for s in sorted(names)), encoding="utf-8")

        if not linked:
            (evidence / (path.stem + ".relocations")).write_text(
                "".join(s + "\n" for s in targets), encoding="utf-8")

    if not linked and (evidence or no_contraction or forbid_cpu_probe or root_isa or remainder_isa or
                       path.stem in ("disable_runtime_simd", "disable_inline_asm", "x87_quotient")):
        if os.name == "nt" and shutil.which("dumpbin"):
            cmd = ["dumpbin", "/nologo", "/disasm", path]
        else:
            cmd = [os.environ.get("OBJDUMP") or shutil.which("llvm-objdump") or "objdump", "-dr", path]

        assembly = run(cmd, path.parent)

        if evidence:
            (evidence / (path.stem + ".asm")).write_text(assembly, encoding="utf-8")

        if root_isa:
            check_packed_roots(assembly, root_isa)

        if remainder_isa in ("AVX2", "SSE2"):
            reg = "ymm" if remainder_isa == "AVX2" else "xmm"

            for op in ("divps", "divpd"):
                if not re.search(r"\bv?" + op + r"\s+[^\n]*\b" + reg + r"\d+", assembly, re.I):
                    raise RuntimeError(f"Expected {op} on {reg} registers for {remainder_isa}")

            print(f"Packed remainder instruction check passed for {remainder_isa}", flush=True)

        if path.stem == "user_loops":
            counts = {op: len(re.findall(r"\bv?" + op + r"\s", assembly, re.I))
                      for op in ("sqrtss", "sqrtsd", "sqrtps", "sqrtpd", "fsqrt")}
            print(f"User loop instruction counts: {counts}", flush=True)

        if path.stem == "disable_inline_asm" and re.search(r"\bfprem1?\b", assembly, re.I):
            raise RuntimeError("Unexpected x87 inline remainder with inline assembly disabled")

        if path.stem == "x87_quotient":
            if "ccm_check_x87_remquo" not in assembly:
                raise RuntimeError("Missing the x87 remquo probe")

            if re.search(r"\bfprem1?\b", assembly, re.I):
                raise RuntimeError("The remquo quotient must not depend on x87 remainder status bits")

        if path.stem == "disable_runtime_simd":
            if "ccm_check_x86_sqrt_f" in assembly:
                for op in ("sqrtss", "sqrtsd"):
                    if not re.search(r"\bv?" + op + r"\s", assembly, re.I):
                        raise RuntimeError(f"Expected native scalar {op} with packed SIMD disabled")

            if "ccm_check_x87_sqrt" in assembly:
                for op in ("fnstcw", "fsqrt"):
                    if not re.search(r"\b" + op + r"\b", assembly, re.I):
                        raise RuntimeError(f"Expected {op} in the x87 scalar square root")

            if "ccm_check_x87_fmod" in assembly:
                if not (path.parent / "x87_quotient.o").is_file():
                    raise RuntimeError("Missing the separate x87 quotient object")

                for op in ("fprem", "fprem1"):
                    if not re.search(r"\b" + op + r"\b", assembly, re.I):
                        raise RuntimeError(f"Expected {op} in the x87 scalar reductions")

            if "ccm_check_arm_sqrt_f" in assembly and not re.search(r"\bfsqrt\s", assembly, re.I):
                raise RuntimeError("Expected native Arm square root with packed SIMD disabled")

        if forbid_cpu_probe and re.search(
                r"^[ \t]*[\da-f]+:[ \t]+(?:[\da-f]{2,8}[ \t]+)+(?:cpuid|xgetbv)\b", assembly, re.I | re.M):
            raise RuntimeError(f"Unexpected CPU detection in {path.name}")

        if no_contraction:
            # Match the instruction field, not a branch to a function whose name mentions FMA.
            match = FUSED_INSTRUCTION.search(assembly)

            if match:
                raise RuntimeError(f"Unexpected fused instruction in {path.name}: {match[1]}")

    label = f"{len(names)} external symbols"

    if not linked:
        label += f", {len(targets)} relocations"

    print(f"{path.name}: {label} checked", flush=True)

    return names


def check_include_tree(trace, profile, evidence=None):
    # Relative includes can bypass the poisoned headers.
    if not re.search(r"[/\\]surface\.hpp\s*$", trace, re.M):
        raise RuntimeError("Missing compiler include trace for surface.hpp")

    bad = [line.strip() for line in trace.splitlines() if HEADER_PATH.search(line)]

    if bad:
        raise RuntimeError("Transitive math includes:\n" + "\n".join(bad))

    if evidence:
        evidence.mkdir(parents=True, exist_ok=True)
        (evidence / (profile + ".includes")).write_text(trace, encoding="utf-8")


def windows_link_flags(flags):
    # clang-cl defaults to the host architecture again at link time.
    return [flag for flag in flags if flag.startswith("--target=") or flag in ("-m32", "-m64")]


def verify_detector(base, msvc, work, flags, object_only):
    # A volatile function pointer forces a reference to sin even for constant inputs.
    source = work / "external.cpp"
    source.write_text('extern "C" double sin(double);\n'
                      'double (*volatile call)(double) = &sin;\n'
                      'int main() { return call(0.0) != 0.0; }\n')
    obj = work / ("external.obj" if msvc else "external.o")
    exe = work / ("external.exe" if os.name == "nt" else "external.bin")

    if msvc:
        compile_cmd = [*base, "/O2", "/c", source, "/Fo" + str(obj)]
        link_cmd = [base[0], "/nologo", *windows_link_flags(flags), obj, "/Fe" + str(exe)]
    else:
        compile_cmd = [*base, "-O3", "-c", source, "-o", obj]
        link_cmd = [base[0], *flags, obj, "-lm", "-o", exe]

    run(compile_cmd, work)

    if not any(map(math_symbol, symbols(obj, False))):
        raise RuntimeError("Failed to detect an intentional reference to sin in the object")

    if not any(map(math_symbol, relocation_targets(obj))):
        raise RuntimeError("Failed to detect an intentional relocation to sin")

    if not object_only:
        run(link_cmd, work)

        if not any(map(math_symbol, symbols(exe, True))):
            raise RuntimeError("Failed to detect an intentional import of sin in the executable")

    print("External symbol detector passed its negative control", flush=True)


def compile_checks(args, work):
    compiler = Path(args.cxx).stem.lower()
    msvc = compiler in ("cl", "clang-cl")
    poison = work / "poison"
    poison.mkdir()

    for filename in MATH_HEADERS:
        (poison / filename).write_text(f'#error "{filename} cannot be used by CCMath"\n')

    standard = ("/std:c++" if msvc else "-std=c++") + args.std

    # Some clang-cl versions ignore /std:c++23.
    if compiler == "clang-cl" and args.std == "23":
        standard = "/clang:-std=c++23"

    if msvc:
        base = [args.cxx, "/nologo", "/permissive-", "/Zc:__cplusplus", "/EHsc", "/MD", "/bigobj",
                standard, "/I" + str(poison), "/I" + str(HEADERS)]
    else:
        base = [args.cxx, standard, "-I", poison, "-I", HEADERS]

    base.extend(args.flag)
    verify_detector(base, msvc, work, args.flag, args.object_only)

    if "default" in args.profile:
        # Vectorization can introduce library calls even if the scalar code has none.
        obj = work / ("user_loops.obj" if msvc else "user_loops.o")
        report = []

        if args.evidence:
            if compiler == "cl":
                report = ["/Qvec-report:2"]
            elif "clang" in compiler:
                report = [("/clang:" if msvc else "") + f"-Rpass{level}=loop-vectorize"
                          for level in ("", "-missed")]
            elif "g++" in compiler:
                report = ["-fopt-info-vec"]

        rule = (["/O2", "/c", LOOPS, "/Fo" + str(obj)] if msvc
                else ["-O3", "-c", LOOPS, "-o", obj])
        output = run([*base, *report, *rule], work)
        audit_binary(obj, evidence=args.evidence, forbid_cpu_probe=not any(
            "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION" in f for f in args.flag))

        if args.evidence:
            (args.evidence / "user_loops.log").write_text(output, encoding="utf-8")

        if compiler == "cl" and not args.object_only:
            # /GL defers code generation until link time.
            dll = work / "user_loops_ltcg.dll"
            exports = test_source("loop_exports.cpp")
            output = run([*base, *report, "/O2", "/GL", "/c", LOOPS, exports], work)
            output += run(["link", "/nologo", "/dll", "/noentry", "/ltcg", "/opt:ref",
                           "/opt:icf", obj, work / "loop_exports.obj", "vcruntime.lib",
                           "ucrt.lib", "kernel32.lib", "/out:" + str(dll)], work)
            audit_binary(dll, linked=True, evidence=args.evidence)

            if args.evidence:
                (args.evidence / "user_loops_ltcg.log").write_text(output, encoding="utf-8")

        # Separate explicit SIMD from the compiler's own vectorization.
        source = test_source("packed_sqrt.cpp")
        obj = work / ("packed_sqrt.obj" if msvc else "packed_sqrt.o")
        rule = (["/O2", "/DCCMATH_AUDIT_ROOTS", "/c", source, "/Fo" + str(obj)] if msvc
                else ["-O3", "-DCCMATH_AUDIT_ROOTS", "-c", source, "-o", obj])
        output = run([*base, *rule], work)
        match = re.search(r"CCM_ROOTS_(AVX2|SSE2|NEON64|SCALAR)", output)

        if not match:
            raise RuntimeError("Failed to identify the packed root target")

        audit_binary(obj, evidence=args.evidence, root_isa=match[1], forbid_cpu_probe=not any(
            "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION" in f for f in args.flag))
        source = test_source("packed_remainders.cpp")
        obj = work / ("packed_remainders.obj" if msvc else "packed_remainders.o")
        rule = (["/O2", "/c", source, "/Fo" + str(obj)] if msvc
                else ["-O3", "-c", source, "-o", obj])
        run([*base, *rule], work)
        audit_binary(obj, evidence=args.evidence, remainder_isa=match[1], forbid_cpu_probe=not any(
            "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION" in f for f in args.flag))

        if msvc and not args.object_only and match[1] in ("AVX2", "SSE2"):
            source = test_source("invalid.cpp")

            for label, extra in (("traps", []), ("no_traps", ["/DCCM_CONFIG_DISABLE_FENV"])):
                exe = work / (label + ".exe")
                run([*base, "/O2", *extra, source, "/Fe" + str(exe)], work)
                run([exe], work)

            print("Windows invalid-operation and store-order checks passed", flush=True)

    if args.headers or args.all_headers:
        def standalone(header):
            relative = header.relative_to(HEADERS).as_posix()
            source = work / (relative.replace("/", "-") + ".cpp")
            source.write_text(f"#include <{relative}>\n")
            run([*base, "/Zs" if msvc else "-fsyntax-only", source], work)

        headers = sorted(HEADERS.rglob("*.hpp"))
        public = [p for p in headers if not any(v.startswith("__") for v in p.relative_to(HEADERS).parts)]

        with concurrent.futures.ThreadPoolExecutor(max_workers=args.jobs) as pool:
            list(pool.map(standalone, headers if args.all_headers else public))

        if args.all_headers:
            print(f"Standalone compilation passed for {len(headers) - len(public)} internal headers", flush=True)

        # A later namespace declaration can hide an unqualified helper.
        reverse = work / "reverse.cpp"
        reverse.write_text("".join(f"#include <{p.relative_to(HEADERS).as_posix()}>\n"
                                   for p in sorted(public, reverse=True)))
        run([*base, "/Zs" if msvc else "-fsyntax-only", reverse], work)

        first = work / "pow-first.cpp"
        first.write_text("#include <ccmath/math/power/pow.hpp>\n"
                         "#include <ccmath/ccmath.hpp>\n"
                         "static_assert(ccm::cbrt(1.0L) == 1.0L);\n"
                         "static_assert(ccm::hypot(3.0, 4.0) == 5.0);\n")
        run([*base, "/Zs" if msvc else "-fsyntax-only", first], work)
        print(f"Standalone and mixed-order compilation passed for {len(public)} public headers", flush=True)

    profiles = list(args.profile)

    if args.minimal_link:
        # Freestanding builds may still have access to the host floating-point environment.
        profiles.append("minimal")
        isolated = work / "no-fenv"
        isolated.mkdir()

        for filename in ("cfenv", "fenv.h"):
            (isolated / filename).write_text('#error "host fenv unavailable"\n')

    for profile in profiles:
        flags = []

        if profile in ("freestanding", "minimal"):
            flags = ["/DCCM_CONFIG_FREESTANDING"] if msvc else [
                "-DCCM_CONFIG_FREESTANDING", "-ffreestanding", "-fno-exceptions", "-fno-rtti"]

            if profile == "minimal":
                if msvc:
                    flags.extend(["/DCCM_CONFIG_DISABLE_ERRNO", "/DCCM_CONFIG_DISABLE_FENV",
                                  "/I" + str(isolated), "/GR-", "/GS-", "/MT", "/Zl"])
                else:
                    flags.extend(["-DCCM_CONFIG_DISABLE_ERRNO", "-DCCM_CONFIG_DISABLE_FENV", "-I", isolated])
        elif profile == "deterministic" and not msvc:
            flags = ["-DCCM_CONFIG_DETERMINISTIC", "-ffp-contract=off"]
        elif profile not in ("default", "debug"):
            flags = [("/D" if msvc else "-D") + "CCM_CONFIG_" + profile.upper()]

        no_contraction = profile in ("deterministic", "disable_runtime_builtin_fma")

        if no_contraction and compiler == "clang-cl":
            flags.append("/clang:-ffp-contract=off")
        elif profile == "disable_runtime_builtin_fma" and not msvc:
            flags.append("-ffp-contract=off")

        obj = work / (profile + (".obj" if msvc else ".o"))
        exe = work / (profile + (".exe" if os.name == "nt" else ".bin"))

        if msvc:
            options = [f for f in base if f not in ("/MD", "/EHsc")] if profile == "minimal" else base
            compile_cmd = [*options, *flags, "/showIncludes", "/Od" if profile == "debug" else "/O2",
                           "/c", PROBE, "/Fo" + str(obj)]
            link_cmd = [args.cxx, "/nologo", *windows_link_flags(args.flag), obj, "/Fe" + str(exe), "/link", "/OPT:REF"]
        else:
            compile_cmd = [*base, *flags, "-H", "-O0" if profile == "debug" else "-O3", "-c", PROBE, "-o", obj]
            link_cmd = [args.cxx, *args.flag, obj, "-o", exe]

            if profile == "minimal":
                # The C++ driver normally links libm.
                link_cmd.extend(["-nodefaultlibs", "-lgcc", "-lc"])

        trace = run(compile_cmd, work)
        check_include_tree(trace, profile, args.evidence)
        detection = profile == "enable_runtime_cpu_detection" or any(
            "CCM_CONFIG_ENABLE_RUNTIME_CPU_DETECTION" in f for f in args.flag)

        if profile == "disable_runtime_simd" and "CCM_X87_REDUCTIONS" in trace:
            # Some x87 emulators return the right remainder with the wrong quotient bits.
            source = test_source("x87_quotient.cpp")
            quotient = work / "x87_quotient.o"
            run([*base, *flags, "-O3", "-c", source, "-o", quotient], work)
            audit_binary(quotient, evidence=args.evidence, forbid_cpu_probe=not detection)

        unresolved = audit_binary(obj, evidence=args.evidence, no_contraction=no_contraction,
                                  forbid_cpu_probe=not detection)

        if not args.object_only:
            if msvc and profile == "minimal":
                mapfile = work / "minimal.map"
                link_cmd = ["link.exe", "/nologo", "/nodefaultlib", "/entry:main", "/subsystem:console",
                            "/opt:ref", "/map:" + str(mapfile), "/out:" + str(exe), obj,
                            "libvcruntime.lib", "libcmt.lib", "kernel32.lib"]

                if set(unresolved) & {"__ftol3", "__dtol3", "__ltod3", "__ultod3"}:
                    # Win32 resolves _except1 in ftol3.obj before discarding the unused handler.
                    link_cmd.append("ucrt.lib")

            run(link_cmd, work)
            imports = audit_binary(exe, linked=True, evidence=args.evidence)

            if msvc and profile == "minimal":
                if args.evidence:
                    shutil.copyfile(mapfile, args.evidence / mapfile.name)

                if imports:
                    raise RuntimeError(f"Unexpected imports in minimal Windows probe: {imports}")

            run([args.runner, exe] if args.runner else [exe], work)

            if profile == "enable_runtime_cpu_detection":
                # The test driver needs <thread>, which can include system math headers.
                sources = [test_source(f"cpu_features{suffix}.cpp") for suffix in ("", "_other")]

                if msvc:
                    command = [args.cxx, "/nologo", "/MD", "/EHsc", standard, "/O2",
                               "/I" + str(HEADERS), *args.flag, *flags, *sources, "/Fe" + str(exe)]
                else:
                    command = [args.cxx, standard, "-O3", "-I", HEADERS, "-pthread",
                               *args.flag, *flags, *sources, "-o", exe]

                run(command, work)
                print(run([args.runner, exe] if args.runner else [exe], work).strip())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cxx", default=os.getenv("CXX", "cl" if os.name == "nt" else "c++"))
    parser.add_argument("--std", default="17")
    parser.add_argument("--flag", action="append", default=[])
    parser.add_argument("--headers", action="store_true", help="Compile each public header alone")
    parser.add_argument("--all-headers", action="store_true", help="Extend --headers to compile private headers alone too")
    parser.add_argument("--runner", help="Run cross-compiled executables with this emulator")
    parser.add_argument("--public-index", type=Path, help="Check name coverage against Doxygen index.xml")
    parser.add_argument("--evidence", type=Path, help="Save disassembly, symbol, relocation and import listings")
    parser.add_argument("--source-only", action="store_true", help="Audit C++ headers and examples with Tree-sitter instead of building")
    parser.add_argument("--minimal-link", action="store_true",
                        help="Also test freestanding without fenv, errno or math imports (GNU/Linux or Windows)")
    parser.add_argument("--object-only", action="store_true", help="Skip linking and running for cross-compilers")
    parser.add_argument("--profile", nargs="+", default=["default", "freestanding"],
                        choices=["default", "enable_runtime_cpu_detection", "freestanding", "debug", "deterministic", "disable_runtime_simd",
                                 "disable_errno", "disable_fenv", "disable_inline_asm", "disable_runtime_builtin_fma"])
    parser.add_argument("--jobs", type=int, default=2)
    args = parser.parse_args()

    if args.runner and (args.object_only or args.source_only):
        parser.error("--runner needs executable tests")

    windows = os.name == "nt" and Path(args.cxx).stem.lower() in ("cl", "clang-cl")

    if args.minimal_link and (args.object_only or args.source_only or "freestanding" not in args.profile
                              or not (windows or sys.platform.startswith("linux"))):
        parser.error("--minimal-link needs a freestanding executable on Linux or Windows with cl or clang-cl")

    check_binary_patterns()

    if args.source_only:
        check_sources()

    if args.public_index:
        check_public_index(args.public_index)

    if not args.source_only:
        with tempfile.TemporaryDirectory(prefix="ccmath-check-") as directory:
            compile_checks(args, Path(directory).resolve())


if __name__ == "__main__":
    main()
