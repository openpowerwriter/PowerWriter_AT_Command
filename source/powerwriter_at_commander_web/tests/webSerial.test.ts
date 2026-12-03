import { describe, expect, it } from "vitest";
import {
  isPowerWriterPort,
  POWERWRITER_USB_IDS,
} from "../src/transport/webSerial";

function port(vendorId?: number, productId?: number) {
  return {
    getInfo: () => ({ usbVendorId: vendorId, usbProductId: productId }),
  } as never;
}

describe("PowerWriter port filter", () => {
  it("accepts every supported PowerWriter VID/PID", () => {
    for (const id of POWERWRITER_USB_IDS) {
      expect(isPowerWriterPort(port(id.vendorId, id.productId))).toBe(true);
    }
  });

  it("accepts the 0483:574E dual-serial family", () => {
    expect(isPowerWriterPort(port(0x0483, 0x574e))).toBe(true);
  });

  it("rejects other USB devices", () => {
    expect(isPowerWriterPort(port(0x1234, 0x5678))).toBe(false);
    expect(isPowerWriterPort(port(0x0483, 0x5740))).toBe(false);
    expect(isPowerWriterPort(port())).toBe(false);
  });
});
