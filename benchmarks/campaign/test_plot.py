import json
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import plot


def write_json(path, value):
    path.write_text(json.dumps(value))


def checksum(path, sidecar):
    sidecar.write_text(plot.digest(path) + "\n")


def fixture(directory, family=(), symbol="", variants=("ccmath_generic", "glibc_libm")):
    analysis = directory / "analysis"
    raw = directory / "raw"
    analysis.mkdir()
    raw.mkdir()
    host = {"cpu_model": "Fixture CPU", "system": "Test OS", "machine": "test",
            "virtualization": None, "logical_cpus": 4, "memory_bytes": 2**30,
            "affinity": [0, 1], "selected_cpu": 0, "compiler": "Fixture compiler"}
    write_json(directory / "host.json", host)
    cases = [{"implementation": name, "items_per_iteration": 4096} for name in variants]
    group = {"id": "f64/ordinary", "workload": "ordinary", "precision": "f64",
             "corpus_sha256": "1" * 64, "cases": cases}
    plan = {"phase": "pilot", "blocks": 2, "groups": [group], "binary_sha256": "2" * 64}

    if family:
        plan.update(phase="confirmatory", family_member=family[1], family_members=family)

    measurements = ["group,implementation,block,ns_per_result"]
    timings = []
    accuracy = []
    inputs, outputs = {}, {}

    for index, case in enumerate(cases):
        mean = 4.0 + index
        timings.append(case | {"mean_ns": mean, "ci_ns": [mean - 0.5, mean + 0.5]})

        for block, elapsed in enumerate([mean - 0.5, mean + 0.5], 1):
            measurements.append(f"f64/ordinary,{case['implementation']},{block},{elapsed}")

        for workload, scope in (("ordinary", "timed"), ("accuracy_edges", "edge")):
            variant = case["implementation"]
            stem = f"f64_{workload}"
            input_hash = group["corpus_sha256"] if scope == "timed" else "3" * 64
            output_hash = str(index + 4) * 64
            inputs[f"{stem}.inputs.bin"] = input_hash
            outputs[f"{stem}.{variant}.outputs.bin"] = output_hash
            accuracy.append({"precision": "f64", "workload": workload, "scope": scope,
                             "variant": variant, "input_sha256": input_hash, "output_sha256": output_hash,
                             "count": 4096, "exact": 4096 - index, "max_ulp": index,
                             "classification_mismatches": 0, "signed_zero_mismatches": 0})

    write_json(directory / "model.json", {"cases": [{"workload": "ordinary", "precision": "f64",
               "variant": c["implementation"], "symbol": symbol} for c in cases]})
    write_json(directory / "validation-manifest.json", {"inputs": inputs, "outputs": outputs})
    write_json(directory / "corpus.json", {"inputs": inputs})

    for name, key in (("host.json", "host_sha256"), ("model.json", "model_sha256"), ("corpus.json", "corpus_manifest_sha256"),
                      ("validation-manifest.json", "validation_manifest_sha256")):
        plan[key] = plot.digest(directory / name)

    write_json(directory / "plan.json", plan)

    (analysis / "observations.csv").write_text("\n".join(measurements) + "\n")
    raw_hashes = {}

    for number in range(1, 3):
        filename = f"block-{number:04d}.json"
        write_json(raw / filename, {"block": number})
        raw_hashes[filename] = plot.digest(raw / filename)

    contrasts = []

    if "glibc_libm" in variants:
        contrasts = [{"candidate": path, "reference": "glibc_libm", "change_pct": -20, "ci_pct": [-23, -16], "test": True}
                     for path in ("ccmath_generic", "ccmath_public", "ccmath_builtin", "builtin") if path in variants]

    summary_group = group | {"timings": timings, "contrasts": contrasts}
    plan_digest = plot.digest(directory / "plan.json")
    write_json(directory / "run.json", {"status": "complete", "completed_blocks": [1, 2], "plan_sha256": plan_digest,
               "raw_sha256": {f"raw/{name}": value for name, value in raw_hashes.items()}})
    summary = {"phase": plan["phase"], "blocks": 2, "groups": [summary_group], "plan_sha256": plan_digest,
               "run_sha256": plot.digest(directory / "run.json"), "raw_sha256": raw_hashes,
               "observations_sha256": plot.digest(analysis / "observations.csv")}

    if family:
        summary_group["contrasts"][0].update(difference_ns=-1.0, difference_ci_ns=[-1.0, -1.0],
                                             moving_difference_ci_ns={"3": None, "5": None}, p_holm=None, direction=None)
        summary.update(family_member=family[1], family_members=family,
                       family={"members": sorted(family), "plan_sha256": [
                           plan_digest if member == family[1] else "a" * 64 for member in sorted(family)]})

    write_json(analysis / "summary.json", summary)
    checksum(analysis / "summary.json", analysis / "summary.sha256")
    write_json(directory / "accuracy.json", {"complete": True, "binary_sha256": plan["binary_sha256"],
               "corpus_manifest_sha256": plan["corpus_manifest_sha256"],
               "validation_manifest_sha256": plan["validation_manifest_sha256"],
               "plan_sha256": plot.digest(directory / "plan.json"),
               "reference": {"library": "MPFR", "version": "fixture"}, "rows": accuracy})
    checksum(directory / "accuracy.json", directory / "accuracy.json.sha256")


class PlotTest(unittest.TestCase):
    def test_signatures_use_measured_inputs_and_outputs(self):
        group = {"precision": "f64", "workload": "asin_i32_ordinary", "timings": [{"symbol": "ccm::asin"}]}
        campaign = {"cases": {("f64", group["workload"], "ccmath_public"):
                              {"input_types": ["i32"], "output_types": ["f64"], "symbol": "ccm::asin"}}}
        label = plot.signature(campaign, group)
        self.assertIn("ccm::asin(", label)
        self.assertIn("32", label)
        self.assertTrue(label.endswith(" returns double"))
        self.assertEqual(plot.signature({"cases": {}}, group), "ccm::asin")
        legacy = group | {"workload": "ordinary", "timings": [{}]}
        self.assertEqual(plot.signature({"cases": {}}, legacy), "Ordinary powers (binary64)")

    def test_common_and_hard_runtime_pages_have_distinct_linear_charts(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory)
            campaign = plot.load_campaign(directory)
            common = campaign["summary"]["groups"][0]
            hard = common | {"workload": "ordinary_hard"}
            campaign["summary"]["groups"].append(hard)
            campaign["accuracy"] = None

            profiles = []

            for kind, figure in plot.pages(campaign, [campaign]):
                try:
                    if kind.endswith("timing-overview"):
                        profiles.append(figure.texts[0].get_text().split(":", 1)[0])
                        self.assertEqual(figure.axes[0].images[0].norm.vmin, 0)
                    elif kind.endswith("estimates"):
                        elapsed = figure.axes[0]
                        self.assertEqual(elapsed.get_xscale(), "linear")
                        self.assertEqual(elapsed.get_xlim()[0], 0)
                        self.assertEqual(len(elapsed.patches), 2)
                finally:
                    plot.plt.close(figure)

            self.assertEqual(profiles, ["Common inputs", "Hard inputs"])

    def test_archived_extension_only_campaign_has_no_math_figures(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory, symbol="ccm::ext::clamp")

            with self.assertRaisesRegex(ValueError, "No public math workloads"):
                plot.render([directory], directory / "figures")

            self.assertFalse((directory / "figures").exists())

    def test_report_pages_match_manifest(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory)
            figures = directory / "figures"
            plot.render([directory], figures)
            manifest = json.loads((figures / "manifest.json").read_text())
            self.assertEqual(manifest["png_dpi"], 180)
            self.assertEqual(len(manifest["pages"]), 6)
            report = figures / "benchmarks.md"
            self.assertEqual(manifest["markdown"], {"file": report.name, "sha256": plot.digest(report)})
            self.assertNotIn("pdf", manifest)
            self.assertFalse((figures / "benchmarks.pdf").exists())

            markdown = report.read_text(encoding="utf-8")
            self.assertIn("We use CCMath's generic implementation as the baseline for each function.", markdown)
            self.assertNotIn("[Back to top]", markdown)
            index, charts = markdown.split("## Index\n\n")[1].split("\n\n", 1)
            links = index.splitlines()
            self.assertEqual(len(links), len(manifest["pages"]))
            self.assertIn("Elapsed time by workload (binary64)", links[0])
            self.assertIn("Maximum finite ULP distance (binary64)", links[3])

            for page, link in enumerate(links, 1):
                self.assertTrue(link.endswith(f"(#chart-{page:03d})"))
                self.assertEqual(charts.count(f'<a name="chart-{page:03d}"></a>'), 1)

            images = [line for line in markdown.splitlines() if line.startswith("![")]
            self.assertEqual([line.partition("](")[2].removesuffix(")") for line in images],
                             [page["png"] for page in manifest["pages"]])
            self.assertIn("Elapsed time by workload (binary64)", images[0])
            self.assertIn("Mean time per result", images[1])
            self.assertIn("Maximum finite ULP distance (binary64)", images[3])

            for page in manifest["pages"]:
                self.assertEqual(page["sha256"], plot.digest(figures / page["png"]))

                for forbidden in ("Fixture CPU", "Fixture compiler", "Whiskers", "Dash =", "Dashed lines"):
                    self.assertFalse(any(forbidden in label for label in page["text"]))

            with self.assertRaises(ValueError):
                plot.render([directory], figures)

            rerender = directory / "rerender"
            plot.render([directory], rerender)
            self.assertEqual(manifest["pages"], json.loads((rerender / "manifest.json").read_bytes())["pages"])
            self.assertEqual(report.read_bytes(), (rerender / report.name).read_bytes())

    def test_back_to_top_follows_each_contiguous_function_block(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory, variants=("ccmath_generic",))
            campaign = plot.load_campaign(directory)
            group = campaign["summary"]["groups"][0]
            timing = group["timings"][0]
            campaign["summary"]["groups"] = [
                group | {"timings": [timing | {"symbol": symbol}]}
                for symbol in ("ccm::abs", "ccm::abs", "ccm::sqrt")
            ]
            figures = directory / "figures"

            with patch.object(plot, "load_campaign", return_value=campaign):
                plot.render([directory], figures)

            markdown = (figures / "benchmarks.md").read_text(encoding="utf-8")
            self.assertTrue(markdown.startswith("# CCMath benchmarks\n"))
            index, charts = markdown.split("## Index\n\n")[1].split("\n\n", 1)
            self.assertEqual([line for line in index.splitlines() if "ccm::" in line], [
                "- [ccm::abs](#chart-002)",
                "- [ccm::sqrt](#chart-006)",
            ])
            self.assertIn('<a name="chart-002"></a>\n\n![Mean time per result for ccm::abs]', charts)
            self.assertIn('<a name="chart-006"></a>\n\n![Mean time per result for ccm::sqrt]', charts)
            sections = markdown.split("[Back to top](#ccmath-benchmarks)")
            self.assertEqual(len(sections), 3)
            self.assertEqual(sections[0].count("Measurement blocks for ccm::abs"), 2)
            self.assertIn("Measurement blocks for ccm::sqrt", sections[1])
            self.assertIn("Maximum finite ULP distance", sections[2])

    def test_peer_only_report_omits_generic_baseline(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory, variants=("glibc_libm", "ccmath_builtin"))
            figures = directory / "figures"
            plot.render([directory], figures)
            markdown = (figures / "benchmarks.md").read_text(encoding="utf-8")
            self.assertNotIn("CCMath generic", markdown)
            self.assertIn("Mean time per result", markdown)

    def test_report_hides_public_and_builtin_values_and_contrasts(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            variants = ("ccmath_generic", "glibc_libm", "ccmath_builtin", "builtin", "ccmath_public", "ccmath_improved_public", "std")
            fixture(directory, variants=variants)
            figures = directory / "figures"
            plot.render([directory], figures)
            manifest = json.loads((figures / "manifest.json").read_text())
            labels = [label for page in manifest["pages"] for label in page["text"]]
            self.assertIn("CCMath generic (constant)", labels)
            self.assertIn("GNU libm", labels)
            self.assertNotIn("std", labels)
            self.assertFalse(any("builtin" in label.lower() for label in labels))
            self.assertFalse(any("public" in label.lower() for label in labels))

            raw = plot.load_campaign(directory)
            self.assertEqual([t["implementation"] for t in raw["summary"]["groups"][0]["timings"]], list(variants))
            self.assertIn("ccmath_public", {row["variant"] for row in raw["accuracy"]["rows"]})

            charts = plot.chart_campaign(raw)
            timings = charts["summary"]["groups"][0]["timings"]
            self.assertEqual([(t["implementation"], t["mean_ns"]) for t in timings],
                             [("ccmath_generic", 4), ("glibc_libm", 5)])
            self.assertEqual({row["variant"] for row in charts["accuracy"]["rows"]}, {"ccmath_generic", "glibc_libm"})
            self.assertEqual([c["candidate"] for c in charts["summary"]["groups"][0]["contrasts"]], ["ccmath_generic"])

    def test_hidden_only_campaign_has_evidence_manifest_without_charts(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory, variants=("ccmath_public", "ccmath_builtin", "builtin"))
            figures = directory / "figures"
            plot.render([directory], figures)
            manifest = json.loads((figures / "manifest.json").read_text())
            self.assertEqual(manifest["pages"], [])
            self.assertIsNone(manifest["markdown"])
            self.assertFalse((figures / "benchmarks.md").exists())
            self.assertIn("analysis/summary.json", manifest["sources"][0])

    def test_library_report_stays_bounded_and_allows_detail(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory)
            campaign = plot.load_campaign(directory)
            prototype = campaign["summary"]["groups"][0]
            reference = campaign["accuracy"]["rows"][0]
            groups, accuracy = [], []

            for i in range(25):
                symbol = f"ccm::signature_{i}"
                workload = f"signature_{i}_ordinary"
                group = prototype | {"id": f"f64/{workload}", "workload": workload}
                generic, reference_timing = prototype["timings"]
                group["timings"] = [
                    timing | {"symbol": symbol, "time_order": {"sd_ns": 0.1}}
                    for timing in (generic, reference_timing,
                                   generic | {"implementation": "ccmath_builtin", "mean_ns": 3},
                                   generic | {"implementation": "ccmath_public", "mean_ns": 4000})
                ]
                group["contrasts"] = prototype["contrasts"] + [
                    contrast | {"candidate": "ccmath_public"} for contrast in prototype["contrasts"]]
                groups.append(group)

                for timing in group["timings"]:
                    campaign["cases"]["f64", workload, timing["implementation"]] = {"symbol": symbol, "family": "basic"}
                    campaign["series"][group["id"], timing["implementation"]] = [(1, 4.0), (2, 5.0)]

                for variant in ("ccmath_builtin", "ccmath_generic", "ccmath_public"):
                    for scope, profile in (("timed", workload), ("edge", f"signature_{i}_edges")):
                        accuracy.append(reference | {"scope": scope, "workload": profile, "variant": variant,
                                        "channels": [reference | {"integer_mismatches": 0}],
                                        "output_mismatches": 0, "without_reference": 0})

            campaign["summary"]["groups"] = groups
            campaign["accuracy"]["rows"] = accuracy
            titles = []

            for name, figure in plot.pages(campaign, [campaign]):
                titles.append(name)
                self.assertFalse(any("public" in label.get_text().lower() for label in figure.findobj(plot.Text)))
                plot.plt.close(figure)

            self.assertEqual(titles, [
                "runtime-ccmath_generic-glibc_libm", "largest-changes-ccmath_generic-glibc_libm",
                "accuracy-timed-ccmath_generic", "accuracy-edge-ccmath_generic", "block-order",
            ])
            campaign["model"]["timing_references"] = ["glibc_libm", "mpfr", "openlibm"]

            for group in groups:
                group["timings"].append(group["timings"][1] | {"implementation": "mpfr", "mean_ns": 400})
                group["contrasts"].append(group["contrasts"][0] | {"reference": "mpfr", "change_pct": -99})
                campaign["series"][group["id"], "mpfr"] = [(1, 399), (2, 401)]

            inventory = plot.path_inventory(campaign, groups, "mpfr", "ccmath_generic")
            self.assertAlmostEqual(plot.time_ratio(inventory[0]), 0.01)
            overview = plot.path_overview(campaign, inventory, "mpfr", "ccmath_generic")
            self.assertIn("CCMath generic (constant)", overview.texts[0].get_text())
            labels = [text.get_text() for text in overview.findobj(plot.Text)]
            self.assertIn("Median ratio", labels)
            self.assertIn("Median (ns/result)", labels)
            self.assertFalse(any("Slowest calls" in label for label in labels))
            plot.plt.close(overview)

            groups[0]["timings"][-1]["time_order"] = {"sd_ns": 800}
            charts = plot.chart_campaign(campaign)
            mixed = next(plot.drift_overview(charts, charts["summary"]["groups"]))
            self.assertTrue(any("MPFR" in ax.get_title(loc="left") for ax in mixed.axes))
            plot.plt.close(mixed)

            pages = list(plot.pages(campaign, [campaign], symbols=["ccm::signature_7"]))
            self.assertIn("estimates", {name for name, _ in pages})

            for _, figure in pages:
                plot.plt.close(figure)

            campaign["model"]["timing_references"] = []
            campaign["accuracy"] = None

            for group in groups:
                group["timings"] = group["timings"][:1]
                group["contrasts"] = []

            pages = list(plot.pages(campaign, [campaign]))
            self.assertEqual([name for name, _ in pages], ["runtime-ccmath_generic", "block-order"])
            self.assertEqual(len(pages[0][1].axes), 1)
            self.assertTrue(all("CCMath public API" not in ax.get_title(loc="left") for ax in pages[1][1].axes))

            for _, figure in pages:
                plot.plt.close(figure)

    def test_detailed_timing_separates_slow_peers_with_linear_axes(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory)
            campaign = plot.load_campaign(directory)
            group = campaign["summary"]["groups"][0]
            peer = group["timings"][1]

            for implementation, mean in (("core_math", 39), ("gcem", 40), ("openlibm", 80)):
                group["timings"].append(peer | {"implementation": implementation, "mean_ns": mean, "ci_ns": None})
                campaign["series"][group["id"], implementation] = [(1, mean), (2, mean)]

            figures = {}

            for name, figure in plot.pages(campaign, [campaign], workloads=["ordinary"]):
                if name in ("estimates", "slow-estimates"):
                    self.addCleanup(plot.plt.close, figure)
                    figures[name] = figure
                else:
                    plot.plt.close(figure)

            main = figures["estimates"].axes[0]
            slow = figures["slow-estimates"].axes[0]
            self.assertEqual([bar.get_width() for bar in main.patches], [4, 5, 39])
            self.assertEqual([bar.get_width() for bar in slow.patches], [40, 80])
            self.assertEqual([label.get_text() for label in slow.get_yticklabels()], ["GCEM", "OpenLibm"])
            self.assertLess(main.get_xlim()[1], slow.get_xlim()[1])

            for axis in (main, slow):
                self.assertEqual(axis.get_xlim()[0], 0)
                self.assertEqual(axis.get_xscale(), "linear")

    def test_stale_or_incomplete_sources(self):
        for field in ("missing", "corpus", "binary", "raw", "observations", "host", "complete"):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as scratch:
                directory = Path(scratch)
                fixture(directory)
                path = directory / "accuracy.json"
                accuracy = json.loads(path.read_text())

                if field == "missing":
                    accuracy["rows"].pop()
                elif field == "corpus":
                    accuracy["rows"][0]["input_sha256"] = "f" * 64
                elif field == "binary":
                    accuracy["binary_sha256"] = "f" * 64
                elif field == "raw":
                    (directory / "raw" / "block-0002.json").write_text("{}")
                elif field == "observations":
                    (directory / "analysis" / "observations.csv").write_text("")
                elif field == "host":
                    write_json(directory / "host.json", {})
                else:
                    accuracy["complete"] = False

                write_json(path, accuracy)
                checksum(path, directory / "accuracy.json.sha256")

                with self.assertRaises(ValueError):
                    plot.render([directory], directory / "figures")

                self.assertFalse((directory / "figures").exists())

    def test_altered_plotted_statistics_rejected(self):
        for field in ("mean", "ci", "accuracy", "inconsistent_mean"):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as scratch:
                directory = Path(scratch)
                fixture(directory)
                path = directory / ("accuracy.json" if field == "accuracy" else "analysis/summary.json")
                record = json.loads(path.read_bytes())

                if field == "accuracy":
                    record["rows"][0]["max_ulp"] = 7
                elif field == "ci":
                    record["groups"][0]["contrasts"][0]["ci_pct"] = [-99, -98]
                else:
                    record["groups"][0]["timings"][0]["mean_ns"] = 400000

                write_json(path, record)

                if field == "inconsistent_mean":
                    checksum(path, directory / "analysis/summary.sha256")

                with self.assertRaisesRegex(ValueError, "Mean differs" if field == "inconsistent_mean" else "producer checksum"):
                    plot.render([directory], directory / "figures")

                self.assertFalse((directory / "figures").exists())

    def test_acquisition_record_and_raw_inventory(self):
        for field in ("completed_blocks", "plan_sha256", "raw_sha256", "run_record", "extra_raw"):
            with self.subTest(field=field), tempfile.TemporaryDirectory() as scratch:
                directory = Path(scratch)
                fixture(directory)
                path = directory / "run.json"
                run = json.loads(path.read_bytes())

                if field == "completed_blocks":
                    run[field] = [1]
                elif field == "plan_sha256":
                    run[field] = "a" * 64
                elif field == "raw_sha256":
                    run[field]["raw/block-0001.json"] = "a" * 64
                elif field == "extra_raw":
                    write_json(directory / "raw/block-0003.json", {})
                else:
                    run["ended_at"] = "altered"

                write_json(path, run)

                if field != "run_record":
                    path = directory / "analysis/summary.json"
                    summary = json.loads(path.read_bytes())
                    summary["run_sha256"] = plot.digest(directory / "run.json")
                    write_json(path, summary)
                    checksum(path, directory / "analysis/summary.sha256")

                with self.assertRaises(ValueError):
                    plot.load_campaign(directory)

    def test_display_one_analyzed_family_member(self):
        with tempfile.TemporaryDirectory() as scratch:
            directory = Path(scratch)
            fixture(directory, ["gcc", "clang"])
            campaign = plot.load_campaign(directory)
            self.assertEqual(campaign["summary"]["family_member"], "clang")
            plot.render([directory], directory / "figures")
            self.assertTrue((directory / "figures/benchmarks.md").is_file())
            path = directory / "analysis/summary.json"
            summary = campaign["summary"]
            summary["family"]["members"] = ["gcc"]
            write_json(path, summary)
            checksum(path, directory / "analysis/summary.sha256")

            with self.assertRaisesRegex(ValueError, "family differs"):
                plot.load_campaign(directory)


if __name__ == "__main__":
    unittest.main()
