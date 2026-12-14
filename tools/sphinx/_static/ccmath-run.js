(() => {
	const explorer = "https://godbolt.org";
	const clientState = explorer + "/clientstate/";

	const keywords = new Set([
		"auto", "break", "case", "class", "const", "constexpr", "continue", "decltype", "else", "false",
		"for", "if", "namespace", "noexcept", "nullptr", "return", "static", "static_assert", "struct",
		"switch", "template", "true", "typename", "using", "while"
	]);
	const types = new Set(["bool", "char", "double", "float", "int", "long", "short", "signed", "unsigned", "void"]);
	const digit = c => c >= "0" && c <= "9";
	const letter = c => c === "_" || (c >= "a" && c <= "z") || (c >= "A" && c <= "Z");

	function highlight(source, preview) {
		const code = document.createDocumentFragment();
		let offset = 0;
		let i = 0;
		while (i < source.length) {
			const start = i;
			const first = source[i++];
			let kind;
			if (first === "/" && (source[i] === "/" || source[i] === "*")) {
				const terminator = source[i] === "/" ? "\n" : "*/";
				const end = source.indexOf(terminator, i + 1);
				i = end < 0 ? source.length : end + terminator.length;
				kind = "comment";
			} else if (first === '"' || first === "'") {
				while (i < source.length && source[i] !== "\n") {
					const c = source[i++];
					if (c === first) break;
					if (c === "\\" && i < source.length) ++i;
				}
				kind = "string";
			} else if (digit(first)) {
				while (digit(source[i]) || letter(source[i]) || source[i] === "." || source[i] === "'") ++i;
				kind = "number";
			} else if (first === "#" || letter(first)) {
				while (letter(source[i]) || digit(source[i])) ++i;
				const word = source.slice(start, i);
				if (first === "#") kind = "include";
				else if (keywords.has(word)) kind = "keyword";
				else if (types.has(word)) kind = "type";
				else if (source[i] === "(") kind = "function";
			}

			if (!kind) continue;

			const span = document.createElement("span");
			span.style.color = "var(--cpp-" + kind + ")";
			span.textContent = source.slice(start, i);
			code.append(source.slice(offset, start), span);
			offset = i;
		}

		code.append(source.slice(offset), "\n");
		preview.replaceChildren(code);
	}

	function shareUrl(state) {
		const json = JSON.stringify(state);
		let ascii = "";
		for (let i = 0; i < json.length; ++i) {
			const unit = json.charCodeAt(i);
			ascii += unit < 127 ? json[i] : "\\u" + unit.toString(16).padStart(4, "0");
		}

		return clientState + btoa(ascii);
	}

	async function execute(source, compiler, signal) {
		const response = await fetch(`${explorer}/api/compiler/${compiler.id}/compile`, {
			method: "POST",
			signal,
			headers: {"Content-Type": "application/json", Accept: "application/json"},
			body: JSON.stringify({
				source, compiler: compiler.id, lang: "c++", allowStoreCodeDebug: false,
				options: {
					userArguments: compiler.options,
					libraries: compiler.libs,
					compilerOptions: {executorRequest: true, filterAnsi: true},
					filters: {execute: true},
					executeParameters: {args: [], stdin: ""},
					tools: []
				}
			})
		});

		if (!response.ok) throw new Error(`HTTP ${response.status}`);

		return response.json();
	}

	function showResult(result, status, output) {
		const program = result.execResult ?? result;
		const build = program.buildResult ?? (result.execResult && result);
		const lines = [build?.stdout, build?.stderr, program.stdout, program.stderr];
		output.textContent = lines.filter(Boolean).flat().map(line => line.text).join("\n");
		output.hidden = !output.textContent;

		if (build?.timedOut || program.timedOut) status.textContent = "Compiler Explorer timed out.";
		else if (build?.code || program.didExecute === false || !Number.isInteger(program.code)) status.textContent = "Compilation failed.";
		else if (program.code !== 0) status.textContent = `Program exited with code ${program.code}.`;
		else status.textContent = output.hidden ? "Program finished successfully with no output." : "Program finished successfully.";
	}

	function openEditor(link, state) {
		const actions = link.closest(".run-example-actions");
		const original = actions.nextElementSibling;
		const session = state.sessions[0];
		const compiler = session.executors[0].compiler;
		const panel = document.createElement("div");
		panel.className = "ccmath-run";
		panel.innerHTML = `
			<div class="ccmath-run-toolbar">
				<button type="button" title="Send this code to Compiler Explorer to compile and run">Run</button>
				<button type="button" title="Copy a Compiler Explorer link to this code">Share</button>
				<button type="button" title="Discard edits and restore the example">Exit</button>
				<select aria-label="C++ compiler">
					<option value="g162">GCC 16.2</option>
					<option value="clang2210">Clang 22.1.0</option>
				</select>
				<a class="ccmath-run-credit" href="https://godbolt.org/" target="_blank" rel="noopener">Powered by Compiler Explorer</a>
			</div>
			<div class="ccmath-run-editor">
				<pre class="ccmath-run-lines" aria-hidden="true"></pre>
				<div class="ccmath-run-code">
					<pre aria-hidden="true"></pre>
					<textarea aria-label="C++ source" spellcheck="false" autocapitalize="off" wrap="off"></textarea>
				</div>
			</div>
			<div class="ccmath-run-status" role="status">Run sends this code to Compiler Explorer.</div>
			<pre class="ccmath-run-output" tabindex="0" aria-label="Compiler and program output" hidden></pre>`;
		const [run, share, exit] = panel.querySelectorAll("button");
		const select = panel.querySelector("select");
		const source = panel.querySelector("textarea");
		const preview = panel.querySelector(".ccmath-run-code pre");
		const gutter = panel.querySelector(".ccmath-run-lines");
		const status = panel.querySelector(".ccmath-run-status");
		const output = panel.querySelector(".ccmath-run-output");
		const controller = new AbortController();

		select.value = compiler.id;
		select.onchange = () => { compiler.id = select.value; };

		source.value = session.source;
		source.rows = Math.min(24, source.value.split("\n").length);
		source.onscroll = () => {
			gutter.scrollTop = preview.scrollTop = source.scrollTop;
			preview.scrollLeft = source.scrollLeft;
		};
		source.oninput = () => {
			const count = source.value.split("\n").length;
			gutter.textContent = Array.from({length: count}, (_, i) => i + 1).join("\n");
			highlight(source.value, preview);
			source.onscroll();
		};
		source.oninput();

		run.onclick = async () => {
			run.disabled = share.disabled = select.disabled = source.readOnly = true;
			output.hidden = true;
			status.textContent = "Running on Compiler Explorer…";

			try {
				const result = await execute(source.value, compiler, controller.signal);
				showResult(result, status, output);
			} catch {
				status.textContent = "Compiler Explorer is unavailable. Try again or use Share to open the example there.";
			} finally {
				run.disabled = share.disabled = select.disabled = source.readOnly = false;
			}
		};

		share.onclick = async () => {
			session.source = source.value;
			const url = shareUrl(state);

			try {
				await navigator.clipboard.writeText(url);
				status.textContent = "Compiler Explorer link copied.";
			} catch {
				window.prompt("Copy this Compiler Explorer link", url);
			}
		};

		exit.onclick = () => {
			controller.abort();
			panel.remove();
			actions.hidden = original.hidden = false;
			link.focus();
		};

		actions.hidden = original.hidden = true;
		actions.after(panel);
		run.focus();
	}

	document.addEventListener("click", event => {
		const link = event.target.closest("a.run-example");
		if (!link || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return;

		const state = JSON.parse(atob(link.href.slice(clientState.length)));
		openEditor(link, state);
		event.preventDefault();
	});
})();
