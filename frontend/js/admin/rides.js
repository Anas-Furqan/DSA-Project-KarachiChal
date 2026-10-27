// rides.js: all rides, newest first, with a status filter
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
    if (Admin.current === "rides") this.load();
  },

  async load() {
    const status = document.getElementById("rideStatus").value;
    const box = document.getElementById("rideTable");
    try {
      const data = await API.get("/api/admin/rides" + (status ? "?status=" + status : ""));
      box.innerHTML = data.rides.length ? `<table class="list"><thead><tr><th>Ride</th><th>Rider</th><th>Route</th><th>Driver</th><th>Status</th><th>Fare</th><th>Booked</th></tr></thead><tbody>${
        data.rides.map((r) => `<tr>
          <td>#${r.id}</td><td>${UI.escape(r.riderName)}</td><td>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}<br><span class="muted small">${r.type}</span></td>
          <td>${r.driver ? UI.escape(r.driver.name) : '<span class="muted">–</span>'}</td>
          <td title="${UI.escape(r.cancelReason || "")}">${rideStatusBadge(r.status)}</td>
          <td>${UI.money(r.fare)}</td><td>${UI.date(r.createdAt)}</td></tr>`).join("")
      }</tbody></table>` : '<p class="empty">No rides yet.</p>';
    } catch (e) {
      UI.error(e, "Could not load rides");
    }
  },
};
