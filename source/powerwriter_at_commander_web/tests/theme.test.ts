import { beforeEach, describe, expect, it, vi } from "vitest";
import { getTheme, initTheme, setTheme, subscribeTheme, toggleTheme } from "../src/theme";

const storageKey = "powerwriter-at-web-theme";

describe("theme selection", () => {
  beforeEach(() => {
    localStorage.clear();
    window.history.replaceState({}, "", "/");
    setTheme("dark");
  });

  it("uses the URL theme parameter", () => {
    window.history.replaceState({}, "", "/?theme=light");
    expect(initTheme()).toBe("light");
    expect(getTheme()).toBe("light");
    expect(document.documentElement.dataset.theme).toBe("light");
    expect(document.documentElement.style.colorScheme).toBe("light");
  });

  it("prefers the saved theme when the URL has no override", () => {
    localStorage.setItem(storageKey, "light");
    expect(initTheme()).toBe("light");
  });

  it("prefers a URL override over the saved theme", () => {
    localStorage.setItem(storageKey, "dark");
    window.history.replaceState({}, "", "/?theme=light");
    expect(initTheme()).toBe("light");
  });

  it("toggles the theme, persists it, and notifies listeners", () => {
    setTheme("dark");
    const listener = vi.fn();
    const unsubscribe = subscribeTheme(listener);
    toggleTheme();
    expect(getTheme()).toBe("light");
    expect(document.documentElement.dataset.theme).toBe("light");
    expect(localStorage.getItem(storageKey)).toBe("light");
    expect(listener).toHaveBeenCalledWith("light");
    unsubscribe();
    toggleTheme();
    expect(listener).toHaveBeenCalledTimes(1);
  });
});
