const benchDisplay = (() => {
	function element(tag, value) {
		const node = document.createElement(tag);
		if (value !== undefined) node.textContent = value;
		return node;
	}

	function svg(tag, attributes, label) {
		const node = document.createElementNS("http://www.w3.org/2000/svg", tag);
		for (const [name, value] of Object.entries(attributes)) node.setAttribute(name, value);

		if (label !== undefined) node.textContent = label;
		return node;
	}

	function swatch(key) {
		const mark = svg("svg", {width: 15, height: 15, "aria-hidden": true});
		mark.append(svg("rect", {width: 15, height: 15, rx: 2, fill: "url(#bench-" + key + ")"}));
		return mark;
	}

	function number(value) {
		if (value === null) return "N/A";

		if (value !== 0 && (value < 0.01 || value >= 100000)) return value.toExponential(2);

		return value.toLocaleString("en-US", {maximumFractionDigits: value < 1.01 ? 3 : 2});
	}

	function speedChange(ratio) {
		const tenths = Math.round(ratio * 1000) - 1000;
		if (!tenths) return "0%";

		if (tenths === -1000) return "≈−100%";

		return (tenths > 0 ? "+" : "−") + Math.abs(tenths) / 10 + "%";
	}

	function highlight(value, tone) {
		if (!tone) return value;

		const span = element("span", value);
		span.className = "bench-" + tone;
		return span;
	}

	function measuredQuality(provider, mode) {
		return mode === "latency" && provider.latencyAccuracy ? provider.latencyAccuracy : provider.accuracy;
	}

	function clockNote(timing) {
		const step = timing?.cpu_step_ms ? " CPU totals in " + timing.cpu_step_ms + " ms steps can exaggerate gaps." : "";
		const blocks = timing?.rejected_blocks;
		const repeats = blocks ? " Reran " + blocks + " interrupted paired block" + (blocks === 1 ? "." : "s.") : "";
		return step + repeats;
	}

	function addPatterns(view, report) {
		const patterns = {
			up: "M0 6L6 0", down: "M0 0L6 6", horizontal: "M0 3H6", vertical: "M3 0V6",
			cross: "M0 6L6 0M0 0L6 6", grid: "M0 3H6M3 0V6"
		};

		const defs = svg("defs", {});
		for (const key of report.order) {
			const [light, dark, pattern] = report.palette[key];
			const paint = svg("pattern", {id: "bench-" + key, width: 6, height: 6, patternUnits: "userSpaceOnUse"});
			paint.style.setProperty("--bench-light", light);
			paint.style.setProperty("--bench-dark", dark);
			paint.append(svg("rect", {width: 6, height: 6, class: "bench-fill"}));

			if (pattern === "dot") {
				paint.append(svg("circle", {cx: 3, cy: 3, r: 1.2, class: "bench-dot"}));
			} else if (patterns[pattern]) {
				paint.append(svg("path", {d: patterns[pattern], class: "bench-stripe", fill: "none", "stroke-width": 1.25}));
			}

			defs.append(paint);
		}

		const symbols = svg("svg", {width: 0, height: 0, "aria-hidden": true, class: "bench-symbols"});
		symbols.append(defs);
		view.prepend(symbols);
	}

	return {element, svg, swatch, number, speedChange, highlight, addPatterns, measuredQuality, clockNote};
})();
