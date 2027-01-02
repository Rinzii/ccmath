import argparse
import os
import re
import subprocess
import sys
from collections import Counter
from pathlib import Path
from urllib.parse import unquote, urlsplit
from xml.etree import ElementTree

from bs4 import BeautifulSoup


def public_functions(root):
    index = ElementTree.parse(root.parent / "doxygen-xml" / "index.xml")
    overloads = {}

    for namespace in index.findall("compound[@kind='namespace']"):
        parts = namespace.findtext("name").split("::")

        if parts[0] != "ccm":
            continue

        directory = root.joinpath("functions", *parts[1:])
        names = Counter(member.text for member in namespace.findall("member[@kind='function']/name"))

        for name, count in names.items():
            base = name[:-1] if name.endswith(("f", "l")) and name[:-1] in names else name
            overloads.setdefault(directory / (base + ".html"), Counter())[name] = count

    return overloads


def link_target(root, page, url):
    if url.scheme or url.netloc:
        return None

    base = root if url.path.startswith("/") else page.parent
    target = (base / unquote(url.path).lstrip("/")).resolve() if url.path else page

    return target / "index.html" if target.is_dir() else target


def check_links(root, anchors, links):
    failures = 0

    for page, href in links:
        url = urlsplit(href)
        target = link_target(root, page, url)

        if target is None:
            continue

        if not target.is_relative_to(root) or not target.is_file():
            print(f"{page.relative_to(root)}: missing file {href}", file=sys.stderr)
            failures += 1
        elif target in anchors and url.fragment and unquote(url.fragment) not in anchors[target]:
            print(f"{page.relative_to(root)}: missing anchor {href}", file=sys.stderr)
            failures += 1

    return failures


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("html", type=Path, help="Sphinx HTML output directory alongside doxygen-xml")
    args = parser.parse_args()
    root = args.html.resolve()
    compiler = [
        os.environ.get("CXX", "c++"), "-std=c++17", "-Iinclude",
        "-fsyntax-only", "-x", "c++", "-",
    ]

    functions = public_functions(root)
    indexed = set()
    variants = set()
    shared_examples = {}
    example_pages = set()
    anchors = {}
    links = []
    examples = 0
    function_examples = 0
    failures = 0

    for directory in ("_downloads", "_sources"):
        if any(path.is_file() for path in (root / directory).rglob("*")):
            print(f"Unexpected source files in {directory}", file=sys.stderr)
            failures += 1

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

        for tag in doc.select("a[href], link[href], [src], object[data]"):
            href = tag.get("src", tag.get("href", tag.get("data")))
            url = urlsplit(href)

            if tag.has_attr("download") or "_downloads" in Path(unquote(url.path)).parts:
                print(f"{page.relative_to(root)}: download link {href}", file=sys.stderr)
                failures += 1
            elif tag.name != "a" and (url.netloc or url.scheme not in ("", "data")):
                print(f"{page.relative_to(root)}: external resource {href}", file=sys.stderr)
                failures += 1
            else:
                links.append((page, href))

        for link in doc.select(".function-index a[href]"):
            url = urlsplit(link["href"])
            target = link_target(root, page, url)

            if url.fragment:
                variants.add((target, unquote(url.fragment)))
            else:
                indexed.add(target)

        families = doc.select("section.function-family")

        if page not in functions and (families or page.is_relative_to(root / "functions")):
            print(f"{page.relative_to(root)}: unexpected function page", file=sys.stderr)
            failures += 1
        elif page in functions and len(families) != 1:
            print(f"{page.relative_to(root)}: expected one function section", file=sys.stderr)
            failures += 1
        elif families:
            family = families[0]
            signatures = family.select("dl.cpp.function > dt.sig")
            names = [signature.select(".sig-name") for signature in signatures]
            actual = Counter(name[-1].text if name else "" for name in names)

            if actual != functions[page]:
                print(f"{page.relative_to(root)}: expected {dict(functions[page])} signatures, found {dict(actual)}", file=sys.stderr)
                failures += 1

            for number, signature in enumerate(signatures, 1):
                tokens = set(signature.stripped_strings)
                if "_internal" in tokens or ("T" in tokens and "template" not in tokens):
                    print(f"{page.relative_to(root)}: invalid signature {signature.text}", file=sys.stderr)
                    failures += 1

                if len(signatures) > 1:
                    label = signature.select_one("a.overload-number")
                    if label is None or label.get("href") != f"#overload-{number}" or label.text != f"({number})":
                        print(f"{page.relative_to(root)}: incorrect link for overload {number}", file=sys.stderr)
                        failures += 1

            if not doc.select_one('.bd-docs-nav a.current[href="#"]'):
                print(f"{page.relative_to(root)}: missing current sidebar link", file=sys.stderr)
                failures += 1

            for section in family.select(":scope > section[id]"):
                if not doc.select_one(f'.bd-toc-nav a[href="#{section["id"]}"]'):
                    print(f"{page.relative_to(root)}: missing on-page link to #{section['id']}", file=sys.stderr)
                    failures += 1

            if family.select_one(".highlight-cpp pre"):
                example_pages.add(page)
            elif not page.is_relative_to(root / "functions/ext/unsafe"):
                link = family.select_one("a.shared-example[href]")
                shared_examples[page] = link_target(root, page, urlsplit(link["href"])) if link else None

        for block in doc.select(".highlight-cpp pre"):
            source = block.get_text()
            function = block.find_parent("section", class_="function-family") is not None

            if not function and "#include" not in source and "int main(" not in source:
                continue

            if re.search(r"\b(?:_internal|ccm\s*::\s*detail)\b|ccmath/[^>\s]*/__|ccmath/__", source):
                print(f"{page.relative_to(root)}:{block.sourceline}: example uses a private CCMath API", file=sys.stderr)
                failures += 1

            examples += 1
            function_examples += function

            if subprocess.run(compiler, input=source, text=True).returncode:
                print(f"{page.relative_to(root)}:{block.sourceline}: C++ example failed", file=sys.stderr)
                failures += 1

    for page in sorted(functions.keys() - anchors.keys()):
        print(f"{page.relative_to(root)}: missing function page", file=sys.stderr)
        failures += 1

    for page in sorted(functions.keys() - indexed):
        print(f"{page.relative_to(root)}: missing function index link", file=sys.stderr)
        failures += 1

    for page, names in functions.items():
        for variant in names.keys() - {page.stem}:
            if (page, variant) not in variants:
                print(f"{page.relative_to(root)}: missing index link to #{variant}", file=sys.stderr)
                failures += 1

    for page, target in shared_examples.items():
        if target not in example_pages:
            print(f"{page.relative_to(root)}: missing example or link to a shared example", file=sys.stderr)
            failures += 1

    failures += check_links(root, anchors, links)

    if not function_examples:
        print("No public API function examples found", file=sys.stderr)
        failures += 1

    print(f"Checked {len(anchors)} pages, {len(functions)} function pages and {examples} C++17 examples ({function_examples} from function docs)")

    return int(failures != 0)


if __name__ == "__main__":
    sys.exit(main())
