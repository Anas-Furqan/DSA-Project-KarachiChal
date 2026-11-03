// bfs.js: BFS dry run as expanding waves. Cells: a = hops (-1 unseen), b = 0 unseen / 1 in queue / 2 done, c = enqueue order.
// Each hop ring has its own colour; the area being dequeued is lime, a newly found area is outlined amber.
LearnViz.bfs = {
  sources: ["example", "live"],
  waves: ["#c1f11d", "#4ade80", "#38bdf8", "#a78bfa", "#f472b6", "#fb923c"],

  controls(source) {
    if (source === "example") {
      return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">
          <option value="1">Case 1: at most 2 hops</option><option value="2">Case 2: no limit</option></select>`;
    }
    setTimeout(() => LearnGraph.fillAreaSelects(LearnPlayer.root, ["Saddar"]), 0);
    return '<select class="input !py-2 !w-auto max-w-[180px]" data-area aria-label="Start area"></select>';
  },

  async prepare(source) {
    if (source === "live") await LearnGraph.areas();
  },

  query(source, root) {
    if (source === "example") return "source=example&case=" + (root.querySelector("[data-case]").value || 1);
    return "source=live&area=" + (root.querySelector("[data-area]").value || 0);
  },

  setup(ctx, data) {
    ctx.names = data.nodes.map((n) => n.name);
    if (data.example) {
      LearnGraph.svg(ctx, data);
    } else {
      LearnGraph.map(ctx);
      ctx.view.setRoads(data.roads.filter((r) => r.blocked || r.traffic !== 1));
    }
  },

  color(hops) { return this.waves[Math.min(hops, this.waves.length - 1)]; },

  render(ctx, step, index, data) {
    const cells = step.cells;
    if (data.example) {
      ctx.visual.querySelectorAll("[data-node]").forEach((g) => {
        const id = Number(g.dataset.node);
        const c = cells[id];
        const circle = g.querySelector("circle");
        circle.style.fill = c.a >= 0 ? this.color(c.a) : "";
        circle.style.stroke = id === step.mark2 ? "#f59e0b" : id === step.mark1 ? "#14170f" : "";
        circle.style.strokeWidth = id === step.mark1 || id === step.mark2 ? "5" : "";
        circle.style.strokeDasharray = c.b === 1 ? "6 4" : "";
        g.querySelectorAll("text").forEach((t) => (t.style.fill = c.a >= 0 ? "#14170f" : ""));
        g.querySelector("[data-dist]").textContent = c.a < 0 ? "–" : "h " + c.a;
      });
      ctx.visual.querySelectorAll("[data-edge]").forEach((e) => e.classList.remove("visit"));
      if (step.mark1 >= 0 && step.mark2 >= 0) {
        const e = LearnGraph.edge(ctx, step.mark1, step.mark2);
        if (e) e.classList.add("visit");
      }
    } else {
      ctx.layer.clearLayers();
      cells.forEach((c, id) => {
        if (c.a < 0) return;
        const current = id === step.mark1;
        L.circleMarker(ctx.view.latLng(id), {
          radius: current ? 12 : 8, color: id === step.mark2 ? "#f59e0b" : "#14170f", weight: current || id === step.mark2 ? 3 : 1.5,
          dashArray: c.b === 1 ? "4 3" : null, fillColor: this.color(c.a), fillOpacity: 0.95, interactive: false,
        }).bindTooltip(`${ctx.names[id]} · ${c.a} hop${c.a === 1 ? "" : "s"}`, { permanent: current, direction: "top", offset: [0, -8] }).addTo(ctx.layer);
      });
      if (step.mark1 >= 0 && step.mark2 >= 0) {
        L.polyline([ctx.view.latLng(step.mark1), ctx.view.latLng(step.mark2)], { color: "#f59e0b", weight: 6, interactive: false }).addTo(ctx.layer);
      }
    }
    this.state(ctx, step);
  },

  state(ctx, step) {
    const n = ctx.names;
    const queue = step.cells.map((c, id) => ({ id, ...c })).filter((c) => c.b === 1).sort((x, y) => x.c - y.c);
    const reached = step.cells.map((c, id) => ({ id, ...c })).filter((c) => c.a >= 0);
    const maxHop = Math.max(0, ...reached.map((c) => c.a));
    const rings = [];
    for (let h = 0; h <= maxHop; h++) rings.push(reached.filter((c) => c.a === h));
    ctx.state.innerHTML = `
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Queue (front → rear)</h4>
      <div class="flex flex-wrap items-center gap-1.5 mb-4">${queue.length ? queue.map((q, i) => `${i ? '<i data-lucide="chevron-right" class="w-3 h-3 text-faint"></i>' : ""}
        <span class="px-2.5 py-1 rounded-lg text-xs font-bold" style="background:${this.color(q.a)};color:#14170f">${UI.escape(n[q.id])}</span>`).join("")
        : '<span class="text-sm text-faint">empty</span>'}</div>
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Waves by hop</h4>
      <div class="flex flex-col gap-1.5">${rings.map((r, h) => `<div class="flex items-center gap-2 text-sm">
          <span class="w-16 shrink-0 text-xs font-bold px-2 py-1 rounded-lg text-center" style="background:${this.color(h)};color:#14170f">${h} hop${h === 1 ? "" : "s"}</span>
          <span class="text-muted">${r.map((c) => UI.escape(n[c.id])).join(", ")}</span></div>`).join("")}</div>`;
    UI.icons(ctx.state);
  },

  destroy(ctx) { LearnGraph.destroy(ctx); },
};
