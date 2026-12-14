import argparse
import os
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote, urlsplit

from bs4 import BeautifulSoup


def check_links(root, anchors, links):
    failures = 0
    for page, href in links:
        url = urlsplit(href)
        if url.scheme or url.netloc:
            continue

        base = root if url.path.startswith("/") else page.parent
        target = (base / unquote(url.path).lstrip("/")).resolve() if url.path else page
        if target.is_dir():
            target /= "index.html"

        if not target.is_relative_to(root) or not target.is_file():
            print(f"{page.relative_to(root)}: missing file {href}", file=sys.stderr)
            failures += 1
        elif target in anchors and url.fragment and unquote(url.fragment) not in anchors[target]:
            print(f"{page.relative_to(root)}: missing anchor {href}", file=sys.stderr)
            failures += 1

    return failures


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("html", type=Path, help="Sphinx HTML output directory")
    parser.add_argument("build", type=Path, help="CMake build directory containing include/ccmath/version.hpp")
    args = parser.parse_args()
    root = args.html.resolve()
    compiler = [
        os.environ.get("CXX", "c++"), "-std=c++17", "-Iinclude", "-I", args.build / "include",
        "-fsyntax-only", "-x", "c++", "-",
    ]

    anchors = {}
    links = []
    examples = 0
    function_examples = 0
    failures = 0
    for page in sorted(root.rglob("*.html")):
        if page.is_relative_to(root / "_static"):
            continue

        doc = BeautifulSoup(page.read_text(encoding="utf-8"), "html.parser")
        anchors[page] = set()
        for tag in doc.select("[id]"):
            if tag["id"] in anchors[page]:
                print(f"{page.relative_to(root)}: duplicate anchor #{tag['id']}", file=sys.stderr)
                failures += 1

            anchors[page].add(tag["id"])

        for tag in doc.select("a[href], link[href], script[src], img[src]"):
            links.append((page, tag.get("href", tag.get("src"))))

        for family in doc.select("section.function-family"):
            anchor = family["id"]
            for sidebar in (".bd-docs-nav", ".bd-toc-nav"):
                if not doc.select_one(f'{sidebar} a[href="#{anchor}"]'):
                    print(f"{page.relative_to(root)}: missing {sidebar} link to #{anchor}", file=sys.stderr)
                    failures += 1

            if not anchor.startswith("unsafe-") and not family.select_one(".highlight-cpp pre"):
                print(f"{page.relative_to(root)}: missing example for {anchor}", file=sys.stderr)
                failures += 1

        for block in doc.select(".highlight-cpp pre"):
            source = block.get_text()
            function = block.find_parent("section", class_="function-family") is not None
            if not function and "#include" not in source and "int main(" not in source:
                continue

            examples += 1
            function_examples += function
            if subprocess.run(compiler, input=source, text=True).returncode:
                print(f"{page.relative_to(root)}:{block.sourceline}: C++ example failed", file=sys.stderr)
                failures += 1

    failures += check_links(root, anchors, links)
    if not function_examples:
        print("No public API function examples found", file=sys.stderr)
        failures += 1

    print(f"Checked {len(anchors)} pages and {examples} C++17 examples ({function_examples} from function docs)")
    return int(failures != 0)


if __name__ == "__main__":
    sys.exit(main())
