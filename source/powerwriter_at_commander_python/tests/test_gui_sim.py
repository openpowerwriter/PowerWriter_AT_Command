# -*- coding: utf-8 -*-
##
# @file    test_gui_sim.py
# @brief   test_gui_sim for the PowerWriter AT project.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
GUI simulation test.

A simulated PowerWriter returns realistic responses for every command. The
test drives the GUI buttons/handlers and verifies the resulting widget state,
so the downstream GUI logic is exercised without hardware.

The test is skipped automatically when Tk cannot create a window (headless CI).
"""

import os
import struct
import sys
import tempfile
import time
import unittest
from unittest import mock

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, ROOT)
sys.path.insert(0, HERE)

from powerwriter_at import ATError, PowerWriterAT   # noqa: E402
from powerwriter_at.constants import (  # noqa: E402
    I2C_EXTENSION_NOTICE,
    TARGET_ACTION_EXTENSION_NOTICE,
    TARGET_CHECKSUM_EXTENSION_NOTICE,
)
from powerwriter_at.demo import SampleWorkflowSettings  # noqa: E402
from powerwriter_at.i18n import LANGUAGE_NAMES      # noqa: E402
from powerwriter_at.models import WriterConfig      # noqa: E402
from test_bridge import (                  # noqa: E402
    CMD_BROADCAST,
    CMD_BUS_RECOVER,
    CMD_CONNECT_TARGET,
    CMD_GET_WRITER_INFO,
    CMD_I2C_TRANSFER,
    CMD_READ_TARGET_CHECKSUM,
    CMD_READ_TARGET_MEMORY,
    CMD_START_OFFLINE_WITH_BARCODE,
    CMD_TARGET_ENTER_TEST_MODE,
    CMD_TARGET_POWER_ON_RESET,
    DEMO_PKG,
    FakeDevice,
    LoopTransport,
    build_project_info_object,
)

try:
    import tkinter as tk
    import powerwriter_at_gui as gui_module
    TK_AVAILABLE = True
except Exception:  # ImportError, TclError, ...
    tk = None
    gui_module = None
    TK_AVAILABLE = False


class GuiSimulationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        if not TK_AVAILABLE:
            raise unittest.SkipTest("tkinter is not available")
        # macOS hangs when a Tk root is destroyed and a new one is created in
        # the same process, so create one root for the whole test class and
        # rebuild only the widgets for each test.
        try:
            cls.root = tk.Tk()
        except tk.TclError as exc:
            raise unittest.SkipTest("Tk display unavailable: %s" % exc)
        cls.root.withdraw()
        cls.root.update_idletasks()

    @classmethod
    def tearDownClass(cls):
        root = getattr(cls, "root", None)
        if root is not None:
            try:
                root.destroy()
            except Exception:
                pass
            cls.root = None

    def setUp(self):
        self.root = self.__class__.root
        self.root.withdraw()

        self.dialogs = []
        self.errors = []
        self.confirmations = []
        self._dialog_backup = {
            "askyesno": gui_module.messagebox.askyesno,
            "showinfo": gui_module.messagebox.showinfo,
            "showwarning": gui_module.messagebox.showwarning,
            "showerror": gui_module.messagebox.showerror,
        }
        gui_module.messagebox.askyesno = (
            lambda *a, **k: self.confirmations.append(a) or True)
        gui_module.messagebox.showinfo = (
            lambda *a, **k: self.dialogs.append(("info", a)))
        gui_module.messagebox.showwarning = (
            lambda *a, **k: self.dialogs.append(("warning", a)))
        gui_module.messagebox.showerror = (
            lambda *a, **k: self.errors.append(("error", a)))

        self.app = gui_module.PowerWriterGui(
            self.root, language="en", maximized=False)
        self.app.workflow_settings = SampleWorkflowSettings()
        self.device = FakeDevice()
        self.client = PowerWriterAT(log=self.app._log_cb)
        self.transport = LoopTransport(None, self.device)

        def factory(feed):
            self.transport.feed = feed
            return self.transport

        self.client.open_transport(factory, "simulated")
        self.app.client = self.client
        self.app._set_conn_status("Simulated device", ok=True)
        self.app._update_conn_buttons()
        self.root.update()

    def tearDown(self):
        app = getattr(self, "app", None)
        if app is not None:
            if getattr(app, "_poll_after_id", None):
                try:
                    self.root.after_cancel(app._poll_after_id)
                except Exception:
                    pass
                app._poll_after_id = None
            try:
                app._on_disconnect()
            except Exception:
                pass
        for name, func in getattr(self, "_dialog_backup", {}).items():
            setattr(gui_module.messagebox, name, func)
        # Keep the single Tk root alive; remove only this test's widgets so
        # the next test starts with a clean window.
        for child in self.root.winfo_children():
            try:
                child.destroy()
            except Exception:
                pass
        try:
            self.root.update_idletasks()
        except Exception:
            pass

    def test_project_info_extended_display_with_blob_response(self):
        app = self.app
        firmwares = [
            {
                "name": "应用固件.bin",
                "flash_addr": 0x08000000,
                "flash_size": 0x4000,
                "origin_data_crc32": 0x12345678,
                "origin_data_checksum": 0x0102030405060708,
            }
        ] + [
            {
                "name": "fw_%02d_" % index + ("x" * 300 if index == 20 else "x") + ".bin",
                "flash_addr": 0x08000000 + index * 0x1000,
                "flash_size": 0x1000 + index,
                "origin_data_crc32": 0x1000 + index,
                "origin_data_checksum": 0x2000 + index,
            }
            for index in range(1, 21)
        ]
        self.device.project_info_protocol = "blob"
        self.device.project_info_object = build_project_info_object(
            active=True,
            project_size=23602,
            project_crc=0xFAFEF9BE,
            project_name="测试工程.pkg".encode("utf-8") + b"\x00",
            disable_readable=1,
            option_byte_checksum=0x11223344,
            total_checksum=0x1122334455667788,
            firmwares=firmwares,
        )
        self.device.project_info_offset = 0
        app._project_refresh()
        self.wait_idle()
        detail = app.proj_detail_var.get()
        self.assertEqual(app.proj_active_var.get(), "Valid")
        self.assertIn("Project name: 测试工程.pkg", detail)
        self.assertIn("Project readback: Enabled (password excluded)", detail)
        self.assertIn("Option byte checksum: 0x11223344", detail)
        self.assertIn("Firmware count: 21", detail)
        self.assertIn("Total checksum: 0x1122334455667788", detail)
        self.assertIn("Firmware[0]: 应用固件.bin", detail)
        self.assertIn("Firmware[20]: fw_20_", detail)
        self.assertIn("Firmware[20]", detail)
        self.assertGreater(len(app.proj_detail_var.get()), 1000)
        detail_lines = detail.splitlines()
        self.assertEqual(len(detail_lines), 26)
        self.assertTrue(detail_lines[0].startswith("Project name: "))
        self.assertTrue(detail_lines[5].startswith("Firmware[0]: "))
        self.assertTrue(detail_lines[25].startswith("Firmware[20]: "))
        self.assertEqual(int(app.proj_detail_text.cget("height")), 7)
        self.assertEqual(
            app.proj_detail_text.get("1.0", "end-1c"), detail)
        self.assertTrue(app.proj_detail_scroll.grid_info())

    def wait_idle(self, timeout=30.0, expect_errors=False):
        deadline = time.time() + timeout
        while time.time() < deadline:
            self.root.update()
            if not self.app.busy and self.app.queue.empty():
                break
            time.sleep(0.02)
        self.root.update()
        if self.app.busy:
            self.fail("GUI task did not finish within %.1f s" % timeout)
        if self.errors and not expect_errors:
            self.fail("GUI reported errors: %r\nlog:\n%s"
                      % (self.errors, self.app.log_text.get("1.0", "end")))

    def test_all_gui_handlers_with_simulated_responses(self):
        app = self.app

        # Device information and configuration
        app._read_info()
        self.wait_idle()
        self.assertEqual(app.info_vars["oem"].get(), "PWTEST")
        self.assertEqual(app.info_vars["sn"].get(), "SN-0001")
        self.assertEqual(app.cfg_vendor.get(), "Vendor")
        self.assertEqual(app.cfg_series.get(), "Series")
        self.assertEqual(app.cfg_model.get(), "Model")

        app._read_config()
        self.wait_idle()
        app.cfg_buzzer.set(0)
        app._write_config()
        self.wait_idle()
        self.assertEqual(self.device.config[32:37], b"Model")
        app.cfg_buzzer.set(1)
        app._write_config()
        self.wait_idle()

        app.new_baud_var.set("115200")
        app._set_baud()
        self.wait_idle()
        self.assertEqual(app.baud_var.get(), "115200")
        self.assertEqual(self.transport.baudrate, 115200)

        # Target connection, ID, memory, OB
        app._target_connect()
        self.wait_idle()
        self.assertEqual(app.target_status_var.get(), "Connect command sent")

        app._target_id()
        self.wait_idle()
        self.assertEqual(app.target_id_var.get(), "1B A0 5A C3")

        app.read_addr_var.set("0x0000")
        app.read_size_var.set("16")
        app._read_memory()
        self.wait_idle()
        self.assertIsNotNone(app._last_read)
        self.assertEqual(len(app._last_read[1]), 16)
        self.assertIn("FF FF FF FF", app.read_text.get("1.0", "end"))

        app._read_ob()
        self.wait_idle()
        self.assertIn("01 02 03 04", app.ob_label.cget("text"))

        # Writes, erase, OptionByte
        with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as fp:
            pattern = bytes(range(32))
            fp.write(pattern)
            temp_path = fp.name
        try:
            app.write_addr_var.set("0x0000")
            app.write_file_var.set(temp_path)
            app.write_verify_var.set(True)
            app.write_prepare_var.set(True)
            app._write_memory()
            self.wait_idle()
            self.assertEqual(bytes(self.device.flash[:32]), pattern)
            self.assertIn("passed", app.write_status_var.get())
        finally:
            os.unlink(temp_path)

        app.erase_addr_var.set("0x0000")
        app.erase_size_var.set("0x100")
        app._erase_sector()
        self.wait_idle()
        self.assertEqual(bytes(self.device.flash[:16]), b"\xFF" * 16)

        app._erase_chip()
        self.wait_idle()
        self.assertEqual(self.device.erase_count, 1)

        app._write_vendor_ob()
        self.wait_idle()
        app._write_user_ob()
        self.wait_idle()

        # Offline project flow
        app._project_refresh()
        self.wait_idle()
        app.proj_file_var.set(DEMO_PKG)
        app.proj_name_var.set("demo.pkg")
        app.proj_encoding_var.set("auto")
        app._project_load()
        self.wait_idle()
        self.assertTrue(self.device.project_active)
        self.assertEqual(app.proj_active_var.get(), "Valid")
        self.assertIn("10924", app.proj_size_var.get())

        app._project_disable()
        self.wait_idle()
        self.assertFalse(self.device.project_active)

        app._project_load()
        self.wait_idle()
        app._offline_start()
        self.wait_idle()
        self.assertEqual(app.offline_status_var.get(), "Offline write completed")

        app._offline_query()
        self.wait_idle()
        self.assertEqual(app.offline_status_var.get(), "Offline write completed")

        # Barcode offline start
        self.assertEqual(app.barcode_address_var.get(), "0x08001000")
        app.barcode_value_var.set("1234567890")
        app.barcode_type_var.set(app._t("String (little endian)"))
        app.barcode_program_var.set(app._t("Program barcode during offline programming"))
        app.barcode_address_var.set("0x08001000")
        app.barcode_align_var.set(True)
        app.barcode_align_to_var.set("4")
        app.barcode_padding_var.set("0xFF")
        app._barcode_start()
        self.wait_idle()
        self.assertEqual(app.offline_status_var.get(), "Offline write completed")
        self.assertIn(CMD_START_OFFLINE_WITH_BARCODE, self.device.commands)
        self.assertTrue(any(
            "0x08001000" in str(dialog[1])
            for dialog in self.confirmations))

        # Image selection fills the barcode value (decoder is mocked here).
        with mock.patch.object(
                gui_module.filedialog, "askopenfilename", return_value=__file__), \
             mock.patch.object(
                gui_module, "decode_barcode_image", return_value="IMAGE-CODE"):
            app._barcode_browse_image()
        self.assertEqual(app.barcode_value_var.get(), "IMAGE-CODE")

        app.switch_name_var.set("demo.pkg")
        app._project_switch()
        self.wait_idle()
        self.assertTrue(any(
            "Project switched successfully" in dialog[1][1]
            for dialog in self.dialogs))

        # Broadcast
        app.broadcast_text.delete("1.0", "end")
        app.broadcast_text.insert("1.0", "hello")
        app.broadcast_hex_var.set(False)
        app.broadcast_wait_var.set(True)
        app._broadcast_send()
        self.wait_idle()
        response_text = app.broadcast_response.get("1.0", "end")
        self.assertIn("68 65 6C 6C 6F", response_text)

        # Factory firmware and reset
        app._factory_sram()
        self.wait_idle()
        app._factory_flash()
        self.wait_idle()
        app._target_reset()
        self.wait_idle()
        self.assertIn("Not connected", app.target_status_var.get())

        # About dialog
        app._show_about()
        self.assertTrue(self.dialogs)

        # Shared sample workflow (safe and destructive)
        app._run_demo(False)
        self.wait_idle()
        self.assertEqual(app.demo_status_var.get(), "Done")

        app._run_demo(True)
        self.wait_idle(timeout=60.0)
        self.assertEqual(app.demo_status_var.get(), "Done")

    def test_barcode_address_is_required(self):
        app = self.app
        app.barcode_value_var.set("1234567890")
        app.barcode_address_var.set("")
        app._barcode_start()
        self.assertTrue(self.errors)
        self.assertIn("Address", self.errors[-1][1][1])

    def test_language_switch_updates_widgets(self):
        app = self.app
        app.language_var.set(LANGUAGE_NAMES["zh-CN"])
        app._on_language_change()
        translated = app._t("Connection")
        self.assertNotEqual(translated, "Connection")
        texts = []
        for widget in [app.main, *app._walk_widgets(app.main)]:
            try:
                texts.append(widget.cget("text"))
            except Exception:
                pass
        self.assertTrue(any(translated in text for text in texts))

        app.language_var.set("English")
        app._on_language_change()
        self.assertEqual(app._t("Connection"), "Connection")

    def test_language_selector_lists_all_languages(self):
        app = self.app
        values = list(app.language_combo["values"])
        self.assertEqual(len(values), len(LANGUAGE_NAMES))
        self.assertIn("Русский", values)
        self.assertIn("हिन्दी", values)
        self.assertGreaterEqual(int(app.language_combo.cget("height")), 24)

    def test_encryption_toggle_requires_and_stores_key_iv(self):
        app = self.app
        app.client = None

        app._configure_encryption = lambda: False
        app.encrypt_var.set(True)
        app._on_encrypt_toggle()
        self.assertFalse(app.encrypt_var.get())

        key = "00112233445566778899AABBCCDDEEFF"
        iv = "0102030405060708090A0B0C0D0E0F10"

        def configure():
            app.encrypt_key_hex = key
            app.encrypt_iv_hex = iv
            return True

        app._configure_encryption = configure
        app.encrypt_var.set(True)
        app._on_encrypt_toggle()
        self.assertTrue(app.encrypt_var.get())
        self.assertEqual(app.encrypt_key_hex, key)
        self.assertEqual(app.encrypt_iv_hex, iv)

        app.encrypt_var.set(False)
        app._on_encrypt_toggle()
        self.assertFalse(app.encrypt_var.get())

    def test_reset_pin_config_accepts_all_modes(self):
        app = self.app
        for value in range(8):
            app._apply_config(WriterConfig(reset_type=value))
            self.assertEqual(app._collect_config().reset_type, value)

    def test_hex_multi_segment_write(self):
        def record(address, record_type, payload):
            body = bytes([
                len(payload), (address >> 8) & 0xFF, address & 0xFF,
                record_type,
            ]) + bytes(payload)
            return ":" + (body + bytes([(-sum(body)) & 0xFF])).hex().upper()

        content = "\n".join([
            record(0, 0x00, b"\x11\x22"),
            record(0x10, 0x00, b"\x33\x44"),
            record(0, 0x01, b""),
        ]) + "\n"
        with tempfile.NamedTemporaryFile(
                mode="w", delete=False, suffix=".hex", encoding="ascii") as fp:
            fp.write(content)
            temp_path = fp.name
        try:
            app = self.app
            app._target_connect()
            self.wait_idle()
            app.write_file_var.set(temp_path)
            app.write_addr_var.set("0xDEADBEEF")
            app.write_verify_var.set(True)
            app.write_prepare_var.set(True)
            app._write_memory()
            self.wait_idle()
            self.assertEqual(bytes(self.device.flash[:2]), b"\x11\x22")
            self.assertEqual(bytes(self.device.flash[0x10:0x12]), b"\x33\x44")
            self.assertIn("passed", app.write_status_var.get())
        finally:
            os.unlink(temp_path)

    def test_gui_error_handling_with_simulated_errors(self):
        app = self.app
        device = self.device

        device.error_overrides = {CMD_GET_WRITER_INFO: int(ATError.CRC)}
        app._read_info()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("Data CRC check failed", self.errors[-1][1][1])
        self.errors.clear()
        device.error_overrides = {}

        device.error_overrides = {
            CMD_CONNECT_TARGET: int(ATError.TARGET_CONNECT)}
        app._target_connect()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("Target chip not connected", self.errors[-1][1][1])
        self.errors.clear()
        device.error_overrides = {}

        device.connected = True
        device.error_overrides = {
            CMD_READ_TARGET_MEMORY: int(ATError.TARGET_READ)}
        app.read_addr_var.set("0x0000")
        app.read_size_var.set("16")
        app._read_memory()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("Target chip read failed", self.errors[-1][1][1])
        self.errors.clear()
        device.error_overrides = {}

        device.error_overrides = {CMD_BROADCAST: int(ATError.AT_UART_DISABLE)}
        app.broadcast_text.delete("1.0", "end")
        app.broadcast_text.insert("1.0", "hi")
        app.broadcast_wait_var.set(True)
        app._broadcast_send()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("AT UART feature is not enabled", self.errors[-1][1][1])
        self.errors.clear()
        device.error_overrides = {}

    # ------------------------------------------------------------------
    # I2C pass-through extension tab
    # ------------------------------------------------------------------
    def reset_i2c_form(self, write_text="01"):
        app = self.app
        app.i2c_slave_var.set("0x50")
        app.i2c_ten_bit_var.set(False)
        app.i2c_access_address_var.set("0x10")
        app.i2c_access_address_length_var.set("1")
        app.i2c_clock_var.set("0")
        app.i2c_timeout_var.set("0")
        app.i2c_index_var.set("0")
        app.i2c_repeated_start_var.set(True)
        app.i2c_write_length_var.set("")
        app.i2c_read_length_var.set("1")
        app.i2c_write_hex_text.delete("1.0", "end")
        app.i2c_write_hex_text.insert("1.0", write_text)
        app._i2c_loaded_data = None
        self.root.update()

    def test_i2c_tab_layout_warning_and_defaults(self):
        app = self.app
        titles = [app.notebook.tab(tab_id, "text")
                  for tab_id in app.notebook.tabs()]
        self.assertIn("Extensions", titles)
        self.assertNotIn("I2C Pass-through", titles)
        self.assertNotIn("Target Checksum", titles)
        self.assertNotIn("Barcode Start", titles)
        self.assertLess(titles.index("Broadcast"),
                        titles.index("Extensions"))
        self.assertLess(titles.index("Extensions"),
                        titles.index("Sample Workflow"))
        extension_titles = [app.extension_notebook.tab(tab_id, "text")
                            for tab_id in app.extension_notebook.tabs()]
        self.assertEqual(extension_titles,
                         ["I2C Pass-through", "Target Checksum",
                          "Extension Actions", "Barcode Start"])

        texts = []
        for widget in app._walk_widgets(app.notebook):
            try:
                texts.append(str(widget.cget("text")))
            except Exception:
                pass
        self.assertIn(I2C_EXTENSION_NOTICE, texts)
        self.assertIn("technical support", I2C_EXTENSION_NOTICE)
        self.assertIn(
            "0..0xFFFFFFFF; passed to PowerWriter only "
            "(e.g. channel index), not sent to the I2C slave",
            texts)

        self.assertEqual(app.i2c_slave_var.get(), "0x49")
        self.assertEqual(app.i2c_access_address_var.get(), "0x00")
        self.assertEqual(app.i2c_access_address_length_var.get(), "1")
        self.assertEqual(app.i2c_clock_var.get(), "100")
        self.assertEqual(app.i2c_timeout_var.get(), "1000")
        self.assertEqual(app.i2c_index_var.get(), "0")
        self.assertFalse(app.i2c_ten_bit_var.get())
        self.assertTrue(app.i2c_repeated_start_var.get())
        self.assertEqual(app.i2c_write_length_var.get(), "")
        self.assertEqual(app.i2c_read_length_var.get(), "1")
        self.assertEqual(
            str(app.i2c_save_button.cget("state")), "disabled")

        app.language_var.set(LANGUAGE_NAMES["zh-CN"])
        app._on_language_change()
        translated_category = app._t("Extensions")
        self.assertNotEqual(translated_category, "Extensions")
        self.assertIn(translated_category, [
            app.notebook.tab(tab_id, "text")
            for tab_id in app.notebook.tabs()
        ])
        translated_title = app._t("I2C Pass-through")
        self.assertNotEqual(translated_title, "I2C Pass-through")
        self.assertIn(translated_title, [
            app.extension_notebook.tab(tab_id, "text")
            for tab_id in app.extension_notebook.tabs()
        ])
        translated_barcode = app._t("Barcode Start")
        self.assertNotEqual(translated_barcode, "Barcode Start")
        self.assertIn(translated_barcode, [
            app.extension_notebook.tab(tab_id, "text")
            for tab_id in app.extension_notebook.tabs()
        ])
        translated_notice = app._t(I2C_EXTENSION_NOTICE)
        self.assertNotEqual(translated_notice, I2C_EXTENSION_NOTICE)
        self.assertIn(translated_notice, [
            str(widget.cget("text"))
            for widget in app._walk_widgets(app.notebook)
            if not getattr(widget, "_i18n_skip", False)
            and str(widget.winfo_class()).endswith("Label")
        ])
        app.language_var.set("English")
        app._on_language_change()

    def test_barcode_start_moved_to_extensions_category(self):
        app = self.app
        titles = [app.notebook.tab(tab_id, "text")
                  for tab_id in app.notebook.tabs()]
        project_tab = app.notebook.tabs()[titles.index("Offline Programming")]
        project_texts = []
        for widget in app._walk_widgets(self.root.nametowidget(project_tab)):
            try:
                project_texts.append(str(widget.cget("text")))
            except Exception:
                pass
        self.assertNotIn("Start with Barcode", project_texts)
        self.assertNotIn("Barcode value:", project_texts)
        extension_texts = []
        for widget in app._walk_widgets(app.extension_notebook):
            try:
                extension_texts.append(str(widget.cget("text")))
            except Exception:
                pass
        self.assertIn("Start with Barcode", extension_texts)
        self.assertIn("Barcode value:", extension_texts)
        self.assertIn(I2C_EXTENSION_NOTICE, extension_texts)
        self.assertIn(TARGET_CHECKSUM_EXTENSION_NOTICE, extension_texts)
        self.assertIn(TARGET_ACTION_EXTENSION_NOTICE, extension_texts)
        self.assertIsNotNone(app.barcode_preview_label)

    def test_i2c_write_and_read_register_slave(self):
        app = self.app
        self.reset_i2c_form("01 02 0A")
        self.assertEqual(app.i2c_write_data_info_var.get(),
                         app._t("%d bytes", 3))
        app.i2c_clock_var.set("400")
        app.i2c_timeout_var.set("250")

        app._i2c_write()
        self.wait_idle()
        self.assertEqual(
            bytes(self.device.register_slave.memory[0x10:0x13]),
            b"\x01\x02\x0A")
        self.assertEqual(app.i2c_write_status_var.get(),
                         app._t("I2C write completed (%d bytes)", 3))
        result = self.device.last_i2c_result
        self.assertEqual(
            result.trace[0],
            ("config", {"clock_khz": 400, "timeout_ms": 250, "index": 0}))

        app.i2c_read_length_var.set("3")
        app.i2c_repeated_start_var.set(True)
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, b"\x01\x02\x0A")
        read_text = app.i2c_read_text.get("1.0", "end")
        self.assertIn("00000010", read_text)
        self.assertIn("01 02 0A", read_text)
        self.assertIn("|", read_text)
        self.assertEqual(app.i2c_read_info_var.get(),
                         app._t("I2C read completed (%d bytes)", 3))
        self.assertIn(("repeated_start",), self.device.last_i2c_result.trace)
        self.assertEqual(
            self.device.last_i2c_result.trace[0][1]["index"], 0)
        self.assertEqual(str(app.i2c_save_button.cget("state")), "normal")
        log_text = app.log_text.get("1.0", "end")
        self.assertIn("I2C write completed (3 bytes)", log_text)
        self.assertIn("I2C read completed (3 bytes)", log_text)

    def test_i2c_device_index_passed_without_altering_slave_data(self):
        app = self.app
        self.reset_i2c_form("10 20 30")
        app.i2c_access_address_var.set("0x30")
        app.i2c_index_var.set("0")
        app._i2c_write()
        self.wait_idle()
        trace = self.device.last_i2c_result.trace
        self.assertEqual(trace[0][1]["index"], 0)
        base_entries = [entry for entry in trace if entry[0] != "config"]
        payload = b"\x10\x20\x30"
        self.assertEqual(
            bytes(self.device.register_slave.memory[0x30:0x33]), payload)

        # A nonzero device index changes only the config trace entry; the
        # I2C slave sees exactly the same transaction and data bytes.
        app.i2c_index_var.set("0x2A")
        app._i2c_write()
        self.wait_idle()
        trace = self.device.last_i2c_result.trace
        self.assertEqual(trace[0][1]["index"], 0x2A)
        self.assertEqual(
            [entry for entry in trace if entry[0] != "config"], base_entries)
        self.assertEqual(
            bytes(self.device.register_slave.memory[0x30:0x33]), payload)

        app.i2c_read_length_var.set("3")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(
            self.device.last_i2c_result.trace[0][1]["index"], 0x2A)
        self.assertEqual(app._last_i2c_read, payload)

        # 0xFFFFFFFF is the inclusive upper bound and is parsed as hex.
        self.reset_i2c_form("A5")
        app.i2c_access_address_var.set("0x40")
        app.i2c_index_var.set("0xFFFFFFFF")
        app._i2c_write()
        self.wait_idle()
        trace = self.device.last_i2c_result.trace
        self.assertEqual(trace[0][1]["index"], 0xFFFFFFFF)
        self.assertEqual(self.device.register_slave.memory[0x40], 0xA5)
        app.i2c_read_length_var.set("1")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(
            self.device.last_i2c_result.trace[0][1]["index"], 0xFFFFFFFF)
        self.assertEqual(app._last_i2c_read, b"\xA5")

        # Decimal input is also accepted.
        self.reset_i2c_form("5A")
        app.i2c_access_address_var.set("0x41")
        app.i2c_index_var.set("123")
        app._i2c_write()
        self.wait_idle()
        self.assertEqual(
            self.device.last_i2c_result.trace[0][1]["index"], 123)
        self.assertEqual(self.device.register_slave.memory[0x41], 0x5A)

    def test_i2c_renesas_scratch_and_repeated_start_flag(self):
        app = self.app
        self.reset_i2c_form("5A A5")
        app.i2c_slave_var.set("0x49")
        app._i2c_write()
        self.wait_idle()
        self.assertEqual(bytes(self.device.renesas.registers[0x10:0x12]),
                         b"\x5A\xA5")

        app.i2c_repeated_start_var.set(False)
        app.i2c_read_length_var.set("2")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, b"\x5A\xA5")
        trace = self.device.last_i2c_result.trace
        self.assertNotIn(("repeated_start",), trace)
        self.assertIn(("stop",), trace)
        read_start = next(
            index for index, entry in enumerate(trace)
            if entry[0] == "start" and entry[2] == "R")
        self.assertLess(trace.index(("stop",)), read_start)

        app.i2c_repeated_start_var.set(True)
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, b"\x5A\xA5")
        self.assertIn(("repeated_start",), self.device.last_i2c_result.trace)

        # 10-bit slave address and register read/write.
        app.i2c_ten_bit_var.set(True)
        app.i2c_slave_var.set("0x2A5")
        app.i2c_access_address_var.set("0x20")
        app.i2c_access_address_length_var.set("1")
        app.i2c_write_hex_text.delete("1.0", "end")
        app.i2c_write_hex_text.insert("1.0", "AB CD")
        app._i2c_write()
        self.wait_idle()
        self.assertEqual(bytes(self.device.ten_bit_slave.memory[0x20:0x22]),
                         b"\xAB\xCD")
        app.i2c_read_length_var.set("2")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, b"\xAB\xCD")
        trace = self.device.last_i2c_result.trace
        self.assertTrue(any(entry[0] == "start" and entry[3] is True
                            for entry in trace))

    def test_i2c_load_write_file_and_write_length_slicing(self):
        app = self.app
        payload = bytes([0x11, 0x22, 0x33, 0x44, 0x55])
        with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as fp:
            fp.write(payload)
            path = fp.name
        try:
            with mock.patch.object(
                    gui_module.filedialog, "askopenfilename",
                    return_value=path) as ask:
                app._i2c_load_write_file()
            self.assertTrue(ask.called)
            self.assertEqual(app.i2c_write_hex_text.get("1.0", "end").strip(), "")
            buffer_text = app.i2c_write_buffer_text.get("1.0", "end")
            self.assertIn("00000000  11 22 33 44 55", buffer_text)
            self.assertIn("|", buffer_text)
            self.assertEqual(app.i2c_write_data_info_var.get(),
                             app._t("%d bytes", 5))
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 1, 1))
            self.assertIn("Loaded 5 bytes from",
                          app.log_text.get("1.0", "end"))

            self.reset_i2c_form("11 22 33 44 55")
            app.i2c_slave_var.set("0x50")
            app.i2c_access_address_var.set("0x40")
            app.i2c_write_length_var.set("3")
            app._i2c_write()
            self.wait_idle()
            self.assertEqual(
                bytes(self.device.register_slave.memory[0x40:0x43]),
                payload[:3])
            self.assertEqual(self.device.register_slave.memory[0x43], 0)
            self.assertEqual(app.i2c_write_status_var.get(),
                             app._t("I2C write completed (%d bytes)", 3))

            commands_before = len(self.device.commands)
            app.i2c_write_length_var.set("6")
            app._i2c_write()
            self.assertTrue(self.errors)
            self.assertIn("must not exceed", self.errors[-1][1][1])
            self.assertFalse(app.busy)
            self.assertEqual(len(self.device.commands), commands_before)
            self.errors.clear()
        finally:
            os.unlink(path)

    def test_i2c_large_file_paging_sliding_window(self):
        app = self.app
        payload = bytes((index * 7 + 3) & 0xFF for index in range(64 * 1024))
        with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as fp:
            fp.write(payload)
            path = fp.name
        try:
            with mock.patch.object(
                    gui_module.filedialog, "askopenfilename",
                    return_value=path):
                start = time.monotonic()
                app._i2c_load_write_file()
                elapsed = time.monotonic() - start
            self.assertLess(elapsed, 2.0)
            self.assertEqual(app.i2c_write_hex_text.get("1.0", "end").strip(), "")
            self.assertEqual(app._i2c_loaded_data, payload)
            self.assertEqual(app.i2c_write_data_info_var.get(),
                             app._t("%d bytes", len(payload)))
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 1, 256))
            buffer_text = app.i2c_write_buffer_text.get("1.0", "end")
            self.assertIn("00000000  03 0A 11 18", buffer_text)
            self.assertIn("000000F0", buffer_text)
            self.assertNotIn("00000100", buffer_text)
            self.assertNotIn("one I2C transfer supports at most 256 bytes",
                             buffer_text)
            self.assertFalse(app.i2c_page_next_button.instate(["disabled"]))

            app._i2c_next_page()
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 2, 256))
            buffer_text = app.i2c_write_buffer_text.get("1.0", "end")
            self.assertIn("00000100", buffer_text)
            self.assertIn("000001F0", buffer_text)
            self.assertNotIn("00000000", buffer_text)

            app._on_i2c_page_scale(255)
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 256, 256))
            buffer_text = app.i2c_write_buffer_text.get("1.0", "end")
            self.assertIn("0000FF00  03 0A", buffer_text)
            self.assertIn("0000FFF0", buffer_text)
            self.assertIn("FC", buffer_text)
            self.assertNotIn("0000FE00", buffer_text)

            app._i2c_prev_page()
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 255, 256))
            buffer_text = app.i2c_write_buffer_text.get("1.0", "end")
            self.assertIn("0000FE00", buffer_text)

            app._i2c_set_page(0)
            self.assertEqual(app.i2c_page_label_var.get(),
                             app._t("Page %d / %d", 1, 256))
            self.assertIn("Loaded 65536 bytes from",
                          app.log_text.get("1.0", "end"))
        finally:
            os.unlink(path)

    def test_i2c_file_write_sends_pages_and_last_partial(self):
        app = self.app
        payload = bytes((index * 5 + 1) & 0xFF for index in range(600))
        with tempfile.NamedTemporaryFile(delete=False, suffix=".bin") as fp:
            fp.write(payload)
            path = fp.name
        try:
            with mock.patch.object(
                    gui_module.filedialog, "askopenfilename",
                    return_value=path):
                app._i2c_load_write_file()
            app.i2c_slave_var.set("0x50")
            app.i2c_access_address_var.set("0x10")
            app.i2c_access_address_length_var.set("1")
            calls = []
            original = app.client.i2c_write

            def recording(*args, **kwargs):
                calls.append((bytes(args[1]), dict(kwargs)))
                return original(*args, **kwargs)

            with mock.patch.object(
                    app.client, "i2c_write", side_effect=recording):
                app._i2c_write()
                self.wait_idle()
            self.assertEqual([len(item[0]) for item in calls],
                             [256, 256, 88])
            self.assertEqual(b"".join(item[0] for item in calls), payload)
            for _chunk, kwargs in calls:
                self.assertEqual(kwargs["access_address"], 0x10)
                self.assertEqual(kwargs["access_address_length"], 1)
                self.assertEqual(kwargs["clock_khz"], 100)
                self.assertEqual(kwargs["timeout_ms"], 1000)
                self.assertEqual(kwargs["index"], 0)
            self.assertEqual(app.i2c_write_status_var.get(),
                             app._t("I2C write completed (%d bytes)",
                                    len(payload)))

            calls.clear()
            app.i2c_write_length_var.set("300")
            with mock.patch.object(
                    app.client, "i2c_write", side_effect=recording):
                app._i2c_write()
                self.wait_idle()
            self.assertEqual([len(item[0]) for item in calls], [256, 44])
            self.assertEqual(b"".join(item[0] for item in calls),
                             payload[:300])
            self.assertEqual(app.i2c_write_status_var.get(),
                             app._t("I2C write completed (%d bytes)", 300))

            commands_before = len(self.device.commands)
            app.i2c_write_length_var.set("601")
            app._i2c_write()
            self.assertTrue(self.errors)
            self.assertIn("Write length must be 0..600",
                          self.errors[-1][1][1])
            self.assertFalse(app.busy)
            self.assertEqual(len(self.device.commands), commands_before)
            self.errors.clear()
        finally:
            os.unlink(path)

    def test_i2c_save_read_data_to_file(self):
        app = self.app
        self.assertEqual(str(app.i2c_save_button.cget("state")), "disabled")
        app._save_i2c_read()
        self.assertTrue(self.dialogs)
        self.assertEqual(self.dialogs[-1][0], "info")
        self.assertIn("Read the I2C data first", self.dialogs[-1][1][1])

        self.reset_i2c_form("DE AD BE EF")
        app._i2c_write()
        self.wait_idle()
        app.i2c_read_length_var.set("4")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, b"\xDE\xAD\xBE\xEF")
        self.assertEqual(str(app.i2c_save_button.cget("state")), "normal")

        with tempfile.TemporaryDirectory() as directory:
            target = os.path.join(directory, "i2c_read.bin")
            with mock.patch.object(
                    gui_module.filedialog, "asksaveasfilename",
                    return_value=target) as save:
                app._save_i2c_read()
            self.assertTrue(save.called)
            with open(target, "rb") as fp:
                self.assertEqual(fp.read(), b"\xDE\xAD\xBE\xEF")
            self.assertIn("Saved 4 bytes to", app.log_text.get("1.0", "end"))

            cancelled = os.path.join(directory, "cancelled.bin")
            with mock.patch.object(
                    gui_module.filedialog, "asksaveasfilename",
                    return_value=""):
                app._save_i2c_read()
            self.assertFalse(os.path.exists(cancelled))

    def test_i2c_validation_errors_do_not_start_worker(self):
        app = self.app
        cases = [
            ("write", lambda: app.i2c_slave_var.set("0x80"),
             "7-bit I2C slave address"),
            ("write", lambda: (app.i2c_ten_bit_var.set(True),
                               app.i2c_slave_var.set("0x400")),
             "10-bit I2C slave address"),
            ("write", lambda: app.i2c_slave_var.set("abc"),
             "must be an integer"),
            ("write", lambda: app.i2c_access_address_length_var.set("5"),
             "I2C access address length must be 0..4"),
            ("write", lambda: app.i2c_access_address_var.set("0x100"),
             "does not fit in 1 byte"),
            ("write", lambda: app.i2c_clock_var.set("3401"),
             "I2C clock must be 0..3400 kHz"),
            ("write", lambda: app.i2c_timeout_var.set("60001"),
             "I2C timeout must be 0..60000 ms"),
            ("write", lambda: app.i2c_index_var.set("-1"),
             "I2C index must be 0..0xFFFFFFFF"),
            ("write", lambda: app.i2c_index_var.set("0x100000000"),
             "I2C index must be 0..0xFFFFFFFF"),
            ("read", lambda: app.i2c_index_var.set("-1"),
             "I2C index must be 0..0xFFFFFFFF"),
            ("read", lambda: app.i2c_index_var.set("0x100000000"),
             "I2C index must be 0..0xFFFFFFFF"),
            ("write", lambda: app.i2c_index_var.set("xyz"),
             "Device index must be an integer"),
            ("write", lambda: app.i2c_write_hex_text.insert("1.0", "0G"),
             "Invalid hex format"),
            ("write", lambda: (app.i2c_write_hex_text.delete("1.0", "end"),
                               app.i2c_write_hex_text.insert("1.0", "0")),
             "Invalid hex format"),
            ("write", lambda: app.i2c_write_hex_text.insert(
                "1.0", " ".join(["00"] * 257)), "at most 256 bytes"),
            ("write", lambda: app.i2c_write_length_var.set("257"),
             "Write length must be 0..256"),
            ("write", lambda: app.i2c_write_length_var.set("xyz"),
             "Write length must be an integer"),
            ("write", lambda: app.i2c_write_length_var.set("2"),
             "must not exceed the input data"),
            ("read", lambda: app.i2c_read_length_var.set("0"),
             "Read length must be 1..256"),
            ("read", lambda: app.i2c_read_length_var.set("257"),
             "Read length must be 1..256"),
            ("read", lambda: app.i2c_read_length_var.set("abc"),
             "Read length must be an integer"),
        ]
        for action, override, expected in cases:
            with self.subTest(expected=expected):
                self.reset_i2c_form("01")
                self.errors.clear()
                override()
                commands_before = len(self.device.commands)
                if action == "write":
                    app._i2c_write()
                else:
                    app._i2c_read()
                self.assertTrue(self.errors)
                self.assertIn(expected, self.errors[-1][1][1])
                self.assertFalse(app.busy)
                self.assertEqual(len(self.device.commands), commands_before)
        self.assertNotIn(CMD_I2C_TRANSFER, self.device.commands)

    def test_i2c_disconnected_and_busy_gating(self):
        app = self.app
        saved_client = app.client
        app.client = None
        app._update_conn_buttons()
        self.assertEqual(str(app.i2c_write_button.cget("state")), "disabled")
        self.assertEqual(str(app.i2c_read_button.cget("state")), "disabled")
        commands_before = len(self.device.commands)
        app._i2c_write()
        app._i2c_read()
        self.assertFalse(app.busy)
        self.assertEqual(len(self.device.commands), commands_before)
        warnings = [entry for entry in self.dialogs if entry[0] == "warning"]
        self.assertEqual(len(warnings), 2)
        for entry in warnings:
            self.assertIn("Connect the PowerWriter device first",
                          entry[1][1])
        app.client = saved_client
        app._update_conn_buttons()
        self.assertEqual(str(app.i2c_write_button.cget("state")), "normal")
        self.assertEqual(str(app.i2c_read_button.cget("state")), "normal")

        self.reset_i2c_form("01")
        self.dialogs.clear()
        app._set_busy(True)
        self.assertEqual(str(app.i2c_write_button.cget("state")), "disabled")
        commands_before = len(self.device.commands)
        app._i2c_write()
        app._i2c_read()
        self.assertTrue(app.busy)
        self.assertEqual(len(self.device.commands), commands_before)
        with mock.patch.object(
                gui_module.filedialog, "askopenfilename") as ask:
            app._i2c_load_write_file()
            self.assertFalse(ask.called)
        infos = [entry for entry in self.dialogs if entry[0] == "info"]
        self.assertGreaterEqual(len(infos), 3)
        for entry in infos[-3:]:
            self.assertIn("The previous operation has not finished",
                          entry[1][1])
        app._set_busy(False)
        self.assertEqual(str(app.i2c_write_button.cget("state")), "normal")

    def test_i2c_device_error_reports_failure(self):
        app = self.app
        self.reset_i2c_form("01")
        app.i2c_slave_var.set("0x7E")
        app._i2c_write()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("i2c write failed", self.errors[-1][1][1])
        self.assertEqual(app.i2c_write_status_var.get(),
                         app._t("I2C write failed"))
        self.errors.clear()

        app.i2c_read_length_var.set("1")
        app._i2c_read()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("i2c read failed", self.errors[-1][1][1])
        self.assertEqual(app.i2c_read_info_var.get(),
                         app._t("I2C read failed"))
        self.errors.clear()

    def test_i2c_read_256_bytes(self):
        app = self.app
        self.device.register_slave.memory[:] = bytes(range(256))
        self.reset_i2c_form("01")
        app.i2c_access_address_var.set("0x00")
        app.i2c_access_address_length_var.set("1")
        app.i2c_read_length_var.set("256")
        app._i2c_read()
        self.wait_idle()
        self.assertEqual(app._last_i2c_read, bytes(range(256)))
        read_text = app.i2c_read_text.get("1.0", "end")
        self.assertIn("00000000", read_text)
        self.assertIn("000000F0", read_text)
        self.assertIn("FF", read_text)

    def test_target_checksum_tab_defaults_and_success(self):
        app = self.app
        self.assertEqual(app.checksum_timeout_var.get(), "3000")
        self.assertEqual(app.checksum_index_var.get(), "0")
        self.assertEqual(app.checksum_value_var.get(), "-")
        self.assertEqual(app.checksum_bytes_var.get(), "-")
        self.assertEqual(app.checksum_status_var.get(), "Not read yet")
        self.assertEqual(str(app.checksum_read_button.cget("state")), "normal")
        # The warning banner uses the shared, localized extension notice.
        self.assertIn(
            TARGET_CHECKSUM_EXTENSION_NOTICE,
            [widget.cget("text")
             for widget in app._walk_widgets(app.main)
             if isinstance(widget, gui_module.ttk.Label)
             and not getattr(widget, "_i18n_skip", False)
             and str(widget.cget("text")) == app._t(
                 TARGET_CHECKSUM_EXTENSION_NOTICE)],
        )

        app.checksum_timeout_var.set("4500")
        app.checksum_index_var.set("0x2A")
        app._target_checksum_read()
        self.wait_idle()
        self.assertEqual(self.device.commands, [CMD_READ_TARGET_CHECKSUM])
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 4500, 0x2A))
        self.assertEqual(app.checksum_value_var.get(), "0x12345678")
        self.assertEqual(app.checksum_bytes_var.get(), "78 56 34 12")
        self.assertEqual(
            app.checksum_status_var.get(),
            "Target checksum complete: 0x12345678 (timeout=4500 ms, index=42)")
        self.assertIn("Target checksum complete: 0x12345678",
                      app.log_text.get("1.0", "end"))

    def test_target_checksum_blank_defaults_and_validation(self):
        app = self.app
        app.checksum_timeout_var.set("")
        app.checksum_index_var.set("")
        app._target_checksum_read()
        self.wait_idle()
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 3000, 0))
        self.assertEqual(
            app.checksum_status_var.get(),
            "Target checksum complete: 0x12345678 (timeout=3000 ms, index=0)")

        app.checksum_timeout_var.set("0")
        app._target_checksum_read()
        self.wait_idle()
        self.assertEqual(self.device.last_checksum_request,
                         struct.pack("<II", 0, 0))

        cases = [
            ("120001", "0",
             "Target checksum timeout must be 0..120000 ms"),
            ("3000", "0x100000000",
             "Target checksum index must be 0..0xFFFFFFFF"),
            ("abc", "0", "Timeout must be an integer (0x prefix supported)"),
        ]
        app.checksum_timeout_var.set("3000")
        app.checksum_index_var.set("0")
        for timeout_text, index_text, expected in cases:
            with self.subTest(expected=expected):
                self.errors.clear()
                app.checksum_timeout_var.set(timeout_text)
                app.checksum_index_var.set(index_text)
                commands_before = len(self.device.commands)
                app._target_checksum_read()
                self.assertTrue(self.errors)
                self.assertIn(expected, self.errors[-1][1][1])
                self.assertFalse(app.busy)
                self.assertEqual(len(self.device.commands), commands_before)
        self.errors.clear()
        app.checksum_timeout_var.set("3000")
        app.checksum_index_var.set("0")

    def test_target_checksum_failure_and_gating(self):
        app = self.app
        self.device.checksum_status = 5
        app._target_checksum_read()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("Target checksum reading or calculation failed",
                      str(self.errors[-1][1]))
        self.assertEqual(app.checksum_status_var.get(),
                         "Target checksum read failed")
        self.assertEqual(app.checksum_value_var.get(), "-")
        self.errors.clear()
        self.device.checksum_status = 0

        app._set_busy(True)
        self.assertEqual(
            str(app.checksum_read_button.cget("state")), "disabled")
        app._set_busy(False)
        self.assertEqual(
            str(app.checksum_read_button.cget("state")), "normal")
        saved_client = app.client
        app.client = None
        app._update_conn_buttons()
        self.assertEqual(
            str(app.checksum_read_button.cget("state")), "disabled")
        app.client = saved_client
        app._update_conn_buttons()

    def test_extension_action_commands(self):
        app = self.app
        self.assertEqual(app.action_timeout_var.get(), "3000")
        self.assertEqual(app.action_index_var.get(), "0")
        self.assertEqual(app.action_mode_var.get(), "0")
        self.assertEqual(app.action_bus_var.get(), "0")
        self.assertEqual(app.action_scl_pulses_var.get(), "9")
        self.assertEqual(app.action_status_var.get(), "Not run yet")
        self.assertEqual(
            str(app.power_on_reset_button.cget("state")), "normal")
        self.assertEqual(
            str(app.enter_test_mode_button.cget("state")), "normal")
        self.assertEqual(str(app.bus_recover_button.cget("state")), "normal")
        self.assertIn(
            TARGET_ACTION_EXTENSION_NOTICE,
            [widget.cget("text")
             for widget in app._walk_widgets(app.main)
             if isinstance(widget, gui_module.ttk.Label)
             and not getattr(widget, "_i18n_skip", False)
             and str(widget.cget("text")) == app._t(
                 TARGET_ACTION_EXTENSION_NOTICE)],
        )

        app.action_timeout_var.set("4500")
        app.action_index_var.set("0x2A")
        app._power_on_reset()
        self.wait_idle()
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 4500, 0x2A))
        self.assertEqual(
            app.action_status_var.get(),
            "PowerOnReset complete: timeout=4500 ms, index=42")

        app.action_mode_var.set("5")
        app._enter_test_mode()
        self.wait_idle()
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 4500, 0x2A, 5))
        self.assertEqual(
            app.action_status_var.get(),
            "Enter test mode complete: mode=5, timeout=4500 ms, index=42")

        app.action_bus_var.set("2")
        app.action_scl_pulses_var.set("12")
        app._bus_recover()
        self.wait_idle()
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 4500, 0x2A, 2, 12))
        self.assertEqual(
            app.action_status_var.get(),
            "Bus recover complete: bus=2, scl-pulses=12, "
            "timeout=4500 ms, index=42")
        self.assertEqual(
            self.device.commands,
            [CMD_TARGET_POWER_ON_RESET, CMD_TARGET_ENTER_TEST_MODE,
             CMD_BUS_RECOVER])

    def test_extension_action_blank_defaults_and_validation(self):
        app = self.app
        for var in (app.action_timeout_var, app.action_index_var,
                    app.action_mode_var, app.action_bus_var,
                    app.action_scl_pulses_var):
            var.set("")
        app._power_on_reset()
        self.wait_idle()
        self.assertEqual(self.device.last_power_on_reset_request,
                         struct.pack("<II", 3000, 0))
        app._enter_test_mode()
        self.wait_idle()
        self.assertEqual(self.device.last_enter_test_mode_request,
                         struct.pack("<III", 3000, 0, 0))
        app._bus_recover()
        self.wait_idle()
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 3000, 0, 0, 9))

        app.action_timeout_var.set("0")
        app.action_index_var.set("0")
        app.action_mode_var.set("0")
        app.action_bus_var.set("0")
        app.action_scl_pulses_var.set("0")
        app._bus_recover()
        self.wait_idle()
        self.assertEqual(self.device.last_bus_recover_request,
                         struct.pack("<IIII", 0, 0, 0, 0))
        self.assertEqual(
            app.action_status_var.get(),
            "Bus recover complete: bus=0, scl-pulses=9, "
            "timeout=3000 ms, index=0")

        cases = [
            ("power_on_reset", {"action_timeout_var": "120001"},
             "Target action timeout must be 0..120000 ms"),
            ("power_on_reset", {"action_index_var": "0x100000000"},
             "Target action index must be 0..0xFFFFFFFF"),
            ("enter_test_mode", {"action_mode_var": "-1"},
             "Target action mode must be 0..0xFFFFFFFF"),
            ("bus_recover", {"action_bus_var": "-1"},
             "Target action bus must be 0..0xFFFFFFFF"),
            ("bus_recover", {"action_scl_pulses_var": "256"},
             "Target action SCL pulses must be 0..255"),
        ]
        for handler_name, overrides, expected in cases:
            with self.subTest(expected=expected):
                self.errors.clear()
                app.action_timeout_var.set("3000")
                app.action_index_var.set("0")
                app.action_mode_var.set("0")
                app.action_bus_var.set("0")
                app.action_scl_pulses_var.set("9")
                for attr, value in overrides.items():
                    getattr(app, attr).set(value)
                commands_before = len(self.device.commands)
                getattr(app, "_" + handler_name)()
                self.assertTrue(self.errors)
                self.assertIn(expected, self.errors[-1][1][1])
                self.assertFalse(app.busy)
                self.assertEqual(len(self.device.commands), commands_before)

        self.errors.clear()
        app.action_timeout_var.set("abc")
        app._power_on_reset()
        self.assertTrue(self.errors)
        self.assertIn("Timeout must be an integer (0x prefix supported)",
                      self.errors[-1][1][1])
        self.errors.clear()
        app.action_timeout_var.set("3000")

    def test_extension_action_failure_and_gating(self):
        app = self.app
        app.action_timeout_var.set("3000")
        app.action_index_var.set("0")
        app.action_mode_var.set("0")
        app.action_bus_var.set("0")
        app.action_scl_pulses_var.set("9")

        self.device.power_on_reset_status = 5
        app._power_on_reset()
        self.wait_idle(expect_errors=True)
        self.assertTrue(self.errors)
        self.assertIn("Target action execution failed",
                      str(self.errors[-1][1]))
        self.assertEqual(app.action_status_var.get(), "PowerOnReset failed")
        self.device.power_on_reset_status = 0
        self.errors.clear()

        self.device.enter_test_mode_status = 4
        app._enter_test_mode()
        self.wait_idle(expect_errors=True)
        self.assertIn("Target action command is not supported",
                      str(self.errors[-1][1]))
        self.assertEqual(app.action_status_var.get(), "Enter test mode failed")
        self.device.enter_test_mode_status = 0
        self.errors.clear()

        self.device.bus_recover_status = 2
        app._bus_recover()
        self.wait_idle(expect_errors=True)
        self.assertIn("Timed out", str(self.errors[-1][1]))
        self.assertEqual(app.action_status_var.get(), "Bus recover failed")
        self.device.bus_recover_status = 0
        self.errors.clear()

        app._set_busy(True)
        for button in (app.power_on_reset_button,
                       app.enter_test_mode_button, app.bus_recover_button):
            self.assertEqual(str(button.cget("state")), "disabled")
        app._set_busy(False)
        for button in (app.power_on_reset_button,
                       app.enter_test_mode_button, app.bus_recover_button):
            self.assertEqual(str(button.cget("state")), "normal")
        saved_client = app.client
        app.client = None
        app._update_conn_buttons()
        for button in (app.power_on_reset_button,
                       app.enter_test_mode_button, app.bus_recover_button):
            self.assertEqual(str(button.cget("state")), "disabled")
        app.client = saved_client
        app._update_conn_buttons()


if __name__ == "__main__":
    unittest.main(verbosity=2)
