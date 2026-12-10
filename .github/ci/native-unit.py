import argparse
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

from gtest_failures import assertion_signatures
from native_cmake import executable_path, reply, request_codemodel, test_executables, test_pattern, unbuilt_tests


MODE_OPTIONS = {
    "default": [],
    "deterministic": ["CCMATH_ENABLE_DETERMINISTIC=ON"],
    "scalar": ["CCMATH_DISABLE_RUNTIME_SIMD=ON"],
    "lowest": ["CCMATH_SIMD_PREFER=LOWEST"],
    "highest": ["CCMATH_SIMD_PREFER=HIGHEST"],
    "no-fenv": ["CCMATH_DISABLE_FENV=ON"],
    "no-errno": ["CCMATH_DISABLE_ERRNO=ON"],
    "strict-powl": ["CCMATH_DISABLE_REDUCED_PRECISION_POWL=ON"],
    "generic-msvc": ["CCMATH_DISABLE_SYSTEM_MATH=ON"],
    "zc-cmath": ["CCMATH_ENABLE_MSVC_ZC_CMATH=ON"],
}

MODE_DEFINITIONS = {
    "deterministic": "CCM_CONFIG_DETERMINISTIC",
    "no-fenv": "CCM_CONFIG_DISABLE_FENV",
    "no-errno": "CCM_CONFIG_DISABLE_ERRNO",
    "strict-powl": "CCM_CONFIG_DISABLE_REDUCED_PRECISION_POWL",
    "generic-msvc": "CCM_CONFIG_DISABLE_SYSTEM_MATH",
    "zc-cmath": "CCM_CONFIG_MSVC_ZC_CMATH",
}

SIMPLE_SUITES = {
    "ccmath-simple-basic", "ccmath-simple-compare", "ccmath-simple-exponential",
    "ccmath-simple-fmanip", "ccmath-simple-nearest", "ccmath-simple-power",
    "ccmath-simple-trigonometric", "ccmath-simple-ext", "ccmath-simple-internal-types",
    "ccmath-simple-internal-support", "ccmath-simple-constexpr-fmaf-upward",
    "ccmath-simple-abs-nonstandard-extensions", "ccmath-simple-math-constexpr",
    "ccmath-simple-ext-constexpr", "ccmath-simple-system-math-coexistence", "ccmath-simple-misc",
    "asmlab-powf-impl-bench-wiring", "asmlab-golden-quick-wiring", "asmlab-golden-quick",
}

DETERMINISTIC_CASES = {
    "DoubleRuntimeMatchesGenericKernel", "FloatRuntimeMatchesGenericKernel",
    "LongDoubleDelegatesToDouble", "CompileTimeUsesGenericKernel",
}


def execute(command, check=True, **kwargs):
    print("+", subprocess.list2cmdline([str(arg) for arg in command]), flush=True)
    return subprocess.run(command, check=check, **kwargs)


def verify_build(build, target, expected_id, standard, mode):
    toolchains = reply(build, "toolchains-v1")["toolchains"]
    compiler = next(t["compiler"] for t in toolchains if t["language"] == "CXX")
    print("CMake compiler", compiler, flush=True)
    if compiler["id"] != expected_id:
        raise ValueError(f"Expected {expected_id}, found {compiler['id']}")

    groups = [group for group in target["compileGroups"] if group["language"] == "CXX"]
    if not groups:
        raise ValueError("Power tests have no C++ compile group")

    for group in groups:
        definitions = {d["define"].split("=")[0] for d in group["defines"]}
        flags = " ".join(f["fragment"] for f in group["compileCommandFragments"])
        print("Power test compile group", group.get("languageStandard"), sorted(definitions), flags, flush=True)
        if group["languageStandard"]["standard"] != standard:
            raise ValueError(f"Expected C++{standard} for power tests")

        required = MODE_DEFINITIONS.get(mode)
        if required and required not in definitions:
            raise ValueError(f"Missing mode definition {required}")

        if mode in ("scalar", "deterministic") and "CCM_CONFIG_USE_RT_SIMD" in definitions:
            raise ValueError("Runtime SIMD enabled in scalar configuration")

        if mode == "deterministic" and expected_id != "MSVC" and "-ffp-contract=off" not in flags:
            raise ValueError("Deterministic mode lost its FP contraction option")

        if mode in ("lowest", "highest"):
            expected_isa = "-march=x86-64" if mode == "lowest" else "-march=x86-64-v3"
            selected_isa = [flag for flag in flags.split() if flag.startswith("-march=")]
            if selected_isa[-1:] != [expected_isa]:
                raise ValueError(f"Expected {expected_isa} for {mode}, found {selected_isa}")

        if mode == "zc-cmath" and "/Zc:cmath" not in flags:
            raise ValueError("MSVC did not enable /Zc:cmath")


def verify_simple_suites(report, required):
    cases = ET.parse(report).findall(".//testcase")
    names = {case.attrib["name"] for case in cases}
    skipped = {
        case.attrib["name"] for case in cases
        if case.get("status") not in {"run", "fail"} or case.find("skipped") is not None
    }
    missing = required - names
    if missing or skipped:
        raise ValueError(f"Simple CTest suites missing: {sorted(missing)}, skipped: {sorted(skipped)}")


def write_assertion_report(destination, ctest_report, targets, reports):
    signatures = []
    ctest = ET.parse(ctest_report).getroot()
    failed_suites = 0
    for suite in ctest.iter("testcase"):
        if suite.get("status") == "run" and suite.find("failure") is None and suite.find("error") is None:
            continue

        name = suite.attrib["name"]
        failure = suite.find("failure")
        if (name not in targets or suite.get("status") != "fail" or suite.find("error") is not None
                or failure is None or failure.get("message") != "Failed"):
            return

        signatures.extend(assertion_signatures(name, reports / f"{name}.xml"))
        failed_suites += 1

    if signatures and ctest.get("failures") == str(failed_suites) and ctest.get("errors", "0") == "0":
        Path(destination).write_text(json.dumps(sorted(signatures)), encoding="utf-8")


def allowed_power_skips(digits, mode, msvc):
    skips = {}

    def allow(suite, reason, *cases):
        skips.update({(suite, case): reason for case in cases})

    if digits != 64:
        reason = "x87 80-bit long double required"
        allow("PowlLd80BoundedInt", reason, "SmallPositiveIntegerExponents", "NegativeIntegerExponents",
              "LargeRepresentableIntegerExponent", "OverflowAndUnderflowSamples", "SignedZeroResults")
        allow("PowlLd80GeneralFinite", reason, "NearOneAndPowerOfTwo", "AdjacentToOne", "NearOneRoundsToMinSubnormal",
              "ModerateExponentRange", "LargeAndSmallMagnitude", "RandomFinitePositiveBase")
        allow("PowlLd80IntegerClass", reason, "ParityThresholdsAroundTwoTo62ThroughTwoTo65", "HalfIntegersAreNonInteger",
              "NegativeBaseParityMatchesStdPow", "NonIntegerNegativeBaseIsDomainError")
        allow("PowlLd80SpecialCases", reason, "IdentityAndNaNRules", "ZeroBaseAndPoleBehavior",
              "InfiniteBaseAndExponent", "NegativeBaseIntegerParity")

    if digits != 53:
        allow("PowlLd64Alias", "long double is not double-shaped on this platform", "SelectsDoubleShapedPath",
              "PublicPowlMatchesGenPath")
        allow("PowlFallbackPolicy", "double-shaped long double required", "Ld64AliasIsNotReducedPrecision")

    if digits != 113:
        allow("PowlUnsupportedTier", "binary128 or unknown long double required", "DetectsBinary128OrUnknown",
              "PolicySelectsFallbackOrUnsupported")

    if mode != "deterministic":
        allow("PowDeterministic", "CCMATH_ENABLE_DETERMINISTIC is OFF; deterministic guarantees are not in effect.",
              "DisabledWithoutFlag")

    if msvc:
        allow("CcmathPowerTests", "fenv exception flags are not reliable under MSVC", "PowZeroPoleRaisesDivByZero",
              "PowNegBaseNonIntExpRaisesInvalid")

    return skips


def verify_google_test(executable, target, reports, allowed_skips):
    name = target["name"]
    registered = reports / "registered" / f"{name}.xml"
    subprocess.run([executable, "--gtest_list_tests", "--gtest_filter=*", f"--gtest_output=xml:{registered}"],
                   stdout=subprocess.DEVNULL, check=True)

    report = reports / f"{executable.stem if os.name == 'nt' else executable.name}.xml"
    if not registered.is_file():
        graph = target["backtraceGraph"]
        call = graph["nodes"][target["backtrace"]].get("parent")
        if call is not None and "command" in graph["nodes"][call]:
            registration = graph["commands"][graph["nodes"][call]["command"]]
            if registration == "ccmath_add_command_gtest" and not report.exists():
                return
        raise ValueError(f"{name} did not produce its GoogleTest case inventory")

    if not report.is_file():
        raise ValueError(f"{name} did not produce a GoogleTest execution report")

    verify_google_test_cases(name, ET.parse(registered).getroot(), ET.parse(report).getroot(), allowed_skips)


def verify_google_test_cases(name, registered, report, allowed_skips):
    inventory = [(suite.attrib["name"], case.attrib["name"]) for suite in registered for case in suite.findall("testcase")]
    expected = set(inventory)
    if len(expected) != len(inventory):
        raise ValueError(f"{name} registered duplicate GoogleTest cases")

    observed = set()
    completed = 0
    for case in report.iter("testcase"):
        identity = (case.attrib["classname"], case.attrib["name"])
        if identity in observed:
            raise ValueError(f"{name} reported duplicate GoogleTest case {identity}")

        observed.add(identity)
        state = case.get("status"), case.get("result")
        skipped = case.findall("skipped")
        if state == ("run", "completed") and not skipped and case.find("error") is None:
            completed += 1
            continue

        if (state == ("notrun", "suppressed") and not len(case) and name == "ccmath-simple-power"
                and identity == ("CcmathPowerUlpTests", "DISABLED_PowGenFloatExhaustiveMantissa")):
            continue

        if state == ("run", "skipped") and len(skipped) == 1 and len(case) == 1:
            reason = skipped[0].get("message", "").splitlines()[1:]
            if name == "ccmath-simple-power" and identity in allowed_skips and reason == [allowed_skips[identity]]:
                continue

        raise ValueError(f"{name} did not complete GoogleTest case {'.'.join(identity)}: {state}")

    if observed != expected:
        raise ValueError(f"{name} GoogleTest inventory differs: missing {sorted(expected - observed)}, "
                         f"unexpected {sorted(observed - expected)}")

    if not completed:
        raise ValueError(f"{name} completed zero GoogleTest cases")


def verify_cases(directory, suite, expected):
    executed = set()
    for report in directory.glob("*.xml"):
        for case in ET.parse(report).iter("testcase"):
            if case.get("classname") == suite and case.get("result") == "completed":
                executed.add(case.attrib["name"])

    if not expected.issubset(executed):
        raise ValueError(f"{suite} did not execute {sorted(expected - executed)}")


def long_double_digits(system, arch, family):
    if system == "Linux" and arch == "arm64":
        return 113

    if (system == "Windows" and family != "GNU") or (system == "Darwin" and arch == "arm64"):
        return 53

    return 64


def verify_long_double(build, digits):
    log = (build / "Testing/Temporary/LastTest.log").read_text(errors="replace")
    expected = f"long double format: digits={digits} "
    for line in log.splitlines():
        if line.startswith(expected):
            print(line, flush=True)
            return

    raise ValueError(f"The power tests did not report the expected {digits}-bit long double significand")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler")
    parser.add_argument("family")
    parser.add_argument("arch", choices=["arm64", "x64"])
    parser.add_argument("standard")
    parser.add_argument("profile", choices=["Debug", "Release"])
    parser.add_argument("mode", choices=MODE_OPTIONS)
    parser.add_argument("--build-dir", type=Path, default=Path("build-native"))
    args = parser.parse_args()
    host = platform.machine().lower()
    arch = {"amd64": "x64", "x86_64": "x64", "arm64": "arm64", "aarch64": "arm64"}.get(host)
    if arch != args.arch:
        raise ValueError(f"Expected a native {args.arch} runner, found {host}")

    build = args.build_dir.resolve()
    request_codemodel(build)

    configure = ["cmake", "-S", ".", "-B", build]
    if args.compiler in ("cl", "clang-cl"):
        vs2026 = arch == "arm64" or args.mode == "zc-cmath"
        generator = "Visual Studio 18 2026" if vs2026 else "Visual Studio 17 2022"
        configure += ["-G", generator, "-A", "ARM64" if arch == "arm64" else "x64"]
        if args.compiler == "clang-cl":
            configure += ["-T", "ClangCL"]
    else:
        driver = shutil.which(args.compiler)
        if not driver:
            raise ValueError(f"Compiler {args.compiler} is absent from PATH")

        execute([driver, "--version"])
        configure += ["-G", "Ninja", f"-DCMAKE_CXX_COMPILER={driver}", f"-DCMAKE_BUILD_TYPE={args.profile}"]
        if os.environ.get("NATIVE_LIBCXX") == "true":
            configure += ["-DCMAKE_CXX_FLAGS=-stdlib=libc++"]

    configure += [
        f"-DCMAKE_CXX_STANDARD={args.standard}", "-DCMAKE_CXX_STANDARD_REQUIRED=ON",
        f"-DCCMATH_DESIRED_CXX_STANDARD=cxx_std_{args.standard}", "-DCCMATH_BUILD_EXAMPLES=OFF",
        "-DCCMATH_BUILD_TESTS=ON", "-DCCMATH_BUILD_SIMPLE_TESTS=ON",
        "-DCCMATH_ENABLE_AGGRESSIVE_WARNINGS=ON", "-DCCMATH_ENABLE_WARNINGS_AS_ERRORS=ON",
    ]
    configure.extend(f"-D{option}" for option in MODE_OPTIONS[args.mode])
    execute(configure)
    targets = test_executables(build, args.profile, "ccmath-simple-")
    reports = Path(tempfile.mkdtemp(prefix="test-reports-", dir=build))
    (reports / "registered").mkdir()
    failures = []

    def check(function, *arguments):
        try:
            function(*arguments)
        except (ValueError, OSError, ET.ParseError, subprocess.CalledProcessError) as error:
            failures.append(str(error))

    if "ccmath-simple-power" in targets:
        verify_build(build, targets["ccmath-simple-power"], args.family, args.standard, args.mode)
    else:
        failures.append("Power test target missing from the CMake build")

    failed_targets = set()
    build_targets = ["cmake", "--build", build, "--config", args.profile, "--parallel", "4", "--target"]
    keep_going = [] if args.compiler in ("cl", "clang-cl") else ["--", "-k0"]
    batch = execute([*build_targets, *targets, *keep_going], check=False)
    if batch.returncode:
        failures.append(f"Unit build exited {batch.returncode}")
        for name in targets:
            outcome = execute([*build_targets, name], check=False)
            if outcome.returncode:
                failed_targets.add(name)
                failures.append(f"Failed to build {name} (exit {outcome.returncode})")

    test = ["ctest", "--test-dir", build, "-C", args.profile, "--output-on-failure", "--no-tests=error", "-L", "simple"]
    if failed_targets:
        registered = json.loads(execute([*test, "--show-only=json-v1"], stdout=subprocess.PIPE).stdout)["tests"]
        excluded = unbuilt_tests(registered, targets, failed_targets)
        print("Skipping CTest registrations for unbuilt targets:", ", ".join(sorted(excluded)), flush=True)
        test += ["-E", test_pattern(excluded)]
        selected = json.loads(execute([*test, "--show-only=json-v1"], stdout=subprocess.PIPE).stdout)["tests"]
        if any(case["name"] in excluded for case in selected):
            raise ValueError("CTest did not exclude unbuilt targets")

    ctest_report = reports / "ctest.xml"
    outcome = execute([*test, "--output-junit", ctest_report], check=False,
                      env={**os.environ, "GTEST_OUTPUT": f"xml:{reports}{os.sep}"})
    check(verify_simple_suites, ctest_report, SIMPLE_SUITES | targets.keys())

    system = platform.system()
    digits = long_double_digits(system, arch, args.family)
    skips = allowed_power_skips(digits, args.mode, system == "Windows" and args.family == "MSVC")
    for name, target in targets.items():
        if name not in failed_targets:
            check(verify_google_test, executable_path(build, target), target, reports, skips)

    if "ccmath-simple-power" in targets and "ccmath-simple-power" not in failed_targets:
        check(verify_long_double, build, digits)
    else:
        failures.append("Cannot verify the long double ABI without the power test executable")

    if args.mode == "deterministic":
        check(verify_cases, reports, "PowDeterministic", DETERMINISTIC_CASES)

    if args.mode == "strict-powl" or (arch == "arm64" and platform.system() == "Linux" and args.mode == "default"):
        check(verify_cases, reports, "PowlUnsupportedTier", {"DetectsBinary128OrUnknown", "PolicySelectsFallbackOrUnsupported"})

    destination = os.environ.get("CI_FAILURE_REPORT")
    if destination and Path(destination).is_absolute() and outcome.returncode == 8 and not failures:
        check(write_assertion_report, destination, ctest_report, targets, reports)

    check(outcome.check_returncode)
    if failures:
        raise SystemExit("\n".join(failures))


if __name__ == "__main__":
    main()
