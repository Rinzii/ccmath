from pathlib import Path
from xml.etree import ElementTree

from breathe.directives import BaseDirective
from breathe.renderer import filter as breathe_filter
from breathe.renderer.mask import NullMaskFactory
from breathe.renderer.target import create_target_handler
from docutils import nodes
from docutils.utils.math.latex2mathml import tex2mathml
from sphinx import addnodes
from sphinx.transforms import SphinxTransform
from sphinx.util.docutils import SphinxDirective
from sphinx_design.shared import create_component


def base_name(name, family):
    if name.endswith(("f", "l")) and name[:-1] in family:
        return name[:-1]

    return name


def generate_functions(app):
    xml = Path(app.config.breathe_projects[app.config.breathe_default_project])
    index = ElementTree.parse(xml / "index.xml")
    app.ccmath_groups = {}
    app.ccmath_pages = {}
    app.ccmath_anchors = {}

    for group in index.findall("compound[@kind='group']"):
        if group.find("member[@kind='function']") is None:
            continue

        source = xml / (group.get("refid") + ".xml")
        definitions = ElementTree.parse(source)
        group_name = group.findtext("name")
        headers = {}

        for member in definitions.findall(".//memberdef[@kind='function']"):
            header = member.find("location").get("file")
            name = member.findtext("name")
            headers.setdefault(header, {}).setdefault(name, member)

        app.ccmath_groups[group_name] = source, headers

        for header, family in headers.items():
            for name, member in family.items():
                if base_name(name, family) != name:
                    continue

                title = qualified_name(member)
                namespace = title.rsplit("::", 1)[0]
                page = function_page(title)
                app.ccmath_pages[page] = header, family, definitions
                label = function_anchor(title)
                app.ccmath_anchors[label] = page
                variants = [name + suffix for suffix in ("", "f", "l") if name + suffix in family]
                contents = (
                    f".. _ccm-{label}:\n\n{title}\n{'=' * len(title)}\n\n"
                    f".. cpp:namespace:: {namespace}\n\n.. ccmath-function:: {group_name} {' '.join(variants)}\n"
                )
                path = app.srcdir / (page + ".rst")

                if not path.exists() or path.read_text(encoding="utf-8") != contents:
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text(contents, encoding="utf-8")

    for path in (app.srcdir / "functions").rglob("*.rst"):
        relative = path.relative_to(app.srcdir)

        if relative.with_suffix("").as_posix() not in app.ccmath_pages:
            app.config.exclude_patterns.append(relative.as_posix())


def qualified_name(member):
    return member.findtext("qualifiedname") or member.findtext("definition").split()[-1]


def function_page(title):
    return "functions/" + title.removeprefix("ccm::").replace("::", "/")


def function_anchor(title):
    return title.removeprefix("ccm::").removeprefix("ext::").replace("::", "-")


def preserve_function_links(app, doctree, docname):
    if app.builder.format != "html":
        return

    for index in doctree.findall(nodes.definition_list):
        if "function-index" not in index["classes"]:
            continue

        for link in index.findall(nodes.reference):
            page = app.ccmath_anchors.get(link["ids"][0])

            if not page:
                continue

            function = app.env.get_doctree(page)

            for node in function.findall(lambda item: isinstance(item, (addnodes.desc_signature, nodes.target))):
                link[0]["ids"].extend(anchor for anchor in node["ids"] if anchor.startswith(("_CPP", "ccm::", "group__")))


class FunctionPage(BaseDirective):
    required_arguments = 2
    optional_arguments = 2

    def run(self):
        group, *names = self.arguments
        self.env.note_dependency(self.app.ccmath_groups[group][0])
        project = self.project_info_factory.create_project_info({})
        index = self.get_doxygen_index(project)
        targets = create_target_handler(self.options, self.env)
        render_filter = breathe_filter.create_outline_filter(self.options)
        functions = []

        for name in names:
            for member, compound in index.members[name]:
                if compound.kind.value != "group" or compound.name != group:
                    continue

                match = breathe_filter.extend_member_with_compound(self.dox_parser, project, member, compound, index.root)
                functions.extend(self.render(match, project, render_filter, targets, NullMaskFactory(), self.directive_args))

        return functions


def page_link(page, text):
    link = addnodes.pending_xref(refdomain="std", reftype="doc", reftarget="/" + page, refexplicit=True)
    link += nodes.inline("", text)

    return link


class FunctionIndex(SphinxDirective):
    required_arguments = 1
    has_content = True

    def run(self):
        source, headers = self.env.app.ccmath_groups[self.arguments[0]]
        self.env.note_dependency(source)
        summaries = dict(line.split(None, 1) for line in self.content if line.strip())
        index = nodes.definition_list(classes=["function-index"])
        entries = []

        for family in headers.values():
            term = nodes.term()

            for name, member in family.items():
                title = qualified_name(member)

                if base_name(name, family) == name:
                    page = function_page(title)
                    label = title.removeprefix("ccm::").removeprefix("ext::")
                    entries.append(f"   {label} </{page}>")
                    link = page_link(page, name)
                else:
                    link = addnodes.pending_xref(refdomain="std", reftype="ref", reftarget="ccm-" + name, refexplicit=True)
                    link += nodes.inline("", name)

                link["ids"].append(function_anchor(title))
                term += link

            first = next(iter(family))
            brief = summaries.get(first) or "".join(family[first].find("briefdescription").itertext()).strip()
            index += nodes.definition_list_item("", term, nodes.definition("", nodes.paragraph("", brief)))

        tree = self.parse_text_to_nodes("\n".join([".. toctree::", "   :hidden:", "", *entries]))

        return [index, *tree]


def simplify_template(signature):
    for ref in list(signature.findall(addnodes.pending_xref)):
        if ref.astext() not in ("common_type_t", "make_unsigned_t", "size_t"):
            continue

        parent = ref.parent
        end = parent.index(ref)

        if [part.astext() for part in parent[end - 4:end]] == ["_internal", "::", "cpp", "::"]:
            parent[end - 4:end - 1] = [nodes.inline("", "std", classes=["cpp-type"])]

    if len(signature) < 2:
        return

    template = signature[0]
    tokens = [token.astext() for token in template]
    result_type = None

    for i, name in enumerate(tokens):
        if name in ("common_type_t", "make_unsigned_t"):
            result_type = template[i - 2:tokens.index(">", i) + 1]

    for i, name in enumerate(tokens):
        if name == "void_t" or (name.startswith("enable_if_") and name.endswith("_t")):
            comma = max(j for j in range(i) if tokens[j] == ",")
            del template[comma:-1]
            break

    return result_type


def simplify_signature(signature, content):
    original = signature.astext()
    result_type = simplify_template(signature)
    declaration = signature[-1]
    name = next(declaration.findall(addnodes.desc_name))
    end = declaration.index(name) - 1
    params = next(declaration.findall(addnodes.desc_parameterlist))
    common = "arithmetic_t" in original and declaration[end - 1].astext() == "auto"
    floating = (
        "enable_if_floating_point_t" in original or "enable_if_non_integral_t" in original
        or ("is_floating_point_v" in original and "!_internal::cpp::is_floating_point_v" not in original)
    ) and "=" not in params.astext() and len(list(signature[0].findall(addnodes.desc_name))) == 1

    if result_type:
        declaration[end - 1:end] = result_type
    elif "cmath_promote_t" in declaration.astext():
        start = next(i for i, token in enumerate(declaration) if token.astext() == "_internal")
        declaration[start:end] = [addnodes.desc_sig_keyword_type("", "auto")]
    elif common:
        link = addnodes.pending_xref(refdomain="std", reftype="ref", reftarget="ccm-common-type", refexplicit=True)
        link += nodes.inline("", "common-floating-point-type")
        declaration[end - 1:end] = [
            nodes.emphasis("", "", nodes.Text("/* "), link, nodes.Text(" */"), classes=["cpp-type-comment"])
        ]
    elif "int128_t" in declaration.astext():
        for token in list(declaration.findall(addnodes.pending_xref)):
            if token.astext() == "int128_t":
                parent = token.parent
                start = next(i for i, name in enumerate(parent) if name.astext() == "_internal")
                parent[start:parent.index(token) + 1] = [addnodes.desc_sig_keyword_type("", "__int128_t")]

    if floating:
        type_name = next(signature[0].findall(addnodes.desc_name)).astext()
        signature.remove(signature[0])

        for token in list(declaration.findall(addnodes.pending_xref)):
            if token.get("reftarget") == type_name:
                token.replace_self(nodes.emphasis("", "/* floating-point-type */", classes=["cpp-type-comment"]))

        for field in list(content.findall(nodes.field)):
            if field[0].astext() == "Template Parameters":
                field.parent.remove(field)

    for ref in list(signature.findall(addnodes.pending_xref)):
        if ref["refdomain"] == "cpp" and ref["reftarget"] == ref.astext():
            ref.replace_self(nodes.inline("", ref.astext(), classes=["cpp-type"]))

    declaration += addnodes.desc_sig_punctuation("", ";")

    if floating or common:
        split = declaration.index(name)
        prefix = addnodes.desc_signature_line()
        prefix.extend(declaration[:split - 1])
        signature.insert(-1, prefix)
        del declaration[:split]
        name["classes"].append("api-call")

    if floating and len(params) > 1:
        for param in params[1:]:
            param[0:1] = [nodes.inline("", "", param[0], classes=["api-continuation"])]

        start = declaration.index(params)
        declaration[start:] = [nodes.inline("", "", *declaration[start:], classes=["api-args"])]


def number_overload(signature, content, number):
    text = f"({number})"
    anchor = f"overload-{number}"
    signature["ids"].insert(0, anchor)
    label = nodes.reference("", text, refid=anchor, classes=["overload-number"])
    signature[0].insert(0, label)

    if content.children:
        content[0].insert(0, nodes.Text(" "))
        content[0].insert(0, nodes.reference("", text, refid=anchor, classes=["overload-link"]))


def restore_example_indentation(section, xml):
    examples = {}

    for listing in xml.findall(".//programlisting"):
        for space in listing.iter("sp"):
            space.text = " "

        lines = ["".join(line.itertext()) for line in listing.findall("codeline")]
        examples[tuple(line.lstrip() for line in lines)] = "\n".join(lines)

    for block in section.findall(nodes.literal_block):
        key = tuple(line.lstrip() for line in block.astext().splitlines())

        if key in examples:
            block.rawsource = examples[key]
            block[:] = [nodes.Text(block.rawsource)]


def overload_details(functions):
    details = create_component(
        "dropdown", has_title=True, opened=False, chevron="right-down", icon=None,
        container_classes=["sd-mb-3"], title_classes=[], body_classes=[],
    )
    details += nodes.rubric("", "Additional overloads")

    shared = functions[0][1]
    targets = {target["ids"][0] for target in shared.findall(nodes.target)}
    targets.update(ref["reftarget"] for see in shared.findall(addnodes.seealso) for ref in see.findall(addnodes.pending_xref))
    fields = {field.astext() for field in shared.findall(nodes.field)}

    for _, content in functions[1:]:
        for see in list(content.findall(addnodes.seealso)):
            refs = list(see.findall(addnodes.pending_xref))

            if len(refs) == 1 and refs[0]["reftarget"] in targets:
                see.parent.remove(see)

        for field in list(content.findall(nodes.field)):
            if field.astext() in fields:
                field.parent.remove(field)

        details.extend(child for child in content if child.astext().strip())

    return details


def subsection(section, title):
    heading = nodes.section(ids=[nodes.make_id(title)])
    heading += nodes.title("", title)
    section += heading

    return heading


def add_sections(section, content, title):
    current = None

    for block in content[1:]:
        if not block.astext().strip() and next(block.findall(nodes.target), None) is None:
            continue

        if current is None and next(block.findall(nodes.definition_list), None) is None:
            current = subsection(section, "Notes")

        if not isinstance(block, nodes.paragraph):
            current += block
            continue

        for definitions in block.findall(nodes.definition_list):
            for term, body in definitions:
                current = subsection(section, term.astext())
                current.extend(body.children)

                if term.astext() == "Example":
                    current["names"].append("ccm-" + function_anchor(title) + "-example")
                    section.document.note_explicit_target(current)

        paragraph = nodes.paragraph()

        for child in block:
            if isinstance(child, nodes.definition_list):
                continue

            if isinstance(child, (nodes.table, nodes.literal_block, nodes.target)):
                if paragraph.astext().strip():
                    current += paragraph
                    paragraph = nodes.paragraph()

                current += child
            else:
                paragraph += child

        if paragraph.astext().strip():
            current += paragraph


def describe_function(section, content, family, name):
    fields = next(content.findall(nodes.field_list))
    content.remove(fields)

    for label, body in fields:
        heading = subsection(section, label.astext())
        heading["classes"].append("api-field")
        heading.extend(body.children)

    see_also = []

    for see in list(content.findall(addnodes.seealso)):
        see.parent.remove(see)
        see_also.extend(see.children)

    add_sections(section, content, qualified_name(family[name]))
    owner = next(iter(family))

    if name != owner and not any("example" in part["ids"] for part in section.findall(nodes.section)):
        label = "ccm-" + function_anchor(qualified_name(family[owner])) + "-example"
        link = addnodes.pending_xref(refdomain="std", reftype="ref", reftarget=label, refexplicit=True)
        link["classes"].append("shared-example")
        link += nodes.inline("", f"See the {owner} example")
        current = subsection(section, "Example")
        current += nodes.paragraph("", "", link)

    if see_also or len(family) > 1:
        current = subsection(section, "See also")
        related = nodes.paragraph(classes=["related-functions"])
        linked = {ref.astext() for paragraph in see_also for ref in paragraph.findall(addnodes.pending_xref)}

        for other, member in family.items():
            if other != name and base_name(other, family) == other and qualified_name(member) not in linked:
                related += page_link(function_page(qualified_name(member)), other)

        if related.children:
            current += related

        current.extend(see_also)


def format_function(section, header, family, functions):
    title = section[0].astext()
    namespace, name = title.rsplit("::", 1)
    section[0][:] = [nodes.inline("", namespace + "::", classes=["api-namespace"]), nodes.Text(name)]
    section["classes"].append("function-family")
    include = nodes.paragraph("", "Defined in header ", classes=["api-header"])
    include += nodes.literal("", f"<{header}>")
    include += nodes.inline("", "C++17", classes=["api-standard"])
    section.insert(section.index(functions[0]), include)

    variants = set()

    for number, (signature, content) in enumerate(functions, 1):
        spelling = next(signature[-1].findall(addnodes.desc_name)).astext()
        simplify_signature(signature, content)

        if len(functions) > 1:
            number_overload(signature, content, number)

        if spelling != name and spelling not in variants:
            variants.add(spelling)
            section[0] += nodes.Text(", " + spelling)
            target = nodes.target(ids=[spelling], names=["ccm-" + spelling])
            signature[0].insert(0, target)
            section.document.note_explicit_target(target)

        for field in content.findall(nodes.field_name):
            if field.astext() == "Returns":
                field[0] = nodes.Text("Return value")

    primary = functions[0]
    primary["no-contents-entry"] = True
    content = primary[1]
    details = overload_details(functions) if len(functions) > 1 else None
    describe_function(section, content, family, name)
    del content[1:]

    if details is not None:
        content += details

    if name == "abs":
        availability = nodes.paragraph("", "The unsigned overload and the signed 128-bit overload require ")
        availability += nodes.literal("", "CCM_CONFIG_NONSTANDARD_EXTENSIONS")
        availability += nodes.Text(". The 128-bit overload also requires compiler support.")
        content.insert(1, availability)

    for fn in functions[1:]:
        primary.insert(-1, fn[0])
        fn.parent.remove(fn)


class PublicAPI(SphinxTransform):
    default_priority = 840

    def apply(self, **kwargs):
        if self.env.docname.startswith("developer/"):
            for entry in list(self.document.findall(addnodes.index)):
                entry.parent.remove(entry)

        for rubric in self.document.findall(nodes.rubric):
            if "breathe-sectiondef-title" in rubric["classes"]:
                anchor = rubric["ids"][0]

                if anchor in self.document.ids:
                    rubric["ids"].clear()

                self.document.set_id(rubric, suggested_prefix=anchor)

        groups = [node for node in self.document.findall(addnodes.desc) if node.get("objtype") == "group"]

        for group in groups:
            target = next(group[0].findall(nodes.target))

            for fn in group.parent:
                if isinstance(fn, addnodes.desc) and fn.get("objtype") == "var":
                    simplify_template(fn[0])

            group.replace_self([target, *group[1]])

        if self.env.docname in self.env.app.ccmath_pages:
            header, family, definitions = self.env.app.ccmath_pages[self.env.docname]
            section = next(self.document.findall(nodes.section))
            functions = [node for node in section if isinstance(node, addnodes.desc) and node.get("objtype") == "function"]
            restore_example_indentation(section, definitions)
            format_function(section, header, family, functions)

            for ref in list(section.findall(addnodes.pending_xref)):
                if ref.astext().startswith("ccm::") and function_page(ref.astext()) in self.env.app.ccmath_pages:
                    ref.replace_self(page_link(function_page(ref.astext()), ref.astext()))


def label_navigation(app, pagename, templatename, context, doctree):
    generate_header = context["generate_header_nav_html"]

    def header(dropdown_text, **kwargs):
        return generate_header(app.config.html_theme_options["header_links_before_dropdown"], dropdown_text)

    context["generate_header_nav_html"] = header

    generate = context["generate_toctree_html"]

    def navigation(kind, **kwargs):
        tree = generate(kind, **kwargs)

        for summary in tree.select("li > details > summary"):
            heading = summary.parent.find_previous_sibling("a")

            if heading:
                summary["aria-label"] = "Toggle " + heading.get_text(strip=True)

        return tree

    context["generate_toctree_html"] = navigation


def render_math(translator, node):
    block = isinstance(node, nodes.math_block)
    tag = "div" if block else "span"
    translator.body.append(translator.starttag(node, tag, "", CLASS="math notranslate nohighlight"))
    translator.body.append(tex2mathml(node.astext(), as_block=block))
    translator.body.append(f"</{tag}>")

    raise nodes.SkipNode


def setup(app):
    app.add_html_math_renderer("mathml", inline_renderers=(render_math, None), block_renderers=(render_math, None))
    app.connect("builder-inited", generate_functions)
    app.connect("doctree-resolved", preserve_function_links)
    app.connect("html-page-context", label_navigation, priority=800)
    app.add_directive("ccmath-index", FunctionIndex)
    app.add_directive("ccmath-function", FunctionPage)
    app.add_transform(PublicAPI)

    return {"parallel_read_safe": True, "parallel_write_safe": True}
