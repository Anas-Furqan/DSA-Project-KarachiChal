// areasearch.js: area input with Trie autocomplete (GET /api/search), keyboard friendly
class AreaSearch {
  constructor(input, onPick) {
    this.input = input;
    this.onPick = onPick;
    this.items = [];
    this.active = -1;
    this.seq = 0;
    this.timer = null;
    this.selectedId = null;

    this.list = document.createElement("ul");
    this.list.className = "suggestions";
    input.parentElement.classList.add("search-wrap");
    input.parentElement.appendChild(this.list);
    input.setAttribute("autocomplete", "off");

    input.addEventListener("input", () => {
      this.selectedId = null;
      input.classList.remove("invalid");
      clearTimeout(this.timer);
      this.timer = setTimeout(() => this.search(), 80);
    });
    input.addEventListener("keydown", (e) => this.onKey(e));
    input.addEventListener("blur", () => setTimeout(() => this.close(), 150));
    this.list.addEventListener("mousedown", (e) => {
      const li = e.target.closest("li[data-i]");
      if (li) { e.preventDefault(); this.pick(Number(li.dataset.i)); }
    });
  }

  async search() {
    const q = this.input.value.trim();
    const mySeq = ++this.seq;
    if (!q) { this.close(); return; }
    try {
      const data = await API.get("/api/search?q=" + encodeURIComponent(q));
      if (mySeq !== this.seq) return;   // a newer keystroke already answered
      this.items = data.suggestions;
      this.active = this.items.length ? 0 : -1;
      this.render();
    } catch (e) {
      this.close();
    }
  }

  render() {
    this.list.innerHTML = this.items.length
      ? this.items.map((s, i) => `<li data-i="${i}" class="${i === this.active ? "active" : ""}">${UI.escape(s.name)}</li>`).join("")
      : '<li class="none">No matching area</li>';
    this.list.classList.add("open");
  }

  onKey(e) {
    const open = this.list.classList.contains("open") && this.items.length;
    if (e.key === "ArrowDown" && open) { e.preventDefault(); this.move(1); }
    else if (e.key === "ArrowUp" && open) { e.preventDefault(); this.move(-1); }
    else if (e.key === "Enter" && open && this.active >= 0) { e.preventDefault(); this.pick(this.active); }
    else if (e.key === "Escape") this.close();
  }

  move(step) {
    this.active = (this.active + step + this.items.length) % this.items.length;
    this.list.querySelectorAll("li").forEach((li, i) => li.classList.toggle("active", i === this.active));
  }

  pick(i) {
    const s = this.items[i];
    if (!s) return;
    clearTimeout(this.timer);
    this.seq++;
    this.set(s.id, s.name);
    this.close();
    if (this.onPick) this.onPick(s.id);
  }

  set(id, name) {
    this.selectedId = id;
    this.input.value = name;
    this.input.classList.remove("invalid");
  }

  close() { this.list.classList.remove("open"); }
}
