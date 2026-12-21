# -*- coding: utf-8 -*-
##
# @file    test_target_checksum.py
# @brief   Core, bridge, CLI, GUI and simulator tests for the target checksum extension.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Tests for the target checksum extension (ATCmdReadTargetChecksum = 503/504)."""

import contextlib
import io
import os
import struct
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from test_bridge import (  # noqa: E402
    CMD_READ_TARGET_CHECKSUM,
    CMD_RSP_TARGET_CHECKSUM,
    FakeDevice,
    LoopTransport,
    make_frame,
    ok_frame,
)
from device_sim import Device as DeviceSimDevice  # noqa: E402
from powerwriter_at import (  # noqa: E402
    ATError,
    PowerWriterAT,
    PowerWriterTargetChecksumError,
    TargetChecksumStatus,
)
from powerwriter_at.constants import (  # noqa: E402
    TARGET_CHECKSUM_EXTENSION_NOTICE,
    describe_target_checksum_status,
)
from powerwriter_at.ffi import Bridge, load_library  # noqa: E402
import powerwriter_at_cli as cli  # noqa: E402


class TargetChecksumTestBase(unittest.TestCase):
    def setUp(self):
        self.device = FakeDevice()
        self.client = PowerWriterAT()
        self.transport = LoopTransport(None, self.device)

        def factory(feed):
            self.transport.feed = feed
            return self.transport

        self.client.open_transport(factory, "simulated target checksum")
        self._log_lines = []
        self.client._log_cb = lambda level, message: self._log_lines.append(
            "[%s] %s" % (level, message))

    def tearDown(self):
        self.client.close()

    def capture_log(self):
        return "\n".join(self._log_lines)

    def assertChecksumError(self, expected_code, expected_status, func,
                            *args, **kwargs):
        with self.assertRaises(PowerWriterTargetChecksumError) as ctx:
            func(*args, **kwargs)
        self.assertEqual(ctx.exception.code, int(expected_code))
        self.assertEqual(ctx.exception.checksum_status, int(expected_status))
        return ctx.exception


class CoreTargetChecksumTests(TargetChecksumTestBase):
    def test_request_layout_and_success(self):
        value = self.client.target_read_checksum(timeout_ms=3000, index=0x2A)
        self.assertEqual(value, 0x12345678)
        self.assertEqual(self.device.commands, [CMD_READ_TARGET_CHECKSUM])
        self.assertEqual(len(self.device.last_checksum_request), 8)
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 3000, 0x2A))
        self.assertEqual(self.device.last_checksum_timeout, 3000)
        self.assertEqual(self.device.last_checksum_index, 0x2A)
        log_text = self.capture_log()
        self.assertIn("Target checksum: 0x12345678"
                      " (timeout=3000 ms, index=0x2A)", log_text)

    def test_default_timeout_and_index(self):
        value = self.client.target_read_checksum()
        self.assertEqual(value, 0x12345678)
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 0, 0))
        self.assertIn("(timeout=3000 ms, index=0x0)", self.capture_log())

    def test_timeout_and_index_bounds(self):
        self.assertEqual(
            self.client.target_read_checksum(
                timeout_ms=120000, index=0xFFFFFFFF),
            0x12345678)
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 120000, 0xFFFFFFFF))

        for timeout_ms in (-1, 120001):
            self.device.commands.clear()
            self.assertChecksumError(
                ATError.TARGET_CHECKSUM_INVALID_PARAMETER,
                TargetChecksumStatus.INVALID_PARAMETER,
                self.client.target_read_checksum, timeout_ms=timeout_ms)
            self.assertEqual(self.device.commands, [])

        for index in (-1, 0x100000000):
            self.device.commands.clear()
            self.assertChecksumError(
                ATError.TARGET_CHECKSUM_INVALID_PARAMETER,
                TargetChecksumStatus.INVALID_PARAMETER,
                self.client.target_read_checksum, index=index)
            self.assertEqual(self.device.commands, [])

    def test_device_statuses_map_to_errors(self):
        cases = [
            (1, ATError.TARGET_CHECKSUM_INVALID_PARAMETER,
             TargetChecksumStatus.INVALID_PARAMETER),
            (2, ATError.TIMEOUT, TargetChecksumStatus.TIMEOUT),
            (3, ATError.BUSY, TargetChecksumStatus.BUSY),
            (4, ATError.TARGET_CHECKSUM_NOT_SUPPORTED,
             TargetChecksumStatus.NOT_SUPPORTED),
            (5, ATError.TARGET_CHECKSUM_FAILED,
             TargetChecksumStatus.FAILED),
        ]
        for wire_status, expected_error, expected_status in cases:
            with self.subTest(wire_status=wire_status):
                self.device.checksum_status = wire_status
                self.device.checksum_value = 0xA5A5A5A5
                exc = self.assertChecksumError(
                    expected_error, expected_status,
                    self.client.target_read_checksum, timeout_ms=500)
                self.assertIn("target checksum failed",
                              str(exc).lower())
        self.device.checksum_status = 0
        self.device.checksum_value = 0x12345678

    def test_wire_transport_error_and_unknown_status(self):
        self.device.checksum_response_hook = lambda _payload: make_frame(
            CMD_RSP_TARGET_CHECKSUM,
            struct.pack("<II", TargetChecksumStatus.TRANSPORT_ERROR, 0))
        try:
            self.assertChecksumError(
                ATError.PACKET, TargetChecksumStatus.TRANSPORT_ERROR,
                self.client.target_read_checksum)
        finally:
            self.device.checksum_response_hook = None

        self.device.checksum_response_hook = lambda _payload: make_frame(
            CMD_RSP_TARGET_CHECKSUM, struct.pack("<II", 99, 0))
        try:
            self.assertChecksumError(
                ATError.PACKET, TargetChecksumStatus.UNKNOWN,
                self.client.target_read_checksum)
        finally:
            self.device.checksum_response_hook = None

    def test_malformed_responses(self):
        def wrong_type(_payload):
            return ok_frame()

        def wrong_size(payload):
            return make_frame(CMD_RSP_TARGET_CHECKSUM, payload[:4])

        for hook in (wrong_type, wrong_size):
            with self.subTest(hook=hook.__name__):
                self.device.checksum_response_hook = hook
                try:
                    self.assertChecksumError(
                        ATError.PACKET,
                        TargetChecksumStatus.TRANSPORT_ERROR,
                        self.client.target_read_checksum)
                finally:
                    self.device.checksum_response_hook = None

    def test_old_firmware_unsupported_maps_to_not_supported(self):
        self.device.error_overrides[CMD_READ_TARGET_CHECKSUM] = int(ATError.CMD)
        try:
            self.assertChecksumError(
                ATError.CMD, TargetChecksumStatus.NOT_SUPPORTED,
                self.client.target_read_checksum)
        finally:
            self.device.error_overrides.pop(CMD_READ_TARGET_CHECKSUM, None)

    def test_status_texts(self):
        self.assertEqual(
            describe_target_checksum_status(TargetChecksumStatus.OK), "OK")
        self.assertEqual(
            describe_target_checksum_status(TargetChecksumStatus.FAILED),
            "failed")
        self.assertEqual(
            describe_target_checksum_status(99),
            "unknown status (0x00000063)")

    def test_bridge_target_read_checksum(self):
        lib, path = load_library()
        holder = {}

        def write_fn(frame, timeout):
            response = self.device.handle(frame)
            if response:
                holder["bridge"].feed(response)
            return True

        bridge = Bridge(lib, False, write_fn, library_path=path)
        holder["bridge"] = bridge
        try:
            value = bridge.target_read_checksum(timeout_ms=4500, index=7)
            self.assertEqual(value, 0x12345678)
            self.assertEqual(self.device.last_checksum_request,
                             struct.pack("<II", 4500, 7))
        finally:
            bridge.close()


class CliTargetChecksumTests(TargetChecksumTestBase):
    def setUp(self):
        super().setUp()

        @contextlib.contextmanager
        def fake_open_device(args, log=None):
            yield self.client

        self._original_open = cli.open_device
        cli.open_device = fake_open_device

    def tearDown(self):
        cli.open_device = self._original_open
        super().tearDown()

    def run_cli(self, *args, expected=0):
        argv = ["--port", "FAKE", "--quiet"] + list(args)
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = cli.main(argv)
        if code != expected:
            self.fail("CLI %r returned %d (expected %d)\nstdout:\n%s\nstderr:\n%s"
                      % (args, code, expected, out.getvalue(), err.getvalue()))
        return out.getvalue(), err.getvalue()

    def test_cli_default_and_options(self):
        self.device.commands.clear()
        out, _err = self.run_cli("target-checksum")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=3000 ms, index=0")
        self.assertEqual(self.device.commands, [CMD_READ_TARGET_CHECKSUM])
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 3000, 0))

        self.device.commands.clear()
        out, _err = self.run_cli(
            "target-checksum", "--timeout", "4500", "--index", "0x2A")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=4500 ms, index=42")
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 4500, 0x2A))

        out, _err = self.run_cli("target-checksum", "--timeout", "0")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=3000 ms, index=0")
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 0, 0))

    def test_cli_flat_command(self):
        self.device.commands.clear()
        out, _err = self.run_cli(
            "-target-checksum", "-t", "5000", "-index", "7")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=5000 ms, index=7")
        self.assertEqual(self.device.commands, [CMD_READ_TARGET_CHECKSUM])
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 5000, 7))

    def test_cli_validation_errors(self):
        self.device.commands.clear()
        for args, expected in [
            (("target-checksum", "--timeout", "120001"),
             "Target checksum timeout must be 0..120000 ms"),
            (("target-checksum", "--index", "-1"),
             "Target checksum index must be 0..0xFFFFFFFF"),
            (("target-checksum", "--index", "0x100000000"),
             "Target checksum index must be 0..0xFFFFFFFF"),
            (("-target-checksum", "-t", "120001"),
             "Target checksum timeout must be 0..120000 ms"),
        ]:
            with self.subTest(args=args):
                with self.assertRaises(SystemExit) as ctx:
                    with contextlib.redirect_stdout(io.StringIO()), \
                            contextlib.redirect_stderr(io.StringIO()):
                        cli.main(["--port", "FAKE", "--quiet"] + list(args))
                self.assertIn(expected, str(ctx.exception))
        self.assertEqual(self.device.commands, [])

    def test_cli_device_failure(self):
        self.device.checksum_status = 5
        out, err = self.run_cli("target-checksum", expected=1)
        self.assertEqual(out, "")
        self.assertIn("Target checksum reading or calculation failed", err)
        self.assertIn("target checksum failed", err.lower())

    def test_cli_help_includes_notice(self):
        parser = cli.build_parser()
        choices = parser._subparsers._group_actions[0].choices
        self.assertIn("target-checksum", choices)
        text = choices["target-checksum"].format_help()
        self.assertIn(TARGET_CHECKSUM_EXTENSION_NOTICE, text)
        self.assertIn("120000", text)
        self.assertIn(TARGET_CHECKSUM_EXTENSION_NOTICE, cli.CPP_HELP)

    def test_cli_extension_group(self):
        self.device.commands.clear()
        out, _err = self.run_cli("extension", "target-checksum")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=3000 ms, index=0")
        self.assertEqual(self.device.commands, [CMD_READ_TARGET_CHECKSUM])
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 3000, 0))

        self.device.commands.clear()
        out, _err = self.run_cli(
            "extension", "target-checksum", "--timeout", "4500", "--index", "0x2A")
        self.assertEqual(
            out.strip(),
            "Target checksum complete: 0x12345678, timeout=4500 ms, index=42")
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 4500, 0x2A))

        out, _err = self.run_cli("extension", "--help")
        self.assertIn("Extension commands", out)
        self.assertIn("offline-start-with-barcode", out)
        self.assertIn("target-checksum", out)

        help_out = io.StringIO()
        with self.assertRaises(SystemExit) as ctx, \
                contextlib.redirect_stdout(help_out):
            cli.main(["extension", "target-checksum", "--help"])
        self.assertEqual(ctx.exception.code, 0)
        self.assertIn(TARGET_CHECKSUM_EXTENSION_NOTICE, help_out.getvalue())

        top_help = cli.build_parser().format_help()
        self.assertIn("Extension commands (chip-specific / custom firmware support):", top_help)
        self.assertIn("extension target-checksum", top_help)
        self.assertNotIn("    target-checksum     Read the target checksum", top_help)

        self.device.commands.clear()
        err = io.StringIO()
        with contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
            code = cli.main(["extension"])
        self.assertEqual(code, 2)
        self.assertIn("<extension-command>", err.getvalue())
        with contextlib.redirect_stderr(io.StringIO()), contextlib.redirect_stdout(io.StringIO()):
            code = cli.main(["extension", "bogus"])
        self.assertEqual(code, 2)
        self.assertEqual(self.device.commands, [])


class _DeviceSimTransport:
    """Transport feeding frames to the independent device_sim.Device."""

    def __init__(self, feed, device):
        self.feed = feed
        self.device = device
        self.is_open = True

    def write(self, data):
        for response in self.device.handle(bytes(data)):
            self.feed(response)

    def close(self):
        self.is_open = False

    def set_baudrate(self, baudrate):
        pass


class DeviceSimTargetChecksumTests(unittest.TestCase):
    def open_device_sim(self, scenario, encrypt=False):
        sim = DeviceSimDevice(scenario)
        client = PowerWriterAT(encrypt=encrypt)
        transport = _DeviceSimTransport(None, sim)

        def factory(feed):
            transport.feed = feed
            return transport

        client.open_transport(factory, "device_sim target checksum")
        self.addCleanup(client.close)
        return client, sim

    def test_device_sim_plain_and_encrypted(self):
        for encrypt in (False, True):
            with self.subTest(encrypt=encrypt):
                client, sim = self.open_device_sim(
                    {
                        "encrypt": encrypt,
                        "checksum": {"value": "0xCAFEBABE"},
                    },
                    encrypt=encrypt,
                )
                value = client.target_read_checksum(timeout_ms=4000, index=9)
                self.assertEqual(value, 0xCAFEBABE)
                self.assertEqual(sim.last_checksum_request,
                                 {"timeout_ms": 4000, "index": 9})

    def test_device_sim_status_failure_and_timeout(self):
        client, _sim = self.open_device_sim(
            {"checksum": {"status": 5}})
        with self.assertRaises(PowerWriterTargetChecksumError) as ctx:
            client.target_read_checksum()
        self.assertEqual(ctx.exception.code,
                         int(ATError.TARGET_CHECKSUM_FAILED))
        self.assertEqual(ctx.exception.checksum_status,
                         int(TargetChecksumStatus.FAILED))

        client, _sim = self.open_device_sim(
            {"checksum": {"enabled": False}})
        with self.assertRaises(PowerWriterTargetChecksumError) as ctx:
            client.target_read_checksum()
        self.assertEqual(ctx.exception.code,
                         int(ATError.TARGET_CHECKSUM_NOT_SUPPORTED))
        self.assertEqual(ctx.exception.checksum_status,
                         int(TargetChecksumStatus.NOT_SUPPORTED))

        client, _sim = self.open_device_sim(
            {"checksum": {"delay_ms": 30}})
        with self.assertRaises(PowerWriterTargetChecksumError) as ctx:
            client.target_read_checksum(timeout_ms=1)
        self.assertEqual(ctx.exception.code, int(ATError.TIMEOUT))
        self.assertEqual(ctx.exception.checksum_status,
                         int(TargetChecksumStatus.TIMEOUT))


if __name__ == "__main__":
    unittest.main(verbosity=2)
