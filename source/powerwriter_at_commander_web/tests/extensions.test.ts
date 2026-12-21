import { createElement } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { afterEach, describe, expect, it } from "vitest";
import { ExtensionsPanel } from "../src/components/ExtensionsPanel";
import { OfflinePanel } from "../src/components/OfflinePanel";
import { resolveInitialTab } from "../src/tabs";
import { setLanguage, t } from "../src/i18n";
import type { WriterState } from "../src/usePowerWriter";

function makeWriter(overrides: Partial<WriterState> = {}): WriterState {
  return {
    client: null,
    connected: false,
    connecting: false,
    busy: false,
    busyLabel: "",
    error: "",
    notice: "",
    ports: [],
    selectedPort: 0,
    log: [],
    portConnectRevision: 0,
    setSelectedPort: () => undefined,
    refreshPorts: async () => undefined,
    scanAndConnect: async () => undefined,
    connectPort: async () => undefined,
    connectDemo: async () => undefined,
    disconnect: async () => undefined,
    run: async () => undefined,
    appendLog: () => undefined,
    clearLog: () => undefined,
    dismissError: () => undefined,
    dismissNotice: () => undefined,
    ...overrides,
  } as unknown as WriterState;
}

function renderExtensions(activeTab: "i2c" | "checksum" | "actions" | "barcode"): string {
  return renderToStaticMarkup(createElement(ExtensionsPanel, {
    writer: makeWriter(),
    activeTab,
    onTabChange: () => undefined,
  }));
}

describe("extension category navigation", () => {
  it("keeps the I2C and target checksum deep links as extension aliases", () => {
    expect(resolveInitialTab("")).toEqual({ tab: "info", extensionTab: "i2c" });
    expect(resolveInitialTab("?tab=i2c&demo=1")).toEqual({
      tab: "extensions",
      extensionTab: "i2c",
    });
    expect(resolveInitialTab("?tab=checksum")).toEqual({
      tab: "extensions",
      extensionTab: "checksum",
    });
    expect(resolveInitialTab("?tab=extensions&ext=checksum")).toEqual({
      tab: "extensions",
      extensionTab: "checksum",
    });
    expect(resolveInitialTab("?tab=extensions&ext=actions")).toEqual({
      tab: "extensions",
      extensionTab: "actions",
    });
    expect(resolveInitialTab("?tab=extensions&ext=barcode")).toEqual({
      tab: "extensions",
      extensionTab: "barcode",
    });
    expect(resolveInitialTab("?tab=extensions&ext=unknown")).toEqual({
      tab: "extensions",
      extensionTab: "i2c",
    });
    expect(resolveInitialTab("?tab=offline")).toEqual({
      tab: "offline",
      extensionTab: "i2c",
    });
    expect(resolveInitialTab("?tab=unknown")).toEqual({
      tab: "info",
      extensionTab: "i2c",
    });
  });

  it("renders the I2C, target checksum, extension actions, and barcode start sub-tabs", () => {
    const i2c = renderExtensions("i2c");
    expect(i2c).toContain('role="tablist"');
    expect(i2c).toContain("I2C Pass-through");
    expect(i2c).toContain("Target Checksum");
    expect(i2c).toContain("Extension Actions");
    expect(i2c).toContain("Barcode Start");
    expect(i2c).toContain("Bus parameters");
    expect(i2c).not.toContain("Checksum parameters");
    expect(i2c).not.toContain("Action parameters");
    expect(i2c).not.toContain("Start with Barcode");

    const checksum = renderExtensions("checksum");
    expect(checksum).toContain("Checksum parameters");
    expect(checksum).toContain("Read Target Checksum");
    expect(checksum).not.toContain("Bus parameters");

    const actions = renderExtensions("actions");
    expect(actions).toContain("Action parameters");
    expect(actions).toContain("PowerOnReset");
    expect(actions).toContain("Enter Test Mode");
    expect(actions).toContain("Bus Recover");
    expect(actions).not.toContain("Bus parameters");
    expect(actions).not.toContain("Checksum parameters");

    const barcode = renderExtensions("barcode");
    expect(barcode).toContain("Start with Barcode");
    expect(barcode).toContain("Barcode value");
    expect(barcode).toContain("Address (required)");
    expect(barcode).not.toContain("Bus parameters");
  });

  it("moves barcode start out of the offline programming panel", () => {
    const html = renderToStaticMarkup(createElement(OfflinePanel, { writer: makeWriter() }));
    expect(html).toContain("Offline Write");
    expect(html).toContain("Switch Project (PWX1)");
    expect(html).not.toContain("Start with Barcode");
    expect(html).not.toContain("Barcode value");
  });

  it("localizes the extension category and barcode sub-tab in zh-CN", () => {
    setLanguage("zh-CN");
    expect(t("Extensions")).toBe("扩展");
    expect(t("Extension Actions")).toBe("扩展动作");
    expect(t("Barcode Start")).toBe("条码启动");
    const html = renderExtensions("barcode");
    expect(html).toContain("扩展");
    expect(html).toContain("条码启动");
    expect(html).toContain("使用条码启动");
    const actionsHtml = renderExtensions("actions");
    expect(actionsHtml).toContain("扩展动作");
    expect(actionsHtml).toContain("动作参数");
  });

  afterEach(() => {
    setLanguage("en");
  });
});
