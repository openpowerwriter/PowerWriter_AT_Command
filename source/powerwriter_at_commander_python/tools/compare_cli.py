#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    compare_cli.py
# @brief   Cross-implementation CLI comparison harness.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Compare the reference CLI with a native C++ or C# CLI build.

Both CLIs run as subprocesses against an in-process device simulator; the
comparison covers exit codes, normalized output, and the command sequence the
simulator received.

Usage:
    python tools/compare_cli.py --candidate path/to/powerwriter_at_cli_python.exe
    python tools/compare_cli.py --candidate build/powerwriter_at_cli_python \
        --reference "python powerwriter_at_cli.py"
"""

from __future__ import annotations

import argparse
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

GOLDEN_DIR = ROOT.parent / "_device_test_internal" / "golden_frames"
SAMPLE_PKG = ROOT.parent.parent / "samples" / "sample_project.pkg"

CASES = [
    ("info", ["info"]),
    ("config-get", ["config-get"]),
    ("config-set", ["config-set", "--buzzer", "off"]),
    ("set-baud", ["set-baud", "115200"]),
    ("connect", ["connect"]),
    ("status", ["status"]),
    ("id", ["id"]),
    ("read", ["read", "0x08000000", "32"]),
    ("read-output", ["read", "0x08000000", "16", "-o", "{out}"]),
    ("ob-read", ["ob-read"]),
    ("project-info", ["project-info"]),
    ("write-prepare", ["write-prepare", "256"]),
    ("erase-sector", ["erase-sector", "0x08001000", "1024", "-y"]),
    ("write-verify", ["write", "0x08001000", "{bin}", "--verify", "-y"]),
    ("i2c-write-data", ["i2c-write", "--slave", "0x49", "--register", "0x10",
                        "--data", "A5 5A 3C"]),
    ("i2c-read-register", ["i2c-read", "--slave", "0x49", "--register", "0x10",
                           "--length", "3"]),
    ("i2c-write-file-length", ["i2c-write", "--slave", "0x49", "--register", "0x20",
                               "-f", "{bin}", "--length", "4"]),
    ("i2c-read-output", ["i2c-read", "--slave", "0x49", "--register", "0x20",
                         "--length", "4", "-o", "{out}"]),
    ("i2c-read-no-repeated-start", ["i2c-read", "--slave", "0x49", "--register", "0x10",
                                    "--length", "2", "--no-repeated-start"]),
    ("i2c-write-register-only", ["i2c-write", "--slave", "0x49", "--register", "0x10"]),
    ("i2c-write-clock-timeout", ["i2c-write", "--slave", "0x49", "--register", "0x11",
                                 "--data", "77", "--clock", "400", "--timeout", "250"]),
    ("i2c-read-clock-timeout", ["i2c-read", "--slave", "0x49", "--register", "0x11",
                                "--length", "1", "--clock", "400", "--timeout", "250"]),
    ("i2c-write-index", ["i2c-write", "--slave", "0x49", "--register", "0x12",
                         "--data", "01 02", "--index", "0x2A"]),
    ("i2c-read-index", ["i2c-read", "--slave", "0x49", "--register", "0x12",
                        "--length", "2", "--index", "123"]),
    ("i2c-write-access-address", ["i2c-write", "--slave", "0x49",
                                   "--access-address", "0x13",
                                   "--access-address-length", "1", "--data", "AA BB"]),
    ("i2c-read-access-address", ["i2c-read", "--slave", "0x49",
                                 "--access-address", "0x13",
                                 "--access-address-length", "1", "--length", "2"]),
    ("i2c-write-ten-bit", ["i2c-write", "--slave", "0x2A5", "--ten-bit",
                           "--register", "0x10", "--data", "DE AD"]),
    ("i2c-read-ten-bit", ["i2c-read", "--slave", "0x2A5", "--ten-bit",
                          "--register", "0x10", "--length", "2"]),
    ("cxx-i2c-write", ["-i2c-write", "-slave", "0x49", "-register", "0x10",
                       "-data", "A5 5A 3C"]),
    ("cxx-i2c-read", ["-i2c-read", "-slave", "0x49", "-register", "0x10", "-s", "3"]),
    ("cxx-i2c-read-no-rs", ["-i2c-read", "-slave", "0x49", "-register", "0x10",
                            "-s", "2", "-no-rs"]),
    ("cxx-i2c-write-file-length", ["-i2c-write", "-slave", "0x49", "-register", "0x28",
                                   "-f", "{bin}", "-len", "4"]),
    ("cxx-i2c-read-output", ["-i2c-read", "-slave", "0x49", "-register", "0x28",
                             "-s", "4", "-o", "{out}"]),
    ("cxx-i2c-write-ten-bit", ["-i2c-write", "-slave", "0x2A5", "-tenbit",
                               "-register", "0x10", "-data", "DE AD"]),
    ("cxx-i2c-read-ten-bit", ["-i2c-read", "-slave", "0x2A5", "-tenbit",
                              "-register", "0x10", "-s", "2", "-clock", "400", "-t", "250"]),
    ("cxx-i2c-write-index", ["-i2c-write", "-slave", "0x49", "-register", "0x12",
                             "-data", "03 04", "-index", "0x2A"]),
    ("cxx-i2c-read-index", ["-i2c-read", "-slave", "0x49", "-register", "0x12",
                            "-s", "2", "-index", "456"]),
    ("cxx-i2c-write-access-address", ["-i2c-write", "-slave", "0x49",
                                      "-access-address", "0x13",
                                      "-access-address-length", "1", "-data", "AA BB"]),
    ("cxx-i2c-read-access-address", ["-i2c-read", "-slave", "0x49",
                                     "-access-address", "0x13",
                                     "-access-address-length", "1", "-s", "2"]),
    ("target-checksum-default", ["target-checksum"]),
    ("target-checksum-options", ["target-checksum", "--timeout", "4500",
                                 "--index", "0x2A"]),
    ("target-checksum-zero-timeout", ["target-checksum", "--timeout", "0"]),
    ("cxx-target-checksum", ["-target-checksum", "-t", "5000", "-index", "7"]),
    ("cxx-target-checksum-default", ["-target-checksum"]),
    ("extension-target-checksum-default", ["extension", "target-checksum"]),
    ("extension-target-checksum-options",
     ["extension", "target-checksum", "--timeout", "4500", "--index", "0x2A"]),
    ("power-on-reset-default", ["power-on-reset"]),
    ("power-on-reset-options",
     ["power-on-reset", "--timeout", "4500", "--index", "0x2A"]),
    ("enter-test-mode-default", ["enter-test-mode"]),
    ("enter-test-mode-options",
     ["enter-test-mode", "--timeout", "4500", "--index", "7", "--mode", "5"]),
    ("bus-recover-default", ["bus-recover"]),
    ("bus-recover-options",
     ["bus-recover", "--timeout", "0", "--index", "3", "--bus", "2",
      "--scl-pulses", "12"]),
    ("bus-recover-zero-pulses", ["bus-recover", "--scl-pulses", "0"]),
    ("extension-power-on-reset",
     ["extension", "power-on-reset", "--timeout", "3000", "--index", "0"]),
    ("extension-enter-test-mode",
     ["extension", "enter-test-mode", "--mode", "1"]),
    ("extension-bus-recover",
     ["extension", "bus-recover", "--scl-pulses", "9"]),
    ("extension-i2c-write-data",
     ["extension", "i2c-write", "--slave", "0x49", "--register", "0x10",
      "--data", "A5 5A 3C"]),
    ("extension-i2c-read-register",
     ["extension", "i2c-read", "--slave", "0x49", "--register", "0x10",
      "--length", "3"]),
    ("ob-write-vendor", ["ob-write-vendor", "-y"]),
    ("ob-write-user", ["ob-write-user", "-y"]),
    ("reset", ["reset"]),
    ("broadcast", ["broadcast", "hello"]),
    ("broadcast-wait", ["broadcast", "hello", "--wait-rsp", "--timeout", "800"]),
    ("project-load", ["project-load", "{pkg}", "-y"]),
    ("project-load-utf8", ["project-load", "{pkg}", "--name-encoding", "utf-8", "-y"]),
    ("project-info-after-load", ["project-info"]),
    ("offline-start-with-barcode", ["offline-start-with-barcode", "--code", "1234567890",
                                    "--type", "string-little", "--program", "with-offline",
                                    "--address", "0x08001000", "-y"]),
    ("barcode-start", ["barcode-start", "--code", "9876543210",
                       "--address", "0x08001000", "-y"]),
    ("extension-barcode-start",
     ["extension", "offline-start-with-barcode", "--code", "1234567890",
      "--type", "string-little", "--program", "with-offline",
      "--address", "0x08001000", "-y"]),
    ("extension-barcode-alias", ["extension", "barcode-start", "--code", "9876543210",
                                 "--address", "0x08001000", "-y"]),
    ("project-switch", ["project-switch", "sample_project.pkg"]),
    ("offline-start", ["offline-start", "-y"]),
    ("offline-status", ["offline-status"]),
    ("project-disable", ["project-disable", "-y"]),
    ("connect-disabled", ["connect"]),
    ("factory-sram", ["factory-sram"]),
    ("cxx-info", ["-info"]),
    ("cxx-read", ["-read", "-addr", "0x08000000", "-s", "16"]),
    ("cxx-cid", ["-cid"]),
    ("cxx-status", ["-status"]),
    ("about", ["about"]),
    ("guide", ["guide"]),
    ("benchmark-safe", ["benchmark"]),
    ("benchmark-destructive", ["benchmark", "--destructive", "-y"]),
    ("help-top", ["--help"]),
    ("help-read", ["read", "--help"]),
    ("help-barcode", ["barcode-start", "--help"]),
    ("help-i2c-write", ["i2c-write", "--help"]),
    ("help-i2c-read", ["i2c-read", "--help"]),
    ("help-target-checksum", ["target-checksum", "--help"]),
    ("help-power-on-reset", ["power-on-reset", "--help"]),
    ("help-enter-test-mode", ["enter-test-mode", "--help"]),
    ("help-bus-recover", ["bus-recover", "--help"]),
    ("help-extension", ["extension", "--help"]),
    ("help-extension-i2c-write", ["extension", "i2c-write", "--help"]),
    ("help-extension-target-checksum", ["extension", "target-checksum", "--help"]),
    ("help-extension-power-on-reset", ["extension", "power-on-reset", "--help"]),
    ("help-extension-enter-test-mode", ["extension", "enter-test-mode", "--help"]),
    ("help-extension-bus-recover", ["extension", "bus-recover", "--help"]),
    ("version", ["-V"]),
    ("cpp-help", ["-help"]),
]

PARAM_ERROR_CASES = [
    ("err-missing-read", ["read"]),
    ("err-invalid-vext", ["config-set", "--vext", "9"]),
    ("err-invalid-int", ["set-baud", "abc"]),
    ("err-barcode-missing-address", ["barcode-start", "--code", "123"]),
    # Argument-contract regressions: argparse rejects these before any I/O.
    ("err-unknown-command", ["frobnicate"]),
    ("err-unknown-option", ["read", "0", "16", "--bogus"]),
    ("err-extra-positional", ["erase", "-y", "5000"]),
    ("err-invalid-timeout", ["erase", "-y", "--timeout", "abc"]),
    ("err-invalid-address", ["read", "zz", "16"]),
    ("err-flag-explicit-value", ["write", "0", "f.bin", "--verify=false"]),
    ("err-missing-port-value", ["info", "--port"]),
    ("err-output-missing-value", ["read", "0", "16", "-o"]),
    ("err-removed-factory", ["factory"]),
    ("err-removed-setcfg", ["setcfg", "--file", "config.json"]),
    ("err-project-switch-mode", ["project-switch", "MyProject", "--mode", "1"]),
    ("err-project-switch-name", ["project-switch", "--name", "MyProject"]),
    ("err-broadcast-data-option", ["broadcast", "--data", "hello"]),
    ("err-broadcast-hex", ["broadcast", "--hex", "aa:bb"]),
    ("err-set-baud-hex", ["set-baud", "0x1C200"]),
    ("err-set-baud-option", ["set-baud", "--baudrate", "115200"]),
    ("err-config-set-int", ["config-set", "--in-debounce", "abc"]),
    ("err-write-prepare-int", ["write-prepare", "abc"]),
    ("err-erase-sector-int", ["erase-sector", "0x08000000", "zz"]),
    ("err-barcode-address", ["barcode-start", "--code", "X", "--address", "zz"]),
    ("err-i2c-missing-slave", ["i2c-write", "--data", "01"]),
    ("err-i2c-read-missing-slave", ["i2c-read", "--length", "1"]),
    ("err-i2c-read-missing-length", ["i2c-read", "--slave", "0x49"]),
    ("err-i2c-slave-range", ["i2c-write", "--slave", "0x80", "--data", "01"]),
    ("err-i2c-slave-tenbit-range", ["i2c-write", "--slave", "0x400", "--ten-bit"]),
    ("err-i2c-register-length", ["i2c-write", "--slave", "0x49",
                                 "--register-length", "5"]),
    ("err-i2c-register-range", ["i2c-write", "--slave", "0x49",
                                "--register", "0x100", "--data", "01"]),
    ("err-i2c-access-address-length", ["i2c-write", "--slave", "0x49",
                               "--access-address-length", "5"]),
    ("err-i2c-access-range", ["i2c-write", "--slave", "0x49",
                              "--access-address", "0x100", "--data", "01"]),
    ("err-i2c-access-option-bad-number", ["i2c-write", "--slave", "0x49",
                                          "--access-address", "zz"]),
    ("err-i2c-access-option-bad-number-legacy", ["i2c-write", "--slave", "0x49",
                                                 "--register", "zz"]),
    ("err-i2c-clock-range", ["i2c-read", "--slave", "0x49", "--length", "1",
                             "--clock", "3401"]),
    ("err-i2c-timeout-range", ["i2c-write", "--slave", "0x49", "--timeout", "60001"]),
    ("err-i2c-write-length-range", ["i2c-write", "--slave", "0x49",
                                    "--data", "01", "--length", "257"]),
    ("err-i2c-write-length-exceeds", ["i2c-write", "--slave", "0x49",
                                      "--data", "01", "--length", "2"]),
    ("err-i2c-write-data-too-long",
     ["i2c-write", "--slave", "0x49", "--data", " ".join(["00"] * 257)]),
    ("err-i2c-read-length-range", ["i2c-read", "--slave", "0x49", "--length", "0"]),
    ("err-i2c-index-negative", ["i2c-write", "--slave", "0x49", "--index", "-1"]),
    ("err-i2c-index-too-large", ["i2c-read", "--slave", "0x49", "--length", "1",
                                 "--index", "0x100000000"]),
    ("err-cxx-i2c-index-negative", ["-i2c-write", "-slave", "0x49", "-index", "-1"]),
    ("err-i2c-bad-hex", ["i2c-write", "--slave", "0x49", "--data", "zz"]),
    ("err-i2c-odd-hex", ["i2c-write", "--slave", "0x49", "--data", "ABC"]),
    ("err-i2c-data-conflict", ["i2c-write", "--slave", "0x49",
                               "--data", "01", "-f", "data.bin"]),
    ("err-i2c-missing-file", ["i2c-write", "--slave", "0x49",
                              "-f", "missing_i2c_data.bin"]),
    ("err-cxx-i2c-missing-slave", ["-i2c-write", "-data", "01"]),
    ("err-cxx-i2c-data-conflict", ["-i2c-write", "-slave", "0x49",
                                   "-data", "01", "-f", "data.bin"]),
    ("err-cxx-i2c-read-missing-s", ["-i2c-read", "-slave", "0x49"]),
    ("err-cxx-i2c-bad-number", ["-i2c-read", "-slave", "0x49", "-s", "zz"]),
    ("err-cxx-i2c-access-bad-number", ["-i2c-write", "-slave", "0x49",
                                        "-access-address", "zz"]),
    ("err-cxx-i2c-legacy-bad-number", ["-i2c-write", "-slave", "0x49",
                                       "-register", "zz"]),
    ("err-target-checksum-timeout", ["target-checksum", "--timeout", "120001"]),
    ("err-target-checksum-timeout-negative", ["target-checksum", "--timeout", "-1"]),
    ("err-target-checksum-index-negative", ["target-checksum", "--index", "-1"]),
    ("err-target-checksum-index-large", ["target-checksum", "--index", "0x100000000"]),
    ("err-target-checksum-int", ["target-checksum", "--timeout", "abc"]),
    ("err-cxx-target-checksum-timeout", ["-target-checksum", "-t", "120001"]),
    ("err-cxx-target-checksum-index", ["-target-checksum", "-index", "-1"]),
    ("err-extension-missing", ["extension"]),
    ("err-extension-unknown", ["extension", "bogus"]),
    ("err-extension-i2c-missing-slave", ["extension", "i2c-write"]),
    ("err-extension-target-checksum-timeout",
     ["extension", "target-checksum", "--timeout", "120001"]),
    ("err-power-on-reset-timeout", ["power-on-reset", "--timeout", "120001"]),
    ("err-power-on-reset-index", ["power-on-reset", "--index", "0x100000000"]),
    ("err-power-on-reset-int", ["power-on-reset", "--timeout", "abc"]),
    ("err-enter-test-mode-timeout", ["enter-test-mode", "--timeout", "-1"]),
    ("err-enter-test-mode-index", ["enter-test-mode", "--index", "-1"]),
    ("err-enter-test-mode-mode", ["enter-test-mode", "--mode", "-1"]),
    ("err-bus-recover-timeout", ["bus-recover", "--timeout", "120001"]),
    ("err-bus-recover-index", ["bus-recover", "--index", "0x100000000"]),
    ("err-bus-recover-bus", ["bus-recover", "--bus", "-1"]),
    ("err-bus-recover-scl-pulses", ["bus-recover", "--scl-pulses", "256"]),
    ("err-extension-power-on-reset-timeout",
     ["extension", "power-on-reset", "--timeout", "120001"]),
    ("err-extension-enter-test-mode-mode",
     ["extension", "enter-test-mode", "--mode", "0x100000000"]),
    ("err-extension-bus-recover-scl",
     ["extension", "bus-recover", "--scl-pulses", "-1"]),
    ("err-cpp-invalid-timeout", ["-erase", "-t", "abc"]),
    ("err-cpp-unknown", ["-frobnicate"]),
    ("err-encrypt-without-flag",
     ["--encrypt-key", "00" * 16, "--encrypt-iv", "00" * 16, "info"]),
]

ERROR_CASES = [
    ("err-status-timeout", ["status"], {"101": {"mode": "timeout"}}),
    ("err-id-error", ["id"], {"102": {"mode": "error", "code": 0x42}}),
    ("err-read-wrong-type", ["read", "0x08000000", "16"],
     {"104": {"mode": "wrong_type", "cmd": 2}}),
    ("err-erase-bad-crc", ["erase-sector", "0x08001000", "1024", "-y"],
     {"107": {"mode": "bad_crc"}}),
    ("err-connect-unsupported", ["connect"], {"100": {"mode": "error", "code": 43}}),
    ("err-broadcast-timeout", ["broadcast", "hello", "--wait-rsp", "--timeout", "500"],
     {"400": {"mode": "timeout"}}),
    ("err-i2c-write-device-nack",
     ["i2c-write", "--slave", "0x49", "--register", "0x10", "--data", "01"],
     {"501": {"mode": "error", "code": 101}}),
    ("err-i2c-read-unsupported",
     ["i2c-read", "--slave", "0x49", "--register", "0x10", "--length", "1"],
     {"501": {"mode": "error", "code": 106}}),
    ("err-i2c-write-bus-nack",
     ["i2c-write", "--slave", "0x21", "--register", "0x10", "--data", "01"],
     {}),
    ("err-i2c-read-bus-nack",
     ["i2c-read", "--slave", "0x21", "--register", "0x10", "--length", "1"],
     {}),
]

CHECKSUM_ERROR_CASES = [
    ("err-checksum-failed", ["target-checksum"], {"checksum": {"status": 5}}),
    ("err-checksum-invalid-parameter", ["target-checksum"], {"checksum": {"status": 1}}),
    ("err-checksum-timeout-status", ["target-checksum"], {"checksum": {"status": 2}}),
    ("err-checksum-busy", ["target-checksum"], {"checksum": {"status": 3}}),
    ("err-checksum-not-supported", ["target-checksum"], {"checksum": {"enabled": False}}),
    ("err-cxx-checksum-failed", ["-target-checksum"], {"checksum": {"status": 5}}),
    ("err-extension-checksum-failed", ["extension", "target-checksum"],
     {"checksum": {"status": 5}}),
]

ACTION_ERROR_CASES = [
    ("err-action-power-on-reset-failed", ["power-on-reset"],
     {"actions": {"power_on_reset": {"status": 5}}}),
    ("err-action-enter-test-mode-timeout", ["enter-test-mode"],
     {"actions": {"enter_test_mode": {"status": 2}}}),
    ("err-action-enter-test-mode-busy", ["enter-test-mode"],
     {"actions": {"enter_test_mode": {"status": 3}}}),
    ("err-action-enter-test-mode-not-supported", ["enter-test-mode"],
     {"actions": {"enter_test_mode": {"status": 4}}}),
    ("err-action-bus-recover-disabled", ["bus-recover"],
     {"actions": {"bus_recover": {"enabled": False}}}),
    ("err-action-bus-recover-invalid", ["bus-recover"],
     {"actions": {"bus_recover": {"status": 1}}}),
    ("err-extension-power-on-reset-failed",
     ["extension", "power-on-reset"],
     {"actions": {"power_on_reset": {"status": 5}}}),
    ("err-extension-enter-test-mode-failed",
     ["extension", "enter-test-mode"],
     {"actions": {"enter_test_mode": {"status": 5}}}),
    ("err-extension-bus-recover-failed",
     ["extension", "bus-recover"],
     {"actions": {"bus_recover": {"status": 5}}}),
    ("err-action-enter-test-mode-delay", ["enter-test-mode", "--timeout", "1"],
     {"actions": {"enter_test_mode": {"delay_ms": 30}}}),
]

CUSTOM_KEY = "00112233445566778899AABBCCDDEEFF"
CUSTOM_IV = "0102030405060708090A0B0C0D0E0F10"

ENCRYPT_CASES = [
    ("encrypted-info", ["--encrypt", "info"], {"encrypt": True}),
    ("encrypted-read", ["--encrypt", "read", "0x08000000", "16"], {"encrypt": True}),
    ("encrypted-custom-key",
     ["--encrypt", "--encrypt-key", CUSTOM_KEY, "--encrypt-iv", CUSTOM_IV, "info"],
     {"encrypt": True, "encrypt_key": CUSTOM_KEY, "encrypt_iv": CUSTOM_IV}),
    ("encrypted-wrong-key",
     ["--encrypt", "--encrypt-key", "FF" * 16, "--encrypt-iv", "EE" * 16, "info"],
     {"encrypt": True}),
    ("encrypted-i2c-write",
     ["--encrypt", "i2c-write", "--slave", "0x49", "--register", "0x10",
      "--data", "C3 3C", "--index", "5"],
     {"encrypt": True}),
    ("encrypted-i2c-read",
     ["--encrypt", "i2c-read", "--slave", "0x49", "--register", "0x10",
      "--length", "2", "--index", "5"],
     {"encrypt": True}),
    ("encrypted-target-checksum",
     ["--encrypt", "target-checksum", "--timeout", "4000", "--index", "5"],
     {"encrypt": True}),
    ("encrypted-power-on-reset",
     ["--encrypt", "power-on-reset", "--timeout", "4000", "--index", "5"],
     {"encrypt": True}),
    ("encrypted-enter-test-mode",
     ["--encrypt", "enter-test-mode", "--mode", "2"],
     {"encrypt": True}),
    ("encrypted-bus-recover",
     ["--encrypt", "bus-recover", "--scl-pulses", "9"],
     {"encrypt": True}),
]


def normalize(text: str) -> str:
    lines = []
    for raw in text.replace("\r", "\n").splitlines():
        line = raw.rstrip()
        # Python 3.9 and older print "optional arguments:"; 3.10+ prints "options:".
        line = line.replace("optional arguments:", "options:")
        if line.startswith("[Info]"):
            continue
        if any(key in line for key in ("Write:", "Read:", "Loading project", "Verifying...")):
            continue
        if line.startswith("Offline programming: ") and "/" in line:
            lines.append("Offline programming: <progress>")
            continue
        if not line.strip():
            continue
        lines.append(line)
    return "\n".join(lines)


def run_sequence(command, port, test_bin, out_path):
    results = []
    server = SimulatorServer("127.0.0.1:0", scenario)
    port_number = server.socket.getsockname()[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    endpoint = "tcp://127.0.0.1:%d" % port_number
    command_log_start = 0
    try:
        for name, arguments in CASES:
            resolved = [
                value.replace("{bin}", str(test_bin)).replace("{pkg}", str(SAMPLE_PKG))
                     .replace("{out}", str(out_path))
                for value in arguments
            ]
            full = list(command) + ["--port", endpoint] + resolved
            process = subprocess.run(
                full, cwd=str(ROOT), capture_output=True, text=True,
                encoding="utf-8", errors="replace", timeout=180,
            )
            log = server.device.command_log[command_log_start:]
            command_log_start += len(log)
            out_hex = ""
            if out_path.exists():
                out_hex = out_path.read_bytes().hex()
                out_path.unlink()
            results.append({
                "name": name,
                "exit": process.returncode,
                "stdout": normalize(process.stdout).replace(str(out_path), "{out}"),
                "stderr": normalize(process.stderr).replace(str(out_path), "{out}"),
                "commands": [entry["command"] for entry in log],
                "file": out_hex,
            })
    finally:
        server.stop()
    return results


def compare(reference, candidate):
    failures = []
    for expected, actual in zip(reference, candidate):
        if expected["name"] != actual["name"]:
            failures.append((expected["name"], "case order mismatch"))
            continue
        problems = []
        if expected["exit"] != actual["exit"]:
            problems.append("exit %s != %s" % (expected["exit"], actual["exit"]))
        if expected["stdout"] != actual["stdout"]:
            problems.append("stdout differs")
        if expected["stderr"] != actual["stderr"]:
            problems.append("stderr differs")
        if expected["commands"] != actual["commands"]:
            problems.append("commands %s != %s" % (expected["commands"], actual["commands"]))
        if expected.get("file") != actual.get("file"):
            problems.append("output file differs")
        if problems:
            failures.append((expected["name"], "; ".join(problems)))
    return failures


def run_error_case(command, name, arguments, overrides):
    error_scenario = dict(scenario)
    error_scenario.update(overrides)
    server = SimulatorServer("127.0.0.1:0", error_scenario)
    port_number = server.socket.getsockname()[1]
    threading.Thread(target=server.serve_forever, daemon=True).start()
    endpoint = "tcp://127.0.0.1:%d" % port_number
    try:
        process = subprocess.run(
            list(command) + ["--port", endpoint] + list(arguments),
            cwd=str(ROOT), capture_output=True, text=True,
            encoding="utf-8", errors="replace", timeout=180,
        )
        commands = [entry["command"] for entry in server.device.command_log]
    finally:
        server.stop()
    return {
        "name": name,
        "exit": process.returncode,
        "stdout": normalize(process.stdout),
        "stderr": normalize(process.stderr),
        "commands": commands,
    }


def show_diff(expected, actual):
    print("--- expected stdout ---")
    print(expected["stdout"])
    print("--- actual stdout ---")
    print(actual["stdout"])
    print("--- expected stderr ---")
    print(expected["stderr"])
    print("--- actual stderr ---")
    print(actual["stderr"])
    print("--- commands ---")
    print("expected:", expected["commands"])
    print("actual  :", actual["commands"])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True,
                        help="C/C++ CLI executable")
    parser.add_argument("--reference", default=None,
                        help="Reference command (default: python powerwriter_at_cli.py)")
    parser.add_argument("--verbose", action="store_true")
    args = parser.parse_args()

    global scenario
    sessions = load_records(GOLDEN_DIR)
    if sessions:
        scenario = build_scenario(extract_state(sessions[0][1]))
    else:
        scenario = {
            "writer": {"oem": "PW200", "sn": "SIM0001"},
            "project": {"active": True, "size": 1024, "crc32": 0x11223344},
            "target_connected": True,
        }
    # The default simulator already provides the Renesas slave at 0x49; add
    # a 10-bit register slave for the I2C ten-bit command cases.
    scenario.setdefault("i2c", {}).setdefault("register_slaves", []).append(
        {"address": "0x2A5", "memory_size": 256, "ten_bit": True, "initial": 0})
    scenario.setdefault("checksum", {})["value"] = "0xCAFEBABE"

    reference_command = ([sys.executable, str(ROOT / "powerwriter_at_cli.py")]
                         if args.reference is None else args.reference.split())
    candidate_command = [args.candidate]
    test_bin = Path(tempfile.gettempdir()) / "powerwriter_at_compare_write.bin"
    test_bin.write_bytes(bytes((index * 11 + 5) & 0xFF for index in range(256)))

    print("reference:", " ".join(reference_command))
    print("candidate:", " ".join(candidate_command))
    ref_out = Path(tempfile.gettempdir()) / "powerwriter_at_compare_ref.bin"
    cand_out = Path(tempfile.gettempdir()) / "powerwriter_at_compare_cand.bin"
    ref_out.unlink(missing_ok=True)
    cand_out.unlink(missing_ok=True)
    reference = run_sequence(reference_command, None, test_bin, ref_out)
    candidate = run_sequence(candidate_command, None, test_bin, cand_out)

    failures = compare(reference, candidate)
    for expected, actual in zip(reference, candidate):
        status = "PASS" if expected["name"] not in {name for name, _ in failures} else "FAIL"
        print("%-4s %-24s" % (status, expected["name"]))
        if status == "FAIL" and args.verbose:
            show_diff(expected, actual)

    for name, arguments, injections in ERROR_CASES:
        overrides = {"injections": injections}
        expected = run_error_case(reference_command, name, arguments, overrides)
        actual = run_error_case(candidate_command, name, arguments, overrides)
        problems = compare([expected], [actual])
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-24s" % (status, name))
        if problems:
            failures.extend(problems)
            if args.verbose:
                show_diff(expected, actual)

    for name, arguments, overrides in ENCRYPT_CASES:
        expected = run_error_case(reference_command, name, arguments, overrides)
        actual = run_error_case(candidate_command, name, arguments, overrides)
        problems = compare([expected], [actual])
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-24s" % (status, name))
        if problems:
            failures.extend(problems)
            if args.verbose:
                show_diff(expected, actual)

    for name, arguments in PARAM_ERROR_CASES:
        expected = run_error_case(reference_command, name, arguments, {})
        actual = run_error_case(candidate_command, name, arguments, {})
        problems = compare([expected], [actual])
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-24s" % (status, name))
        if problems:
            failures.extend(problems)
            if args.verbose:
                show_diff(expected, actual)

    for name, arguments, overrides in CHECKSUM_ERROR_CASES:
        expected = run_error_case(reference_command, name, arguments, overrides)
        actual = run_error_case(candidate_command, name, arguments, overrides)
        problems = compare([expected], [actual])
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-24s" % (status, name))
        if problems:
            failures.extend(problems)
            if args.verbose:
                show_diff(expected, actual)

    for name, arguments, overrides in ACTION_ERROR_CASES:
        expected = run_error_case(reference_command, name, arguments, overrides)
        actual = run_error_case(candidate_command, name, arguments, overrides)
        problems = compare([expected], [actual])
        status = "PASS" if not problems else "FAIL"
        print("%-4s %-24s" % (status, name))
        if problems:
            failures.extend(problems)
            if args.verbose:
                show_diff(expected, actual)

    extended_firmwares = [
        {
            "name": "应用固件.bin",
            "flash_addr": "0x08000000",
            "flash_size": 0x4000,
            "origin_data_crc32": "0x12345678",
            "origin_data_checksum": "0x0102030405060708",
        },
        {
            "name": "bootloader.bin",
            "flash_addr": "0x08000000",
            "flash_size": 0x1000,
            "origin_data_crc32": "0x9ABCDEF0",
            "origin_data_checksum": "0x1111222233334444",
        },
    ]
    for index in range(18):
        extended_firmwares.append({
            "name": "fw_%02d_" % index + ("z" * 300 if index == 17 else "x"),
            "flash_addr": "0x08000000",
            "flash_size": 0x1000 + index,
            "origin_data_crc32": "0x1000",
            "origin_data_checksum": "0x2000",
        })
    extended_project = {
        "project": {
            "protocol": "blob",
            "active": True,
            "size": 23602,
            "crc32": 0xFAFEF9BE,
            "name": "测试工程.pkg",
            "disable_readable": 1,
            "option_byte_checksum": "0x11223344",
            "total_checksum": "0x1122334455667788",
            "firmwares": extended_firmwares,
        }
    }
    expected = run_error_case(reference_command, "project-info-extended",
                              ["project-info"], extended_project)
    actual = run_error_case(candidate_command, "project-info-extended",
                            ["project-info"], extended_project)
    problems = compare([expected], [actual])
    status = "PASS" if not problems else "FAIL"
    print("%-4s %-24s" % (status, "project-info-extended"))
    if problems:
        failures.extend(problems)
        if args.verbose:
            show_diff(expected, actual)
    test_bin.unlink(missing_ok=True)
    if failures:
        print("FAILED:")
        for name, problem in failures:
            print("  %s: %s" % (name, problem))
        return 1
    print("all %d cases match" % len(reference))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
