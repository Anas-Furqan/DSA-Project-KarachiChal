// hash.js: Hash Table dry run. Cell 0 holds the table size (b) and bucket count (c);
// the other cells are entries: label = key, note = value, a = bucket, b = place in the chain (0 = head).
LearnViz.hash = {
  sources: ["example", "live"],

  controls(source) {
    if (source === "example") return '<span class="text-xs text-muted">Hash case 1</span>';
    return '<input class="input !py-2 !w-40 uppercase" data-key maxlength="12" placeholder="Plate, e.g. KHI-1234" aria-label="Plate to find">';
  },

  query(source, root) {
    if (source === "example") return "source=example";
    const key = root.querySelector("[data-key]").value.trim();
    return "source=live" + (key ? "&key=" + encodeURIComponent(key) : "");
  },

  setup(ctx) {
    ctx.visual.innerHTML = '<div class="flex flex-col gap-3 h-full" data-box></div>';
  },

  render(ctx, step, index, data) {
    const head = step.cells[0];
    const size = head.b;
    const count = head.c;
    const rows = Array.from({ length: count }, () => []);
    for (const c of step.cells.slice(1)) rows[c.a][c.b] = c;
    const hash = step.text.match(/hash = (\d+)/);
    const load = (size / count).toFixed(2);
    const box = ctx.visual.querySelector("[data-box]");
    box.innerHTML = `
      <div class="flex flex-wrap gap-2 text-sm">
        <span class="px-3 py-1.5 rounded-xl bg-surface border border-line"><b>${count}</b> buckets</span>
        <span class="px-3 py-1.5 rounded-xl bg-surface border border-line"><b>${size}</b> keys</span>
        <span class="px-3 py-1.5 rounded-xl border ${size / count > 0.75 ? "bg-danger-soft border-danger text-danger" : "bg-surface border-line"}">load <b>${load}</b> (rehash above 0.75)</span>
        ${hash ? `<span class="px-3 py-1.5 rounded-xl bg-night text-white font-mono">h = ${hash[1]}</span>` : ""}
      </div>
      <div class="flex-1 overflow-auto rounded-2xl bg-surface border border-line p-3">
        ${rows.map((chain, b) => `
          <div class="flex items-center gap-2 py-1 ${b === step.mark1 ? "bg-brand-soft -mx-3 px-3 rounded-xl" : ""}">
            <span class="w-12 shrink-0 text-right font-mono text-xs font-bold ${b === step.mark1 ? "text-ink" : "text-faint"}">[${b}]</span>
            <span class="w-3 h-3 rounded-sm border-2 ${chain.length ? "border-ink bg-ink" : "border-line"}"></span>
            ${chain.map((c, k) => `<i data-lucide="arrow-right" class="w-4 h-4 text-faint shrink-0"></i>
              <span class="shrink-0 px-2.5 py-1.5 rounded-xl border-2 text-xs font-mono font-semibold transition-all duration-300
                ${b === step.mark1 && k === step.mark2 ? "bg-brand border-night text-brand-fg scale-105" : "bg-surface border-line"}">
                ${UI.escape(c.label)} <span class="opacity-50">→ ${UI.escape(c.note)}</span></span>`).join("")}
            ${chain.length ? '<i data-lucide="arrow-right" class="w-4 h-4 text-faint shrink-0"></i><span class="text-xs text-faint">null</span>' : '<span class="text-xs text-faint">empty</span>'}
          </div>`).join("")}
      </div>`;
    UI.icons(box);
    this.state(ctx, step, index, data);
  },

  state(ctx, step, index, data) {
    const done = [];
    let action = "";
    for (let k = 0; k <= index; k++) {
      const t = data.steps[k].text;
      if (data.steps[k].line === 1) action = t.split(" ")[0];
      if (data.steps[k].line === 6) done.push({ t: t.replace(/ Size \d+\.$/, ""), cls: t.includes("collision") ? "bg-warn-soft text-warn" : "bg-ok-soft text-ok" });
      if (data.steps[k].line === 4) done.push({ t, cls: "bg-ok-soft text-ok" });
      if (data.steps[k].line === 5 && t.startsWith("Rehash")) done.push({ t, cls: "bg-night text-white" });
      if (action === "find" && t === "End of the chain: the key is not here.") done.push({ t: "Not found.", cls: "bg-danger-soft text-danger" });
    }
    ctx.state.innerHTML = `<h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">What has happened</h4>
      <div class="flex flex-col gap-1.5">${done.length ? done.map((d) => `<div class="px-3 py-2 rounded-xl text-xs font-semibold ${d.cls}">${UI.escape(d.t)}</div>`).join("")
        : '<span class="text-sm text-faint">nothing yet</span>'}</div>`;
  },
};
