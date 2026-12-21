/**
 * Software I2C bus and slaves used by the demo/mock transport.
 *
 * The models mirror powerwriter_at_commander_python/tools/renesas_i2c_sim.py
 * at the access-address/transaction level:
 * - MockI2cBus validates ATCmdI2cTransfer requests with the same field rules
 *   as the firmware, emulates 7-bit/10-bit addressing, access-address/data NACK,
 *   Repeated START versus STOP+START, address NACK for unknown slaves and
 *   clock/feature support checks.
 * - MockRegisterI2cSlave is a conventional register/memory slave with an
 *   auto-incrementing pointer (default 256-byte memory at 0x50).
 * - MockRenesasRrw30100Slave models the Renesas RRW30100 / Stanford HV OTP
 *   protocol used by the custom socket boards: passcode unlock, byte-mode OTP
 *   programming (0x46=0x10), RAM-mode OTP programming (0x46=0xE0), OTP read
 *   (0x46=0x20) and CRC check (0x46=0xA0).
 *
 * Scope limitation: this is a functional register-level simulation for demo
 * mode and unit tests. It does not model analog OTP voltage/timing
 * requirements or every internal detail of the real silicon.
 */

import {
  I2C_10BIT_ADDRESS_MAX,
  I2C_7BIT_ADDRESS_MAX,
  I2C_CLOCK_MAX_KHZ,
  I2C_DEFAULT_CLOCK_KHZ,
  I2C_DEFAULT_TIMEOUT_MS,
  I2C_INDEX_MAX,
  I2C_PAGE_SIZE,
  I2C_ACCESS_ADDRESS_MAX_BYTES,
  I2C_TIMEOUT_MAX_MS,
  I2cFlag,
  I2cStatus,
} from "../core/constants";
import { crc32 } from "../core/crc32";
import {
  I2cTransferRequest,
  I2cTransferResponse,
} from "../core/protocol";

/** Renesas RRW30100 7-bit I2C slave address. */
export const RENESAS_SLAVE_ADDRESS = 0x49;
/** OTP bytes covered by the stored CRC32, including the CRC32 itself. */
export const RENESAS_OTP_TOTAL_BYTES = 16324;
/** Length of the FUSE area following the OTP + CRC image. */
export const RENESAS_FUSE_LENGTH = 19;
/** Complete simulated OTP array size (OTP + CRC + FUSE). */
export const RENESAS_OTP_SIZE = RENESAS_OTP_TOTAL_BYTES + RENESAS_FUSE_LENGTH;

export const RENESAS_REGISTER = {
  CpuControl: 0x01,
  OtpKey1: 0x31,
  OtpKey2: 0x32,
  OtpProgramStatus: 0x33,
  OtpLengthHigh: 0x36,
  OtpLengthLow: 0x37,
  OtpData: 0x40,
  OtpAddressLow: 0x44,
  OtpAddressHigh: 0x45,
  OtpCommand: 0x46,
  OtpBufferStatus: 0x48,
  OtpCrc: 0x52,
} as const;

export const RENESAS_COMMAND = {
  OtpWriteByte: 0x10,
  OtpRead: 0x20,
  OtpWriteRam: 0xe0,
  CrcCheck: 0xa0,
} as const;

export const RENESAS_CRC_STATUS = {
  InProgress: 0xa0,
  Succeed: 0xa6,
  Fail: 0xa4,
} as const;

/** Program-status failure bit set for locked or out-of-range byte writes. */
export const RENESAS_PROGRAM_STATUS_FAIL = 0x20;

/** Base class for simulated I2C slaves. */
export class MockI2cSlave {
  readonly address: number;
  readonly tenBit: boolean;
  /** Optional zero-based combined-write index that returns a NACK. */
  nackWriteIndex: number | null = null;

  constructor(address: number, tenBit = false) {
    this.address = address;
    this.tenBit = tenBit;
  }

  /** Called at the START of a write phase before any byte is transferred. */
  startWrite(): void {
    /* stateless by default */
  }

  /** Handle one write-phase byte (access-address prefix and data bytes alike). */
  writeByte(_index: number, _value: number): void {
    /* no-op by default */
  }

  /** Return one byte during the read phase. */
  readByte(_index: number): number {
    return 0;
  }

  /** Called at STOP. */
  stop(): void {
    /* stateless by default */
  }
}

/** Conventional register/memory slave with an auto-incrementing pointer. */
export class MockRegisterI2cSlave extends MockI2cSlave {
  readonly memory: Uint8Array;
  readonly memorySize: number;
  readonly addressWidth: number;
  /** All write-phase bytes seen on the bus (access-address prefix and data). */
  readonly writes: number[] = [];
  registerPointer = 0;
  private addressBytes: number[] = [];

  constructor(
    address: number,
    options: {
      memorySize?: number;
      addressWidth?: 1 | 2;
      initial?: number;
      tenBit?: boolean;
    } = {},
  ) {
    super(address, options.tenBit ?? false);
    this.memorySize = options.memorySize ?? 256;
    this.addressWidth = options.addressWidth ?? 1;
    this.memory = new Uint8Array(this.memorySize);
    this.memory.fill((options.initial ?? 0) & 0xff);
  }

  startWrite(): void {
    this.addressBytes = [];
  }

  writeByte(_index: number, value: number): void {
    const byte = value & 0xff;
    this.writes.push(byte);
    if (this.addressBytes.length < this.addressWidth) {
      this.addressBytes.push(byte);
      if (this.addressBytes.length === this.addressWidth) {
        let pointer = 0;
        for (const addressByte of this.addressBytes) {
          pointer = ((pointer << 8) | addressByte) >>> 0;
        }
        this.registerPointer = pointer;
      }
      return;
    }
    this.writeRegister(this.registerPointer, byte);
    this.advancePointer();
  }

  readByte(_index: number): number {
    const value = this.readRegister(this.registerPointer) & 0xff;
    this.advancePointer();
    return value;
  }

  protected pointerLimit(): number {
    return 1 << (8 * this.addressWidth);
  }

  private advancePointer(): void {
    this.registerPointer = (this.registerPointer + 1) % this.pointerLimit();
  }

  protected writeRegister(register: number, value: number): void {
    this.memory[register % this.memorySize] = value & 0xff;
  }

  protected readRegister(register: number): number {
    return this.memory[register % this.memorySize];
  }
}

/**
 * Software model of the Renesas RRW30100 / Stanford HV I2C slave.
 * Register-level behavior mirrors renesas_i2c_sim.py:
 * - Passcode unlock: 0x31=0x3E, 0x32=0x59 (debug sequence 0x31=0x18,
 *   0x32=0xDB, 0x01=0x01 is also accepted).
 * - Byte-mode OTP programming: 0x46=0x10, byte address at 0x44 (low) / 0x45
 *   (high), data written to 0x40, status read from 0x33. Programming uses
 *   one-time-programmable AND semantics (bits only clear from 0xFF).
 * - RAM-mode OTP programming: length-1 at 0x36 (high) / 0x37 (low),
 *   0x46=0xE0, data written to 0x40..0x43, buffer status at 0x48
 *   (bit 7: chunk consumed, bit 6: final complete, 2048-byte chunks).
 * - OTP read: 32-bit word address at 0x44/0x45, 0x46=0x20, then read
 *   0x40..0x43.
 * - CRC check: 0x46=0xA0 computes CRC32 over OTP[0:16320], compares it with
 *   OTP[16320:16324] (little-endian), writes the computed CRC at 0x52..0x55
 *   and sets 0x46 to 0xA6 (match) or 0xA4 (mismatch).
 */
export class MockRenesasRrw30100Slave extends MockRegisterI2cSlave {
  readonly registers: Uint8Array;
  readonly otp: Uint8Array;
  private otpKey1 = false;
  private debugKey1 = false;
  private debugUnlocked = false;
  private otpUnlocked = false;
  private otpMode: "byte" | "ram" | null = null;
  private programStatus = 0;
  private fifoStatus = 0;
  private ramLength = 0;
  private ramFlushed = 0;
  private ramChunk: number[] = [];
  private ramStatus = 0;
  private ramComplete = false;

  constructor(
    address = RENESAS_SLAVE_ADDRESS,
    options: { otpImage?: Uint8Array; tenBit?: boolean } = {},
  ) {
    super(address, {
      memorySize: 256,
      addressWidth: 1,
      initial: 0,
      tenBit: options.tenBit ?? false,
    });
    this.registers = this.memory;
    this.otp = new Uint8Array(RENESAS_OTP_SIZE);
    this.otp.fill(0xff);
    if (options.otpImage) {
      this.otp.set(options.otpImage.subarray(0, RENESAS_OTP_SIZE));
    }
  }

  /**
   * Build an OTP image with a valid trailing CRC32 for CRC check tests.
   * @param payload Bytes placed at the beginning of the OTP image.
   * @param fill Fill byte for the remaining OTP bytes (default 0xFF).
   */
  static buildOtpImage(payload: Uint8Array = new Uint8Array(0), fill = 0xff): Uint8Array {
    const image = new Uint8Array(RENESAS_OTP_SIZE);
    image.fill(fill & 0xff);
    const crcRegionLength = RENESAS_OTP_TOTAL_BYTES - 4;
    image.set(payload.subarray(0, crcRegionLength));
    const value = crc32(image.subarray(0, crcRegionLength)) >>> 0;
    new DataView(image.buffer).setUint32(crcRegionLength, value, true);
    return image;
  }

  get unlocked(): boolean {
    return this.otpUnlocked;
  }

  get debugMode(): boolean {
    return this.debugUnlocked;
  }

  protected pointerLimit(): number {
    return 256;
  }

  protected writeRegister(register: number, value: number): void {
    const reg = register & 0xff;
    const byte = value & 0xff;
    switch (reg) {
      case RENESAS_REGISTER.OtpKey1:
        this.registers[reg] = byte;
        this.otpKey1 = byte === 0x3e;
        this.debugKey1 = byte === 0x18;
        if (byte === 0) this.otpUnlocked = false;
        return;
      case RENESAS_REGISTER.OtpKey2:
        this.registers[reg] = byte;
        if (byte === 0x59 && this.otpKey1) this.otpUnlocked = true;
        else if (byte === 0xdb && this.debugKey1) this.debugUnlocked = true;
        else if (byte === 0) this.otpUnlocked = false;
        return;
      case RENESAS_REGISTER.OtpCommand:
        this.handleCommand(byte);
        return;
      case RENESAS_REGISTER.OtpProgramStatus:
      case RENESAS_REGISTER.OtpBufferStatus:
        // Status registers are read-only.
        return;
      case RENESAS_REGISTER.OtpLengthHigh:
      case RENESAS_REGISTER.OtpLengthLow:
        this.registers[reg] = byte;
        return;
      case RENESAS_REGISTER.OtpData:
        this.registers[reg] = byte;
        if (this.otpMode === "byte") {
          if (this.otpUnlocked) this.programOtpByte(byte);
          else this.programStatus = RENESAS_PROGRAM_STATUS_FAIL;
        } else if (this.otpMode === "ram" && this.otpUnlocked) {
          this.ramAppend(byte);
        }
        return;
      case RENESAS_REGISTER.OtpData + 1:
      case RENESAS_REGISTER.OtpData + 2:
      case RENESAS_REGISTER.OtpData + 3:
        this.registers[reg] = byte;
        if (this.otpMode === "ram" && this.otpUnlocked) this.ramAppend(byte);
        return;
      case RENESAS_REGISTER.OtpAddressLow:
      case RENESAS_REGISTER.OtpAddressHigh:
        this.registers[reg] = byte;
        return;
      default:
        this.registers[reg] = byte;
    }
  }

  protected readRegister(register: number): number {
    const reg = register & 0xff;
    if (reg === RENESAS_REGISTER.OtpProgramStatus) return this.programStatus;
    if (reg === RENESAS_REGISTER.OtpLengthLow) return this.fifoStatus;
    if (reg === RENESAS_REGISTER.OtpBufferStatus) return this.ramStatus;
    return this.registers[reg];
  }

  private handleCommand(value: number): void {
    this.registers[RENESAS_REGISTER.OtpCommand] = value;
    switch (value) {
      case RENESAS_COMMAND.OtpWriteByte:
        this.otpMode = "byte";
        this.programStatus = 0;
        this.fifoStatus = 0;
        break;
      case RENESAS_COMMAND.OtpRead:
        if (this.otpUnlocked) {
          const wordAddress = this.registers[RENESAS_REGISTER.OtpAddressLow]
            | (this.registers[RENESAS_REGISTER.OtpAddressHigh] << 8);
          const base = wordAddress * 4;
          for (let offset = 0; offset < 4; offset += 1) {
            const position = base + offset;
            this.registers[RENESAS_REGISTER.OtpData + offset] =
              position < this.otp.length ? this.otp[position] : 0;
          }
        }
        break;
      case RENESAS_COMMAND.OtpWriteRam:
        this.otpMode = "ram";
        this.ramLength = ((this.registers[RENESAS_REGISTER.OtpLengthHigh] << 8)
          | this.registers[RENESAS_REGISTER.OtpLengthLow]) + 1;
        this.ramFlushed = 0;
        this.ramChunk = [];
        this.ramStatus = 0;
        this.ramComplete = false;
        break;
      case RENESAS_COMMAND.CrcCheck:
        this.runCrcCheck();
        break;
      case 0:
        this.otpMode = null;
        this.registers[RENESAS_REGISTER.OtpCommand] = 0;
        break;
      default:
        break;
    }
  }

  private programOtpByte(value: number): void {
    if (!this.otpUnlocked) {
      this.programStatus = RENESAS_PROGRAM_STATUS_FAIL;
      return;
    }
    const address = this.registers[RENESAS_REGISTER.OtpAddressLow]
      | (this.registers[RENESAS_REGISTER.OtpAddressHigh] << 8);
    if (address >= this.otp.length) {
      this.programStatus = RENESAS_PROGRAM_STATUS_FAIL;
      return;
    }
    this.otp[address] &= value;
    this.programStatus = 0;
  }

  private ramAppend(value: number): void {
    if (this.ramComplete) return;
    if (this.ramChunk.length === 0 && this.ramFlushed > 0) {
      this.ramStatus &= ~0x80;
    }
    this.ramChunk.push(value & 0xff);
    const remaining = this.ramLength - this.ramFlushed;
    const chunkLimit = Math.min(Math.max(remaining, 1), 2048);
    if (this.ramChunk.length >= chunkLimit) {
      const start = this.ramFlushed;
      for (let offset = 0; offset < this.ramChunk.length; offset += 1) {
        const position = start + offset;
        if (position < this.otp.length) this.otp[position] &= this.ramChunk[offset];
      }
      this.ramFlushed += this.ramChunk.length;
      this.ramChunk = [];
      this.ramStatus |= 0x80;
      if (this.ramFlushed >= this.ramLength) {
        this.ramComplete = true;
        this.ramStatus |= 0x40;
      }
    }
  }

  private runCrcCheck(): void {
    const crcRegionLength = RENESAS_OTP_TOTAL_BYTES - 4;
    const computed = crc32(this.otp.subarray(0, crcRegionLength)) >>> 0;
    const stored = new DataView(this.otp.buffer, this.otp.byteOffset + crcRegionLength, 4)
      .getUint32(0, true);
    new DataView(this.registers.buffer, this.registers.byteOffset + RENESAS_REGISTER.OtpCrc, 4)
      .setUint32(0, computed, true);
    this.registers[RENESAS_REGISTER.OtpCommand] = computed === stored
      ? RENESAS_CRC_STATUS.Succeed
      : RENESAS_CRC_STATUS.Fail;
  }
}

export interface MockI2cBusOptions {
  /** Maximum SCL supported by the simulated device firmware (default 1000 kHz). */
  maxClockKhz?: number;
  supportTenBit?: boolean;
  supportRepeatedStart?: boolean;
  /** Set false to simulate firmware without I2C pass-through. */
  enabled?: boolean;
}

/**
 * One entry in the simulated device-side transfer trace. The `config` entry
 * records effective bus settings and the device-side auxiliary index; slave
 * trace entries only contain bytes actually transferred on the I2C bus.
 */
export type MockI2cTraceEntry =
  | { type: "config"; clockKhz: number; timeoutMs: number; index: number }
  | { type: "addressNack"; slaveAddress: number }
  | { type: "write"; role: "access" | "data"; value: number; acknowledged: boolean; index: number }
  | { type: "read"; value: number; acknowledged: boolean; index: number }
  | { type: "repeatedStart" }
  | { type: "stop" };

function isUint32(value: number): boolean {
  return Number.isInteger(value) && value >= 0 && value <= 0xffffffff;
}

/**
 * Simulated I2C bus that validates ATCmdI2cTransfer requests and forwards
 * them to registered slaves. The device-side `index` field is recorded in
 * `lastTrace` and never forwarded to any slave.
 */
export class MockI2cBus {
  readonly maxClockKhz: number;
  supportTenBit: boolean;
  supportRepeatedStart: boolean;
  enabled: boolean;
  readonly slaves: MockI2cSlave[] = [];
  /** Trace of the most recent transfer, including device-side config/index. */
  lastTrace: MockI2cTraceEntry[] = [];

  constructor(options: MockI2cBusOptions = {}) {
    this.maxClockKhz = options.maxClockKhz ?? 1000;
    this.supportTenBit = options.supportTenBit ?? true;
    this.supportRepeatedStart = options.supportRepeatedStart ?? true;
    this.enabled = options.enabled ?? true;
  }

  addSlave(slave: MockI2cSlave): MockI2cSlave {
    this.slaves.push(slave);
    return slave;
  }

  findSlave(address: number, tenBit: boolean): MockI2cSlave | undefined {
    return this.slaves.find((slave) => slave.address === address && slave.tenBit === tenBit);
  }

  /**
   * Execute one validated transfer request and build the 502 response fields.
   * @param request Decoded ATCmdI2cTransfer request.
   */
  execute(request: I2cTransferRequest): I2cTransferResponse {
    const trace: MockI2cTraceEntry[] = [];
    this.lastTrace = trace;
    const finish = (
      status: number,
      writeLength = 0,
      readData: Uint8Array = new Uint8Array(0),
    ): I2cTransferResponse => ({
      status,
      writeLength,
      readLength: readData.length,
      readData,
    });

    if (!Number.isInteger(request.index) || request.index < 0 || request.index > I2C_INDEX_MAX) {
      return finish(I2cStatus.InvalidParameter);
    }
    if (!this.enabled) return finish(I2cStatus.NotSupported);
    const { flags, slaveAddress, accessAddressLength, accessAddress, writeLength, readLength } = request;
    if (
      !isUint32(flags) || !isUint32(slaveAddress) || !isUint32(accessAddressLength) ||
      !isUint32(accessAddress) || !isUint32(writeLength) || !isUint32(readLength) ||
      !isUint32(request.clockKhz) || !isUint32(request.timeoutMs)
    ) {
      return finish(I2cStatus.InvalidParameter);
    }
    const knownFlags = I2cFlag.TenBitAddress | I2cFlag.RepeatedStart;
    if ((flags & ~knownFlags) !== 0) return finish(I2cStatus.InvalidParameter);
    const tenBit = (flags & I2cFlag.TenBitAddress) !== 0;
    const repeatedStart = (flags & I2cFlag.RepeatedStart) !== 0;
    if (tenBit) {
      if (slaveAddress > I2C_10BIT_ADDRESS_MAX) return finish(I2cStatus.InvalidParameter);
    } else if (slaveAddress > I2C_7BIT_ADDRESS_MAX) {
      return finish(I2cStatus.InvalidParameter);
    }
    if (accessAddressLength > I2C_ACCESS_ADDRESS_MAX_BYTES) return finish(I2cStatus.InvalidParameter);
    if (accessAddressLength > 0 && accessAddressLength < I2C_ACCESS_ADDRESS_MAX_BYTES) {
      const maximum = 2 ** (accessAddressLength * 8) - 1;
      if (accessAddress > maximum) return finish(I2cStatus.InvalidParameter);
    }
    if (writeLength > I2C_PAGE_SIZE || readLength > I2C_PAGE_SIZE) {
      return finish(I2cStatus.InvalidParameter);
    }
    if (writeLength > request.writeData.length) return finish(I2cStatus.InvalidParameter);
    if (request.clockKhz > I2C_CLOCK_MAX_KHZ || request.timeoutMs > I2C_TIMEOUT_MAX_MS) {
      return finish(I2cStatus.InvalidParameter);
    }
    if (tenBit && !this.supportTenBit) return finish(I2cStatus.NotSupported);
    const effectiveClock = request.clockKhz || I2C_DEFAULT_CLOCK_KHZ;
    const effectiveTimeoutMs = request.timeoutMs || I2C_DEFAULT_TIMEOUT_MS;
    if (effectiveClock > this.maxClockKhz) return finish(I2cStatus.NotSupported);

    const prefix = new Uint8Array(accessAddressLength);
    for (let index = 0; index < accessAddressLength; index += 1) {
      prefix[index] = (accessAddress >>> (8 * (accessAddressLength - 1 - index))) & 0xff;
    }
    const combined = new Uint8Array(accessAddressLength + writeLength);
    combined.set(prefix, 0);
    combined.set(request.writeData.subarray(0, writeLength), accessAddressLength);
    const writePhase = combined.length > 0 || readLength === 0;
    if (readLength > 0 && writePhase && repeatedStart && !this.supportRepeatedStart) {
      return finish(I2cStatus.NotSupported);
    }

    trace.push({
      type: "config",
      clockKhz: effectiveClock,
      timeoutMs: effectiveTimeoutMs,
      index: request.index,
    });
    const slave = this.findSlave(slaveAddress, tenBit);
    if (!slave) {
      trace.push({ type: "addressNack", slaveAddress });
      return finish(I2cStatus.AddressNack);
    }

    let acknowledgmentCount = 0;
    if (writePhase) {
      slave.startWrite();
      for (let index = 0; index < combined.length; index += 1) {
        const isAccessByte = index < accessAddressLength;
        const role = isAccessByte ? "access" : "data";
        if (slave.nackWriteIndex === index) {
          trace.push({
            type: "write",
            role,
            value: combined[index],
            acknowledged: false,
            index,
          });
          slave.stop();
          trace.push({ type: "stop" });
          return finish(
            isAccessByte ? I2cStatus.AccessNack : I2cStatus.DataNack,
            acknowledgmentCount,
          );
        }
        slave.writeByte(index, combined[index]);
        trace.push({ type: "write", role, value: combined[index], acknowledged: true, index });
        if (!isAccessByte) acknowledgmentCount += 1;
      }
    }

    if (readLength === 0) {
      slave.stop();
      trace.push({ type: "stop" });
      return finish(I2cStatus.Ok, acknowledgmentCount);
    }

    if (writePhase && repeatedStart) {
      trace.push({ type: "repeatedStart" });
    } else if (writePhase) {
      slave.stop();
      trace.push({ type: "stop" });
    }
    const readData = new Uint8Array(readLength);
    for (let index = 0; index < readLength; index += 1) {
      const value = slave.readByte(index) & 0xff;
      readData[index] = value;
      trace.push({
        type: "read",
        value,
        acknowledged: index < readLength - 1,
        index,
      });
    }
    slave.stop();
    trace.push({ type: "stop" });
    return finish(I2cStatus.Ok, acknowledgmentCount, readData);
  }
}

/**
 * Create the default demo bus with a Renesas RRW30100 at 0x49 and a generic
 * 256-byte register/memory slave at 0x50.
 */
export function createDefaultMockI2cBus(): MockI2cBus {
  const bus = new MockI2cBus();
  bus.addSlave(new MockRenesasRrw30100Slave(RENESAS_SLAVE_ADDRESS));
  bus.addSlave(new MockRegisterI2cSlave(0x50, { memorySize: 256, addressWidth: 1, initial: 0 }));
  return bus;
}
