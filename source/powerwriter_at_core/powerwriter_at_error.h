/**
 * @file    powerwriter_at_error.h
 * @brief   AT error codes shared by the device and host.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_error_h
#define __powerwriter_error_h

#include <limits.h>
#include "powerwriter_at_config.h"

#ifdef __cplusplus
extern "C"
{
#endif
/* Error code */
typedef enum E_ATCmdError {
    ATErrorNone = 0, // No error.
    ATErrorCRC,      // Data (package) CRC is incorrect.
    ATErrorType,     // Product type does not match...
    ATErrorBusy,     // Is busy ...
    ATErrorUsed,     // Is in use...
    _ATErrorPrivate_HD,
    ATErrorWriterConfig, // Configuration error...
    _ATErrorPrivate_ALG,

    ATErrorTargetOB,      // Target option byte configuration error...
    ATErrorTargetConnect, // Target not connected...
    ATErrorTargetErase,   // Target erase failed...
    ATErrorTargetWrite,   // Target write data failed...
    ATErrorTargetRead,    // Target read data failed...

    ATErrorTimeout,        // Time out ...
    ATErrorExtFlashInit,   // External flash initialization failed.
    ATErrorExtFlashErase,  // External flash erase failed.
    ATErrorExtFlashWrite,  // External flash write failed.
    ATErrorExtFlashVerify, // External flash verify failed.
    ATErrorExtFlashRead,   // External flash read failed.

    ATErrorPacketSize, // The package size error...
    ATErrorChipType,   // Target chip type error...
    ATErrorReadChipID, // Target unique ID read failed.
    ATErrorUpdate,     // The writer update firmware failed...
    ATErrorRDP,        // Target chip protection is enabled...

    ATErrorWFlashData, // Target write flash failed...
    ATErrorWriteOB,    // Target write option byte failed...
    ATErrorWriteSN,    // The writer SN error or don't match...
    ATErrorWriteUID,   // Target write matrix license failed...
    ATErrorWriteUKEY,  // Target write IKey license failed.

    ATErrorGetUID,  // The project matrix license version error...
    ATErrorGetUKEY, // The IKey failed to request a signature.

    ATErrorWriteTimes,     // The project of offline times has used up...
    ATErrorOfflineVer,     // The project of version error...
    ATErrorOfflineOem,     // The project OEM error...
    ATErrorOfflineMagic,   // The project of magic tag error...
    ATErrorOfflineData,    // The project of data corruption...
    ATErrorOfflineDisable, // The project disabled...

    ATErrorSize,           // The package size error...
    ATErrorPort,           // The communication port error...
    ATErrorPacket,         // The communication package error...
    ATErrorNeedDisconnect, // The writer needs to be disconnected from the online connection....
    ATErrorComSend,        // The communication port send package error...
    ATErrorComRecv,        // The communication port waiting response time out...
    ATErrorCmd,            // The command is unsupported ...
    ATErrorNullValue,      // The config is(has) null value ...
    ATErrorAlgo,           // Target flash algorithm config error...
    ATErrorKey,            // Incorrect authentication password.
    ATErrorRunEnv,         // Disconnect the device and power it on again to complete the upgrade...

    ATErrorICWKeyConnect,  // IKey device is not connected.
    ATErrorVoltageOutput,  // The voltage error (abnormal power supply)...
    ATWarnDebuggerConnect, // The debugger is connected...
    ATWarnWirelessOnline,  // The wireless is connecting...

    _ATErrorPrivate_1,
    _ATErrorPrivate_2,

    _ATErrorPrivate_3,
    _ATErrorPrivate_4,

    _ATErrorPrivate_5,
    ATErrorPkgSnLimit,  // Writer SN is limited.
    ATErrorPkgUidLimit, // Target unique ID is limited...

    ATErrorPkgVersion, // The project version is too low...
    _ATErrorPrivate_6,
    ATErrorNonMassPDC,             // Target FT(CP) validation fails ...
    ATErrorKPROMConfig,            // Target password error (such as KPROM).
    ATErrorSPIFlash,               // Target SPI flash not connected (such as NUVOTON).
    ATErrorAbnormalAccessDetected, // Target abnormal access detected...

    ATErrorUpdateKPROM,         // Target write KPROM failed...
    ATErrorUpdateXOM,           // Target write XOM failed...
    ATErrorUpdateSecureSetting, // Target write secure setting failed...
    ATErrorUpdateMTP,           // Target write MTP failed...

    ATErrorFUS_NOT_Running,                  // The FUS not running ...
    ATErrorStack_NOT_Running,                // The stack not running ...
    ATErrorUpgradeFUS,                       // FUS upgrade error ...
    ATErrorUpgradeStack,                     // Stack upgrade error ...
    ATErrorFUS_STATE_IMAGE_NONE,             // FUS state image not found...
    ATErrorFUS_STATE_IMAGE_CORRUPT,          // FUS state image corrupt...
    ATErrorFUS_STATE_IMAGE_NOT_AUTHENTIC,    // FUS state image not authentic...
    ATErrorFUS_STATE_IMAGE_NOT_ENOUGH_SPACE, // FUS state image not enough space...
    ATErrorFUS_STATE_USRABORT,               // FUS state user abort...
    ATErrorFUS_STATE_ERSERROR,               // FUS state erase error...
    ATErrorFUS_STATE_WRTERROR,               // FUS state write error...
    ATErrorFUS_AUTH_TAG_ST_NOTFOUND,         // FUS authorization tag was not found...
    ATErrorAUTH_TAG_CUST_NOTFOUND,           // FUS custom authorization tag was not found...
    ATErrorAUTH_KEY_LOCKED,                  // FUS authorization key locked...
    ATErrorFUS_UFB_CORRUPT,                  // FUS UFB corrupt...
    ATErrorFUS_STATE_OTHER_ERROR,            // FUS state other error ...
    ATErrorStackTypeError,                   // Stack type error ...

    _ATErrorPrivate_SOF,
    ATErrorVendorSignCrash, // The vendor signature data is corrupted
    ATErrorVendorNoSign,    // The current target chip has no signature

    ATErrorFactoryTestDisable,          // Factory test not enabled.
    ATErrorFactoryTestSRAMFWNone,       // Factory test has no SRAM firmware.
    ATErrorFactoryTestFlashFWNone,  // Factory test has no flash firmware.
    ATErrorWriteSRAM,                               // Write SRAM failed.
    ATErrorBaudrate,                                //AT baudrate
    ATErrorBroadcastDir,                        // Broadcast direction error.
    ATErrorBroadcastKeep,                       // Need keep AT frame to send
    /**
     * @brief Firmware error codes (values 96..112).
     */
    ATErrorSuperSnInfo = 96, /**< The super serial number configuration data is abnormal. */
    ATErrorNoSnActiveCnt, /**< The super serial number has no remaining data. */
    ATErrorWriteSuperSn, /**< Failed to write the super serial number. */
    ATErrorKeyDigest, /**< The firmware loader digest does not match. */
    ATErrorLoadDFU, /**< Load DFU failed. */
    ATErrorUpdateModem, /**< Update firmware (modem) failed. */
    ATErrorVerify, /**< Verify failed. */
    ATErrorTargetReset, /**< Reset target chip failed. */
    ATErrorFTConfig, /**< Factory test configuration error. */
    ATErrorFTSyncData, /**< Factory test data synchronization failed. */
    ATErrorFTTimeOut, /**< Factory test timed out. */
    ATErrorFTFailed, /**< Factory test failed. */
    ATErrorTAEblWrite, /**< Target chip failed to handle the bootloader. */
    ATErrorSTM32_GetDir, /**< STM32 failed to get the rss-lib descriptor. */
    ATErrorWriteProvData2Sram, /**< STM32 failed to write provisioned data to SRAM. */
    ATErrorWriteCoreReg, /**< STM32 failed to write the core register group. */
    ATErrorSTM32_DAProvision, /**< STM32 DA configuration failed. */

    /**
     * @brief Firmware error codes (values 113..139).
     */
    ATErrorSTM32_ProductState = 113, /**< STM32 protection state configuration error. */
    ATErrorSTM32_DAStart, /**< STM32 failed to start the DA authentication sequence. */
    ATErrorSTM32_DAFail, /**< STM32 DA authentication failed. */
    ATErrorLocked, /**< Target chip protection is enabled and cannot be removed. */
    ATErrorEmptyChip, /**< Target chip is not empty. */
    ATErrorProjectUploadDisabled, /**< Project file upload (readback) is disabled. */
    ATErrorProjectNoFirmwareHashInfo, /**< Project file has no firmware hash information (legacy project). */
    ATErrorProjectFirmwareHashCrashed, /**< Project firmware hash is corrupted or inconsistent with the file. */
    ATErrorSTM32_W_OEM_KEY, /**< STM32 write OEMKey error. */
    ATErrorSTM32_C_OEM_KEY, /**< STM32 clear OEM_LOCK error. */
    ATErrorSTM32_GetOEMKeyCfg, /**< STM32 fetch OEMKey data error. */
    ATErrorSTM32_NeedUnlockCfg, /**< STM32 unlock data needs to be configured. */
    ATErrorSTM32_OEM1K_UNLOCK_RDP1, /**< OEM1KEY failed to unlock RDP Level 1. */
    ATErrorSTM32_OEM2K_UNLOCK_RDP1, /**< OEM2KEY failed to unlock RDP Level 1. */
    ATErrorSTM32_UNLOCK_RDP2, /**< STM32 failed to unlock RDP Level 2. */
    ATErrorSTM32_UNLOCK_RDP2wBS, /**< STM32 failed to unlock RDP Level 2 (wBS path). */
    ATErrorNRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL, /**< nRF54H20 plugin board information configuration registers or SoC ZIP data is null. */
    ATErrorNRF54L_KMU_WRITE, /**< nRF54L KMU write failed. */
    ATErrorNRF54L_KMU_READ, /**< nRF54L KMU read failed. */
    ATErrorNRF54L_KMU_TIMEOUT, /**< nRF54L KMU timeout. */
    ATErrorNRF54L_KMU_SLOT_OCCUPIED, /**< nRF54L KMU slot is occupied and cannot be burned. */
    ATErrorNRF54L_KMU_METADATA_MISMATCH, /**< nRF54L KMU metadata mismatch. */
    ATErrorNRF54L_KMU_INVALID_SLOT, /**< nRF54L KMU invalid slot. */
    ATErrorNRF54L_KMU_NULL_POINTER, /**< nRF54L KMU null pointer error. */
    ATErrorNRF54L_KMU_DEST_MISALIGNED, /**< nRF54L KMU destination address is misaligned. */
    ATErrorNRF54L_KMU_NOT_INITIALIZED, /**< nRF54L KMU not initialized. */
    ATErrorNRF54L_KMU_JSON_TO_SRC, /**< nRF54L KMU JSON to SRC conversion failed. */

    /**
     * @brief PowerWriter X1 error codes (values 1001..1073).
     */
    ATErrorSDcardInit = 1001, /**< SD card initialization failed. */
    ATErrorFileType, /**< The selected file type is incorrect. */
    ATErrorBurnInfo, /**< The selected file information is incorrect. */
    ATErrorBurnInfoCrc, /**< The file All_crc is incorrect. */
    ATErrorRTC, /**< Init RTC failed. */
    ATErrorCalcHash, /**< Computing hash failed. */
    ATErrorBenchmarkFailed, /**< Benchmark failed. */
    ATErrorNoRspRightNow, /**< No response right now. */
    ATErrorSuperSnFileWrite, /**< Super SN file write failed. */
    ATErrorSuperSnFileRead, /**< Super SN file read failed. */
    ATErrorSuperSnFileDataCrc, /**< Super SN file data CRC check failed. */
    ATErrorSuperSnFileVerify, /**< Super SN file verify failed. */
    ATErrorHistoryBurnFileCRC, /**< History burn file CRC check failed. */
    ATErrorSaveBurnFile, /**< Failed to save burn file. */
    ATErrorNoBurnFile, /**< No burn file found. */
    ATErrorReadBurnFile, /**< Failed to read burn file. */
    ATErrorOfflinePkgCorrupted, /**< Offline project package is corrupted. */
    ATErrorCreatePkgFile, /**< Failed to create pkg file. */
    ATErrorOpenPkgFile, /**< Failed to open pkg file. */
    ATErrorReadPkgFile, /**< Failed to read pkg file. */
    ATErrorWritePkgFile, /**< Failed to write pkg file. */
    ATErrorClosePkgFile, /**< Failed to close pkg file. */
    ATErrorCreateSuperSnFile, /**< Failed to create Super SN file. */
    ATErrorFlashItemCrc, /**< Flash item CRC verification failed. */
    ATErrorGetBurnSnAndTimes, /**< Failed to get SN and burn times from the record. */
    ATErrorSaveBurnSnAndTimes, /**< Failed to save SN and burn times. */
    ATErrorSaveSuperSNInfo, /**< Failed to save Super SN information. */
    ATErrorWriteDateTime, /**< Failed to write date time. */
    ATErrorDeviceChannelError, /**< Device channel error. */
    ATErrorDeviceChannelAuthError, /**< Device channel authentication error. */
    ATErrorDeviceChannelAuthLimit, /**< Device channel authentication limit reached. */
    ATErrorCheckChipIDByIIC, /**< Failed to check chip ID by IIC. */
    ATErrorUIDCacheFileWrite, /**< UID cache file write failed. */
    ATErrorUIDCacheFileRead, /**< UID cache file read failed. */
    ATErrorUIDCacheFileIDItemCrc32, /**< UID cache file item CRC32 error. */
    ATErrorUIDCacheFileHeaderCrc32, /**< UID cache file header CRC32 error. */
    ATErrorUIDCacheFileCorrupted, /**< UID cache file is corrupted. */
    ATErrorBurnCountFileWrite, /**< BurnCount file write failed. */
    ATErrorBurnCountFileRead, /**< BurnCount file read failed. */
    ATErrorBurnCountFileDataCrc, /**< BurnCount file data CRC error. */
    ATErrorBurnCountFileVerify, /**< BurnCount file verify failed. */
    ATErrorCreateBurnCountFile, /**< Failed to create BurnCount file. */
    ATErrorReportFileWrite, /**< Failed to write report file. */
    ATErrorReportFileData, /**< Report file data error. */
    ATErrorOpenReportFile, /**< Failed to open report file. */
    ATErrorReadReportFile, /**< Failed to read report file. */
    ATErrorReportFileHeaderCrc32, /**< Report file header CRC32 error. */
    ATErrorReportFilePrjMd5, /**< Report file header project MD5 error. */
    ATErrorProductionReportDisable, /**< Production report is disabled (no report file). */
    ATErrorFlashAddrOutOfBound, /**< Flash address out of range. */
    ATErrorHWNotSupportedQuadMode, /**< Hardware does not support Quad mode. */
    ATErrorNorFlashWriteSR, /**< Writing NOR flash security registers failed. */
    ATErrorPkgFileFound, /**< Failed to locate pkg file. */
    ATErrorWriteBarcodeData, /**< Failed to write barcode data. */
    ATErrorAC32_W_OTPKey, /**< OTP key write failed. */
    ATErrorAC32_Auth, /**< Authentication failed. */
    ATErrorAC32_Unlock, /**< Unlock failed. */
    ATErrorAC32_HsmStart, /**< HSM start state failed. */
    ATErrorAC32_HsmInstall, /**< HSM installation failed. */
    ATErrorAC32_HsmFwWrite, /**< HSM firmware write failed. */
    ATErrorAC32_SetLifeCycle, /**< Set life cycle failed. */
    ATErrorAC32_HsmAlgoType, /**< Set algorithm type configuration failed. */
    ATErrorAC32_HsmSecVerifyFw, /**< Secure boot verify HSM firmware configuration failed. */
    ATErrorAC32_HsmInstallUpgradeFW, /**< Firmware verify and decrypt configuration failed. */
    ATErrorAC32_HsmSecBootConfig, /**< Secure boot parameter configuration failed. */
    ATErrorAC32_HsmSecureDebug, /**< Secure debug configuration failed. */
    ATErrorAC32_HsmRemoveKey, /**< Remove key failed. */
    ATErrorAC32_HsmAddKey, /**< Add key failed. */
    ATErrorUidFileWrite, /**< UID file write failed. */
    ATErrorUidFileRead, /**< UID file read failed. */
    ATErrorUidFileData, /**< UID file data is corrupted. */
    ATErrorOpenUidFile, /**< Failed to open UID file. */
    ATErrorCheckFirmwareVersionByIIC, /**< Failed to check firmware version by IIC. */

    /**
     * @brief PC software error and information codes (values 2001..2016).
     */
    ATErrorNotSupportABC = 2001, /**< The current device does not support partition firmware mode. */
    ATInfoNeedSwitchABC, /**< The current device firmware does not support the current target; switch firmware type. */
    ATErrorNoNeedSwitchABC, /**< The current mode already matches and cannot be switched again. */
    ATInfoCurrentFirmwareA, /**< Current device firmware type: A. */
    ATInfoCurrentFirmwareB, /**< Current device firmware type: B. */
    ATInfoCurrentFirmwareC, /**< Current device firmware type: C. */
    ATInfoCurrentFirmwareStand, /**< Current device firmware type: Universal. */
    ATInfoProgramFailedFmt, /**< Programming failed near address (formatted detail). */
    ATInfoReadFailedFmt, /**< Read failed near address (formatted detail). */
    ATInfoVerifyFailedFmt, /**< Verify failed near address. */
    ATInfoBlankFailedFmt, /**< Blank check failed near address. */
    ATErrorOBMismatch, /**< Target option byte mismatch. */
    ATInfoCurrentFirmwareD, /**< Current device firmware type: D. */
    ATInfoCurrentFirmwareE, /**< Current device firmware type: E. */
    ATInfoCurrentFirmwareF, /**< Current device firmware type: F. */
    ATInfoCurrentFirmwareG, /**< Current device firmware type: G. */

    /**
     * @brief AT-specific and extension error codes.
     * @details These AT-layer and extension errors (AT UART, factory test,
     * I2C pass-through, target checksum, target action) use the dedicated
     * range 3000..3016, which does not overlap firmware error codes.
     */
    ATErrorAtUartDisable = 3000, /**< AT UART feature is not enabled. */
    ATErrorFactoryTestFailed, /**< Factory test failed. */
    ATErrorInitialFailed, /**< AT command initialization failed. */
    ATErrorFWExceeded, /**< Firmware count exceeds the limit. */
    ATErrorI2cInvalidParameter, /**< I2C request parameter is out of range or inconsistent. */
    ATErrorI2cAddressNack, /**< I2C slave did not acknowledge its address. */
    ATErrorI2cAccessNack, /**< I2C slave did not acknowledge an access-address prefix byte. */
    ATErrorI2cDataNack, /**< I2C slave did not acknowledge write data. */
    ATErrorI2cBusError, /**< I2C bus error (for example misplaced START/STOP). */
    ATErrorI2cArbitrationLost, /**< I2C arbitration lost. */
    ATErrorI2cNotSupported, /**< I2C pass-through or the requested mode/clock is unsupported. */
    ATErrorTargetChecksumInvalidParameter, /**< Target checksum request parameter is invalid. */
    ATErrorTargetChecksumNotSupported, /**< Target checksum extension is not supported. */
    ATErrorTargetChecksumFailed, /**< Target checksum reading or computation failed. */
    ATErrorTargetActionInvalidParameter, /**< Target action request parameter is invalid. */
    ATErrorTargetActionNotSupported, /**< Target action command or mode is not supported. */
    ATErrorTargetActionFailed, /**< Target action execution failed. */

    /**
     * @brief Terminal error codes (values 0xFFFB..0xFFFF).
     */
    ATErrorStorageLess = 0xFFFB, /**< Insufficient storage space. */
    ATErrorDeviceLocked, /**< Device is locked. */
    ATErrorTargetNotSupport, /**< Target chip is not supported by the current firmware. */
    ATErrorSuccess, /**< Operation succeeded. */
    ATErrorUnknown, /**< Unknown error. */

    _ATErrorMAX = PW_ENUM_MAX
} E_ATCmdError;

#ifdef __cplusplus
}
#endif
#endif
