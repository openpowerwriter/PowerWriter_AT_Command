import { describe, expect, it } from "vitest";
import { aesCbcDecrypt, aesCbcEncrypt, aes128Init, aesEncryptBlock } from "../src/core/aes";
import { crc32 } from "../src/core/crc32";
import { Cmd, ResetType } from "../src/core/constants";
import {
  FrameParser,
  decodeFrame,
  decodeProjectInfo,
  decodeProjectInfoBlobChunk,
  decodeProjectInfoObject,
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

describe("project info object codec", () => {
  function buildObject(options: {
    projectName: Uint8Array;
    firmwares?: Array<{ name: Uint8Array; flashAddr?: number; flashSize?: number; crc32?: number; checksum?: bigint }>;
    totalChecksum?: bigint;
  }): Uint8Array {
    const firmwares = options.firmwares ?? [];
    const total = 28 + options.projectName.length +
      firmwares.reduce((sum, firmware) => sum + 24 + firmware.name.length, 0);
    const blob = new Uint8Array(total);
    const view = new DataView(blob.buffer);
    blob[0] = 1;
    blob[1] = 1;
    view.setUint16(2, options.projectName.length, true);
    view.setUint32(4, 0x12345678, true);
    view.setUint32(8, 0x9abcdef0, true);
    view.setUint32(12, 0xaabbccdd, true);
    view.setUint32(16, firmwares.length, true);
    view.setBigUint64(20, options.totalChecksum ?? 0x1122334455667788n, true);
    let cursor = 28;
    blob.set(options.projectName, cursor);
    cursor += options.projectName.length;
    for (const firmware of firmwares) {
      view.setUint32(cursor, firmware.flashAddr ?? 0x08000000, true);
      view.setUint32(cursor + 4, firmware.flashSize ?? 0x1000, true);
      view.setUint32(cursor + 8, firmware.crc32 ?? 0x13579bdf, true);
      view.setBigUint64(cursor + 12, firmware.checksum ?? 0x0102030405060708n, true);
      view.setUint32(cursor + 20, firmware.name.length, true);
      cursor += 24;
      blob.set(firmware.name, cursor);
      cursor += firmware.name.length;
    }
    return blob;
  }

  it("keeps legacy responses compatible with empty extended fields", () => {
    const property = new Uint8Array(9);
    property[0] = 1;
    new DataView(property.buffer).setUint32(1, 4096, true);
    new DataView(property.buffer).setUint32(5, 0x11223344, true);
    const info = decodeProjectInfo(property);
    expect(info.active).toBe(true);
    expect(info.size).toBe(4096);
    expect(info.crc32).toBe(0x11223344);
    expect(info.legacy).toBe(true);
    expect(info.projectName).toBe("");
    expect(info.firmwares).toEqual([]);
    expect(info.totalChecksum).toBe(0n);
  });

  it("decodes a UTF-8 object with multiple firmware entries", () => {
    const name = new TextEncoder().encode("测试工程.pkg");
    const projectName = new Uint8Array(name.length + 1);
    projectName.set(name);
    const fwName = new TextEncoder().encode("用户固件.bin");
    const firmwareName = new Uint8Array(fwName.length + 1);
    firmwareName.set(fwName);
    const blob = buildObject({
      projectName,
      firmwares: [{ name: firmwareName }],
    });
    const info = decodeProjectInfoObject(blob);
    expect(info.legacy).toBe(false);
    expect(info.projectName).toBe("测试工程.pkg");
    expect(Array.from(info.projectNameBytes)).toEqual(Array.from(name));
    expect(info.projectNameLength).toBe(name.length + 1);
    expect(info.size).toBe(0x12345678);
    expect(info.crc32).toBe(0x9abcdef0);
    expect(info.disableReadable).toBe(1);
    expect(info.optionByteChecksum).toBe(0xaabbccdd);
    expect(info.firmwaresCount).toBe(1);
    expect(info.totalChecksum).toBe(0x1122334455667788n);
    expect(info.firmwares).toHaveLength(1);
    expect(info.firmwares[0].firmwareName).toBe("用户固件.bin");
    expect(info.firmwares[0].originDataChecksum).toBe(0x0102030405060708n);
    expect(info.firmwares[0].flashAddr).toBe(0x08000000);
  });

  it("auto-detects GBK project and firmware names", () => {
    const projectName = new Uint8Array([0xb2, 0xe2, 0xca, 0xd4, 0x00]);
    const firmwareName = new Uint8Array([0xb9, 0xcc, 0xbc, 0xfe, 0x00]);
    const info = decodeProjectInfoObject(buildObject({
      projectName,
      firmwares: [{ name: firmwareName }],
    }));
    expect(info.projectName).toBe("测试");
    expect(info.projectNameBytes).toEqual(new Uint8Array([0xb2, 0xe2, 0xca, 0xd4]));
    expect(info.firmwares[0].firmwareName).toBe("固件");
    expect(info.firmwares[0].firmwareNameBytes).toEqual(new Uint8Array([0xb9, 0xcc, 0xbc, 0xfe]));
  });

  it("decodes blob chunks and rejects inconsistent sizes", () => {
    const property = new Uint8Array(12 + 3);
    const view = new DataView(property.buffer);
    view.setUint32(0, 100, true);
    view.setUint32(4, 3, true);
    view.setUint32(8, 3, true);
    property.set([1, 2, 3], 12);
    expect(decodeProjectInfoBlobChunk(property)).toEqual({
      totalSize: 100,
      sendedSize: 3,
      packSize: 3,
      data: new Uint8Array([1, 2, 3]),
    });
    view.setUint32(8, 4, true);
    expect(() => decodeProjectInfoBlobChunk(property)).toThrow(/pack size/);
  });

  it("accepts many firmware entries and long names without fixed limits", () => {
    const longName = new TextEncoder().encode("long_" + "x".repeat(400) + ".bin");
    const longNameWithNul = new Uint8Array(longName.length + 1);
    longNameWithNul.set(longName);
    const firmwares = Array.from({ length: 24 }, (_, index) => ({
      name: index === 0
        ? longNameWithNul
        : new TextEncoder().encode(`fw_${index}.bin\u0000`),
      flashAddr: 0x08000000 + index,
    }));
    const info = decodeProjectInfoObject(buildObject({
      projectName: new Uint8Array([0x64, 0x65, 0x6d, 0x6f, 0x2e, 0x70, 0x6b, 0x67, 0x00]),
      firmwares,
    }));
    expect(info.firmwaresCount).toBe(24);
    expect(info.firmwares).toHaveLength(24);
    expect(info.firmwares[0].firmwareName).toBe("long_" + "x".repeat(400) + ".bin");
    expect(info.firmwares[0].firmwareNameBytes.length).toBe(longName.length);
    expect(info.firmwares[23].firmwareName).toBe("fw_23.bin");
  });

  it("rejects malformed project info objects", () => {
    const missingNul = buildObject({ projectName: new TextEncoder().encode("a\u0000") });
    missingNul[28 + 1] = 0x62;
    expect(() => decodeProjectInfoObject(missingNul)).toThrow(/NUL/);

    const valid = buildObject({ projectName: new Uint8Array([0x61, 0x00]) });
    const withTrailing = new Uint8Array(valid.length + 1);
    withTrailing.set(valid);
    expect(() => decodeProjectInfoObject(withTrailing)).toThrow(/trailing/);

    const impossible = valid.slice();
    new DataView(impossible.buffer).setUint32(16, 0xffffffff, true);
    expect(() => decodeProjectInfoObject(impossible)).toThrow(/truncated/);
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
