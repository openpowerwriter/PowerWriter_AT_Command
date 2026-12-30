/**
 * In-memory PowerWriter device simulator used by tests and the optional demo
 * mode. It speaks the same binary protocol as the real device for the command
 * set used by the GUI, but it is not a substitute for hardware validation.
 */

import type { AtTransport } from "../core/client";
import {
  Cmd,
  I2cStatus,
  PW_PACKAGE_SIZE,
  PW_PROJECT_PWD_SIZE,
  ResetType,
  Status,
  TargetActionStatus,
  TargetChecksumStatus,
} from "../core/constants";
import { ATError } from "../core/errors";
import {
  DecodedFrame,
  FrameParser,
  I2cTransferResponse,
  decodeI2cTransferRequest,
  decodeProjectInfo,
  decodePropertyBusRecover,
  decodePropertyReadTargetChecksum,
  decodePropertyTargetEnterTestMode,
  decodePropertyTargetPowerOnReset,
  decodeWriterConfig,
  encodeFrame,
  encodePropertyI2cTransferResponse,
  encodePropertyTargetActionResponse,
  encodePropertyTargetChecksumResponse,
  encodePropertyU32,
} from "../core/protocol";
import { MockI2cBus, createDefaultMockI2cBus } from "./mockI2c";

export interface MockOptions {
  encryptKey?: Uint8Array;
  encryptIv?: Uint8Array;
  writerInfo?: {
    oem: string;
    sn: string;
    hardwareVersion: string;
    bootloaderVersion: string;
    interfaceVersion: string;
  };
  /**
   * Simulated I2C bus. Defaults to a Renesas RRW30100 at 0x49 and a generic
   * 256-byte register slave at 0x50.
   */
  i2cBus?: MockI2cBus;
  /**
   * Set false to emulate a device/firmware without the I2C pass-through
   * extension (replies StatusError with ATError.Cmd to command 501).
   */
  i2cSupported?: boolean;
  /**
   * Target checksum extension (503/504) behavior: returned checksum value,
   * wire status (0 = OK), and whether the extension is supported. Defaults:
   * value 0x12345678, status OK, supported true.
   */
  checksum?: {
    value?: number;
    status?: number;
    supported?: boolean;
  };
  /**
   * Target action extensions (505..510) behavior: per-command wire status
   * (0 = OK) and support flags. All actions default to OK and supported.
   */
  actions?: {
    supported?: boolean;
    powerOnReset?: { status?: number; supported?: boolean };
    enterTestMode?: { status?: number; supported?: boolean };
    busRecover?: { status?: number; supported?: boolean };
  };
  /**
   * Project info response format and extended object fields.
   * "legacy" returns the old 9-byte ATCmdRspProjectInfo (201); "blob" streams
   * S_ATCmdRspProjectInfoObject chunks via ATCmdRspBlobObjectData (207).
   */
  projectInfo?: {
    protocol?: "legacy" | "blob";
    active?: boolean;
    size?: number;
    crc32?: number;
    projectName?: string;
    projectNameBytes?: Uint8Array;
    disableReadable?: number;
    optionByteChecksum?: number;
    totalChecksum?: bigint | number;
    firmwares?: Array<{
      flashAddr?: number;
      flashSize?: number;
      originDataCrc32?: number;
      originDataChecksum?: bigint | number;
      firmwareName?: string;
      firmwareNameBytes?: Uint8Array;
    }>;
  };
}

function writeString(target: Uint8Array, offset: number, length: number, value: string): void {
  target.fill(0, offset, offset + length);
  target.set(new TextEncoder().encode(value).subarray(0, length - 1), offset);
}

export class MockDeviceTransport implements AtTransport {
  onData?: (chunk: Uint8Array) => void;
  private parser: FrameParser;
  private opened = false;
  private memory = new Uint8Array(0x20000);
  private project = new Uint8Array(0);
  private projectName = "";
  private projectNameBytes = new Uint8Array(0);
  private projectCrc = 0;
  private projectActive = false;
  private projectInfoObject: Uint8Array = new Uint8Array(0);
  private projectInfoChunkOffset = 0;
  private readonly projectInfoProtocol: "legacy" | "blob";
  private readonly projectInfoConfig: NonNullable<MockOptions["projectInfo"]>;
  private baudRate = 9600;
  private targetConnected = false;
  private offlineProgress = 0;
  private offlineTotal = 0;
  private offlineStarted = false;
  private offlineComplete = false;
  private readonly writerInfo: NonNullable<MockOptions["writerInfo"]>;
  /** Simulated I2C bus, exposed for tests that inspect slave state. */
  readonly i2cBus: MockI2cBus;
  private readonly i2cSupported: boolean;
  private readonly checksumValue: number;
  private readonly checksumStatus: number;
  private readonly checksumSupported: boolean;
  private readonly actionsSupported: boolean;
  private readonly actionStatuses: Record<"powerOnReset" | "enterTestMode" | "busRecover", number>;
  private readonly actionSupported: Record<"powerOnReset" | "enterTestMode" | "busRecover", boolean>;

  constructor(private readonly options: MockOptions = {}) {
    this.writerInfo = options.writerInfo ?? {
      oem: "PWX1",
      sn: "DEMO000000000001",
      hardwareVersion: "1.0",
      bootloaderVersion: "1.0.0",
      interfaceVersion: "1.0.0",
    };
    this.i2cBus = options.i2cBus ?? createDefaultMockI2cBus();
    this.i2cSupported = options.i2cSupported ?? true;
    this.checksumValue = (options.checksum?.value ?? 0x12345678) >>> 0;
    this.checksumStatus = options.checksum?.status ?? TargetChecksumStatus.Ok;
    this.checksumSupported = options.checksum?.supported ?? true;
    this.actionsSupported = options.actions?.supported ?? true;
    this.actionStatuses = {
      powerOnReset: options.actions?.powerOnReset?.status ?? TargetActionStatus.Ok,
      enterTestMode: options.actions?.enterTestMode?.status ?? TargetActionStatus.Ok,
      busRecover: options.actions?.busRecover?.status ?? TargetActionStatus.Ok,
    };
    this.actionSupported = {
      powerOnReset: options.actions?.powerOnReset?.supported ?? true,
      enterTestMode: options.actions?.enterTestMode?.supported ?? true,
      busRecover: options.actions?.busRecover?.supported ?? true,
    };
    this.projectInfoConfig = options.projectInfo ?? {};
    this.projectInfoProtocol = this.projectInfoConfig.protocol ?? "legacy";
    this.projectActive = this.projectInfoConfig.active ?? false;
    if (this.projectInfoConfig.size !== undefined) {
      this.project = new Uint8Array(this.projectInfoConfig.size);
    }
    this.projectCrc = (this.projectInfoConfig.crc32 ?? 0) >>> 0;
    if (this.projectInfoConfig.projectNameBytes && this.projectInfoConfig.projectNameBytes.length > 0) {
      this.projectNameBytes = this.projectInfoConfig.projectNameBytes.slice();
      this.projectName = new TextDecoder().decode(this.projectNameBytes);
    } else if (this.projectInfoConfig.projectName !== undefined) {
      this.projectName = this.projectInfoConfig.projectName;
      this.projectNameBytes = new TextEncoder().encode(this.projectName);
    }
    this.parser = new FrameParser(this.decodeOptions());
    for (let i = 0; i < this.memory.length; i += 1) this.memory[i] = 0xff;
  }

  private decodeOptions() {
    return this.options.encryptKey && this.options.encryptIv
      ? { encryptKey: this.options.encryptKey, encryptIv: this.options.encryptIv }
      : {};
  }

  async open(): Promise<void> {
    this.opened = true;
  }

  async close(): Promise<void> {
    this.opened = false;
  }

  async setBaudRate(baudRate: number): Promise<void> {
    this.baudRate = baudRate;
  }

  getBaudRate(): number {
    return this.baudRate;
  }

  async write(data: Uint8Array): Promise<void> {
    if (!this.opened) throw new Error("Mock transport is not open");
    const frames = this.parser.feed(data);
    for (const frame of frames) {
      const response = this.respond(frame);
      if (response) {
        queueMicrotask(() => this.onData?.(response));
      }
    }
  }

  private property(frame: DecodedFrame): DataView {
    return new DataView(frame.property.buffer, frame.property.byteOffset, frame.property.byteLength);
  }

  private statusOk(): Uint8Array {
    return encodeFrame(Cmd.StatusOK, encodePropertyU32(0), this.decodeOptions());
  }

  private statusError(code: number): Uint8Array {
    return encodeFrame(Cmd.StatusError, encodePropertyU32(code), this.decodeOptions());
  }

  private response(command: number, property: Uint8Array): Uint8Array {
    return encodeFrame(command, property, this.decodeOptions());
  }

  /** Build the S_ATCmdRspProjectInfoObject payload for the blob response mode. */
  private buildProjectInfoObject(): Uint8Array<ArrayBuffer> {
    const config = this.projectInfoConfig;
    const encodeName = (
      rawBytes: Uint8Array | undefined,
      text: string | undefined,
      fallback: string,
    ): Uint8Array => {
      let raw = rawBytes;
      if (!raw || raw.length === 0) {
        raw = new TextEncoder().encode(text && text.length > 0 ? text : fallback);
      }
      const withNul = new Uint8Array(raw.length + 1);
      withNul.set(raw);
      return withNul;
    };
    let projectName: Uint8Array;
    if (this.projectNameBytes.length > 0) {
      projectName = encodeName(this.projectNameBytes, undefined, "demo.pkg");
    } else if (this.projectName.length > 0) {
      projectName = encodeName(undefined, this.projectName, "demo.pkg");
    } else {
      projectName = encodeName(undefined, "demo.pkg", "demo.pkg");
    }
    const firmwares = (config.firmwares ?? []).map((firmware) => ({
      flashAddr: (firmware.flashAddr ?? 0) >>> 0,
      flashSize: (firmware.flashSize ?? 0) >>> 0,
      originDataCrc32: (firmware.originDataCrc32 ?? 0) >>> 0,
      originDataChecksum: BigInt(firmware.originDataChecksum ?? 0),
      name: encodeName(firmware.firmwareNameBytes, firmware.firmwareName, "firmware.bin"),
    }));
    let totalSize = 28 + projectName.length;
    for (const firmware of firmwares) totalSize += 24 + firmware.name.length;

    const blob = new Uint8Array(totalSize);
    const view = new DataView(blob.buffer);
    blob[0] = this.projectActive ? 1 : 0;
    blob[1] = (config.disableReadable ?? 0) & 0xff;
    view.setUint16(2, projectName.length, true);
    view.setUint32(4, this.project.length, true);
    view.setUint32(8, this.projectCrc, true);
    view.setUint32(12, config.optionByteChecksum ?? 0, true);
    view.setUint32(16, firmwares.length, true);
    view.setBigUint64(20, BigInt(config.totalChecksum ?? 0), true);
    let cursor = 28;
    blob.set(projectName, cursor);
    cursor += projectName.length;
    for (const firmware of firmwares) {
      view.setUint32(cursor, firmware.flashAddr, true);
      view.setUint32(cursor + 4, firmware.flashSize, true);
      view.setUint32(cursor + 8, firmware.originDataCrc32, true);
      view.setBigUint64(cursor + 12, firmware.originDataChecksum, true);
      view.setUint32(cursor + 20, firmware.name.length, true);
      cursor += 24;
      blob.set(firmware.name, cursor);
      cursor += firmware.name.length;
    }
    return blob;
  }

  private respond(frame: DecodedFrame): Uint8Array {
    switch (frame.command) {
      case Cmd.GetWriterInfo: {
        const property = new Uint8Array(64);
        writeString(property, 0, 8, this.writerInfo.oem);
        writeString(property, 8, 32, this.writerInfo.sn);
        writeString(property, 40, 8, this.writerInfo.hardwareVersion);
        writeString(property, 48, 8, this.writerInfo.bootloaderVersion);
        writeString(property, 56, 8, this.writerInfo.interfaceVersion);
        return this.response(Cmd.RspWriterInfo, property);
      }
      case Cmd.GetWriterCfg:
        return this.response(Cmd.RspWriterCfg, this.configResponse());
      case Cmd.SetWriterCfg:
        return this.statusOk();
      case Cmd.SetBaudRate:
        this.baudRate = this.property(frame).getUint32(0, true);
        return this.statusOk();
      case Cmd.ConnectTarget:
        this.targetConnected = true;
        return this.statusOk();
      case Cmd.GetTargetStatus:
        return this.targetConnected ? this.statusOk() : this.statusError(ATError.TargetConnect);
      case Cmd.GetTargetChipID: {
        const property = new Uint8Array(17);
        property[0] = 12;
        for (let i = 0; i < 12; i += 1) property[1 + i] = 0xa0 + i;
        return this.response(Cmd.RspTargetChipID, property);
      }
      case Cmd.ReadTargetMemory: {
        const view = this.property(frame);
        const address = view.getUint32(0, true);
        const size = Math.min(view.getUint32(4, true), PW_PACKAGE_SIZE);
        const property = new Uint8Array(8 + size);
        const out = new DataView(property.buffer);
        out.setUint32(0, address, true);
        out.setUint32(4, size, true);
        for (let i = 0; i < size; i += 1) {
          property[8 + i] = this.memory[(address + i) % this.memory.length];
        }
        return this.response(Cmd.RspTargetMemory, property);
      }
      case Cmd.EraseTarget:
        this.memory.fill(0xff);
        return this.statusOk();
      case Cmd.EraseTargetSectors: {
        const view = this.property(frame);
        const address = view.getUint32(0, true);
        const size = view.getUint32(4, true);
        this.memory.fill(0xff, address % this.memory.length, Math.min(this.memory.length, (address + size) % this.memory.length));
        return this.statusOk();
      }
      case Cmd.WriteTargetMemoryPrepare:
        return this.statusOk();
      case Cmd.WriteTargetMemory: {
        const view = this.property(frame);
        const address = view.getUint32(0, true);
        const size = Math.min(view.getUint32(4, true), PW_PACKAGE_SIZE, frame.property.length - 8);
        this.memory.set(frame.property.subarray(8, 8 + size), address % this.memory.length);
        return this.statusOk();
      }
      case Cmd.ReadTargetOptionByte: {
        const property = new Uint8Array(4 + 16);
        new DataView(property.buffer).setUint32(0, 16, true);
        for (let i = 0; i < 16; i += 1) property[4 + i] = i;
        return this.response(Cmd.RspTargetOptionByte, property);
      }
      case Cmd.WriteTargetVendorOptionByte:
      case Cmd.WriteTargetUserOptionByte:
      case Cmd.TargetReset:
        if (frame.command === Cmd.TargetReset) this.targetConnected = false;
        return this.statusOk();
      case Cmd.GetProjectInfo: {
        if (this.projectInfoProtocol === "blob") {
          if (this.projectInfoObject.length === 0 ||
              this.projectInfoChunkOffset >= this.projectInfoObject.length) {
            this.projectInfoObject = this.buildProjectInfoObject();
            this.projectInfoChunkOffset = 0;
          }
          const totalSize = this.projectInfoObject.length;
          const packSize = Math.min(PW_PACKAGE_SIZE, totalSize - this.projectInfoChunkOffset);
          const property = new Uint8Array(12 + packSize);
          const view = new DataView(property.buffer);
          view.setUint32(0, totalSize, true);
          view.setUint32(4, this.projectInfoChunkOffset + packSize, true);
          view.setUint32(8, packSize, true);
          property.set(
            this.projectInfoObject.subarray(this.projectInfoChunkOffset,
                                            this.projectInfoChunkOffset + packSize),
            12,
          );
          this.projectInfoChunkOffset += packSize;
          return this.response(Cmd.RspBlobObjectData, property);
        }
        const property = new Uint8Array(9);
        const view = new DataView(property.buffer);
        property[0] = this.projectActive ? 1 : 0;
        view.setUint32(1, this.project.length, true);
        view.setUint32(5, this.projectCrc, true);
        return this.response(Cmd.RspProjectInfo, property);
      }
      case Cmd.LoadProject: {
        const view = this.property(frame);
        const size = view.getUint32(16, true);
        this.project = new Uint8Array(size);
        this.projectCrc = view.getUint32(20, true);
        const rawName = frame.property.subarray(24, 24 + 255);
        const nul = rawName.indexOf(0);
        this.projectNameBytes = rawName.slice(0, nul >= 0 ? nul : rawName.length);
        this.projectName = new TextDecoder().decode(this.projectNameBytes);
        this.projectActive = false;
        this.projectInfoObject = new Uint8Array(0);
        this.projectInfoChunkOffset = 0;
        return this.statusOk();
      }
      case Cmd.LoadProjectSend: {
        const view = this.property(frame);
        const offset = view.getUint32(0, true);
        const size = Math.min(view.getUint32(4, true), PW_PACKAGE_SIZE);
        if (offset + size <= this.project.length) {
          this.project.set(frame.property.subarray(8, 8 + size), offset);
        }
        if (offset + size >= this.project.length) this.projectActive = true;
        return this.statusOk();
      }
      case Cmd.DisableProject:
        this.projectActive = false;
        this.projectInfoObject = new Uint8Array(0);
        this.projectInfoChunkOffset = 0;
        return this.statusOk();
      case Cmd.StartOffline:
        this.offlineStarted = true;
        this.offlineComplete = false;
        this.offlineProgress = 0;
        this.offlineTotal = 100;
        return this.statusOk();
      case Cmd.GetOfflineStatus:
        if (!this.offlineStarted) {
          return this.response(Cmd.StatusError, encodePropertyU32(ATError.OfflineDisable).subarray(0, 4));
        }
        if (this.offlineComplete) {
          return this.response(Cmd.StatusOK, new Uint8Array(0));
        }
        if (this.offlineProgress < this.offlineTotal) {
          const property = new Uint8Array(8);
          const view = new DataView(property.buffer);
          view.setUint32(0, this.offlineTotal, true);
          view.setUint32(4, this.offlineProgress, true);
          this.offlineProgress += 25;
          return this.response(Cmd.StatusProgress, property);
        }
        this.offlineComplete = true;
        this.offlineTotal = 0;
        return this.response(Cmd.StatusOK, new Uint8Array(0));
      case Cmd.SwitchOfflineProject:
        return this.statusOk();
      case Cmd.StartOfflineWithBarcode:
        this.offlineStarted = true;
        this.offlineComplete = false;
        this.offlineProgress = 0;
        this.offlineTotal = 100;
        return this.statusOk();
      case Cmd.Broadcast:
        return this.response(Cmd.Broadcast, frame.property.slice());
      case Cmd.I2cTransfer: {
        if (!this.i2cSupported) return this.statusError(ATError.Cmd);
        let result: I2cTransferResponse;
        try {
          const request = decodeI2cTransferRequest(frame.property);
          result = this.i2cBus.execute(request);
        } catch {
          result = {
            status: I2cStatus.InvalidParameter,
            writeLength: 0,
            readLength: 0,
            readData: new Uint8Array(0),
          };
        }
        return this.response(Cmd.RspI2cTransfer, encodePropertyI2cTransferResponse(result));
      }
      case Cmd.ReadTargetChecksum: {
        if (!this.checksumSupported) return this.statusError(ATError.Cmd);
        try {
          decodePropertyReadTargetChecksum(frame.property);
        } catch {
          return this.response(
            Cmd.RspTargetChecksum,
            encodePropertyTargetChecksumResponse({
              status: TargetChecksumStatus.InvalidParameter,
              checksum: 0,
            }),
          );
        }
        const status = this.checksumStatus;
        return this.response(
          Cmd.RspTargetChecksum,
          encodePropertyTargetChecksumResponse({
            status,
            checksum: status === TargetChecksumStatus.Ok ? this.checksumValue : 0,
          }),
        );
      }
      case Cmd.TargetPowerOnReset: {
        if (!this.actionsSupported || !this.actionSupported.powerOnReset) {
          return this.statusError(ATError.Cmd);
        }
        let valid = true;
        try {
          decodePropertyTargetPowerOnReset(frame.property);
        } catch {
          valid = false;
        }
        return this.response(
          Cmd.RspTargetPowerOnReset,
          encodePropertyTargetActionResponse({
            status: valid ? this.actionStatuses.powerOnReset : TargetActionStatus.InvalidParameter,
            reserved: 0,
          }),
        );
      }
      case Cmd.TargetEnterTestMode: {
        if (!this.actionsSupported || !this.actionSupported.enterTestMode) {
          return this.statusError(ATError.Cmd);
        }
        let valid = true;
        try {
          decodePropertyTargetEnterTestMode(frame.property);
        } catch {
          valid = false;
        }
        return this.response(
          Cmd.RspTargetEnterTestMode,
          encodePropertyTargetActionResponse({
            status: valid ? this.actionStatuses.enterTestMode : TargetActionStatus.InvalidParameter,
            reserved: 0,
          }),
        );
      }
      case Cmd.BusRecover: {
        if (!this.actionsSupported || !this.actionSupported.busRecover) {
          return this.statusError(ATError.Cmd);
        }
        let valid = true;
        try {
          decodePropertyBusRecover(frame.property);
        } catch {
          valid = false;
        }
        return this.response(
          Cmd.RspBusRecover,
          encodePropertyTargetActionResponse({
            status: valid ? this.actionStatuses.busRecover : TargetActionStatus.InvalidParameter,
            reserved: 0,
          }),
        );
      }
      case Cmd.FactoryRunSRAMFW:
      case Cmd.FactoryRunFlashFW:
        return this.statusOk();
      default:
        return this.statusError(ATError.Cmd);
    }
  }

  private configResponse(): Uint8Array {
    const property = new Uint8Array(70);
    writeString(property, 0, 16, "DemoVendor");
    writeString(property, 16, 16, "DemoSeries");
    writeString(property, 32, 16, "DemoModel");
    property[48] = 0;
    property[49] = 1;
    property[50] = 1;
    property[51] = 0;
    property[52] = 0;
    property[53] = 0;
    new DataView(property.buffer).setUint32(54, 0, true);
    property[58] = 0;
    new DataView(property.buffer).setUint16(59, 0, true);
    new DataView(property.buffer).setUint16(61, 0, true);
    property[63] = 0;
    property[64] = 0;
    new DataView(property.buffer).setUint16(65, 0, true);
    new DataView(property.buffer).setUint16(67, 0, true);
    property[69] = ResetType.HwCoreReset;
    return property;
  }
}
