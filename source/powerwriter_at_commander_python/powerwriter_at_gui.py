#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    powerwriter_at_gui.py
# @brief   Tkinter GUI for PowerWriter AT.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
PowerWriter AT Commander - graphical version.

Built with tkinter/ttk from the Python standard library and calls the C core
through ctypes. Long-running operations execute on worker threads and the UI
is refreshed through a queue, so the Tk main loop never blocks.

Before running:
    1. Build the shared library (build_windows.bat / build_linux.sh /
       build_macos.sh).
    2. python powerwriter_at_gui.py
"""

from __future__ import annotations

import queue
import secrets
import struct
import sys
import threading
import time
import traceback
from dataclasses import replace
from pathlib import Path
import tkinter as tk
from tkinter import filedialog, font as tkfont, messagebox, simpledialog, ttk
from tkinter import scrolledtext

from powerwriter_at import (
    ATError,
    BarcodeProgramType,
    BarcodeValueType,
    BroadcastDir,
    ClockType,
    EraseType,
    I2cFlag,
    OBUpdateType,
    OfflineState,
    OutputVext,
    PowerWriterAT,
    PowerWriterATError,
    ResetType,
    __version__,
)
from powerwriter_at.barcode_image import BarcodeImageError, decode_barcode_image
from powerwriter_at.constants import (
    BARCODE_PROGRAM_LABELS,
    BARCODE_VALUE_TYPE_LABELS,
    BROADCAST_DIR_LABELS,
    CLOCK_LABELS,
    ERASE_TYPE_LABELS,
    I2C_EXTENSION_NOTICE,
    TARGET_ACTION_EXTENSION_NOTICE,
    TARGET_CHECKSUM_EXTENSION_NOTICE,
    OB_UPDATE_LABELS,
    POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES,
    POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES,
    POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS,
    POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT,
    POWERWRITER_AT_TARGET_ACTION_INDEX_MAX,
    POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS,
    POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT,
    POWERWRITER_AT_BUS_RECOVER_BUS_I2C,
    POWERWRITER_AT_I2C_CLOCK_MAX_KHZ,
    POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS,
    POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH,
    POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ,
    POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS,
    POWERWRITER_AT_I2C_INDEX_DEFAULT,
    POWERWRITER_AT_I2C_INDEX_MAX,
    POWERWRITER_AT_I2C_PAGE_SIZE,
    POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES,
    POWERWRITER_AT_I2C_TIMEOUT_MAX_MS,
    POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS,
    POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT,
    POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX,
    POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS,
    RESET_TYPE_LABELS,
    VEXT_LABELS,
)
from powerwriter_at.demo import (
    DEFAULT_PROJECT,
    DEFAULT_PROJECT_NAME,
    DEFAULT_READ_RANGES,
    GUIDE_TEXT,
    INTRODUCTION,
    ReadRangeSettings,
    SampleWorkflowSettings,
    run_sample_workflow,
    wait_target_connected,
)
from powerwriter_at.hexfile import HexError, parse_intel_hex
from powerwriter_at.i18n import LANGUAGES, LANGUAGE_NAMES, Translator, save_language
from powerwriter_at.models import WriterConfig
from powerwriter_at.transport import list_serial_ports
from powerwriter_at.utils import hexdump, parse_aes_material, parse_hex_bytes
from powerwriter_at.workflow_settings import (
    load_workflow_settings,
    save_workflow_settings,
)

# Chinese labels <-> enumeration values
ERASE_BY_LABEL = {label: int(value) for value, label in ERASE_TYPE_LABELS.items()}
VEXT_BY_LABEL = {label: int(value) for value, label in VEXT_LABELS.items()}
CLOCK_BY_LABEL = {label: int(value) for value, label in CLOCK_LABELS.items()}
OB_BY_LABEL = {label: int(value) for value, label in OB_UPDATE_LABELS.items()}
RESET_BY_LABEL = {label: int(value) for value, label in RESET_TYPE_LABELS.items()}

LOG_TAGS = {
    "debug": ("debug", "#666666"),
    "info": ("info", "#1a1a1a"),
    "warn": ("warn", "#b06000"),
    "error": ("error", "#b00020"),
}
LOG_PREFIX = {"debug": "[Debug]", "info": "[Info]", "warn": "[Warn]", "error": "[Error]"}


class EncryptionDialog(tk.Toplevel):
    """Modal AES key/IV editor used when encryption is enabled."""

    def __init__(self, parent, translate, key_text="", iv_text=""):
        super().__init__(parent)
        self._t = translate
        self.result = None
        self.title(self._t("Encryption settings"))
        self.transient(parent)
        self.resizable(False, False)
        self.protocol("WM_DELETE_WINDOW", self._cancel)

        body = ttk.Frame(self, padding=12)
        body.pack(fill="both", expand=True)

        self.key_var = tk.StringVar(value=key_text)
        self.iv_var = tk.StringVar(value=iv_text)
        self.show_var = tk.BooleanVar(value=False)

        ttk.Label(body, text=self._t("AES128-CBC key (32 hex digits):"))\
            .grid(row=0, column=0, sticky="w", pady=(0, 4))
        self.key_entry = ttk.Entry(
            body, textvariable=self.key_var, width=48,
            font=("Consolas", 10), show="*")
        self.key_entry.grid(row=1, column=0, columnspan=2, sticky="we")

        ttk.Label(body, text=self._t("AES128-CBC IV (32 hex digits):"))\
            .grid(row=2, column=0, sticky="w", pady=(10, 4))
        self.iv_entry = ttk.Entry(
            body, textvariable=self.iv_var, width=48,
            font=("Consolas", 10), show="*")
        self.iv_entry.grid(row=3, column=0, columnspan=2, sticky="we")

        actions = ttk.Frame(body)
        actions.grid(row=4, column=0, columnspan=2, sticky="we", pady=(6, 0))
        ttk.Checkbutton(
            actions, text=self._t("Show"), variable=self.show_var,
            command=self._toggle_show).pack(side="left")
        ttk.Button(
            actions, text=self._t("Generate"),
            command=self._generate).pack(side="left", padx=(12, 0))

        ttk.Label(
            body,
            text=self._t("The key and IV must match the PowerWriter device settings."),
            style="Hint.TLabel", wraplength=420)\
            .grid(row=5, column=0, columnspan=2, sticky="w", pady=(10, 0))

        buttons = ttk.Frame(body)
        buttons.grid(row=6, column=0, columnspan=2, sticky="e", pady=(14, 0))
        ttk.Button(buttons, text=self._t("OK"), command=self._ok)\
            .pack(side="right")
        ttk.Button(buttons, text=self._t("Cancel"), command=self._cancel)\
            .pack(side="right", padx=(0, 8))

        self.bind("<Return>", lambda _event: self._ok())
        self.bind("<Escape>", lambda _event: self._cancel())
        self.update_idletasks()
        try:
            parent.update_idletasks()
            x = parent.winfo_rootx() + max(
                0, (parent.winfo_width() - self.winfo_reqwidth()) // 2)
            y = parent.winfo_rooty() + max(
                0, (parent.winfo_height() - self.winfo_reqheight()) // 2)
            self.geometry("+%d+%d" % (x, y))
        except tk.TclError:
            pass
        self.grab_set()
        self.key_entry.focus_set()
        self.wait_window(self)

    def _toggle_show(self):
        show = "" if self.show_var.get() else "*"
        self.key_entry.configure(show=show)
        self.iv_entry.configure(show=show)

    def _generate(self):
        self.key_var.set(secrets.token_hex(16).upper())
        self.iv_var.set(secrets.token_hex(16).upper())
        self.show_var.set(True)
        self._toggle_show()

    def _ok(self):
        try:
            key = parse_aes_material(self.key_var.get(), "AES key")
        except ValueError as exc:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Invalid AES key: %s", exc), parent=self)
            return
        try:
            iv = parse_aes_material(self.iv_var.get(), "AES IV")
        except ValueError as exc:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Invalid AES IV: %s", exc), parent=self)
            return
        self.result = (key.hex().upper(), iv.hex().upper())
        self.destroy()

    def _cancel(self):
        self.result = None
        self.destroy()


class BatchTestSettingsDialog(tk.Toplevel):
    """Modal editor for the safe/full sample workflow parameters."""

    def __init__(self, parent, translate, settings: SampleWorkflowSettings):
        super().__init__(parent)
        self._t = translate
        self.result = None
        self.title(self._t("Batch test settings"))
        self.transient(parent)
        self.resizable(True, True)
        screen_h = self.winfo_screenheight()
        dialog_h = min(760, max(480, screen_h - 160))
        self.geometry("820x%d" % dialog_h)
        self.minsize(720, 480)
        self.protocol("WM_DELETE_WINDOW", self._cancel)

        buttons = ttk.Frame(self, padding=(10, 0, 10, 10))
        buttons.pack(side="bottom", fill="x")
        ttk.Button(buttons, text=self._t("Restore defaults"),
                   command=self._restore_defaults).pack(side="left")
        ttk.Button(buttons, text=self._t("Save"), command=self._save)\
            .pack(side="right")
        ttk.Button(buttons, text=self._t("Cancel"), command=self._cancel)\
            .pack(side="right", padx=(0, 8))

        outer = ttk.Frame(self, padding=10)
        outer.pack(fill="both", expand=True)
        canvas = tk.Canvas(outer, borderwidth=0, highlightthickness=0)
        scroll = ttk.Scrollbar(outer, orient="vertical", command=canvas.yview)
        canvas.configure(yscrollcommand=scroll.set)
        canvas.pack(side="left", fill="both", expand=True)
        scroll.pack(side="right", fill="y")
        content = ttk.Frame(canvas)
        window = canvas.create_window((0, 0), window=content, anchor="nw")
        content.bind(
            "<Configure>",
            lambda _event: canvas.configure(scrollregion=canvas.bbox("all")))
        canvas.bind(
            "<Configure>",
            lambda event: canvas.itemconfigure(window, width=event.width))

        self._build_vars(settings)
        self._build_content(content)
        self._load_settings(settings)

        self.bind("<Escape>", lambda _event: self._cancel())
        self.update_idletasks()
        try:
            parent.update_idletasks()
            screen_w = self.winfo_screenwidth()
            width = 820
            height = dialog_h
            x = parent.winfo_rootx() + max(
                0, (parent.winfo_width() - width) // 2)
            y = parent.winfo_rooty() + max(
                0, (parent.winfo_height() - height) // 2)
            x = max(20, min(x, screen_w - width - 20))
            y = max(20, min(y, screen_h - height - 60))
            self.geometry("%dx%d+%d+%d" % (width, height, x, y))
        except tk.TclError:
            pass
        self.grab_set()
        self.wait_window(self)

    def _build_vars(self, settings):
        def text(value):
            return tk.StringVar(value=str(value))

        self.connect_timeout = text(settings.connect_timeout_s)
        self.reconnect_timeout = text(settings.reconnect_timeout_s)
        self.read_enabled = []
        self.read_address = []
        self.read_size = []
        for item in settings.read_ranges:
            self.read_enabled.append(tk.BooleanVar(value=item.enabled))
            self.read_address.append(text("0x%08X" % item.address))
            self.read_size.append(text(str(item.size)))

        self.reset_enabled = tk.BooleanVar(value=settings.reset_enabled)
        self.reset_type = tk.StringVar()
        self.reset_delay = text(settings.reset_delay_ms)
        self.vendor_ob_enabled = tk.BooleanVar(value=settings.write_vendor_ob_enabled)
        self.vendor_ob_timeout = text(settings.write_vendor_ob_timeout_ms)
        self.full_erase_enabled = tk.BooleanVar(value=settings.full_erase_enabled)
        self.full_erase_timeout = text(settings.full_erase_timeout_ms)
        self.sector_erase_enabled = tk.BooleanVar(value=settings.sector_erase_enabled)
        self.sector_erase_address = text("0x%08X" % settings.sector_erase_address)
        self.sector_erase_size = text("0x%X" % settings.sector_erase_size)
        self.sector_erase_timeout = text(settings.sector_erase_timeout_ms)
        self.write_enabled = tk.BooleanVar(value=settings.write_enabled)
        self.write_address = text("0x%08X" % settings.write_address)
        self.write_size = text("0x%X" % settings.write_size)
        self.read_ob_enabled = tk.BooleanVar(value=settings.read_ob_enabled)
        self.user_ob_enabled = tk.BooleanVar(value=settings.write_user_ob_enabled)
        self.user_ob_timeout = text(settings.write_user_ob_timeout_ms)
        self.broadcast_enabled = tk.BooleanVar(value=settings.broadcast_enabled)
        self.broadcast_data = text(settings.broadcast_data)
        self.broadcast_direction = tk.StringVar()
        self.broadcast_keep = tk.BooleanVar(value=settings.broadcast_keep_frame)
        self.broadcast_wait = tk.BooleanVar(value=settings.broadcast_wait_rsp)
        self.broadcast_timeout = text(settings.broadcast_timeout_ms)
        self.factory_sram_enabled = tk.BooleanVar(value=settings.factory_sram_enabled)
        self.factory_sram_timeout = text(settings.factory_sram_timeout_ms)
        self.factory_flash_enabled = tk.BooleanVar(value=settings.factory_flash_enabled)
        self.factory_flash_timeout = text(settings.factory_flash_timeout_ms)
        self.load_project_enabled = tk.BooleanVar(value=settings.load_project_enabled)
        self.offline_start_enabled = tk.BooleanVar(value=settings.offline_start_enabled)
        self.offline_timeout = text(settings.offline_timeout_s)
        self.switch_enabled = tk.BooleanVar(value=settings.switch_project_enabled)
        self.switch_reload = tk.BooleanVar(value=settings.switch_reload)

    def _build_content(self, content):
        content.columnconfigure(0, weight=1)
        row = 0

        general = ttk.LabelFrame(
            content, text=self._t("Connection"), padding=8)
        general.grid(row=row, column=0, sticky="ew", pady=(0, 8))
        ttk.Label(general, text=self._t("Connect timeout (s):"))\
            .grid(row=0, column=0, sticky="w")
        ttk.Entry(general, textvariable=self.connect_timeout, width=10)\
            .grid(row=0, column=1, sticky="w", padx=(4, 24))
        ttk.Label(general, text=self._t("Reconnect timeout (s):"))\
            .grid(row=0, column=2, sticky="w")
        ttk.Entry(general, textvariable=self.reconnect_timeout, width=10)\
            .grid(row=0, column=3, sticky="w", padx=(4, 0))
        row += 1

        safe = ttk.LabelFrame(
            content, text=self._t("Safe workflow reads"), padding=8)
        safe.grid(row=row, column=0, sticky="ew", pady=(0, 8))
        ttk.Label(safe, text=self._t("Address:"), style="Title.TLabel")\
            .grid(row=0, column=1, sticky="w", padx=(8, 8))
        ttk.Label(safe, text=self._t("Size:"), style="Title.TLabel")\
            .grid(row=0, column=2, sticky="w")
        for index in range(len(self.read_enabled)):
            base = index + 1
            check = ttk.Checkbutton(
                safe, text=self._t("Read range %d", base),
                variable=self.read_enabled[index])
            check.grid(row=base, column=0, sticky="w", pady=2)
            address = ttk.Entry(
                safe, textvariable=self.read_address[index], width=14)
            address.grid(row=base, column=1, padx=(8, 8), pady=2)
            size = ttk.Entry(
                safe, textvariable=self.read_size[index], width=12)
            size.grid(row=base, column=2, padx=(0, 8), pady=2)
            self._bind_enable(self.read_enabled[index], (address, size))
        row += 1

        full = ttk.LabelFrame(
            content, text=self._t("Full workflow steps"), padding=8)
        full.grid(row=row, column=0, sticky="ew", pady=(0, 8))
        full.columnconfigure(0, weight=1)
        step = 0

        frame = ttk.Frame(full)
        frame.grid(row=step, column=0, sticky="ew", pady=2)
        reset_check = ttk.Checkbutton(
            frame, text=self._t("Reset"), variable=self.reset_enabled)
        reset_check.pack(side="left", anchor="w")
        ttk.Label(frame, text=self._t("Reset type:"))\
            .pack(side="left", padx=(12, 4))
        self.reset_type_combo = ttk.Combobox(
            frame, textvariable=self.reset_type, state="readonly", width=32,
            values=[self._t(label) for label in RESET_TYPE_LABELS.values()])
        self.reset_type_combo.pack(side="left")
        ttk.Label(frame, text=self._t("Reset delay (ms):"))\
            .pack(side="left", padx=(12, 4))
        reset_delay = ttk.Entry(frame, textvariable=self.reset_delay, width=8)
        reset_delay.pack(side="left")
        self._bind_enable(
            self.reset_enabled, (self.reset_type_combo, reset_delay),
            combo=self.reset_type_combo)
        step += 1

        self.vendor_ob_timeout_entry = self._step_with_timeout(
            full, step, self._t("Write vendor default OB"),
            self.vendor_ob_enabled, self.vendor_ob_timeout)
        step += 1
        self.full_erase_timeout_entry = self._step_with_timeout(
            full, step, self._t("Chip erase"),
            self.full_erase_enabled, self.full_erase_timeout)
        step += 1

        frame = ttk.Frame(full)
        frame.grid(row=step, column=0, sticky="ew", pady=2)
        sector_check = ttk.Checkbutton(
            frame, text=self._t("Sector erase"),
            variable=self.sector_erase_enabled)
        sector_check.pack(side="left", anchor="w")
        ttk.Label(frame, text=self._t("Address:"))\
            .pack(side="left", padx=(12, 4))
        sector_addr = ttk.Entry(
            frame, textvariable=self.sector_erase_address, width=14)
        sector_addr.pack(side="left")
        ttk.Label(frame, text=self._t("Size:"))\
            .pack(side="left", padx=(8, 4))
        sector_size = ttk.Entry(
            frame, textvariable=self.sector_erase_size, width=10)
        sector_size.pack(side="left")
        ttk.Label(frame, text=self._t("Timeout (ms):"))\
            .pack(side="left", padx=(8, 4))
        sector_timeout = ttk.Entry(
            frame, textvariable=self.sector_erase_timeout, width=8)
        sector_timeout.pack(side="left")
        self._bind_enable(
            self.sector_erase_enabled, (sector_addr, sector_size, sector_timeout))
        step += 1

        frame = ttk.Frame(full)
        frame.grid(row=step, column=0, sticky="ew", pady=2)
        write_check = ttk.Checkbutton(
            frame, text=self._t("Write Target Memory"), variable=self.write_enabled)
        write_check.pack(side="left", anchor="w")
        ttk.Label(frame, text=self._t("Address:"))\
            .pack(side="left", padx=(12, 4))
        write_addr = ttk.Entry(frame, textvariable=self.write_address, width=14)
        write_addr.pack(side="left")
        ttk.Label(frame, text=self._t("Size:"))\
            .pack(side="left", padx=(8, 4))
        write_size = ttk.Entry(frame, textvariable=self.write_size, width=10)
        write_size.pack(side="left")
        self._bind_enable(self.write_enabled, (write_addr, write_size))
        step += 1

        ttk.Checkbutton(
            full, text=self._t("Read OB"), variable=self.read_ob_enabled)\
            .grid(row=step, column=0, sticky="w", pady=2)
        step += 1

        self.user_ob_timeout_entry = self._step_with_timeout(
            full, step, self._t("Write user OB"),
            self.user_ob_enabled, self.user_ob_timeout)
        step += 1

        frame = ttk.Frame(full)
        frame.grid(row=step, column=0, sticky="ew", pady=2)
        bcast_check = ttk.Checkbutton(
            frame, text=self._t("Broadcast"), variable=self.broadcast_enabled)
        bcast_check.pack(side="left", anchor="nw")
        details = ttk.Frame(frame)
        details.pack(side="left", fill="x", expand=True)
        ttk.Label(details, text=self._t("Broadcast data:"))\
            .grid(row=0, column=0, sticky="w", padx=(12, 4))
        bcast_data = ttk.Entry(
            details, textvariable=self.broadcast_data, width=36)
        bcast_data.grid(row=0, column=1, columnspan=4, sticky="we", pady=2)
        ttk.Label(details, text=self._t("Direction:"))\
            .grid(row=1, column=0, sticky="w", padx=(12, 4))
        self.broadcast_direction_combo = ttk.Combobox(
            details, textvariable=self.broadcast_direction, state="readonly",
            width=18,
            values=[self._t(label) for label in BROADCAST_DIR_LABELS.values()])
        self.broadcast_direction_combo.grid(row=1, column=1, sticky="w")
        bcast_keep = ttk.Checkbutton(
            details, text=self._t("Keep full AT frame"),
            variable=self.broadcast_keep)
        bcast_keep.grid(row=1, column=2, sticky="w", padx=(8, 0))
        bcast_wait = ttk.Checkbutton(
            details, text=self._t("Wait for response"), variable=self.broadcast_wait)
        bcast_wait.grid(row=1, column=3, sticky="w", padx=(8, 0))
        ttk.Label(details, text=self._t("Timeout (ms):"))\
            .grid(row=1, column=4, sticky="w", padx=(8, 4))
        bcast_timeout = ttk.Entry(
            details, textvariable=self.broadcast_timeout, width=8)
        bcast_timeout.grid(row=1, column=5, sticky="w")
        self._bind_enable(
            self.broadcast_enabled,
            (bcast_data, bcast_keep, bcast_wait, bcast_timeout),
            combo=self.broadcast_direction_combo)
        step += 1

        factory = ttk.LabelFrame(
            full, text=self._t("Factory Test"), padding=6)
        factory.grid(row=step, column=0, sticky="ew", pady=(6, 0))
        factory.columnconfigure(0, weight=1)
        self.factory_sram_timeout_entry = self._step_with_timeout(
            factory, 0, self._t("Run factory SRAM firmware"),
            self.factory_sram_enabled, self.factory_sram_timeout)
        self.factory_flash_timeout_entry = self._step_with_timeout(
            factory, 1, self._t("Run factory Flash firmware"),
            self.factory_flash_enabled, self.factory_flash_timeout)
        row += 1

        offline = ttk.LabelFrame(
            content, text=self._t("Offline Programming"), padding=8)
        offline.grid(row=row, column=0, sticky="ew")
        offline.columnconfigure(0, weight=1)
        ttk.Checkbutton(
            offline, text=self._t("Load project"),
            variable=self.load_project_enabled)\
            .grid(row=0, column=0, sticky="w", pady=2)
        ttk.Label(
            offline,
            text=self._t(
                "Uses the current Offline Programming project (file, name, password, encoding)."),
            style="Hint.TLabel")\
            .grid(row=1, column=0, sticky="w", padx=(24, 0))
        frame = ttk.Frame(offline)
        frame.grid(row=2, column=0, sticky="ew", pady=2)
        start_check = ttk.Checkbutton(
            frame, text=self._t("Start offline write"),
            variable=self.offline_start_enabled)
        start_check.pack(side="left")
        ttk.Label(frame, text=self._t("Offline timeout (s):"))\
            .pack(side="left", padx=(12, 4))
        offline_timeout = ttk.Entry(
            frame, textvariable=self.offline_timeout, width=10)
        offline_timeout.pack(side="left")
        self._bind_enable(self.offline_start_enabled, (offline_timeout,))
        frame = ttk.Frame(offline)
        frame.grid(row=3, column=0, sticky="ew", pady=2)
        switch_check = ttk.Checkbutton(
            frame, text=self._t("Switch Project (PWX1)"),
            variable=self.switch_enabled)
        switch_check.pack(side="left")
        reload_check = ttk.Checkbutton(
            frame, text=self._t("Reload"), variable=self.switch_reload)
        reload_check.pack(side="left", padx=(12, 0))
        self._bind_enable(self.switch_enabled, (reload_check,))

    def _step_with_timeout(self, parent, row, text, enabled, timeout_var):
        frame = ttk.Frame(parent)
        frame.grid(row=row, column=0, sticky="ew", pady=2)
        ttk.Checkbutton(frame, text=text, variable=enabled).pack(side="left")
        ttk.Label(frame, text=self._t("Timeout (ms):"))\
            .pack(side="left", padx=(12, 4))
        entry = ttk.Entry(frame, textvariable=timeout_var, width=10)
        entry.pack(side="left")
        self._bind_enable(enabled, (entry,))
        return entry

    def _bind_enable(self, variable, widgets, combo=None):
        def update(*_args):
            state = "normal" if variable.get() else "disabled"
            for widget in widgets:
                try:
                    widget.configure(state=state)
                except tk.TclError:
                    pass
            if combo is not None:
                try:
                    combo.configure(state="readonly" if variable.get() else "disabled")
                except tk.TclError:
                    pass
        variable.trace_add("write", update)
        update()

    def _load_settings(self, settings: SampleWorkflowSettings):
        if not 0 <= settings.reset_type <= 7:
            settings = replace(settings, reset_type=int(ResetType.HW_CORE_RESET))
        self.connect_timeout.set(str(settings.connect_timeout_s))
        self.reconnect_timeout.set(str(settings.reconnect_timeout_s))
        for index, item in enumerate(settings.read_ranges):
            self.read_enabled[index].set(item.enabled)
            self.read_address[index].set("0x%08X" % item.address)
            self.read_size[index].set(str(item.size))
        self.reset_enabled.set(settings.reset_enabled)
        self.reset_type.set(self._t(RESET_TYPE_LABELS[ResetType(settings.reset_type)]))
        self.reset_delay.set(str(settings.reset_delay_ms))
        self.vendor_ob_enabled.set(settings.write_vendor_ob_enabled)
        self.vendor_ob_timeout.set(str(settings.write_vendor_ob_timeout_ms))
        self.full_erase_enabled.set(settings.full_erase_enabled)
        self.full_erase_timeout.set(str(settings.full_erase_timeout_ms))
        self.sector_erase_enabled.set(settings.sector_erase_enabled)
        self.sector_erase_address.set("0x%08X" % settings.sector_erase_address)
        self.sector_erase_size.set("0x%X" % settings.sector_erase_size)
        self.sector_erase_timeout.set(str(settings.sector_erase_timeout_ms))
        self.write_enabled.set(settings.write_enabled)
        self.write_address.set("0x%08X" % settings.write_address)
        self.write_size.set("0x%X" % settings.write_size)
        self.read_ob_enabled.set(settings.read_ob_enabled)
        self.user_ob_enabled.set(settings.write_user_ob_enabled)
        self.user_ob_timeout.set(str(settings.write_user_ob_timeout_ms))
        self.broadcast_enabled.set(settings.broadcast_enabled)
        self.broadcast_data.set(settings.broadcast_data)
        direction = BroadcastDir(settings.broadcast_direction) \
            if settings.broadcast_direction in (0, 1) else BroadcastDir.CDC2UART
        self.broadcast_direction.set(self._t(BROADCAST_DIR_LABELS[direction]))
        self.broadcast_keep.set(settings.broadcast_keep_frame)
        self.broadcast_wait.set(settings.broadcast_wait_rsp)
        self.broadcast_timeout.set(str(settings.broadcast_timeout_ms))
        self.factory_sram_enabled.set(settings.factory_sram_enabled)
        self.factory_sram_timeout.set(str(settings.factory_sram_timeout_ms))
        self.factory_flash_enabled.set(settings.factory_flash_enabled)
        self.factory_flash_timeout.set(str(settings.factory_flash_timeout_ms))
        self.load_project_enabled.set(settings.load_project_enabled)
        self.offline_start_enabled.set(settings.offline_start_enabled)
        self.offline_timeout.set(str(settings.offline_timeout_s))
        self.switch_enabled.set(settings.switch_project_enabled)
        self.switch_reload.set(settings.switch_reload)

    def _restore_defaults(self):
        self._load_settings(SampleWorkflowSettings())

    def _read_int(self, var, label):
        text = var.get().strip()
        try:
            return int(text, 0)
        except ValueError:
            raise ValueError(
                self._t("%s must be an integer (0x prefix supported)", label))

    def _read_float(self, var, label):
        text = var.get().strip()
        try:
            return float(text)
        except ValueError:
            raise ValueError(
                self._t("%s must be a number", label))

    def _save(self):
        try:
            reset_label = self.reset_type.get()
            reset_value = next(
                (int(value) for value, label in RESET_TYPE_LABELS.items()
                 if self._t(label) == reset_label), None)
            if reset_value is None:
                raise ValueError(self._t("Invalid parameter"))
            direction_label = self.broadcast_direction.get()
            direction_value = next(
                (int(value) for value, label in BROADCAST_DIR_LABELS.items()
                 if self._t(label) == direction_label), None)
            if direction_value is None:
                raise ValueError(self._t("Invalid parameter"))
            ranges = []
            for index in range(len(self.read_enabled)):
                ranges.append(ReadRangeSettings(
                    enabled=self.read_enabled[index].get(),
                    label=DEFAULT_READ_RANGES[index].label,
                    address=self._read_int(
                        self.read_address[index],
                        self._t("Read range %d", index + 1)),
                    size=self._read_int(
                        self.read_size[index],
                        self._t("Read range %d", index + 1)),
                ))
            settings = SampleWorkflowSettings(
                connect_timeout_s=self._read_float(
                    self.connect_timeout, self._t("Connect timeout (s):")),
                reconnect_timeout_s=self._read_float(
                    self.reconnect_timeout, self._t("Reconnect timeout (s):")),
                read_ranges=ranges,
                reset_enabled=self.reset_enabled.get(),
                reset_type=reset_value,
                reset_delay_ms=self._read_int(
                    self.reset_delay, self._t("Reset delay (ms):")),
                write_vendor_ob_enabled=self.vendor_ob_enabled.get(),
                write_vendor_ob_timeout_ms=self._read_int(
                    self.vendor_ob_timeout, self._t("Timeout (ms):")),
                full_erase_enabled=self.full_erase_enabled.get(),
                full_erase_timeout_ms=self._read_int(
                    self.full_erase_timeout, self._t("Timeout (ms):")),
                sector_erase_enabled=self.sector_erase_enabled.get(),
                sector_erase_address=self._read_int(
                    self.sector_erase_address, self._t("Address:")),
                sector_erase_size=self._read_int(
                    self.sector_erase_size, self._t("Size:")),
                sector_erase_timeout_ms=self._read_int(
                    self.sector_erase_timeout, self._t("Timeout (ms):")),
                write_enabled=self.write_enabled.get(),
                write_address=self._read_int(
                    self.write_address, self._t("Address:")),
                write_size=self._read_int(self.write_size, self._t("Size:")),
                read_ob_enabled=self.read_ob_enabled.get(),
                write_user_ob_enabled=self.user_ob_enabled.get(),
                write_user_ob_timeout_ms=self._read_int(
                    self.user_ob_timeout, self._t("Timeout (ms):")),
                broadcast_enabled=self.broadcast_enabled.get(),
                broadcast_data=self.broadcast_data.get(),
                broadcast_direction=direction_value,
                broadcast_keep_frame=self.broadcast_keep.get(),
                broadcast_wait_rsp=self.broadcast_wait.get(),
                broadcast_timeout_ms=self._read_int(
                    self.broadcast_timeout, self._t("Timeout (ms):")),
                factory_sram_enabled=self.factory_sram_enabled.get(),
                factory_sram_timeout_ms=self._read_int(
                    self.factory_sram_timeout, self._t("Timeout (ms):")),
                factory_flash_enabled=self.factory_flash_enabled.get(),
                factory_flash_timeout_ms=self._read_int(
                    self.factory_flash_timeout, self._t("Timeout (ms):")),
                load_project_enabled=self.load_project_enabled.get(),
                offline_start_enabled=self.offline_start_enabled.get(),
                offline_timeout_s=self._read_int(
                    self.offline_timeout, self._t("Offline timeout (s):")),
                switch_project_enabled=self.switch_enabled.get(),
                switch_reload=self.switch_reload.get(),
            )
            settings.validate()
        except ValueError as exc:
            messagebox.showerror(
                self._t("Invalid parameter"), str(exc), parent=self)
            return
        if not save_workflow_settings(settings):
            messagebox.showerror(
                self._t("File error"),
                self._t("Could not save settings"), parent=self)
            return
        self.result = settings
        self.destroy()

    def _cancel(self):
        self.result = None
        self.destroy()


class PowerWriterGui:
    def __init__(self, root: tk.Tk, language: str | None = None,
                 maximized: bool = True) -> None:
        self.root = root
        self.translator = Translator(language)
        self.language_code = self.translator.language
        self._save_settings = language is None
        self.language_var = tk.StringVar(
            value=LANGUAGE_NAMES.get(self.language_code, "English"))
        self.client: PowerWriterAT | None = None
        self.busy = False
        self.queue: "queue.Queue" = queue.Queue()
        self.offline_stop = threading.Event()
        self.demo_stop = threading.Event()
        self.workflow_settings = load_workflow_settings()
        self._last_read: tuple[int, bytes] | None = None
        self._last_i2c_read: bytes | None = None
        self._port_map: dict[str, str] = {}
        self._tab_sources: dict[str, str] = {}
        self._i18n_combos = []
        self._conn_template = "Not connected"
        self._conn_args: tuple = ()
        self._conn_ok = False
        self._conn_busy = False
        self._target_connected: bool | None = None
        self._target_state = "unknown"
        self._target_error = ""
        self._limit_enable_value = False
        self._proj_active_state: bool | None = None

        root.title(self._t("PowerWriter AT Commander (Python) v%s") % __version__)
        root.geometry("1440x900")
        root.minsize(1200, 760)
        style = ttk.Style(root)
        for theme in ("vista", "clam"):
            if theme in style.theme_names():
                style.theme_use(theme)
                break
        style.configure("Hint.TLabel", foreground="#666666")
        style.configure("Ok.TLabel", foreground="#0a7d28")
        style.configure("Bad.TLabel", foreground="#b00020")
        style.configure("Title.TLabel", font=("Segoe UI", 10, "bold"))

        self._build_vars()
        self._build_ui()
        self.write_file_var.trace_add("write", self._on_write_file_changed)
        self._on_write_file_changed()
        self._apply_language(initial=True)
        self._refresh_ports()
        self._update_conn_buttons()
        if maximized:
            self._maximize_window()
        self._poll_after_id = self.root.after(80, self._poll_queue)
        self.root.protocol("WM_DELETE_WINDOW", self._on_close)

    # ==================================================================
    # Localization
    # ==================================================================
    def _t(self, text: str, *args) -> str:
        return self.translator.tr(text, *args)

    def _maximize_window(self) -> None:
        try:
            self.root.update_idletasks()
            if sys.platform == "darwin":
                self.root.state("zoomed")
            elif sys.platform.startswith("win"):
                self.root.state("zoomed")
            else:
                self.root.attributes("-zoomed", True)
        except tk.TclError:
            self.root.geometry("1440x900")

    def _fit_buttons(self) -> None:
        """Size buttons to their translated text and equalize siblings."""
        font = tkfont.nametofont("TkDefaultFont")
        try:
            style_font = ttk.Style(self.root).lookup("TButton", "font")
            if style_font:
                font = tkfont.Font(font=style_font)
        except Exception:
            pass
        zero = max(1, font.measure("0"))
        groups = {}
        for widget in self._walk_widgets(self.main):
            if not isinstance(widget, ttk.Button):
                continue
            try:
                text = widget.cget("text")
            except tk.TclError:
                continue
            if not text:
                continue
            needed = (font.measure(text) + zero - 1) // zero + 2
            groups.setdefault(widget.master, []).append((widget, needed))
        for items in groups.values():
            width = max(needed for _widget, needed in items)
            for widget, _needed in items:
                try:
                    widget.configure(width=width)
                except tk.TclError:
                    pass

    def _walk_widgets(self, parent):
        for child in parent.winfo_children():
            yield child
            yield from self._walk_widgets(child)

    def _localize_static_widgets(self) -> None:
        for widget in [self.main, *self._walk_widgets(self.main)]:
            if getattr(widget, "_i18n_skip", False):
                continue
            try:
                if widget.cget("textvariable"):
                    continue
            except tk.TclError:
                pass
            try:
                text = widget.cget("text")
            except tk.TclError:
                continue
            if not text:
                continue
            source = getattr(widget, "_i18n_source", None)
            if source is None:
                source = text
                widget._i18n_source = source
            try:
                widget.configure(text=self._t(source))
            except tk.TclError:
                pass

        notebooks = [self.notebook]
        extension_notebook = getattr(self, "extension_notebook", None)
        if extension_notebook is not None:
            notebooks.append(extension_notebook)
        for notebook in notebooks:
            for tab_id in notebook.tabs():
                source = self._tab_sources.get(tab_id)
                if source is None:
                    source = notebook.tab(tab_id, "text")
                    self._tab_sources[tab_id] = source
                notebook.tab(tab_id, text=self._t(source))

        for combo, sources in self._i18n_combos:
            self._localize_combo(combo, sources)
        self._fit_buttons()

    def _localize_combo(self, combo: ttk.Combobox, sources) -> None:
        old_values = list(combo["values"])
        index = combo.current()
        if index < 0:
            value = combo.get()
            try:
                index = old_values.index(value)
            except ValueError:
                index = -1
        combo["values"] = [self._t(item) for item in sources]
        if index >= 0:
            combo.current(index)

    def _apply_language(self, initial: bool = False) -> None:
        self._localize_static_widgets()
        self.root.title(self._t("PowerWriter AT Commander (Python) v%s") % __version__)
        self.status_var.set(
            self._t("Working...") if self.busy else self._t("Ready"))
        self._render_conn_status()
        self._render_target_status()
        self._render_limit_enable()
        self._render_project_state()
        if hasattr(self, "i2c_write_hex_text"):
            self._update_i2c_write_data_info(reset_page=False)
        if hasattr(self, "checksum_status_var"):
            self._render_checksum_status()
        if hasattr(self, "action_status_var"):
            self._render_action_status()
        if self.client is not None:
            self.info_vars["encrypt"].set(
                self._t("Enabled") if self.client.encrypt else self._t("Disabled"))
        if self._last_read is None:
            self.read_info_var.set(self._t("Not read yet"))
        if initial:
            self.demo_status_var.set(self._t("Not running"))
            self.offline_status_var.set(self._t("Not started"))
        if not initial:
            self._append_log(
                "info",
                self._t("UI language changed to %s.", LANGUAGE_NAMES[self.language_code]))

    def _on_language_change(self, _event=None) -> None:
        if self.busy:
            messagebox.showinfo(
                self._t("Please wait"),
                self._t("An operation is in progress; cannot change language right now"))
            self.language_var.set(LANGUAGE_NAMES[self.language_code])
            return
        selected = self.language_var.get()
        code = next((item for item, name in LANGUAGES if name == selected), None)
        if code is None or code == self.language_code:
            return
        self.language_code = code
        self.translator.set_language(code)
        if self._save_settings:
            save_language(code)
        self._apply_language()

    def _render_conn_status(self) -> None:
        self.conn_status_var.set(
            self._t(self._conn_template, *self._conn_args))
        self.conn_status_label.configure(
            style="Ok.TLabel" if self._conn_ok
            else ("Hint.TLabel" if self._conn_busy else "Bad.TLabel"))

    def _render_target_status(self) -> None:
        if self._target_connected is None:
            if self._target_state == "sent":
                self.target_status_var.set(self._t("Connect command sent"))
                self.target_status_label.configure(style="Hint.TLabel")
            else:
                self.target_status_var.set(self._t("Unknown"))
                self.target_status_label.configure(style="Bad.TLabel")
            return
        if self._target_connected:
            self.target_status_var.set(self._t("Connected"))
            self.target_status_label.configure(style="Ok.TLabel")
        else:
            text = self._t("Not connected")
            if self._target_error:
                text += " (%s)" % self._t(self._target_error)
            self.target_status_var.set(text)
            self.target_status_label.configure(style="Bad.TLabel")

    def _render_limit_enable(self) -> None:
        self.cfg_limit_enable.set(
            self._t("On") if self._limit_enable_value else self._t("Off"))

    def _render_project_state(self) -> None:
        if self._proj_active_state is None:
            return
        self.proj_active_var.set(
            self._t("Valid") if self._proj_active_state else self._t("Invalid"))

    # ==================================================================
    # Variables and UI construction
    # ==================================================================
    def _build_vars(self) -> None:
        self.port_var = tk.StringVar()
        self.baud_var = tk.StringVar(value="9600")
        self.encrypt_var = tk.BooleanVar(value=False)
        self.encrypt_key_hex = ""
        self.encrypt_iv_hex = ""
        self.pw_only_var = tk.BooleanVar(value=True)
        self.conn_status_var = tk.StringVar(value="Not connected")

        self.info_vars = {
            "oem": tk.StringVar(value="-"),
            "sn": tk.StringVar(value="-"),
            "hw": tk.StringVar(value="-"),
            "boot": tk.StringVar(value="-"),
            "iface": tk.StringVar(value="-"),
            "lib": tk.StringVar(value="-"),
            "encrypt": tk.StringVar(value="-"),
        }

        self.cfg_vendor = tk.StringVar()
        self.cfg_series = tk.StringVar()
        self.cfg_model = tk.StringVar()
        self.cfg_erase = tk.StringVar()
        self.cfg_vext = tk.StringVar()
        self.cfg_clock = tk.StringVar()
        self.cfg_ob = tk.StringVar()
        self.cfg_buzzer = tk.IntVar()
        self.cfg_limit_enable = tk.StringVar()
        self.cfg_limit_number = tk.StringVar()
        self.cfg_auto = tk.IntVar()
        self.cfg_in_debounce = tk.StringVar(value="0")
        self.cfg_out_debounce = tk.StringVar(value="0")
        self.cfg_disable_power = tk.IntVar()
        self.cfg_run_ap = tk.IntVar()
        self.cfg_power_on = tk.StringVar(value="0")
        self.cfg_power_off = tk.StringVar(value="0")
        self.cfg_reset_pin = tk.StringVar(
            value=list(RESET_TYPE_LABELS.values())[0])

        self.target_status_var = tk.StringVar(value="Unknown")
        self.target_id_var = tk.StringVar(value="-")
        self.read_addr_var = tk.StringVar(value="0x08000000")
        self.read_size_var = tk.StringVar(value="256")
        self.read_info_var = tk.StringVar(value="Not read yet")
        self.write_addr_var = tk.StringVar(value="0x08000000")
        self.write_file_var = tk.StringVar()
        self.write_verify_var = tk.BooleanVar(value=True)
        self.write_prepare_var = tk.BooleanVar(value=True)
        self.write_status_var = tk.StringVar(value="")
        self.new_baud_var = tk.StringVar(value="115200")
        self.demo_status_var = tk.StringVar(value="Not running")
        self.erase_addr_var = tk.StringVar(value="0x08000000")
        self.erase_size_var = tk.StringVar(value="0x1000")
        self.reset_type_var = tk.StringVar(value=list(RESET_TYPE_LABELS.values())[3])

        self.proj_active_var = tk.StringVar(value="-")
        self.proj_size_var = tk.StringVar(value="-")
        self.proj_crc_var = tk.StringVar(value="-")
        self.proj_detail_var = tk.StringVar(value="-")
        self.proj_name_var = tk.StringVar()
        self.proj_password_var = tk.StringVar()
        self.proj_encoding_var = tk.StringVar(value="auto")
        self.proj_file_var = tk.StringVar()
        self.project_status_var = tk.StringVar(value="")
        self.offline_status_var = tk.StringVar(value="Not started")
        self.switch_name_var = tk.StringVar()
        self.switch_password_var = tk.StringVar()
        self.switch_reload_var = tk.BooleanVar(value=False)

        self.barcode_value_var = tk.StringVar()
        self.barcode_type_var = tk.StringVar(
            value=BARCODE_VALUE_TYPE_LABELS[BarcodeValueType.STRING_LITTLE])
        self.barcode_program_var = tk.StringVar(
            value=BARCODE_PROGRAM_LABELS[BarcodeProgramType.WITH_OFFLINE])
        self.barcode_address_var = tk.StringVar(value="0x08001000")
        self.barcode_align_var = tk.BooleanVar(value=False)
        self.barcode_align_to_var = tk.StringVar(value="4")
        self.barcode_padding_var = tk.StringVar(value="0xFF")
        self._barcode_preview_ref = None

        self.broadcast_dir_var = tk.StringVar(value=list(BROADCAST_DIR_LABELS.values())[0])
        self.broadcast_hex_var = tk.BooleanVar(value=False)
        self.broadcast_keep_var = tk.BooleanVar(value=False)
        self.broadcast_wait_var = tk.BooleanVar(value=False)

        # I2C pass-through extension (chip-specific)
        self.i2c_slave_var = tk.StringVar(value="0x49")
        self.i2c_ten_bit_var = tk.BooleanVar(value=False)
        self.i2c_access_address_var = tk.StringVar(
            value="0x%02X" % POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS)
        self.i2c_access_address_length_var = tk.StringVar(
            value=str(POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH))
        self.i2c_clock_var = tk.StringVar(
            value=str(POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ))
        self.i2c_timeout_var = tk.StringVar(
            value=str(POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS))
        self.i2c_index_var = tk.StringVar(
            value=str(POWERWRITER_AT_I2C_INDEX_DEFAULT))
        self.i2c_repeated_start_var = tk.BooleanVar(value=True)
        self.i2c_write_length_var = tk.StringVar(value="")
        self.i2c_write_data_info_var = tk.StringVar(value="")
        self.i2c_write_status_var = tk.StringVar(value="")
        self.i2c_read_length_var = tk.StringVar(value="1")
        self.i2c_read_info_var = tk.StringVar(value="")
        self._i2c_loaded_data = None
        self._i2c_updating_input = False
        self._i2c_buffer_data = b""
        self._i2c_page_index = 0
        self._i2c_page_count_pages = 1
        self._i2c_page_syncing = False
        self.i2c_page_var = tk.DoubleVar(value=0)
        self.i2c_page_label_var = tk.StringVar(value="Page 1 / 1")

        # Target checksum extension (chip-specific)
        self.checksum_timeout_var = tk.StringVar(
            value=str(POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS))
        self.checksum_index_var = tk.StringVar(
            value=str(POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT))
        self.checksum_value_var = tk.StringVar(value="-")
        self.checksum_bytes_var = tk.StringVar(value="-")
        self.checksum_status_var = tk.StringVar(value="Not read yet")
        self._target_checksum_value: int | None = None
        self._checksum_status_template = "Not read yet"
        self._checksum_status_args: tuple = ()

        # Target action extension (chip-specific)
        self.action_timeout_var = tk.StringVar(
            value=str(POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS))
        self.action_index_var = tk.StringVar(
            value=str(POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT))
        self.action_mode_var = tk.StringVar(
            value=str(POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT))
        self.action_bus_var = tk.StringVar(
            value=str(POWERWRITER_AT_BUS_RECOVER_BUS_I2C))
        self.action_scl_pulses_var = tk.StringVar(
            value=str(POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES))
        self.action_status_var = tk.StringVar(value="Not run yet")
        self._action_status_template = "Not run yet"
        self._action_status_args: tuple = ()

        self.show_frames_var = tk.BooleanVar(value=False)
        self.status_var = tk.StringVar(value="Ready")

    def _build_ui(self) -> None:
        self.main = ttk.Frame(self.root, padding=8)
        self.main.pack(fill="both", expand=True)
        main = self.main

        # ---------------- Connection bar ----------------
        conn = ttk.LabelFrame(main, text="Connection", padding=8)
        conn.pack(fill="x")

        ttk.Label(conn, text="Serial port:").grid(row=0, column=0, sticky="w")
        self.port_combo = ttk.Combobox(conn, textvariable=self.port_var, width=30)
        self.port_combo.grid(row=0, column=1, padx=(4, 4))
        self.refresh_btn = ttk.Button(conn, text="Refresh", width=6, command=self._refresh_ports)
        self.refresh_btn.grid(row=0, column=2, padx=(0, 12))

        ttk.Label(conn, text="Baud rate:").grid(row=0, column=3, sticky="w")
        self.baud_combo = ttk.Combobox(
            conn, textvariable=self.baud_var, width=10,
            values=["9600", "19200", "38400", "57600", "115200",
                    "230400", "460800", "921600"],
        )
        self.baud_combo.grid(row=0, column=4, padx=(4, 12))

        self.encrypt_chk = ttk.Checkbutton(
            conn, text="AES128-CBC encryption", variable=self.encrypt_var,
            command=self._on_encrypt_toggle)
        self.encrypt_chk.grid(row=0, column=5, padx=(0, 12))

        self.connect_btn = ttk.Button(conn, text="Connect", width=8, command=self._on_connect)
        self.connect_btn.grid(row=0, column=6, padx=(0, 6))
        self.disconnect_btn = ttk.Button(conn, text="Disconnect", width=12,
                                         command=self._on_disconnect)
        self.disconnect_btn.grid(row=0, column=7)

        self.pw_only_chk = ttk.Checkbutton(
            conn, text="PowerWriter only", variable=self.pw_only_var,
            command=self._refresh_ports)
        self.pw_only_chk.grid(row=0, column=8, padx=(12, 0))

        ttk.Label(conn, text="Language:").grid(
            row=0, column=9, sticky="w", padx=(12, 0))
        self.language_combo = ttk.Combobox(
            conn, textvariable=self.language_var,
            values=[name for _code, name in LANGUAGES],
            state="readonly", width=20, height=min(24, len(LANGUAGES)))
        self.language_combo.grid(
            row=0, column=10, sticky="w", padx=(4, 0))
        self.language_combo.bind("<<ComboboxSelected>>", self._on_language_change)
        conn.columnconfigure(11, weight=1)

        self.conn_status_label = ttk.Label(conn, textvariable=self.conn_status_var,
                                           style="Bad.TLabel")
        self.conn_status_label.grid(row=1, column=0, columnspan=11, sticky="w", pady=(8, 0))
        ttk.Label(conn, text="Note: enable AT mode in the PowerWriter device preferences first;"
                             " AES encryption must match the device settings.",
                  style="Hint.TLabel").grid(row=2, column=0, columnspan=11,
                                            sticky="w", pady=(2, 0))

        # ---------------- Feature tabs ----------------
        self.notebook = ttk.Notebook(main)
        self.notebook.pack(fill="both", expand=True, pady=(8, 4))

        self._build_info_tab()
        self._build_config_tab()
        self._build_target_tab()
        self._build_project_tab()
        self._build_broadcast_tab()
        self._build_extensions_tab()
        self._build_demo_tab()

        self._i18n_combos = [
            (self.cfg_erase_combo, list(ERASE_TYPE_LABELS.values())),
            (self.cfg_vext_combo, list(VEXT_LABELS.values())),
            (self.cfg_clock_combo, list(CLOCK_LABELS.values())),
            (self.cfg_ob_combo, list(OB_UPDATE_LABELS.values())),
            (self.cfg_reset_pin_combo, list(RESET_TYPE_LABELS.values())),
            (self.reset_combo, list(RESET_TYPE_LABELS.values())),
            (self.barcode_type_combo, list(BARCODE_VALUE_TYPE_LABELS.values())),
            (self.barcode_program_combo, list(BARCODE_PROGRAM_LABELS.values())),
            (self.broadcast_dir_combo, list(BROADCAST_DIR_LABELS.values())),
        ]

        # ---------------- Log pane ----------------
        log_frame = ttk.LabelFrame(main, text="Log", padding=4)
        log_frame.pack(fill="x", pady=(0, 4))

        toolbar = ttk.Frame(log_frame)
        toolbar.pack(fill="x", pady=(0, 4))
        ttk.Checkbutton(toolbar, text="Show communication frames", variable=self.show_frames_var)\
            .pack(side="left")
        ttk.Button(toolbar, text="Clear", command=self._clear_log).pack(side="right", padx=(4, 0))
        ttk.Button(toolbar, text="Save log...", command=self._save_log).pack(side="right")

        self.log_text = scrolledtext.ScrolledText(
            log_frame, height=9, wrap="none", font=("Consolas", 9), state="disabled"
        )
        self.log_text.pack(fill="both", expand=True)
        for level, (tag, color) in LOG_TAGS.items():
            self.log_text.tag_configure(tag, foreground=color)

        status_bar = ttk.Label(main, textvariable=self.status_var, relief="sunken",
                               anchor="w", padding=(4, 2))
        status_bar.pack(fill="x")

    # ------------------------------------------------------------------
    def _build_info_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=12)
        self.notebook.add(tab, text="Device Info")

        frame = ttk.LabelFrame(tab, text="PowerWriter", padding=12)
        frame.grid(row=0, column=0, sticky="nsew")
        tab.columnconfigure(0, weight=1)

        fields = [
            ("Model", "oem"), ("Serial number SN", "sn"), ("Hardware version", "hw"),
            ("Bootloader", "boot"), ("Interface firmware", "iface"),
        ]
        for row, (label, key) in enumerate(fields):
            ttk.Label(frame, text=label + ":").grid(row=row, column=0, sticky="w", pady=3)
            ttk.Label(frame, textvariable=self.info_vars[key],
                      style="Title.TLabel").grid(row=row, column=1, sticky="w", padx=(12, 0))

        ttk.Separator(frame).grid(row=len(fields), column=0, columnspan=2,
                                  sticky="ew", pady=10)
        ttk.Label(frame, text="Bound library:").grid(row=len(fields) + 1, column=0, sticky="nw")
        ttk.Label(frame, textvariable=self.info_vars["lib"], wraplength=760)\
            .grid(row=len(fields) + 1, column=1, sticky="w", padx=(12, 0))
        ttk.Label(frame, text="AT encryption:").grid(row=len(fields) + 2, column=0,
                                               sticky="w", pady=3)
        ttk.Label(frame, textvariable=self.info_vars["encrypt"])\
            .grid(row=len(fields) + 2, column=1, sticky="w", padx=(12, 0))

        ttk.Button(frame, text="Refresh info", command=self._read_info)\
            .grid(row=len(fields) + 3, column=0, sticky="w", pady=(16, 0))
        ttk.Button(frame, text="About", command=self._show_about)\
            .grid(row=len(fields) + 3, column=1, sticky="w", padx=(12, 0), pady=(16, 0))

    def _build_config_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=12)
        self.notebook.add(tab, text="Device Config")

        left = ttk.Frame(tab)
        left.grid(row=0, column=0, sticky="nsew", padx=(0, 12))
        right = ttk.Frame(tab)
        right.grid(row=0, column=1, sticky="nsew")
        tab.columnconfigure(0, weight=1)
        tab.columnconfigure(1, weight=1)

        names = ttk.LabelFrame(left, text="Target info (read-only)", padding=8)
        names.pack(fill="x")
        self._config_row(names, 0, "Vendor", self.cfg_vendor, state="disabled")
        self._config_row(names, 1, "Series", self.cfg_series, state="disabled")
        self._config_row(names, 2, "Model", self.cfg_model, state="disabled")

        base = ttk.LabelFrame(left, text="Basic Settings", padding=8)
        base.pack(fill="x", pady=(10, 0))
        self.cfg_erase_combo = self._config_combo(
            base, 0, "Erase mode", self.cfg_erase,
            list(ERASE_TYPE_LABELS.values()))
        self.cfg_vext_combo = self._config_combo(
            base, 1, "Output VEXT", self.cfg_vext,
            list(VEXT_LABELS.values()))
        self.cfg_clock_combo = self._config_combo(
            base, 2, "Target clock", self.cfg_clock,
            list(CLOCK_LABELS.values()))
        self.cfg_ob_combo = self._config_combo(
            base, 3, "OptionByte update", self.cfg_ob,
            list(OB_UPDATE_LABELS.values()))
        ttk.Label(base, text="Buzzer:").grid(row=4, column=0, sticky="w", pady=4)
        ttk.Checkbutton(base, text="On", variable=self.cfg_buzzer)\
            .grid(row=4, column=1, sticky="w", padx=(12, 0))

        offline = ttk.LabelFrame(right, text="Offline Settings", padding=8)
        offline.pack(fill="x")
        self._config_row(offline, 0, "Count limit", self.cfg_limit_enable, state="disabled")
        self._config_row(offline, 1, "Remaining count", self.cfg_limit_number, state="disabled")
        ttk.Label(offline, text="Auto target detect:").grid(row=2, column=0, sticky="w", pady=4)
        ttk.Checkbutton(offline, text="On", variable=self.cfg_auto)\
            .grid(row=2, column=1, sticky="w", padx=(12, 0))
        self._config_row(offline, 3, "Insertion debounce (ms)", self.cfg_in_debounce)
        self._config_row(offline, 4, "Removal debounce (ms)", self.cfg_out_debounce)

        output = ttk.LabelFrame(right, text="Output Control", padding=8)
        output.pack(fill="x", pady=(10, 0))
        ttk.Label(output, text="Power off after write:").grid(row=0, column=0, sticky="w", pady=4)
        ttk.Checkbutton(output, text="On", variable=self.cfg_disable_power)\
            .grid(row=0, column=1, sticky="w", padx=(12, 0))
        ttk.Label(output, text="Run after write:").grid(row=1, column=0, sticky="w", pady=4)
        ttk.Checkbutton(output, text="On", variable=self.cfg_run_ap)\
            .grid(row=1, column=1, sticky="w", padx=(12, 0))
        self._config_row(output, 2, "Power-on debounce (ms)", self.cfg_power_on)
        self._config_row(output, 3, "Power-off debounce (ms)", self.cfg_power_off)
        self.cfg_reset_pin_combo = self._config_combo(
            output, 4, "Reset pin control", self.cfg_reset_pin,
            list(RESET_TYPE_LABELS.values()))
        ttk.Label(output, text="Same 0-7 reset modes as Online Operations.",
                  style="Hint.TLabel", wraplength=360)\
            .grid(row=5, column=0, columnspan=2, sticky="w")

        at_iface = ttk.LabelFrame(right, text="AT Interface", padding=8)
        at_iface.pack(fill="x", pady=(10, 0))
        ttk.Label(at_iface, text="AT baud rate:").grid(row=0, column=0, sticky="w", pady=4)
        ttk.Combobox(at_iface, textvariable=self.new_baud_var, width=12,
                     values=["9600", "19200", "38400", "57600", "115200",
                             "230400", "460800", "921600"])\
            .grid(row=0, column=1, sticky="w", padx=(12, 6))
        ttk.Button(at_iface, text="Set baud rate", command=self._set_baud)\
            .grid(row=0, column=2, sticky="w")
        ttk.Label(at_iface, text="The device replies at the old baud rate first; the host serial port then switches automatically.",
                  style="Hint.TLabel").grid(row=1, column=0, columnspan=3,
                                            sticky="w", pady=(4, 0))

        buttons = ttk.Frame(tab)
        buttons.grid(row=1, column=0, columnspan=2, sticky="w", pady=(16, 0))
        ttk.Button(buttons, text="Read config", command=self._read_config)\
            .pack(side="left", padx=(0, 8))
        ttk.Button(buttons, text="Apply config", command=self._write_config)\
            .pack(side="left")

    def _config_row(self, parent, row, label, var, state="normal") -> None:
        ttk.Label(parent, text=label + ":").grid(row=row, column=0, sticky="w", pady=4)
        entry = ttk.Entry(parent, textvariable=var, width=24, state=state)
        entry.grid(row=row, column=1, sticky="w", padx=(12, 0))

    def _config_combo(self, parent, row, label, var, values):
        ttk.Label(parent, text=label + ":").grid(row=row, column=0, sticky="w", pady=4)
        combo = ttk.Combobox(parent, textvariable=var, values=values, width=30,
                             state="readonly")
        combo.grid(row=row, column=1, sticky="w", padx=(12, 0))
        return combo

    def _build_target_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=8)
        self.notebook.add(tab, text="Online Operations")
        tab.columnconfigure(0, weight=1)
        tab.columnconfigure(1, weight=1)
        tab.rowconfigure(2, weight=1)

        connect = ttk.LabelFrame(tab, text="Connect and ID", padding=8)
        connect.grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 8))
        ttk.Button(connect, text="Connect target", command=self._target_connect)\
            .grid(row=0, column=0, padx=(0, 6))
        ttk.Button(connect, text="Query status", command=self._target_status)\
            .grid(row=0, column=1, padx=(0, 6))
        ttk.Button(connect, text="Read ID", command=self._target_id)\
            .grid(row=0, column=2, padx=(0, 16))
        ttk.Label(connect, text="Status:").grid(row=0, column=3)
        self.target_status_label = ttk.Label(connect, textvariable=self.target_status_var,
                                             style="Bad.TLabel")
        self.target_status_label.grid(row=0, column=4, padx=(4, 16))
        ttk.Label(connect, text="Chip ID:").grid(row=0, column=5)
        ttk.Label(connect, textvariable=self.target_id_var,
                  font=("Consolas", 9)).grid(row=0, column=6, padx=(4, 0))

        reset = ttk.LabelFrame(tab, text="Reset", padding=8)
        reset.grid(row=1, column=0, sticky="ew", padx=(0, 4), pady=(0, 8))
        self.reset_combo = ttk.Combobox(
            reset, textvariable=self.reset_type_var,
            values=list(RESET_TYPE_LABELS.values()), state="readonly",
            width=30)
        self.reset_combo.pack(side="left", padx=(0, 8))
        ttk.Button(reset, text="Reset", command=self._target_reset).pack(side="left")

        erase = ttk.LabelFrame(tab, text="Erase", padding=8)
        erase.grid(row=1, column=1, sticky="ew", padx=(4, 0), pady=(0, 8))
        ttk.Button(erase, text="Chip erase", command=self._erase_chip)\
            .pack(side="left", padx=(0, 12))
        ttk.Label(erase, text="Sector:").pack(side="left")
        ttk.Entry(erase, textvariable=self.erase_addr_var, width=12).pack(side="left", padx=4)
        ttk.Entry(erase, textvariable=self.erase_size_var, width=8).pack(side="left", padx=4)
        ttk.Button(erase, text="Erase sector", command=self._erase_sector)\
            .pack(side="left", padx=(4, 0))

        read = ttk.LabelFrame(tab, text="Read Target Memory", padding=8)
        read.grid(row=2, column=0, sticky="nsew", padx=(0, 4))
        read.rowconfigure(2, weight=1)
        read.columnconfigure(0, weight=1)
        row = ttk.Frame(read)
        row.grid(row=0, column=0, sticky="ew")
        ttk.Label(row, text="Address:").pack(side="left")
        ttk.Entry(row, textvariable=self.read_addr_var, width=14).pack(side="left", padx=4)
        ttk.Label(row, text="Length:").pack(side="left")
        ttk.Entry(row, textvariable=self.read_size_var, width=10).pack(side="left", padx=4)
        ttk.Button(row, text="Read", command=self._read_memory).pack(side="left", padx=(4, 4))
        ttk.Button(row, text="Save...", command=self._save_memory).pack(side="left")
        self.read_progress = ttk.Progressbar(read, mode="determinate")
        self.read_progress.grid(row=1, column=0, sticky="ew", pady=(6, 4))
        ttk.Label(read, textvariable=self.read_info_var).grid(row=3, column=0, sticky="w")
        self.read_text = scrolledtext.ScrolledText(
            read, height=12, wrap="none", font=("Consolas", 9), state="disabled")
        self.read_text.grid(row=2, column=0, sticky="nsew", pady=(4, 4))

        write = ttk.LabelFrame(tab, text="Write Target Memory", padding=8)
        write.grid(row=2, column=1, sticky="nsew", padx=(4, 0))
        write.columnconfigure(1, weight=1)
        ttk.Label(write, text="Address:").grid(row=0, column=0, sticky="w")
        self.write_addr_entry = ttk.Entry(
            write, textvariable=self.write_addr_var, width=16)
        self.write_addr_entry.grid(row=0, column=1, sticky="w", padx=(4, 0))
        ttk.Label(write, text="File:").grid(row=1, column=0, sticky="w", pady=4)
        ttk.Entry(write, textvariable=self.write_file_var, width=34)\
            .grid(row=1, column=1, sticky="ew", padx=(4, 0))
        ttk.Button(write, text="Browse...", command=self._browse_write_file)\
            .grid(row=1, column=2, padx=(4, 0))
        options = ttk.Frame(write)
        options.grid(row=2, column=0, columnspan=3, sticky="w", pady=4)
        ttk.Checkbutton(options, text="Verify after write",
                        variable=self.write_verify_var).pack(side="left")
        ttk.Checkbutton(options, text="Send write prepare command",
                        variable=self.write_prepare_var).pack(side="left", padx=(12, 0))
        actions = ttk.Frame(write)
        actions.grid(row=3, column=0, columnspan=3, sticky="w", pady=(4, 0))
        ttk.Button(actions, text="Write", command=self._write_memory).pack(side="left")
        ttk.Button(actions, text="Send prepare only",
                   command=self._write_prepare_only).pack(side="left", padx=(8, 0))
        self.write_progress = ttk.Progressbar(write, mode="determinate")
        self.write_progress.grid(row=4, column=0, columnspan=3, sticky="ew", pady=(8, 2))
        ttk.Label(write, textvariable=self.write_status_var)\
            .grid(row=5, column=0, columnspan=3, sticky="w")

        ob = ttk.LabelFrame(tab, text="OptionByte", padding=8)
        ob.grid(row=3, column=0, columnspan=2, sticky="ew", pady=(8, 0))
        ttk.Button(ob, text="Read OB", command=self._read_ob)\
            .grid(row=0, column=0, padx=(0, 8))
        ttk.Button(ob, text="Write vendor default OB", command=self._write_vendor_ob)\
            .grid(row=0, column=1, padx=(0, 8))
        ttk.Button(ob, text="Write user OB", command=self._write_user_ob)\
            .grid(row=0, column=2, padx=(0, 12))
        self.ob_label = ttk.Label(ob, text="-", font=("Consolas", 9), wraplength=700)
        self.ob_label._i18n_skip = True
        self.ob_label.grid(row=0, column=3, sticky="w")

        factory = ttk.LabelFrame(tab, text="Factory Test", padding=8)
        factory.grid(row=4, column=0, columnspan=2, sticky="ew", pady=(8, 0))
        ttk.Button(factory, text="Run factory SRAM firmware", command=self._factory_sram)\
            .pack(side="left", padx=(0, 8))
        ttk.Button(factory, text="Run factory Flash firmware", command=self._factory_flash)\
            .pack(side="left")
        ttk.Label(factory, text="Corresponds to factory_run_sram_fw / factory_run_flash_fw",
                  style="Hint.TLabel").pack(side="left", padx=(16, 0))

    def _build_project_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=12)
        self.notebook.add(tab, text="Offline Programming")
        tab.columnconfigure(0, weight=1)
        tab.columnconfigure(1, weight=1)

        info = ttk.LabelFrame(tab, text="Project Info", padding=8)
        info.grid(row=0, column=0, columnspan=2, sticky="ew")
        ttk.Label(info, text="Status:").grid(row=0, column=0, sticky="w")
        ttk.Label(info, textvariable=self.proj_active_var)\
            .grid(row=0, column=1, sticky="w", padx=(8, 24))
        ttk.Label(info, text="Size:").grid(row=0, column=2, sticky="w")
        ttk.Label(info, textvariable=self.proj_size_var)\
            .grid(row=0, column=3, sticky="w", padx=(8, 24))
        ttk.Label(info, text="CRC32:").grid(row=0, column=4, sticky="w")
        ttk.Label(info, textvariable=self.proj_crc_var)\
            .grid(row=0, column=5, sticky="w", padx=(8, 24))
        ttk.Button(info, text="Refresh", command=self._project_refresh)\
            .grid(row=0, column=6, sticky="e")
        self.proj_detail_frame = ttk.Frame(info)
        self.proj_detail_frame.grid(row=1, column=0, columnspan=7, sticky="ew",
                                     pady=(6, 0))
        self.proj_detail_frame.columnconfigure(0, weight=1)
        self.proj_detail_text = tk.Text(
            self.proj_detail_frame,
            height=1,
            wrap="word",
            relief="flat",
            borderwidth=0,
            highlightthickness=0,
            font=("Consolas", 9),
            background=self.root.cget("background"),
            foreground="#666666",
        )
        self.proj_detail_text.grid(row=0, column=0, sticky="ew")
        self.proj_detail_text._i18n_skip = True
        self.proj_detail_scroll = ttk.Scrollbar(
            self.proj_detail_frame, orient="vertical",
            command=self.proj_detail_text.yview)
        self.proj_detail_text.configure(
            yscrollcommand=self.proj_detail_scroll.set, state="disabled")

        load = ttk.LabelFrame(tab, text="Load project", padding=8)
        load.grid(row=1, column=0, sticky="nsew", padx=(0, 6), pady=(10, 0))
        load.columnconfigure(1, weight=1)
        ttk.Label(load, text="File:").grid(row=0, column=0, sticky="w")
        ttk.Entry(load, textvariable=self.proj_file_var)\
            .grid(row=0, column=1, sticky="ew", padx=(4, 4))
        ttk.Button(load, text="Browse...", command=self._browse_project)\
            .grid(row=0, column=2)
        ttk.Label(load, text="Project name:").grid(row=1, column=0, sticky="w", pady=4)
        ttk.Entry(load, textvariable=self.proj_name_var)\
            .grid(row=1, column=1, columnspan=2, sticky="ew", padx=(4, 0), pady=4)
        ttk.Label(load, text="Password:").grid(row=2, column=0, sticky="w")
        ttk.Entry(load, textvariable=self.proj_password_var, show="*")\
            .grid(row=2, column=1, columnspan=2, sticky="ew", padx=(4, 0))
        ttk.Label(load, text="File name encoding:").grid(row=3, column=0, sticky="w", pady=4)
        ttk.Combobox(load, textvariable=self.proj_encoding_var,
                     values=["auto", "gbk", "utf-8"], state="readonly", width=10)\
            .grid(row=3, column=1, sticky="w", padx=(4, 0), pady=4)
        ttk.Button(load, text="Load to writer", command=self._project_load)\
            .grid(row=4, column=0, columnspan=2, sticky="w", pady=(6, 0))
        ttk.Button(load, text="Disable Project", command=self._project_disable)\
            .grid(row=4, column=2, sticky="e", pady=(6, 0))
        ttk.Label(load, textvariable=self.project_status_var)\
            .grid(row=5, column=0, columnspan=3, sticky="w", pady=(8, 0))
        self.project_progress = ttk.Progressbar(load, mode="determinate")
        self.project_progress.grid(row=6, column=0, columnspan=3, sticky="ew", pady=(4, 0))

        offline = ttk.LabelFrame(tab, text="Offline Write", padding=8)
        offline.grid(row=1, column=1, sticky="nsew", padx=(6, 0), pady=(10, 0))
        offline.columnconfigure(0, weight=1)
        ttk.Label(offline, text="Offline status is polled automatically after starting; you can also query manually.",
                  style="Hint.TLabel").grid(row=0, column=0, columnspan=3, sticky="w")
        ttk.Button(offline, text="Start offline write", command=self._offline_start)\
            .grid(row=1, column=0, sticky="w", pady=(8, 0))
        ttk.Button(offline, text="Query status", command=self._offline_query)\
            .grid(row=1, column=1, sticky="w", padx=(8, 0), pady=(8, 0))
        ttk.Button(offline, text="Stop polling", command=self._offline_stop_clicked)\
            .grid(row=1, column=2, sticky="w", padx=(8, 0), pady=(8, 0))
        ttk.Label(offline, textvariable=self.offline_status_var)\
            .grid(row=2, column=0, columnspan=3, sticky="w", pady=(8, 2))
        self.offline_progress = ttk.Progressbar(offline, mode="determinate")
        self.offline_progress.grid(row=3, column=0, columnspan=3, sticky="ew")

        switch = ttk.LabelFrame(tab, text="Switch Project (PWX1)", padding=8)
        switch.grid(row=2, column=0, columnspan=2, sticky="ew", pady=(10, 0))
        switch.columnconfigure(1, weight=1)
        ttk.Label(switch, text="Project name:").grid(row=0, column=0, sticky="w")
        ttk.Entry(switch, textvariable=self.switch_name_var)\
            .grid(row=0, column=1, sticky="ew", padx=(4, 12))
        ttk.Label(switch, text="Password:").grid(row=0, column=2, sticky="w")
        ttk.Entry(switch, textvariable=self.switch_password_var, show="*", width=16)\
            .grid(row=0, column=3, padx=(4, 12))
        ttk.Checkbutton(switch, text="Reload", variable=self.switch_reload_var)\
            .grid(row=0, column=4, padx=(0, 12))
        ttk.Button(switch, text="Switch", command=self._project_switch)\
            .grid(row=0, column=5)


    def _build_extensions_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=6)
        self.notebook.add(tab, text="Extensions")
        tab.columnconfigure(0, weight=1)
        tab.rowconfigure(0, weight=1)
        self.extension_notebook = ttk.Notebook(tab)
        self.extension_notebook.grid(row=0, column=0, sticky="nsew")
        self._build_i2c_tab(self.extension_notebook)
        self._build_checksum_tab(self.extension_notebook)
        self._build_action_tab(self.extension_notebook)
        self._build_barcode_tab(self.extension_notebook)

    def _build_barcode_tab(self, notebook) -> None:
        tab = ttk.Frame(notebook, padding=12)
        notebook.add(tab, text="Barcode Start")
        tab.columnconfigure(0, weight=1)
        barcode = ttk.LabelFrame(tab, text="Start with Barcode", padding=8)
        barcode.grid(row=0, column=0, sticky="ew")
        barcode.columnconfigure(0, weight=1)

        barcode_left = ttk.Frame(barcode)
        barcode_left.grid(row=0, column=0, sticky="nsew")
        barcode_left.columnconfigure(1, weight=1)

        ttk.Label(barcode_left, text="Barcode value:")\
            .grid(row=0, column=0, sticky="w")
        ttk.Entry(barcode_left, textvariable=self.barcode_value_var)\
            .grid(row=0, column=1, sticky="ew", padx=(4, 4))
        ttk.Button(barcode_left, text="Browse...", command=self._barcode_browse_image)\
            .grid(row=0, column=2, padx=(0, 4))
        ttk.Button(barcode_left, text="Clear", command=self._barcode_clear)\
            .grid(row=0, column=3)

        barcode_options = ttk.Frame(barcode_left)
        barcode_options.grid(row=1, column=0, columnspan=4, sticky="ew", pady=(6, 0))
        ttk.Label(barcode_options, text="Barcode type:").pack(side="left")
        self.barcode_type_combo = ttk.Combobox(
            barcode_options, textvariable=self.barcode_type_var,
            values=list(BARCODE_VALUE_TYPE_LABELS.values()),
            state="readonly", width=42)
        self.barcode_type_combo.pack(side="left", padx=(4, 12))
        ttk.Label(barcode_options, text="Programming:").pack(side="left")
        self.barcode_program_combo = ttk.Combobox(
            barcode_options, textvariable=self.barcode_program_var,
            values=list(BARCODE_PROGRAM_LABELS.values()),
            state="readonly", width=44)
        self.barcode_program_combo.pack(side="left", padx=(4, 12))
        ttk.Label(barcode_options, text="Address (required):").pack(side="left")
        ttk.Entry(barcode_options, textvariable=self.barcode_address_var, width=12)\
            .pack(side="left", padx=(4, 0))

        barcode_align = ttk.Frame(barcode_left)
        barcode_align.grid(row=2, column=0, columnspan=4, sticky="ew", pady=(6, 0))
        ttk.Checkbutton(barcode_align, text="Enable alignment",
                        variable=self.barcode_align_var).pack(side="left")
        ttk.Label(barcode_align, text="Align to bytes:").pack(side="left", padx=(12, 4))
        align_to_entry = ttk.Entry(
            barcode_align, textvariable=self.barcode_align_to_var, width=8)
        align_to_entry.pack(side="left")
        ttk.Label(barcode_align, text="Padding byte:").pack(side="left", padx=(12, 4))
        padding_entry = ttk.Entry(
            barcode_align, textvariable=self.barcode_padding_var, width=8)
        padding_entry.pack(side="left")

        def update_align_state(*_args):
            state = "normal" if self.barcode_align_var.get() else "disabled"
            align_to_entry.configure(state=state)
            padding_entry.configure(state=state)

        self.barcode_align_var.trace_add("write", update_align_state)
        update_align_state()

        ttk.Label(
            barcode_left,
            text="Barcode address is required. 0x08001000 is only an example; "
                 "verify the target memory map and never use 0x08000000 "
                 "(interrupt vector table).",
            style="Bad.TLabel", wraplength=900)\
            .grid(row=3, column=0, columnspan=4, sticky="w", pady=(6, 0))

        barcode_run = ttk.Frame(barcode_left)
        barcode_run.grid(row=4, column=0, columnspan=4, sticky="ew", pady=(8, 0))
        ttk.Button(barcode_run, text="Start with barcode", command=self._barcode_start)\
            .pack(side="left")
        ttk.Label(barcode_run,
                  text="Enter a value or decode one from a QR/barcode image.",
                  style="Hint.TLabel").pack(side="left", padx=(12, 0))
        ttk.Label(barcode_left, textvariable=self.offline_status_var)\
            .grid(row=5, column=0, columnspan=4, sticky="w", pady=(8, 0))

        preview = ttk.LabelFrame(barcode, text="Image preview", padding=4)
        preview.grid(row=0, column=1, sticky="ns", padx=(12, 0))
        preview_box = ttk.Frame(preview, width=210, height=160)
        preview_box.pack(fill="both", expand=True)
        preview_box.pack_propagate(False)
        self.barcode_preview_label = ttk.Label(
            preview_box, text="No image selected", anchor="center", relief="sunken")
        self.barcode_preview_label.pack(fill="both", expand=True)

    def _build_broadcast_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=12)
        self.notebook.add(tab, text="Broadcast")
        tab.columnconfigure(0, weight=1)
        tab.rowconfigure(2, weight=1)
        tab.rowconfigure(4, weight=1)

        controls = ttk.Frame(tab)
        controls.grid(row=0, column=0, sticky="ew")
        ttk.Label(controls, text="Direction:").pack(side="left")
        self.broadcast_dir_combo = ttk.Combobox(
            controls, textvariable=self.broadcast_dir_var,
            values=list(BROADCAST_DIR_LABELS.values()), state="readonly",
            width=20)
        self.broadcast_dir_combo.pack(side="left", padx=(4, 12))
        ttk.Checkbutton(controls, text="Hex input", variable=self.broadcast_hex_var)\
            .pack(side="left", padx=(0, 12))
        ttk.Checkbutton(controls, text="Keep full AT frame", variable=self.broadcast_keep_var)\
            .pack(side="left", padx=(0, 12))
        ttk.Checkbutton(controls, text="Wait for response", variable=self.broadcast_wait_var)\
            .pack(side="left", padx=(0, 12))
        ttk.Button(controls, text="Send", command=self._broadcast_send)\
            .pack(side="left")

        ttk.Label(tab, text="Send data:").grid(row=1, column=0, sticky="w", pady=(8, 2))
        self.broadcast_text = tk.Text(tab, height=4, font=("Consolas", 10))
        self.broadcast_text.grid(row=2, column=0, sticky="nsew", pady=(0, 8))

        ttk.Label(tab, text="Response:").grid(row=3, column=0, sticky="w", pady=(0, 2))
        self.broadcast_response = scrolledtext.ScrolledText(
            tab, height=6, wrap="none", font=("Consolas", 9), state="disabled")
        self.broadcast_response.grid(row=4, column=0, sticky="nsew")

    def _build_i2c_tab(self, notebook=None) -> None:
        notebook = notebook or self.extension_notebook
        tab = ttk.Frame(notebook, padding=8)
        notebook.add(tab, text="I2C Pass-through")
        tab.columnconfigure(0, weight=1)
        tab.columnconfigure(1, weight=1)
        tab.rowconfigure(2, weight=1)

        # Persistent notice: the extension is only available on specific
        # devices/firmware and must remain visible at all times.
        ttk.Label(
            tab, text=I2C_EXTENSION_NOTICE, style="Bad.TLabel",
            wraplength=1100, justify="left")\
            .grid(row=0, column=0, columnspan=2, sticky="ew", pady=(0, 8))

        parameters = ttk.LabelFrame(tab, text="I2C Parameters", padding=8)
        parameters.grid(row=1, column=0, columnspan=2, sticky="ew", pady=(0, 8))

        ttk.Label(parameters, text="Slave address:")\
            .grid(row=0, column=0, sticky="w")
        ttk.Entry(parameters, textvariable=self.i2c_slave_var, width=10)\
            .grid(row=0, column=1, sticky="w", padx=(4, 12))
        ttk.Checkbutton(parameters, text="10-bit address",
                        variable=self.i2c_ten_bit_var)\
            .grid(row=0, column=2, sticky="w", padx=(0, 12))
        ttk.Label(parameters, text="Access address:")\
            .grid(row=0, column=3, sticky="w")
        ttk.Entry(parameters, textvariable=self.i2c_access_address_var, width=12)\
            .grid(row=0, column=4, sticky="w", padx=(4, 12))
        ttk.Label(parameters, text="Access address length:")\
            .grid(row=0, column=5, sticky="w")
        ttk.Entry(parameters, textvariable=self.i2c_access_address_length_var, width=4)\
            .grid(row=0, column=6, sticky="w", padx=(4, 12))
        ttk.Label(parameters, text="Clock (kHz):")\
            .grid(row=0, column=7, sticky="w")
        ttk.Entry(parameters, textvariable=self.i2c_clock_var, width=8)\
            .grid(row=0, column=8, sticky="w", padx=(4, 12))
        ttk.Label(parameters, text="Timeout (ms):")\
            .grid(row=0, column=9, sticky="w")
        ttk.Entry(parameters, textvariable=self.i2c_timeout_var, width=8)\
            .grid(row=0, column=10, sticky="w", padx=(4, 0))

        ttk.Checkbutton(parameters, text="Repeated START (for reads)",
                        variable=self.i2c_repeated_start_var)\
            .grid(row=1, column=0, columnspan=3, sticky="w", pady=(8, 0))
        ttk.Label(parameters, text="Device index:")\
            .grid(row=1, column=3, sticky="w", pady=(8, 0))
        ttk.Entry(parameters, textvariable=self.i2c_index_var, width=12)\
            .grid(row=1, column=4, sticky="w", padx=(4, 12), pady=(8, 0))
        ttk.Label(
            parameters,
            text="0..0xFFFFFFFF; passed to PowerWriter only "
                 "(e.g. channel index), not sent to the I2C slave",
            style="Hint.TLabel")\
            .grid(row=1, column=5, columnspan=6, sticky="w", pady=(8, 0))
        ttk.Label(
            parameters,
            text="Default: clock 100 kHz, timeout 1000 ms "
                 "(0 selects the device default); "
                 "access address length 0..4; data length 0..256.",
            style="Hint.TLabel")\
            .grid(row=2, column=0, columnspan=11, sticky="w", pady=(4, 0))
        ttk.Label(
            parameters,
            text="Loaded files are sent in 256-byte pages with the same "
                 "I2C parameters; the last page uses the actual remaining length.",
            style="Hint.TLabel")\
            .grid(row=3, column=0, columnspan=11, sticky="w", pady=(2, 0))

        write = ttk.LabelFrame(tab, text="I2C Write", padding=8)
        write.grid(row=2, column=0, sticky="nsew", padx=(0, 4))
        write.columnconfigure(0, weight=1)
        write.rowconfigure(4, weight=1)

        ttk.Label(write, text="Write data (hex, e.g. 01 02 0A):")\
            .grid(row=0, column=0, sticky="w")
        self.i2c_write_hex_text = tk.Text(
            write, height=3, wrap="word", font=("Consolas", 10))
        self.i2c_write_hex_text._i18n_skip = True
        self.i2c_write_hex_text.grid(row=1, column=0, sticky="ew", pady=(4, 2))
        self.i2c_write_hex_text.bind("<<Modified>>", self._on_i2c_write_data_changed)
        self.i2c_write_data_info_label = ttk.Label(
            write, textvariable=self.i2c_write_data_info_var, style="Hint.TLabel")
        self.i2c_write_data_info_label._i18n_skip = True
        self.i2c_write_data_info_label.grid(row=2, column=0, sticky="w")
        pager = ttk.Frame(write)
        pager.grid(row=3, column=0, sticky="ew", pady=(4, 0))
        ttk.Label(pager, text="Write buffer:").pack(side="left")
        self.i2c_page_prev_button = ttk.Button(
            pager, text="<", width=3, state="disabled",
            command=self._i2c_prev_page)
        self.i2c_page_prev_button.pack(side="left", padx=(8, 2))
        self.i2c_page_scale = ttk.Scale(
            pager, from_=0, to=0, orient="horizontal",
            variable=self.i2c_page_var, command=self._on_i2c_page_scale)
        self.i2c_page_scale.pack(side="left", fill="x", expand=True, padx=(2, 2))
        self.i2c_page_scale.state(["disabled"])
        self.i2c_page_next_button = ttk.Button(
            pager, text=">", width=3, state="disabled",
            command=self._i2c_next_page)
        self.i2c_page_next_button.pack(side="left")
        self.i2c_page_label = ttk.Label(pager, textvariable=self.i2c_page_label_var)
        self.i2c_page_label.pack(side="left", padx=(8, 0))
        self.i2c_write_buffer_text = scrolledtext.ScrolledText(
            write, height=8, wrap="none", font=("Consolas", 9), state="disabled")
        self.i2c_write_buffer_text._i18n_skip = True
        self.i2c_write_buffer_text.grid(row=4, column=0, sticky="nsew", pady=(4, 2))

        load = ttk.Frame(write)
        load.grid(row=5, column=0, sticky="ew", pady=(6, 0))
        self.i2c_load_button = ttk.Button(
            load, text="Load from file...", command=self._i2c_load_write_file)
        self.i2c_load_button.pack(side="left")
        ttk.Label(load, text="Write length (empty = all):")\
            .pack(side="left", padx=(12, 4))
        ttk.Entry(load, textvariable=self.i2c_write_length_var, width=8)\
            .pack(side="left")

        actions = ttk.Frame(write)
        actions.grid(row=6, column=0, sticky="ew", pady=(8, 0))
        self.i2c_write_button = ttk.Button(
            actions, text="Write", command=self._i2c_write)
        self.i2c_write_button.pack(side="left")
        self.i2c_write_status_label = ttk.Label(
            actions, textvariable=self.i2c_write_status_var)
        self.i2c_write_status_label._i18n_skip = True
        self.i2c_write_status_label.pack(side="left", padx=(12, 0))

        read = ttk.LabelFrame(tab, text="I2C Read", padding=8)
        read.grid(row=2, column=1, sticky="nsew", padx=(4, 0))
        read.columnconfigure(1, weight=1)
        read.rowconfigure(2, weight=1)

        ttk.Label(read, text="Read length:").grid(row=0, column=0, sticky="w")
        ttk.Entry(read, textvariable=self.i2c_read_length_var, width=8)\
            .grid(row=0, column=1, sticky="w", padx=(4, 8))
        self.i2c_read_button = ttk.Button(
            read, text="Read", command=self._i2c_read)
        self.i2c_read_button.grid(row=0, column=2, padx=(0, 8))
        self.i2c_save_button = ttk.Button(
            read, text="Save read data...", command=self._save_i2c_read,
            state="disabled")
        self.i2c_save_button.grid(row=0, column=3)

        self.i2c_read_info_label = ttk.Label(
            read, textvariable=self.i2c_read_info_var, style="Hint.TLabel")
        self.i2c_read_info_label._i18n_skip = True
        self.i2c_read_info_label.grid(row=1, column=0, columnspan=4,
                                      sticky="w", pady=(6, 0))
        self.i2c_read_text = scrolledtext.ScrolledText(
            read, height=10, wrap="none", font=("Consolas", 9), state="disabled")
        self.i2c_read_text._i18n_skip = True
        self.i2c_read_text.grid(row=2, column=0, columnspan=4,
                                sticky="nsew", pady=(4, 0))
        self._update_i2c_write_data_info()

    def _build_checksum_tab(self, notebook=None) -> None:
        notebook = notebook or self.extension_notebook
        tab = ttk.Frame(notebook, padding=8)
        notebook.add(tab, text="Target Checksum")
        tab.columnconfigure(0, weight=1)
        tab.rowconfigure(2, weight=1)

        ttk.Label(
            tab, text=TARGET_CHECKSUM_EXTENSION_NOTICE, style="Bad.TLabel",
            wraplength=1100, justify="left")\
            .grid(row=0, column=0, sticky="ew", pady=(0, 8))

        parameters = ttk.LabelFrame(tab, text="Checksum Parameters", padding=8)
        parameters.grid(row=1, column=0, sticky="ew", pady=(0, 8))

        ttk.Label(parameters, text="Timeout (ms):")\
            .grid(row=0, column=0, sticky="w")
        ttk.Entry(parameters, textvariable=self.checksum_timeout_var, width=10)\
            .grid(row=0, column=1, sticky="w", padx=(4, 12))
        ttk.Label(parameters, text="Device index:")\
            .grid(row=0, column=2, sticky="w")
        ttk.Entry(parameters, textvariable=self.checksum_index_var, width=12)\
            .grid(row=0, column=3, sticky="w", padx=(4, 12))
        self.checksum_read_button = ttk.Button(
            parameters, text="Read Target Checksum",
            command=self._target_checksum_read)
        self.checksum_read_button.grid(row=0, column=4, sticky="w")

        ttk.Label(
            parameters,
            text="Default: timeout 3000 ms, max 120000 ms "
                 "(0 selects the device default); index 0..0xFFFFFFFF.",
            style="Hint.TLabel")\
            .grid(row=1, column=0, columnspan=5, sticky="w", pady=(6, 0))
        ttk.Label(
            parameters,
            text="Index is passed to PowerWriter only "
                 "(e.g. channel index), not sent to the target chip.",
            style="Hint.TLabel")\
            .grid(row=2, column=0, columnspan=5, sticky="w", pady=(2, 0))

        result = ttk.LabelFrame(tab, text="Checksum Result", padding=8)
        result.grid(row=2, column=0, sticky="nsew")
        result.columnconfigure(1, weight=1)

        ttk.Label(result, text="Checksum value:")\
            .grid(row=0, column=0, sticky="w")
        ttk.Label(
            result, textvariable=self.checksum_value_var,
            font=("Consolas", 16, "bold"))\
            .grid(row=0, column=1, sticky="w", padx=(12, 0))
        ttk.Label(result, text="4-byte value (little-endian):")\
            .grid(row=1, column=0, sticky="w", pady=(8, 0))
        ttk.Label(
            result, textvariable=self.checksum_bytes_var,
            font=("Consolas", 12))\
            .grid(row=1, column=1, sticky="w", padx=(12, 0), pady=(8, 0))
        self.checksum_status_label = ttk.Label(
            result, textvariable=self.checksum_status_var,
            style="Hint.TLabel", wraplength=1100, justify="left")
        self.checksum_status_label._i18n_skip = True
        self.checksum_status_label.grid(
            row=2, column=0, columnspan=2, sticky="w", pady=(12, 0))

    def _build_action_tab(self, notebook=None) -> None:
        notebook = notebook or self.extension_notebook
        tab = ttk.Frame(notebook, padding=8)
        notebook.add(tab, text="Extension Actions")
        tab.columnconfigure(0, weight=1)
        tab.rowconfigure(2, weight=1)

        ttk.Label(
            tab, text=TARGET_ACTION_EXTENSION_NOTICE, style="Bad.TLabel",
            wraplength=1100, justify="left")\
            .grid(row=0, column=0, sticky="ew", pady=(0, 8))

        parameters = ttk.LabelFrame(tab, text="Action Parameters", padding=8)
        parameters.grid(row=1, column=0, sticky="ew", pady=(0, 8))

        ttk.Label(parameters, text="Timeout (ms):")\
            .grid(row=0, column=0, sticky="w")
        ttk.Entry(parameters, textvariable=self.action_timeout_var, width=10)\
            .grid(row=0, column=1, sticky="w", padx=(4, 12))
        ttk.Label(parameters, text="Device index:")\
            .grid(row=0, column=2, sticky="w")
        ttk.Entry(parameters, textvariable=self.action_index_var, width=12)\
            .grid(row=0, column=3, sticky="w", padx=(4, 12))

        ttk.Label(
            parameters,
            text="Default: timeout 3000 ms, max 120000 ms "
                 "(0 selects the device default); index 0..0xFFFFFFFF.",
            style="Hint.TLabel")\
            .grid(row=1, column=0, columnspan=4, sticky="w", pady=(6, 0))
        ttk.Label(
            parameters,
            text="Index is passed to PowerWriter only "
                 "(e.g. channel index), not sent to the target chip.",
            style="Hint.TLabel")\
            .grid(row=2, column=0, columnspan=4, sticky="w", pady=(2, 0))

        actions = ttk.LabelFrame(tab, text="Actions", padding=8)
        actions.grid(row=2, column=0, sticky="nsew")
        actions.columnconfigure(1, weight=1)

        self.power_on_reset_button = ttk.Button(
            actions, text="PowerOnReset", command=self._power_on_reset)
        self.power_on_reset_button.grid(row=0, column=0, sticky="w")
        ttk.Label(
            actions,
            text="Execute one board-level PowerOnReset sequence.")\
            .grid(row=0, column=1, sticky="w", padx=(12, 0))

        self.enter_test_mode_button = ttk.Button(
            actions, text="Enter Test Mode", command=self._enter_test_mode)
        self.enter_test_mode_button.grid(
            row=1, column=0, sticky="w", pady=(8, 0))
        mode_frame = ttk.Frame(actions)
        mode_frame.grid(row=1, column=1, sticky="w", padx=(12, 0), pady=(8, 0))
        ttk.Label(mode_frame, text="Mode:").pack(side="left")
        ttk.Entry(mode_frame, textvariable=self.action_mode_var, width=10)\
            .pack(side="left", padx=(4, 12))
        ttk.Label(mode_frame, text="0 = firmware default test mode",
                  style="Hint.TLabel").pack(side="left")

        self.bus_recover_button = ttk.Button(
            actions, text="Recover Bus", command=self._bus_recover)
        self.bus_recover_button.grid(
            row=2, column=0, sticky="w", pady=(8, 0))
        bus_frame = ttk.Frame(actions)
        bus_frame.grid(row=2, column=1, sticky="w", padx=(12, 0), pady=(8, 0))
        ttk.Label(bus_frame, text="Bus:").pack(side="left")
        ttk.Entry(bus_frame, textvariable=self.action_bus_var, width=8)\
            .pack(side="left", padx=(4, 12))
        ttk.Label(bus_frame, text="SCL pulses:").pack(side="left")
        ttk.Entry(bus_frame, textvariable=self.action_scl_pulses_var, width=8)\
            .pack(side="left", padx=(4, 12))
        ttk.Label(bus_frame,
                  text="(bus 0 = I2C; SCL pulses 0 = default 9)",
                  style="Hint.TLabel").pack(side="left")

        self.action_status_label = ttk.Label(
            actions, textvariable=self.action_status_var,
            style="Hint.TLabel", wraplength=1100, justify="left")
        self.action_status_label._i18n_skip = True
        self.action_status_label.grid(
            row=3, column=0, columnspan=2, sticky="w", pady=(12, 0))

    def _build_demo_tab(self) -> None:
        tab = ttk.Frame(self.notebook, padding=12)
        self.notebook.add(tab, text="Sample Workflow")
        tab.columnconfigure(0, weight=1)
        tab.rowconfigure(0, weight=1)

        guide = ttk.LabelFrame(tab, text="API call order and dependencies", padding=8)
        guide.grid(row=0, column=0, sticky="nsew")
        guide.columnconfigure(0, weight=1)
        guide.rowconfigure(0, weight=1)
        text = tk.Text(guide, wrap="word", height=18, font=("Consolas", 9))
        text.grid(row=0, column=0, sticky="nsew")
        scrollbar = ttk.Scrollbar(guide, orient="vertical", command=text.yview)
        scrollbar.grid(row=0, column=1, sticky="ns")
        text.configure(yscrollcommand=scrollbar.set)
        text.insert("1.0", GUIDE_TEXT)
        text.configure(state="disabled")

        run = ttk.LabelFrame(tab, text="Run Sample", padding=8)
        run.grid(row=1, column=0, sticky="ew", pady=(10, 0))
        ttk.Button(run, text="Run safe workflow",
                   command=lambda: self._run_demo(False)).pack(side="left")
        ttk.Button(run, text="Run full workflow (destructive)",
                   command=lambda: self._run_demo(True)).pack(side="left", padx=(8, 0))
        stop_frame = ttk.Frame(run)
        stop_frame.pack(side="left", padx=(8, 0))
        ttk.Button(stop_frame, text="Stop", command=self._demo_stop_clicked)\
            .pack()
        ttk.Label(run, textvariable=self.demo_status_var)\
            .pack(side="left", padx=(16, 0))
        settings_frame = ttk.Frame(run)
        settings_frame.pack(side="right")
        ttk.Button(settings_frame, text="Batch test settings",
                   command=self._edit_workflow_settings)\
            .pack()

        self.demo_progress = ttk.Progressbar(tab, mode="determinate")
        self.demo_progress.grid(row=2, column=0, sticky="ew", pady=(8, 0))
        ttk.Label(tab, text="The full workflow erases/writes Flash, writes OptionByte and loads an offline project.",
                  style="Hint.TLabel").grid(row=3, column=0, sticky="w", pady=(4, 0))

    # ==================================================================
    # Background tasks / queue
    # ==================================================================
    def _post(self, fn) -> None:
        self.queue.put(fn)

    def _log_cb(self, level: str, message: str) -> None:
        # May be called from reader/worker threads: enqueue, never touch Tk.
        self.queue.put(("log", level, message))

    def _poll_queue(self) -> None:
        try:
            while True:
                item = self.queue.get_nowait()
                if isinstance(item, tuple) and item and item[0] == "log":
                    _, level, message = item
                    if level == "debug" and not self.show_frames_var.get():
                        continue
                    self._append_log(level, message)
                elif callable(item):
                    try:
                        item()
                    except Exception:
                        traceback.print_exc()
        except queue.Empty:
            pass
        self._poll_after_id = self.root.after(80, self._poll_queue)

    def _append_log(self, level: str, message: str) -> None:
        tag = LOG_TAGS.get(level, ("info", "#1a1a1a"))[0]
        prefix = self._t(LOG_PREFIX.get(level, ""))
        message = self._t(message)
        line = "[%s] %s %s\n" % (time.strftime("%H:%M:%S"), prefix, message)
        self.log_text.configure(state="normal")
        self.log_text.insert("end", line, tag)
        self.log_text.see("end")
        self.log_text.configure(state="disabled")

    def _clear_log(self) -> None:
        self.log_text.configure(state="normal")
        self.log_text.delete("1.0", "end")
        self.log_text.configure(state="disabled")

    def _save_log(self) -> None:
        path = filedialog.asksaveasfilename(
            title=self._t("Save log"), defaultextension=".log",
            filetypes=[
                (self._t("Log files"), "*.log"),
                (self._t("Text files"), "*.txt"),
                (self._t("All files"), "*.*"),
            ],
        )
        if not path:
            return
        Path(path).write_text(self.log_text.get("1.0", "end"), encoding="utf-8")
        self._append_log("info", self._t("Log saved to %s", path))

    def _set_busy(self, busy: bool, text: str = "") -> None:
        self.busy = busy
        if text:
            self.status_var.set(self._t(text))
        else:
            self.status_var.set(self._t("Working..." if busy else "Ready"))
        self._update_conn_buttons()

    def _run(self, task) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        if self.busy:
            messagebox.showinfo(
                self._t("Please wait"),
                self._t("The previous operation has not finished"))
            return

        self._set_busy(True)

        def worker():
            try:
                task()
            except Exception as exc:
                self.queue.put(("log", "error", traceback.format_exc().strip()))
                self._post(lambda e=exc: self._show_error(e))
            finally:
                self._post(lambda: self._set_busy(False, "Ready"))

        threading.Thread(target=worker, daemon=True).start()

    def _show_error(self, exc: Exception) -> None:
        self._append_log("error", str(exc))
        messagebox.showerror(self._t("Operation failed"), str(exc))

    def _update_conn_buttons(self) -> None:
        connected = bool(self.client is not None and self.client.is_open)
        self.connect_btn.configure(
            state="disabled" if connected or self.busy else "normal")
        self.disconnect_btn.configure(
            state="normal" if connected and not self.busy else "disabled")
        for widget in (self.port_combo, self.refresh_btn, self.baud_combo,
                       self.encrypt_chk, self.pw_only_chk):
            widget.configure(state="disabled" if connected else "normal")
        if not connected:
            self.baud_combo.configure(state="normal")
        if hasattr(self, "language_combo"):
            self.language_combo.configure(
                state="disabled" if self.busy else "readonly")
        if hasattr(self, "i2c_write_button"):
            i2c_ready = "normal" if connected and not self.busy else "disabled"
            self.i2c_write_button.configure(state=i2c_ready)
            self.i2c_read_button.configure(state=i2c_ready)
            self.i2c_load_button.configure(
                state="disabled" if self.busy else "normal")
            self.i2c_save_button.configure(
                state="normal" if self._last_i2c_read and not self.busy
                else "disabled")
        if hasattr(self, "checksum_read_button"):
            self.checksum_read_button.configure(
                state="normal" if connected and not self.busy else "disabled")
        if hasattr(self, "power_on_reset_button"):
            action_ready = "normal" if connected and not self.busy else "disabled"
            self.power_on_reset_button.configure(state=action_ready)
            self.enter_test_mode_button.configure(state=action_ready)
            self.bus_recover_button.configure(state=action_ready)

    def _set_conn_status(self, template: str, *args, ok: bool = False,
                         busy: bool = False) -> None:
        self._conn_template = template
        self._conn_args = args
        self._conn_ok = ok
        self._conn_busy = busy
        self._render_conn_status()

    # ==================================================================
    # Connect / disconnect
    # ==================================================================
    def _refresh_ports(self) -> None:
        all_ports = list_serial_ports()
        powerwriter_ports = [p for p in all_ports if p.is_powerwriter]
        only_powerwriter = bool(self.pw_only_var.get())

        if not all_ports:
            self._port_map = {}
            self.port_combo["values"] = [self._t("No serial port found")]
            self._append_log("warn", "No serial port found")
            return

        if only_powerwriter and powerwriter_ports:
            shown = powerwriter_ports
        else:
            shown = all_ports
            if only_powerwriter:
                self._append_log(
                    "warn", "No PowerWriter device detected; showing all serial ports")

        self._port_map = {str(p): p.device for p in shown}
        self.port_combo["values"] = list(self._port_map)
        preferred = powerwriter_ports[0] if powerwriter_ports else shown[0]
        if self.port_var.get() not in self._port_map:
            self.port_var.set(str(preferred))

        filtered = (self._t(" (filtered display)")
                    if only_powerwriter and powerwriter_ports else "")
        self._append_log(
            "info",
            self._t("Found %d serial port(s), %d PowerWriter%s",
                    len(all_ports), len(powerwriter_ports), filtered))

    def _configure_encryption(self) -> bool:
        dialog = EncryptionDialog(
            self.root, self._t, self.encrypt_key_hex, self.encrypt_iv_hex)
        if dialog.result is None:
            return False
        self.encrypt_key_hex, self.encrypt_iv_hex = dialog.result
        return True

    def _on_encrypt_toggle(self) -> None:
        if self.busy or (self.client is not None and self.client.is_open):
            return
        if self.encrypt_var.get():
            if not self._configure_encryption():
                self.encrypt_var.set(False)
                return
            self._append_log(
                "info", self._t("AES encryption enabled; key and IV configured"))
        else:
            self._append_log("info", self._t("AES encryption disabled"))

    def _on_connect(self) -> None:
        if self.busy:
            return
        text = self.port_var.get().strip()
        if not text:
            messagebox.showwarning(
                self._t("No serial port selected"),
                self._t("Select a serial port"))
            return
        port = self._port_map.get(text, text)
        try:
            baud = int(self.baud_var.get())
        except ValueError:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Baud rate must be an integer"))
            return

        encrypt = bool(self.encrypt_var.get())
        if encrypt and not (self.encrypt_key_hex and self.encrypt_iv_hex):
            if not self._configure_encryption():
                self.encrypt_var.set(False)
                return
        self._set_busy(True, "Connecting...")
        self._set_conn_status("Connecting to %s ...", port, busy=True)
        try:
            client = PowerWriterAT(
                encrypt=encrypt, log=self._log_cb,
                encrypt_key=(self.encrypt_key_hex or None) if encrypt else None,
                encrypt_iv=(self.encrypt_iv_hex or None) if encrypt else None)
        except ValueError as exc:
            self._set_busy(False, "Ready")
            self._set_conn_status("Not connected")
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        self._append_log("info", self._t("Connecting to %s @ %d ...", port, baud))

        def worker():
            try:
                client.open_serial(port, baud)
                info = client.get_writer_info()
            except Exception as exc:
                try:
                    client.close()
                except Exception:
                    pass
                self._post(lambda e=exc: self._connect_failed(e))
                return

            # Configuration is optional for connecting: a device without an
            # offline project may answer config-get with OFFLINE_DISABLE.
            cfg = None
            config_error = None
            try:
                cfg = client.get_writer_config()
            except Exception as exc:
                config_error = exc
            self._post(lambda: self._connect_succeeded(client, info, cfg, config_error))

        threading.Thread(target=worker, daemon=True).start()

    def _connect_succeeded(self, client, info, cfg, config_error=None) -> None:
        self.client = client
        self._apply_info(info)
        if cfg is not None:
            self._apply_config(cfg)
        if config_error is not None:
            self._append_log(
                "warn",
                self._t("Failed to read config (connection unaffected): %s",
                        config_error))
        self._set_conn_status(
            "Connected: %s (%s)", client.port,
            info.oem or "PowerWriter", ok=True)
        self._set_busy(False, "Ready")
        self._append_log("info", self._t("Connected successfully: %s", info))

    def _connect_failed(self, exc) -> None:
        self.client = None
        self._set_busy(False, "Ready")
        self._set_conn_status("Not connected")
        self._append_log("error", self._t("Connection failed: %s", exc))
        messagebox.showerror(self._t("Connection failed"), str(exc))

    def _on_disconnect(self) -> None:
        if self.busy:
            messagebox.showinfo(
                self._t("Please wait"),
                self._t("An operation is in progress; cannot disconnect right now"))
            return
        if self.client is not None:
            self.client.close()
            self.client = None
        self._set_conn_status("Not connected")
        self._update_conn_buttons()
        self._append_log("info", "Disconnected")

    # ==================================================================
    # Writer information / configuration
    # ==================================================================
    def _read_info(self) -> None:
        def task():
            info = self.client.get_writer_info()
            self._post(lambda: self._apply_info(info))
            try:
                cfg = self.client.get_writer_config()
            except PowerWriterATError as exc:
                self._post(lambda e=exc: self._append_log(
                    "warn", self._t("Failed to read config: %s", e)))
                return
            self._post(lambda: self._apply_config(cfg))
        self._run(task)

    def _apply_info(self, info) -> None:
        self.info_vars["oem"].set(info.oem or "-")
        self.info_vars["sn"].set(info.sn or "-")
        self.info_vars["hw"].set(info.hardware_version or "-")
        self.info_vars["boot"].set(info.bootloader_version or "-")
        self.info_vars["iface"].set(info.interface_version or "-")
        if self.client is not None:
            self.info_vars["lib"].set("%s (ABI 0x%08X)" % (
                self.client.library_path or "-", self.client.library_version))
            self.info_vars["encrypt"].set(
                self._t("Enabled") if self.client.encrypt else self._t("Disabled"))

    def _show_about(self) -> None:
        extra = ""
        if self.client is not None:
            extra = ("\n\n%s: %s\n%s: 0x%08X\n%s: %s"
                     % (self._t("Bound library"),
                        self.client.library_path or "-",
                        self._t("ABI version"),
                        self.client.library_version,
                        self._t("AT encryption"),
                        self._t("Enabled") if self.client.encrypt
                        else self._t("Disabled")))
        messagebox.showinfo(
            self._t("About PowerWriter AT Commander"),
            INTRODUCTION + extra)

    def _apply_config(self, cfg: WriterConfig) -> None:
        def label(mapping, enum_cls, value):
            try:
                return self._t(mapping[enum_cls(value)])
            except (ValueError, KeyError):
                return str(value)

        self.cfg_vendor.set(cfg.target_vendor)
        self.cfg_series.set(cfg.target_series)
        self.cfg_model.set(cfg.target_model)
        self.cfg_erase.set(label(ERASE_TYPE_LABELS, EraseType, cfg.erase_type))
        self.cfg_vext.set(label(VEXT_LABELS, OutputVext, cfg.output_vext_type))
        self.cfg_clock.set(label(CLOCK_LABELS, ClockType, cfg.clock_type))
        self.cfg_ob.set(label(OB_UPDATE_LABELS, OBUpdateType, cfg.ob_update_type))
        self.cfg_buzzer.set(1 if cfg.buzzer_enable else 0)
        self._limit_enable_value = bool(cfg.limit_number_enable)
        self._render_limit_enable()
        self.cfg_limit_number.set(str(cfg.limit_number))
        self.cfg_auto.set(1 if cfg.target_auto_enable else 0)
        self.cfg_in_debounce.set(str(cfg.target_auto_in_debounce))
        self.cfg_out_debounce.set(str(cfg.target_auto_out_debounce))
        self.cfg_disable_power.set(1 if cfg.disable_power_ap else 0)
        self.cfg_run_ap.set(1 if cfg.run_ap else 0)
        self.cfg_power_on.set(str(cfg.power_on_debounce))
        self.cfg_power_off.set(str(cfg.power_off_debounce))
        try:
            reset_label = self._t(RESET_TYPE_LABELS[ResetType(cfg.reset_type)])
            self.cfg_reset_pin_combo["values"] = [
                self._t(label) for label in RESET_TYPE_LABELS.values()]
            self.cfg_reset_pin.set(reset_label)
        except (ValueError, KeyError):
            reset_pin = str(cfg.reset_type)
            self.cfg_reset_pin_combo["values"] = [
                self._t(label) for label in RESET_TYPE_LABELS.values()
            ] + [reset_pin]
            self.cfg_reset_pin.set(reset_pin)
            self._append_log(
                "warn",
                self._t("Unsupported reset pin control value: %s", reset_pin))

    def _read_config(self) -> None:
        def task():
            cfg = self.client.get_writer_config()
            self._post(lambda: self._apply_config(cfg))
        self._run(task)

    def _translated_value_map(self, mapping) -> dict:
        return {self._t(label): int(value) for value, label in mapping.items()}

    def _collect_int(self, var: tk.StringVar, name: str, maximum: int = 0xFFFF) -> int:
        try:
            value = int(var.get(), 0)
        except ValueError:
            raise ValueError(self._t("%s must be an integer", self._t(name)))
        if value < 0 or value > maximum:
            raise ValueError(
                self._t("%s must be between 0 and %d",
                        self._t(name), maximum))
        return value

    def _collect_config(self) -> WriterConfig:
        try:
            erase = self._translated_value_map(ERASE_TYPE_LABELS)[
                self.cfg_erase.get()]
            vext = self._translated_value_map(VEXT_LABELS)[
                self.cfg_vext.get()]
            clock = self._translated_value_map(CLOCK_LABELS)[
                self.cfg_clock.get()]
            ob = self._translated_value_map(OB_UPDATE_LABELS)[
                self.cfg_ob.get()]
        except KeyError as exc:
            raise ValueError(self._t("Invalid configuration item: %s", exc))
        reset_label = self.cfg_reset_pin.get()
        try:
            reset_type = self._translated_value_map(RESET_TYPE_LABELS)[
                reset_label]
        except KeyError:
            try:
                reset_type = int(reset_label, 0)
            except ValueError:
                raise ValueError(self._t(
                    "Invalid configuration item: %s", reset_label)) from None
            if not 0 <= reset_type <= 0xFF:
                raise ValueError(self._t(
                    "%s must be between 0 and %d",
                    self._t("reset pin control"), 0xFF))
        return WriterConfig(
            target_vendor=self.cfg_vendor.get(),
            target_series=self.cfg_series.get(),
            target_model=self.cfg_model.get(),
            erase_type=erase,
            output_vext_type=vext,
            clock_type=clock,
            buzzer_enable=1 if self.cfg_buzzer.get() else 0,
            ob_update_type=ob,
            limit_number_enable=1 if self.cfg_limit_enable.get() == self._t("On") else 0,
            limit_number=int(self.cfg_limit_number.get() or 0),
            target_auto_enable=1 if self.cfg_auto.get() else 0,
            target_auto_in_debounce=self._collect_int(
                self.cfg_in_debounce, "insertion debounce"),
            target_auto_out_debounce=self._collect_int(
                self.cfg_out_debounce, "removal debounce"),
            disable_power_ap=1 if self.cfg_disable_power.get() else 0,
            run_ap=1 if self.cfg_run_ap.get() else 0,
            power_on_debounce=self._collect_int(
                self.cfg_power_on, "power-on debounce"),
            power_off_debounce=self._collect_int(
                self.cfg_power_off, "power-off debounce"),
            reset_type=reset_type,
        )

    def _write_config(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            cfg = self._collect_config()
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return

        def task():
            self.client.set_writer_config(cfg)
            new_cfg = self.client.get_writer_config()
            self._post(lambda: self._apply_config(new_cfg))
            self._post(lambda: self._append_log(
                "info", "Configuration updated"))
        self._run(task)

    def _set_baud(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            baud = int(self.new_baud_var.get())
        except ValueError:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("AT baud rate must be an integer"))
            return

        def task():
            self.client.set_baudrate(baud)
            self._post(lambda: self.baud_var.set(str(baud)))
            self._post(lambda: self._append_log(
                "info",
                self._t("AT baud rate switched to %d; host serial port synchronized",
                        baud)))
        self._run(task)

    # ==================================================================
    # Target chip
    # ==================================================================
    def _set_target_status(self, connected: bool, error: str = "") -> None:
        self._target_connected = connected
        self._target_error = error or ""
        self._target_state = "connected" if connected else "disconnected"
        self._render_target_status()

    def _target_connect(self) -> None:
        def task():
            self.client.target_connect()
            self._post(self._show_connect_sent)

        self._run(task)

    def _show_connect_sent(self) -> None:
        self._target_connected = None
        self._target_state = "sent"
        self._target_error = ""
        self._render_target_status()

    def _target_status(self) -> None:
        def task():
            connected = wait_target_connected(self.client, 5)
            error = "" if connected else self.client.last_error_text
            self._post(lambda: self._set_target_status(connected, error))
        self._run(task)

    def _target_id(self) -> None:
        def task():
            cid = self.client.target_get_id()
            self._post(lambda: self.target_id_var.set(cid.hex))
        self._run(task)

    def _target_reset(self) -> None:
        reset_by_label = self._translated_value_map(RESET_TYPE_LABELS)
        reset_type = reset_by_label.get(
            self.reset_type_var.get(), ResetType.HW_CORE_RESET)

        def task():
            self.client.target_reset(reset_type)
            self._post(lambda: self._set_target_status(
                False, "Reconnect required after reset"))
        self._run(task)

    def _parse_target_int(self, var: tk.StringVar, name: str) -> int:
        try:
            return int(var.get(), 0)
        except ValueError:
            raise ValueError(self._t(
                "%s must be an integer (0x prefix supported)", self._t(name)))

    def _read_memory(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            address = self._parse_target_int(self.read_addr_var, "address")
            size = self._parse_target_int(self.read_size_var, "length")
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if size <= 0:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Length must be greater than 0"))
            return

        def progress(processed, total):
            self._post(lambda p=processed, t=total: self._set_progress(
                self.read_progress, self.read_info_var, "Read", p, t))

        def task():
            data = self.client.target_read(address, size, progress)
            self._post(lambda: self._show_memory(address, data))

        self._set_progress(self.read_progress, self.read_info_var, "Read", 0, size)
        self._run(task)

    def _set_hex_buffer(self, widget, data: bytes, base: int = 0,
                        limit=None, notice=None) -> None:
        """Show bytes in the shared address/hex/ASCII buffer format."""
        display = data if limit is None else data[:limit]
        text = hexdump(display, base)
        if notice:
            text = text + "\n" + notice if text else notice
        widget.configure(state="normal")
        widget.delete("1.0", "end")
        widget.insert("1.0", text)
        widget.configure(state="disabled")

    def _show_memory(self, address: int, data: bytes) -> None:
        self._last_read = (address, data)
        limit = 64 * 1024
        notice = None
        if len(data) > limit:
            notice = self._t(
                "... showing first %d bytes only (of %d bytes); save to a file for the full content",
                limit, len(data))
        self._set_hex_buffer(self.read_text, data, address, limit, notice)
        self.read_info_var.set("%d bytes @ 0x%08X" % (len(data), address))

    def _save_memory(self) -> None:
        if not self._last_read:
            messagebox.showinfo(
                self._t("No data"),
                self._t("Read the target memory first"))
            return
        address, data = self._last_read
        path = filedialog.asksaveasfilename(
            title=self._t("Save target memory"), defaultextension=".bin",
            initialfile="memory_%08X.bin" % address,
            filetypes=[
                (self._t("Binary files"), "*.bin"),
                (self._t("All files"), "*.*"),
            ],
        )
        if path:
            Path(path).write_bytes(data)
            self._append_log(
                "info", self._t("Saved %d bytes to %s", len(data), path))

    def _on_write_file_changed(self, *_args) -> None:
        if not hasattr(self, "write_addr_entry"):
            return
        suffix = Path(self.write_file_var.get()).suffix.lower()
        self.write_addr_entry.configure(
            state="disabled" if suffix in (".hex", ".ihx") else "normal")

    def _browse_write_file(self) -> None:
        path = filedialog.askopenfilename(
            title=self._t("Select a file to write"),
            filetypes=[
                (self._t("HEX files"), "*.hex *.ihx"),
                (self._t("Binary files"), "*.bin *.img"),
                (self._t("All files"), "*.*"),
            ],
        )
        if path:
            self.write_file_var.set(path)

    def _write_memory(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        path = Path(self.write_file_var.get())
        if not path.is_file():
            messagebox.showerror(
                self._t("File error"),
                self._t("Select a valid file"))
            return

        is_hex = path.suffix.lower() in (".hex", ".ihx")
        if is_hex:
            try:
                image = parse_intel_hex(path)
            except (OSError, HexError) as exc:
                messagebox.showerror(
                    self._t("File error"),
                    self._t("Invalid HEX file: %s", exc))
                return
            segments = image.segments
            total = image.total_size
            if not total:
                messagebox.showerror(
                    self._t("File error"),
                    self._t("File is empty"))
                return
            confirm_text = self._t(
                "HEX file contains %d segment(s), %d bytes; addresses are taken from the file.\nContinue?",
                len(segments), total)
        else:
            try:
                address = self._parse_target_int(self.write_addr_var, "address")
            except ValueError as exc:
                messagebox.showerror(self._t("Invalid parameter"), str(exc))
                return
            data = path.read_bytes()
            if not data:
                messagebox.showerror(
                    self._t("File error"),
                    self._t("File is empty"))
                return
            segments = [(address, data)]
            total = len(data)
            confirm_text = self._t(
                "About to write to 0x%08X, %d bytes; target chip data will be modified.\nContinue?",
                address, total)

        if not messagebox.askyesno(self._t("Confirm write"), confirm_text):
            return

        verify = bool(self.write_verify_var.get())
        prepare = bool(self.write_prepare_var.get())

        def progress_for(base):
            def progress(processed, segment_total):
                self._post(lambda p=base + processed, t=total: self._set_progress(
                    self.write_progress, self.write_status_var, "Write", p, t))
            return progress

        def task():
            if prepare:
                self.client.target_write_prepare(total)
            written = 0
            for segment_address, segment_data in segments:
                self.client.target_write(
                    segment_address, segment_data, prepare=False,
                    progress=progress_for(written))
                written += len(segment_data)
            self._post(lambda: self._set_progress(
                self.write_progress, self.write_status_var,
                "Write", total, total))
            if verify:
                self._post(lambda: self.write_status_var.set(
                    self._t("Verifying...")))
                for segment_address, segment_data in segments:
                    readback = self.client.target_read(
                        segment_address, len(segment_data))
                    if readback != segment_data:
                        offset = next(
                            (i for i, (a, b) in enumerate(
                                zip(readback, segment_data)) if a != b),
                            0)
                        raise PowerWriterATError(
                            ATError.TARGET_WRITE,
                            self._t(
                                "Verification failed: data mismatch at offset 0x%X",
                                segment_address + offset))
                self._post(lambda: self.write_status_var.set(
                    self._t("Write and verify passed (%d bytes)", total)))
            else:
                self._post(lambda: self.write_status_var.set(
                    self._t("Write completed (%d bytes)", total)))
            if is_hex:
                self._post(lambda: self._append_log(
                    "info",
                    self._t("Write complete: %d segment(s), %d bytes",
                            len(segments), total)))

        self._set_progress(
            self.write_progress, self.write_status_var, "Write", 0, total)
        self._run(task)

    def _write_prepare_only(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        initial = 1
        path = Path(self.write_file_var.get())
        if path.is_file():
            if path.suffix.lower() in (".hex", ".ihx"):
                try:
                    initial = max(1, parse_intel_hex(path).total_size)
                except (OSError, HexError) as exc:
                    messagebox.showerror(
                        self._t("File error"),
                        self._t("Invalid HEX file: %s", exc))
                    return
            else:
                initial = max(1, path.stat().st_size)
        total = simpledialog.askinteger(
            self._t("Send write prepare"),
            self._t("Total number of bytes to write:"),
            minvalue=1, initialvalue=initial, parent=self.root)
        if total is None:
            return
        self.write_status_var.set(self._t("Sending write prepare..."))
        self._run(lambda: self.client.target_write_prepare(total))

    def _erase_chip(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        if not messagebox.askyesno(
                self._t("Confirm erase"),
                self._t("This performs a full chip erase; target chip data will be lost.\nContinue?")):
            return
        self._run(lambda: self.client.target_erase(10000))

    def _erase_sector(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            address = self._parse_target_int(self.erase_addr_var, "sector address")
            size = self._parse_target_int(self.erase_size_var, "sector length")
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if not messagebox.askyesno(
                self._t("Confirm erase"),
                self._t("About to erase the sector at 0x%08X, 0x%X bytes.\nContinue?",
                        address, size)):
            return
        self._run(lambda: self.client.target_erase_sector(address, size, 10000))

    def _read_ob(self) -> None:
        def task():
            ob = self.client.target_read_ob()
            text = self._t("%d bytes: %s", len(ob.data),
                           " ".join("%02X" % b for b in ob.data))
            self._post(lambda t=text: self.ob_label.configure(text=t))
        self._run(task)

    def _write_vendor_ob(self) -> None:
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to write the vendor default OptionByte. Continue?")):
            return
        self._run(lambda: self.client.target_write_vendor_ob())

    def _write_user_ob(self) -> None:
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to write the user OptionByte. Continue?")):
            return
        self._run(lambda: self.client.target_write_user_ob())

    def _factory_sram(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to run the factory SRAM firmware. Continue?")):
            return
        self._run(lambda: self.client.factory_run_sram_fw())

    def _factory_flash(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to run the factory Flash firmware. Continue?")):
            return
        self._run(lambda: self.client.factory_run_flash_fw())

    # ==================================================================
    # Offline project
    # ==================================================================
    def _project_refresh(self) -> None:
        def task():
            info = self.client.project_info()
            self._post(lambda: self._apply_project_info(info))
        self._run(task)

    def _set_project_detail(self, lines: list[str]) -> None:
        """Show project details one item per line in a bounded text area."""
        text = "\n".join(lines)
        self.proj_detail_var.set(text)
        max_visible = 7
        visible = min(max(len(lines), 1), max_visible)
        self.proj_detail_text.configure(state="normal", height=visible)
        self.proj_detail_text.delete("1.0", "end")
        self.proj_detail_text.insert("1.0", text)
        self.proj_detail_text.configure(state="disabled")
        self.proj_detail_text.yview_moveto(0.0)
        if len(lines) > max_visible:
            self.proj_detail_scroll.grid(row=0, column=1, sticky="ns",
                                         padx=(4, 0))
        else:
            self.proj_detail_scroll.grid_remove()

    def _apply_project_info(self, info) -> None:
        self._proj_active_state = bool(info.active)
        self._render_project_state()
        self.proj_size_var.set(self._t("%d bytes", info.size))
        self.proj_crc_var.set("0x%08X" % info.crc32)
        if getattr(info, "legacy", False):
            self._set_project_detail(["-"])
            return
        lines = [
            "%s %s" % (self._t("Project name:"),
                       info.project_name or "-"),
            "%s: %s" % (self._t("Project readback"),
                        self._t("Enabled (password excluded)")
                        if info.disable_readable else self._t("Disabled")),
            "%s: 0x%08X" % (self._t("Option byte checksum"),
                            info.option_byte_checksum),
            "%s: %d" % (self._t("Firmware count"), info.firmwares_count),
            "%s: 0x%016X" % (self._t("Total checksum"), info.total_checksum),
        ]
        for index, firmware in enumerate(info.firmwares):
            lines.append(
                "Firmware[%d]: %s | addr=0x%08X | size=%d | "
                "CRC32=0x%08X | checksum=0x%016X" % (
                    index, firmware.firmware_name or "-",
                    firmware.flash_addr, firmware.flash_size,
                    firmware.origin_data_crc32,
                    firmware.origin_data_checksum))
        self._set_project_detail(lines)

    def _browse_project(self) -> None:
        path = filedialog.askopenfilename(
            title=self._t("Select offline project"),
            filetypes=[
                (self._t("PowerWriter project"), "*.pkg"),
                (self._t("All files"), "*.*"),
            ],
        )
        if path:
            self.proj_file_var.set(path)
            if not self.proj_name_var.get():
                self.proj_name_var.set(Path(path).name)

    def _project_load(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        path = Path(self.proj_file_var.get())
        if not path.is_file():
            messagebox.showerror(
                self._t("File error"),
                self._t("Select a valid project file"))
            return
        name = self.proj_name_var.get().strip() or path.name
        data = path.read_bytes()
        if not messagebox.askyesno(
                self._t("Confirm load"),
                self._t("About to load project %s (%d bytes) to the writer. Continue?",
                        name, len(data))):
            return

        password = self.proj_password_var.get()
        encoding = self.proj_encoding_var.get()

        def progress(processed, total):
            self._post(lambda p=processed, t=total: self._set_progress(
                self.project_progress, self.project_status_var, "Load project", p, t))

        def task():
            self.client.project_load(
                name, data,
                password=password,
                progress=progress,
                name_encoding=encoding,
            )
            self._post(lambda: self._set_progress(
                self.project_progress, self.project_status_var,
                "Load project", len(data), len(data)))
            info = self.client.project_info()
            self._post(lambda: self._apply_project_info(info))

        self._set_progress(self.project_progress, self.project_status_var,
                           "Load project", 0, len(data))
        self._run(task)

    def _project_disable(self) -> None:
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to disable the offline project on the writer. Continue?")):
            return
        def task():
            self.client.project_disable()
            info = self.client.project_info()
            self._post(lambda: self._apply_project_info(info))
        self._run(task)

    def _offline_start(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        if not messagebox.askyesno(
                self._t("Confirm"),
                self._t("About to start an offline write (this erases/writes the target chip). Continue?")):
            return
        self._start_offline_and_poll(lambda: self.client.offline_start())

    def _start_offline_and_poll(self, start_call) -> None:
        self.offline_stop.clear()
        self.offline_status_var.set(self._t("Starting..."))
        self.offline_progress.configure(value=0, maximum=100)

        def task():
            start_call()
            self._post(lambda: self.offline_status_var.set(
                self._t("Offline write started")))
            deadline = time.monotonic() + 180.0
            while not self.offline_stop.is_set():
                if time.monotonic() >= deadline:
                    raise TimeoutError(self._t(
                        "Timed out waiting for offline programming status"))
                status = self.client.offline_status()
                if status.failed:
                    self._post(lambda: self.offline_status_var.set(
                        self._t("Offline write failed")))
                    raise PowerWriterATError(
                        status.error_code,
                        self._t("Offline programming failed"))
                if status.state == OfflineState.OK:
                    self._post(lambda: self._offline_done(
                        "Offline write completed", 100))
                    self._post(lambda: self._append_log(
                        "info", "Offline write completed"))
                    return
                if status.progress and status.progress.total:
                    processed = status.progress.processed
                    total = status.progress.total
                    self._post(lambda p=processed, t=total:
                               self._offline_progress(p, t))
                else:
                    self._post(lambda: self.offline_status_var.set(
                        self._t("Offline write in progress...")))
                time.sleep(0.3)
            self._post(lambda: self.offline_status_var.set(
                self._t("Offline polling stopped")))
            self._post(lambda: self._append_log(
                "warn", "Offline polling stopped"))

        self._run(task)

    def _barcode_browse_image(self) -> None:
        path = filedialog.askopenfilename(
            title=self._t("Select a QR or barcode image"),
            filetypes=[
                (self._t("Image files"),
                 "*.png *.jpg *.jpeg *.bmp *.gif *.tif *.tiff"),
                (self._t("All files"), "*.*"),
            ])
        if not path:
            return
        try:
            code = decode_barcode_image(path)
        except BarcodeImageError as exc:
            messagebox.showerror(
                self._t("Barcode image"),
                self._t("Failed to decode image: %s", exc))
            return
        self.barcode_value_var.set(code)
        self._barcode_show_preview(path)
        self._append_log("info", "Decoded barcode from image: %s" % path)

    def _barcode_show_preview(self, path: str) -> None:
        # Use the already bundled OpenCV to support PNG, JPEG, BMP and TIFF;
        # Tk only receives the resized PNG.
        try:
            import base64
            import cv2
            import numpy as np

            data = np.fromfile(path, dtype=np.uint8)
            image = cv2.imdecode(data, cv2.IMREAD_COLOR)
            if image is None:
                raise ValueError("unsupported image")
            height, width = image.shape[:2]
            scale = min(
                1.0,
                200.0 / max(width, 1),
                150.0 / max(height, 1),
            )
            if scale < 1.0:
                image = cv2.resize(
                    image,
                    (max(1, int(width * scale)), max(1, int(height * scale))),
                    interpolation=cv2.INTER_AREA,
                )
            ok, encoded = cv2.imencode(".png", image)
            if not ok:
                raise ValueError("PNG encode failed")
            photo = tk.PhotoImage(
                data=base64.b64encode(encoded.tobytes()).decode("ascii"))
        except Exception:
            self.barcode_preview_label.configure(
                image="", text=self._t("Image preview is unavailable"))
            return
        self._barcode_preview_ref = photo
        self.barcode_preview_label.configure(image=photo, text="")

    def _barcode_clear(self) -> None:
        self.barcode_value_var.set("")
        self._barcode_preview_ref = None
        self.barcode_preview_label.configure(
            image="", text=self._t("No image selected"))

    def _barcode_start(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        code = self.barcode_value_var.get()
        if not code:
            messagebox.showwarning(
                self._t("Barcode value"),
                self._t("Barcode value is required"))
            return
        try:
            address = self._collect_int(
                self.barcode_address_var, "Address:", 0xFFFFFFFF)
            align_to = self._collect_int(
                self.barcode_align_to_var, "Align to bytes:", 0xFFFF)
            padding = self._collect_int(
                self.barcode_padding_var, "Padding byte:", 0xFF)
        except ValueError as exc:
            messagebox.showerror(self._t("Barcode value"), str(exc))
            return

        type_by_label = self._translated_value_map(BARCODE_VALUE_TYPE_LABELS)
        value_type = type_by_label.get(
            self.barcode_type_var.get(), BarcodeValueType.STRING_LITTLE)
        program_by_label = self._translated_value_map(BARCODE_PROGRAM_LABELS)
        programming_type = program_by_label.get(
            self.barcode_program_var.get(), BarcodeProgramType.WITH_OFFLINE)
        align_enable = self.barcode_align_var.get()

        display = code if len(code) <= 64 else code[:61] + "..."
        if 0x08000000 <= address < 0x08000100:
            confirm_text = self._t(
                "WARNING: the barcode address 0x%08X is inside the interrupt "
                "vector table and will corrupt the firmware. Continue anyway?",
                address)
        else:
            confirm_text = self._t(
                "Barcode write address: 0x%08X. Verify that it is outside the "
                "firmware image, the interrupt vector table and any area used "
                "by the project; writing to the wrong address will corrupt the "
                "firmware. Start offline programming with barcode %s? Continue?",
                address, display)
        if not messagebox.askyesno(self._t("Confirm"), confirm_text):
            return
        self._start_offline_and_poll(
            lambda: self.client.offline_start_with_barcode(
                code,
                value_type=value_type,
                programming_type=programming_type,
                write_address=address,
                align_enable=align_enable,
                align_to_bytes=align_to,
                align_padding_value=padding,
            ))

    def _offline_progress(self, processed: int, total: int) -> None:
        if total and processed > total:
            # Some firmware uses 0xFFFFFFFF as a "starting" sentinel.
            self.offline_progress.configure(maximum=max(total, 1), value=0)
            self.offline_status_var.set(self._t("Offline write: preparing..."))
            return
        percent = int(processed * 100 / total) if total else 0
        self.offline_progress.configure(maximum=total, value=processed)
        self.offline_status_var.set(
            "%s: %d%% (%d/%d)" % (self._t("Offline write"),
                                  percent, processed, total))

    def _offline_done(self, text: str, percent: int) -> None:
        self.offline_progress.configure(value=self.offline_progress["maximum"])
        self.offline_status_var.set(self._t(text))

    def _offline_stop_clicked(self) -> None:
        self.offline_stop.set()
        self._append_log("info", "Requested stop of offline status polling")

    def _offline_query(self) -> None:
        def task():
            status = self.client.offline_status()
            if status.failed:
                raise PowerWriterATError(
                    status.error_code,
                    self._t("Offline status query returned an error code (the device may not be writing)"))
            if status.state == OfflineState.OK:
                self._post(lambda: self._offline_done("Offline write completed", 100))
            elif status.progress and status.progress.total:
                processed, total = status.progress.processed, status.progress.total
                self._post(lambda p=processed, t=total: self._offline_progress(p, t))
            else:
                self._post(lambda: self.offline_status_var.set(
                    self._t("Status unknown")))
        self._run(task)

    def _project_switch(self) -> None:
        name = self.switch_name_var.get().strip()
        if not name:
            messagebox.showwarning(
                self._t("Invalid parameter"),
                self._t("Enter the project name"))
            return
        password = self.switch_password_var.get()
        reload_project = bool(self.switch_reload_var.get())
        encoding = self.proj_encoding_var.get()

        def task():
            self.client.project_switch(
                name,
                password=password,
                reload=reload_project,
                name_encoding=encoding,
            )
            self._post(lambda: self._project_switch_succeeded(name))
        self._run(task)

    def _project_switch_succeeded(self, name: str) -> None:
        text = self._t("Project switched successfully: %s", name)
        self.project_status_var.set(text)
        self._append_log("info", text)
        messagebox.showinfo(self._t("Project switched"), text)

    # ==================================================================
    # Broadcast
    # ==================================================================
    def _broadcast_send(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        raw = self.broadcast_text.get("1.0", "end").strip()
        if not raw:
            messagebox.showwarning(
                self._t("Invalid parameter"),
                self._t("Enter broadcast data"))
            return
        try:
            if self.broadcast_hex_var.get():
                data = bytes.fromhex(raw.replace(",", " ").replace("0x", ""))
            else:
                data = raw.encode("utf-8")
        except ValueError as exc:
            messagebox.showerror(
                self._t("Data format error"),
                self._t("Invalid hex format: %s", exc))
            return
        first_direction = self._t(list(BROADCAST_DIR_LABELS.values())[0])
        direction = (BroadcastDir.CDC2UART
                     if self.broadcast_dir_var.get() == first_direction
                     else BroadcastDir.UART2CDC)
        keep = bool(self.broadcast_keep_var.get())
        wait = bool(self.broadcast_wait_var.get())

        def task():
            response = self.client.broadcast(
                data, direction=direction, keep_frame=keep, wait_rsp=wait)
            if response is None:
                self._post(lambda: self._show_broadcast_response(None))
            else:
                self._post(lambda r=response: self._show_broadcast_response(r))

        self._run(task)

    def _show_broadcast_response(self, response) -> None:
        self.broadcast_response.configure(state="normal")
        self.broadcast_response.delete("1.0", "end")
        if response is None:
            self.broadcast_response.insert(
                "1.0", self._t("No response (sent successfully)"))
        else:
            text = self._t(
                "Direction: %d, keep AT frame: %s, data %d bytes",
                response.direction,
                self._t("Yes") if response.keep_frame else self._t("No"),
                len(response.data))
            text += "\n\n" + hexdump(response.data)
            self.broadcast_response.insert("1.0", text)
        self.broadcast_response.configure(state="disabled")

    # ==================================================================
    # I2C pass-through extension (chip-specific)
    # ==================================================================
    def _i2c_current_write_data(self) -> bytes:
        """Return loaded-file bytes or the directly entered hex bytes."""
        raw = self.i2c_write_hex_text.get("1.0", "end")
        if self._i2c_loaded_data is not None and not raw.strip():
            return self._i2c_loaded_data
        if self._i2c_loaded_data is not None and raw.strip():
            self._i2c_loaded_data = None
        return parse_hex_bytes(raw)

    def _i2c_page_count_of(self, data_length: int) -> int:
        if data_length <= 0:
            return 1
        page = POWERWRITER_AT_I2C_PAGE_SIZE
        return max(1, (data_length + page - 1) // page)

    def _refresh_i2c_write_buffer(self) -> None:
        if not hasattr(self, "i2c_write_buffer_text"):
            return
        data = self._i2c_buffer_data
        page_count = self._i2c_page_count_of(len(data))
        page = min(max(self._i2c_page_index, 0), page_count - 1)
        self._i2c_page_index = page
        self._i2c_page_count_pages = page_count
        start = page * POWERWRITER_AT_I2C_PAGE_SIZE
        chunk = data[start:start + POWERWRITER_AT_I2C_PAGE_SIZE]
        self._set_hex_buffer(self.i2c_write_buffer_text, chunk, start)
        self._i2c_page_syncing = True
        try:
            self.i2c_page_scale.configure(to=max(0, page_count - 1))
            self.i2c_page_var.set(float(page))
        finally:
            self._i2c_page_syncing = False
        self.i2c_page_label_var.set(
            self._t("Page %d / %d", page + 1, page_count))
        if page_count > 1:
            self.i2c_page_scale.state(["!disabled"])
            self.i2c_page_prev_button.configure(state="normal")
            self.i2c_page_next_button.configure(state="normal")
        else:
            self.i2c_page_scale.state(["disabled"])
            self.i2c_page_prev_button.configure(state="disabled")
            self.i2c_page_next_button.configure(state="disabled")

    def _i2c_set_page(self, page: int) -> None:
        page_count = self._i2c_page_count_of(len(self._i2c_buffer_data))
        page = max(0, min(int(page), page_count - 1))
        if page == self._i2c_page_index:
            return
        self._i2c_page_index = page
        self._refresh_i2c_write_buffer()

    def _i2c_prev_page(self) -> None:
        self._i2c_set_page(self._i2c_page_index - 1)

    def _i2c_next_page(self) -> None:
        self._i2c_set_page(self._i2c_page_index + 1)

    def _on_i2c_page_scale(self, value) -> None:
        if self._i2c_page_syncing:
            return
        try:
            page = int(round(float(value)))
        except (TypeError, ValueError):
            return
        self._i2c_set_page(page)

    def _update_i2c_write_data_info(self, reset_page: bool = True) -> None:
        if not hasattr(self, "i2c_write_hex_text"):
            return
        try:
            data = self._i2c_current_write_data()
        except ValueError as exc:
            self.i2c_write_data_info_var.set(
                self._t("Invalid hex format: %s", self._t(str(exc))))
            self._i2c_buffer_data = b""
            if reset_page:
                self._i2c_page_index = 0
            self._refresh_i2c_write_buffer()
            return
        self.i2c_write_data_info_var.set(self._t("%d bytes", len(data)))
        self._i2c_buffer_data = bytes(data)
        if reset_page:
            self._i2c_page_index = 0
        self._refresh_i2c_write_buffer()

    def _on_i2c_write_data_changed(self, _event=None) -> None:
        widget = self.i2c_write_hex_text
        if not widget.edit_modified():
            return
        widget.edit_modified(False)
        if self._i2c_updating_input:
            return
        self._i2c_loaded_data = None
        self._update_i2c_write_data_info()

    def _parse_i2c_common(self) -> tuple[int, int, int, int, int, bool, int]:
        """Parse and validate shared I2C parameters on the Tk thread."""
        slave = self._parse_target_int(self.i2c_slave_var, "Slave address")
        access_address = (
            POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS
            if not self.i2c_access_address_var.get().strip()
            else self._parse_target_int(
                self.i2c_access_address_var, "Access address"))
        access_address_length = (
            POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH
            if not self.i2c_access_address_length_var.get().strip()
            else self._parse_target_int(
                self.i2c_access_address_length_var, "Access address length"))
        clock_khz = (
            POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ
            if not self.i2c_clock_var.get().strip()
            else self._parse_target_int(self.i2c_clock_var, "Clock"))
        timeout_ms = (
            POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS
            if not self.i2c_timeout_var.get().strip()
            else self._parse_target_int(self.i2c_timeout_var, "Timeout"))
        index = (
            POWERWRITER_AT_I2C_INDEX_DEFAULT
            if not self.i2c_index_var.get().strip()
            else self._parse_target_int(self.i2c_index_var, "Device index"))
        ten_bit = bool(self.i2c_ten_bit_var.get())
        if ten_bit:
            if not 0 <= slave <= 0x3FF:
                raise ValueError(self._t(
                    "10-bit I2C slave address must be 0x000..0x3FF"))
        elif not 0 <= slave <= 0x7F:
            raise ValueError(self._t(
                "7-bit I2C slave address must be 0x00..0x7F"))
        if not 0 <= access_address_length <= POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES:
            raise ValueError(self._t(
                "I2C access address length must be 0..%d",
                POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES))
        if access_address_length > 0:
            maximum = (1 << (access_address_length * 8)) - 1
            if not 0 <= access_address <= maximum:
                raise ValueError(self._t(
                    "I2C access address does not fit in %d byte(s)",
                    access_address_length))
        if not 0 <= clock_khz <= POWERWRITER_AT_I2C_CLOCK_MAX_KHZ:
            raise ValueError(self._t(
                "I2C clock must be 0..%d kHz",
                POWERWRITER_AT_I2C_CLOCK_MAX_KHZ))
        if not 0 <= timeout_ms <= POWERWRITER_AT_I2C_TIMEOUT_MAX_MS:
            raise ValueError(self._t(
                "I2C timeout must be 0..%d ms",
                POWERWRITER_AT_I2C_TIMEOUT_MAX_MS))
        if not 0 <= index <= POWERWRITER_AT_I2C_INDEX_MAX:
            raise ValueError(self._t(
                "I2C index must be 0..0x%X", POWERWRITER_AT_I2C_INDEX_MAX))
        return (slave, access_address, access_address_length, clock_khz,
                timeout_ms, ten_bit, index)

    def _i2c_load_write_file(self) -> None:
        if self.busy:
            messagebox.showinfo(
                self._t("Please wait"),
                self._t("The previous operation has not finished"))
            return
        path = filedialog.askopenfilename(
            title=self._t("Select I2C write data file"),
            filetypes=[
                (self._t("Binary files"), "*.bin *.img"),
                (self._t("All files"), "*.*"),
            ],
        )
        if not path:
            return
        try:
            data = Path(path).read_bytes()
        except OSError as exc:
            messagebox.showerror(
                self._t("File error"),
                self._t("Failed to read file: %s", exc))
            return
        if not data:
            messagebox.showerror(
                self._t("File error"), self._t("File is empty"))
            return
        self._i2c_updating_input = True
        self.i2c_write_hex_text.delete("1.0", "end")
        self.i2c_write_hex_text.edit_modified(False)
        self._i2c_updating_input = False
        self._i2c_loaded_data = data
        self._update_i2c_write_data_info(reset_page=True)
        self._append_log(
            "info", self._t("Loaded %d bytes from %s", len(data), path))

    def _i2c_write(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            (slave, access_address, access_address_length, clock_khz,
             timeout_ms, ten_bit, index) = self._parse_i2c_common()
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        loaded_file = (
            self._i2c_loaded_data is not None and
            not self.i2c_write_hex_text.get("1.0", "end").strip())
        try:
            data = self._i2c_current_write_data()
        except ValueError as exc:
            messagebox.showerror(
                self._t("Data format error"),
                self._t("Invalid hex format: %s", self._t(str(exc))))
            return
        write_length_text = self.i2c_write_length_var.get().strip()
        if write_length_text:
            try:
                write_length = int(write_length_text, 0)
            except ValueError:
                messagebox.showerror(
                    self._t("Invalid parameter"),
                    self._t("%s must be an integer (0x prefix supported)",
                            self._t("Write length")))
                return
            if loaded_file:
                if not 0 <= write_length <= len(data):
                    messagebox.showerror(
                        self._t("Invalid parameter"),
                        self._t("Write length must be 0..%d", len(data)))
                    return
            else:
                if not 0 <= write_length <= POWERWRITER_AT_I2C_PAGE_SIZE:
                    messagebox.showerror(
                        self._t("Invalid parameter"),
                        self._t("Write length must be 0..%d",
                                POWERWRITER_AT_I2C_PAGE_SIZE))
                    return
                if write_length > len(data):
                    messagebox.showerror(
                        self._t("Invalid parameter"),
                        self._t(
                            "Write length must not exceed the input data (%d bytes)",
                            len(data)))
                    return
            data = data[:write_length]
        elif not loaded_file and len(data) > POWERWRITER_AT_I2C_PAGE_SIZE:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("I2C write data must be at most %d bytes",
                        POWERWRITER_AT_I2C_PAGE_SIZE))
            return
        flags = int(I2cFlag.TEN_BIT_ADDRESS) if ten_bit else 0
        payload = bytes(data)
        page = POWERWRITER_AT_I2C_PAGE_SIZE
        chunks = [payload[offset:offset + page]
                  for offset in range(0, len(payload), page)] or [b""]
        self.i2c_write_status_var.set("")

        def task():
            try:
                for chunk in chunks:
                    self.client.i2c_write(
                        slave, chunk, access_address=access_address,
                        access_address_length=access_address_length,
                        flags=flags, clock_khz=clock_khz,
                        timeout_ms=timeout_ms, index=index)
            except Exception:
                self._post(lambda: self.i2c_write_status_var.set(
                    self._t("I2C write failed")))
                raise
            self._post(lambda: self._i2c_write_succeeded(len(payload)))

        self._run(task)

    def _i2c_write_succeeded(self, byte_count: int) -> None:
        message = self._t("I2C write completed (%d bytes)", byte_count)
        self.i2c_write_status_var.set(message)
        self._append_log("info", message)

    def _i2c_read(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            (slave, access_address, access_address_length, clock_khz,
             timeout_ms, ten_bit, index) = self._parse_i2c_common()
            length = self._parse_target_int(
                self.i2c_read_length_var, "Read length")
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if not 1 <= length <= POWERWRITER_AT_I2C_PAGE_SIZE:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Read length must be 1..%d",
                        POWERWRITER_AT_I2C_PAGE_SIZE))
            return
        flags = int(I2cFlag.TEN_BIT_ADDRESS) if ten_bit else 0
        if self.i2c_repeated_start_var.get():
            flags |= int(I2cFlag.REPEATED_START)
        self.i2c_read_info_var.set("")

        def task():
            try:
                data = self.client.i2c_read(
                    slave, length, access_address=access_address,
                    access_address_length=access_address_length, flags=flags,
                    clock_khz=clock_khz, timeout_ms=timeout_ms,
                    index=index)
            except Exception:
                self._post(lambda: self.i2c_read_info_var.set(
                    self._t("I2C read failed")))
                raise
            self._post(lambda d=data: self._show_i2c_read(
                slave, access_address, d))

        self._run(task)

    def _show_i2c_read(self, slave_address: int,
                       access_address: int, data: bytes) -> None:
        self._last_i2c_read = bytes(data)
        self._set_hex_buffer(
            self.i2c_read_text, self._last_i2c_read, access_address)
        message = self._t("I2C read completed (%d bytes)", len(data))
        self.i2c_read_info_var.set(message)
        self._append_log("info", message)
        self._update_conn_buttons()

    def _save_i2c_read(self) -> None:
        if not self._last_i2c_read:
            messagebox.showinfo(
                self._t("No data"),
                self._t("Read the I2C data first"))
            return
        data = self._last_i2c_read
        path = filedialog.asksaveasfilename(
            title=self._t("Save I2C read data"), defaultextension=".bin",
            initialfile="i2c_read.bin",
            filetypes=[
                (self._t("Binary files"), "*.bin"),
                (self._t("All files"), "*.*"),
            ],
        )
        if not path:
            return
        try:
            Path(path).write_bytes(data)
        except OSError as exc:
            messagebox.showerror(
                self._t("File error"),
                self._t("Failed to save file: %s", exc))
            return
        self._append_log(
            "info", self._t("Saved %d bytes to %s", len(data), path))

    # ==================================================================
    # Target checksum extension (chip-specific)
    # ==================================================================
    def _render_checksum_status(self) -> None:
        self.checksum_status_var.set(
            self._t(self._checksum_status_template, *self._checksum_status_args))

    def _set_checksum_status(self, template: str, *args) -> None:
        self._checksum_status_template = template
        self._checksum_status_args = args
        self._render_checksum_status()

    def _target_checksum_read(self) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            timeout_ms = (
                POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS
                if not self.checksum_timeout_var.get().strip()
                else self._parse_target_int(self.checksum_timeout_var, "Timeout"))
            index = (
                POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT
                if not self.checksum_index_var.get().strip()
                else self._parse_target_int(
                    self.checksum_index_var, "Device index"))
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if not 0 <= timeout_ms <= POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target checksum timeout must be 0..%d ms",
                        POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS))
            return
        if not 0 <= index <= POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target checksum index must be 0..0x%X",
                        POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX))
            return
        effective_timeout = (
            timeout_ms if timeout_ms
            else POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS)
        self._target_checksum_value = None
        self.checksum_value_var.set("-")
        self.checksum_bytes_var.set("-")
        self._set_checksum_status("Reading...")

        def task():
            try:
                checksum = self.client.target_read_checksum(
                    timeout_ms=timeout_ms, index=index)
            except Exception:
                self._post(lambda: self._set_checksum_status(
                    "Target checksum read failed"))
                raise
            self._post(
                lambda value=checksum, timeout=effective_timeout, idx=index:
                self._target_checksum_succeeded(value, timeout, idx))

        self._run(task)

    def _target_checksum_succeeded(self, checksum: int,
                                   effective_timeout: int, index: int) -> None:
        value = int(checksum) & 0xFFFFFFFF
        self._target_checksum_value = value
        self.checksum_value_var.set("0x%08X" % value)
        self.checksum_bytes_var.set(
            " ".join("%02X" % byte for byte in struct.pack("<I", value)))
        template = ("Target checksum complete: 0x%08X "
                    "(timeout=%d ms, index=%u)")
        self._set_checksum_status(template, value, effective_timeout, index)
        self._append_log(
            "info", self._t(template, value, effective_timeout, index))

    # ==================================================================
    # Target action extension (chip-specific)
    # ==================================================================
    def _render_action_status(self) -> None:
        self.action_status_var.set(
            self._t(self._action_status_template, *self._action_status_args))

    def _set_action_status(self, template: str, *args) -> None:
        self._action_status_template = template
        self._action_status_args = args
        self._render_action_status()

    def _action_connection_ready(self) -> bool:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return False
        return True

    def _parse_action_common(self):
        """Parse and validate the timeout/index shared by action commands."""
        try:
            timeout_ms = (
                POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS
                if not self.action_timeout_var.get().strip()
                else self._parse_target_int(self.action_timeout_var, "Timeout"))
            index = (
                POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT
                if not self.action_index_var.get().strip()
                else self._parse_target_int(
                    self.action_index_var, "Device index"))
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return None
        if not 0 <= timeout_ms <= POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target action timeout must be 0..%d ms",
                        POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS))
            return None
        if not 0 <= index <= POWERWRITER_AT_TARGET_ACTION_INDEX_MAX:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target action index must be 0..0x%X",
                        POWERWRITER_AT_TARGET_ACTION_INDEX_MAX))
            return None
        return timeout_ms, index

    def _power_on_reset(self) -> None:
        if not self._action_connection_ready():
            return
        parsed = self._parse_action_common()
        if parsed is None:
            return
        timeout_ms, index = parsed
        effective_timeout = (
            timeout_ms if timeout_ms
            else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        self._set_action_status("Running...")

        def task():
            try:
                self.client.target_power_on_reset(
                    timeout_ms=timeout_ms, index=index)
            except Exception:
                self._post(lambda: self._set_action_status("PowerOnReset failed"))
                raise
            self._post(
                lambda: self._power_on_reset_succeeded(
                    effective_timeout, index))

        self._run(task)

    def _power_on_reset_succeeded(self, effective_timeout: int,
                                  index: int) -> None:
        template = "PowerOnReset complete: timeout=%d ms, index=%u"
        self._set_action_status(template, effective_timeout, index)
        self._append_log(
            "info", self._t(template, effective_timeout, index))

    def _enter_test_mode(self) -> None:
        if not self._action_connection_ready():
            return
        parsed = self._parse_action_common()
        if parsed is None:
            return
        timeout_ms, index = parsed
        try:
            mode = (
                POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT
                if not self.action_mode_var.get().strip()
                else self._parse_target_int(self.action_mode_var, "Mode"))
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if not 0 <= mode <= 0xFFFFFFFF:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target action mode must be 0..0xFFFFFFFF"))
            return
        effective_timeout = (
            timeout_ms if timeout_ms
            else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        self._set_action_status("Running...")

        def task():
            try:
                self.client.target_enter_test_mode(
                    timeout_ms=timeout_ms, index=index, mode=mode)
            except Exception:
                self._post(
                    lambda: self._set_action_status("Enter test mode failed"))
                raise
            self._post(
                lambda: self._enter_test_mode_succeeded(
                    mode, effective_timeout, index))

        self._run(task)

    def _enter_test_mode_succeeded(self, mode: int, effective_timeout: int,
                                   index: int) -> None:
        template = (
            "Enter test mode complete: mode=%u, timeout=%d ms, index=%u")
        self._set_action_status(template, mode, effective_timeout, index)
        self._append_log(
            "info", self._t(template, mode, effective_timeout, index))

    def _bus_recover(self) -> None:
        if not self._action_connection_ready():
            return
        parsed = self._parse_action_common()
        if parsed is None:
            return
        timeout_ms, index = parsed
        try:
            bus = (
                POWERWRITER_AT_BUS_RECOVER_BUS_I2C
                if not self.action_bus_var.get().strip()
                else self._parse_target_int(self.action_bus_var, "Bus"))
            scl_pulses = (
                POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES
                if not self.action_scl_pulses_var.get().strip()
                else self._parse_target_int(
                    self.action_scl_pulses_var, "SCL pulses"))
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if not 0 <= bus <= 0xFFFFFFFF:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target action bus must be 0..0xFFFFFFFF"))
            return
        if not 0 <= scl_pulses <= POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES:
            messagebox.showerror(
                self._t("Invalid parameter"),
                self._t("Target action SCL pulses must be 0..%d",
                        POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES))
            return
        effective_timeout = (
            timeout_ms if timeout_ms
            else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        effective_pulses = (
            scl_pulses if scl_pulses
            else POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES)
        self._set_action_status("Running...")

        def task():
            try:
                self.client.bus_recover(
                    timeout_ms=timeout_ms, index=index, bus=bus,
                    scl_pulses=scl_pulses)
            except Exception:
                self._post(lambda: self._set_action_status("Bus recover failed"))
                raise
            self._post(
                lambda: self._bus_recover_succeeded(
                    bus, effective_pulses, effective_timeout, index))

        self._run(task)

    def _bus_recover_succeeded(self, bus: int, effective_pulses: int,
                               effective_timeout: int, index: int) -> None:
        template = (
            "Bus recover complete: bus=%u, scl-pulses=%u, "
            "timeout=%d ms, index=%u")
        self._set_action_status(
            template, bus, effective_pulses, effective_timeout, index)
        self._append_log(
            "info",
            self._t(template, bus, effective_pulses, effective_timeout, index))

    # ==================================================================
    # Sample workflow
    # ==================================================================
    def _edit_workflow_settings(self) -> None:
        if self.busy:
            messagebox.showinfo(
                self._t("Please wait"),
                self._t("An operation is in progress; cannot change settings right now"))
            return
        dialog = BatchTestSettingsDialog(
            self.root, self._t, self.workflow_settings)
        if dialog.result is not None:
            self.workflow_settings = dialog.result
            self._append_log(
                "info", self._t("Batch test settings saved"))

    def _run_demo(self, destructive: bool) -> None:
        if self.client is None or not self.client.is_open:
            messagebox.showwarning(
                self._t("Not connected"),
                self._t("Connect the PowerWriter device first"))
            return
        try:
            self.workflow_settings.validate()
        except ValueError as exc:
            messagebox.showerror(self._t("Invalid parameter"), str(exc))
            return
        if destructive and not messagebox.askyesno(
                self._t("Confirm full workflow"),
                self._t(
                    "The full workflow erases and writes the target Flash, writes OptionByte and loads an offline project.\n"
                    "Target chip data will be lost. Continue?")):
            return

        self.demo_stop.clear()
        self.demo_status_var.set(self._t("Running..."))
        self.demo_progress.configure(value=0, maximum=100)

        def progress(label: str, processed: int, total: int) -> None:
            self._post(lambda l=label, p=processed, t=total: self._set_progress(
                self.demo_progress, self.demo_status_var, l, p, t))

        project_path = self.proj_file_var.get().strip() or str(DEFAULT_PROJECT)
        project_name = self.proj_name_var.get().strip()
        if not project_name:
            project_name = Path(project_path).name or DEFAULT_PROJECT_NAME
        project_password = self.proj_password_var.get()
        project_encoding = self.proj_encoding_var.get()

        def task():
            try:
                run_sample_workflow(
                    self.client,
                    destructive=destructive,
                    project_path=project_path,
                    project_name=project_name,
                    log=self._log_cb,
                    progress=progress,
                    should_stop=self.demo_stop.is_set,
                    settings=self.workflow_settings,
                    project_password=project_password,
                    project_name_encoding=project_encoding,
                )
            except InterruptedError:
                self._post(self._demo_stopped)
                return
            self._post(lambda: self.demo_status_var.set(self._t("Done")))

        self._run(task)

    def _demo_stop_clicked(self) -> None:
        self.demo_stop.set()
        self._append_log("info", "Requested stop of the sample workflow")

    def _demo_stopped(self) -> None:
        self.demo_status_var.set(self._t("Stopped"))
        self._append_log("warn", "Sample workflow stopped")

    # ==================================================================
    # Progress helpers / close
    # ==================================================================
    def _set_progress(self, bar: ttk.Progressbar, label_var: tk.StringVar,
                      name: str, processed: int, total: int) -> None:
        name = self._t(name)
        if total <= 0:
            bar.configure(maximum=1, value=0)
            label_var.set("%s: 0" % name)
            return
        bar.configure(maximum=total, value=processed)
        label_var.set("%s: %d%% (%d/%d)" % (name, int(processed * 100 / total),
                                            processed, total))

    def _on_close(self) -> None:
        if self.busy and not messagebox.askyesno(
                self._t("Operation in progress"),
                self._t("An operation is still running. Exit anyway?")):
            return
        if getattr(self, "_poll_after_id", None):
            try:
                self.root.after_cancel(self._poll_after_id)
            except Exception:
                pass
            self._poll_after_id = None
        try:
            if self.client is not None:
                self.client.close()
        except Exception:
            pass
        self.root.destroy()


def main() -> int:
    smoke_test = "--smoke-test" in sys.argv
    root = tk.Tk()
    if smoke_test:
        root.withdraw()
    try:
        app = PowerWriterGui(root, maximized=not smoke_test)
    except Exception as exc:
        messagebox.showerror(Translator().tr("Startup failed"), str(exc))
        root.destroy()
        return 1
    if smoke_test:
        root.update_idletasks()
        root.update()
        app._on_disconnect()
        root.destroy()
        return 0
    root.mainloop()
    return 0


if __name__ == "__main__":
    sys.exit(main())
