from hashlib import sha256
import json
import os
import sys
from pathlib import Path
from zipfile import ZipFile

sys.path.insert(0, str(Path(__file__).parent))

project = "CCMath"
extensions = ["breathe", "sphinx.ext.extlinks", "sphinx_design", "ccmath_api", "ccmath_godbolt"]
extlinks = {"example": ("https://github.com/Rinzii/ccmath/blob/main/examples/src/%s", "View %s on GitHub")}
html_math_renderer = "mathml"
output = Path(__file__).resolve().parents[2] / "out"
breathe_projects = {
    "CCMath": str(output / "doxygen-xml"),
    "CCMath-internal": str(output / "doxygen-internal-xml"),
}
breathe_default_project = "CCMath"

html_theme = "pydata_sphinx_theme"
measurements = output.parent / "benchmarks/reports/summary.json"
observations = measurements.with_name("observations.zip")

with ZipFile(observations) as archive:
    catalog = json.loads(archive.read("index.json"))

snapshot = measurements.read_bytes().strip()

if sha256(snapshot).hexdigest() != catalog["summarySha256"]:
    raise ValueError("Benchmark summary and observations describe different runs")

overview = json.loads(snapshot)
overview["summarySha256"] = catalog["summarySha256"]
deferred = {}

for number, build in enumerate(overview["runs"]):
    samples = build.pop("samples")

    for precision, profiles in build["series"].items():
        if precision not in ("f32", "f64", "ld"):
            raise ValueError(f"Unknown precision {precision}")

        for profile, cases in profiles.items():
            panel = {"cases": cases, "samples": samples[precision][profile]}

            if number == 0 and precision == "f64" and profile == "ordinary":
                profiles[profile] = panel
            else:
                profiles[profile] = None
                deferred.setdefault((number, precision), {})[profile] = panel

html_context = {
    "default_mode": "auto",
    "docs_url": (os.environ.get("READTHEDOCS_CANONICAL_URL") or "https://ccmath.readthedocs.io/en/latest").rstrip("/"),
    "benchmark_snapshot": overview,
    "benchmark_catalog": catalog,
}
html_title = "CCMath"
html_show_sourcelink = False
html_copy_source = False
html_show_search_summary = False
html_logo = "../../docs/resources/ccmath-logo.svg"
html_favicon = "_static/ccmath-icon.svg"
templates_path = ["_templates"]
html_sidebars = {"index": ["gallery-preview.html"], "benchmarks": []}
html_static_path = ["_static"]
html_extra_path = ["../../benchmarks/reports/ccmath-benchmarks.pdf", "../../benchmarks/reports/observations.zip"]
html_css_files = ["ccmath.css"]
html_js_files = ["ccmath-api.js"]
html_theme_options = {
    "logo": {"alt_text": "CCMath home"},
    "github_url": "https://github.com/Rinzii/ccmath",
    "navbar_align": "content",
    "header_links_before_dropdown": 2,
    "collapse_navigation": True,
    "footer_start": [],
    "footer_end": [],
    "navbar_persistent": ["search-button"],
    "secondary_sidebar_items": ["page-toc"],
}


def write_measurements(path, records):
    encoded = json.dumps(records, allow_nan=False, separators=(",", ":"))
    path.write_text(f"document.currentScript.records = {encoded}\n", encoding="utf-8")


def export_observations(app, exception):
    if exception or app.builder.format != "html":
        return

    with ZipFile(observations) as archive:
        for index, run in enumerate(catalog["runs"]):
            target = Path(app.outdir) / "_static" / "measurements" / str(index)
            target.mkdir(parents=True, exist_ok=True)

            for precision in overview["runs"][index]["series"]:
                if (index, precision) in deferred:
                    write_measurements(target / f"overview-{precision}.js", deferred[index, precision])

            for key in ("draws", *sorted({case["family"] for case in run["cases"]})):
                if not key.isidentifier():
                    raise ValueError(f"Invalid benchmark family {key}")

                write_measurements(target / f"{key}.js", json.loads(archive.read(f"{index}/{key}.json")))


def setup(app):
    app.connect("build-finished", export_observations)
