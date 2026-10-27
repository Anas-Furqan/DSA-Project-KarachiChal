// roads.js: click a road to change traffic or block it; every change can be undone (stack on the server)
Admin.sections.roads = {
  view: null,
  selected: null,
  roadState: new Map(),

  open() {
    if (!this.view) this.build();
    this.view.invalidate();
    if (Admin.live) this.onLive(Admin.live);
  },

  build() {
    const mapData = Admin.mapData;
    this.view = new CityMapView("roadMap", mapData);
    for (const r of mapData.roads) {
      const hit = L.polyline([this.view.latLng(r.from), this.view.latLng(r.to)], { className: "road-hit", weight: 16, opacity: 0 })
        .addTo(this.view.map);
      hit.on("click", () => this.select(r));
      hit.bindTooltip(`${mapData.areas[r.from].name} – ${mapData.areas[r.to].name}`, { sticky: true });
    }
    document.querySelectorAll("#trafficChoices .choice").forEach((c) =>
      c.addEventListener("click", () => this.change({ action: "traffic", factor: Number(c.dataset.factor) }, c)));
    document.getElementById("blockBtn").addEventListener("click", (e) => {
      const state = this.stateOf(this.selected);
      this.change({ action: state.blocked ? "unblock" : "block" }, e.currentTarget);
    });
    document.getElementById("undoBtn").addEventListener("click", (e) => this.undo(e.currentTarget));
  },

  stateOf(road) {
    if (!road) return { traffic: 1, blocked: false };
    return this.roadState.get(road.id) || { traffic: 1, blocked: false };
  },

  select(road) {
    if (this.selected) {
      const old = this.view.roadLines.get(this.selected.id).getElement();
      if (old) old.classList.remove("selected");
    }
    this.selected = road;
    const el = this.view.roadLines.get(road.id).getElement();
    if (el) el.classList.add("selected");
    this.renderSelected();
  },

  renderSelected() {
    const r = this.selected;
    if (!r) return;
    const areas = Admin.mapData.areas;
    const state = this.stateOf(r);
    document.getElementById("roadTitle").textContent = `${areas[r.from].name} – ${areas[r.to].name}`;
    document.getElementById("roadInfo").textContent = `${r.km.toFixed(1)} km · ${state.blocked ? "blocked" : "traffic " + state.traffic + "x"}`;
    document.querySelectorAll("#trafficChoices .choice").forEach((c) => {
      c.classList.toggle("active", !state.blocked && Number(c.dataset.factor) === state.traffic);
      c.disabled = state.blocked;
    });
    const block = document.getElementById("blockBtn");
    block.disabled = false;
    block.textContent = state.blocked ? "Open road again" : "Block road";
    block.classList.toggle("danger", !state.blocked);
  },

  async change(body, button) {
    if (!this.selected) { UI.toast("Click a road on the map first", "", "warn"); return; }
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/road", { from: this.selected.from, to: this.selected.to, ...body });
        UI.toast("Road updated", r.message);
        await Admin.pollLive();
      } catch (e) {
        UI.error(e, "Road change failed");
      }
    });
  },

  async undo(button) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/undo");
        UI.toast("Undone", r.message);
        await Admin.pollLive();
      } catch (e) {
        UI.error(e, "Nothing to undo");
      }
    });
  },

  onLive(live) {
    this.roadState = new Map(live.roads.map((r) => [r.id, r]));
    const n = live.counts.undo;
    document.getElementById("undoCount").textContent = n + (n === 1 ? " change" : " changes");
    document.getElementById("undoBtn").disabled = n === 0;
    if (!this.view) return;
    this.view.setRoads(live.roads);
    this.view.setDrivers(live.drivers, live.now);
    this.renderSelected();
  },
};
