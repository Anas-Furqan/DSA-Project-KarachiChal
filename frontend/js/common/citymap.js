// citymap.js: Leaflet map that only draws. Every route comes from the C++ Dijkstra.
// Tiles follow the light / dark theme; cars are SVG markers drawn per ride type.
// Stadia's smooth styles need no key, but only on localhost. On any other host (e.g. *.hf.space)
// the map uses Esri's keyless light / dark gray canvas instead. If tiles still fail, it falls
// back to plain OpenStreetMap, dimmed by CSS in dark mode.
const OSM_ATTRIBUTION = '&copy; <a href="https://www.openstreetmap.org/copyright">OpenStreetMap</a>';
const STADIA_ATTRIBUTION = '&copy; <a href="https://stadiamaps.com/">Stadia Maps</a> ' + OSM_ATTRIBUTION;
const ESRI_ATTRIBUTION = 'Tiles &copy; <a href="https://www.esri.com/">Esri</a> &mdash; Esri, HERE, Garmin, &copy; OpenStreetMap contributors';
const ESRI_URL = "https://server.arcgisonline.com/ArcGIS/rest/services/Canvas/World_STYLE_Gray_Base/MapServer/tile/{z}/{y}/{x}";
const IS_LOCAL = ["localhost", "127.0.0.1", "[::1]"].indexOf(location.hostname) >= 0;
const TILES = IS_LOCAL
  ? {
      light: { url: "https://tiles.stadiamaps.com/tiles/alidade_smooth/{z}/{x}/{y}{r}.png", attribution: STADIA_ATTRIBUTION },
      dark: { url: "https://tiles.stadiamaps.com/tiles/alidade_smooth_dark/{z}/{x}/{y}{r}.png", attribution: STADIA_ATTRIBUTION },
    }
  : {
      light: { url: ESRI_URL.replace("STYLE", "Light"), attribution: ESRI_ATTRIBUTION, maxNativeZoom: 16 },
      dark: { url: ESRI_URL.replace("STYLE", "Dark"), attribution: ESRI_ATTRIBUTION, maxNativeZoom: 16, className: "tiles-esri-dark" },
    };
TILES.fallback = { url: "https://tile.openstreetmap.org/{z}/{x}/{y}.png", attribution: OSM_ATTRIBUTION, className: "tiles-dim" };

const CAR_SHAPES = {
  BIKE: '<rect class="body" x="11" y="4" width="8" height="22" rx="4"/><circle cx="15" cy="14" r="3.2" fill="#fff" opacity="0.9"/>',
  MINI: '<rect class="body" x="8" y="4" width="14" height="22" rx="5"/><rect x="10" y="8" width="10" height="4.5" rx="1.5" fill="#fff" opacity="0.85"/>',
  AC: '<rect class="body" x="7" y="2" width="16" height="26" rx="6"/><rect x="9.5" y="6.5" width="11" height="5" rx="1.5" fill="#fff" opacity="0.85"/><rect x="10" y="20" width="10" height="3" rx="1.2" fill="#fff" opacity="0.5"/>',
};

const PIN_HTML = {
  pickup: '<svg class="pin" width="30" height="38" viewBox="0 0 30 38"><path d="M15 37s12-12.4 12-22A12 12 0 0 0 3 15c0 9.6 12 22 12 22z" fill="#c1f11d" stroke="#14170f" stroke-width="2"/><circle cx="15" cy="15" r="4.5" fill="#14170f"/></svg>',
  drop: '<svg class="pin" width="30" height="38" viewBox="0 0 30 38"><path d="M15 37s12-12.4 12-22A12 12 0 0 0 3 15c0 9.6 12 22 12 22z" fill="#14170f" stroke="#fff" stroke-width="2"/><rect x="10.5" y="10.5" width="9" height="9" rx="1.5" fill="#c1f11d"/></svg>',
};

// space covered by the #sheet panel: on the left from 768px, at the bottom on phones
function sheetCoverage() {
  const sheet = document.getElementById("sheet");
  if (!sheet || sheet.offsetParent === null) return { left: 0, bottom: 0 };
  if (window.innerWidth >= 768) return { left: sheet.getBoundingClientRect().right, bottom: 0 };
  return { left: 0, bottom: sheet.offsetHeight };
}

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
    this.pins = new Map();
    this.tiles = null;
    // pages with a side panel or bottom sheet return the space it covers, so fits stay visible
    this.coverage = () => ({ left: 0, bottom: 0 });

    this.map = L.map(elementId, { zoomSnap: 0.25, attributionControl: true, zoomControl: false });
    L.control.zoom({ position: "topright" }).addTo(this.map);
    this.setTiles();
    this.onTheme = () => {
      if (this.gone()) window.removeEventListener("kc-theme", this.onTheme);
      else this.setTiles();
    };
    window.addEventListener("kc-theme", this.onTheme);
    this.fitAll();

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

  setTiles() {
    const dark = document.documentElement.classList.contains("dark");
    const source = CityMapView.useFallback ? TILES.fallback : dark ? TILES.dark : TILES.light;
    if (this.tiles) this.tiles.remove();
    this.tiles = L.tileLayer(source.url, {
      attribution: source.attribution,
      className: source.className || "",
      maxNativeZoom: source.maxNativeZoom || 19,
      maxZoom: 19,
    }).addTo(this.map);
    this.tiles.bringToBack();
    this.tiles.once("tileerror", () => {
      if (CityMapView.useFallback) return;
      CityMapView.useFallback = true;
      this.setTiles();
    });
  }

  fitOptions(maxZoom) {
    const c = this.coverage();
    return { paddingTopLeft: [c.left + 20, 70], paddingBottomRight: [20, c.bottom + 20], maxZoom };
  }

  fitAll() {
    this.map.fitBounds(L.latLngBounds(this.areas.map((a) => [a.lat, a.lng])), this.fitOptions(14));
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
    this.setPin("pickup", pickup);
    this.setPin("drop", drop);
  }

  setPin(kind, areaId) {
    const old = this.pins.get(kind);
    if (old && old.areaId === areaId) return;
    if (old) old.marker.remove();
    this.pins.delete(kind);
    if (areaId === null || areaId === undefined || !this.areas[areaId]) return;
    const icon = L.divIcon({ className: "", html: PIN_HTML[kind], iconSize: [30, 38], iconAnchor: [15, 37] });
    const marker = L.marker(this.latLng(areaId), { icon, zIndexOffset: 900, interactive: false }).addTo(this.map);
    this.pins.set(kind, { marker, areaId });
  }

  // kind is "preview", "trip" or "to-pickup"; one line per kind
  showRoute(kind, nodes, fit = false) {
    const old = this.routes.get(kind);
    if (old) old.remove();
    this.routes.delete(kind);
    if (!nodes || nodes.length < 2) return;
    const line = L.polyline(nodes.map((n) => this.latLng(n)), { className: "route " + kind, interactive: false }).addTo(this.map);
    if (line.getElement()) line.getElement().setAttribute("data-learn", "dijkstra");
    this.routes.set(kind, line);
    if (fit) this.map.fitBounds(line.getBounds().pad(0.15), this.fitOptions(14));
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
          html: `<svg class="car" viewBox="0 0 30 30">${CAR_SHAPES[d.type] || CAR_SHAPES.MINI}</svg>`,
          iconSize: [30, 30],
          iconAnchor: [15, 15],
        });
        const marker = L.marker([d.lat, d.lng], { icon, zIndexOffset: 1000, interactive: true }).addTo(this.map);
        marker.bindTooltip("", { direction: "top", offset: [0, -12], className: "car-tip" });
        car = { marker, heading: 0 };
        this.cars.set(d.id, car);
      }
      car.data = d;
      const el = car.marker.getElement();
      if (el) {
        el.classList.toggle("busy", d.status !== "AVAILABLE");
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

  // maps in a dialog or a dry run are thrown away with their element
  gone() {
    return !this.map.getContainer().isConnected;
  }

  frame() {
    if (this.gone()) return;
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
