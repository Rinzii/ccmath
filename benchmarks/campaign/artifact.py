from base64 import b64encode
import gzip
from hashlib import sha256
import json
from pathlib import Path
from string import Template
import tarfile
from zipfile import ZipFile


SPHINX = Path(__file__).resolve().parents[2] / "tools/sphinx"


def offline_explorer(folder):
    templates = SPHINX / "_templates"
    assets = SPHINX / "_static"
    template = Template((templates / "benchmark-offline.html").read_text(encoding="utf-8"))
    explorer = (templates / "benchmark-explorer.html").read_text(encoding="utf-8")
    styles = "\n".join((assets / name).read_text(encoding="utf-8") for name in ("ccmath.css", "benchmark-explorer.css"))
    scripts = "\n".join((assets / name).read_text(encoding="utf-8") for name in ("bench-display.js", "benchmark-explorer.js"))

    with ZipFile(folder / "observations.zip") as archive:
        catalog = archive.read("index.json").decode()
        index = json.loads(catalog)

        if index["summarySha256"] != sha256((folder / "summary.json").read_bytes().strip()).hexdigest():
            raise ValueError("Benchmark summary and observations describe different runs")

        records = []

        for number, run in enumerate(index["runs"]):
            for name in ("draws", *sorted({case["family"] for case in run["cases"]})):
                if not name.isidentifier():
                    raise ValueError(f"Invalid benchmark family {name}")

                key = f"{number}/{name}"
                packed = gzip.compress(archive.read(key + ".json"), compresslevel=5, mtime=0)
                encoded = b64encode(packed).decode("ascii")
                records.append(f'<script type="application/octet-stream" id="records-{key}">{encoded}</script>')

    page = template.substitute(styles=styles, explorer=explorer, catalog=catalog.replace("<", "\\u003c"),
                               records="\n".join(records), scripts=scripts)
    (folder / "explorer.html").write_text(page, encoding="utf-8")


def package_report(folder, directories):
    offline_explorer(folder)

    with tarfile.open(folder / "evidence.tar.gz", "x:gz", compresslevel=3) as archive:
        for directory in directories:
            manifest = json.loads((directory / "manifest.json").read_bytes())
            archive.add(directory, directory.name)

            for i in range(1, manifest.get("parts", 0) + 1):
                part = directory.with_name(f"{directory.name}-part-{i}")
                archive.add(part, part.name)
