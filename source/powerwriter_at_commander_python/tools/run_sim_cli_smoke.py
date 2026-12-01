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

    server.stop()
    test_bin.unlink(missing_ok=True)
    if failures:
        print("FAILED:", ", ".join(failures))
        return 1
    print("all CLI simulator checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
