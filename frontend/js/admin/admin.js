// admin.js: sidebar navigation, the live dashboard (map, counters, activity feed)
// Other sections register themselves in Admin.sections (approvals.js, drivers.js, riders.js, rides.js, ...).
// Updates arrive by server-sent events through Live, so nothing here polls on a timer.
const Admin = {
  sections: {},
  current: "dashboard",
  mapData: null,
  liveView: null,
  surgeLayer: null,
  live: null,

  async init() {
    await Auth.start("admin", () => this.enter());
  },

  async enter() {
    try {
      this.mapData = await API.get("/api/map");
    } catch (e) {
      UI.error(e, "Could not load the map");
      return;
    }
    document.querySelectorAll(".nav[data-section]").forEach((n) => n.addEventListener("click", () => this.open(n.dataset.section)));
    document.getElementById("activityList").innerHTML = UI.skeleton(6);
    document.getElementById("topSearch").addEventListener("keydown", (e) => {
      if (e.key !== "Enter") return;
      document.getElementById("driverSearch").value = e.target.value.trim();
      this.open("drivers");
    });
    this.liveView = new CityMapView("liveMap", this.mapData);
    this.surgeLayer = L.layerGroup().addTo(this.liveView.map);
    Live.start("admin", () => this.refresh());
  },

  open(name) {
    this.current = name;
    document.querySelectorAll(".nav[data-section]").forEach((n) => n.classList.toggle("active", n.dataset.section === name));
    window.scrollTo(0, 0);
    document.querySelectorAll("[data-section-body]").forEach((s) => (s.hidden = s.dataset.sectionBody !== name));
    if (name === "dashboard") {
      this.liveView.invalidate();
      this.loadActivity();
    }
    if (this.sections[name]) this.sections[name].open();
  },

  // called on every server change event
  async refresh() {
    try {
      this.live = await API.get("/api/admin/live");
    } catch (e) {
      return;
    }
    const c = this.live.counts;
    UI.countTo(document.getElementById("cOnline"), c.onlineDrivers);
    UI.countTo(document.getElementById("cActive"), c.activeRides);
    UI.countTo(document.getElementById("cWaiting"), c.searching);
    UI.countTo(document.getElementById("cPending"), c.pendingApprovals);
    document.getElementById("navPending").textContent = c.pendingApprovals > 0 ? c.pendingApprovals : "";
    this.liveView.setRoads(this.live.roads);
    this.liveView.setDrivers(this.live.drivers, this.live.now);
    this.drawSurge(this.live.surge);
    if (this.current === "dashboard") this.loadActivity();
    for (const name of Object.keys(this.sections)) {
      if (this.sections[name].onLive) this.sections[name].onLive(this.live);
    }
  },

  async loadActivity() {
    try {
      const data = await API.get("/api/admin/activity");
      document.getElementById("activityList").innerHTML = data.items.length
        ? data.items.map((i) => `<li class="relative pl-5 py-2.5 border-l border-line text-sm">
            <span class="absolute -left-[5px] top-4 w-2.5 h-2.5 rounded-full bg-brand ring-4 ring-surface"></span>
            <span class="block text-xs text-faint tabular-nums">${new Date(i.time * 1000).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" })}</span>${UI.escape(i.text)}</li>`).join("")
        : '<li class="empty">Nothing has happened yet.</li>';
    } catch (e) {
      /* the next change event tries again */
    }
  },

  drawSurge(zones) {
    this.surgeLayer.clearLayers();
    for (const z of zones) {
      const area = this.mapData.areas[z.area];
      L.circle([area.lat, area.lng], { radius: 900, className: "surge-zone" + (z.multiplier >= 2 ? " hot" : ""), interactive: false })
        .bindTooltip(`${area.name}: ${z.demand} waiting, ${z.supply} free drivers nearby → ${z.multiplier}x`)
        .addTo(this.surgeLayer);
    }
  },

  // <option> list of areas sorted by name, used by the driver forms
  areaOptions(selected) {
    return this.mapData.areas.slice().sort((a, b) => a.name.localeCompare(b.name))
      .map((a) => `<option value="${a.id}" ${a.id === selected ? "selected" : ""}>${UI.escape(a.name)}</option>`).join("");
  },
};

function driverStatusBadge(status) {
  const colors = { AVAILABLE: "green", TO_PICKUP: "blue", AT_PICKUP: "blue", ON_TRIP: "blue", PENDING: "amber", REJECTED: "red", SUSPENDED: "red" };
  return `<span class="badge ${colors[status] || ""}"><span class="w-1.5 h-1.5 rounded-full bg-current"></span>${UI.status(status)}</span>`;
}

function rideStatusBadge(status) {
  const colors = { COMPLETED: "green", CANCELLED: "red", EXPIRED: "red", SEARCHING: "amber" };
  return `<span class="badge ${colors[status] || "blue"}">${UI.status(status)}</span>`;
}

document.addEventListener("DOMContentLoaded", () => Admin.init());
