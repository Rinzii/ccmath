from pathlib import PurePosixPath
import sys
import tarfile


destination, package = sys.argv[1:]

with tarfile.open(fileobj=sys.stdin.buffer, mode="r|") as archive:
    for member in archive:
        parts = PurePosixPath(member.name).parts

        if len(parts) < 3 or parts[0] != package:
            continue

        directory, name = parts[1:3]

        if ((directory == "bin" and name in ("clang", "clang++", "clang-23"))
                or (directory == "lib" and (name == "clang" or ".so" in name))):
            archive.extract(member, destination, filter="tar")
