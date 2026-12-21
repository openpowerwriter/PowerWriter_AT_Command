# -*- coding: utf-8 -*-
##
# @file    test_target_actions.py
# @brief   Core, bridge, CLI and simulator tests for the target action extensions.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Tests for the target action extensions (505/506, 507/508, 509/510)."""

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
    CMD_BUS_RECOVER,
    CMD_RSP_BUS_RECOVER,
    CMD_RSP_TARGET_ENTER_TEST_MODE,
    CMD_RSP_TARGET_POWER_ON_RESET,
    CMD_TARGET_ENTER_TEST_MODE,
    CMD_TARGET_POWER_ON_RESET,
    FakeDevice,
    LoopTransport,
    make_frame,
    ok_frame,
)
from device_sim import Device as DeviceSimDevice  # noqa: E402
from powerwriter_at import (  # noqa: E402
    ATError,
    PowerWriterAT,
    PowerWriterTargetActionError,
    TargetActionStatus,
)
from powerwriter_at.constants import (  # noqa: E402
    TARGET_ACTION_EXTENSION_NOTICE,
    describe_target_action_status,
)
from powerwriter_at.ffi import Bridge, load_library  # noqa: E402
import powerwriter_at_cli as cli  # noqa: E402


class TargetActionTestBase(unittest.TestCase):
    def setUp(self):
        self.device = FakeDevice()
        self.client = PowerWriterAT()
        self.transport = LoopTransport(None, self.device)

        def factory(feed):
            self.transport.feed = feed
            return self.transport

        self.client.open_transport(factory, "simulated target action")
        self._log_lines = []
        self.client._log_cb = lambda level, message: self._log_lines.append(
            "[%s] %s" % (level, message))

    def tearDown(self):
        self.client.close()

    def capture_log(self):
        return "\n".join(self._log_lines)

    def assertActionError(self, expected_code, expected_status, func,
                          *args, **kwargs):
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            func(*args, **kwargs)
        self.assertEqual(ctx.exception.code, int(expected_code))
        self.assertEqual(ctx.exception.action_status, int(expected_status))
        return ctx.exception


class CoreTargetActionTests(TargetActionTestBase):
    def test_power_on_reset_layout_and_success(self):
        self.client.target_power_on_reset(timeout_ms=4500, index=0x2A)
        self.assertEqual(
            self.device.commands, [CMD_TARGET_POWER_ON_RESET])
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 4500, 0x2A))
        self.assertEqual(self.device.last_power_on_reset_timeout, 4500)
        self.assertEqual(self.device.last_power_on_reset_index, 0x2A)
        self.assertIn("PowerOnReset: timeout=4500 ms index=0x2A",
                      self.capture_log())

    def test_enter_test_mode_layout_and_success(self):
        self.client.target_enter_test_mode(
            timeout_ms=3000, index=0x2A, mode=5)
        self.assertEqual(
            self.device.commands, [CMD_TARGET_ENTER_TEST_MODE])
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 3000, 0x2A, 5))
        self.assertEqual(self.device.last_enter_test_mode_mode, 5)
        self.assertIn("Enter test mode: mode=5 timeout=3000 ms index=0x2A",
                      self.capture_log())

    def test_bus_recover_layout_and_success(self):
        self.client.bus_recover(
            timeout_ms=3000, index=3, bus=2, scl_pulses=12)
        self.assertEqual(self.device.commands, [CMD_BUS_RECOVER])
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 3000, 3, 2, 12))
        self.assertEqual(self.device.last_bus_recover_scl_pulses, 12)
        self.assertIn("Bus recover: bus=2 scl-pulses=12 timeout=3000 ms index=0x3",
                      self.capture_log())

    def test_defaults(self):
        self.client.target_power_on_reset()
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 0, 0))
        self.assertIn("PowerOnReset: timeout=3000 ms index=0x0",
                      self.capture_log())
        self.client.target_enter_test_mode()
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 0, 0, 0))
        self.client.bus_recover()
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 0, 0, 0, 0))
        self.assertIn("Bus recover: bus=0 scl-pulses=9 timeout=3000 ms index=0x0",
                      self.capture_log())

    def test_bounds_and_local_validation(self):
        self.client.target_power_on_reset(
            timeout_ms=120000, index=0xFFFFFFFF)
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 120000, 0xFFFFFFFF))

        for method, kwargs in [
            (self.client.target_power_on_reset, {"timeout_ms": -1}),
            (self.client.target_power_on_reset, {"timeout_ms": 120001}),
            (self.client.target_power_on_reset, {"index": -1}),
            (self.client.target_power_on_reset, {"index": 0x100000000}),
            (self.client.target_enter_test_mode, {"timeout_ms": 120001}),
            (self.client.target_enter_test_mode, {"index": -1}),
            (self.client.target_enter_test_mode, {"mode": -1}),
            (self.client.target_enter_test_mode, {"mode": 0x100000000}),
            (self.client.bus_recover, {"timeout_ms": 120001}),
            (self.client.bus_recover, {"index": -1}),
            (self.client.bus_recover, {"bus": -1}),
            (self.client.bus_recover, {"bus": 0x100000000}),
            (self.client.bus_recover, {"scl_pulses": -1}),
            (self.client.bus_recover, {"scl_pulses": 256}),
        ]:
            with self.subTest(method=method.__name__, kwargs=kwargs):
                self.device.commands.clear()
                self.assertActionError(
                    ATError.TARGET_ACTION_INVALID_PARAMETER,
                    TargetActionStatus.INVALID_PARAMETER,
                    method, **kwargs)
                self.assertEqual(self.device.commands, [])

    def test_scl_pulses_zero_and_max_are_accepted(self):
        self.client.bus_recover(scl_pulses=0)
        self.assertEqual(self.device.last_bus_recover_scl_pulses, 0)
        self.client.bus_recover(scl_pulses=255)
        self.assertEqual(self.device.last_bus_recover_scl_pulses, 255)

    def test_device_statuses_map_to_errors(self):
        cases = [
            (1, ATError.TARGET_ACTION_INVALID_PARAMETER,
             TargetActionStatus.INVALID_PARAMETER),
            (2, ATError.TIMEOUT, TargetActionStatus.TIMEOUT),
            (3, ATError.BUSY, TargetActionStatus.BUSY),
            (4, ATError.TARGET_ACTION_NOT_SUPPORTED,
             TargetActionStatus.NOT_SUPPORTED),
            (5, ATError.TARGET_ACTION_FAILED,
             TargetActionStatus.FAILED),
        ]
        for wire_status, expected_error, expected_status in cases:
            with self.subTest(wire_status=wire_status):
                self.device.power_on_reset_status = wire_status
                self.assertActionError(
                    expected_error, expected_status,
                    self.client.target_power_on_reset)
                self.device.power_on_reset_status = 0
                self.device.enter_test_mode_status = wire_status
                self.assertActionError(
                    expected_error, expected_status,
                    self.client.target_enter_test_mode)
                self.device.enter_test_mode_status = 0
                self.device.bus_recover_status = wire_status
                self.assertActionError(
                    expected_error, expected_status,
                    self.client.bus_recover)
                self.device.bus_recover_status = 0

    def test_wire_transport_error_and_unknown_status(self):
        for wire_status, expected_status in [
            (TargetActionStatus.TRANSPORT_ERROR,
             TargetActionStatus.TRANSPORT_ERROR),
            (99, TargetActionStatus.UNKNOWN),
        ]:
            self.device.action_response_hooks["power_on_reset"] = (
                lambda _payload, value=wire_status: make_frame(
                    CMD_RSP_TARGET_POWER_ON_RESET,
                    struct.pack("<II", value, 0)))
            try:
                self.assertActionError(
                    ATError.PACKET, expected_status,
                    self.client.target_power_on_reset)
            finally:
                self.device.action_response_hooks.pop("power_on_reset", None)

    def test_malformed_responses(self):
        cases = [
            ("power_on_reset", lambda _payload: ok_frame(),
             CMD_RSP_TARGET_POWER_ON_RESET, self.client.target_power_on_reset),
            ("power_on_reset",
             lambda payload: make_frame(CMD_RSP_TARGET_POWER_ON_RESET, payload[:4]),
             CMD_RSP_TARGET_POWER_ON_RESET, self.client.target_power_on_reset),
            ("enter_test_mode", lambda _payload: ok_frame(),
             CMD_RSP_TARGET_ENTER_TEST_MODE, self.client.target_enter_test_mode),
            ("enter_test_mode",
             lambda payload: make_frame(CMD_RSP_TARGET_ENTER_TEST_MODE, payload[:4]),
             CMD_RSP_TARGET_ENTER_TEST_MODE, self.client.target_enter_test_mode),
            ("bus_recover", lambda _payload: ok_frame(),
             CMD_RSP_BUS_RECOVER, self.client.bus_recover),
            ("bus_recover",
             lambda payload: make_frame(CMD_RSP_BUS_RECOVER, payload[:4]),
             CMD_RSP_BUS_RECOVER, self.client.bus_recover),
        ]
        for hook_name, hook, _response, method in cases:
            with self.subTest(hook_name=hook_name, hook=hook):
                self.device.action_response_hooks[hook_name] = hook
                try:
                    self.assertActionError(
                        ATError.PACKET,
                        TargetActionStatus.TRANSPORT_ERROR,
                        method)
                finally:
                    self.device.action_response_hooks.pop(hook_name, None)

    def test_old_firmware_unsupported_maps_to_not_supported(self):
        for command, method in [
            (CMD_TARGET_POWER_ON_RESET, self.client.target_power_on_reset),
            (CMD_TARGET_ENTER_TEST_MODE, self.client.target_enter_test_mode),
            (CMD_BUS_RECOVER, self.client.bus_recover),
        ]:
            with self.subTest(command=command):
                self.device.error_overrides[command] = int(ATError.CMD)
                try:
                    self.assertActionError(
                        ATError.CMD, TargetActionStatus.NOT_SUPPORTED,
                        method)
                finally:
                    self.device.error_overrides.pop(command, None)

    def test_status_texts(self):
        self.assertEqual(
            describe_target_action_status(TargetActionStatus.OK), "OK")
        self.assertEqual(
            describe_target_action_status(TargetActionStatus.NOT_SUPPORTED),
            "not supported")
        self.assertEqual(
            describe_target_action_status(99),
            "unknown status (0x00000063)")

    def test_bridge_target_actions(self):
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
            bridge.target_power_on_reset(timeout_ms=4500, index=7)
            self.assertEqual(self.device.last_power_on_reset_request,
                             struct.pack("<II", 4500, 7))
            bridge.target_enter_test_mode(timeout_ms=3000, index=8, mode=5)
            self.assertEqual(self.device.last_enter_test_mode_request,
                             struct.pack("<III", 3000, 8, 5))
            bridge.bus_recover(timeout_ms=2000, index=9, bus=2, scl_pulses=12)
            self.assertEqual(self.device.last_bus_recover_request,
                             struct.pack("<IIII", 2000, 9, 2, 12))
        finally:
            bridge.close()


class CliTargetActionTests(TargetActionTestBase):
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

    def test_cli_defaults_and_options(self):
        out, _err = self.run_cli("power-on-reset")
        self.assertEqual(
            out.strip(), "PowerOnReset complete: timeout=3000 ms, index=0")
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 3000, 0))

        out, _err = self.run_cli(
            "extension", "power-on-reset", "--timeout", "4500",
            "--index", "0x2A")
        self.assertEqual(
            out.strip(), "PowerOnReset complete: timeout=4500 ms, index=42")
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 4500, 0x2A))

        out, _err = self.run_cli("enter-test-mode")
        self.assertEqual(
            out.strip(),
            "Enter test mode complete: mode=0, timeout=3000 ms, index=0")
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 3000, 0, 0))

        out, _err = self.run_cli(
            "extension", "enter-test-mode", "--timeout", "4500",
            "--index", "7", "--mode", "5")
        self.assertEqual(
            out.strip(),
            "Enter test mode complete: mode=5, timeout=4500 ms, index=7")
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 4500, 7, 5))

        out, _err = self.run_cli("bus-recover")
        self.assertEqual(
            out.strip(),
            "Bus recover complete: bus=0, scl-pulses=9, "
            "timeout=3000 ms, index=0")
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 3000, 0, 0, 9))

        out, _err = self.run_cli(
            "extension", "bus-recover", "--timeout", "0", "--index", "3",
            "--bus", "2", "--scl-pulses", "0")
        self.assertEqual(
            out.strip(),
            "Bus recover complete: bus=2, scl-pulses=9, "
            "timeout=3000 ms, index=3")
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 0, 3, 2, 0))

    def test_cli_validation_errors(self):
        cases = [
            (("power-on-reset", "--timeout", "120001"),
             "PowerOnReset timeout must be 0..120000 ms"),
            (("power-on-reset", "--index", "-1"),
             "PowerOnReset index must be 0..0xFFFFFFFF"),
            (("power-on-reset", "--index", "0x100000000"),
             "PowerOnReset index must be 0..0xFFFFFFFF"),
            (("enter-test-mode", "--timeout", "-1"),
             "Enter test mode timeout must be 0..120000 ms"),
            (("enter-test-mode", "--index", "-1"),
             "Enter test mode index must be 0..0xFFFFFFFF"),
            (("enter-test-mode", "--mode", "-1"),
             "Enter test mode mode must be 0..0xFFFFFFFF"),
            (("enter-test-mode", "--mode", "0x100000000"),
             "Enter test mode mode must be 0..0xFFFFFFFF"),
            (("bus-recover", "--timeout", "120001"),
             "Bus recover timeout must be 0..120000 ms"),
            (("bus-recover", "--index", "0x100000000"),
             "Bus recover index must be 0..0xFFFFFFFF"),
            (("bus-recover", "--bus", "-1"),
             "Bus recover bus must be 0..0xFFFFFFFF"),
            (("bus-recover", "--scl-pulses", "-1"),
             "Bus recover SCL pulses must be 0..255"),
            (("bus-recover", "--scl-pulses", "256"),
             "Bus recover SCL pulses must be 0..255"),
            (("extension", "power-on-reset", "--timeout", "120001"),
             "PowerOnReset timeout must be 0..120000 ms"),
            (("extension", "enter-test-mode", "--mode", "0x100000000"),
             "Enter test mode mode must be 0..0xFFFFFFFF"),
            (("extension", "bus-recover", "--scl-pulses", "256"),
             "Bus recover SCL pulses must be 0..255"),
        ]
        for args, expected in cases:
            with self.subTest(args=args):
                with self.assertRaises(SystemExit) as ctx:
                    with contextlib.redirect_stdout(io.StringIO()), \
                            contextlib.redirect_stderr(io.StringIO()):
                        cli.main(["--port", "FAKE", "--quiet"] + list(args))
                self.assertIn(expected, str(ctx.exception))
        self.assertEqual(self.device.commands, [])

    def test_cli_device_failure(self):
        self.device.power_on_reset_status = 5
        out, err = self.run_cli("power-on-reset", expected=1)
        self.assertEqual(out, "")
        self.assertIn("Target action execution failed", err)
        self.assertIn("power on reset failed", err.lower())

        self.device.power_on_reset_status = 0
        self.device.enter_test_mode_status = 4
        _out, err = self.run_cli("enter-test-mode", expected=1)
        self.assertIn("Target action command is not supported", err)
        self.device.enter_test_mode_status = 0

        self.device.bus_recover_status = 2
        _out, err = self.run_cli("bus-recover", expected=1)
        self.assertIn("Timed out", err)

    def test_cli_help_includes_notice(self):
        parser = cli.build_parser()
        choices = parser._subparsers._group_actions[0].choices
        for name in ("power-on-reset", "enter-test-mode", "bus-recover"):
            self.assertIn(name, choices)
            self.assertIn(TARGET_ACTION_EXTENSION_NOTICE,
                          choices[name].format_help())
        self.assertIn(TARGET_ACTION_EXTENSION_NOTICE, cli.CPP_HELP)
        self.assertIn("power-on-reset", cli.CPP_HELP)
        self.assertIn("enter-test-mode", cli.CPP_HELP)
        self.assertIn("bus-recover", cli.CPP_HELP)

        out, _err = self.run_cli("extension", "--help")
        self.assertIn("power-on-reset", out)
        self.assertIn("enter-test-mode", out)
        self.assertIn("bus-recover", out)
        top_help = cli.build_parser().format_help()
        self.assertIn("extension power-on-reset", top_help)
        self.assertIn("extension enter-test-mode", top_help)
        self.assertIn("extension bus-recover", top_help)
        self.assertNotIn("    power-on-reset", top_help)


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


class DeviceSimTargetActionTests(unittest.TestCase):
    def open_device_sim(self, scenario, encrypt=False):
        sim = DeviceSimDevice(scenario)
        client = PowerWriterAT(encrypt=encrypt)
        transport = _DeviceSimTransport(None, sim)

        def factory(feed):
            transport.feed = feed
            return transport

        client.open_transport(factory, "device_sim target action")
        self.addCleanup(client.close)
        return client, sim

    def test_device_sim_plain_and_encrypted(self):
        for encrypt in (False, True):
            with self.subTest(encrypt=encrypt):
                client, sim = self.open_device_sim(
                    {"encrypt": encrypt}, encrypt=encrypt)
                client.target_power_on_reset(timeout_ms=4000, index=9)
                self.assertEqual(sim.last_power_on_reset_request,
                                 {"timeout_ms": 4000, "index": 9})
                client.target_enter_test_mode(
                    timeout_ms=5000, index=10, mode=5)
                self.assertEqual(
                    sim.last_enter_test_mode_request,
                    {"timeout_ms": 5000, "index": 10, "mode": 5})
                client.bus_recover(
                    timeout_ms=6000, index=11, bus=2, scl_pulses=12)
                self.assertEqual(
                    sim.last_bus_recover_request,
                    {"timeout_ms": 6000, "index": 11, "bus": 2,
                     "scl_pulses": 12})

    def test_device_sim_status_failure_and_disabled(self):
        client, _sim = self.open_device_sim(
            {"actions": {"power_on_reset": {"status": 5}}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.target_power_on_reset()
        self.assertEqual(ctx.exception.code, int(ATError.TARGET_ACTION_FAILED))
        self.assertEqual(ctx.exception.action_status,
                         int(TargetActionStatus.FAILED))

        client, _sim = self.open_device_sim(
            {"actions": {"enter_test_mode": {"enabled": False}}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.target_enter_test_mode()
        self.assertEqual(ctx.exception.code,
                         int(ATError.TARGET_ACTION_NOT_SUPPORTED))
        self.assertEqual(ctx.exception.action_status,
                         int(TargetActionStatus.NOT_SUPPORTED))

        client, _sim = self.open_device_sim({"actions": {"enabled": False}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.bus_recover()
        self.assertEqual(ctx.exception.code,
                         int(ATError.TARGET_ACTION_NOT_SUPPORTED))

        client, _sim = self.open_device_sim(
            {"actions": {"bus_recover": {"status": 3}}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.bus_recover()
        self.assertEqual(ctx.exception.code, int(ATError.BUSY))
        self.assertEqual(ctx.exception.action_status,
                         int(TargetActionStatus.BUSY))

    def test_device_sim_timeout_status(self):
        client, _sim = self.open_device_sim(
            {"actions": {"enter_test_mode": {"delay_ms": 30}}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.target_enter_test_mode(timeout_ms=1)
        self.assertEqual(ctx.exception.code, int(ATError.TIMEOUT))
        self.assertEqual(ctx.exception.action_status,
                         int(TargetActionStatus.TIMEOUT))

        client, _sim = self.open_device_sim(
            {"actions": {"bus_recover": {"delay_ms": 30}}})
        with self.assertRaises(PowerWriterTargetActionError) as ctx:
            client.bus_recover(timeout_ms=1)
        self.assertEqual(ctx.exception.code, int(ATError.TIMEOUT))
        self.assertEqual(ctx.exception.action_status,
                         int(TargetActionStatus.TIMEOUT))


if __name__ == "__main__":
    unittest.main(verbosity=2)
