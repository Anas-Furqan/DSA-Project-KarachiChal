// graph.js: shared drawing for graph dry runs (Dijkstra, BFS).
// Example graphs are drawn as SVG from their row / column; live runs use the real Leaflet map.
const LearnGraph = {
  mapData: null,

  async areas() {
    if (!this.mapData) this.mapData = await API.get("/api/map");
    return this.mapData.areas;
  },

  // fills <select data-area> elements with the areas of the live map; defaults are area names
  async fillAreaSelects(root, defaults) {
    const areas = (await this.areas()).slice().sort((a, b) => a.name.localeCompare(b.name));
    root.querySelectorAll("select[data-area]").forEach((sel, i) => {
      const keep = sel.value;
      sel.innerHTML = areas.map((a) => `<option value="${a.id}">${UI.escape(a.name)}</option>`).join("");
      const named = areas.find((x) => x.name === defaults[i]);
      sel.value = keep || String(named ? named.id : areas[0].id);
    });
  },

  svg(ctx, data) {
    const nodes = data.nodes;
    const maxRow = Math.max(...nodes.map((n) => n.row));
    const maxCol = Math.max(...nodes.map((n) => n.col));
    const W = 640;
    const H = 420;
    const px = (n) => 60 + (n.col / Math.max(1, maxCol)) * (W - 120);
    const py = (n) => 60 + (n.row / Math.max(1, maxRow)) * (H - 120);
    const edges = data.roads.map((r) => {
      const a = nodes[r.from];
      const b = nodes[r.to];
      const mx = (px(a) + px(b)) / 2;
      const my = (py(a) + py(b)) / 2;
      const label = r.traffic !== 1 ? `${r.km}×${r.traffic}` : `${r.km}`;
      return `<g data-edge="${r.from}-${r.to}">
          <line x1="${px(a)}" y1="${py(a)}" x2="${px(b)}" y2="${py(b)}" class="lg-edge${r.blocked ? " blocked" : ""}" />
          <rect x="${mx - 17}" y="${my - 11}" width="34" height="22" rx="7" class="lg-label-bg" />
          <text x="${mx}" y="${my + 4}" text-anchor="middle" class="lg-label">${label}</text></g>`;
    }).join("");
    const circles = nodes.map((n) => `<g data-node="${n.id}" transform="translate(${px(n)},${py(n)})">
        <circle r="26" class="lg-node" />
        <text y="-2" text-anchor="middle" class="lg-name">${UI.escape(n.name)}</text>
        <text y="14" text-anchor="middle" class="lg-dist" data-dist="${n.id}">∞</text></g>`).join("");
    ctx.visual.innerHTML = `<svg viewBox="0 0 ${W} ${H}" class="w-full h-full max-h-[70vh]" role="img" aria-label="Example graph">${edges}${circles}</svg>`;
  },

  // the edge element between u and v (either direction)
  edge(ctx, u, v) {
    return ctx.visual.querySelector(`[data-edge="${u}-${v}"]`) || ctx.visual.querySelector(`[data-edge="${v}-${u}"]`);
  },

  map(ctx) {
    ctx.visual.innerHTML = '<div class="w-full h-full min-h-[300px] rounded-2xl overflow-hidden border border-line" data-lg-map></div>';
    const view = new CityMapView(ctx.visual.querySelector("[data-lg-map]"), this.mapData);
    view.invalidate();
    ctx.view = view;
    ctx.layer = L.layerGroup().addTo(view.map);
    return view;
  },

  destroy(ctx) {
    if (ctx.view) { ctx.view.map.remove(); ctx.view = null; }
  },
};
