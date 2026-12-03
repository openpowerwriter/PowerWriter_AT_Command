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

  it("rejects an unencrypted client against an encrypted device", async () => {
    const key = bytes("00112233445566778899aabbccddeeff");
    const iv = bytes("0102030405060708090a0b0c0d0e0f10");
    const client = new PowerWriterClient({ timeoutMs: 200 });
    await client.open(new MockDeviceTransport({ encryptKey: key, encryptIv: iv }));
    await expect(client.getWriterInfo()).rejects.toThrow();
    await client.close();
  });
});
