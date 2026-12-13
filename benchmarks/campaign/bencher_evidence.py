import argparse
import base64
import json
import os
import zlib
from collections import Counter
from pathlib import Path
from time import sleep
from urllib.error import URLError
from urllib.request import Request, urlopen
from uuid import UUID


CONSOLE = "https://bencher.dev/console/projects/"
API = "https://api.bencher.dev/v0/projects/"
SPEC = "intel-v1"


def unique_line(lines, prefix):
    values = {line.removeprefix(prefix).strip() for line in lines if line.startswith(prefix)}
    if len(values) != 1:
        raise ValueError(f"Expected one {prefix.strip()} value, found {len(values)}")

    return values.pop()


def capture_identity(log, project):
    lines = log.splitlines()
    if "Job status: Processed" not in lines:
        raise ValueError("Bencher job did not reach Processed")

    job = str(UUID(unique_line(lines, "Submitted Bencher job ")))
    report_id = str(UUID(unique_line(lines, f"View report: {CONSOLE}{project}/reports/")))
    model = unique_line(lines, "Benchmark guest CPU: ")
    signature = unique_line(lines, "Benchmark guest CPU signature: ")
    count = int(unique_line(lines, "Benchmark guest CPU count: "))
    if "unreported" in model or count < 1:
        raise ValueError("Bencher guest CPU was not reported")

    return job, report_id, [model, signature, f"{count} vCPUs"]


def validate_report(report, job, report_id, commit, branch, testbed, adapter):
    actual = (
        report["job"], report["uuid"], report["branch"]["head"]["version"]["hash"],
        report["branch"]["name"], report["testbed"]["slug"], report["adapter"],
        (report.get("spec") or report["testbed"]["spec"])["slug"],
    )
    expected = (job, report_id, commit, branch, testbed, adapter, SPEC)
    if actual != expected:
        raise ValueError(f"Unexpected Bencher report identity: {actual!r} != {expected!r}")
    if report["parse_outcome"] != "parsed" or not any(report["results"]):
        raise ValueError(f"Bencher report {report_id} has no parsed measurements")


def check_runtime_cases(report, names):
    expected = Counter()
    for name in names:
        segments = name.rsplit("/", 2)
        parameters = ()
        if report.get("bmf_version") == 1 and len(segments) == 3 and segments[1].isdecimal() and segments[2] == "real_time":
            benchmark, size, clock = segments
            name = f"{benchmark}/{clock}"
            parameters = (("@arg0", int(size)),)

        expected[name, parameters] += 1

    measured = Counter(
        (row["benchmark"]["name"], tuple(sorted(row["variant"]["parameters"].items())))
        for iteration in report["results"] for row in iteration
    )
    if measured != expected:
        raise ValueError(f"Bencher report {report['uuid']} differs from the registered runtime batch")


def check_accuracy_cases(report, accuracy):
    expected = {
        f"accuracy/{case['sample_class']}/{case['workload']}/{case['channel']}": case["count"]
        for case in accuracy["cases"]
    }
    measured = {}
    for iteration in report["results"]:
        for row in iteration:
            name = row["benchmark"]["name"]
            if name in measured:
                raise ValueError(f"Duplicate accuracy result {name}")

            measured[name] = next(metric["value"] for measure in row["measures"]
                                  if measure["measure"]["slug"] == "input-count"
                                  for metric in measure["metrics"] if metric["name"] == "value")

    if expected != measured or len(expected) != len(accuracy["cases"]):
        raise ValueError(f"Bencher report {report['uuid']} differs from the MPFR workload counts")


def fetch_report(project, report_id):
    request = Request(f"{API}{project}/reports/{report_id}", headers={"Accept": "application/json"})
    for delay in (0, 1, 3):
        sleep(delay)
        try:
            with urlopen(request, timeout=30) as response:
                return json.load(response)
        except URLError:
            if delay == 3:
                raise


def main():
    parser = argparse.ArgumentParser(description="Save a processed Intel v1 report and its guest CPU evidence.")
    parser.add_argument("log", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--project", required=True)
    parser.add_argument("--branch", required=True)
    parser.add_argument("--commit", required=True)
    parser.add_argument("--testbed", required=True)
    parser.add_argument("--adapter", choices=("cpp_google", "json"), required=True)
    parser.add_argument("--kind", choices=("runtime", "compile", "accuracy"), required=True)
    parser.add_argument("--compiler")
    parser.add_argument("--repetitions", type=int, required=True)
    parser.add_argument("--run-url", default=os.environ.get("BENCHER_WORKFLOW_URL"))
    args = parser.parse_args()
    if not args.project or not all(character in "abcdefghijklmnopqrstuvwxyz0123456789-" for character in args.project):
        parser.error("Invalid Bencher project slug")

    log = args.log.read_text()
    job, report_id, cpus = capture_identity(log, args.project)
    report = fetch_report(args.project, report_id)
    validate_report(report, job, report_id, args.commit, args.branch, args.testbed, args.adapter)
    compiler = args.compiler
    if args.kind == "compile":
        compilers = {row["variant"]["parameters"]["compiler"] for iteration in report["results"] for row in iteration}
        if len(compilers) != 1:
            raise ValueError("Expected one measured compiler for a compile batch")
        compiler = compilers.pop()
    if not compiler:
        parser.error("--compiler is required for runtime and accuracy evidence")

    evidence = {
        "project": args.project, "branch": args.branch, "commit": args.commit,
        "compiler": compiler, "repetitions": args.repetitions, "testbed": args.testbed,
        "kind": args.kind, "runUrl": args.run_url, "cpus": cpus, "job": job, "report": report,
    }
    if args.kind == "runtime":
        prefix = "Benchmark guest case: "
        names = [line.removeprefix(prefix) for line in log.splitlines() if line.startswith(prefix)]
        check_runtime_cases(report, names)
        evidence["expectedCases"] = names

    if args.kind == "accuracy":
        packed = unique_line(log.splitlines(), "CCMath accuracy: ")
        evidence["accuracy"] = json.loads(zlib.decompress(base64.b64decode(packed, validate=True)))
        check_accuracy_cases(report, evidence["accuracy"])
    with (args.output / f"report-{report_id}.json").open("x") as output:
        json.dump(evidence, output)
        output.write("\n")


if __name__ == "__main__":
    main()
