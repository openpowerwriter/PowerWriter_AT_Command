/**
 * Protocol and user-facing constants for the PowerWriter AT Web client.
 *
 * These values mirror powerwriter_at_type.h, powerwriter_at_error.h and
 * powerwriter_at_config.h. Keep them in sync with the C core.
 */

export const PW_PACKAGE_SIZE = 256;
export const PW_OB_MAX = 1024;
export const PW_MAX_FILE_NAME = 255;
export const PW_PROJECT_PWD_SIZE = 16;
export const PW_TARGET_ID_MAX = 16;
export const PW_TARGET_NAME_MAX = 16;
export const PW_AT_DEFAULT_BAUDRATE = 9600;
export const PW_AT_TIMEOUT_BASE = 5000;
export const PW_AT_TIMEOUT_WRITE = 20000;
export const PW_AT_TIMEOUT_MIN = 100;
/** Per-request wait timeout for ATCmdGetProjectInfo (first object build may be slow). */
export const PROJECT_INFO_TIMEOUT_MS = 15000;
export const PW_PROJECT_PWD_FILL = 0x00;
export const BARCODE_MAX_STRING_SIZE = 2332;
export const FRAME_HEADER = "PWAT";
export const FRAME_HEADER_SIZE = 4;
export const FRAME_PREFIX_SIZE = 8;
export const FRAME_OVERHEAD = 12; // header + length + CRC32
export const PAYLOAD_ALIGN = 16;
export const ENUM_MAX = 0x7fffffff;

export const Cmd = {
  Null: 0,
  GetWriterInfo: 1,
  RspWriterInfo: 2,
  GetWriterCfg: 3,
  RspWriterCfg: 4,
  SetWriterCfg: 5,
  SetBaudRate: 6,

  ConnectTarget: 100,
  GetTargetStatus: 101,
  GetTargetChipID: 102,
  RspTargetChipID: 103,
  ReadTargetMemory: 104,
  RspTargetMemory: 105,
  EraseTarget: 106,
  EraseTargetSectors: 107,
  WriteTargetMemoryPrepare: 108,
  WriteTargetMemory: 109,
  ReadTargetOptionByte: 110,
  RspTargetOptionByte: 111,
  WriteTargetVendorOptionByte: 112,
  WriteTargetUserOptionByte: 113,
  TargetReset: 114,

  GetProjectInfo: 200,
  RspProjectInfo: 201,
  LoadProject: 202,
  LoadProjectSend: 203,
  DisableProject: 204,
  StartOffline: 205,
  GetOfflineStatus: 206,
  SwitchOfflineProject: 207,
  // Device-to-host blob chunk response; shares wire id 207 with the
  // SwitchOfflineProject request (direction disambiguates them).
  RspBlobObjectData: 207,
  StartOfflineWithBarcode: 208,

  FactoryRunSRAMFW: 300,
  FactoryRunFlashFW: 301,
  Broadcast: 400,
  Sleep: 500,
  I2cTransfer: 501,
  RspI2cTransfer: 502,
  ReadTargetChecksum: 503,
  RspTargetChecksum: 504,
  TargetPowerOnReset: 505,
  RspTargetPowerOnReset: 506,
  TargetEnterTestMode: 507,
  RspTargetEnterTestMode: 508,
  BusRecover: 509,
  RspBusRecover: 510,

  StatusOK: ENUM_MAX - 100,
  StatusError: ENUM_MAX - 99,
  StatusProgress: ENUM_MAX - 98,
} as const;

export type CmdValue = (typeof Cmd)[keyof typeof Cmd];

export const Status = {
  Unknown: -1,
  Ok: 0,
  Progress: 1,
  Error: 2,
} as const;

export const ResetType = {
  HwKeepLow: 0,
  HwNoneReset: 1,
  HwReset: 2,
  HwCoreReset: 3,
  CoreReset: 4,
  VectorReset: 5,
  PorOnly: 6,
  PorAndRelease: 7,
} as const;

export const ResetTypeLabels: Record<number, string> = {
  0: "Hold hardware reset low",
  1: "Hardware reset high-Z (no reset)",
  2: "Hardware reset",
  3: "Hardware reset + core reset",
  4: "Software core reset",
  5: "Software vector reset",
  6: "Power-on reset only",
  7: "Power-on reset and release ports",
};

export const ResetTypeNames: Record<string, number> = {
  "hw-keep-low": 0,
  "hw-none-reset": 1,
  "hw-reset": 2,
  "hw-core-reset": 3,
  "core-reset": 4,
  "vector-reset": 5,
  "por-only": 6,
  "por-and-release": 7,
};

export const EraseType = { None: 0, Chip: 1, Sector: 2 } as const;
export const EraseTypeLabels: Record<number, string> = {
  0: "No erase",
  1: "Full-chip erase",
  2: "Sector erase",
};

export const OutputVext = { V1_8: 0, V3_3: 1, V5_0: 2, External: 3 } as const;
export const OutputVextLabels: Record<number, string> = {
  0: "1.8 V",
  1: "3.3 V",
  2: "5.0 V",
  3: "External supply",
};

export const ClockType = { MHz20: 0, MHz10: 1, MHz5: 2, MHz2: 3, MHz1: 4 } as const;
export const ClockTypeLabels: Record<number, string> = {
  0: "20 MHz (high speed)",
  1: "10 MHz (default)",
  2: "5 MHz",
  3: "2 MHz",
  4: "1 MHz",
};

export const OBUpdateType = {
  None: 0,
  UserAfter: 1,
  VendorBefore: 2,
  VendorBeforeUserAfter: 3,
} as const;
export const OBUpdateTypeLabels: Record<number, string> = {
  0: "No action",
  1: "Write user OptionByte after programming",
  2: "Restore default OptionByte before programming",
  3: "Restore default before programming, write user OptionByte after",
};

export const BroadcastDir = { Cdc2Uart: 0, Uart2Cdc: 1 } as const;
export const BroadcastDirLabels: Record<number, string> = {
  0: "USB-CDC → UART",
  1: "UART → USB-CDC",
};

export const SwitchReloadType = { Resume: 0, Reload: 1 } as const;

export const BarcodeValueType = {
  StringLittle: 0,
  StringBig: 1,
  Bcd8421CompressedLittle: 2,
  Bcd8421CompressedBig: 3,
  Bcd8421UncompressedLittle: 4,
  Bcd8421UncompressedBig: 5,
  DecimalLittle: 6,
  DecimalBig: 7,
  HexadecimalLittle: 8,
  HexadecimalBig: 9,
  FourCharBig: 10,
} as const;

export const BarcodeValueTypeLabels: Record<number, string> = {
  0: "String (little endian)",
  1: "String (big endian)",
  2: "BCD8421 compressed (little endian)",
  3: "BCD8421 compressed (big endian)",
  4: "BCD8421 uncompressed (little endian)",
  5: "BCD8421 uncompressed (big endian)",
  6: "Decimal (little endian)",
  7: "Decimal (big endian)",
  8: "Hexadecimal (little endian)",
  9: "Hexadecimal (big endian)",
  10: "Four-character string (big endian)",
};

export const BarcodeProgramType = { ProgramOnly: 0, WithOffline: 1 } as const;
export const BarcodeProgramTypeLabels: Record<number, string> = {
  0: "Program barcode only",
  1: "Program barcode during offline programming",
};

/*
 * I2C pass-through extension (ATCmdI2cTransfer = 501 / ATCmdRspI2cTransfer = 502).
 * These values mirror powerwriter_at_config.h and powerwriter_at_type.h.
 * The command is available only on specific PowerWriter devices/firmware.
 */

/** Maximum write-data or read bytes in one I2C pass-through transfer. */
export const I2C_PAGE_SIZE = 256;
/** Maximum access-address prefix length in bytes. */
export const I2C_ACCESS_ADDRESS_MAX_BYTES = 4;
/** Default access-address prefix value used when omitted. */
export const I2C_DEFAULT_ACCESS_ADDRESS = 0;
/** Default access-address prefix byte count used when omitted. */
export const I2C_DEFAULT_ACCESS_ADDRESS_LENGTH = 1;
/** Maximum supported I2C SCL frequency in kHz (Hs-mode). */
export const I2C_CLOCK_MAX_KHZ = 3400;
/** Default I2C SCL frequency in kHz (also used when the request selects 0). */
export const I2C_DEFAULT_CLOCK_KHZ = 100;
/** Maximum device-side I2C bus timeout in milliseconds. */
export const I2C_TIMEOUT_MAX_MS = 60000;
/** Default device-side I2C bus timeout in ms (also used when the request selects 0). */
export const I2C_DEFAULT_TIMEOUT_MS = 1000;
/** Default device-side auxiliary I2C index (passed to firmware only). */
export const I2C_INDEX_DEFAULT = 0;
/** Maximum device-side auxiliary I2C index (full unsigned 32-bit range). */
export const I2C_INDEX_MAX = 0xffffffff;
/** Fixed request header size in bytes (nine little-endian uint32 fields). */
export const I2C_REQUEST_HEADER_SIZE = 36;
/** Fixed request struct size in bytes (36-byte header plus 256-byte write buffer). */
export const I2C_REQUEST_STRUCT_SIZE = I2C_REQUEST_HEADER_SIZE + I2C_PAGE_SIZE;
/** Fixed response payload size in bytes (12-byte header plus 256-byte read buffer). */
export const I2C_RESPONSE_SIZE = 12 + I2C_PAGE_SIZE;
/** Upper bound of a 7-bit I2C slave address. */
export const I2C_7BIT_ADDRESS_MAX = 0x7f;
/** Upper bound of a 10-bit I2C slave address. */
export const I2C_10BIT_ADDRESS_MAX = 0x3ff;

/** Bit flags for S_ATCmdI2cTransfer::m_flags (E_ATI2cTransferFlag). */
export const I2cFlag = {
  None: 0,
  TenBitAddress: 1 << 0,
  RepeatedStart: 1 << 1,
} as const;

/** Bus/protocol status values carried in S_ATCmdRspI2cTransfer::m_status. */
export const I2cStatus = {
  Ok: 0,
  InvalidParameter: 1,
  AddressNack: 2,
  AccessNack: 3,
  DataNack: 4,
  Timeout: 5,
  BusError: 6,
  ArbitrationLost: 7,
  NotSupported: 8,
  Busy: 9,
  TransportError: 10,
  Unknown: ENUM_MAX,
} as const;

export type I2cStatusValue = (typeof I2cStatus)[keyof typeof I2cStatus];

/*
 * Target checksum extension (ATCmdReadTargetChecksum = 503 / ATCmdRspTargetChecksum = 504).
 * These values mirror powerwriter_at_config.h and powerwriter_at_type.h.
 * The command is available only on specific PowerWriter devices/firmware.
 */

/** Target checksum value size in bytes (32-bit value, little-endian on the wire). */
export const TARGET_CHECKSUM_VALUE_BYTES = 4;
/** Default device-side operation timeout in milliseconds. */
export const TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS = 3000;
/** Maximum accepted device-side operation timeout in milliseconds. */
export const TARGET_CHECKSUM_TIMEOUT_MAX_MS = 120000;
/** Default device-side auxiliary index. */
export const TARGET_CHECKSUM_INDEX_DEFAULT = 0;
/** Maximum device-side auxiliary index (full unsigned 32-bit range). */
export const TARGET_CHECKSUM_INDEX_MAX = 0xffffffff;
/** Fixed request property size in bytes (two little-endian uint32 fields). */
export const TARGET_CHECKSUM_REQUEST_SIZE = 8;
/** Fixed response property size in bytes (status + checksum). */
export const TARGET_CHECKSUM_RESPONSE_SIZE = 8;

/** Operation status carried in S_ATCmdRspTargetChecksum::m_status. */
export const TargetChecksumStatus = {
  Ok: 0,
  InvalidParameter: 1,
  Timeout: 2,
  Busy: 3,
  NotSupported: 4,
  Failed: 5,
  TransportError: 6,
  Unknown: ENUM_MAX,
} as const;

export type TargetChecksumStatusValue =
  (typeof TargetChecksumStatus)[keyof typeof TargetChecksumStatus];

/** User-facing notice for the chip-specific target checksum extension command. */
export const TARGET_CHECKSUM_EXTENSION_NOTICE =
  "Extension command for specific chips only. Target checksum reading is " +
  "available only on PowerWriter devices with specific custom firmware for " +
  "specific custom chips; confirm support with technical support before use. " +
  "It is not guaranteed on all devices.";

/*
 * Target action extensions (ATCmdTargetPowerOnReset = 505 /
 * ATCmdTargetEnterTestMode = 507 / ATCmdBusRecover = 509 and responses
 * 506/508/510). These values mirror powerwriter_at_config.h and
 * powerwriter_at_type.h. The commands are available only on specific
 * PowerWriter devices/firmware.
 */

/** Default device-side target action timeout in milliseconds. */
export const TARGET_ACTION_TIMEOUT_DEFAULT_MS = 3000;
/** Maximum accepted device-side target action timeout in milliseconds. */
export const TARGET_ACTION_TIMEOUT_MAX_MS = 120000;
/** Default device-side auxiliary index. */
export const TARGET_ACTION_INDEX_DEFAULT = 0;
/** Maximum device-side auxiliary index (full unsigned 32-bit range). */
export const TARGET_ACTION_INDEX_MAX = 0xffffffff;
/** Test mode selector value meaning the firmware default test mode. */
export const TARGET_TEST_MODE_DEFAULT = 0;
/** Bus selector value meaning the default I2C bus. */
export const BUS_RECOVER_BUS_I2C = 0;
/** Number of SCL pulses used when the request selects the default. */
export const BUS_RECOVER_DEFAULT_SCL_PULSES = 9;
/** Maximum accepted SCL pulse count for a bus-recover request. */
export const BUS_RECOVER_MAX_SCL_PULSES = 255;
/** Fixed PowerOnReset request property size in bytes. */
export const TARGET_POWER_ON_RESET_REQUEST_SIZE = 8;
/** Fixed EnterTestMode request property size in bytes. */
export const TARGET_ENTER_TEST_MODE_REQUEST_SIZE = 12;
/** Fixed BusRecover request property size in bytes. */
export const BUS_RECOVER_REQUEST_SIZE = 16;
/** Fixed target action response property size in bytes (status + reserved). */
export const TARGET_ACTION_RESPONSE_SIZE = 8;

/** Operation status carried in target action response `status`. */
export const TargetActionStatus = {
  Ok: 0,
  InvalidParameter: 1,
  Timeout: 2,
  Busy: 3,
  NotSupported: 4,
  Failed: 5,
  TransportError: 6,
  Unknown: ENUM_MAX,
} as const;

export type TargetActionStatusValue =
  (typeof TargetActionStatus)[keyof typeof TargetActionStatus];

/** User-facing notice for the chip-specific target action extension commands. */
export const TARGET_ACTION_EXTENSION_NOTICE =
  "Extension command for specific chips only. Target action commands are " +
  "available only on PowerWriter devices with specific custom firmware for " +
  "specific custom chips; confirm support with technical support before use. " +
  "It is not guaranteed on all devices.";

/** User-facing notice for the chip-specific I2C pass-through extension command. */
export const I2C_EXTENSION_NOTICE =
  "Extension command for specific chips only. I2C pass-through is available " +
  "only on PowerWriter devices with specific custom firmware for specific " +
  "custom chips; confirm support with technical support before use. It is " +
  "not guaranteed on all devices.";

export const ATSupportedBrowsers = [
  { name: "Chrome", minimumMajor: 89 },
  { name: "Edge", minimumMajor: 89 },
  { name: "Opera", minimumMajor: 75 },
] as const;

export function roundUp(value: number, align: number): number {
  return Math.ceil(value / align) * align;
}

export function u32(value: number): number {
  return value >>> 0;
}

export function hex32(value: number): string {
  return `0x${u32(value).toString(16).toUpperCase().padStart(8, "0")}`;
}
