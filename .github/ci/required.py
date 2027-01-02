import json
import os
import sys

from scope import DIFF_EVENTS


jobs = json.loads(os.environ["JOBS"])
scope = jobs["scope"]

if scope["result"] != "success":
    sys.exit(f"CI scope: {scope['result']}")

outputs = scope["outputs"]
release_gate = sys.argv[1:] == ["release"]
release = release_gate or outputs.get("release") == "true"
groups = {
    ("code",): ["actionlint", "ready"],
    ("lint",): ["lint"],
    ("native",): ["baseline", "linux", "macos", "windows", "deterministic", "integration"],
    ("math",): ["fuzz"],
    ("proofs",): ["proofs"],
    ("compilers",): ["compilers"],
    ("full",): ["architectures"],
    ("examples", "benchmarks", "showcase"): ["programs"],
}

if release:
    del groups[("proofs",)]

if release_gate:
    # A release build requires the tiers that other runs leave free to fail.
    if jobs["required"]["result"] != "success":
        sys.exit(f"CCMath CI: {jobs['required']['result']}")

    groups = {("full",): ["extended", "rigorous"]}

failures = []

for keys, names in groups.items():
    for key in keys:
        enabled = outputs.get(key)

        if enabled not in {"true", "false"}:
            sys.exit(f"Missing CI scope: {key}")

        if (release or os.environ["GITHUB_EVENT_NAME"] not in DIFF_EVENTS) and enabled != "true":
            sys.exit(f"Full CI required: {key}")

    expected = "success" if any(outputs[key] == "true" for key in keys) else "skipped"

    for name in names:
        status = jobs[name]["result"]
        print(f"{name}: {status}")

        if status != expected:
            failures.append(f"{name}: expected {expected}, got {status}")

if failures:
    sys.exit("\n".join(failures))
