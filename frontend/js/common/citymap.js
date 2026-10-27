// citymap.js: Leaflet map that only draws. Every route comes from the C++ Dijkstra.
class CityMapView {
  constructor(elementId, mapData) {
    this.areas = mapData.areas;
    this.roads = mapData.roads;
    this.roadLines = new Map();
    this.areaMarkers = new Map();
    this.routes = new Map();
    this.cars = new Map();
    this.serverNow = 0;
    this.receivedAt = performance.now();
    this.onAreaClick = null;

    this.map = L.map(elementId, { zoomSnap: 0.25, attributionControl: true });
    L.tileLayer("https://tile.openstreetmap.org/{z}/{x}/{y}.png", {
      attribution: '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>',
      maxZoom: 18,
      className: "map-tiles",
    }).addTo(this.map);
    this.map.fitBounds(L.latLngBounds(this.areas.map((a) => [a.lat, a.lng])).pad(0.05));

    for (const r of this.roads) {
      const line = L.polyline([this.latLng(r.from), this.latLng(r.to)], { className: "road", interactive: false }).addTo(this.map);
      this.roadLines.set(r.id, line);
    }
    for (const a of this.areas) {
      const icon = L.divIcon({ className: "", html: '<div class="area-dot"></div>', iconSize: [10, 10], iconAnchor: [5, 5] });
      const m = L.marker([a.lat, a.lng], { icon, title: a.name }).addTo(this.map);
      m.bindTooltip(a.name, { direction: "top", offset: [0, -6] });
      m.on("click", () => this.onAreaClick && this.onAreaClick(a.id));
      this.areaMarkers.set(a.id, m);
    }
    this.setRoads(this.roads);
    requestAnimationFrame(() => this.frame());
  }

  latLng(areaId) {
    const a = this.areas[areaId];
    return [a.lat, a.lng];
  }

  // roads: list of {id, traffic, blocked}; roads not in the list are normal
  setRoads(changed) {
    const byId = new Map(changed.map((r) => [r.id, r]));
    for (const [id, line] of this.roadLines) {
      const r = byId.get(id);
      const el = line.getElement();
      if (!el) continue;
      el.classList.toggle("blocked", !!(r && r.blocked));
      el.classList.toggle("traffic-2", !!(r && !r.blocked && r.traffic >= 1.5 && r.traffic < 2.5));
      el.classList.toggle("traffic-3", !!(r && !r.blocked && r.traffic >= 2.5));
    }
  }

  markAreas(pickup, drop) {
    for (const [id, m] of this.areaMarkers) {
      const dot = m.getElement() && m.getElement().querySelector(".area-dot");
      if (!dot) continue;
      dot.classList.toggle("pickup", id === pickup);
      dot.classList.toggle("drop", id === drop);
    }
  }

  // kind is "preview", "trip" or "to-pickup"; one line per kind
  showRoute(kind, nodes, fit = false) {
    const old = this.routes.get(kind);
    if (old) old.remove();
    this.routes.delete(kind);
    if (!nodes || nodes.length < 2) return;
    const line = L.polyline(nodes.map((n) => this.latLng(n)), { className: "route " + kind, interactive: false }).addTo(this.map);
    this.routes.set(kind, line);
    if (fit) this.map.fitBounds(line.getBounds().pad(0.3), { maxZoom: 14 });
  }

  clearRoutes() {
    for (const line of this.routes.values()) line.remove();
    this.routes.clear();
  }

  // drivers: list of driverLive objects from the API; now: server clock in seconds
  setDrivers(drivers, now) {
    this.serverNow = now;
    this.receivedAt = performance.now();
    const seen = new Set();
    for (const d of drivers) {
      seen.add(d.id);
      let car = this.cars.get(d.id);
      if (!car) {
        const icon = L.divIcon({
          className: "car-icon",
          html: '<svg class="car" viewBox="0 0 26 26"><rect class="body" x="8" y="4" width="10" height="18" rx="4"/><rect x="9.5" y="7" width="7" height="4" rx="1.2" fill="#fff" opacity="0.85"/></svg>',
          iconSize: [26, 26],
          iconAnchor: [13, 13],
        });
        const marker = L.marker([d.lat, d.lng], { icon, zIndexOffset: 1000, interactive: true }).addTo(this.map);
        marker.bindTooltip("", { direction: "top", offset: [0, -12], className: "car-tip" });
        car = { marker, heading: 0 };
        this.cars.set(d.id, car);
      }
      car.data = d;
      const el = car.marker.getElement();
      if (el) {
        el.classList.toggle("busy", d.status !== "AVAILABLE" && d.status !== "OFFERED");
        el.classList.toggle("offered", d.status === "OFFERED");
      }
      car.marker.setTooltipContent(`<b>${UI.escape(d.name)}</b> · ${d.type} · ${UI.escape(d.plate)}<br>${UI.status(d.status)}`);
    }
    for (const [id, car] of this.cars) {
      if (!seen.has(id)) {
        car.marker.remove();
        this.cars.delete(id);
      }
    }
  }

  clock() {
    return this.serverNow + (performance.now() - this.receivedAt) / 1000;
  }

  // position from the leg the car is on; between polls it keeps moving smoothly
  carPosition(d, now) {
    if (!d.legs || d.legs.length === 0) return { pos: [d.lat, d.lng], heading: null };
    let leg = d.legs[d.legs.length - 1];
    for (const l of d.legs) {
      if (now < l.end) { leg = l; break; }
    }
    const span = leg.end - leg.start;
    const p = span > 0 ? Math.min(1, Math.max(0, (now - leg.start) / span)) : 1;
    const a = this.latLng(leg.from);
    const b = this.latLng(leg.to);
    const heading = Math.atan2((b[1] - a[1]) * Math.cos(a[0] * Math.PI / 180), b[0] - a[0]) * 180 / Math.PI;
    return { pos: [a[0] + (b[0] - a[0]) * p, a[1] + (b[1] - a[1]) * p], heading };
  }

  frame() {
    const now = this.clock();
    for (const car of this.cars.values()) {
      if (!car.data) continue;
      const { pos, heading } = this.carPosition(car.data, now);
      car.marker.setLatLng(pos);
      if (heading !== null) car.heading = heading;
      const svg = car.marker.getElement() && car.marker.getElement().querySelector(".car");
      if (svg) svg.style.transform = `rotate(${car.heading.toFixed(1)}deg)`;
    }
    requestAnimationFrame(() => this.frame());
  }

  invalidate() {
    setTimeout(() => this.map.invalidateSize(), 50);
  }
}
