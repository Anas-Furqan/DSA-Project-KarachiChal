// rider.js: Where to → choose ride → live ride → rate, plus ride history
const Rider = {
  view: null,
  pickup: null,
  drop: null,
  type: "MINI",
  step: "where",
  pollTimer: null,
  lastStatus: null,
  skippedRateId: null,
  seenCancelId: null,
  toRateId: null,

  async init() {
    this.wireRegister();
    Auth.wireTabs();
    await Auth.start("rider", () => this.enter());
  },

  async enter() {
    UI.show("historyBtn", true);
    if (!this.view) {
      try {
        const mapData = await API.get("/api/map");
        this.view = new CityMapView("map", mapData);
        this.view.onAreaClick = (id) => this.onMapClick(id, mapData.areas[id].name);
      } catch (e) {
        UI.error(e, "Could not load the map");
        return;
      }
      this.wire();
    }
    this.view.invalidate();
    await this.refresh();
    clearInterval(this.pollTimer);
    this.pollTimer = setInterval(() => this.refresh(), 1500);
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
      }));
    document.querySelectorAll("[data-back]").forEach((b) => b.addEventListener("click", () => this.showStep(b.dataset.back)));
    document.getElementById("quoteBtn").addEventListener("click", (e) => this.quote(e.currentTarget));
    document.getElementById("bookBtn").addEventListener("click", (e) => this.book(e.currentTarget));
    document.getElementById("cancelBtn").addEventListener("click", (e) => this.cancel(e.currentTarget));
    document.getElementById("skipRateBtn").addEventListener("click", () => { this.skippedRateId = this.toRateId; this.showStep("where"); });
    document.getElementById("historyBtn").addEventListener("click", () => this.showHistory());
    document.querySelectorAll("#stars button").forEach((b) => b.addEventListener("click", () => this.rate(Number(b.dataset.star))));
  },

  showStep(name) {
    this.step = name;
    document.querySelectorAll("#flowCard .step").forEach((s) => (s.hidden = s.dataset.step !== name));
    if (name === "where") {
      this.view.showRoute("trip", null);
      this.view.showRoute("to-pickup", null);
      this.view.setDrivers([], 0);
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
  },

  async quote(button) {
    this.pickup = this.pickupSearch.selectedId;
    this.drop = this.dropSearch.selectedId;
    if (this.pickup === null) { document.getElementById("pickupInput").classList.add("invalid"); UI.toast("Choose a pickup from the list", "", "warn"); return; }
    if (this.drop === null) { document.getElementById("dropInput").classList.add("invalid"); UI.toast("Choose a drop from the list", "", "warn"); return; }
    if (this.pickup === this.drop) { UI.toast("Pickup and drop must be different", "", "warn"); return; }
    await UI.busy(button, async () => {
      try {
        const q = await API.get(`/api/rider/quote?from=${this.pickup}&to=${this.drop}`);
        for (const t of Object.keys(q.fares)) document.querySelector(`[data-fare="${t}"]`).textContent = UI.money(q.fares[t]);
        document.getElementById("routeText").textContent =
          `${q.names[0]} → ${q.names[q.names.length - 1]} · ${q.distanceKm.toFixed(1)} km · about ${Math.round(q.etaMin)} min`;
        document.getElementById("surgeText").textContent = q.surge > 1 ? `High demand near your pickup: prices are ${q.surge}x right now.` : "";
        this.view.markAreas(this.pickup, this.drop);
        this.view.showRoute("preview", q.nodes, true);
        this.showStep("choose");
      } catch (e) {
        UI.error(e, "No route");
      }
    });
  },

  async book(button) {
    await UI.busy(button, async () => {
      try {
        await API.post("/api/rider/book", { pickupAreaId: this.pickup, dropAreaId: this.drop, rideType: this.type });
        this.view.showRoute("preview", null);
        this.lastStatus = null;
        await this.refresh();
      } catch (e) {
        UI.error(e, "Booking failed");
      }
    });
  },

  async cancel(button) {
    if (!confirm("Cancel this ride?")) return;
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/rider/cancel");
        this.seenCancelId = r.id;
        UI.toast("Ride cancelled", "");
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
    if (data.ride) {
      this.renderLive(data);
      if (this.step !== "live") this.showStep("live");
      return;
    }
    if (data.lastCancelled && data.lastCancelled.id !== this.seenCancelId && this.lastStatus) {
      this.seenCancelId = data.lastCancelled.id;
      UI.toast("Ride cancelled", data.lastCancelled.cancelReason, "error", 6000);
    }
    this.lastStatus = null;
    if (data.toRate && data.toRate.id !== this.skippedRateId) {
      if (this.step !== "rate") this.showRate(data.toRate);
      return;
    }
    if (this.step === "live" || this.step === "rate") this.showStep("where");
  },

  renderLive(data) {
    const r = data.ride;
    const d = data.driver;
    const title = document.getElementById("liveTitle");
    const status = document.getElementById("liveStatus");
    const detail = document.getElementById("liveDetail");
    if (r.status === "WAITING" && r.searching) {
      title.textContent = "Finding your driver";
      status.textContent = "Offer sent to the nearest driver";
      detail.textContent = `Offer ${r.offersMade}, ${Math.max(0, Math.round(r.offerSecondsLeft))} s left to answer. If they say no, the next nearest driver gets it.`;
    } else if (r.status === "WAITING") {
      title.textContent = "All drivers are busy";
      status.textContent = data.queuePosition ? `You are #${data.queuePosition} in the waiting line` : "Waiting for a driver";
      detail.textContent = "Your ride will be offered as soon as a driver is free.";
    } else if (r.status === "ASSIGNED") {
      title.textContent = "Driver on the way";
      status.textContent = d && d.reachedTarget ? "Your driver is at the pickup" : "Your driver is coming to the pickup";
      detail.textContent = r.pickupName;
    } else if (r.status === "ARRIVED") {
      title.textContent = "Your driver has arrived";
      status.textContent = "Please meet your driver at " + r.pickupName;
      detail.textContent = "";
    } else {
      title.textContent = "On your way";
      status.textContent = d && d.reachedTarget ? "You have reached " + r.dropName : "Heading to " + r.dropName;
      detail.textContent = "";
    }
    if (this.lastStatus && this.lastStatus !== r.status) {
      const messages = { ASSIGNED: "A driver accepted your ride", ARRIVED: "Your driver has arrived", IN_PROGRESS: "Trip started" };
      if (messages[r.status]) UI.toast(messages[r.status], d ? d.name + " · " + d.plate : "");
    }
    this.lastStatus = r.status;

    UI.show("driverBox", !!d);
    if (d) {
      document.getElementById("driverName").textContent = d.name;
      document.getElementById("driverMeta").textContent = `${d.plate} · ${d.type} · ${UI.rating(d.rating, d.ratingCount)}`;
      document.getElementById("driverInitials").textContent = d.name.split(" ").map((p) => p[0]).join("").slice(0, 2).toUpperCase();
      const moving = d.etaSeconds > 0;
      document.getElementById("etaText").textContent = moving ? UI.duration(d.etaSeconds) : "";
      document.getElementById("etaLabel").textContent = moving ? (r.status === "ASSIGNED" ? "to pickup" : "to drop") : "";
    }
    document.getElementById("liveRoute").textContent = `${r.pickupName} → ${r.dropName}`;
    document.getElementById("liveFare").textContent = UI.money(r.fare) + (r.surge > 1 ? ` (${r.surge}x)` : "");
    UI.show("cancelBtn", r.status === "WAITING" || r.status === "ASSIGNED");

    this.view.markAreas(r.pickup, r.drop);
    this.view.showRoute("trip", r.tripNodes);
    const toPickup = r.status === "ASSIGNED" && d && d.legs.length ? [d.legs[0].from, ...d.legs.map((l) => l.to)] : null;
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
    if (this.step === "live") { UI.toast("Finish your current ride first", "", "warn"); return; }
    this.showStep("history");
    const box = document.getElementById("historyList");
    box.innerHTML = '<p class="empty">Loading…</p>';
    try {
      const data = await API.get("/api/rider/history");
      box.innerHTML = data.rides.length ? data.rides.map((r) => `
        <div class="history-item">
          <div><b>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</b>
            <p class="muted small">${UI.date(r.createdAt)} · ${r.type}${r.driver ? " · " + UI.escape(r.driver.name) : ""}</p></div>
          <div style="text-align:right"><b>${r.status === "COMPLETED" ? UI.money(r.fare) : "–"}</b>
            <p class="small">${statusBadge(r)}${r.rating ? " " + "★".repeat(r.rating) : ""}</p></div>
        </div>`).join("") : '<p class="empty">No rides yet. Book your first one!</p>';
    } catch (e) {
      box.innerHTML = '<p class="empty">Could not load your rides.</p>';
    }
  },
};

function statusBadge(r) {
  const color = r.status === "COMPLETED" ? "green" : r.status === "CANCELLED" ? "red" : "blue";
  return `<span class="badge ${color}" title="${UI.escape(r.cancelReason || "")}">${UI.status(r.status)}</span>`;
}

document.addEventListener("DOMContentLoaded", () => Rider.init());
