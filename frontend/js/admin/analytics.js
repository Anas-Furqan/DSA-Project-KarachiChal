// analytics.js: stat tiles and three Chart.js charts (colours checked for colour blindness, see css tokens)
Admin.sections.analytics = {
  charts: {},

  css(name) {
    return getComputedStyle(document.documentElement).getPropertyValue(name).trim();
  },

  async open() {
    let a;
    try {
      a = await API.get("/api/admin/analytics");
    } catch (e) {
      UI.error(e, "Could not load analytics");
      return;
    }
    document.getElementById("aTotal").textContent = a.totalRides;
    document.getElementById("aCompleted").textContent = a.completed;
    document.getElementById("aCancelled").textContent = a.cancelled;
    document.getElementById("aWait").textContent = a.completed + a.active > 0 && a.avgWaitMin > 0 ? a.avgWaitMin.toFixed(1) + " min" : "–";
    document.getElementById("aFare").textContent = a.completed ? UI.money(a.avgFare) : "–";
    document.getElementById("aTop").textContent = a.topEarner ? `${a.topEarner.name} · ${UI.money(a.topEarner.earnings)}` : "–";
    this.draw(a);
  },

  base() {
    const ink = this.css("--muted");
    const grid = this.css("--border");
    return {
      responsive: true,
      maintainAspectRatio: false,
      animation: { duration: 400 },
      plugins: { legend: { display: false } },
      scales: {
        x: { grid: { display: false }, ticks: { color: ink } },
        y: { beginAtZero: true, grid: { color: grid }, ticks: { color: ink, precision: 0 } },
      },
    };
  },

  upsert(key, canvasId, config) {
    if (this.charts[key]) this.charts[key].destroy();
    this.charts[key] = new Chart(document.getElementById(canvasId), config);
  },

  draw(a) {
    if (typeof Chart === "undefined") return;
    const accent = this.css("--accent");
    this.upsert("hours", "chartHours", {
      type: "bar",
      data: {
        labels: a.ridesPerHour.map((_, h) => String(h).padStart(2, "0")),
        datasets: [{ label: "Rides", data: a.ridesPerHour, backgroundColor: accent, borderRadius: 4, maxBarThickness: 18 }],
      },
      options: this.base(),
    });

    const types = ["BIKE", "MINI", "AC"];
    this.upsert("types", "chartTypes", {
      type: "doughnut",
      data: {
        labels: ["Bike", "Mini", "AC Car"],
        datasets: [{
          data: types.map((t) => a.byType[t] || 0),
          backgroundColor: [this.css("--c-bike"), this.css("--c-mini"), this.css("--c-ac")],
          borderColor: this.css("--surface"),
          borderWidth: 2,
        }],
      },
      options: {
        responsive: true, maintainAspectRatio: false, cutout: "60%",
        plugins: { legend: { position: "bottom", labels: { color: this.css("--text"), boxWidth: 12 } } },
      },
    });

    const busiest = a.busiest.length ? a.busiest : [{ name: "No rides yet", requests: 0 }];
    const options = this.base();
    options.indexAxis = "y";
    options.scales.x.grid = { color: this.css("--border") };
    options.scales.x.ticks = { color: this.css("--muted"), precision: 0 };
    options.scales.y.grid = { display: false };
    this.upsert("busiest", "chartBusiest", {
      type: "bar",
      data: {
        labels: busiest.map((b) => b.name),
        datasets: [{ label: "Requests", data: busiest.map((b) => b.requests), backgroundColor: accent, borderRadius: 4, maxBarThickness: 22 }],
      },
      options,
    });
  },
};
