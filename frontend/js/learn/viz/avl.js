// avl.js: AVL dry run. Cells come in preorder: a = left cell, b = right cell, c = balance factor.
// Every node keeps its own box (keyed by rating and driver), so a rotation slides the boxes into place.
LearnViz.avl = {
  sources: ["example", "live"],

  controls(source) {
    if (source === "example") {
      return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">
          <option value="1">Case 1: RR</option><option value="2">Case 2: LL</option><option value="3">Case 3: LR</option>
          <option value="4">Case 4: RL</option><option value="5">Range 4.00 to 4.50</option></select>`;
    }
    return `<span class="text-xs text-muted">Range</span>
      <input class="input !py-2 !w-20" data-min type="number" min="0" max="5" step="0.1" value="4.0" aria-label="Rating from">
      <span class="text-xs text-muted">to</span>
      <input class="input !py-2 !w-20" data-max type="number" min="0" max="5" step="0.1" value="5.0" aria-label="Rating to">`;
  },

  query(source, root) {
    if (source === "example") return "source=example&case=" + (root.querySelector("[data-case]").value || 1);
    return `source=live&min=${root.querySelector("[data-min]").value || 0}&max=${root.querySelector("[data-max]").value || 5}`;
  },

  setup(ctx) {
    ctx.visual.innerHTML = `<div class="relative w-full h-full min-h-[320px] rounded-2xl bg-surface border border-line overflow-hidden" data-tree>
        <svg class="absolute inset-0 w-full h-full" data-lines></svg></div>`;
    ctx.boxes = new Map();
  },

  // x = in-order position, y = depth
  layout(cells) {
    const pos = [];
    let order = 0;
    let depth = 0;
    const walk = (i, d) => {
      if (i < 0 || i >= cells.length) return;
      walk(cells[i].a, d + 1);
      pos[i] = { x: order++, d };
      depth = Math.max(depth, d);
      walk(cells[i].b, d + 1);
    };
    walk(0, 0);
    return { pos, count: order, depth };
  },

  render(ctx, step, index, data) {
    const tree = ctx.visual.querySelector("[data-tree]");
    const W = tree.clientWidth;
    const H = tree.clientHeight;
    const { pos, count, depth } = this.layout(step.cells);
    const px = (i) => ((pos[i].x + 0.5) / Math.max(1, count)) * W;
    const py = (i) => 50 + pos[i].d * Math.min(90, (H - 100) / Math.max(1, depth));
    const seen = new Set();
    step.cells.forEach((c, i) => {
      if (!pos[i]) return;
      const id = c.label + "|" + c.note;
      seen.add(id);
      let el = ctx.boxes.get(id);
      if (!el) {
        el = document.createElement("div");
        tree.appendChild(el);
        ctx.boxes.set(id, el);
      }
      const mark = i === step.mark1 ? "bg-brand border-night text-brand-fg" : i === step.mark2 ? "bg-warn-soft border-warn" : "bg-surface border-line";
      const unbalanced = Math.abs(c.c) > 1;
      el.className = `absolute -translate-x-1/2 -translate-y-1/2 w-[72px] h-14 rounded-2xl border-2 grid place-items-center text-center transition-all duration-500 ${mark}`;
      el.style.left = px(i) + "px";
      el.style.top = py(i) + "px";
      el.innerHTML = `<div class="leading-tight"><b class="text-sm tabular-nums">${UI.escape(c.label)}</b>
          <div class="text-[10px] opacity-70 truncate max-w-[64px]">${UI.escape(c.note)}</div></div>
        <span class="absolute -top-2 -right-2 px-1.5 rounded-full text-[10px] font-bold ${unbalanced ? "bg-danger text-white" : "bg-night text-white"}">bf ${c.c > 0 ? "+" : ""}${c.c}</span>`;
    });
    for (const [id, el] of ctx.boxes) {
      if (!seen.has(id)) { el.remove(); ctx.boxes.delete(id); }
    }
    const lines = [];
    step.cells.forEach((c, i) => {
      for (const child of [c.a, c.b]) {
        if (child >= 0 && pos[child] && pos[i]) {
          lines.push(`<line x1="${px(i)}" y1="${py(i)}" x2="${px(child)}" y2="${py(child)}" stroke="rgb(var(--line))" stroke-width="2.5" />`);
        }
      }
    });
    ctx.visual.querySelector("[data-lines]").innerHTML = step.cells.length ? lines.join("")
      : '<text x="50%" y="50%" text-anchor="middle" fill="rgb(var(--faint))" font-size="14">empty tree</text>';
    this.state(ctx, index, data);
  },

  // range results and rotations so far
  state(ctx, index, data) {
    const results = [];
    const rotations = [];
    for (let i = 0; i <= index; i++) {
      const s = data.steps[i];
      if (s.line === 13) results.push(s.text.replace(/ is in the range.*/, ""));
      if (s.line >= 6 && s.line <= 9) rotations.push(["LL", "RR", "LR", "RL"][s.line - 6]);
    }
    const chip = (t, cls) => `<span class="px-2.5 py-1 rounded-lg text-xs font-semibold ${cls}">${UI.escape(t)}</span>`;
    ctx.state.innerHTML = `
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Rotations</h4>
      <div class="flex flex-wrap gap-1.5 mb-4">${rotations.length ? rotations.map((r) => chip(r, "bg-night text-white")).join("") : '<span class="text-sm text-faint">none yet</span>'}</div>
      <h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Range results (in order)</h4>
      <div class="flex flex-wrap gap-1.5">${results.length ? results.map((r, i) => chip(`${i + 1}. ${r}`, "bg-ok-soft text-ok")).join("") : '<span class="text-sm text-faint">none yet</span>'}</div>
      <p class="hint mt-4">bf = height(left) − height(right). Higher ratings go left. Red bf means the node must be rotated.</p>`;
  },

  destroy(ctx) { ctx.boxes = new Map(); },
};
