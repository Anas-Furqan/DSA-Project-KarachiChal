// learn.js: Learning Mode. The ⓘ button opens a panel listing every data structure; picking one
// spotlights the [data-learn] element where it is used on this page, or offers "Go there" to another page
// (the target travels in the URL hash: admin.html#learn=avl&p=0). Dry runs open in LearnPlayer.
const Learn = {
  page: document.body.dataset.page || "lab",
  active: false,
  current: null,
  spot: null,
  spotTarget: null,
  logTimer: null,
  logSeq: 0,

  init() {
    this.full = this.page === "lab";
    this.build();
    window.addEventListener("hashchange", () => this.readHash());
    this.readHash();
    if (this.full) this.open();
  },

  build() {
    const pos = this.page === "admin" ? "bottom-5 right-5" : "top-[148px] right-3 sm:right-4";
    document.body.insertAdjacentHTML("beforeend", `
      <button id="learnBtn" class="fixed ${pos} z-[1400] h-11 pl-3 pr-4 rounded-full bg-night text-white shadow-lift flex items-center gap-2 text-sm font-bold hover:scale-105 transition ${this.full ? "hidden" : ""}" aria-label="Open Learning Mode">
        <i data-lucide="info" class="w-5 h-5 text-brand"></i><span>Learn</span></button>
      <div id="learnDim" class="fixed inset-0 z-[1350] bg-black/25 pointer-events-none hidden"></div>
      <div id="learnBadge" class="fixed ${this.page === "admin" ? "top-[76px]" : "top-3"} left-1/2 -translate-x-1/2 z-[1600] hidden">
        <span class="flex items-center gap-2 h-9 pl-3 pr-1.5 whitespace-nowrap rounded-full bg-brand text-brand-fg text-sm font-bold shadow-lift">
          <i data-lucide="graduation-cap" class="w-4 h-4"></i>Learning Mode ON
          <button class="w-6 h-6 rounded-full bg-night/10 grid place-items-center" id="learnOff" aria-label="Turn Learning Mode off"><i data-lucide="x" class="w-3.5 h-3.5"></i></button>
        </span>
      </div>
      <aside id="learnPanel" class="fixed z-[1500] ${this.full ? "inset-0 pt-16" : "inset-y-0 right-0 w-full sm:w-[440px] border-l border-line shadow-lift"} bg-surface flex flex-col translate-x-full transition-transform duration-300" aria-label="Learning Mode">
        <div class="${this.full ? "max-w-5xl w-full mx-auto" : ""} flex flex-col min-h-0 flex-1">
          <div class="flex items-center gap-2 px-5 pt-14 sm:pt-5 pb-3">
            <h2 class="text-xl grow flex items-center gap-2"><i data-lucide="graduation-cap" class="w-5 h-5"></i>Learning Mode</h2>
            ${this.full ? "" : '<button class="btn ghost icon-btn" id="learnClose" aria-label="Close"><i data-lucide="x"></i></button>'}
          </div>
          <div class="px-5"><div class="tabs"><button class="tab active" data-learn-tab="list">Algorithms</button><button class="tab" data-learn-tab="log">Live log</button></div></div>
          <div class="flex-1 overflow-y-auto px-5 py-4" id="learnBody"></div>
        </div>
      </aside>
      <div id="learnSpot" class="fixed z-[1450] pointer-events-none rounded-xl ring-4 ring-brand shadow-[0_0_0_9999px_rgb(0_0_0/0.45)] transition-all duration-200 hidden"></div>
      <div id="learnTip" class="fixed z-[1460] w-[min(340px,calc(100vw-24px))] rounded-2xl bg-night text-white p-4 shadow-lift text-sm hidden"></div>`);
    UI.icons();
    document.getElementById("learnBtn").addEventListener("click", () => this.open());
    document.getElementById("learnOff").addEventListener("click", () => this.close());
    const closeBtn = document.getElementById("learnClose");
    if (closeBtn) closeBtn.addEventListener("click", () => this.close());
    document.querySelectorAll("[data-learn-tab]").forEach((t) => t.addEventListener("click", () => this.tab(t.dataset.learnTab)));
    window.addEventListener("keydown", (e) => { if (e.key === "Escape" && this.spotTarget) this.unspot(); });
    this.showList();
  },

  open() {
    this.active = true;
    document.getElementById("learnPanel").classList.remove("translate-x-full");
    document.getElementById("learnBadge").classList.toggle("hidden", this.full);
    document.getElementById("learnDim").classList.toggle("hidden", this.full);
    document.getElementById("learnBtn").classList.add("hidden");
  },

  close() {
    this.active = false;
    this.unspot();
    this.stopLog();
    document.getElementById("learnPanel").classList.add("translate-x-full");
    document.getElementById("learnBadge").classList.add("hidden");
    document.getElementById("learnDim").classList.add("hidden");
    document.getElementById("learnBtn").classList.remove("hidden");
    if (location.hash.startsWith("#learn=")) history.replaceState(null, "", location.pathname);
  },

  // the panel slides away while something is highlighted on small screens
  peek(on) {
    if (this.full) return;
    const panel = document.getElementById("learnPanel");
    panel.classList.toggle("translate-x-full", on && window.innerWidth < 1024);
  },

  tab(name) {
    document.querySelectorAll("[data-learn-tab]").forEach((t) => t.classList.toggle("active", t.dataset.learnTab === name));
    if (name === "log") this.showLog();
    else { this.stopLog(); this.current ? this.showDetail(this.current) : this.showList(); }
  },

  showList() {
    this.current = null;
    const body = document.getElementById("learnBody");
    body.innerHTML = `<p class="text-sm text-muted mb-3">Pick a structure to see where it works on this page, why it was chosen, its Big-O and a step-by-step dry run.</p>
      <div class="grid gap-2 ${this.full ? "sm:grid-cols-2 lg:grid-cols-3" : ""}">${LEARN_CATALOG.map((a) => `
        <button class="text-left flex gap-3 items-start p-3 rounded-2xl border border-line hover:border-ink hover:bg-surface-2/60 transition" data-algo="${a.id}">
          <span class="w-10 h-10 shrink-0 rounded-xl bg-brand-soft text-brand-ink grid place-items-center"><i data-lucide="${a.icon}" class="w-5 h-5"></i></span>
          <span class="min-w-0"><b class="block">${UI.escape(a.name)}</b><span class="text-xs text-muted">${UI.escape(a.desc)}</span></span>
        </button>`).join("")}</div>`;
    UI.icons(body);
    body.querySelectorAll("[data-algo]").forEach((b) => b.addEventListener("click", () => this.select(b.dataset.algo)));
  },

  select(id, placeIndex) {
    const algo = LEARN_CATALOG.find((a) => a.id === id);
    if (!algo) return;
    this.open();
    this.tab("list");
    this.showDetail(algo);
    const here = algo.places.map((p, i) => ({ p, i })).filter((x) => x.p.page === this.page);
    const pick = placeIndex !== undefined ? here.find((x) => x.i === placeIndex) : here[0];
    if (pick) this.highlight(algo, pick.i, placeIndex !== undefined);
    else this.unspot();
  },

  showDetail(algo) {
    this.current = algo;
    const body = document.getElementById("learnBody");
    const places = algo.places.map((p, i) => {
      const here = p.page === this.page;
      return `<div class="flex items-center gap-3 p-3 rounded-xl bg-surface-2">
          <i data-lucide="${here ? "crosshair" : "external-link"}" class="w-4 h-4 shrink-0 text-muted"></i>
          <span class="grow text-sm font-semibold">${here ? "" : "Used in "}${UI.escape(p.label)}</span>
          ${here ? `<button class="btn !py-1.5 !px-3 text-xs" data-spot="${i}">Highlight</button>`
                 : `<a class="btn primary !py-1.5 !px-3 text-xs" href="${LEARN_PAGES[p.page]}#learn=${algo.id}&p=${i}">Go there</a>`}
        </div>`;
    }).join("");
    body.innerHTML = `
      <button class="btn ghost !px-2 -ml-2 mb-2 text-sm" id="learnBack"><i data-lucide="arrow-left"></i>All structures</button>
      <div class="flex items-center gap-3">
        <span class="w-12 h-12 rounded-2xl bg-brand text-brand-fg grid place-items-center"><i data-lucide="${algo.icon}" class="w-6 h-6"></i></span>
        <div><h3 class="text-xl">${UI.escape(algo.name)}</h3><p class="text-sm text-muted">${UI.escape(algo.desc)}</p></div>
      </div>
      ${algo.dryrun ? `<button class="btn primary block mt-4" id="learnDry" data-dryrun="${algo.dryrun}"><i data-lucide="play"></i>Dry run step by step</button>` : ""}
      <h4 class="mt-6 mb-2 text-xs font-bold uppercase tracking-wide text-faint">Where is it used?</h4>
      <div class="flex flex-col gap-2">${places}</div>
      <p class="text-xs text-faint mt-2" id="learnNote"></p>
      <h4 class="mt-6 mb-2 text-xs font-bold uppercase tracking-wide text-faint">Why this structure?</h4>
      <p class="text-sm">${UI.escape(algo.why)}</p>
      <h4 class="mt-6 mb-2 text-xs font-bold uppercase tracking-wide text-faint">Big-O</h4>
      <table class="list"><tbody>${algo.ops.map((o) => `<tr><td class="!whitespace-normal">${UI.escape(o[0])}</td><td class="text-right font-mono font-semibold">${UI.escape(o[1])}</td></tr>`).join("")}</tbody></table>
      <h4 class="mt-6 mb-2 text-xs font-bold uppercase tracking-wide text-faint">Pseudo-code</h4>
      <pre class="rounded-2xl bg-night text-[#e5f5c8] p-4 text-xs leading-relaxed overflow-x-auto">${algo.code.map((l, i) => `<span class="opacity-40 select-none">${String(i + 1).padStart(2, " ")}  </span>${UI.escape(l)}`).join("\n")}</pre>`;
    UI.icons(body);
    document.getElementById("learnBack").addEventListener("click", () => { this.unspot(); this.showList(); });
    body.querySelectorAll("[data-spot]").forEach((b) => b.addEventListener("click", () => this.highlight(algo, Number(b.dataset.spot), true)));
    const dry = document.getElementById("learnDry");
    if (dry) dry.addEventListener("click", () => LearnPlayer.open(algo));
  },

  // finds the visible element for a place; admin sections are opened first
  findTarget(place) {
    const visible = (el) => el.getClientRects().length > 0 && getComputedStyle(el).visibility !== "hidden";
    const all = [...document.querySelectorAll(`[data-learn~="${place.learn}"]`)];
    return all.find(visible) || null;
  },

  async highlight(algo, index, waitForIt) {
    const place = algo.places[index];
    const admin = typeof Admin !== "undefined" ? Admin : null;
    if (place.section && admin && admin.mapData && admin.current !== place.section) admin.open(place.section);
    let el = this.findTarget(place);
    for (let tries = 0; !el && waitForIt && tries < 30; tries++) {
      await new Promise((r) => setTimeout(r, 500));
      if (place.section && admin && admin.mapData && admin.current !== place.section) admin.open(place.section);
      el = this.findTarget(place);
    }
    const note = document.getElementById("learnNote");
    if (!el) {
      this.unspot();
      if (note) note.textContent = `Not on screen right now. ${place.label} appears once you reach that step${this.page === "lab" ? "" : " (log in first if needed)"}.`;
      return;
    }
    if (note) note.textContent = "";
    el.scrollIntoView({ block: "center", behavior: "smooth" });
    this.spotTarget = el;
    const tip = document.getElementById("learnTip");
    tip.innerHTML = `<div class="flex items-center gap-2 mb-1"><i data-lucide="${algo.icon}" class="w-4 h-4 text-brand"></i><b>${UI.escape(algo.name)}</b></div>
      <p class="opacity-80">${UI.escape(place.tip)}</p>
      <div class="flex gap-2 mt-3">${algo.dryrun ? '<button class="btn primary !py-1.5 !px-3 text-xs" data-tip="dry"><i data-lucide="play"></i>Dry run</button>' : ""}
        <button class="btn !py-1.5 !px-3 text-xs !bg-white/10 !border-transparent !text-white" data-tip="back">Back to list</button></div>`;
    UI.icons(tip);
    tip.querySelector("[data-tip=back]").addEventListener("click", () => { this.unspot(); this.peek(false); });
    const dry = tip.querySelector("[data-tip=dry]");
    if (dry) dry.addEventListener("click", () => LearnPlayer.open(algo));
    document.getElementById("learnSpot").classList.remove("hidden");
    tip.classList.remove("hidden");
    document.getElementById("learnDim").classList.add("hidden");
    this.peek(true);
    if (!this.spotLoop) this.follow();
  },

  // keeps the outline and tooltip on the element while the page scrolls or the map moves
  follow() {
    this.spotLoop = true;
    const step = () => {
      const el = this.spotTarget;
      if (!el) { this.spotLoop = false; return; }
      const r = el.getBoundingClientRect();
      const spot = document.getElementById("learnSpot");
      const pad = 6;
      Object.assign(spot.style, { left: r.left - pad + "px", top: r.top - pad + "px", width: r.width + pad * 2 + "px", height: r.height + pad * 2 + "px" });
      const tip = document.getElementById("learnTip");
      const below = r.bottom + 14 + tip.offsetHeight < window.innerHeight;
      const top = below ? r.bottom + 14 : Math.max(12, r.top - 14 - tip.offsetHeight);
      const left = Math.min(Math.max(12, r.left), window.innerWidth - tip.offsetWidth - 12);
      Object.assign(tip.style, { left: left + "px", top: top + "px" });
      requestAnimationFrame(step);
    };
    requestAnimationFrame(step);
  },

  unspot() {
    this.spotTarget = null;
    document.getElementById("learnSpot").classList.add("hidden");
    document.getElementById("learnTip").classList.add("hidden");
    if (this.active && !this.full) document.getElementById("learnDim").classList.remove("hidden");
  },

  // #learn=avl&p=1 opens the panel on that structure and highlights place 1 once the page is ready
  // the panel stays closed until the target exists, so a login form on the way stays usable
  async readHash() {
    if (!location.hash.startsWith("#learn=")) return;
    const params = new URLSearchParams(location.hash.slice(1));
    const algo = LEARN_CATALOG.find((a) => a.id === params.get("learn"));
    if (!algo) return;
    const index = params.get("p") === null ? algo.places.findIndex((pl) => pl.page === this.page) : Number(params.get("p"));
    const place = algo.places[index];
    if (!place || place.page !== this.page) { this.select(algo.id); return; }
    document.getElementById("learnBadge").classList.remove("hidden");
    const admin = typeof Admin !== "undefined" ? Admin : null;
    for (let tries = 0; tries < 240; tries++) {
      if (place.section && admin && admin.mapData && admin.current !== place.section) admin.open(place.section);
      if (this.findTarget(place)) break;
      await new Promise((r) => setTimeout(r, 500));
    }
    this.select(algo.id, index);
  },

  async showLog() {
    const body = document.getElementById("learnBody");
    body.innerHTML = `<p class="text-sm text-muted mb-3">Every data structure operation from the rider, driver and admin tabs, newest first.</p><div id="learnLog" class="flex flex-col gap-2">${UI.skeleton(4)}</div>`;
    this.logSeq = 0;
    this.logItems = [];
    await this.pollLog();
    this.logTimer = setInterval(() => this.pollLog(), 1500);
  },

  async pollLog() {
    try {
      const data = await API.get("/api/lab/trace?after=" + this.logSeq);
      this.logSeq = data.lastSeq;
      this.logItems = data.entries.reverse().concat(this.logItems).slice(0, 80);
      const box = document.getElementById("learnLog");
      if (!box) return;
      box.innerHTML = this.logItems.length ? this.logItems.map((e) => `
        <div class="rounded-xl border border-line p-3 text-sm animate-rise">
          <div class="flex items-center gap-2"><span class="badge lime">${UI.escape(e.ds)}</span><b>${UI.escape(e.op)}</b><span class="ml-auto font-mono text-xs text-muted">${UI.escape(e.complexity)}</span></div>
          <p class="mt-1 text-muted">${UI.escape(e.detail)}</p></div>`).join("")
        : '<p class="empty">Waiting for activity. Do something in another tab.</p>';
    } catch (e) { /* the next poll tries again */ }
  },

  stopLog() {
    clearInterval(this.logTimer);
    this.logTimer = null;
  },
};

document.addEventListener("DOMContentLoaded", () => Learn.init());
