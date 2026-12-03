import json
import os
import sys

jobs = json.loads(os.environ["JOBS"])
scope = jobs["scope"]
if scope["result"] != "success":
    sys.exit(f"CI scope: {scope['result']}")

outputs = scope["outputs"]
groups = {
    ("code",): ["lint", "actionlint", "ready"],
    ("native",): ["baseline", "linux", "macos", "windows", "deterministic", "integration"],
    ("math",): ["fuzz", "proofs"],
    ("compilers",): ["compilers"],
    ("full",): ["architectures"],
    ("examples", "benchmarks", "showcase"): ["programs"],
}
failures = []

for keys, names in groups.items():
    for key in keys:
        enabled = outputs.get(key)
        if enabled not in {"true", "false"}:
            sys.exit(f"Missing CI scope: {key}")

        if os.environ["GITHUB_EVENT_NAME"] != "pull_request" and enabled != "true":
            sys.exit(f"Full CI required: {key}")

    expected = "success" if any(outputs[key] == "true" for key in keys) else "skipped"
    for name in names:
        status = jobs[name]["result"]
        print(f"{name}: {status}")
        if status != expected:
            failures.append(f"{name}: expected {expected}, got {status}")

if failures:
    sys.exit("\n".join(failures))
