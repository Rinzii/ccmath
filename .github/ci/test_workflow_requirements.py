import json
from pathlib import Path
import shlex
import subprocess
import sys
import unittest


ROOT = Path(__file__).resolve().parents[2]


def packages(path):
    for line in path.read_text().splitlines():
        if line.startswith("-r "):
            yield from packages(path.parent / line[3:])
        elif line.strip():
            yield line.split()


class WorkflowRequirementsTest(unittest.TestCase):
    def test_benchmark_selection(self):
        def builds(target, *flags):
            command = [sys.executable, ROOT / ".github/ci/benchmark-matrix.py", target, *flags]

            return json.loads(subprocess.check_output(command))["include"]

        x64 = {"name": "windows-x64-msvc", "runner": "windows-2022", "arch": "x64"}
        arm64 = {"name": "windows-arm64-msvc", "runner": "windows-11-arm", "arch": "arm64"}
        self.assertEqual(builds(x64["name"]), [dict(x64, parts=80)])
        self.assertEqual(builds(arm64["name"]), [dict(arm64, parts=80)])
        self.assertEqual(builds("windows-msvc"), [dict(x64, parts=40), dict(arm64, parts=40)])

        scheduled = builds("all")
        self.assertEqual([job for job in scheduled if "arch" in job], [dict(x64, parts=12), dict(arm64, parts=12)])
        self.assertEqual(len({job["name"] for job in scheduled}), 7)

        for target in ("all", "windows-msvc", x64["name"], arm64["name"]):
            with self.subTest(target=target):
                jobs = builds(target, "--measure")
                self.assertEqual(len(jobs), 80)
                expected = [dict(row, shard=i) for row in builds(target) for i in range(1, row["parts"] + 1)]
                self.assertCountEqual(jobs, expected)
                self.assertLessEqual(sum(row["runner"].startswith("macos-") for row in jobs[:40]), 5)

    def test_linux_wheels(self):
        for workflow, inputs, expected in (
            ("bencher", "benchmarks/campaign/requirements.txt", ["runtime", "runtime", "bench"]),
            ("pr-benchmarks", "benchmarks/campaign/requirements.txt", ["runner"]),
            ("documentation", "tools/sphinx/requirements.txt", ["docs"]),
        ):
            commands = (ROOT / ".github/workflows" / f"{workflow}.yml").read_text().splitlines()
            installs = [shlex.split(line.split("pip install ", 1)[1]) for line in commands if "pip install " in line]
            self.assertEqual(len(installs), len(expected))

            for flags, name in zip(installs, expected):
                with self.subTest(workflow=workflow, name=name):
                    self.assertIn("--require-hashes", flags)
                    self.assertIn("--only-binary=:all:", flags)
                    lock = flags[flags.index("-r") + 1]
                    self.assertEqual(lock, f".github/ci/requirements-{name}.txt")

                    pinned = set()

                    for requirement, *hashes in packages(ROOT / lock):
                        self.assertIn("==", requirement)
                        self.assertTrue(hashes)

                        for digest in hashes:
                            self.assertTrue(digest.startswith("--hash=sha256:"))
                            self.assertEqual(len(bytes.fromhex(digest.split(":")[1])), 32)

                        pinned.add(requirement.lower())

                    direct = {spec.lower() for spec, *_ in packages(ROOT / inputs)}

                    if name == "runtime":
                        self.assertEqual(pinned, {spec for spec in direct if spec.startswith(("gmpy2==", "numpy==", "psutil=="))})
                    elif name == "runner":
                        self.assertEqual(pinned, {spec for spec in direct if spec.startswith("psutil==")})
                    else:
                        self.assertFalse(direct - pinned)
