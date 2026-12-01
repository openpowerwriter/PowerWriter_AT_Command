# -*- coding: utf-8 -*-
##
# @file    transport.py
# @brief   Serial and TCP byte-stream transports.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""
Serial transport for the PowerWriter AT client.

This module only handles raw byte I/O:
- a background reader thread forwards received bytes to ATChannel.feed();
- write() is serialized by a lock;
- the platform-specific work is delegated to powerwriter_at.serial_backend.

Framing, CRC verification and AES decryption happen in the C core.

TcpTransport is a test-only byte-stream transport for the device simulator.
It carries exactly the same POWERWRITER_AT bytes as a serial port.
"""

from __future__ import annotations

import logging
import socket
import threading
from typing import Callable, Optional

from .serial_backend import (
    SerialPortInfo,
    list_serial_ports,
    open_backend,
    serial_available,
)

logger = logging.getLogger(__name__)

__all__ = [
    "SerialPortInfo",
    "SerialTransport",
    "TcpTransport",
    "list_serial_ports",
    "serial_available",
]


class SerialTransport:
    """Byte-stream transport over a serial port."""

    def __init__(
        self,
        port: str,
        baudrate: int,
        on_bytes: Callable[[bytes], None],
        on_error: Optional[Callable[[Exception], None]] = None,
    ) -> None:
        self.port = port
        self.baudrate = int(baudrate)
        self._on_bytes = on_bytes
        self._on_error = on_error
        self._write_lock = threading.Lock()
        self._running = True
        self._backend = open_backend(port, self.baudrate)
        self._thread = threading.Thread(
            target=self._reader_loop, name="pw-at-serial-reader", daemon=True
        )
        self._thread.start()

    @property
    def is_open(self) -> bool:
        return bool(self._running and self._backend.is_open)

    def write(self, data: bytes) -> None:
        if not self.is_open:
            raise IOError("Serial port is not open")
        with self._write_lock:
            self._backend.write(data)

    def set_baudrate(self, baudrate: int) -> None:
        self._backend.set_baudrate(int(baudrate))
        self.baudrate = int(baudrate)

    def close(self) -> None:
        if not self._running and not self._backend.is_open:
            return
        self._running = False
        try:
            self._backend.close()
        except Exception:
            pass
        if (
            self._thread.is_alive()
            and threading.current_thread() is not self._thread
        ):
            self._thread.join(timeout=1.0)

    def _reader_loop(self) -> None:
        while self._running:
            try:
                data = self._backend.read(0.05)
                if data:
                    self._on_bytes(data)
            except Exception as exc:
                if not self._running:
                    break
                self._running = False
                try:
                    self._backend.close()
                except Exception:
                    pass
                logger.debug("Serial read error: %s", exc)
                if self._on_error:
                    self._on_error(exc)
                break


class TcpTransport:
    """Test transport that carries the AT byte stream over TCP.

    Used by the device simulator and by the cross-platform CLI comparison
    harness. Baud rate is a serial concept; the simulator ignores it.
    """

    def __init__(
        self,
        host: str,
        port: int,
        on_bytes: Callable[[bytes], None],
        on_error: Optional[Callable[[Exception], None]] = None,
    ) -> None:
        self._on_bytes = on_bytes
        self._on_error = on_error
        self._write_lock = threading.Lock()
        self._running = True
        self._socket = socket.create_connection((host, int(port)), timeout=3.0)
        self._socket.settimeout(None)
        self._thread = threading.Thread(
            target=self._reader_loop, name="pw-at-tcp-reader", daemon=True
        )
        self._thread.start()

    @property
    def is_open(self) -> bool:
        return bool(self._running)

    def write(self, data: bytes) -> None:
        if not self._running:
            raise IOError("TCP transport is not open")
        with self._write_lock:
            self._socket.sendall(data)

    def set_baudrate(self, baudrate: int) -> None:
        # The simulator transport is baud-agnostic.
        pass

    def close(self) -> None:
        if not self._running:
            return
        self._running = False
        try:
            self._socket.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass
        try:
            self._socket.close()
        except OSError:
            pass
        if (
            self._thread.is_alive()
            and threading.current_thread() is not self._thread
        ):
            self._thread.join(timeout=1.0)

    def _reader_loop(self) -> None:
        while self._running:
            try:
                data = self._socket.recv(65536)
            except OSError as exc:
                if self._running and self._on_error:
                    self._on_error(exc)
                break
            if not data:
                break
            self._on_bytes(data)
        self._running = False
