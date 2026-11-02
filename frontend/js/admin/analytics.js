// analytics.js: stat tiles and three Chart.js charts; colours come from the design tokens and follow the theme
Admin.sections.analytics = {
  charts: {},
  last: null,

  // a token from css/app.css as a CSS colour, e.g. css("--ink") -> "rgb(17 20 15)"
  css(name, alpha = 1) {
    return `rgb(${getComputedStyle(document.documentElement).getPropertyValue(name).trim()} / ${alpha})`;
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
    this.last = a;
    this.draw(a);
    if (!this.themeWired) {
      this.themeWired = true;
      window.addEventListener("kc-theme", () => { if (this.last) this.draw(this.last); });
    }
  },

  base() {
    const ink = this.css("--muted");
    const grid = this.css("--line");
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
    const accent = this.css("--brand-ink");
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
          backgroundColor: ["#f59e0b", this.css("--brand"), this.css("--night")],
          borderColor: this.css("--surface"),
          borderWidth: 2,
        }],
      },
      options: {
        responsive: true, maintainAspectRatio: false, cutout: "60%",
        plugins: { legend: { position: "bottom", labels: { color: this.css("--ink"), boxWidth: 12 } } },
      },
    });

    const busiest = a.busiest.length ? a.busiest : [{ name: "No rides yet", requests: 0 }];
    const options = this.base();
    options.indexAxis = "y";
    options.scales.x.grid = { color: this.css("--line") };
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
