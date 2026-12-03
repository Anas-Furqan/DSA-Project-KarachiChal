// rides.js: all rides, newest first, with a status filter and a details dialog (route, bids, fare, cancel reason)
Admin.sections.rides = {
  wired: false,

  open() {
    if (!this.wired) {
      this.wired = true;
      document.getElementById("rideStatus").addEventListener("change", () => this.load());
    }
    this.load();
  },

  onLive() {
    if (Admin.current === "rides" && !document.querySelector("dialog.modal")) this.load();
  },

  async load() {
    const status = document.getElementById("rideStatus").value;
    const box = document.getElementById("rideTable");
    if (!box.innerHTML) box.innerHTML = '<div class="p-4">' + UI.skeleton(5) + "</div>";
    try {
      const data = await API.get("/api/admin/rides" + (status ? "?status=" + status : ""));
      box.innerHTML = data.rides.length ? `<table class="list"><thead><tr><th>Ride</th><th>Rider</th><th>Route</th><th>Driver</th><th>Status</th><th>Fare</th><th>Booked</th><th></th></tr></thead><tbody>${
        data.rides.map((r) => `<tr>
          <td>#${r.id}</td><td>${UI.escape(r.riderName)}</td><td>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}<br><span class="muted small">${r.type}</span></td>
          <td>${r.driver ? UI.escape(r.driver.name) : '<span class="muted">–</span>'}</td>
          <td>${rideStatusBadge(r.status)}</td>
          <td>${UI.money(r.fare || r.offerFare)}</td><td>${UI.date(r.createdAt)}</td>
          <td class="actions"><button class="btn" data-ride="${r.id}">Details</button></td></tr>`).join("")
      }</tbody></table>` : '<div class="flex flex-col items-center gap-2 py-14 text-faint"><i data-lucide="route" class="w-8 h-8"></i>No rides yet.</div>';
      UI.icons(box);
      box.querySelectorAll("[data-ride]").forEach((b) => b.addEventListener("click", () => this.details(Number(b.dataset.ride))));
    } catch (e) {
      UI.error(e, "Could not load rides");
    }
  },

  async details(id) {
    let r;
    try {
      r = await API.get("/api/admin/ride?id=" + id);
    } catch (e) {
      UI.error(e, "Could not load the ride");
      return;
    }
    const bids = r.bids.slice().sort((a, b) => a.price - b.price);
    const cancelled = r.status === "CANCELLED" || r.status === "EXPIRED";
    const dialog = Modal.open({
      title: "Ride #" + r.id,
      wide: true,
      body: `<div class="row wrap">${rideStatusBadge(r.status)}<span class="badge">${r.type}</span></div>
        <dl class="facts">
          <dt>Rider</dt><dd>${UI.escape(r.riderName)}</dd>
          <dt>Driver</dt><dd>${r.driver ? UI.escape(r.driver.name) + " · " + UI.escape(r.driver.plate) : "–"}</dd>
          <dt>Route</dt><dd>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)} · ${r.distanceKm.toFixed(1)} km</dd>
          <dt>Fare</dt><dd>estimate ${UI.money(r.estimatedFare)} · rider offered ${UI.money(r.offerFare)} · final ${r.fare ? UI.money(r.fare) : "–"}</dd>
          <dt>Booked</dt><dd>${UI.date(r.createdAt)}</dd>
          ${cancelled ? `<dt>${r.status === "EXPIRED" ? "Expired" : "Cancelled by " + r.cancelledBy.toLowerCase()}</dt><dd>${UI.escape(r.cancelReason || "–")}</dd>` : ""}
          ${r.rating ? `<dt>Rating</dt><dd>driver ★ ${r.rating}${r.riderRating ? ", rider ★ " + r.riderRating : ""}</dd>` : ""}
        </dl>
        <div class="h-64 rounded-2xl overflow-hidden border border-line mt-2" id="rideMap" data-learn="dijkstra"></div>
        <h4 class="mt-5 mb-2" data-learn="bid-heap">Bids (${bids.length})</h4>
        ${bids.length ? `<table class="list"><thead><tr><th>Driver</th><th>Price</th><th>Pickup</th><th></th></tr></thead><tbody>${
          bids.map((b) => `<tr><td>${UI.escape(b.driverName)}</td><td>${UI.money(b.price)}</td><td>${b.pickupKm.toFixed(1)} km</td>
            <td>${b.won ? '<span class="badge green">Accepted</span>' : ""}</td></tr>`).join("")
        }</tbody></table>` : '<p class="empty">No driver made an offer.</p>'}`,
    });
    const view = new CityMapView(dialog.querySelector("#rideMap"), Admin.mapData);
    view.markAreas(r.pickup, r.drop);
    // fit again once the dialog has its final size, or the route ends up off to one side
    setTimeout(() => {
      view.map.invalidateSize();
      view.showRoute("trip", r.tripNodes, true);
    }, 250);
    dialog.addEventListener("close", () => view.map.remove());
  },
};
