// live.js: server-sent events. The server sends "change" whenever anything changes; the page then re-fetches.
// If the connection drops, the page polls every second until EventSource reconnects by itself.
const Live = {
  source: null,
  fallback: null,
  safety: null,
  busy: false,
  again: false,

  start(role, onChange) {
    this.stop();
    this.role = role;
    this.onChange = onChange;
    const token = Session.get(role);
    if (!token || typeof EventSource === "undefined") {
      this.startFallback();
      return;
    }
    this.source = new EventSource("/api/events?token=" + encodeURIComponent(token));
    this.source.addEventListener("change", () => {
      this.stopFallback();
      this.trigger();
    });
    this.source.onerror = () => this.startFallback();
    this.safety = setInterval(() => this.trigger(), 5000);
  },

  // runs onChange, but never two at the same time
  async trigger() {
    if (this.busy) { this.again = true; return; }
    this.busy = true;
    try { await this.onChange(); } catch (e) { /* the page shows its own errors */ }
    this.busy = false;
    if (this.again) { this.again = false; this.trigger(); }
  },

  startFallback() {
    if (!this.fallback) this.fallback = setInterval(() => this.trigger(), 1000);
  },

  stopFallback() {
    clearInterval(this.fallback);
    this.fallback = null;
  },

  stop() {
    if (this.source) this.source.close();
    this.source = null;
    this.stopFallback();
    clearInterval(this.safety);
  },
};
