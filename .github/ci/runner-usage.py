import json
import sys
from datetime import datetime, timezone


def peak_runners(pages, observed_at):
    events = []

    for page in pages:
        for job in page["jobs"]:
            runner = job.get("runner_id")

            if not runner or job["status"] not in {"in_progress", "completed"}:
                continue

            steps = [
                step for step in job["steps"]
                if step.get("started_at") and step["status"] in {"completed", "in_progress"} and step["conclusion"] != "skipped"
            ]

            if not steps:
                continue

            start = min(step["started_at"] for step in steps)
            end = max(step["completed_at"] or job["completed_at"] or observed_at for step in steps)

            if start < end:
                events.extend([(start, 1, runner), (end, -1, runner)])

    active = {}
    peak = 0

    for _, change, runner in sorted(events):
        active[runner] = active.get(runner, 0) + change

        if active[runner] == 0:
            del active[runner]

        peak = max(peak, len(active))

    return peak


if __name__ == "__main__":
    observed_at = datetime.now(timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")
    peak = peak_runners(json.load(sys.stdin), observed_at)

    if peak:
        print(f"Peak concurrent runners observed for this run attempt: **{peak}**.")
    else:
        print("Runner timing data was unavailable for this run attempt.")
