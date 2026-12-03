import { describe, expect, it } from "vitest";
import { aesCbcDecrypt, aesCbcEncrypt, aes128Init, aesEncryptBlock } from "../src/core/aes";
import { crc32 } from "../src/core/crc32";
import { Cmd, ResetType } from "../src/core/constants";
import {
  FrameParser,
  decodeFrame,
  decodeWriterInfo,
  encodeFrame,
  encodePropertyLoadProjectSend,
  encodePropertyRead,
  encodePropertyU32,
  encodePropertyWriterInfo,
} from "../src/core/protocol";

function bytes(hex: string): Uint8Array {
  return Uint8Array.from(hex.match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)));
}

function hex(data: Uint8Array): string {
  return Array.from(data, (value) => value.toString(16).padStart(2, "0")).join("");
}

describe("CRC32", () => {
  it("matches the standard check value", () => {
    expect(crc32(new TextEncoder().encode("123456789"))).toBe(0xcbf43926);
  });
});

describe("AES-128", () => {
  it("matches the FIPS-197 block vector", () => {
    const context = aes128Init(bytes("000102030405060708090a0b0c0d0e0f"));
    const encrypted = aesEncryptBlock(context, bytes("00112233445566778899aabbccddeeff"));
    expect(hex(encrypted)).toBe("69c4e0d86a7b0430d8cdb78070b4c55a");
  });

  it("round-trips CBC data", () => {
    const key = bytes("000102030405060708090a0b0c0d0e0f");
    const iv = bytes("0f0e0d0c0b0a09080706050403020100");
    const plain = bytes("00112233445566778899aabbccddeeff102030405060708090a0b0c0d0e0f001");
    const encrypted = aesCbcEncrypt(plain, key, iv);
    expect(hex(encrypted)).not.toBe(hex(plain));
    expect(hex(aesCbcDecrypt(encrypted, key, iv))).toBe(hex(plain));
  });
});

describe("frame codec", () => {
  it("encodes and decodes a plain frame", () => {
    const frame = encodeFrame(Cmd.GetWriterInfo, encodePropertyWriterInfo());
    expect(frame.length).toBe(24);
    const decoded = decodeFrame(frame);
    expect(decoded.command).toBe(Cmd.GetWriterInfo);
    expect(decoded.commandSize).toBe(4);
    expect(decoded.property.length).toBe(4);
  });

  it("encodes and decodes an encrypted frame", () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const frame = encodeFrame(Cmd.ReadTargetMemory, encodePropertyRead(0x08000000, 256), {
      encryptKey: key,
      encryptIv: iv,
    });
    expect((frame.length - 12) % 16).toBe(0);
    const decoded = decodeFrame(frame, { encryptKey: key, encryptIv: iv });
    expect(decoded.command).toBe(Cmd.ReadTargetMemory);
    expect(decoded.property.length).toBe(8);
    const view = new DataView(decoded.property.buffer, decoded.property.byteOffset, decoded.property.byteLength);
    expect(view.getUint32(0, true)).toBe(0x08000000);
    expect(view.getUint32(4, true)).toBe(256);
  });

  it("parses fragmented frames and resynchronizes after noise", () => {
    const frame = encodeFrame(Cmd.GetWriterInfo, encodePropertyWriterInfo());
    const parser = new FrameParser();
    expect(parser.feed(new Uint8Array([0x00, 0x50, 0x57]))).toHaveLength(0);
    const result = parser.feed(new Uint8Array([0x41, 0x54, ...frame]));
    expect(result).toHaveLength(1);
    expect(result[0].command).toBe(Cmd.GetWriterInfo);
  });

  it("rejects a corrupted CRC", () => {
    const frame = encodeFrame(Cmd.GetWriterInfo, encodePropertyWriterInfo());
    frame[frame.length - 1] ^= 0xff;
    expect(() => decodeFrame(frame)).toThrow(/CRC/);
  });

  it("decodes a writer-info response", () => {
    const property = new Uint8Array(64);
    property.set(new TextEncoder().encode("PW200"), 0);
    property.set(new TextEncoder().encode("SN123456"), 8);
    property.set(new TextEncoder().encode("1.2"), 40);
    const decoded = decodeWriterInfo(property);
    expect(decoded.oem).toBe("PW200");
    expect(decoded.sn).toBe("SN123456");
  });

  it("sends the fixed-size project block property", () => {
    const property = encodePropertyLoadProjectSend(0, new Uint8Array([1, 2, 3]));
    expect(property.length).toBe(264);
    expect(new DataView(property.buffer).getUint32(4, true)).toBe(3);
  });

  it("keeps reset command properties as little-endian u32", () => {
    const frame = encodeFrame(Cmd.TargetReset, encodePropertyU32(ResetType.HwCoreReset));
    const decoded = decodeFrame(frame);
    expect(new DataView(decoded.property.buffer, decoded.property.byteOffset, 4).getUint32(0, true)).toBe(3);
  });
});

describe("golden frames from the real device", () => {
  const cases: Array<[string, Uint8Array, Uint8Array]> = [
    ["write-prepare", encodeFrame(Cmd.WriteTargetMemoryPrepare, encodePropertyU32(256)), bytes("50574154180000006c00000004000000000100008535bb9f")],
    ["erase-sector", encodeFrame(Cmd.EraseTargetSectors, encodePropertyRead(0x08001000, 0x400)), bytes("505741541c0000006b000000080000000010000800040000026d2cfe")],
    ["ob-write-vendor", encodeFrame(Cmd.WriteTargetVendorOptionByte, encodePropertyU32(0)), bytes("5057415418000000700000000400000000000000cfff6b97")],
    ["reset", encodeFrame(Cmd.TargetReset, encodePropertyU32(ResetType.HwCoreReset)), bytes("5057415418000000720000000400000003000000becee569")],
    ["broadcast", encodeFrame(Cmd.Broadcast, (() => {
      const data = new Uint8Array([0, 0, 0, 0, 0, 5, 0, 0, 0, 104, 101, 108, 108, 111]);
      return data;
    })()), bytes("5057415422000000900100000e00000000000000000500000068656c6c6f5aeabddb")],
  ];

  for (const [name, actual, expected] of cases) {
    it(`matches ${name}`, () => {
      expect(hex(actual)).toBe(hex(expected));
    });
  }
});
