import hashlib
import json
import os
from pathlib import Path
import subprocess
from urllib.parse import urlencode


BOT = "github-actions[bot]"


def api(path, *options, method="POST", **fields):
    command = ["gh", "api", f"repos/{os.environ['GITHUB_REPOSITORY']}/{path}", *options]

    if fields:
        command.extend(["--method", method, "--input", "-"])

    return subprocess.check_output(command, input=json.dumps(fields).encode() if fields else None)


def pages(path, **query):
    url = f"{path}?{urlencode(dict(query, per_page=100))}"
    return json.loads(api(url, "--paginate", "--slurp"))


def diagnostic(record):
    case, _, values = record.partition(" actual=")
    actual, _, reference = values.partition(" expected=")
    expected, _, oracles = reference.partition(" ")
    name, *inputs = case.split()
    keys = [field.partition("=")[0] for field in inputs]

    if (
        not all(part.isidentifier() for part in name.split("."))
        or keys != ["precision", "x", "y", "z", "exponent"]
        or any(not field.partition("=")[2] for field in inputs)
        or not actual or not expected
        or not record.isascii()
        or not all(c.isalnum() or c in " ._+-=" for c in record)
    ):
        raise ValueError("Malformed numerical diagnostic")

    if expected == "unresolved":
        summary = f"We get {actual}. The references disagree."
    else:
        summary = f"We get {actual} instead of {expected}."

    if oracles:
        case += f"\n    {oracles}"

    fingerprint = hashlib.sha256(record.encode()).hexdigest()
    return name.partition(".")[0], fingerprint, f"{summary}\n\n    {case}"


def failures(run):
    jobs = f"actions/runs/{run['id']}/attempts/{run['run_attempt']}/jobs"
    help_text = subprocess.check_output(["gh", "api", "--help"])
    options = ["--allow-escape-sequences"] if b"--allow-escape-sequences" in help_text else []
    artifact_prefix = f"{run['html_url']}/artifacts/"
    reports = {}

    attempts = pages(jobs)
    for job in (job for page in attempts for job in page["jobs"]):
        if job["conclusion"] != "failure":
            continue

        log = api(f"actions/jobs/{job['id']}/logs", *options)
        link = f"[{job['name']}]({job['html_url']})"

        records = set()
        for line in log.decode(errors="replace").splitlines():
            message = line.partition(" ")[2]

            if message.startswith("CCMATH_FAILURE "):
                records.add(message.removeprefix("CCMATH_FAILURE "))

            if message.startswith("Artifact download URL: " + artifact_prefix):
                artifact = message.removeprefix("Artifact download URL: ")

                if artifact.removeprefix(artifact_prefix).isdecimal():
                    link += f" ([reproducer]({artifact}))"

        if not records:
            print(f"- {link} failed without a numerical diagnostic.")
            continue

        for record in sorted(records):
            function, fingerprint, details = diagnostic(record)
            cases = reports.setdefault(function, {})
            cases.setdefault((fingerprint, details), []).append(link)

    return reports


def evidence(run, cases, history=""):
    sections = []
    for (fingerprint, details), links in cases.items():
        marker = f"<!-- ccmath-case:{fingerprint} -->"

        if marker not in history:
            sections.append(f"{details}\n\n{', '.join(links)}\n\n{marker}")

    if not sections:
        return ""

    return "\n\n".join(sections) + f"\n\nCommit {run['head_sha']}"


def update_issue(run, issue, cases):
    closed = issue["state"] == "closed"

    if issue["locked"] or (closed and (issue["state_reason"] != "completed" or run["created_at"] <= issue["closed_at"])):
        return "Skipped"

    path = f"issues/{issue['number']}"
    history = [issue["body"]]

    if issue["comments"]:
        for page in pages(f"{path}/comments"):
            history.extend(comment["body"] for comment in page if (comment["user"] or {}).get("login") == BOT)

    recorded = "\n".join(history)
    details = evidence(run, cases, "" if closed else recorded)

    if details and details not in recorded:
        api(f"{path}/comments", body=details)

    if closed:
        api(path, method="PATCH", state="open")
        return "Reopened"

    return "Updated" if details else "Matched"


def report(run):
    reports = failures(run)

    if not reports:
        return

    issues = [issue for page in pages("issues", state="all", creator=BOT) for issue in page if "pull_request" not in issue]

    for function, cases in reports.items():
        marker = f"<!-- ccmath-fuzz:{function} -->"
        issue = next((item for item in issues if marker in (item["body"] or "")), None)
        details = evidence(run, cases)

        if issue is None:
            title = f"[BUG]: Check {function} under round-to-nearest"
            issue = json.loads(api("issues", title=title, body=f"{details}\n\n{marker}", labels=["S: Untriaged"]))
            action = "Opened"
        else:
            action = update_issue(run, issue, cases)

        print(f"### {action} [{function} #{issue['number']}]({issue['html_url']})\n\n{details}\n")


if __name__ == "__main__":
    event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text())
    report(event["workflow_run"])
