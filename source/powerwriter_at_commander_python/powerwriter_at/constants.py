# -*- coding: utf-8 -*-
##
# @file    constants.py
# @brief   Protocol constants, enums and user-facing labels.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
Constants used by the PowerWriter AT Python binding.

- Error codes match E_ATCmdError in powerwriter_at_core/powerwriter_at_error.h.
- Configuration/reset/broadcast enumerations match powerwriter_at_type.h.
- All protocol framing, CRC and AES work is performed by the C core; this
  module contains no protocol implementation.
"""

from enum import IntEnum, IntFlag
from typing import Optional

# Protocol and business constants (mirror powerwriter_at_config.h)
PW_PACKAGE_SIZE = 256          # Bytes per read/write block
PW_OB_MAX = 1024               # Maximum OptionByte size
PW_MAX_FILE_NAME = 255         # Maximum project file name length
PW_PROJECT_PWD_SIZE = 16       # Maximum project password length
PW_TARGET_ID_MAX = 16          # Maximum target chip ID length
PW_TARGET_NAME_MAX = 16        # Target chip name length
PW_AT_DEFAULT_BAUDRATE = 9600  # Default AT serial baud rate
PW_AT_TIMEOUT_BASE = 5000      # Default command timeout (ms)

# Offline project information object (mirror powerwriter_at_config.h).
# Firmware count, object size and name lengths are dynamic; no fixed host-side
# limits are applied.
POWERWRITER_AT_PROJECT_INFO_DEFAULT_TIMEOUT_MS = 15000

# I2C pass-through extension constants (mirror powerwriter_at_config.h).
# ATCmdI2cTransfer = 501 / ATCmdRspI2cTransfer = 502 are extension commands
# available only with specific custom firmware for specific custom chips;
# confirm support with technical support before use.
POWERWRITER_AT_I2C_PAGE_SIZE = 256           # Maximum write-data or read bytes per transfer
POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES = 4     # Maximum access-address prefix length
POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS = 0        # Access-address prefix value used when omitted
POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH = 1 # Access-address prefix byte count used when omitted
POWERWRITER_AT_I2C_CLOCK_MAX_KHZ = 3400      # Standard I2C maximum SCL (Hs-mode)
POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ = 100   # Default SCL in kHz (also used when request clock is 0)
POWERWRITER_AT_I2C_TIMEOUT_MAX_MS = 60000    # Maximum device bus timeout
POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS = 1000 # Default bus timeout in ms (also used when request timeout is 0)
POWERWRITER_AT_I2C_INDEX_DEFAULT = 0         # Device-side index used when no index is given
POWERWRITER_AT_I2C_INDEX_MAX = 0xFFFFFFFF    # Maximum device-side auxiliary index

# Shared user-facing notice for the chip-specific extension commands.
I2C_EXTENSION_NOTICE = (
    "Extension command for specific chips only. I2C pass-through is available "
    "only on PowerWriter devices with specific custom firmware for specific "
    "custom chips; confirm support with technical support before use. It is "
    "not guaranteed on all devices."
)

# Target checksum extension constants (mirror powerwriter_at_config.h).
# ATCmdReadTargetChecksum = 503 / ATCmdRspTargetChecksum = 504 are extension
# commands available only with specific custom firmware for specific custom
# chips; confirm support with technical support before use.
POWERWRITER_AT_TARGET_CHECKSUM_VALUE_BYTES = 4      # Checksum value size in bytes
POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS = 3000  # Default operation timeout
POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS = 120000    # Maximum operation timeout
POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT = 0     # Default device-side index
POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX = 0xFFFFFFFF  # Maximum device-side index

TARGET_CHECKSUM_EXTENSION_NOTICE = (
    "Extension command for specific chips only. Target checksum reading is "
    "available only on PowerWriter devices with specific custom firmware for "
    "specific custom chips; confirm support with technical support before use. "
    "It is not guaranteed on all devices."
)

# Target action extension constants (mirror powerwriter_at_config.h).
# ATCmdTargetPowerOnReset/ATCmdRspTargetPowerOnReset (505/506),
# ATCmdTargetEnterTestMode/ATCmdRspTargetEnterTestMode (507/508) and
# ATCmdBusRecover/ATCmdRspBusRecover (509/510) are extension commands
# available only with specific custom firmware for specific custom chips;
# confirm support with technical support before use.
POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS = 3000  # Default action timeout
POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS = 120000    # Maximum action timeout
POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT = 0          # Default device-side index
POWERWRITER_AT_TARGET_ACTION_INDEX_MAX = 0xFFFFFFFF     # Maximum device-side index
POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT = 0             # Firmware default test mode
POWERWRITER_AT_BUS_RECOVER_BUS_I2C = 0                  # Default I2C bus selector
POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES = 9       # Default SCL pulse count
POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES = 255         # Maximum SCL pulse count

TARGET_ACTION_EXTENSION_NOTICE = (
    "Extension command for specific chips only. Target action commands are "
    "available only on PowerWriter devices with specific custom firmware for "
    "specific custom chips; confirm support with technical support before use. "
    "It is not guaranteed on all devices."
)


# ---------------------------------------------------------------------------
# Error codes (E_ATCmdError)
# ---------------------------------------------------------------------------
class ATError(IntEnum):
    """Device/communication error codes; values match powerwriter_at_error.h."""

    # Base device/protocol error codes (0..95).
    NONE = 0
    CRC = 1
    TYPE = 2
    BUSY = 3
    USED = 4
    PRIVATE_HD = 5
    WRITER_CONFIG = 6
    PRIVATE_ALG = 7
    TARGET_OB = 8
    TARGET_CONNECT = 9
    TARGET_ERASE = 10
    TARGET_WRITE = 11
    TARGET_READ = 12
    TIMEOUT = 13
    EXT_FLASH_INIT = 14
    EXT_FLASH_ERASE = 15
    EXT_FLASH_WRITE = 16
    EXT_FLASH_VERIFY = 17
    EXT_FLASH_READ = 18
    PACKET_SIZE = 19
    CHIP_TYPE = 20
    READ_CHIP_ID = 21
    UPDATE = 22
    RDP = 23
    WFLASH_DATA = 24
    WRITE_OB = 25
    WRITE_SN = 26
    WRITE_UID = 27
    WRITE_UKEY = 28
    GET_UID = 29
    GET_UKEY = 30
    WRITE_TIMES = 31
    OFFLINE_VER = 32
    OFFLINE_OEM = 33
    OFFLINE_MAGIC = 34
    OFFLINE_DATA = 35
    OFFLINE_DISABLE = 36
    SIZE = 37
    PORT = 38
    PACKET = 39
    NEED_DISCONNECT = 40
    COM_SEND = 41
    COM_RECV = 42
    CMD = 43
    NULL_VALUE = 44
    ALGO = 45
    KEY = 46
    RUN_ENV = 47
    ICWKEY_CONNECT = 48
    VOLTAGE_OUTPUT = 49
    WARN_DEBUGGER_CONNECT = 50
    WARN_WIRELESS_ONLINE = 51
    PRIVATE_1 = 52
    PRIVATE_2 = 53
    PRIVATE_3 = 54
    PRIVATE_4 = 55
    PRIVATE_5 = 56
    PKG_SN_LIMIT = 57
    PKG_UID_LIMIT = 58
    PKG_VERSION = 59
    PRIVATE_6 = 60
    NON_MASS_PDC = 61
    KPROM_CONFIG = 62
    SPI_FLASH = 63
    ABNORMAL_ACCESS_DETECTED = 64
    UPDATE_KPROM = 65
    UPDATE_XOM = 66
    UPDATE_SECURE_SETTING = 67
    UPDATE_MTP = 68
    FUS_NOT_RUNNING = 69
    STACK_NOT_RUNNING = 70
    UPGRADE_FUS = 71
    UPGRADE_STACK = 72
    FUS_STATE_IMAGE_NONE = 73
    FUS_STATE_IMAGE_CORRUPT = 74
    FUS_STATE_IMAGE_NOT_AUTHENTIC = 75
    FUS_STATE_IMAGE_NOT_ENOUGH_SPACE = 76
    FUS_STATE_USRABORT = 77
    FUS_STATE_ERSERROR = 78
    FUS_STATE_WRTERROR = 79
    FUS_AUTH_TAG_ST_NOTFOUND = 80
    AUTH_TAG_CUST_NOTFOUND = 81
    AUTH_KEY_LOCKED = 82
    FUS_UFB_CORRUPT = 83
    FUS_STATE_OTHER_ERROR = 84
    STACK_TYPE_ERROR = 85
    PRIVATE_SOF = 86
    VENDOR_SIGN_CRASH = 87
    VENDOR_NO_SIGN = 88
    FACTORY_TEST_DISABLE = 89
    FACTORY_TEST_SRAM_FW_NONE = 90
    FACTORY_TEST_FLASH_FW_NONE = 91
    WRITE_SRAM = 92
    BAUDRATE = 93
    BROADCAST_DIR = 94
    BROADCAST_KEEP = 95

    # Firmware cmdError_t errors shared with the device firmware (96..139).
    SUPER_SN_INFO = 96
    NO_SN_ACTIVE_CNT = 97
    WRITE_SUPER_SN = 98
    KEY_DIGEST = 99
    LOAD_DFU = 100
    UPDATE_MODEM = 101
    VERIFY = 102
    TARGET_RESET = 103
    FT_CONFIG = 104
    FT_SYNC_DATA = 105
    FT_TIME_OUT = 106
    FT_FAILED = 107
    TA_EBL_WRITE = 108
    STM32_GET_DIR = 109
    WRITE_PROV_DATA_2_SRAM = 110
    WRITE_CORE_REG = 111
    STM32_DA_PROVISION = 112
    STM32_PRODUCT_STATE = 113
    STM32_DA_START = 114
    STM32_DA_FAIL = 115
    LOCKED = 116
    EMPTY_CHIP = 117
    PROJECT_UPLOAD_DISABLED = 118
    PROJECT_NO_FIRMWARE_HASH_INFO = 119
    PROJECT_FIRMWARE_HASH_CRASHED = 120
    STM32_W_OEM_KEY = 121
    STM32_C_OEM_KEY = 122
    STM32_GET_OEM_KEY_CFG = 123
    STM32_NEED_UNLOCK_CFG = 124
    STM32_OEM1K_UNLOCK_RDP1 = 125
    STM32_OEM2K_UNLOCK_RDP1 = 126
    STM32_UNLOCK_RDP2 = 127
    STM32_UNLOCK_RDP2_WBS = 128
    NRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL = 129
    NRF54L_KMU_WRITE = 130
    NRF54L_KMU_READ = 131
    NRF54L_KMU_TIMEOUT = 132
    NRF54L_KMU_SLOT_OCCUPIED = 133
    NRF54L_KMU_METADATA_MISMATCH = 134
    NRF54L_KMU_INVALID_SLOT = 135
    NRF54L_KMU_NULL_POINTER = 136
    NRF54L_KMU_DEST_MISALIGNED = 137
    NRF54L_KMU_NOT_INITIALIZED = 138
    NRF54L_KMU_JSON_TO_SRC = 139

    # PowerWriter X1 error codes (1001..1073).
    SDCARD_INIT = 1001
    FILE_TYPE = 1002
    BURN_INFO = 1003
    BURN_INFO_CRC = 1004
    RTC = 1005
    CALC_HASH = 1006
    BENCHMARK_FAILED = 1007
    NO_RSP_RIGHT_NOW = 1008
    SUPER_SN_FILE_WRITE = 1009
    SUPER_SN_FILE_READ = 1010
    SUPER_SN_FILE_DATA_CRC = 1011
    SUPER_SN_FILE_VERIFY = 1012
    HISTORY_BURN_FILE_CRC = 1013
    SAVE_BURN_FILE = 1014
    NO_BURN_FILE = 1015
    READ_BURN_FILE = 1016
    OFFLINE_PKG_CORRUPTED = 1017
    CREATE_PKG_FILE = 1018
    OPEN_PKG_FILE = 1019
    READ_PKG_FILE = 1020
    WRITE_PKG_FILE = 1021
    CLOSE_PKG_FILE = 1022
    CREATE_SUPER_SN_FILE = 1023
    FLASH_ITEM_CRC = 1024
    GET_BURN_SN_AND_TIMES = 1025
    SAVE_BURN_SN_AND_TIMES = 1026
    SAVE_SUPER_SN_INFO = 1027
    WRITE_DATE_TIME = 1028
    DEVICE_CHANNEL_ERROR = 1029
    DEVICE_CHANNEL_AUTH_ERROR = 1030
    DEVICE_CHANNEL_AUTH_LIMIT = 1031
    CHECK_CHIP_ID_BY_IIC = 1032
    UID_CACHE_FILE_WRITE = 1033
    UID_CACHE_FILE_READ = 1034
    UID_CACHE_FILE_ID_ITEM_CRC32 = 1035
    UID_CACHE_FILE_HEADER_CRC32 = 1036
    UID_CACHE_FILE_CORRUPTED = 1037
    BURN_COUNT_FILE_WRITE = 1038
    BURN_COUNT_FILE_READ = 1039
    BURN_COUNT_FILE_DATA_CRC = 1040
    BURN_COUNT_FILE_VERIFY = 1041
    CREATE_BURN_COUNT_FILE = 1042
    REPORT_FILE_WRITE = 1043
    REPORT_FILE_DATA = 1044
    OPEN_REPORT_FILE = 1045
    READ_REPORT_FILE = 1046
    REPORT_FILE_HEADER_CRC32 = 1047
    REPORT_FILE_PRJ_MD5 = 1048
    PRODUCTION_REPORT_DISABLE = 1049
    FLASH_ADDR_OUT_OF_BOUND = 1050
    HW_NOT_SUPPORTED_QUAD_MODE = 1051
    NOR_FLASH_WRITE_SR = 1052
    PKG_FILE_FOUND = 1053
    WRITE_BARCODE_DATA = 1054
    AC32_W_OTP_KEY = 1055
    AC32_AUTH = 1056
    AC32_UNLOCK = 1057
    AC32_HSM_START = 1058
    AC32_HSM_INSTALL = 1059
    AC32_HSM_FW_WRITE = 1060
    AC32_SET_LIFE_CYCLE = 1061
    AC32_HSM_ALGO_TYPE = 1062
    AC32_HSM_SEC_VERIFY_FW = 1063
    AC32_HSM_INSTALL_UPGRADE_FW = 1064
    AC32_HSM_SEC_BOOT_CONFIG = 1065
    AC32_HSM_SECURE_DEBUG = 1066
    AC32_HSM_REMOVE_KEY = 1067
    AC32_HSM_ADD_KEY = 1068
    UID_FILE_WRITE = 1069
    UID_FILE_READ = 1070
    UID_FILE_DATA = 1071
    OPEN_UID_FILE = 1072
    CHECK_FIRMWARE_VERSION_BY_IIC = 1073

    # PC software error and information codes (2001..2016).
    NOT_SUPPORT_ABC = 2001
    INFO_NEED_SWITCH_ABC = 2002
    NO_NEED_SWITCH_ABC = 2003
    INFO_CURRENT_FIRMWARE_A = 2004
    INFO_CURRENT_FIRMWARE_B = 2005
    INFO_CURRENT_FIRMWARE_C = 2006
    INFO_CURRENT_FIRMWARE_STAND = 2007
    INFO_PROGRAM_FAILED_FMT = 2008
    INFO_READ_FAILED_FMT = 2009
    INFO_VERIFY_FAILED_FMT = 2010
    INFO_BLANK_FAILED_FMT = 2011
    OB_MISMATCH = 2012
    INFO_CURRENT_FIRMWARE_D = 2013
    INFO_CURRENT_FIRMWARE_E = 2014
    INFO_CURRENT_FIRMWARE_F = 2015
    INFO_CURRENT_FIRMWARE_G = 2016

    # AT-layer and extension errors (3000..3016).
    AT_UART_DISABLE = 3000
    FACTORY_TEST_FAILED = 3001
    INITIAL_FAILED = 3002
    FW_EXCEEDED = 3003
    I2C_INVALID_PARAMETER = 3004
    I2C_ADDRESS_NACK = 3005
    I2C_ACCESS_NACK = 3006
    I2C_DATA_NACK = 3007
    I2C_BUS_ERROR = 3008
    I2C_ARBITRATION_LOST = 3009
    I2C_NOT_SUPPORTED = 3010
    TARGET_CHECKSUM_INVALID_PARAMETER = 3011
    TARGET_CHECKSUM_NOT_SUPPORTED = 3012
    TARGET_CHECKSUM_FAILED = 3013
    TARGET_ACTION_INVALID_PARAMETER = 3014
    TARGET_ACTION_NOT_SUPPORTED = 3015
    TARGET_ACTION_FAILED = 3016

    # Terminal error codes (0xFFFB..0xFFFF).
    STORAGE_LESS = 65531
    DEVICE_LOCKED = 65532
    TARGET_NOT_SUPPORT = 65533
    SUCCESS = 65534
    UNKNOWN = 65535


# Human-readable descriptions for common errors. These are user-facing strings.
ERROR_MESSAGES = {
    ATError.NONE: "No error",
    ATError.CRC: "Data CRC check failed",
    ATError.TYPE: "Product type mismatch",
    ATError.BUSY: "Device busy",
    ATError.USED: "Device is in use",
    ATError.PRIVATE_HD: "PRIVATE_HD",
    ATError.WRITER_CONFIG: "Configuration error",
    ATError.PRIVATE_ALG: "PRIVATE_ALG",
    ATError.TARGET_OB: "Target chip OptionByte configuration error",
    ATError.TARGET_CONNECT: "Target chip not connected",
    ATError.TARGET_ERASE: "Target chip erase failed",
    ATError.TARGET_WRITE: "Target chip write failed",
    ATError.TARGET_READ: "Target chip read failed",
    ATError.TIMEOUT: "Timed out waiting for device response",
    ATError.EXT_FLASH_INIT: "External flash initialization failed",
    ATError.EXT_FLASH_ERASE: "External flash erase failed",
    ATError.EXT_FLASH_WRITE: "External flash write failed",
    ATError.EXT_FLASH_VERIFY: "External flash verify failed",
    ATError.EXT_FLASH_READ: "External flash read failed",
    ATError.PACKET_SIZE: "Invalid packet length",
    ATError.CHIP_TYPE: "Invalid target chip type",
    ATError.READ_CHIP_ID: "Failed to read target chip ID",
    ATError.UPDATE: "The writer update firmware failed",
    ATError.RDP: "Target chip read protection is enabled",
    ATError.WFLASH_DATA: "Failed to write Flash data",
    ATError.WRITE_OB: "Failed to write OptionByte",
    ATError.WRITE_SN: "Writer SN is invalid or mismatched",
    ATError.WRITE_UID: "Target write matrix license failed",
    ATError.WRITE_UKEY: "Target write IKey license failed",
    ATError.GET_UID: "The project matrix license version error",
    ATError.GET_UKEY: "The IKey failed to request a signature",
    ATError.WRITE_TIMES: "Offline programming count exhausted",
    ATError.OFFLINE_VER: "Invalid offline project version",
    ATError.OFFLINE_OEM: "Invalid offline project OEM",
    ATError.OFFLINE_MAGIC: "Invalid offline project Magic tag",
    ATError.OFFLINE_DATA: "Offline project data is corrupted",
    ATError.OFFLINE_DISABLE: "Offline project is disabled",
    ATError.SIZE: "Invalid data length",
    ATError.PORT: "Communication port error",
    ATError.PACKET: "Communication packet error",
    ATError.NEED_DISCONNECT: "Disconnect the online connection first",
    ATError.COM_SEND: "Serial port send failed",
    ATError.COM_RECV: "Timed out waiting for serial port response",
    ATError.CMD: "Unsupported command or invalid response type",
    ATError.NULL_VALUE: "Parameter is empty",
    ATError.ALGO: "Invalid target Flash algorithm configuration",
    ATError.KEY: "Authentication password is incorrect",
    ATError.RUN_ENV: "Disconnect the device and power-cycle it to complete the upgrade",
    ATError.ICWKEY_CONNECT: "IKey device is not connected",
    ATError.VOLTAGE_OUTPUT: "Abnormal voltage (power supply fault)",
    ATError.WARN_DEBUGGER_CONNECT: "Debugger connected",
    ATError.WARN_WIRELESS_ONLINE: "The wireless is connecting",
    ATError.PRIVATE_1: "PRIVATE_1",
    ATError.PRIVATE_2: "PRIVATE_2",
    ATError.PRIVATE_3: "PRIVATE_3",
    ATError.PRIVATE_4: "PRIVATE_4",
    ATError.PRIVATE_5: "PRIVATE_5",
    ATError.PKG_SN_LIMIT: "Writer SN is limited",
    ATError.PKG_UID_LIMIT: "Target unique ID is limited",
    ATError.PKG_VERSION: "The project version is too low",
    ATError.PRIVATE_6: "PRIVATE_6",
    ATError.NON_MASS_PDC: "Target FT(CP) validation fails",
    ATError.KPROM_CONFIG: "Target password error (such as KPROM)",
    ATError.SPI_FLASH: "Target SPI flash not connected (such as NUVOTON)",
    ATError.ABNORMAL_ACCESS_DETECTED: "Target abnormal access detected",
    ATError.UPDATE_KPROM: "Target write KPROM failed",
    ATError.UPDATE_XOM: "Target write XOM failed",
    ATError.UPDATE_SECURE_SETTING: "Target write secure setting failed",
    ATError.UPDATE_MTP: "Target write MTP failed",
    ATError.FUS_NOT_RUNNING: "The FUS not running",
    ATError.STACK_NOT_RUNNING: "The stack not running",
    ATError.UPGRADE_FUS: "FUS upgrade error",
    ATError.UPGRADE_STACK: "Stack upgrade error",
    ATError.FUS_STATE_IMAGE_NONE: "FUS state image not found",
    ATError.FUS_STATE_IMAGE_CORRUPT: "FUS state image corrupt",
    ATError.FUS_STATE_IMAGE_NOT_AUTHENTIC: "FUS state image not authentic",
    ATError.FUS_STATE_IMAGE_NOT_ENOUGH_SPACE: "FUS state image not enough space",
    ATError.FUS_STATE_USRABORT: "FUS state user abort",
    ATError.FUS_STATE_ERSERROR: "FUS state erase error",
    ATError.FUS_STATE_WRTERROR: "FUS state write error",
    ATError.FUS_AUTH_TAG_ST_NOTFOUND: "FUS authorization tag was not found",
    ATError.AUTH_TAG_CUST_NOTFOUND: "FUS custom authorization tag was not found",
    ATError.AUTH_KEY_LOCKED: "FUS authorization key locked",
    ATError.FUS_UFB_CORRUPT: "FUS UFB corrupt",
    ATError.FUS_STATE_OTHER_ERROR: "FUS state other error",
    ATError.STACK_TYPE_ERROR: "Stack type error",
    ATError.PRIVATE_SOF: "PRIVATE_SOF",
    ATError.VENDOR_SIGN_CRASH: "The vendor signature data is corrupted",
    ATError.VENDOR_NO_SIGN: "The current target chip has no signature",
    ATError.FACTORY_TEST_DISABLE: "Factory test is not enabled",
    ATError.FACTORY_TEST_SRAM_FW_NONE: "Factory test has no SRAM firmware",
    ATError.FACTORY_TEST_FLASH_FW_NONE: "Factory test has no flash firmware",
    ATError.WRITE_SRAM: "Write SRAM failed",
    ATError.BAUDRATE: "Invalid AT baud rate",
    ATError.BROADCAST_DIR: "Invalid broadcast direction",
    ATError.BROADCAST_KEEP: "The AT frame must be retained before sending",
    ATError.SUPER_SN_INFO: "The super serial number configuration data is abnormal",
    ATError.NO_SN_ACTIVE_CNT: "The super serial number has no remaining data",
    ATError.WRITE_SUPER_SN: "Failed to write the super serial number",
    ATError.KEY_DIGEST: "The firmware loader digest does not match",
    ATError.LOAD_DFU: "Load DFU failed",
    ATError.UPDATE_MODEM: "Update firmware (modem) failed",
    ATError.VERIFY: "Verify failed",
    ATError.TARGET_RESET: "Reset target chip failed",
    ATError.FT_CONFIG: "Factory test configuration error",
    ATError.FT_SYNC_DATA: "Factory test data synchronization failed",
    ATError.FT_TIME_OUT: "Factory test timed out",
    ATError.FT_FAILED: "Factory test failed",
    ATError.TA_EBL_WRITE: "Target chip failed to handle the bootloader",
    ATError.STM32_GET_DIR: "STM32 failed to get the rss-lib descriptor",
    ATError.WRITE_PROV_DATA_2_SRAM: "STM32 failed to write provisioned data to SRAM",
    ATError.WRITE_CORE_REG: "STM32 failed to write the core register group",
    ATError.STM32_DA_PROVISION: "STM32 DA configuration failed",
    ATError.STM32_PRODUCT_STATE: "STM32 protection state configuration error",
    ATError.STM32_DA_START: "STM32 failed to start the DA authentication sequence",
    ATError.STM32_DA_FAIL: "STM32 DA authentication failed",
    ATError.LOCKED: "Target chip protection is enabled and cannot be removed",
    ATError.EMPTY_CHIP: "Target chip is not empty",
    ATError.PROJECT_UPLOAD_DISABLED: "Project file upload (readback) is disabled",
    ATError.PROJECT_NO_FIRMWARE_HASH_INFO: "Project file has no firmware hash information (legacy project)",
    ATError.PROJECT_FIRMWARE_HASH_CRASHED: "Project firmware hash is corrupted or inconsistent with the file",
    ATError.STM32_W_OEM_KEY: "STM32 write OEMKey error",
    ATError.STM32_C_OEM_KEY: "STM32 clear OEM_LOCK error",
    ATError.STM32_GET_OEM_KEY_CFG: "STM32 fetch OEMKey data error",
    ATError.STM32_NEED_UNLOCK_CFG: "STM32 unlock data needs to be configured",
    ATError.STM32_OEM1K_UNLOCK_RDP1: "OEM1KEY failed to unlock RDP Level 1",
    ATError.STM32_OEM2K_UNLOCK_RDP1: "OEM2KEY failed to unlock RDP Level 1",
    ATError.STM32_UNLOCK_RDP2: "STM32 failed to unlock RDP Level 2",
    ATError.STM32_UNLOCK_RDP2_WBS: "STM32 failed to unlock RDP Level 2 (wBS path)",
    ATError.NRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL: "nRF54H20 plugin board information configuration registers or SoC ZIP data is null",
    ATError.NRF54L_KMU_WRITE: "nRF54L KMU write failed",
    ATError.NRF54L_KMU_READ: "nRF54L KMU read failed",
    ATError.NRF54L_KMU_TIMEOUT: "nRF54L KMU timeout",
    ATError.NRF54L_KMU_SLOT_OCCUPIED: "nRF54L KMU slot is occupied and cannot be burned",
    ATError.NRF54L_KMU_METADATA_MISMATCH: "nRF54L KMU metadata mismatch",
    ATError.NRF54L_KMU_INVALID_SLOT: "nRF54L KMU invalid slot",
    ATError.NRF54L_KMU_NULL_POINTER: "nRF54L KMU null pointer error",
    ATError.NRF54L_KMU_DEST_MISALIGNED: "nRF54L KMU destination address is misaligned",
    ATError.NRF54L_KMU_NOT_INITIALIZED: "nRF54L KMU not initialized",
    ATError.NRF54L_KMU_JSON_TO_SRC: "nRF54L KMU JSON to SRC conversion failed",
    ATError.SDCARD_INIT: "SD card initialization failed",
    ATError.FILE_TYPE: "The selected file type is incorrect",
    ATError.BURN_INFO: "The selected file information is incorrect",
    ATError.BURN_INFO_CRC: "The file All_crc is incorrect",
    ATError.RTC: "Init RTC failed",
    ATError.CALC_HASH: "Computing hash failed",
    ATError.BENCHMARK_FAILED: "Benchmark failed",
    ATError.NO_RSP_RIGHT_NOW: "No response right now",
    ATError.SUPER_SN_FILE_WRITE: "Super SN file write failed",
    ATError.SUPER_SN_FILE_READ: "Super SN file read failed",
    ATError.SUPER_SN_FILE_DATA_CRC: "Super SN file data CRC check failed",
    ATError.SUPER_SN_FILE_VERIFY: "Super SN file verify failed",
    ATError.HISTORY_BURN_FILE_CRC: "History burn file CRC check failed",
    ATError.SAVE_BURN_FILE: "Failed to save burn file",
    ATError.NO_BURN_FILE: "No burn file found",
    ATError.READ_BURN_FILE: "Failed to read burn file",
    ATError.OFFLINE_PKG_CORRUPTED: "Offline project package is corrupted",
    ATError.CREATE_PKG_FILE: "Failed to create pkg file",
    ATError.OPEN_PKG_FILE: "Failed to open pkg file",
    ATError.READ_PKG_FILE: "Failed to read pkg file",
    ATError.WRITE_PKG_FILE: "Failed to write pkg file",
    ATError.CLOSE_PKG_FILE: "Failed to close pkg file",
    ATError.CREATE_SUPER_SN_FILE: "Failed to create Super SN file",
    ATError.FLASH_ITEM_CRC: "Flash item CRC verification failed",
    ATError.GET_BURN_SN_AND_TIMES: "Failed to get SN and burn times from the record",
    ATError.SAVE_BURN_SN_AND_TIMES: "Failed to save SN and burn times",
    ATError.SAVE_SUPER_SN_INFO: "Failed to save Super SN information",
    ATError.WRITE_DATE_TIME: "Failed to write date time",
    ATError.DEVICE_CHANNEL_ERROR: "Device channel error",
    ATError.DEVICE_CHANNEL_AUTH_ERROR: "Device channel authentication error",
    ATError.DEVICE_CHANNEL_AUTH_LIMIT: "Device channel authentication limit reached",
    ATError.CHECK_CHIP_ID_BY_IIC: "Failed to check chip ID by IIC",
    ATError.UID_CACHE_FILE_WRITE: "UID cache file write failed",
    ATError.UID_CACHE_FILE_READ: "UID cache file read failed",
    ATError.UID_CACHE_FILE_ID_ITEM_CRC32: "UID cache file item CRC32 error",
    ATError.UID_CACHE_FILE_HEADER_CRC32: "UID cache file header CRC32 error",
    ATError.UID_CACHE_FILE_CORRUPTED: "UID cache file is corrupted",
    ATError.BURN_COUNT_FILE_WRITE: "BurnCount file write failed",
    ATError.BURN_COUNT_FILE_READ: "BurnCount file read failed",
    ATError.BURN_COUNT_FILE_DATA_CRC: "BurnCount file data CRC error",
    ATError.BURN_COUNT_FILE_VERIFY: "BurnCount file verify failed",
    ATError.CREATE_BURN_COUNT_FILE: "Failed to create BurnCount file",
    ATError.REPORT_FILE_WRITE: "Failed to write report file",
    ATError.REPORT_FILE_DATA: "Report file data error",
    ATError.OPEN_REPORT_FILE: "Failed to open report file",
    ATError.READ_REPORT_FILE: "Failed to read report file",
    ATError.REPORT_FILE_HEADER_CRC32: "Report file header CRC32 error",
    ATError.REPORT_FILE_PRJ_MD5: "Report file header project MD5 error",
    ATError.PRODUCTION_REPORT_DISABLE: "Production report is disabled (no report file)",
    ATError.FLASH_ADDR_OUT_OF_BOUND: "Flash address out of range",
    ATError.HW_NOT_SUPPORTED_QUAD_MODE: "Hardware does not support Quad mode",
    ATError.NOR_FLASH_WRITE_SR: "Writing NOR flash security registers failed",
    ATError.PKG_FILE_FOUND: "Failed to locate pkg file",
    ATError.WRITE_BARCODE_DATA: "Failed to write barcode data",
    ATError.AC32_W_OTP_KEY: "OTP key write failed",
    ATError.AC32_AUTH: "Authentication failed",
    ATError.AC32_UNLOCK: "Unlock failed",
    ATError.AC32_HSM_START: "HSM start state failed",
    ATError.AC32_HSM_INSTALL: "HSM installation failed",
    ATError.AC32_HSM_FW_WRITE: "HSM firmware write failed",
    ATError.AC32_SET_LIFE_CYCLE: "Set life cycle failed",
    ATError.AC32_HSM_ALGO_TYPE: "Set algorithm type configuration failed",
    ATError.AC32_HSM_SEC_VERIFY_FW: "Secure boot verify HSM firmware configuration failed",
    ATError.AC32_HSM_INSTALL_UPGRADE_FW: "Firmware verify and decrypt configuration failed",
    ATError.AC32_HSM_SEC_BOOT_CONFIG: "Secure boot parameter configuration failed",
    ATError.AC32_HSM_SECURE_DEBUG: "Secure debug configuration failed",
    ATError.AC32_HSM_REMOVE_KEY: "Remove key failed",
    ATError.AC32_HSM_ADD_KEY: "Add key failed",
    ATError.UID_FILE_WRITE: "UID file write failed",
    ATError.UID_FILE_READ: "UID file read failed",
    ATError.UID_FILE_DATA: "UID file data is corrupted",
    ATError.OPEN_UID_FILE: "Failed to open UID file",
    ATError.CHECK_FIRMWARE_VERSION_BY_IIC: "Failed to check firmware version by IIC",
    ATError.NOT_SUPPORT_ABC: "The current device does not support partition firmware mode",
    ATError.INFO_NEED_SWITCH_ABC: "The current device firmware does not support the current target; switch firmware type",
    ATError.NO_NEED_SWITCH_ABC: "The current mode already matches and cannot be switched again",
    ATError.INFO_CURRENT_FIRMWARE_A: "Current device firmware type: A",
    ATError.INFO_CURRENT_FIRMWARE_B: "Current device firmware type: B",
    ATError.INFO_CURRENT_FIRMWARE_C: "Current device firmware type: C",
    ATError.INFO_CURRENT_FIRMWARE_STAND: "Current device firmware type: Universal",
    ATError.INFO_PROGRAM_FAILED_FMT: "Programming failed near address (formatted detail)",
    ATError.INFO_READ_FAILED_FMT: "Read failed near address (formatted detail)",
    ATError.INFO_VERIFY_FAILED_FMT: "Verify failed near address",
    ATError.INFO_BLANK_FAILED_FMT: "Blank check failed near address",
    ATError.OB_MISMATCH: "Target option byte mismatch",
    ATError.INFO_CURRENT_FIRMWARE_D: "Current device firmware type: D",
    ATError.INFO_CURRENT_FIRMWARE_E: "Current device firmware type: E",
    ATError.INFO_CURRENT_FIRMWARE_F: "Current device firmware type: F",
    ATError.INFO_CURRENT_FIRMWARE_G: "Current device firmware type: G",
    ATError.AT_UART_DISABLE: "AT UART feature is not enabled",
    ATError.FACTORY_TEST_FAILED: "Factory test failed",
    ATError.INITIAL_FAILED: "AT command initialization failed",
    ATError.FW_EXCEEDED: "Firmware count exceeds the limit",
    ATError.I2C_INVALID_PARAMETER: "Invalid I2C transfer parameter",
    ATError.I2C_ADDRESS_NACK: "I2C slave address was not acknowledged (NACK)",
    ATError.I2C_ACCESS_NACK: "I2C access address was not acknowledged (NACK)",
    ATError.I2C_DATA_NACK: "I2C write data was not acknowledged (NACK)",
    ATError.I2C_BUS_ERROR: "I2C bus error",
    ATError.I2C_ARBITRATION_LOST: "I2C arbitration lost",
    ATError.I2C_NOT_SUPPORTED: "I2C pass-through is not supported by this device/firmware or the requested mode/clock is unsupported",
    ATError.TARGET_CHECKSUM_INVALID_PARAMETER: "Invalid target checksum request parameter",
    ATError.TARGET_CHECKSUM_NOT_SUPPORTED: "Target checksum reading is not supported by this device/firmware",
    ATError.TARGET_CHECKSUM_FAILED: "Target checksum reading or calculation failed",
    ATError.TARGET_ACTION_INVALID_PARAMETER: "Invalid target action request parameter",
    ATError.TARGET_ACTION_NOT_SUPPORTED: "Target action command is not supported by this device/firmware or the requested mode/bus is unsupported",
    ATError.TARGET_ACTION_FAILED: "Target action execution failed",
    ATError.STORAGE_LESS: "Insufficient storage space",
    ATError.DEVICE_LOCKED: "Device is locked",
    ATError.TARGET_NOT_SUPPORT: "Target chip is not supported by the current firmware",
    ATError.SUCCESS: "Operation succeeded",
    ATError.UNKNOWN: "Unknown error",
}


# Canonical C enum names from powerwriter_at_error.h (for CLI/UI display).
ERROR_HEADER_NAMES = {
    ATError.NONE: "ATErrorNone",
    ATError.CRC: "ATErrorCRC",
    ATError.TYPE: "ATErrorType",
    ATError.BUSY: "ATErrorBusy",
    ATError.USED: "ATErrorUsed",
    ATError.PRIVATE_HD: "_ATErrorPrivate_HD",
    ATError.WRITER_CONFIG: "ATErrorWriterConfig",
    ATError.PRIVATE_ALG: "_ATErrorPrivate_ALG",
    ATError.TARGET_OB: "ATErrorTargetOB",
    ATError.TARGET_CONNECT: "ATErrorTargetConnect",
    ATError.TARGET_ERASE: "ATErrorTargetErase",
    ATError.TARGET_WRITE: "ATErrorTargetWrite",
    ATError.TARGET_READ: "ATErrorTargetRead",
    ATError.TIMEOUT: "ATErrorTimeout",
    ATError.EXT_FLASH_INIT: "ATErrorExtFlashInit",
    ATError.EXT_FLASH_ERASE: "ATErrorExtFlashErase",
    ATError.EXT_FLASH_WRITE: "ATErrorExtFlashWrite",
    ATError.EXT_FLASH_VERIFY: "ATErrorExtFlashVerify",
    ATError.EXT_FLASH_READ: "ATErrorExtFlashRead",
    ATError.PACKET_SIZE: "ATErrorPacketSize",
    ATError.CHIP_TYPE: "ATErrorChipType",
    ATError.READ_CHIP_ID: "ATErrorReadChipID",
    ATError.UPDATE: "ATErrorUpdate",
    ATError.RDP: "ATErrorRDP",
    ATError.WFLASH_DATA: "ATErrorWFlashData",
    ATError.WRITE_OB: "ATErrorWriteOB",
    ATError.WRITE_SN: "ATErrorWriteSN",
    ATError.WRITE_UID: "ATErrorWriteUID",
    ATError.WRITE_UKEY: "ATErrorWriteUKEY",
    ATError.GET_UID: "ATErrorGetUID",
    ATError.GET_UKEY: "ATErrorGetUKEY",
    ATError.WRITE_TIMES: "ATErrorWriteTimes",
    ATError.OFFLINE_VER: "ATErrorOfflineVer",
    ATError.OFFLINE_OEM: "ATErrorOfflineOem",
    ATError.OFFLINE_MAGIC: "ATErrorOfflineMagic",
    ATError.OFFLINE_DATA: "ATErrorOfflineData",
    ATError.OFFLINE_DISABLE: "ATErrorOfflineDisable",
    ATError.SIZE: "ATErrorSize",
    ATError.PORT: "ATErrorPort",
    ATError.PACKET: "ATErrorPacket",
    ATError.NEED_DISCONNECT: "ATErrorNeedDisconnect",
    ATError.COM_SEND: "ATErrorComSend",
    ATError.COM_RECV: "ATErrorComRecv",
    ATError.CMD: "ATErrorCmd",
    ATError.NULL_VALUE: "ATErrorNullValue",
    ATError.ALGO: "ATErrorAlgo",
    ATError.KEY: "ATErrorKey",
    ATError.RUN_ENV: "ATErrorRunEnv",
    ATError.ICWKEY_CONNECT: "ATErrorICWKeyConnect",
    ATError.VOLTAGE_OUTPUT: "ATErrorVoltageOutput",
    ATError.WARN_DEBUGGER_CONNECT: "ATWarnDebuggerConnect",
    ATError.WARN_WIRELESS_ONLINE: "ATWarnWirelessOnline",
    ATError.PRIVATE_1: "_ATErrorPrivate_1",
    ATError.PRIVATE_2: "_ATErrorPrivate_2",
    ATError.PRIVATE_3: "_ATErrorPrivate_3",
    ATError.PRIVATE_4: "_ATErrorPrivate_4",
    ATError.PRIVATE_5: "_ATErrorPrivate_5",
    ATError.PKG_SN_LIMIT: "ATErrorPkgSnLimit",
    ATError.PKG_UID_LIMIT: "ATErrorPkgUidLimit",
    ATError.PKG_VERSION: "ATErrorPkgVersion",
    ATError.PRIVATE_6: "_ATErrorPrivate_6",
    ATError.NON_MASS_PDC: "ATErrorNonMassPDC",
    ATError.KPROM_CONFIG: "ATErrorKPROMConfig",
    ATError.SPI_FLASH: "ATErrorSPIFlash",
    ATError.ABNORMAL_ACCESS_DETECTED: "ATErrorAbnormalAccessDetected",
    ATError.UPDATE_KPROM: "ATErrorUpdateKPROM",
    ATError.UPDATE_XOM: "ATErrorUpdateXOM",
    ATError.UPDATE_SECURE_SETTING: "ATErrorUpdateSecureSetting",
    ATError.UPDATE_MTP: "ATErrorUpdateMTP",
    ATError.FUS_NOT_RUNNING: "ATErrorFUS_NOT_Running",
    ATError.STACK_NOT_RUNNING: "ATErrorStack_NOT_Running",
    ATError.UPGRADE_FUS: "ATErrorUpgradeFUS",
    ATError.UPGRADE_STACK: "ATErrorUpgradeStack",
    ATError.FUS_STATE_IMAGE_NONE: "ATErrorFUS_STATE_IMAGE_NONE",
    ATError.FUS_STATE_IMAGE_CORRUPT: "ATErrorFUS_STATE_IMAGE_CORRUPT",
    ATError.FUS_STATE_IMAGE_NOT_AUTHENTIC: "ATErrorFUS_STATE_IMAGE_NOT_AUTHENTIC",
    ATError.FUS_STATE_IMAGE_NOT_ENOUGH_SPACE: "ATErrorFUS_STATE_IMAGE_NOT_ENOUGH_SPACE",
    ATError.FUS_STATE_USRABORT: "ATErrorFUS_STATE_USRABORT",
    ATError.FUS_STATE_ERSERROR: "ATErrorFUS_STATE_ERSERROR",
    ATError.FUS_STATE_WRTERROR: "ATErrorFUS_STATE_WRTERROR",
    ATError.FUS_AUTH_TAG_ST_NOTFOUND: "ATErrorFUS_AUTH_TAG_ST_NOTFOUND",
    ATError.AUTH_TAG_CUST_NOTFOUND: "ATErrorAUTH_TAG_CUST_NOTFOUND",
    ATError.AUTH_KEY_LOCKED: "ATErrorAUTH_KEY_LOCKED",
    ATError.FUS_UFB_CORRUPT: "ATErrorFUS_UFB_CORRUPT",
    ATError.FUS_STATE_OTHER_ERROR: "ATErrorFUS_STATE_OTHER_ERROR",
    ATError.STACK_TYPE_ERROR: "ATErrorStackTypeError",
    ATError.PRIVATE_SOF: "_ATErrorPrivate_SOF",
    ATError.VENDOR_SIGN_CRASH: "ATErrorVendorSignCrash",
    ATError.VENDOR_NO_SIGN: "ATErrorVendorNoSign",
    ATError.FACTORY_TEST_DISABLE: "ATErrorFactoryTestDisable",
    ATError.FACTORY_TEST_SRAM_FW_NONE: "ATErrorFactoryTestSRAMFWNone",
    ATError.FACTORY_TEST_FLASH_FW_NONE: "ATErrorFactoryTestFlashFWNone",
    ATError.WRITE_SRAM: "ATErrorWriteSRAM",
    ATError.BAUDRATE: "ATErrorBaudrate",
    ATError.BROADCAST_DIR: "ATErrorBroadcastDir",
    ATError.BROADCAST_KEEP: "ATErrorBroadcastKeep",
    ATError.SUPER_SN_INFO: "ATErrorSuperSnInfo",
    ATError.NO_SN_ACTIVE_CNT: "ATErrorNoSnActiveCnt",
    ATError.WRITE_SUPER_SN: "ATErrorWriteSuperSn",
    ATError.KEY_DIGEST: "ATErrorKeyDigest",
    ATError.LOAD_DFU: "ATErrorLoadDFU",
    ATError.UPDATE_MODEM: "ATErrorUpdateModem",
    ATError.VERIFY: "ATErrorVerify",
    ATError.TARGET_RESET: "ATErrorTargetReset",
    ATError.FT_CONFIG: "ATErrorFTConfig",
    ATError.FT_SYNC_DATA: "ATErrorFTSyncData",
    ATError.FT_TIME_OUT: "ATErrorFTTimeOut",
    ATError.FT_FAILED: "ATErrorFTFailed",
    ATError.TA_EBL_WRITE: "ATErrorTAEblWrite",
    ATError.STM32_GET_DIR: "ATErrorSTM32_GetDir",
    ATError.WRITE_PROV_DATA_2_SRAM: "ATErrorWriteProvData2Sram",
    ATError.WRITE_CORE_REG: "ATErrorWriteCoreReg",
    ATError.STM32_DA_PROVISION: "ATErrorSTM32_DAProvision",
    ATError.STM32_PRODUCT_STATE: "ATErrorSTM32_ProductState",
    ATError.STM32_DA_START: "ATErrorSTM32_DAStart",
    ATError.STM32_DA_FAIL: "ATErrorSTM32_DAFail",
    ATError.LOCKED: "ATErrorLocked",
    ATError.EMPTY_CHIP: "ATErrorEmptyChip",
    ATError.PROJECT_UPLOAD_DISABLED: "ATErrorProjectUploadDisabled",
    ATError.PROJECT_NO_FIRMWARE_HASH_INFO: "ATErrorProjectNoFirmwareHashInfo",
    ATError.PROJECT_FIRMWARE_HASH_CRASHED: "ATErrorProjectFirmwareHashCrashed",
    ATError.STM32_W_OEM_KEY: "ATErrorSTM32_W_OEM_KEY",
    ATError.STM32_C_OEM_KEY: "ATErrorSTM32_C_OEM_KEY",
    ATError.STM32_GET_OEM_KEY_CFG: "ATErrorSTM32_GetOEMKeyCfg",
    ATError.STM32_NEED_UNLOCK_CFG: "ATErrorSTM32_NeedUnlockCfg",
    ATError.STM32_OEM1K_UNLOCK_RDP1: "ATErrorSTM32_OEM1K_UNLOCK_RDP1",
    ATError.STM32_OEM2K_UNLOCK_RDP1: "ATErrorSTM32_OEM2K_UNLOCK_RDP1",
    ATError.STM32_UNLOCK_RDP2: "ATErrorSTM32_UNLOCK_RDP2",
    ATError.STM32_UNLOCK_RDP2_WBS: "ATErrorSTM32_UNLOCK_RDP2wBS",
    ATError.NRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL: "ATErrorNRF_SOC_BOARD_INFORMATION_CONFIG_REGISTERS_IS_NULL",
    ATError.NRF54L_KMU_WRITE: "ATErrorNRF54L_KMU_WRITE",
    ATError.NRF54L_KMU_READ: "ATErrorNRF54L_KMU_READ",
    ATError.NRF54L_KMU_TIMEOUT: "ATErrorNRF54L_KMU_TIMEOUT",
    ATError.NRF54L_KMU_SLOT_OCCUPIED: "ATErrorNRF54L_KMU_SLOT_OCCUPIED",
    ATError.NRF54L_KMU_METADATA_MISMATCH: "ATErrorNRF54L_KMU_METADATA_MISMATCH",
    ATError.NRF54L_KMU_INVALID_SLOT: "ATErrorNRF54L_KMU_INVALID_SLOT",
    ATError.NRF54L_KMU_NULL_POINTER: "ATErrorNRF54L_KMU_NULL_POINTER",
    ATError.NRF54L_KMU_DEST_MISALIGNED: "ATErrorNRF54L_KMU_DEST_MISALIGNED",
    ATError.NRF54L_KMU_NOT_INITIALIZED: "ATErrorNRF54L_KMU_NOT_INITIALIZED",
    ATError.NRF54L_KMU_JSON_TO_SRC: "ATErrorNRF54L_KMU_JSON_TO_SRC",
    ATError.SDCARD_INIT: "ATErrorSDcardInit",
    ATError.FILE_TYPE: "ATErrorFileType",
    ATError.BURN_INFO: "ATErrorBurnInfo",
    ATError.BURN_INFO_CRC: "ATErrorBurnInfoCrc",
    ATError.RTC: "ATErrorRTC",
    ATError.CALC_HASH: "ATErrorCalcHash",
    ATError.BENCHMARK_FAILED: "ATErrorBenchmarkFailed",
    ATError.NO_RSP_RIGHT_NOW: "ATErrorNoRspRightNow",
    ATError.SUPER_SN_FILE_WRITE: "ATErrorSuperSnFileWrite",
    ATError.SUPER_SN_FILE_READ: "ATErrorSuperSnFileRead",
    ATError.SUPER_SN_FILE_DATA_CRC: "ATErrorSuperSnFileDataCrc",
    ATError.SUPER_SN_FILE_VERIFY: "ATErrorSuperSnFileVerify",
    ATError.HISTORY_BURN_FILE_CRC: "ATErrorHistoryBurnFileCRC",
    ATError.SAVE_BURN_FILE: "ATErrorSaveBurnFile",
    ATError.NO_BURN_FILE: "ATErrorNoBurnFile",
    ATError.READ_BURN_FILE: "ATErrorReadBurnFile",
    ATError.OFFLINE_PKG_CORRUPTED: "ATErrorOfflinePkgCorrupted",
    ATError.CREATE_PKG_FILE: "ATErrorCreatePkgFile",
    ATError.OPEN_PKG_FILE: "ATErrorOpenPkgFile",
    ATError.READ_PKG_FILE: "ATErrorReadPkgFile",
    ATError.WRITE_PKG_FILE: "ATErrorWritePkgFile",
    ATError.CLOSE_PKG_FILE: "ATErrorClosePkgFile",
    ATError.CREATE_SUPER_SN_FILE: "ATErrorCreateSuperSnFile",
    ATError.FLASH_ITEM_CRC: "ATErrorFlashItemCrc",
    ATError.GET_BURN_SN_AND_TIMES: "ATErrorGetBurnSnAndTimes",
    ATError.SAVE_BURN_SN_AND_TIMES: "ATErrorSaveBurnSnAndTimes",
    ATError.SAVE_SUPER_SN_INFO: "ATErrorSaveSuperSNInfo",
    ATError.WRITE_DATE_TIME: "ATErrorWriteDateTime",
    ATError.DEVICE_CHANNEL_ERROR: "ATErrorDeviceChannelError",
    ATError.DEVICE_CHANNEL_AUTH_ERROR: "ATErrorDeviceChannelAuthError",
    ATError.DEVICE_CHANNEL_AUTH_LIMIT: "ATErrorDeviceChannelAuthLimit",
    ATError.CHECK_CHIP_ID_BY_IIC: "ATErrorCheckChipIDByIIC",
    ATError.UID_CACHE_FILE_WRITE: "ATErrorUIDCacheFileWrite",
    ATError.UID_CACHE_FILE_READ: "ATErrorUIDCacheFileRead",
    ATError.UID_CACHE_FILE_ID_ITEM_CRC32: "ATErrorUIDCacheFileIDItemCrc32",
    ATError.UID_CACHE_FILE_HEADER_CRC32: "ATErrorUIDCacheFileHeaderCrc32",
    ATError.UID_CACHE_FILE_CORRUPTED: "ATErrorUIDCacheFileCorrupted",
    ATError.BURN_COUNT_FILE_WRITE: "ATErrorBurnCountFileWrite",
    ATError.BURN_COUNT_FILE_READ: "ATErrorBurnCountFileRead",
    ATError.BURN_COUNT_FILE_DATA_CRC: "ATErrorBurnCountFileDataCrc",
    ATError.BURN_COUNT_FILE_VERIFY: "ATErrorBurnCountFileVerify",
    ATError.CREATE_BURN_COUNT_FILE: "ATErrorCreateBurnCountFile",
    ATError.REPORT_FILE_WRITE: "ATErrorReportFileWrite",
    ATError.REPORT_FILE_DATA: "ATErrorReportFileData",
    ATError.OPEN_REPORT_FILE: "ATErrorOpenReportFile",
    ATError.READ_REPORT_FILE: "ATErrorReadReportFile",
    ATError.REPORT_FILE_HEADER_CRC32: "ATErrorReportFileHeaderCrc32",
    ATError.REPORT_FILE_PRJ_MD5: "ATErrorReportFilePrjMd5",
    ATError.PRODUCTION_REPORT_DISABLE: "ATErrorProductionReportDisable",
    ATError.FLASH_ADDR_OUT_OF_BOUND: "ATErrorFlashAddrOutOfBound",
    ATError.HW_NOT_SUPPORTED_QUAD_MODE: "ATErrorHWNotSupportedQuadMode",
    ATError.NOR_FLASH_WRITE_SR: "ATErrorNorFlashWriteSR",
    ATError.PKG_FILE_FOUND: "ATErrorPkgFileFound",
    ATError.WRITE_BARCODE_DATA: "ATErrorWriteBarcodeData",
    ATError.AC32_W_OTP_KEY: "ATErrorAC32_W_OTPKey",
    ATError.AC32_AUTH: "ATErrorAC32_Auth",
    ATError.AC32_UNLOCK: "ATErrorAC32_Unlock",
    ATError.AC32_HSM_START: "ATErrorAC32_HsmStart",
    ATError.AC32_HSM_INSTALL: "ATErrorAC32_HsmInstall",
    ATError.AC32_HSM_FW_WRITE: "ATErrorAC32_HsmFwWrite",
    ATError.AC32_SET_LIFE_CYCLE: "ATErrorAC32_SetLifeCycle",
    ATError.AC32_HSM_ALGO_TYPE: "ATErrorAC32_HsmAlgoType",
    ATError.AC32_HSM_SEC_VERIFY_FW: "ATErrorAC32_HsmSecVerifyFw",
    ATError.AC32_HSM_INSTALL_UPGRADE_FW: "ATErrorAC32_HsmInstallUpgradeFW",
    ATError.AC32_HSM_SEC_BOOT_CONFIG: "ATErrorAC32_HsmSecBootConfig",
    ATError.AC32_HSM_SECURE_DEBUG: "ATErrorAC32_HsmSecureDebug",
    ATError.AC32_HSM_REMOVE_KEY: "ATErrorAC32_HsmRemoveKey",
    ATError.AC32_HSM_ADD_KEY: "ATErrorAC32_HsmAddKey",
    ATError.UID_FILE_WRITE: "ATErrorUidFileWrite",
    ATError.UID_FILE_READ: "ATErrorUidFileRead",
    ATError.UID_FILE_DATA: "ATErrorUidFileData",
    ATError.OPEN_UID_FILE: "ATErrorOpenUidFile",
    ATError.CHECK_FIRMWARE_VERSION_BY_IIC: "ATErrorCheckFirmwareVersionByIIC",
    ATError.NOT_SUPPORT_ABC: "ATErrorNotSupportABC",
    ATError.INFO_NEED_SWITCH_ABC: "ATInfoNeedSwitchABC",
    ATError.NO_NEED_SWITCH_ABC: "ATErrorNoNeedSwitchABC",
    ATError.INFO_CURRENT_FIRMWARE_A: "ATInfoCurrentFirmwareA",
    ATError.INFO_CURRENT_FIRMWARE_B: "ATInfoCurrentFirmwareB",
    ATError.INFO_CURRENT_FIRMWARE_C: "ATInfoCurrentFirmwareC",
    ATError.INFO_CURRENT_FIRMWARE_STAND: "ATInfoCurrentFirmwareStand",
    ATError.INFO_PROGRAM_FAILED_FMT: "ATInfoProgramFailedFmt",
    ATError.INFO_READ_FAILED_FMT: "ATInfoReadFailedFmt",
    ATError.INFO_VERIFY_FAILED_FMT: "ATInfoVerifyFailedFmt",
    ATError.INFO_BLANK_FAILED_FMT: "ATInfoBlankFailedFmt",
    ATError.OB_MISMATCH: "ATErrorOBMismatch",
    ATError.INFO_CURRENT_FIRMWARE_D: "ATInfoCurrentFirmwareD",
    ATError.INFO_CURRENT_FIRMWARE_E: "ATInfoCurrentFirmwareE",
    ATError.INFO_CURRENT_FIRMWARE_F: "ATInfoCurrentFirmwareF",
    ATError.INFO_CURRENT_FIRMWARE_G: "ATInfoCurrentFirmwareG",
    ATError.AT_UART_DISABLE: "ATErrorAtUartDisable",
    ATError.FACTORY_TEST_FAILED: "ATErrorFactoryTestFailed",
    ATError.INITIAL_FAILED: "ATErrorInitialFailed",
    ATError.FW_EXCEEDED: "ATErrorFWExceeded",
    ATError.I2C_INVALID_PARAMETER: "ATErrorI2cInvalidParameter",
    ATError.I2C_ADDRESS_NACK: "ATErrorI2cAddressNack",
    ATError.I2C_ACCESS_NACK: "ATErrorI2cAccessNack",
    ATError.I2C_DATA_NACK: "ATErrorI2cDataNack",
    ATError.I2C_BUS_ERROR: "ATErrorI2cBusError",
    ATError.I2C_ARBITRATION_LOST: "ATErrorI2cArbitrationLost",
    ATError.I2C_NOT_SUPPORTED: "ATErrorI2cNotSupported",
    ATError.TARGET_CHECKSUM_INVALID_PARAMETER: "ATErrorTargetChecksumInvalidParameter",
    ATError.TARGET_CHECKSUM_NOT_SUPPORTED: "ATErrorTargetChecksumNotSupported",
    ATError.TARGET_CHECKSUM_FAILED: "ATErrorTargetChecksumFailed",
    ATError.TARGET_ACTION_INVALID_PARAMETER: "ATErrorTargetActionInvalidParameter",
    ATError.TARGET_ACTION_NOT_SUPPORTED: "ATErrorTargetActionNotSupported",
    ATError.TARGET_ACTION_FAILED: "ATErrorTargetActionFailed",
    ATError.STORAGE_LESS: "ATErrorStorageLess",
    ATError.DEVICE_LOCKED: "ATErrorDeviceLocked",
    ATError.TARGET_NOT_SUPPORT: "ATErrorTargetNotSupport",
    ATError.SUCCESS: "ATErrorSuccess",
    ATError.UNKNOWN: "ATErrorUnknown",
}


def describe_error(code: int) -> str:
    """Return a human-readable description for an error code."""
    try:
        err = ATError(code)
    except ValueError:
        return "Unknown error (0x%08X)" % (code & 0xFFFFFFFF)
    return ERROR_MESSAGES.get(err, err.name)


def error_name(code: int) -> str:
    """Return a C-style error name for cross-referencing powerwriter_at_error.h."""
    try:
        err = ATError(code)
    except ValueError:
        return "Unknown"
    return ERROR_HEADER_NAMES[err]


def format_error(code: int, description: Optional[str] = None) -> str:
    """Format an error code and description as "[XXXX] ： description"."""
    if description is None:
        description = describe_error(code)
    return "[%04X] ： %s" % (code & 0xFFFFFFFF, description)


# ---------------------------------------------------------------------------
# User configuration enumerations (values match the C struct fields)
# ---------------------------------------------------------------------------
class EraseType(IntEnum):
    NONE = 0    # No erase
    CHIP = 1    # Full chip erase
    SECTOR = 2  # Sector erase


class OutputVext(IntEnum):
    V1_8 = 0      # 1.8 V
    V3_3 = 1      # 3.3 V
    V5_0 = 2      # 5.0 V
    EXTERNAL = 3  # External supply


class ClockType(IntEnum):
    MHZ20 = 0  # 20 MHz fast mode
    MHZ10 = 1  # 10 MHz default
    MHZ5 = 2
    MHZ2 = 3
    MHZ1 = 4


class OBUpdateType(IntEnum):
    NONE = 0
    USER_AFTER = 1
    VENDOR_BEFORE = 2
    VENDOR_BEFORE_USER_AFTER = 3


class ResetType(IntEnum):
    HW_KEEP_LOW = 0
    HW_NONE_RESET = 1
    HW_RESET = 2
    HW_CORE_RESET = 3
    CORE_RESET = 4
    VECTOR_RESET = 5
    POR_ONLY = 6
    POR_AND_RELEASE = 7


class BroadcastDir(IntEnum):
    CDC2UART = 0  # USB-CDC -> hardware UART
    UART2CDC = 1  # Hardware UART -> USB-CDC


class SwitchReloadType(IntEnum):
    RESUME = 0  # Resume previous programming progress
    RELOAD = 1  # Reload the project


# I2C transfer flags (match E_ATI2cTransferFlag)
class I2cFlag(IntFlag):
    """Bit flags for an I2C pass-through transfer."""

    NONE = 0
    TEN_BIT_ADDRESS = 1 << 0  # Use a 10-bit slave address (0x000..0x3FF)
    REPEATED_START = 1 << 1   # Read phase uses Repeated START instead of STOP + START


# I2C bus status (match E_ATI2cStatus)
class I2cStatus(IntEnum):
    """Bus/protocol status returned by the I2C pass-through extension."""

    OK = 0
    INVALID_PARAMETER = 1
    ADDRESS_NACK = 2
    ACCESS_NACK = 3
    DATA_NACK = 4
    TIMEOUT = 5
    BUS_ERROR = 6
    ARBITRATION_LOST = 7
    NOT_SUPPORTED = 8
    BUSY = 9
    TRANSPORT_ERROR = 10
    UNKNOWN = 2147483647  # Matches PW_ENUM_MAX in the C core


I2C_STATUS_MESSAGES = {
    I2cStatus.OK: "OK",
    I2cStatus.INVALID_PARAMETER: "invalid parameter",
    I2cStatus.ADDRESS_NACK: "slave address not acknowledged (NACK)",
    I2cStatus.ACCESS_NACK: "access address not acknowledged (NACK)",
    I2cStatus.DATA_NACK: "write data not acknowledged (NACK)",
    I2cStatus.TIMEOUT: "timeout",
    I2cStatus.BUS_ERROR: "bus error",
    I2cStatus.ARBITRATION_LOST: "arbitration lost",
    I2cStatus.NOT_SUPPORTED: "not supported",
    I2cStatus.BUSY: "busy",
    I2cStatus.TRANSPORT_ERROR: "transport error",
    I2cStatus.UNKNOWN: "unknown status",
}


def describe_i2c_status(status: int) -> str:
    """Return a short English description for an I2C status value."""
    try:
        value = I2cStatus(int(status))
    except ValueError:
        return "unknown status (0x%08X)" % (int(status) & 0xFFFFFFFF)
    return I2C_STATUS_MESSAGES.get(value, "unknown status")


# Target checksum operation status (match E_ATTargetChecksumStatus)
class TargetChecksumStatus(IntEnum):
    """Operation status returned by the target checksum extension."""

    OK = 0
    INVALID_PARAMETER = 1
    TIMEOUT = 2
    BUSY = 3
    NOT_SUPPORTED = 4
    FAILED = 5
    TRANSPORT_ERROR = 6
    UNKNOWN = 2147483647  # Matches PW_ENUM_MAX in the C core


TARGET_CHECKSUM_STATUS_MESSAGES = {
    TargetChecksumStatus.OK: "OK",
    TargetChecksumStatus.INVALID_PARAMETER: "invalid parameter",
    TargetChecksumStatus.TIMEOUT: "timeout",
    TargetChecksumStatus.BUSY: "busy",
    TargetChecksumStatus.NOT_SUPPORTED: "not supported",
    TargetChecksumStatus.FAILED: "failed",
    TargetChecksumStatus.TRANSPORT_ERROR: "transport error",
    TargetChecksumStatus.UNKNOWN: "unknown status",
}


def describe_target_checksum_status(status: int) -> str:
    """Return a short English description for a target checksum status value."""
    try:
        value = TargetChecksumStatus(int(status))
    except ValueError:
        return "unknown status (0x%08X)" % (int(status) & 0xFFFFFFFF)
    return TARGET_CHECKSUM_STATUS_MESSAGES.get(value, "unknown status")


# Target action operation status (match E_ATTargetActionStatus)
class TargetActionStatus(IntEnum):
    """Operation status returned by the target action extensions."""

    OK = 0
    INVALID_PARAMETER = 1
    TIMEOUT = 2
    BUSY = 3
    NOT_SUPPORTED = 4
    FAILED = 5
    TRANSPORT_ERROR = 6
    UNKNOWN = 2147483647  # Matches PW_ENUM_MAX in the C core


TARGET_ACTION_STATUS_MESSAGES = {
    TargetActionStatus.OK: "OK",
    TargetActionStatus.INVALID_PARAMETER: "invalid parameter",
    TargetActionStatus.TIMEOUT: "timeout",
    TargetActionStatus.BUSY: "busy",
    TargetActionStatus.NOT_SUPPORTED: "not supported",
    TargetActionStatus.FAILED: "failed",
    TargetActionStatus.TRANSPORT_ERROR: "transport error",
    TargetActionStatus.UNKNOWN: "unknown status",
}


def describe_target_action_status(status: int) -> str:
    """Return a short English description for a target action status value."""
    try:
        value = TargetActionStatus(int(status))
    except ValueError:
        return "unknown status (0x%08X)" % (int(status) & 0xFFFFFFFF)
    return TARGET_ACTION_STATUS_MESSAGES.get(value, "unknown status")


# Barcode data representation (matches E_BarcodeValueType)
class BarcodeValueType(IntEnum):
    STRING_LITTLE = 0
    STRING_BIG = 1
    BCD8421_COMPRESSED_LITTLE = 2
    BCD8421_COMPRESSED_BIG = 3
    BCD8421_UNCOMPRESSED_LITTLE = 4
    BCD8421_UNCOMPRESSED_BIG = 5
    DECIMAL_LITTLE = 6
    DECIMAL_BIG = 7
    HEXADECIMAL_LITTLE = 8
    HEXADECIMAL_BIG = 9
    FOUR_CHAR_BIG = 10


# Barcode programming mode (matches E_BarcodeProgramType)
class BarcodeProgramType(IntEnum):
    PROGRAM_ONLY = 0
    WITH_OFFLINE = 1


BARCODE_MAX_STRING_SIZE = 2331  # Maximum barcode data bytes (QR v40, byte mode, ECC M)

BARCODE_VALUE_TYPE_LABELS = {
    BarcodeValueType.STRING_LITTLE: "String (little endian)",
    BarcodeValueType.STRING_BIG: "String (big endian)",
    BarcodeValueType.BCD8421_COMPRESSED_LITTLE: "BCD8421 compressed (little endian)",
    BarcodeValueType.BCD8421_COMPRESSED_BIG: "BCD8421 compressed (big endian)",
    BarcodeValueType.BCD8421_UNCOMPRESSED_LITTLE: "BCD8421 uncompressed (little endian)",
    BarcodeValueType.BCD8421_UNCOMPRESSED_BIG: "BCD8421 uncompressed (big endian)",
    BarcodeValueType.DECIMAL_LITTLE: "Decimal (little endian)",
    BarcodeValueType.DECIMAL_BIG: "Decimal (big endian)",
    BarcodeValueType.HEXADECIMAL_LITTLE: "Hexadecimal (little endian)",
    BarcodeValueType.HEXADECIMAL_BIG: "Hexadecimal (big endian)",
    BarcodeValueType.FOUR_CHAR_BIG: "Four-character string (big endian)",
}

BARCODE_PROGRAM_LABELS = {
    BarcodeProgramType.PROGRAM_ONLY: "Program barcode only",
    BarcodeProgramType.WITH_OFFLINE: "Program barcode during offline programming",
}

BARCODE_VALUE_TYPE_NAMES = {
    "string-little": BarcodeValueType.STRING_LITTLE,
    "string-big": BarcodeValueType.STRING_BIG,
    "bcd8421-compressed-little": BarcodeValueType.BCD8421_COMPRESSED_LITTLE,
    "bcd8421-compressed-big": BarcodeValueType.BCD8421_COMPRESSED_BIG,
    "bcd8421-uncompressed-little": BarcodeValueType.BCD8421_UNCOMPRESSED_LITTLE,
    "bcd8421-uncompressed-big": BarcodeValueType.BCD8421_UNCOMPRESSED_BIG,
    "decimal-little": BarcodeValueType.DECIMAL_LITTLE,
    "decimal-big": BarcodeValueType.DECIMAL_BIG,
    "hexadecimal-little": BarcodeValueType.HEXADECIMAL_LITTLE,
    "hexadecimal-big": BarcodeValueType.HEXADECIMAL_BIG,
    "four-char-big": BarcodeValueType.FOUR_CHAR_BIG,
}

BARCODE_PROGRAM_NAMES = {
    "program-only": BarcodeProgramType.PROGRAM_ONLY,
    "with-offline": BarcodeProgramType.WITH_OFFLINE,
}


# User-facing English labels used by the CLI and GUI.
RESET_TYPE_NAMES = {
    "hw-keep-low": ResetType.HW_KEEP_LOW,
    "hw-none-reset": ResetType.HW_NONE_RESET,
    "hw-reset": ResetType.HW_RESET,
    "hw-core-reset": ResetType.HW_CORE_RESET,
    "core-reset": ResetType.CORE_RESET,
    "vector-reset": ResetType.VECTOR_RESET,
    "por-only": ResetType.POR_ONLY,
    "por-and-release": ResetType.POR_AND_RELEASE,
}

RESET_TYPE_LABELS = {
    ResetType.HW_KEEP_LOW: "Hold hardware reset pin low",
    ResetType.HW_NONE_RESET: "Hardware reset pin high-Z (no reset)",
    ResetType.HW_RESET: "Hardware reset",
    ResetType.HW_CORE_RESET: "Hardware reset + core reset",
    ResetType.CORE_RESET: "Software core reset",
    ResetType.VECTOR_RESET: "Software vector reset",
    ResetType.POR_ONLY: "Power-on reset only",
    ResetType.POR_AND_RELEASE: "Power-on reset and release ports",
}

ERASE_TYPE_LABELS = {
    EraseType.NONE: "No erase",
    EraseType.CHIP: "Full-chip erase",
    EraseType.SECTOR: "Sector erase",
}

VEXT_LABELS = {
    OutputVext.V1_8: "1.8V",
    OutputVext.V3_3: "3.3V",
    OutputVext.V5_0: "5.0V",
    OutputVext.EXTERNAL: "External supply",
}

CLOCK_LABELS = {
    ClockType.MHZ20: "20MHz (high speed)",
    ClockType.MHZ10: "10MHz (default)",
    ClockType.MHZ5: "5MHz",
    ClockType.MHZ2: "2MHz",
    ClockType.MHZ1: "1MHz",
}

OB_UPDATE_LABELS = {
    OBUpdateType.NONE: "No action",
    OBUpdateType.USER_AFTER: "Write user OptionByte after programming",
    OBUpdateType.VENDOR_BEFORE: "Restore default OptionByte before programming",
    OBUpdateType.VENDOR_BEFORE_USER_AFTER: "Restore default before programming, write user OptionByte after",
}

BROADCAST_DIR_LABELS = {
    BroadcastDir.CDC2UART: "USB-CDC -> UART",
    BroadcastDir.UART2CDC: "UART -> USB-CDC",
}
