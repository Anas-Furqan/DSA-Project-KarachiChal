// riders.js: riders table with search and pages, plus view / edit / block / delete
Admin.sections.riders = {
  wired: false,
  page: 1,

  open() {
    if (!this.wired) {
      this.wired = true;
      document.getElementById("riderSearch").addEventListener("keydown", (e) => { if (e.key === "Enter") this.load(1); });
      document.getElementById("riderFilterBtn").addEventListener("click", () => this.load(1));
      document.getElementById("riderStatus").addEventListener("change", () => this.load(1));
    }
    this.load(this.page);
  },

  onLive() {
    if (Admin.current === "riders" && !document.querySelector("dialog.modal")) this.load(this.page);
  },

  async load(page) {
    const params = new URLSearchParams({ page, pageSize: 10 });
    const q = document.getElementById("riderSearch").value.trim();
    const status = document.getElementById("riderStatus").value;
    if (q) params.set("q", q);
    if (status) params.set("status", status);
    const box = document.getElementById("riderTable");
    if (!box.innerHTML) box.innerHTML = '<div class="p-4">' + UI.skeleton(5) + "</div>";
    try {
      const data = await API.get("/api/admin/riders?" + params.toString());
      this.page = data.page;
      box.innerHTML = (data.items.length ? `<table class="list"><thead><tr><th>Rider</th><th>Status</th><th>Rating</th><th>Cancelled</th><th>Joined</th><th></th></tr></thead><tbody>${
        data.items.map((r) => `<tr>
          <td><b>${UI.escape(r.name)}</b><br><span class="muted small">${UI.escape(r.phone)}</span></td>
          <td>${r.blocked ? '<span class="badge red">Blocked</span>' : '<span class="badge green">Active</span>'}</td>
          <td>${UI.rating(r.rating, r.ratingCount)}</td><td>${r.cancelCount}</td><td>${UI.date(r.createdAt)}</td>
          <td class="actions">
            <button class="btn" data-view="${r.id}">View</button>
            <button class="btn" data-edit="${r.id}">Edit</button>
            <button class="btn" data-block="${r.id}">${r.blocked ? "Unblock" : "Block"}</button>
            <button class="btn danger" data-delete="${r.id}">Delete</button>
          </td></tr>`).join("")
      }</tbody></table>` : '<div class="flex flex-col items-center gap-2 py-14 text-faint"><i data-lucide="search-x" class="w-8 h-8"></i>No riders match.</div>') + pagerHtml(data);
      UI.icons(box);
      const byId = new Map(data.items.map((r) => [String(r.id), r]));
      box.querySelectorAll("[data-page]").forEach((b) => b.addEventListener("click", () => this.load(Number(b.dataset.page))));
      box.querySelectorAll("[data-view]").forEach((b) => b.addEventListener("click", () => this.view(Number(b.dataset.view))));
      box.querySelectorAll("[data-edit]").forEach((b) => b.addEventListener("click", () => this.edit(byId.get(b.dataset.edit))));
      box.querySelectorAll("[data-block]").forEach((b) => b.addEventListener("click", () => this.block(byId.get(b.dataset.block))));
      box.querySelectorAll("[data-delete]").forEach((b) => b.addEventListener("click", () => this.remove(byId.get(b.dataset.delete))));
    } catch (e) {
      UI.error(e, "Could not load riders");
    }
  },

  async view(id) {
    let r;
    try {
      r = await API.get("/api/admin/rider?id=" + id);
    } catch (e) {
      UI.error(e, "Could not load rider");
      return;
    }
    Modal.open({
      title: r.name,
      wide: true,
      body: `<dl class="facts">
          <dt>Phone</dt><dd>${UI.escape(r.phone)}</dd>
          <dt>Status</dt><dd>${r.blocked ? "Blocked" : "Active"}</dd>
          <dt>Rating from drivers</dt><dd>${UI.rating(r.rating, r.ratingCount)}</dd>
          <dt>Cancelled rides</dt><dd>${r.cancelCount}</dd>
          <dt>Joined</dt><dd>${UI.date(r.createdAt)}</dd>
        </dl>
        <h4>Ride history</h4>${historyTable(r.rides, "driver")}`,
    });
  },

  edit(r) {
    Modal.open({
      title: "Edit " + r.name,
      okLabel: "Save changes",
      body: `<div class="form-grid">
          <div class="field"><label>Full name</label><input class="input" name="name" maxlength="40" value="${UI.escape(r.name)}"></div>
          <div class="field"><label>Phone</label><input class="input" name="phone" value="${UI.escape(r.phone)}"></div>
          <div class="field"><label>New password</label><input class="input" name="password" type="password" placeholder="Leave empty to keep"></div>
        </div>
        <p class="hint">Changing the phone number needs a new password.</p>`,
      onOk: async (dialog) => {
        const body = Modal.values(dialog);
        body.id = r.id;
        try {
          const res = await API.post("/api/admin/riders/update", body);
          UI.toast("Rider updated", res.message);
          this.load(this.page);
          return true;
        } catch (e) {
          UI.error(e, "Could not save");
          return false;
        }
      },
    });
  },

  async block(r) {
    const on = !r.blocked;
    const ok = await Modal.confirm((on ? "Block " : "Unblock ") + r.name + "?",
      on ? "The rider is logged out and can't log in or book rides." : "The rider will be able to log in again.",
      on ? "Block" : "Unblock", on);
    if (!ok) return;
    try {
      const res = await API.post("/api/admin/riders/block", { id: r.id, blocked: on });
      UI.toast(on ? "Rider blocked" : "Rider unblocked", res.message);
      this.load(this.page);
    } catch (e) {
      UI.error(e, "Could not change the rider");
    }
  },

  async remove(r) {
    const ok = await Modal.confirm("Delete " + r.name + "?", "This removes the account for good. Past rides stay in the records.", "Delete");
    if (!ok) return;
    try {
      const res = await API.post("/api/admin/riders/delete", { id: r.id });
      UI.toast("Rider deleted", res.message);
      this.load(this.page);
    } catch (e) {
      UI.error(e, "Could not delete");
    }
  },
};
