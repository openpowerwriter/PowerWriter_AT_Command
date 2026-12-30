import { describe, expect, it } from "vitest";
import { I2cStatus } from "../src/core/constants";
import {
  ATError,
  PowerWriterError,
  PowerWriterI2cError,
  describeError,
  errorName,
  formatError,
  formatErrorCode,
} from "../src/core/errors";

describe("AT error table and formatting", () => {
  it("contains every shared E_ATCmdError code with a name and description", () => {
    const codes = Object.values(ATError);
    expect(codes).toHaveLength(251);
    expect(new Set(codes).size).toBe(codes.length);
    for (const code of codes) {
      if (code !== ATError.Unknown) {
        expect(describeError(code)).not.toMatch(/^Unknown error/);
      }
      expect(errorName(code)).not.toBe("Unknown");
    }
  });

  it("formats [XXXX] ： description with at least four uppercase hex digits", () => {
    expect(formatErrorCode(ATError.I2cAddressNack)).toBe("0BBD");
    expect(formatErrorCode(0xffff)).toBe("FFFF");
    expect(formatError(ATError.I2cAddressNack))
      .toBe("[0BBD] ： I2C slave address was not acknowledged (NACK)");
    expect(formatError(ATError.None)).toBe("[0000] ： No error");
  });

  it("formats PowerWriterError messages and preserves the numeric code", () => {
    const plain = new PowerWriterError(ATError.I2cAddressNack);
    expect(plain.code).toBe(3005);
    expect(plain.message)
      .toBe("[0BBD] ： I2C slave address was not acknowledged (NACK)");

    const withDetail = new PowerWriterError(ATError.Port, "Device not connected");
    expect(withDetail.code).toBe(38);
    expect(withDetail.message)
      .toBe("[0026] ： Communication port error (Device not connected)");

    const i2c = new PowerWriterI2cError(ATError.I2cAddressNack, I2cStatus.AddressNack);
    expect(i2c.code).toBe(3005);
    expect(i2c.i2cStatus).toBe(I2cStatus.AddressNack);
    expect(i2c.message).toBe(
      "[0BBD] ： I2C slave address was not acknowledged (NACK) " +
      "(I2C status 2: slave address not acknowledged (NACK))",
    );
  });

  it("returns Unknown for out-of-range codes", () => {
    expect(describeError(12345)).toBe("Unknown error (0x00003039)");
    expect(errorName(12345)).toBe("Unknown");
  });
});
