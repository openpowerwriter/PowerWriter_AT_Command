/** Error codes and helpers mirroring powerwriter_at_error.h. */

import { I2cStatus, TargetActionStatus, TargetChecksumStatus } from "./constants";

export const ATError = {
  None: 0,
  Crc: 1,
  Type: 2,
  Busy: 3,
  Used: 4,
  PrivateHd: 5,
  WriterConfig: 6,
  PrivateAlg: 7,
  TargetOb: 8,
  TargetConnect: 9,
  TargetErase: 10,
  TargetWrite: 11,
  TargetRead: 12,
  Timeout: 13,
  ExtFlashInit: 14,
  ExtFlashErase: 15,
  ExtFlashWrite: 16,
  ExtFlashVerify: 17,
  ExtFlashRead: 18,
  PacketSize: 19,
  ChipType: 20,
  ReadChipId: 21,
  Update: 22,
  Rdp: 23,
  WFlashData: 24,
  WriteOb: 25,
  WriteSn: 26,
  WriteUid: 27,
  WriteUKey: 28,
  GetUid: 29,
  GetUKey: 30,
  WriteTimes: 31,
  OfflineVer: 32,
  OfflineOem: 33,
  OfflineMagic: 34,
  OfflineData: 35,
  OfflineDisable: 36,
  Size: 37,
  Port: 38,
  Packet: 39,
  NeedDisconnect: 40,
  ComSend: 41,
  ComRec: 42,
  Cmd: 43,
  NullValue: 44,
  Algo: 45,
  Key: 46,
  RunEnv: 47,
  ICWKeyConnect: 48,
  VoltageOutput: 49,
  WarnDebuggerConnect: 50,
  WarnWirelessOnline: 51,
  Private1: 52,
  Private2: 53,
  Private3: 54,
  Private4: 55,
  Private5: 56,
  PkgSnLimit: 57,
  PkgUidLimit: 58,
  PkgVersion: 59,
  Private6: 60,
  NonMassPdc: 61,
  KpromConfig: 62,
  SpiFlash: 63,
  AbnormalAccessDetected: 64,
  UpdateKprom: 65,
  UpdateXom: 66,
  UpdateSecureSetting: 67,
  UpdateMtp: 68,
  FusNotRunning: 69,
  StackNotRunning: 70,
  UpgradeFus: 71,
  UpgradeStack: 72,
  FusStateImageNone: 73,
  FusStateImageCorrupt: 74,
  FusStateImageNotAuthentic: 75,
  FusStateImageNotEnoughSpace: 76,
  FusStateUsrAbort: 77,
  FusStateErsError: 78,
  FusStateWrtError: 79,
  FusAuthTagStNotFound: 80,
  AuthTagCustNotFound: 81,
  AuthKeyLocked: 82,
  FusUfbCorrupt: 83,
  FusStateOtherError: 84,
  StackTypeError: 85,
  PrivateSof: 86,
  VendorSignCrush: 87,
  VendorNoSign: 88,
  FactoryTestDisable: 89,
  FactoryTestSramFwNone: 90,
  FactoryTestFlashFwNone: 91,
  WriteSram: 92,
  Baudrate: 93,
  BroadcastDir: 94,
  BroadcastKeep: 95,
  AtUartDisable: 96,
  FactoryTestFailed: 97,
  InitialFailed: 98,
  FwExceeded: 99,
  I2cInvalidParameter: 100,
  I2cAddressNack: 101,
  I2cAccessNack: 102,
  I2cDataNack: 103,
  I2cBusError: 104,
  I2cArbitrationLost: 105,
  I2cNotSupported: 106,
  TargetChecksumInvalidParameter: 107,
  TargetChecksumNotSupported: 108,
  TargetChecksumFailed: 109,
  TargetActionInvalidParameter: 110,
  TargetActionNotSupported: 111,
  TargetActionFailed: 112,
} as const;

const messages: Record<number, string> = {
  0: "No error",
  1: "Data CRC check failed",
  2: "Product type mismatch",
  3: "Device busy",
  4: "Device is in use",
  6: "Device configuration error",
  8: "Target chip OptionByte configuration error",
  9: "Target chip not connected",
  10: "Target chip erase failed",
  11: "Target chip write failed",
  12: "Target chip read failed",
  13: "Timed out waiting for device response",
  19: "Invalid packet length",
  20: "Invalid target chip type",
  21: "Failed to read target chip ID",
  22: "Device firmware update failed",
  23: "Target chip read protection is enabled",
  24: "Failed to write Flash data",
  25: "Failed to write OptionByte",
  26: "Writer SN is invalid or mismatched",
  27: "Failed to write matrix license",
  28: "Failed to write IKey license",
  29: "Invalid project matrix license version",
  30: "IKey signature request failed",
  31: "Offline programming count exhausted",
  32: "Invalid offline project version",
  33: "Invalid offline project OEM",
  34: "Invalid offline project Magic tag",
  35: "Offline project data is corrupted",
  36: "Offline project is disabled",
  37: "Invalid data length",
  38: "Serial port communication error",
  39: "Communication packet error",
  40: "Disconnect the online connection first",
  41: "Serial port send failed",
  42: "Timed out waiting for serial port response",
  43: "Unsupported command or invalid response type",
  44: "Parameter is empty",
  45: "Invalid target Flash algorithm configuration",
  46: "Authentication password is incorrect",
  47: "Disconnect the device and power-cycle it to complete the upgrade",
  48: "IKey device is not connected",
  49: "Abnormal voltage (power supply fault)",
  50: "Debugger connected",
  51: "Wireless connection in progress",
  57: "Writer SN exceeds the limit",
  58: "Target UID exceeds the limit",
  59: "Project version is too low",
  61: "Target FT(CP) validation failed",
  62: "Target password error (for example KPROM)",
  63: "Target SPI Flash is not connected",
  64: "Abnormal target access detected",
  65: "Failed to write KPROM",
  66: "Failed to write XOM",
  67: "Failed to write secure settings",
  68: "Failed to write MTP",
  89: "Factory test is not enabled",
  90: "No factory SRAM firmware",
  91: "No factory Flash firmware",
  92: "Failed to write SRAM",
  93: "Invalid AT baud rate",
  94: "Invalid broadcast direction",
  95: "The AT frame must be retained before sending",
  96: "AT UART feature is not enabled",
  97: "AT factory test failed",
  98: "AT command initialization failed",
  99: "Firmware count exceeds the limit",
  100: "Invalid I2C transfer parameter",
  101: "I2C slave address was not acknowledged (NACK)",
  102: "I2C access address was not acknowledged (NACK)",
  103: "I2C write data was not acknowledged (NACK)",
  104: "I2C bus error",
  105: "I2C arbitration lost",
  106: "I2C pass-through is not supported by this device/firmware or the requested mode/clock is unsupported",
  107: "Invalid target checksum request parameter",
  108: "Target checksum reading is not supported by this device/firmware",
  109: "Target checksum reading or calculation failed",
  110: "Invalid target action request parameter",
  111: "Target action command is not supported by this device/firmware or the requested mode/bus is unsupported",
  112: "Target action execution failed",
};

export function describeError(code: number): string {
  const value = code >>> 0;
  return messages[value] ?? `Unknown error (0x${value.toString(16).toUpperCase().padStart(8, "0")})`;
}

const i2cStatusMessages: Record<number, string> = {
  0: "OK",
  1: "invalid parameter",
  2: "slave address not acknowledged (NACK)",
  3: "access address not acknowledged (NACK)",
  4: "write data not acknowledged (NACK)",
  5: "timeout",
  6: "bus error",
  7: "arbitration lost",
  8: "not supported",
  9: "busy",
  10: "transport error",
  2147483647: "unknown status",
};

/** Return a short English description for an I2C bus status wire value. */
export function describeI2cStatus(status: number): string {
  const value = status >>> 0;
  return i2cStatusMessages[value]
    ?? `unknown status (0x${value.toString(16).toUpperCase().padStart(8, "0")})`;
}

/**
 * Map a device-reported I2C status to the host ATError code.
 * Mirrors `_i2cStatusToError` in powerwriter_at_api.c.
 */
export function i2cStatusToError(status: number): number {
  switch (status) {
    case I2cStatus.Ok:
      return ATError.None;
    case I2cStatus.InvalidParameter:
      return ATError.I2cInvalidParameter;
    case I2cStatus.AddressNack:
      return ATError.I2cAddressNack;
    case I2cStatus.AccessNack:
      return ATError.I2cAccessNack;
    case I2cStatus.DataNack:
      return ATError.I2cDataNack;
    case I2cStatus.Timeout:
      return ATError.Timeout;
    case I2cStatus.BusError:
      return ATError.I2cBusError;
    case I2cStatus.ArbitrationLost:
      return ATError.I2cArbitrationLost;
    case I2cStatus.NotSupported:
      return ATError.I2cNotSupported;
    case I2cStatus.Busy:
      return ATError.Busy;
    case I2cStatus.TransportError:
      return ATError.Packet;
    default:
      return ATError.Packet;
  }
}

/**
 * Map a host-side ATError code to an I2C status when no valid 502 response
 * is available. Mirrors `_i2cTransportStatus` in powerwriter_at_api.c.
 */
export function i2cStatusForHostError(code: number): number {
  switch (code) {
    case ATError.Timeout:
      return I2cStatus.Timeout;
    case ATError.Cmd:
    case ATError.Type:
    case ATError.I2cNotSupported:
      return I2cStatus.NotSupported;
    case ATError.Busy:
      return I2cStatus.Busy;
    default:
      return I2cStatus.TransportError;
  }
}

export class PowerWriterError extends Error {
  readonly code: number;
  readonly bytes?: Uint8Array;

  constructor(code: number, message = describeError(code), bytes?: Uint8Array) {
    super(message);
    this.name = "PowerWriterError";
    this.code = code;
    this.bytes = bytes;
  }
}

/**
 * I2C pass-through failure carrying both the mapped host ATError code and the
 * detailed E_ATI2cStatus wire/transport status.
 */
export class PowerWriterI2cError extends PowerWriterError {
  readonly i2cStatus: number;

  constructor(code: number, i2cStatus: number, message?: string, bytes?: Uint8Array) {
    super(
      code,
      message ?? `${describeError(code)} [I2C status ${i2cStatus}: ${describeI2cStatus(i2cStatus)}]`,
      bytes,
    );
    this.name = "PowerWriterI2cError";
    this.i2cStatus = i2cStatus;
  }
}

const targetChecksumStatusMessages: Record<number, string> = {
  0: "OK",
  1: "invalid parameter",
  2: "timeout",
  3: "busy",
  4: "not supported",
  5: "failed",
  6: "transport error",
  2147483647: "unknown status",
};

/** Return a short English description for a target checksum status wire value. */
export function describeTargetChecksumStatus(status: number): string {
  const value = status >>> 0;
  return targetChecksumStatusMessages[value]
    ?? `unknown status (0x${value.toString(16).toUpperCase().padStart(8, "0")})`;
}

/**
 * Map a device-reported target checksum status to the host ATError code.
 * Mirrors `_targetChecksumStatusToError` in powerwriter_at_api.c.
 */
export function targetChecksumStatusToError(status: number): number {
  switch (status) {
    case TargetChecksumStatus.Ok:
      return ATError.None;
    case TargetChecksumStatus.InvalidParameter:
      return ATError.TargetChecksumInvalidParameter;
    case TargetChecksumStatus.Timeout:
      return ATError.Timeout;
    case TargetChecksumStatus.Busy:
      return ATError.Busy;
    case TargetChecksumStatus.NotSupported:
      return ATError.TargetChecksumNotSupported;
    case TargetChecksumStatus.Failed:
      return ATError.TargetChecksumFailed;
    case TargetChecksumStatus.TransportError:
      return ATError.Packet;
    default:
      return ATError.Packet;
  }
}

/**
 * Map a host-side ATError code to a target checksum status when no valid 504
 * response is available. Mirrors `_targetChecksumTransportStatus` in the core.
 */
export function targetChecksumStatusForHostError(code: number): number {
  switch (code) {
    case ATError.Timeout:
      return TargetChecksumStatus.Timeout;
    case ATError.Cmd:
    case ATError.Type:
    case ATError.TargetChecksumNotSupported:
      return TargetChecksumStatus.NotSupported;
    case ATError.Busy:
      return TargetChecksumStatus.Busy;
    default:
      return TargetChecksumStatus.TransportError;
  }
}

/**
 * Target checksum failure carrying both the mapped host ATError code and the
 * detailed E_ATTargetChecksumStatus wire/transport status.
 */
export class PowerWriterTargetChecksumError extends PowerWriterError {
  readonly checksumStatus: number;

  constructor(code: number, checksumStatus: number, message?: string, bytes?: Uint8Array) {
    super(
      code,
      message
        ?? `${describeError(code)} [target checksum status ${checksumStatus}: ${describeTargetChecksumStatus(checksumStatus)}]`,
      bytes,
    );
    this.name = "PowerWriterTargetChecksumError";
    this.checksumStatus = checksumStatus;
  }
}

const targetActionStatusMessages: Record<number, string> = {
  0: "OK",
  1: "invalid parameter",
  2: "timeout",
  3: "busy",
  4: "not supported",
  5: "failed",
  6: "transport error",
  2147483647: "unknown status",
};

/** Return a short English description for a target action status wire value. */
export function describeTargetActionStatus(status: number): string {
  const value = status >>> 0;
  return targetActionStatusMessages[value]
    ?? `unknown status (0x${value.toString(16).toUpperCase().padStart(8, "0")})`;
}

/**
 * Map a device-reported target action status to the host ATError code.
 * Mirrors `_targetActionStatusToError` in powerwriter_at_api.c.
 */
export function targetActionStatusToError(status: number): number {
  switch (status) {
    case TargetActionStatus.Ok:
      return ATError.None;
    case TargetActionStatus.InvalidParameter:
      return ATError.TargetActionInvalidParameter;
    case TargetActionStatus.Timeout:
      return ATError.Timeout;
    case TargetActionStatus.Busy:
      return ATError.Busy;
    case TargetActionStatus.NotSupported:
      return ATError.TargetActionNotSupported;
    case TargetActionStatus.Failed:
      return ATError.TargetActionFailed;
    case TargetActionStatus.TransportError:
      return ATError.Packet;
    default:
      return ATError.Packet;
  }
}

/**
 * Map a host-side ATError code to a target action status when no valid action
 * response is available. Mirrors `_targetActionTransportStatus` in the core.
 */
export function targetActionStatusForHostError(code: number): number {
  switch (code) {
    case ATError.Timeout:
      return TargetActionStatus.Timeout;
    case ATError.Cmd:
    case ATError.Type:
    case ATError.TargetActionNotSupported:
      return TargetActionStatus.NotSupported;
    case ATError.Busy:
      return TargetActionStatus.Busy;
    default:
      return TargetActionStatus.TransportError;
  }
}

/**
 * Target action failure carrying both the mapped host ATError code and the
 * detailed E_ATTargetActionStatus wire/transport status.
 */
export class PowerWriterTargetActionError extends PowerWriterError {
  readonly actionStatus: number;

  constructor(code: number, actionStatus: number, message?: string, bytes?: Uint8Array) {
    super(
      code,
      message
        ?? `${describeError(code)} [target action status ${actionStatus}: ${describeTargetActionStatus(actionStatus)}]`,
      bytes,
    );
    this.name = "PowerWriterTargetActionError";
    this.actionStatus = actionStatus;
  }
}

export class ProtocolError extends Error {
  constructor(message: string) {
    super(message);
    this.name = "ProtocolError";
  }
}
