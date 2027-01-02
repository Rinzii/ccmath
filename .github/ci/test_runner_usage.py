from contextlib import redirect_stdout
from io import StringIO
import json
import os
from pathlib import Path
import runpy
import subprocess
import unittest
from unittest.mock import patch


class RunnerUsageTest(unittest.TestCase):
    @patch.dict(os.environ, GITHUB_REPOSITORY="Rinzii/ccmath", GITHUB_RUN_ID="42", GITHUB_RUN_ATTEMPT="2")
    def report(self, *responses):
        summary = StringIO()
        with patch("subprocess.check_output", side_effect=responses) as api, redirect_stdout(summary):
            runpy.run_path(Path(__file__).with_name("runner-usage.py"), run_name="__main__")

        self.assertEqual(api.call_count, len(responses))
        for call, (size, timeout) in zip(api.call_args_list, ((100, 15), (30, 30))):
            self.assertIn(f"repos/Rinzii/ccmath/actions/runs/42/attempts/2/jobs?per_page={size}", call.args[0])
            self.assertEqual(call.kwargs["timeout"], timeout)

        return summary.getvalue()

    def test_retries_failed_request_before_counting_runners(self):
        step = {"status": "completed", "conclusion": "success",
                "started_at": "2027-01-02T05:21:40Z", "completed_at": "2027-01-02T05:21:45Z"}
        pages = [{"jobs": [{"runner_id": runner, "status": "completed", "steps": [step]}]} for runner in (1, 2)]
        failed = subprocess.CalledProcessError(1, "gh", output=b'[{"message":"Server Error","status":"502"}]')
        self.assertIn("**2**", self.report(failed, json.dumps(pages)))

    def test_repeated_failure_reports_unavailable(self):
        for failure in (subprocess.TimeoutExpired("gh", 15), subprocess.CalledProcessError(1, "gh"),
                        b'[{"jobs":[]},{"message":"Server Error"}]', b'[{"jobs":'):
            with self.subTest(failure=failure):
                self.assertIn("timing data was unavailable", self.report(failure, failure))

    def test_successful_empty_attempt_is_not_retried(self):
        self.assertIn("timing data was unavailable", self.report(b'[{"jobs":[]}]'))
