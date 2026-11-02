// approvals.js: driver requests in FIFO order (the server keeps them in a queue)
Admin.sections.approvals = {
  lastCount: -1,
  reasons: ["ID number does not match", "Plate number is not valid", "Vehicle is too old", "Could not reach the driver"],

  async open() {
    const box = document.getElementById("approvalList");
    if (!box.innerHTML) box.innerHTML = '<div class="p-5">' + UI.skeleton(3) + "</div>";
    try {
      const data = await API.get("/api/admin/pending-drivers");
      this.lastCount = data.drivers.length;
      box.innerHTML = data.drivers.length ? data.drivers.map((d, i) => `<div class="request-row flex flex-col sm:flex-row gap-4 p-5 border-b border-line last:border-0 animate-rise">
          <span class="w-9 h-9 shrink-0 rounded-full ${i === 0 ? "bg-brand text-brand-fg" : "bg-surface-2 text-muted"} grid place-items-center font-bold text-sm" title="Position in the queue">${i + 1}</span>
          <div class="grow min-w-0">
            <b class="text-base">${UI.escape(d.name)}</b> <span class="muted small">registered ${UI.date(d.createdAt)}</span>
            <dl class="facts">
              <dt>Phone</dt><dd>${UI.escape(d.phone)}</dd>
              <dt>ID number</dt><dd>${UI.escape(d.cnic || "–")}</dd>
              <dt>Vehicle</dt><dd>${d.type} · ${UI.escape(d.vehicleModel || "–")} · ${UI.escape(d.vehicleColor || "–")}</dd>
              <dt>Plate</dt><dd>${UI.escape(d.plate)}</dd>
              <dt>Home area</dt><dd>${UI.escape(Admin.mapData.areas[d.homeArea] ? Admin.mapData.areas[d.homeArea].name : "–")}</dd>
            </dl>
          </div>
          <div class="flex gap-2 sm:self-center">
            <button class="btn danger" data-reject="${d.id}"><i data-lucide="x"></i>Reject</button>
            <button class="btn primary" data-approve="${d.id}"><i data-lucide="check"></i>Approve</button>
          </div>
        </div>`).join("") : `<div class="flex flex-col items-center gap-2 py-14 text-faint"><i data-lucide="inbox" class="w-8 h-8"></i>No drivers are waiting for approval.</div>`;
      UI.icons(box);
      box.querySelectorAll("[data-approve]").forEach((b) => b.addEventListener("click", () => this.approve(b, Number(b.dataset.approve))));
      box.querySelectorAll("[data-reject]").forEach((b) => b.addEventListener("click", () => this.reject(b, Number(b.dataset.reject))));
    } catch (e) {
      UI.error(e, "Could not load driver requests");
    }
  },

  async approve(button, id) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/approve", { driverId: id });
        UI.toast("Driver approved", r.message);
        await this.open();
      } catch (e) {
        UI.error(e, "Could not approve");
      }
    });
  },

  async reject(button, id) {
    const reason = await Modal.ask("Reject driver", "Reason (the driver will see this)", "Reject", this.reasons);
    if (!reason) return;
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/reject", { driverId: id, reason });
        UI.toast("Driver rejected", r.message);
        await this.open();
      } catch (e) {
        UI.error(e, "Could not reject");
      }
    });
  },

  // refresh the list when a new driver registers while this section is open
  onLive(live) {
    if (Admin.current === "approvals" && live.counts.pendingApprovals !== this.lastCount) this.open();
  },
};
