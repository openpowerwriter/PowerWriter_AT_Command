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
  BUS_RECOVER_MAX_SCL_PULSES,
  BUS_RECOVER_REQUEST_SIZE,
  Cmd,
  FRAME_HEADER,
  FRAME_HEADER_SIZE,
  I2C_10BIT_ADDRESS_MAX,
  I2C_7BIT_ADDRESS_MAX,
  I2C_CLOCK_MAX_KHZ,
  I2C_INDEX_MAX,
  I2C_PAGE_SIZE,
  I2C_ACCESS_ADDRESS_MAX_BYTES,
  I2C_REQUEST_HEADER_SIZE,
  I2C_RESPONSE_SIZE,
  I2C_TIMEOUT_MAX_MS,
  I2cFlag,
  TARGET_ACTION_INDEX_MAX,
  TARGET_ACTION_RESPONSE_SIZE,
  TARGET_ACTION_TIMEOUT_MAX_MS,
  TARGET_CHECKSUM_INDEX_MAX,
  TARGET_CHECKSUM_REQUEST_SIZE,
  TARGET_CHECKSUM_RESPONSE_SIZE,
  TARGET_CHECKSUM_TIMEOUT_MAX_MS,
  TARGET_ENTER_TEST_MODE_REQUEST_SIZE,
  TARGET_POWER_ON_RESET_REQUEST_SIZE,
  PAYLOAD_ALIGN,
  PW_MAX_FILE_NAME,
  PW_PACKAGE_SIZE,
  PW_PROJECT_PWD_SIZE,
  roundUp,
} from "./constants";
import { ProtocolError } from "./errors";
import { decodeProjectName } from "./textEncoding";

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

export interface ProjectFirmwareInfo {
  flashAddr: number;
  flashSize: number;
  originDataCrc32: number;
  originDataChecksum: bigint;
  firmwareNameLength: number;
  firmwareName: string;
  firmwareNameBytes: Uint8Array;
}

export interface ProjectInfo {
  active: boolean;
  size: number;
  crc32: number;
  /** Raw m_disableReadable value: 0 cannot read back, 1 readable (password excluded). */
  disableReadable: number;
  projectNameLength: number;
  optionByteChecksum: number;
  firmwaresCount: number;
  totalChecksum: bigint;
  projectName: string;
  projectNameBytes: Uint8Array;
  firmwares: ProjectFirmwareInfo[];
  legacy: boolean;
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

/**
 * Request payload for ATCmdI2cTransfer (501).
 *
 * The wire layout is nine little-endian uint32 fields (36 bytes) followed by
 * `writeLength` data bytes; `writeData.length` must equal `writeLength`.
 * `accessAddress`/`accessAddressLength` describe the optional address-command prefix
 * sent after the slave address; it applies to both reads and writes.
 * `index` is a device-side auxiliary value (for example a channel index on a
 * multi-channel programmer) passed to PowerWriter firmware only; it is never
 * sent to the I2C slave.
 */
export interface I2cTransferRequest {
  flags: number;
  slaveAddress: number;
  accessAddressLength: number;
  accessAddress: number;
  writeLength: number;
  readLength: number;
  clockKhz: number;
  timeoutMs: number;
  index: number;
  writeData: Uint8Array;
}

/**
 * Decoded response payload for ATCmdRspI2cTransfer (502).
 * `readData` contains exactly the `readLength` valid bytes.
 */
export interface I2cTransferResponse {
  status: number;
  writeLength: number;
  readLength: number;
  readData: Uint8Array;
}

/**
 * Request payload for ATCmdReadTargetChecksum (503).
 * Fixed 8-byte property: `timeoutMs` (0 = default 3000 ms, max 120000 ms)
 * followed by `index` (device-side auxiliary index, 0..0xFFFFFFFF).
 */
export interface ReadTargetChecksumRequest {
  timeoutMs: number;
  index: number;
}

/**
 * Decoded response payload for ATCmdRspTargetChecksum (504).
 * `checksum` is the 4-byte checksum value carried as a little-endian uint32;
 * it is valid only when `status` is 0 (OK).
 */
export interface TargetChecksumResponse {
  status: number;
  checksum: number;
}

/**
 * Request payload for ATCmdTargetPowerOnReset (505).
 * Fixed 8-byte property: `timeoutMs` (0 = default 3000 ms, max 120000 ms)
 * followed by `index` (device-side auxiliary index, 0..0xFFFFFFFF).
 */
export interface TargetPowerOnResetRequest {
  timeoutMs: number;
  index: number;
}

/**
 * Request payload for ATCmdTargetEnterTestMode (507).
 * Fixed 12-byte property: `timeoutMs`, `index` and `mode` (0 = firmware
 * default test mode; other values are device-defined).
 */
export interface TargetEnterTestModeRequest {
  timeoutMs: number;
  index: number;
  mode: number;
}

/**
 * Request payload for ATCmdBusRecover (509).
 * Fixed 16-byte property: `timeoutMs`, `index`, `bus` (0 = default I2C bus)
 * and `sclPulses` (0 = default 9; explicit values 1..255).
 */
export interface BusRecoverRequest {
  timeoutMs: number;
  index: number;
  bus: number;
  sclPulses: number;
}

/**
 * Decoded response payload for ATCmdRspTargetPowerOnReset (506),
 * ATCmdRspTargetEnterTestMode (508) and ATCmdRspBusRecover (510).
 * `status` is an E_ATTargetActionStatus wire value; `reserved` must be 0 from
 * the device and is ignored by the host.
 */
export interface TargetActionResponse {
  status: number;
  reserved: number;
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

function requireUint32(value: number, label: string): number {
  if (!Number.isInteger(value) || value < 0 || value > 0xffffffff) {
    throw new ProtocolError(`${label} must be an unsigned 32-bit integer`);
  }
  return value >>> 0;
}

function validateI2cRequest(request: I2cTransferRequest): void {
  const flags = requireUint32(request.flags, "I2C transfer flags");
  const allowedFlags = I2cFlag.TenBitAddress | I2cFlag.RepeatedStart;
  if ((flags & ~allowedFlags) !== 0) {
    throw new ProtocolError(`Invalid I2C transfer flags: 0x${flags.toString(16).toUpperCase()}`);
  }
  const tenBit = (flags & I2cFlag.TenBitAddress) !== 0;
  const slaveAddress = requireUint32(request.slaveAddress, "I2C slave address");
  if (tenBit) {
    if (slaveAddress > I2C_10BIT_ADDRESS_MAX) {
      throw new ProtocolError("10-bit I2C slave address must be 0x000..0x3FF");
    }
  } else if (slaveAddress > I2C_7BIT_ADDRESS_MAX) {
    throw new ProtocolError("7-bit I2C slave address must be 0x00..0x7F");
  }
  const accessAddressLength = requireUint32(request.accessAddressLength, "I2C access address length");
  if (accessAddressLength > I2C_ACCESS_ADDRESS_MAX_BYTES) {
    throw new ProtocolError(`I2C access address length must be 0..${I2C_ACCESS_ADDRESS_MAX_BYTES}`);
  }
  const accessAddress = requireUint32(request.accessAddress, "I2C access address");
  if (accessAddressLength > 0 && accessAddressLength < I2C_ACCESS_ADDRESS_MAX_BYTES) {
    const maximum = 2 ** (accessAddressLength * 8) - 1;
    if (accessAddress > maximum) {
      throw new ProtocolError(`I2C access address does not fit in ${accessAddressLength} byte(s)`);
    }
  }
  const writeLength = requireUint32(request.writeLength, "I2C write length");
  if (writeLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C write length must be 0..${I2C_PAGE_SIZE}`);
  }
  if (writeLength !== request.writeData.length) {
    throw new ProtocolError("I2C write length does not match the write data length");
  }
  const readLength = requireUint32(request.readLength, "I2C read length");
  if (readLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C read length must be 0..${I2C_PAGE_SIZE}`);
  }
  const clockKhz = requireUint32(request.clockKhz, "I2C clock");
  if (clockKhz > I2C_CLOCK_MAX_KHZ) {
    throw new ProtocolError(`I2C clock must be 0..${I2C_CLOCK_MAX_KHZ} kHz`);
  }
  const timeoutMs = requireUint32(request.timeoutMs, "I2C timeout");
  if (timeoutMs > I2C_TIMEOUT_MAX_MS) {
    throw new ProtocolError(`I2C timeout must be 0..${I2C_TIMEOUT_MAX_MS} ms`);
  }
  const index = requireUint32(request.index, "I2C index");
  if (index > I2C_INDEX_MAX) {
    throw new ProtocolError(`I2C index must be 0..0x${I2C_INDEX_MAX.toString(16).toUpperCase()}`);
  }
}

/**
 * Encode the ATCmdI2cTransfer request property (36-byte header + write data).
 * @throws ProtocolError when a field is out of range or inconsistent.
 */
export function encodePropertyI2cTransfer(request: I2cTransferRequest): Uint8Array {
  validateI2cRequest(request);
  const result = new Uint8Array(I2C_REQUEST_HEADER_SIZE + request.writeLength);
  const view = new DataView(result.buffer);
  view.setUint32(0, request.flags >>> 0, true);
  view.setUint32(4, request.slaveAddress >>> 0, true);
  view.setUint32(8, request.accessAddressLength >>> 0, true);
  // Length 0 sends no access-address prefix and ignores accessAddress.
  view.setUint32(12, request.accessAddressLength > 0 ? request.accessAddress >>> 0 : 0, true);
  view.setUint32(16, request.writeLength >>> 0, true);
  view.setUint32(20, request.readLength >>> 0, true);
  view.setUint32(24, request.clockKhz >>> 0, true);
  view.setUint32(28, request.timeoutMs >>> 0, true);
  view.setUint32(32, request.index >>> 0, true);
  if (request.writeLength > 0) {
    result.set(request.writeData, I2C_REQUEST_HEADER_SIZE);
  }
  return result;
}

/**
 * Decode an ATCmdI2cTransfer request property and validate its fields.
 * @throws ProtocolError when the property is truncated or fields are invalid.
 */
export function decodeI2cTransferRequest(property: Uint8Array): I2cTransferRequest {
  if (property.length < I2C_REQUEST_HEADER_SIZE) {
    throw new ProtocolError(`I2C transfer request is shorter than ${I2C_REQUEST_HEADER_SIZE} bytes`);
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const writeLength = view.getUint32(16, true);
  if (writeLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C write length must be 0..${I2C_PAGE_SIZE}`);
  }
  if (property.length < I2C_REQUEST_HEADER_SIZE + writeLength) {
    throw new ProtocolError("I2C transfer request is shorter than its write length");
  }
  const request: I2cTransferRequest = {
    flags: view.getUint32(0, true),
    slaveAddress: view.getUint32(4, true),
    accessAddressLength: view.getUint32(8, true),
    accessAddress: view.getUint32(12, true),
    writeLength,
    readLength: view.getUint32(20, true),
    clockKhz: view.getUint32(24, true),
    timeoutMs: view.getUint32(28, true),
    index: view.getUint32(32, true),
    writeData: property.slice(I2C_REQUEST_HEADER_SIZE, I2C_REQUEST_HEADER_SIZE + writeLength),
  };
  validateI2cRequest(request);
  return request;
}

/**
 * Encode the fixed 268-byte ATCmdRspI2cTransfer property.
 * @throws ProtocolError when lengths exceed 256 or `readData` does not match.
 */
export function encodePropertyI2cTransferResponse(response: I2cTransferResponse): Uint8Array {
  const status = requireUint32(response.status, "I2C response status");
  const writeLength = requireUint32(response.writeLength, "I2C response write length");
  const readLength = requireUint32(response.readLength, "I2C response read length");
  if (writeLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C response write length must be 0..${I2C_PAGE_SIZE}`);
  }
  if (readLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C response read length must be 0..${I2C_PAGE_SIZE}`);
  }
  if (response.readData.length !== readLength) {
    throw new ProtocolError("I2C response read length does not match the read data length");
  }
  const result = new Uint8Array(I2C_RESPONSE_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, status, true);
  view.setUint32(4, writeLength, true);
  view.setUint32(8, readLength, true);
  result.set(response.readData, 12);
  return result;
}

/**
 * Decode the fixed 268-byte ATCmdRspI2cTransfer property.
 * @throws ProtocolError when the property is shorter than 268 bytes or a
 * length field exceeds 256.
 */
export function decodeI2cTransferResponse(property: Uint8Array): I2cTransferResponse {
  if (property.length < I2C_RESPONSE_SIZE) {
    throw new ProtocolError(`I2C transfer response is shorter than ${I2C_RESPONSE_SIZE} bytes`);
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const status = view.getUint32(0, true);
  const writeLength = view.getUint32(4, true);
  const readLength = view.getUint32(8, true);
  if (writeLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C response write length must be 0..${I2C_PAGE_SIZE}`);
  }
  if (readLength > I2C_PAGE_SIZE) {
    throw new ProtocolError(`I2C response read length must be 0..${I2C_PAGE_SIZE}`);
  }
  return {
    status,
    writeLength,
    readLength,
    readData: property.slice(12, 12 + readLength),
  };
}

function validateTargetChecksumRequest(request: ReadTargetChecksumRequest): void {
  const timeoutMs = requireUint32(request.timeoutMs, "Target checksum timeout");
  if (timeoutMs > TARGET_CHECKSUM_TIMEOUT_MAX_MS) {
    throw new ProtocolError(`Target checksum timeout must be 0..${TARGET_CHECKSUM_TIMEOUT_MAX_MS} ms`);
  }
  const index = requireUint32(request.index, "Target checksum index");
  if (index > TARGET_CHECKSUM_INDEX_MAX) {
    throw new ProtocolError(`Target checksum index must be 0..0x${TARGET_CHECKSUM_INDEX_MAX.toString(16).toUpperCase()}`);
  }
}

/**
 * Encode the fixed 8-byte ATCmdReadTargetChecksum request property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyReadTargetChecksum(request: ReadTargetChecksumRequest): Uint8Array {
  validateTargetChecksumRequest(request);
  const result = new Uint8Array(TARGET_CHECKSUM_REQUEST_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, request.timeoutMs >>> 0, true);
  view.setUint32(4, request.index >>> 0, true);
  return result;
}

/**
 * Decode the fixed 8-byte ATCmdReadTargetChecksum request property.
 * @throws ProtocolError when the property size is not exactly 8 bytes or a field is invalid.
 */
export function decodePropertyReadTargetChecksum(property: Uint8Array): ReadTargetChecksumRequest {
  if (property.length !== TARGET_CHECKSUM_REQUEST_SIZE) {
    throw new ProtocolError(`Target checksum request must be exactly ${TARGET_CHECKSUM_REQUEST_SIZE} bytes`);
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const request: ReadTargetChecksumRequest = {
    timeoutMs: view.getUint32(0, true),
    index: view.getUint32(4, true),
  };
  validateTargetChecksumRequest(request);
  return request;
}

/**
 * Encode the fixed 8-byte ATCmdRspTargetChecksum response property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyTargetChecksumResponse(response: TargetChecksumResponse): Uint8Array {
  const status = requireUint32(response.status, "Target checksum response status");
  const checksum = requireUint32(response.checksum, "Target checksum value");
  const result = new Uint8Array(TARGET_CHECKSUM_RESPONSE_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, status, true);
  view.setUint32(4, checksum, true);
  return result;
}

/**
 * Decode the fixed 8-byte ATCmdRspTargetChecksum response property.
 * @throws ProtocolError when the property size is not exactly 8 bytes.
 */
export function decodePropertyTargetChecksumResponse(property: Uint8Array): TargetChecksumResponse {
  if (property.length !== TARGET_CHECKSUM_RESPONSE_SIZE) {
    throw new ProtocolError(`Target checksum response must be exactly ${TARGET_CHECKSUM_RESPONSE_SIZE} bytes`);
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return {
    status: view.getUint32(0, true),
    checksum: view.getUint32(4, true),
  };
}

function validateTargetActionCommon(timeoutMs: number, index: number): void {
  if (!Number.isInteger(timeoutMs) || timeoutMs < 0 || timeoutMs > TARGET_ACTION_TIMEOUT_MAX_MS) {
    throw new ProtocolError(`Target action timeout must be 0..${TARGET_ACTION_TIMEOUT_MAX_MS} ms`);
  }
  if (!Number.isInteger(index) || index < 0 || index > TARGET_ACTION_INDEX_MAX) {
    throw new ProtocolError(
      `Target action index must be 0..0x${TARGET_ACTION_INDEX_MAX.toString(16).toUpperCase()}`,
    );
  }
}

function requireTargetActionUint32(value: number, label: string): number {
  if (!Number.isInteger(value) || value < 0 || value > 0xffffffff) {
    throw new ProtocolError(`${label} must be 0..0xFFFFFFFF`);
  }
  return value >>> 0;
}

/**
 * Encode the fixed 8-byte ATCmdTargetPowerOnReset request property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyTargetPowerOnReset(request: TargetPowerOnResetRequest): Uint8Array {
  validateTargetActionCommon(request.timeoutMs, request.index);
  const result = new Uint8Array(TARGET_POWER_ON_RESET_REQUEST_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, request.timeoutMs >>> 0, true);
  view.setUint32(4, request.index >>> 0, true);
  return result;
}

/**
 * Decode the fixed 8-byte ATCmdTargetPowerOnReset request property.
 * @throws ProtocolError when the property size is not 8 bytes or a field is out of range.
 */
export function decodePropertyTargetPowerOnReset(property: Uint8Array): TargetPowerOnResetRequest {
  if (property.length !== TARGET_POWER_ON_RESET_REQUEST_SIZE) {
    throw new ProtocolError(
      `Target action request must be exactly ${TARGET_POWER_ON_RESET_REQUEST_SIZE} bytes`,
    );
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const request: TargetPowerOnResetRequest = {
    timeoutMs: view.getUint32(0, true),
    index: view.getUint32(4, true),
  };
  validateTargetActionCommon(request.timeoutMs, request.index);
  return request;
}

/**
 * Encode the fixed 12-byte ATCmdTargetEnterTestMode request property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyTargetEnterTestMode(request: TargetEnterTestModeRequest): Uint8Array {
  validateTargetActionCommon(request.timeoutMs, request.index);
  const mode = requireTargetActionUint32(request.mode, "Target action mode");
  const result = new Uint8Array(TARGET_ENTER_TEST_MODE_REQUEST_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, request.timeoutMs >>> 0, true);
  view.setUint32(4, request.index >>> 0, true);
  view.setUint32(8, mode, true);
  return result;
}

/**
 * Decode the fixed 12-byte ATCmdTargetEnterTestMode request property.
 * @throws ProtocolError when the property size is not 12 bytes or a field is out of range.
 */
export function decodePropertyTargetEnterTestMode(property: Uint8Array): TargetEnterTestModeRequest {
  if (property.length !== TARGET_ENTER_TEST_MODE_REQUEST_SIZE) {
    throw new ProtocolError(
      `Target action request must be exactly ${TARGET_ENTER_TEST_MODE_REQUEST_SIZE} bytes`,
    );
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const request: TargetEnterTestModeRequest = {
    timeoutMs: view.getUint32(0, true),
    index: view.getUint32(4, true),
    mode: view.getUint32(8, true),
  };
  validateTargetActionCommon(request.timeoutMs, request.index);
  return request;
}

function validateBusRecover(request: BusRecoverRequest): void {
  validateTargetActionCommon(request.timeoutMs, request.index);
  requireTargetActionUint32(request.bus, "Target action bus");
  if (!Number.isInteger(request.sclPulses) ||
      request.sclPulses < 0 || request.sclPulses > BUS_RECOVER_MAX_SCL_PULSES) {
    throw new ProtocolError(`Bus recover SCL pulses must be 0..${BUS_RECOVER_MAX_SCL_PULSES}`);
  }
}

/**
 * Encode the fixed 16-byte ATCmdBusRecover request property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyBusRecover(request: BusRecoverRequest): Uint8Array {
  validateBusRecover(request);
  const result = new Uint8Array(BUS_RECOVER_REQUEST_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, request.timeoutMs >>> 0, true);
  view.setUint32(4, request.index >>> 0, true);
  view.setUint32(8, request.bus >>> 0, true);
  view.setUint32(12, request.sclPulses >>> 0, true);
  return result;
}

/**
 * Decode the fixed 16-byte ATCmdBusRecover request property.
 * @throws ProtocolError when the property size is not 16 bytes or a field is out of range.
 */
export function decodePropertyBusRecover(property: Uint8Array): BusRecoverRequest {
  if (property.length !== BUS_RECOVER_REQUEST_SIZE) {
    throw new ProtocolError(
      `Target action request must be exactly ${BUS_RECOVER_REQUEST_SIZE} bytes`,
    );
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const request: BusRecoverRequest = {
    timeoutMs: view.getUint32(0, true),
    index: view.getUint32(4, true),
    bus: view.getUint32(8, true),
    sclPulses: view.getUint32(12, true),
  };
  validateBusRecover(request);
  return request;
}

/**
 * Encode the fixed 8-byte target action response property.
 * @throws ProtocolError when a field is out of range.
 */
export function encodePropertyTargetActionResponse(response: TargetActionResponse): Uint8Array {
  const status = requireUint32(response.status, "Target action response status");
  const reserved = requireUint32(response.reserved, "Target action response reserved value");
  const result = new Uint8Array(TARGET_ACTION_RESPONSE_SIZE);
  const view = new DataView(result.buffer);
  view.setUint32(0, status, true);
  view.setUint32(4, reserved, true);
  return result;
}

/**
 * Decode the fixed 8-byte target action response property.
 * @throws ProtocolError when the property size is not 8 bytes.
 */
export function decodePropertyTargetActionResponse(property: Uint8Array): TargetActionResponse {
  if (property.length !== TARGET_ACTION_RESPONSE_SIZE) {
    throw new ProtocolError(
      `Target action response must be exactly ${TARGET_ACTION_RESPONSE_SIZE} bytes`,
    );
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return {
    status: view.getUint32(0, true),
    reserved: view.getUint32(4, true),
  };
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

export interface ProjectInfoBlobChunk {
  totalSize: number;
  sendedSize: number;
  packSize: number;
  data: Uint8Array;
}

/**
 * Decode the legacy ATCmdRspProjectInfo (201) 9-byte property. Extended
 * fields are zero/empty and `legacy` is true, matching the C core and Python
 * model semantics for old firmware.
 */
export function decodeProjectInfo(property: Uint8Array): ProjectInfo {
  if (property.length < 9) throw new ProtocolError("Project info response is too short");
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  return {
    active: property[0] !== 0,
    size: view.getUint32(1, true),
    crc32: view.getUint32(5, true),
    disableReadable: 0,
    projectNameLength: 0,
    optionByteChecksum: 0,
    firmwaresCount: 0,
    totalChecksum: 0n,
    projectName: "",
    projectNameBytes: new Uint8Array(0),
    firmwares: [],
    legacy: true,
  };
}

/** Decode one ATCmdRspBlobObjectData (207) chunk property. */
export function decodeProjectInfoBlobChunk(property: Uint8Array): ProjectInfoBlobChunk {
  if (property.length < 12) {
    throw new ProtocolError("Project info blob response is too short");
  }
  if (property.length > 12 + PW_PACKAGE_SIZE) {
    throw new ProtocolError("Project info blob response is too long");
  }
  const view = new DataView(property.buffer, property.byteOffset, property.byteLength);
  const totalSize = view.getUint32(0, true);
  const sendedSize = view.getUint32(4, true);
  const packSize = view.getUint32(8, true);
  if (packSize < 1 || packSize > PW_PACKAGE_SIZE || property.length < 12 + packSize) {
    throw new ProtocolError("Project info blob pack size is invalid");
  }
  return {
    totalSize,
    sendedSize,
    packSize,
    data: property.slice(12, 12 + packSize),
  };
}

function decodeWireName(blob: Uint8Array, offset: number, length: number, label: string): Uint8Array {
  if (length < 1) {
    throw new ProtocolError(`${label} length is invalid`);
  }
  if (offset + length > blob.length) {
    throw new ProtocolError(`${label} exceeds project info object`);
  }
  const view = blob.subarray(offset, offset + length);
  if (view[length - 1] !== 0 || view.indexOf(0) !== length - 1) {
    throw new ProtocolError(`${label} is not NUL-terminated correctly`);
  }
  return blob.slice(offset, offset + length - 1);
}

/**
 * Decode the complete serialized S_ATCmdRspProjectInfoObject blob.
 *
 * Wire layout (little-endian, packed):
 *   0..27: fixed object header (activate, disableReadable, name length,
 *          size, CRC32, option-byte checksum, firmware count, total checksum)
 *   then project name bytes including trailing NUL
 *   then firmwareCount records, each a 24-byte fixed header
 *   (flashAddr, flashSize, originCRC32, originChecksum, name length)
 *   followed by its NUL-terminated name bytes.
 */
export function decodeProjectInfoObject(blob: Uint8Array, oem = ""): ProjectInfo {
  if (blob.length < 28) {
    throw new ProtocolError("Project info object size is invalid");
  }
  const view = new DataView(blob.buffer, blob.byteOffset, blob.byteLength);
  const projectNameLength = view.getUint16(2, true);
  const firmwaresCount = view.getUint32(16, true);
  let cursor = 28;
  const projectNameBytes = decodeWireName(blob, cursor, projectNameLength, "Project name");
  cursor += projectNameLength;
  const firmwares: ProjectFirmwareInfo[] = [];
  for (let index = 0; index < firmwaresCount; index += 1) {
    if (blob.length - cursor < 24) {
      throw new ProtocolError("Project info firmware record is truncated");
    }
    const flashAddr = view.getUint32(cursor, true);
    const flashSize = view.getUint32(cursor + 4, true);
    const originDataCrc32 = view.getUint32(cursor + 8, true);
    const originDataChecksum = view.getBigUint64(cursor + 12, true);
    const firmwareNameLength = view.getUint32(cursor + 20, true);
    cursor += 24;
    const firmwareNameBytes = decodeWireName(blob, cursor, firmwareNameLength, "Firmware name");
    cursor += firmwareNameLength;
    firmwares.push({
      flashAddr,
      flashSize,
      originDataCrc32,
      originDataChecksum,
      firmwareNameLength,
      firmwareName: decodeProjectName(firmwareNameBytes, oem),
      firmwareNameBytes,
    });
  }
  if (cursor !== blob.length) {
    throw new ProtocolError("Project info object has trailing bytes");
  }
  return {
    active: blob[0] !== 0,
    size: view.getUint32(4, true),
    crc32: view.getUint32(8, true),
    disableReadable: blob[1],
    projectNameLength,
    optionByteChecksum: view.getUint32(12, true),
    firmwaresCount,
    totalChecksum: view.getBigUint64(20, true),
    projectName: decodeProjectName(projectNameBytes, oem),
    projectNameBytes,
    firmwares,
    legacy: false,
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
