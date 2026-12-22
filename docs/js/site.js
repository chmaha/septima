(() => {
  const all = (query, inside = document) => [...inside.querySelectorAll(query)];

  // Colour schemes

  const picture = document.getElementById("window");
  const schemes = all(".schemes button");
  const choose = (name) => {
    document.documentElement.dataset.scheme = name;
    picture.src = `img/${name}.webp`;
    schemes.forEach((b) => b.setAttribute("aria-pressed", String(b.value === name)));
  };
  schemes.forEach((b) => {
    b.addEventListener("click", () => choose(b.value));
    b.addEventListener("pointerenter", () => { new Image().src = `img/${b.value}.webp`; }, { once: true });
  });

  // Tools

  const tabs = all("[role=tab]");
  const openTab = (chosen) => tabs.forEach((t) => {
    const on = t === chosen;
    t.setAttribute("aria-selected", String(on));
    t.tabIndex = on ? 0 : -1;
    document.getElementById(t.getAttribute("aria-controls")).hidden = !on;
  });
  tabs.forEach((t, i) => {
    t.addEventListener("click", () => openTab(t));
    t.addEventListener("keydown", (e) => {
      const by = { ArrowRight: 1, ArrowLeft: -1 }[e.key];
      if (!by) return;
      const next = tabs[(i + by + tabs.length) % tabs.length];
      next.focus();
      openTab(next);
    });
  });

  // Latest release

  fetch("https://api.github.com/repos/chmaha/septima/releases/latest")
    .then((r) => (r.ok ? r.json() : null))
    .then((release) => {
      if (!release) return;
      document.getElementById("version").textContent = `Version ${release.tag_name.replace(/^v/, "")}.`;
      all("[data-asset]").forEach((b) => {
        const file = release.assets.find((a) => a.name.endsWith(b.dataset.asset));
        if (!file) return;
        b.href = file.browser_download_url;
        b.removeAttribute("aria-disabled");
        b.textContent = `Download, ${Math.round(file.size / 1e6)} MB`;
      });
    })
    .catch(() => {});
})();
