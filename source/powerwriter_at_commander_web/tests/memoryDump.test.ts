import { describe, expect, it } from "vitest";
import { formatMemoryDump } from "../src/components/Common";

describe("memory dump formatting", () => {
  it("renders the address, 16 bytes per line, and ASCII columns", () => {
    const data = new Uint8Array([
      0xd8, 0x14, 0x00, 0x20, 0x9d, 0xeb, 0x00, 0x08,
      0x35, 0xeb, 0x00, 0x08, 0x37, 0xeb, 0x00, 0x08,
    ]);
    expect(formatMemoryDump(data, 0x08000000)).toBe(
      "08000000  D8 14 00 20 9D EB 00 08 35 EB 00 08 37 EB 00 08  |... ....5...7...|",
    );
  });

  it("continues at the next address and pads a partial line", () => {
    const data = new Uint8Array([
      0xd8, 0x14, 0x00, 0x20, 0x9d, 0xeb, 0x00, 0x08,
      0x35, 0xeb, 0x00, 0x08, 0x37, 0xeb, 0x00, 0x08,
      0x39,
    ]);
    const lines = formatMemoryDump(data, 0x08000000).split("\n");
    expect(lines).toHaveLength(2);
    expect(lines[1].startsWith("08000010  39 ")).toBe(true);
    expect(lines[1].endsWith("  |9|")).toBe(true);
    expect(lines[1].indexOf("|")).toBe(59);
  });
});
