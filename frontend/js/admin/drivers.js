// drivers.js: drivers table with search, filters (rating range uses the AVL tree) and pages, plus create / view / edit / suspend / delete
Admin.sections.drivers = {
  wired: false,
  page: 1,

  open() {
    if (!this.wired) {
      this.wired = true;
      document.getElementById("driverFilterBtn").addEventListener("click", () => this.load(1));
      document.getElementById("driverClearBtn").addEventListener("click", () => {
        ["driverSearch", "minRating", "maxRating", "driverStatus", "driverType"].forEach((id) => (document.getElementById(id).value = ""));
        this.load(1);
      });
      document.getElementById("driverSearch").addEventListener("keydown", (e) => { if (e.key === "Enter") this.load(1); });
      ["driverStatus", "driverType"].forEach((id) => document.getElementById(id).addEventListener("change", () => this.load(1)));
      document.getElementById("newDriverBtn").addEventListener("click", () => this.edit(null));
    }
    this.load(this.page);
  },

  onLive() {
    if (Admin.current === "drivers" && !document.querySelector("dialog.modal")) this.load(this.page);
  },

  async load(page) {
    const params = new URLSearchParams({ page, pageSize: 10 });
    const fields = { q: "driverSearch", minRating: "minRating", maxRating: "maxRating", status: "driverStatus", type: "driverType" };
    for (const key of Object.keys(fields)) {
      const value = document.getElementById(fields[key]).value.trim();
      if (value) params.set(key, value);
    }
    document.getElementById("driverHint").textContent = params.has("minRating") || params.has("maxRating")
      ? "Rating filter uses an AVL range query, so only drivers who have been rated are shown." : "";
    const box = document.getElementById("driverTable");
    if (!box.innerHTML) box.innerHTML = '<div class="p-4">' + UI.skeleton(5) + "</div>";
    try {
      const data = await API.get("/api/admin/drivers?" + params.toString());
      this.page = data.page;
      box.innerHTML = (data.items.length ? `<table class="list"><thead><tr><th>Driver</th><th>Vehicle</th><th>Status</th><th>Rating</th><th>Trips</th><th>Earnings</th><th></th></tr></thead><tbody>${
        data.items.map((d) => `<tr>
          <td><div class="flex items-center gap-3"><div class="avatar !w-9 !h-9 !text-xs">${UI.escape(d.name.split(" ").map((p) => p[0]).join("").slice(0, 2).toUpperCase())}</div><div><b>${UI.escape(d.name)}</b><br><span class="muted small">${UI.escape(d.phone)}</span></div></div></td>
          <td>${d.type} · ${UI.escape(d.plate)}<br><span class="muted small">${UI.escape(d.vehicleModel || "")} ${UI.escape(d.vehicleColor || "")}</span></td>
          <td>${driverStatusBadge(d.status)}</td><td>${UI.rating(d.rating, d.ratingCount)}</td><td>${d.trips}</td><td>${UI.money(d.earnings)}</td>
          <td class="actions">
            <button class="btn" data-view="${d.id}">View</button>
            <button class="btn" data-edit="${d.id}">Edit</button>
            ${d.status === "SUSPENDED" ? `<button class="btn" data-unsuspend="${d.id}">Unsuspend</button>`
              : d.status !== "PENDING" && d.status !== "REJECTED" ? `<button class="btn" data-suspend="${d.id}">Suspend</button>` : ""}
            <button class="btn danger" data-delete="${d.id}">Delete</button>
          </td></tr>`).join("")
      }</tbody></table>` : '<div class="flex flex-col items-center gap-2 py-14 text-faint"><i data-lucide="search-x" class="w-8 h-8"></i>No drivers match.</div>') + pagerHtml(data);
      UI.icons(box);
      const byId = new Map(data.items.map((d) => [String(d.id), d]));
      box.querySelectorAll("[data-page]").forEach((b) => b.addEventListener("click", () => this.load(Number(b.dataset.page))));
      box.querySelectorAll("[data-view]").forEach((b) => b.addEventListener("click", () => this.view(Number(b.dataset.view))));
      box.querySelectorAll("[data-edit]").forEach((b) => b.addEventListener("click", () => this.edit(byId.get(b.dataset.edit))));
      box.querySelectorAll("[data-suspend]").forEach((b) => b.addEventListener("click", () => this.suspend(byId.get(b.dataset.suspend), true)));
      box.querySelectorAll("[data-unsuspend]").forEach((b) => b.addEventListener("click", () => this.suspend(byId.get(b.dataset.unsuspend), false)));
      box.querySelectorAll("[data-delete]").forEach((b) => b.addEventListener("click", () => this.remove(byId.get(b.dataset.delete))));
    } catch (e) {
      UI.error(e, "Could not load drivers");
    }
  },

  formHtml(d) {
    const v = (key) => (d ? UI.escape(d[key] || "") : "");
    const type = d ? d.type : "MINI";
    return `<div class="form-grid">
        <div class="field"><label>Full name</label><input class="input" name="name" maxlength="40" value="${v("name")}"></div>
        <div class="field"><label>Phone</label><input class="input" name="phone" placeholder="03001234567" value="${v("phone")}"></div>
        <div class="field"><label>${d ? "New password" : "Password"}</label><input class="input" name="password" type="password" placeholder="${d ? "Leave empty to keep" : "At least 6 characters"}"></div>
        <div class="field"><label>ID number (CNIC)</label><input class="input" name="cnic" placeholder="42101-1234567-1" value="${v("cnic")}"></div>
        <div class="field"><label>Vehicle type</label><select class="input" name="vehicleType">
          ${["BIKE", "MINI", "AC"].map((t) => `<option ${t === type ? "selected" : ""}>${t}</option>`).join("")}</select></div>
        <div class="field"><label>Plate</label><input class="input" name="plate" placeholder="KHI-1234" value="${v("plate")}"></div>
        <div class="field"><label>Model</label><input class="input" name="vehicleModel" maxlength="30" placeholder="Suzuki Alto" value="${v("vehicleModel")}"></div>
        <div class="field"><label>Color</label><input class="input" name="vehicleColor" maxlength="30" placeholder="White" value="${v("vehicleColor")}"></div>
        <div class="field"><label>Home area</label><select class="input" name="homeArea">${Admin.areaOptions(d ? d.homeArea : 0)}</select></div>
      </div>
      ${d ? '<p class="hint">Changing the phone number needs a new password.</p>' : '<p class="hint">Drivers created here are approved straight away.</p>'}`;
  },

  edit(d) {
    Modal.open({
      title: d ? "Edit " + d.name : "New driver",
      okLabel: d ? "Save changes" : "Create driver",
      body: this.formHtml(d),
      onOk: async (dialog) => {
        const body = Modal.values(dialog);
        body.homeArea = Number(body.homeArea);
        if (d) body.id = d.id;
        try {
          const r = await API.post(d ? "/api/admin/drivers/update" : "/api/admin/drivers/create", body);
          UI.toast(d ? "Driver updated" : "Driver created", r.message);
          this.load(this.page);
          return true;
        } catch (e) {
          UI.error(e, "Could not save");
          return false;
        }
      },
    });
  },

  async view(id) {
    let d;
    try {
      d = await API.get("/api/admin/driver?id=" + id);
    } catch (e) {
      UI.error(e, "Could not load driver");
      return;
    }
    const home = Admin.mapData.areas[d.homeArea];
    Modal.open({
      title: d.name,
      wide: true,
      body: `<div class="row wrap">${driverStatusBadge(d.status)}${d.isDemo ? '<span class="badge">Demo</span>' : ""}</div>
        <dl class="facts">
          <dt>Phone</dt><dd>${UI.escape(d.phone)}</dd>
          <dt>ID number</dt><dd>${UI.escape(d.cnic || "–")}</dd>
          <dt>Vehicle</dt><dd>${d.type} · ${UI.escape(d.plate)} · ${UI.escape(d.vehicleModel || "–")} · ${UI.escape(d.vehicleColor || "–")}</dd>
          <dt>Home area</dt><dd>${UI.escape(home ? home.name : "–")}</dd>
          <dt>Now at</dt><dd>${UI.escape(d.areaName)}</dd>
          <dt>Rating</dt><dd>${UI.rating(d.rating, d.ratingCount)} (${d.ratingCount} ratings)</dd>
          <dt>Trips</dt><dd>${d.trips} · cancelled ${d.cancelCount}</dd>
          <dt>Earnings</dt><dd>${UI.money(d.earnings)}</dd>
          <dt>Joined</dt><dd>${UI.date(d.createdAt)}</dd>
          ${d.rejectReason ? `<dt>Reject reason</dt><dd>${UI.escape(d.rejectReason)}</dd>` : ""}
        </dl>
        <h4>Ride history</h4>${historyTable(d.rides, "rider")}`,
    });
  },

  async suspend(d, on) {
    const ok = await Modal.confirm(on ? "Suspend " + d.name + "?" : "Unsuspend " + d.name + "?",
      on ? "The driver is taken offline and can't go online until you unsuspend them." : "The driver will be able to go online again.",
      on ? "Suspend" : "Unsuspend", on);
    if (!ok) return;
    try {
      const r = await API.post("/api/admin/drivers/suspend", { id: d.id, suspended: on });
      UI.toast(on ? "Driver suspended" : "Driver active", r.message);
      this.load(this.page);
    } catch (e) {
      UI.error(e, "Could not change the driver");
    }
  },

  async remove(d) {
    const ok = await Modal.confirm("Delete " + d.name + "?", "This removes the account for good. Past rides stay in the records.", "Delete");
    if (!ok) return;
    try {
      const r = await API.post("/api/admin/drivers/delete", { id: d.id });
      UI.toast("Driver deleted", r.message);
      this.load(this.page);
    } catch (e) {
      UI.error(e, "Could not delete");
    }
  },
};

// small history table for the driver and rider detail dialogs; other is "rider" or "driver"
function historyTable(rides, other) {
  if (!rides || !rides.length) return '<p class="empty">No rides yet.</p>';
  return `<table class="list"><thead><tr><th>Ride</th><th>Route</th><th>${other === "rider" ? "Rider" : "Driver"}</th><th>Status</th><th>Fare</th><th>Date</th></tr></thead><tbody>${
    rides.map((r) => `<tr><td>#${r.id}</td><td>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</td>
      <td>${UI.escape(other === "rider" ? r.riderName : (r.driver ? r.driver.name : "–"))}</td>
      <td>${rideStatusBadge(r.status)}</td><td>${UI.money(r.fare || r.offerFare)}</td><td>${UI.date(r.createdAt)}</td></tr>`).join("")
  }</tbody></table>`;
}
