// settings.js: bidding rules and fare rates (saved to data/settings.json), demo tools and the reset button
Admin.sections.settings = {
  wired: false,
  types: ["BIKE", "MINI", "AC"],

  open() {
    if (!this.wired) {
      this.wired = true;
      document.getElementById("settingsForm").addEventListener("submit", (e) => { e.preventDefault(); this.save(e.submitter); });
      document.getElementById("demoDriversBtn").addEventListener("click", (e) => this.demo(e.currentTarget, "/api/admin/demo/drivers", { count: 10 }));
      document.getElementById("demoRidesBtn").addEventListener("click", (e) => this.demo(e.currentTarget, "/api/admin/demo/rides", { count: 5 }));
      document.getElementById("resetBtn").addEventListener("click", (e) => this.reset(e.currentTarget));
    }
    this.load();
  },

  async load() {
    try {
      const s = await API.get("/api/admin/settings");
      const form = document.getElementById("settingsForm");
      for (const key of ["minFarePercent", "searchRadiusKm", "requestTimeoutSeconds", "bidTimeoutSeconds", "maxFareMultiplier", "demoSpeed"]) {
        form.elements[key].value = s[key];
      }
      for (const t of this.types) {
        form.elements["base" + t].value = s.fares[t].base;
        form.elements["perKm" + t].value = s.fares[t].perKm;
      }
    } catch (e) {
      UI.error(e, "Could not load settings");
    }
  },

  async save(button) {
    const form = document.getElementById("settingsForm");
    const num = (name) => Number(form.elements[name].value);
    const body = {
      minFarePercent: num("minFarePercent"), searchRadiusKm: num("searchRadiusKm"),
      requestTimeoutSeconds: num("requestTimeoutSeconds"), bidTimeoutSeconds: num("bidTimeoutSeconds"),
      maxFareMultiplier: num("maxFareMultiplier"), demoSpeed: num("demoSpeed"), fares: {},
    };
    for (const t of this.types) body.fares[t] = { base: num("base" + t), perKm: num("perKm" + t) };
    await UI.busy(button, async () => {
      try {
        await API.post("/api/admin/settings", body);
        UI.toast("Settings saved", "New requests use them straight away.");
      } catch (e) {
        UI.error(e, "Could not save settings");
      }
    });
  },

  async demo(button, path, body) {
    await UI.busy(button, async () => {
      try {
        const r = await API.post(path, body);
        UI.toast("Done", r.message);
      } catch (e) {
        UI.error(e, "Demo tool failed");
      }
    });
  },

  async reset(button) {
    const ok = await Modal.confirm("Reset demo data?",
      "Every ride, bid and trip history is deleted, and ratings, trips and earnings go back to zero. Rider and driver accounts and road changes are kept.",
      "Delete all rides");
    if (!ok) return;
    await UI.busy(button, async () => {
      try {
        const r = await API.post("/api/admin/reset-rides");
        UI.toast("Demo data reset", r.message);
      } catch (e) {
        UI.error(e, "Could not reset");
      }
    });
  },
};
