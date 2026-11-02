// leaderboard.js: top 10 drivers by rating (in-order walk of the AVL tree)
Admin.sections.leaderboard = {
  async open() {
    const box = document.getElementById("leaderTable");
    try {
      const data = await API.get("/api/admin/leaderboard");
      box.innerHTML = data.top.length ? `<table class="list"><thead><tr><th>Rank</th><th>Driver</th><th>Vehicle</th><th>Rating</th><th>Ratings</th><th>Trips</th></tr></thead><tbody>${
        data.top.map((d) => `<tr><td>${d.rank}</td><td><b>${UI.escape(d.name)}</b></td><td>${d.type} · ${UI.escape(d.plate)}</td>
          <td>★ ${d.rating.toFixed(2)}</td><td>${d.ratingCount}</td><td>${d.trips}</td></tr>`).join("")
      }</tbody></table>` : '<p class="empty">No driver has been rated yet.</p>';
    } catch (e) {
      UI.error(e, "Could not load the leaderboard");
    }
  },
};
