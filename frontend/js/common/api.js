// api.js: session per tab, every fetch to the backend, toasts and small helpers shared by all pages

// sessionStorage is per tab, so rider, driver and admin can be open in three tabs at once
const Session = {
  key(role) { return "kc.token." + role; },
  get(role) { try { return sessionStorage.getItem(this.key(role)); } catch (e) { return null; } },
  set(role, token) { try { sessionStorage.setItem(this.key(role), token); } catch (e) { /* private mode */ } },
  clear(role) { try { sessionStorage.removeItem(this.key(role)); } catch (e) { /* private mode */ } },
};

class ApiError extends Error {
  constructor(message, code, status) {
    super(message);
    this.code = code;
    this.status = status;
  }
}

const API = {
  role: null,              // which session token to send
  onLoggedOut: null,       // page callback when the server says the session is gone
  serverDown: false,

  async request(method, path, body) {
    const headers = { "Content-Type": "application/json" };
    const token = this.role ? Session.get(this.role) : null;
    if (token) headers.Authorization = "Bearer " + token;
    let res;
    try {
      res = await fetch(path, { method, headers, body: body === undefined ? undefined : JSON.stringify(body) });
    } catch (e) {
      this.setServerDown(true);
      throw new ApiError("Server not running", "NETWORK", 0);
    }
    this.setServerDown(false);
    let json = null;
    try { json = await res.json(); } catch (e) { throw new ApiError("Bad response from server", "BAD_RESPONSE", res.status); }
    if (!json.ok) {
      if (res.status === 401 && this.role) {
        Session.clear(this.role);
        if (this.onLoggedOut) this.onLoggedOut(json.error);
      }
      throw new ApiError(json.error || "Request failed", json.code, res.status);
    }
    return json.data;
  },

  get(path) { return this.request("GET", path); },
  post(path, body) { return this.request("POST", path, body || {}); },

  setServerDown(down) {
    if (down === this.serverDown) return;
    this.serverDown = down;
    let banner = document.getElementById("serverBanner");
    if (!banner) {
      banner = document.createElement("div");
      banner.id = "serverBanner";
      banner.className = "banner";
      banner.innerHTML = 'Server not running. Start it with build.bat run <button class="btn">Retry</button>';
      banner.querySelector("button").addEventListener("click", () => location.reload());
      document.body.appendChild(banner);
    }
    banner.hidden = !down;
  },
};

const UI = {
  toast(title, text = "", kind = "info", ms = 3500) {
    let box = document.querySelector(".toasts");
    if (!box) {
      box = document.createElement("div");
      box.className = "toasts";
      document.body.appendChild(box);
    }
    const el = document.createElement("div");
    el.className = "toast " + kind;
    el.innerHTML = `<b>${UI.escape(title)}</b>${text ? UI.escape(text) : ""}`;
    box.appendChild(el);
    setTimeout(() => el.remove(), ms);
  },

  error(e, title = "Something went wrong") {
    if (e && e.code === "NETWORK") return;   // the banner already says it
    UI.toast(title, e && e.message ? e.message : String(e), "error", 5000);
  },

  // runs an async action with the button disabled and a spinner on it
  async busy(button, action) {
    if (button) { button.disabled = true; button.classList.add("busy"); }
    try { return await action(); }
    finally { if (button) { button.disabled = false; button.classList.remove("busy"); } }
  },

  escape(text) {
    return String(text).replace(/[&<>"']/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  },

  money(rs) { return "Rs " + Math.round(rs).toLocaleString(); },
  rating(r, count) { return count === 0 || r === 0 ? "New" : "★ " + Number(r).toFixed(2); },
  status(s) { return s.replace(/_/g, " ").toLowerCase().replace(/^./, (c) => c.toUpperCase()); },

  date(epoch) {
    if (!epoch) return "–";
    return new Date(epoch * 1000).toLocaleString([], { day: "numeric", month: "short", hour: "2-digit", minute: "2-digit" });
  },

  duration(seconds) {
    const s = Math.max(0, Math.round(seconds));
    return s < 60 ? s + " s" : Math.floor(s / 60) + " min " + (s % 60) + " s";
  },

  show(id, visible) { document.getElementById(id).hidden = !visible; },
};

// light by default; the choice is remembered in localStorage (a per-viewer convenience)
const Theme = {
  init() {
    let saved = null;
    try { saved = localStorage.getItem("kc.theme"); } catch (e) { /* ignore */ }
    if (saved === "dark") document.documentElement.dataset.theme = "dark";
    const btn = document.getElementById("themeBtn");
    if (btn) btn.addEventListener("click", () => this.toggle());
  },
  toggle() {
    const dark = document.documentElement.dataset.theme !== "dark";
    if (dark) document.documentElement.dataset.theme = "dark";
    else delete document.documentElement.dataset.theme;
    try { localStorage.setItem("kc.theme", dark ? "dark" : "light"); } catch (e) { /* ignore */ }
  },
};

document.addEventListener("DOMContentLoaded", () => Theme.init());
