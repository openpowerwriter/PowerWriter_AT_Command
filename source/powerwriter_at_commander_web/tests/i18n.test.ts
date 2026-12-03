import { beforeEach, describe, expect, it, vi } from "vitest";

describe("i18n web overlay", () => {
  beforeEach(() => {
    vi.resetModules();
    vi.unstubAllGlobals();
    localStorage.clear();
  });

  it("merges web-only strings and keeps Python GUI strings on conflicts", async () => {
    vi.stubGlobal("fetch", vi.fn(async (input: RequestInfo | URL) => {
      const url = String(input);
      const strings = url.includes("/i18n/web/")
        ? { "Web Serial": "Web-Serial", "Protocol": "Web-Protokoll" }
        : { Device: "Gerät", Protocol: "Protokoll" };
      return { ok: true, json: async () => ({ strings }) } as Response;
    }));

    const i18n = await import("../src/i18n");
    i18n.setLanguage("de");

    await vi.waitFor(() => expect(i18n.t("Web Serial")).toBe("Web-Serial"));
    expect(i18n.t("Device")).toBe("Gerät");
    expect(i18n.t("Protocol")).toBe("Protokoll");
    expect(i18n.getLanguage()).toBe("de");
  });
});
