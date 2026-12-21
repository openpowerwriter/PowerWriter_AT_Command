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
from powerwriter_at.constants import I2C_EXTENSION_NOTICE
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
            "connect", "status", "id", "read", "write",
            "i2c-write", "i2c-read", "write-prepare",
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

    def test_i2c_write_options(self):
        args = self.parser.parse_args([
            "i2c-write", "--slave", "0x49", "--access-address", "0x10",
            "--access-address-length", "1", "--ten-bit", "--data", "A5 5A",
            "--length", "1", "--clock", "400", "--timeout", "250",
            "--index", "0x2A", "--port", "COM3",
        ])
        self.assertEqual(args.command, "i2c-write")
        self.assertEqual(args.port, "COM3")
        self.assertEqual(args.slave, 0x49)
        self.assertEqual(args.access_address, 0x10)
        self.assertEqual(args.access_address_length, 1)
        self.assertTrue(args.ten_bit)
        self.assertEqual(args.data, "A5 5A")
        self.assertIsNone(args.data_file)
        self.assertEqual(args.length, 1)
        self.assertEqual(args.clock, 400)
        self.assertEqual(args.timeout, 250)
        self.assertEqual(args.index, 0x2A)
        self.assertIs(args.func, cli.cmd_i2c_write)

        defaults = self.parser.parse_args(["i2c-write", "--slave", "0x49"])
        self.assertEqual(defaults.access_address, 0)
        self.assertEqual(defaults.access_address_length, 1)
        self.assertFalse(defaults.ten_bit)
        self.assertIsNone(defaults.data)
        self.assertIsNone(defaults.data_file)
        self.assertIsNone(defaults.length)
        self.assertEqual(defaults.clock, 100)
        self.assertEqual(defaults.timeout, 1000)
        self.assertEqual(defaults.index, 0)

        file_args = self.parser.parse_args([
            "i2c-write", "--slave", "0x49", "-f", "data.bin", "--ten-bit"])
        self.assertEqual(file_args.data_file, "data.bin")
        self.assertIsNone(file_args.data)
        self.assertTrue(file_args.ten_bit)

    def test_i2c_write_required_and_mutually_exclusive_options(self):
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.parser.parse_args(["i2c-write", "--data", "01"])
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.parser.parse_args([
                "i2c-write", "--slave", "0x49", "--data", "01",
                "-f", "data.bin",
            ])

    def test_i2c_read_options(self):
        args = self.parser.parse_args([
            "i2c-read", "--slave", "0x2A5", "--ten-bit", "--access-address", "0x10",
            "--access-address-length", "2", "--length", "4", "--no-repeated-start",
            "--clock", "1000", "--timeout", "50", "--index", "123",
            "-o", "out.bin",
        ])
        self.assertEqual(args.command, "i2c-read")
        self.assertEqual(args.slave, 0x2A5)
        self.assertTrue(args.ten_bit)
        self.assertEqual(args.access_address, 0x10)
        self.assertEqual(args.access_address_length, 2)
        self.assertEqual(args.length, 4)
        self.assertTrue(args.no_repeated_start)
        self.assertEqual(args.clock, 1000)
        self.assertEqual(args.timeout, 50)
        self.assertEqual(args.index, 123)
        self.assertEqual(args.output, "out.bin")
        self.assertIs(args.func, cli.cmd_i2c_read)

        defaults = self.parser.parse_args(
            ["i2c-read", "--slave", "0x49", "--length", "1"])
        self.assertEqual(defaults.access_address, 0)
        self.assertEqual(defaults.access_address_length, 1)
        self.assertFalse(defaults.ten_bit)
        self.assertFalse(defaults.no_repeated_start)
        self.assertEqual(defaults.clock, 100)
        self.assertEqual(defaults.timeout, 1000)
        self.assertEqual(defaults.index, 0)
        self.assertIsNone(defaults.output)

        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.parser.parse_args(["i2c-read", "--slave", "0x49"])
        with self.assertRaises(SystemExit), contextlib.redirect_stderr(io.StringIO()):
            self.parser.parse_args(["i2c-read", "--length", "1"])

    def test_i2c_help_includes_extension_notice(self):
        choices = self.parser._subparsers._group_actions[0].choices
        for name in ("i2c-write", "i2c-read"):
            text = choices[name].format_help()
            self.assertIn(I2C_EXTENSION_NOTICE, text)
        top = self.parser.format_help()
        self.assertIn("i2c-write", top)
        self.assertIn("i2c-read", top)
        self.assertIn(I2C_EXTENSION_NOTICE, cli.CPP_HELP)

    def test_cpp_i2c_commands_and_params(self):
        self.assertEqual(cli.CPP_COMMANDS["-i2c-write"], "i2c_write")
        self.assertEqual(cli.CPP_COMMANDS["-i2c-read"], "i2c_read")
        for flag in ("-slave", "-access-address", "-access-address-length",
                     "-register", "-reglen", "-len", "-clock", "-o", "-index"):
            self.assertIn(flag, cli.CPP_VALUE_PARAMS)
        for text in ("-i2c-write", "-i2c-read", "-tenbit", "-no-rs",
                     "-slave", "-access-address", "-access-address-length",
                     "-register", "-reglen", "-len", "-clock", "-o",
                     I2C_EXTENSION_NOTICE):
            self.assertIn(text, cli.CPP_HELP)
        self.assertTrue(cli._first_is_cpp(["-i2c-write", "-slave", "0x49"]))
        self.assertTrue(cli._first_is_cpp(["-i2c-read", "-slave", "0x49", "-s", "1"]))

        params = cli._cpp_parse_params([
            "-slave", "0x49", "-access-address", "0x10", "-access-address-length", "2",
            "-len", "4", "-clock", "400", "-t", "250", "-o", "out.bin",
            "-tenbit", "-no-rs", "-data", "01 02",
        ])
        self.assertEqual(params["-slave"], "0x49")
        self.assertEqual(params["-access-address"], "0x10")
        self.assertEqual(params["-access-address-length"], "2")

        legacy = cli._cpp_parse_params([
            "-slave", "0x49", "-register", "0x11", "-reglen", "3",
        ])
        self.assertEqual(legacy["-access-address"], "0x11")
        self.assertEqual(legacy["-access-address-length"], "3")
        self.assertNotIn("-register", legacy)
        self.assertNotIn("-reglen", legacy)
        self.assertEqual(params["-len"], "4")
        self.assertEqual(params["-clock"], "400")
        self.assertEqual(params["-t"], "250")
        self.assertEqual(params["-o"], "out.bin")
        self.assertIn("-tenbit", params)
        self.assertIn("-no-rs", params)
        self.assertEqual(params["-data"], "01 02")

    def test_cpp_i2c_parameter_errors(self):
        with self.assertRaises(SystemExit) as ctx:
            cli._run_cpp_command({}, "-i2c-write", {"-data": "01"})
        self.assertEqual(str(ctx.exception), "-i2c-write requires -slave ADDRESS")
        with self.assertRaises(SystemExit) as ctx:
            cli._run_cpp_command({}, "-i2c-write",
                                 {"-slave": "0x49", "-data": "01", "-f": "x.bin"})
        self.assertEqual(
            str(ctx.exception), "-i2c-write accepts either -data or -f, not both")
        with self.assertRaises(SystemExit) as ctx:
            cli._run_cpp_command({}, "-i2c-read", {"-s": "1"})
        self.assertEqual(str(ctx.exception), "-i2c-read requires -slave ADDRESS")
        with self.assertRaises(SystemExit) as ctx:
            cli._run_cpp_command({}, "-i2c-read", {"-slave": "0x49"})
        self.assertEqual(str(ctx.exception), "-i2c-read requires -s LENGTH")
        with self.assertRaises(SystemExit) as ctx:
            cli._run_cpp_command({}, "-i2c-read", {"-slave": "0x49", "-s": "zz"})
        self.assertEqual(
            str(ctx.exception), "Parameter -s is not a valid number: zz")

    def test_i2c_validation_runs_before_device_open(self):
        cases = [
            ({"-slave": "0x80", "-data": "01"},
             "I2C slave address must be 0x00..0x7F "
             "(or 0x000..0x3FF with --ten-bit)"),
            ({"-slave": "0x400", "-tenbit": True},
             "I2C slave address must be 0x00..0x7F "
             "(or 0x000..0x3FF with --ten-bit)"),
            ({"-slave": "0x80", "-clock": "3401", "-t": "60001"},
             "I2C slave address must be 0x00..0x7F "
             "(or 0x000..0x3FF with --ten-bit)"),
            ({"-slave": "0x49", "-access-address-length": "5"},
             "I2C access address length must be 0..4"),
            ({"-slave": "0x49", "-access-address": "0x100", "-access-address-length": "1",
              "-data": "01"},
             "I2C access address does not fit in 1 byte(s)"),
            ({"-slave": "0x49", "-access-address": "0x10000", "-access-address-length": "2"},
             "I2C access address does not fit in 2 byte(s)"),
            ({"-slave": "0x49", "-clock": "3401"},
             "I2C clock must be 0..3400 kHz"),
            ({"-slave": "0x49", "-t": "60001"},
             "I2C timeout must be 0..60000 ms"),
            ({"-slave": "0x49", "-index": "-1"},
             "I2C index must be 0..0xFFFFFFFF"),
            ({"-slave": "0x49", "-index": "0x100000000"},
             "I2C index must be 0..0xFFFFFFFF"),
            ({"-slave": "0x49", "-data": "01", "-len": "257"},
             "I2C write length must be 0..256"),
            ({"-slave": "0x49", "-data": "01", "-len": "2"},
             "I2C write length exceeds input data length"),
            ({"-slave": "0x49", "-data": " ".join(["00"] * 257)},
             "I2C write data must be at most 256 bytes"),
            ({"-slave": "0x49", "-data": "zz"},
             "Invalid hexadecimal data format: "
             "hexadecimal data contains invalid characters"),
        ]
        read_cases = [
            ({"-slave": "0x49", "-s": "0"}, "I2C read length must be 1..256"),
            ({"-slave": "0x49", "-s": "257"}, "I2C read length must be 1..256"),
            ({"-slave": "0x80", "-s": "1"},
             "I2C slave address must be 0x00..0x7F "
             "(or 0x000..0x3FF with --ten-bit)"),
        ]
        original_open = cli.open_device

        def fail_open(*args, **kwargs):
            raise AssertionError("device must not be opened")

        cli.open_device = fail_open
        try:
            for params, expected in cases:
                with self.assertRaises(SystemExit) as ctx:
                    cli._run_cpp_command({}, "-i2c-write", params)
                self.assertEqual(str(ctx.exception), expected, params)
            for params, expected in read_cases:
                with self.assertRaises(SystemExit) as ctx:
                    cli._run_cpp_command({}, "-i2c-read", params)
                self.assertEqual(str(ctx.exception), expected, params)
        finally:
            cli.open_device = original_open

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
