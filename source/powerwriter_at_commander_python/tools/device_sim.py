#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    device_sim.py
# @brief   Independent device simulator with fault injection.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""PowerWriter AT device simulator.

Speaks the POWERWRITER_AT frame protocol over a byte stream (TCP by default) and models
the device-side state machine independently of the C core. Golden frames
captured from a real PW200 are used to validate the simulator, not to drive
it: the simulator must produce equivalent responses from its own state.

Scenario JSON (all fields optional):
{
  "writer": {"oem": "PW200", "sn": "...", "hardware": "2.0",
             "bootloader": "1.00.08", "interface": "1.01.64"},
  "config_hex": "...",              # 70 bytes, S_ATCmdRspWriterCfg
  "chip_id_hex": "...",             # raw S_ATCmdRspTargetChipID payload
  "ob_hex": "...",                  # option byte data
  "flash_hex": "...",               # flash contents starting at flash_base
  "flash_base": "0x08000000",
  "target_connected": true,
  "project": {"active": true, "disabled": false, "size": 67918,
              "crc32": 1411637972, "protocol": "legacy",
              # protocol "blob" streams S_ATCmdRspProjectInfoObject chunks:
              # "name": "demo.pkg", "name_hex": "...", "disable_readable": 1,
              # "option_byte_checksum": 0, "total_checksum": "0x0",
              # "firmwares": [{"name": "app.bin", "flash_addr": "0x08000000",
              #                "flash_size": 4096, "origin_data_crc32": 0,
              #                "origin_data_checksum": "0x0"}]},
  "injections": {
     "104": {"mode": "timeout"},
     "100": {"mode": "error", "code": 9, "times": 2},
     "201": {"mode": "wrong_type", "cmd": 2},
     "106": {"mode": "bad_crc"}
  },
  "latency_ms": 0
}

Injection modes: normal, error, timeout, wrong_type, bad_crc, truncated,
duplicate, delay, garbage. "times" limits how many requests are affected.

Usage:
    python tools/device_sim.py --listen 127.0.0.1:19000 --scenario scenario.json
"""

from __future__ import annotations

import argparse
import json
import socket
import struct
import threading
import time
import zlib
from pathlib import Path

from renesas_i2c_sim import (
    CMD_I2C_TRANSFER,
    CMD_RSP_I2C_TRANSFER,
    I2C_STATUS_INVALID_PARAMETER,
    I2cTransferResult,
    RegisterI2cSlave,
    RenesasRrw30100Slave,
    VirtualI2cBus,
    pack_i2c_response,
    parse_i2c_request,
)

STATUS_OK = 0x7FFFFFFF - 100
STATUS_ERROR = STATUS_OK + 1
STATUS_PROGRESS = STATUS_OK + 2

# Command codes (E_ATCmdType)
CMD_GET_WRITER_INFO = 1
CMD_RSP_WRITER_INFO = 2
CMD_GET_WRITER_CFG = 3
CMD_RSP_WRITER_CFG = 4
CMD_SET_WRITER_CFG = 5
CMD_SET_BAUDRATE = 6
CMD_CONNECT_TARGET = 100
CMD_GET_TARGET_STATUS = 101
CMD_GET_TARGET_CHIP_ID = 102
CMD_RSP_TARGET_CHIP_ID = 103
CMD_READ_TARGET_MEMORY = 104
CMD_RSP_TARGET_MEMORY = 105
CMD_ERASE_TARGET = 106
CMD_ERASE_TARGET_SECTORS = 107
CMD_WRITE_TARGET_MEMORY_PREPARE = 108
CMD_WRITE_TARGET_MEMORY = 109
CMD_READ_TARGET_OPTION_BYTE = 110
CMD_RSP_TARGET_OPTION_BYTE = 111
CMD_WRITE_TARGET_VENDOR_OPTION_BYTE = 112
CMD_WRITE_TARGET_USER_OPTION_BYTE = 113
CMD_TARGET_RESET = 114
CMD_GET_PROJECT_INFO = 200
CMD_RSP_PROJECT_INFO = 201
CMD_RSP_BLOB_OBJECT_DATA = 207
CMD_LOAD_PROJECT = 202
CMD_LOAD_PROJECT_SEND = 203
CMD_DISABLE_PROJECT = 204
CMD_START_OFFLINE = 205
CMD_GET_OFFLINE_STATUS = 206
CMD_SWITCH_OFFLINE_PROJECT = 207
CMD_START_OFFLINE_WITH_BARCODE = 208
CMD_FACTORY_RUN_SRAM_FW = 300
CMD_FACTORY_RUN_FLASH_FW = 301
CMD_BROADCAST = 400
CMD_READ_TARGET_CHECKSUM = 503
CMD_RSP_TARGET_CHECKSUM = 504
CMD_TARGET_POWER_ON_RESET = 505
CMD_RSP_TARGET_POWER_ON_RESET = 506
CMD_TARGET_ENTER_TEST_MODE = 507
CMD_RSP_TARGET_ENTER_TEST_MODE = 508
CMD_BUS_RECOVER = 509
CMD_RSP_BUS_RECOVER = 510

# Target checksum status values (E_ATTargetChecksumStatus)
CHECKSUM_STATUS_OK = 0
CHECKSUM_STATUS_INVALID_PARAMETER = 1
CHECKSUM_STATUS_TIMEOUT = 2
CHECKSUM_STATUS_BUSY = 3
CHECKSUM_STATUS_NOT_SUPPORTED = 4
CHECKSUM_STATUS_FAILED = 5
CHECKSUM_TIMEOUT_DEFAULT_MS = 3000
CHECKSUM_TIMEOUT_MAX_MS = 120000

# Target action status values (E_ATTargetActionStatus)
ACTION_STATUS_OK = 0
ACTION_STATUS_INVALID_PARAMETER = 1
ACTION_STATUS_TIMEOUT = 2
ACTION_STATUS_BUSY = 3
ACTION_STATUS_NOT_SUPPORTED = 4
ACTION_STATUS_FAILED = 5
ACTION_TIMEOUT_DEFAULT_MS = 3000
ACTION_TIMEOUT_MAX_MS = 120000
ACTION_INDEX_MAX = 0xFFFFFFFF
BUS_RECOVER_MAX_SCL_PULSES = 255

# Error codes (E_ATCmdError)
ERROR_NONE = 0
ERROR_CRC = 1
ERROR_TARGET_CONNECT = 9
ERROR_TARGET_ERASE = 10
ERROR_TARGET_WRITE = 11
ERROR_TARGET_READ = 12
ERROR_TIMEOUT = 13
ERROR_WRITE_FLASH_DATA = 24
ERROR_OFFLINE_OEM = 33
ERROR_OFFLINE_DISABLE = 36
ERROR_FACTORY_TEST_DISABLE = 0x59
ERROR_BROADCAST_DIR = 0x5E
ERROR_CMD = 0x31

PACKAGE_SIZE = 256
FLASH_SIZE = 0x20000
FLASH_BASE = 0x08000000

# C core defaults from powerwriter_at_config.h.
DEFAULT_ENCRYPT_KEY = bytes.fromhex("72C634F2CF2EF3D5F740DA5CEEBE4018")
DEFAULT_ENCRYPT_IV = bytes.fromhex("4BFEB618B2F1F1C92C7E4C376DF0B28A")

try:
    from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
except ImportError:  # pragma: no cover - only needed for encrypted sessions
    Cipher = None


class AesCbc:
    """AES128-CBC with zero padding, matching the C core's frame crypto."""

    def __init__(self, key: bytes, iv: bytes) -> None:
        if Cipher is None:
            raise RuntimeError("cryptography is required for encrypted simulator mode")
        self.key = key
        self.iv = iv

    def _cipher(self):
        try:
            return Cipher(algorithms.AES(self.key), modes.CBC(self.iv))
        except TypeError:
            from cryptography.hazmat.backends import default_backend
            return Cipher(algorithms.AES(self.key), modes.CBC(self.iv),
                          backend=default_backend())

    def encrypt(self, data: bytes) -> bytes:
        if len(data) % 16:
            data += b"\x00" * (16 - len(data) % 16)
        encryptor = self._cipher().encryptor()
        return encryptor.update(data) + encryptor.finalize()

    def decrypt(self, data: bytes) -> bytes:
        decryptor = self._cipher().decryptor()
        return decryptor.update(data) + decryptor.finalize()


def make_frame(command: int, argument: bytes = b"") -> bytes:
    payload = struct.pack("<iI", command, len(argument)) + argument
    body = b"PWAT" + struct.pack("<I", 12 + len(payload)) + payload
    return body + struct.pack("<I", zlib.crc32(body) & 0xFFFFFFFF)


def status_ok() -> bytes:
    return make_frame(STATUS_OK, struct.pack("<I", 0))


def status_error(code: int) -> bytes:
    return make_frame(STATUS_ERROR, struct.pack("<I", code))


def status_progress(processed: int, total: int) -> bytes:
    # S_ATCmdStatusProgress: m_total, m_processed
    return make_frame(STATUS_PROGRESS, struct.pack("<II", total, processed))


def fixed_string(text: str, size: int) -> bytes:
    raw = text.encode("ascii", "replace")[:size]
    return raw.ljust(size, b"\x00")


def _scenario_int(value, default: int = 0) -> int:
    if value is None:
        return default
    if isinstance(value, str):
        return int(value, 0)
    return int(value)


def _scenario_name_bytes(value=None, hex_value=None, fallback: str = "project.pkg") -> bytes:
    if hex_value is not None:
        raw = bytes.fromhex(str(hex_value))
    elif isinstance(value, (bytes, bytearray)):
        raw = bytes(value)
    elif value is not None:
        raw = str(value).encode("utf-8")
    else:
        raw = fallback.encode("utf-8")
    if raw.endswith(b"\x00"):
        return raw
    return raw + b"\x00"


def build_project_info_object(
    active: bool,
    project_size: int,
    project_crc: int,
    project_name: bytes,
    disable_readable: int = 0,
    option_byte_checksum: int = 0,
    firmwares=(),
    total_checksum: int = 0,
) -> bytes:
    """Serialize S_ATCmdRspProjectInfoObject for blob responses/tests."""
    name = bytes(project_name)
    if not name.endswith(b"\x00"):
        name = name + b"\x00"
    entries = []
    for firmware in firmwares:
        raw_name = firmware.get("name_bytes")
        if raw_name is None:
            raw_name = _scenario_name_bytes(
                firmware.get("firmware_name", firmware.get("name")),
                firmware.get("name_hex", firmware.get("firmware_name_hex")),
                "firmware.bin",
            )
        entries.append({
            "flash_addr": _scenario_int(firmware.get("flash_addr", 0)) & 0xFFFFFFFF,
            "flash_size": _scenario_int(firmware.get("flash_size", 0)) & 0xFFFFFFFF,
            "origin_data_crc32": _scenario_int(firmware.get("origin_data_crc32", 0)) & 0xFFFFFFFF,
            "origin_data_checksum": _scenario_int(firmware.get("origin_data_checksum", 0)) & 0xFFFFFFFFFFFFFFFF,
            "name": bytes(raw_name),
        })
    blob = bytearray(struct.pack(
        "<BBHIIIIQ",
        1 if active else 0,
        disable_readable & 0xFF,
        len(name),
        project_size & 0xFFFFFFFF,
        project_crc & 0xFFFFFFFF,
        option_byte_checksum & 0xFFFFFFFF,
        len(entries),
        total_checksum & 0xFFFFFFFFFFFFFFFF,
    ))
    blob += name
    for entry in entries:
        blob += struct.pack(
            "<IIIQI",
            entry["flash_addr"],
            entry["flash_size"],
            entry["origin_data_crc32"],
            entry["origin_data_checksum"],
            len(entry["name"]),
        )
        blob += entry["name"]
    return bytes(blob)


def split_frames(buffer: bytes):
    frames = []
    while len(buffer) >= 12:
        if buffer[:4] != b"PWAT":
            index = buffer.find(b"PWAT")
            if index < 0:
                return frames, buffer
            buffer = buffer[index:]
            continue
        length = struct.unpack_from("<I", buffer, 4)[0]
        if length < 12 or length > (16 << 20):
            buffer = buffer[1:]
            continue
        if len(buffer) < length:
            break
        frames.append(buffer[:length])
        buffer = buffer[length:]
    return frames, buffer


def frame_is_valid(frame: bytes) -> bool:
    if len(frame) < 12 or frame[:4] != b"PWAT":
        return False
    length = struct.unpack_from("<I", frame, 4)[0]
    if length != len(frame):
        return False
    expected = struct.unpack_from("<I", frame, length - 4)[0]
    return (zlib.crc32(frame[: length - 4]) & 0xFFFFFFFF) == expected


class Injector:
    """Applies per-command response modes from the scenario."""

    def __init__(self, spec: dict) -> None:
        self.spec = {int(key): value for key, value in (spec or {}).items()}
        self.remaining = {}
        for command, entry in self.spec.items():
            if "times" in entry:
                self.remaining[command] = int(entry["times"])
        self.lock = threading.Lock()

    def mode_for(self, command: int):
        with self.lock:
            entry = self.spec.get(command)
            if entry is None:
                return None
            if command in self.remaining:
                if self.remaining[command] <= 0:
                    return None
                self.remaining[command] -= 1
            return dict(entry)


class Device:
    def __init__(self, scenario: dict) -> None:
        scenario = scenario or {}
        writer = scenario.get("writer", {})
        self.writer = {
            "oem": writer.get("oem", "PW200"),
            "sn": writer.get("sn", "00000000000000000000000000000000"),
            "hardware": writer.get("hardware", "2.0"),
            "bootloader": writer.get("bootloader", "1.00.08"),
            "interface": writer.get("interface", "1.01.64"),
        }
        self.config = bytearray(bytes.fromhex(scenario.get("config_hex", "")) or bytes(70))
        self.flash_base = int(scenario.get("flash_base", FLASH_BASE))
        self.flash = bytearray(b"\xFF" * FLASH_SIZE)
        flash_hex = scenario.get("flash_hex")
        if flash_hex:
            raw = bytes.fromhex(flash_hex)
            self.flash[: len(raw)] = raw
        chip_id = scenario.get("chip_id_hex")
        if chip_id:
            self.chip_id = bytes.fromhex(chip_id)
        else:
            self.chip_id = bytes([4, 0x1B, 0xA0, 0x5A, 0xC3]).ljust(17, b"\x00")
        ob_hex = scenario.get("ob_hex")
        if ob_hex:
            self.option_byte = bytes.fromhex(ob_hex)
        else:
            self.option_byte = bytes.fromhex("00FFFFFFFFFFFFFF")
        self.target_connected = bool(scenario.get("target_connected", True))
        project = scenario.get("project", {})
        self.project_active = bool(project.get("active", False))
        self.project_disabled = bool(project.get("disabled", False))
        self.project_size = int(project.get("size", 0))
        self.project_crc = int(project.get("crc32", 0))
        self.project_name = ""
        self.project_name_bytes = b""
        self.project_protocol = str(project.get("protocol", "legacy")).lower()
        self.project_scenario_name = project.get("name")
        self.project_scenario_name_hex = project.get("name_hex")
        self.project_disable_readable = _scenario_int(project.get("disable_readable", 0))
        self.project_option_byte_checksum = _scenario_int(project.get("option_byte_checksum", 0))
        self.project_total_checksum = _scenario_int(project.get("total_checksum", 0))
        self.project_firmwares = list(project.get("firmwares", []))
        self.project_info_blob = b""
        self.project_info_offset = 0
        self.load_received = 0
        self.load_expected = 0
        self.load_crc = 0
        self.offline_state = "idle"  # idle, progress, ok, error
        self.offline_total = 0
        self.offline_processed = 0
        self.offline_error = 0
        self.offline_started_at = 0.0
        self.offline_speed = int(scenario.get("offline_bytes_per_second", 20000))
        self.injector = Injector(scenario.get("injections", {}))
        self.latency_ms = float(scenario.get("latency_ms", 0))
        self.encrypt = bool(scenario.get("encrypt", False))
        self.aes = None
        if self.encrypt:
            key_hex = scenario.get("encrypt_key")
            iv_hex = scenario.get("encrypt_iv")
            key = bytes.fromhex(key_hex) if key_hex else DEFAULT_ENCRYPT_KEY
            iv = bytes.fromhex(iv_hex) if iv_hex else DEFAULT_ENCRYPT_IV
            self.aes = AesCbc(key, iv)
        self.lock = threading.Lock()
        self.command_log = []

        # I2C pass-through extension. Default scenario models a device that
        # supports the extension with a Renesas RRW30100 slave at 0x49.
        i2c_scenario = scenario.get("i2c", {})
        self.i2c_bus = VirtualI2cBus(
            max_clock_khz=int(i2c_scenario.get("max_clock_khz", 1000)),
            support_ten_bit=bool(i2c_scenario.get("support_ten_bit", True)),
            support_repeated_start=bool(i2c_scenario.get("support_repeated_start", True)),
            enabled=bool(i2c_scenario.get("enabled", True)),
        )
        renesas_scenario = i2c_scenario.get("renesas", {})
        if renesas_scenario.get("enabled", True):
            otp_hex = renesas_scenario.get("otp_image_hex")
            otp_image = bytes.fromhex(otp_hex) if otp_hex else None
            address = renesas_scenario.get("address", "0x49")
            if isinstance(address, str):
                address = int(address, 0)
            self.i2c_bus.add_slave(RenesasRrw30100Slave(
                address=int(address), ten_bit=bool(renesas_scenario.get("ten_bit", False)),
                otp_image=otp_image,
            ))
        for slave_spec in i2c_scenario.get("register_slaves", []):
            address = slave_spec.get("address", 0x50)
            if isinstance(address, str):
                address = int(address, 0)
            slave = RegisterI2cSlave(
                address=int(address),
                memory_size=int(slave_spec.get("memory_size", 256)),
                address_width=int(slave_spec.get("address_width", 1)),
                initial=int(slave_spec.get("initial", 0), 0) if isinstance(slave_spec.get("initial", 0), str)
                else int(slave_spec.get("initial", 0)),
                ten_bit=bool(slave_spec.get("ten_bit", False)),
            )
            memory_hex = slave_spec.get("memory_hex")
            if memory_hex:
                raw = bytes.fromhex(memory_hex)
                slave.memory[:len(raw)] = raw[:slave.memory_size]
            self.i2c_bus.add_slave(slave)

        # Target checksum extension (503/504). The default scenario supports
        # the extension and returns a fixed 4-byte checksum value.
        checksum_scenario = scenario.get("checksum", {})
        checksum_enabled = checksum_scenario.get("enabled", True)
        checksum_value = checksum_scenario.get("value", 0x12345678)
        if isinstance(checksum_value, str):
            checksum_value = int(checksum_value, 0)
        checksum_status = checksum_scenario.get("status", 0)
        if isinstance(checksum_status, str):
            checksum_status = int(checksum_status, 0)
        checksum_delay_ms = checksum_scenario.get("delay_ms", 0)
        self.checksum_enabled = bool(checksum_enabled)
        self.checksum_value = int(checksum_value) & 0xFFFFFFFF
        self.checksum_status = int(checksum_status)
        self.checksum_delay_ms = float(checksum_delay_ms)
        self.last_checksum_request = None

        # Target action extension (505..510). The default scenario supports
        # all three actions and reports success unless a section overrides it.
        action_scenario = scenario.get("actions", {})
        self.action_enabled = bool(action_scenario.get("enabled", True))
        self.action_config = {}
        for action_name in ("power_on_reset", "enter_test_mode", "bus_recover"):
            section = action_scenario.get(action_name, {})
            status = section.get("status", ACTION_STATUS_OK)
            if isinstance(status, str):
                status = int(status, 0)
            self.action_config[action_name] = {
                "enabled": bool(section.get("enabled", self.action_enabled)),
                "status": int(status),
                "delay_ms": float(section.get("delay_ms", 0)),
            }
        self.last_power_on_reset_request = None
        self.last_enter_test_mode_request = None
        self.last_bus_recover_request = None

    # ------------------------------------------------------------------
    # Command handling
    # ------------------------------------------------------------------
    def handle(self, frame: bytes):
        if self.encrypt:
            plain = self._decrypt_request(frame)
            if plain is None:
                return [self._encrypt_response(status_error(ERROR_CRC))]
            responses = self._handle_plain(plain)
            return [self._encrypt_response(response) for response in responses]
        return self._handle_plain(frame)

    def _decrypt_request(self, frame: bytes):
        if len(frame) < 12 or frame[:4] != b"PWAT":
            return None
        length = struct.unpack_from("<I", frame, 4)[0]
        if length != len(frame) or (length - 12) % 16 != 0:
            return None
        encrypted = frame[8 : length - 4]
        try:
            payload = self.aes.decrypt(encrypted)
        except Exception:
            return None
        expected = struct.unpack_from("<I", frame, length - 4)[0]
        if (zlib.crc32(frame[:8] + payload) & 0xFFFFFFFF) != expected:
            return None
        return frame[:8] + payload + frame[length - 4 :]

    def _encrypt_response(self, plain_frame: bytes):
        length = struct.unpack_from("<I", plain_frame, 4)[0]
        payload = plain_frame[8 : length - 4]
        if len(payload) % 16:
            payload += b"\x00" * (16 - len(payload) % 16)
        header = b"PWAT" + struct.pack("<I", 8 + len(payload) + 4)
        crc = struct.pack("<I", zlib.crc32(header + payload) & 0xFFFFFFFF)
        return header + self.aes.encrypt(payload) + crc

    def _handle_plain(self, frame: bytes):
        if not frame_is_valid(frame):
            return [status_error(ERROR_CRC)]
        length = struct.unpack_from("<I", frame, 4)[0]
        payload = frame[8 : length - 4]
        if len(payload) < 8:
            return [status_error(ERROR_CRC)]
        command, size = struct.unpack_from("<iI", payload, 0)
        argument = payload[8 : 8 + size]
        mode = self.injector.mode_for(command)
        with self.lock:
            self.command_log.append({"command": command, "size": size})
            try:
                responses = self._dispatch(command, argument)
            except (struct.error, ValueError):
                responses = [status_error(ERROR_CRC)]
        return self._apply_mode(mode, responses)

    def _apply_mode(self, mode, responses):
        if not mode:
            if self.latency_ms:
                time.sleep(self.latency_ms / 1000.0)
            return responses
        name = mode.get("mode", "normal")
        delay = mode.get("delay_ms", self.latency_ms)
        if delay:
            time.sleep(float(delay) / 1000.0)
        if name == "normal":
            return responses
        if name == "timeout":
            return []
        if name == "error":
            return [status_error(int(mode.get("code", ERROR_CMD)))]
        if name == "wrong_type":
            command = int(mode.get("cmd", CMD_RSP_WRITER_INFO))
            if responses:
                length = struct.unpack_from("<I", responses[0], 4)[0]
                original = responses[0][8 : length - 4]
                argument = original[8:]
                return [make_frame(command, argument)]
            return [make_frame(command, bytes(64))]
        if name == "bad_crc":
            if not responses:
                return []
            broken = bytearray(responses[0])
            broken[-1] ^= 0xFF
            return [bytes(broken)]
        if name == "truncated":
            if not responses:
                return []
            return [responses[0][: max(8, len(responses[0]) // 2)]]
        if name == "duplicate":
            return responses + responses
        if name == "delay":
            return responses
        if name == "garbage":
            return [b"NOT-A-FRAME" + b"\x00" * 16]
        return responses

    def _dispatch(self, command: int, argument: bytes):
        if command == CMD_GET_WRITER_INFO:
            payload = (
                fixed_string(self.writer["oem"], 8)
                + fixed_string(self.writer["sn"], 32)
                + fixed_string(self.writer["hardware"], 8)
                + fixed_string(self.writer["bootloader"], 8)
                + fixed_string(self.writer["interface"], 8)
            )
            return [make_frame(CMD_RSP_WRITER_INFO, payload)]

        if command == CMD_GET_WRITER_CFG:
            return [make_frame(CMD_RSP_WRITER_CFG, bytes(self.config))]

        if command == CMD_SET_WRITER_CFG:
            self.config = bytearray(argument[: len(self.config)].ljust(len(self.config), b"\x00"))
            return [status_ok()]

        if command == CMD_SET_BAUDRATE:
            # The simulator transport is baud-agnostic; acknowledge the change.
            return [status_ok()]

        if command == CMD_CONNECT_TARGET:
            if self.project_disabled:
                return [status_error(ERROR_OFFLINE_DISABLE)]
            self.target_connected = True
            return [status_ok()]

        if command == CMD_GET_TARGET_STATUS:
            return [status_ok() if self.target_connected else status_error(ERROR_TARGET_CONNECT)]

        if command == CMD_GET_TARGET_CHIP_ID:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            return [make_frame(CMD_RSP_TARGET_CHIP_ID, self.chip_id.ljust(17, b"\x00"))]

        if command == CMD_READ_TARGET_MEMORY:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            if len(argument) < 8:
                return [status_error(ERROR_CRC)]
            address, size = struct.unpack_from("<II", argument, 0)
            size = min(size, PACKAGE_SIZE)
            offset = address - self.flash_base
            if 0 <= offset <= len(self.flash):
                data = bytes(self.flash[offset : offset + size])
            else:
                data = b""
            data = data.ljust(PACKAGE_SIZE, b"\x00")
            payload = struct.pack("<II", address, size) + data
            return [make_frame(CMD_RSP_TARGET_MEMORY, payload)]

        if command == CMD_ERASE_TARGET:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            self.flash[:] = b"\xFF" * len(self.flash)
            return [status_ok()]

        if command == CMD_ERASE_TARGET_SECTORS:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            if len(argument) < 8:
                return [status_error(ERROR_CRC)]
            address, size = struct.unpack_from("<II", argument, 0)
            offset = address - self.flash_base
            if 0 <= offset < len(self.flash):
                end = min(offset + size, len(self.flash))
                self.flash[offset:end] = b"\xFF" * (end - offset)
            return [status_ok()]

        if command == CMD_WRITE_TARGET_MEMORY_PREPARE:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            return [status_ok()]

        if command == CMD_WRITE_TARGET_MEMORY:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            if len(argument) < 8:
                return [status_error(ERROR_CRC)]
            address, size = struct.unpack_from("<II", argument, 0)
            data = argument[8 : 8 + size]
            offset = address - self.flash_base
            region = self.flash[offset : offset + size]
            if any(value != 0xFF for value in region):
                return [status_error(ERROR_WRITE_FLASH_DATA)]
            if 0 <= offset < len(self.flash):
                end = min(offset + size, len(self.flash))
                self.flash[offset:end] = data[: end - offset]
            return [status_ok()]

        if command == CMD_READ_TARGET_OPTION_BYTE:
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            payload = struct.pack("<I", len(self.option_byte)) + self.option_byte.ljust(1024, b"\x00")
            return [make_frame(CMD_RSP_TARGET_OPTION_BYTE, payload)]

        if command in (CMD_WRITE_TARGET_VENDOR_OPTION_BYTE, CMD_WRITE_TARGET_USER_OPTION_BYTE):
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            return [status_ok()]

        if command == CMD_TARGET_RESET:
            # A target reset does not end the online connection (golden: a
            # factory command after reset still reports target-connected).
            return [status_ok()]

        if command == CMD_GET_PROJECT_INFO:
            active = 1 if self.project_active and not self.project_disabled else 0
            if self.project_protocol == "blob":
                if not self.project_info_blob or self.project_info_offset >= len(self.project_info_blob):
                    if self.project_name_bytes:
                        project_name = self.project_name_bytes + b"\x00"
                    else:
                        project_name = _scenario_name_bytes(
                            self.project_scenario_name,
                            self.project_scenario_name_hex,
                            "demo.pkg",
                        )
                    self.project_info_blob = build_project_info_object(
                        active=bool(active),
                        project_size=self.project_size,
                        project_crc=self.project_crc,
                        project_name=project_name,
                        disable_readable=self.project_disable_readable,
                        option_byte_checksum=self.project_option_byte_checksum,
                        firmwares=self.project_firmwares,
                        total_checksum=self.project_total_checksum,
                    )
                    self.project_info_offset = 0
                total = len(self.project_info_blob)
                pack = self.project_info_blob[
                    self.project_info_offset:self.project_info_offset + PACKAGE_SIZE
                ]
                self.project_info_offset += len(pack)
                payload = struct.pack("<III", total, self.project_info_offset, len(pack)) + pack
                return [make_frame(CMD_RSP_BLOB_OBJECT_DATA, payload)]
            payload = struct.pack("<BII", active, self.project_size, self.project_crc)
            return [make_frame(CMD_RSP_PROJECT_INFO, payload)]

        if command == CMD_LOAD_PROJECT:
            if len(argument) < 24:
                return [status_error(ERROR_CRC)]
            password = argument[:16]
            size, crc = struct.unpack_from("<II", argument, 16)
            name = argument[24:].split(b"\x00", 1)[0]
            self.project_name = name.decode("utf-8", "replace")
            self.project_name_bytes = name
            self.project_info_blob = b""
            self.project_info_offset = 0
            self.load_expected = size
            self.load_crc = crc
            self.load_received = 0
            self.project_size = size
            self.project_crc = crc
            self.project_active = True
            self.project_disabled = False
            return [status_ok()]

        if command == CMD_LOAD_PROJECT_SEND:
            if len(argument) < 8:
                return [status_error(ERROR_CRC)]
            offset, size = struct.unpack_from("<II", argument, 0)
            self.load_received += size
            return [status_ok()]

        if command == CMD_DISABLE_PROJECT:
            self.project_active = False
            self.project_disabled = True
            self.project_info_blob = b""
            self.project_info_offset = 0
            return [status_ok()]

        if command == CMD_START_OFFLINE:
            if self.project_disabled or not self.project_active:
                return [status_error(ERROR_OFFLINE_DISABLE)]
            self._start_offline()
            return [status_ok()]

        if command == CMD_START_OFFLINE_WITH_BARCODE:
            if self.project_disabled or not self.project_active:
                return [status_error(ERROR_OFFLINE_DISABLE)]
            self._start_offline()
            return [status_ok()]

        if command == CMD_GET_OFFLINE_STATUS:
            return [self._offline_status_frame()]

        if command == CMD_SWITCH_OFFLINE_PROJECT:
            # Real PW200 firmware does not answer this command (golden sample).
            return []

        if command in (CMD_FACTORY_RUN_SRAM_FW, CMD_FACTORY_RUN_FLASH_FW):
            if not self.target_connected:
                return [status_error(ERROR_TARGET_CONNECT)]
            return [status_error(ERROR_FACTORY_TEST_DISABLE)]

        if command == CMD_BROADCAST:
            if len(argument) < 9:
                return [status_error(ERROR_CRC)]
            keep_frame, direction = struct.unpack_from("<Bi", argument, 0)
            size = struct.unpack_from("<I", argument, 5)[0]
            if direction not in (0, 1):
                return [status_error(ERROR_BROADCAST_DIR)]
            if direction == 1:
                return [status_error(ERROR_BROADCAST_DIR)]
            # CDC to UART broadcast has no immediate response from the device.
            return []

        if command == CMD_I2C_TRANSFER:
            # Extension command (chip-specific I2C pass-through). The response
            # always uses ATCmdRspI2cTransfer, including parameter errors and
            # unsupported-status reporting.
            try:
                request = parse_i2c_request(argument)
            except ValueError:
                result = I2cTransferResult(status=I2C_STATUS_INVALID_PARAMETER)
            else:
                result = self.i2c_bus.execute(
                    flags=request["flags"],
                    slave_address=request["slave_address"],
                    access_address=request["access_address"],
                    access_address_length=request["access_address_length"],
                    write_data=request["write_data"],
                    write_length=request["write_length"],
                    read_length=request["read_length"],
                    clock_khz=request["clock_khz"],
                    timeout_ms=request["timeout_ms"],
                    index=request["index"],
                )
            return [make_frame(CMD_RSP_I2C_TRANSFER, pack_i2c_response(result))]

        if command == CMD_READ_TARGET_CHECKSUM:
            # Extension command (chip-specific target checksum reading). For a
            # valid request the response always uses ATCmdRspTargetChecksum.
            if len(argument) < 8:
                return [make_frame(CMD_RSP_TARGET_CHECKSUM, struct.pack(
                    "<II", CHECKSUM_STATUS_INVALID_PARAMETER, 0))]
            timeout_ms, index = struct.unpack_from("<II", argument, 0)
            self.last_checksum_request = {
                "timeout_ms": timeout_ms,
                "index": index,
            }
            if not self.checksum_enabled:
                return [make_frame(CMD_RSP_TARGET_CHECKSUM, struct.pack(
                    "<II", CHECKSUM_STATUS_NOT_SUPPORTED, 0))]
            if timeout_ms > CHECKSUM_TIMEOUT_MAX_MS:
                return [make_frame(CMD_RSP_TARGET_CHECKSUM, struct.pack(
                    "<II", CHECKSUM_STATUS_INVALID_PARAMETER, 0))]
            effective_timeout = timeout_ms or CHECKSUM_TIMEOUT_DEFAULT_MS
            if self.checksum_delay_ms > 0:
                time.sleep(self.checksum_delay_ms / 1000.0)
                if self.checksum_delay_ms > effective_timeout:
                    return [make_frame(CMD_RSP_TARGET_CHECKSUM, struct.pack(
                        "<II", CHECKSUM_STATUS_TIMEOUT, 0))]
            status = self.checksum_status
            value = self.checksum_value if status == CHECKSUM_STATUS_OK else 0
            return [make_frame(CMD_RSP_TARGET_CHECKSUM, struct.pack(
                "<II", status, value))]

        if command == CMD_TARGET_POWER_ON_RESET:
            if len(argument) < 8:
                return [make_frame(CMD_RSP_TARGET_POWER_ON_RESET, struct.pack(
                    "<II", ACTION_STATUS_INVALID_PARAMETER, 0))]
            timeout_ms, index = struct.unpack_from("<II", argument, 0)
            self.last_power_on_reset_request = {
                "timeout_ms": timeout_ms,
                "index": index,
            }
            return [self._action_frame("power_on_reset",
                                       CMD_RSP_TARGET_POWER_ON_RESET,
                                       timeout_ms)]

        if command == CMD_TARGET_ENTER_TEST_MODE:
            if len(argument) < 12:
                return [make_frame(CMD_RSP_TARGET_ENTER_TEST_MODE, struct.pack(
                    "<II", ACTION_STATUS_INVALID_PARAMETER, 0))]
            timeout_ms, index, mode = struct.unpack_from("<III", argument, 0)
            self.last_enter_test_mode_request = {
                "timeout_ms": timeout_ms,
                "index": index,
                "mode": mode,
            }
            return [self._action_frame("enter_test_mode",
                                       CMD_RSP_TARGET_ENTER_TEST_MODE,
                                       timeout_ms)]

        if command == CMD_BUS_RECOVER:
            if len(argument) < 16:
                return [make_frame(CMD_RSP_BUS_RECOVER, struct.pack(
                    "<II", ACTION_STATUS_INVALID_PARAMETER, 0))]
            timeout_ms, index, bus, scl_pulses = struct.unpack_from(
                "<IIII", argument, 0)
            self.last_bus_recover_request = {
                "timeout_ms": timeout_ms,
                "index": index,
                "bus": bus,
                "scl_pulses": scl_pulses,
            }
            if scl_pulses > BUS_RECOVER_MAX_SCL_PULSES:
                return [make_frame(CMD_RSP_BUS_RECOVER, struct.pack(
                    "<II", ACTION_STATUS_INVALID_PARAMETER, 0))]
            return [self._action_frame("bus_recover", CMD_RSP_BUS_RECOVER,
                                       timeout_ms)]

        return [status_error(ERROR_CMD)]

    def _action_frame(self, action_name: str, response_command: int,
                      timeout_ms: int) -> bytes:
        """Build one target action response frame from the scenario state."""
        config = self.action_config[action_name]
        if not config["enabled"]:
            return make_frame(response_command, struct.pack(
                "<II", ACTION_STATUS_NOT_SUPPORTED, 0))
        if timeout_ms > ACTION_TIMEOUT_MAX_MS:
            return make_frame(response_command, struct.pack(
                "<II", ACTION_STATUS_INVALID_PARAMETER, 0))
        effective_timeout = timeout_ms or ACTION_TIMEOUT_DEFAULT_MS
        delay_ms = config["delay_ms"]
        if delay_ms > 0:
            time.sleep(delay_ms / 1000.0)
            if delay_ms > effective_timeout:
                return make_frame(response_command, struct.pack(
                    "<II", ACTION_STATUS_TIMEOUT, 0))
        return make_frame(response_command, struct.pack(
            "<II", config["status"], 0))

    def _start_offline(self) -> None:
        self.offline_state = "progress"
        self.offline_total = max(self.project_size, 1)
        self.offline_processed = 0
        self.offline_started_at = time.monotonic()

    def _offline_status_frame(self) -> bytes:
        if self.offline_state == "idle":
            return status_error(0xFFFF)
        if self.offline_state == "ok":
            return status_ok()
        if self.offline_state == "error":
            return status_error(self.offline_error)
        elapsed = time.monotonic() - self.offline_started_at
        processed = min(self.offline_total, int(elapsed * self.offline_speed))
        self.offline_processed = processed
        if processed >= self.offline_total:
            self.offline_state = "ok"
            self.target_connected = False
            return status_ok()
        return status_progress(processed, self.offline_total)


class SimulatorServer:
    def __init__(self, listen: str, scenario: dict) -> None:
        host, port = listen.rsplit(":", 1)
        self.address = (host, int(port))
        self.device = Device(scenario)
        self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.socket.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.socket.bind(self.address)
        self.socket.listen(8)
        self.running = True

    def serve_forever(self) -> None:
        print("device simulator listening on %s:%d" % self.address, flush=True)
        while self.running:
            try:
                connection, peer = self.socket.accept()
            except OSError:
                break
            threading.Thread(
                target=self._handle_client, args=(connection, peer), daemon=True
            ).start()

    def _handle_client(self, connection: socket.socket, peer) -> None:
        buffer = b""
        try:
            while self.running:
                data = connection.recv(4096)
                if not data:
                    break
                buffer += data
                frames, buffer = split_frames(buffer)
                for frame in frames:
                    for response in self.device.handle(frame):
                        connection.sendall(response)
        except OSError:
            pass
        finally:
            connection.close()

    def stop(self) -> None:
        self.running = False
        try:
            self.socket.close()
        except OSError:
            pass


def load_scenario(path: str) -> dict:
    if not path:
        return {}
    return json.loads(Path(path).read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--listen", default="127.0.0.1:19000")
    parser.add_argument("--scenario", default="")
    args = parser.parse_args()
    server = SimulatorServer(args.listen, load_scenario(args.scenario))
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.stop()
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
