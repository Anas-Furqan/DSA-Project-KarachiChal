// driver.js: go online / offline, answer offers, drive the trip step by step, earnings and history
const Driver = {
  view: null,
  vehicle: "MINI",
  pollTimer: null,
  data: null,
  lastOfferId: null,
  offerDeadline: 0,
  areaSearch: null,
  homeSearch: null,

  async init() {
    this.wireRegister();
    Auth.wireTabs();
    await Auth.start("driver", () => this.enter());
  },

  async enter() {
    if (!this.areaSearch) this.wire();
    await this.refresh();
    clearInterval(this.pollTimer);
    this.pollTimer = setInterval(() => this.refresh(), 1000);
  },

  wireRegister() {
    this.homeSearch = new AreaSearch(document.getElementById("regHome"), null);
    document.querySelectorAll("#vehicleChoices .choice").forEach((c) =>
      c.addEventListener("click", () => {
        this.vehicle = c.dataset.type;
        document.querySelectorAll("#vehicleChoices .choice").forEach((x) => x.classList.toggle("active", x === c));
      }));
    const form = document.getElementById("registerForm");
    form.addEventListener("submit", async (e) => {
      e.preventDefault();
      const body = {
        name: form.name.value.trim(), phone: form.phone.value.trim(), password: form.password.value,
        vehicleType: this.vehicle, plate: form.plate.value.trim(), homeArea: this.homeSearch.selectedId,
      };
      if (!body.name || !body.phone || !body.password || !body.plate) { UI.toast("Fill in every field", "", "warn"); return; }
      if (body.homeArea === null) { document.getElementById("regHome").classList.add("invalid"); UI.toast("Choose your home area from the list", "", "warn"); return; }
      await UI.busy(form.querySelector("button[type=submit]"), async () => {
        try {
          await API.post("/api/auth/register-driver", body);
          const login = await API.post("/api/auth/login", { phone: body.phone, password: body.password });
          Session.set("driver", login.token);
          form.reset();
          const me = await API.get("/api/auth/me");
          UI.toast("Registration sent", "An admin will approve your account.");
          Auth.enter(me.user);
        } catch (err) {
          UI.error(err, "Could not register");
        }
      });
    });
  },

  wire() {
    this.areaSearch = new AreaSearch(document.getElementById("areaInput"), null);
    document.getElementById("onlineToggle").addEventListener("click", (e) => this.toggleOnline(e.currentTarget));
    document.getElementById("acceptBtn").addEventListener("click", (e) => this.action(e.currentTarget, "accept", "Ride accepted, drive to the pickup"));
    document.getElementById("rejectBtn").addEventListener("click", (e) => this.action(e.currentTarget, "reject", "Offer rejected"));
    document.getElementById("nextBtn").addEventListener("click", (e) => this.action(e.currentTarget, e.currentTarget.dataset.action, ""));
    document.querySelectorAll(".tabs [data-tab]").forEach((t) =>
      t.addEventListener("click", () => {
        document.querySelectorAll(".tabs [data-tab]").forEach((x) => x.classList.toggle("active", x === t));
        document.querySelectorAll("[data-tab-body]").forEach((b) => (b.hidden = b.dataset.tabBody !== t.dataset.tab));
        if (t.dataset.tab === "history") this.loadHistory();
        if (t.dataset.tab === "home" && this.view) this.view.invalidate();
      }));
    setInterval(() => this.tickCountdown(), 250);
  },

  async ensureMap() {
    if (this.view) return;
    const mapData = await API.get("/api/map");
    this.mapData = mapData;
    this.view = new CityMapView("map", mapData);
    this.view.onAreaClick = (id) => {
      if (this.data && this.data.driver.status === "OFFLINE") this.areaSearch.set(id, mapData.areas[id].name);
    };
  },

  async refresh() {
    let data;
    try {
      data = await API.get("/api/driver/current");
    } catch (e) {
      return;
    }
    this.data = data;
    const d = data.driver;
    document.getElementById("statToday").textContent = UI.money(d.earningsToday);
    document.getElementById("statRating").textContent = UI.rating(d.rating, d.ratingCount);
    document.getElementById("statTrips").textContent = d.trips;
    document.getElementById("statVehicle").textContent = `${d.type} · ${d.plate}`;
    this.renderNotes(data.notifications);

    const approved = d.status !== "PENDING" && d.status !== "REJECTED";
    UI.show("pendingCard", !approved);
    UI.show("workArea", approved);
    if (!approved) {
      document.getElementById("pendingTitle").textContent = d.status === "PENDING" ? "Waiting for approval" : "Registration rejected";
      document.getElementById("pendingText").textContent = d.status === "PENDING"
        ? "An admin will review your registration soon. This page updates by itself."
        : "Your registration was not approved. Please contact KarachiChal support.";
      return;
    }
    try { await this.ensureMap(); } catch (e) { UI.error(e, "Could not load the map"); return; }
    this.renderStatus(d);
    this.renderOffer(data.offer);
    this.renderTrip(data.trip, data.live);
    this.view.setDrivers(d.status === "OFFLINE" ? [] : [data.live], data.now);
  },

  renderStatus(d) {
    const online = d.status !== "OFFLINE";
    const toggle = document.getElementById("onlineToggle");
    toggle.classList.toggle("on", online);
    toggle.setAttribute("aria-checked", String(online));
    const onRide = d.status === "TO_PICKUP" || d.status === "AT_PICKUP" || d.status === "ON_TRIP";
    toggle.disabled = onRide;
    toggle.title = onRide ? "You cannot go offline during a ride" : "";
    document.getElementById("statusTitle").textContent = online ? "You are online" : "You are offline";
    document.getElementById("statusText").textContent = online
      ? (onRide ? "On a ride" : d.status === "OFFERED" ? "You have a ride offer" : `Waiting for rides near ${d.areaName}`)
      : "Go online to receive ride offers.";
    UI.show("areaField", !online);
    if (!online && this.areaSearch.selectedId === null && document.activeElement !== document.getElementById("areaInput")) {
      this.areaSearch.set(d.areaId, d.areaName);
    }
  },

  renderOffer(offer) {
    UI.show("offerCard", !!offer);
    if (!offer) { this.lastOfferId = null; return; }
    if (offer.id !== this.lastOfferId) {
      this.lastOfferId = offer.id;
      UI.toast("New ride offer", `${offer.pickupName} → ${offer.dropName}`, "warn");
    }
    this.offerDeadline = performance.now() + offer.offerSecondsLeft * 1000;
    document.getElementById("offerFare").textContent = UI.money(offer.fare);
    document.getElementById("offerRoute").textContent = `${offer.pickupName} → ${offer.dropName}`;
    document.getElementById("offerMeta").textContent = `${offer.riderName} · ${offer.type} · ${offer.distanceKm.toFixed(1)} km trip`;
    this.view.markAreas(offer.pickup, offer.drop);
    this.view.showRoute("trip", offer.tripNodes);
    this.view.showRoute("to-pickup", null);
    this.tickCountdown();
  },

  tickCountdown() {
    if (!this.lastOfferId) return;
    const left = Math.max(0, (this.offerDeadline - performance.now()) / 1000);
    document.getElementById("offerBar").style.width = Math.min(100, (left / 30) * 100) + "%";
    document.getElementById("offerLeft").textContent = `${Math.ceil(left)} s to answer`;
  },

  renderTrip(trip, live) {
    UI.show("tripCard", !!trip);
    if (!trip) {
      if (!this.lastOfferId) {
        this.view.showRoute("trip", null);
        this.view.showRoute("to-pickup", null);
        this.view.markAreas(null, null);
      }
      return;
    }
    const next = document.getElementById("nextBtn");
    const steps = {
      ASSIGNED: { title: "Go to the pickup", badge: "To pickup", action: "arrived", label: "I have arrived" },
      ARRIVED: { title: "Rider is getting in", badge: "At pickup", action: "start", label: "Start trip" },
      IN_PROGRESS: { title: "Drive to the drop", badge: "On trip", action: "complete", label: "Complete trip" },
    };
    const s = steps[trip.status] || steps.ASSIGNED;
    document.getElementById("tripTitle").textContent = s.title;
    document.getElementById("tripBadge").textContent = s.badge;
    document.getElementById("tripRider").textContent = trip.riderName;
    document.getElementById("tripPickup").textContent = trip.pickupName;
    document.getElementById("tripDrop").textContent = trip.dropName;
    document.getElementById("tripFare").textContent = UI.money(trip.fare);
    next.textContent = s.label;
    next.dataset.action = s.action;
    const waitingForCar = trip.status !== "ARRIVED" && !live.reachedTarget;
    next.disabled = waitingForCar;
    document.getElementById("tripEta").textContent = waitingForCar
      ? `Driving… ${UI.duration(live.etaSeconds)} left`
      : trip.status === "ARRIVED" ? "Start the trip when the rider is in the car." : "You are there.";
    this.view.markAreas(trip.pickup, trip.drop);
    this.view.showRoute("trip", trip.tripNodes);
    const toPickup = trip.status === "ASSIGNED" && live.legs.length ? [live.legs[0].from, ...live.legs.map((l) => l.to)] : null;
    this.view.showRoute("to-pickup", toPickup);
  },

  renderNotes(notes) {
    document.getElementById("notes").innerHTML = notes.length
      ? notes.map((n) => `<div class="note">${UI.escape(n.text)}<span>${UI.date(n.time)}</span></div>`).join("")
      : '<p class="empty">No notifications yet.</p>';
  },

  async toggleOnline(button) {
    const online = this.data && this.data.driver.status !== "OFFLINE";
    await UI.busy(button, async () => {
      try {
        if (online) {
          await API.post("/api/driver/offline");
          UI.toast("You are offline", "");
        } else {
          const area = this.areaSearch.selectedId;
          if (area === null) { UI.toast("Choose your current area first", "", "warn"); return; }
          await API.post("/api/driver/online", { areaId: area });
          UI.toast("You are online", "Waiting for ride offers");
        }
        this.areaSearch.selectedId = null;
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not change status");
      }
    });
  },

  async action(button, name, message) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/driver/" + name);
        UI.toast(message || r.message, "");
        await this.refresh();
      } catch (e) {
        UI.error(e, "Action failed");
        await this.refresh();
      }
    });
  },

  async loadHistory() {
    const box = document.getElementById("historyList");
    box.innerHTML = '<p class="empty">Loading…</p>';
    try {
      const data = await API.get("/api/driver/history");
      box.innerHTML = data.rides.length ? data.rides.map((r) => `
        <div class="history-item">
          <div><b>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</b>
            <p class="muted small">${UI.date(r.createdAt)} · ${UI.escape(r.riderName)}</p></div>
          <div style="text-align:right"><b>${r.status === "COMPLETED" ? UI.money(r.fare) : "–"}</b>
            <p class="small">${UI.status(r.status)}${r.rating ? " · " + "★".repeat(r.rating) : ""}</p></div>
        </div>`).join("") : '<p class="empty">No trips yet.</p>';
    } catch (e) {
      box.innerHTML = '<p class="empty">Could not load your trips.</p>';
    }
  },
};

document.addEventListener("DOMContentLoaded", () => Driver.init());
