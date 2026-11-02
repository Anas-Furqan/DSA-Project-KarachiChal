// modal.js: one dialog helper for forms, details and confirmations
const Modal = {
  // onOk gets the dialog and returns true to close it; without onOk the dialog only has a Close button
  open({ title, body, okLabel = "Save", danger = false, wide = false, onOk = null }) {
    const dialog = document.createElement("dialog");
    dialog.className = "modal" + (wide ? " wide" : "");
    dialog.innerHTML = `<form method="dialog" class="flex flex-col gap-4" novalidate>
        <div class="row"><h3 class="grow text-xl">${UI.escape(title)}</h3><button class="btn ghost icon-btn -mr-2" type="button" data-close aria-label="Close"><i data-lucide="x"></i></button></div>
        <div>${body}</div>
        <div class="row pt-2">
          <button class="btn grow" type="button" data-close>${onOk ? "Cancel" : "Close"}</button>
          ${onOk ? `<button class="btn ${danger ? "danger" : "primary"} grow" value="ok" type="submit">${UI.escape(okLabel)}</button>` : ""}
        </div>
      </form>`;
    document.body.appendChild(dialog);
    UI.icons(dialog);
    dialog.querySelectorAll("[data-close]").forEach((b) => b.addEventListener("click", () => dialog.close()));
    const form = dialog.querySelector("form");
    form.addEventListener("submit", async (e) => {
      e.preventDefault();
      if (!onOk) return;
      const ok = await UI.busy(form.querySelector("[value=ok]"), () => onOk(dialog));
      if (ok) dialog.close();
    });
    dialog.addEventListener("close", () => dialog.remove());
    dialog.showModal();
    return dialog;
  },

  confirm(title, text, okLabel = "Confirm", danger = true) {
    return new Promise((resolve) => {
      let answer = false;
      const dialog = this.open({
        title, okLabel, danger,
        body: `<p class="muted">${UI.escape(text)}</p>`,
        onOk: async () => { answer = true; return true; },
      });
      dialog.addEventListener("close", () => resolve(answer));
    });
  },

  // asks for a short text such as a reject reason; resolves with the text or null
  ask(title, label, okLabel, suggestions = []) {
    return new Promise((resolve) => {
      let answer = null;
      const dialog = this.open({
        title, okLabel, danger: true,
        body: `<div class="field"><label for="askText">${UI.escape(label)}</label>
            <input class="input" id="askText" maxlength="120" list="askList"></div>
            <datalist id="askList">${suggestions.map((s) => `<option value="${UI.escape(s)}">`).join("")}</datalist>`,
        onOk: async (d) => {
          const text = d.querySelector("#askText").value.trim();
          if (!text) { d.querySelector("#askText").classList.add("invalid"); return false; }
          answer = text;
          return true;
        },
      });
      dialog.addEventListener("close", () => resolve(answer));
      dialog.querySelector("#askText").focus();
    });
  },

  // reads every named input of the dialog into an object
  values(dialog) {
    const out = {};
    dialog.querySelectorAll("[name]").forEach((el) => { out[el.name] = el.value.trim(); });
    return out;
  },
};

// small pager under a table: "Page 2 of 5" with previous / next
function pagerHtml(data) {
  if (data.pages <= 1) return `<p class="pager muted small">${data.total} total</p>`;
  return `<div class="pager">
      <span class="muted small grow">${data.total} total · page ${data.page} of ${data.pages}</span>
      <button class="btn" data-page="${data.page - 1}" ${data.page <= 1 ? "disabled" : ""}>Previous</button>
      <button class="btn" data-page="${data.page + 1}" ${data.page >= data.pages ? "disabled" : ""}>Next</button>
    </div>`;
}
