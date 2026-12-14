(() => {
	function followFunctionLink() {
		const target = document.getElementById(location.hash.slice(1));
		const link = target?.closest(".function-index a");
		if (link) window.location.replace(link.href + (target === link ? "" : location.hash));
	}

	window.addEventListener("hashchange", followFunctionLink);
	document.addEventListener("DOMContentLoaded", followFunctionLink);
})();
