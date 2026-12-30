# -*- coding: utf-8 -*-
##
# @file    errors.py
# @brief   PowerWriter AT exception types.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Exceptions raised by the PowerWriter AT Python binding."""

from __future__ import annotations

from typing import Optional

from .constants import (
    ATError,
    describe_error,
    describe_i2c_status,
    describe_target_action_status,
    describe_target_checksum_status,
    format_error,
)


class PowerWriterATError(Exception):
    """A device communication error or an error returned by the device."""

    def __init__(self, code: int, message: Optional[str] = None) -> None:
        self.code = int(code)
        try:
            self.error = ATError(self.code)
        except ValueError:
            self.error = None
        self.description = describe_error(self.code)
        self.detail = message if message != self.description else None
        text = format_error(self.code, self.description)
        if self.detail:
            text += " (%s)" % self.detail
        super().__init__(text)


class PowerWriterI2cError(PowerWriterATError):
    """An I2C pass-through transfer failed; carries the detailed I2C status."""

    def __init__(self, code: int, i2c_status: int,
                 message: Optional[str] = None) -> None:
        self.i2c_status = int(i2c_status)
        if message is None:
            message = "I2C status %d: %s" % (
                self.i2c_status,
                describe_i2c_status(self.i2c_status),
            )
        super().__init__(code, message)


class PowerWriterTargetChecksumError(PowerWriterATError):
    """Target checksum reading failed; carries the detailed operation status."""

    def __init__(self, code: int, checksum_status: int,
                 message: Optional[str] = None) -> None:
        self.checksum_status = int(checksum_status)
        if message is None:
            message = "target checksum status %d: %s" % (
                self.checksum_status,
                describe_target_checksum_status(self.checksum_status),
            )
        super().__init__(code, message)


class PowerWriterTargetActionError(PowerWriterATError):
    """Target action failed; carries the detailed operation status."""

    def __init__(self, code: int, action_status: int,
                 message: Optional[str] = None) -> None:
        self.action_status = int(action_status)
        if message is None:
            message = "target action status %d: %s" % (
                self.action_status,
                describe_target_action_status(self.action_status),
            )
        super().__init__(code, message)


class ATLibraryNotFound(RuntimeError):
    """No usable PowerWriter AT shared library could be found."""


class ATLibraryLoadError(RuntimeError):
    """A library file exists but cannot be loaded (for example, wrong architecture)."""
