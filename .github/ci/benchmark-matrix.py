import argparse
import json


UNIX = [
    ("linux-x64-clang", "ubuntu-24.04", "/usr/bin/clang++-18"),
    ("linux-x64-gcc", "ubuntu-24.04", "/usr/bin/g++-13"),
    ("linux-arm64-clang", "ubuntu-24.04-arm", "/usr/bin/clang++-18"),
    ("linux-arm64-gcc", "ubuntu-24.04-arm", "/usr/bin/g++-13"),
    ("macos-arm64-appleclang", "macos-15", "/usr/bin/clang++"),
]
MSVC = {"x64": "windows-2022", "arm64": "windows-11-arm"}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=("all", "windows-msvc", *(f"windows-{arch}-msvc" for arch in MSVC)))
    target = parser.parse_args().target

    builds = []
    if target == "all":
        builds.extend(dict(name=name, runner=runner, compiler=compiler) for name, runner, compiler in UNIX)

    for arch, runner in MSVC.items():
        name = f"windows-{arch}-msvc"
        if target in ("all", "windows-msvc", name):
            builds.append(dict(name=name, runner=runner, arch=arch))

    print(json.dumps({"include": builds}, separators=(",", ":")))
