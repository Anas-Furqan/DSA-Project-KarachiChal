// admin.js: sidebar navigation, the live dashboard map and demo tools.
// Other sections register themselves in Admin.sections (people.js, rides.js, roads.js, analytics.js).
const Admin = {
  sections: {},
  current: "dashboard",
  mapData: null,
  liveView: null,
  surgeLayer: null,
  live: null,
  pollTimer: null,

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
    this.wireDemo();
    this.liveView = new CityMapView("liveMap", this.mapData);
    this.surgeLayer = L.layerGroup().addTo(this.liveView.map);
    await this.pollLive();
    this.pollTimer = setInterval(() => this.pollLive(), 1500);
  },

  open(name) {
    this.current = name;
    document.querySelectorAll(".nav").forEach((n) => n.classList.toggle("active", n.dataset.section === name));
    document.querySelectorAll("[data-section-body]").forEach((s) => (s.hidden = s.dataset.sectionBody !== name));
    if (name === "dashboard") this.liveView.invalidate();
    if (this.sections[name]) this.sections[name].open();
  },

  async pollLive() {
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
    const speed = document.getElementById("demoSpeed");
    if (document.activeElement !== speed) {
      speed.value = this.live.demoSpeed;
      document.getElementById("speedValue").textContent = this.live.demoSpeed;
    }
    for (const name of Object.keys(this.sections)) {
      if (this.sections[name].onLive) this.sections[name].onLive(this.live);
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

  wireDemo() {
    document.getElementById("demoDriversBtn").addEventListener("click", (e) => this.demo(e.currentTarget, "/api/admin/demo/drivers", { count: 10 }));
    document.getElementById("demoRidesBtn").addEventListener("click", (e) => this.demo(e.currentTarget, "/api/admin/demo/rides", { count: 5 }));
    const speed = document.getElementById("demoSpeed");
    speed.addEventListener("input", () => (document.getElementById("speedValue").textContent = speed.value));
    speed.addEventListener("change", () => this.demo(null, "/api/admin/demo/speed", { value: Number(speed.value) }));
  },

  async demo(button, path, body) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post(path, body);
        UI.toast("Done", r.message);
        await this.pollLive();
      } catch (e) {
        UI.error(e, "Demo tool failed");
      }
    });
  },
};

function driverStatusBadge(status) {
  const colors = { AVAILABLE: "green", TO_PICKUP: "blue", AT_PICKUP: "blue", ON_TRIP: "blue", PENDING: "amber", REJECTED: "red" };
  return `<span class="badge ${colors[status] || ""}">${UI.status(status)}</span>`;
}

function rideStatusBadge(status) {
  const colors = { COMPLETED: "green", CANCELLED: "red", EXPIRED: "red", SEARCHING: "amber" };
  return `<span class="badge ${colors[status] || "blue"}">${UI.status(status)}</span>`;
}

document.addEventListener("DOMContentLoaded", () => Admin.init());
