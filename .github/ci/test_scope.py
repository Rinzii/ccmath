import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

import scope


class ScopeTest(unittest.TestCase):
    def test_non_cpp_changes_skip_builds_and_keep_relevant_checks(self):
        for paths, enabled in (
            (["README.md"], set()),
            ([".github/workflows/labeler-review.yml", ".github/labels.yml"], {"code"}),
            (["tools/report.py", ".github/ci/required.py"], {"code", "codeql"}),
            ([".github/workflows/codeql.yml"], {"code", "codeql"}),
            ([".clang-tidy"], {"code", "lint"}),
            (["tools/run_clang_tidy.sh"], {"code", "lint"}),
            (["docs/proofs/pow.md"], {"code", "proofs"}),
        ):
            with self.subTest(paths=paths):
                outputs = scope.classify(paths)
                self.assertEqual({key for key, value in outputs.items() if value}, enabled)

    def test_mixed_changes_and_build_inputs_keep_cpp_builds(self):
        outputs = scope.classify([".github/workflows/labeler-review.yml", "include/ccmath/ccmath.hpp"])
        self.assertTrue(outputs["cpp"])
        self.assertTrue(outputs["native"])
        self.assertFalse(outputs["full"])

        for path in (
            "CMakeLists.txt", "meson.build", "premake5.lua", "BUILD.bazel", "MODULE.bazel", "ccmath.bzl",
            "packaging/library.json", "packaging/templates/meson/meson.build.in",
            "packaging/examples/cmake/CMakeLists.txt.in", "packaging/test_generate_builds.py",
            "ccmath.props", "pyproject.toml", "uv.lock", "packaging/pyproject.toml", "packaging/templates/msbuild/ccmath.props.in",
            "packaging/ccmath_packaging/cli.py", "packaging/ccmath_packaging/library.py",
            "packaging/registries/vcpkg/ports/ccmath/portfile.cmake.in",
            "packaging/ccmath_packaging/generate_builds.py", "packaging/ccmath_packaging/prepare.py",
            "packaging/ccmath_packaging/release.py", "packaging/ccmath_packaging/verify.py",
            ".github/ci/quality-consumer-tools.sh", ".github/ci/quality-consumer/main.cpp",
            ".github/workflows/native.yml", ".github/workflows/ci-extended.yml", ".github/workflows/ci-rigorous.yml",
            ".github/ci/build-programs.sh",
        ):
            with self.subTest(path=path):
                self.assertEqual(set(scope.classify([path]).values()), {True})

        outputs = scope.classify(["fuzzing/scripts/generate_seeds.py"])
        self.assertTrue(outputs["math"])
        self.assertTrue(outputs["native"])

    def test_change_events_diff_the_base_tree(self):
        base_sha = "a" * 40
        paths = ["examples/old.cpp", "docs/new path.md"]
        diff = subprocess.CompletedProcess([], 0, b"examples/old.cpp\0docs/new path.md\0")

        with TemporaryDirectory() as directory:
            event_path = Path(directory) / "event.json"

            for event, payload, base in (
                ("pull_request", {}, "HEAD^1"),
                ("push", {"before": base_sha}, base_sha),
                ("merge_group", {"merge_group": {"base_sha": base_sha}}, base_sha),
            ):
                with self.subTest(event=event):
                    event_path.write_text(json.dumps(payload), encoding="utf-8")

                    with patch.dict(os.environ, GITHUB_EVENT_PATH=str(event_path)):
                        with patch.object(subprocess, "run", return_value=diff) as git:
                            self.assertEqual(scope.changed_paths(event), paths)

                    command = git.call_args.args[0]
                    self.assertIn(base, command)
                    self.assertIn("HEAD", command)
                    self.assertIn("--no-renames", command)
                    self.assertIn("-z", command)
                    self.assertTrue(scope.classify(paths)["examples"])

    def test_unknown_diffs_and_full_runs_fall_back_to_full_ci(self):
        for code, paths in ((0, b""), (1, b"README.md\0")):
            with self.subTest(code=code, paths=paths):
                diff = subprocess.CompletedProcess([], code, paths)

                with patch.object(subprocess, "run", return_value=diff):
                    outputs = scope.classify(scope.changed_paths("pull_request"))

                self.assertEqual(set(outputs.values()), {True})

        with TemporaryDirectory() as directory:
            event_path = Path(directory) / "event.json"

            for event, payload in (
                ("push", {"before": "0" * 40}),
                ("push", {"before": "HEAD"}),
                ("merge_group", {"merge_group": {}}),
                ("schedule", {"before": "a" * 40}),
                ("workflow_dispatch", {"before": "a" * 40}),
            ):
                with self.subTest(event=event, payload=payload):
                    event_path.write_text(json.dumps(payload), encoding="utf-8")

                    with patch.dict(os.environ, GITHUB_EVENT_PATH=str(event_path)):
                        outputs = scope.classify(scope.changed_paths(event))

                    self.assertEqual(set(outputs.values()), {True})

        with patch.dict(os.environ, clear=True):
            self.assertIsNone(scope.changed_paths("push"))
            self.assertIsNone(scope.changed_paths("merge_group"))

    def run_required(self, event, outputs, statuses, *args):
        jobs = {name: {"result": statuses.get(name, "skipped")} for name in (
            "lint", "actionlint", "ready", "baseline", "linux", "macos", "windows", "deterministic",
            "integration", "fuzz", "proofs", "compilers", "programs", "architectures",
            "required", "extended", "rigorous",
        )}
        jobs["scope"] = {"result": "success", "outputs": {key: str(value).lower() for key, value in outputs.items()}}

        return subprocess.run(
            [sys.executable, Path(__file__).with_name("required.py"), *args],
            env={**os.environ, "GITHUB_EVENT_NAME": event, "GITHUB_BASE_REF": "main", "JOBS": json.dumps(jobs)},
            capture_output=True, text=True,
        )

    def test_required_gate_accepts_skipped_builds_but_requires_action_checks(self):
        outputs = scope.classify([".github/workflows/labeler-review.yml"])
        statuses = {"actionlint": "success", "ready": "success"}

        for event in ("pull_request", "push", "merge_group"):
            with self.subTest(event=event):
                gate = self.run_required(event, outputs, statuses)
                self.assertEqual(gate.returncode, 0, gate.stderr)

                gate = self.run_required(event, outputs, {**statuses, "actionlint": "failure"})
                self.assertEqual(gate.returncode, 1)
                self.assertIn("actionlint: expected success, got failure", gate.stderr)

        gate = self.run_required("schedule", outputs, statuses)
        self.assertEqual(gate.returncode, 1)
        self.assertIn("Full CI required", gate.stderr)

    def test_required_gate_runs_proofs_without_fuzz_build(self):
        outputs = scope.classify(["docs/proofs/pow.md"])
        statuses = {"actionlint": "success", "ready": "success", "proofs": "success"}

        gate = self.run_required("pull_request", outputs, statuses)
        self.assertEqual(gate.returncode, 0, gate.stderr)

        gate = self.run_required("pull_request", outputs, {**statuses, "proofs": "failure"})
        self.assertEqual(gate.returncode, 1)
        self.assertIn("proofs: expected success, got failure", gate.stderr)

    def test_required_gate_runs_cpp_lint_on_lint_config_changes(self):
        outputs = scope.classify([".clang-tidy"])
        statuses = {"actionlint": "success", "ready": "success"}

        gate = self.run_required("pull_request", outputs, {**statuses, "lint": "success"})
        self.assertEqual(gate.returncode, 0, gate.stderr)

        gate = self.run_required("pull_request", outputs, statuses)
        self.assertEqual(gate.returncode, 1)
        self.assertIn("lint: expected success, got skipped", gate.stderr)

    def test_each_enabled_native_job_is_required(self):
        outputs = scope.classify(["include/ccmath/ccmath.hpp"])
        statuses = dict.fromkeys((
            "lint", "actionlint", "ready", "baseline", "linux", "macos", "windows", "deterministic",
            "integration", "fuzz", "proofs", "compilers", "programs",
        ), "success")

        gate = self.run_required("pull_request", outputs, statuses)
        self.assertEqual(gate.returncode, 0, gate.stderr)

        for failed in statuses:
            with self.subTest(failed=failed):
                gate = self.run_required("pull_request", outputs, {**statuses, failed: "failure"})
                self.assertEqual(gate.returncode, 1)
                self.assertIn(f"{failed}: expected success, got failure", gate.stderr)

        outputs = scope.classify([".github/workflows/architectures.yml"])
        gate = self.run_required("pull_request", outputs, {**statuses, "architectures": "failure"})
        self.assertEqual(gate.returncode, 1)
        self.assertIn("architectures: expected success, got failure", gate.stderr)

    def test_only_the_release_gate_requires_extended_and_rigorous(self):
        outputs = scope.classify(["include/ccmath/ccmath.hpp"])
        statuses = dict.fromkeys((
            "lint", "actionlint", "ready", "baseline", "linux", "macos", "windows", "deterministic",
            "integration", "fuzz", "proofs", "compilers", "programs", "required", "extended", "rigorous",
        ), "success")

        gate = self.run_required("push", outputs, statuses, "release")
        self.assertEqual(gate.returncode, 0, gate.stderr)

        for failed in ("extended", "rigorous"):
            with self.subTest(failed=failed):
                broken = {**statuses, failed: "failure"}

                for event in ("pull_request", "push", "merge_group"):
                    gate = self.run_required(event, outputs, broken)
                    self.assertEqual(gate.returncode, 0, gate.stderr)

                gate = self.run_required("push", outputs, broken, "release")
                self.assertEqual(gate.returncode, 1)
                self.assertIn(f"{failed}: expected success, got failure", gate.stderr)

        gate = self.run_required("push", outputs, {**statuses, "required": "failure"}, "release")
        self.assertEqual(gate.returncode, 1)
        self.assertIn("CCMath CI: failure", gate.stderr)

        outputs = scope.classify([".github/workflows/labeler-review.yml"])
        gate = self.run_required("push", outputs, {"required": "success"}, "release")
        self.assertEqual(gate.returncode, 0, gate.stderr)

        gate = self.run_required("push", outputs, {"required": "success", "rigorous": "failure"}, "release")
        self.assertEqual(gate.returncode, 1)
        self.assertIn("rigorous: expected skipped, got failure", gate.stderr)
