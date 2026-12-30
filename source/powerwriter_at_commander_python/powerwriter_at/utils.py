# -*- coding: utf-8 -*-
##
# @file    utils.py
# @brief   Formatting and AES material helpers.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Formatting helpers shared by the CLI and GUI (protocol independent)."""

from __future__ import annotations

import re
import sys
from pathlib import Path


def resource_root() -> Path:
    """
    Return the root directory that contains the ``lib/`` and ``assets/`` folders.

    For a normal source checkout this is the project directory. For a
    PyInstaller one-file bundle it is the temporary extraction directory
    (``sys._MEIPASS``).
    """
    bundle_root = getattr(sys, "_MEIPASS", None)
    if bundle_root:
        return Path(bundle_root)
    return Path(__file__).resolve().parent.parent


def parse_aes_material(value, label: str = "AES key") -> bytes:
    """Parse a 16-byte AES key/IV from bytes or 32 hexadecimal digits.

    Spaces, commas, colons, hyphens and ``0x`` prefixes are accepted so
    values copied from a device configuration are easy to paste.
    """
    if isinstance(value, (bytes, bytearray)):
        data = bytes(value)
    elif isinstance(value, str):
        text = re.sub(r"0x", "", value.strip(), flags=re.IGNORECASE)
        text = re.sub(r"[\s:,\-]", "", text)
        if len(text) != 32 or not re.fullmatch(r"[0-9a-fA-F]{32}", text):
            raise ValueError(
                "%s must contain exactly 32 hexadecimal digits (16 bytes)"
                % label
            )
        data = bytes.fromhex(text)
    else:
        raise ValueError("%s must be bytes or a hexadecimal string" % label)
    if len(data) != 16:
        raise ValueError(
            "%s must contain exactly 32 hexadecimal digits (16 bytes)" % label
        )
    return data


def parse_hex_bytes(value: str) -> bytes:
    """Parse hexadecimal byte text into bytes.

    Whitespace, commas, colons, hyphens and ``0x`` prefixes are accepted, so
    values such as ``"01 02 0A"``, ``"0x01,0x02"`` and ``"01:02:0A"`` all
    produce the same byte sequence. An empty or separator-only string returns
    b"". Raises ValueError on odd digit counts or non-hexadecimal characters.
    """
    if not isinstance(value, str):
        raise ValueError("hexadecimal data must be text")
    text = re.sub(r"0x", "", value, flags=re.IGNORECASE)
    text = re.sub(r"[\s,:\-]", "", text)
    if len(text) % 2:
        raise ValueError("hexadecimal data has an odd number of digits")
    try:
        return bytes.fromhex(text)
    except ValueError as exc:
        raise ValueError("hexadecimal data contains invalid characters") from exc


def hexdump(data: bytes, base: int = 0, width: int = 16) -> str:
    """Return a classic hexadecimal + ASCII dump."""
    lines = []
    for offset in range(0, len(data), width):
        chunk = data[offset:offset + width]
        hex_part = " ".join("%02X" % b for b in chunk).ljust(width * 3 - 1)
        ascii_part = "".join(chr(b) if 32 <= b < 127 else "." for b in chunk)
        lines.append("%08X  %s  |%s|" % ((base + offset) & 0xFFFFFFFF,
                                         hex_part, ascii_part))
    return "\n".join(lines)


def decode_project_name_bytes(raw: bytes, oem: str = "") -> str:
    """Decode a project/firmware name from device bytes.

    PWX1 names are UTF-8; older device families use GB2312/GBK (decoded with
    the broader GB18030 codec). To auto-detect without requiring writer info,
    strict UTF-8 is tried first and GB18030 is used only when the bytes are
    not valid UTF-8. When the writer OEM is known and starts with ``PWX1``,
    UTF-8 remains the preferred decoding as well.
    """
    data = bytes(raw).split(b"\x00", 1)[0]
    if not data:
        return ""
    try:
        return data.decode("utf-8")
    except UnicodeDecodeError:
        return data.decode("gb18030", "replace")


def format_bytes(data: bytes, encoding: str = "utf-8") -> str:
    """Try to display response data as text; fall back to a hex dump."""
    try:
        return data.decode(encoding)
    except UnicodeDecodeError:
        return hexdump(data)
