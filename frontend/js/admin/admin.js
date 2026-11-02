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
    document.querySelectorAll(".nav").forEach((n) => n.addEventListener("click", () => this.open(n.dataset.section)));
    this.liveView = new CityMapView("liveMap", this.mapData);
    this.surgeLayer = L.layerGroup().addTo(this.liveView.map);
    Live.start("admin", () => this.refresh());
  },

  open(name) {
    this.current = name;
    document.querySelectorAll(".nav").forEach((n) => n.classList.toggle("active", n.dataset.section === name));
    document.querySelectorAll("[data-section-body]").forEach((s) => (s.hidden = s.dataset.sectionBody !== name));
    if (name === "dashboard") this.liveView.invalidate();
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
    document.getElementById("cOnline").textContent = c.onlineDrivers;
    document.getElementById("cActive").textContent = c.activeRides;
    document.getElementById("cWaiting").textContent = c.searching;
    document.getElementById("cPending").textContent = c.pendingApprovals;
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
        ? data.items.map((i) => `<li><span class="muted small">${new Date(i.time * 1000).toLocaleTimeString([], { hour: "2-digit", minute: "2-digit", second: "2-digit" })}</span>${UI.escape(i.text)}</li>`).join("")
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
  return `<span class="badge ${colors[status] || ""}">${UI.status(status)}</span>`;
}

function rideStatusBadge(status) {
  const colors = { COMPLETED: "green", CANCELLED: "red", EXPIRED: "red", SEARCHING: "amber" };
  return `<span class="badge ${colors[status] || "blue"}">${UI.status(status)}</span>`;
}

document.addEventListener("DOMContentLoaded", () => Admin.init());
