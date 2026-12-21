import os
import sys
from pathlib import Path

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
html_context = {
    "default_mode": "auto",
    "docs_url": (os.environ.get("READTHEDOCS_CANONICAL_URL") or "https://ccmath.readthedocs.io/en/latest").rstrip("/"),
}
html_title = "CCMath"
html_show_sourcelink = False
html_copy_source = False
html_show_search_summary = False
html_logo = "../../docs/resources/ccmath-logo.svg"
templates_path = ["_templates"]
html_sidebars = {"index": ["gallery-preview.html"]}
html_static_path = ["_static"]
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
