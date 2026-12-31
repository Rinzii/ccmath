import base64
import json

from docutils import nodes


def godbolt_url(source):
    compiler = {
        "id": "g162",
        "options": "-std=c++17",
        "libs": [{"id": "ccmath", "version": "latest"}],
    }
    session = {
        "id": 1,
        "language": "c++",
        "source": source,
        "executors": [{"compiler": compiler}],
    }
    state = json.dumps({"sessions": [session]}, separators=(",", ":"))

    return "https://godbolt.org/clientstate/" + base64.b64encode(state.encode("ascii")).decode("ascii")


def add_run_links(app, doctree, docname):
    if app.builder.format != "html":
        return

    for block in list(doctree.findall(nodes.literal_block)):
        if block.get("language") != "cpp":
            continue

        source = block.astext().rstrip()

        if not any(prefix in source for prefix in ('#include "ccmath/', '#include <ccmath/')) or "ccmath/version.hpp" in source:
            continue

        if "int main(" not in source:
            if "static_assert(" not in source:
                continue

            source += "\n\nint main() {}"

        link = nodes.reference(
            "", "Open in Compiler Explorer", refuri=godbolt_url(source),
            classes=["run-example"], target="_blank", rel="noopener noreferrer",
        )
        actions = nodes.paragraph("", "", link, classes=["run-example-actions"])
        block.parent.insert(block.parent.index(block), actions)


def setup(app):
    app.connect("doctree-resolved", add_run_links)

    return {"parallel_read_safe": True, "parallel_write_safe": True}
