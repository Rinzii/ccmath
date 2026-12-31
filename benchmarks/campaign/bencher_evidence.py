from collections import Counter
from uuid import UUID


CONSOLE = "https://bencher.dev/console/projects/"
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
