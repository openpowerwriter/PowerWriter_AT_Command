#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    capture_golden.py
# @brief   Frame-level golden capture from a real device.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Capture real-device AT frames for the simulator golden corpus.

The serial transport is wrapped so that every outgoing write (one complete AT
frame produced by the C core) and every incoming byte are recorded with
timestamps. Received bytes are reassembled into POWERWRITER_AT frames. Each case is
written as one JSONL line and can be replayed by the device simulator.

Usage:
    python tools/capture_golden.py --port COM23 --safe
    python tools/capture_golden.py --port COM23 --safe --destructive
    python tools/capture_golden.py --port COM23 --safe --destructive --offline
    python tools/capture_golden.py --port COM23 --case info,connect,status

The default output directory is ../../_device_test_internal/golden_frames,
which is git-ignored.
"""

from __future__ import annotations

import argparse
import json
import struct
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))

from powerwriter_at import PowerWriterAT, ResetType  # noqa: E402
from powerwriter_at.transport import SerialTransport  # noqa: E402

DEFAULT_OUT = ROOT.parent / "_device_test_internal" / "golden_frames"
GOLDEN_BIN = ROOT.parent / "_device_test_internal" / "test_assets" / "golden_pattern_4k.bin"
SAMPLE_PKG = ROOT.parent.parent / "samples" / "sample_project.pkg"


def split_frames(buffer: bytes):
    """Split a byte stream into complete POWERWRITER_AT frames.

    The length field covers the whole frame (magic + length + payload + crc),
    for both plaintext and encrypted frames.
    """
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


class Recorder:
    def __init__(self) -> None:
        self.tx_frames = []
        self.rx_frames = []
        self.rx_pending = b""
        self.first_rx = None
        self.last_rx = None

    def add_tx(self, data: bytes) -> None:
        frames, remainder = split_frames(bytes(data))
        self.tx_frames.extend(frames)
        if remainder:
            # A partial write should not happen; keep it visible if it does.
            self.tx_frames.append(remainder)

    def add_rx(self, data: bytes) -> None:
        now = time.monotonic()
        if self.first_rx is None:
            self.first_rx = now
        self.last_rx = now
        self.rx_pending += bytes(data)
        frames, self.rx_pending = split_frames(self.rx_pending)
        self.rx_frames.extend(frames)

    def finish(self) -> None:
        if self.rx_pending:
            self.rx_frames.append(self.rx_pending)
            self.rx_pending = b""


class RecordingTransport(SerialTransport):
    def __init__(self, port: str, baudrate: int, on_bytes, recorder: Recorder) -> None:
        self.recorder = recorder
        super().__init__(port, baudrate, on_bytes)

    def write(self, data: bytes) -> None:
        self.recorder.add_tx(bytes(data))
        super().write(data)


def open_client(port: str, baudrate: int, recorder: Recorder) -> PowerWriterAT:
    client = PowerWriterAT()
    factory = lambda feed: RecordingTransport(  # noqa: E731
        port, baudrate, lambda data: (recorder.add_rx(data), feed(data))[1], recorder
    )
    client.open_transport(factory, description="recording serial %s @ %d" % (port, baudrate))
    return client


def case_info(client):
    info = client.get_writer_info()
    return {"info": {"oem": info.oem, "sn": info.sn,
                     "hardware": info.hardware_version,
                     "bootloader": info.bootloader_version,
                     "interface": info.interface_version}}


def case_config(client):
    config = client.get_writer_config()
    return {"config": config.to_dict() if hasattr(config, "to_dict") else repr(config)}


def case_connect(client):
    client.target_connect()
    return {}


def case_status(client):
    return {"connected": client.target_status()}


def case_id(client):
    chip = client.target_get_id()
    return {"chip_id": chip.hex, "value": chip.value}


def case_read_vector(client):
    return {"data": client.target_read(0x08000000, 64).hex()}


def case_read_sector(client):
    return {"data": client.target_read(0x08001000, 256).hex()}


def case_ob_read(client):
    return {"ob": client.target_read_ob().data.hex()}


def case_project_info(client):
    info = client.project_info()
    return {"active": info.active, "size": info.size, "crc32": info.crc32}


def case_offline_status(client):
    status = client.offline_status()
    return {"state": status.state.name, "error": status.error_code}


def case_write_prepare(client):
    client.target_write_prepare(256)
    return {}


def case_write_256(client):
    payload = GOLDEN_BIN.read_bytes()[:256]
    client.target_write(0x08001000, payload, prepare=True)
    return {"sha256_prefix": payload.hex()[:32]}


def case_erase_sector(client):
    client.target_erase_sector(0x08001000, 1024)
    return {}


def case_ob_write_vendor(client):
    client.target_write_vendor_ob()
    return {}


def case_ob_write_user(client):
    client.target_write_user_ob()
    return {}


def case_reset(client):
    client.target_reset(ResetType.HW_CORE_RESET)
    return {}


def case_broadcast_no_wait(client):
    client.broadcast(b"hello", wait_rsp=False)
    return {}


def case_broadcast_wait(client):
    client.broadcast(b"hello", wait_rsp=True, timeout_ms=3000)
    return {}


def case_broadcast_uart2cdc(client):
    client.broadcast(b"hello", direction=1, wait_rsp=True, timeout_ms=1000)
    return {}


def case_factory_sram(client):
    client.factory_run_sram_fw()
    return {}


def case_factory_flash(client):
    client.factory_run_flash_fw()
    return {}


def case_project_disable(client):
    client.project_disable()
    return {}


def case_project_load(client):
    data = SAMPLE_PKG.read_bytes()
    client.project_load("sample_project.pkg", data, password="")
    return {"size": len(data)}


def case_project_switch(client):
    client.project_switch("sample_project.pkg", password="", reload=True)
    return {}


def case_offline_start(client):
    client.offline_start()
    return {}


def case_sleep(client):
    time.sleep(0.1)
    return {}


CASES = {
    "info": case_info,
    "config": case_config,
    "connect": case_connect,
    "status": case_status,
    "id": case_id,
    "read-vector": case_read_vector,
    "read-sector": case_read_sector,
    "ob-read": case_ob_read,
    "project-info": case_project_info,
    "offline-status": case_offline_status,
    "write-prepare": case_write_prepare,
    "write-256": case_write_256,
    "erase-sector": case_erase_sector,
    "ob-write-vendor": case_ob_write_vendor,
    "ob-write-user": case_ob_write_user,
    "reset": case_reset,
    "broadcast-no-wait": case_broadcast_no_wait,
    "broadcast-wait": case_broadcast_wait,
    "broadcast-uart2cdc": case_broadcast_uart2cdc,
    "factory-sram": case_factory_sram,
    "factory-flash": case_factory_flash,
    "project-disable": case_project_disable,
    "project-load": case_project_load,
    "project-switch": case_project_switch,
    "offline-start": case_offline_start,
}

SAFE = ["info", "config", "connect", "status", "id", "read-vector",
        "read-sector", "ob-read", "project-info", "offline-status"]
DESTRUCTIVE = ["write-prepare", "write-256", "erase-sector", "ob-write-vendor",
               "ob-write-user", "reset", "broadcast-no-wait", "broadcast-wait",
               "broadcast-uart2cdc", "factory-sram", "factory-flash"]
OFFLINE = ["project-disable", "project-info", "connect", "project-load",
           "project-info", "project-switch", "offline-start"]


def run_case(port: str, baudrate: int, name: str, retries: int = 3) -> dict:
    recorder = Recorder()
    started = time.monotonic()
    error = ""
    result = {}
    client = None
    for attempt in range(retries):
        try:
            client = open_client(port, baudrate, recorder)
            break
        except Exception as exc:
            error = str(exc)
            time.sleep(1.0)
    if client is None:
        return {"case": name, "error": error, "tx_frames": [], "rx_frames": [],
                "elapsed_ms": int((time.monotonic() - started) * 1000)}
    try:
        result = CASES[name](client)
    except Exception as exc:
        error = str(exc)
    finally:
        client.close()
        recorder.finish()
    elapsed = int((time.monotonic() - started) * 1000)
    return {
        "case": name,
        "timestamp": datetime.now(timezone.utc).isoformat(),
        "elapsed_ms": elapsed,
        "error": error,
        "result": result,
        "tx_frames": [f.hex() for f in recorder.tx_frames],
        "rx_frames": [f.hex() for f in recorder.rx_frames],
        "rx_gap_ms": (int((recorder.last_rx - recorder.first_rx) * 1000)
                      if recorder.first_rx and recorder.last_rx else None),
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True)
    parser.add_argument("--baud", type=int, default=9600)
    parser.add_argument("--out", default=str(DEFAULT_OUT))
    parser.add_argument("--safe", action="store_true", help="Run safe cases")
    parser.add_argument("--destructive", action="store_true", help="Run destructive cases")
    parser.add_argument("--offline", action="store_true", help="Run offline project cases")
    parser.add_argument("--case", help="Comma separated case names (overrides groups)")
    parser.add_argument("--retries", type=int, default=3)
    args = parser.parse_args()

    if args.case:
        names = [n.strip() for n in args.case.split(",") if n.strip()]
    else:
        names = []
        if args.safe:
            names += SAFE
        if args.destructive:
            names += DESTRUCTIVE
        if args.offline:
            names += OFFLINE
    if not names:
        parser.error("select --safe/--destructive/--offline or --case")
    unknown = [n for n in names if n not in CASES]
    if unknown:
        parser.error("unknown cases: %s" % ", ".join(unknown))

    out_dir = Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)
    out_path = out_dir / ("real_%s.jsonl" % datetime.now().strftime("%Y%m%d_%H%M%S"))

    print("port=%s baud=%d cases=%d -> %s" % (args.port, args.baud, len(names), out_path))
    for index, name in enumerate(names, 1):
        record = run_case(args.port, args.baud, name, retries=args.retries)
        with out_path.open("a", encoding="utf-8") as handle:
            handle.write(json.dumps(record, ensure_ascii=False) + "\n")
        print("[%d/%d] %-22s tx=%-3d rx=%-3d %6dms %s" % (
            index, len(names), name, len(record["tx_frames"]),
            len(record["rx_frames"]), record["elapsed_ms"],
            record["error"][:90]))
        time.sleep(0.2)
    print("done:", out_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
