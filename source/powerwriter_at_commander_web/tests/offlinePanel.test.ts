import { act, createElement } from "react";
import { createRoot } from "react-dom/client";
import { afterEach, describe, expect, it } from "vitest";
import { OfflinePanel } from "../src/components/OfflinePanel";
import { decodeProjectInfoObject } from "../src/core/protocol";
import type { WriterState } from "../src/usePowerWriter";

function buildProjectBlob(): Uint8Array {
  const projectName = new TextEncoder().encode("测试工程.pkg\u0000");
  const firmwares = Array.from({ length: 21 }, (_, index) => {
    const name = index === 20
      ? `fw_20_${"x".repeat(300)}.bin`
      : index === 0
        ? "应用固件.bin"
        : `fw_${index}.bin`;
    const encoded = new TextEncoder().encode(`${name}\u0000`);
    return { encoded, index };
  });
  const total = 28 + projectName.length +
    firmwares.reduce((sum, firmware) => sum + 24 + firmware.encoded.length, 0);
  const blob = new Uint8Array(total);
  const view = new DataView(blob.buffer);
  blob[0] = 1;
  blob[1] = 1;
  view.setUint16(2, projectName.length, true);
  view.setUint32(4, 23602, true);
  view.setUint32(8, 0xFAFEF9BE, true);
  view.setUint32(12, 0x11223344, true);
  view.setUint32(16, firmwares.length, true);
  view.setBigUint64(20, 0x1122334455667788n, true);
  let cursor = 28;
  blob.set(projectName, cursor);
  cursor += projectName.length;
  for (const firmware of firmwares) {
    view.setUint32(cursor, 0x08000000 + firmware.index * 0x1000, true);
    view.setUint32(cursor + 4, 0x1000 + firmware.index, true);
    view.setUint32(cursor + 8, 0x1000 + firmware.index, true);
    view.setBigUint64(cursor + 12, BigInt(0x2000 + firmware.index), true);
    view.setUint32(cursor + 20, firmware.encoded.length, true);
    cursor += 24;
    blob.set(firmware.encoded, cursor);
    cursor += firmware.encoded.length;
  }
  return blob;
}

describe("OfflinePanel project info rendering", () => {
  afterEach(() => {
    document.body.innerHTML = "";
  });

  it("renders all extended project fields and dynamic firmware list", async () => {
    (globalThis as { IS_REACT_ACT_ENVIRONMENT?: boolean }).IS_REACT_ACT_ENVIRONMENT = true;
    const project = decodeProjectInfoObject(buildProjectBlob());
    const fakeClient = {
      projectInfo: async () => project,
    };
    const writer = {
      client: fakeClient,
      connected: true,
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
      run: async <T,>(
        _label: string,
        action: (client: typeof fakeClient) => Promise<T>,
      ) => action(fakeClient),
      appendLog: () => undefined,
      clearLog: () => undefined,
      dismissError: () => undefined,
      dismissNotice: () => undefined,
    } as unknown as WriterState;

    const container = document.createElement("div");
    document.body.appendChild(container);
    const root = createRoot(container);
    try {
      await act(async () => {
        root.render(createElement(OfflinePanel, { writer }));
      });
      await act(async () => {
        await new Promise((resolve) => setTimeout(resolve, 0));
      });
      const text = container.textContent ?? "";
      expect(text).toContain("Project name");
      expect(text).toContain("测试工程.pkg");
      expect(text).toContain("Project readback");
      expect(text).toContain("Enabled (password excluded)");
      expect(text).toContain("0x11223344");
      expect(text).toContain("Firmware count");
      expect(text).toContain("21");
      expect(text).toContain("0x1122334455667788");
      expect(text).toContain("应用固件.bin");
      expect(text).toContain("fw_20_");
      const rows = container.querySelectorAll(".firmware-table tbody tr");
      expect(rows).toHaveLength(21);
      expect(rows[20].querySelector(".firmware-index")?.textContent).toBe("20");
      expect(rows[20].querySelector(".firmware-name")?.textContent).toContain("fw_20_");
      expect(rows[0].querySelector(".firmware-name")?.textContent).toBe("应用固件.bin");
      expect(rows[0].textContent).toContain("0x08000000");
      expect(rows[0].textContent).toContain("0x00001000");
      expect(rows[0].textContent).toContain("0x0000000000002000");
      expect(container.querySelector(".firmware-table-wrap")).not.toBeNull();
    } finally {
      await act(async () => {
        root.unmount();
      });
    }
  });
});
