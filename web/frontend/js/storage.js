// Small values remembered in this browser.
export const stored = (key, fallback) => { try { return JSON.parse(localStorage.getItem(key)) ?? fallback; } catch { return fallback; } };
export const store = (key, value) => { try { localStorage.setItem(key, JSON.stringify(value)); } catch { /* private mode: just not remembered */ } };
