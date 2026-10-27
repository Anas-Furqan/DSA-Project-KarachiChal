// trees.js: SVG drawings of the event heap, the trie branch and the AVL tree

// heap array drawn as a binary tree: node i has children 2i+1 and 2i+2
Lab.render.heap = function (snap) {
  const heap = snap.heap;
  const viz = document.getElementById("heapViz");
  document.getElementById("heapStat").textContent = heap.size + " events";
  document.getElementById("heapArray").innerHTML = heap.items.slice(0, 40)
    .map((e, i) => `<span title="${e.type} ride #${e.rideId}">[${i}] ${Math.max(0, e.inSeconds).toFixed(0)} s</span>`).join("");
  if (!heap.items.length) {
    viz.innerHTML = '<p class="empty">No scheduled events. Book a ride: offers, arrivals and trip ends are scheduled here.</p>';
    return;
  }
  const shown = heap.items.slice(0, 15);
  const levels = Math.floor(Math.log2(shown.length)) + 1;
  const width = Math.max(viz.clientWidth - 20, Math.pow(2, levels - 1) * 80);
  const height = levels * 70 + 20;
  const pos = (i) => {
    const level = Math.floor(Math.log2(i + 1));
    const index = i - (Math.pow(2, level) - 1);
    return [(index + 0.5) * width / Math.pow(2, level), 32 + level * 70];
  };
  const short = { OFFER_TIMEOUT: "offer", REACHED_PICKUP: "pick", REACHED_DROP: "drop", DEMO_ACCEPT: "demo" };
  const svg = svgEl("svg", { width, height });
  for (let i = 1; i < shown.length; i++) {
    const [x1, y1] = pos(Math.floor((i - 1) / 2));
    const [x2, y2] = pos(i);
    svgEl("path", { class: "tedge", d: `M${x1},${y1} L${x2},${y2}` }, svg);
  }
  shown.forEach((e, i) => {
    const [x, y] = pos(i);
    const g = svgEl("g", { class: `tnode ${i === 0 ? "root" : ""} ${e.stale ? "stale" : ""}`, transform: `translate(${x},${y})` }, svg);
    svgEl("circle", { r: 30 }, g);
    svgEl("text", { y: -5 }, g).textContent = Math.max(0, e.inSeconds).toFixed(0) + "s";
    svgEl("text", { y: 9, class: "sub" }, g).textContent = short[e.type] + " #" + e.rideId;
    svgEl("title", {}, g).textContent = `[${i}] ${e.type} for ride #${e.rideId}${e.stale ? " (stale)" : ""}`;
  });
  viz.replaceChildren(svg);
};

// root, the typed path with its siblings, then the names below the prefix
Lab.render.trie = function (snap) {
  const t = snap.trie;
  const viz = document.getElementById("trieViz");
  document.getElementById("trieStat").textContent = t.prefix
    ? `"${t.prefix}" matched ${t.matched} of ${t.prefix.length} letters · ${t.words} words, ${t.nodeCount} nodes in the trie`
    : `${t.words} words, ${t.nodeCount} nodes in the trie`;
  if (!t.prefix) {
    viz.innerHTML = '<p class="empty">Type a prefix above (or search in the rider page) to see the walk.</p>';
    return;
  }
  const nodes = t.nodes;
  const children = nodes.map(() => []);
  nodes.forEach((n, i) => { if (n.parent >= 0) children[n.parent].push(i); });
  const pos = new Array(nodes.length);
  let leaf = 0;
  const place = (i) => {
    if (!children[i].length) { pos[i] = [nodes[i].depth, leaf++]; return; }
    children[i].forEach(place);
    const ys = children[i].map((c) => pos[c][1]);
    pos[i] = [nodes[i].depth, (Math.min(...ys) + Math.max(...ys)) / 2];
  };
  place(0);
  const dx = 34, dy = 26, pad = 20;
  const maxDepth = Math.max(...nodes.map((n) => n.depth));
  const width = pad * 2 + maxDepth * dx + 170;
  const height = Math.max(220, pad * 2 + Math.max(leaf - 1, 0) * dy);
  const xy = (i) => [pad + pos[i][0] * dx, pad + pos[i][1] * dy];
  const svg = svgEl("svg", { width, height });
  nodes.forEach((n, i) => {
    if (n.parent < 0) return;
    const [x1, y1] = xy(n.parent);
    const [x2, y2] = xy(i);
    svgEl("path", { class: `tedge ${n.onPath ? "path" : ""}`, d: `M${x1},${y1} C${(x1 + x2) / 2},${y1} ${(x1 + x2) / 2},${y2} ${x2},${y2}` }, svg);
  });
  nodes.forEach((n, i) => {
    const [x, y] = xy(i);
    const g = svgEl("g", { class: `tnode ${n.onPath ? "path" : ""} ${n.isEnd ? "end" : ""}`, transform: `translate(${x},${y})` }, svg);
    svgEl("circle", { r: 10 }, g);
    svgEl("text", {}, g).textContent = i === 0 ? "•" : n.ch === " " ? "␣" : n.ch;
    if (n.isEnd) {
      const label = svgEl("text", { x: 16, class: "sub", "text-anchor": "start" }, g);
      label.style.textAnchor = "start";
      label.textContent = n.word;
    }
  });
  viz.replaceChildren(svg);
};

// in-order index gives x, depth gives y; nodes are keyed by driver id so rotations slide
Lab.render.avl = function (snap) {
  const avl = snap.avl;
  const viz = document.getElementById("avlViz");
  const c = avl.rotationCounts;
  document.getElementById("avlStat").textContent = `${avl.size} rated drivers · height ${avl.height} · LL ${c.LL} RR ${c.RR} LR ${c.LR} RL ${c.RL}`;
  document.getElementById("avlRotations").innerHTML = avl.lastRotations.length
    ? avl.lastRotations.map((r) => `<span class="badge blue">↻ ${UI.escape(r)}</span>`).join(" ")
    : '<span class="muted small">The last rating needed no rotation.</span>';
  const nodes = avl.nodes;
  if (!nodes.length) {
    viz.innerHTML = '<p class="empty">No driver has been rated yet. Rate a ride in the rider page.</p>';
    return;
  }
  const pos = new Map();
  let order = 0;
  const walk = (i, depth) => {
    if (i < 0) return;
    walk(nodes[i].left, depth + 1);
    pos.set(i, [order++, depth]);
    walk(nodes[i].right, depth + 1);
  };
  walk(0, 0);
  const dx = 64, dy = 62, pad = 34;
  const width = Math.max(viz.clientWidth - 20, pad * 2 + (order - 1) * dx);
  const offset = (width - (pad * 2 + (order - 1) * dx)) / 2;
  const height = pad * 2 + (avl.height - 1) * dy;
  const xy = (i) => [offset + pad + pos.get(i)[0] * dx, pad + pos.get(i)[1] * dy];

  let svg = viz.querySelector("svg");
  if (!svg) {
    viz.innerHTML = "";
    svg = svgEl("svg", {}, viz);
    svgEl("g", { class: "edges" }, svg);
    svgEl("g", { class: "nodes" }, svg);
  }
  svg.setAttribute("width", width);
  svg.setAttribute("height", height);
  const edges = svg.querySelector(".edges");
  const layer = svg.querySelector(".nodes");
  edges.innerHTML = "";
  const seen = new Set();
  nodes.forEach((n, i) => {
    const [x, y] = xy(i);
    seen.add(String(n.id));
    for (const child of [n.left, n.right]) {
      if (child < 0) continue;
      const [cx, cy] = xy(child);
      svgEl("path", { class: "tedge", d: `M${x},${y} L${cx},${cy}` }, edges);
    }
    let g = layer.querySelector(`g[data-id="${n.id}"]`);
    if (!g) {
      g = svgEl("g", { "data-id": n.id }, layer);
      svgEl("circle", { r: 24 }, g);
      svgEl("text", { y: -6 }, g);
      svgEl("text", { y: 8, class: "sub" }, g);
      svgEl("title", {}, g);
    }
    g.setAttribute("class", `tnode ${i === 0 ? "root" : ""} ${Math.abs(n.balance) > 1 ? "bad" : ""}`);
    g.style.transform = `translate(${x}px, ${y}px)`;
    const texts = g.querySelectorAll("text");
    texts[0].textContent = n.rating.toFixed(2);
    texts[1].textContent = `bf ${n.balance > 0 ? "+" : ""}${n.balance}`;
    g.querySelector("title").textContent = `${n.name} (#${n.id}), height ${n.height}`;
  });
  layer.querySelectorAll("g[data-id]").forEach((g) => { if (!seen.has(g.dataset.id)) g.remove(); });
};
