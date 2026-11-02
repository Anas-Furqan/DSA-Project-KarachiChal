// reasons.js: small dialog that asks why a ride is being cancelled; resolves with the reason or null
const Reasons = {
  rider: ["Driver is taking too long", "Changed my mind", "Booked by mistake", "Found another ride"],
  driver: ["Rider is not at the pickup", "Pickup is too far", "Car problem", "Rider asked me to cancel"],

  ask(title, reasons) {
    return new Promise((resolve) => {
      const dialog = document.createElement("dialog");
      dialog.className = "reason-dialog";
      dialog.innerHTML = `<form method="dialog" class="stack">
          <h3>${UI.escape(title)}</h3>
          ${reasons.map((r, i) => `<label class="reason"><input type="radio" name="reason" value="${UI.escape(r)}" ${i === 0 ? "checked" : ""}> ${UI.escape(r)}</label>`).join("")}
          <div class="row"><button class="btn grow" value="">Keep ride</button><button class="btn danger grow" value="ok">Cancel ride</button></div>
        </form>`;
      document.body.appendChild(dialog);
      dialog.addEventListener("close", () => {
        const picked = dialog.querySelector("input[name=reason]:checked");
        resolve(dialog.returnValue === "ok" && picked ? picked.value : null);
        dialog.remove();
      });
      dialog.showModal();
    });
  },
};
