# -*- coding: utf-8 -*-
##
# @file    __init__.py
# @brief   __init__ for the PowerWriter AT project.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
powerwriter_at - Python binding for the PowerWriter AT interface.

Architecture:
    Python (ctypes) -> libpowerwriter_at (C bridge + powerwriter_at_core)
                    -> serial port (standard-library backend)

AT framing, CRC32, AES128-CBC and timeout handling are all provided by the C
core. Python only handles serial I/O, the CLI/GUI and parameter conversion.
"""

from .client import PowerWriterAT
from .constants import (
    ATError,
    BarcodeProgramType,
    BarcodeValueType,
    BroadcastDir,
    ClockType,
    EraseType,
    I2cFlag,
    I2cStatus,
    OBUpdateType,
    OutputVext,
    ResetType,
    SwitchReloadType,
    TargetActionStatus,
    TargetChecksumStatus,
    describe_error,
    error_name,
    format_error,
    describe_i2c_status,
    describe_target_action_status,
    describe_target_checksum_status,
)
from .errors import (
    ATLibraryLoadError,
    ATLibraryNotFound,
    PowerWriterATError,
    PowerWriterI2cError,
    PowerWriterTargetActionError,
    PowerWriterTargetChecksumError,
)
from .ffi import Bridge, arch_tags, library_names, load_library, platform_tag
from .models import (
    BroadcastResponse,
    I2cReadResult,
    MemoryBlock,
    OfflineState,
    OfflineStatus,
    OptionByte,
    ProjectFirmwareInfo,
    ProjectInfo,
    StatusProgress,
    TargetChipID,
    WriterConfig,
    WriterInfo,
)
from .transport import list_serial_ports, serial_available

__version__ = "1.0.0"

__all__ = [
    "__version__",
    "PowerWriterAT",
    "PowerWriterATError",
    "PowerWriterI2cError",
    "PowerWriterTargetActionError",
    "PowerWriterTargetChecksumError",
    "ATLibraryNotFound",
    "ATLibraryLoadError",
    "ATError",
    "BarcodeProgramType",
    "BarcodeValueType",
    "BroadcastDir",
    "ClockType",
    "EraseType",
    "I2cFlag",
    "I2cStatus",
    "OutputVext",
    "OBUpdateType",
    "ResetType",
    "SwitchReloadType",
    "TargetActionStatus",
    "TargetChecksumStatus",
    "describe_error",
    "error_name",
    "format_error",
    "describe_i2c_status",
    "describe_target_action_status",
    "describe_target_checksum_status",
    "WriterInfo",
    "WriterConfig",
    "TargetChipID",
    "ProjectFirmwareInfo",
    "ProjectInfo",
    "StatusProgress",
    "OfflineStatus",
    "OfflineState",
    "MemoryBlock",
    "OptionByte",
    "BroadcastResponse",
    "I2cReadResult",
    "Bridge",
    "load_library",
    "library_names",
    "platform_tag",
    "arch_tags",
    "list_serial_ports",
    "serial_available",
]
