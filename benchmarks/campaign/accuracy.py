import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
from tempfile import TemporaryDirectory

import gmpy2

from accuracy_math import evaluate_with
from accuracy_types import BinaryFormat, FORMATS, IntegerFormat, wire_format
from public_api import NATIVE_LIBRARIES, check_math_scope, expected_coverage, reference_signatures, timing_libraries

ARITY = {"pow": 2, "add": 2, "abs": 1, "fdim": 2, "fma": 3, "sqrt": 1, "trunc": 1}
POW_WORKLOADS = {"ordinary", "large_exponents", "wide_range", "integer_exponents", "fixed_3", "fixed_7",
                 "accuracy_edges", "fixed_3_edges", "fixed_7_edges"}


def operation_for(workload, variant):
    if variant.endswith("_control"):
        if variant == "add_control" and workload in POW_WORKLOADS:
            return "add"

        raise ValueError(f"unknown control operation: {workload}/{variant}")

    if workload in POW_WORKLOADS:
        return "pow"

    function, _, scope = workload.rpartition("_")

    if function in ARITY and scope in {"ordinary", "edges"}:
        return function

    raise ValueError(f"no MPFR reference for workload {workload!r}")


def typed_reference(operation, planes, inputs, outputs, constants):
    arithmetic = next((fmt for fmt in [*outputs, *inputs] if isinstance(fmt, BinaryFormat)), FORMATS["f64"])
    channels = [[] for _ in outputs]
    flags = Counter()
    integer_ops = {"abs": abs, "fmax": max, "fmin": min, "fma": lambda x, y, z: x * y + z}

    with arithmetic.context() as ctx:
        if operation in integer_ops and all(isinstance(fmt, IntegerFormat) for fmt in [*inputs, *outputs]):
            evaluate = integer_ops[operation]
        else:
            evaluate = evaluate_with(operation, ctx, arithmetic, constants)

        for words in zip(*planes, strict=True):
            args = []

            for fmt, word in zip(inputs, words, strict=True):
                value = fmt.value(word)

                if isinstance(fmt, BinaryFormat):
                    if fmt.category(word) == "nan":
                        value = gmpy2.copy_sign(gmpy2.nan(), gmpy2.mpfr(-1 if word & fmt.sign else 1))
                    elif not isinstance(value, gmpy2.mpfr):
                        if fmt == arithmetic:
                            value = gmpy2.mpfr(value)
                        else:
                            with fmt.context():
                                value = gmpy2.mpfr(value)

                args.append(value)

            ctx.clear_flags()
            values = evaluate(*args)

            if not isinstance(values, tuple):
                values = (values,)

            flags["overflow"] += int(ctx.overflow)
            flags["inexact_underflow"] += int(ctx.underflow and ctx.inexact)
            flags["division_by_zero"] += int(ctx.divzero)

            for channel, fmt, value in zip(channels, outputs, values, strict=True):
                if value is not None and isinstance(fmt, IntegerFormat) and isinstance(value, gmpy2.mpfr):
                    lower = -(1 << (fmt.size * 8 - 1)) if fmt.signed else 0
                    upper = (1 << (fmt.size * 8 - fmt.signed)) - 1

                    if not value.is_finite() or not lower <= value <= upper:
                        value = None

                channel.append(None if value is None else fmt.bits(value))

    return channels, dict(flags)


def reference_values(fmt, operation, planes):
    channels, flags = typed_reference(operation, planes, [fmt] * len(planes), [fmt], {})

    return channels[0], flags


def reference_description(operation, inputs, outputs):
    if operation in {"abs", "fmax", "fmin", "fma"} and all(isinstance(fmt, IntegerFormat) for fmt in [*inputs, *outputs]):
        return "Exact integer arithmetic"

    if operation == "lerp":
        return "Exact affine expression rounded to the output type"

    if operation == "hypot3":
        return "Exactly accumulated sum of squares with a target-rounded MPFR square root"

    if operation == "logaddexp":
        return "MPFR bounds that round to the same value in the target format"

    if operation == "remquo":
        return "MPFR remainder and signed low three bits of the exact nearest-even quotient"

    if operation == "nan":
        return "NaN classification"

    if operation == "fpclassify" or operation.startswith("is") or operation == "signbit":
        return "Exact classification or comparison of input values"

    return "MPFR evaluated in the target format"


def summarize(fmt, expected, observed, planes, indices, inputs=None, quotient=False, mismatch_indices=None,
              optional_zero_sign=()):
    classes = Counter()
    reference_classes = Counter()
    ulps = Counter()
    class_changes = Counter()
    signed_zero = permitted_zero = exact = integer_mismatches = unspecified = 0
    first_class = first_zero = worst = first_integer = first_noncanonical = None
    maximum = -1

    def detail(index, reference, actual):
        return {
            "index": index, "input_bits": [f.hex(p[index]) for f, p in zip(inputs or [fmt] * len(planes), planes, strict=True)],
            "expected_bits": fmt.hex(reference), "observed_bits": fmt.hex(actual),
        }

    for index in indices:
        reference, actual = expected[index], observed[index]

        if reference is None:
            unspecified += 1
            continue

        if isinstance(fmt, IntegerFormat):
            matches = actual == reference

            if quotient:
                matches = abs(actual) % 8 == abs(reference) % 8 and (actual == 0 or actual * reference > 0)

            if matches:
                exact += 1
            else:
                integer_mismatches += 1

                if first_integer is None:
                    first_integer = {**detail(index, reference, actual), "expected_integer": reference,
                                     "observed_integer": actual}

                if mismatch_indices is not None:
                    mismatch_indices.add(index)

            continue

        wanted, got = fmt.category(reference), fmt.category(actual)
        reference_classes[wanted] += 1
        classes[got] += 1

        if wanted == got == "zero" and actual != reference and index in optional_zero_sign:
            permitted_zero += 1
            exact += 1
            ulps["0"] += 1
            maximum = max(maximum, 0)
            continue

        if mismatch_indices is not None and reference != actual and not wanted == got == "nan":
            mismatch_indices.add(index)

        if wanted != got:
            class_changes[f"{wanted} to {got}"] += 1

            if first_class is None:
                first_class = detail(index, reference, actual)

            if got == "noncanonical" and first_noncanonical is None:
                first_noncanonical = detail(index, reference, actual)

            continue

        if wanted == "zero" and actual != reference:
            signed_zero += 1

            if first_zero is None:
                first_zero = detail(index, reference, actual)

            continue

        if wanted == "nan" or actual == reference:
            exact += 1

        if wanted in {"normal", "subnormal", "zero"}:
            distance = abs(fmt.rank(reference) - fmt.rank(actual))

            if distance <= 4:
                band = str(distance)
            elif distance <= 16:
                band = "5-16"
            else:
                band = ">16"

            ulps[band] += 1

            if distance > maximum:
                maximum = distance

                if distance:
                    worst = detail(index, reference, actual)

    return {
        "count": len(indices), "exact": exact, "unspecified": unspecified, "integer_mismatches": integer_mismatches,
        "first_integer_mismatch": first_integer, "classification_mismatches": sum(class_changes.values()),
        "signed_zero_mismatches": signed_zero, "permitted_zero_sign_differences": permitted_zero,
        "finite_count": sum(ulps.values()),
        "max_ulp": maximum if maximum >= 0 else None, "ulp_histogram": dict(ulps),
        "reference_classes": dict(reference_classes), "observed_classes": dict(classes),
        "classification_changes": dict(class_changes), "worst_finite": worst,
        "first_class_mismatch": first_class, "first_signed_zero_mismatch": first_zero,
        "first_noncanonical_output": first_noncanonical,
    }


def optional_zero_signs(operation, inputs, planes, count):
    if operation == "lerp":
        return range(count)

    if operation in {"fmin", "fmax"} and all(isinstance(fmt, BinaryFormat) for fmt in inputs):
        return {i for i, (x, y) in enumerate(zip(*planes, strict=True))
                if inputs[0].category(x) == inputs[1].category(y) == "zero"
                and bool(x & inputs[0].sign) != bool(y & inputs[1].sign)}

    return ()


def pow_providers(cases, libraries):
    providers = {}

    for case in cases:
        variant = case["variant"]

        if not libraries and variant not in {"ccmath_public", "ccmath_generic"}:
            raise ValueError(f"Unexpected {variant} in a CCMath-only pow campaign")

        library = "gcem" if variant == "gcem_integer" else variant

        if library in ("mpfr", *NATIVE_LIBRARIES, "boost_math", "gcem") and library not in libraries:
            raise ValueError(f"Undeclared {variant} pow timing provider")

        if library in libraries:
            symbol, owner = case.get("source_symbol"), case.get("source_library")

            if not all(isinstance(v, str) and v.strip() for v in (symbol, owner)):
                raise ValueError(f"Missing {variant} pow timing provider library or symbol")

            providers[case["precision"], case["workload"], variant] = {"function": symbol, "library": owner}

    return providers


def read_planes(directory, name, formats, length, checksums):
    if Path(name).name != name or name not in checksums:
        raise ValueError(f"unknown validation file {name}")

    contents = (directory / name).read_bytes()
    digest = hashlib.sha256(contents).hexdigest()

    if digest != checksums[name]:
        raise ValueError(f"checksum mismatch in {name}")

    if len(contents) != length * sum(fmt.size for fmt in formats):
        raise ValueError(f"wrong byte count in {name}")

    planes = []
    start = 0

    for fmt in formats:
        end = start + fmt.size * length
        planes.append(fmt.words(contents[start:end]))
        start = end

    return planes, digest


def read_frozen(campaign, name, expected_hash):
    content = (campaign / name).read_bytes()

    if hashlib.sha256(content).hexdigest() != expected_hash:
        raise ValueError(f"{name} differs from the timing plan")

    return json.loads(content)


def edge_categories(directory, dataset, source):
    filename = dataset["categories"]

    if Path(filename).name != filename or filename != source["categories_file"]:
        raise ValueError(f"wrong edge category file: {filename}")

    contents = (directory / filename).read_bytes()

    if hashlib.sha256(contents).hexdigest() != source["categories_sha256"]:
        raise ValueError(f"wrong edge category checksum: {filename}")

    labels = contents.decode("utf-8").splitlines()

    if len(labels) != dataset["count"] or Counter(labels) != source["category_counts"]:
        raise ValueError(f"edge categories differ from the corpus: {filename}")

    indices = {}

    for index, label in enumerate(labels):
        indices.setdefault(label, []).append(index)

    return indices


def validate(directory):
    campaign = directory.parent
    plan_bytes = (campaign / "plan.json").read_bytes()
    plan = json.loads(plan_bytes)
    model = read_frozen(campaign, "model.json", plan["model_sha256"])
    hashes = read_frozen(campaign, "validation-manifest.json", plan["validation_manifest_sha256"])
    corpus = read_frozen(campaign, "corpus.json", plan["corpus_manifest_sha256"])
    manifest = read_frozen(directory, "manifest.json", hashes["dump_manifest_sha256"])

    if hashes["binary_sha256"] != plan["binary_sha256"]:
        raise ValueError("validation and timing used different binaries")

    for records in (model["cases"], corpus["datasets"], manifest["datasets"]):
        check_math_scope(records)

    for key in ("long_double", "wire_bytes", "fp_constants", "tokens"):
        if manifest.get(key) != corpus.get(key) or manifest.get(key) != model.get(key):
            raise ValueError(f"validation and registration disagree on {key}")

    source = {(d["precision"], d["profile"]): d for d in corpus["datasets"]}
    expected = expected_coverage(model["cases"])
    libraries = timing_libraries(model)
    power_suite = all(case["workload"] in POW_WORKLOADS for case in model["cases"])
    signatures = None if power_suite else reference_signatures(model["cases"], libraries)
    power_providers = pow_providers(model["cases"], libraries) if power_suite and libraries is not None else {}
    derived_edges = {"fixed_3_edges", "fixed_7_edges"}

    if set(source) != {key for key in expected if key[1] not in derived_edges}:
        raise ValueError("benchmark registry differs from the source corpus inventory")

    if manifest["rounding"] != "nearest" or manifest["ftz"] is True or manifest["daz"] is True:
        raise ValueError("validation requires round-to-nearest with gradual underflow")

    rows = []
    seen_inputs = set()
    seen_outputs = set()
    general_bases = {}
    fixed_bases = {}

    for dataset in manifest["datasets"]:
        precision, workload = dataset["precision"], dataset["workload"]
        variants = expected.pop((precision, workload), None)

        if set(dataset["outputs"]) != variants:
            raise ValueError(f"incomplete, duplicate, or unexpected dataset: {precision}/{workload}")

        edge = workload.endswith("_edges")
        count = dataset["count"]

        if dataset["scope"] != ("edge" if edge else "timed") or count < 1 or (not edge and count != 4096):
            raise ValueError(f"wrong scope or count: {precision}/{workload}")

        if signatures is not None:
            profile = workload.removesuffix("_edges") + "_ordinary" if edge else workload
            signature = signatures[precision, profile]

            for field in ("operation", "input_types", "output_types", "channels"):
                if dataset.get(field) != signature[field]:
                    raise ValueError(f"{field} differs from the registered signature: {precision}/{workload}")

        if "operation" in dataset:
            operations = dict.fromkeys(variants, dataset["operation"])
            input_types = dataset["input_types"]
            output_types = dataset["output_types"]
        else:
            operations = {variant: operation_for(workload, variant) for variant in variants}
            arity, = {ARITY[op] for op in operations.values()}
            input_types = [precision] * arity
            output_types = [precision]

        inputs = [wire_format(name, model) for name in input_types]
        outputs = [wire_format(name, model) for name in output_types]
        channel_names = dataset.get("channels", ["value"])
        name = dataset["inputs"]
        planes, input_hash = read_planes(directory, name, inputs, count, hashes["inputs"])

        if name in seen_inputs:
            raise ValueError(f"reused input file {name}")

        seen_inputs.add(name)

        if workload in derived_edges:
            fixed_bases[precision, workload] = planes[0]
        else:
            entry = source[precision, workload]

            if entry["n"] != count or entry["binary_sha256"] != input_hash:
                raise ValueError(f"inputs differ from the source corpus: {precision}/{workload}")

            for field in ("operation", "input_types", "output_types", "channels"):
                if dataset.get(field) != entry.get(field):
                    raise ValueError(f"{field} differs from the source corpus: {precision}/{workload}")

        if workload == "accuracy_edges":
            general_bases[precision] = tuple(dict.fromkeys(planes[0]))

        if workload.startswith(("fixed_3", "fixed_7")):
            power = inputs[1].bits(int(workload.split("_")[1]))

            if any(bits != power for bits in planes[1]):
                raise ValueError(f"fixed exponent disagrees with corpus: {precision}/{workload}")

        categories = edge_categories(directory, dataset, source[precision, workload]) if workload == "accuracy_edges" else {}
        references = {}

        for variant, filename in sorted(dataset["outputs"].items()):
            operation = operations[variant]

            if signatures is not None and variant != "ccmath_public":
                provider = signature["references"][variant]
            else:
                profile = "ordinary" if workload == "accuracy_edges" else workload.removesuffix("_edges")
                provider = power_providers.get((precision, profile, variant), {})

            constants = model.get("fp_constants", {}) | provider.get("fp_constants", {})

            if not all(type(value) is int for value in constants.values()):
                raise ValueError(f"Invalid floating-point constants for {variant}")

            if operation == "fpclassify":
                codes = ("FP_NAN", "FP_INFINITE", "FP_ZERO", "FP_SUBNORMAL", "FP_NORMAL")

                if not all(key in constants for key in codes) or len({constants[key] for key in codes}) != len(codes):
                    raise ValueError(f"Invalid classification constants for {variant}")

            cache_key = operation, tuple(sorted(constants.items()))

            if cache_key not in references:
                references[cache_key] = typed_reference(operation, planes, inputs, outputs, constants)

            reference_channels, reference_flags = references[cache_key]
            filenames = dataset["output_planes"][variant] if "output_planes" in dataset else [filename]

            if not filenames or filenames[0] != filename:
                raise ValueError(f"wrong primary output for {variant}")

            mismatches = set()
            channels = []
            by_category = {}
            optional_zero_sign = optional_zero_signs(operation, inputs, planes, count)

            for i, (channel, wire, fmt, file, reference) in enumerate(zip(
                    channel_names, output_types, outputs, filenames, reference_channels, strict=True)):
                (observed,), output_hash = read_planes(directory, file, [fmt], count, hashes["outputs"])

                if file in seen_outputs:
                    raise ValueError(f"reused kernel output file {file}")

                seen_outputs.add(file)
                metrics = summarize(fmt, reference, observed, planes, range(count), inputs,
                                    quotient=operation == "remquo" and i == 1, mismatch_indices=mismatches,
                                    optional_zero_sign=optional_zero_sign)
                channels.append({"name": channel, "type": wire, "file": file, "sha256": output_hash, **metrics})

                if i == 0:
                    primary = metrics
                    by_category = {label: summarize(fmt, reference, observed, planes, indices, inputs)
                                   for label, indices in categories.items()}

            unreferenced = sum(all(value is None for value in sample) for sample in zip(*reference_channels, strict=True))
            row = {
                "precision": precision, "workload": workload, "scope": dataset["scope"],
                "variant": variant, "operation": operation, "input_sha256": input_hash,
                "output_sha256": channels[0]["sha256"], "reference_flags": reference_flags,
                "reference_kind": reference_description(operation, inputs, outputs),
                "by_category": by_category, "channels": channels, "output_mismatches": len(mismatches),
                "all_outputs_exact": count - unreferenced - len(mismatches), "without_reference": unreferenced, **primary,
            }

            if provider:
                row.update(source_symbol=provider["function"], source_library=provider["library"])

                if "fp_constants" in provider:
                    row["fp_constants"] = provider["fp_constants"]

            rows.append(row)

    if expected or seen_inputs != set(hashes["inputs"]) or seen_outputs != set(hashes["outputs"]):
        raise ValueError(f"incomplete validation inventory; missing datasets: {sorted(expected)}")

    for (precision, workload), bases in fixed_bases.items():
        if bases != general_bases[precision]:
            raise ValueError(f"{precision}/{workload}: expected unique base bits from the general edge corpus")

    contexts = {}

    for name, fmt in FORMATS.items():
        ctx = fmt.context()
        contexts[name] = {"precision": ctx.precision, "emin": ctx.emin, "emax": ctx.emax,
                          "subnormalize": ctx.subnormalize}

    return {
        "complete": True, "binary_sha256": hashes["binary_sha256"],
        "plan_sha256": hashlib.sha256(plan_bytes).hexdigest(),
        "corpus_manifest_sha256": plan["corpus_manifest_sha256"],
        "validation_manifest_sha256": plan["validation_manifest_sha256"],
        "environment": {key: manifest[key] for key in ("rounding", "ftz", "daz")},
        "reference": {
            "library": "MPFR", "version": gmpy2.mpfr_version(), "binding": f"gmpy2 {gmpy2.version()}",
            "rounding": "nearest, ties to even", "formats": contexts,
        }, "rows": rows,
    }


def main():
    parser = argparse.ArgumentParser(description="Compare captured kernel output with independent numerical references.")
    parser.add_argument("directory", type=Path, help="Campaign validation directory")
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    sidecar = args.output.with_name(args.output.name + ".sha256")

    for path in (args.output, sidecar):
        if os.path.lexists(path):
            parser.exit(1, f"Output already exists: {path}\n")

    report = validate(args.directory)
    contents = (json.dumps(report, indent=2, allow_nan=False) + "\n").encode("utf-8")
    digest = (hashlib.sha256(contents).hexdigest() + "\n").encode("ascii")

    with TemporaryDirectory(dir=args.output.parent) as directory:
        staged_report = Path(directory) / "report"
        staged_digest = Path(directory) / "digest"
        staged_report.write_bytes(contents)
        staged_digest.write_bytes(digest)
        os.link(staged_digest, sidecar)

        try:
            os.link(staged_report, args.output)
        except OSError:
            sidecar.unlink()

            raise


if __name__ == "__main__":
    main()
