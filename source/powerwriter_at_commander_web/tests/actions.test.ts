import { createElement } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { afterEach, describe, expect, it } from "vitest";
import { ExtensionActionsPanel } from "../src/components/ExtensionActionsPanel";
import { PowerWriterClient, type AtTransport } from "../src/core/client";
import {
  BUS_RECOVER_DEFAULT_SCL_PULSES,
  BUS_RECOVER_MAX_SCL_PULSES,
  Cmd,
  TARGET_ACTION_EXTENSION_NOTICE,
  TARGET_ACTION_TIMEOUT_DEFAULT_MS,
  TargetActionStatus,
} from "../src/core/constants";
import {
  ATError,
  describeTargetActionStatus,
  targetActionStatusForHostError,
  targetActionStatusToError,
} from "../src/core/errors";
import {
  type DecodedFrame,
  decodeFrame,
  decodePropertyBusRecover,
  decodePropertyTargetActionResponse,
  decodePropertyTargetEnterTestMode,
  decodePropertyTargetPowerOnReset,
  encodeFrame,
  encodePropertyBusRecover,
  encodePropertyTargetActionResponse,
  encodePropertyTargetEnterTestMode,
  encodePropertyTargetPowerOnReset,
  encodePropertyU32,
} from "../src/core/protocol";
import { MockDeviceTransport } from "../src/transport/mock";
import { setLanguage, t } from "../src/i18n";
import type { WriterState } from "../src/usePowerWriter";

function hex(data: Uint8Array): string {
  return Array.from(data, (value) => value.toString(16).padStart(2, "0")).join("");
}

class RecordingTransport extends MockDeviceTransport {
  readonly requests: DecodedFrame[] = [];

  override async write(data: Uint8Array): Promise<void> {
    this.requests.push(decodeFrame(data));
    await super.write(data);
  }
}

class ScriptedTransport implements AtTransport {
  onData?: (chunk: Uint8Array) => void;

  constructor(private readonly respond: (request: DecodedFrame) => Uint8Array | null) {}

  async open(): Promise<void> {
    /* already open */
  }

  async close(): Promise<void> {
    /* nothing to close */
  }

  async write(data: Uint8Array): Promise<void> {
    const request = decodeFrame(data);
    const response = this.respond(request);
    if (response) {
      queueMicrotask(() => this.onData?.(response));
    }
  }
}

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
  return renderToStaticMarkup(createElement(ExtensionActionsPanel, { writer }));
}

function buttonTag(html: string, label: string): string {
  const match = html.match(new RegExp(`<button[^>]*>${label}</button>`));
  if (!match) throw new Error(`Button not found: ${label}`);
  return match[0];
}

describe("target action protocol codec", () => {
  it("encodes and decodes the fixed 8-byte PowerOnReset request", () => {
    const request = { timeoutMs: 3000, index: 0x2a };
    const property = encodePropertyTargetPowerOnReset(request);
    expect(property).toHaveLength(8);
    expect(hex(property)).toBe("b80b00002a000000");
    expect(decodePropertyTargetPowerOnReset(property)).toEqual(request);
    const max = { timeoutMs: 120000, index: 0xffffffff };
    expect(decodePropertyTargetPowerOnReset(encodePropertyTargetPowerOnReset(max))).toEqual(max);
    expect(() => encodePropertyTargetPowerOnReset({ timeoutMs: 120001, index: 0 })).toThrow();
    expect(() => encodePropertyTargetPowerOnReset({ timeoutMs: -1, index: 0 })).toThrow();
    expect(() => encodePropertyTargetPowerOnReset({ timeoutMs: 3000, index: 0x100000000 })).toThrow();
    expect(() => decodePropertyTargetPowerOnReset(new Uint8Array(7))).toThrow();
    expect(() => decodePropertyTargetPowerOnReset(new Uint8Array(9))).toThrow();
  });

  it("encodes and decodes the fixed 12-byte EnterTestMode request", () => {
    const request = { timeoutMs: 3000, index: 0x2a, mode: 5 };
    const property = encodePropertyTargetEnterTestMode(request);
    expect(property).toHaveLength(12);
    expect(hex(property)).toBe("b80b00002a00000005000000");
    expect(decodePropertyTargetEnterTestMode(property)).toEqual(request);
    expect(() => encodePropertyTargetEnterTestMode({
      timeoutMs: 0, index: 0, mode: 0x100000000,
    })).toThrow();
    expect(() => encodePropertyTargetEnterTestMode({
      timeoutMs: 0, index: 0, mode: -1,
    })).toThrow();
    expect(() => decodePropertyTargetEnterTestMode(new Uint8Array(8))).toThrow();
    expect(() => decodePropertyTargetEnterTestMode(new Uint8Array(16))).toThrow();
  });

  it("encodes and decodes the fixed 16-byte BusRecover request", () => {
    const request = { timeoutMs: 3000, index: 0x2a, bus: 0, sclPulses: 9 };
    const property = encodePropertyBusRecover(request);
    expect(property).toHaveLength(16);
    expect(hex(property)).toBe("b80b00002a0000000000000009000000");
    expect(decodePropertyBusRecover(property)).toEqual(request);
    expect(decodePropertyBusRecover(encodePropertyBusRecover({
      timeoutMs: 0, index: 0, bus: 2, sclPulses: BUS_RECOVER_MAX_SCL_PULSES,
    }))).toEqual({
      timeoutMs: 0, index: 0, bus: 2, sclPulses: BUS_RECOVER_MAX_SCL_PULSES,
    });
    expect(() => encodePropertyBusRecover({
      timeoutMs: 0, index: 0, bus: 0, sclPulses: BUS_RECOVER_MAX_SCL_PULSES + 1,
    })).toThrow();
    expect(() => encodePropertyBusRecover({
      timeoutMs: 0, index: 0, bus: 0x100000000, sclPulses: 0,
    })).toThrow();
    expect(() => decodePropertyBusRecover(new Uint8Array(12))).toThrow();
    expect(() => decodePropertyBusRecover(new Uint8Array(20))).toThrow();
  });

  it("encodes and decodes the fixed 8-byte action response", () => {
    const response = { status: TargetActionStatus.Ok, reserved: 0 };
    const property = encodePropertyTargetActionResponse(response);
    expect(property).toHaveLength(8);
    expect(hex(property)).toBe("0000000000000000");
    expect(decodePropertyTargetActionResponse(property)).toEqual(response);
    expect(decodePropertyTargetActionResponse(encodePropertyTargetActionResponse({
      status: TargetActionStatus.Failed, reserved: 0,
    }))).toEqual({ status: TargetActionStatus.Failed, reserved: 0 });
    expect(() => decodePropertyTargetActionResponse(new Uint8Array(4))).toThrow();
    expect(() => decodePropertyTargetActionResponse(new Uint8Array(12))).toThrow();
  });
});

describe("target action client and mock device", () => {
  it("sends PowerOnReset with defaults and explicit fields", async () => {
    const messages: string[] = [];
    const transport = new RecordingTransport();
    const client = new PowerWriterClient({ log: (_level, message) => messages.push(message) });
    await client.open(transport);
    await client.targetPowerOnReset();
    expect(transport.requests[0].command).toBe(Cmd.TargetPowerOnReset);
    expect(hex(transport.requests[0].property)).toBe("0000000000000000");
    expect(messages.some((message) =>
      message.includes("PowerOnReset: timeout=3000 ms index=0x0"))).toBe(true);

    await client.targetPowerOnReset({ timeoutMs: 4500, index: 0x2a });
    expect(hex(transport.requests[1].property)).toBe("941100002a000000");
    expect(messages.some((message) =>
      message.includes("PowerOnReset: timeout=4500 ms index=0x2A"))).toBe(true);
    await client.close();
  });

  it("sends EnterTestMode with mode and device index", async () => {
    const messages: string[] = [];
    const transport = new RecordingTransport();
    const client = new PowerWriterClient({ log: (_level, message) => messages.push(message) });
    await client.open(transport);
    await client.targetEnterTestMode();
    expect(transport.requests[0].command).toBe(Cmd.TargetEnterTestMode);
    expect(hex(transport.requests[0].property)).toBe("000000000000000000000000");

    await client.targetEnterTestMode({ timeoutMs: 3000, index: 0x2a, mode: 5 });
    expect(hex(transport.requests[1].property)).toBe("b80b00002a00000005000000");
    expect(messages.some((message) =>
      message.includes("Enter test mode: mode=5 timeout=3000 ms index=0x2A"))).toBe(true);
    await client.close();
  });

  it("sends BusRecover with bus and SCL pulse defaults", async () => {
    const messages: string[] = [];
    const transport = new RecordingTransport();
    const client = new PowerWriterClient({ log: (_level, message) => messages.push(message) });
    await client.open(transport);
    await client.busRecover();
    expect(transport.requests[0].command).toBe(Cmd.BusRecover);
    expect(hex(transport.requests[0].property)).toBe("00000000000000000000000000000000");
    expect(messages.some((message) =>
      message.includes(
        `Bus recover: bus=0 scl-pulses=${BUS_RECOVER_DEFAULT_SCL_PULSES} timeout=3000 ms index=0x0`,
      ))).toBe(true);

    await client.busRecover({ timeoutMs: 4500, index: 3, bus: 2, sclPulses: 12 });
    expect(hex(transport.requests[1].property)).toBe(
      "9411000003000000020000000c000000",
    );
    expect(messages.some((message) =>
      message.includes("Bus recover: bus=2 scl-pulses=12 timeout=4500 ms index=0x3"))).toBe(true);
    await client.close();
  });

  it("supports encrypted sessions for all action commands", async () => {
    const key = Uint8Array.from(
      "00112233445566778899aabbccddeeff".match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)),
    );
    const iv = Uint8Array.from(
      "0102030405060708090a0b0c0d0e0f10".match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)),
    );
    const client = new PowerWriterClient({ encrypt: true, encryptKey: key, encryptIv: iv });
    await client.open(new MockDeviceTransport({ encryptKey: key, encryptIv: iv }));
    await client.targetPowerOnReset({ timeoutMs: 4000, index: 5 });
    await client.targetEnterTestMode({ timeoutMs: 4000, index: 5, mode: 2 });
    await client.busRecover({ timeoutMs: 4000, index: 5, bus: 0, sclPulses: 9 });
    await client.close();
  });

  it("maps device statuses to errors for every action command", async () => {
    const cases = [
      [TargetActionStatus.InvalidParameter,
        ATError.TargetActionInvalidParameter, TargetActionStatus.InvalidParameter],
      [TargetActionStatus.Timeout, ATError.Timeout, TargetActionStatus.Timeout],
      [TargetActionStatus.Busy, ATError.Busy, TargetActionStatus.Busy],
      [TargetActionStatus.NotSupported,
        ATError.TargetActionNotSupported, TargetActionStatus.NotSupported],
      [TargetActionStatus.Failed, ATError.TargetActionFailed, TargetActionStatus.Failed],
    ];
    for (const [wireStatus, expectedCode, expectedStatus] of cases) {
      for (const [section, call] of [
        ["powerOnReset", (client: PowerWriterClient) => client.targetPowerOnReset()],
        ["enterTestMode", (client: PowerWriterClient) => client.targetEnterTestMode()],
        ["busRecover", (client: PowerWriterClient) => client.busRecover()],
      ] as const) {
        const client = new PowerWriterClient();
        await client.open(new MockDeviceTransport({ actions: { [section]: { status: wireStatus } } }));
        await expect(call(client)).rejects.toMatchObject({
          name: "PowerWriterTargetActionError",
          code: expectedCode,
          actionStatus: expectedStatus,
        });
        await client.close();
      }
    }
  });

  it("maps unsupported firmware StatusError to NotSupported", async () => {
    for (const [section, call] of [
      ["powerOnReset", (client: PowerWriterClient) => client.targetPowerOnReset()],
      ["enterTestMode", (client: PowerWriterClient) => client.targetEnterTestMode()],
      ["busRecover", (client: PowerWriterClient) => client.busRecover()],
    ] as const) {
      const client = new PowerWriterClient();
      await client.open(new MockDeviceTransport({ actions: { [section]: { supported: false } } }));
      await expect(call(client)).rejects.toMatchObject({
        code: ATError.Cmd,
        actionStatus: TargetActionStatus.NotSupported,
      });
      await client.close();
    }
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport({ actions: { supported: false } }));
    await expect(client.targetPowerOnReset()).rejects.toMatchObject({
      code: ATError.Cmd,
      actionStatus: TargetActionStatus.NotSupported,
    });
    await client.close();
  });

  it("rejects malformed responses", async () => {
    const malformed = [
      () => encodeFrame(Cmd.StatusOK, encodePropertyU32(0)),
      () => encodeFrame(Cmd.RspTargetPowerOnReset, new Uint8Array(4)),
      () => encodeFrame(Cmd.RspTargetPowerOnReset, encodePropertyTargetActionResponse({
        status: 99, reserved: 0,
      })),
      () => encodeFrame(Cmd.RspTargetPowerOnReset, encodePropertyTargetActionResponse({
        status: TargetActionStatus.TransportError, reserved: 0,
      })),
    ];
    for (const respond of malformed) {
      const client = new PowerWriterClient();
      await client.open(new ScriptedTransport(() => respond()));
      await expect(client.targetPowerOnReset()).rejects.toMatchObject({
        code: ATError.Packet,
        actionStatus: expect.any(Number),
      });
      await client.close();
    }
  });

  it("validates local options without sending a request", async () => {
    const transport = new RecordingTransport();
    const client = new PowerWriterClient();
    await client.open(transport);
    for (const options of [
      { timeoutMs: -1 },
      { timeoutMs: 120001 },
      { index: -1 },
      { index: 0x100000000 },
    ]) {
      await expect(client.targetPowerOnReset(options)).rejects.toMatchObject({
        name: "PowerWriterTargetActionError",
        code: ATError.TargetActionInvalidParameter,
        actionStatus: TargetActionStatus.InvalidParameter,
      });
    }
    for (const mode of [-1, 0x100000000]) {
      await expect(client.targetEnterTestMode({ mode })).rejects.toMatchObject({
        code: ATError.TargetActionInvalidParameter,
        actionStatus: TargetActionStatus.InvalidParameter,
      });
    }
    for (const options of [
      { bus: -1 },
      { bus: 0x100000000 },
      { sclPulses: -1 },
      { sclPulses: BUS_RECOVER_MAX_SCL_PULSES + 1 },
    ]) {
      await expect(client.busRecover(options)).rejects.toMatchObject({
        code: ATError.TargetActionInvalidParameter,
        actionStatus: TargetActionStatus.InvalidParameter,
      });
    }
    expect(transport.requests).toHaveLength(0);
    await client.close();
  });

  it("maps status helpers", () => {
    expect(describeTargetActionStatus(TargetActionStatus.Failed)).toBe("failed");
    expect(describeTargetActionStatus(77)).toContain("unknown status");
    expect(targetActionStatusToError(TargetActionStatus.Failed))
      .toBe(ATError.TargetActionFailed);
    expect(targetActionStatusForHostError(ATError.Cmd))
      .toBe(TargetActionStatus.NotSupported);
    expect(targetActionStatusForHostError(ATError.Timeout))
      .toBe(TargetActionStatus.Timeout);
    expect(targetActionStatusForHostError(ATError.Busy))
      .toBe(TargetActionStatus.Busy);
    expect(targetActionStatusForHostError(ATError.Packet))
      .toBe(TargetActionStatus.TransportError);
  });
});

describe("extension actions panel", () => {
  afterEach(() => {
    setLanguage("en");
  });

  it("renders contract defaults, warning banner and controls", () => {
    setLanguage("en");
    const html = renderPanel(makeWriter());
    expect(html).toContain(t(TARGET_ACTION_EXTENSION_NOTICE));
    expect(html).toContain("Action parameters");
    expect(html).toContain("Action result");
    expect(html).toContain("PowerOnReset");
    expect(html).toContain("Enter Test Mode");
    expect(html).toContain("Bus Recover");
    expect(html).toContain('value="3000"');
    expect(html).toContain("0 = default test mode");
    expect(html).toContain("0 = I2C");
    expect(html).toContain("0 = default 9; range 1..255");
    expect(buttonTag(html, "PowerOnReset")).toContain("disabled");
    expect(buttonTag(html, "Enter Test Mode")).toContain("disabled");
    expect(buttonTag(html, "Recover Bus")).toContain("disabled");

    const connected = renderPanel(makeWriter({ connected: true }));
    expect(buttonTag(connected, "PowerOnReset")).not.toContain("disabled");
    expect(buttonTag(connected, "Enter Test Mode")).not.toContain("disabled");
    expect(buttonTag(connected, "Recover Bus")).not.toContain("disabled");
    const busy = renderPanel(makeWriter({ connected: true, busy: true }));
    expect(buttonTag(busy, "PowerOnReset")).toContain("disabled");
    expect(buttonTag(busy, "Enter Test Mode")).toContain("disabled");
    expect(buttonTag(busy, "Recover Bus")).toContain("disabled");
    expect(TARGET_ACTION_TIMEOUT_DEFAULT_MS).toBe(3000);
    expect(BUS_RECOVER_DEFAULT_SCL_PULSES).toBe(9);
  });

  it("localizes the notice and controls in zh-CN", () => {
    setLanguage("zh-CN");
    expect(t(TARGET_ACTION_EXTENSION_NOTICE)).toContain("目标动作");
    expect(t("Extension Actions")).toBe("扩展动作");
    const html = renderPanel(makeWriter());
    expect(html).toContain(t(TARGET_ACTION_EXTENSION_NOTICE));
    expect(html).toContain("进入测试模式");
    expect(html).toContain("恢复总线");
  });
});
