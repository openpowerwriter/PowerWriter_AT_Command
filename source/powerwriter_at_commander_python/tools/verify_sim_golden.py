#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    verify_sim_golden.py
# @brief   Validate the simulator against golden frames.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Validate the device simulator against golden frames from a real PW200.

Initial device state is learned from the golden safe cases (writer info,
config, chip id, option byte, flash fragments, project info). Each golden
file is replayed as one session; every simulated response is compared with
the captured response.

Usage:
    python tools/verify_sim_golden.py --golden ../_device_test_internal/golden_frames
"""

from __future__ import annotations

import argparse
import glob
import json
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from device_sim import (  # noqa: E402
    Device,
    STATUS_ERROR,
    STATUS_OK,
    STATUS_PROGRESS,
    CMD_RSP_WRITER_INFO,
    CMD_RSP_WRITER_CFG,
    CMD_RSP_TARGET_CHIP_ID,
    CMD_RSP_TARGET_MEMORY,
    CMD_RSP_TARGET_OPTION_BYTE,
    CMD_RSP_PROJECT_INFO,
    CMD_BROADCAST,
    frame_is_valid,
)


def parse_frame(raw: bytes):
    length = struct.unpack_from("<I", raw, 4)[0]
    command, size = struct.unpack_from("<iI", raw, 8)
    argument = raw[16 : length - 4]
    return command, argument


def load_records(directory: Path):
    files = sorted(glob.glob(str(directory / "real_*.jsonl")))
    sessions = []
    for path in files:
        records = [json.loads(line) for line in Path(path).read_text(encoding="utf-8").splitlines() if line.strip()]
        sessions.append((Path(path), records))
    return sessions


def extract_state(records):
    """Learn the device's initial state from the safe golden cases."""
    state = {"flash_segments": []}
    for record in records:
        if record["rx_frames"]:
            command, argument = parse_frame(bytes.fromhex(record["rx_frames"][0]))
        else:
            continue
        if record["case"] == "info" and command == CMD_RSP_WRITER_INFO:
            state["oem"] = argument[0:8].rstrip(b"\x00").decode("ascii", "replace")
            state["sn"] = argument[8:40].rstrip(b"\x00").decode("ascii", "replace")
            state["hardware"] = argument[40:48].rstrip(b"\x00").decode("ascii", "replace")
            state["bootloader"] = argument[48:56].rstrip(b"\x00").decode("ascii", "replace")
            state["interface"] = argument[56:64].rstrip(b"\x00").decode("ascii", "replace")
        elif record["case"] == "config" and command == CMD_RSP_WRITER_CFG:
            state["config_hex"] = argument.hex()
        elif record["case"] == "id" and command == CMD_RSP_TARGET_CHIP_ID:
            state["chip_id_hex"] = argument.hex()
        elif record["case"] == "ob-read" and command == CMD_RSP_TARGET_OPTION_BYTE:
            size = struct.unpack_from("<I", argument, 0)[0]
            state["ob_hex"] = argument[4 : 4 + size].hex()
        elif record["case"] in ("read-vector", "read-sector") and command == CMD_RSP_TARGET_MEMORY:
            address, size = struct.unpack_from("<II", argument, 0)
            state["flash_segments"].append((address, argument[8 : 8 + size]))
        elif record["case"] == "project-info" and command == CMD_RSP_PROJECT_INFO:
            active, size, crc = struct.unpack_from("<BII", argument, 0)
            state.setdefault("project", {})
            state["project"].update({"active": bool(active), "size": size, "crc32": crc})
    return state


def build_scenario(state):
    flash = bytearray(b"\xFF" * 0x20000)
    for address, data in state.get("flash_segments", []):
        offset = address - 0x08000000
        flash[offset : offset + len(data)] = data
    return {
        "writer": {
            "oem": state.get("oem", "PW200"),
            "sn": state.get("sn", ""),
            "hardware": state.get("hardware", "2.0"),
            "bootloader": state.get("bootloader", "1.00.08"),
            "interface": state.get("interface", "1.01.64"),
        },
        "config_hex": state.get("config_hex", ""),
        "chip_id_hex": state.get("chip_id_hex", ""),
        "ob_hex": state.get("ob_hex", ""),
        "flash_hex": bytes(flash).hex(),
        "project": state.get("project", {}),
        "target_connected": True,
    }


def responses_match(expected: bytes, actual: bytes) -> bool:
    if not frame_is_valid(expected) or not frame_is_valid(actual):
        return expected == actual
    command_e, argument_e = parse_frame(expected)
    command_a, argument_a = parse_frame(actual)
    if command_e != command_a:
        return False
    if command_e == STATUS_ERROR:
        return struct.unpack_from("<I", argument_e, 0)[0] == struct.unpack_from("<I", argument_a, 0)[0]
    if command_e == STATUS_OK:
        return True
    if command_e == STATUS_PROGRESS:
        return argument_e[:8] == argument_a[:8]
    if command_e in (CMD_RSP_WRITER_INFO, CMD_RSP_WRITER_CFG, CMD_RSP_TARGET_CHIP_ID, CMD_RSP_PROJECT_INFO):
        return argument_e == argument_a
    if command_e == CMD_RSP_TARGET_MEMORY:
        address_e, size_e = struct.unpack_from("<II", argument_e, 0)
        address_a, size_a = struct.unpack_from("<II", argument_a, 0)
        if (address_e, size_e) != (address_a, size_a):
            return False
        return argument_e[8 : 8 + size_e] == argument_a[8 : 8 + size_a]
    if command_e == CMD_RSP_TARGET_OPTION_BYTE:
        size_e = struct.unpack_from("<I", argument_e, 0)[0]
        size_a = struct.unpack_from("<I", argument_a, 0)[0]
        return size_e == size_a and argument_e[4 : 4 + size_e] == argument_a[4 : 4 + size_a]
    return argument_e == argument_a


def verify_session(path: Path, records, scenario):
    device = Device(scenario)
    passed = 0
    failed = 0
    details = []
    for record in records:
        expected = [bytes.fromhex(frame) for frame in record["rx_frames"]]
        actual = []
        for frame_hex in record["tx_frames"]:
            actual.extend(device.handle(bytes.fromhex(frame_hex)))
        ok = len(expected) == len(actual) and all(
            responses_match(e, a) for e, a in zip(expected, actual)
        )
        if ok:
            passed += 1
        else:
            failed += 1
            details.append(
                "%s: expected %d frames, got %d%s"
                % (record["case"], len(expected), len(actual),
                   "" if len(expected) == len(actual) else " (count mismatch)")
            )
    return passed, failed, details


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--golden", default=str(ROOT.parent / "_device_test_internal" / "golden_frames"))
    args = parser.parse_args()
    sessions = load_records(Path(args.golden))
    if not sessions:
        print("no golden files found in", args.golden)
        return 2

    # Learn the initial state from the safe session (first file).
    state = extract_state(sessions[0][1])
    scenario = build_scenario(state)
    print("initial state: oem=%s sn=%s project=%s" % (
        state.get("oem"), state.get("sn"), state.get("project")))

    total_passed = 0
    total_failed = 0
    for path, records in sessions:
        passed, failed, details = verify_session(path, records, scenario)
        total_passed += passed
        total_failed += failed
        print("== %s: %d passed, %d failed" % (path.name, passed, failed))
        for line in details:
            print("   -", line)
    print("total: %d passed, %d failed" % (total_passed, total_failed))
    return 0 if total_failed == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
