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
  ComRecv: 42,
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
  VendorSignCrash: 87,
  VendorNoSign: 88,
  FactoryTestDisable: 89,
  FactoryTestSramFwNone: 90,
  FactoryTestFlashFwNone: 91,
  WriteSram: 92,
  Baudrate: 93,
  BroadcastDir: 94,
  BroadcastKeep: 95,
  SuperSnInfo: 96,
  NoSnActiveCnt: 97,
  WriteSuperSn: 98,
  KeyDigest: 99,
  LoadDfu: 100,
  UpdateModem: 101,
  Verify: 102,
  TargetReset: 103,
  FtConfig: 104,
  FtSyncData: 105,
  FtTimeOut: 106,
  FtFailed: 107,
  TaEblWrite: 108,
  Stm32GetDir: 109,
  WriteProvData2Sram: 110,
  WriteCoreReg: 111,
  Stm32DaProvision: 112,
  Stm32ProductState: 113,
  Stm32DaStart: 114,
  Stm32DaFail: 115,
  Locked: 116,
  EmptyChip: 117,
  ProjectUploadDisabled: 118,
  ProjectNoFirmwareHashInfo: 119,
  ProjectFirmwareHashCrashed: 120,
  Stm32WOemKey: 121,
  Stm32COemKey: 122,
  Stm32GetOemKeyCfg: 123,
  Stm32NeedUnlockCfg: 124,
  Stm32Oem1kUnlockRdp1: 125,
  Stm32Oem2kUnlockRdp1: 126,
  Stm32UnlockRdp2: 127,
  Stm32UnlockRdp2Wbs: 128,
  NrfSocBoardInformationConfigRegistersIsNull: 129,
  Nrf54lKmuWrite: 130,
  Nrf54lKmuRead: 131,
  Nrf54lKmuTimeout: 132,
  Nrf54lKmuSlotOccupied: 133,
  Nrf54lKmuMetadataMismatch: 134,
  Nrf54lKmuInvalidSlot: 135,
  Nrf54lKmuNullPointer: 136,
  Nrf54lKmuDestMisaligned: 137,
  Nrf54lKmuNotInitialized: 138,
  Nrf54lKmuJsonToSrc: 139,
  SdcardInit: 1001,
  FileType: 1002,
  BurnInfo: 1003,
  BurnInfoCrc: 1004,
  Rtc: 1005,
  CalcHash: 1006,
  BenchmarkFailed: 1007,
  NoRspRightNow: 1008,
  SuperSnFileWrite: 1009,
  SuperSnFileRead: 1010,
  SuperSnFileDataCrc: 1011,
  SuperSnFileVerify: 1012,
  HistoryBurnFileCrc: 1013,
  SaveBurnFile: 1014,
  NoBurnFile: 1015,
  ReadBurnFile: 1016,
  OfflinePkgCorrupted: 1017,
  CreatePkgFile: 1018,
  OpenPkgFile: 1019,
  ReadPkgFile: 1020,
  WritePkgFile: 1021,
  ClosePkgFile: 1022,
  CreateSuperSnFile: 1023,
  FlashItemCrc: 1024,
  GetBurnSnAndTimes: 1025,
  SaveBurnSnAndTimes: 1026,
  SaveSuperSnInfo: 1027,
  WriteDateTime: 1028,
  DeviceChannelError: 1029,
  DeviceChannelAuthError: 1030,
  DeviceChannelAuthLimit: 1031,
  CheckChipIdByIic: 1032,
  UidCacheFileWrite: 1033,
  UidCacheFileRead: 1034,
  UidCacheFileIdItemCrc32: 1035,
  UidCacheFileHeaderCrc32: 1036,
  UidCacheFileCorrupted: 1037,
  BurnCountFileWrite: 1038,
  BurnCountFileRead: 1039,
  BurnCountFileDataCrc: 1040,
  BurnCountFileVerify: 1041,
  CreateBurnCountFile: 1042,
  ReportFileWrite: 1043,
  ReportFileData: 1044,
  OpenReportFile: 1045,
  ReadReportFile: 1046,
  ReportFileHeaderCrc32: 1047,
  ReportFilePrjMd5: 1048,
  ProductionReportDisable: 1049,
  FlashAddrOutOfBound: 1050,
  HwNotSupportedQuadMode: 1051,
  NorFlashWriteSr: 1052,
  PkgFileFound: 1053,
  WriteBarcodeData: 1054,
  Ac32WOtpKey: 1055,
  Ac32Auth: 1056,
  Ac32Unlock: 1057,
  Ac32HsmStart: 1058,
  Ac32HsmInstall: 1059,
  Ac32HsmFwWrite: 1060,
  Ac32SetLifeCycle: 1061,
  Ac32HsmAlgoType: 1062,
  Ac32HsmSecVerifyFw: 1063,
  Ac32HsmInstallUpgradeFw: 1064,
  Ac32HsmSecBootConfig: 1065,
  Ac32HsmSecureDebug: 1066,
  Ac32HsmRemoveKey: 1067,
  Ac32HsmAddKey: 1068,
  UidFileWrite: 1069,
  UidFileRead: 1070,
  UidFileData: 1071,
  OpenUidFile: 1072,
  CheckFirmwareVersionByIic: 1073,
  NotSupportAbc: 2001,
  InfoNeedSwitchAbc: 2002,
  NoNeedSwitchAbc: 2003,
  InfoCurrentFirmwareA: 2004,
  InfoCurrentFirmwareB: 2005,
  InfoCurrentFirmwareC: 2006,
  InfoCurrentFirmwareStand: 2007,
  InfoProgramFailedFmt: 2008,
  InfoReadFailedFmt: 2009,
  InfoVerifyFailedFmt: 2010,
  InfoBlankFailedFmt: 2011,
  ObMismatch: 2012,
  InfoCurrentFirmwareD: 2013,
  InfoCurrentFirmwareE: 2014,
  InfoCurrentFirmwareF: 2015,
  InfoCurrentFirmwareG: 2016,
  AtUartDisable: 3000,
  FactoryTestFailed: 3001,
  InitialFailed: 3002,
  FwExceeded: 3003,
  I2cInvalidParameter: 3004,
  I2cAddressNack: 3005,
  I2cAccessNack: 3006,
  I2cDataNack: 3007,
  I2cBusError: 3008,
  I2cArbitrationLost: 3009,
  I2cNotSupported: 3010,
  TargetChecksumInvalidParameter: 3011,
  TargetChecksumNotSupported: 3012,
  TargetChecksumFailed: 3013,
  TargetActionInvalidParameter: 3014,
  TargetActionNotSupported: 3015,
  TargetActionFailed: 3016,
  StorageLess: 65531,
  DeviceLocked: 65532,
  TargetNotSupport: 65533,
  Success: 65534,
  Unknown: 65535,
} as const;

const messages: Record<number, string> = {
  0: "No error",
  1: "Data CRC check failed",
  2: "Product type mismatch",
  3: "Device busy",
  4: "Device is in use",
  5: "PRIVATE_HD",
  6: "Configuration error",
  7: "PRIVATE_ALG",
  8: "Target chip OptionByte configuration error",
  9: "Target chip not connected",
  10: "Target chip erase failed",
  11: "Target chip write failed",
  12: "Target chip read failed",
  13: "Timed out waiting for device response",
  14: "External flash initialization failed",
  15: "External flash erase failed",
  16: "External flash write failed",
  17: "External flash verify failed",
  18: "External flash read failed",
  19: "Invalid packet length",
  20: "Invalid target chip type",
  21: "Failed to read target chip ID",
  22: "The writer update firmware failed",
  23: "Target chip read protection is enabled",
  24: "Failed to write Flash data",
  25: "Failed to write OptionByte",
  26: "Writer SN is invalid or mismatched",
  27: "Target write matrix license failed",
  28: "Target write IKey license failed",
  29: "The project matrix license version error",
  30: "The IKey failed to request a signature",
  31: "Offline programming count exhausted",
  32: "Invalid offline project version",
  33: "Invalid offline project OEM",
  34: "Invalid offline project Magic tag",
  35: "Offline project data is corrupted",
  36: "Offline project is disabled",
  37: "Invalid data length",
  38: "Communication port error",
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
  51: "The wireless is connecting",
  52: "PRIVATE_1",
  53: "PRIVATE_2",
  54: "PRIVATE_3",
  55: "PRIVATE_4",
  56: "PRIVATE_5",
  57: "Writer SN is limited",
  58: "Target unique ID is limited",
  59: "The project version is too low",
  60: "PRIVATE_6",
  61: "Target FT(CP) validation fails",
  62: "Target password error (such as KPROM)",
  63: "Target SPI flash not connected (such as NUVOTON)",
  64: "Target abnormal access detected",
  65: "Target write KPROM failed",
  66: "Target write XOM failed",
  67: "Target write secure setting failed",
  68: "Target write MTP failed",
  69: "The FUS not running",
  70: "The stack not running",
  71: "FUS upgrade error",
  72: "Stack upgrade error",
  73: "FUS state image not found",
  74: "FUS state image corrupt",
  75: "FUS state image not authentic",
  76: "FUS state image not enough space",
  77: "FUS state user abort",
  78: "FUS state erase error",
  79: "FUS state write error",
  80: "FUS authorization tag was not found",
  81: "FUS custom authorization tag was not found",
  82: "FUS authorization key locked",
  83: "FUS UFB corrupt",
  84: "FUS state other error",
  85: "Stack type error",
  86: "PRIVATE_SOF",
  87: "The vendor signature data is corrupted",
  88: "The current target chip has no signature",
  89: "Factory test is not enabled",
  90: "Factory test has no SRAM firmware",
  91: "Factory test has no flash firmware",
  92: "Write SRAM failed",
  93: "Invalid AT baud rate",
  94: "Invalid broadcast direction",
  95: "The AT frame must be retained before sending",
  96: "The super serial number configuration data is abnormal",
  97: "The super serial number has no remaining data",
  98: "Failed to write the super serial number",
  99: "The firmware loader digest does not match",
  100: "Load DFU failed",
  101: "Update firmware (modem) failed",
  102: "Verify failed",
  103: "Reset target chip failed",
  104: "Factory test configuration error",
  105: "Factory test data synchronization failed",
  106: "Factory test timed out",
  107: "Factory test failed",
  108: "Target chip failed to handle the bootloader",
  109: "STM32 failed to get the rss-lib descriptor",
  110: "STM32 failed to write provisioned data to SRAM",
  111: "STM32 failed to write the core register group",
  112: "STM32 DA configuration failed",
  113: "STM32 protection state configuration error",
  114: "STM32 failed to start the DA authentication sequence",
  115: "STM32 DA authentication failed",
  116: "Target chip protection is enabled and cannot be removed",
  117: "Target chip is not empty",
  118: "Project file upload (readback) is disabled",
  119: "Project file has no firmware hash information (legacy project)",
  120: "Project firmware hash is corrupted or inconsistent with the file",
  121: "STM32 write OEMKey error",
  122: "STM32 clear OEM_LOCK error",
  123: "STM32 fetch OEMKey data error",
  124: "STM32 unlock data needs to be configured",
  125: "OEM1KEY failed to unlock RDP Level 1",
  126: "OEM2KEY failed to unlock RDP Level 1",
  127: "STM32 failed to unlock RDP Level 2",
  128: "STM32 failed to unlock RDP Level 2 (wBS path)",
  129: "nRF54H20 plugin board information configuration registers or SoC ZIP data is null",
  130: "nRF54L KMU write failed",
  131: "nRF54L KMU read failed",
  132: "nRF54L KMU timeout",
  133: "nRF54L KMU slot is occupied and cannot be burned",
  134: "nRF54L KMU metadata mismatch",
  135: "nRF54L KMU invalid slot",
  136: "nRF54L KMU null pointer error",
  137: "nRF54L KMU destination address is misaligned",
  138: "nRF54L KMU not initialized",
  139: "nRF54L KMU JSON to SRC conversion failed",
  1001: "SD card initialization failed",
  1002: "The selected file type is incorrect",
  1003: "The selected file information is incorrect",
  1004: "The file All_crc is incorrect",
  1005: "Init RTC failed",
  1006: "Computing hash failed",
  1007: "Benchmark failed",
  1008: "No response right now",
  1009: "Super SN file write failed",
  1010: "Super SN file read failed",
  1011: "Super SN file data CRC check failed",
  1012: "Super SN file verify failed",
  1013: "History burn file CRC check failed",
  1014: "Failed to save burn file",
  1015: "No burn file found",
  1016: "Failed to read burn file",
  1017: "Offline project package is corrupted",
  1018: "Failed to create pkg file",
  1019: "Failed to open pkg file",
  1020: "Failed to read pkg file",
  1021: "Failed to write pkg file",
  1022: "Failed to close pkg file",
  1023: "Failed to create Super SN file",
  1024: "Flash item CRC verification failed",
  1025: "Failed to get SN and burn times from the record",
  1026: "Failed to save SN and burn times",
  1027: "Failed to save Super SN information",
  1028: "Failed to write date time",
  1029: "Device channel error",
  1030: "Device channel authentication error",
  1031: "Device channel authentication limit reached",
  1032: "Failed to check chip ID by IIC",
  1033: "UID cache file write failed",
  1034: "UID cache file read failed",
  1035: "UID cache file item CRC32 error",
  1036: "UID cache file header CRC32 error",
  1037: "UID cache file is corrupted",
  1038: "BurnCount file write failed",
  1039: "BurnCount file read failed",
  1040: "BurnCount file data CRC error",
  1041: "BurnCount file verify failed",
  1042: "Failed to create BurnCount file",
  1043: "Failed to write report file",
  1044: "Report file data error",
  1045: "Failed to open report file",
  1046: "Failed to read report file",
  1047: "Report file header CRC32 error",
  1048: "Report file header project MD5 error",
  1049: "Production report is disabled (no report file)",
  1050: "Flash address out of range",
  1051: "Hardware does not support Quad mode",
  1052: "Writing NOR flash security registers failed",
  1053: "Failed to locate pkg file",
  1054: "Failed to write barcode data",
  1055: "OTP key write failed",
  1056: "Authentication failed",
  1057: "Unlock failed",
  1058: "HSM start state failed",
  1059: "HSM installation failed",
  1060: "HSM firmware write failed",
  1061: "Set life cycle failed",
  1062: "Set algorithm type configuration failed",
  1063: "Secure boot verify HSM firmware configuration failed",
  1064: "Firmware verify and decrypt configuration failed",
  1065: "Secure boot parameter configuration failed",
  1066: "Secure debug configuration failed",
  1067: "Remove key failed",
  1068: "Add key failed",
  1069: "UID file write failed",
  1070: "UID file read failed",
  1071: "UID file data is corrupted",
  1072: "Failed to open UID file",
  1073: "Failed to check firmware version by IIC",
  2001: "The current device does not support partition firmware mode",
  2002: "The current device firmware does not support the current target; switch firmware type",
  2003: "The current mode already matches and cannot be switched again",
  2004: "Current device firmware type: A",
  2005: "Current device firmware type: B",
  2006: "Current device firmware type: C",
  2007: "Current device firmware type: Universal",
  2008: "Programming failed near address (formatted detail)",
  2009: "Read failed near address (formatted detail)",
  2010: "Verify failed near address",
  2011: "Blank check failed near address",
  2012: "Target option byte mismatch",
  2013: "Current device firmware type: D",
  2014: "Current device firmware type: E",
  2015: "Current device firmware type: F",
  2016: "Current device firmware type: G",
  3000: "AT UART feature is not enabled",
  3001: "Factory test failed",
  3002: "AT command initialization failed",
  3003: "Firmware count exceeds the limit",
  3004: "Invalid I2C transfer parameter",
  3005: "I2C slave address was not acknowledged (NACK)",
  3006: "I2C access address was not acknowledged (NACK)",
  3007: "I2C write data was not acknowledged (NACK)",
  3008: "I2C bus error",
  3009: "I2C arbitration lost",
  3010: "I2C pass-through is not supported by this device/firmware or the requested mode/clock is unsupported",
  3011: "Invalid target checksum request parameter",
  3012: "Target checksum reading is not supported by this device/firmware",
  3013: "Target checksum reading or calculation failed",
  3014: "Invalid target action request parameter",
  3015: "Target action command is not supported by this device/firmware or the requested mode/bus is unsupported",
  3016: "Target action execution failed",
  65531: "Insufficient storage space",
  65532: "Device is locked",
  65533: "Target chip is not supported by the current firmware",
  65534: "Operation succeeded",
  65535: "Unknown error",
};

const headerNames: Record<number, string> = {
  0: "ATErrorNone",
  1: "ATErrorCRC",
  2: "ATErrorType",
  3: "ATErrorBusy",
  4: "ATErrorUsed",
  5: "_ATErrorPrivate_HD",
  6: "ATErrorWriterConfig",
  7: "_ATErrorPrivate_ALG",
  8: "ATErrorTargetOB",
  9: "ATErrorTargetConnect",
  10: "ATErrorTargetErase",
  11: "ATErrorTargetWrite",
  12: "ATErrorTargetRead",
  13: "ATErrorTimeout",
  14: "ATErrorExtFlashInit",
  15: "ATErrorExtFlashErase",
  16: "ATErrorExtFlashWrite",
  17: "ATErrorExtFlashVerify",
  18: "ATErrorExtFlashRead",
  19: "ATErrorPacketSize",
  20: "ATErrorChipType",
  21: "ATErrorReadChipID",
  22: "ATErrorUpdate",
  23: "ATErrorRDP",
  24: "ATErrorWFlashData",
  25: "ATErrorWriteOB",
  26: "ATErrorWriteSN",
  27: "ATErrorWriteUID",
  28: "ATErrorWriteUKEY",
  29: "ATErrorGetUID",
  30: "ATErrorGetUKEY",
  31: "ATErrorWriteTimes",
  32: "ATErrorOfflineVer",
  33: "ATErrorOfflineOem",
  34: "ATErrorOfflineMagic",
  35: "ATErrorOfflineData",
  36: "ATErrorOfflineDisable",
  37: "ATErrorSize",
  38: "ATErrorPort",
  39: "ATErrorPacket",
  40: "ATErrorNeedDisconnect",
  41: "ATErrorComSend",
  42: "ATErrorComRecv",
  43: "ATErrorCmd",
  44: "ATErrorNullValue",
  45: "ATErrorAlgo",
  46: "ATErrorKey",
  47: "ATErrorRunEnv",
  48: "ATErrorICWKeyConnect",
  49: "ATErrorVoltageOutput",
  50: "ATWarnDebuggerConnect",
  51: "ATWarnWirelessOnline",
  52: "_ATErrorPrivate_1",
  53: "_ATErrorPrivate_2",
  54: "_ATErrorPrivate_3",
  55: "_ATErrorPrivate_4",
  56: "_ATErrorPrivate_5",
  57: "ATErrorPkgSnLimit",
  58: "ATErrorPkgUidLimit",
  59: "ATErrorPkgVersion",
  60: "_ATErrorPrivate_6",
  61: "ATErrorNonMassPDC",
  62: "ATErrorKPROMConfig",
  63: "ATErrorSPIFlash",
  64: "ATErrorAbnormalAccessDetected",
  65: "ATErrorUpdateKPROM",
  66: "ATErrorUpdateXOM",
  67: "ATErrorUpdateSecureSetting",
  68: "ATErrorUpdateMTP",
  69: "ATErrorFUS_NOT_Running",
  70: "ATErrorStack_NOT_Running",
  71: "ATErrorUpgradeFUS",
  72: "ATErrorUpgradeStack",
  73: "ATErrorFUS_STATE_IMAGE_NONE",
  74: "ATErrorFUS_STATE_IMAGE_CORRUPT",
  75: "ATErrorFUS_STATE_IMAGE_NOT_AUTHENTIC",
  76: "ATErrorFUS_STATE_IMAGE_NOT_ENOUGH_SPACE",
  77: "ATErrorFUS_STATE_USRABORT",
  78: "ATErrorFUS_STATE_ERSERROR",
  79: "ATErrorFUS_STATE_WRTERROR",
  80: "ATErrorFUS_AUTH_TAG_ST_NOTFOUND",
  81: "ATErrorAUTH_TAG_CUST_NOTFOUND",
  82: "ATErrorAUTH_KEY_LOCKED",
  83: "ATErrorFUS_UFB_CORRUPT",
  84: "ATErrorFUS_STATE_OTHER_ERROR",
  85: "ATErrorStackTypeError",
  86: "_ATErrorPrivate_SOF",
  87: "ATErrorVendorSignCrash",
  88: "ATErrorVendorNoSign",
  89: "ATErrorFactoryTestDisable",
  90: "ATErrorFactoryTestSRAMFWNone",
  91: "ATErrorFactoryTestFlashFWNone",
  92: "ATErrorWriteSRAM",
  93: "ATErrorBaudrate",
  94: "ATErrorBroadcastDir",
  95: "ATErrorBroadcastKeep",
  96: "ATErrorSuperSnInfo",
  97: "ATErrorNoSnActiveCnt",
  98: "ATErrorWriteSuperSn",
  99: "ATErrorKeyDigest",
  100: "ATErrorLoadDFU",
  101: "ATErrorUpdateModem",
  102: "ATErrorVerify",
  103: "ATErrorTargetReset",
  104: "ATErrorFTConfig",
  105: "ATErrorFTSyncData",
  106: "ATErrorFTTimeOut",
  107: "ATErrorFTFailed",
  108: "ATErrorTAEblWrite",
  109: "ATErrorSTM32_GetDir",
  110: "ATErrorWriteProvData2Sram",
  111: "ATErrorWriteCoreReg",
  112: "ATErrorSTM32_DAProvision",
  113: "ATErrorSTM32_ProductState",
  114: "ATErrorSTM32_DAStart",
  115: "ATErrorSTM32_DAFail",
  116: "ATErrorLocked",
  117: "ATErrorEmptyChip",
  118: "ATErrorProjectUploadDisabled",
  119: "ATErrorProjectNoFirmwareHashInfo",
  120: "ATErrorProjectFirmwareHashCrashed",
  121: "ATErrorSTM32_W_OEM_KEY",
  122: "ATErrorSTM32_C_OEM_KEY",
  123: "ATErrorSTM32_GetOEMKeyCfg",
  124: "ATErrorSTM32_NeedUnlockCfg",
  125: "ATErrorSTM32_OEM1K_UNLOCK_RDP1",
  126: "ATErrorSTM32_OEM2K_UNLOCK_RDP1",
  127: "ATErrorSTM32_UNLOCK_RDP2",
  128: "ATErrorSTM32_UNLOCK_RDP2wBS",
  129: "ATErrorNRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL",
  130: "ATErrorNRF54L_KMU_WRITE",
  131: "ATErrorNRF54L_KMU_READ",
  132: "ATErrorNRF54L_KMU_TIMEOUT",
  133: "ATErrorNRF54L_KMU_SLOT_OCCUPIED",
  134: "ATErrorNRF54L_KMU_METADATA_MISMATCH",
  135: "ATErrorNRF54L_KMU_INVALID_SLOT",
  136: "ATErrorNRF54L_KMU_NULL_POINTER",
  137: "ATErrorNRF54L_KMU_DEST_MISALIGNED",
  138: "ATErrorNRF54L_KMU_NOT_INITIALIZED",
  139: "ATErrorNRF54L_KMU_JSON_TO_SRC",
  1001: "ATErrorSDcardInit",
  1002: "ATErrorFileType",
  1003: "ATErrorBurnInfo",
  1004: "ATErrorBurnInfoCrc",
  1005: "ATErrorRTC",
  1006: "ATErrorCalcHash",
  1007: "ATErrorBenchmarkFailed",
  1008: "ATErrorNoRspRightNow",
  1009: "ATErrorSuperSnFileWrite",
  1010: "ATErrorSuperSnFileRead",
  1011: "ATErrorSuperSnFileDataCrc",
  1012: "ATErrorSuperSnFileVerify",
  1013: "ATErrorHistoryBurnFileCRC",
  1014: "ATErrorSaveBurnFile",
  1015: "ATErrorNoBurnFile",
  1016: "ATErrorReadBurnFile",
  1017: "ATErrorOfflinePkgCorrupted",
  1018: "ATErrorCreatePkgFile",
  1019: "ATErrorOpenPkgFile",
  1020: "ATErrorReadPkgFile",
  1021: "ATErrorWritePkgFile",
  1022: "ATErrorClosePkgFile",
  1023: "ATErrorCreateSuperSnFile",
  1024: "ATErrorFlashItemCrc",
  1025: "ATErrorGetBurnSnAndTimes",
  1026: "ATErrorSaveBurnSnAndTimes",
  1027: "ATErrorSaveSuperSNInfo",
  1028: "ATErrorWriteDateTime",
  1029: "ATErrorDeviceChannelError",
  1030: "ATErrorDeviceChannelAuthError",
  1031: "ATErrorDeviceChannelAuthLimit",
  1032: "ATErrorCheckChipIDByIIC",
  1033: "ATErrorUIDCacheFileWrite",
  1034: "ATErrorUIDCacheFileRead",
  1035: "ATErrorUIDCacheFileIDItemCrc32",
  1036: "ATErrorUIDCacheFileHeaderCrc32",
  1037: "ATErrorUIDCacheFileCorrupted",
  1038: "ATErrorBurnCountFileWrite",
  1039: "ATErrorBurnCountFileRead",
  1040: "ATErrorBurnCountFileDataCrc",
  1041: "ATErrorBurnCountFileVerify",
  1042: "ATErrorCreateBurnCountFile",
  1043: "ATErrorReportFileWrite",
  1044: "ATErrorReportFileData",
  1045: "ATErrorOpenReportFile",
  1046: "ATErrorReadReportFile",
  1047: "ATErrorReportFileHeaderCrc32",
  1048: "ATErrorReportFilePrjMd5",
  1049: "ATErrorProductionReportDisable",
  1050: "ATErrorFlashAddrOutOfBound",
  1051: "ATErrorHWNotSupportedQuadMode",
  1052: "ATErrorNorFlashWriteSR",
  1053: "ATErrorPkgFileFound",
  1054: "ATErrorWriteBarcodeData",
  1055: "ATErrorAC32_W_OTPKey",
  1056: "ATErrorAC32_Auth",
  1057: "ATErrorAC32_Unlock",
  1058: "ATErrorAC32_HsmStart",
  1059: "ATErrorAC32_HsmInstall",
  1060: "ATErrorAC32_HsmFwWrite",
  1061: "ATErrorAC32_SetLifeCycle",
  1062: "ATErrorAC32_HsmAlgoType",
  1063: "ATErrorAC32_HsmSecVerifyFw",
  1064: "ATErrorAC32_HsmInstallUpgradeFW",
  1065: "ATErrorAC32_HsmSecBootConfig",
  1066: "ATErrorAC32_HsmSecureDebug",
  1067: "ATErrorAC32_HsmRemoveKey",
  1068: "ATErrorAC32_HsmAddKey",
  1069: "ATErrorUidFileWrite",
  1070: "ATErrorUidFileRead",
  1071: "ATErrorUidFileData",
  1072: "ATErrorOpenUidFile",
  1073: "ATErrorCheckFirmwareVersionByIIC",
  2001: "ATErrorNotSupportABC",
  2002: "ATInfoNeedSwitchABC",
  2003: "ATErrorNoNeedSwitchABC",
  2004: "ATInfoCurrentFirmwareA",
  2005: "ATInfoCurrentFirmwareB",
  2006: "ATInfoCurrentFirmwareC",
  2007: "ATInfoCurrentFirmwareStand",
  2008: "ATInfoProgramFailedFmt",
  2009: "ATInfoReadFailedFmt",
  2010: "ATInfoVerifyFailedFmt",
  2011: "ATInfoBlankFailedFmt",
  2012: "ATErrorOBMismatch",
  2013: "ATInfoCurrentFirmwareD",
  2014: "ATInfoCurrentFirmwareE",
  2015: "ATInfoCurrentFirmwareF",
  2016: "ATInfoCurrentFirmwareG",
  3000: "ATErrorAtUartDisable",
  3001: "ATErrorFactoryTestFailed",
  3002: "ATErrorInitialFailed",
  3003: "ATErrorFWExceeded",
  3004: "ATErrorI2cInvalidParameter",
  3005: "ATErrorI2cAddressNack",
  3006: "ATErrorI2cAccessNack",
  3007: "ATErrorI2cDataNack",
  3008: "ATErrorI2cBusError",
  3009: "ATErrorI2cArbitrationLost",
  3010: "ATErrorI2cNotSupported",
  3011: "ATErrorTargetChecksumInvalidParameter",
  3012: "ATErrorTargetChecksumNotSupported",
  3013: "ATErrorTargetChecksumFailed",
  3014: "ATErrorTargetActionInvalidParameter",
  3015: "ATErrorTargetActionNotSupported",
  3016: "ATErrorTargetActionFailed",
  65531: "ATErrorStorageLess",
  65532: "ATErrorDeviceLocked",
  65533: "ATErrorTargetNotSupport",
  65534: "ATErrorSuccess",
  65535: "ATErrorUnknown",
};

export function errorName(code: number): string {
  return headerNames[code >>> 0] ?? "Unknown";
}

/** Return the error code as at least four uppercase hexadecimal digits. */
export function formatErrorCode(code: number): string {
  return (code >>> 0).toString(16).toUpperCase().padStart(4, "0");
}

/** Format an error code and description as "[XXXX] ： description". */
export function formatError(code: number, description: string = describeError(code)): string {
  return `[${formatErrorCode(code)}] ： ${description}`;
}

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
  readonly detail?: string;

  constructor(code: number, message?: string, bytes?: Uint8Array) {
    const description = describeError(code);
    const detail = message && message !== description ? message : undefined;
    super(detail ? `${formatError(code, description)} (${detail})` : formatError(code, description));
    this.name = "PowerWriterError";
    this.code = code;
    this.bytes = bytes;
    this.detail = detail;
  }
}

/**
 * I2C pass-through failure carrying both the mapped host ATError code and the
 * detailed E_ATI2cStatus wire/transport status.
 */
export class PowerWriterI2cError extends PowerWriterError {
  readonly i2cStatus: number;

  constructor(code: number, i2cStatus: number, message?: string, bytes?: Uint8Array) {
    const statusDetail = `I2C status ${i2cStatus}: ${describeI2cStatus(i2cStatus)}`;
    super(code, message ? `${message}; ${statusDetail}` : statusDetail, bytes);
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
    const statusDetail = `target checksum status ${checksumStatus}: ${describeTargetChecksumStatus(checksumStatus)}`;
    super(code, message ? `${message}; ${statusDetail}` : statusDetail, bytes);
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
    const statusDetail = `target action status ${actionStatus}: ${describeTargetActionStatus(actionStatus)}`;
    super(code, message ? `${message}; ${statusDetail}` : statusDetail, bytes);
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
