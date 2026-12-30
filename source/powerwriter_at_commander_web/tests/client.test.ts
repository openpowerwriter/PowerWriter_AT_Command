import { describe, expect, it } from "vitest";
import { PowerWriterClient } from "../src/core/client";
import { Cmd, ResetType } from "../src/core/constants";
import { MockDeviceTransport } from "../src/transport/mock";

function bytes(hex: string): Uint8Array {
  return Uint8Array.from(hex.match(/.{2}/g)!.map((value) => Number.parseInt(value, 16)));
}

describe("PowerWriterClient", () => {
  it("logs raw TX and RX frame bytes", async () => {
    const messages: string[] = [];
    const client = new PowerWriterClient({
      log: (_level, message) => messages.push(message),
    });
    await client.open(new MockDeviceTransport());
    await client.getWriterInfo();
    await client.close();
    expect(messages.some((message) => message.startsWith("TX cmd=") && message.includes("data=50 57 41 54"))).toBe(true);
    expect(messages.some((message) => message.startsWith("RX cmd=") && message.includes("data=50 57 41 54"))).toBe(true);
  });

  it("reads information and configuration", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport());
    const info = await client.getWriterInfo();
    expect(info.oem).toBe("PWX1");
    expect(info.sn).toContain("DEMO");
    const config = await client.getWriterConfig();
    expect(config.targetModel).toBe("DemoModel");
    await client.close();
  });

  it("handles online operations", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport());
    await client.targetConnect();
    expect(await client.targetStatus()).toBe(true);
    const id = await client.targetGetId();
    expect(id.data).toHaveLength(12);
    const read = await client.targetRead(0x20001000, 12);
    expect(read).toHaveLength(12);
    await client.targetWrite(0x08001000, new Uint8Array([1, 2, 3, 4]), true);
    const written = await client.targetRead(0x08001000, 4);
    expect(Array.from(written)).toEqual([1, 2, 3, 4]);
    await client.targetReset(ResetType.HwCoreReset);
    await client.close();
  });

  it("loads a project and reports status", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport());
    await client.projectLoad("demo.pkg", new Uint8Array(600).fill(0x5a), "", undefined);
    const project = await client.projectInfo();
    expect(project.active).toBe(true);
    expect(project.size).toBe(600);
    await client.offlineStart();
    const status = await client.offlineStatus();
    expect([0, 1, 2]).toContain(status.state);
    await client.close();
  });

  it("supports encrypted sessions", async () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const client = new PowerWriterClient({ encrypt: true, encryptKey: key, encryptIv: iv });
    await client.open(new MockDeviceTransport({ encryptKey: key, encryptIv: iv }));
    const info = await client.getWriterInfo();
    expect(info.oem).toBe("PWX1");
    await client.close();
  });

  it("sends broadcast data", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport());
    const response = await client.broadcast(new TextEncoder().encode("hello"), 0, false, true);
    expect(Array.from(response?.data ?? [])).toEqual(Array.from(new TextEncoder().encode("hello")));
    await client.close();
  });

  it("reads extended project info over blob chunks and restarts after completion", async () => {
    const firmwares = Array.from({ length: 24 }, (_, index) => ({
      flashAddr: 0x08000000 + index * 0x1000,
      flashSize: 0x1000 + index,
      originDataCrc32: 0x1000 + index,
      originDataChecksum: BigInt(index) + 0x0102030405060708n,
      firmwareName: index === 0
        ? `long_${"x".repeat(300)}.bin`
        : `firmware_${index}_`.padEnd(60, "x"),
    }));
    const transport = new MockDeviceTransport({
      projectInfo: {
        protocol: "blob",
        active: true,
        size: 23602,
        crc32: 0xFAFEF9BE,
        projectName: "测试工程.pkg",
        disableReadable: 1,
        optionByteChecksum: 0xaabbccdd,
        totalChecksum: 0x1122334455667788n,
        firmwares,
      },
    });
    const client = new PowerWriterClient();
    await client.open(transport);
    const info = await client.projectInfo();
    expect(info.legacy).toBe(false);
    expect(info.active).toBe(true);
    expect(info.size).toBe(23602);
    expect(info.crc32).toBe(0xFAFEF9BE);
    expect(info.projectName).toBe("测试工程.pkg");
    expect(info.disableReadable).toBe(1);
    expect(info.optionByteChecksum).toBe(0xaabbccdd);
    expect(info.firmwaresCount).toBe(24);
    expect(info.totalChecksum).toBe(0x1122334455667788n);
    expect(info.firmwares).toHaveLength(24);
    expect(info.firmwares[0].firmwareName).toBe(firmwares[0].firmwareName);
    expect(info.firmwares[0].originDataChecksum).toBe(firmwares[0].originDataChecksum);
    // The mock restarts the blob from the beginning when queried again.
    const again = await client.projectInfo();
    expect(again.projectName).toBe(info.projectName);
    expect(again.firmwaresCount).toBe(24);
    await client.close();
  });

  it("updates mock project info after loading a project", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport({
      projectInfo: {
        protocol: "blob",
        active: true,
        size: 23602,
        crc32: 0xFAFEF9BE,
        projectName: "old.pkg",
        disableReadable: 1,
      },
    }));
    const before = await client.projectInfo();
    expect(before.active).toBe(true);
    expect(before.size).toBe(23602);
    expect(before.projectName).toBe("old.pkg");
    await client.projectLoad("new.pkg", new Uint8Array(600).fill(0x5a), "", undefined);
    const after = await client.projectInfo();
    expect(after.active).toBe(true);
    expect(after.size).toBe(600);
    expect(after.projectName).toBe("new.pkg");
    await client.close();
  });

  it("reads legacy project info with empty extended fields", async () => {
    const client = new PowerWriterClient();
    await client.open(new MockDeviceTransport());
    const info = await client.projectInfo();
    expect(info.legacy).toBe(true);
    expect(info.projectName).toBe("");
    expect(info.firmwares).toEqual([]);
    await client.close();
  });

  it("rejects an unencrypted client against an encrypted device", async () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const client = new PowerWriterClient({ timeoutMs: 200 });
    await client.open(new MockDeviceTransport({ encryptKey: key, encryptIv: iv }));
    await expect(client.getWriterInfo()).rejects.toThrow();
    await client.close();
  });
});
