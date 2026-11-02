// leaderboard.js: top 10 drivers by rating (in-order walk of the AVL tree)
Admin.sections.leaderboard = {
  async open() {
    const box = document.getElementById("leaderTable");
    if (!box.innerHTML) box.innerHTML = '<div class="p-4">' + UI.skeleton(5) + "</div>";
    try {
      const data = await API.get("/api/admin/leaderboard");
      box.innerHTML = data.top.length ? `<table class="list"><thead><tr><th>Rank</th><th>Driver</th><th>Vehicle</th><th>Rating</th><th>Ratings</th><th>Trips</th></tr></thead><tbody>${
        data.top.map((d) => `<tr><td><span class="w-8 h-8 rounded-full grid place-items-center font-bold text-sm ${d.rank === 1 ? "bg-brand text-brand-fg" : d.rank <= 3 ? "bg-night text-white" : "bg-surface-2 text-muted"}">${d.rank}</span></td><td><b>${UI.escape(d.name)}</b></td><td>${d.type} · ${UI.escape(d.plate)}</td>
          <td><span class="text-amber-400">★</span> <b>${d.rating.toFixed(2)}</b></td><td>${d.ratingCount}</td><td>${d.trips}</td></tr>`).join("")
      }</tbody></table>` : '<div class="flex flex-col items-center gap-2 py-14 text-faint"><i data-lucide="trophy" class="w-8 h-8"></i>No driver has been rated yet.</div>';
      UI.icons(box);
    } catch (e) {
      UI.error(e, "Could not load the leaderboard");
    }
  },
};
