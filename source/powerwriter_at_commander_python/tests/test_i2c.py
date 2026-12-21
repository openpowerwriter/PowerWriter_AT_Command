# -*- coding: utf-8 -*-
##
# @file    test_i2c.py
# @brief   Core, bridge and simulator tests for the I2C pass-through extension.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Full simulation tests for the I2C pass-through extension (ATCmdI2cTransfer).

Coverage:
* C core API validation, framing, response validation and error mapping.
* Standard I2C slave transactions over a software bus: single/continuous
  read and write, Repeated START and STOP+START, 7-bit and 10-bit addressing,
  address/register/data NACK, timeout, bus error and arbitration loss.
* Renesas RRW30100 register-level flows: passcode unlock, byte-mode OTP
  programming, RAM-mode OTP programming (including the 2048-byte chunk
  boundary), OTP read and CRC check.
* Integration with the independent device_sim.py responder, including an
  AES128-CBC encrypted session.
"""

import ctypes
import os
import struct
import sys
import unittest
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from test_bridge import (  # noqa: E402
    CMD_I2C_TRANSFER,
    CMD_RSP_I2C_TRANSFER,
    FakeDevice,
    LoopTransport,
    STATUS_OK,
    make_frame,
    ok_frame,
)
from device_sim import Device as DeviceSimDevice  # noqa: E402
from renesas_i2c_sim import (  # noqa: E402
    I2C_FLAG_REPEATED_START,
    I2C_FLAG_TEN_BIT_ADDRESS,
    I2C_STATUS_ADDRESS_NACK,
    I2C_STATUS_ARBITRATION_LOST,
    I2C_STATUS_BUS_ERROR,
    I2C_STATUS_DATA_NACK,
    I2C_STATUS_INVALID_PARAMETER,
    I2C_STATUS_NOT_SUPPORTED,
    I2C_STATUS_OK,
    I2C_STATUS_ACCESS_NACK,
    I2C_STATUS_TIMEOUT,
    I2C_STATUS_TRANSPORT_ERROR,
    I2cTransferResult,
    RegisterI2cSlave,
    RenesasRrw30100Slave,
    pack_i2c_response,
)
from powerwriter_at import (  # noqa: E402
    ATError,
    I2cStatus,
    PowerWriterAT,
    PowerWriterATError,
    PowerWriterI2cError,
)


class DeviceSimTransport:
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


class I2cTestBase(unittest.TestCase):
    def setUp(self):
        self.device = FakeDevice()
        self.client = PowerWriterAT()
        self.transport = LoopTransport(None, self.device)

        def factory(feed):
            self.transport.feed = feed
            return self.transport

        self.client.open_transport(factory, "simulated I2C")

    def tearDown(self):
        self.client.close()

    def assertI2cError(self, expected_code, expected_status, func, *args, **kwargs):
        with self.assertRaises(PowerWriterI2cError) as ctx:
            func(*args, **kwargs)
        self.assertEqual(ctx.exception.code, int(expected_code))
        self.assertEqual(ctx.exception.i2c_status, int(expected_status))
        return ctx.exception


class StandardI2cTests(I2cTestBase):
    def test_single_byte_write_and_read(self):
        self.client.i2c_write(0x50, b"\xA5", access_address=0x10, access_address_length=1)
        self.assertEqual(self.device.register_slave.memory[0x10], 0xA5)
        result = self.device.last_i2c_result
        self.assertEqual(result.status, I2C_STATUS_OK)
        self.assertEqual(result.write_length, 1)
        trace = result.trace
        self.assertIn(("write", "access", 0x10, True, 0), trace)
        self.assertIn(("write", "data", 0xA5, True, 1), trace)
        self.assertIn(("stop",), trace)

        data = self.client.i2c_read(0x50, 1, access_address=0x10, access_address_length=1)
        self.assertEqual(data, b"\xA5")
        result = self.device.last_i2c_result
        self.assertEqual(result.status, I2C_STATUS_OK)
        self.assertEqual(result.write_length, 0)
        self.assertEqual(result.read_length, 1)
        self.assertIn(("repeated_start",), result.trace)
        self.assertIn(("read", 0xA5, False, 0), result.trace)

    def test_continuous_write_and_read(self):
        payload = b"\x10\x20\x30\x40\x50"
        self.client.i2c_write(0x50, payload, access_address=0x20, access_address_length=1)
        self.assertEqual(bytes(self.device.register_slave.memory[0x20:0x25]), payload)
        result = self.device.last_i2c_result
        self.assertEqual(result.write_length, len(payload))
        self.assertEqual(
            [entry for entry in result.trace if entry[0] == "write" and entry[1] == "data"],
            [("write", "data", b, True, i + 1) for i, b in enumerate(payload)],
        )

        data = self.client.i2c_read(0x50, 5, access_address=0x20, access_address_length=1)
        self.assertEqual(data, payload)
        result = self.device.last_i2c_result
        read_entries = [e for e in result.trace if e[0] == "read"]
        self.assertEqual(len(read_entries), 5)
        self.assertEqual([e[2] for e in read_entries], [True, True, True, True, False])

    def test_two_byte_register_prefix(self):
        slave = RegisterI2cSlave(0x51, memory_size=256, address_width=2)
        self.device.i2c_bus.add_slave(slave)
        self.client.i2c_write(
            0x51, b"\x11\x22", access_address=0x1234, access_address_length=2)
        self.assertEqual(slave.memory[0x34], 0x11)
        self.assertEqual(slave.memory[0x35], 0x22)
        result = self.device.last_i2c_result
        self.assertEqual(result.trace[2], ("write", "access", 0x12, True, 0))
        self.assertEqual(result.trace[3], ("write", "access", 0x34, True, 1))
        data = self.client.i2c_read(
            0x51, 2, access_address=0x1234, access_address_length=2)
        self.assertEqual(data, b"\x11\x22")

    def test_raw_write_and_direct_read(self):
        self.client.i2c_write(0x60, b"\x01\x02\x03")
        self.assertEqual(bytes(self.device.raw_slave.writes), b"\x01\x02\x03")
        result = self.device.last_i2c_result
        self.assertEqual(
            [e[1] for e in result.trace if e[0] == "write" and len(e) > 1],
            ["data", "data", "data"],
        )
        self.assertEqual(self.client.i2c_read(0x60, 4), b"\x00\x01\x02\x03")
        result = self.device.last_i2c_result
        self.assertEqual(result.trace[0][0], "config")
        self.assertEqual(result.trace[1], ("start", 0x60, "R", False, True))
        self.assertNotIn(("repeated_start",), result.trace)

    def test_repeated_start_versus_stop_start(self):
        self.device.register_slave.memory[0x30] = 0x77
        self.assertEqual(
            self.client.i2c_read(
                0x50, 1, access_address=0x30, access_address_length=1,
                flags=I2C_FLAG_REPEATED_START),
            b"\x77",
        )
        repeated_trace = self.device.last_i2c_result.trace
        self.assertIn(("repeated_start",), repeated_trace)
        self.assertEqual(self.device.register_slave.restart_events, 1)

        self.assertEqual(
            self.client.i2c_read(
                0x50, 1, access_address=0x30, access_address_length=1, flags=0),
            b"\x77",
        )
        stop_start_trace = self.device.last_i2c_result.trace
        self.assertNotIn(("repeated_start",), stop_start_trace)
        stop_index = stop_start_trace.index(("stop",))
        start_read_index = next(
            i for i, e in enumerate(stop_start_trace)
            if e[0] == "start" and e[2] == "R"
        )
        self.assertLess(stop_index, start_read_index)
        self.assertEqual(self.device.register_slave.restart_events, 1)

    def test_register_only_write_sets_pointer_and_direct_read_reuses_it(self):
        self.device.register_slave.memory[0x10] = 0x9C
        self.client.i2c_write(0x50, b"", access_address=0x10, access_address_length=1)
        self.assertEqual(self.device.last_i2c_result.write_length, 0)
        self.assertEqual(self.device.last_i2c_result.status, I2C_STATUS_OK)
        # Direct read (no register prefix) uses the retained pointer.
        data = self.client.i2c_read(
            0x50, 1, flags=I2C_FLAG_REPEATED_START)
        self.assertEqual(data, b"\x9C")
        result = self.device.last_i2c_result
        self.assertNotIn(("repeated_start",), result.trace)
        self.assertEqual(result.trace[1], ("start", 0x50, "R", False, True))

    def test_empty_write_is_address_probe(self):
        self.client.i2c_write(0x50, b"")
        result = self.device.last_i2c_result
        self.assertEqual(result.status, I2C_STATUS_OK)
        self.assertIn(("start", 0x50, "W", False, True), result.trace)
        self.assertIn(("stop",), result.trace)
        self.assertEqual(result.write_length, 0)
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_write, 0x7E, b"")

    def test_ten_bit_addressing(self):
        self.client.i2c_write(
            0x2A5, b"\x5A", access_address=0x05, access_address_length=1,
            flags=I2C_FLAG_TEN_BIT_ADDRESS)
        self.assertEqual(self.device.ten_bit_slave.memory[0x05], 0x5A)
        self.assertEqual(self.device.last_i2c_result.trace[1][3], True)
        data = self.client.i2c_read(
            0x2A5, 1, access_address=0x05, access_address_length=1,
            flags=I2C_FLAG_TEN_BIT_ADDRESS | I2C_FLAG_REPEATED_START)
        self.assertEqual(data, b"\x5A")
        self.assertEqual(
            [e for e in self.device.last_i2c_result.trace if e[0] == "start"][1][3],
            True,
        )
        # The same numeric address without the 10-bit flag is a different slave.
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_read, 0x25, 1)
        # 7-bit Renesas slave is not selected by a 10-bit request for 0x49.
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_read, 0x49, 1, flags=I2C_FLAG_TEN_BIT_ADDRESS)

    def test_address_nack_read_and_write(self):
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_read, 0x7E, 1, access_address=0x00,
            access_address_length=1)
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_write, 0x7E, b"\x01", access_address=0x00,
            access_address_length=1)

    def test_register_nack_and_data_nack(self):
        slave = self.device.register_slave
        slave.nack_write_index = 0
        self.assertI2cError(
            ATError.I2C_ACCESS_NACK, I2C_STATUS_ACCESS_NACK,
            self.client.i2c_write, 0x50, b"\xAA",
            access_address=0x10, access_address_length=1)
        self.assertEqual(self.device.last_i2c_result.write_length, 0)
        self.assertEqual(slave.memory[0x10], 0x00)

        slave.nack_write_index = 2
        self.assertI2cError(
            ATError.I2C_DATA_NACK, I2C_STATUS_DATA_NACK,
            self.client.i2c_write, 0x50, b"\x11\x22\x33",
            access_address=0x10, access_address_length=1)
        result = self.device.last_i2c_result
        self.assertEqual(result.write_length, 1)
        self.assertEqual(slave.memory[0x10], 0x11)
        self.assertEqual(slave.memory[0x11], 0x00)

        slave.nack_write_index = None

    def test_read_address_nack_after_register_prefix(self):
        self.device.register_slave.nack_read_address = True
        self.assertI2cError(
            ATError.I2C_ADDRESS_NACK, I2C_STATUS_ADDRESS_NACK,
            self.client.i2c_read, 0x50, 2, access_address=0x10,
            access_address_length=1)
        result = self.device.last_i2c_result
        self.assertEqual(result.read_length, 0)
        self.assertIn(("address_nack", 0x50), result.trace)

    def test_timeout_default_and_override(self):
        slave = self.device.register_slave
        slave.memory[0x10] = 0xAB
        slave.stretch_ms = 2000
        self.assertI2cError(
            ATError.TIMEOUT, I2C_STATUS_TIMEOUT,
            self.client.i2c_read, 0x50, 1, access_address=0x10,
            access_address_length=1, timeout_ms=0)
        self.assertEqual(self.device.last_i2c_result.trace[0][1]["timeout_ms"], 1000)
        # A longer requested timeout is allowed to complete.
        data = self.client.i2c_read(
            0x50, 1, access_address=0x10, access_address_length=1, timeout_ms=5000)
        self.assertEqual(data, b"\xAB")
        self.assertEqual(self.device.last_i2c_result.trace[0][1]["timeout_ms"], 5000)
        slave.stretch_ms = 0

    def test_bus_error_read_and_arbitration_lost(self):
        slave = self.device.register_slave
        slave.bus_error_write_index = 1
        self.assertI2cError(
            ATError.I2C_BUS_ERROR, I2C_STATUS_BUS_ERROR,
            self.client.i2c_write, 0x50, b"\x01",
            access_address=0x10, access_address_length=1)
        slave.bus_error_write_index = None

        slave.arbitration_lost = True
        self.assertI2cError(
            ATError.I2C_ARBITRATION_LOST, I2C_STATUS_ARBITRATION_LOST,
            self.client.i2c_read, 0x50, 1)
        slave.arbitration_lost = False

        slave.bus_error_read_index = 1
        self.assertI2cError(
            ATError.I2C_BUS_ERROR, I2C_STATUS_BUS_ERROR,
            self.client.i2c_read, 0x50, 3, access_address=0x10,
            access_address_length=1)
        result = self.device.last_i2c_result
        self.assertEqual(result.read_length, 1)
        self.assertEqual(result.read_data, b"\x00")
        slave.bus_error_read_index = None

    def test_clock_defaults_and_unsupported_modes(self):
        self.client.i2c_read(0x50, 1, access_address=0x10, access_address_length=1)
        config = self.device.last_i2c_result.trace[0][1]
        self.assertEqual(config, {"clock_khz": 100, "timeout_ms": 1000,
                                  "index": 0})

        self.client.i2c_read(
            0x50, 1, access_address=0x10, access_address_length=1,
            clock_khz=400, timeout_ms=5000, index=7)
        config = self.device.last_i2c_result.trace[0][1]
        self.assertEqual(config, {"clock_khz": 400, "timeout_ms": 5000,
                                  "index": 7})

        self.client.i2c_read(
            0x50, 1, access_address=0x10, access_address_length=1, clock_khz=1000)

        self.assertI2cError(
            ATError.I2C_NOT_SUPPORTED, I2C_STATUS_NOT_SUPPORTED,
            self.client.i2c_read, 0x50, 1, access_address=0x10,
            access_address_length=1, clock_khz=3400)

        self.device.i2c_bus.enabled = False
        self.assertI2cError(
            ATError.I2C_NOT_SUPPORTED, I2C_STATUS_NOT_SUPPORTED,
            self.client.i2c_read, 0x50, 1)
        self.device.i2c_bus.enabled = True

        self.device.i2c_bus.support_ten_bit = False
        self.assertI2cError(
            ATError.I2C_NOT_SUPPORTED, I2C_STATUS_NOT_SUPPORTED,
            self.client.i2c_read, 0x2A5, 1, flags=I2C_FLAG_TEN_BIT_ADDRESS)
        self.device.i2c_bus.support_ten_bit = True

        self.device.i2c_bus.support_repeated_start = False
        self.assertI2cError(
            ATError.I2C_NOT_SUPPORTED, I2C_STATUS_NOT_SUPPORTED,
            self.client.i2c_read, 0x50, 1, access_address=0x10,
            access_address_length=1, flags=I2C_FLAG_REPEATED_START)
        # STOP+START read is still supported.
        self.assertEqual(
            self.client.i2c_read(
                0x50, 1, access_address=0x10, access_address_length=1, flags=0),
            b"\x00",
        )
        self.device.i2c_bus.support_repeated_start = True

    def test_command_unsupported_status_error(self):
        self.device.error_overrides[CMD_I2C_TRANSFER] = int(ATError.CMD)
        try:
            self.assertI2cError(
                ATError.CMD, I2C_STATUS_NOT_SUPPORTED,
                self.client.i2c_write, 0x50, b"\x01",
                access_address=0x10, access_address_length=1)
        finally:
            self.device.error_overrides.pop(CMD_I2C_TRANSFER, None)

    def test_max_page_write_and_read(self):
        payload = bytes(range(256))
        self.client.i2c_write(
            0x60, payload, access_address=0x12345678, access_address_length=4)
        self.assertEqual(
            bytes(self.device.raw_slave.writes),
            b"\x12\x34\x56\x78" + payload,
        )
        result = self.device.last_i2c_result
        self.assertEqual(result.status, I2C_STATUS_OK)
        self.assertEqual(result.write_length, 256)
        write_entries = [e for e in result.trace if e[0] == "write"]
        self.assertEqual(len(write_entries), 4 + 256)
        self.assertEqual([e[1] for e in write_entries[:4]], ["access"] * 4)
        self.assertTrue(all(e[1] == "data" for e in write_entries[4:]))

        expected = bytes(range(16)) * 16
        data = self.client.i2c_read(0x60, 256)
        self.assertEqual(data, expected)
        self.assertEqual(self.device.last_i2c_result.read_length, 256)

        data = self.client.i2c_read(
            0x60, 256, access_address=0x01020304, access_address_length=4,
            flags=I2C_FLAG_REPEATED_START)
        self.assertEqual(data, expected)
        result = self.device.last_i2c_result
        self.assertEqual(result.read_length, 256)
        self.assertEqual(result.write_length, 0)
        self.assertIn(("repeated_start",), result.trace)


class I2cCoreContractTests(I2cTestBase):
    def test_request_frame_layout(self):
        self.client.i2c_write(
            0x50, b"\xDE\xAD", access_address=0x1234, access_address_length=2,
            clock_khz=400, timeout_ms=250, index=0x12345678)
        raw = self.device.last_i2c_request
        self.assertEqual(len(raw), 36 + 2)
        fields = struct.unpack_from("<9I", raw, 0)
        self.assertEqual(fields, (0, 0x50, 2, 0x1234, 2, 0, 400, 250,
                                  0x12345678))
        self.assertEqual(raw[36:], b"\xDE\xAD")

    def test_index_is_device_side_only(self):
        # Index is passed to PowerWriter firmware (protocol + trace) but is
        # never written to the target slave or added to the I2C transaction.
        self.client.i2c_write(
            0x50, b"\x11\x22", access_address=0x40, access_address_length=1,
            index=0xFFFFFFFF)
        self.assertEqual(bytes(self.device.register_slave.memory[0x40:0x42]),
                         b"\x11\x22")
        result = self.device.last_i2c_result
        self.assertEqual(result.trace[0][1]["index"], 0xFFFFFFFF)
        write_entries = [e for e in result.trace if e[0] == "write"]
        self.assertEqual([e[1] for e in write_entries], ["access", "data", "data"])
        self.assertEqual([e[2] for e in write_entries], [0x40, 0x11, 0x22])
        self.assertEqual(self.client.i2c_read(
            0x50, 2, access_address=0x40, access_address_length=1,
            index=0x80000001), b"\x11\x22")
        result = self.device.last_i2c_result
        self.assertEqual(result.trace[0][1]["index"], 0x80000001)
        # Only the register prefix and data appear on the virtual I2C bus;
        # the index bytes never leak into the slave write stream.
        self.assertEqual(bytes(self.device.register_slave.writes),
                         b"\x40\x11\x22\x40")
        self.assertEqual(bytes(self.device.raw_slave.writes), b"")

    def test_client_validation_sends_nothing(self):
        self.client.i2c_write(0x50, b"")
        sent = len(self.device.commands)
        cases = [
            lambda: self.client.i2c_write(0x80, b""),
            lambda: self.client.i2c_write(0x400, b"", flags=I2C_FLAG_TEN_BIT_ADDRESS),
            lambda: self.client.i2c_write(0x50, b"", access_address=0x100,
                                          access_address_length=1),
            lambda: self.client.i2c_write(0x50, b"", access_address_length=5),
            lambda: self.client.i2c_write(0x50, b"", clock_khz=3401),
            lambda: self.client.i2c_write(0x50, b"", timeout_ms=60001),
            lambda: self.client.i2c_write(0x50, b"", index=-1),
            lambda: self.client.i2c_write(0x50, b"", index=0x100000000),
            lambda: self.client.i2c_write(0x50, b"", flags=0x04),
            lambda: self.client.i2c_write(0x50, b"", flags=I2C_FLAG_REPEATED_START),
            lambda: self.client.i2c_write(0x50, b"\x00" * 257),
            lambda: self.client.i2c_write(0x50, [1, 2, 3]),
            lambda: self.client.i2c_read(0x50, 0),
            lambda: self.client.i2c_read(0x50, 257),
            lambda: self.client.i2c_read(0x50, 1, flags=0x04),
            lambda: self.client.i2c_read(0x50, 1, index=-1),
            lambda: self.client.i2c_read(0x50, 1, index=0x100000000),
        ]
        for case in cases:
            with self.assertRaises(PowerWriterATError):
                case()
        self.assertEqual(len(self.device.commands), sent)

    def test_core_validation_via_bridge(self):
        bridge = self.client._bridge
        sent = len(self.device.commands)
        # 7-bit address out of range.
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_write(0, 0x80, 0, 0, b"", 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.I2C_INVALID_PARAMETER))
        self.assertEqual(ctx.exception.i2c_status, I2C_STATUS_INVALID_PARAMETER)
        # Repeated START on a write is rejected by the core.
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_write(I2C_FLAG_REPEATED_START, 0x50, 0, 0, b"", 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.I2C_INVALID_PARAMETER))
        # Oversized write length is rejected by the core with ATErrorI2cSize/Size.
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_write(0, 0x50, 0, 0, b"\x00" * 257, 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.SIZE))
        self.assertEqual(ctx.exception.i2c_status, I2C_STATUS_INVALID_PARAMETER)
        # Read-side core validation.
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_read(0x04, 0x50, 0, 0, 1, 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.I2C_INVALID_PARAMETER))
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_read(0, 0x50, 0, 5, 1, 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.I2C_INVALID_PARAMETER))
        self.assertEqual(ctx.exception.i2c_status, I2C_STATUS_INVALID_PARAMETER)
        # FFI guards the read allocation size before calling the core.
        with self.assertRaises(PowerWriterI2cError) as ctx:
            bridge.i2c_read(0, 0x50, 0, 0, 257, 0, 0)
        self.assertEqual(ctx.exception.code, int(ATError.SIZE))
        self.assertEqual(ctx.exception.i2c_status, I2C_STATUS_INVALID_PARAMETER)
        self.assertEqual(len(self.device.commands), sent)

    def test_malformed_responses_are_rejected(self):
        def run_hook(hook, call):
            self.device.i2c_response_hook = hook
            try:
                return call()
            finally:
                self.device.i2c_response_hook = None

        # Wrong response command type with a valid status frame.
        self.assertI2cError(
            ATError.PACKET, I2C_STATUS_TRANSPORT_ERROR,
            run_hook, lambda result, payload: ok_frame(),
            lambda: self.client.i2c_read(0x50, 1))
        # Response property size is not the fixed 268 bytes.
        self.assertI2cError(
            ATError.PACKET, I2C_STATUS_TRANSPORT_ERROR,
            run_hook,
            lambda result, payload: make_frame(CMD_RSP_I2C_TRANSFER, payload[:-4]),
            lambda: self.client.i2c_read(0x50, 1))
        # Unknown status value.
        self.assertI2cError(
            ATError.PACKET, I2cStatus.UNKNOWN,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(status=99))),
            lambda: self.client.i2c_read(0x50, 1))
        # OK write response with a mismatched write length.
        self.assertI2cError(
            ATError.PACKET, I2C_STATUS_TRANSPORT_ERROR,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(status=I2C_STATUS_OK,
                                                    write_length=1))),
            lambda: self.client.i2c_write(0x50, b"\x01\x02",
                                          access_address=0x10,
                                          access_address_length=1))
        # OK read response with a short read length.
        self.assertI2cError(
            ATError.PACKET, I2C_STATUS_TRANSPORT_ERROR,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(
                    status=I2C_STATUS_OK, read_length=2,
                    read_data=b"\xAA\xBB"))),
            lambda: self.client.i2c_read(0x50, 4))
        # A write response must not carry read data.
        self.assertI2cError(
            ATError.PACKET, I2C_STATUS_TRANSPORT_ERROR,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(
                    status=I2C_STATUS_OK, write_length=1, read_length=1,
                    read_data=b"\x01"))),
            lambda: self.client.i2c_write(0x50, b"\x01",
                                          access_address=0x10,
                                          access_address_length=1))
        # Non-OK response with partial read data is still an error.
        self.assertI2cError(
            ATError.I2C_DATA_NACK, I2C_STATUS_DATA_NACK,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(
                    status=I2C_STATUS_DATA_NACK, read_length=2,
                    read_data=b"\xAA\xBB"))),
            lambda: self.client.i2c_read(0x50, 4))
        # A non-OK write response with partial progress is a valid error reply.
        self.assertI2cError(
            ATError.I2C_DATA_NACK, I2C_STATUS_DATA_NACK,
            run_hook,
            lambda result, payload: make_frame(
                CMD_RSP_I2C_TRANSFER,
                pack_i2c_response(I2cTransferResult(
                    status=I2C_STATUS_DATA_NACK, write_length=1))),
            lambda: self.client.i2c_write(0x50, b"\x01\x02",
                                          access_address=0x10,
                                          access_address_length=1))

    def test_core_returns_partial_read_data_on_device_error(self):
        # Call the C bridge directly to observe the core output on a
        # device-reported error with partial data (the Python Bridge raises).
        self.device.i2c_response_hook = lambda result, payload: make_frame(
            CMD_RSP_I2C_TRANSFER,
            pack_i2c_response(I2cTransferResult(
                status=I2C_STATUS_DATA_NACK, read_length=2,
                read_data=b"\xAA\xBB")))
        buffer = (ctypes.c_uint8 * 4)()
        actual = ctypes.c_uint32(0)
        status = ctypes.c_uint32(0)
        try:
            ok = self.client._lib.powerwriter_at_bridge_i2c_read(
                self.client._bridge._handle, 0, 0x50, 0, 0,
                buffer, 4, 4, ctypes.byref(actual), 0, 0, 0,
                ctypes.byref(status))
        finally:
            self.device.i2c_response_hook = None
        self.assertEqual(ok, 0)
        self.assertEqual(status.value, I2C_STATUS_DATA_NACK)
        self.assertEqual(actual.value, 2)
        self.assertEqual(bytes(buffer[:2]), b"\xAA\xBB")
        self.assertEqual(self.client.last_error, int(ATError.I2C_DATA_NACK))

    def test_encrypted_i2c_session_with_device_sim(self):
        sim = DeviceSimDevice({
            "encrypt": True,
            "i2c": {
                "register_slaves": [
                    {"address": "0x50", "memory_size": 256, "initial": 0},
                ],
            },
        })
        client = PowerWriterAT(encrypt=True)
        transport = DeviceSimTransport(None, sim)

        def factory(feed):
            transport.feed = feed
            return transport

        client.open_transport(factory, "encrypted device_sim")
        try:
            client.i2c_write(0x50, b"\xDE\xAD\xBE\xEF",
                             access_address=0x05, access_address_length=1,
                             clock_khz=400)
            self.assertEqual(client.i2c_read(
                0x50, 4, access_address=0x05, access_address_length=1,
                clock_khz=400), b"\xDE\xAD\xBE\xEF")
            payload = bytes(range(256))
            client.i2c_write(0x50, payload, access_address=0x20,
                             access_address_length=1)
            self.assertEqual(client.i2c_read(
                0x50, 256, access_address=0x20, access_address_length=1), payload)
        finally:
            client.close()


class RenesasSimulationTests(I2cTestBase):
    ADDRESS = 0x49

    def write_register(self, register, value):
        data = bytes([value]) if isinstance(value, int) else bytes(value)
        self.client.i2c_write(self.ADDRESS, data, access_address=register,
                              access_address_length=1)

    def read_register(self, register, length=1):
        return self.client.i2c_read(self.ADDRESS, length,
                                    access_address=register,
                                    access_address_length=1)

    def unlock_otp(self, full_sequence=True):
        if full_sequence:
            self.write_register(0x31, 0x18)
            self.write_register(0x32, 0xDB)
            self.write_register(0x01, 0x01)
        self.write_register(0x31, 0x3E)
        self.write_register(0x32, 0x59)

    def set_otp_byte_address(self, address):
        self.write_register(0x44, [address & 0xFF, (address >> 8) & 0xFF])

    def program_otp_byte(self, address, value):
        self.set_otp_byte_address(address)
        self.write_register(0x40, value)

    def otp_read_word(self, word_address):
        self.write_register(0x44, [
            word_address & 0xFF, (word_address >> 8) & 0xFF, 0x20])
        return self.read_register(0x40, 4)

    def test_register_access_and_trace(self):
        self.write_register(0x10, 0x5A)
        self.assertEqual(self.read_register(0x10), b"\x5A")
        self.assertIn(("repeated_start",), self.device.last_i2c_result.trace)
        self.write_register(0x10, [0x11, 0x22, 0x33])
        self.assertEqual(self.read_register(0x10, 3), b"\x11\x22\x33")
        self.write_register(0x31, 0x3E)
        self.write_register(0x32, 0x59)
        self.assertTrue(self.device.renesas._otp_unlocked)

    def test_passcode_sequence_and_byte_mode_otp_program(self):
        self.unlock_otp(full_sequence=True)
        renesas = self.device.renesas
        self.assertTrue(renesas._debug_unlocked)
        self.assertTrue(renesas._otp_unlocked)
        self.write_register(0x46, 0x10)

        self.program_otp_byte(0x0000, 0x5A)
        self.assertEqual(renesas.otp[0], 0x5A)
        self.assertEqual(self.read_register(0x33), b"\x00")
        self.assertEqual(self.read_register(0x37), b"\x00")

        self.program_otp_byte(0x3FBF, 0xA5)
        self.assertEqual(renesas.otp[0x3FBF], 0xA5)
        self.assertEqual(self.otp_read_word(0x3FBF // 4),
                         b"\xFF\xFF\xFF\xA5")

        # OTP programming can only clear bits (AND semantics).
        self.program_otp_byte(0x0010, 0xF0)
        self.program_otp_byte(0x0010, 0x3C)
        self.assertEqual(renesas.otp[0x10], 0x30)

        # The FUSE byte area after the CRC is also addressable.
        self.program_otp_byte(16324, 0x42)
        self.assertEqual(renesas.otp[16324], 0x42)

        # Out-of-range byte address reports the failure bit.
        self.program_otp_byte(0xFFFF, 0x00)
        self.assertTrue(self.read_register(0x33)[0] & 0x20)

    def test_byte_mode_requires_unlock(self):
        renesas = self.device.renesas
        self.write_register(0x46, 0x10)
        self.program_otp_byte(0x0000, 0x12)
        self.assertEqual(renesas.otp[0], 0xFF)
        self.assertTrue(self.read_register(0x33)[0] & 0x20)

    def test_otp_read_word(self):
        renesas = self.device.renesas
        renesas.otp[0x40:0x48] = bytes([0x11, 0x22, 0x33, 0x44,
                                        0x55, 0x66, 0x77, 0x88])
        self.unlock_otp(full_sequence=False)
        self.assertEqual(self.otp_read_word(0x10), b"\x11\x22\x33\x44")
        self.assertEqual(self.otp_read_word(0x11), b"\x55\x66\x77\x88")
        result = self.device.last_i2c_result
        self.assertIn(("repeated_start",), result.trace)
        # Word address beyond the OTP returns zero-filled data registers.
        renesas.otp[0x3000:0x3004] = b"\x00\x00\x00\x00"
        self.assertEqual(self.otp_read_word(0x3FFF), b"\x00\x00\x00\x00")

    def test_ram_mode_otp_program(self):
        renesas = self.device.renesas
        self.unlock_otp(full_sequence=False)
        payload = bytes(range(0x10, 0x20))
        length = len(payload) - 1
        self.write_register(0x36, (length >> 8) & 0xFF)
        self.write_register(0x37, length & 0xFF)
        self.write_register(0x46, 0xE0)
        for offset in range(0, len(payload), 4):
            self.client.i2c_write(
                self.ADDRESS, payload[offset:offset + 4],
                access_address=0x40, access_address_length=1)
        self.assertEqual(bytes(renesas.otp[:len(payload)]), payload)
        self.assertEqual(self.read_register(0x48), b"\xC0")
        self.assertEqual(self.otp_read_word(0), payload[0:4])
        self.assertEqual(self.otp_read_word(1), payload[4:8])
        result = self.device.last_i2c_result
        self.assertEqual(result.write_length, 0)

    def test_ram_mode_chunk_boundary(self):
        renesas = self.device.renesas
        self.unlock_otp(full_sequence=False)
        payload = bytes((index * 7 + 3) & 0xFF for index in range(2052))
        length = len(payload) - 1
        self.write_register(0x36, (length >> 8) & 0xFF)
        self.write_register(0x37, length & 0xFF)
        self.write_register(0x46, 0xE0)
        for offset in range(0, 2048, 4):
            self.client.i2c_write(
                self.ADDRESS, payload[offset:offset + 4],
                access_address=0x40, access_address_length=1)
        first_status = self.read_register(0x48)[0]
        self.assertEqual(first_status & 0x80, 0x80)
        self.assertEqual(first_status & 0x40, 0)
        self.assertEqual(bytes(renesas.otp[:2048]), payload[:2048])

        for offset in range(2048, len(payload), 4):
            self.client.i2c_write(
                self.ADDRESS, payload[offset:offset + 4],
                access_address=0x40, access_address_length=1)
        self.assertEqual(self.read_register(0x48), b"\xC0")
        self.assertEqual(bytes(renesas.otp[:len(payload)]), payload)

    def test_ram_mode_requires_unlock(self):
        renesas = self.device.renesas
        self.write_register(0x36, 0x00)
        self.write_register(0x37, 0x03)
        self.write_register(0x46, 0xE0)
        self.client.i2c_write(self.ADDRESS, b"\x01\x02\x03\x04",
                              access_address=0x40, access_address_length=1)
        self.assertEqual(bytes(renesas.otp[:4]), b"\xFF\xFF\xFF\xFF")

    def test_crc_check(self):
        payload = bytes((index * 3) & 0xFF for index in range(64))
        image = RenesasRrw30100Slave.build_otp_image(payload)
        expected_crc = zlib.crc32(image[:16320]) & 0xFFFFFFFF
        slave = RenesasRrw30100Slave(address=self.ADDRESS, otp_image=image)
        self.device.i2c_bus.slaves[0] = slave
        self.device.renesas = slave
        self.unlock_otp(full_sequence=False)

        self.write_register(0x46, 0xA0)
        status = 0xA0
        for _ in range(10):
            status = self.read_register(0x46)[0]
            if status != 0xA0:
                break
        self.assertEqual(status, 0xA6)
        self.assertEqual(
            self.read_register(0x52, 4), struct.pack("<I", expected_crc))

        slave.otp[10] ^= 0x01
        self.write_register(0x46, 0xA0)
        self.assertEqual(self.read_register(0x46), b"\xA4")
        computed = zlib.crc32(bytes(slave.otp[:16320])) & 0xFFFFFFFF
        self.assertEqual(self.read_register(0x52, 4), struct.pack("<I", computed))

        # A fresh all-0xFF OTP image has no valid stored CRC.
        fresh = RenesasRrw30100Slave(address=self.ADDRESS)
        self.device.i2c_bus.slaves[0] = fresh
        self.write_register(0x46, 0xA0)
        self.assertEqual(self.read_register(0x46), b"\xA4")

    def test_renesas_register_nack_injection(self):
        slave = self.device.renesas
        slave.nack_write_index = 1
        self.assertI2cError(
            ATError.I2C_DATA_NACK, I2C_STATUS_DATA_NACK,
            self.write_register, 0x10, 0x5A)
        slave.nack_write_index = None


class I2cDeviceSimTestCase(unittest.TestCase):
    def test_device_sim_plaintext_i2c(self):
        sim = DeviceSimDevice({
            "i2c": {
                "register_slaves": [
                    {"address": "0x50", "memory_size": 256, "initial": 0},
                ],
            },
        })
        client = PowerWriterAT()
        transport = DeviceSimTransport(None, sim)

        def factory(feed):
            transport.feed = feed
            return transport

        client.open_transport(factory, "device_sim")
        try:
            client.i2c_write(0x50, b"\x01\x02", access_address=0x40,
                             access_address_length=1)
            self.assertEqual(client.i2c_read(
                0x50, 2, access_address=0x40, access_address_length=1), b"\x01\x02")
            # The default scenario includes the Renesas slave at 0x49.
            client.i2c_write(0x49, b"\x3E", access_address=0x31,
                             access_address_length=1)
            client.i2c_write(0x49, b"\x59", access_address=0x32,
                             access_address_length=1)
            client.i2c_write(0x49, b"\x10", access_address=0x46,
                             access_address_length=1)
            client.i2c_write(0x49, b"\x00\x00", access_address=0x44,
                             access_address_length=1)
            client.i2c_write(0x49, b"\x5A", access_address=0x40,
                             access_address_length=1)
            self.assertEqual(sim.i2c_bus.slaves[0].otp[0], 0x5A)
        finally:
            client.close()


if __name__ == "__main__":
    unittest.main()
