#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    renesas_i2c_sim.py
# @brief   Software I2C bus, standard register slave and Renesas RRW30100 simulator.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Software-simulated I2C slaves for PowerWriter AT pass-through tests.

The module models the device-side forwarding of ATCmdI2cTransfer (501):

* VirtualI2cBus validates a transfer request with the same rules required by
  the fabricated firmware, constructs the START/address/register/data phases,
  and returns an ATCmdRspI2cTransfer (502) payload description.
* I2cSlave / RawI2cSlave model standard I2C transactions (7-bit and 10-bit
  addressing, single/continuous write and read, Repeated START or STOP+START,
  NACK, ACK/NACK on read bytes, bus errors, arbitration loss and timeouts).
* RegisterI2cSlave models a conventional register/memory slave with a
  one-byte or two-byte register pointer.
* RenesasRrw30100Slave models the I2C slave side of the Renesas RRW30100 /
  Stanford HV OTP programming protocol used by the custom socket boards:
  passcode unlocking, byte-mode OTP programming (0x46=0x10), RAM-mode OTP
  programming (0x46=0xE0), OTP read (0x46=0x20) and CRC check (0x46=0xA0).

The simulator is a test and demonstration tool. It does not access hardware,
does not model analog voltage/timing requirements (for example the OTP high
voltage supply), and models the documented register behaviour rather than
every internal detail of the real silicon.
"""

from __future__ import annotations

import struct
import zlib
from dataclasses import dataclass, field
from typing import Dict, List, Optional, Tuple

# ---------------------------------------------------------------------------
# Protocol constants (mirror powerwriter_at_config.h / powerwriter_at_type.h)
# ---------------------------------------------------------------------------
I2C_PAGE_SIZE = 256
I2C_ACCESS_ADDRESS_MAX_BYTES = 4
I2C_CLOCK_MAX_KHZ = 3400
I2C_DEFAULT_CLOCK_KHZ = 100
I2C_TIMEOUT_MAX_MS = 60000
I2C_DEFAULT_TIMEOUT_MS = 1000

I2C_FLAG_TEN_BIT_ADDRESS = 1 << 0
I2C_FLAG_REPEATED_START = 1 << 1

I2C_STATUS_OK = 0
I2C_STATUS_INVALID_PARAMETER = 1
I2C_STATUS_ADDRESS_NACK = 2
I2C_STATUS_ACCESS_NACK = 3
I2C_STATUS_DATA_NACK = 4
I2C_STATUS_TIMEOUT = 5
I2C_STATUS_BUS_ERROR = 6
I2C_STATUS_ARBITRATION_LOST = 7
I2C_STATUS_NOT_SUPPORTED = 8
I2C_STATUS_BUSY = 9
I2C_STATUS_TRANSPORT_ERROR = 10

# Command codes (E_ATCmdType)
CMD_I2C_TRANSFER = 501
CMD_RSP_I2C_TRANSFER = 502

# Fixed request header is 9 uint32 fields = 36 bytes; response is 12 + 256 = 268 bytes.
I2C_REQUEST_HEADER = struct.Struct("<9I")
I2C_RESPONSE_HEADER = struct.Struct("<3I")
I2C_REQUEST_HEADER_SIZE = I2C_REQUEST_HEADER.size
I2C_RESPONSE_SIZE = I2C_RESPONSE_HEADER.size + I2C_PAGE_SIZE
I2C_INDEX_MAX = 0xFFFFFFFF

# Renesas RRW30100 / Stanford HV constants
RENESAS_SLAVE_ADDRESS = 0x49
RENESAS_OTP_TOTAL_BYTES = 16324   # Excludes the 19-byte FUSE area, includes CRC32
RENESAS_FUSE_ADDRESS = RENESAS_OTP_TOTAL_BYTES
RENESAS_FUSE_LENGTH = 19
RENESAS_OTP_SIZE = RENESAS_FUSE_ADDRESS + RENESAS_FUSE_LENGTH

RENESAS_REG_CPU_CONTROL = 0x01
RENESAS_REG_OTP_KEY1 = 0x31
RENESAS_REG_OTP_KEY2 = 0x32
RENESAS_REG_OTP_PGM_STATUS = 0x33
RENESAS_REG_OTP_LENGTH_HIGH = 0x36
RENESAS_REG_OTP_LENGTH_LOW = 0x37
RENESAS_REG_OTP_DATA = 0x40
RENESAS_REG_OTP_ADDRESS_LOW = 0x44
RENESAS_REG_OTP_ADDRESS_HIGH = 0x45
RENESAS_REG_OTP_COMMAND = 0x46
RENESAS_REG_OTP_BUFFER_STATUS = 0x48
RENESAS_REG_OTP_CRC = 0x52

RENESAS_CMD_OTP_WRITE_BYTE = 0x10
RENESAS_CMD_OTP_READ = 0x20
RENESAS_CMD_OTP_WRITE_RAM = 0xE0
RENESAS_CMD_CRC_CHECK = 0xA0
RENESAS_CRC_IN_PROGRESS = 0xA0
RENESAS_CRC_SUCCEED = 0xA6
RENESAS_CRC_FAIL = 0xA4
RENESAS_PGM_STATUS_FAIL = 0x20


@dataclass
class I2cTransferResult:
    """Result of forwarding one ATCmdI2cTransfer request onto the virtual bus."""

    status: int = I2C_STATUS_OK
    write_length: int = 0
    read_data: bytes = b""
    read_length: int = 0
    trace: List[tuple] = field(default_factory=list)

    @property
    def ok(self) -> bool:
        return self.status == I2C_STATUS_OK


def parse_i2c_request(argument: bytes) -> Dict[str, object]:
    """Decode an ATCmdI2cTransfer request payload.

    Raises ValueError when the payload is truncated, inconsistent or uses an
    unsupported flag/length combination.
    """
    if len(argument) < I2C_REQUEST_HEADER_SIZE:
        raise ValueError("I2C request payload is shorter than 36 bytes")
    (
        flags,
        slave_address,
        access_address_length,
        access_address,
        write_length,
        read_length,
        clock_khz,
        timeout_ms,
        index,
    ) = I2C_REQUEST_HEADER.unpack_from(argument, 0)
    if write_length > I2C_PAGE_SIZE:
        raise ValueError("I2C write length exceeds 256 bytes")
    if len(argument) < I2C_REQUEST_HEADER_SIZE + write_length:
        raise ValueError("I2C request payload is shorter than write length")
    return {
        "flags": flags,
        "slave_address": slave_address,
        "access_address_length": access_address_length,
        "access_address": access_address,
        "write_length": write_length,
        "read_length": read_length,
        "clock_khz": clock_khz,
        "timeout_ms": timeout_ms,
        "index": index,
        "write_data": bytes(argument[I2C_REQUEST_HEADER_SIZE:
                                     I2C_REQUEST_HEADER_SIZE + write_length]),
    }


def pack_i2c_response(result: I2cTransferResult) -> bytes:
    """Encode an ATCmdRspI2cTransfer (502) payload (268 bytes)."""
    data = result.read_data[:I2C_PAGE_SIZE].ljust(I2C_PAGE_SIZE, b"\x00")
    return I2C_RESPONSE_HEADER.pack(
        int(result.status), int(result.write_length), int(result.read_length)
    ) + data


class I2cSlave:
    """Base class for a simulated I2C slave device.

    Subclasses implement `_write_byte` and `_read_byte`. Fault injection is
    controlled by attributes that tests may change between transfers.
    """

    def __init__(
        self,
        address: int,
        ten_bit: bool = False,
        max_clock_khz: int = 1000,
        nack_write_address: bool = False,
        nack_read_address: bool = False,
        nack_write_index: Optional[int] = None,
        timeout_write_index: Optional[int] = None,
        bus_error_write_index: Optional[int] = None,
        timeout_read_index: Optional[int] = None,
        bus_error_read_index: Optional[int] = None,
        stretch_ms: int = 0,
        arbitration_lost: bool = False,
    ) -> None:
        self.address = int(address)
        self.ten_bit = bool(ten_bit)
        self.max_clock_khz = int(max_clock_khz)
        self.nack_write_address = nack_write_address
        self.nack_read_address = nack_read_address
        self.nack_write_index = nack_write_index
        self.timeout_write_index = timeout_write_index
        self.bus_error_write_index = bus_error_write_index
        self.timeout_read_index = timeout_read_index
        self.bus_error_read_index = bus_error_read_index
        self.stretch_ms = int(stretch_ms)
        self.arbitration_lost = arbitration_lost
        self.writes = bytearray()
        self.current_write = bytearray()
        self.address_write_events = 0
        self.address_read_events = 0
        self.stop_events = 0
        self.restart_events = 0

    # Address/timing faults shared by every slave.
    def _start_fault(self, timeout_ms: int, reading: bool) -> Optional[int]:
        if self.arbitration_lost:
            return I2C_STATUS_ARBITRATION_LOST
        if self.stretch_ms > timeout_ms:
            return I2C_STATUS_TIMEOUT
        if reading:
            if self.nack_read_address:
                return I2C_STATUS_ADDRESS_NACK
        elif self.nack_write_address:
            return I2C_STATUS_ADDRESS_NACK
        return None

    def on_start_write(self, ten_bit: bool, timeout_ms: int) -> Optional[int]:
        self.address_write_events += 1
        fault = self._start_fault(timeout_ms, reading=False)
        if fault is None:
            self.current_write = bytearray()
        return fault

    def on_start_read(self, ten_bit: bool, timeout_ms: int) -> Optional[int]:
        self.address_read_events += 1
        return self._start_fault(timeout_ms, reading=True)

    def on_restart_read(self, ten_bit: bool, timeout_ms: int) -> Optional[int]:
        self.restart_events += 1
        self.address_read_events += 1
        return self._start_fault(timeout_ms, reading=True)

    def on_write_byte(self, index: int, value: int, timeout_ms: int) -> Optional[int]:
        if index == self.nack_write_index:
            return I2C_STATUS_DATA_NACK
        if index == self.timeout_write_index:
            return I2C_STATUS_TIMEOUT
        if index == self.bus_error_write_index:
            return I2C_STATUS_BUS_ERROR
        value &= 0xFF
        self.current_write.append(value)
        self.writes.append(value)
        return self._write_byte(index, value)

    def on_read_byte(self, index: int, timeout_ms: int) -> Tuple[Optional[int], Optional[int]]:
        if index == self.timeout_read_index:
            return None, I2C_STATUS_TIMEOUT
        if index == self.bus_error_read_index:
            return None, I2C_STATUS_BUS_ERROR
        return self._read_byte(index) & 0xFF, None

    def on_stop(self) -> None:
        self.stop_events += 1
        self.current_write = bytearray()

    # Hooks for concrete slave protocols.
    def _write_byte(self, index: int, value: int) -> Optional[int]:
        return None

    def _read_byte(self, index: int) -> int:
        return 0


class RawI2cSlave(I2cSlave):
    """A minimal slave: records writes and returns a fixed read buffer."""

    def __init__(self, address: int, read_data: bytes = b"", ten_bit: bool = False,
                 **kwargs) -> None:
        super().__init__(address, ten_bit=ten_bit, **kwargs)
        self.read_data = bytes(read_data)

    def _read_byte(self, index: int) -> int:
        if not self.read_data:
            return 0
        return self.read_data[index % len(self.read_data)]


class RegisterI2cSlave(I2cSlave):
    """Conventional register/memory slave with an auto-incrementing pointer.

    The first `address_width` bytes of each write transaction set the register
    pointer (big-endian); following bytes write memory starting at that
    pointer. Reads start at the current pointer and auto-increment it.
    """

    def __init__(self, address: int, memory_size: int = 256,
                 address_width: int = 1, initial: int = 0,
                 ten_bit: bool = False, **kwargs) -> None:
        super().__init__(address, ten_bit=ten_bit, **kwargs)
        if address_width not in (1, 2):
            raise ValueError("address_width must be 1 or 2")
        self.memory_size = int(memory_size)
        self.address_width = int(address_width)
        self.memory = bytearray([initial & 0xFF] * self.memory_size)
        self.register_pointer = 0
        self._address_bytes = bytearray()
        self._address_ready = False

    def on_start_write(self, ten_bit: bool, timeout_ms: int) -> Optional[int]:
        fault = super().on_start_write(ten_bit, timeout_ms)
        if fault is None:
            self._address_bytes = bytearray()
            self._address_ready = False
        return fault

    def _pointer_limit(self) -> int:
        return 1 << (8 * self.address_width)

    def _advance_pointer(self) -> None:
        self.register_pointer = (self.register_pointer + 1) % self._pointer_limit()

    def _write_byte(self, index: int, value: int) -> Optional[int]:
        if len(self._address_bytes) < self.address_width:
            self._address_bytes.append(value)
            if len(self._address_bytes) == self.address_width:
                self.register_pointer = int.from_bytes(self._address_bytes, "big")
                self._address_ready = True
            return None
        self._write_register(self.register_pointer, value)
        self._advance_pointer()
        return None

    def _read_byte(self, index: int) -> int:
        value = self._read_register(self.register_pointer)
        self._advance_pointer()
        return value

    def _write_register(self, register: int, value: int) -> Optional[int]:
        self.memory[register % self.memory_size] = value
        return None

    def _read_register(self, register: int) -> int:
        return self.memory[register % self.memory_size]


class RenesasRrw30100Slave(RegisterI2cSlave):
    """Software model of the Renesas RRW30100 / Stanford HV I2C slave.

    The model supports the register-level OTP operations used by the custom
    socket-board firmware:

    * Passcode unlock: 0x31=0x3E, 0x32=0x59 (the debug/test sequence
      0x31=0x18, 0x32=0xDB, 0x01=0x01 is also accepted before it).
    * Byte-mode OTP programming: 0x46=0x10, address at 0x44/0x45 (byte
      address, low/high), data written to 0x40; status at 0x33.
    * RAM-mode OTP programming: length-1 at 0x36 (high) / 0x37 (low),
      0x46=0xE0, 4-byte words written to 0x40..0x43, buffer status at 0x48
      (bit 7: chunk consumed, bit 6: final complete).
    * OTP read: address at 0x44/0x45 (32-bit word address), 0x46=0x20,
      four bytes read from 0x40..0x43.
    * CRC check: 0x46=0xA0 computes CRC32 over OTP[0:16320], compares it
      with OTP[16320:16324] (little-endian), stores the computed CRC at
      0x52..0x55 and updates 0x46 to 0xA6 (match) or 0xA4 (mismatch).

    OTP writes use one-time-programmable AND semantics (bits can only be
    cleared from the initial 0xFF state).
    """

    def __init__(self, address: int = RENESAS_SLAVE_ADDRESS,
                 otp_image: Optional[bytes] = None,
                 ten_bit: bool = False, **kwargs) -> None:
        kwargs.setdefault("max_clock_khz", 1000)
        super().__init__(address, memory_size=256, address_width=1,
                         initial=0, ten_bit=ten_bit, **kwargs)
        self.registers = self.memory
        self.otp = bytearray(b"\xFF" * RENESAS_OTP_SIZE)
        if otp_image is not None:
            raw = bytes(otp_image)[:RENESAS_OTP_SIZE]
            self.otp[:len(raw)] = raw
        self._otp_key1 = False
        self._debug_key1 = False
        self._debug_unlocked = False
        self._otp_unlocked = False
        self._otp_mode: Optional[str] = None
        self._pgm_status = 0
        self._fifo_status = 0
        self._crc_status = 0
        self._ram_length = 0
        self._ram_buffered = 0
        self._ram_flushed = 0
        self._ram_chunk = bytearray()
        self._ram_status = 0
        self._ram_complete = False

    # ------------------------------------------------------------------
    # OTP image helpers
    # ------------------------------------------------------------------
    @staticmethod
    def build_otp_image(payload: bytes = b"", fill: int = 0xFF) -> bytes:
        """Build an OTP image with a valid trailing CRC32 for CRC tests."""
        image = bytearray([fill & 0xFF] * RENESAS_OTP_SIZE)
        raw = bytes(payload)[:RENESAS_OTP_TOTAL_BYTES - 4]
        image[:len(raw)] = raw
        crc = zlib.crc32(bytes(image[:RENESAS_OTP_TOTAL_BYTES - 4])) & 0xFFFFFFFF
        image[RENESAS_OTP_TOTAL_BYTES - 4:RENESAS_OTP_TOTAL_BYTES] = struct.pack("<I", crc)
        return bytes(image)

    def _pointer_limit(self) -> int:
        return 256

    # ------------------------------------------------------------------
    # Register and command behavior
    # ------------------------------------------------------------------
    def _write_register(self, register: int, value: int) -> Optional[int]:
        register &= 0xFF
        value &= 0xFF
        if register == RENESAS_REG_OTP_KEY1:
            self.registers[register] = value
            self._otp_key1 = (value == 0x3E)
            self._debug_key1 = (value == 0x18)
            if value == 0:
                self._otp_unlocked = False
            return None
        if register == RENESAS_REG_OTP_KEY2:
            self.registers[register] = value
            if value == 0x59 and self._otp_key1:
                self._otp_unlocked = True
            elif value == 0xDB and self._debug_key1:
                self._debug_unlocked = True
            elif value == 0:
                self._otp_unlocked = False
            return None
        if register == RENESAS_REG_OTP_COMMAND:
            self._handle_command(value)
            return None
        if register in (RENESAS_REG_OTP_PGM_STATUS,
                        RENESAS_REG_OTP_BUFFER_STATUS):
            # Status registers are read-only.
            return None
        if register in (RENESAS_REG_OTP_LENGTH_HIGH, RENESAS_REG_OTP_LENGTH_LOW):
            self.registers[register] = value
            return None
        if register == RENESAS_REG_OTP_DATA:
            self.registers[register] = value
            if self._otp_mode == "byte":
                if self._otp_unlocked:
                    self._program_otp_byte(value)
                else:
                    self._pgm_status = RENESAS_PGM_STATUS_FAIL
            elif self._otp_mode == "ram" and self._otp_unlocked:
                self._ram_append(value)
            return None
        if RENESAS_REG_OTP_DATA < register <= RENESAS_REG_OTP_DATA + 3:
            self.registers[register] = value
            if self._otp_mode == "ram" and self._otp_unlocked:
                self._ram_append(value)
            return None
        if register in (RENESAS_REG_OTP_ADDRESS_LOW, RENESAS_REG_OTP_ADDRESS_HIGH):
            self.registers[register] = value
            return None
        self.registers[register] = value
        return None

    def _read_register(self, register: int) -> int:
        register &= 0xFF
        if register == RENESAS_REG_OTP_PGM_STATUS:
            return self._pgm_status
        if register == RENESAS_REG_OTP_LENGTH_LOW:
            # Reading 0x37 returns FIFO status; writing it sets length low.
            return self._fifo_status
        if register == RENESAS_REG_OTP_BUFFER_STATUS:
            return self._ram_status
        return self.registers[register]

    def _handle_command(self, value: int) -> None:
        self.registers[RENESAS_REG_OTP_COMMAND] = value
        if value == RENESAS_CMD_OTP_WRITE_BYTE:
            self._otp_mode = "byte"
            self._pgm_status = 0
            self._fifo_status = 0
        elif value == RENESAS_CMD_OTP_READ:
            if self._otp_unlocked:
                word_address = (self.registers[RENESAS_REG_OTP_ADDRESS_LOW]
                                | (self.registers[RENESAS_REG_OTP_ADDRESS_HIGH] << 8))
                base = word_address * 4
                for offset in range(4):
                    position = base + offset
                    self.registers[RENESAS_REG_OTP_DATA + offset] = (
                        self.otp[position] if position < len(self.otp) else 0
                    )
        elif value == RENESAS_CMD_OTP_WRITE_RAM:
            self._otp_mode = "ram"
            self._ram_length = ((self.registers[RENESAS_REG_OTP_LENGTH_HIGH] << 8)
                                | self.registers[RENESAS_REG_OTP_LENGTH_LOW]) + 1
            self._ram_buffered = 0
            self._ram_flushed = 0
            self._ram_chunk = bytearray()
            self._ram_status = 0
            self._ram_complete = False
        elif value == RENESAS_CMD_CRC_CHECK:
            self._run_crc_check()
        elif value == 0:
            self._otp_mode = None
            self.registers[RENESAS_REG_OTP_COMMAND] = 0

    def _program_otp_byte(self, value: int) -> None:
        if not self._otp_unlocked:
            self._pgm_status = RENESAS_PGM_STATUS_FAIL
            return
        address = (self.registers[RENESAS_REG_OTP_ADDRESS_LOW]
                   | (self.registers[RENESAS_REG_OTP_ADDRESS_HIGH] << 8))
        if address >= len(self.otp):
            self._pgm_status = RENESAS_PGM_STATUS_FAIL
            return
        self.otp[address] &= value
        self._pgm_status = 0

    def _ram_append(self, value: int) -> None:
        if self._ram_complete:
            return
        if not self._ram_chunk and self._ram_flushed > 0:
            self._ram_status &= ~0x80
        self._ram_chunk.append(value & 0xFF)
        remaining = self._ram_length - self._ram_flushed
        chunk_limit = min(max(remaining, 1), 2048)
        if len(self._ram_chunk) >= chunk_limit:
            start = self._ram_flushed
            for offset, byte_value in enumerate(self._ram_chunk):
                position = start + offset
                if position < len(self.otp):
                    self.otp[position] &= byte_value
            self._ram_flushed += len(self._ram_chunk)
            self._ram_chunk = bytearray()
            self._ram_status |= 0x80
            if self._ram_flushed >= self._ram_length:
                self._ram_complete = True
                self._ram_status |= 0x40

    def _run_crc_check(self) -> None:
        crc_region = bytes(self.otp[:RENESAS_OTP_TOTAL_BYTES - 4])
        computed = zlib.crc32(crc_region) & 0xFFFFFFFF
        stored = int.from_bytes(
            self.otp[RENESAS_OTP_TOTAL_BYTES - 4:RENESAS_OTP_TOTAL_BYTES], "little"
        )
        self.registers[RENESAS_REG_OTP_CRC:RENESAS_REG_OTP_CRC + 4] = \
            computed.to_bytes(4, "little")
        self._crc_status = (RENESAS_CRC_SUCCEED if computed == stored
                            else RENESAS_CRC_FAIL)
        self.registers[RENESAS_REG_OTP_COMMAND] = self._crc_status


class VirtualI2cBus:
    """Forwards ATCmdI2cTransfer requests to simulated I2C slaves."""

    def __init__(self, max_clock_khz: int = 1000, support_ten_bit: bool = True,
                 support_repeated_start: bool = True, enabled: bool = True) -> None:
        self.max_clock_khz = int(max_clock_khz)
        self.support_ten_bit = bool(support_ten_bit)
        self.support_repeated_start = bool(support_repeated_start)
        self.enabled = bool(enabled)
        self.slaves: List[I2cSlave] = []
        self.last_trace: List[tuple] = []
        self.trace_log: List[List[tuple]] = []

    def add_slave(self, slave: I2cSlave) -> I2cSlave:
        self.slaves.append(slave)
        return slave

    def find_slave(self, address: int, ten_bit: bool) -> Optional[I2cSlave]:
        for slave in self.slaves:
            if slave.address == int(address) and slave.ten_bit == bool(ten_bit):
                return slave
        return None

    def execute(
        self,
        flags: int = 0,
        slave_address: int = 0,
        access_address: int = 0,
        access_address_length: int = 0,
        write_data: bytes = b"",
        write_length: Optional[int] = None,
        read_length: int = 0,
        clock_khz: int = 0,
        timeout_ms: int = 0,
        index: int = 0,
    ) -> I2cTransferResult:
        """Execute one I2C transfer request and return the response fields.

        ``index`` is the device-side auxiliary index from the request. It is
        recorded in the trace as device-side metadata and is never forwarded
        to the virtual I2C slave.
        """
        trace: List[tuple] = []
        self.last_trace = trace
        self.trace_log.append(trace)
        self.trace_log = self.trace_log[-64:]

        def finish(status: int, written: int = 0, read_data: bytes = b"",
                   read_count: Optional[int] = None) -> I2cTransferResult:
            count = len(read_data) if read_count is None else read_count
            return I2cTransferResult(status=status, write_length=written,
                                     read_data=bytes(read_data),
                                     read_length=count, trace=trace)

        raw_write = bytes(write_data)
        if write_length is None:
            write_length = len(raw_write)
        try:
            write_length = int(write_length)
            read_length = int(read_length)
            flags = int(flags)
            slave_address = int(slave_address)
            access_address = int(access_address)
            access_address_length = int(access_address_length)
            clock_khz = int(clock_khz)
            timeout_ms = int(timeout_ms)
            index = int(index)
        except (TypeError, ValueError):
            return finish(I2C_STATUS_INVALID_PARAMETER)

        if not 0 <= index <= I2C_INDEX_MAX:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if not self.enabled:
            return finish(I2C_STATUS_NOT_SUPPORTED)
        if flags & ~(I2C_FLAG_TEN_BIT_ADDRESS | I2C_FLAG_REPEATED_START):
            return finish(I2C_STATUS_INVALID_PARAMETER)
        ten_bit = bool(flags & I2C_FLAG_TEN_BIT_ADDRESS)
        repeated_start = bool(flags & I2C_FLAG_REPEATED_START)
        if ten_bit:
            if not 0 <= slave_address <= 0x3FF:
                return finish(I2C_STATUS_INVALID_PARAMETER)
        elif not 0 <= slave_address <= 0x7F:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if not 0 <= access_address_length <= I2C_ACCESS_ADDRESS_MAX_BYTES:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if access_address < 0:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if access_address_length > 0 and access_address_length < 4:
            maximum = (1 << (access_address_length * 8)) - 1
            if access_address > maximum:
                return finish(I2C_STATUS_INVALID_PARAMETER)
        if not 0 <= write_length <= I2C_PAGE_SIZE:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if not 0 <= read_length <= I2C_PAGE_SIZE:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if write_length > len(raw_write):
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if not 0 <= clock_khz <= I2C_CLOCK_MAX_KHZ:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if not 0 <= timeout_ms <= I2C_TIMEOUT_MAX_MS:
            return finish(I2C_STATUS_INVALID_PARAMETER)
        if ten_bit and not self.support_ten_bit:
            return finish(I2C_STATUS_NOT_SUPPORTED)
        effective_clock = clock_khz if clock_khz else I2C_DEFAULT_CLOCK_KHZ
        effective_timeout = timeout_ms if timeout_ms else I2C_DEFAULT_TIMEOUT_MS
        if effective_clock > self.max_clock_khz:
            return finish(I2C_STATUS_NOT_SUPPORTED)

        prefix = (access_address.to_bytes(access_address_length, "big")
                  if access_address_length else b"")
        combined = prefix + raw_write[:write_length]
        write_phase = bool(combined) or read_length == 0
        if (read_length > 0 and write_phase and repeated_start
                and not self.support_repeated_start):
            return finish(I2C_STATUS_NOT_SUPPORTED)

        slave = self.find_slave(slave_address, ten_bit)
        trace.append(("config", {"clock_khz": effective_clock,
                                 "timeout_ms": effective_timeout,
                                 "index": index}))
        if slave is None:
            trace.append(("start", slave_address, "W" if write_phase else "R",
                          ten_bit, False))
            return finish(I2C_STATUS_ADDRESS_NACK)

        data_acked = 0
        if write_phase:
            trace.append(("start", slave_address, "W", ten_bit, True))
            fault = slave.on_start_write(ten_bit, effective_timeout)
            if fault is not None:
                trace.append(("address_nack", slave_address))
                return finish(fault)
            for index, value in enumerate(combined):
                role = "access" if index < access_address_length else "data"
                fault = slave.on_write_byte(index, value, effective_timeout)
                if fault is not None:
                    trace.append(("write", role, value, False, index))
                    mapped = fault
                    if fault == I2C_STATUS_DATA_NACK:
                        mapped = (I2C_STATUS_ACCESS_NACK if role == "access"
                                  else I2C_STATUS_DATA_NACK)
                    slave.on_stop()
                    trace.append(("stop",))
                    return finish(mapped, data_acked, b"", 0)
                trace.append(("write", role, value, True, index))
                if role == "data":
                    data_acked += 1

        if read_length == 0:
            slave.on_stop()
            trace.append(("stop",))
            return finish(I2C_STATUS_OK, data_acked, b"", 0)

        if write_phase and repeated_start:
            trace.append(("repeated_start",))
            trace.append(("start", slave_address, "R", ten_bit, True))
            fault = slave.on_restart_read(ten_bit, effective_timeout)
        else:
            if write_phase:
                slave.on_stop()
                trace.append(("stop",))
            trace.append(("start", slave_address, "R", ten_bit, True))
            fault = slave.on_start_read(ten_bit, effective_timeout)
        if fault is not None:
            trace.append(("address_nack", slave_address))
            slave.on_stop()
            trace.append(("stop",))
            return finish(fault, data_acked, b"", 0)

        read_bytes = bytearray()
        for index in range(read_length):
            value, fault = slave.on_read_byte(index, effective_timeout)
            if fault is not None:
                trace.append(("read", None, False, index))
                slave.on_stop()
                trace.append(("stop",))
                return finish(fault, data_acked, bytes(read_bytes), len(read_bytes))
            ack = index < read_length - 1
            read_bytes.append(value & 0xFF)
            trace.append(("read", value & 0xFF, ack, index))
        slave.on_stop()
        trace.append(("stop",))
        return finish(I2C_STATUS_OK, data_acked, bytes(read_bytes), read_length)
