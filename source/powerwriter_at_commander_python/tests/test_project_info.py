# -*- coding: utf-8 -*-
##
# @file    test_project_info.py
# @brief   Simulator and CLI tests for extended offline project info.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Simulation tests for legacy and blob-based project info responses."""

import contextlib
import ctypes
import io
import os
import sys
import time
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
if ROOT not in sys.path:
    sys.path.insert(0, ROOT)
if HERE not in sys.path:
    sys.path.insert(0, HERE)

from test_bridge import (  # noqa: E402
    CMD_GET_PROJECT_INFO,
    FakeDevice,
    LoopTransport,
    build_project_info_object,
)
from device_sim import Device as DeviceSimDevice  # noqa: E402
from powerwriter_at import ATError, PowerWriterAT, PowerWriterATError  # noqa: E402
from powerwriter_at.ffi import Bridge, ProjectInfoStruct, load_library  # noqa: E402
import powerwriter_at_cli as cli  # noqa: E402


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


def open_sim_client(device, encrypt=False):
    client = PowerWriterAT(encrypt=encrypt)
    transport = DeviceSimTransport(None, device)

    def factory(feed):
        transport.feed = feed
        return transport

    client.open_transport(factory, "device_sim")
    return client


class ProjectInfoDeviceSimTests(unittest.TestCase):
    def _scenario(self, protocol="blob", encrypt=False):
        return {
            "encrypt": encrypt,
            "writer": {"oem": "PWX1", "sn": "SIM0001"},
            "project": {
                "protocol": protocol,
                "active": True,
                "size": 23602,
                "crc32": 0xFAFEF9BE,
                "name": "测试工程.pkg",
                "disable_readable": 1,
                "option_byte_checksum": "0x11223344",
                "total_checksum": "0x1122334455667788",
                "firmwares": [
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
                ],
            },
        }

    def test_blob_protocol_and_restart(self):
        device = DeviceSimDevice(self._scenario("blob"))
        client = open_sim_client(device)
        try:
            info = client.project_info()
            self.assertFalse(info.legacy)
            self.assertTrue(info.active)
            self.assertEqual(info.size, 23602)
            self.assertEqual(info.crc32, 0xFAFEF9BE)
            self.assertEqual(info.project_name, "测试工程.pkg")
            self.assertEqual(info.project_name_length,
                             len("测试工程.pkg".encode("utf-8")) + 1)
            self.assertEqual(info.disable_readable, 1)
            self.assertEqual(info.option_byte_checksum, 0x11223344)
            self.assertEqual(info.total_checksum, 0x1122334455667788)
            self.assertEqual(info.firmwares_count, 2)
            self.assertEqual([fw.firmware_name for fw in info.firmwares],
                             ["应用固件.bin", "bootloader.bin"])
            self.assertEqual(info.firmwares[0].flash_addr, 0x08000000)
            self.assertEqual(info.firmwares[0].flash_size, 0x4000)
            self.assertEqual(info.firmwares[0].origin_data_crc32, 0x12345678)
            self.assertEqual(info.firmwares[0].origin_data_checksum,
                             0x0102030405060708)
            self.assertEqual(info.firmwares[1].origin_data_checksum,
                             0x1111222233334444)
            # Another query restarts the object from chunk zero.
            again = client.project_info()
            self.assertEqual(again.project_name, info.project_name)
            self.assertEqual(again.firmwares_count, 2)
        finally:
            client.close()

    def test_legacy_protocol_remains_supported(self):
        device = DeviceSimDevice(self._scenario("legacy"))
        client = open_sim_client(device)
        try:
            started = time.monotonic()
            info = client.project_info()
            elapsed = time.monotonic() - started
            # The 15 s value is a maximum wait, not a fixed delay; legacy 201
            # responses return as soon as the frame is received.
            self.assertLess(elapsed, 2.0)
            self.assertTrue(info.legacy)
            self.assertTrue(info.active)
            self.assertEqual(info.size, 23602)
            self.assertEqual(info.crc32, 0xFAFEF9BE)
            self.assertEqual(info.project_name, "")
            self.assertEqual(info.firmwares, [])
            self.assertEqual(info.total_checksum, 0)
        finally:
            client.close()

    def test_blob_protocol_gbk_name_autodetect(self):
        scenario = self._scenario("blob")
        scenario["writer"]["oem"] = "PW200"
        scenario["project"]["name_hex"] = "b2e2cad4b9a4b3cc2e706b67"  # 测试工程.pkg
        scenario["project"]["firmwares"][0]["name_hex"] = "b9ccbcfeb2e2cad400"  # 固件测试
        device = DeviceSimDevice(scenario)
        client = open_sim_client(device)
        try:
            info = client.project_info()
            self.assertEqual(info.project_name, "测试工程.pkg")
            self.assertEqual(info.project_name_bytes,
                             bytes.fromhex("b2e2cad4b9a4b3cc2e706b67"))
            self.assertEqual(info.firmwares[0].firmware_name, "固件测试")
        finally:
            client.close()

    def test_blob_protocol_encrypted_session(self):
        scenario = self._scenario("blob", encrypt=True)
        device = DeviceSimDevice(scenario)
        client = open_sim_client(device, encrypt=True)
        try:
            info = client.project_info()
            self.assertEqual(info.project_name, "测试工程.pkg")
            self.assertEqual(info.total_checksum, 0x1122334455667788)
        finally:
            client.close()

    def test_blob_protocol_many_firmwares_and_long_name(self):
        scenario = self._scenario("blob")
        scenario["project"]["firmwares"] = [
            {
                "name": "fw_%02d_" % index + "x" * 300 if index == 0 else "fw_%02d.bin" % index,
                "flash_addr": "0x08000000",
                "flash_size": 1024 + index,
                "origin_data_crc32": "0x1000",
                "origin_data_checksum": "0x2000",
            }
            for index in range(24)
        ]
        device = DeviceSimDevice(scenario)
        client = open_sim_client(device)
        try:
            info = client.project_info()
            self.assertEqual(info.firmwares_count, 24)
            self.assertEqual(len(info.firmwares), 24)
            self.assertEqual(len(info.firmwares[0].firmware_name), len("fw_00_") + 300)
            self.assertEqual(info.firmwares[23].firmware_name, "fw_23.bin")
        finally:
            client.close()

    def test_blob_protocol_zero_firmwares(self):
        scenario = self._scenario("blob")
        scenario["project"]["firmwares"] = []
        scenario["project"]["total_checksum"] = 0
        device = DeviceSimDevice(scenario)
        client = open_sim_client(device)
        try:
            info = client.project_info()
            self.assertFalse(info.legacy)
            self.assertEqual(info.firmwares_count, 0)
            self.assertEqual(info.firmwares, [])
            self.assertEqual(info.total_checksum, 0)
        finally:
            client.close()


class ProjectInfoCliTests(unittest.TestCase):
    def setUp(self):
        self.device = FakeDevice()
        self.client = PowerWriterAT(log=lambda level, msg: None)
        self.transport = LoopTransport(None, self.device)

        def factory(feed):
            self.transport.feed = feed
            return self.transport

        self.client.open_transport(factory, "simulated")

        @contextlib.contextmanager
        def fake_open_device(args, log=None):
            yield self.client

        self._original_open = cli.open_device
        cli.open_device = fake_open_device

    def tearDown(self):
        cli.open_device = self._original_open
        self.client.close()

    def _run_cli(self, *args):
        out, err = io.StringIO(), io.StringIO()
        with contextlib.redirect_stdout(out), contextlib.redirect_stderr(err):
            code = cli.main(["--port", "FAKE", "--quiet"] + list(args))
        self.assertEqual(code, 0, out.getvalue() + err.getvalue())
        return out.getvalue()

    def test_cli_legacy_output_unchanged(self):
        self.device.project_active = True
        self.device.project_size = 1234
        self.device.project_crc = 0xAABBCCDD
        output = self._run_cli("project-info")
        self.assertEqual(
            output,
            "Project status: valid\n"
            "Project size: 1234 bytes\n"
            "CRC32   : 0xAABBCCDD\n")
        self.assertEqual(self.device.commands.count(CMD_GET_PROJECT_INFO), 1)

    def test_cli_extended_output(self):
        object_data = build_project_info_object(
            active=True,
            project_size=23602,
            project_crc=0xFAFEF9BE,
            project_name="测试工程.pkg".encode("utf-8") + b"\x00",
            disable_readable=1,
            option_byte_checksum=0x11223344,
            total_checksum=0x1122334455667788,
            firmwares=[{
                "name": "应用固件.bin",
                "flash_addr": 0x08000000,
                "flash_size": 0x4000,
                "origin_data_crc32": 0x12345678,
                "origin_data_checksum": 0x0102030405060708,
            }, {
                "name_bytes": b"bootloader_" + b"x" * 300 + b".bin\x00",
                "flash_addr": 0x08004000,
                "flash_size": 0x1000,
                "origin_data_crc32": 0x9ABCDEF0,
                "origin_data_checksum": 0x1111222233334444,
            }],
        )
        self.assertGreater(len(object_data), 256)
        self.device.project_info_protocol = "blob"
        self.device.project_info_object = object_data
        self.device.project_info_offset = 0
        output = self._run_cli("project-info")
        self.assertIn("Project name: 测试工程.pkg", output)
        self.assertIn("Project readback: enabled (password excluded)", output)
        self.assertIn("Option byte checksum: 0x11223344", output)
        self.assertIn("Firmware count: 2", output)
        self.assertIn("Total checksum: 0x1122334455667788", output)
        self.assertIn(
            "Firmware[0]: 应用固件.bin | addr=0x08000000 | size=16384 | "
            "CRC32=0x12345678 | checksum=0x0102030405060708",
            output)
        expected_chunks = (len(object_data) + 255) // 256
        self.assertEqual(self.device.commands.count(CMD_GET_PROJECT_INFO),
                         expected_chunks)


class ProjectInfoLegacyBridgeAbiTests(unittest.TestCase):
    def test_legacy_bridge_entry_still_returns_three_fields(self):
        lib, path = load_library()
        device = FakeDevice()
        device.project_info_protocol = "blob"
        device.project_info_object = build_project_info_object(
            active=True,
            project_size=23602,
            project_crc=0xFAFEF9BE,
            project_name=b"demo.pkg\x00",
        )
        holder = {}

        def write_fn(frame, timeout):
            response = device.handle(frame)
            if response:
                holder["bridge"].feed(response)
            return True

        bridge = Bridge(lib, False, write_fn, library_path=path)
        holder["bridge"] = bridge
        try:
            value = ProjectInfoStruct()
            ok = bridge.library.powerwriter_at_bridge_project_info(
                bridge._handle, ctypes.byref(value))
            self.assertEqual(ok, 1)
            self.assertEqual(value.activate, 1)
            self.assertEqual(value.size, 23602)
            self.assertEqual(value.crc32, 0xFAFEF9BE)
        finally:
            bridge.close()


if __name__ == "__main__":
    unittest.main(verbosity=2)
