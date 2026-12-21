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

# Protocol and business constants (mirror powerwriter_at_config.h)
PW_PACKAGE_SIZE = 256          # Bytes per read/write block
PW_OB_MAX = 1024               # Maximum OptionByte size
PW_MAX_FILE_NAME = 255         # Maximum project file name length
PW_PROJECT_PWD_SIZE = 16       # Maximum project password length
PW_TARGET_ID_MAX = 16          # Maximum target chip ID length
PW_TARGET_NAME_MAX = 16        # Target chip name length
PW_AT_DEFAULT_BAUDRATE = 9600  # Default AT serial baud rate
PW_AT_TIMEOUT_BASE = 5000      # Default command timeout (ms)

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
    COM_REC = 42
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
    VENDOR_SIGN_CRUSH = 87
    VENDOR_NO_SIGN = 88

    FACTORY_TEST_DISABLE = 89
    FACTORY_TEST_SRAM_FW_NONE = 90
    FACTORY_TEST_FLASH_FW_NONE = 91
    WRITE_SRAM = 92
    BAUDRATE = 93
    BROADCAST_DIR = 94
    BROADCAST_KEEP = 95
    AT_UART_DISABLE = 96
    FACTORY_TEST_FAILED = 97
    INITIAL_FAILED = 98
    FW_EXCEEDED = 99

    # I2C pass-through extension errors (extension commands, chip-specific).
    I2C_INVALID_PARAMETER = 100
    I2C_ADDRESS_NACK = 101
    I2C_ACCESS_NACK = 102
    I2C_DATA_NACK = 103
    I2C_BUS_ERROR = 104
    I2C_ARBITRATION_LOST = 105
    I2C_NOT_SUPPORTED = 106

    # Target checksum extension errors (extension commands, chip-specific).
    TARGET_CHECKSUM_INVALID_PARAMETER = 107
    TARGET_CHECKSUM_NOT_SUPPORTED = 108
    TARGET_CHECKSUM_FAILED = 109

    # Target action extension errors (extension commands, chip-specific).
    TARGET_ACTION_INVALID_PARAMETER = 110
    TARGET_ACTION_NOT_SUPPORTED = 111
    TARGET_ACTION_FAILED = 112


# Human-readable descriptions for common errors. These are user-facing strings.
ERROR_MESSAGES = {
    ATError.NONE: "No error",
    ATError.CRC: "Data CRC check failed",
    ATError.TYPE: "Product type mismatch",
    ATError.BUSY: "Device busy",
    ATError.USED: "Device is in use",
    ATError.WRITER_CONFIG: "Configuration error",
    ATError.TARGET_OB: "Target chip OptionByte configuration error",
    ATError.TARGET_CONNECT: "Target chip not connected",
    ATError.TARGET_ERASE: "Target chip erase failed",
    ATError.TARGET_WRITE: "Target chip write failed",
    ATError.TARGET_READ: "Target chip read failed",
    ATError.TIMEOUT: "Timed out waiting for device response",
    ATError.PACKET_SIZE: "Invalid packet length",
    ATError.CHIP_TYPE: "Invalid target chip type",
    ATError.READ_CHIP_ID: "Failed to read target chip ID",
    ATError.RDP: "Target chip read protection is enabled",
    ATError.WFLASH_DATA: "Failed to write Flash data",
    ATError.WRITE_OB: "Failed to write OptionByte",
    ATError.WRITE_SN: "Writer SN is invalid or mismatched",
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
    ATError.COM_REC: "Timed out waiting for serial port response",
    ATError.CMD: "Unsupported command or invalid response type",
    ATError.NULL_VALUE: "Parameter is empty",
    ATError.ALGO: "Invalid target Flash algorithm configuration",
    ATError.KEY: "Authentication password is incorrect",
    ATError.RUN_ENV: "Disconnect the device and power-cycle it to complete the upgrade",
    ATError.VOLTAGE_OUTPUT: "Abnormal voltage (power supply fault)",
    ATError.WARN_DEBUGGER_CONNECT: "Debugger connected",
    ATError.FACTORY_TEST_DISABLE: "Factory test is not enabled",
    ATError.BAUDRATE: "Invalid AT baud rate",
    ATError.BROADCAST_DIR: "Invalid broadcast direction",
    ATError.BROADCAST_KEEP: "The AT frame must be retained before sending",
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
    ATError.I2C_NOT_SUPPORTED: (
        "I2C pass-through is not supported by this device/firmware or the "
        "requested mode/clock is unsupported"
    ),
    ATError.TARGET_CHECKSUM_INVALID_PARAMETER: "Invalid target checksum request parameter",
    ATError.TARGET_CHECKSUM_NOT_SUPPORTED: (
        "Target checksum reading is not supported by this device/firmware"
    ),
    ATError.TARGET_CHECKSUM_FAILED: "Target checksum reading or calculation failed",
    ATError.TARGET_ACTION_INVALID_PARAMETER: "Invalid target action request parameter",
    ATError.TARGET_ACTION_NOT_SUPPORTED: (
        "Target action command is not supported by this device/firmware or the "
        "requested mode/bus is unsupported"
    ),
    ATError.TARGET_ACTION_FAILED: "Target action execution failed",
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
    return "ATError" + "".join(part.capitalize() for part in err.name.split("_"))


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
