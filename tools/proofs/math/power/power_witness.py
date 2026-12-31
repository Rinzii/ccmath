# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception

from ccmath_proofs import compile_template
from ccmath_proofs.gappa import gappa_certificate
from cpp_circuit import index_body, pattern, shape
from cpp_source import checked, children, find, identifier, parse
from proof_sources import sources


def gappa_model(filename):
    return compile_template(sources.test_source(filename).read_text(encoding="utf-8"), "gappa")


def reject_goal(template, bindings, **changes):
    goal = template.render({**bindings, **changes})

    try:
        gappa_certificate(goal)
    except ValueError as error:
        if any(reason in str(error) for reason in ("no contradiction was found", "some properties were not satisfied", "BND(d)")):
            return

        raise

    raise ArithmeticError(f"Gappa accepted the incorrect bound {changes}")


def residual_witness():
    template = gappa_model("witness.g.in")
    residual = "0x1.0000000000001p-1"
    bounds = {"z_min": residual, "z_max": residual}
    gappa_certificate(template.render(bounds))
    reject_goal(template, bounds, z_min="-0.5", z_max="0.5")


def doubling_witness():
    template = gappa_model("doubling.g.in")
    modes = ("ne", "up", "dn", "zr")
    bounds = {"upper": "2048", **dict.fromkeys(modes, "0")}
    gappa_certificate(template.render(bounds))
    reject_goal(template, bounds, upper="2047")

    for mode in modes:
        reject_goal(template, bounds, **{mode: "1"})


def observe(output):
    header = sources.header("pow_impl.hpp")
    source = header.read_bytes()
    root = parse(source)
    actions = {
        "pow_kernel": ("dx_c0", "observed_dx = dx;"),
        "pow_fast_reconstruct": ("z2", "fast_z = z;"),
        "pow_double_double": ("pp", "accurate_hi = lo6.hi; accurate_lo = lo6.lo;"),
    }
    insertions = {}

    for name, (variable, action) in actions.items():
        body, = [node.child_by_field_name("body") for node in find(root, "function_definition") if identifier(node) == name]
        declaration, = [node.parent for node in find(checked(body), "init_declarator") if identifier(node) == variable]
        insertions[declaration.start_byte] = action

        if name == "pow_fast_reconstruct":
            accepted, = index_body(body)[pattern("return upper * exp2_hi_val;")[0]]
            insertions[accepted.start_byte] = "accepted_fast = accepted;"

    for position, action in sorted(insertions.items(), reverse=True):
        probe = f"if (!support::is_constant_evaluated()) {{ {action} }}\n"
        source = source[:position] + probe.encode() + source[position:]

    output.write_bytes(source)
    print(f"power_dir={header.parent}")


def check_guard(root):
    functions = [node for node in find(root, "function_definition") if identifier(node) == "pow_impl"]
    doubling, = pattern("exp * 2.0")
    body, = [fn for fn in functions if doubling in index_body(checked(fn))]
    index = index_body(body)
    product, = index[doubling]
    magnitude, = index[pattern("const auto exp_abs = exp_bits.uintval() & ~FPBits_t::sign_mask;")[0]]
    declaration = product.parent.parent
    block = declaration.parent
    guard = block.parent

    if guard.type != "if_statement" or block != guard.child_by_field_name("consequence") or children(block)[0] != declaration:
        raise ArithmeticError("Exponent doubling must start the guarded branch")

    condition, = pattern("fraction_bits == 1 && exp_abs <= support::bit_cast<cpp::uint64_t>(1024.0)")

    if magnitude.end_byte > guard.start_byte or shape(guard.child_by_field_name("condition").child_by_field_name("value")) != condition:
        raise ArithmeticError("Missing magnitude bound before exponent doubling")
