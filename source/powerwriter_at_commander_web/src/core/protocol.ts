/**
 * Binary protocol codec for PowerWriter AT.
 *
 * The wire format mirrors powerwriter_at_type.h / powerwriter_at_api.c:
 *   "PWAT" | uint32 frameLength | command payload | uint32 CRC32
 * The payload is command type (int32), property size (uint32), property and,
 * when encryption is enabled, zero padding to 16 bytes.
 */

import { aesCbcDecrypt, aesCbcEncrypt } from "./aes";
import { crc32 } from "./crc32";
import {
  BARCODE_MAX_STRING_SIZE,
  Cmd,
  FRAME_HEADER,
  FRAME_HEADER_SIZE,
  PAYLOAD_ALIGN,
  PW_MAX_FILE_NAME,
  PW_PACKAGE_SIZE,
  PW_PROJECT_PWD_SIZE,
  roundUp,
} from "./constants";
import { ProtocolError } from "./errors";

export interface DecodeOptions {
  encryptKey?: Uint8Array;
  encryptIv?: Uint8Array;
}

export interface WriterInfo {
  oem: string;
  sn: string;
  hardwareVersion: string;
  bootloaderVersion: string;
  interfaceVersion: string;
}

export interface WriterConfig {
  targetVendor: string;
  targetSeries: string;
  targetModel: string;
  eraseType: number;
  outputVextType: number;
  clockType: number;
  buzzerEnable: number;
  obUpdateType: number;
  limitNumberEnable: number;
  limitNumber: number;
  targetAutoEnable: number;
  targetAutoInDebounce: number;
  targetAutoOutDebounce: number;
  disablePowerAp: number;
  runAp: number;
  powerOnDebounce: number;
  powerOffDebounce: number;
  resetType: number;
}

export interface TargetChipId {
  data: Uint8Array;
}

export interface MemoryBlock {
  address: number;
  data: Uint8Array;
}

export interface OptionByte {
  data: Uint8Array;
}

export interface ProjectInfo {
  active: boolean;
  size: number;
  crc32: number;
}

export interface Progress {
  total: number;
  processed: number;
}

export interface OfflineStatus {
  state: number;
  progress?: Progress;
  errorCode: number;
}

export interface BroadcastResponse {
  keepFrame: number;
  direction: number;
  data: Uint8Array;
}

export interface DecodedFrame {
  command: number;
  commandSize: number;
  property: Uint8Array;
  frameLength: number;
  raw: Uint8Array;
}

const textDecoder = new TextDecoder("utf-8", { fatal: false });

function readCString(bytes: Uint8Array, offset: number, length: number): string {
  const view = bytes.subarray(offset, offset + length);
  const nul = view.indexOf(0);
  return textDecoder.decode(nul >= 0 ? view.subarray(0, nul) : view);
}

function writeCString(target: Uint8Array, offset: number, length: number, text: string): void {
  target.fill(0, offset, offset + length);
  const encoded = new TextEncoder().encode(text);
  target.set(encoded.subarray(0, Math.max(0, length - 1)), offset);
}

export function encodeUtf8(text: string): Uint8Array {
  return new TextEncoder().encode(text);
}

export function encodePropertyWriterInfo(): Uint8Array {
  return new Uint8Array(4);
}

export function encodePropertyRead(address: number, size: number): Uint8Array {
  const result = new Uint8Array(8);
  const view = new DataView(result.buffer);
  view.setUint32(0, address >>> 0, true);
  view.setUint32(4, size >>> 0, true);
  return result;
}

export function encodePropertyEraseSector(address: number, size: number): Uint8Array {
  return encodePropertyRead(address, size);
}

export function encodePropertyU32(value: number): Uint8Array {
  const result = new Uint8Array(4);
  new DataView(result.buffer).setUint32(0, value >>> 0, true);
  return result;
}

export function encodePropertyWriterConfig(config: WriterConfig): Uint8Array {
  const result = new Uint8Array(70);
  const view = new DataView(result.buffer);
  writeCString(result, 0, 16, config.targetVendor);
  writeCString(result, 16, 16, config.targetSeries);
  writeCString(result, 32, 16, config.targetModel);
  result[48] = config.eraseType & 0xff;
  result[49] = config.outputVextType & 0xff;
  result[50] = config.clockType & 0xff;
  result[51] = config.buzzerEnable & 0xff;
  result[52] = config.obUpdateType & 0xff;
  result[53] = config.limitNumberEnable & 0xff;
  view.setUint32(54, config.limitNumber >>> 0, true);
  result[58] = config.targetAutoEnable & 0xff;
  view.setUint16(59, config.targetAutoInDebounce & 0xffff, true);
  view.setUint16(61, config.targetAutoOutDebounce & 0xffff, true);
  result[63] = config.disablePowerAp & 0xff;
  result[64] = config.runAp & 0xff;
  view.setUint16(65, config.powerOnDebounce & 0xffff, true);
  view.setUint16(67, config.powerOffDebounce & 0xffff, true);
  result[69] = config.resetType & 0xff;
  return result;
}

export function encodePropertyWrite(address: number, data: Uint8Array): Uint8Array {
  if (data.length > PW_PACKAGE_SIZE) throw new ProtocolError("Write block exceeds 256 bytes");
  const result = new Uint8Array(8 + data.length);
  const view = new DataView(result.buffer);
  view.setUint32(0, address >>> 0, true);
  view.setUint32(4, data.length, true);
  result.set(data, 8);
  return result;
}

export function encodePropertyLoadProject(
  nameBytes: Uint8Array,
  passwordBytes: Uint8Array,
  projectSize: number,
  projectCrc: number,
): Uint8Array {
  if (passwordBytes.length > PW_PROJECT_PWD_SIZE) {
    throw new ProtocolError("Project password must be at most 16 bytes");
  }
  const result = new Uint8Array(16 + 4 + 4 + PW_MAX_FILE_NAME);
  const view = new DataView(result.buffer);
  result.fill(0, 0, 16);
  result.set(passwordBytes, 0);
  view.setUint32(16, projectSize >>> 0, true);
  view.setUint32(20, projectCrc >>> 0, true);
  result.fill(0, 24, 24 + PW_MAX_FILE_NAME);
  result.set(nameBytes.subarray(0, PW_MAX_FILE_NAME - 1), 24);
  return result;
}

export function encodePropertyLoadProjectSend(offset: number, data: Uint8Array): Uint8Array {
  if (data.length > PW_PACKAGE_SIZE) throw new ProtocolError("Project block exceeds 256 bytes");
  // The C core sends the complete S_ATCmdLoadProjectSend structure (8 + 256
  // bytes) even for the final short block. Keep the fixed property length so
  // frames match the device and the C core byte-for-byte.
  const result = new Uint8Array(8 + PW_PACKAGE_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, offset >>> 0, true);
  view.setUint32(4, data.length, true);
  result.set(data, 8);
  return result;
}

export function encodePropertySwitchProject(
  nameBytes: Uint8Array,
  passwordBytes: Uint8Array,
  reload: boolean,
): Uint8Array {
  const result = new Uint8Array(4 + PW_PROJECT_PWD_SIZE + PW_MAX_FILE_NAME);
  const view = new DataView(result.buffer);
  view.setUint32(0, reload ? 1 : 0, true);
  result.fill(0, 4, 20);
  result.set(passwordBytes.subarray(0, PW_PROJECT_PWD_SIZE), 4);
  result.fill(0, 20, 20 + PW_MAX_FILE_NAME);
  result.set(nameBytes.subarray(0, PW_MAX_FILE_NAME - 1), 20);
  return result;
}

export interface BarcodeOptions {
  value: string;
  valueType: number;
  programType: number;
  address: number;
  align: boolean;
  alignToBytes: number;
  padding: number;
}

export function encodePropertyBarcode(options: BarcodeOptions): Uint8Array {
  const barcode = new TextEncoder().encode(options.value);
  if (!barcode.length) throw new ProtocolError("Barcode value is empty");
  if (barcode.length > BARCODE_MAX_STRING_SIZE - 1) {
    throw new ProtocolError(`Barcode exceeds ${BARCODE_MAX_STRING_SIZE - 1} bytes`);
  }
  const result = new Uint8Array(16 + barcode.length + 1);
  const view = new DataView(result.buffer);
  view.setUint32(0, options.valueType >>> 0, true);
  result[4] = options.align ? 1 : 0;
  view.setUint16(5, options.alignToBytes & 0xffff, true);
  result[7] = options.padding & 0xff;
  view.setUint32(8, options.programType >>> 0, true);
  view.setUint32(12, options.address >>> 0, true);
  result.set(barcode, 16);
  result[16 + barcode.length] = 0;
  return result;
}

export function encodePropertyBroadcast(
  data: Uint8Array,
  direction: number,
  keepFrame: boolean,
): Uint8Array {
  if (data.length > PW_PACKAGE_SIZE) throw new ProtocolError("Broadcast data exceeds 256 bytes");
  const result = new Uint8Array(9 + data.length);
  const view = new DataView(result.buffer);
  result[0] = keepFrame ? 1 : 0;
  view.setUint32(1, direction >>> 0, true);
  view.setUint32(5, data.length, true);
  result.set(data, 9);
  return result;
}

export function encodeFrame(
  command: number,
  property: Uint8Array,
  options: DecodeOptions = {},
): Uint8Array {
  const encrypt = Boolean(options.encryptKey && options.encryptIv);
  const rawPayloadSize = 8 + property.length;
  const payloadSize = encrypt ? roundUp(rawPayloadSize, PAYLOAD_ALIGN) : rawPayloadSize;
  const total = FRAME_HEADER_SIZE + 4 + payloadSize + 4;
  const frame = new Uint8Array(total);
  const view = new DataView(frame.buffer);
  for (let i = 0; i < 4; i += 1) frame[i] = FRAME_HEADER.charCodeAt(i);
  view.setUint32(4, total, true);
  view.setUint32(8, command >>> 0, true);
  view.setUint32(12, property.length >>> 0, true);
  frame.set(property, 16);
  const crcOffset = 8 + payloadSize;
  const crc = crc32(frame.subarray(0, crcOffset));
  view.setUint32(crcOffset, crc, true);
  if (encrypt) {
    const encrypted = aesCbcEncrypt(
      frame.subarray(8, 8 + payloadSize),
      options.encryptKey!,
      options.encryptIv!,
    );
    frame.set(encrypted, 8);
  }
  return frame;
}

export function decodeFrame(bytes: Uint8Array, options: DecodeOptions = {}): DecodedFrame {
  if (bytes.length < 20) throw new ProtocolError("Frame is shorter than the minimum length");
  for (let i = 0; i < 4; i += 1) {
    if (bytes[i] !== FRAME_HEADER.charCodeAt(i)) {
      throw new ProtocolError("Frame header is not PWAT");
    }
  }
  const view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
  const frameLength = view.getUint32(4, true);
  if (frameLength !== bytes.length) {
    throw new ProtocolError(`Frame length mismatch: header=${frameLength}, actual=${bytes.length}`);
  }
  const payloadSize = frameLength - 12;
  if (payloadSize < 8 || payloadSize % 1 !== 0) {
    throw new ProtocolError("Invalid frame payload size");
  }
  let payload: Uint8Array<ArrayBufferLike> = bytes.slice(8, 8 + payloadSize);
  if (options.encryptKey && options.encryptIv) {
    if (payloadSize % 16 !== 0) throw new ProtocolError("Encrypted payload is not aligned");
    payload = aesCbcDecrypt(payload, options.encryptKey, options.encryptIv);
  }
  const expected = view.getUint32(frameLength - 4, true);
  const actual = crc32(bytes.subarray(0, frameLength - 4));
  // When encrypted, the CRC is calculated over the decrypted payload, not the
  // bytes on the wire. Rebuild a plaintext prefix for the CRC check.
  const plainPrefix = new Uint8Array(frameLength - 4);
  plainPrefix.set(bytes.subarray(0, 8), 0);
  plainPrefix.set(payload, 8);
  const plainCrc = crc32(plainPrefix);
  if (expected !== (options.encryptKey && options.encryptIv ? plainCrc : actual)) {
    throw new ProtocolError("Frame CRC32 check failed");
  }
  const payloadView = new DataView(payload.buffer, payload.byteOffset, payload.byteLength);
  const command = payloadView.getUint32(0, true);
  const commandSize = payloadView.getUint32(4, true);
  if (commandSize > payloadSize - 8) {
    throw new ProtocolError("Command property size exceeds frame payload");
  }
  return {
    command,
    commandSize,
    property: payload.subarray(8, 8 + commandSize),
    frameLength,
    raw: bytes,
  };
}

export function decodeWriterInfo(property: Uint8Array): WriterInfo {
  if (property.length < 64) throw new ProtocolError("Writer info response is too short");
  return {
    oem: readCString(property, 0, 8),
    sn: readCString(property, 8, 32),
    hardwareVersion: readCString(property, 40, 8),
    bootloaderVersion: readCString(property, 48, 8),
    interfaceVersion: readCString(property, 56, 8),
  };
}

export function decodeWriterConfig(property: Uint8Array): WriterConfig {
  if (property.length < 70) throw new ProtocolError("Writer config response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return {
    targetVendor: readCString(property, 0, 16),
    targetSeries: readCString(property, 16, 16),
    targetModel: readCString(property, 32, 16),
    eraseType: property[48],
    outputVextType: property[49],
    clockType: property[50],
    buzzerEnable: property[51],
    obUpdateType: property[52],
    limitNumberEnable: property[53],
    limitNumber: view.getUint32(54, true),
    targetAutoEnable: property[58],
    targetAutoInDebounce: view.getUint16(59, true),
    targetAutoOutDebounce: view.getUint16(61, true),
    disablePowerAp: property[63],
    runAp: property[64],
    powerOnDebounce: view.getUint16(65, true),
    powerOffDebounce: view.getUint16(67, true),
    resetType: property[69],
  };
}

export function decodeTargetChipId(property: Uint8Array): TargetChipId {
  if (property.length < 1) throw new ProtocolError("Chip ID response is too short");
  const length = Math.min(property[0], 16, property.length - 1);
  return { data: property.slice(1, 1 + length) };
}

export function decodeTargetMemory(property: Uint8Array): MemoryBlock {
  if (property.length < 8) throw new ProtocolError("Memory response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const address = view.getUint32(0, true);
  const size = Math.min(view.getUint32(4, true), PW_PACKAGE_SIZE, property.length - 8);
  return { address, data: property.slice(8, 8 + size) };
}

export function decodeOptionByte(property: Uint8Array): OptionByte {
  if (property.length < 4) throw new ProtocolError("OptionByte response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const size = Math.min(view.getUint32(0, true), property.length - 4);
  return { data: property.slice(4, 4 + size) };
}

export function decodeProjectInfo(property: Uint8Array): ProjectInfo {
  if (property.length < 9) throw new ProtocolError("Project info response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return {
    active: property[0] !== 0,
    size: view.getUint32(1, true),
    crc32: view.getUint32(5, true),
  };
}

export function decodeBroadcast(property: Uint8Array): BroadcastResponse {
  if (property.length < 9) throw new ProtocolError("Broadcast response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const size = Math.min(view.getUint32(5, true), PW_PACKAGE_SIZE, property.length - 9);
  return {
    keepFrame: property[0],
    direction: view.getUint32(1, true),
    data: property.slice(9, 9 + size),
  };
}

export function decodeStatusError(property: Uint8Array): number {
  if (property.length < 4) return 0;
  return new DataView(property.buffer, property.byteOffset, property.byteLength).getUint32(0, true);
}

export function decodeProgress(property: Uint8Array): Progress {
  if (property.length < 8) throw new ProtocolError("Progress response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return { total: view.getUint32(0, true), processed: view.getUint32(4, true) };
}

export function decodeOfflineStatus(frame: DecodedFrame): OfflineStatus {
  if (frame.command === Cmd.StatusOK) return { state: 0, errorCode: 0 };
  if (frame.command === Cmd.StatusError) {
    return { state: 2, errorCode: decodeStatusError(frame.property) };
  }
  if (frame.command === Cmd.StatusProgress) {
    return { state: 1, progress: decodeProgress(frame.property), errorCode: 0 };
  }
  return { state: -1, errorCode: 0 };
}

export class FrameParser {
  private buffer = new Uint8Array(0);

  constructor(private readonly options: DecodeOptions = {}) {}

  reset(): void {
    this.buffer = new Uint8Array(0);
  }

  feed(chunk: Uint8Array): DecodedFrame[] {
    const combined = new Uint8Array(this.buffer.length + chunk.length);
    combined.set(this.buffer);
    combined.set(chunk, this.buffer.length);
    this.buffer = combined;
    const frames: DecodedFrame[] = [];
    while (true) {
      const header = findHeader(this.buffer);
      if (header < 0) {
        this.buffer = this.buffer.slice(Math.max(0, this.buffer.length - 3));
        break;
      }
      if (header > 0) this.buffer = this.buffer.slice(header);
      if (this.buffer.length < 8) break;
      const view = new DataView(this.buffer.buffer, this.buffer.byteOffset, this.buffer.byteLength);
      const length = view.getUint32(4, true);
      if (length < 20 || length > 65536) {
        this.buffer = this.buffer.slice(1);
        continue;
      }
      if (this.buffer.length < length) break;
      const frameBytes = this.buffer.slice(0, length);
      this.buffer = this.buffer.slice(length);
      try {
        frames.push(decodeFrame(frameBytes, this.options));
      } catch {
        // Drop a single byte and resynchronize on the next PWAT header.
        const rest = new Uint8Array(frameBytes.length - 1 + this.buffer.length);
        rest.set(frameBytes.subarray(1));
        rest.set(this.buffer, frameBytes.length - 1);
        this.buffer = rest;
      }
    }
    return frames;
  }
}

function findHeader(data: Uint8Array): number {
  for (let i = 0; i <= data.length - 4; i += 1) {
    if (
      data[i] === 0x50 &&
      data[i + 1] === 0x57 &&
      data[i + 2] === 0x41 &&
      data[i + 3] === 0x54
    ) {
      return i;
    }
  }
  return -1;
}
