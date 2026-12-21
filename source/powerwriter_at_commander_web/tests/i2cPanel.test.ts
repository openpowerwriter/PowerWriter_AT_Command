import { createElement } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { afterEach, describe, expect, it } from "vitest";
import { I2CPanel } from "../src/components/I2CPanel";
import { I2C_EXTENSION_NOTICE } from "../src/core/constants";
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

function renderPanel(writer: WriterState): string {
  return renderToStaticMarkup(createElement(I2CPanel, { writer }));
}

function buttonTag(html: string, label: string): string {
  const match = html.match(new RegExp(`<button[^>]*>${label}</button>`));
  if (!match) throw new Error(`Button not found: ${label}`);
  return match[0];
}

describe("I2C panel", () => {
  afterEach(() => {
    setLanguage("en");
  });

  it("renders the persistent extension warning and default parameters", () => {
    setLanguage("en");
    const html = renderPanel(makeWriter());
    expect(html).toContain(t(I2C_EXTENSION_NOTICE));
    expect(html).toContain("Bus parameters");
    expect(html).toContain('value="0x49"');
    expect(html).toContain('value="0x00"');
    expect(html).toContain('value="100"');
    expect(html).toContain('value="1000"');
    expect(html).toContain("Repeated START (read)");
    expect(html).toContain("Not read yet");
    expect(html).toContain("<textarea");
    expect(html).toMatch(/<input type="checkbox"[^>]*checked=""/);
    expect(html).toContain("Passed to PowerWriter only (e.g. channel index); not sent to the I2C slave");
    const indexField = html.slice(html.indexOf("<label>Index</label>"));
    expect(indexField.startsWith("<label>Index</label><input")).toBe(true);
    expect(indexField.slice(0, 400)).toContain('value="0"');
    expect(indexField.slice(0, 400)).toContain('aria-label="Index"');
  });

  it("disables write and read while disconnected or busy", () => {
    setLanguage("en");
    const disconnected = renderPanel(makeWriter());
    expect(buttonTag(disconnected, "Write")).toContain("disabled");
    expect(buttonTag(disconnected, "Read")).toContain("disabled");

    const connected = renderPanel(makeWriter({ connected: true }));
    expect(buttonTag(connected, "Write")).not.toContain("disabled");
    expect(buttonTag(connected, "Read")).not.toContain("disabled");
    expect(buttonTag(connected, "Save read data to file")).toContain("disabled");

    const busy = renderPanel(makeWriter({ connected: true, busy: true }));
    expect(buttonTag(busy, "Write")).toContain("disabled");
    expect(buttonTag(busy, "Read")).toContain("disabled");
  });

  it("localizes the extension warning in zh-CN", () => {
    setLanguage("zh-CN");
    expect(t(I2C_EXTENSION_NOTICE)).not.toBe(I2C_EXTENSION_NOTICE);
    expect(t(I2C_EXTENSION_NOTICE)).toContain("I2C 透传");
    const html = renderPanel(makeWriter());
    expect(html).toContain(t(I2C_EXTENSION_NOTICE));
  });
});
