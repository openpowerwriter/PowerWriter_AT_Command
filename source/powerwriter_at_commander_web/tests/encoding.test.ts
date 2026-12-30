import { describe, expect, it } from "vitest";
import { decodeProjectName, encodeProjectName } from "../src/core/textEncoding";

describe("project name encoding", () => {
  it("uses UTF-8 for PWX1 auto mode", () => {
    expect(Array.from(encodeProjectName("测试", "auto", "PWX1"))).toEqual([0xe6, 0xb5, 0x8b, 0xe8, 0xaf, 0x95]);
  });

  it("uses GBK for PW200/PW300 auto mode", () => {
    expect(Array.from(encodeProjectName("测试", "auto", "PW200"))).toEqual([0xb2, 0xe2, 0xca, 0xd4]);
  });

  it("allows explicit GBK and UTF-8", () => {
    expect(Array.from(encodeProjectName("测试", "gbk"))).toEqual([0xb2, 0xe2, 0xca, 0xd4]);
    expect(Array.from(encodeProjectName("测试", "utf-8"))).toEqual([0xe6, 0xb5, 0x8b, 0xe8, 0xaf, 0x95]);
  });

  it("auto-detects UTF-8 and GBK device names", () => {
    expect(decodeProjectName(new Uint8Array([0xe6, 0xb5, 0x8b, 0xe8, 0xaf, 0x95, 0x00]))).toBe("测试");
    expect(decodeProjectName(new Uint8Array([0xb2, 0xe2, 0xca, 0xd4, 0x00]))).toBe("测试");
    expect(decodeProjectName(new Uint8Array([0x61, 0x2e, 0x70, 0x6b, 0x67, 0x00]))).toBe("a.pkg");
  });
});
