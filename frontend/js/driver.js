// driver.js: go online, answer ride requests with a price, drive the trip step by step, rate the rider
const Driver = {
  view: null,
  vehicle: "MINI",
  data: null,
  areaSearch: null,
  homeSearch: null,
  cards: new Map(),
  receivedAt: 0,

  async init() {
    this.wireRegister();
    Auth.wireTabs();
    await Auth.start("driver", () => this.enter());
  },

  async enter() {
    if (!this.areaSearch) {
      this.wire();
      setInterval(() => this.tick(), 1000);
    }
    Live.start("driver", () => this.refresh());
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
        cnic: form.cnic.value.trim(), vehicleModel: form.vehicleModel.value.trim(), vehicleColor: form.vehicleColor.value.trim(),
      };
      if (!body.name || !body.phone || !body.password || !body.plate || !body.cnic || !body.vehicleModel || !body.vehicleColor) {
        UI.toast("Fill in every field", "", "warn");
        return;
      }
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
    document.getElementById("nextBtn").addEventListener("click", (e) => this.action(e.currentTarget, e.currentTarget.dataset.action));
    document.getElementById("cancelTripBtn").addEventListener("click", (e) => this.cancelTrip(e.currentTarget));
    document.getElementById("callRiderBtn").addEventListener("click", () => {
      const t = this.data && this.data.trip;
      if (t) UI.toast("Call " + t.riderName, t.riderPhone, "info", 6000);
    });
    document.querySelectorAll("#riderStars button").forEach((b) => b.addEventListener("click", () => this.rateRider(Number(b.dataset.star))));
    document.querySelectorAll(".tabs [data-tab]").forEach((t) =>
      t.addEventListener("click", () => {
        document.querySelectorAll(".tabs [data-tab]").forEach((x) => x.classList.toggle("active", x === t));
        document.querySelectorAll("[data-tab-body]").forEach((b) => (b.hidden = b.dataset.tabBody !== t.dataset.tab));
        if (t.dataset.tab === "history") this.loadHistory();
        if (t.dataset.tab === "home" && this.view) this.view.invalidate();
      }));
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
    this.receivedAt = performance.now();
    const d = data.driver;
    const previous = this.lastStatus;
    this.lastStatus = d.status;
    document.getElementById("statToday").textContent = UI.money(d.earningsToday);
    document.getElementById("statRating").textContent = UI.rating(d.rating, d.ratingCount);
    document.getElementById("statTrips").textContent = d.trips;
    document.getElementById("statVehicle").textContent = `${d.type} · ${d.plate}`;
    this.renderNotes(data.notifications);

    const blocked = { PENDING: true, REJECTED: true, SUSPENDED: true };
    UI.show("pendingCard", !!blocked[d.status]);
    UI.show("workArea", !blocked[d.status]);
    if (blocked[d.status]) {
      const texts = {
        PENDING: ["Under review", "An admin will review your registration soon. This page updates by itself."],
        REJECTED: ["Rejected: " + (d.rejectReason || "no reason given"), "Your registration was not approved. Please contact KarachiChal support."],
        SUSPENDED: ["Account suspended", "An admin has suspended your account, so you can't go online. Please contact KarachiChal support."],
      };
      document.getElementById("pendingTitle").textContent = texts[d.status][0];
      document.getElementById("pendingText").textContent = texts[d.status][1];
      return;
    }
    if (previous === "PENDING") UI.toast("Approved", "Your account is active. You can go online now.");
    try { await this.ensureMap(); } catch (e) { UI.error(e, "Could not load the map"); return; }
    this.renderStatus(d);
    this.renderRequests(data.requests);
    this.renderTrip(data.trip, data.live);
    this.renderRateRider(data.toRate);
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
      ? (onRide ? "On a ride" : `Waiting for requests near ${d.areaName}`)
      : "Go online to receive ride requests.";
    UI.show("areaField", !online);
    if (!online && this.areaSearch.selectedId === null && document.activeElement !== document.getElementById("areaInput")) {
      this.areaSearch.set(d.areaId, d.areaName);
    }
  },

  // cards are kept by ride id so a live update never wipes what the driver is typing
  renderRequests(requests) {
    UI.show("requestsCard", requests.length > 0);
    document.getElementById("requestCount").textContent = requests.length;
    const list = document.getElementById("requestList");
    const seen = new Set();
    for (const r of requests) {
      seen.add(r.id);
      let card = this.cards.get(r.id);
      if (!card) {
        card = this.buildCard(r);
        this.cards.set(r.id, card);
        list.appendChild(card.el);
        UI.toast("New ride request", `${r.pickupName} → ${r.dropName} · Rs ${r.offerFare}`, "warn");
        pulse();
      }
      card.data = r;
      card.el.querySelector("[data-f=fare]").textContent = "Rs " + r.offerFare;
      card.el.querySelector("[data-f=accept]").textContent = "Accept at Rs " + r.offerFare;
      card.el.querySelector("[data-f=mybid]").textContent = r.myBid ? `Your offer: Rs ${r.myBid} · waiting for the rider` : "";
    }
    for (const [id, card] of this.cards) {
      if (seen.has(id)) continue;
      card.el.remove();
      this.cards.delete(id);
    }
    this.tick();
  },

  buildCard(r) {
    const el = document.createElement("div");
    el.className = "request fresh";
    el.innerHTML = `
      <div class="row"><div class="grow"><b>${UI.escape(r.riderName)}</b> <span class="muted small">${r.riderStars ? "★ " + r.riderStars.toFixed(1) : "New rider"}</span></div>
        <span class="fare" data-f="fare"></span></div>
      <p style="margin-top:6px">${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</p>
      <p class="muted small">${r.pickupKm.toFixed(1)} km to pickup · ${r.distanceKm.toFixed(1)} km trip · <span data-f="left"></span></p>
      <div class="chips">
        <button class="btn primary" data-f="accept"></button>
        <button class="btn" data-plus="20">+Rs 20</button><button class="btn" data-plus="50">+Rs 50</button><button class="btn" data-plus="100">+Rs 100</button>
        <button class="btn ghost" data-f="skip">Skip</button>
      </div>
      <div class="custom"><input class="input" type="number" placeholder="Your fare" data-f="custom"><button class="btn" data-f="send">Offer</button></div>
      <p class="my-bid" data-f="mybid"></p>`;
    setTimeout(() => el.classList.remove("fresh"), 4000);
    const card = { el, data: r };
    el.querySelector("[data-f=accept]").addEventListener("click", (e) => this.bid(e.currentTarget, card.data.id, card.data.offerFare));
    el.querySelectorAll("[data-plus]").forEach((b) => b.addEventListener("click", () => this.bid(b, card.data.id, card.data.offerFare + Number(b.dataset.plus))));
    el.querySelector("[data-f=send]").addEventListener("click", (e) => {
      const price = Number(el.querySelector("[data-f=custom]").value);
      if (!price) { UI.toast("Enter your fare", "", "warn"); return; }
      this.bid(e.currentTarget, card.data.id, price);
    });
    el.querySelector("[data-f=skip]").addEventListener("click", (e) => this.skip(e.currentTarget, card.data.id));
    return card;
  },

  tick() {
    const elapsed = (performance.now() - this.receivedAt) / 1000;
    for (const card of this.cards.values()) {
      const left = Math.max(0, card.data.secondsLeft - elapsed);
      card.el.querySelector("[data-f=left]").textContent = `${Math.floor(left / 60)}:${String(Math.floor(left % 60)).padStart(2, "0")} left`;
    }
  },

  async bid(button, rideId, price) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/driver/bid", { rideId, price });
        UI.toast("Offer sent", r.message);
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not send your offer");
        await this.refresh();
      }
    });
  },

  async skip(button, rideId) {
    await UI.busy(button, async () => {
      try {
        await API.post("/api/driver/skip", { rideId });
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not skip");
      }
    });
  },

  renderTrip(trip, live) {
    UI.show("tripCard", !!trip);
    if (!trip) {
      this.view.showRoute("trip", null);
      this.view.showRoute("to-pickup", null);
      this.view.markAreas(null, null);
      return;
    }
    const steps = {
      ACCEPTED: { title: "Go to the pickup", badge: "To pickup", action: "arrived", label: "I have arrived" },
      DRIVER_ARRIVING: { title: "Go to the pickup", badge: "To pickup", action: "arrived", label: "I have arrived" },
      ARRIVED: { title: "Rider is getting in", badge: "At pickup", action: "start", label: "Start trip" },
      ON_TRIP: { title: "Drive to the drop", badge: "On trip", action: "complete", label: "Complete trip" },
    };
    const s = steps[trip.status] || steps.DRIVER_ARRIVING;
    document.getElementById("tripTitle").textContent = s.title;
    document.getElementById("tripBadge").textContent = s.badge;
    document.getElementById("tripRider").textContent = trip.riderName;
    document.getElementById("tripPickup").textContent = trip.pickupName;
    document.getElementById("tripDrop").textContent = trip.dropName;
    document.getElementById("tripFare").textContent = UI.money(trip.fare);
    const next = document.getElementById("nextBtn");
    next.textContent = s.label;
    next.dataset.action = s.action;
    const waitingForCar = trip.status !== "ARRIVED" && !live.reachedTarget;
    next.disabled = waitingForCar;
    document.getElementById("tripEta").textContent = waitingForCar
      ? `Driving… ${UI.duration(live.etaSeconds)} left`
      : trip.status === "ARRIVED" ? "Start the trip when the rider is in the car." : "You are there.";
    UI.show("cancelTripBtn", trip.status !== "ON_TRIP");
    this.view.markAreas(trip.pickup, trip.drop);
    this.view.showRoute("trip", trip.tripNodes);
    const toPickup = trip.status === "DRIVER_ARRIVING" && live.legs.length ? [live.legs[0].from, ...live.legs.map((l) => l.to)] : null;
    this.view.showRoute("to-pickup", toPickup);
  },

  renderRateRider(ride) {
    UI.show("rateRiderCard", !!ride && ride.id !== this.skippedRiderRate);
    if (!ride) return;
    this.toRateRide = ride.id;
    document.getElementById("rateRiderText").textContent = `${ride.riderName} · ${ride.pickupName} → ${ride.dropName} · ${UI.money(ride.fare)}`;
  },

  async rateRider(stars) {
    try {
      await API.post("/api/driver/rate-rider", { rideId: this.toRateRide, rating: stars });
      UI.toast("Thanks", `You gave the rider ${stars} star${stars > 1 ? "s" : ""}.`);
      this.skippedRiderRate = this.toRateRide;
      await this.refresh();
    } catch (e) {
      UI.error(e, "Rating failed");
    }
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
          UI.toast("You are online", "Waiting for ride requests");
        }
        this.areaSearch.selectedId = null;
        await this.refresh();
      } catch (e) {
        UI.error(e, "Could not change status");
      }
    });
  },

  async action(button, name) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/driver/" + name);
        UI.toast(r.message, "");
        await this.refresh();
      } catch (e) {
        UI.error(e, "Action failed");
        await this.refresh();
      }
    });
  },

  async cancelTrip(button) {
    const reason = await Reasons.ask("Why are you cancelling?", Reasons.driver);
    if (!reason) return;
    await UI.busy(button, async () => {
      try {
        await API.post("/api/driver/cancel", { reason });
        UI.toast("Ride cancelled", reason);
        await this.refresh();
      } catch (e) {
        UI.error(e, "Cannot cancel");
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

// short beep and vibration when a new request arrives (ignored if the browser blocks sound)
function pulse() {
  try {
    if (navigator.vibrate) navigator.vibrate(120);
    const audio = new (window.AudioContext || window.webkitAudioContext)();
    const tone = audio.createOscillator();
    const gain = audio.createGain();
    tone.frequency.value = 880;
    gain.gain.value = 0.05;
    tone.connect(gain);
    gain.connect(audio.destination);
    tone.start();
    tone.stop(audio.currentTime + 0.15);
  } catch (e) { /* no sound available */ }
}

document.addEventListener("DOMContentLoaded", () => Driver.init());
