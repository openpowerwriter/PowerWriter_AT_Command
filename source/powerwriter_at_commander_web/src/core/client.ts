/**
 * High-level PowerWriter AT client for the browser.
 *
 * This is the Web counterpart of powerwriter_at_commander_python's
 * PowerWriterAT class. It keeps a single command in flight, mirrors the C
 * core's 256-byte chunking, and exposes the same operations used by the GUI.
 */

import {
  BARCODE_MAX_STRING_SIZE,
  BUS_RECOVER_DEFAULT_SCL_PULSES,
  BUS_RECOVER_MAX_SCL_PULSES,
  BroadcastDir,
  Cmd,
  I2C_10BIT_ADDRESS_MAX,
  I2C_7BIT_ADDRESS_MAX,
  I2C_CLOCK_MAX_KHZ,
  I2C_DEFAULT_TIMEOUT_MS,
  I2C_INDEX_DEFAULT,
  I2C_INDEX_MAX,
  I2C_PAGE_SIZE,
  I2C_ACCESS_ADDRESS_MAX_BYTES,
  I2C_TIMEOUT_MAX_MS,
  I2cFlag,
  I2cStatus,
  PW_AT_DEFAULT_BAUDRATE,
  PW_AT_TIMEOUT_BASE,
  PW_AT_TIMEOUT_WRITE,
  PW_MAX_FILE_NAME,
  PW_PACKAGE_SIZE,
  PW_PROJECT_PWD_SIZE,
  PROJECT_INFO_TIMEOUT_MS,
  ResetType,
  SwitchReloadType,
  TARGET_ACTION_INDEX_MAX,
  TARGET_ACTION_TIMEOUT_DEFAULT_MS,
  TARGET_ACTION_TIMEOUT_MAX_MS,
  TARGET_CHECKSUM_INDEX_MAX,
  TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS,
  TARGET_CHECKSUM_TIMEOUT_MAX_MS,
  TargetActionStatus,
  TargetChecksumStatus,
  hex32,
} from "./constants";
import {
  ATError,
  PowerWriterError,
  PowerWriterI2cError,
  PowerWriterTargetActionError,
  PowerWriterTargetChecksumError,
  ProtocolError,
  i2cStatusForHostError,
  i2cStatusToError,
  targetActionStatusForHostError,
  targetActionStatusToError,
  targetChecksumStatusForHostError,
  targetChecksumStatusToError,
} from "./errors";
import {
  BarcodeOptions,
  DecodedFrame,
  FrameParser,
  I2cTransferRequest,
  I2cTransferResponse,
  MemoryBlock,
  OfflineStatus,
  TargetActionResponse,
  TargetChecksumResponse,
  OptionByte,
  ProjectInfo,
  TargetChipId,
  WriterConfig,
  WriterInfo,
  decodeBroadcast,
  decodeI2cTransferResponse,
  decodeOfflineStatus,
  decodeOptionByte,
  decodeProjectInfo,
  decodeProjectInfoBlobChunk,
  decodeProjectInfoObject,
  decodePropertyTargetActionResponse,
  decodePropertyTargetChecksumResponse,
  decodeStatusError,
  decodeTargetChipId,
  decodeTargetMemory,
  decodeWriterConfig,
  decodeWriterInfo,
  encodeFrame,
  encodePropertyBarcode,
  encodePropertyBroadcast,
  encodePropertyBusRecover,
  encodePropertyEraseSector,
  encodePropertyI2cTransfer,
  encodePropertyLoadProject,
  encodePropertyReadTargetChecksum,
  encodePropertyTargetEnterTestMode,
  encodePropertyTargetPowerOnReset,
  encodePropertyLoadProjectSend,
  encodePropertyRead,
  encodePropertySwitchProject,
  encodePropertyU32,
  encodePropertyWrite,
  encodePropertyWriterConfig,
  encodePropertyWriterInfo,
  encodeUtf8,
} from "./protocol";
import { crc32 } from "./crc32";
import { encodeProjectName, type ProjectNameEncoding } from "./textEncoding";

export type LogLevel = "debug" | "info" | "warn" | "error";
export type LogCallback = (level: LogLevel, message: string) => void;
export type ProgressCallback = (processed: number, total: number) => void;

export interface AtTransport {
  onData?: (chunk: Uint8Array) => void;
  open(): Promise<void>;
  write(data: Uint8Array): Promise<void>;
  close(): Promise<void>;
  setBaudRate?(baudRate: number): Promise<void>;
}

export interface AtClientOptions {
  encrypt?: boolean;
  encryptKey?: Uint8Array;
  encryptIv?: Uint8Array;
  log?: LogCallback;
  timeoutMs?: number;
}

interface PendingCommand {
  resolve: (frame: DecodedFrame) => void;
  reject: (reason: Error) => void;
  timer: ReturnType<typeof setTimeout>;
  command: number;
}

function formatFrameHex(data: Uint8Array): string {
  return Array.from(data, (value) => value.toString(16).toUpperCase().padStart(2, "0")).join(" ");
}

export interface I2cWriteOptions {
  /** Unshifted 7-bit (0x00..0x7F) or 10-bit (0x000..0x3FF) slave address. */
  slaveAddress: number;
  /** Access-address prefix value; its low `accessAddressLength` bytes are sent MSB first. */
  accessAddress?: number;
  /** Access-address prefix byte count, 0..4 (default 0). */
  accessAddressLength?: number;
  /** Select 10-bit slave addressing (default false). */
  tenBit?: boolean;
  /** Write-phase data bytes, 0..256. Empty data performs an address probe. */
  data: Uint8Array;
  /** SCL frequency in kHz, 0 selects the default 100 kHz. */
  clockKhz?: number;
  /** Device bus timeout in ms, 0 selects the default 1000 ms. */
  timeoutMs?: number;
  /**
   * Device-side auxiliary index passed to PowerWriter firmware only (for
   * example a channel index on a multi-channel programmer), 0..0xFFFFFFFF.
   * Defaults to 0. It is never sent to the I2C slave.
   */
  index?: number;
}

export interface TargetChecksumOptions {
  /**
   * Device-side operation timeout in ms, 0 selects the default 3000 ms;
   * maximum 120000 ms.
   */
  timeoutMs?: number;
  /**
   * Device-side auxiliary index passed to PowerWriter firmware only (for
   * example a channel index on a multi-channel programmer), 0..0xFFFFFFFF.
   * Defaults to 0. It is never sent to the target chip.
   */
  index?: number;
}

export interface TargetActionOptions {
  /**
   * Device-side action timeout in ms, 0 selects the default 3000 ms;
   * maximum 120000 ms.
   */
  timeoutMs?: number;
  /**
   * Device-side auxiliary index passed to PowerWriter firmware only (for
   * example a channel index on a multi-channel programmer), 0..0xFFFFFFFF.
   * Defaults to 0. It is never sent to the target chip.
   */
  index?: number;
}

export interface TargetEnterTestModeOptions extends TargetActionOptions {
  /**
   * Device-defined test mode selector, 0..0xFFFFFFFF. 0 selects the firmware
   * default test mode.
   */
  mode?: number;
}

export interface BusRecoverOptions extends TargetActionOptions {
  /**
   * Device-defined bus selector, 0..0xFFFFFFFF. 0 selects the default I2C bus.
   */
  bus?: number;
  /**
   * SCL pulse count, 0..255. 0 selects the default 9.
   */
  sclPulses?: number;
}

export interface I2cReadOptions {
  /** Unshifted 7-bit (0x00..0x7F) or 10-bit (0x000..0x3FF) slave address. */
  slaveAddress: number;
  /** Access-address prefix value; its low `accessAddressLength` bytes are sent MSB first. */
  accessAddress?: number;
  /** Access-address prefix byte count, 0..4 (default 0). */
  accessAddressLength?: number;
  /** Select 10-bit slave addressing (default false). */
  tenBit?: boolean;
  /** Number of bytes to read, 1..256. */
  readLength: number;
  /**
   * Use Repeated START between the write phase and the read phase.
   * Defaults to true when an access-address prefix is present, false for a direct read.
   */
  repeatedStart?: boolean;
  /** SCL frequency in kHz, 0 selects the default 100 kHz. */
  clockKhz?: number;
  /** Device bus timeout in ms, 0 selects the default 1000 ms. */
  timeoutMs?: number;
  /**
   * Device-side auxiliary index passed to PowerWriter firmware only (for
   * example a channel index on a multi-channel programmer), 0..0xFFFFFFFF.
   * Defaults to 0. It is never sent to the I2C slave.
   */
  index?: number;
}

interface I2cTransferLimits {
  flags: number;
  slaveAddress: number;
  accessAddress: number;
  accessAddressLength: number;
  writeLength: number;
  readLength: number;
  clockKhz: number;
  timeoutMs: number;
  index: number;
}

function i2cInvalidParameter(message: string): PowerWriterI2cError {
  return new PowerWriterI2cError(ATError.I2cInvalidParameter, I2cStatus.InvalidParameter, message);
}

function requireI2cUnsignedInteger(value: number, label: string): number {
  if (!Number.isInteger(value) || value < 0 || value > 0xffffffff) {
    throw i2cInvalidParameter(`${label} must be an unsigned 32-bit integer`);
  }
  return value;
}

/**
 * Validate I2C transfer parameters with the same limits as the C core host API.
 * @throws PowerWriterI2cError with ATError.I2cInvalidParameter on failure.
 */
function validateI2cLimits(limits: I2cTransferLimits): void {
  if (!Number.isInteger(limits.index) || limits.index < 0 || limits.index > I2C_INDEX_MAX) {
    throw i2cInvalidParameter(`I2C index must be 0..0x${I2C_INDEX_MAX.toString(16).toUpperCase()}`);
  }
  const flags = requireI2cUnsignedInteger(limits.flags, "I2C transfer flags");
  const allowedFlags = I2cFlag.TenBitAddress | I2cFlag.RepeatedStart;
  if ((flags & ~allowedFlags) !== 0) {
    throw i2cInvalidParameter(`Invalid I2C transfer flags: 0x${flags.toString(16).toUpperCase()}`);
  }
  const tenBit = (flags & I2cFlag.TenBitAddress) !== 0;
  const slaveAddress = requireI2cUnsignedInteger(limits.slaveAddress, "I2C slave address");
  if (tenBit) {
    if (slaveAddress > I2C_10BIT_ADDRESS_MAX) {
      throw i2cInvalidParameter("10-bit I2C slave address must be 0x000..0x3FF");
    }
  } else if (slaveAddress > I2C_7BIT_ADDRESS_MAX) {
    throw i2cInvalidParameter("7-bit I2C slave address must be 0x00..0x7F");
  }
  const accessAddressLength = requireI2cUnsignedInteger(limits.accessAddressLength, "I2C access address length");
  if (accessAddressLength > I2C_ACCESS_ADDRESS_MAX_BYTES) {
    throw i2cInvalidParameter(`I2C access address length must be 0..${I2C_ACCESS_ADDRESS_MAX_BYTES}`);
  }
  const accessAddress = requireI2cUnsignedInteger(limits.accessAddress, "I2C access address");
  if (accessAddressLength > 0 && accessAddressLength < I2C_ACCESS_ADDRESS_MAX_BYTES) {
    const maximum = 2 ** (accessAddressLength * 8) - 1;
    if (accessAddress > maximum) {
      throw i2cInvalidParameter(`I2C access address does not fit in ${accessAddressLength} byte(s)`);
    }
  }
  const writeLength = requireI2cUnsignedInteger(limits.writeLength, "I2C write length");
  if (writeLength > I2C_PAGE_SIZE) {
    throw i2cInvalidParameter(`I2C write data must be at most ${I2C_PAGE_SIZE} bytes`);
  }
  const readLength = requireI2cUnsignedInteger(limits.readLength, "I2C read length");
  if (readLength > I2C_PAGE_SIZE) {
    throw i2cInvalidParameter(`I2C read length must be 0..${I2C_PAGE_SIZE}`);
  }
  const clockKhz = requireI2cUnsignedInteger(limits.clockKhz, "I2C clock");
  if (clockKhz > I2C_CLOCK_MAX_KHZ) {
    throw i2cInvalidParameter(`I2C clock must be 0..${I2C_CLOCK_MAX_KHZ} kHz`);
  }
  const timeoutMs = requireI2cUnsignedInteger(limits.timeoutMs, "I2C timeout");
  if (timeoutMs > I2C_TIMEOUT_MAX_MS) {
    throw i2cInvalidParameter(`I2C timeout must be 0..${I2C_TIMEOUT_MAX_MS} ms`);
  }
}

function hexValue(value: number): string {
  return `0x${(value >>> 0).toString(16).toUpperCase()}`;
}

function targetActionInvalidParameter(message: string): PowerWriterTargetActionError {
  return new PowerWriterTargetActionError(
    ATError.TargetActionInvalidParameter,
    TargetActionStatus.InvalidParameter,
    message,
  );
}

function validateTargetActionTimeout(timeoutMs: number): void {
  if (!Number.isInteger(timeoutMs) || timeoutMs < 0 || timeoutMs > TARGET_ACTION_TIMEOUT_MAX_MS) {
    throw targetActionInvalidParameter(
      `Target action timeout must be 0..${TARGET_ACTION_TIMEOUT_MAX_MS} ms`,
    );
  }
}

function validateTargetActionIndex(index: number): void {
  if (!Number.isInteger(index) || index < 0 || index > TARGET_ACTION_INDEX_MAX) {
    throw targetActionInvalidParameter(
      `Target action index must be 0..0x${TARGET_ACTION_INDEX_MAX.toString(16).toUpperCase()}`,
    );
  }
}

function requireTargetActionUint32(value: number, label: string): number {
  if (!Number.isInteger(value) || value < 0 || value > 0xffffffff) {
    throw targetActionInvalidParameter(`${label} must be 0..0xFFFFFFFF`);
  }
  return value;
}

// Yield every 64 blocks (16 KiB) so progress can paint during large transfers.
const TARGET_TRANSFER_YIELD_BLOCKS = 64;

function yieldToEventLoop(): Promise<void> {
  if (typeof MessageChannel === "function") {
    return new Promise((resolve) => {
      const messageChannel = new MessageChannel();
      messageChannel.port1.onmessage = () => {
        messageChannel.port1.close();
        resolve();
      };
      messageChannel.port2.postMessage(null);
    });
  }
  return new Promise((resolve) => setTimeout(resolve, 0));
}

export class PowerWriterClient {
  readonly encrypt: boolean;
  readonly encryptKey?: Uint8Array;
  readonly encryptIv?: Uint8Array;
  readonly log?: LogCallback;
  readonly timeoutMs: number;

  private transport: AtTransport | null = null;
  private parser: FrameParser;
  private pending: PendingCommand | null = null;
  private queue: Promise<unknown> = Promise.resolve();
  private opened = false;
  private lastErrorCode: number = ATError.None;
  private writerInfo?: WriterInfo;

  constructor(options: AtClientOptions = {}) {
    this.encrypt = Boolean(options.encrypt);
    this.encryptKey = options.encryptKey;
    this.encryptIv = options.encryptIv;
    this.log = options.log;
    this.timeoutMs = options.timeoutMs ?? PW_AT_TIMEOUT_BASE;
    if (this.encrypt && (!this.encryptKey || !this.encryptIv)) {
      throw new Error("Encrypted sessions require both AES key and IV");
    }
    this.parser = new FrameParser(this.parserOptions());
  }

  private parserOptions() {
    return this.encrypt
      ? { encryptKey: this.encryptKey, encryptIv: this.encryptIv }
      : {};
  }

  get isOpen(): boolean {
    return this.opened;
  }

  get lastError(): number {
    return this.lastErrorCode;
  }

  async open(transport: AtTransport): Promise<void> {
    await this.close();
    this.parser.reset();
    this.transport = transport;
    transport.onData = (chunk) => this.handleData(chunk);
    await transport.open();
    this.opened = true;
    this.info(`Serial port opened (${this.encrypt ? "AES128-CBC" : "plaintext"})`);
  }

  async close(): Promise<void> {
    if (this.pending) {
      clearTimeout(this.pending.timer);
      this.pending.reject(new PowerWriterError(ATError.Port, "Connection closed"));
      this.pending = null;
    }
    this.opened = false;
    const transport = this.transport;
    this.transport = null;
    if (transport) {
      transport.onData = undefined;
      try {
        await transport.close();
      } catch {
        /* ignore close errors */
      }
    }
    this.parser.reset();
  }

  private handleData(chunk: Uint8Array): void {
    let frames: DecodedFrame[];
    try {
      frames = this.parser.feed(chunk);
    } catch (error) {
      this.warn(`Receive parse failed: ${(error as Error).message}`);
      return;
    }
    for (const frame of frames) {
      this.debug(
        `RX cmd=0x${(frame.command >>> 0).toString(16).toUpperCase()} size=${frame.commandSize} data=${formatFrameHex(frame.raw)}`,
      );
      if (this.pending) {
        const pending = this.pending;
        this.pending = null;
        clearTimeout(pending.timer);
        pending.resolve(frame);
      } else {
        this.debug("Received an unmatched response frame");
      }
    }
  }

  private enqueue<T>(task: () => Promise<T>): Promise<T> {
    const next = this.queue.then(task, task);
    this.queue = next.then(
      () => undefined,
      () => undefined,
    );
    return next;
  }

  private requireTransport(): AtTransport {
    if (!this.transport || !this.opened) {
      throw new PowerWriterError(ATError.Port, "Device not connected");
    }
    return this.transport;
  }

  private async sendCommand(
    command: number,
    property: Uint8Array,
    timeoutMs = this.timeoutMs,
  ): Promise<DecodedFrame> {
    const transport = this.requireTransport();
    if (this.pending) throw new Error("A command is already in flight");
    const frame = encodeFrame(command, property, this.parserOptions());
    this.debug(
      `TX cmd=0x${(command >>> 0).toString(16).toUpperCase()} len=${frame.length} data=${formatFrameHex(frame)}`,
    );
    return new Promise<DecodedFrame>((resolve, reject) => {
      const timer = setTimeout(() => {
        if (this.pending?.timer === timer) {
          this.pending = null;
          this.lastErrorCode = ATError.Timeout;
          reject(new PowerWriterError(ATError.Timeout));
        }
      }, Math.max(100, timeoutMs));
      this.pending = { resolve, reject, timer, command };
      transport.write(frame).catch((error: unknown) => {
        if (this.pending?.timer === timer) {
          this.pending = null;
          clearTimeout(timer);
          this.lastErrorCode = ATError.ComSend;
          reject(new PowerWriterError(ATError.ComSend, String(error)));
        }
      });
    });
  }

  private async sendStatus(
    command: number,
    property: Uint8Array,
    timeoutMs = this.timeoutMs,
  ): Promise<void> {
    const frame = await this.sendCommand(command, property, timeoutMs);
    if (frame.command === Cmd.StatusOK) return;
    if (frame.command === Cmd.StatusError) {
      const code = frame.property.length >= 4
        ? new DataView(frame.property.buffer, frame.property.byteOffset, frame.property.byteLength).getUint32(0, true)
        : 0;
      this.lastErrorCode = code;
      throw new PowerWriterError(code);
    }
    throw new ProtocolError(
      `Unexpected response 0x${(frame.command >>> 0).toString(16)} for command 0x${(command >>> 0).toString(16)}`,
    );
  }

  private async query<T>(
    command: number,
    property: Uint8Array,
    expected: number,
    parse: (frame: DecodedFrame) => T,
    timeoutMs = this.timeoutMs,
  ): Promise<T> {
    const frame = await this.sendCommand(command, property, timeoutMs);
    if (frame.command === Cmd.StatusError) {
      const code = frame.property.length >= 4
        ? new DataView(frame.property.buffer, frame.property.byteOffset, frame.property.byteLength).getUint32(0, true)
        : 0;
      this.lastErrorCode = code;
      throw new PowerWriterError(code);
    }
    if (frame.command !== expected) {
      throw new ProtocolError(
        `Expected response 0x${(expected >>> 0).toString(16)}, got 0x${(frame.command >>> 0).toString(16)}`,
      );
    }
    return parse(frame);
  }

  getWriterInfo(): Promise<WriterInfo> {
    return this.enqueue(async () => {
      const info = await this.query(Cmd.GetWriterInfo, encodePropertyWriterInfo(), Cmd.RspWriterInfo, (frame) => decodeWriterInfo(frame.property));
      this.writerInfo = info;
      return info;
    });
  }

  getWriterConfig(): Promise<WriterConfig> {
    return this.enqueue(() => this.query(Cmd.GetWriterCfg, encodePropertyWriterInfo(), Cmd.RspWriterCfg, (frame) => decodeWriterConfig(frame.property)));
  }

  setWriterConfig(config: WriterConfig): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.SetWriterCfg, encodePropertyWriterConfig(config)));
  }

  setBaudRate(baudRate: number): Promise<void> {
    return this.enqueue(async () => {
      await this.sendStatus(Cmd.SetBaudRate, encodePropertyU32(baudRate));
      await new Promise((resolve) => setTimeout(resolve, 100));
      if (!this.transport?.setBaudRate) {
        throw new Error("Current transport does not support baud-rate changes");
      }
      await this.transport.setBaudRate(baudRate);
    });
  }

  targetConnect(): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.ConnectTarget, encodePropertyU32(0)));
  }

  async targetStatus(): Promise<boolean> {
    try {
      await this.enqueue(() => this.sendStatus(Cmd.GetTargetStatus, encodePropertyU32(0)));
      return true;
    } catch (error) {
      if (error instanceof PowerWriterError) this.lastErrorCode = error.code;
      return false;
    }
  }

  targetGetId(): Promise<TargetChipId> {
    return this.enqueue(() => this.query(Cmd.GetTargetChipID, encodePropertyU32(0), Cmd.RspTargetChipID, (frame) => decodeTargetChipId(frame.property)));
  }

  targetReadBlock(address: number, size: number): Promise<MemoryBlock> {
    const safeSize = Math.max(0, Math.min(PW_PACKAGE_SIZE, size >>> 0));
    return this.enqueue(() => this.query(Cmd.ReadTargetMemory, encodePropertyRead(address, safeSize), Cmd.RspTargetMemory, (frame) => decodeTargetMemory(frame.property)));
  }

  async targetRead(
    address: number,
    size: number,
    progress?: ProgressCallback,
  ): Promise<Uint8Array> {
    const out = new Uint8Array(Math.max(0, size));
    let offset = 0;
    let blockCount = 0;
    while (offset < out.length) {
      const block = await this.targetReadBlock(address + offset, Math.min(PW_PACKAGE_SIZE, out.length - offset));
      if (!block.data.length) throw new PowerWriterError(ATError.TargetRead, "Device returned 0 bytes of data");
      out.set(block.data, offset);
      offset += block.data.length;
      progress?.(offset, out.length);
      blockCount += 1;
      if (blockCount % TARGET_TRANSFER_YIELD_BLOCKS === 0) await yieldToEventLoop();
    }
    return out;
  }

  targetErase(timeoutMs = 10000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.EraseTarget, encodePropertyU32(0), timeoutMs));
  }

  targetEraseSector(address: number, size: number, timeoutMs = 10000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.EraseTargetSectors, encodePropertyEraseSector(address, size), timeoutMs));
  }

  targetWritePrepare(total: number): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.WriteTargetMemoryPrepare, encodePropertyU32(total)));
  }

  targetWriteBlock(address: number, data: Uint8Array): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.WriteTargetMemory, encodePropertyWrite(address, data.slice(0, PW_PACKAGE_SIZE)), PW_AT_TIMEOUT_WRITE));
  }

  async targetWrite(
    address: number,
    data: Uint8Array,
    prepare = true,
    progress?: ProgressCallback,
  ): Promise<void> {
    if (!data.length) throw new PowerWriterError(ATError.Size, "Write data is empty");
    if (prepare) await this.targetWritePrepare(data.length);
    let sent = 0;
    let blockCount = 0;
    while (sent < data.length) {
      const chunk = data.slice(sent, sent + PW_PACKAGE_SIZE);
      await this.targetWriteBlock(address + sent, chunk);
      sent += chunk.length;
      progress?.(sent, data.length);
      blockCount += 1;
      if (blockCount % TARGET_TRANSFER_YIELD_BLOCKS === 0) await yieldToEventLoop();
    }
    this.info(`Write complete: ${hex32(address)}, ${data.length} bytes`);
  }

  targetReadOptionByte(): Promise<OptionByte> {
    return this.enqueue(() => this.query(Cmd.ReadTargetOptionByte, encodePropertyU32(0), Cmd.RspTargetOptionByte, (frame) => decodeOptionByte(frame.property)));
  }

  targetWriteVendorOptionByte(timeoutMs = 5000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.WriteTargetVendorOptionByte, encodePropertyU32(0), timeoutMs));
  }

  targetWriteUserOptionByte(timeoutMs = 5000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.WriteTargetUserOptionByte, encodePropertyU32(0), timeoutMs));
  }

  targetReset(resetType: number = ResetType.HwCoreReset): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.TargetReset, encodePropertyU32(resetType)));
  }

  projectInfo(): Promise<ProjectInfo> {
    return this.enqueue(async () => {
      const timeoutMs = PROJECT_INFO_TIMEOUT_MS;
      const raiseStatusError = (response: DecodedFrame): never => {
        const code = decodeStatusError(response.property);
        this.lastErrorCode = code;
        throw new PowerWriterError(code);
      };

      let frame = await this.sendCommand(Cmd.GetProjectInfo, encodePropertyU32(0), timeoutMs);
      if (frame.command === Cmd.StatusError) raiseStatusError(frame);
      if (frame.command === Cmd.RspProjectInfo) {
        return decodeProjectInfo(frame.property);
      }
      if (frame.command !== Cmd.RspBlobObjectData) {
        throw new ProtocolError(
          `Expected project info response, got 0x${(frame.command >>> 0).toString(16)}`,
        );
      }

      let totalSize = 0;
      let received = 0;
      let blob = new Uint8Array(0);
      let firstChunk = true;
      for (;;) {
        const chunk = decodeProjectInfoBlobChunk(frame.property);
        if (firstChunk) {
          if (chunk.totalSize < 28) {
            throw new ProtocolError("Project info object size is invalid");
          }
          totalSize = chunk.totalSize;
          try {
            blob = new Uint8Array(totalSize);
          } catch {
            throw new ProtocolError(
              `Project info object size ${totalSize} cannot be allocated`,
            );
          }
          firstChunk = false;
        } else if (chunk.totalSize !== totalSize) {
          throw new ProtocolError("Project info object size changed between chunks");
        }
        if (chunk.sendedSize !== received + chunk.packSize || chunk.sendedSize > totalSize) {
          throw new ProtocolError("Project info chunk progress is invalid");
        }
        blob.set(chunk.data, received);
        received += chunk.packSize;
        if (received === totalSize) break;
        frame = await this.sendCommand(Cmd.GetProjectInfo, encodePropertyU32(0), timeoutMs);
        if (frame.command === Cmd.StatusError) raiseStatusError(frame);
        if (frame.command !== Cmd.RspBlobObjectData) {
          throw new ProtocolError(
            `Expected project info blob response, got 0x${(frame.command >>> 0).toString(16)}`,
          );
        }
      }
      return decodeProjectInfoObject(blob, this.writerInfo?.oem ?? "");
    });
  }

  projectDisable(): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.DisableProject, encodePropertyU32(0)));
  }

  async projectLoad(
    name: string,
    data: Uint8Array,
    password = "",
    progress?: ProgressCallback,
    nameBytes?: Uint8Array,
    nameEncoding: ProjectNameEncoding = "auto",
  ): Promise<void> {
    if (!data.length) throw new PowerWriterError(ATError.Size, "Project file is empty");
    const passwordBytes = encodeUtf8(password);
    if (passwordBytes.length > PW_PROJECT_PWD_SIZE) {
      throw new PowerWriterError(ATError.Key, "Project password must be at most 16 bytes");
    }
    const encodedName = (nameBytes ?? encodeProjectName(name, nameEncoding, this.writerInfo?.oem)).subarray(0, PW_MAX_FILE_NAME - 1);
    const start = encodePropertyLoadProject(encodedName, passwordBytes, data.length, crc32(data));
    await this.enqueue(async () => {
      await this.sendStatus(Cmd.LoadProject, start);
      let offset = 0;
      while (offset < data.length) {
        const chunk = data.slice(offset, offset + PW_PACKAGE_SIZE);
        await this.sendStatus(Cmd.LoadProjectSend, encodePropertyLoadProjectSend(offset, chunk));
        offset += chunk.length;
        progress?.(offset, data.length);
      }
    });
  }

  projectSwitch(
    name: string,
    password = "",
    reload = false,
    nameBytes?: Uint8Array,
    nameEncoding: ProjectNameEncoding = "auto",
  ): Promise<void> {
    const passwordBytes = encodeUtf8(password);
    if (passwordBytes.length > PW_PROJECT_PWD_SIZE) {
      throw new PowerWriterError(ATError.Key, "Project password must be at most 16 bytes");
    }
    const encodedName = (nameBytes ?? encodeProjectName(name, nameEncoding, this.writerInfo?.oem)).subarray(0, PW_MAX_FILE_NAME - 1);
    return this.enqueue(() => this.sendStatus(
      Cmd.SwitchOfflineProject,
      encodePropertySwitchProject(encodedName, passwordBytes, reload),
      PW_AT_TIMEOUT_BASE * 3,
    ));
  }

  offlineStart(): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.StartOffline, encodePropertyU32(0)));
  }

  offlineStartWithBarcode(options: BarcodeOptions): Promise<void> {
    if (!options.value) throw new PowerWriterError(ATError.NullValue, "Barcode value is empty");
    const property = encodePropertyBarcode(options);
    return this.enqueue(() => this.sendStatus(Cmd.StartOfflineWithBarcode, property, PW_AT_TIMEOUT_BASE * 3));
  }

  async offlineStatus(): Promise<OfflineStatus> {
    const frame = await this.enqueue(() => this.sendCommand(Cmd.GetOfflineStatus, encodePropertyU32(0)));
    if (frame.command === Cmd.StatusError) this.lastErrorCode = 0;
    return decodeOfflineStatus(frame);
  }

  async broadcast(
    data: Uint8Array,
    direction: number = BroadcastDir.Cdc2Uart,
    keepFrame = false,
    waitResponse = false,
    timeoutMs = 5000,
  ): Promise<ReturnType<typeof decodeBroadcast> | undefined> {
    if (!data.length) throw new PowerWriterError(ATError.Size, "Broadcast data is empty");
    let response: ReturnType<typeof decodeBroadcast> | undefined;
    for (let offset = 0; offset < data.length; offset += PW_PACKAGE_SIZE) {
      const chunk = data.slice(offset, offset + PW_PACKAGE_SIZE);
      const property = encodePropertyBroadcast(chunk, direction, keepFrame);
      const frame = await this.enqueue(() => this.sendCommand(
        Cmd.Broadcast,
        property,
        waitResponse ? timeoutMs : PW_AT_TIMEOUT_MIN_SAFE,
      ).catch((error: unknown) => {
        if (!waitResponse && error instanceof PowerWriterError && error.code === ATError.Timeout) {
          return null;
        }
        throw error;
      }));
      if (frame && frame.command === Cmd.Broadcast) response = decodeBroadcast(frame.property);
      if (frame && frame.command === Cmd.StatusError) {
        const code = frame.property.length >= 4
          ? new DataView(frame.property.buffer, frame.property.byteOffset, frame.property.byteLength).getUint32(0, true)
          : 0;
        throw new PowerWriterError(code);
      }
    }
    return response;
  }

  /**
   * Send one raw I2C pass-through transfer request (ATCmdI2cTransfer = 501).
   *
   * The command is an extension available only on specific PowerWriter
   * devices/firmware. On success the decoded 502 response is returned. Any
   * non-OK I2C status, StatusError reply, malformed response or transport
   * failure rejects with a PowerWriterI2cError carrying both the mapped ATError
   * code and the I2C status.
   */
  async i2cTransfer(request: I2cTransferRequest): Promise<I2cTransferResponse> {
    validateI2cLimits(request);
    if (!(request.writeData instanceof Uint8Array)) {
      throw i2cInvalidParameter("I2C write data must be bytes");
    }
    if (request.writeLength !== request.writeData.length) {
      throw i2cInvalidParameter("I2C write length does not match the write data length");
    }
    let property: Uint8Array;
    try {
      property = encodePropertyI2cTransfer(request);
    } catch (error) {
      if (error instanceof ProtocolError) throw i2cInvalidParameter(error.message);
      throw error;
    }
    // The device may wait up to its bus timeout before replying; add the
    // base command timeout so device-side timeout responses can arrive.
    const effectiveTimeoutMs = request.timeoutMs || I2C_DEFAULT_TIMEOUT_MS;
    const waitTimeoutMs = Math.max(PW_AT_TIMEOUT_BASE + effectiveTimeoutMs, this.timeoutMs);
    let frame: DecodedFrame;
    try {
      frame = await this.enqueue(() => this.sendCommand(Cmd.I2cTransfer, property, waitTimeoutMs));
    } catch (error) {
      if (error instanceof PowerWriterI2cError) throw error;
      if (error instanceof PowerWriterError) {
        throw new PowerWriterI2cError(
          error.code,
          i2cStatusForHostError(error.code),
          error.detail,
          error.bytes,
        );
      }
      throw error;
    }
    if (frame.command === Cmd.StatusError) {
      const code = decodeStatusError(frame.property);
      this.lastErrorCode = code;
      throw new PowerWriterI2cError(code, i2cStatusForHostError(code));
    }
    if (frame.command !== Cmd.RspI2cTransfer) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterI2cError(
        ATError.Packet,
        I2cStatus.TransportError,
        `Expected response 0x${Cmd.RspI2cTransfer.toString(16)}, got 0x${(frame.command >>> 0).toString(16)}`,
      );
    }
    let response: I2cTransferResponse;
    try {
      response = decodeI2cTransferResponse(frame.property);
    } catch (error) {
      if (error instanceof ProtocolError) {
        this.lastErrorCode = ATError.Packet;
        throw new PowerWriterI2cError(ATError.Packet, I2cStatus.TransportError, error.message);
      }
      throw error;
    }
    if (response.status > I2cStatus.TransportError) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterI2cError(ATError.Packet, I2cStatus.Unknown);
    }
    if (
      response.writeLength > request.writeLength ||
      response.readLength > request.readLength ||
      (response.status === I2cStatus.Ok &&
        (response.writeLength !== request.writeLength || response.readLength !== request.readLength))
    ) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterI2cError(
        ATError.Packet,
        I2cStatus.TransportError,
        "I2C response lengths do not match the request",
      );
    }
    if (response.status !== I2cStatus.Ok) {
      const code = i2cStatusToError(response.status);
      this.lastErrorCode = code;
      throw new PowerWriterI2cError(
        code,
        response.status,
        undefined,
        response.readData.length > 0 ? response.readData : undefined,
      );
    }
    this.lastErrorCode = ATError.None;
    return response;
  }

  /**
   * Write bytes to an I2C slave through PowerWriter pass-through (extension
   * command, chip-specific).
   * @returns Number of write-data bytes acknowledged by the slave (equals
   * `options.data.length` on success).
   */
  async i2cWrite(options: I2cWriteOptions): Promise<number> {
    const data = options.data;
    if (!(data instanceof Uint8Array)) {
      throw i2cInvalidParameter("I2C write data must be bytes");
    }
    const accessAddress = options.accessAddress ?? 0;
    const accessAddressLength = options.accessAddressLength ?? 0;
    const clockKhz = options.clockKhz ?? 0;
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? I2C_INDEX_DEFAULT;
    const flags = options.tenBit ? I2cFlag.TenBitAddress : I2cFlag.None;
    validateI2cLimits({
      flags,
      slaveAddress: options.slaveAddress,
      accessAddress,
      accessAddressLength,
      writeLength: data.length,
      readLength: 0,
      clockKhz,
      timeoutMs,
      index,
    });
    const response = await this.i2cTransfer({
      flags,
      slaveAddress: options.slaveAddress,
      accessAddressLength,
      accessAddress,
      writeLength: data.length,
      readLength: 0,
      clockKhz,
      timeoutMs,
      index,
      writeData: data,
    });
    this.info(
      `I2C write: slave=${hexValue(options.slaveAddress)} access-address=${hexValue(accessAddress)} ` +
      `access-address-length=${accessAddressLength} data=${response.writeLength} byte(s) index=${hexValue(index)}`,
    );
    return response.writeLength;
  }

  /**
   * Read bytes from an I2C slave through PowerWriter pass-through (extension
   * command, chip-specific).
   * @returns The read bytes; the length equals `options.readLength` on success.
   */
  async i2cRead(options: I2cReadOptions): Promise<Uint8Array> {
    const accessAddress = options.accessAddress ?? 0;
    const accessAddressLength = options.accessAddressLength ?? 0;
    const clockKhz = options.clockKhz ?? 0;
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? I2C_INDEX_DEFAULT;
    const readLength = options.readLength;
    if (!Number.isInteger(readLength) || readLength < 1 || readLength > I2C_PAGE_SIZE) {
      throw i2cInvalidParameter(`I2C read length must be 1..${I2C_PAGE_SIZE}`);
    }
    const repeatedStart = options.repeatedStart ?? accessAddressLength > 0;
    let flags: number = options.tenBit ? I2cFlag.TenBitAddress : I2cFlag.None;
    if (repeatedStart) flags |= I2cFlag.RepeatedStart;
    validateI2cLimits({
      flags,
      slaveAddress: options.slaveAddress,
      accessAddress,
      accessAddressLength,
      writeLength: 0,
      readLength,
      clockKhz,
      timeoutMs,
      index,
    });
    const response = await this.i2cTransfer({
      flags,
      slaveAddress: options.slaveAddress,
      accessAddressLength,
      accessAddress,
      writeLength: 0,
      readLength,
      clockKhz,
      timeoutMs,
      index,
      writeData: new Uint8Array(0),
    });
    this.info(
      `I2C read: slave=${hexValue(options.slaveAddress)} access-address=${hexValue(accessAddress)} ` +
      `access-address-length=${accessAddressLength} read=${response.readLength} byte(s) index=${hexValue(index)}`,
    );
    return response.readData;
  }

  /**
   * Read the target chip 4-byte checksum through the extension command
   * (ATCmdReadTargetChecksum = 503 / ATCmdRspTargetChecksum = 504).
   *
   * The command is available only on specific PowerWriter devices/firmware.
   * Returns the checksum as an unsigned 32-bit number. Any non-OK status,
   * StatusError reply, malformed response or transport failure rejects with a
   * PowerWriterTargetChecksumError carrying both the mapped ATError code and
   * the detailed E_ATTargetChecksumStatus.
   */
  async targetReadChecksum(options: TargetChecksumOptions = {}): Promise<number> {
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? 0;
    if (!Number.isInteger(timeoutMs) || timeoutMs < 0 || timeoutMs > TARGET_CHECKSUM_TIMEOUT_MAX_MS) {
      throw new PowerWriterTargetChecksumError(
        ATError.TargetChecksumInvalidParameter,
        TargetChecksumStatus.InvalidParameter,
        `Target checksum timeout must be 0..${TARGET_CHECKSUM_TIMEOUT_MAX_MS} ms`,
      );
    }
    if (!Number.isInteger(index) || index < 0 || index > TARGET_CHECKSUM_INDEX_MAX) {
      throw new PowerWriterTargetChecksumError(
        ATError.TargetChecksumInvalidParameter,
        TargetChecksumStatus.InvalidParameter,
        `Target checksum index must be 0..0x${TARGET_CHECKSUM_INDEX_MAX.toString(16).toUpperCase()}`,
      );
    }
    let property: Uint8Array;
    try {
      property = encodePropertyReadTargetChecksum({ timeoutMs, index });
    } catch (error) {
      if (error instanceof ProtocolError) {
        throw new PowerWriterTargetChecksumError(
          ATError.TargetChecksumInvalidParameter,
          TargetChecksumStatus.InvalidParameter,
          error.message,
        );
      }
      throw error;
    }
    const effectiveTimeoutMs = timeoutMs || TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS;
    const waitTimeoutMs = Math.max(PW_AT_TIMEOUT_BASE + effectiveTimeoutMs, this.timeoutMs);
    let frame: DecodedFrame;
    try {
      frame = await this.enqueue(() => this.sendCommand(Cmd.ReadTargetChecksum, property, waitTimeoutMs));
    } catch (error) {
      if (error instanceof PowerWriterTargetChecksumError) throw error;
      if (error instanceof PowerWriterError) {
        throw new PowerWriterTargetChecksumError(
          error.code,
          targetChecksumStatusForHostError(error.code),
          error.detail,
          error.bytes,
        );
      }
      throw error;
    }
    if (frame.command === Cmd.StatusError) {
      const code = decodeStatusError(frame.property);
      this.lastErrorCode = code;
      throw new PowerWriterTargetChecksumError(code, targetChecksumStatusForHostError(code));
    }
    if (frame.command !== Cmd.RspTargetChecksum) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterTargetChecksumError(
        ATError.Packet,
        TargetChecksumStatus.TransportError,
        `Expected response 0x${Cmd.RspTargetChecksum.toString(16)}, got 0x${(frame.command >>> 0).toString(16)}`,
      );
    }
    let response: TargetChecksumResponse;
    try {
      response = decodePropertyTargetChecksumResponse(frame.property);
    } catch (error) {
      if (error instanceof ProtocolError) {
        this.lastErrorCode = ATError.Packet;
        throw new PowerWriterTargetChecksumError(
          ATError.Packet, TargetChecksumStatus.TransportError, error.message);
      }
      throw error;
    }
    if (response.status > TargetChecksumStatus.TransportError) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterTargetChecksumError(ATError.Packet, TargetChecksumStatus.Unknown);
    }
    if (response.status !== TargetChecksumStatus.Ok) {
      const code = targetChecksumStatusToError(response.status);
      this.lastErrorCode = code;
      throw new PowerWriterTargetChecksumError(code, response.status);
    }
    this.lastErrorCode = ATError.None;
    const checksum = response.checksum >>> 0;
    this.info(
      `Target checksum: 0x${checksum.toString(16).toUpperCase().padStart(8, "0")} ` +
      `(timeout=${effectiveTimeoutMs} ms, index=${hexValue(index)})`,
    );
    return checksum;
  }

  /**
   * Execute a board-level PowerOnReset action through the extension command
   * (ATCmdTargetPowerOnReset = 505 / ATCmdRspTargetPowerOnReset = 506).
   *
   * The command is available only on specific PowerWriter devices/firmware.
   * Any non-OK status, StatusError reply, malformed response or transport
   * failure rejects with a PowerWriterTargetActionError carrying both the
   * mapped ATError code and the detailed E_ATTargetActionStatus.
   */
  async targetPowerOnReset(options: TargetActionOptions = {}): Promise<void> {
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? 0;
    validateTargetActionTimeout(timeoutMs);
    validateTargetActionIndex(index);
    let property: Uint8Array;
    try {
      property = encodePropertyTargetPowerOnReset({ timeoutMs, index });
    } catch (error) {
      if (error instanceof ProtocolError) {
        throw targetActionInvalidParameter(error.message);
      }
      throw error;
    }
    const effectiveTimeoutMs = timeoutMs || TARGET_ACTION_TIMEOUT_DEFAULT_MS;
    await this.runTargetAction(
      Cmd.TargetPowerOnReset,
      Cmd.RspTargetPowerOnReset,
      property,
      effectiveTimeoutMs,
      `PowerOnReset: timeout=${effectiveTimeoutMs} ms index=${hexValue(index)}`,
    );
  }

  /**
   * Enter the target test mode through the extension command
   * (ATCmdTargetEnterTestMode = 507 / ATCmdRspTargetEnterTestMode = 508).
   *
   * `mode` selects a device-defined test mode; 0 selects the firmware default.
   * Any non-OK status rejects with PowerWriterTargetActionError.
   */
  async targetEnterTestMode(options: TargetEnterTestModeOptions = {}): Promise<void> {
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? 0;
    const mode = options.mode ?? 0;
    validateTargetActionTimeout(timeoutMs);
    validateTargetActionIndex(index);
    const modeValue = requireTargetActionUint32(mode, "Target action mode");
    let property: Uint8Array;
    try {
      property = encodePropertyTargetEnterTestMode({ timeoutMs, index, mode: modeValue });
    } catch (error) {
      if (error instanceof ProtocolError) {
        throw targetActionInvalidParameter(error.message);
      }
      throw error;
    }
    const effectiveTimeoutMs = timeoutMs || TARGET_ACTION_TIMEOUT_DEFAULT_MS;
    await this.runTargetAction(
      Cmd.TargetEnterTestMode,
      Cmd.RspTargetEnterTestMode,
      property,
      effectiveTimeoutMs,
      `Enter test mode: mode=${modeValue} timeout=${effectiveTimeoutMs} ms index=${hexValue(index)}`,
    );
  }

  /**
   * Recover the target bus through the extension command
   * (ATCmdBusRecover = 509 / ATCmdRspBusRecover = 510).
   *
   * `bus` 0 selects the default I2C bus. `sclPulses` 0 selects the default 9;
   * explicit values are 1..255. Any non-OK status rejects with
   * PowerWriterTargetActionError.
   */
  async busRecover(options: BusRecoverOptions = {}): Promise<void> {
    const timeoutMs = options.timeoutMs ?? 0;
    const index = options.index ?? 0;
    const bus = options.bus ?? 0;
    const sclPulses = options.sclPulses ?? 0;
    validateTargetActionTimeout(timeoutMs);
    validateTargetActionIndex(index);
    const busValue = requireTargetActionUint32(bus, "Target action bus");
    if (!Number.isInteger(sclPulses) || sclPulses < 0 || sclPulses > BUS_RECOVER_MAX_SCL_PULSES) {
      throw targetActionInvalidParameter(
        `Bus recover SCL pulses must be 0..${BUS_RECOVER_MAX_SCL_PULSES}`,
      );
    }
    let property: Uint8Array;
    try {
      property = encodePropertyBusRecover({ timeoutMs, index, bus: busValue, sclPulses });
    } catch (error) {
      if (error instanceof ProtocolError) {
        throw targetActionInvalidParameter(error.message);
      }
      throw error;
    }
    const effectiveTimeoutMs = timeoutMs || TARGET_ACTION_TIMEOUT_DEFAULT_MS;
    const effectivePulses = sclPulses || BUS_RECOVER_DEFAULT_SCL_PULSES;
    await this.runTargetAction(
      Cmd.BusRecover,
      Cmd.RspBusRecover,
      property,
      effectiveTimeoutMs,
      `Bus recover: bus=${busValue} scl-pulses=${effectivePulses} ` +
      `timeout=${effectiveTimeoutMs} ms index=${hexValue(index)}`,
    );
  }

  /**
   * Send one target action request and validate its fixed response payload.
   */
  private async runTargetAction(
    command: number,
    responseCommand: number,
    property: Uint8Array,
    effectiveTimeoutMs: number,
    logMessage: string,
  ): Promise<void> {
    const waitTimeoutMs = Math.max(PW_AT_TIMEOUT_BASE + effectiveTimeoutMs, this.timeoutMs);
    let frame: DecodedFrame;
    try {
      frame = await this.enqueue(() => this.sendCommand(command, property, waitTimeoutMs));
    } catch (error) {
      if (error instanceof PowerWriterTargetActionError) throw error;
      if (error instanceof PowerWriterError) {
        throw new PowerWriterTargetActionError(
          error.code,
          targetActionStatusForHostError(error.code),
          error.detail,
          error.bytes,
        );
      }
      throw error;
    }
    if (frame.command === Cmd.StatusError) {
      const code = decodeStatusError(frame.property);
      this.lastErrorCode = code;
      throw new PowerWriterTargetActionError(code, targetActionStatusForHostError(code));
    }
    if (frame.command !== responseCommand) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterTargetActionError(
        ATError.Packet,
        TargetActionStatus.TransportError,
        `Expected response 0x${responseCommand.toString(16)}, got 0x${(frame.command >>> 0).toString(16)}`,
      );
    }
    let response: TargetActionResponse;
    try {
      response = decodePropertyTargetActionResponse(frame.property);
    } catch (error) {
      if (error instanceof ProtocolError) {
        this.lastErrorCode = ATError.Packet;
        throw new PowerWriterTargetActionError(
          ATError.Packet, TargetActionStatus.TransportError, error.message);
      }
      throw error;
    }
    if (response.status > TargetActionStatus.TransportError) {
      this.lastErrorCode = ATError.Packet;
      throw new PowerWriterTargetActionError(ATError.Packet, TargetActionStatus.Unknown);
    }
    if (response.status !== TargetActionStatus.Ok) {
      const code = targetActionStatusToError(response.status);
      this.lastErrorCode = code;
      throw new PowerWriterTargetActionError(code, response.status);
    }
    this.lastErrorCode = ATError.None;
    this.info(logMessage);
  }

  factoryRunSram(timeoutMs = 5000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.FactoryRunSRAMFW, encodePropertyU32(0), timeoutMs));
  }

  factoryRunFlash(timeoutMs = 5000): Promise<void> {
    return this.enqueue(() => this.sendStatus(Cmd.FactoryRunFlashFW, encodePropertyU32(0), timeoutMs));
  }

  debug(message: string): void {
    this.log?.("debug", message);
  }

  info(message: string): void {
    this.log?.("info", message);
  }

  warn(message: string): void {
    this.log?.("warn", message);
  }

  error(message: string): void {
    this.log?.("error", message);
  }
}

// Broadcast without wait_rsp is allowed to finish after a short wait. The C
// core still waits at least PW_AT_TIMEOUT_MIN (100 ms) before treating it as
// sent.
const PW_AT_TIMEOUT_MIN_SAFE = 100;

export function defaultBaudRate(): number {
  return PW_AT_DEFAULT_BAUDRATE;
}
