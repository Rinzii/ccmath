(() => {
	const {element, svg, swatch, number, speedChange, highlight, measuredQuality, clockNote} = benchDisplay;
	const view = document.querySelector("#benchmark-view");
	const report = JSON.parse(document.querySelector("#benchmark-snapshot").textContent);
	const assets = new URL("measurements/", document.currentScript.src);
	const host = view.querySelector(".bench-host");
	const results = view.querySelector("#bench-results");
	const build = view.querySelector("#bench-build");
	const type = view.querySelector("#bench-type");
	const metric = view.querySelector("#bench-metric");
	const input = view.querySelector("#bench-input");
	const functions = view.querySelector("#bench-functions");
	const inspect = view.querySelector("#bench-inspect");
	const individual = view.querySelector("#bench-scale-by-function");
	const libraries = view.querySelector(".bench-libraries");
	const chart = view.querySelector(".bench-chart");
	const readout = view.querySelector(".bench-values");
	const details = view.querySelector(".bench-details");
	const providers = report.order;
	const groups = {featured: "Highlights", ...report.families};
	const metrics = {
		batch: ["Reciprocal throughput", "throughput", "ns"],
		latency: ["Scalar latency", "latency", "ns"],
		rate: ["Throughput", "throughput", "M/s"],
		batchCycles: ["Batch cycles", "throughput", "cycles"],
		chainCycles: ["Latency cycles", "latency", "cycles"]
	};

	const enabled = new Set(["ccmath_public", "ccmath_generic", "ccmath_deterministic", "platform", "ccmath_pointer",
		"glibc_libm", "amd_libm", "intel_libm", "llvm_libc", "arm_libm", "musl", "core_math", "openlibm"]);
	let cases, samples, names, visible, mode, unit, selected, preferred;
	let generation = 0;

	function options(select, values, preferred = select.value) {
		select.replaceChildren(...Object.entries(values).map(([id, label]) => new Option(label, id)));
		if (Object.hasOwn(values, preferred)) select.value = preferred;
		select.parentElement.hidden = select.options.length < 2;
	}

	benchDisplay.addPatterns(view, report);
	for (const key of providers) {
		const label = element("label");
		const box = element("input");
		box.type = "checkbox";
		box.value = key;
		box.checked = enabled.has(key);
		box.addEventListener("change", () => {
			if (box.checked) {
				enabled.add(key);
				preferred = key;
			} else enabled.delete(key);

			update();
		});
		label.append(box, swatch(key), report.providers[key]);
		libraries.append(label);
	}

	function measurement(name, key) {
		const row = cases[name][key]?.[mode];
		return unit === "cycles" && row?.[6] === undefined ? undefined : row;
	}

	function estimate(row) {
		if (unit === "M/s") return [1000 / row[0], 1000 / row[2], 1000 / row[1]];

		if (unit === "cycles") return [row[6]];

		return row.slice(0, 3);
	}

	function libraryName(key) {
		if (key !== "platform") return report.providers[key];

		return report.runs[build.value].standardLibrary ?? report.providers[key];
	}

	function isBaseline(key) {
		return key === report.baselines[key];
	}

	function baselineLabel(key) {
		return key === "ccmath_pointer" ? "Pointer baseline" : "API baseline";
	}

	function linkedCode(name, key) {
		const {call = libraryName(key), linked} = cases[name][key];
		const loop = linked?.[mode];
		if (!loop?.calls) return call + " / Linked code unavailable";

		const evidence = [];
		if (loop.calls.length) evidence.push("static call targets " + loop.calls.map(target => target.split("(")[0]).join(", "));

		if (loop.imports?.length) evidence.push("import loads " + loop.imports.join(", "));

		if (loop.instructions.length) evidence.push("instructions " + loop.instructions.join(", "));

		return call + " / " + (evidence.length ? evidence.join(" / ") : "No out-of-line call identified");
	}

	function select(name) {
		selected = name;
		inspect.value = name;
		for (const group of chart.querySelectorAll("[data-function]")) {
			group.classList.toggle("is-selected", group.dataset.function === name);
		}

		readout.replaceChildren(element("strong", name.replaceAll("_", " ")));
		for (const key of visible) {
			const row = measurement(name, key);
			if (!row) continue;

			const tone = unit !== "cycles" && cases[name][key].direction?.[mode];
			const item = element("span");
			const label = element("span", libraryName(key));
			label.className = "bench-library";
			item.append(swatch(key), label, element("span", number(estimate(row)[0]) + " " + unit));
			if (unit !== "cycles") {
				const delta = isBaseline(key) ? baselineLabel(key) : speedChange(row[3]);
				const comparison = element("span");
				comparison.className = "bench-change";
				if (!isBaseline(key)) comparison.title = "vs " + libraryName(report.baselines[key]);
				comparison.append(highlight(delta, tone));
				item.append(comparison);
			}

			const sample = measuredQuality(cases[name][key], mode);
			const quality = sample?.[4];
			if (quality === "disagreement" || quality === "over 1 ULP") {
				item.append(highlight(quality, "warning"));
			}

			if (sample?.[5]) item.append(highlight(sample[5] + " batch/chain differences", "warning"));

			readout.append(item);
		}

		if (readout.childElementCount === 1) readout.append("No measurement for this selection.");

		const run = report.runs[build.value];
		const sample = samples[name];
		const query = new URLSearchParams({build: build.value, case: sample.case, profile: input.value === "application" ? "ordinary" : input.value, mode});
		const keys = visible.filter(key => measurement(name, key));
		const focus = keys.includes(preferred) ? preferred : keys.includes("platform") ? "platform" :
			keys.find(key => !isBaseline(key)) ?? keys[0];
		if (report.baselines[focus] === "ccmath_pointer") query.set("path", "native");
		else if (focus === "ccmath_simd" || focus === "ccmath_no_simd") query.set("path", "simd");

		if (focus && !isBaseline(focus)) query.set("peer", focus);

		const explore = view.querySelector("#bench-open");
		explore.href = "benchmarks.html#" + query;
		explore.textContent = "Explore " + name.replaceAll("_", " ") + (query.has("peer") ? " with " + libraryName(focus) : "");

		const context = [sample.count.toLocaleString("en-US") + " input tuples",
			sample.distinct.toLocaleString("en-US") + " distinct"];
		if (sample.focus && input.value !== "structured") context.push(sample.focus);

		if (input.value === "holdout") context.push("Same domain as common inputs, independent seed");

		const worker = run.workers?.find(item => item.number === sample.shard);
		if (worker) {
			context.push("Runner " + worker.number, worker.cpu);
			if (worker.core != null) context.push("CPU " + worker.core);

			if (worker.quiet === false) context.push(worker.load.toFixed(1) + "% load at start");
		}

		const corpus = element("div", context.join(" / "));
		corpus.className = "bench-linked";
		readout.append(corpus);

		for (const key of ["ccmath_public", "platform"]) {
			if (!visible.includes(key) || !measurement(name, key)) continue;

			const source = element("div", linkedCode(name, key));
			source.className = "bench-linked";
			readout.append(source);
		}
	}

	function scale(maximum) {
		if (!maximum) return 0;

		const power = 10 ** Math.floor(Math.log10(maximum / 4));
		const step = [1, 1.25, 1.5, 2, 2.5, 3, 4, 5, 6, 8, 10].find(v => v * power * 4 >= maximum);
		return 4 * step * power;
	}

	function axis(container, left, right, bottom, height, limit, labels = container) {
		for (let i = 0; i <= 4; ++i) {
			const y = bottom - height * i / 4;
			container.append(svg("line", {x1: left, y1: y, x2: right, y2: y}));
			labels.append(svg("text", {x: left - 5, y: y + 4, "text-anchor": "end", class: "bench-tick"}, number(i * limit / 4)));
		}

		labels.append(svg("line", {x1: left, y1: bottom, x2: left, y2: bottom - height}));
	}

	function draw() {
		if (results.hidden) return;

		const split = individual.checked;
		const upper = names.map(name => Math.max(0, ...visible.flatMap(key => {
			const row = measurement(name, key);
			return row ? estimate(row) : [];
		})));
		const common = scale(Math.max(...upper));
		const margin = split ? Math.max(30, ...upper.map(value => {
			const ceiling = scale(value);
			return Math.max(...[1, 2, 3, 4].map(i => number(ceiling * i / 4).length)) * 7 + 9;
		})) : 58;
		const longest = Math.max(...names.map(name => name.length));
		const step = split ? Math.max(108, longest * 8 + 18, margin + 16 + visible.length * 12)
			: Math.max(58, longest * 6 + 12, 12 + visible.length * 9);
		const origin = split ? 0 : margin;
		const width = Math.max(chart.clientWidth, split ? step : step * names.length + origin + 6);
		const cols = split ? Math.min(names.length, Math.floor(width / step)) : names.length;
		const slot = (width - origin - (split ? 0 : 6)) / cols;
		const bar = Math.min(24, (slot - (split ? margin + 14 : 12)) / visible.length);
		const height = split ? 128 : 194;
		const bottom = height + (split ? 43 : 18);
		const stride = bottom + (split ? 21 : longest * 6 + 26);
		const plot = svg("svg", {width, height: stride * Math.ceil(names.length / cols), "data-columns": cols,
			role: "img", "aria-label": metrics[metric.value][0] + " by function. Values are in the measurements table."});
		let pinned = false;
		plot.addEventListener("pointerleave", () => { pinned = false; });
		names.forEach((name, index) => {
			const left = origin + slot * (index % cols);
			const top = stride * Math.floor(index / cols);
			const center = (slot + (split ? margin - 6 : 0)) / 2;
			const ceiling = split ? scale(upper[index]) : common;
			const group = svg("g", {"data-function": name, transform: "translate(" + left + " " + top + ")"});
			group.append(svg("rect", {width: slot, height: stride - 4, class: "bench-highlight"}));
			if (split) {
				group.append(svg("text", {x: slot / 2, y: 20, "text-anchor": "middle"}, name.replaceAll("_", " ")));
				if (ceiling) axis(group, margin, slot - 6, bottom, height, ceiling);
				else group.append(svg("text", {x: slot / 2, y: bottom - height / 2, "text-anchor": "middle"}, "N/A"));
			} else {
				group.append(svg("text", {transform: "translate(" + center + " " + (bottom + stride) / 2 + ") rotate(-48)",
					"text-anchor": "middle", "dominant-baseline": "central"}, name.replaceAll("_", " ")));
			}

			visible.forEach((key, i) => {
				const row = measurement(name, key);
				if (!row) return;

				const [value, low, high] = estimate(row);
				const h = value * height / ceiling;
				const x = center + bar * (i - visible.length / 2);
				const rect = svg("rect", {x, y: bottom - h, width: bar - 1, height: h, fill: "url(#bench-" + key + ")"});
				const delta = unit === "cycles" || isBaseline(key) ? "" : " / " + speedChange(row[3]) + " vs " + libraryName(report.baselines[key]);
				rect.append(svg("title", {}, name + " / " + libraryName(key) + " / " + number(value) + " " + unit + delta));
				rect.addEventListener("click", () => { preferred = key; });
				group.append(rect);
				if (low !== undefined) {
					const mid = x + (bar - 1) / 2;
					const top = bottom - high * height / ceiling;
					const base = bottom - low * height / ceiling;
					group.append(svg("path", {class: "bench-interval",
						d: "M" + mid + " " + top + "V" + base + "m-2 0h4M" + (mid - 2) + " " + top + "h4"}));
				}
			});

			group.addEventListener("pointermove", () => {
				if (!pinned && selected !== name) select(name);
			});
			group.addEventListener("click", () => {
				pinned = true;
				select(name);
			});
			plot.append(group);
		});

		if (split) {
			chart.onscroll = null;
		} else {
			const labels = svg("svg", {width: origin + 1, height: stride, class: "bench-shared-axis"});
			labels.append(svg("rect", {width: origin, height: stride}));
			const grid = svg("svg", {width, height: bottom + 6});
			axis(grid, origin, width - 4, bottom, height, common, labels);
			plot.prepend(grid);
			plot.append(labels);
			chart.onscroll = () => labels.setAttribute("x", chart.scrollLeft);
		}

		chart.replaceChildren(plot);
		select(names.includes(selected) ? selected : names[0]);
		reveal();
	}

	function reveal() {
		const bounds = chart.getBoundingClientRect();
		const current = chart.querySelector(".is-selected").getBoundingClientRect();
		const margin = chart.querySelector(".bench-shared-axis")?.width.baseVal.value ?? 0;
		const left = current.left - bounds.left - margin;
		const right = current.right - bounds.left - chart.clientWidth;
		chart.scrollLeft += Math.min(0, left) + Math.max(0, right);
		const top = current.top - bounds.top;
		const bottom = current.bottom - bounds.top - chart.clientHeight;
		chart.scrollTop += Math.min(0, top) + Math.max(0, bottom);

		if (chart.onscroll) chart.onscroll();
	}

	inspect.addEventListener("change", () => {
		select(inspect.value);
		reveal();
	});

	chart.addEventListener("keydown", event => {
		const columns = Number(chart.firstChild.dataset.columns);
		const offsets = {ArrowLeft: -1, ArrowRight: 1, ArrowUp: -columns, ArrowDown: columns};
		if (!Object.hasOwn(offsets, event.key) && event.key !== "Home" && event.key !== "End") return;

		event.preventDefault();
		const next = names.indexOf(selected) + offsets[event.key];
		select(event.key === "Home" ? names[0] : event.key === "End" ? names.at(-1) : names[next] ?? selected);
		reveal();
	});

	function interval(value, low, high, format = number) {
		const cell = element("span");
		cell.append(value, element("small", "[" + format(low) + ", " + format(high) + "]"));
		return cell;
	}

	function table() {
		if (results.hidden) return;

		const accuracy = names.some(name => visible.some(key => measurement(name, key) && measuredQuality(cases[name][key], mode)));
		details.querySelector("summary").textContent = accuracy ? "Measurements and accuracy" : "Measurements";
		if (!details.open) return;

		const intervals = unit !== "cycles";
		const speedups = intervals && visible.some(key => !isBaseline(key));
		const headings = ["Function", "Library", "Median " + unit];
		if (speedups) headings.push("Speed change");

		if (accuracy) headings.push("p99 / max ULP", "Non-finite / ±0", "MPFR sample");

		const run = report.runs[build.value];
		const revision = run.commit.slice(0, 12) + (run.dirty ? " with local changes" : "");
		const notes = [];
		if (intervals) notes.push("Brackets show 95% bootstrap intervals.");

		if (speedups) notes.push("+25% means 1.25× as fast.");

		if (accuracy) notes.push("ULP errors use the worst output. Non-finite and ±0 count disagreements.");

		if (run.timing && intervals) {
			const timing = run.timing;
			notes.push("Across this build, wall time exceeded CPU time by over 10% in " +
				timing.over_10_percent.toLocaleString("en-US") + " of " + timing.observations.toLocaleString("en-US") + " samples." + clockNote(timing));
		}

		view.querySelector(".bench-method").textContent = notes.join(" ");
		const versions = visible.filter(key => run.libraries?.[key]?.version)
			.map(key => libraryName(key) + " " + run.libraries[key].version);
		view.querySelector(".bench-build-info").textContent = [revision, run.flags.join(" "), ...versions].join(" / ");

		const grid = element("table");
		const header = grid.createTHead().insertRow();
		for (const heading of headings) {
			const th = element("th", heading);
			th.scope = "col";
			header.append(th);
		}

		for (const name of names) {
			const body = grid.createTBody();
			for (const key of visible) {
				const row = measurement(name, key);
				if (!row) continue;

				const [median, low, high] = estimate(row);
				const tone = speedups && cases[name][key].direction?.[mode];
				const value = number(median);
				const values = [libraryName(key), intervals ? interval(value, low, high) : value];

				if (speedups) {
					const change = highlight(speedChange(row[3]), tone);
					const speed = isBaseline(key) ? baselineLabel(key) : interval(change, row[4], row[5], speedChange);
					if (!isBaseline(key)) speed.title = "vs " + libraryName(report.baselines[key]);
					values.push(speed);
				}

				if (accuracy) {
					const error = measuredQuality(cases[name][key], mode);
					if (error) {
						const [p99, max, nonfinite, signs, category, changed] = error;
						const label = changed ? category + " / " + changed + " batch/chain differences" : category;
						values.push(highlight(number(p99) + " / " + number(max), max > 1 && "warning"),
							highlight(nonfinite + " / " + signs, (nonfinite || signs) && "warning"),
							highlight(label, (changed || category === "over 1 ULP" || category === "disagreement") && "warning"));
					} else {
						values.push("N/A", "N/A", "N/A");
					}
				}

				const tr = body.insertRow();
				const th = element("th", name.replaceAll("_", " "));
				th.scope = "row";
				tr.append(th);

				for (const [i, value] of values.entries()) {
					const td = tr.insertCell();
					td.append(value);
					td.dataset.label = headings[i + 1];
				}
			}
		}

		view.querySelector(".bench-table").replaceChildren(grid);
	}

	function loadProfiles(panels, request) {
		results.hidden = true;
		view.setAttribute("aria-busy", "true");
		host.textContent = "Loading measurements…";
		const script = element("script");
		const url = new URL(build.value + "/overview-" + type.value + ".js", assets);
		url.searchParams.set("v", report.summarySha256.slice(0, 12));
		script.src = url.href;
		script.onload = script.onerror = () => {
			script.remove();
			if (script.records) Object.assign(panels, script.records);

			if (request !== generation) return;

			if (panels[input.value]) {
				update();
				return;
			}

			view.setAttribute("aria-busy", "false");
			const retry = element("button", "Retry");
			retry.type = "button";
			retry.addEventListener("click", update);
			host.replaceChildren("Could not load these measurements. ", retry);
		};
		document.head.append(script);
	}

	function update() {
		const request = ++generation;
		const run = report.runs[build.value];
		const types = Object.fromEntries(Object.entries(report.types).filter(([key]) => run.series[key]));
		options(type, types, type.value || "f64");
		const panels = run.series[type.value];
		const profiles = Object.fromEntries(Object.entries(report.profiles).filter(([key]) => Object.hasOwn(panels, key)));
		options(input, profiles, profiles[input.value] ? input.value : "ordinary");
		if (!panels[input.value]) {
			loadProfiles(panels, request);
			return;
		}

		({cases, samples} = panels[input.value]);
		results.hidden = false;

		const choices = {};
		for (const [key, label] of Object.entries(groups)) {
			const matching = Object.keys(cases).filter(name => run.families[name] === key);
			if (key === "featured" && report.featured.some(name => cases[name]) || matching.length) choices[key] = label;
		}

		const application = input.value === "application" || input.value === "structured";
		if (!application) choices.all = "All functions (" + Object.keys(cases).length + ")";
		options(functions, choices);
		names = functions.value === "featured" ? report.featured.filter(name => cases[name])
			: Object.keys(cases).filter(name => functions.value === "all" || run.families[name] === functions.value).sort();

		const measurements = {};
		for (const [id, [label, kind, u]] of Object.entries(metrics)) {
			if (application && kind === "latency") continue;

			if (u === "cycles" && !names.some(name => cases[name].ccmath_public[kind]?.length > 6)) continue;

			measurements[id] = label;
		}

		options(metric, measurements);
		[, mode, unit] = metrics[metric.value];
		const available = providers.filter(key => names.some(name => measurement(name, key)));
		visible = available.filter(key => enabled.has(key));
		if (!visible.length) {
			enabled.add("ccmath_public");
			visible = ["ccmath_public"];
		}

		const total = names.length;
		names = names.filter(name => visible.some(key => measurement(name, key)));
		options(inspect, Object.fromEntries(names.map((name, i) => [name, name.replaceAll("_", " ") + " (" + (i + 1) + " of " + names.length + ")"])));

		for (const box of libraries.querySelectorAll("input")) {
			if (box.value === "platform") box.parentElement.lastChild.textContent = libraryName(box.value);

			box.parentElement.title = run.libraries?.[box.value]?.version ?? "";
			box.parentElement.hidden = !available.includes(box.value);
			box.checked = enabled.has(box.value);
			box.disabled = visible.length === 1 && visible.includes(box.value);
		}

		const precision = type.value === "ld" ? " / " + run.longDoubleBits + " significand bits" : "";
		const date = element("time", run.date);
		const compiler = report.runs.length === 1 ? " / " + run.name : "";
		host.replaceChildren(element("strong", run.cpu), compiler + " / " + run.runtime + " / ", date, precision);

		const units = unit === "M/s" ? "million results/s" : unit + (application ? "/result" : "/call");
		const control = unit === "cycles" ? run.identityCycles?.[type.value] : run.identity[type.value];
		const scope = mode === "latency" ? " Includes the dependent load." : "";
		const intervals = unit === "cycles" ? " Compare only within one runner." : " Whiskers show 95% intervals.";
		const coverage = names.length < total ? " " + names.length + " of " + total + " measured." : "";
		const scaleNote = view.querySelector(".bench-scale");
		const direction = unit === "M/s" ? "↑ Higher is better" : "↓ Lower is better";
		scaleNote.replaceChildren(element("strong", direction), "Median " + units + " over " + run.blocks + " paired runs." + scope + intervals + coverage);
		if (mode === "latency" && control) {
			const link = element("a", "Identity chain " + number(control) + " " + unit);
			link.href = "benchmarks.html#" + new URLSearchParams({build: build.value, case: "identity_" + type.value, mode});
			scaleNote.append(" ", link);
		}

		view.querySelector(".bench-key").hidden = unit === "cycles" || !visible.some(key => !isBaseline(key));
		view.querySelector(".bench-reference").textContent = visible.some(key => report.baselines[key] === "ccmath_pointer")
			? "vs CCMath default. Native libraries use the CCMath pointer baseline."
			: "vs CCMath default.";

		draw();
		table();
		view.setAttribute("aria-busy", "false");
	}

	options(build, Object.fromEntries(report.runs.map((run, i) => {
		const duplicate = report.runs.some((other, index) => index !== i && other.name === run.name);
		return [i, duplicate ? run.name + " / " + run.cpu : run.name];
	})));
	view.querySelector(".bench-settings").addEventListener("change", update);
	individual.addEventListener("change", update);
	details.addEventListener("toggle", table);
	view.hidden = false;
	update();
	new ResizeObserver(draw).observe(chart);
})();
