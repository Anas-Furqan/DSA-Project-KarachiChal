// player.js: the full-screen dry run. The steps come from the C++ code (GET /api/learn/<ds>/dryrun);
// this file only steps through them. Each visualizer in js/learn/viz registers itself in LearnViz:
//   sources: ["live", "example"]          which inputs it supports
//   controls(source, algo) -> html         extra inputs (case, from/to, prefix, ...)
//   query(source, root, algo) -> string    query string for the endpoint
//   prepare(source)                       optional async loading before the first query
//   setup(ctx, data)                      draws the static parts once per run
//   render(ctx, step, index, data)        draws one step into ctx.visual and ctx.state
//   destroy(ctx)                          optional clean-up (maps)
const LearnViz = {};

const LearnPlayer = {
  root: null,
  data: null,
  index: 0,
  timer: null,
  speed: 1,

  async open(algo) {
    const viz = LearnViz[algo.dryrun];
    if (!viz) { UI.toast("Dry run not ready yet", algo.name, "warn"); return; }
    this.close();
    this.algo = algo;
    this.viz = viz;
    this.source = viz.sources.includes("example") ? "example" : viz.sources[0];
    const root = document.createElement("div");
    root.className = "fixed inset-0 z-[1700] bg-bg flex flex-col animate-rise";
    root.setAttribute("role", "dialog");
    root.setAttribute("aria-label", algo.name + " dry run");
    root.innerHTML = `
      <header class="shrink-0 flex flex-wrap items-center gap-2 sm:gap-3 px-3 sm:px-5 py-3 border-b border-line bg-surface">
        <button class="btn ghost icon-btn" data-lp="close" aria-label="Close dry run"><i data-lucide="x"></i></button>
        <div class="mr-auto min-w-0"><h2 class="text-lg truncate">${UI.escape(algo.name)} <span class="text-muted font-semibold">· dry run</span></h2>
          <p class="text-xs text-muted truncate" data-lp="input"></p></div>
        <div class="tabs !p-0.5">${viz.sources.map((s) => `<button class="tab !py-1.5 !text-xs whitespace-nowrap" data-src="${s}">${s === "live" ? "Use live data" : "Use small example"}</button>`).join("")}</div>
        <div class="flex flex-wrap items-center gap-2" data-lp="controls"></div>
        <button class="btn dark !py-2" data-lp="run"><i data-lucide="rotate-cw"></i>Run</button>
      </header>
      <main class="flex-1 min-h-0 grid lg:grid-cols-[1fr_400px]">
        <div class="relative min-h-[300px] lg:min-h-0 overflow-auto p-3 sm:p-5" data-lp="visual"></div>
        <div class="min-h-0 overflow-y-auto border-t lg:border-t-0 lg:border-l border-line bg-surface p-4 flex flex-col gap-4">
          <div class="shrink-0 rounded-2xl bg-brand-soft p-4">
            <span class="text-[11px] font-bold uppercase tracking-wide text-brand-ink">What happens</span>
            <p class="mt-1 font-semibold" data-lp="text">Loading…</p>
          </div>
          <pre class="shrink-0 rounded-2xl bg-night text-[#d9e7c4] p-3 text-xs leading-6 overflow-x-auto" data-lp="code"></pre>
          <div class="shrink-0" data-lp="state"></div>
        </div>
      </main>
      <footer class="shrink-0 flex flex-wrap items-center gap-2 px-3 sm:px-5 py-3 border-t border-line bg-surface">
        <button class="btn" data-lp="reset" title="Reset"><i data-lucide="rotate-ccw"></i><span class="hidden sm:inline">Reset</span></button>
        <button class="btn" data-lp="prev" title="Previous step (←)"><i data-lucide="chevron-left"></i>Prev</button>
        <button class="btn primary min-w-[96px]" data-lp="play" title="Play / pause (space)"><i data-lucide="play"></i>Play</button>
        <button class="btn" data-lp="next" title="Next step (→)">Next<i data-lucide="chevron-right"></i></button>
        <label class="flex items-center gap-2 text-xs text-muted ml-1"><i data-lucide="gauge" class="w-4 h-4"></i>
          <input type="range" min="0.5" max="3" step="0.5" value="1" data-lp="speed" class="w-24 accent-[rgb(var(--brand-ink))]" aria-label="Speed"></label>
        <span class="ml-auto font-bold tabular-nums" data-lp="count">Step 0 / 0</span>
      </footer>`;
    document.body.appendChild(root);
    this.root = root;
    this.ctx = { root, visual: this.el("visual"), state: this.el("state"), algo };
    root.querySelectorAll("[data-src]").forEach((b) => b.addEventListener("click", () => { this.source = b.dataset.src; this.renderControls(); this.load(); }));
    this.el("close").addEventListener("click", () => this.close());
    this.el("run").addEventListener("click", () => this.load());
    this.el("reset").addEventListener("click", () => { this.pause(); this.go(0); });
    this.el("prev").addEventListener("click", () => { this.pause(); this.go(this.index - 1); });
    this.el("next").addEventListener("click", () => { this.pause(); this.go(this.index + 1); });
    this.el("play").addEventListener("click", () => (this.timer ? this.pause() : this.play()));
    this.el("speed").addEventListener("input", (e) => { this.speed = Number(e.target.value); if (this.timer) { this.pause(); this.play(); } });
    this.keys = (e) => {
      if (e.target.matches("input, select, textarea")) return;
      if (e.key === "ArrowRight") { this.pause(); this.go(this.index + 1); }
      else if (e.key === "ArrowLeft") { this.pause(); this.go(this.index - 1); }
      else if (e.key === " ") { e.preventDefault(); this.timer ? this.pause() : this.play(); }
      else if (e.key === "Escape") this.close();
    };
    window.addEventListener("keydown", this.keys);
    this.renderControls();
    UI.icons(root);
    await this.load();
  },

  el(name) { return this.root.querySelector(`[data-lp="${name}"]`); },

  renderControls() {
    this.root.querySelectorAll("[data-src]").forEach((b) => b.classList.toggle("active", b.dataset.src === this.source));
    const box = this.el("controls");
    box.innerHTML = this.viz.controls ? this.viz.controls(this.source, this.algo) : "";
    box.querySelectorAll("select").forEach((s) => s.addEventListener("change", () => this.load()));
    box.querySelectorAll("input").forEach((i) => i.addEventListener("keydown", (e) => { if (e.key === "Enter") this.load(); }));
    UI.icons(box);
  },

  async load() {
    this.pause();
    this.el("text").textContent = "Loading…";
    let data;
    try {
      if (this.viz.prepare) await this.viz.prepare(this.source);
      const q = this.viz.query ? this.viz.query(this.source, this.root, this.algo) : "source=" + this.source;
      data = await API.get(`/api/learn/${this.algo.dryrun}/dryrun?${q}`);
    } catch (e) {
      this.el("text").textContent = e.message;
      this.data = null;
      this.el("count").textContent = "Step 0 / 0";
      return;
    }
    if (this.viz.destroy) this.viz.destroy(this.ctx);
    this.ctx.visual.innerHTML = "";
    this.ctx.state.innerHTML = "";
    this.data = data;
    this.el("input").textContent = data.input || "";
    if (data.empty) {
      this.ctx.visual.innerHTML = `<div class="h-full min-h-[260px] grid place-items-center text-center p-6">
          <div class="max-w-sm"><i data-lucide="database-zap" class="w-10 h-10 mx-auto text-faint"></i>
          <p class="mt-3 font-semibold">${UI.escape(data.input)}</p></div></div>`;
      UI.icons(this.ctx.visual);
    } else {
      this.viz.setup(this.ctx, data);
    }
    this.go(0);
  },

  go(i) {
    if (!this.data || !this.data.steps.length) {
      this.el("text").textContent = this.data ? (this.data.empty ? this.data.input : "Nothing to show for this input.") : "";
      this.el("count").textContent = "Step 0 / 0";
      return;
    }
    this.index = Math.max(0, Math.min(this.data.steps.length - 1, i));
    const step = this.data.steps[this.index];
    this.el("count").textContent = `Step ${this.index + 1} / ${this.data.steps.length}`;
    this.el("text").textContent = step.text;
    const code = this.algo.code;
    this.el("code").innerHTML = code.map((line, k) => {
      const on = k + 1 === step.line;
      return `<span class="block px-2 -mx-2 rounded ${on ? "bg-brand text-brand-fg font-bold" : ""}"><span class="${on ? "" : "opacity-40"} select-none">${String(k + 1).padStart(2, " ")}  </span>${UI.escape(line)}</span>`;
    }).join("");
    this.el("prev").disabled = this.index === 0;
    this.el("next").disabled = this.index === this.data.steps.length - 1;
    this.viz.render(this.ctx, step, this.index, this.data);
  },

  play() {
    if (!this.data) return;
    if (this.index >= this.data.steps.length - 1) this.go(0);
    const btn = this.el("play");
    btn.innerHTML = '<i data-lucide="pause"></i>Pause';
    UI.icons(btn);
    this.timer = setInterval(() => {
      if (this.index >= this.data.steps.length - 1) { this.pause(); return; }
      this.go(this.index + 1);
    }, 1400 / this.speed);
  },

  pause() {
    clearInterval(this.timer);
    this.timer = null;
    if (!this.root) return;
    const btn = this.el("play");
    btn.innerHTML = '<i data-lucide="play"></i>Play';
    UI.icons(btn);
  },

  close() {
    this.pause();
    if (!this.root) return;
    if (this.viz && this.viz.destroy) this.viz.destroy(this.ctx);
    window.removeEventListener("keydown", this.keys);
    this.root.remove();
    this.root = null;
  },
};
