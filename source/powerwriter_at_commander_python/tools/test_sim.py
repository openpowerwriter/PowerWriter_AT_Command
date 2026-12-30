#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    test_sim.py
# @brief   Simulator protocol and injection self-checks.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Exercise the device simulator over TCP, including fault injection.

Usage:
    python tools/test_sim.py
"""

from __future__ import annotations

import socket
import struct
import sys
import threading
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from device_sim import (  # noqa: E402
    SimulatorServer,
    make_frame,
    split_frames,
    frame_is_valid,
    STATUS_ERROR,
    ERROR_CMD,
    CMD_GET_WRITER_INFO,
    CMD_CONNECT_TARGET,
    CMD_GET_TARGET_STATUS,
    CMD_GET_TARGET_CHIP_ID,
    CMD_READ_TARGET_MEMORY,
    CMD_ERASE_TARGET,
    CMD_TARGET_RESET,
    CMD_GET_PROJECT_INFO,
    CMD_RSP_BLOB_OBJECT_DATA,
    CMD_READ_TARGET_CHECKSUM,
    CMD_RSP_TARGET_CHECKSUM,
    CHECKSUM_STATUS_OK,
    CHECKSUM_STATUS_INVALID_PARAMETER,
    CHECKSUM_STATUS_TIMEOUT,
    CHECKSUM_STATUS_NOT_SUPPORTED,
    CHECKSUM_STATUS_FAILED,
    CMD_TARGET_POWER_ON_RESET,
    CMD_RSP_TARGET_POWER_ON_RESET,
    CMD_TARGET_ENTER_TEST_MODE,
    CMD_RSP_TARGET_ENTER_TEST_MODE,
    CMD_BUS_RECOVER,
    CMD_RSP_BUS_RECOVER,
    ACTION_STATUS_OK,
    ACTION_STATUS_INVALID_PARAMETER,
    ACTION_STATUS_TIMEOUT,
    ACTION_STATUS_NOT_SUPPORTED,
    ACTION_STATUS_FAILED,
)
from renesas_i2c_sim import (  # noqa: E402
    CMD_I2C_TRANSFER,
    CMD_RSP_I2C_TRANSFER,
    I2C_FLAG_REPEATED_START,
    I2C_STATUS_ADDRESS_NACK,
    I2C_STATUS_INVALID_PARAMETER,
    I2C_STATUS_OK,
)

CMD_SEND_UNKNOWN = 999
FAILURES = []


def make_i2c_request(slave, access_address=0, access_address_length=0, write_data=b"",
                     read_length=0, flags=0, clock_khz=0, timeout_ms=0,
                     index=0):
    """Build an ATCmdI2cTransfer (501) request payload."""
    header = struct.pack("<9I", flags, slave, access_address_length, access_address,
                         len(write_data), read_length, clock_khz, timeout_ms,
                         index)
    return header + write_data


def i2c_response_fields(frames):
    """Decode an ATCmdRspI2cTransfer (502) frame.

    Returns (status, write_length, read_length, data) or None when the frame
    is malformed or has an unexpected command id.
    """
    if not frames or not frame_is_valid(frames[0]):
        return None
    length = struct.unpack_from("<I", frames[0], 4)[0]
    if struct.unpack_from("<i", frames[0], 8)[0] != CMD_RSP_I2C_TRANSFER:
        return None
    prop = frames[0][16 : length - 4]
    if len(prop) < 12:
        return None
    status, write_length, read_length = struct.unpack_from("<3I", prop, 0)
    return status, write_length, read_length, prop[12 : 12 + read_length]


def target_checksum_response_fields(frames):
    """Decode an ATCmdRspTargetChecksum (504) frame.

    Returns (status, checksum) or None when malformed or the wrong command id.
    """
    if not frames or not frame_is_valid(frames[0]):
        return None
    length = struct.unpack_from("<I", frames[0], 4)[0]
    if struct.unpack_from("<i", frames[0], 8)[0] != CMD_RSP_TARGET_CHECKSUM:
        return None
    prop = frames[0][16 : length - 4]
    if len(prop) != 8:
        return None
    return struct.unpack_from("<II", prop, 0)


def target_action_response_fields(frames, response_command):
    """Decode one fixed 8-byte target action response frame.

    Returns (status, reserved) or None when malformed or the wrong command id.
    """
    if not frames or not frame_is_valid(frames[0]):
        return None
    length = struct.unpack_from("<I", frames[0], 4)[0]
    if struct.unpack_from("<i", frames[0], 8)[0] != response_command:
        return None
    prop = frames[0][16 : length - 4]
    if len(prop) != 8:
        return None
    return struct.unpack_from("<II", prop, 0)


def read_raw(connection, timeout=0.6):
    connection.settimeout(timeout)
    try:
        data = connection.recv(65536)
    except socket.timeout:
        return b""
    connection.settimeout(0.05)
    while True:
        try:
            chunk = connection.recv(65536)
            if not chunk:
                break
            data += chunk
        except socket.timeout:
            break
    return data


def status_code(frames):
    if not frames or not frame_is_valid(frames[0]):
        return None
    length = struct.unpack_from("<I", frames[0], 4)[0]
    payload = frames[0][8 : length - 4]
    command, size = struct.unpack_from("<iI", payload, 0)
    if command != STATUS_ERROR:
        return None
    return struct.unpack_from("<I", payload, 8)[0]


def response_command(frames):
    if not frames or not frame_is_valid(frames[0]):
        return None
    length = struct.unpack_from("<I", frames[0], 4)[0]
    return struct.unpack_from("<i", frames[0], 8)[0]


def check(name, condition, detail=""):
    if condition:
        print("PASS %-28s %s" % (name, detail))
    else:
        FAILURES.append(name)
        print("FAIL %-28s %s" % (name, detail))


def open_connection(address):
    connection = socket.create_connection(address, timeout=2)
    connection.settimeout(1.0)
    return connection


def main():
    scenario = {
        "writer": {"oem": "PW200", "sn": "SIM0001", "hardware": "2.0",
                   "bootloader": "1.00.08", "interface": "1.01.64"},
        "project": {"active": True, "size": 1024, "crc32": 0x11223344},
        "target_connected": True,
        "injections": {
            "101": {"mode": "timeout"},
            "102": {"mode": "error", "code": 0x42, "times": 1},
            "100": {"mode": "wrong_type", "cmd": 2, "times": 1},
            "104": {"mode": "bad_crc"},
            "200": {"mode": "truncated"},
            "106": {"mode": "duplicate"},
            "114": {"mode": "garbage"},
        },
    }
    server = SimulatorServer("127.0.0.1:0", scenario)
    port = server.socket.getsockname()[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    address = ("127.0.0.1", port)
    print("simulator on", address)

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_GET_WRITER_INFO))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("writer-info", len(frames) == 1 and frame_is_valid(frames[0]),
              "frames=%d" % len(frames))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_GET_TARGET_STATUS))
        raw = read_raw(connection, timeout=0.5)
        check("inject-timeout", raw == b"", "bytes=%d" % len(raw))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_GET_TARGET_CHIP_ID))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-error-once", status_code(frames) == 0x42,
              "code=%s" % status_code(frames))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_CONNECT_TARGET))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-wrong-type", response_command(frames) == 2,
              "cmd=%s" % response_command(frames))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_READ_TARGET_MEMORY,
                                      struct.pack("<II", 0x08000000, 16)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-bad-crc",
              len(frames) == 1 and not frame_is_valid(frames[0]),
              "frames=%d" % len(frames))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_GET_PROJECT_INFO))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-truncated", len(raw) > 0 and len(frames) == 0,
              "raw=%d frames=%d" % (len(raw), len(frames)))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_ERASE_TARGET))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-duplicate", len(frames) == 2, "frames=%d" % len(frames))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_RESET))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("inject-garbage", len(raw) > 0 and len(frames) == 0,
              "raw=%d frames=%d" % (len(raw), len(frames)))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_SEND_UNKNOWN))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("unsupported-command", status_code(frames) == ERROR_CMD,
              "code=%s" % status_code(frames))

    with open_connection(address) as connection:
        broken = bytearray(make_frame(CMD_GET_PROJECT_INFO))
        broken[-1] ^= 0xFF
        connection.sendall(bytes(broken))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("bad-request-crc", status_code(frames) == 1,
              "code=%s" % status_code(frames))

    server.device.target_connected = True
    server.device.flash[0:16] = bytes(range(16))
    with open_connection(address) as connection:
        argument = struct.pack("<II", 0x08000000, 16) + bytes(16).ljust(256, b"\x00")
        connection.sendall(make_frame(109, argument))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("write-not-erased", status_code(frames) == 0x18,
              "code=%s" % status_code(frames))

    server.device.project_disabled = True
    server.device.project_active = False
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_CONNECT_TARGET))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        check("connect-disabled", status_code(frames) == 0x24,
              "code=%s" % status_code(frames))

    # I2C pass-through extension: write and read the Renesas scratch register.
    with open_connection(address) as connection:
        request = make_i2c_request(
            slave=0x49, access_address=0x10, access_address_length=1, write_data=b"\x5A",
            index=0x12345678)
        connection.sendall(make_frame(CMD_I2C_TRANSFER, request))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-write-scratch-register",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_OK and response[1] == 1
              and response[2] == 0,
              "response=%r" % (response,))

    with open_connection(address) as connection:
        request = make_i2c_request(
            slave=0x49, access_address=0x10, access_address_length=1, read_length=1,
            flags=I2C_FLAG_REPEATED_START)
        connection.sendall(make_frame(CMD_I2C_TRANSFER, request))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-read-scratch-register",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_OK and response[2] == 1
              and response[3] == b"\x5A",
              "response=%r" % (response,))

    with open_connection(address) as connection:
        request = make_i2c_request(
            slave=0x21, access_address=0x10, access_address_length=1, write_data=b"\x01")
        connection.sendall(make_frame(CMD_I2C_TRANSFER, request))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-address-nack",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_ADDRESS_NACK,
              "response=%r" % (response,))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_I2C_TRANSFER, b"\x00" * 16))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-truncated-request",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_INVALID_PARAMETER,
              "response=%r" % (response,))

    with open_connection(address) as connection:
        request = struct.pack("<9I", 0, 0x49, 9, 0, 300, 0, 0, 0, 0)
        connection.sendall(make_frame(CMD_I2C_TRANSFER, request))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-oversized-write",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_INVALID_PARAMETER,
              "response=%r" % (response,))

    with open_connection(address) as connection:
        request = make_i2c_request(
            slave=0x49, access_address=0x10, access_address_length=1, read_length=2,
            flags=0x04)
        connection.sendall(make_frame(CMD_I2C_TRANSFER, request))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = i2c_response_fields(frames)
        check("i2c-invalid-flags",
              len(frames) == 1 and response is not None
              and response[0] == I2C_STATUS_INVALID_PARAMETER,
              "response=%r" % (response,))

    # Target checksum extension (503/504): valid requests, malformed requests,
    # failure statuses and timeout behavior.
    checksum_cases = [
        ("checksum-success", struct.pack("<II", 3000, 0x12345678),
         CHECKSUM_STATUS_OK, 0x12345678),
        ("checksum-default-timeout-index", struct.pack("<II", 0, 0),
         CHECKSUM_STATUS_OK, 0x12345678),
        ("checksum-truncated-request", b"\x00" * 4,
         CHECKSUM_STATUS_INVALID_PARAMETER, 0),
        ("checksum-timeout-too-large", struct.pack("<II", 120001, 0),
         CHECKSUM_STATUS_INVALID_PARAMETER, 0),
    ]
    for name, argument, expected_status, expected_checksum in checksum_cases:
        with open_connection(address) as connection:
            connection.sendall(make_frame(CMD_READ_TARGET_CHECKSUM, argument))
            raw = read_raw(connection)
            frames, _ = split_frames(raw)
            response = target_checksum_response_fields(frames)
            check(name,
                  len(frames) == 1 and response is not None
                  and response[0] == expected_status
                  and response[1] == expected_checksum,
                  "response=%r" % (response,))

    server.device.checksum_value = 0xCAFEBABE
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_READ_TARGET_CHECKSUM,
                                      struct.pack("<II", 5000, 7)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_checksum_response_fields(frames)
        check("checksum-custom-value",
              response == (CHECKSUM_STATUS_OK, 0xCAFEBABE),
              "response=%r" % (response,))
        check("checksum-index-recorded",
              server.device.last_checksum_request
              == {"timeout_ms": 5000, "index": 7},
              "request=%r" % (server.device.last_checksum_request,))

    server.device.checksum_status = CHECKSUM_STATUS_FAILED
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_READ_TARGET_CHECKSUM,
                                      struct.pack("<II", 3000, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_checksum_response_fields(frames)
        check("checksum-failed-status",
              response == (CHECKSUM_STATUS_FAILED, 0),
              "response=%r" % (response,))
    server.device.checksum_status = CHECKSUM_STATUS_OK

    server.device.checksum_enabled = False
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_READ_TARGET_CHECKSUM,
                                      struct.pack("<II", 3000, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_checksum_response_fields(frames)
        check("checksum-not-supported",
              response == (CHECKSUM_STATUS_NOT_SUPPORTED, 0),
              "response=%r" % (response,))
    server.device.checksum_enabled = True

    server.device.checksum_delay_ms = 30
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_READ_TARGET_CHECKSUM,
                                      struct.pack("<II", 1, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_checksum_response_fields(frames)
        check("checksum-timeout-status",
              response == (CHECKSUM_STATUS_TIMEOUT, 0),
              "response=%r" % (response,))
    server.device.checksum_delay_ms = 0

    # Target action extensions (505..510): fixed request layouts, response
    # layouts, validation, support flags and timeout behavior.
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_POWER_ON_RESET,
                                      struct.pack("<II", 3000, 0x2A)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(
            frames, CMD_RSP_TARGET_POWER_ON_RESET)
        check("action-power-on-reset",
              len(frames) == 1 and response == (ACTION_STATUS_OK, 0),
              "response=%r" % (response,))
        check("action-power-on-reset-recorded",
              server.device.last_power_on_reset_request
              == {"timeout_ms": 3000, "index": 0x2A},
              "request=%r" % (server.device.last_power_on_reset_request,))

    for name, command, rsp_cmd, argument in [
        ("action-power-on-reset-truncated", CMD_TARGET_POWER_ON_RESET,
         CMD_RSP_TARGET_POWER_ON_RESET, b"\x00" * 4),
        ("action-enter-test-mode-truncated", CMD_TARGET_ENTER_TEST_MODE,
         CMD_RSP_TARGET_ENTER_TEST_MODE, b"\x00" * 8),
        ("action-bus-recover-truncated", CMD_BUS_RECOVER,
         CMD_RSP_BUS_RECOVER, b"\x00" * 12),
    ]:
        with open_connection(address) as connection:
            connection.sendall(make_frame(command, argument))
            raw = read_raw(connection)
            frames, _ = split_frames(raw)
            response = target_action_response_fields(frames, rsp_cmd)
            check(name,
                  len(frames) == 1
                  and response == (ACTION_STATUS_INVALID_PARAMETER, 0),
                  "response=%r" % (response,))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_POWER_ON_RESET,
                                      struct.pack("<II", 120001, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(
            frames, CMD_RSP_TARGET_POWER_ON_RESET)
        check("action-timeout-too-large",
              response == (ACTION_STATUS_INVALID_PARAMETER, 0),
              "response=%r" % (response,))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_ENTER_TEST_MODE,
                                      struct.pack("<III", 4000, 7, 5)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(
            frames, CMD_RSP_TARGET_ENTER_TEST_MODE)
        check("action-enter-test-mode",
              len(frames) == 1 and response == (ACTION_STATUS_OK, 0),
              "response=%r" % (response,))
        check("action-enter-test-mode-recorded",
              server.device.last_enter_test_mode_request
              == {"timeout_ms": 4000, "index": 7, "mode": 5},
              "request=%r" % (server.device.last_enter_test_mode_request,))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_BUS_RECOVER,
                                      struct.pack("<IIII", 5000, 8, 2, 12)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(frames, CMD_RSP_BUS_RECOVER)
        check("action-bus-recover",
              len(frames) == 1 and response == (ACTION_STATUS_OK, 0),
              "response=%r" % (response,))
        check("action-bus-recover-recorded",
              server.device.last_bus_recover_request
              == {"timeout_ms": 5000, "index": 8, "bus": 2, "scl_pulses": 12},
              "request=%r" % (server.device.last_bus_recover_request,))

    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_BUS_RECOVER,
                                      struct.pack("<IIII", 3000, 0, 0, 256)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(frames, CMD_RSP_BUS_RECOVER)
        check("action-bus-recover-scl-range",
              response == (ACTION_STATUS_INVALID_PARAMETER, 0),
              "response=%r" % (response,))

    server.device.action_config["enter_test_mode"]["enabled"] = False
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_ENTER_TEST_MODE,
                                      struct.pack("<III", 3000, 0, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(
            frames, CMD_RSP_TARGET_ENTER_TEST_MODE)
        check("action-disabled",
              response == (ACTION_STATUS_NOT_SUPPORTED, 0),
              "response=%r" % (response,))
    server.device.action_config["enter_test_mode"]["enabled"] = True

    server.device.action_config["power_on_reset"]["status"] = ACTION_STATUS_FAILED
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_TARGET_POWER_ON_RESET,
                                      struct.pack("<II", 3000, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(
            frames, CMD_RSP_TARGET_POWER_ON_RESET)
        check("action-failed-status",
              response == (ACTION_STATUS_FAILED, 0),
              "response=%r" % (response,))
    server.device.action_config["power_on_reset"]["status"] = ACTION_STATUS_OK

    server.device.action_config["bus_recover"]["delay_ms"] = 30
    with open_connection(address) as connection:
        connection.sendall(make_frame(CMD_BUS_RECOVER,
                                      struct.pack("<IIII", 1, 0, 0, 0)))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        response = target_action_response_fields(frames, CMD_RSP_BUS_RECOVER)
        check("action-timeout-status",
              response == (ACTION_STATUS_TIMEOUT, 0),
              "response=%r" % (response,))
    server.device.action_config["bus_recover"]["delay_ms"] = 0

    server.stop()

    # Extended offline project info (ATCmdRspBlobObjectData = 207).
    blob_scenario = {
        "writer": {"oem": "PWX1", "sn": "SIM0001"},
        "project": {
            "protocol": "blob",
            "active": True,
            "size": 23602,
            "crc32": 0xFAFEF9BE,
            "name": "测试工程.pkg",
            "disable_readable": 1,
            "option_byte_checksum": "0x11223344",
            "total_checksum": "0x1122334455667788",
            "firmwares": [
                {
                    "name": "应用固件_" + "x" * 220 + ".bin",
                    "flash_addr": "0x08000000",
                    "flash_size": 0x4000,
                    "origin_data_crc32": "0x12345678",
                    "origin_data_checksum": "0x0102030405060708",
                },
            ],
        },
    }
    blob_server = SimulatorServer("127.0.0.1:0", blob_scenario)
    blob_port = blob_server.socket.getsockname()[1]
    threading.Thread(target=blob_server.serve_forever, daemon=True).start()
    blob_address = ("127.0.0.1", blob_port)
    chunks = []
    first_sended = None
    with open_connection(blob_address) as connection:
        for _iteration in range(16):
            connection.sendall(make_frame(CMD_GET_PROJECT_INFO))
            raw = read_raw(connection)
            frames, _ = split_frames(raw)
            if len(frames) != 1 or not frame_is_valid(frames[0]):
                break
            length = struct.unpack_from("<I", frames[0], 4)[0]
            command = struct.unpack_from("<i", frames[0], 8)[0]
            payload = frames[0][16:length - 4]
            if command != CMD_RSP_BLOB_OBJECT_DATA or len(payload) < 12:
                break
            total, sended, pack_size = struct.unpack_from("<III", payload, 0)
            if first_sended is None:
                first_sended = sended
            chunks.append(payload[12:12 + pack_size])
            if sended == total:
                break
    blob = b"".join(chunks)
    check("project-info-blob-chunks",
          len(chunks) >= 1 and len(blob) >= 28 and first_sended == len(chunks[0]),
          "chunks=%d bytes=%d" % (len(chunks), len(blob)))
    project_name_len = struct.unpack_from("<H", blob, 2)[0]
    check("project-info-blob-name",
          blob[28:28 + project_name_len] == "测试工程.pkg".encode("utf-8") + b"\x00",
          "name_len=%d" % project_name_len)
    check("project-info-blob-header",
          blob[0] == 1 and blob[1] == 1
          and struct.unpack_from("<I", blob, 4)[0] == 23602
          and struct.unpack_from("<Q", blob, 20)[0] == 0x1122334455667788,
          "activate=%d readable=%d" % (blob[0], blob[1]))
    # A completed object restarts from the first chunk when requested again.
    with open_connection(blob_address) as connection:
        connection.sendall(make_frame(CMD_GET_PROJECT_INFO))
        raw = read_raw(connection)
        frames, _ = split_frames(raw)
        restarted = None
        if len(frames) == 1 and frame_is_valid(frames[0]):
            length = struct.unpack_from("<I", frames[0], 4)[0]
            payload = frames[0][16:length - 4]
            if struct.unpack_from("<i", frames[0], 8)[0] == CMD_RSP_BLOB_OBJECT_DATA:
                restarted = struct.unpack_from("<I", payload, 4)[0]
        check("project-info-blob-restart", restarted == first_sended,
              "sended=%r first=%r" % (restarted, first_sended))
    blob_server.stop()

    if FAILURES:
        print("FAILED:", ", ".join(FAILURES))
        return 1
    print("all simulator checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
