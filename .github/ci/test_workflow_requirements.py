from pathlib import Path
import shlex
import unittest


ROOT = Path(__file__).resolve().parents[2]


def packages(path):
    for line in path.read_text().splitlines():
        if line.startswith("-r "):
            yield from packages(path.parent / line[3:])
        elif line.strip():
            yield line.split()


class WorkflowRequirementsTest(unittest.TestCase):
    def test_linux_wheels(self):
        for workflow, inputs, expected in (
            ("bencher", "benchmarks/campaign/requirements.txt", ["bench", "accuracy", "bench"]),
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
                    if name == "accuracy":
                        self.assertEqual(pinned, {spec for spec in direct if spec.startswith("gmpy2==")})
                    else:
                        self.assertFalse(direct - pinned)
