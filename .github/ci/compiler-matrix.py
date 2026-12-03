import argparse
import json


LINUX = [
    ("gcc", "11.1.0", "floor", "ubuntu-22.04"),
    ("clang", "9.0.0", "floor", "ubuntu-22.04"),
    ("aocc", "3.2.0", "floor", "ubuntu-22.04"),
    ("icx", "2021.1.2", "floor", "ubuntu-22.04"),
    ("nvhpc", "22.7", "floor", "ubuntu-22.04"),
    ("edg-gnu", "6.5", "floor", "ubuntu-24.04"),
    ("edg-default", "6.5", "qualification", "ubuntu-24.04"),
    ("edg-gnu", "6.3", "candidate", "ubuntu-24.04"),
    ("gcc", "16.2.0", "current", "ubuntu-24.04"),
    ("clang", "23.1.7", "current", "ubuntu-24.04"),
    ("aocc", "6.0.0", "current", "ubuntu-24.04"),
    ("icx", "2026.2.1", "current", "ubuntu-24.04"),
    ("nvhpc", "26.11", "current", "ubuntu-24.04"),
    ("edg-gnu", "7.0", "current", "ubuntu-24.04"),
    ("edg-default", "7.0", "current", "ubuntu-24.04"),
]


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("scope", choices=("full", "floors"))
    scope = parser.parse_args().scope
    print(json.dumps({"include": [
        dict(family=family, version=version, profile=profile, runner=runner)
        for family, version, profile, runner in LINUX if scope == "full" or profile == "floor"
    ]}, separators=(",", ":")))
