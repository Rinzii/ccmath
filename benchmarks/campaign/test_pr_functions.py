from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

from pr_functions import changed_functions


PUBLIC = "include/ccmath/math/basic/multiple.hpp"
PRIVATE = "include/ccmath/math/basic/__multiple/kernel.hpp"
OTHER = "include/ccmath/math/basic/other.hpp"
EXT = "include/ccmath/ext/extension.hpp"
SHARED = "include/ccmath/__internal/support/common.hpp"


def run(root, *args, stdin=None):
    return subprocess.check_output(["git", "-C", str(root), *args], input=stdin).strip()


class ChangedFunctionsTest(unittest.TestCase):
    def setUp(self):
        directory = TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.root = Path(directory.name)
        run(self.root, "init", "-q")
        self.sources = {
            PRIVATE: "namespace internal { int kernel(int x) { return x + 1; } }\n",
            SHARED: "struct common {};\n",
            PUBLIC: '#include "ccmath/math/basic/__multiple/kernel.hpp"\n'
                    '#include "ccmath/__internal/support/common.hpp"\n'
                    "namespace ccm {\n"
                    "inline int primary(int x) { return internal::kernel(x); }\n"
                    "inline int unrelated(int x) { return 2*x; }\n"
                    "inline int alias(int x) { return ccm::primary(x); }\n}\n",
            OTHER: "namespace ccm { inline int only(int x) { return x; } }\n",
            EXT: "namespace ccm::ext::unsafe { inline int helper(int x) { return ccm::primary(x); } }\n",
        }
        self.old = self.tree(self.sources)
        self.set_base(self.old)

    def tree(self, sources):
        run(self.root, "read-tree", "--empty")

        for path, text in sources.items():
            blob = run(self.root, "hash-object", "-w", "--stdin", stdin=text.encode()).decode()
            run(self.root, "update-index", "--add", "--cacheinfo", "100644", blob, path)

        return run(self.root, "write-tree").decode()

    def set_base(self, tree):
        run(self.root, "update-ref", "refs/fixture/base", tree)
        run(self.root, "symbolic-ref", "HEAD", "refs/fixture/base")

    def changes(self, **files):
        sources = {**self.sources, **files}
        head = self.tree({k: v for k, v in sources.items() if v is not None})

        return changed_functions(self.root, self.root, self.old, head)

    def test_changes_only_the_public_function_and_its_alias(self):
        changed = self.sources[PUBLIC].replace("internal::kernel(x)", "internal::kernel(x+1)")
        expected = {"ccm::primary", "ccm::alias"}
        self.assertEqual(self.changes(**{PUBLIC: changed}), (expected, expected))

    def test_public_addition_removal_and_rename(self):
        renamed = self.sources[OTHER].replace("only", "replacement")
        old, new = self.changes(**{OTHER: None, "include/ccmath/math/basic/renamed.hpp": renamed})
        self.assertEqual(old, {"ccm::only"})
        self.assertEqual(new, {"ccm::replacement"})

    def test_extension_changes_select_neither_side(self):
        self.assertEqual(self.changes(**{EXT: None}), (set(), set()))
        self.assertEqual(self.changes(**{EXT: self.sources[EXT].replace("primary", "alias")}), (set(), set()))

    def test_extension_namespace_in_a_math_header_is_excluded(self):
        self.sources[PUBLIC] += self.sources[EXT]
        self.sources[OTHER] = self.sources[OTHER].replace("return x", "return ccm::ext::unsafe::helper(x)")
        self.old = self.tree(self.sources)
        self.set_base(self.old)
        changed = self.sources[PUBLIC].replace(self.sources[EXT], self.sources[EXT].replace("primary", "alias"))
        self.assertEqual(self.changes(**{PUBLIC: changed}), (set(), set()))
        expected = {"ccm::primary", "ccm::alias"}
        self.assertEqual(self.changes(**{PRIVATE: self.sources[PRIVATE].replace("+ 1", "+ 2")}), (expected, expected))

    def test_new_function_without_descriptor(self):
        source = self.sources[OTHER] + "namespace ccm { int new_api() { return 1; } }\n"
        self.assertEqual(self.changes(**{OTHER: source}), (set(), {"ccm::new_api"}))

    def test_preprocessor_branch_inside_one_definition(self):
        original = self.sources[PUBLIC].replace("return 2*x;", "\n#if VERSION == 1\nreturn 2*x;\n#endif\n")
        self.old = self.tree({**self.sources, PUBLIC: original})
        self.set_base(self.old)
        expected = {"ccm::unrelated"}
        self.assertEqual(self.changes(**{PUBLIC: original.replace("VERSION == 1", "VERSION == 2")}), (expected, expected))

    def test_private_local_implementation_and_shared_infrastructure(self):
        expected = {"ccm::primary", "ccm::alias"}
        self.assertEqual(self.changes(**{PRIVATE: self.sources[PRIVATE].replace("+ 1", "+ 2")}), (expected, expected))
        self.assertEqual(self.changes(**{SHARED: "struct common { int x; };\n"}), (set(), set()))

    def test_comments_and_unrelated_files(self):
        changed = self.sources[PUBLIC].replace("2*x", "2 * x /* adjusted wording */")
        self.assertEqual(self.changes(**{PUBLIC: changed, "doc.md": "updated"}), (set(), set()))

    def test_nested_public_calls_and_lexical_lookup(self):
        self.sources[OTHER] = """namespace ccm {
          int nested(int x) { int part = x - ::ccm::primary(x); return part; }
          int recursive(int x) { return unrelated(nested(x)); }
          int foreign(int x) { return other::primary(std::primary(x)); }
          int member(Thing x) { return x.primary() + x->primary(); }
          int imported(int x) { using std::primary; return primary(x); }
        }"""
        self.old = self.tree(self.sources)
        self.set_base(self.old)
        expected = {"ccm::primary", "ccm::alias", "ccm::nested", "ccm::recursive"}
        self.assertEqual(self.changes(**{PRIVATE: self.sources[PRIVATE].replace("+ 1", "+ 2")}), (expected, expected))
        expected = {"ccm::unrelated", "ccm::recursive"}
        self.assertEqual(self.changes(**{PUBLIC: self.sources[PUBLIC].replace("2*x", "3*x")}), (expected, expected))

    def test_math_policy_tracks_consumers_but_skips_unused_includes(self):
        policy = "include/ccmath/__internal/math/policy/split.hpp"
        self.sources[policy] = "namespace ccm::detail { int split(int x) { return x; } }"
        include = '#include "ccmath/__internal/math/policy/split.hpp"\n'
        self.sources[PRIVATE] = include + "namespace internal { int kernel(int x) { return ccm::detail::split(x); } }"
        self.sources[OTHER] = include + self.sources[OTHER]
        self.old = self.tree(self.sources)
        self.set_base(self.old)
        expected = {"ccm::primary", "ccm::alias"}
        self.assertEqual(self.changes(**{policy: self.sources[policy].replace("return x;", "return x+1;")}),
                         (expected, expected))

    def test_private_table_tracks_the_value_used_by_a_kernel(self):
        table = "include/ccmath/math/basic/__multiple/table.hpp"
        self.sources[table] = "namespace internal { constexpr auto offsets = Table{Entry{1}}; }"
        include = '#include "ccmath/math/basic/__multiple/table.hpp"\n'
        self.sources[PRIVATE] = include + self.sources[PRIVATE].replace("x + 1", "offsets[x]")
        self.sources[OTHER] = include + self.sources[OTHER].replace("return x", "return Table{Entry{x}}.value")
        self.old = self.tree(self.sources)
        self.set_base(self.old)
        expected = {"ccm::primary", "ccm::alias"}
        self.assertEqual(self.changes(**{table: self.sources[table].replace("Entry{1}", "Entry{2}")}), (expected, expected))

    def test_moved_base_resolves_old_lines_at_merge_base(self):
        self.set_base(self.tree({**self.sources, PUBLIC: self.sources[PUBLIC].replace("alias", "moved_alias")}))
        old, new = self.changes(**{PUBLIC: self.sources[PUBLIC].replace("internal::kernel(x)", "x+3")})
        self.assertEqual(old, {"ccm::primary"})
        self.assertEqual(new, {"ccm::primary", "ccm::alias"})


if __name__ == "__main__":
    unittest.main()
