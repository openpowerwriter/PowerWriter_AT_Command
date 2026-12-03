import { afterEach, describe, expect, it, vi } from "vitest";
import { detectBrowserSupport } from "../src/browserSupport";

function setNavigator(userAgent: string, serial = true): void {
  const value: Record<string, unknown> = {
    userAgent,
    language: "en-US",
  };
  if (serial) value.serial = {};
  vi.stubGlobal("navigator", value);
}

describe("browser support detection", () => {
  afterEach(() => {
    vi.unstubAllGlobals();
  });

  it("accepts Chromium with Web Serial", () => {
    setNavigator("Mozilla/5.0 Chrome/120.0 Safari/537.36");
    const support = detectBrowserSupport();
    expect(support.isChromium).toBe(true);
    expect(support.supported).toBe(true);
  });

  it("rejects Chromium without Web Serial", () => {
    setNavigator("Mozilla/5.0 Chrome/120.0 Safari/537.36", false);
    const support = detectBrowserSupport();
    expect(support.supported).toBe(false);
    expect(support.reason).toContain("Web Serial");
  });

  it("rejects Firefox", () => {
    setNavigator("Mozilla/5.0 Firefox/150.0", false);
    const support = detectBrowserSupport();
    expect(support.isChromium).toBe(false);
    expect(support.supported).toBe(false);
  });

  it("rejects old Chromium", () => {
    setNavigator("Mozilla/5.0 Chrome/88.0 Safari/537.36");
    const support = detectBrowserSupport();
    expect(support.supported).toBe(false);
    expect(support.reason).toContain("89");
  });
});
