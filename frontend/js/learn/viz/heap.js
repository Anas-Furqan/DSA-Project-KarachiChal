// heap.js: Min-Heap dry run for bids, nearby drivers and the event scheduler.
// The tree and the array show the same items; each item keeps its own box, so a swap slides both boxes.
LearnViz.heap = {
  sources: ["example", "live"],
  cases: {
    bids: [["1", "Bid case 1: equal prices"], ["2", "Bid case 2: lazy deletion"]],
    nearby: [["1", "Nearby case 1: pickup A"]],
    events: [["1", "Heap case 1: 5, 3, 8, 1, 9, 2"], ["2", "Heap case 3: equal keys"]],
  },

  controls(source, algo) {
    if (source === "example") {
      return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">${this.cases[algo.heapKind]
        .map(([v, t]) => `<option value="${v}">${t}</option>`).join("")}</select>`;
    }
    if (algo.heapKind === "nearby") {
      setTimeout(() => LearnGraph.fillAreaSelects(LearnPlayer.root, ["Saddar"]), 0);
      return '<select class="input !py-2 !w-auto max-w-[180px]" data-area aria-label="Pickup area"></select>';
    }
    return "";
  },

  async prepare(source) {
    if (source === "live") await LearnGraph.areas();
  },

  query(source, root, algo) {
    let q = `kind=${algo.heapKind}&source=${source}`;
    if (source === "example") q += "&case=" + (root.querySelector("[data-case]").value || 1);
    const area = root.querySelector("[data-area]");
    if (source === "live" && area && area.value) q += "&area=" + area.value;
    return q;
  },

  setup(ctx) {
    ctx.visual.innerHTML = `
      <div class="flex flex-col gap-6 h-full">
        <div><h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Tree view</h4>
          <div class="relative w-full h-[260px] sm:h-[300px] rounded-2xl bg-surface border border-line overflow-hidden" data-tree>
            <svg class="absolute inset-0 w-full h-full" data-lines></svg></div></div>
        <div><h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Array view <span class="normal-case font-semibold">(parent of i is (i − 1) / 2)</span></h4>
          <div class="relative h-[86px] overflow-x-auto" data-array></div></div>
      </div>`;
    ctx.boxes = new Map();
  },

  // the same entry keeps its key while it moves around the array
  key(c) { return `${c.a}|${c.b}|${c.c}|${c.label}`; },

  render(ctx, step, index, data) {
    const tree = ctx.visual.querySelector("[data-tree]");
    const arr = ctx.visual.querySelector("[data-array]");
    const W = tree.clientWidth;
    const n = step.cells.length;
    const levels = Math.max(1, Math.ceil(Math.log2(n + 1)));
    const gap = levels > 1 ? Math.min(80, (tree.clientHeight - 68) / (levels - 1)) : 0;
    const pos = (i) => {
      const level = Math.floor(Math.log2(i + 1));
      const first = 2 ** level - 1;
      return { x: ((i - first + 0.5) / 2 ** level) * W, y: 34 + level * gap };
    };
    const seen = new Set();
    step.cells.forEach((c, i) => {
      const id = this.key(c);
      seen.add(id);
      let box = ctx.boxes.get(id);
      if (!box) {
        box = { node: document.createElement("div"), cell: document.createElement("div") };
        tree.appendChild(box.node);
        arr.appendChild(box.cell);
        ctx.boxes.set(id, box);
      }
      const p = pos(i);
      const mark = i === step.mark1 ? "bg-brand border-night text-brand-fg" : i === step.mark2 ? "bg-warn-soft border-warn text-ink" : "bg-surface border-line text-ink";
      box.node.className = "absolute -translate-x-1/2 -translate-y-1/2 min-w-[56px] px-2 h-12 rounded-2xl grid place-items-center text-center border-2 transition-all duration-500 " + mark;
      box.node.style.left = p.x + "px";
      box.node.style.top = p.y + "px";
      box.node.innerHTML = `<div class="leading-tight"><b class="text-sm tabular-nums">${UI.escape(c.label)}</b>${c.note ? `<div class="text-[10px] opacity-70 truncate max-w-[90px]">${UI.escape(c.note)}</div>` : ""}</div>`;
      box.cell.className = "absolute top-0 w-[76px] h-[72px] rounded-xl border-2 flex flex-col items-center justify-center transition-all duration-500 " + mark;
      box.cell.style.left = i * 82 + "px";
      box.cell.innerHTML = `<span class="text-[10px] font-bold opacity-50">[${i}]</span><b class="text-sm tabular-nums">${UI.escape(c.label)}</b><span class="text-[10px] opacity-70 truncate max-w-[70px]">${UI.escape(c.note || "")}</span>`;
    });
    for (const [id, box] of ctx.boxes) {
      if (seen.has(id)) continue;
      box.node.remove();
      box.cell.remove();
      ctx.boxes.delete(id);
    }
    arr.style.width = n * 82 + "px";
    const lines = [];
    for (let i = 1; i < n; i++) {
      const a = pos(i);
      const b = pos(Math.floor((i - 1) / 2));
      lines.push(`<line x1="${a.x}" y1="${a.y}" x2="${b.x}" y2="${b.y}" stroke="rgb(var(--line))" stroke-width="2" />`);
    }
    ctx.visual.querySelector("[data-lines]").innerHTML = lines.join("");
    if (!n) tree.querySelector("[data-lines]").innerHTML = '<text x="50%" y="50%" text-anchor="middle" fill="rgb(var(--faint))" font-size="14">empty heap</text>';
    this.state(ctx, index, data);
  },

  // what has come out so far: every "returns" step, and the bids kept or skipped
  state(ctx, index, data) {
    const out = [];
    for (let i = 0; i <= index; i++) {
      const s = data.steps[i];
      if (s.line === 9 && s.text.startsWith("popMin returns")) out.push({ text: s.text.replace("popMin returns ", "").replace(/\.$/, ""), kind: "pop" });
      const lastOut = out[out.length - 1];
      if (lastOut && s.line === 9 && s.text.includes(" is valid: ")) lastOut.kind = "kept";
      if (lastOut && s.line === 10 && s.text.endsWith("skipped.")) lastOut.kind = "skipped";
    }
    const colors = { pop: "bg-surface-2", kept: "bg-ok-soft text-ok", skipped: "bg-danger-soft text-danger line-through" };
    ctx.state.innerHTML = `<h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Popped so far</h4>
      <div class="flex flex-col gap-1.5">${out.length ? out.map((o, i) => `<div class="flex items-center gap-2 px-3 py-2 rounded-xl text-sm font-semibold ${colors[o.kind]}">
        <span class="text-xs opacity-60 w-5">${i + 1}.</span>${UI.escape(o.text)}${o.kind === "skipped" ? '<span class="ml-auto text-xs no-underline">skipped</span>' : ""}</div>`).join("")
        : '<p class="text-sm text-faint">Nothing popped yet.</p>'}</div>`;
  },

  destroy(ctx) { ctx.boxes = new Map(); },
};
