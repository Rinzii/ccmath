import argparse
import json


UNIX = [
    ("linux-x64-clang", "ubuntu-24.04", "/usr/bin/clang++-18", 12),
    ("linux-x64-gcc", "ubuntu-24.04", "/usr/bin/g++-13", 13),
    ("linux-arm64-clang", "ubuntu-24.04-arm", "/usr/bin/clang++-18", 11),
    ("linux-arm64-gcc", "ubuntu-24.04-arm", "/usr/bin/g++-13", 12),
    ("macos-arm64-appleclang", "macos-15", "/usr/bin/clang++", 8),
]
MSVC = {"x64": "windows-2022", "arm64": "windows-11-arm"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=("all", "windows-msvc", *(f"windows-{arch}-msvc" for arch in MSVC)))
    parser.add_argument("--measure", action="store_true")
    args = parser.parse_args()
    target = args.target

    builds = []

    if target == "all":
        builds.extend(dict(name=name, runner=runner, compiler=compiler, parts=parts) for name, runner, compiler, parts in UNIX)

    for arch, runner in MSVC.items():
        name = f"windows-{arch}-msvc"

        if target in ("all", "windows-msvc", name):
            parts = 12 if target == "all" else 40 if target == "windows-msvc" else 80
            builds.append(dict(name=name, runner=runner, arch=arch, parts=parts))

    if args.measure:
        builds = [dict(build, shard=i) for build in builds for i in range(1, build["parts"] + 1)]
        builds.sort(key=lambda job: job["shard"] / job["parts"])

    print(json.dumps({"include": builds}, separators=(",", ":")))
