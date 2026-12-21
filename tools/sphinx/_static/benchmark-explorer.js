(() => {
	const {element, svg, swatch, number, speedChange, highlight, measuredQuality, clockNote} = benchDisplay;
	const root = document.getElementById("bench-explorer");
	const catalog = JSON.parse(document.getElementById("benchmark-catalog").textContent);
	const assets = new URL("measurements/", document.currentScript.src || document.baseURI);
	const byId = id => document.getElementById("ex-" + id);
	const controls = ["build", "case", "profile", "path", "mode", "baseline", "peer", "filter", "margin", "clock", "screen", "sort"];
	const api = "ccmath_public";
	const pointer = "ccmath_pointer";
	const packs = "ccmath_simd";
	const disabled = "ccmath_no_simd";
	const cache = new Map();
	const intervals = new WeakMap();
	const modes = {throughput: "Batch throughput", latency: "Dependency-chain latency"};
	const paths = {direct: "Direct calls", native: "Math libraries (pointer)", simd: "SIMD"};
	const value = id => byId(id).value;
	let run, signature, entry, draws, sample, providers, reference, peer, mode, shown;
	let generation = 0;

	benchDisplay.addPatterns(root, catalog);

	function load(key) {
		const path = value("build") + "/" + key;
		const url = new URL(path + ".js", assets);
		url.searchParams.set("v", catalog.summarySha256.slice(0, 12));
		if (cache.has(url.href)) return cache.get(url.href);

		const encoded = document.getElementById("records-" + path);
		if (encoded) {
			const bytes = Uint8Array.from(atob(encoded.textContent), character => character.charCodeAt(0));
			const decoded = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("gzip"));
			cache.set(url.href, new Response(decoded).json());
			return cache.get(url.href);
		}

		cache.set(url.href, new Promise((resolve, reject) => {
			const script = element("script");
			script.src = url.href;
			script.onload = script.onerror = () => {
				script.remove();
				if (script.records) resolve(script.records);
				else {
					cache.delete(url.href);
					reject(new Error("Could not load measurements. Reload the page or download the ZIP."));
				}
			};

			document.head.append(script);
		}));

		return cache.get(url.href);
	}

	function options(id, labels, preferred, hideSingle = false) {
		const select = byId(id);
		const selected = preferred ?? select.value;
		select.replaceChildren(...Object.entries(labels).map(([key, label]) => new Option(label, key)));
		if (Object.hasOwn(labels, selected)) select.value = selected;

		select.parentElement.hidden = hideSingle && select.options.length < 2;
		select.disabled = select.options.length < 2;
	}

	function library(key) {
		return key === "platform" ? run.standardLibrary : catalog.providers[key];
	}

	function heading(key) {
		const label = element("span");
		label.className = "ex-library";
		label.append(swatch(key), library(key));
		return label;
	}

	function saveLink() {
		const params = new URLSearchParams(controls.map(id => [id, value(id)]));
		history.replaceState(null, "", "#" + params);
		byId("copy").textContent = "Copy link";
	}

	function chooseBuild(request = {}) {
		options("build", Object.fromEntries(catalog.runs.map((item, index) => [index, item.name])), request.build, true);
		run = catalog.runs[value("build")];
		const inventory = byId("function");
		inventory.replaceChildren();
		for (const [id, label] of Object.entries(catalog.families)) {
			const names = new Set(run.cases.filter(item => item.family === id).map(item => item.name));
			if (!names.size) continue;

			const group = element("optgroup");
			group.label = label;
			for (const name of [...names].sort()) group.append(new Option(name.replaceAll("_", " "), name));

			inventory.append(group);
		}

		const selected = run.cases.find(item => item.id === (request.case ?? value("case"))) ??
			run.cases.find(item => item.id === "sin") ?? run.cases[0];
		chooseFunction(selected.name, {...request, case: selected.id});
	}

	function chooseFunction(name, request = {}) {
		const signatures = run.cases.filter(item => item.name === name);
		const preferred = signatures.find(item => item.id === request.case) ??
			signatures.find(item => item.primary && item.precision === (signature?.precision ?? "f64")) ??
			signatures.find(item => item.primary) ?? signatures[0];
		byId("function").value = name;
		options("case", Object.fromEntries(signatures.map(item => [item.id, item.signature])), preferred.id);
		chooseCase(request);
	}

	async function chooseCase(request = {}) {
		const current = ++generation;
		scan++;
		signature = run.cases.find(item => item.id === value("case"));
		root.setAttribute("aria-busy", "true");
		byId("export").disabled = byId("copy").disabled = true;
		byId("status").textContent = "Loading measurements…";
		byId("results").hidden = true;
		for (const id of ["path", "mode", "profile", "baseline"]) byId(id).disabled = true;

		try {
			const [section, resamples] = await Promise.all([load(signature.family), load("draws")]);
			if (current !== generation) return;

			entry = section[signature.id];
			draws = resamples;
			options("profile", Object.fromEntries(Object.entries(entry.profiles).map(([id, group]) => [id, group.label])), request.profile);
			chooseProfile(request);
			byId("status").textContent = "";
			byId("results").hidden = false;
			byId("export").disabled = byId("copy").disabled = false;
			drawBlocks();
		} catch (error) {
			if (current === generation) byId("status").textContent = error.message;
		} finally {
			if (current === generation) root.setAttribute("aria-busy", "false");
		}
	}

	function chooseProfile(request = {}) {
		sample = entry.profiles[value("profile")];
		const available = {direct: paths.direct};
		if (sample.providers[pointer]) available.native = paths.native;

		if (sample.providers[packs] || sample.providers[disabled]) available.simd = paths.simd;

		options("path", available, request.path);
		choosePath(request);
	}

	function choosePath(request = {}) {
		const selected = value("path");
		const keys = catalog.order.filter(key => {
			if (!sample.providers[key]) return false;

			if (selected === "simd") return [api, "platform", packs, disabled].includes(key);

			if (selected === "native") return catalog.baselines[key] === pointer;

			return catalog.baselines[key] === api && ![packs, disabled].includes(key);
		});

		const available = Object.keys(modes).filter(item => keys.some(key => sample.providers[key][item]));
		options("mode", Object.fromEntries(available.map(item => [item, modes[item]])), request.mode);
		mode = value("mode");
		providers = keys.filter(key => sample.providers[key][mode]);
		options("baseline", Object.fromEntries(providers.map(key => [key, library(key)])), request.baseline);
		chooseReference(request);
	}

	function chooseReference(request = {}) {
		const previous = reference;
		reference = value("baseline");
		shown = providers.filter(key => key === reference || included(key));
		const peers = shown.filter(key => key !== reference);
		let preferred = request.peer ?? value("peer");
		if (preferred === reference) preferred = previous;

		if (!peers.includes(preferred)) {
			const order = value("path") === "simd" ? [packs, disabled, api] : ["platform", "glibc_libm", api, pointer];
			preferred = order.find(key => peers.includes(key));
		}

		options("peer", Object.fromEntries(peers.map(key => [key, library(key)])), preferred, !peers.length);
		update();
	}

	function quantile(sorted, p) {
		const index = (sorted.length - 1) * p;
		const lower = Math.floor(index);
		return sorted[lower] + (sorted[Math.ceil(index)] - sorted[lower]) * (index - lower);
	}

	function paired(first, second) {
		if (first === second) return [1, 1, 1];

		if (!intervals.has(first)) intervals.set(first, new WeakMap());

		const memo = intervals.get(first);
		if (memo.has(second)) return memo.get(second);

		const ratios = Float64Array.from(first, (time, i) => Math.log(time / second[i]));
		const sample = new Float64Array(ratios.length);
		const medians = new Float64Array(draws.length);
		for (let j = 0; j < draws.length; j++) {
			const choice = draws[j];
			for (let i = 0; i < choice.length; i++) sample[i] = ratios[choice[i]];

			medians[j] = quantile(sample.sort(), .5);
		}

		medians.sort();
		const interval = [quantile(ratios.sort(), .5), quantile(medians, .025), quantile(medians, .975)].map(Math.exp);
		memo.set(second, interval);
		return interval;
	}

	function tone([, low, high]) {
		const margin = Number(value("margin")) * 10;
		if (Math.round(low * 1000) > 1000 + margin) return "faster";

		if (Math.round(high * 1000) < 1000 - margin) return "slower";

		return "";
	}

	function warning(quality) {
		return ["over 1 ULP", "disagreement"].includes(quality?.class);
	}

	function included(key, group = sample) {
		const quality = measuredQuality(group.providers[key], mode);
		switch (value("filter")) {
			case "exact": return quality?.class === "exact";
			case "one": return ["exact", "within 1 ULP"].includes(quality?.class);
			case "alert": return warning(quality) || quality?.different_outputs;
			default: return true;
		}
	}

	function pair(group, key) {
		const current = group.providers[key];
		const point = current[mode];
		const base = group.providers[reference][mode];
		const speed = reference === catalog.baselines[key] ? point.speedup : paired(base.wall, point.wall);
		return {key, point, base, quality: measuredQuality(current, mode), speed};
	}

	function speedLabel(speed) {
		const label = element("span");
		label.append(highlight(speedChange(speed[0]), tone(speed)),
			element("small", "[" + speed.slice(1).map(speedChange).join(", ") + "]"));
		return label;
	}

	function qualityLabel(quality) {
		const label = element("span");
		if (!quality) return element("span", "Unsampled");

		label.append(highlight(quality.class, warning(quality) ? "warning" : ""));
		if (quality.different_outputs) {
			label.append(element("small", quality.different_outputs.toLocaleString("en-US") + " batch/chain differences"));
		}

		if (quality.max_ulp !== null) {
			const values = [quality.p99_ulp, quality.max_ulp].map(x => number(Number(x)));
			label.append(element("small", "p99 / max  " + values.join(" / ")));
		}

		return label;
	}

	function speedScale(rows) {
		const extent = Math.max(.1, ...rows.flatMap(row => row.speed.map(x => Math.abs(Math.log2(x)))));
		const limit = extent < 1 ? Math.ceil(extent * 5) / 5 : Math.ceil(extent);
		const axis = element("span");
		axis.className = "ex-axis";
		for (const value of [-limit, 0, limit]) {
			const label = value < -2 ? "1/" + number(2 ** limit) : number(2 ** value);
			axis.append(element("span", label + "×"));
		}

		return {axis, position: ratio => 50 + 50 * Math.log2(ratio) / limit};
	}

	function whisker(row, position) {
		const [center, low, high] = row.speed.map(position);
		const plot = element("span");
		plot.className = "ex-range";
		plot.setAttribute("aria-hidden", "true");
		const [light, dark] = catalog.palette[row.key];
		plot.style.setProperty("--ex-light", light);
		plot.style.setProperty("--ex-dark", dark);
		const interval = element("span");
		interval.style.left = low + "%";
		interval.style.width = high - low + "%";
		const dot = element("span");
		dot.style.left = center + "%";
		plot.append(interval, dot);
		return plot;
	}

	function timeLabel(point) {
		const [median, low, high] = point.median;
		const label = element("span", number(median));
		label.append(element("small", "[" + number(low) + ", " + number(high) + "]"));
		return label;
	}

	function matrix(target, rows, profiles) {
		const {axis, position} = speedScale(rows);
		const header = element("div");
		header.className = "ex-row ex-header";
		header.setAttribute("role", "row");
		axis.setAttribute("aria-label", "Relative speed on a log scale");
		header.append(element("span", profiles ? "Input set" : "Implementation"),
			element("span", profiles ? library(reference) + " (ns)" : "Time ↓ ns"),
			element("span", profiles ? library(peer) + " (ns)" : mode === "throughput" ? "Million/s ↑" : "Chain / batch"),
			axis, element("span", "Speed ↑ [95% CI]"), element("span", "MPFR (ULP)"));
		for (const cell of header.children) cell.setAttribute("role", "columnheader");

		target.replaceChildren(header);
		for (const row of rows) {
			const {key, point, base, quality, profile} = row;
			const line = element("div");
			line.className = "ex-row";
			line.setAttribute("role", "row");
			const selected = profiles ? profile === value("profile") : key === peer;
			if (selected) line.classList.add("is-current");

			const isBase = !profiles && key === reference;
			let label = heading(key);
			if (!isBase) {
				const button = element("button");
				button.type = "button";
				button.append(profiles ? entry.profiles[profile].label : label);
				button.setAttribute("aria-pressed", String(selected));
				button.addEventListener("click", () => {
					if (profiles) {
						byId("profile").value = profile;
						chooseProfile();
					} else {
						byId("peer").value = key;
						update();
					}

					target.querySelector(".is-current button")?.focus({preventScroll: true});
				});
				label = button;
			}

			const measure = profiles ? timeLabel(point) : mode === "throughput" ?
				element("span", number(1000 / point.median[0])) :
				element("span", number(point.median[0] / sample.providers[key].throughput.median[0]) + "×");
			const name = element("span");
			name.append(label);
			line.append(name, timeLabel(profiles ? base : point), measure, whisker(row, position),
				isBase ? element("span", "Reference") : speedLabel(row.speed), qualityLabel(quality));
			for (const cell of line.children) cell.setAttribute("role", cell === name ? "rowheader" : "cell");

			for (const index of [1, 2, 4, 5]) line.children[index].dataset.label = header.children[index].textContent;

			target.append(line);
		}
	}

	function selectedKeys() {
		return peer ? [reference, peer] : [reference];
	}

	function drawBlocks() {
		const chart = byId("pair");
		const width = chart.clientWidth;
		if (!width || !sample || byId("results").hidden) return;

		const keys = selectedKeys();
		const clock = value("clock");
		const points = keys.map(key => sample.providers[key][mode][clock]);
		const max = Math.max(...points.flat());
		const step = 10 ** Math.floor(Math.log10(max / 4));
		const ceiling = 4 * step * Math.ceil(max / (4 * step));
		const height = 210;
		const left = 54;
		const right = width - 15;
		const x = i => left + i * (right - left) / (run.blocks - 1);
		const y = time => height - time / ceiling * (height - 24);
		const plot = svg("svg", {width, height: height + 30, role: "img",
			"aria-label": byId("clock").selectedOptions[0].text + " in nanoseconds per result by block. Values follow in the table."});
		for (let i = 0; i <= 4; i++) {
			const time = ceiling * i / 4;
			plot.append(svg("line", {x1: left - 6, x2: right + 5, y1: y(time), y2: y(time)}),
				svg("text", {x: left - 11, y: y(time) + 4, "text-anchor": "end"}, number(time)));
		}

		const increment = Math.max(1, Math.ceil(25 * run.blocks / (right - left)));
		for (let i = 0; i < run.blocks; i += increment) {
			plot.append(svg("text", {x: x(i), y: height + 21, "text-anchor": "middle"}, i + 1));
		}

		plot.append(svg("text", {x: 0, y: 12}, "ns"), svg("text", {x: 0, y: height + 21}, "Block"));
		for (const [series, times] of points.entries()) {
			const key = keys[series];
			const group = svg("g", {class: "ex-series"});
			const [light, dark] = catalog.palette[key];
			group.style.setProperty("--ex-light", light);
			group.style.setProperty("--ex-dark", dark);
			group.append(svg("polyline", {fill: "none", points: times.map((time, i) => x(i) + "," + y(time)).join(" "),
				"stroke-width": 2, "stroke-dasharray": series ? "6 4" : "none"}));
			for (const [i, time] of times.entries()) {
				const marker = series ? svg("rect", {x: x(i) - 3, y: y(time) - 3, width: 6, height: 6}) :
					svg("circle", {cx: x(i), cy: y(time), r: 4.5, fill: "var(--pst-color-background)", "stroke-width": 2});
				marker.append(svg("title", {}, library(key) + " / Block " + (i + 1) + " / " + number(time) + " ns"));
				group.append(marker);
			}

			plot.append(group);
		}

		const legend = element("div");
		for (const [i, key] of keys.entries()) {
			const label = heading(key);
			label.append(i ? " (dashed)" : " (solid)");
			legend.append(label);
		}

		chart.replaceChildren(legend, plot);
	}

	function blockTable() {
		const keys = selectedKeys();
		const table = element("table");
		const head = table.createTHead().insertRow();
		const order = ["wall", "cpu", "iterations"];
		for (const label of ["Block", "Run order", "Implementation", "Wall (ns)", "CPU (ns)", "Batches", "Results"]) head.append(element("th", label));

		const body = table.createTBody();
		for (let i = 0; i < run.blocks; i++) {
			keys.sort((a, b) => sample.providers[a][mode].position[i] - sample.providers[b][mode].position[i]);
			for (const key of keys) {
				const point = sample.providers[key][mode];
				const row = body.insertRow();
				row.append(element("th", i + 1), element("td", point.position[i]), element("td", library(key)));
				for (const field of order) row.append(element("td", number(point[field][i])));

				row.append(element("td", (point.iterations[i] * sample.count).toLocaleString("en-US")));
			}
		}

		byId("blocks").replaceChildren(table);
	}

	function inputComparison() {
		const profiles = [];
		for (const [profile, group] of Object.entries(entry.profiles)) {
			if (!peer || !group.providers[reference]?.[mode] || !group.providers[peer]?.[mode]) continue;

			profiles.push({...pair(group, peer), profile});
		}

		byId("inputs").hidden = profiles.length < 2;
		if (profiles.length < 2) return;

		byId("impact").textContent = library(peer) + " vs " + library(reference) + " by input set";
		const effects = byId("effects");
		effects.replaceChildren();
		for (const [profile, label] of [["shuffled", "Shuffled vs grouped"], ["hard", "Difficult vs common"],
			["structured", "Correlated vs independent"]]) {
			const group = entry.profiles[profile];
			if (!group) continue;

			const card = element("div");
			card.append(element("strong", label));
			for (const key of selectedKeys()) {
				const speed = group.providers[key]?.[mode]?.inputChange;
				if (!speed) continue;

				const item = element("div");
				item.append(heading(key), speedLabel(speed));
				card.append(item);
			}

			if (card.children.length > 1) effects.append(card);
		}

		matrix(byId("profiles"), profiles, true);
	}

	function evidence() {
		const worker = run.workers?.find(item => item.number === sample.shard);
		const cpu = worker ? worker.cpu + " / runner " + worker.number : run.cpu;
		byId("host").replaceChildren(element("strong", run.name), element("span", [cpu, run.runtime, run.date].join(" / ")));
		const calls = byId("commands");
		calls.replaceChildren();
		for (const key of selectedKeys()) {
			const call = entry.calls[key][mode];
			const lib = run.libraries[key];
			const item = element("div");
			const title = heading(key);
			if (lib) title.append(" " + lib.version);

			item.append(title);
			const code = call.source_symbol ?? call.source_expression;
			if (code) item.append(element("code", code));

			if (call.targets) {
				const parts = [...call.targets, ...call.instructions, ...(call.imports ?? [])];
				item.append(element("p", parts.length ? "Static targets and instructions / " + parts.join(", ") : "No out-of-line call identified."));
			}

			if (lib?.sha256) item.append(element("p", "Library SHA-256 " + lib.sha256));

			const counters = Object.entries(sample.providers[key][mode].counters);
			if (counters.length) item.append(element("p", counters.map(([key, n]) => number(n) + " " + key.replaceAll("_", " ")).join(", ") + " per result"));

			const quality = measuredQuality(sample.providers[key], mode);
			if (quality) {
				item.append(element("p", "ULP p99 / max  " + [quality.p99_ulp ?? "N/A", quality.max_ulp ?? "N/A"].join(" / ")),
					element("p", quality.nonfinite_class_mismatches + " non-finite, " + quality.signed_zero_mismatches +
						" signed-zero, " + quality.noncanonical_pairs + " noncanonical differences"));
			}

			calls.append(item);
		}

		const config = run.configuration;
		const values = byId("metadata");
		values.replaceChildren();
		const add = (name, text) => values.append(element("dt", name), element("dd", text));
		add("Input tuples", sample.count.toLocaleString("en-US") + " total, " + sample.distinct.toLocaleString("en-US") + " distinct");
		if (sample.focus) add("Target", sample.focus);

		if (sample.domains) add("Operand domains", sample.domains.map(x => Array.isArray(x) ? x.join(" to ") : x).join(", "));

		add("Operand counts", Object.entries(sample.operands).map(([key, count]) => count.toLocaleString("en-US") + " " + key).join(", "));
		add("Input seed", sample.seed);
		add("Ordered SHA-256", sample.sha256);
		add("Multiset SHA-256", sample.multiset_sha256);
		add("Commit", run.commit + (run.dirty ? " + local changes" : ""));
		if (worker) {
			add("Runner", [run.runner, worker.os, worker.image, worker.cpu].filter(Boolean).join(" / "));
			add("CPU controls", [worker.core == null ? "No affinity lock" : "Logical CPU " + worker.core,
				worker.priority, worker.power].filter(Boolean).join(" / "));
			if (worker.load != null) add("Load at start", worker.load.toFixed(1) + "%" + (worker.quiet === false ? " (above 5%)" : ""));

			const timing = worker.timing;
			add("Wall vs CPU time", timing.over_10_percent.toLocaleString("en-US") + " of " + timing.observations.toLocaleString("en-US") +
				" samples exceeded thread CPU time by over 10%. Largest gap " + number(timing.max_gap_seconds * 1000) + " ms." + clockNote(timing));
		}

		add("C++ library", run.standardLibrary);
		add("Compiler flags", run.flags.join(" "));
		add("Long double", run.longDoubleBits + " significand bits");
		if (run.simd) {
			add("Native packs", run.simd.backend + ", " + run.simd.f32 + " floats or " + run.simd.f64 + " doubles");
		}

		add("Timing", config.blocks + " paired blocks, " + number(config.warmup * 1000) + " ms warmup, " +
			number(config.seconds * 1000) + " ms minimum per block");
		add("Bootstrap", config.resamples.toLocaleString("en-US") + " draws, seed " + config.seed + ". Median log time ratio, resampled by block.");
		if (run.reference.version) add("Oracle", run.reference.version + ", " + run.reference.rounding);
	}

	let scan = 0;
	async function compareFunctions() {
		const ticket = ++scan;
		const panel = byId("survey");
		panel.hidden = !peer || !signature.primary;
		if (panel.hidden) return;

		const application = signature.family === "application";
		const precision = catalog.types[signature.precision];
		byId("survey-label").textContent = library(peer) + " vs " + library(reference) + " across " + precision +
			(application ? " workloads" : " functions");
		if (!panel.open) return;

		const note = byId("count");
		note.textContent = "Comparing paired blocks…";
		byId("matches").replaceChildren();
		const pairs = [];
		const candidates = run.cases.filter(item => item.primary && item.precision === signature.precision &&
			(item.family === "application") === application);
		try {
			const families = new Set(candidates.map(item => item.family));
			await Promise.all([...families].map(load));
			for (const item of candidates) {
				if (ticket !== scan) return;

				const section = await load(item.family);
				const group = section[item.id].profiles[value("profile")];
				if (!group?.providers[peer]?.[mode] || !group.providers[reference]?.[mode] || !included(peer, group)) continue;

				const row = pair(group, peer);
				pairs.push({...row, item, referenceQuality: measuredQuality(group.providers[reference], mode)});
				if (pairs.length % 5 === 0 && reference !== catalog.baselines[peer]) await new Promise(requestAnimationFrame);
			}
		} catch (error) {
			if (ticket === scan) note.textContent = error.message;
			return;
		}

		if (ticket !== scan) return;

		const screen = value("screen");
		const entries = pairs.filter(row => {
			if (screen === "alert") return [row.quality, row.referenceQuality].some(q => warning(q) || q?.different_outputs);

			return screen === "all" || screen === (tone(row.speed) || "uncertain");
		});

		const sort = value("sort");
		entries.sort((a, b) => sort === "name" ? a.item.name.localeCompare(b.item.name) :
			sort === "loss" ? a.speed[0] - b.speed[0] : b.speed[0] - a.speed[0]);
		note.textContent = entries.length + " of " + pairs.length + " pairs / " + sample.label + " / " + modes[mode];
		if (!entries.length) return;

		const table = element("table");
		const head = table.createTHead().insertRow();
		for (const label of ["Function", library(reference) + " (ns)", library(peer) + " (ns)", "Speed [95% CI]", "Reference error", "Peer error"]) {
			head.append(element("th", label));
		}

		const body = table.createTBody();
		for (const row of entries) {
			const tr = body.insertRow();
			const name = row.item.id.startsWith("hypot3") ? "hypot (3D)" : row.item.name.replaceAll("_", " ");
			const link = element("a", name);
			const params = new URLSearchParams(location.hash.slice(1));
			params.set("case", row.item.id);
			link.href = "#" + params;
			link.addEventListener("click", () => {
				panel.open = false;
				byId("function").focus();
			});
			tr.insertCell().append(link);
			tr.insertCell().textContent = number(row.base.median[0]);
			tr.insertCell().textContent = number(row.point.median[0]);
			tr.insertCell().append(speedLabel(row.speed));
			tr.insertCell().append(qualityLabel(row.referenceQuality));
			tr.insertCell().append(qualityLabel(row.quality));
		}

		byId("matches").append(table);
	}

	function update() {
		peer = value("peer");
		const rows = shown.map(key => pair(sample, key));
		byId("cutoff").textContent = value("margin") + "%";
		byId("rule").textContent = value("margin") === "0" ? "Highlight when the 95% interval excludes zero." :
			"Highlight when the 95% interval lies outside ±" + value("margin") + "%.";
		byId("title").textContent = signature.name.replaceAll("_", " ") + " / " + sample.label;
		const context = [sample.count.toLocaleString("en-US") + " inputs", sample.focus];
		if (value("path") === "native") context.push("Same function-pointer loop");

		if (value("path") === "simd") context.push("Runtime SIMD off still allows compiler vectorization");

		if (mode === "latency") context.push("Includes the dependent load");

		context.push("Median wall time per result", "95% intervals", "Log speed scale");
		if (shown.length < providers.length) context.push((shown.length - 1) + " matches plus reference");

		byId("result-note").textContent = context.filter(Boolean).join(" / ");
		matrix(byId("compare"), rows, false);
		byId("pair-title").textContent = run.blocks + " timing blocks";
		byId("pair-note").textContent = value("clock") === "cpu" ?
			"Comparisons above use wall time." + clockNote(run.workers?.find(item => item.number === sample.shard)?.timing ?? run.timing) :
			"Lower is better. Each block uses the same input order.";
		blockTable();
		drawBlocks();
		inputComparison();
		evidence();
		saveLink();
		compareFunctions();
	}

	function download() {
		const worker = run.workers?.find(item => item.number === sample.shard);
		const rows = [["commit", "local_changes", "build", "cpu", "case", "profile", "seed", "input_sha256", "measurement",
			"library", "reference", "block", "run_order", "iterations", "batch_size", "wall_ns_per_result", "cpu_ns_per_result",
			"speed_ratio", "lower_95", "upper_95", "p99_ulp", "max_ulp", "nonfinite_errors", "zero_sign_errors", "noncanonical_pairs",
			"workflow", "runner", "logical_cpu", "priority", "power", "start_load_percent", "os", "image", "runtime", "flags",
			"batch_chain_differences", "cpu_step_ms"]];
		for (const key of shown) {
			const {point, quality, speed} = pair(sample, key);
			for (let i = 0; i < run.blocks; i++) {
				rows.push([run.commit, run.dirty, run.name, worker?.cpu ?? run.cpu, signature.id, value("profile"), sample.seed, sample.sha256, mode,
					library(key), library(reference), i + 1, point.position[i], point.iterations[i], sample.count, point.wall[i], point.cpu[i], ...speed,
					quality?.p99_ulp, quality?.max_ulp, quality?.nonfinite_class_mismatches, quality?.signed_zero_mismatches, quality?.noncanonical_pairs,
					run.workflow, sample.shard, worker?.core, worker?.priority, worker?.power, worker?.load, worker?.os, worker?.image,
					run.runtime, run.flags.join(" "), quality?.different_outputs, (worker?.timing ?? run.timing)?.cpu_step_ms]);
			}
		}

		const quote = field => '"' + String(field ?? "").replaceAll('"', '""') + '"';
		const csv = rows.map(row => row.map(quote).join(",")).join("\r\n") + "\r\n";
		const link = element("a");
		link.href = URL.createObjectURL(new Blob([csv], {type: "text/csv;charset=utf-8"}));
		link.download = [signature.id, value("profile"), value("path"), mode].join("-") + ".csv";
		link.click();
		setTimeout(() => URL.revokeObjectURL(link.href), 1000);
	}

	function restore() {
		const request = {build: "0", case: "sin", profile: "ordinary", path: "direct", mode: "throughput", baseline: api, peer: "",
			...Object.fromEntries(new URLSearchParams(location.hash.slice(1)))};
		byId("margin").value = request.margin ?? "0";
		for (const id of ["filter", "clock", "screen", "sort"]) {
			const select = byId(id);
			select.value = request[id];
			if (!select.value) select.selectedIndex = 0;
		}

		chooseBuild(request);
	}

	byId("function").addEventListener("change", () => chooseFunction(value("function")));
	byId("build").addEventListener("change", () => chooseBuild());
	byId("case").addEventListener("change", () => chooseCase());
	byId("profile").addEventListener("change", () => chooseProfile());
	byId("path").addEventListener("change", () => choosePath({peer: ""}));
	byId("mode").addEventListener("change", () => choosePath());
	byId("baseline").addEventListener("change", () => chooseReference());
	byId("filter").addEventListener("change", () => chooseReference());
	byId("survey").addEventListener("toggle", compareFunctions);
	for (const id of ["peer", "clock", "screen", "sort"]) byId(id).addEventListener("change", update);

	byId("margin").addEventListener("input", update);
	byId("export").addEventListener("click", download);
	byId("copy").addEventListener("click", async () => {
		try {
			await navigator.clipboard.writeText(location.href);
			byId("copy").textContent = "Link copied";
		} catch {
			const field = element("input");
			field.setAttribute("aria-label", "Comparison link");
			field.value = location.href;
			byId("status").replaceChildren(field);
			field.focus();
			field.select();
			field.addEventListener("blur", () => field.remove(), {once: true});
		}
	});
	new ResizeObserver(drawBlocks).observe(byId("pair"));
	window.addEventListener("hashchange", restore);
	restore();
})();
