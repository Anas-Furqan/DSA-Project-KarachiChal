// lab.js: DS Lab tabs, the live operation log, and polling /api/ds/snapshot.
// Drawings live in trees.js (heap, trie, AVL) and lists.js (queues, candidates, hash, stack).
const SVG_NS = "http://www.w3.org/2000/svg";
const DS_NAMES = ["MinHeap", "Graph", "Dijkstra", "BFS", "HashTable", "LinkedQueue", "LinkedList", "Trie", "AVLTree", "Stack"];

function svgEl(tag, attrs, parent) {
  const el = document.createElementNS(SVG_NS, tag);
  for (const [k, v] of Object.entries(attrs || {})) el.setAttribute(k, v);
  if (parent) parent.appendChild(el);
  return el;
}

const Lab = {
  tab: "log",
  render: {},
  lastSeq: 0,
  filter: "",
  snapTimer: null,
  loading: false,

  init() {
    document.querySelectorAll("[data-lab]").forEach((t) => t.addEventListener("click", () => this.show(t.dataset.lab)));
    const sel = document.getElementById("logFilter");
    sel.innerHTML += DS_NAMES.map((d) => `<option value="${d}">${d}</option>`).join("");
    sel.addEventListener("change", () => { this.filter = sel.value; this.applyFilter(); });
    document.getElementById("logClear").addEventListener("click", () => {
      document.getElementById("logList").innerHTML = '<p class="empty">Cleared. New operations will appear here.</p>';
    });
    document.getElementById("hashTable").addEventListener("change", () => this.refresh());
    document.getElementById("triePrefix").addEventListener("input", () => this.refresh());
    this.pollLog();
    setInterval(() => this.pollLog(), 1000);
  },

  show(name) {
    this.tab = name;
    document.querySelectorAll("[data-lab]").forEach((t) => t.classList.toggle("active", t.dataset.lab === name));
    document.querySelectorAll("[data-lab-body]").forEach((b) => (b.hidden = b.dataset.labBody !== name));
    clearInterval(this.snapTimer);
    if (name === "dryrun") { DryRun.open(); return; }
    if (name !== "log") {
      this.refresh();
      this.snapTimer = setInterval(() => this.refresh(), 1000);
    }
  },

  async refresh() {
    if (this.loading || this.tab === "log" || this.tab === "dryrun") return;
    this.loading = true;
    try {
      const table = document.getElementById("hashTable").value;
      const prefix = document.getElementById("triePrefix").value;
      const snap = await API.get(`/api/ds/snapshot?table=${table}&prefix=${encodeURIComponent(prefix.slice(0, 40))}`);
      if (this.render[this.tab]) this.render[this.tab](snap);
    } catch (e) {
      /* the banner shows when the server is down */
    } finally {
      this.loading = false;
    }
  },

  async pollLog() {
    let data;
    try {
      data = await API.get("/api/lab/trace?after=" + this.lastSeq);
    } catch (e) {
      return;
    }
    if (!data.entries.length) return;
    this.lastSeq = data.lastSeq;
    const list = document.getElementById("logList");
    const empty = list.querySelector(".empty");
    if (empty) list.innerHTML = "";
    const frag = document.createDocumentFragment();
    for (let i = data.entries.length - 1; i >= 0; i--) {
      const e = data.entries[i];
      const row = document.createElement("div");
      row.className = "log-row fresh";
      row.dataset.ds = e.ds;
      row.hidden = !!this.filter && !e.ds.split("+").includes(this.filter);
      row.innerHTML = `<span class="src">${UI.escape(e.source)}</span><span class="ds-tag" data-ds="${UI.escape(e.ds)}">${UI.escape(e.ds)}</span>
        <b class="small">${UI.escape(e.op)}</b><span class="mono">${UI.escape(e.complexity)}</span><span>${UI.escape(e.detail)}</span>`;
      frag.appendChild(row);
    }
    list.prepend(frag);
    while (list.children.length > 300) list.lastElementChild.remove();
  },

  applyFilter() {
    document.querySelectorAll("#logList .log-row").forEach((r) => (r.hidden = !!this.filter && !r.dataset.ds.split("+").includes(this.filter)));
  },
};

document.addEventListener("DOMContentLoaded", () => Lab.init());
