/**
 * High-level PowerWriter AT client for the browser.
 *
 * This is the Web counterpart of powerwriter_at_commander_python's
 * PowerWriterAT class. It keeps a single command in flight, mirrors the C
 * core's 256-byte chunking, and exposes the same operations used by the GUI.
 */

import {
  BARCODE_MAX_STRING_SIZE,
  BroadcastDir,
  Cmd,
  PW_AT_DEFAULT_BAUDRATE,
  PW_AT_TIMEOUT_BASE,
  PW_AT_TIMEOUT_WRITE,
  PW_MAX_FILE_NAME,
  PW_PACKAGE_SIZE,
  PW_PROJECT_PWD_SIZE,
  ResetType,
  SwitchReloadType,
  hex32,
} from "./constants";
import { ATError, PowerWriterError, ProtocolError } from "./errors";
import {
  BarcodeOptions,
  DecodedFrame,
  FrameParser,
  MemoryBlock,
  OfflineStatus,
  OptionByte,
  ProjectInfo,
  TargetChipId,
  WriterConfig,
  WriterInfo,
  decodeBroadcast,
  decodeOfflineStatus,
  decodeOptionByte,
  decodeProjectInfo,
  decodeTargetChipId,
  decodeTargetMemory,
  decodeWriterConfig,
  decodeWriterInfo,
  encodeFrame,
  encodePropertyBarcode,
  encodePropertyBroadcast,
  encodePropertyEraseSector,
  encodePropertyLoadProject,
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
    return this.enqueue(() => this.query(Cmd.GetProjectInfo, encodePropertyU32(0), Cmd.RspProjectInfo, (frame) => decodeProjectInfo(frame.property)));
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
