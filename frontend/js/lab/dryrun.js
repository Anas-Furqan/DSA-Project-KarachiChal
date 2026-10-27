// dryrun.js: step through Dijkstra one heap pop at a time on the real map
const DryRun = {
  view: null,
  areas: null,
  data: null,
  i: 0,
  playTimer: null,
  layer: null,

  async open() {
    if (this.view) { this.view.invalidate(); return; }
    let mapData;
    try {
      mapData = await API.get("/api/map");
    } catch (e) {
      UI.error(e, "Could not load the map");
      return;
    }
    this.areas = mapData.areas;
    this.view = new CityMapView("drMap", mapData);
    this.layer = L.layerGroup().addTo(this.view.map);
    const sorted = [...this.areas].sort((a, b) => a.name.localeCompare(b.name));
    const options = sorted.map((a) => `<option value="${a.id}">${UI.escape(a.name)}</option>`).join("");
    document.getElementById("drFrom").innerHTML = options;
    document.getElementById("drTo").innerHTML = options;
    const byName = (n) => (this.areas.find((a) => a.name === n) || this.areas[0]).id;
    document.getElementById("drFrom").value = byName("Saddar");
    document.getElementById("drTo").value = byName("Gulshan-e-Iqbal");
    document.getElementById("drLoad").addEventListener("click", (e) => this.load(e.currentTarget));
    document.getElementById("drPrev").addEventListener("click", () => this.go(this.i - 1));
    document.getElementById("drNext").addEventListener("click", () => this.go(this.i + 1));
    document.getElementById("drPlay").addEventListener("click", () => this.togglePlay());
    document.addEventListener("keydown", (e) => {
      if (Lab.tab !== "dryrun" || e.target.tagName === "SELECT" || !this.data) return;
      if (e.key === "ArrowRight") this.go(this.i + 1);
      if (e.key === "ArrowLeft") this.go(this.i - 1);
    });
  },

  async load(button) {
    const from = Number(document.getElementById("drFrom").value);
    const to = Number(document.getElementById("drTo").value);
    if (from === to) { UI.toast("Pick two different areas", "", "warn"); return; }
    this.stop();
    await UI.busy(button, async () => {
      try {
        this.data = await API.get(`/api/dryrun/dijkstra?from=${from}&to=${to}`);
        this.i = 0;
        ["drPrev", "drNext", "drPlay"].forEach((id) => (document.getElementById(id).disabled = false));
        this.render();
        if (!this.data.found) UI.toast("Unreachable", "No path: a blocked road cut these areas apart", "warn");
      } catch (e) {
        UI.error(e, "Dry run failed");
      }
    });
  },

  go(i) {
    if (!this.data) return;
    this.i = Math.max(0, Math.min(this.data.steps.length - 1, i));
    this.render();
  },

  togglePlay() {
    if (this.playTimer) { this.stop(); return; }
    if (this.i >= this.data.steps.length - 1) this.i = -1;
    document.getElementById("drPlay").textContent = "Pause";
    this.playTimer = setInterval(() => {
      if (this.i >= this.data.steps.length - 1) { this.stop(); return; }
      this.go(this.i + 1);
    }, 900);
  },

  stop() {
    clearInterval(this.playTimer);
    this.playTimer = null;
    document.getElementById("drPlay").textContent = "Play";
  },

  km(d) { return d < 0 ? "∞" : d.toFixed(1); },

  render() {
    const d = this.data;
    const step = d.steps[this.i];
    const last = this.i === d.steps.length - 1;
    const settled = new Set();
    for (let k = 0; k <= this.i; k++) if (!d.steps[k].stale) settled.add(d.steps[k].popped);
    const changed = new Set(step.relaxed.map((r) => r.to));

    document.getElementById("drStep").textContent = `Step ${this.i + 1} of ${d.steps.length}`;
    const explain = document.getElementById("drExplain");
    let text = `Step ${this.i + 1}: ${step.explanation}`;
    if (last && d.found) text += ` Shortest path: ${d.pathNames.join(" → ")} = ${d.distanceKm.toFixed(1)} km.`;
    if (last && !d.found) text += " The heap is empty, so the destination cannot be reached.";
    explain.textContent = text;
    explain.classList.toggle("final", last);

    const order = [...this.areas].sort((a, b) => a.name.localeCompare(b.name));
    document.getElementById("drTable").innerHTML = "<tbody>" + order.map((a) => {
      const dist = step.distances[a.id];
      const cls = a.id === step.popped ? "current" : changed.has(a.id) ? "changed" : settled.has(a.id) ? "settled" : dist < 0 ? "inf" : "";
      return `<tr class="${cls}"><td>${UI.escape(a.name)}</td><td style="text-align:right">${this.km(dist)}</td></tr>`;
    }).join("") + "</tbody>";
    const heap = [...step.heap].sort((a, b) => a.dist - b.dist || a.node - b.node);
    document.getElementById("drHeap").innerHTML = heap.length
      ? heap.map((h) => `<div><span>${UI.escape(h.name)}</span><b>${h.dist.toFixed(1)}</b></div>`).join("")
      : '<p class="empty">empty</p>';

    this.layer.clearLayers();
    const dot = (id, cls, r) => L.circleMarker(this.view.latLng(id), { radius: r, className: cls, fillOpacity: 1, interactive: false }).addTo(this.layer);
    if (last && d.found) L.polyline(d.path.map((n) => this.view.latLng(n)), { className: "dr-path", interactive: false }).addTo(this.layer);
    for (const r of step.relaxed) L.polyline([this.view.latLng(r.from), this.view.latLng(r.to)], { className: "dr-relax", interactive: false }).addTo(this.layer);
    for (const h of step.heap) if (!settled.has(h.node)) dot(h.node, "dr-frontier", 8);
    for (const id of settled) dot(id, "dr-settled", 8);
    dot(step.popped, "dr-node", 12);
  },
};
