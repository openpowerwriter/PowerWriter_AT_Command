import { describe, expect, it, vi } from "vitest";
import { PowerWriterClient, type AtTransport } from "../src/core/client";
import {
  Cmd,
  I2C_REQUEST_HEADER_SIZE,
  I2C_REQUEST_STRUCT_SIZE,
  I2C_RESPONSE_SIZE,
  I2cFlag,
  I2cStatus,
} from "../src/core/constants";
import {
  ATError,
  PowerWriterError,
  PowerWriterI2cError,
  describeI2cStatus,
  i2cStatusForHostError,
  i2cStatusToError,
} from "../src/core/errors";
import { parseHexSequence } from "../src/core/hex";
import {
  type DecodedFrame,
  type I2cTransferRequest,
  decodeFrame,
  decodeI2cTransferRequest,
  decodeI2cTransferResponse,
  encodeFrame,
  encodePropertyI2cTransfer,
  encodePropertyI2cTransferResponse,
  encodePropertyU32,
} from "../src/core/protocol";
import { MockDeviceTransport, type MockOptions } from "../src/transport/mock";
import {
  MockI2cBus,
  MockRenesasRrw30100Slave,
  MockRegisterI2cSlave,
  RENESAS_CRC_STATUS,
  RENESAS_OTP_SIZE,
  RENESAS_REGISTER,
  RENESAS_SLAVE_ADDRESS,
} from "../src/transport/mockI2c";

function bytes(hexText: string): Uint8Array {
  if (!hexText) return new Uint8Array(0);
  return Uint8Array.from(hexText.match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)));
}

function hex(data: Uint8Array): string {
  return Array.from(data, (value) => value.toString(16).padStart(2, "0")).join("");
}

function makeWriteRequest(overrides: Partial<I2cTransferRequest> = {}): I2cTransferRequest {
  return {
    flags: 0,
    slaveAddress: 0x50,
    accessAddressLength: 2,
    accessAddress: 0x1234,
    writeLength: 2,
    readLength: 0,
    clockKhz: 400,
    timeoutMs: 250,
    index: 0,
    writeData: bytes("dead"),
    ...overrides,
  };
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

function responseFrame(response: {
  status: number;
  writeLength?: number;
  readLength?: number;
  readData?: Uint8Array;
}): Uint8Array {
  const readData = response.readData ?? new Uint8Array(0);
  return encodeFrame(
    Cmd.RspI2cTransfer,
    encodePropertyI2cTransferResponse({
      status: response.status,
      writeLength: response.writeLength ?? 0,
      readLength: response.readLength ?? readData.length,
      readData,
    }),
  );
}

async function openMock(options: MockOptions = {}) {
  const transport = new MockDeviceTransport(options);
  const client = new PowerWriterClient();
  await client.open(transport);
  return { client, transport };
}

async function writeRenesasRegister(
  client: PowerWriterClient,
  accessAddress: number,
  value: number | Uint8Array,
): Promise<number> {
  const data = typeof value === "number" ? new Uint8Array([value]) : value;
  return client.i2cWrite({
    slaveAddress: RENESAS_SLAVE_ADDRESS,
    accessAddress,
    accessAddressLength: 1,
    data,
  });
}

async function readRenesasRegister(
  client: PowerWriterClient,
  accessAddress: number,
  length = 1,
): Promise<Uint8Array> {
  return client.i2cRead({
    slaveAddress: RENESAS_SLAVE_ADDRESS,
    accessAddress,
    accessAddressLength: 1,
    readLength: length,
  });
}

async function unlockRenesas(client: PowerWriterClient, fullSequence = true): Promise<void> {
  if (fullSequence) {
    await writeRenesasRegister(client, 0x31, 0x18);
    await writeRenesasRegister(client, 0x32, 0xdb);
    await writeRenesasRegister(client, 0x01, 0x01);
  }
  await writeRenesasRegister(client, 0x31, 0x3e);
  await writeRenesasRegister(client, 0x32, 0x59);
}

async function otpReadWord(client: PowerWriterClient, wordAddress: number): Promise<Uint8Array> {
  await writeRenesasRegister(
    client,
    0x44,
    new Uint8Array([wordAddress & 0xff, (wordAddress >> 8) & 0xff, 0x20]),
  );
  return readRenesasRegister(client, 0x40, 4);
}

async function programOtpByte(
  client: PowerWriterClient,
  address: number,
  value: number,
): Promise<void> {
  await writeRenesasRegister(client, 0x44, new Uint8Array([address & 0xff, (address >> 8) & 0xff]));
  await writeRenesasRegister(client, 0x40, value);
}

describe("I2C constants and error helpers", () => {
  it("uses the extension command numbers 501 and 502", () => {
    expect(Cmd.I2cTransfer).toBe(501);
    expect(Cmd.RspI2cTransfer).toBe(502);
    expect(I2C_REQUEST_HEADER_SIZE).toBe(36);
    expect(I2C_REQUEST_STRUCT_SIZE).toBe(292);
    expect(I2C_RESPONSE_SIZE).toBe(268);
  });

  it("maps device I2C status values to AT error codes", () => {
    expect(i2cStatusToError(I2cStatus.Ok)).toBe(ATError.None);
    expect(i2cStatusToError(I2cStatus.InvalidParameter)).toBe(ATError.I2cInvalidParameter);
    expect(i2cStatusToError(I2cStatus.AddressNack)).toBe(ATError.I2cAddressNack);
    expect(i2cStatusToError(I2cStatus.AccessNack)).toBe(ATError.I2cAccessNack);
    expect(i2cStatusToError(I2cStatus.DataNack)).toBe(ATError.I2cDataNack);
    expect(i2cStatusToError(I2cStatus.Timeout)).toBe(ATError.Timeout);
    expect(i2cStatusToError(I2cStatus.BusError)).toBe(ATError.I2cBusError);
    expect(i2cStatusToError(I2cStatus.ArbitrationLost)).toBe(ATError.I2cArbitrationLost);
    expect(i2cStatusToError(I2cStatus.NotSupported)).toBe(ATError.I2cNotSupported);
    expect(i2cStatusToError(I2cStatus.Busy)).toBe(ATError.Busy);
    expect(i2cStatusToError(I2cStatus.TransportError)).toBe(ATError.Packet);
    expect(i2cStatusToError(99)).toBe(ATError.Packet);
  });

  it("maps host errors to transport-level I2C status", () => {
    expect(i2cStatusForHostError(ATError.Timeout)).toBe(I2cStatus.Timeout);
    expect(i2cStatusForHostError(ATError.Cmd)).toBe(I2cStatus.NotSupported);
    expect(i2cStatusForHostError(ATError.Type)).toBe(I2cStatus.NotSupported);
    expect(i2cStatusForHostError(ATError.I2cNotSupported)).toBe(I2cStatus.NotSupported);
    expect(i2cStatusForHostError(ATError.Busy)).toBe(I2cStatus.Busy);
    expect(i2cStatusForHostError(ATError.Packet)).toBe(I2cStatus.TransportError);
  });

  it("describes I2C status values", () => {
    expect(describeI2cStatus(I2cStatus.Ok)).toBe("OK");
    expect(describeI2cStatus(I2cStatus.AddressNack)).toContain("NACK");
    expect(describeI2cStatus(99)).toBe("unknown status (0x00000063)");
    expect(new PowerWriterError(ATError.I2cAddressNack).message).toContain("NACK");
  });
});

describe("I2C hex parser", () => {
  it("accepts 0x prefixes and common separators", () => {
    expect(Array.from(parseHexSequence("01 02 03"))).toEqual([1, 2, 3]);
    expect(Array.from(parseHexSequence("0x01,0x02:03-04"))).toEqual([1, 2, 3, 4]);
    expect(Array.from(parseHexSequence("0xDEAD be ef"))).toEqual([0xde, 0xad, 0xbe, 0xef]);
    expect(parseHexSequence("   ")).toHaveLength(0);
  });

  it("rejects odd-length and non-hex input", () => {
    expect(() => parseHexSequence("0x1")).toThrow("Invalid hexadecimal data");
    expect(() => parseHexSequence("01 zz")).toThrow("Invalid hexadecimal data");
  });
});

describe("I2C request/response codec", () => {
  it("encodes the 36-byte request header little-endian and appends write data", () => {
    const property = encodePropertyI2cTransfer(makeWriteRequest({ index: 0x12345678 }));
    expect(property.length).toBe(38);
    const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
    expect(view.getUint32(0, true)).toBe(0);
    expect(view.getUint32(4, true)).toBe(0x50);
    expect(view.getUint32(8, true)).toBe(2);
    expect(view.getUint32(12, true)).toBe(0x1234);
    expect(view.getUint32(16, true)).toBe(2);
    expect(view.getUint32(20, true)).toBe(0);
    expect(view.getUint32(24, true)).toBe(400);
    expect(view.getUint32(28, true)).toBe(250);
    expect(view.getUint32(32, true)).toBe(0x12345678);
    expect(hex(property)).toBe(
      "00000000" + "50000000" + "02000000" + "34120000" + "02000000" +
      "00000000" + "90010000" + "fa000000" + "78563412" + "dead",
    );
  });

  it("zeroes the ignored register address when register length is zero", () => {
    const property = encodePropertyI2cTransfer(makeWriteRequest({
      accessAddressLength: 0,
      accessAddress: 0xdeadbeef,
      writeData: new Uint8Array(0),
      writeLength: 0,
    }));
    expect(property.length).toBe(36);
    expect(new DataView(property.buffer).getUint32(12, true)).toBe(0);
  });

  it("round-trips a 10-bit read request with flags and index", () => {
    const request: I2cTransferRequest = {
      flags: I2cFlag.TenBitAddress | I2cFlag.RepeatedStart,
      slaveAddress: 0x2a5,
      accessAddressLength: 4,
      accessAddress: 0x89abcdef,
      writeLength: 0,
      readLength: 16,
      clockKhz: 1000,
      timeoutMs: 5000,
      index: 0xdeadbeef,
      writeData: new Uint8Array(0),
    };
    const property = encodePropertyI2cTransfer(request);
    expect(property.length).toBe(36);
    expect(decodeI2cTransferRequest(property)).toEqual(request);
  });

  it("round-trips a write request with write data and index", () => {
    const request = makeWriteRequest({ index: 0x80000001 });
    const decoded = decodeI2cTransferRequest(encodePropertyI2cTransfer(request));
    expect(decoded).toEqual(request);
  });

  it("round-trips the full 32-bit index range at offset 32", () => {
    for (const index of [0, 1, 0x7fffffff, 0x80000000, 0xffffffff]) {
      const request = makeWriteRequest({ index, writeData: new Uint8Array(0), writeLength: 0 });
      const property = encodePropertyI2cTransfer(request);
      expect(property.length).toBe(36);
      expect(new DataView(property.buffer).getUint32(32, true)).toBe(index);
      expect(decodeI2cTransferRequest(property).index).toBe(index);
    }
  });

  it("round-trips the fixed 268-byte response payload", () => {
    const property = encodePropertyI2cTransferResponse({
      status: I2cStatus.Ok,
      writeLength: 0,
      readLength: 4,
      readData: bytes("01020304"),
    });
    expect(property.length).toBe(I2C_RESPONSE_SIZE);
    expect(property.length).toBe(268);
    expect(Array.from(property.subarray(16))).toEqual(new Array(252).fill(0));
    const decoded = decodeI2cTransferResponse(property);
    expect(decoded.status).toBe(I2cStatus.Ok);
    expect(decoded.writeLength).toBe(0);
    expect(decoded.readLength).toBe(4);
    expect(Array.from(decoded.readData)).toEqual([1, 2, 3, 4]);
  });

  it("accepts response properties at least 268 bytes long", () => {
    const property = new Uint8Array(270);
    const view = new DataView(property.buffer);
    view.setUint32(0, I2cStatus.AddressNack, true);
    view.setUint32(4, 0, true);
    view.setUint32(8, 0, true);
    const decoded = decodeI2cTransferResponse(property);
    expect(decoded.status).toBe(I2cStatus.AddressNack);
    expect(decoded.readData).toHaveLength(0);
  });

  it("rejects invalid request fields", () => {
    const invalidRequests: Array<Partial<I2cTransferRequest>> = [
      { writeLength: 3 },
      { writeData: new Uint8Array(257), writeLength: 257 },
      { readLength: 257 },
      { flags: 0x04 },
      { flags: 0x80000000 },
      { slaveAddress: 0x80 },
      { flags: I2cFlag.TenBitAddress, slaveAddress: 0x400 },
      { accessAddressLength: 5 },
      { accessAddressLength: 1, accessAddress: 0x100 },
      { accessAddressLength: 3, accessAddress: 0x1000000 },
      { clockKhz: 3401 },
      { timeoutMs: 60001 },
      { index: -1 },
      { index: 0x100000000 },
      { index: 1.5 },
      { slaveAddress: -1 },
      { slaveAddress: 1.5 },
    ];
    for (const overrides of invalidRequests) {
      expect(() => encodePropertyI2cTransfer(makeWriteRequest(overrides))).toThrow();
    }
  });

  it("rejects truncated or oversized request and response payloads", () => {
    expect(() => decodeI2cTransferRequest(new Uint8Array(35))).toThrow(/shorter/);
    const truncated = encodePropertyI2cTransfer(makeWriteRequest()).subarray(0, 37);
    expect(() => decodeI2cTransferRequest(truncated)).toThrow(/shorter/);
    const invalidHeader = new Uint8Array(36);
    new DataView(invalidHeader.buffer).setUint32(20, 257, true);
    expect(() => decodeI2cTransferRequest(invalidHeader)).toThrow(/read length/);

    expect(() => decodeI2cTransferResponse(new Uint8Array(267))).toThrow(/shorter/);
    const oversizedWrite = new Uint8Array(268);
    new DataView(oversizedWrite.buffer).setUint32(4, 257, true);
    expect(() => decodeI2cTransferResponse(oversizedWrite)).toThrow(/write length/);
    const oversizedRead = new Uint8Array(268);
    new DataView(oversizedRead.buffer).setUint32(8, 257, true);
    expect(() => decodeI2cTransferResponse(oversizedRead)).toThrow(/read length/);
  });

  it("rejects inconsistent response encoding", () => {
    expect(() => encodePropertyI2cTransferResponse({
      status: I2cStatus.Ok,
      writeLength: 0,
      readLength: 2,
      readData: bytes("01"),
    })).toThrow();
    expect(() => encodePropertyI2cTransferResponse({
      status: I2cStatus.Ok,
      writeLength: 257,
      readLength: 0,
      readData: new Uint8Array(0),
    })).toThrow();
  });
});

describe("I2C client with the mock transport", () => {
  it("writes and reads scratch registers on the generic 0x50 slave", async () => {
    const { client, transport } = await openMock();
    const acknowledged = await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("a5"),
    });
    expect(acknowledged).toBe(1);
    expect(transport.i2cBus.slaves[1]).toBeInstanceOf(MockRegisterI2cSlave);
    const read = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      readLength: 1,
    });
    expect(Array.from(read)).toEqual([0xa5]);
    await client.close();
  });

  it("supports continuous writes and reads with auto-increment", async () => {
    const { client } = await openMock();
    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x20,
      accessAddressLength: 1,
      data: bytes("1020304050"),
    });
    const data = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x20,
      accessAddressLength: 1,
      readLength: 5,
    });
    expect(Array.from(data)).toEqual([0x10, 0x20, 0x30, 0x40, 0x50]);
    await client.close();
  });

  it("supports two-byte register prefixes, register-only writes and direct reads", async () => {
    const { client } = await openMock();
    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x30,
      accessAddressLength: 1,
      data: bytes("1122"),
    });
    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x30,
      accessAddressLength: 1,
      data: new Uint8Array(0),
    });
    const direct = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddressLength: 0,
      readLength: 2,
    });
    expect(Array.from(direct)).toEqual([0x11, 0x22]);

    await client.close();

    // A slave with a two-byte register pointer receives the prefix MSB first.
    const bus = new MockI2cBus();
    const twoByteSlave = new MockRegisterI2cSlave(0x51, { addressWidth: 2, memorySize: 256 });
    bus.addSlave(twoByteSlave);
    const twoByteMock = await openMock({ i2cBus: bus });
    await twoByteMock.client.i2cWrite({
      slaveAddress: 0x51,
      accessAddress: 0x1234,
      accessAddressLength: 2,
      data: bytes("beef"),
    });
    expect(twoByteSlave.memory[0x34]).toBe(0xbe);
    expect(twoByteSlave.memory[0x35]).toBe(0xef);
    const viaTwoByte = await twoByteMock.client.i2cRead({
      slaveAddress: 0x51,
      accessAddress: 0x1234,
      accessAddressLength: 2,
      readLength: 2,
    });
    expect(Array.from(viaTwoByte)).toEqual([0xbe, 0xef]);
    await twoByteMock.client.close();
  });

  it("encodes the repeated START flag and defaults it for register reads", async () => {
    const transport = new RecordingTransport();
    const client = new PowerWriterClient();
    await client.open(transport);
    await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      readLength: 1,
    });
    let request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.flags & I2cFlag.RepeatedStart).toBe(I2cFlag.RepeatedStart);
    expect(request.readLength).toBe(1);
    expect(request.writeLength).toBe(0);

    await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      readLength: 1,
      repeatedStart: false,
    });
    request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.flags & I2cFlag.RepeatedStart).toBe(0);

    await client.i2cRead({ slaveAddress: 0x50, readLength: 1 });
    request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.flags & I2cFlag.RepeatedStart).toBe(0);

    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("01"),
      clockKhz: 400,
      timeoutMs: 250,
    });
    request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.flags).toBe(0);
    expect(request.clockKhz).toBe(400);
    expect(request.timeoutMs).toBe(250);
    await client.close();
  });

  it("passes index to write/read requests, defaults it to 0 and logs it", async () => {
    const transport = new RecordingTransport();
    const messages: string[] = [];
    const client = new PowerWriterClient({ log: (_level, message) => messages.push(message) });
    await client.open(transport);

    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("01"),
      index: 0x12345678,
    });
    let request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.index).toBe(0x12345678);
    expect(messages.some((message) => message.includes("index=0x12345678"))).toBe(true);

    await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      readLength: 1,
      index: 0x7fffffff,
    });
    request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.index).toBe(0x7fffffff);
    expect(messages.some((message) => message.includes("index=0x7FFFFFFF"))).toBe(true);

    await client.i2cRead({ slaveAddress: 0x50, readLength: 1 });
    request = decodeI2cTransferRequest(transport.requests.at(-1)!.property);
    expect(request.index).toBe(0);
    await client.close();
  });

  it("records index as device-side config and never forwards it to the slave", async () => {
    const { client, transport } = await openMock();
    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x40,
      accessAddressLength: 1,
      data: bytes("1122"),
      index: 0xffffffff,
    });
    const slave = transport.i2cBus.slaves[1] as MockRegisterI2cSlave;
    expect(Array.from(slave.memory.subarray(0x40, 0x42))).toEqual([0x11, 0x22]);
    expect(transport.i2cBus.lastTrace[0]).toEqual({
      type: "config",
      clockKhz: 100,
      timeoutMs: 1000,
      index: 0xffffffff,
    });
    expect(transport.i2cBus.lastTrace.filter((entry) => entry.type === "write")).toEqual([
      { type: "write", role: "access", value: 0x40, acknowledged: true, index: 0 },
      { type: "write", role: "data", value: 0x11, acknowledged: true, index: 1 },
      { type: "write", role: "data", value: 0x22, acknowledged: true, index: 2 },
    ]);

    const read = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x40,
      accessAddressLength: 1,
      readLength: 2,
      index: 0x80000001,
    });
    expect(Array.from(read)).toEqual([0x11, 0x22]);
    expect(transport.i2cBus.lastTrace[0]).toEqual({
      type: "config",
      clockKhz: 100,
      timeoutMs: 1000,
      index: 0x80000001,
    });
    expect(transport.i2cBus.lastTrace.some((entry) => entry.type === "repeatedStart")).toBe(true);
    // Only the register prefix and data appear on the bus; index bytes never do.
    expect(slave.writes).toEqual([0x40, 0x11, 0x22, 0x40]);

    await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x40,
      accessAddressLength: 1,
      readLength: 1,
      clockKhz: 400,
      timeoutMs: 5000,
      index: 7,
    });
    expect(transport.i2cBus.lastTrace[0]).toEqual({
      type: "config",
      clockKhz: 400,
      timeoutMs: 5000,
      index: 7,
    });
    await client.close();
  });

  it("rejects an out-of-range index inside the simulated device", () => {
    const bus = new MockI2cBus();
    bus.addSlave(new MockRegisterI2cSlave(0x50));
    const base = makeWriteRequest({ accessAddressLength: 0, writeData: new Uint8Array(0), writeLength: 0 });
    expect(bus.execute({ ...base, index: -1 }).status).toBe(I2cStatus.InvalidParameter);
    expect(bus.execute({ ...base, index: 0x100000000 }).status).toBe(I2cStatus.InvalidParameter);
    expect(bus.execute({ ...base, index: 1.5 }).status).toBe(I2cStatus.InvalidParameter);
  });

  it("returns address NACK for unknown slaves", async () => {
    const { client } = await openMock();
    await expect(client.i2cWrite({ slaveAddress: 0x60, data: bytes("01") }))
      .rejects.toMatchObject({ code: ATError.I2cAddressNack, i2cStatus: I2cStatus.AddressNack });
    await expect(client.i2cRead({ slaveAddress: 0x60, readLength: 1 }))
      .rejects.toMatchObject({ code: ATError.I2cAddressNack, i2cStatus: I2cStatus.AddressNack });
    await client.close();
  });

  it("reports NotSupported for clocks above the simulated device limit", async () => {
    const { client } = await openMock();
    await expect(client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("01"),
      clockKhz: 3400,
    })).rejects.toMatchObject({
      code: ATError.I2cNotSupported,
      i2cStatus: I2cStatus.NotSupported,
    });
    await client.close();
  });

  it("surfaces unsupported devices that reply StatusError Cmd", async () => {
    const { client } = await openMock({ i2cSupported: false });
    await expect(client.i2cRead({ slaveAddress: 0x50, readLength: 1 }))
      .rejects.toMatchObject({ code: ATError.Cmd, i2cStatus: I2cStatus.NotSupported });
    await client.close();
  });

  it("supports 10-bit addressing when a 10-bit slave is present", async () => {
    const bus = new MockI2cBus();
    const slave = new MockRegisterI2cSlave(0x155, { tenBit: true, addressWidth: 1 });
    bus.addSlave(slave);
    const { client } = await openMock({ i2cBus: bus });
    await client.i2cWrite({
      slaveAddress: 0x155,
      tenBit: true,
      accessAddress: 0x07,
      accessAddressLength: 1,
      data: bytes("77"),
    });
    expect(slave.memory[0x07]).toBe(0x77);
    const read = await client.i2cRead({
      slaveAddress: 0x155,
      tenBit: true,
      accessAddress: 0x07,
      accessAddressLength: 1,
      readLength: 1,
    });
    expect(Array.from(read)).toEqual([0x77]);

    // A 7-bit slave does not answer a 10-bit request for the same number.
    await expect(client.i2cRead({ slaveAddress: 0x49, tenBit: true, readLength: 1 }))
      .rejects.toMatchObject({ code: ATError.I2cAddressNack, i2cStatus: I2cStatus.AddressNack });
    await client.close();
  });

  it("handles a full 256-byte write and read", async () => {
    const { client } = await openMock();
    const payload = Uint8Array.from({ length: 256 }, (_, index) => index);
    const acknowledged = await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x00,
      accessAddressLength: 1,
      data: payload,
    });
    expect(acknowledged).toBe(256);
    const read = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x00,
      accessAddressLength: 1,
      readLength: 256,
    });
    expect(Array.from(read)).toEqual(Array.from(payload));
    await client.close();
  });

  it("works in encrypted sessions", async () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const client = new PowerWriterClient({ encrypt: true, encryptKey: key, encryptIv: iv });
    await client.open(new MockDeviceTransport({ encryptKey: key, encryptIv: iv }));
    await client.i2cWrite({
      slaveAddress: 0x50,
      accessAddress: 0x40,
      accessAddressLength: 1,
      data: bytes("dec0ade0"),
    });
    const read = await client.i2cRead({
      slaveAddress: 0x50,
      accessAddress: 0x40,
      accessAddressLength: 1,
      readLength: 4,
    });
    expect(hex(read)).toBe("dec0ade0");
    await client.close();
  });

  it("rejects local parameter errors before sending anything", async () => {
    const transport = new RecordingTransport();
    const client = new PowerWriterClient();
    await client.open(transport);
    const invalidCalls: Array<() => Promise<unknown>> = [
      () => client.i2cWrite({ slaveAddress: 0x80, data: new Uint8Array(0) }),
      () => client.i2cTransfer(makeWriteRequest({ flags: 0x04 })),
      () => client.i2cWrite({ slaveAddress: 0x50, accessAddressLength: 5, data: new Uint8Array(0) }),
      () => client.i2cWrite({ slaveAddress: 0x50, accessAddressLength: 1, accessAddress: 0x100, data: new Uint8Array(0) }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(257) }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(0), clockKhz: 3401 }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(0), timeoutMs: 60001 }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(0), index: -1 }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(0), index: 0x100000000 }),
      () => client.i2cWrite({ slaveAddress: 0x50, data: new Uint8Array(0), index: 1.5 }),
      () => client.i2cWrite({ slaveAddress: 0x400, tenBit: true, data: new Uint8Array(0) }),
      () => client.i2cRead({ slaveAddress: 0x50, readLength: 0 }),
      () => client.i2cRead({ slaveAddress: 0x50, readLength: 257 }),
      () => client.i2cRead({ slaveAddress: 0x50, accessAddressLength: 1, accessAddress: 0x100, readLength: 1 }),
      () => client.i2cRead({ slaveAddress: 0x50, readLength: 1, clockKhz: 3401 }),
      () => client.i2cRead({ slaveAddress: 0x50, readLength: 1, index: -1 }),
      () => client.i2cRead({ slaveAddress: 0x50, readLength: 1, index: 0x100000000 }),
      () => client.i2cTransfer(makeWriteRequest({ index: -1 })),
      () => client.i2cTransfer(makeWriteRequest({ index: 0x100000000 })),
    ];
    for (const call of invalidCalls) {
      await expect(call()).rejects.toMatchObject({
        code: ATError.I2cInvalidParameter,
        i2cStatus: I2cStatus.InvalidParameter,
      });
    }
    expect(transport.requests).toHaveLength(0);
    await client.close();
  });

  it("validates malformed 502 responses and unknown statuses", async () => {
    const cases: Array<{
      response: (request: DecodedFrame) => Uint8Array | null;
      call: (client: PowerWriterClient) => Promise<unknown>;
      code: number;
      i2cStatus: number;
    }> = [
      {
        response: () => encodeFrame(Cmd.StatusOK, encodePropertyU32(0)),
        call: (client) => client.i2cRead({ slaveAddress: 0x50, readLength: 1 }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.TransportError,
      },
      {
        response: () => encodeFrame(
          Cmd.RspI2cTransfer,
          encodePropertyI2cTransferResponse({
            status: I2cStatus.Ok,
            writeLength: 0,
            readLength: 1,
            readData: bytes("aa"),
          }).subarray(0, 264),
        ),
        call: (client) => client.i2cRead({ slaveAddress: 0x50, readLength: 1 }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.TransportError,
      },
      {
        response: () => responseFrame({ status: 99 }),
        call: (client) => client.i2cRead({ slaveAddress: 0x50, readLength: 1 }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.Unknown,
      },
      {
        response: () => responseFrame({ status: I2cStatus.Ok, writeLength: 1 }),
        call: (client) => client.i2cWrite({ slaveAddress: 0x50, accessAddress: 0x10, accessAddressLength: 1, data: bytes("0102") }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.TransportError,
      },
      {
        response: () => responseFrame({
          status: I2cStatus.Ok,
          readLength: 2,
          readData: bytes("aabb"),
        }),
        call: (client) => client.i2cRead({ slaveAddress: 0x50, readLength: 4 }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.TransportError,
      },
      {
        response: () => responseFrame({
          status: I2cStatus.Ok,
          writeLength: 1,
          readLength: 1,
          readData: bytes("01"),
        }),
        call: (client) => client.i2cWrite({ slaveAddress: 0x50, accessAddress: 0x10, accessAddressLength: 1, data: bytes("01") }),
        code: ATError.Packet,
        i2cStatus: I2cStatus.TransportError,
      },
    ];
    for (const testCase of cases) {
      const client = new PowerWriterClient();
      await client.open(new ScriptedTransport((request) => testCase.response(request)));
      const error = await testCase.call(client).then(
        () => undefined,
        (reason: unknown) => reason,
      );
      expect(error).toBeInstanceOf(PowerWriterI2cError);
      expect((error as PowerWriterI2cError).code).toBe(testCase.code);
      expect((error as PowerWriterI2cError).i2cStatus).toBe(testCase.i2cStatus);
      await client.close();
    }
  });

  it("maps non-OK 502 statuses to typed errors and keeps partial read bytes", async () => {
    const client = new PowerWriterClient();
    await client.open(new ScriptedTransport(() => responseFrame({
      status: I2cStatus.DataNack,
      readLength: 2,
      readData: bytes("aabb"),
    })));
    const error = await client.i2cRead({ slaveAddress: 0x50, readLength: 4 }).then(
      () => undefined,
      (reason: unknown) => reason,
    );
    expect(error).toBeInstanceOf(PowerWriterI2cError);
    const i2cError = error as PowerWriterI2cError;
    expect(i2cError.code).toBe(ATError.I2cDataNack);
    expect(i2cError.i2cStatus).toBe(I2cStatus.DataNack);
    expect(i2cError.bytes ? hex(i2cError.bytes) : "").toBe("aabb");
    await client.close();
  });

  it("waits base plus device timeout for the 501 response", async () => {
    vi.useFakeTimers();
    try {
      let sent = false;
      const transport: AtTransport = {
        async open() {},
        async close() {},
        async write() {
          sent = true;
        },
      };
      const client = new PowerWriterClient();
      await client.open(transport);
      const outcome = client.i2cWrite({
        slaveAddress: 0x50,
        accessAddress: 0x10,
        accessAddressLength: 1,
        data: bytes("01"),
        timeoutMs: 250,
      }).then(
        () => ({ ok: true as const }),
        (error: unknown) => ({ ok: false as const, error }),
      );
      await vi.advanceTimersByTimeAsync(5249);
      expect(sent).toBe(true);
      let settled = false;
      void outcome.then(() => {
        settled = true;
      });
      await Promise.resolve();
      expect(settled).toBe(false);
      await vi.advanceTimersByTimeAsync(1);
      const result = await outcome;
      expect(result.ok).toBe(false);
      if (!result.ok) {
        expect(result.error).toBeInstanceOf(PowerWriterI2cError);
        expect((result.error as PowerWriterI2cError).code).toBe(ATError.Timeout);
        expect((result.error as PowerWriterI2cError).i2cStatus).toBe(I2cStatus.Timeout);
      }
      await client.close();
    } finally {
      vi.useRealTimers();
    }
  });
});

describe("Renesas RRW30100 mock slave", () => {
  it("supports scratch register read/write and passcode unlock", async () => {
    const { client, transport } = await openMock();
    await writeRenesasRegister(client, 0x10, 0x5a);
    expect(Array.from(await readRenesasRegister(client, 0x10))).toEqual([0x5a]);
    await writeRenesasRegister(client, 0x10, bytes("112233"));
    expect(Array.from(await readRenesasRegister(client, 0x10, 3))).toEqual([0x11, 0x22, 0x33]);
    await unlockRenesas(client, true);
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    expect(renesas.debugMode).toBe(true);
    expect(renesas.unlocked).toBe(true);
    await client.close();
  });

  it("supports byte-mode OTP programming with AND semantics", async () => {
    const { client, transport } = await openMock();
    await unlockRenesas(client, true);
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0x10);
    await programOtpByte(client, 0x0000, 0x5a);
    expect(renesas.otp[0]).toBe(0x5a);
    expect(Array.from(await readRenesasRegister(client, RENESAS_REGISTER.OtpProgramStatus))).toEqual([0x00]);
    expect(Array.from(await readRenesasRegister(client, RENESAS_REGISTER.OtpLengthLow))).toEqual([0x00]);

    await programOtpByte(client, 0x3fbf, 0xa5);
    expect(renesas.otp[0x3fbf]).toBe(0xa5);
    expect(Array.from(await otpReadWord(client, 0x3fbf >> 2))).toEqual([0xff, 0xff, 0xff, 0xa5]);

    await programOtpByte(client, 0x0010, 0xf0);
    await programOtpByte(client, 0x0010, 0x3c);
    expect(renesas.otp[0x10]).toBe(0x30);

    await programOtpByte(client, 16324, 0x42);
    expect(renesas.otp[16324]).toBe(0x42);

    await programOtpByte(client, 0xffff, 0x00);
    const status = await readRenesasRegister(client, RENESAS_REGISTER.OtpProgramStatus);
    expect(status[0] & 0x20).toBe(0x20);
    await client.close();
  });

  it("requires unlock before byte-mode OTP programming", async () => {
    const { client, transport } = await openMock();
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0x10);
    await programOtpByte(client, 0x0000, 0x12);
    expect(renesas.otp[0]).toBe(0xff);
    const status = await readRenesasRegister(client, RENESAS_REGISTER.OtpProgramStatus);
    expect(status[0] & 0x20).toBe(0x20);
    await client.close();
  });

  it("supports OTP read words and zero-fills out-of-range addresses", async () => {
    const { client, transport } = await openMock();
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    renesas.otp.set(bytes("1122334455667788"), 0x40);
    await unlockRenesas(client, false);
    expect(Array.from(await otpReadWord(client, 0x10))).toEqual([0x11, 0x22, 0x33, 0x44]);
    expect(Array.from(await otpReadWord(client, 0x11))).toEqual([0x55, 0x66, 0x77, 0x88]);
    expect(Array.from(await otpReadWord(client, 0x3fff))).toEqual([0, 0, 0, 0]);
    await client.close();
  });

  it("supports RAM-mode OTP programming including the 2048-byte chunk boundary", async () => {
    const { client, transport } = await openMock();
    await unlockRenesas(client, false);
    const payload = Uint8Array.from({ length: 16 }, (_, index) => 0x10 + index);
    const length = payload.length - 1;
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpLengthHigh, (length >> 8) & 0xff);
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpLengthLow, length & 0xff);
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0xe0);
    for (let offset = 0; offset < payload.length; offset += 4) {
      await writeRenesasRegister(client, RENESAS_REGISTER.OtpData, payload.subarray(offset, offset + 4));
    }
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    expect(Array.from(renesas.otp.subarray(0, payload.length))).toEqual(Array.from(payload));
    expect(Array.from(await readRenesasRegister(client, RENESAS_REGISTER.OtpBufferStatus))).toEqual([0xc0]);
    expect(Array.from(await otpReadWord(client, 0))).toEqual(Array.from(payload.subarray(0, 4)));
    await client.close();

    // Chunk boundary check directly against the bus to keep the test fast.
    const bus = new MockI2cBus();
    const slave = new MockRenesasRrw30100Slave();
    bus.addSlave(slave);
    const renesasClient = new PowerWriterClient();
    await renesasClient.open(new MockDeviceTransport({ i2cBus: bus }));
    await unlockRenesas(renesasClient, false);
    const bigPayload = Uint8Array.from({ length: 2052 }, (_, index) => (index * 7 + 3) & 0xff);
    const bigLength = bigPayload.length - 1;
    await writeRenesasRegister(renesasClient, RENESAS_REGISTER.OtpLengthHigh, (bigLength >> 8) & 0xff);
    await writeRenesasRegister(renesasClient, RENESAS_REGISTER.OtpLengthLow, bigLength & 0xff);
    await writeRenesasRegister(renesasClient, RENESAS_REGISTER.OtpCommand, 0xe0);
    for (let offset = 0; offset < 2048; offset += 4) {
      await writeRenesasRegister(renesasClient, RENESAS_REGISTER.OtpData, bigPayload.subarray(offset, offset + 4));
    }
    const firstStatus = (await readRenesasRegister(renesasClient, RENESAS_REGISTER.OtpBufferStatus))[0];
    expect(firstStatus & 0x80).toBe(0x80);
    expect(firstStatus & 0x40).toBe(0);
    for (let offset = 2048; offset < bigPayload.length; offset += 4) {
      await writeRenesasRegister(renesasClient, RENESAS_REGISTER.OtpData, bigPayload.subarray(offset, offset + 4));
    }
    expect(Array.from(await readRenesasRegister(renesasClient, RENESAS_REGISTER.OtpBufferStatus))).toEqual([0xc0]);
    expect(Array.from(slave.otp.subarray(0, bigPayload.length))).toEqual(Array.from(bigPayload));
    await renesasClient.close();
  });

  it("requires unlock before RAM-mode OTP programming", async () => {
    const { client, transport } = await openMock();
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpLengthHigh, 0x00);
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpLengthLow, 0x03);
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0xe0);
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpData, bytes("01020304"));
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    expect(Array.from(renesas.otp.subarray(0, 4))).toEqual([0xff, 0xff, 0xff, 0xff]);
    await client.close();
  });

  it("supports CRC check success, mismatch and an all-0xFF image", async () => {
    const payload = Uint8Array.from({ length: 64 }, (_, index) => (index * 3) & 0xff);
    const image = MockRenesasRrw30100Slave.buildOtpImage(payload);
    expect(image.length).toBe(RENESAS_OTP_SIZE);
    const slave = new MockRenesasRrw30100Slave(RENESAS_SLAVE_ADDRESS, { otpImage: image });
    const bus = new MockI2cBus();
    bus.addSlave(slave);
    const { client } = await openMock({ i2cBus: bus });
    await unlockRenesas(client, false);

    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0xa0);
    expect(Array.from(await readRenesasRegister(client, RENESAS_REGISTER.OtpCommand))).toEqual([RENESAS_CRC_STATUS.Succeed]);
    const storedCrc = new DataView(image.buffer, image.byteOffset + 16320, 4).getUint32(0, true);
    const readCrc = await readRenesasRegister(client, RENESAS_REGISTER.OtpCrc, 4);
    expect(new DataView(readCrc.buffer, readCrc.byteOffset, 4).getUint32(0, true)).toBe(storedCrc);

    slave.otp[10] ^= 0x01;
    await writeRenesasRegister(client, RENESAS_REGISTER.OtpCommand, 0xa0);
    expect(Array.from(await readRenesasRegister(client, RENESAS_REGISTER.OtpCommand))).toEqual([RENESAS_CRC_STATUS.Fail]);
    await client.close();

    // A fresh all-0xFF OTP image has no valid stored CRC.
    const fresh = new MockRenesasRrw30100Slave();
    const freshBus = new MockI2cBus();
    freshBus.addSlave(fresh);
    const freshMock = await openMock({ i2cBus: freshBus });
    await unlockRenesas(freshMock.client, false);
    await writeRenesasRegister(freshMock.client, RENESAS_REGISTER.OtpCommand, 0xa0);
    expect(Array.from(await readRenesasRegister(freshMock.client, RENESAS_REGISTER.OtpCommand)))
      .toEqual([RENESAS_CRC_STATUS.Fail]);
    await freshMock.client.close();
  });

  it("reports register/data NACK through the bus fault hook", async () => {
    const { client, transport } = await openMock();
    const renesas = transport.i2cBus.slaves[0] as MockRenesasRrw30100Slave;
    renesas.nackWriteIndex = 0;
    await expect(client.i2cWrite({
      slaveAddress: RENESAS_SLAVE_ADDRESS,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("5a"),
    })).rejects.toMatchObject({ code: ATError.I2cAccessNack, i2cStatus: I2cStatus.AccessNack });

    renesas.nackWriteIndex = 1;
    await expect(client.i2cWrite({
      slaveAddress: RENESAS_SLAVE_ADDRESS,
      accessAddress: 0x10,
      accessAddressLength: 1,
      data: bytes("5a"),
    })).rejects.toMatchObject({ code: ATError.I2cDataNack, i2cStatus: I2cStatus.DataNack });
    renesas.nackWriteIndex = null;
    await client.close();
  });
});
