// dijkstra.js: one step = one heap pop (the rows of the DRY_RUNS.md tables).
// The popped node turns lime, settled nodes turn dark, relaxed roads flash amber, the final path is drawn at the end.
LearnViz.dijkstra = {
  sources: ["example", "live"],

  controls(source) {
    if (source === "example") {
      return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">
          <option value="1">Case 1: A → F</option><option value="2">Case 2: D-E blocked</option>
          <option value="3">Case 3: G unreachable</option><option value="4">Case 4: traffic ×3 on B-C</option></select>`;
    }
    setTimeout(() => LearnGraph.fillAreaSelects(LearnPlayer.root, ["Saddar", "Gulshan-e-Iqbal"]), 0);
    return `<select class="input !py-2 !w-auto max-w-[160px]" data-area data-from aria-label="From"></select>
      <i data-lucide="arrow-right" class="w-4 h-4 text-muted"></i>
      <select class="input !py-2 !w-auto max-w-[160px]" data-area data-to aria-label="To"></select>`;
  },

  async prepare(source) {
    if (source === "live") await LearnGraph.areas();
  },

  query(source, root) {
    if (source === "example") return "source=example&case=" + (root.querySelector("[data-case]").value || 1);
    const from = root.querySelector("[data-from]").value || 0;
    const to = root.querySelector("[data-to]").value || 5;
    return `source=live&from=${from}&to=${to}`;
  },

  setup(ctx, data) {
    ctx.names = data.nodes.map((n) => n.name);
    if (data.example) {
      LearnGraph.svg(ctx, data);
    } else {
      LearnGraph.map(ctx);
      ctx.view.markAreas(data.from, data.to);
      ctx.view.setRoads(data.roads.filter((r) => r.blocked || r.traffic !== 1));
    }
  },

  // nodes popped (not stale) before or at this step are settled
  settledUpTo(data, index) {
    const settled = new Set();
    for (let i = 0; i <= index; i++) if (!data.steps[i].stale) settled.add(data.steps[i].popped);
    return settled;
  },

  render(ctx, step, index, data) {
    const settled = this.settledUpTo(data, index);
    const last = index === data.steps.length - 1;
    const relaxedTo = new Set(step.relaxed.map((r) => r.to));
    if (data.example) {
      ctx.visual.querySelectorAll("[data-node]").forEach((g) => {
        const id = Number(g.dataset.node);
        g.classList.toggle("popped", id === step.popped);
        g.classList.toggle("settled", settled.has(id) && id !== step.popped);
        g.classList.toggle("relaxed", relaxedTo.has(id));
        g.classList.toggle("stale", step.stale && id === step.popped);
        const d = step.distances[id];
        g.querySelector("[data-dist]").textContent = d < 0 ? "∞" : +d.toFixed(1);
      });
      ctx.visual.querySelectorAll("[data-edge]").forEach((e) => e.classList.remove("relax", "path"));
      for (const r of step.relaxed) { const e = LearnGraph.edge(ctx, r.from, r.to); if (e) e.classList.add("relax"); }
      if (last && data.found) {
        for (let i = 0; i + 1 < data.path.length; i++) LearnGraph.edge(ctx, data.path[i], data.path[i + 1]).classList.add("path");
      }
    } else {
      ctx.layer.clearLayers();
      const at = (id) => ctx.view.latLng(id);
      for (const id of settled) L.circleMarker(at(id), { radius: 6, color: "#14170f", weight: 2, fillColor: "#14170f", fillOpacity: 0.9, interactive: false }).addTo(ctx.layer);
      for (const r of step.relaxed) {
        L.polyline([at(r.from), at(r.to)], { color: "#f59e0b", weight: 6, opacity: 0.9, interactive: false }).addTo(ctx.layer);
        L.circleMarker(at(r.to), { radius: 7, color: "#f59e0b", weight: 3, fillColor: "#fff", fillOpacity: 1, interactive: false }).addTo(ctx.layer);
      }
      L.circleMarker(at(step.popped), { radius: 11, color: "#14170f", weight: 3, fillColor: "#c1f11d", fillOpacity: 1, interactive: false })
        .bindTooltip(`${ctx.names[step.popped]} · ${+step.dist.toFixed(1)} km`, { permanent: true, direction: "top", offset: [0, -10] }).addTo(ctx.layer);
      ctx.view.showRoute("trip", last && data.found ? data.path : null);
    }
    this.state(ctx, step, data, settled, last);
  },

  state(ctx, step, data, settled, last) {
    const n = ctx.names;
    const rows = step.distances.map((d, id) => ({ id, d })).filter((r) => data.example || r.d >= 0);
    const heap = step.heap.slice().sort((a, b) => a.dist - b.dist || a.node - b.node);
    ctx.state.innerHTML = `
      ${last ? `<div class="rounded-2xl ${data.found ? "bg-ok-soft text-ok" : "bg-danger-soft text-danger"} p-3 mb-3 text-sm font-semibold">
        ${data.found ? `Path ${data.path.map((p) => UI.escape(n[p])).join(" → ")} · ${+data.distanceKm.toFixed(1)} km` : "Not reachable: the heap ran empty before the target was popped."}</div>` : ""}
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Heap after step (sorted view)</h4>
      <div class="flex flex-wrap gap-1.5 mb-4">${heap.length ? heap.map((h, i) => `<span class="px-2 py-1 rounded-lg text-xs font-mono font-semibold ${i === 0 ? "bg-brand text-brand-fg" : "bg-surface-2"}">(${+h.dist.toFixed(1)}, ${UI.escape(n[h.node])})</span>`).join("") : '<span class="text-sm text-faint">empty</span>'}</div>
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Distance table</h4>
      <div class="max-h-[260px] overflow-y-auto rounded-xl border border-line"><table class="list"><thead><tr><th>Area</th><th class="text-right">dist (km)</th><th></th></tr></thead><tbody>
        ${rows.map((r) => `<tr class="${r.id === step.popped ? "bg-brand-soft" : ""}"><td class="font-semibold">${UI.escape(n[r.id])}</td>
          <td class="text-right font-mono">${r.d < 0 ? "∞" : +r.d.toFixed(1)}</td>
          <td class="text-right">${settled.has(r.id) ? '<span class="badge">settled</span>' : ""}</td></tr>`).join("")}
      </tbody></table></div>`;
  },

  destroy(ctx) { LearnGraph.destroy(ctx); },
};
