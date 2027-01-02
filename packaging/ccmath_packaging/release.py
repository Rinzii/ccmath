import gzip
import hashlib
import io
import tarfile
import zipfile
from pathlib import Path

from .generate_builds import SYSTEMS, build_files, combined_files
from .library import VERSION_HEADER, Files, library_files, versioned_header
from .prepare import new_directory, write_registries


def write_tar(path: Path, prefix: str, files: Files) -> None:
    with (
        path.open("xb") as output,
        gzip.GzipFile(filename="", mode="wb", fileobj=output, mtime=0, compresslevel=6) as compressed,
        tarfile.open(fileobj=compressed, mode="w") as archive,
    ):
        for name, contents in sorted(files.items()):
            member = tarfile.TarInfo(f"{prefix}/{name}")
            member.size = len(contents)
            archive.addfile(member, io.BytesIO(contents))


def write_zip(path: Path, prefix: str, files: Files) -> None:
    with zipfile.ZipFile(path, "x") as archive:
        for name, contents in sorted(files.items()):
            member = zipfile.ZipInfo(f"{prefix}/{name}")
            member.create_system = 3
            member.external_attr = 0o100644 << 16
            archive.writestr(member, contents, compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)


def build_release(version: str, output: Path) -> None:
    with new_directory(output) as release:
        prefix = f"ccmath-{version}"
        sources = library_files(tracked=True)
        sources[VERSION_HEADER] = versioned_header(sources[VERSION_HEADER], version)
        builds = build_files(version, SYSTEMS)

        assets = release / "assets"
        assets.mkdir()
        archive = assets / f"{prefix}.tar.gz"
        write_tar(archive, prefix, sources | combined_files(builds))
        write_registries(release / "registries", archive.read_bytes(), version)

        write_zip(assets / f"{prefix}-headers.zip", prefix, sources)

        for system, files in builds.items():
            write_zip(assets / f"{prefix}-{system}.zip", prefix, sources | files)

        checksums = [
            f"{hashlib.sha256(path.read_bytes()).hexdigest()}  {path.name}\n" for path in sorted(assets.iterdir())
        ]
        (assets / "SHA256SUMS").write_bytes("".join(checksums).encode())
