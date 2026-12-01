# -*- coding: utf-8 -*-
##
# @file    test_cli.py
# @brief   test_cli for the PowerWriter AT project.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Tests for command-line argument parsing and command coverage."""

import contextlib
import io
import os
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, ROOT)

import powerwriter_at_cli as cli
from powerwriter_at_cli import build_parser
from powerwriter_at.serial_backend import SerialPortInfo
from powerwriter_at.utils import parse_aes_material

AES_KEY = "00112233445566778899AABBCCDDEEFF"
AES_IV = "0102030405060708090A0B0C0D0E0F10"


class CliParserTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.parser = build_parser()

    def test_global_options_before_command(self):
        args = self.parser.parse_args(["--port", "COM3", "info"])
        self.assertEqual(args.command, "info")
        self.assertEqual(args.port, "COM3")
        self.assertEqual(args.baud, 9600)

    def test_global_options_after_command(self):
        args = self.parser.parse_args(
            ["read", "0x08000000", "256", "--port", "COM4", "--baud", "115200"]
        )
        self.assertEqual(args.command, "read")
        self.assertEqual(args.port, "COM4")
        self.assertEqual(args.baud, 115200)
        self.assertEqual(args.address, 0x08000000)
        self.assertEqual(args.size, 256)

    def test_online_and_offline_commands_exist(self):
        actions = self.parser._subparsers._group_actions[0].choices
        for name in [
            "info", "config-get", "config-set", "set-baud",
            "connect", "status", "id", "read", "write", "write-prepare",
            "erase", "erase-sector", "ob-read", "ob-write-vendor",
            "ob-write-user", "reset",
            "project-info", "project-load", "project-disable",
            "offline-start", "offline-start-with-barcode", "offline-status",
            "project-switch",
            "broadcast", "factory-sram", "factory-flash", "benchmark",
            "about", "guide", "doctor", "list",
        ]:
            self.assertIn(name, actions)
        self.assertIn("barcode-start", actions)

    def test_write_prepare_accepts_size(self):
        args = self.parser.parse_args(
            ["write-prepare", "0x1000", "--port", "COM3"]
        )
        self.assertEqual(args.total, 0x1000)
        self.assertEqual(args.port, "COM3")

    def test_offline_start_with_barcode_options(self):
        args = self.parser.parse_args([
            "offline-start-with-barcode", "--code", "1234567890",
            "--type", "hexadecimal-big", "--program", "program-only",
            "--address", "0x08001000", "--align", "--align-to", "4",
            "--padding", "0xFF", "-y",
        ])
        self.assertEqual(args.code, "1234567890")
        self.assertIsNone(args.image)
        self.assertEqual(args.value_type, 9)
        self.assertEqual(args.program_type, 0)
        self.assertEqual(args.address, 0x08001000)
        self.assertTrue(args.align)
        self.assertEqual(args.align_to, 4)
        self.assertEqual(args.padding, 0xFF)
        self.assertTrue(args.yes)

        with self.assertRaises(SystemExit):
            self.parser.parse_args([
                "offline-start-with-barcode", "--code", "1"])

    def test_offline_start_with_barcode_accepts_numeric_type(self):
        args = self.parser.parse_args([
            "offline-start-with-barcode", "--code", "123",
            "--address", "0x08001000", "--type", "42", "--program", "7",
        ])
        self.assertEqual(args.value_type, 42)
        self.assertEqual(args.program_type, 7)

    def test_offline_start_with_barcode_requires_code_or_image(self):
        with self.assertRaises(SystemExit):
            self.parser.parse_args(["offline-start-with-barcode"])
        with self.assertRaises(SystemExit):
            self.parser.parse_args([
                "offline-start-with-barcode", "--code", "1",
                "--image", "qr.png",
            ])

    def test_cpp_help_lists_barcode_start(self):
        self.assertEqual(cli.CPP_COMMANDS["-barcode-start"], "barcode_start")
        self.assertIn("-barcode-start", cli.CPP_HELP)
        params = cli._cpp_parse_params([
            "-code", "1234567890", "-barcode-type", "hexadecimal-big",
            "-program", "program-only", "-addr", "0x08001000",
            "-align", "-align-to", "4", "-padding", "0xFF",
        ])
        self.assertEqual(params["-code"], "1234567890")
        self.assertEqual(params["-barcode-type"], "hexadecimal-big")
        self.assertEqual(params["-program"], "program-only")
        self.assertEqual(params["-addr"], "0x08001000")
        self.assertIn("-align", params)
        self.assertEqual(params["-align-to"], "4")
        self.assertEqual(params["-padding"], "0xFF")

    def test_cpp_barcode_start_rejects_reset_type_flag(self):
        with self.assertRaises(SystemExit):
            cli._run_cpp_command(
                {}, "-barcode-start", {"-code": "1", "-type": "3"})

    def test_cpp_barcode_start_requires_address(self):
        with self.assertRaises(SystemExit):
            cli._run_cpp_command({}, "-barcode-start", {"-code": "1"})

    def test_cpp_help_marks_barcode_address_required(self):
        self.assertIn("Barcode write address (required", cli.CPP_HELP)

    def test_encryption_options_before_and_after_command(self):
        args = self.parser.parse_args([
            "--encrypt", "--encrypt-key", AES_KEY,
            "--encrypt-iv", AES_IV, "info"])
        self.assertTrue(args.encrypt)
        self.assertEqual(args.encrypt_key, AES_KEY)
        self.assertEqual(args.encrypt_iv, AES_IV)

        args = self.parser.parse_args([
            "info", "--encrypt",
            "--encrypt-key=" + AES_KEY, "--encrypt-iv=" + AES_IV])
        self.assertTrue(args.encrypt)
        self.assertEqual(args.encrypt_key, AES_KEY)
        self.assertEqual(args.encrypt_iv, AES_IV)

    def test_cpp_style_encryption_options(self):
        globals_, rest = cli._cpp_globals([
            "--encrypt", "--encrypt-key", AES_KEY,
            "--encrypt-iv", AES_IV, "-info"])
        self.assertEqual(rest, ["-info"])
        args = cli._cpp_args(globals_)
        self.assertTrue(args.encrypt)
        self.assertEqual(args.encrypt_key, AES_KEY)
        self.assertEqual(args.encrypt_iv, AES_IV)

    def test_parse_aes_key_formats(self):
        expected = bytes.fromhex(AES_KEY)
        self.assertEqual(parse_aes_material(AES_KEY), expected)
        spaced = ", ".join("0x" + AES_KEY[i:i + 2]
                           for i in range(0, 32, 2))
        self.assertEqual(parse_aes_material(spaced), expected)
        self.assertEqual(parse_aes_material(expected), expected)
        for bad in ("", "00", "GG" * 16):
            with self.assertRaises(ValueError):
                parse_aes_material(bad)

    def test_reset_pin_accepts_all_eight_modes(self):
        for value in range(8):
            args = self.parser.parse_args(
                ["config-set", "--reset-pin", str(value)])
            self.assertEqual(args.reset_pin, value)
        with self.assertRaises(SystemExit):
            self.parser.parse_args(["config-set", "--reset-pin", "8"])

    def test_list_powerwriter_option(self):
        args = self.parser.parse_args(["list", "--powerwriter"])
        self.assertTrue(args.powerwriter)
        # The abbreviated product name is intentionally not accepted.
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.parser.parse_args(["list", "--pw"])

    def test_choose_port_prefers_powerwriter(self):
        powerwriter = SerialPortInfo(
            "COM22", "PowerWriter Serial Port",
            "USB\\VID_0D28&PID_0204", 0x0D28, 0x0204,
        )
        plain = SerialPortInfo("COM1", "Serial port")
        original = cli.list_serial_ports
        try:
            cli.list_serial_ports = lambda powerwriter_only=False: [powerwriter]
            self.assertEqual(cli.choose_port(None), "COM22")

            cli.list_serial_ports = lambda powerwriter_only=False: [plain]
            self.assertEqual(cli.choose_port(None), "COM1")

            cli.list_serial_ports = lambda powerwriter_only=False: [plain, powerwriter]
            self.assertEqual(cli.choose_port(None), "COM22")

            cli.list_serial_ports = lambda powerwriter_only=False: [
                powerwriter,
                SerialPortInfo("COM23", "PowerWriter", "", 0x0D28, 0x0204),
            ]
            with self.assertRaises(SystemExit):
                cli.choose_port(None)

            cli.list_serial_ports = lambda powerwriter_only=False: []
            with self.assertRaises(SystemExit):
                cli.choose_port(None)
        finally:
            cli.list_serial_ports = original


if __name__ == "__main__":
    unittest.main(verbosity=2)
