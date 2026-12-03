export type Theme = "dark" | "light";

const themeStorageKey = "powerwriter-at-web-theme";
const listeners = new Set<(theme: Theme) => void>();
let currentTheme: Theme = "dark";

function preferredTheme(): Theme {
  try {
    const saved = localStorage.getItem(themeStorageKey);
    if (saved === "dark" || saved === "light") return saved;
    return window.matchMedia?.("(prefers-color-scheme: light)").matches ? "light" : "dark";
  } catch {
    return "dark";
  }
}

function applyTheme(theme: Theme): void {
  currentTheme = theme;
  if (typeof document !== "undefined") {
    document.documentElement.dataset.theme = theme;
    document.documentElement.style.colorScheme = theme;
  }
}

export function initTheme(): Theme {
  const requested = new URLSearchParams(location.search).get("theme");
  const theme = requested === "dark" || requested === "light" ? requested : preferredTheme();
  applyTheme(theme);
  return theme;
}

export function getTheme(): Theme {
  return currentTheme;
}

export function setTheme(theme: Theme): void {
  if (theme === currentTheme) return;
  applyTheme(theme);
  try {
    localStorage.setItem(themeStorageKey, theme);
  } catch {
    /* storage may be unavailable */
  }
  for (const listener of listeners) listener(theme);
}

export function toggleTheme(): void {
  setTheme(currentTheme === "dark" ? "light" : "dark");
}

export function subscribeTheme(listener: (theme: Theme) => void): () => void {
  listeners.add(listener);
  return () => listeners.delete(listener);
}
