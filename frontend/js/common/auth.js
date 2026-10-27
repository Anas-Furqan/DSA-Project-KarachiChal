// auth.js: login / logout for one role per tab, and the "who am I" check on page load
const Auth = {
  role: null,
  user: null,
  onReady: null,

  // shows the login view or calls onReady(user) when this tab already has a session
  async start(role, onReady) {
    this.role = role;
    this.onReady = onReady;
    API.role = role;
    API.onLoggedOut = (message) => this.showLogin(message);
    this.wireLoginForm();
    document.getElementById("logoutBtn").addEventListener("click", () => this.logout());
    if (!Session.get(role)) { this.showLogin(); return; }
    try {
      const me = await API.get("/api/auth/me");
      if (me.role !== role) throw new Error("wrong role");
      this.enter(me.user);
    } catch (e) {
      Session.clear(role);
      this.showLogin();
    }
  },

  wireLoginForm() {
    const form = document.getElementById("loginForm");
    form.addEventListener("submit", async (e) => {
      e.preventDefault();
      const phone = form.phone.value.trim();
      const password = form.password.value;
      if (!phone || !password) { UI.toast("Enter phone and password", "", "warn"); return; }
      await UI.busy(form.querySelector("button[type=submit]"), async () => {
        try {
          const data = await API.post("/api/auth/login", { phone, password });
          if (data.role !== this.role) {
            UI.toast("Wrong portal", `This is a ${data.role} account. Open the ${data.role} page instead.`, "warn", 5000);
            return;
          }
          Session.set(this.role, data.token);
          form.reset();
          const me = await API.get("/api/auth/me");
          this.enter(me.user);
        } catch (err) {
          UI.error(err, "Login failed");
        }
      });
    });
  },

  enter(user) {
    this.user = user;
    UI.show("authView", false);
    UI.show("appView", true);
    UI.show("logoutBtn", true);
    document.getElementById("whoName").textContent = user.name;
    if (this.onReady) this.onReady(user);
  },

  showLogin(message) {
    UI.show("appView", false);
    UI.show("authView", true);
    UI.show("logoutBtn", false);
    document.getElementById("whoName").textContent = "";
    if (message) UI.toast("Please log in again", message, "warn");
  },

  async logout() {
    try { await API.post("/api/auth/logout"); } catch (e) { /* session may already be gone */ }
    Session.clear(this.role);
    location.reload();
  },

  // switches between the login and register cards
  wireTabs() {
    document.querySelectorAll("[data-auth-tab]").forEach((btn) =>
      btn.addEventListener("click", () => {
        const name = btn.dataset.authTab;
        document.querySelectorAll("[data-auth-tab]").forEach((b) => b.classList.toggle("active", b === btn));
        UI.show("loginForm", name === "login");
        UI.show("registerForm", name === "register");
      }));
  },
};
