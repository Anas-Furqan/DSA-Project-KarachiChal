// rider.js: Where to → choose ride and set your price → live offers from drivers → trip → rate
const Rider = {
  view: null,
  pickup: null,
  drop: null,
  type: "MINI",
  quote: null,
  step: "where",
  data: null,
  lastStatus: null,
  skippedRateId: null,
  seenClosedId: null,
  lastBidCount: 0,
  receivedAt: 0,

  async init() {
    this.wireRegister();
    await Auth.start("rider", () => this.enter());
  },

  async enter() {
    UI.show("historyBtn", true);
    if (!this.view) {
      try {
        const mapData = await API.get("/api/map");
        this.mapData = mapData;
        this.view = new CityMapView("map", mapData);
        this.view.coverage = sheetCoverage;
        this.view.fitAll();
        this.view.onAreaClick = (id) => this.onMapClick(id, mapData.areas[id].name);
      } catch (e) {
        UI.error(e, "Could not load the map");
        return;
      }
      this.wire();
      setInterval(() => this.tick(), 1000);
    }
    this.view.invalidate();
    Live.start("rider", () => this.refresh());
  },

  wireRegister() {
    const form = document.getElementById("registerForm");
    form.addEventListener("submit", async (e) => {
      e.preventDefault();
      const body = { name: form.name.value.trim(), phone: form.phone.value.trim(), password: form.password.value };
      if (!body.name || !body.phone || !body.password) { UI.toast("Fill in every field", "", "warn"); return; }
      await UI.busy(form.querySelector("button[type=submit]"), async () => {
        try {
          await API.post("/api/auth/register-rider", body);
          const login = await API.post("/api/auth/login", { phone: body.phone, password: body.password });
          Session.set("rider", login.token);
          form.reset();
          const me = await API.get("/api/auth/me");
          UI.toast("Welcome, " + me.user.name, "Your account is ready.");
          Auth.enter(me.user);
        } catch (err) {
          UI.error(err, "Could not create account");
        }
      });
    });
  },

  wire() {
    this.pickupSearch = new AreaSearch(document.getElementById("pickupInput"), (id) => { this.pickup = id; this.updateMarks(); });
    this.dropSearch = new AreaSearch(document.getElementById("dropInput"), (id) => { this.drop = id; this.updateMarks(); });
    document.querySelectorAll("#rideTypes .choice").forEach((c) =>
      c.addEventListener("click", () => {
        this.type = c.dataset.type;
        document.querySelectorAll("#rideTypes .choice").forEach((x) => x.classList.toggle("active", x === c));
        this.setFareToEstimate();
      }));
    document.getElementById("fareInput").addEventListener("input", () => this.checkFare());
    document.querySelectorAll("[data-back]").forEach((b) => b.addEventListener("click", () => this.showStep(b.dataset.back)));
    document.getElementById("quoteBtn").addEventListener("click", (e) => this.getQuote(e.currentTarget));
    document.getElementById("requestBtn").addEventListener("click", (e) => this.sendRequest(e.currentTarget));
    document.getElementById("cancelSearchBtn").addEventListener("click", (e) => this.cancel(e.currentTarget));
    document.getElementById("cancelBtn").addEventListener("click", (e) => this.cancel(e.currentTarget));
    document.getElementById("callBtn").addEventListener("click", () => {
      const d = this.data && this.data.driver;
      if (d) UI.toast("Call " + d.name, d.phone, "info", 6000);
    });
    document.querySelectorAll("[data-raise]").forEach((b) => b.addEventListener("click", () => this.raise(b, Number(b.dataset.raise))));
    document.querySelectorAll("[data-resend]").forEach((b) => b.addEventListener("click", () => this.resend(b, Number(b.dataset.resend))));
    document.getElementById("skipRateBtn").addEventListener("click", () => { this.skippedRateId = this.toRateId; this.showStep("where"); });
    document.getElementById("historyBtn").addEventListener("click", () => this.showHistory());
    document.querySelectorAll("#stars button").forEach((b) => b.addEventListener("click", () => this.rate(Number(b.dataset.star))));
  },

  showStep(name) {
    const changed = this.step !== name;
    this.step = name;
    document.querySelectorAll("#flowCard .step").forEach((s) => (s.hidden = s.dataset.step !== name));
    if (changed) window.dispatchEvent(new CustomEvent("sheet", { detail: name === "searching" || name === "history" ? "expand" : "collapse" }));
    if (name === "where") {
      this.view.showRoute("trip", null);
      this.view.showRoute("to-pickup", null);
      this.refreshNearby();
    }
  },

  onMapClick(id, name) {
    if (this.step !== "where") return;
    if (this.pickup === null || (this.pickup !== null && this.drop !== null)) {
      this.pickup = id;
      this.pickupSearch.set(id, name);
      if (this.drop === id) { this.drop = null; this.dropSearch.set(null, ""); }
    } else if (id !== this.pickup) {
      this.drop = id;
      this.dropSearch.set(id, name);
    }
    this.updateMarks();
  },

  updateMarks() {
    this.view.markAreas(this.pickup, this.drop);
    this.view.showRoute("preview", null);
    this.refreshNearby();
  },

  // approved, online drivers within the search radius of the pickup
  async refreshNearby() {
    if (this.pickup === null || (this.step !== "where" && this.step !== "choose" && this.step !== "searching")) return;
    try {
      const data = await API.get("/api/rider/nearby?areaId=" + this.pickup);
      if (this.step === "where" || this.step === "choose" || this.step === "searching") this.view.setDrivers(data.drivers, data.now);
    } catch (e) { /* not important */ }
  },

  async getQuote(button) {
    this.pickup = this.pickupSearch.selectedId;
    this.drop = this.dropSearch.selectedId;
    if (this.pickup === null) { document.getElementById("pickupInput").classList.add("invalid"); UI.toast("Choose a pickup from the list", "", "warn"); return; }
    if (this.drop === null) { document.getElementById("dropInput").classList.add("invalid"); UI.toast("Choose a drop from the list", "", "warn"); return; }
    if (this.pickup === this.drop) { UI.toast("Pickup and drop must be different", "", "warn"); return; }
    await UI.busy(button, async () => {
      try {
        const q = await API.get(`/api/rider/quote?from=${this.pickup}&to=${this.drop}`);
        this.quote = q;
        for (const t of Object.keys(q.fares)) document.querySelector(`[data-fare="${t}"]`).textContent = "~" + UI.money(q.fares[t].estimate);
        document.getElementById("routeText").textContent =
          `${q.names[0]} → ${q.names[q.names.length - 1]} · ${q.distanceKm.toFixed(1)} km · about ${Math.round(q.etaMin)} min`;
        document.getElementById("surgeText").textContent = q.surge > 1 ? `High demand near your pickup: estimates are ${q.surge}x right now.` : "";
        this.view.markAreas(this.pickup, this.drop);
        this.view.showRoute("preview", q.nodes, true);
        this.setFareToEstimate();
        this.showStep("choose");
      } catch (e) {
        UI.error(e, "No route");
      }
    });
  },

  setFareToEstimate() {
    if (!this.quote) return;
    document.getElementById("fareInput").value = this.quote.fares[this.type].estimate;
    this.checkFare();
  },

  // the button only works between the minimum (80% of the estimate) and the maximum
  checkFare() {
    if (!this.quote) return false;
    const f = this.quote.fares[this.type];
    const fare = Number(document.getElementById("fareInput").value);
    const hint = document.getElementById("fareHint");
    const button = document.getElementById("requestBtn");
    let ok = true;
    if (!fare || fare < f.min) { hint.textContent = `Minimum fare is Rs ${f.min}`; ok = false; }
    else if (fare > f.max) { hint.textContent = `Maximum fare is Rs ${f.max}`; ok = false; }
    else hint.textContent = `Estimated fare Rs ${f.estimate} · you can offer from Rs ${f.min}`;
    hint.classList.toggle("!text-danger", !ok);
    button.disabled = !ok;
    return ok;
  },

  async sendRequest(button) {
    if (!this.checkFare()) return;
    const fare = Number(document.getElementById("fareInput").value);
    await UI.busy(button, async () => {
      try {
        await API.post("/api/rider/request", { pickupAreaId: this.pickup, dropAreaId: this.drop, rideType: this.type, fare });
        this.view.showRoute("preview", null);
        this.lastStatus = null;
        await this.refresh();
      } catch (e) {
        UI.error(e, "Request failed");
      }
    });
    this.checkFare();
  },

  async raise(button, percent) {
    const r = this.data && this.data.ride;
    if (!r) return;
    const fare = Math.min(r.maxFare, Math.round(r.offerFare * (1 + percent / 100)));
    await UI.busy(button, async () => {
      try {
        await API.post("/api/rider/raise", { fare });
        UI.toast("Offer raised", "Drivers now see Rs " + fare);
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not raise the fare");
      }
    });
  },

  // an expired request is sent again as a new request at a higher price
  async resend(button, percent) {
    const last = this.expiredRide;
    if (!last) return;
    const fare = Math.min(last.maxFare, Math.round(last.offerFare * (1 + percent / 100)));
    await UI.busy(button, async () => {
      try {
        await API.post("/api/rider/request", { pickupAreaId: last.pickup, dropAreaId: last.drop, rideType: last.type, fare });
        UI.toast("Request sent again", "Your offer is now Rs " + fare);
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not send the request");
      }
    });
  },

  async acceptBid(button, driverId) {
    await UI.busy(button, async () => {
      try {
        await API.post("/api/rider/accept-bid", { driverId });
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not accept this offer");
        await this.refresh();
      }
    });
  },

  async cancel(button) {
    const reason = await Reasons.ask("Why do you want to cancel?", Reasons.rider);
    if (!reason) return;
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/rider/cancel", { reason });
        this.seenClosedId = r.id;
        UI.toast("Ride cancelled", reason);
        await this.refresh();
      } catch (e) {
        UI.error(e, "Cannot cancel");
      }
    });
  },

  async rate(stars) {
    document.querySelectorAll("#stars button").forEach((b) => b.classList.toggle("on", Number(b.dataset.star) <= stars));
    try {
      await API.post("/api/rider/rate", { rideId: this.toRateId, rating: stars });
      UI.toast("Thanks for rating", `You gave ${stars} star${stars > 1 ? "s" : ""}.`);
      this.showStep("where");
    } catch (e) {
      UI.error(e, "Rating failed");
    }
  },

  async refresh() {
    let data;
    try {
      data = await API.get("/api/rider/current");
    } catch (e) {
      return;
    }
    this.data = data;
    this.receivedAt = performance.now();
    const r = data.ride;
    if (r && r.status === "SEARCHING") {
      this.renderSearching(data);
      if (this.step !== "searching") this.showStep("searching");
      this.lastStatus = r.status;
      return;
    }
    if (r) {
      this.renderLive(data);
      if (this.step !== "live") this.showStep("live");
      return;
    }
    const closed = data.lastClosed;
    if (closed && closed.id !== this.seenClosedId && this.lastStatus) {
      this.seenClosedId = closed.id;
      if (closed.status === "EXPIRED") {
        this.expiredRide = closed;
        document.getElementById("expiredText").textContent =
          `Nobody took ${closed.pickupName} → ${closed.dropName} at Rs ${closed.offerFare}. Raise your fare?`;
        this.lastStatus = null;
        this.showStep("expired");
        return;
      }
      if (closed.cancelledBy !== "rider") UI.toast("Ride cancelled", closed.cancelReason, "error", 6000);
    }
    this.lastStatus = null;
    if (data.toRate && data.toRate.id !== this.skippedRateId) {
      if (this.step !== "rate") this.showRate(data.toRate);
      return;
    }
    if (this.step === "searching" || this.step === "live" || this.step === "rate") this.showStep("where");
    this.refreshNearby();
  },

  renderSearching(data) {
    const r = data.ride;
    document.getElementById("searchStatus").textContent = r.nearbyCount
      ? `Sent to ${r.nearbyCount} driver${r.nearbyCount > 1 ? "s" : ""} near ${r.pickupName}`
      : `No free ${r.type} drivers near ${r.pickupName} yet, still looking`;
    document.getElementById("searchDetail").textContent = `${r.pickupName} → ${r.dropName} · your offer Rs ${r.offerFare}`;
    const box = document.getElementById("bidList");
    if (data.bids.length > this.lastBidCount) UI.toast("New offer", "A driver sent you an offer", "info", 2500);
    this.lastBidCount = data.bids.length;
    const known = new Set(this.shownBids || []);
    this.shownBids = data.bids.map((b) => b.driverId + ":" + b.price);
    box.innerHTML = data.bids.length ? data.bids.map((b, i) => `
      <div class="bid-card flex items-center gap-3 p-3 rounded-2xl border ${i === 0 ? "border-ink bg-brand-soft/60" : "border-line bg-surface"} ${known.has(b.driverId + ":" + b.price) ? "" : "animate-slidein"}">
        <div class="avatar">${UI.escape(initials(b.driver.name))}</div>
        <div class="grow min-w-0"><b class="truncate block">${UI.escape(b.driver.name)}</b>
          <p class="small flex flex-wrap items-center gap-x-1.5 gap-y-0.5"><b>${UI.escape(vehicleName(b.driver))}</b><span class="plate-tag sm">${UI.escape(plateText(b.driver.plate))}</span></p>
          <p class="muted small truncate">${UI.rating(b.driver.rating, b.driver.ratingCount)} · ${b.driver.type}</p>
          <p class="text-xs font-semibold text-brand-ink">${Math.max(1, Math.round(b.etaMinutes))} min away${i === 0 ? " · cheapest" : ""}</p></div>
        <div class="text-right shrink-0"><div class="price text-xl font-extrabold tabular-nums">Rs ${b.price}</div>
          <button class="btn primary !px-3 !py-1.5 mt-1" data-accept="${b.driverId}">Accept</button></div>
      </div>`).join("") : `<div class="flex flex-col items-center gap-2 py-6 text-center text-faint text-sm">
        <i data-lucide="hourglass" class="w-6 h-6"></i>Waiting for drivers to answer.<br>Offers appear here, cheapest first.</div>`;
    UI.icons(box);
    box.querySelectorAll("[data-accept]").forEach((btn) => btn.addEventListener("click", () => this.acceptBid(btn, Number(btn.dataset.accept))));
    document.querySelectorAll("[data-raise]").forEach((b) => {
      b.disabled = Math.round(r.offerFare * (1 + Number(b.dataset.raise) / 100)) > r.maxFare;
    });
    this.view.markAreas(r.pickup, r.drop);
    this.view.showRoute("trip", r.tripNodes);
    this.tick();
  },

  tick() {
    const r = this.data && this.data.ride;
    if (!r || r.status !== "SEARCHING") return;
    const left = Math.max(0, r.secondsLeft - (performance.now() - this.receivedAt) / 1000);
    if (this.searchRide !== r.id || r.secondsLeft > this.searchTotal) { this.searchRide = r.id; this.searchTotal = Math.max(1, r.secondsLeft); }
    document.getElementById("searchBar").style.width = Math.min(100, (left / this.searchTotal) * 100) + "%";
    document.getElementById("searchTimer").textContent = `${Math.floor(left / 60)}:${String(Math.floor(left % 60)).padStart(2, "0")} left`;
  },

  renderLive(data) {
    const r = data.ride;
    const d = data.driver;
    const titles = { ACCEPTED: "Driver on the way", DRIVER_ARRIVING: "Driver on the way", ARRIVED: "Your driver has arrived", ON_TRIP: "On your way" };
    document.getElementById("liveTitle").textContent = titles[r.status] || "Your ride";
    let status = "";
    if (r.status === "ARRIVED") status = "Please meet your driver at " + r.pickupName;
    else if (r.status === "ON_TRIP") status = d && d.reachedTarget ? "You have reached " + r.dropName : "Heading to " + r.dropName;
    else status = d && d.reachedTarget ? "Your driver is at the pickup" : "Your driver is coming to " + r.pickupName;
    document.getElementById("liveStatus").textContent = status;
    document.getElementById("liveDetail").textContent = "";
    if (this.lastStatus && this.lastStatus !== r.status) {
      const messages = { DRIVER_ARRIVING: "Driver accepted", ARRIVED: "Your driver has arrived", ON_TRIP: "Trip started" };
      if (messages[r.status]) UI.toast(messages[r.status], d ? d.name + " · " + vehicleName(d) + " · " + plateText(d.plate) : "");
    }
    this.lastStatus = r.status;
    if (d) {
      document.getElementById("driverName").textContent = d.name;
      document.getElementById("driverMeta").textContent = `${UI.rating(d.rating, d.ratingCount)} · ${d.phone}`;
      document.getElementById("vehicleName").textContent = vehicleName(d);
      document.getElementById("vehicleType").textContent = TYPE_NAMES[d.type] || d.type;
      document.getElementById("vehiclePlate").textContent = plateText(d.plate);
      document.getElementById("driverInitials").textContent = initials(d.name);
      const moving = d.etaSeconds > 0;
      document.getElementById("etaText").textContent = moving ? UI.duration(d.etaSeconds) : "";
      document.getElementById("etaLabel").textContent = moving ? (r.status === "ON_TRIP" ? "to drop" : "to pickup") : "";
    }
    document.getElementById("liveRoute").textContent = `${r.pickupName} → ${r.dropName}`;
    document.getElementById("liveFare").textContent = UI.money(r.fare);
    UI.show("cancelBtn", r.status !== "ON_TRIP");
    this.view.markAreas(r.pickup, r.drop);
    this.view.showRoute("trip", r.tripNodes);
    const toPickup = r.status === "DRIVER_ARRIVING" && d && d.legs.length ? [d.legs[0].from, ...d.legs.map((l) => l.to)] : null;
    this.view.showRoute("to-pickup", toPickup);
    this.view.setDrivers(d ? [d] : [], data.now);
  },

  showRate(ride) {
    this.toRateId = ride.id;
    document.getElementById("rateText").textContent = `${ride.pickupName} → ${ride.dropName} with ${ride.driver ? ride.driver.name : "your driver"}`;
    document.getElementById("rateFare").textContent = UI.money(ride.fare);
    document.querySelectorAll("#stars button").forEach((b) => b.classList.remove("on"));
    this.showStep("rate");
  },

  async showHistory() {
    if (this.step === "live" || this.step === "searching") { UI.toast("Finish your current ride first", "", "warn"); return; }
    this.showStep("history");
    const box = document.getElementById("historyList");
    box.innerHTML = UI.skeleton(4);
    try {
      const data = await API.get("/api/rider/history");
      box.innerHTML = data.rides.length ? data.rides.map((r) => `
        <div class="flex justify-between gap-3 py-3 border-b border-line last:border-0">
          <div class="min-w-0"><b class="block truncate">${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</b>
            <p class="muted small">${UI.date(r.createdAt)} · ${r.type}${r.driver ? " · " + UI.escape(r.driver.name) : ""}</p></div>
          <div class="text-right shrink-0"><b>${r.status === "COMPLETED" ? UI.money(r.fare) : "–"}</b>
            <p class="small mt-0.5">${statusBadge(r)}${r.rating ? ' <span class="text-amber-400">' + "★".repeat(r.rating) + "</span>" : ""}</p></div>
        </div>`).join("") : `<div class="flex flex-col items-center gap-2 py-10 text-center text-faint text-sm"><i data-lucide="map" class="w-7 h-7"></i>No rides yet. Book your first one!</div>`;
      UI.icons(box);
    } catch (e) {
      box.innerHTML = '<p class="empty">Could not load your rides.</p>';
    }
  },
};

const TYPE_NAMES = { BIKE: "Bike", MINI: "Mini car", AC: "AC car" };

// "White Suzuki Alto", or the ride type when the driver gave no model
function vehicleName(d) {
  return [d.vehicleColor, d.vehicleModel].filter(Boolean).join(" ") || TYPE_NAMES[d.type] || d.type;
}

// plates are saved without the dash: KHI2222 -> KHI-2222
function plateText(plate) {
  const m = /^([A-Z]+)(\d+)$/.exec(plate || "");
  return m ? m[1] + "-" + m[2] : plate || "";
}

function initials(name) {
  return name.split(" ").map((p) => p[0]).join("").slice(0, 2).toUpperCase();
}

function statusBadge(r) {
  const color = r.status === "COMPLETED" ? "green" : r.status === "CANCELLED" || r.status === "EXPIRED" ? "red" : "blue";
  return `<span class="badge ${color}" title="${UI.escape(r.cancelReason || "")}">${UI.status(r.status)}</span>`;
}

document.addEventListener("DOMContentLoaded", () => Rider.init());
