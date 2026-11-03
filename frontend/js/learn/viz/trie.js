// trie.js: Trie dry run. Cells: label = letter, note = word ending here, a = parent cell, b = depth,
// c = 0 root or prefix path, 1 below the prefix, 2 the letter that was not found.
LearnViz.trie = {
  sources: ["example", "live"],

  controls(source) {
    if (source === "example") {
      return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">
          <option value="1">Case 1: "gul"</option><option value="2">Case 2: "CLIF"</option><option value="3">Case 3: "gux"</option></select>`;
    }
    return '<input class="input !py-2 !w-40" data-prefix value="gul" maxlength="30" placeholder="Prefix" aria-label="Prefix">';
  },

  query(source, root) {
    if (source === "example") return "source=example&case=" + (root.querySelector("[data-case]").value || 1);
    return "source=live&prefix=" + encodeURIComponent(root.querySelector("[data-prefix]").value.trim() || "gul");
  },

  setup(ctx) {
    ctx.visual.innerHTML = '<div class="w-full h-full min-h-[320px] rounded-2xl bg-surface border border-line overflow-auto" data-box></div>';
  },

  // row from the order of the leaves, parents centred between their children
  layout(cells) {
    const kids = cells.map(() => []);
    cells.forEach((c, i) => { if (c.a >= 0) kids[c.a].push(i); });
    const x = [];
    let leaf = 0;
    const place = (i) => {
      if (!kids[i].length) { x[i] = leaf++; return; }
      kids[i].forEach(place);
      x[i] = (x[kids[i][0]] + x[kids[i][kids[i].length - 1]]) / 2;
    };
    if (cells.length) place(0);
    return { x, leaves: Math.max(1, leaf), depth: Math.max(0, ...cells.map((c) => c.b)) };
  },

  render(ctx, step, index, data) {
    const cells = step.cells;
    const { x, leaves, depth } = this.layout(cells);
    const box = ctx.visual.querySelector("[data-box]");
    // sideways: depth runs left to right so long names fit, leaves stack downwards
    const gapX = Math.max(40, Math.min(70, (box.clientWidth - 160) / Math.max(1, depth)));
    const W = 60 + depth * gapX + 140;
    const H = 40 + leaves * 54;
    const px = (i) => 30 + cells[i].b * gapX;
    const py = (i) => 30 + x[i] * 54;
    // the path is lit up to the node being looked at
    const lit = new Set();
    for (let i = step.mark1; i >= 0 && i < cells.length; i = cells[i].a) lit.add(i);
    if (step.line >= 6) cells.forEach((c, i) => { if (c.c === 0) lit.add(i); });
    const found = new Set();
    for (let k = 0; k <= index; k++) if (data.steps[k].line === 6) found.add(data.steps[k].mark1);
    const lines = cells.map((c, i) => c.a < 0 ? "" : `<line x1="${px(c.a)}" y1="${py(c.a)}" x2="${px(i)}" y2="${py(i)}" stroke="${lit.has(i) ? "rgb(var(--ink))" : "rgb(var(--line))"}" stroke-width="${lit.has(i) ? 3.5 : 2}" ${c.c === 2 ? 'stroke-dasharray="5 4"' : ""}/>`).join("");
    const nodes = cells.map((c, i) => {
      const current = i === step.mark1;
      const fill = c.c === 2 ? "rgb(var(--danger-soft))" : current ? "#c1f11d" : lit.has(i) ? "rgb(var(--night))" : found.has(i) ? "rgb(var(--ok-soft))" : "rgb(var(--surface))";
      const stroke = c.c === 2 ? "rgb(var(--danger))" : current ? "#14170f" : c.note ? "rgb(var(--brand-ink))" : "rgb(var(--faint))";
      const text = current ? "#14170f" : lit.has(i) && c.c !== 2 ? "#fff" : "rgb(var(--ink))";
      return `<g transform="translate(${px(i)},${py(i)})">
          <circle r="${i === 0 ? 20 : 15}" fill="${fill}" stroke="${stroke}" stroke-width="${c.note || current ? 3 : 1.5}" ${c.c === 2 ? 'stroke-dasharray="4 3"' : ""}/>
          <text y="5" text-anchor="middle" font-size="${i === 0 ? 11 : 14}" font-weight="800" fill="${text}">${UI.escape(c.label)}</text>
          ${c.note ? `<text x="22" y="5" font-size="12" font-weight="700" fill="rgb(var(--brand-ink))">${UI.escape(c.note)}</text>` : ""}</g>`;
    }).join("");
    box.innerHTML = `<svg width="${W + 20}" height="${H + 20}" role="img" aria-label="Trie">${lines}${nodes}</svg>`;
    this.state(ctx, index, data, cells, lit);
  },

  state(ctx, index, data, cells, lit) {
    const words = [];
    for (let k = 0; k <= index; k++) {
      const m = data.steps[k].line === 6 && data.steps[k].text.match(/add "(.*)"/);
      if (m) words.push(m[1]);
    }
    const path = cells.filter((c, i) => i > 0 && c.c === 0 && lit.has(i)).map((c) => c.label).join("");
    ctx.state.innerHTML = `
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Matched so far</h4>
      <p class="font-mono text-lg font-bold mb-4">${path ? UI.escape(path) : '<span class="text-faint text-sm font-sans">nothing yet</span>'}</p>
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Suggestions</h4>
      <div class="flex flex-col gap-1.5">${words.length ? words.map((w, i) => `<div class="px-3 py-2 rounded-xl bg-ok-soft text-ok text-sm font-semibold">${i + 1}. ${UI.escape(w)}</div>`).join("")
        : '<span class="text-sm text-faint">none yet</span>'}</div>
      <p class="hint mt-4">Each node has 40 child slots (a–z, 0–9, space, - . '). Green-ringed nodes end a name.</p>`;
  },
};
