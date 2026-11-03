// linear.js: queue, stack and linked list dry runs share one picture: boxes joined by next pointers.
// Cells come front to rear (queue), top to bottom (stack) or head to tail (list): label = item, note = detail, a = value.
const LearnLinear = {
  setup(ctx) {
    ctx.visual.innerHTML = '<div class="w-full h-full min-h-[260px] rounded-2xl bg-surface border border-line overflow-auto p-5 sm:p-8" data-box></div>';
  },

  // vertical for a stack (top at the top), horizontal for the others
  render(ctx, step, kind) {
    const box = ctx.visual.querySelector("[data-box]");
    const cells = step.cells;
    const vertical = kind === "stack";
    const first = { queue: "front", stack: "top", list: "head" }[kind];
    const nodes = cells.map((c, i) => {
      const on = i === step.mark1;
      const tags = [];
      if (i === 0) tags.push(first);
      if (kind === "queue" && i === cells.length - 1) tags.push("rear");
      return `<div class="flex ${vertical ? "flex-row items-center" : "flex-col items-center"} gap-1.5 animate-rise">
          <div class="${vertical ? "w-14 text-right" : "h-5"} text-[11px] font-bold uppercase tracking-wide text-brand-ink">${tags.join(" · ")}</div>
          <div class="min-w-[110px] max-w-[220px] px-3 py-2.5 rounded-2xl border-2 text-center transition-all duration-300
              ${on ? "bg-brand border-night text-brand-fg scale-105 shadow-lift" : "bg-surface border-line"}">
            <b class="block text-sm leading-tight">${UI.escape(c.label)}</b>
            ${c.note ? `<span class="block text-[11px] opacity-70 mt-0.5">${UI.escape(c.note)}</span>` : ""}
          </div></div>`;
    });
    const arrow = vertical ? '<i data-lucide="arrow-down" class="w-4 h-4 text-faint ml-[86px]"></i>' : '<i data-lucide="arrow-right" class="w-5 h-5 text-faint shrink-0 mt-6"></i>';
    const end = `<span class="${vertical ? "ml-[76px]" : "mt-6"} text-xs font-mono text-faint">null</span>`;
    box.innerHTML = cells.length
      ? `<div class="flex ${vertical ? "flex-col" : "flex-row flex-wrap items-start"} gap-2">${nodes.join(arrow)}${arrow}${end}</div>`
      : `<div class="h-full grid place-items-center text-sm text-faint">${first} = null (empty)</div>`;
    UI.icons(box);
  },

  // a running list of what each operation returned or changed
  log(ctx, index, data, pick) {
    const rows = [];
    for (let k = 0; k <= index; k++) {
      const r = pick(data.steps[k]);
      if (r) rows.push(r);
    }
    ctx.state.innerHTML = `<h4 class="text-xs font-bold uppercase tracking-wide text-faint mb-2">Operations so far</h4>
      <div class="flex flex-col gap-1.5">${rows.length ? rows.map((r) => `<div class="px-3 py-2 rounded-xl text-xs font-semibold ${r.cls}">${UI.escape(r.t)}</div>`).join("")
        : '<span class="text-sm text-faint">none yet</span>'}</div>`;
  },
};

LearnViz.queue = {
  sources: ["example", "live"],

  controls(source, algo) {
    if (source !== "example" || algo.queueKind === "approvals") return "";
    return `<select class="input !py-2 !w-auto" data-case aria-label="Example case">
        <option value="1">Case 1: plain FIFO</option><option value="2">Case 2: removeById</option><option value="3">Case 3: empty and single</option></select>`;
  },

  query(source, root, algo) {
    const select = root.querySelector("[data-case]");
    return `kind=${algo.queueKind}&source=${source}` + (select ? "&case=" + select.value : "");
  },

  setup(ctx) { LearnLinear.setup(ctx); },

  render(ctx, step, index, data) {
    LearnLinear.render(ctx, step, "queue");
    LearnLinear.log(ctx, index, data, (s) => {
      if (s.line === 3) return { t: s.text.split(".")[0], cls: "bg-surface-2" };
      if (s.line === 4) return { t: s.text.split(";")[0], cls: s.text.includes("nothing") ? "bg-danger-soft text-danger" : "bg-ok-soft text-ok" };
      if (s.line === 7) return { t: s.text, cls: "bg-warn-soft text-warn" };
      if (s.line === 6 && s.text.includes("returns false")) return { t: s.text, cls: "bg-danger-soft text-danger" };
      return null;
    });
  },
};

LearnViz.stack = {
  sources: ["example", "live"],

  setup(ctx) { LearnLinear.setup(ctx); },

  render(ctx, step, index, data) {
    LearnLinear.render(ctx, step, "stack");
    LearnLinear.log(ctx, index, data, (s) => {
      if (s.line === 2) return { t: s.text.split(":")[0], cls: "bg-surface-2" };
      if (s.line === 5) return { t: s.text.split(";")[0], cls: "bg-warn-soft text-warn" };
      if (s.line === 6) return { t: s.text, cls: "bg-ok-soft text-ok" };
      if (s.line === 4) return { t: "Nothing to undo.", cls: "bg-danger-soft text-danger" };
      return null;
    });
  },
};

LearnViz.list = {
  sources: ["example", "live"],

  setup(ctx) { LearnLinear.setup(ctx); },

  render(ctx, step, index, data) {
    LearnLinear.render(ctx, step, "list");
    LearnLinear.log(ctx, index, data, (s) => {
      if (s.line === 4) return { t: s.text.split(":")[0], cls: "bg-surface-2" };
      if (s.line === 6 && s.mark1 >= 0) return { t: s.text.split(" (")[0], cls: "bg-ok-soft text-ok" };
      return null;
    });
  },
};
