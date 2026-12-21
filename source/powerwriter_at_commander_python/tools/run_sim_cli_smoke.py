#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    run_sim_cli_smoke.py
# @brief   Run the Python CLI against the simulator.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Run the Python CLI against the TCP device simulator.

This is the first end-to-end link of the comparison harness: the CLI is
executed as a subprocess exactly as a user would run it, while the simulator
provides a deterministic device over TCP.

Usage:
    python tools/run_sim_cli_smoke.py
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from device_sim import SimulatorServer  # noqa: E402
from verify_sim_golden import load_records, extract_state, build_scenario  # noqa: E402

CLI = ROOT / "powerwriter_at_cli.py"
GOLDEN_DIR = ROOT.parent / "_device_test_internal" / "golden_frames"
SAMPLE_PKG = ROOT.parent.parent / "samples" / "sample_project.pkg"


def run_cli(port, arguments, expected_codes, must_contain=(), must_not_contain=()):
    command = [sys.executable, str(CLI), "--port", port] + list(arguments)
    process = subprocess.run(
        command,
        cwd=str(ROOT),
        capture_output=True,
        text=True,
        encoding="utf-8",
        errors="replace",
        timeout=120,
    )
    output = process.stdout + process.stderr
    problems = []
    if process.returncode not in expected_codes:
        problems.append("exit=%d (expected %s)" % (process.returncode, expected_codes))
    for text in must_contain:
        if text not in output:
            problems.append("missing %r" % text)
    for text in must_not_contain:
        if text in output:
            problems.append("unexpected %r" % text)
    return process.returncode, output, problems


def main():
    sessions = load_records(GOLDEN_DIR)
    if sessions:
        state = extract_state(sessions[0][1])
        scenario = build_scenario(state)
    else:
        # CI and release builds do not ship the internal golden captures.
        # The simulator's defaults provide the same PW200 identity, blank
        # configuration and erased flash needed by this smoke test.
        print("golden frames not found; using default simulator scenario")
        scenario = build_scenario({})
    server = SimulatorServer("127.0.0.1:0", scenario)
    port_number = server.socket.getsockname()[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = "tcp://127.0.0.1:%d" % port_number
    print("simulator:", port)

    test_bin = Path(tempfile.gettempdir()) / "powerwriter_at_sim_write.bin"
    test_bin.write_bytes(bytes((index * 7 + 3) & 0xFF for index in range(256)))

    failures = []

    def check(name, arguments, expected_codes, must_contain=(), must_not_contain=()):
        code, output, problems = run_cli(
            port, arguments, expected_codes, must_contain, must_not_contain
        )
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-26s exit=%d %s" % (status, name, code, "; ".join(problems)))
        if problems:
            failures.append(name)
            tail = "\n".join(output.splitlines()[-6:])
            print("     last output:\n%s" % "\n".join("     " + line for line in tail.splitlines()))

    check("info", ["info"], {0}, ["PW200"])
    check("config-get", ["config-get"], {0}, ["Target chip"])
    check("connect", ["connect"], {0}, ["connect command sent"])
    check("status", ["status"], {0}, ["connected"])
    check("id", ["id"], {0}, ["Target chip ID"])
    check("read", ["read", "0x08000000", "64"], {0}, ["08000000"])
    check("ob-read", ["ob-read"], {0}, ["OptionByte"])
    check("project-info", ["project-info"], {0}, ["CRC32"])
    check("offline-status-idle", ["offline-status"], {1}, ["65535"])
    check("write-prepare", ["write-prepare", "256"], {0}, ["Write prepare"])
    check("erase-sector", ["erase-sector", "0x08001000", "1024", "-y"], {0},
          ["Sector erase complete"])
    check("write", ["write", "0x08001000", str(test_bin), "--verify", "-y"], {0},
          ["Verification passed"])
    check("ob-write-vendor", ["ob-write-vendor", "-y"], {0}, ["Vendor default"])
    check("ob-write-user", ["ob-write-user", "-y"], {0}, ["User OptionByte"])
    check("reset", ["reset"], {0}, ["Reset command sent"])
    check("broadcast", ["broadcast", "hello"], {0}, ["Broadcast sent"])
    check("broadcast-wait-timeout", ["broadcast", "hello", "--wait-rsp", "--timeout", "1000"],
          {1}, ["Timed out"])
    check("project-load", ["project-load", str(SAMPLE_PKG), "-y"], {0}, ["Project loaded"])
    check("project-info-after-load", ["project-info"], {0}, ["valid"])
    check("offline-start", ["offline-start", "-y"], {0}, ["Offline programming started"])
    check("offline-status", ["offline-status"], {0}, [])
    check("project-disable", ["project-disable", "-y"], {0}, ["disabled"])
    check("connect-disabled", ["connect"], {1}, ["Offline project is disabled"])
    check("project-reload", ["project-load", str(SAMPLE_PKG), "-y"], {0}, ["Project loaded"])
    check("factory-sram", ["factory-sram"], {1}, ["Factory test is not enabled"])

    i2c_out = Path(tempfile.gettempdir()) / "powerwriter_at_sim_i2c.bin"
    i2c_out.unlink(missing_ok=True)
    check("i2c-write-data",
          ["i2c-write", "--slave", "0x49", "--register", "0x10", "--data", "A5 5A 3C"],
          {0}, ["I2C write complete", "slave=0x49", "access-address=0x10",
                "access-address-length=1", "data=3 byte(s)", "clock=100 kHz",
                "timeout=1000 ms"])
    check("i2c-read-register",
          ["i2c-read", "--slave", "0x49", "--register", "0x10", "--length", "3"],
          {0}, ["00000000  A5 5A 3C"])
    check("i2c-read-no-repeated-start",
          ["i2c-read", "--slave", "0x49", "--register", "0x10", "--length", "2",
           "--no-repeated-start"],
          {0}, ["00000000  A5 5A"])
    check("i2c-write-register-only",
          ["i2c-write", "--slave", "0x49", "--register", "0x10"],
          {0}, ["data=0 byte(s)"])
    check("i2c-write-file-length",
          ["i2c-write", "--slave", "0x49", "--register", "0x20", "-f", str(test_bin),
           "--length", "4"],
          {0}, ["data=4 byte(s)"])
    check("i2c-read-output-file",
          ["i2c-read", "--slave", "0x49", "--register", "0x20", "--length", "4",
           "-o", str(i2c_out)],
          {0}, ["Saved 4 bytes to %s" % i2c_out])
    expected_i2c = bytes((index * 7 + 3) & 0xFF for index in range(4))
    if not i2c_out.is_file() or i2c_out.read_bytes() != expected_i2c:
        failures.append("i2c-read-output-content")
        print("FAIL %-26s output file content mismatch" % "i2c-read-output-content")
    else:
        print("PASS %-26s output file verified" % "i2c-read-output-content")
    check("cxx-i2c-write",
          ["-i2c-write", "-slave", "0x49", "-register", "0x10", "-data", "01 02",
           "-clock", "400", "-t", "250"],
          {0}, ["I2C write complete", "clock=400 kHz", "timeout=250 ms"])
    check("cxx-i2c-read",
          ["-i2c-read", "-slave", "0x49", "-register", "0x10", "-s", "2"],
          {0}, ["00000000  01 02"])
    check("i2c-write-index",
          ["i2c-write", "--slave", "0x49", "--register", "0x10", "--data", "01",
           "--index", "0x2A"],
          {0}, ["index=42"])
    check("cxx-i2c-read-index",
          ["-i2c-read", "-slave", "0x49", "-register", "0x11", "-s", "1",
           "-index", "7"],
          {0}, ["00000000"])
    check("i2c-write-access",
          ["i2c-write", "--slave", "0x49", "--access-address", "0x10",
           "--access-address-length", "1", "--data", "5A"],
          {0}, ["access-address=0x10, access-address-length=1", "data=1 byte(s)"])
    check("cxx-i2c-read-access",
          ["-i2c-read", "-slave", "0x49", "-access-address", "0x10",
           "-access-address-length", "1", "-s", "1"],
          {0}, ["00000000  5A"])
    check("i2c-write-nack",
          ["i2c-write", "--slave", "0x21", "--register", "0x10", "--data", "01"],
          {1}, ["i2c write failed", "I2C slave address was not acknowledged"])
    check("i2c-invalid-slave",
          ["i2c-read", "--slave", "0x80", "--length", "1"],
          {1}, ["I2C slave address must be 0x00..0x7F"])
    check("i2c-missing-file",
          ["i2c-write", "--slave", "0x49", "-f", str(i2c_out) + ".missing"],
          {1}, ["File not found"])

    check("target-checksum",
          ["target-checksum"],
          {0}, ["Target checksum complete: 0x12345678, timeout=3000 ms, index=0"])
    check("target-checksum-options",
          ["target-checksum", "--timeout", "4500", "--index", "0x2A"],
          {0}, ["Target checksum complete: 0x12345678, timeout=4500 ms, index=42"])
    check("target-checksum-zero-timeout",
          ["target-checksum", "--timeout", "0"],
          {0}, ["Target checksum complete: 0x12345678, timeout=3000 ms, index=0"])
    check("cxx-target-checksum",
          ["-target-checksum", "-t", "5000", "-index", "7"],
          {0}, ["Target checksum complete: 0x12345678, timeout=5000 ms, index=7"])
    check("target-checksum-invalid-timeout",
          ["target-checksum", "--timeout", "120001"],
          {1}, ["Target checksum timeout must be 0..120000 ms"])
    check("target-checksum-invalid-index",
          ["target-checksum", "--index", "0x100000000"],
          {1}, ["Target checksum index must be 0..0xFFFFFFFF"])

    check("power-on-reset",
          ["power-on-reset"],
          {0}, ["PowerOnReset complete: timeout=3000 ms, index=0"])
    check("power-on-reset-options",
          ["extension", "power-on-reset", "--timeout", "4500", "--index", "0x2A"],
          {0}, ["PowerOnReset complete: timeout=4500 ms, index=42"])
    check("power-on-reset-invalid",
          ["power-on-reset", "--timeout", "120001"],
          {1}, ["PowerOnReset timeout must be 0..120000 ms"])
    check("enter-test-mode",
          ["enter-test-mode"],
          {0}, ["Enter test mode complete: mode=0, timeout=3000 ms, index=0"])
    check("enter-test-mode-options",
          ["extension", "enter-test-mode", "--timeout", "4500",
           "--index", "7", "--mode", "5"],
          {0}, ["Enter test mode complete: mode=5, timeout=4500 ms, index=7"])
    check("enter-test-mode-invalid",
          ["enter-test-mode", "--mode", "0x100000000"],
          {1}, ["Enter test mode mode must be 0..0xFFFFFFFF"])
    check("bus-recover",
          ["bus-recover"],
          {0}, ["Bus recover complete: bus=0, scl-pulses=9, "
                "timeout=3000 ms, index=0"])
    check("bus-recover-options",
          ["extension", "bus-recover", "--timeout", "0", "--index", "3",
           "--bus", "2", "--scl-pulses", "0"],
          {0}, ["Bus recover complete: bus=2, scl-pulses=9, "
                "timeout=3000 ms, index=3"])
    check("bus-recover-invalid",
          ["bus-recover", "--scl-pulses", "256"],
          {1}, ["Bus recover SCL pulses must be 0..255"])

    check("extension-help",
          ["extension", "--help"],
          {0}, ["Extension commands", "i2c-write", "target-checksum",
                "power-on-reset", "enter-test-mode", "bus-recover",
                "offline-start-with-barcode"])
    check("extension-i2c-write",
          ["extension", "i2c-write", "--slave", "0x49", "--access-address", "0x10",
           "--access-address-length", "1", "--data", "5A"],
          {0}, ["I2C write complete", "data=1 byte(s)"])
    check("extension-i2c-read",
          ["extension", "i2c-read", "--slave", "0x49", "--access-address", "0x10",
           "--access-address-length", "1", "--length", "1"],
          {0}, ["00000000  5A"])
    check("extension-target-checksum-options",
          ["extension", "target-checksum", "--timeout", "4500", "--index", "0x2A"],
          {0}, ["Target checksum complete: 0x12345678, timeout=4500 ms, index=42"])
    check("extension-target-checksum-invalid",
          ["extension", "target-checksum", "--timeout", "120001"],
          {1}, ["Target checksum timeout must be 0..120000 ms"])

    server.stop()
    test_bin.unlink(missing_ok=True)
    i2c_out.unlink(missing_ok=True)
    if failures:
        print("FAILED:", ", ".join(failures))
        return 1
    print("all CLI simulator checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
