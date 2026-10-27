// lists.js: queues, candidate heaps, hash table buckets and the undo stack

Lab.render.queues = function (snap) {
  const waiting = snap.queues.waiting;
  document.getElementById("waitingQueue").innerHTML = waiting.length
    ? waiting.map((r, i) => `<div class="q-card"><div class="end-label">${i === 0 ? "front" : i === waiting.length - 1 ? "rear" : "#" + (i + 1)}</div>
        <b>Ride #${r.id} · ${r.type}</b><div>${UI.escape(r.pickupName)} → ${UI.escape(r.dropName)}</div>
        <div class="muted small">${UI.escape(r.riderName)} · waited ${UI.duration(r.waitedSeconds)}${r.searching ? " · offer out" : ""}</div></div>`).join("")
    : '<p class="empty">No ride is waiting. When every driver of a type is busy, rides line up here.</p>';
  const approvals = snap.queues.approvals;
  document.getElementById("approvalQueue").innerHTML = approvals.length
    ? approvals.map((d, i) => `<div class="q-card"><div class="end-label">${i === 0 ? "front" : i === approvals.length - 1 ? "rear" : "#" + (i + 1)}</div>
        <b>${UI.escape(d.name)}</b><div class="muted small">${d.type} · ${UI.escape(d.plate)}</div></div>`).join("")
    : '<p class="empty">No driver is waiting for approval.</p>';
};

Lab.render.candidates = function (snap) {
  const box = document.getElementById("candidateList");
  box.innerHTML = snap.candidates.length
    ? snap.candidates.map((c) => {
      const sorted = [...c.items].sort((a, b) => a.distanceKm - b.distanceKm);
      return `<div class="card flat cand"><div class="row"><b class="grow">Ride #${c.rideId}</b>
          <span class="badge amber">offer ${c.offersMade} with ${UI.escape(c.offeredTo || "nobody")}</span></div>
        <p class="muted small" style="margin-top:6px">Still in the heap (sorted for reading, next one first):</p>
        <div class="cand-items">${sorted.length ? sorted.map((i) =>
          `<span class="${i.available ? "" : "gone"}" title="${i.available ? "free" : "no longer free: skipped when popped"}">${UI.escape(i.name)} · ${i.distanceKm.toFixed(1)} km</span>`).join("")
          : '<span class="muted">empty: if this driver says no, the ride joins the waiting queue</span>'}</div></div>`;
    }).join("")
    : '<p class="empty">No ride is looking for a driver right now. Book a ride and keep this tab open.</p>';
};

Lab.render.hash = function (snap) {
  const h = snap.hash;
  document.getElementById("hashStats").innerHTML = `
    <div><b>${h.size}</b><span>entries</span></div>
    <div><b>${h.buckets}</b><span>buckets</span></div>
    <div><b>${h.loadFactor.toFixed(2)}</b><span>load factor (max 0.75)</span></div>
    <div><b>${h.rehashCount}</b><span>rehashes</span></div>`;
  const rows = h.chains.map((chain, b) => `<div class="bucket"><span class="idx">${b}</span><span class="slot ${chain.length ? "used" : ""}"></span>${
    chain.map((k) => `<span class="key mono">${UI.escape(k)}</span>`).join('<span class="arrow">→</span>')}</div>`).join("");
  const more = h.buckets > h.shownBuckets ? `<p class="muted small">Showing ${h.shownBuckets} of ${h.buckets} buckets.</p>` : "";
  document.getElementById("hashViz").innerHTML = (h.size ? "" : '<p class="empty">This table is empty.</p>') + rows + more +
    `<p class="muted small">Longest chain: ${h.longestChain}</p>`;
};

Lab.render.stack = function (snap) {
  const s = snap.stack;
  document.getElementById("stackStat").textContent = s.size + (s.size === 1 ? " change" : " changes");
  const state = (traffic, blocked) => (blocked ? "blocked" : traffic + "x traffic");
  document.getElementById("stackViz").innerHTML = s.items.length
    ? s.items.map((c, i) => `<div class="stack-item">${i === 0 ? '<span class="badge green">top</span> ' : ""}<b>${UI.escape(c.road)}</b>
        <div class="muted small">${state(c.oldTraffic, c.oldBlocked)} → ${state(c.newTraffic, c.newBlocked)} · undo restores ${state(c.oldTraffic, c.oldBlocked)}</div></div>`).join("")
    : '<p class="empty">The stack is empty. Change a road in the admin page to push a change.</p>';
};
