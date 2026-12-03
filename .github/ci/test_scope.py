import json
import os
from pathlib import Path
import subprocess
import sys
import unittest
from unittest.mock import patch

import scope


class ScopeTest(unittest.TestCase):
    def test_documentation_is_scoped_and_unknown_changes_run_full_ci(self):
        for event, code, paths, full in (
            ("pull_request", 0, b"README.md\0", False),
            ("pull_request", 1, b"", True),
            ("pull_request", 0, b".github/ci/required.py\0", True),
            ("merge_group", 0, b"README.md\0", True),
        ):
            with self.subTest(event=event, paths=paths):
                diff = subprocess.CompletedProcess([], code, paths)
                with patch.object(subprocess, "run", return_value=diff):
                    outputs = scope.classify(scope.changed_paths(event))

                self.assertEqual(set(outputs.values()), {full})

    def test_each_enabled_native_job_is_required(self):
        outputs = scope.classify(["include/ccmath/ccmath.hpp"])
        jobs = {name: {"result": "success"} for name in (
            "lint", "actionlint", "ready", "baseline", "linux", "macos", "windows", "deterministic",
            "integration", "fuzz", "proofs", "compilers", "programs",
        )}
        jobs["architectures"] = {"result": "skipped"}
        jobs["scope"] = {"result": "success", "outputs": {key: str(value).lower() for key, value in outputs.items()}}

        for failed in (None, "baseline", "linux", "macos", "windows", "deterministic", "integration"):
            with self.subTest(failed=failed):
                results = {**jobs, failed: {"result": "failure"}} if failed else jobs
                gate = subprocess.run(
                    [sys.executable, Path(__file__).with_name("required.py")],
                    env={**os.environ, "GITHUB_EVENT_NAME": "pull_request", "GITHUB_BASE_REF": "main",
                         "JOBS": json.dumps(results)},
                    capture_output=True, text=True,
                )
                self.assertEqual(gate.returncode, int(failed is not None), gate.stderr)
