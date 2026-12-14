from pathlib import Path
from xml.etree import ElementTree

from docutils import nodes
from pydata_sphinx_theme.toctree import add_collapse_checkboxes
from sphinx import addnodes
from sphinx.transforms import SphinxTransform
from sphinx_design.shared import create_component


def simplify_template(signature):
    if len(signature) < 2:
        return

    template = signature[0]
    for i, token in enumerate(template):
        if token.astext() in ("enable_if_t", "enable_if_arithmetic_t"):
            comma = max(j for j in range(i) if template[j].astext() == ",")
            del template[comma:-1]
            break


def simplify_signature(signature):
    simplify_template(signature)
    declaration = signature[-1]
    name = next(declaration.findall(addnodes.desc_name))
    end = declaration.index(name) - 1
    if "enable_if_t" in declaration.astext():
        start = next(i for i, token in enumerate(declaration) if token.astext() == "std")
        declaration[start:end] = [declaration[end - 2]]
    elif "cmath_result_t" in declaration.astext():
        start = next(i for i, token in enumerate(declaration) if token.astext() == "_internal")
        declaration[start:end] = [addnodes.desc_sig_keyword("", "auto")]
    elif "int128_t" in declaration.astext():
        for token in list(declaration.findall(addnodes.pending_xref)):
            if token.astext() == "int128_t":
                parent = token.parent
                start = next(i for i, name in enumerate(parent) if name.astext() == "_internal")
                parent[start:parent.index(token) + 1] = [addnodes.desc_sig_keyword_type("", "__int128_t")]


def show_deprecation(signature, content):
    notices = [
        node for node in content.findall(addnodes.desc)
        if node.get("objtype") == "xrefsect" and node[0].astext() == "Deprecated:"
    ]
    if not notices:
        return

    line = addnodes.desc_signature_line()
    line += nodes.strong("", "Deprecated. ")
    line.extend(notices[0][1][0].children)
    signature += line

    for notice in notices:
        notice.parent.remove(notice)


def overload_label(signature):
    params = next(signature.findall(addnodes.desc_parameterlist))
    name = next(params.parent.findall(addnodes.desc_name)).astext()
    label = nodes.reference("", name + params.astext(), refid=signature["ids"][0])
    return nodes.paragraph("", "", label, classes=["overload-name"])


def overload_details(functions):
    details = create_component(
        "dropdown", has_title=True, opened=False, chevron="right-down", icon=None,
        container_classes=["sd-mb-3"], title_classes=[], body_classes=[],
    )
    details += nodes.rubric("", "Overload details")

    shared = functions[0][1]
    targets = {target["ids"][0] for target in shared.findall(nodes.target)}
    fields = {field.astext() for field in shared.findall(nodes.field)}
    for signature, content in functions[1:]:
        details += overload_label(signature)

        for see in list(content.findall(addnodes.seealso)):
            refs = list(see.findall(addnodes.pending_xref))
            if len(refs) == 1 and refs[0]["reftarget"] in targets:
                see.parent.remove(see)

        for field in list(content.findall(nodes.field)):
            if field.astext() in fields:
                field.parent.remove(field)

        details.extend(child for child in content if child.astext().strip())

    return details


def function_family(document, header, functions, unsafe):
    names = list(dict.fromkeys(next(fn[0][-1].findall(addnodes.desc_name)).astext() for fn in functions))
    aliases = [name for name in names if not (name.endswith(("f", "l")) and name[:-1] in names)]
    ids = ["unsafe-" + name if unsafe else name for name in names]
    section = nodes.section(ids=ids[:1], names=["ccm-" + ids[0]], classes=["function-family"])
    section += nodes.title("", ("unsafe::" if unsafe else "") + ", ".join(aliases))
    document.note_explicit_target(section)
    section["ids"].extend(ids[1:])

    include = nodes.paragraph(classes=["api-header"])
    include += nodes.literal("", f"#include <{header}>")
    include += nodes.inline("", "C++17", classes=["api-standard"])
    section += include

    if "abs" in names:
        availability = nodes.paragraph("", "The unsigned overload and the signed 128-bit overload require ")
        availability += nodes.literal("", "CCM_CONFIG_NONSTANDARD_EXTENSIONS")
        availability += nodes.Text(". The 128-bit overload also requires compiler support.")
        section += availability

    if any("cmath_result_t" in fn[0].astext() for fn in functions):
        note = nodes.paragraph("", "", nodes.literal("", "auto"), nodes.Text(" denotes the "))
        link = addnodes.pending_xref(refdomain="std", reftype="ref", reftarget="ccm-common-type", refexplicit=True)
        link += nodes.inline("", "common floating-point type")
        note += link
        note += nodes.Text(".")
        section += note

    for signature, content in functions:
        simplify_signature(signature)
        show_deprecation(signature, content)

    primary = functions[0]
    primary["no-contents-entry"] = True
    content = primary[1]
    fields = next(content.findall(nodes.field_list))
    content.remove(fields)
    content.insert(1, fields)

    for see in list(content.findall(addnodes.seealso)):
        see.parent.remove(see)
        content += see

    if len(functions) > 1:
        content.insert(2, overload_details(functions))
        content.insert(0, overload_label(primary[0]))

    for fn in functions[1:]:
        primary.insert(-1, fn[0])
        fn.parent.remove(fn)

    primary.parent.replace(primary, section)
    section += primary


class PublicAPI(SphinxTransform):
    default_priority = 840

    def apply(self, **kwargs):
        for rubric in self.document.findall(nodes.rubric):
            if "breathe-sectiondef-title" in rubric["classes"]:
                anchor = rubric["ids"][0]
                if anchor in self.document.ids:
                    rubric["ids"].clear()

                self.document.set_id(rubric, suggested_prefix=anchor)

        groups = [node for node in self.document.findall(addnodes.desc) if node.get("objtype") == "group"]
        for group in groups:
            self.group_functions(group)

    def group_functions(self, group):
        xml = Path(self.config.breathe_projects[self.config.breathe_default_project])
        target = next(group[0].findall(nodes.target))
        source = xml / (target["ids"][0] + ".xml")
        self.env.note_dependency(str(source))
        headers = {
            member.get("id"): member.find("location").get("file")
            for member in ElementTree.parse(source).findall(".//memberdef[@kind='function']")
        }

        families = {}
        for fn in group.parent:
            if not isinstance(fn, addnodes.desc):
                continue

            if fn.get("objtype") == "function":
                member_id = next(fn[0].findall(nodes.target))["ids"][0]
                families.setdefault(headers[member_id], []).append(fn)
            elif fn.get("objtype") == "var":
                simplify_template(fn[0])

        group.replace_self([target, *group[1]])
        for header, functions in families.items():
            function_family(self.document, header, functions, target["ids"][0] == "group__ext__unsafe")


def family_navigation(app, pagename, templatename, context, doctree):
    pages = [*app.env.toctree_includes["namespaceccm"], "namespaceccm_1_1ext"]
    if pagename not in pages and pagename not in ("api", *app.env.toctree_includes["api"]):
        return

    generate = context["generate_toctree_html"]
    def with_families(kind, **kwargs):
        if kind != "sidebar":
            return generate(kind, **kwargs)

        tree = generate("raw", **kwargs)
        for top in tree.find_all("ul", recursive=False):
            top["class"] = ["nav", "bd-sidenav"]

        for page in pages:
            path = app.builder.get_relative_uri(pagename, page)
            heading = tree.find("a", href=path or "#")
            if heading is None:
                continue

            families = tree.new_tag("ul")
            for ref in app.env.tocs[page].findall(nodes.reference):
                anchor = ref["anchorname"]
                if "ccm-" + anchor[1:] not in app.env.domains.standard_domain.labels:
                    continue

                entry = tree.new_tag("li")
                link = tree.new_tag("a", href=path + anchor, attrs={"class": "reference internal"})
                link.string = ref.astext()
                entry.append(link)
                families.append(entry)

            heading.parent.append(families)

        add_collapse_checkboxes(tree)
        for summary in tree.select("li > details > summary"):
            heading = summary.parent.find_previous_sibling("a")
            if heading:
                summary["aria-label"] = "Toggle " + heading.get_text(strip=True)

        return tree

    context["generate_toctree_html"] = with_families


def setup(app):
    app.add_transform(PublicAPI)
    app.connect("html-page-context", family_navigation, priority=800)
    return {"parallel_read_safe": True, "parallel_write_safe": True}
