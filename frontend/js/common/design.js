// design.js: the one design system for every page (Tailwind play CDN config).
// Colors come from CSS variables in css/app.css, so dark mode only swaps the variables.
// Component classes keep the short names the page scripts render: btn, card, input, badge, ...
const tokenColor = (name) => `rgb(var(--${name}) / <alpha-value>)`;

tailwind.config = {
  darkMode: "class",
  theme: {
    extend: {
      colors: {
        brand: tokenColor("brand"),
        "brand-ink": tokenColor("brand-ink"),
        "brand-fg": tokenColor("brand-fg"),
        "brand-soft": tokenColor("brand-soft"),
        night: tokenColor("night"),
        bg: tokenColor("bg"),
        surface: tokenColor("surface"),
        "surface-2": tokenColor("surface-2"),
        line: tokenColor("line"),
        ink: tokenColor("ink"),
        muted: tokenColor("muted"),
        faint: tokenColor("faint"),
        ok: tokenColor("ok"),
        "ok-soft": tokenColor("ok-soft"),
        warn: tokenColor("warn"),
        "warn-soft": tokenColor("warn-soft"),
        danger: tokenColor("danger"),
        "danger-soft": tokenColor("danger-soft"),
        info: tokenColor("info"),
        "info-soft": tokenColor("info-soft"),
      },
      fontFamily: { sans: ['"Plus Jakarta Sans"', "system-ui", "-apple-system", "Segoe UI", "sans-serif"] },
      borderRadius: { xl: "14px", "2xl": "20px", "3xl": "28px" },
      boxShadow: {
        soft: "0 1px 2px rgb(0 0 0 / 0.04), 0 8px 24px rgb(0 0 0 / 0.06)",
        lift: "0 2px 4px rgb(0 0 0 / 0.06), 0 18px 48px rgb(0 0 0 / 0.14)",
      },
      keyframes: {
        rise: { "0%": { opacity: "0", transform: "translateY(8px)" }, "100%": { opacity: "1", transform: "none" } },
        slidein: { "0%": { opacity: "0", transform: "translateX(-12px)" }, "100%": { opacity: "1", transform: "none" } },
        shimmer: { "0%": { backgroundPosition: "-400px 0" }, "100%": { backgroundPosition: "400px 0" } },
        ping2: { "0%": { transform: "scale(0.6)", opacity: "0.9" }, "100%": { transform: "scale(1.6)", opacity: "0" } },
      },
      animation: {
        rise: "rise 280ms cubic-bezier(.2,.7,.2,1)",
        slidein: "slidein 320ms cubic-bezier(.2,.7,.2,1)",
        shimmer: "shimmer 1.2s linear infinite",
        ping2: "ping2 1.6s cubic-bezier(.2,.7,.2,1) infinite",
      },
    },
  },
  plugins: [
    function ({ addComponents, addBase }) {
      addBase({
        body: { "@apply bg-bg text-ink font-sans antialiased text-[15px] leading-normal": {} },
        "h1, h2, h3, h4": { "@apply font-bold tracking-tight": {} },
        "[hidden]": { display: "none !important" },
      });
      addComponents({
        ".card": { "@apply bg-surface border border-line rounded-2xl shadow-soft p-6": {} },
        ".card.flat": { "@apply shadow-none": {} },

        ".btn": {
          "@apply relative inline-flex items-center justify-center gap-2 px-4 py-2.5 rounded-xl border border-line bg-surface font-semibold text-sm text-ink select-none cursor-pointer transition duration-150 hover:bg-surface-2 active:translate-y-px disabled:opacity-50 disabled:cursor-not-allowed disabled:active:translate-y-0 focus-visible:outline-none focus-visible:ring-4 focus-visible:ring-brand/40": {},
          "& svg": { "@apply w-4 h-4 shrink-0": {} },
        },
        ".btn.primary": { "@apply bg-brand border-brand text-brand-fg hover:brightness-95": {} },
        ".btn.dark": { "@apply bg-night border-night text-white hover:opacity-90": {} },
        ".btn.danger": { "@apply bg-danger-soft border-transparent text-danger hover:brightness-95": {} },
        ".btn.ghost": { "@apply bg-transparent border-transparent hover:bg-surface-2": {} },
        ".btn.block": { "@apply flex w-full": {} },
        ".btn.big": { "@apply py-4 text-base rounded-2xl": {} },
        ".btn.icon-btn": { "@apply w-10 h-10 p-0 rounded-xl": {} },
        ".btn.busy": { "@apply text-transparent pointer-events-none": {} },
        ".btn.busy::after": {
          content: '""',
          "@apply absolute w-4 h-4 rounded-full border-2 border-muted border-t-transparent animate-spin": {},
        },

        ".field": { "@apply flex flex-col gap-1.5": {} },
        ".field > label, .label": { "@apply text-xs font-semibold uppercase tracking-wide text-muted": {} },
        ".input": {
          "@apply w-full px-3.5 py-3 rounded-xl border border-line bg-surface text-ink placeholder:text-faint outline-none transition focus:border-ink/40 focus:ring-4 focus:ring-brand/30": {},
        },
        ".input.invalid": { "@apply border-danger ring-4 ring-danger/15": {} },
        ".hint": { "@apply text-xs text-faint": {} },
        ".muted": { "@apply text-muted": {} },
        ".small": { "@apply text-[13px]": {} },
        ".row": { "@apply flex items-center gap-3": {} },
        ".row.wrap": { "@apply flex-wrap": {} },
        ".stack": { "@apply flex flex-col gap-4": {} },
        ".grow": { "@apply flex-1 min-w-0": {} },

        ".badge": { "@apply inline-flex items-center gap-1 px-2.5 py-0.5 rounded-full text-xs font-semibold bg-surface-2 text-muted whitespace-nowrap": {} },
        ".badge.green": { "@apply bg-ok-soft text-ok": {} },
        ".badge.amber": { "@apply bg-warn-soft text-warn": {} },
        ".badge.red": { "@apply bg-danger-soft text-danger": {} },
        ".badge.blue": { "@apply bg-info-soft text-info": {} },
        ".badge.lime": { "@apply bg-brand text-brand-fg": {} },

        ".tabs": { "@apply flex gap-1 p-1 rounded-xl bg-surface-2": {} },
        ".tab": { "@apply flex-1 px-3 py-2 rounded-lg text-sm font-semibold text-muted transition hover:text-ink": {} },
        ".tab.active": { "@apply bg-surface text-ink shadow-soft": {} },

        ".choices": { "@apply grid grid-cols-3 gap-2.5": {} },
        ".choice": {
          "@apply flex flex-col items-center gap-1 px-2 py-3 rounded-2xl border-2 border-line bg-surface cursor-pointer transition hover:border-faint disabled:opacity-40 disabled:cursor-not-allowed disabled:hover:border-line": {},
          "& b": { "@apply text-sm": {} },
          "& span": { "@apply text-xs text-muted": {} },
          "& svg": { "@apply w-6 h-6": {} },
        },
        ".choice.active": { "@apply border-ink bg-brand-soft": {} },

        "table.list": { "@apply w-full border-collapse text-sm": {} },
        "table.list th": { "@apply text-left text-xs font-semibold uppercase tracking-wide text-faint px-3 py-2.5 border-b border-line whitespace-nowrap": {} },
        "table.list td": { "@apply px-3 py-3 border-b border-line align-middle whitespace-nowrap": {} },
        "table.list tbody tr": { "@apply transition-colors hover:bg-surface-2/60": {} },
        "table.list tr:last-child td": { "@apply border-b-0": {} },
        ".empty": { "@apply text-center text-sm text-faint px-2 py-8": {} },
        ".skeleton": {
          "@apply rounded-lg animate-shimmer": {},
          backgroundImage: "linear-gradient(90deg, rgb(var(--surface-2)) 0px, rgb(var(--line)) 120px, rgb(var(--surface-2)) 240px)",
          backgroundSize: "800px 100%",
        },
        ".kv": { "@apply grid grid-cols-[auto_1fr] gap-x-4 gap-y-1.5 text-sm": {} },
        ".kv dt": { "@apply text-muted": {} },
        ".kv dd": { "@apply m-0 text-right font-semibold": {} },
        ".facts": { "@apply grid grid-cols-[max-content_1fr] gap-x-5 gap-y-1.5 my-3 text-sm": {} },
        ".facts dt": { "@apply text-muted": {} },
        ".facts dd": { "@apply m-0 font-medium": {} },

        ".avatar": { "@apply w-11 h-11 shrink-0 rounded-full bg-night text-brand grid place-items-center font-bold text-sm": {} },
        ".stars": { "@apply flex justify-center gap-2": {} },
        ".stars button": { "@apply text-[34px] leading-none text-line transition hover:scale-110": {} },
        ".stars button.on": { "@apply text-amber-400": {} },

        ".modal, .reason-dialog": {
          "@apply m-auto border border-line rounded-3xl p-6 bg-surface text-ink shadow-lift w-[min(560px,94vw)] max-h-[90vh] animate-rise": {},
          "&::backdrop": { "@apply bg-black/50 backdrop-blur-[2px]": {} },
        },
        ".modal.wide": { "@apply w-[min(860px,94vw)]": {} },
        ".reason-dialog": { "@apply w-[min(400px,92vw)]": {} },
        ".reason": { "@apply flex items-center gap-3 px-3 py-2.5 rounded-xl border border-line cursor-pointer has-[:checked]:border-ink has-[:checked]:bg-brand-soft": {} },

        ".toasts": { "@apply fixed z-[5000] inset-x-4 top-20 sm:top-auto sm:bottom-20 sm:left-auto flex flex-col gap-2.5 items-stretch sm:items-end pointer-events-none": {} },
        ".toast": {
          "@apply pointer-events-auto flex gap-3 items-start w-full sm:w-[360px] px-4 py-3 rounded-2xl bg-night text-white shadow-lift text-sm animate-rise dark:ring-1 dark:ring-line": {},
          "& b": { "@apply block": {} },
          "& svg": { "@apply w-5 h-5 shrink-0 mt-0.5 text-brand": {} },
        },
        ".toast.error svg": { "@apply text-red-400": {} },
        ".toast.warn svg": { "@apply text-amber-300": {} },
        ".banner": { "@apply fixed z-[6000] inset-x-0 top-0 bg-danger text-white px-4 py-2.5 flex gap-3 items-center justify-center font-semibold text-sm": {} },

        ".suggestions": { "@apply absolute inset-x-0 top-[calc(100%+6px)] z-[2000] m-0 p-1.5 list-none bg-surface border border-line rounded-2xl shadow-lift hidden": {} },
        ".suggestions.open": { "@apply block": {} },
        ".suggestions li": { "@apply flex items-center gap-2 px-3 py-2 rounded-xl cursor-pointer text-sm": {} },
        ".suggestions li.active, .suggestions li:hover": { "@apply bg-brand-soft": {} },
        ".suggestions li.none": { "@apply text-faint cursor-default bg-transparent": {} },
        ".search-wrap": { "@apply relative": {} },

        ".toggle": {
          "@apply relative w-16 h-9 shrink-0 rounded-full bg-line transition cursor-pointer disabled:opacity-50 disabled:cursor-not-allowed": {},
          "& span": { "@apply absolute top-1 left-1 w-7 h-7 rounded-full bg-white shadow transition-transform": {} },
        },
        ".toggle.on": { "@apply bg-brand": {} },
        ".toggle.on span": { "@apply translate-x-7": {} },

        ".pulse": {
          "@apply relative w-3 h-3 shrink-0 rounded-full bg-brand": {},
          "&::after": { content: '""', "@apply absolute -inset-1.5 rounded-full border-2 border-brand animate-ping2": {} },
        },
        ".status-block": { "@apply flex items-center gap-3.5 p-4 rounded-2xl bg-surface-2": {} },
        ".chips": { "@apply flex flex-wrap gap-2": {} },
        ".chips .btn": { "@apply px-3 py-2": {} },
        ".nav": {
          "@apply w-full flex items-center gap-3 px-3 py-2.5 rounded-xl text-sm font-semibold text-muted transition hover:bg-surface-2 hover:text-ink": {},
          "& svg": { "@apply w-[18px] h-[18px]": {} },
        },
        ".nav.active": { "@apply bg-night text-white hover:bg-night hover:text-white": {} },
        ".dark .nav.active": { "@apply bg-brand text-brand-fg hover:bg-brand hover:text-brand-fg": {} },
        ".dark .btn.dark": { "@apply bg-surface-2 border-line text-ink": {} },
        "td.actions": { "@apply text-right whitespace-nowrap": {} },
        "td.actions .btn": { "@apply px-2.5 py-1.5 text-xs rounded-lg": {} },
        ".pager": { "@apply flex items-center gap-2 px-4 py-3 border-t border-line": {} },
        ".form-grid": { "@apply grid grid-cols-1 sm:grid-cols-2 gap-4 mt-2": {} },
        ".tile": { "@apply bg-surface border border-line rounded-2xl p-4 sm:p-5 flex flex-col gap-1": {} },
        ".tile > span": { "@apply text-xs font-semibold uppercase tracking-wide text-faint flex items-center gap-2": {} },
        ".tile > b": { "@apply text-2xl sm:text-3xl font-extrabold tabular-nums": {} },
        ".nav .count:not(:empty)": { "@apply ml-auto bg-brand text-brand-fg rounded-full px-2 text-xs": {} },
      });
    },
  ],
};
