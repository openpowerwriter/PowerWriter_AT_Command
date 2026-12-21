import { createElement } from "react";
import { renderToStaticMarkup } from "react-dom/server";
import { afterEach, describe, expect, it } from "vitest";
import { TargetChecksumPanel } from "../src/components/TargetChecksumPanel";
import { PowerWriterClient, type AtTransport } from "../src/core/client";
import {
  Cmd,
  TARGET_CHECKSUM_EXTENSION_NOTICE,
  TARGET_CHECKSUM_INDEX_DEFAULT,
  TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS,
  TargetChecksumStatus,
} from "../src/core/constants";
import {
  ATError,
  describeTargetChecksumStatus,
  targetChecksumStatusForHostError,
  targetChecksumStatusToError,
} from "../src/core/errors";
import {
  type DecodedFrame,
  decodeFrame,
  decodePropertyReadTargetChecksum,
  decodePropertyTargetChecksumResponse,
  encodeFrame,
  encodePropertyReadTargetChecksum,
  encodePropertyTargetChecksumResponse,
  encodePropertyU32,
} from "../src/core/protocol";
import { MockDeviceTransport } from "../src/transport/mock";
import { setLanguage, t } from "../src/i18n";
import type { WriterState } from "../src/usePowerWriter";

function bytes(hex: string): Uint8Array {
  return Uint8Array.from(hex.match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)));
}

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
  return renderToStaticMarkup(createElement(TargetChecksumPanel, { writer }));
}

function buttonTag(html: string, label: string): string {
  const match = html.match(new RegExp(`<button[^>]*>${label}</button>`));
  if (!match) throw new Error(`Button not found: ${label}`);
  return match[0];
}

describe("target checksum protocol codec", () => {
  it("encodes and decodes the fixed 8-byte request", () => {
    const request = { timeoutMs: 3000, index: 0x2a };
    const property = encodePropertyReadTargetChecksum(request);
    expect(property).toHaveLength(8);
    expect(hex(property)).toBe("b80b00002a000000");
    expect(decodePropertyReadTargetChecksum(property)).toEqual(request);
    const max = { timeoutMs: 120000, index: 0xffffffff };
    expect(decodePropertyReadTargetChecksum(encodePropertyReadTargetChecksum(max))).toEqual(max);
  });

  it("rejects invalid request fields and sizes", () => {
    expect(() => encodePropertyReadTargetChecksum({ timeoutMs: 120001, index: 0 })).toThrow();
    expect(() => encodePropertyReadTargetChecksum({ timeoutMs: -1, index: 0 })).toThrow();
    expect(() => encodePropertyReadTargetChecksum({ timeoutMs: 3000, index: 0x100000000 })).toThrow();
    expect(() => encodePropertyReadTargetChecksum({ timeoutMs: 3000, index: 1.5 })).toThrow();
    expect(() => decodePropertyReadTargetChecksum(new Uint8Array(7))).toThrow();
    expect(() => decodePropertyReadTargetChecksum(new Uint8Array(9))).toThrow();
  });

  it("encodes and decodes the fixed 8-byte response", () => {
    const response = { status: TargetChecksumStatus.Ok, checksum: 0xcafebabe };
    const property = encodePropertyTargetChecksumResponse(response);
    expect(property).toHaveLength(8);
    expect(hex(property)).toBe("00000000bebafeca");
    expect(decodePropertyTargetChecksumResponse(property)).toEqual(response);
    expect(() => decodePropertyTargetChecksumResponse(new Uint8Array(4))).toThrow();
    expect(() => decodePropertyTargetChecksumResponse(new Uint8Array(12))).toThrow();
  });
});

describe("target checksum client and mock device", () => {
  it("reads the default checksum and sends the request fields", async () => {
    const messages: string[] = [];
    const transport = new RecordingTransport({ checksum: { value: 0xcafebabe } });
    const client = new PowerWriterClient({ log: (_level, message) => messages.push(message) });
    await client.open(transport);
    expect(await client.targetReadChecksum()).toBe(0xcafebabe);
    expect(transport.requests).toHaveLength(1);
    const request = transport.requests[0];
    expect(request.command).toBe(Cmd.ReadTargetChecksum);
    expect(request.property).toHaveLength(8);
    expect(hex(request.property)).toBe("0000000000000000");
    expect(messages.some((message) =>
      message.includes("Target checksum: 0xCAFEBABE (timeout=3000 ms, index=0x0)"))).toBe(true);

    await client.targetReadChecksum({ timeoutMs: 4500, index: 0x2a });
    expect(hex(transport.requests[1].property)).toBe("941100002a000000");
    await client.close();
  });

  it("supports encrypted sessions", async () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const client = new PowerWriterClient({ encrypt: true, encryptKey: key, encryptIv: iv });
    await client.open(new MockDeviceTransport({
      encryptKey: key,
      encryptIv: iv,
      checksum: { value: 0x01020304 },
    }));
    expect(await client.targetReadChecksum({ timeoutMs: 5000, index: 9 })).toBe(0x01020304);
    await client.close();
  });

  it("maps device statuses to errors", async () => {
    const cases = [
      [TargetChecksumStatus.InvalidParameter,
        ATError.TargetChecksumInvalidParameter, TargetChecksumStatus.InvalidParameter],
      [TargetChecksumStatus.Timeout, ATError.Timeout, TargetChecksumStatus.Timeout],
      [TargetChecksumStatus.Busy, ATError.Busy, TargetChecksumStatus.Busy],
      [TargetChecksumStatus.NotSupported,
        ATError.TargetChecksumNotSupported, TargetChecksumStatus.NotSupported],
      [TargetChecksumStatus.Failed,
        ATError.TargetChecksumFailed, TargetChecksumStatus.Failed],
    ];
    for (const [wireStatus, expectedCode, expectedStatus] of cases) {
      const client = new PowerWriterClient();
      await client.open(new MockDeviceTransport({ checksum: { status: wireStatus } }));
      await expect(client.targetReadChecksum()).rejects.toMatchObject({
        name: "PowerWriterTargetChecksumError",
        code: expectedCode,
        checksumStatus: expectedStatus,
      });
      await client.close();
    }
  });

  it("maps unsupported firmware StatusError to NotSupported", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport({ checksum: { supported: false } }));
    await expect(client.targetReadChecksum()).rejects.toMatchObject({
      code: ATError.Cmd,
      checksumStatus: TargetChecksumStatus.NotSupported,
    });
    await client.close();
  });

  it("rejects malformed responses", async () => {
    const malformed = [
      () => encodeFrame(Cmd.StatusOK, encodePropertyU32(0)),
      () => encodeFrame(Cmd.RspTargetChecksum, new Uint8Array(4)),
      () => encodeFrame(Cmd.RspTargetChecksum, encodePropertyTargetChecksumResponse({
        status: 99, checksum: 0,
      })),
    ];
    for (const respond of malformed) {
      const client = new PowerWriterClient();
      await client.open(new ScriptedTransport(() => respond()));
      await expect(client.targetReadChecksum()).rejects.toMatchObject({
        code: ATError.Packet,
        checksumStatus: expect.any(Number),
      });
      await client.close();
    }
    const transportErrorClient = new PowerWriterClient();
    await transportErrorClient.open(new ScriptedTransport(() =>
      encodeFrame(Cmd.RspTargetChecksum, encodePropertyTargetChecksumResponse({
        status: TargetChecksumStatus.TransportError,
        checksum: 0,
      }))));
    await expect(transportErrorClient.targetReadChecksum()).rejects.toMatchObject({
      code: ATError.Packet,
      checksumStatus: TargetChecksumStatus.TransportError,
    });
    await transportErrorClient.close();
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
      await expect(client.targetReadChecksum(options)).rejects.toMatchObject({
        name: "PowerWriterTargetChecksumError",
        code: ATError.TargetChecksumInvalidParameter,
        checksumStatus: TargetChecksumStatus.InvalidParameter,
      });
    }
    expect(transport.requests).toHaveLength(0);
    await client.close();
  });

  it("maps status helpers", () => {
    expect(describeTargetChecksumStatus(TargetChecksumStatus.Failed)).toBe("failed");
    expect(describeTargetChecksumStatus(77)).toContain("unknown status");
    expect(targetChecksumStatusToError(TargetChecksumStatus.Failed))
      .toBe(ATError.TargetChecksumFailed);
    expect(targetChecksumStatusForHostError(ATError.Cmd))
      .toBe(TargetChecksumStatus.NotSupported);
    expect(targetChecksumStatusForHostError(ATError.Timeout))
      .toBe(TargetChecksumStatus.Timeout);
    expect(targetChecksumStatusForHostError(ATError.Busy))
      .toBe(TargetChecksumStatus.Busy);
    expect(targetChecksumStatusForHostError(ATError.Packet))
      .toBe(TargetChecksumStatus.TransportError);
  });
});

describe("target checksum panel", () => {
  afterEach(() => {
    setLanguage("en");
  });

  it("renders contract defaults, warning banner and controls", () => {
    setLanguage("en");
    const html = renderPanel(makeWriter());
    expect(html).toContain(t(TARGET_CHECKSUM_EXTENSION_NOTICE));
    expect(html).toContain("Checksum parameters");
    expect(html).toContain('value="3000"');
    expect(html).toContain('value="0"');
    expect(html).toContain("Default 3000 ms, max 120000 ms; 0 selects the device default");
    expect(html).toContain("Passed to PowerWriter only (e.g. channel index); not sent to the target chip");
    expect(html).toContain("Target Checksum");
    expect(html).toContain("Checksum result");
    expect(html).toContain("4-byte value (little-endian)");
    expect(buttonTag(html, "Read Target Checksum")).toContain("disabled");

    const connected = renderPanel(makeWriter({ connected: true }));
    expect(buttonTag(connected, "Read Target Checksum")).not.toContain("disabled");
    const busy = renderPanel(makeWriter({ connected: true, busy: true }));
    expect(buttonTag(busy, "Read Target Checksum")).toContain("disabled");
    expect(TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS).toBe(3000);
    expect(TARGET_CHECKSUM_INDEX_DEFAULT).toBe(0);
  });

  it("localizes the notice in zh-CN", () => {
    setLanguage("zh-CN");
    expect(t(TARGET_CHECKSUM_EXTENSION_NOTICE)).toContain("目标校验值");
    expect(renderPanel(makeWriter())).toContain(t(TARGET_CHECKSUM_EXTENSION_NOTICE));
  });
});
