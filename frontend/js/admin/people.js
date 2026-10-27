// people.js: driver approvals (FIFO queue), the drivers table with the AVL rating filter, and the leaderboard
Admin.sections.approvals = {
  lastCount: -1,

  async open() {
    const box = document.getElementById("approvalList");
    try {
      const data = await API.get("/api/admin/pending-drivers");
      this.lastCount = data.drivers.length;
      box.innerHTML = data.drivers.length ? `<table class="list"><thead><tr><th>#</th><th>Driver</th><th>Phone</th><th>Vehicle</th><th>Registered</th><th></th></tr></thead><tbody>${
        data.drivers.map((d, i) => `<tr>
          <td>${i + 1}</td><td><b>${UI.escape(d.name)}</b></td><td>${UI.escape(d.phone)}</td>
          <td>${d.type} · ${UI.escape(d.plate)}</td><td>${UI.date(d.createdAt)}</td>
          <td style="text-align:right;white-space:nowrap">
            <button class="btn" data-reject="${d.id}">Reject</button>
            <button class="btn primary" data-approve="${d.id}">Approve</button></td></tr>`).join("")
      }</tbody></table>` : '<p class="empty">No drivers are waiting for approval.</p>';
      box.querySelectorAll("[data-approve]").forEach((b) => b.addEventListener("click", () => this.decide(b, "approve", b.dataset.approve)));
      box.querySelectorAll("[data-reject]").forEach((b) => b.addEventListener("click", () => this.decide(b, "reject", b.dataset.reject)));
    } catch (e) {
      UI.error(e, "Could not load approvals");
    }
  },

  async decide(button, action, id) {
    if (action === "reject" && !confirm("Reject this driver?")) return;
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/" + action, { driverId: Number(id) });
        UI.toast(action === "approve" ? "Driver approved" : "Driver rejected", r.message);
        await this.open();
        await Admin.pollLive();
      } catch (e) {
        UI.error(e, "Could not " + action);
      }
    });
  },

  // refresh the list when a new driver registers while this section is open
  onLive(live) {
    if (Admin.current === "approvals" && live.counts.pendingApprovals !== this.lastCount) this.open();
  },
};

Admin.sections.drivers = {
  wired: false,

  open() {
    if (!this.wired) {
      this.wired = true;
      document.getElementById("driverFilterBtn").addEventListener("click", () => this.load());
      document.getElementById("driverClearBtn").addEventListener("click", () => {
        document.getElementById("driverSearch").value = "";
        document.getElementById("minRating").value = "";
        document.getElementById("maxRating").value = "";
        this.load();
      });
      document.getElementById("driverSearch").addEventListener("keydown", (e) => { if (e.key === "Enter") this.load(); });
    }
    this.load();
  },

  async load() {
    const q = document.getElementById("driverSearch").value.trim();
    const min = document.getElementById("minRating").value;
    const max = document.getElementById("maxRating").value;
    const params = new URLSearchParams();
    if (q) params.set("q", q);
    if (min) params.set("minRating", min);
    if (max) params.set("maxRating", max);
    document.getElementById("driverHint").textContent = min || max
      ? "Filtered with an AVL range query: only drivers who have been rated are shown."
      : "";
    const box = document.getElementById("driverTable");
    try {
      const data = await API.get("/api/admin/drivers?" + params.toString());
      box.innerHTML = data.drivers.length ? `<table class="list"><thead><tr><th>Driver</th><th>Vehicle</th><th>Status</th><th>Area</th><th>Rating</th><th>Trips</th><th>Earnings</th></tr></thead><tbody>${
        data.drivers.map((d) => `<tr>
          <td><b>${UI.escape(d.name)}</b><br><span class="muted small">${UI.escape(d.phone)}</span></td>
          <td>${d.type} · ${UI.escape(d.plate)}</td><td>${driverStatusBadge(d.status)}</td><td>${UI.escape(d.areaName)}</td>
          <td>${UI.rating(d.rating, d.ratingCount)}</td><td>${d.trips}</td><td>${UI.money(d.earnings)}</td></tr>`).join("")
      }</tbody></table>` : '<p class="empty">No drivers match.</p>';
    } catch (e) {
      UI.error(e, "Could not load drivers");
    }
  },
};

Admin.sections.leaderboard = {
  async open() {
    const box = document.getElementById("leaderTable");
    try {
      const data = await API.get("/api/admin/leaderboard");
      box.innerHTML = data.top.length ? `<table class="list"><thead><tr><th>Rank</th><th>Driver</th><th>Vehicle</th><th>Rating</th><th>Ratings</th><th>Trips</th></tr></thead><tbody>${
        data.top.map((d) => `<tr><td>${d.rank}</td><td><b>${UI.escape(d.name)}</b></td><td>${d.type} · ${UI.escape(d.plate)}</td>
          <td>★ ${d.rating.toFixed(2)}</td><td>${d.ratingCount}</td><td>${d.trips}</td></tr>`).join("")
      }</tbody></table>` : '<p class="empty">No driver has been rated yet.</p>';
    } catch (e) {
      UI.error(e, "Could not load the leaderboard");
    }
  },
};
