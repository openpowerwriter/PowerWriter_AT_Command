# -*- coding: utf-8 -*-
##
# @file    client.py
# @brief   High-level PowerWriter AT client built on the C bridge.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
PowerWriter AT client.

This class is an object-oriented wrapper around the ctypes bridge:
- opens/closes a serial port or a custom transport;
- exposes high-level methods mirroring powerwriter_at_api.h;
- provides chunked I/O, file-name encoding and progress callbacks.

AT framing, CRC32, AES128-CBC and timeout handling are implemented by the
C core library.
"""

from __future__ import annotations

import logging
import struct
import threading
import time
from typing import Callable, List, Optional, Union

from .constants import (
    ATError,
    BARCODE_MAX_STRING_SIZE,
    POWERWRITER_AT_I2C_CLOCK_MAX_KHZ,
    POWERWRITER_AT_I2C_INDEX_MAX,
    POWERWRITER_AT_I2C_PAGE_SIZE,
    POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES,
    POWERWRITER_AT_I2C_TIMEOUT_MAX_MS,
    POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS,
    POWERWRITER_AT_TARGET_ACTION_INDEX_MAX,
    POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS,
    POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS,
    POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX,
    POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS,
    POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES,
    POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES,
    PW_AT_DEFAULT_BAUDRATE,
    PW_MAX_FILE_NAME,
    PW_PACKAGE_SIZE,
    PW_PROJECT_PWD_SIZE,
    BarcodeProgramType,
    BarcodeValueType,
    BroadcastDir,
    I2cFlag,
    ResetType,
    SwitchReloadType,
    TargetActionStatus,
    TargetChecksumStatus,
    format_error,
)
from .errors import (
    PowerWriterATError,
    PowerWriterI2cError,
    PowerWriterTargetActionError,
    PowerWriterTargetChecksumError,
)
from .ffi import Bridge, load_library
from .utils import parse_aes_material
from .models import (
    BroadcastResponse,
    MemoryBlock,
    OfflineStatus,
    OptionByte,
    ProjectInfo,
    TargetChipID,
    WriterConfig,
    WriterInfo,
)

logger = logging.getLogger(__name__)

LogCallback = Callable[[str, str], None]       # (level, message)
ProgressCallback = Callable[[int, int], None]  # (processed, total)

_LOG_LEVELS = {
    "debug": logging.DEBUG,
    "info": logging.INFO,
    "warn": logging.WARNING,
    "error": logging.ERROR,
}


class PowerWriterAT:
    """PowerWriter AT client."""

    def __init__(
        self,
        encrypt: bool = False,
        log: Optional[LogCallback] = None,
        encrypt_key=None,
        encrypt_iv=None,
    ) -> None:
        self.encrypt = bool(encrypt)
        if encrypt_key is not None or encrypt_iv is not None:
            if not self.encrypt:
                raise ValueError(
                    "AES key/IV require encrypted communication to be enabled")
            if encrypt_key is None or encrypt_iv is None:
                raise ValueError("AES key and IV must be provided together")
            self.encrypt_key: Optional[bytes] = parse_aes_material(
                encrypt_key, "AES key")
            self.encrypt_iv: Optional[bytes] = parse_aes_material(
                encrypt_iv, "AES IV")
        else:
            self.encrypt_key = None
            self.encrypt_iv = None

        self.writer_info: Optional[WriterInfo] = None
        self.port: Optional[str] = None
        self.baudrate = PW_AT_DEFAULT_BAUDRATE

        self._log_cb = log
        self._lib = None
        self._bridge: Optional[Bridge] = None
        self._transport = None
        self._library_path = None
        self._op_lock = threading.RLock()

    # ------------------------------------------------------------------
    # Lifecycle
    # ------------------------------------------------------------------
    def __enter__(self) -> "PowerWriterAT":
        return self

    def __exit__(self, exc_type, exc, tb) -> None:
        self.close()

    @property
    def is_open(self) -> bool:
        return bool(
            self._bridge is not None and
            self._transport is not None and
            self._transport.is_open
        )

    @property
    def library_path(self):
        """Path of the loaded shared library (None before connecting)."""
        return self._library_path

    @property
    def library_version(self) -> int:
        """ABI version of the C binding library."""
        if self._lib is None:
            return 0
        return int(self._lib.powerwriter_at_bridge_version())

    def open_serial(
        self,
        port: str,
        baudrate: int = PW_AT_DEFAULT_BAUDRATE,
        on_error: Optional[Callable[[Exception], None]] = None,
    ) -> None:
        """Open a serial port. USB-CDC ignores baud rate; hardware UART defaults to 9600.

        A ``tcp://host:port`` address selects the simulator transport used by
        the cross-platform CLI comparison harness.
        """
        from .transport import SerialTransport, TcpTransport

        if port.startswith("tcp://"):
            endpoint = port[len("tcp://"):]
            try:
                host, port_text = endpoint.rsplit(":", 1)
                port_number = int(port_text)
            except ValueError as exc:
                raise PowerWriterATError(
                    ATError.PORT, "Invalid TCP endpoint: %s" % port) from exc
            with self._op_lock:
                self._open_transport(
                    lambda feed: TcpTransport(host, port_number, feed, on_error),
                    "tcp %s:%s" % (host, port_text),
                )
                self.port = port
                self.baudrate = int(baudrate)
            return

        with self._op_lock:
            self._open_transport(
                lambda feed: SerialTransport(port, baudrate, feed, on_error),
                "serial port %s @ %d" % (port, baudrate),
            )
            self.port = port
            self.baudrate = int(baudrate)

    def open_transport(
        self,
        factory: Callable[[Callable[[bytes], None]], object],
        description: str = "custom transport",
    ) -> None:
        """
        Use a custom transport (Bluetooth, TCP-to-serial, a test stub, ...).

        factory receives a feed(bytes) callback and returns a transport with:
        write(data), close(), an is_open property and optional set_baudrate(baud).
        """
        with self._op_lock:
            self._open_transport(factory, description)

    def _open_transport(self, factory, description: str) -> None:
        self.close()
        lib, path = load_library()
        self._lib = lib
        self._library_path = path

        bridge = Bridge(
            lib,
            self.encrypt,
            self._write_frame,
            self._on_event,
            library_path=path,
            encrypt_key=self.encrypt_key,
            encrypt_iv=self.encrypt_iv,
        )
        self._bridge = bridge
        try:
            self._transport = factory(bridge.feed)
        except Exception as exc:
            bridge.close()
            self._bridge = None
            raise PowerWriterATError(
                ATError.PORT, "Failed to open %s: %s" % (description, exc)
            ) from exc
        self._log("info", "Opened %s (C library: %s)" % (description, path))

    def close(self) -> None:
        with self._op_lock:
            if self._transport is not None:
                try:
                    self._transport.close()
                except Exception:
                    pass
            self._transport = None
            if self._bridge is not None:
                self._bridge.close()
            self._bridge = None

    # ------------------------------------------------------------------
    # Logging and callbacks
    # ------------------------------------------------------------------
    def _log(self, level: str, message: str) -> None:
        if self._log_cb:
            try:
                self._log_cb(level, message)
            except Exception:
                pass
        else:
            logger.log(_LOG_LEVELS.get(level, logging.INFO), message)

    def _write_frame(self, frame: bytes, timeout_ms: int) -> bool:
        transport = self._transport
        if transport is None or not transport.is_open:
            raise IOError("Transport is not open")
        command = -1
        if len(frame) >= 12:
            command = struct.unpack_from("<i", frame, 8)[0]
        self._log("debug", "TX AT frame %d bytes (cmd=0x%08X)"
                  % (len(frame), command & 0xFFFFFFFF))
        if command == 0xCA and len(frame) >= 295:
            # Debug-only view of the LoadProject header.
            size, crc = struct.unpack_from("<II", frame, 32)
            name = frame[40:295].split(b"\x00", 1)[0]
            self._log("debug",
                      "LoadProject header: password=%s size=%d crc=0x%08X name=%r"
                      % (frame[16:32].hex(), size, crc, name))
        transport.write(frame)
        return True

    def _on_event(self, event: int) -> None:
        if event == 2:
            self._log("debug", "AT event: communication error")
        elif event == 1:
            self._log("debug", "AT event: command received")
        else:
            self._log("debug", "AT event: %d" % event)

    def _require_open(self) -> None:
        if not self.is_open or self._bridge is None:
            raise PowerWriterATError(ATError.PORT, "Device is not connected")

    @property
    def last_error(self) -> int:
        if self._bridge is not None:
            return self._bridge.last_error()
        return int(ATError.NONE)

    @property
    def last_error_text(self) -> str:
        return format_error(self.last_error)

    # ------------------------------------------------------------------
    # Writer information and configuration
    # ------------------------------------------------------------------
    def get_writer_info(self) -> WriterInfo:
        with self._op_lock:
            self._require_open()
            info = self._bridge.get_writer_info()
            self.writer_info = info
            self._log("info", "Writer info: %s" % info)
            return info

    def get_writer_config(self) -> WriterConfig:
        with self._op_lock:
            self._require_open()
            cfg = self._bridge.get_writer_config()
            self._log("info", "Read writer configuration")
            return cfg

    def set_writer_config(self, cfg: WriterConfig) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.set_writer_config(cfg)
            self._log("info", "Writer configuration updated")

    def set_baudrate(self, baudrate: int) -> None:
        """Change the device AT baud rate and switch the host port to match."""
        with self._op_lock:
            self._require_open()
            self._bridge.set_baudrate(baudrate)
            # The device replies at the old baud rate, then switches.
            time.sleep(0.1)
            self._transport.set_baudrate(baudrate)
            self.baudrate = int(baudrate)
            self._log("info", "AT baud rate switched to %d" % baudrate)

    # ------------------------------------------------------------------
    # Online operations
    # ------------------------------------------------------------------
    def target_connect(self) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_connect()
            self._log("info", "Sent target chip connect command")

    def target_status(self) -> bool:
        """Return whether the target is connected; on failure last_error is TARGET_CONNECT."""
        with self._op_lock:
            self._require_open()
            return self._bridge.target_status()

    def target_get_id(self) -> TargetChipID:
        with self._op_lock:
            self._require_open()
            cid = self._bridge.target_get_id()
            self._log("info", "Target chip ID: %s" % cid.hex)
            return cid

    def target_read_block(self, address: int, size: int) -> MemoryBlock:
        """Single read request, at most 256 bytes."""
        with self._op_lock:
            self._require_open()
            return self._bridge.target_read(address, min(size, PW_PACKAGE_SIZE))

    def target_read(
        self,
        address: int,
        size: int,
        progress: Optional[ProgressCallback] = None,
    ) -> bytes:
        """Read arbitrary-length target memory in 256-byte chunks."""
        with self._op_lock:
            self._require_open()
            if size <= 0:
                return b""
            out = bytearray()
            while len(out) < size:
                chunk_size = min(PW_PACKAGE_SIZE, size - len(out))
                block = self._bridge.target_read(address + len(out), chunk_size)
                if not block.data:
                    raise PowerWriterATError(
                        ATError.TARGET_READ, "Device returned 0 bytes of data"
                    )
                out.extend(block.data)
                if progress:
                    progress(len(out), size)
            return bytes(out)

    def target_erase(self, timeout_ms: int = 10000) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_erase(timeout_ms)
            self._log("info", "Target chip erase complete")

    def target_erase_sector(
        self, address: int, size: int, timeout_ms: int = 10000
    ) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_erase_sector(address, size, timeout_ms)
            self._log("info", "Target sector erase complete: 0x%08X+0x%X" % (address, size))

    def target_write_prepare(self, total: int) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_write_prepare(total)

    def target_write_block(self, address: int, data: bytes) -> None:
        """Single write request, at most 256 bytes."""
        with self._op_lock:
            self._require_open()
            self._bridge.target_write(address, data[:PW_PACKAGE_SIZE])

    def target_write(
        self,
        address: int,
        data: bytes,
        prepare: bool = True,
        progress: Optional[ProgressCallback] = None,
    ) -> None:
        """Write target memory in chunks; sends write-prepare first by default."""
        data = bytes(data)
        if not data:
            raise PowerWriterATError(ATError.SIZE, "Write data is empty")
        with self._op_lock:
            self._require_open()
            if prepare:
                self._bridge.target_write_prepare(len(data))
            sent = 0
            while sent < len(data):
                chunk = data[sent:sent + PW_PACKAGE_SIZE]
                self._bridge.target_write(address + sent, chunk)
                sent += len(chunk)
                if progress:
                    progress(sent, len(data))
            self._log("info", "Write complete: 0x%08X, %d bytes"
                      % (address & 0xFFFFFFFF, len(data)))

    def target_read_ob(self) -> OptionByte:
        with self._op_lock:
            self._require_open()
            ob = self._bridge.target_read_ob()
            self._log("info", "Read target OptionByte (%d bytes)" % len(ob.data))
            return ob

    def target_write_vendor_ob(self, timeout_ms: int = 5000) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_write_vendor_ob(timeout_ms)
            self._log("info", "Wrote vendor default OptionByte")

    def target_write_user_ob(self, timeout_ms: int = 5000) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_write_user_ob(timeout_ms)
            self._log("info", "Wrote user OptionByte")

    def target_reset(
        self, reset_type: Union[int, ResetType] = ResetType.HW_CORE_RESET
    ) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.target_reset(int(reset_type))
            self._log("info", "Sent target reset command (type=%d)" % int(reset_type))

    # ------------------------------------------------------------------
    # Offline project
    # ------------------------------------------------------------------
    def project_info(self) -> ProjectInfo:
        with self._op_lock:
            self._require_open()
            oem = self.writer_info.oem if self.writer_info is not None else ""
            info = self._bridge.project_info(oem)
            self._log("info", "Offline project: %s, %d bytes, CRC32=0x%08X" % (
                "active" if info.active else "inactive", info.size, info.crc32))
            if not info.legacy:
                self._log(
                    "info",
                    "Project name: %s, readback=%s, firmware count=%d, "
                    "total checksum=0x%016X" % (
                        info.project_name or "-",
                        "enabled" if info.disable_readable else "disabled",
                        info.firmwares_count, info.total_checksum))
            return info

    def project_disable(self) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.project_disable()
            self._log("info", "Offline project disabled")

    def _resolve_name_encoding(self, name_encoding: Optional[str]) -> str:
        if name_encoding and name_encoding.lower() not in ("auto", ""):
            enc = name_encoding.lower()
            if enc in ("gbk", "gb2312", "gb18030"):
                return "gb18030"
            return "utf-8"
        if self.writer_info is None:
            try:
                self.get_writer_info()
            except PowerWriterATError:
                pass
        # PWX1 uses UTF-8 file names; PW200/PW300 use GB2312/GBK.
        if self.writer_info and self.writer_info.oem.upper().startswith("PWX1"):
            return "utf-8"
        return "gb18030"

    def _encode_filename(self, name: str, name_encoding: Optional[str]) -> bytes:
        enc = self._resolve_name_encoding(name_encoding)
        raw = name.encode(enc, "replace")[:PW_MAX_FILE_NAME - 1]
        return raw.split(b"\x00", 1)[0]

    @staticmethod
    def _encode_password(password: str) -> bytes:
        raw = (password or "").encode("utf-8").split(b"\x00", 1)[0]
        if len(raw) > PW_PROJECT_PWD_SIZE:
            raise PowerWriterATError(
                ATError.KEY, "Project password too long: at most %d bytes" % PW_PROJECT_PWD_SIZE
            )
        return raw

    def project_load(
        self,
        name: str,
        data: bytes,
        password: str = "",
        progress: Optional[ProgressCallback] = None,
        name_encoding: Optional[str] = None,
    ) -> None:
        """Load an offline project into the PowerWriter."""
        data = bytes(data)
        if not data:
            raise PowerWriterATError(ATError.SIZE, "Project file is empty")
        with self._op_lock:
            self._require_open()
            name_bytes = self._encode_filename(name, name_encoding)
            password_bytes = self._encode_password(password)
            wrapped = None
            if progress:
                wrapped = lambda total, processed: progress(processed, total)
            self._bridge.project_load(name_bytes, password_bytes, data, wrapped)
            self._log("info", "Offline project loaded: %s (%d bytes)" % (name, len(data)))

    def project_switch(
        self,
        name: str,
        password: str = "",
        reload: bool = False,
        name_encoding: Optional[str] = None,
    ) -> None:
        with self._op_lock:
            self._require_open()
            reload_type = SwitchReloadType.RELOAD if reload else SwitchReloadType.RESUME
            self._bridge.project_switch(
                self._encode_filename(name, name_encoding),
                self._encode_password(password),
                int(reload_type),
            )
            self._log("info", "Switched offline project: %s" % name)

    def offline_start(self) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.offline_start()
            self._log("info", "Offline write started")

    def offline_start_with_barcode(
        self,
        barcode: str,
        value_type: Union[int, BarcodeValueType] = BarcodeValueType.STRING_LITTLE,
        programming_type: Union[int, BarcodeProgramType] = BarcodeProgramType.WITH_OFFLINE,
        align_enable: bool = False,
        align_to_bytes: int = 0,
        align_padding_value: int = 0xFF,
        *,
        write_address: int,
    ) -> None:
        """Start offline programming with a barcode data string.

        ``write_address`` is required: the barcode is application data, so only
        the caller knows which target address is safe. It must be outside the
        firmware image, the interrupt vector table and any project-used area.
        """
        data = barcode.encode("utf-8")
        if not data:
            raise PowerWriterATError(ATError.NULL_VALUE, "Barcode string is empty")
        if len(data) > BARCODE_MAX_STRING_SIZE:
            raise PowerWriterATError(
                ATError.SIZE,
                "Barcode string is longer than %d bytes" % BARCODE_MAX_STRING_SIZE)
        if not 0 <= int(value_type) <= 0xFFFFFFFF:
            raise PowerWriterATError(ATError.SIZE, "value_type must be 0..0xFFFFFFFF")
        if not 0 <= int(programming_type) <= 0xFFFFFFFF:
            raise PowerWriterATError(ATError.SIZE, "programming_type must be 0..0xFFFFFFFF")
        if not 0 <= int(write_address) <= 0xFFFFFFFF:
            raise PowerWriterATError(ATError.SIZE, "write_address must be 0..0xFFFFFFFF")
        if not 0 <= int(align_to_bytes) <= 0xFFFF:
            raise PowerWriterATError(ATError.SIZE, "align_to_bytes must be 0..65535")
        if not 0 <= int(align_padding_value) <= 0xFF:
            raise PowerWriterATError(ATError.SIZE, "align_padding_value must be 0..255")
        with self._op_lock:
            self._require_open()
            self._bridge.offline_start_with_barcode(
                data,
                int(value_type),
                int(programming_type),
                int(write_address),
                align_enable,
                int(align_to_bytes),
                int(align_padding_value),
            )
            self._log("info", "Offline write started with barcode: %s" % barcode)

    def offline_status(self) -> OfflineStatus:
        with self._op_lock:
            self._require_open()
            return self._bridge.offline_status()

    # ------------------------------------------------------------------
    # Broadcast and factory test
    # ------------------------------------------------------------------
    def broadcast(
        self,
        data: bytes,
        direction: Union[int, BroadcastDir] = BroadcastDir.CDC2UART,
        keep_frame: bool = False,
        wait_rsp: bool = False,
        timeout_ms: int = 5000,
    ) -> Optional[BroadcastResponse]:
        data = bytes(data)
        if not data:
            raise PowerWriterATError(ATError.SIZE, "Broadcast data is empty")
        with self._op_lock:
            self._require_open()
            response = None
            packets = 0
            for offset in range(0, len(data), PW_PACKAGE_SIZE):
                chunk = data[offset:offset + PW_PACKAGE_SIZE]
                response = self._bridge.broadcast(
                    chunk, int(direction), keep_frame, wait_rsp, timeout_ms
                )
                packets += 1
                if wait_rsp and response is None:
                    return None
            self._log("info", "Broadcast sent: %d bytes (%d packets)" % (len(data), packets))
            return response

    def factory_run_sram_fw(self, timeout_ms: int = 5000) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.factory_run_sram_fw(timeout_ms)
            self._log("info", "Ran factory SRAM firmware")

    def factory_run_flash_fw(self, timeout_ms: int = 5000) -> None:
        with self._op_lock:
            self._require_open()
            self._bridge.factory_run_flash_fw(timeout_ms)
            self._log("info", "Ran factory Flash firmware")

    # ------------------------------------------------------------------
    # I2C pass-through extension (ATCmdI2cTransfer = 501)
    # ------------------------------------------------------------------
    @staticmethod
    def _validate_i2c_options(
        flags: int,
        slave_address: int,
        access_address: int,
        access_address_length: int,
        clock_khz: int,
        timeout_ms: int,
        read_transfer: bool,
        index: int = 0,
    ) -> None:
        """Validate I2C parameters using the same limits as the C core."""
        flags = int(flags)
        slave_address = int(slave_address)
        access_address = int(access_address)
        access_address_length = int(access_address_length)
        clock_khz = int(clock_khz)
        timeout_ms = int(timeout_ms)
        index = int(index)
        if not 0 <= index <= POWERWRITER_AT_I2C_INDEX_MAX:
            raise PowerWriterATError(
                ATError.SIZE, "I2C index must be 0..0x%X"
                % POWERWRITER_AT_I2C_INDEX_MAX)
        allowed_flags = int(I2cFlag.TEN_BIT_ADDRESS)
        if read_transfer:
            allowed_flags |= int(I2cFlag.REPEATED_START)
        if flags & ~allowed_flags:
            raise PowerWriterATError(
                ATError.SIZE, "Invalid I2C transfer flags: 0x%X" % flags)
        if flags & int(I2cFlag.TEN_BIT_ADDRESS):
            if not 0 <= slave_address <= 0x3FF:
                raise PowerWriterATError(
                    ATError.SIZE, "10-bit I2C slave address must be 0x000..0x3FF")
        elif not 0 <= slave_address <= 0x7F:
            raise PowerWriterATError(
                ATError.SIZE, "7-bit I2C slave address must be 0x00..0x7F")
        if not 0 <= access_address_length <= POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES:
            raise PowerWriterATError(
                ATError.SIZE, "I2C access address length must be 0..%d"
                % POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES)
        if access_address_length > 0:
            maximum = (1 << (access_address_length * 8)) - 1
            if not 0 <= access_address <= maximum:
                raise PowerWriterATError(
                    ATError.SIZE, "I2C access address does not fit in %d byte(s)"
                    % access_address_length)
        if not 0 <= clock_khz <= POWERWRITER_AT_I2C_CLOCK_MAX_KHZ:
            raise PowerWriterATError(
                ATError.SIZE, "I2C clock must be 0..%d kHz"
                % POWERWRITER_AT_I2C_CLOCK_MAX_KHZ)
        if not 0 <= timeout_ms <= POWERWRITER_AT_I2C_TIMEOUT_MAX_MS:
            raise PowerWriterATError(
                ATError.SIZE, "I2C timeout must be 0..%d ms"
                % POWERWRITER_AT_I2C_TIMEOUT_MAX_MS)

    def i2c_write(
        self,
        slave_address: int,
        data: bytes = b"",
        access_address: int = 0,
        access_address_length: int = 0,
        flags: int = 0,
        clock_khz: int = 0,
        timeout_ms: int = 0,
        index: int = 0,
    ) -> None:
        """Write bytes to an I2C slave (extension command, chip-specific).

        Sends START, the slave address with write direction, the optional
        access-address prefix (the low ``access_address_length`` bytes of
        ``access_address``, most significant byte first; commonly a register,
        command, or memory address and used for both reads and writes), then
        ``data`` and STOP. An empty
        ``data`` with ``access_address_length == 0`` performs an address-only probe.

        ``index`` is a device-side auxiliary index (0..0xFFFFFFFF, default 0)
        passed to PowerWriter firmware only; it is never sent to the I2C slave.

        Raises PowerWriterI2cError with the detailed I2C status on failure.
        """
        if not isinstance(data, (bytes, bytearray, memoryview)):
            raise PowerWriterATError(ATError.SIZE, "I2C write data must be bytes")
        payload = bytes(data)
        if len(payload) > POWERWRITER_AT_I2C_PAGE_SIZE:
            raise PowerWriterATError(
                ATError.SIZE, "I2C write data must be at most %d bytes"
                % POWERWRITER_AT_I2C_PAGE_SIZE)
        self._validate_i2c_options(
            flags, slave_address, access_address, access_address_length,
            clock_khz, timeout_ms, False, index)
        with self._op_lock:
            self._require_open()
            try:
                self._bridge.i2c_write(
                    int(flags), int(slave_address), int(access_address),
                    int(access_address_length), payload, int(clock_khz), int(timeout_ms),
                    int(index))
            except PowerWriterI2cError as exc:
                raise PowerWriterI2cError(
                    exc.code, exc.i2c_status,
                    "i2c write failed") from exc
            self._log(
                "info",
                "I2C write: slave=0x%X access-address=0x%X access-address-length=%d data=%d byte(s) index=0x%X"
                % (int(slave_address), int(access_address),
                   int(access_address_length), len(payload), int(index)))

    def i2c_read(
        self,
        slave_address: int,
        length: int,
        access_address: int = 0,
        access_address_length: int = 0,
        flags: Optional[int] = None,
        clock_khz: int = 0,
        timeout_ms: int = 0,
        index: int = 0,
    ) -> bytes:
        """Read bytes from an I2C slave (extension command, chip-specific).

        ``flags=None`` selects Repeated START when an access-address prefix
        is used (``access_address_length > 0``) and no flag for a direct read. Pass an
        explicit ``I2cFlag`` value to override.

        ``index`` is a device-side auxiliary index (0..0xFFFFFFFF, default 0)
        passed to PowerWriter firmware only; it is never sent to the I2C slave.

        Returns the read bytes. Raises PowerWriterI2cError with the detailed
        I2C status on failure.
        """
        length = int(length)
        if not 1 <= length <= POWERWRITER_AT_I2C_PAGE_SIZE:
            raise PowerWriterATError(
                ATError.SIZE, "I2C read length must be 1..%d"
                % POWERWRITER_AT_I2C_PAGE_SIZE)
        if flags is None:
            flags = (int(I2cFlag.REPEATED_START)
                     if int(access_address_length) > 0 else 0)
        self._validate_i2c_options(
            flags, slave_address, access_address, access_address_length,
            clock_khz, timeout_ms, True, index)
        with self._op_lock:
            self._require_open()
            try:
                result = self._bridge.i2c_read(
                    int(flags), int(slave_address), int(access_address),
                    int(access_address_length), length, int(clock_khz), int(timeout_ms),
                    int(index))
            except PowerWriterI2cError as exc:
                raise PowerWriterI2cError(
                    exc.code, exc.i2c_status,
                    "i2c read failed") from exc
            self._log(
                "info",
                "I2C read: slave=0x%X access-address=0x%X access-address-length=%d read=%d byte(s) index=0x%X"
                % (int(slave_address), int(access_address),
                   int(access_address_length), len(result.data), int(index)))
            return result.data

    # ------------------------------------------------------------------
    # Target checksum extension (ATCmdReadTargetChecksum = 503)
    # ------------------------------------------------------------------
    def target_read_checksum(self, timeout_ms: int = 0,
                             index: int = 0) -> int:
        """Read the 4-byte target checksum (extension command, chip-specific).

        ``timeout_ms`` is the device-side operation timeout in milliseconds:
        0 selects the default 3000 ms; valid range is 0..120000 ms.
        ``index`` is a device-side auxiliary index (0..0xFFFFFFFF, default 0)
        passed to PowerWriter firmware only; it is never sent to the target chip.

        Returns the 4-byte checksum as an unsigned 32-bit integer. Raises
        PowerWriterTargetChecksumError with the detailed operation status on
        failure.
        """
        timeout_ms = int(timeout_ms)
        index = int(index)
        if not 0 <= timeout_ms <= POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS:
            raise PowerWriterTargetChecksumError(
                int(ATError.TARGET_CHECKSUM_INVALID_PARAMETER),
                int(TargetChecksumStatus.INVALID_PARAMETER),
                "Target checksum timeout must be 0..%d ms"
                % POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS)
        if not 0 <= index <= POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX:
            raise PowerWriterTargetChecksumError(
                int(ATError.TARGET_CHECKSUM_INVALID_PARAMETER),
                int(TargetChecksumStatus.INVALID_PARAMETER),
                "Target checksum index must be 0..0x%X"
                % POWERWRITER_AT_TARGET_CHECKSUM_INDEX_MAX)
        effective_timeout = (timeout_ms if timeout_ms
                             else POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS)
        with self._op_lock:
            self._require_open()
            try:
                checksum = self._bridge.target_read_checksum(
                    timeout_ms, index)
            except PowerWriterTargetChecksumError as exc:
                raise PowerWriterTargetChecksumError(
                    exc.code, exc.checksum_status,
                    "target checksum failed") from exc
            checksum &= 0xFFFFFFFF
            self._log(
                "info",
                "Target checksum: 0x%08X (timeout=%d ms, index=0x%X)"
                % (checksum, effective_timeout, index))
            return checksum

    # ------------------------------------------------------------------
    # Target action extensions (ATCmdTargetPowerOnReset = 505,
    # ATCmdTargetEnterTestMode = 507, ATCmdBusRecover = 509)
    # ------------------------------------------------------------------
    @staticmethod
    def _validate_target_action_common(timeout_ms: int, index: int,
                                       label: str) -> None:
        if not 0 <= timeout_ms <= POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS:
            raise PowerWriterTargetActionError(
                int(ATError.TARGET_ACTION_INVALID_PARAMETER),
                int(TargetActionStatus.INVALID_PARAMETER),
                "%s timeout must be 0..%d ms"
                % (label, POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS))
        if not 0 <= index <= POWERWRITER_AT_TARGET_ACTION_INDEX_MAX:
            raise PowerWriterTargetActionError(
                int(ATError.TARGET_ACTION_INVALID_PARAMETER),
                int(TargetActionStatus.INVALID_PARAMETER),
                "%s index must be 0..0x%X"
                % (label, POWERWRITER_AT_TARGET_ACTION_INDEX_MAX))

    @staticmethod
    def _validate_target_action_u32(value: int, name: str, label: str) -> None:
        if not 0 <= value <= 0xFFFFFFFF:
            raise PowerWriterTargetActionError(
                int(ATError.TARGET_ACTION_INVALID_PARAMETER),
                int(TargetActionStatus.INVALID_PARAMETER),
                "%s %s must be 0..0xFFFFFFFF" % (label, name))

    def target_power_on_reset(self, timeout_ms: int = 0,
                              index: int = 0) -> None:
        """Execute a board-level PowerOnReset action (extension command).

        ``timeout_ms`` is the device-side action timeout: 0 selects the
        default 3000 ms; valid range 0..120000 ms. ``index`` is a device-side
        auxiliary index (0..0xFFFFFFFF, default 0) passed to firmware only.
        Raises PowerWriterTargetActionError with the operation status on
        failure.
        """
        timeout_ms = int(timeout_ms)
        index = int(index)
        self._validate_target_action_common(timeout_ms, index, "PowerOnReset")
        effective_timeout = (timeout_ms if timeout_ms
                             else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        with self._op_lock:
            self._require_open()
            try:
                self._bridge.target_power_on_reset(timeout_ms, index)
            except PowerWriterTargetActionError as exc:
                raise PowerWriterTargetActionError(
                    exc.code, exc.action_status,
                    "power on reset failed") from exc
            self._log(
                "info",
                "PowerOnReset: timeout=%d ms index=0x%X"
                % (effective_timeout, index))

    def target_enter_test_mode(self, timeout_ms: int = 0, index: int = 0,
                               mode: int = 0) -> None:
        """Enter the target test mode (extension command).

        ``timeout_ms`` is the device-side action timeout: 0 selects the
        default 3000 ms; valid range 0..120000 ms. ``index`` is a device-side
        auxiliary index (0..0xFFFFFFFF, default 0). ``mode`` selects a
        device-defined test mode; 0 selects the firmware default. Raises
        PowerWriterTargetActionError with the operation status on failure.
        """
        timeout_ms = int(timeout_ms)
        index = int(index)
        mode = int(mode)
        self._validate_target_action_common(timeout_ms, index, "Enter test mode")
        self._validate_target_action_u32(mode, "mode", "Enter test mode")
        effective_timeout = (timeout_ms if timeout_ms
                             else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        with self._op_lock:
            self._require_open()
            try:
                self._bridge.target_enter_test_mode(timeout_ms, index, mode)
            except PowerWriterTargetActionError as exc:
                raise PowerWriterTargetActionError(
                    exc.code, exc.action_status,
                    "enter test mode failed") from exc
            self._log(
                "info",
                "Enter test mode: mode=%d timeout=%d ms index=0x%X"
                % (mode, effective_timeout, index))

    def bus_recover(self, timeout_ms: int = 0, index: int = 0, bus: int = 0,
                    scl_pulses: int = 0) -> None:
        """Recover the target bus (extension command).

        ``timeout_ms`` is the device-side action timeout: 0 selects the
        default 3000 ms; valid range 0..120000 ms. ``index`` is a device-side
        auxiliary index (0..0xFFFFFFFF, default 0). ``bus`` selects the bus;
        0 selects the default I2C bus. ``scl_pulses`` selects the SCL pulse
        count; 0 selects the default 9, valid range 1..255. Raises
        PowerWriterTargetActionError with the operation status on failure.
        """
        timeout_ms = int(timeout_ms)
        index = int(index)
        bus = int(bus)
        scl_pulses = int(scl_pulses)
        self._validate_target_action_common(timeout_ms, index, "Bus recover")
        self._validate_target_action_u32(bus, "bus", "Bus recover")
        if not 0 <= scl_pulses <= POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES:
            raise PowerWriterTargetActionError(
                int(ATError.TARGET_ACTION_INVALID_PARAMETER),
                int(TargetActionStatus.INVALID_PARAMETER),
                "Bus recover SCL pulses must be 0..%d"
                % POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES)
        effective_timeout = (timeout_ms if timeout_ms
                             else POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS)
        effective_pulses = (scl_pulses if scl_pulses
                            else POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES)
        with self._op_lock:
            self._require_open()
            try:
                self._bridge.bus_recover(
                    timeout_ms, index, bus, scl_pulses)
            except PowerWriterTargetActionError as exc:
                raise PowerWriterTargetActionError(
                    exc.code, exc.action_status,
                    "bus recover failed") from exc
            self._log(
                "info",
                "Bus recover: bus=%d scl-pulses=%d timeout=%d ms index=0x%X"
                % (bus, effective_pulses, effective_timeout, index))
