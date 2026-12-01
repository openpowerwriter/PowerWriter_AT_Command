# -*- coding: utf-8 -*-
##
# @file    barcode_image.py
# @brief   QR/barcode image decoding (OpenCV).
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Decode a QR code or barcode image into the text used by the barcode API.

OpenCV is an optional build/runtime dependency: manual code entry always works,
while image selection requires ``opencv-contrib-python`` and ``numpy``.  The
module is imported lazily by the CLI/GUI so normal commands do not pay the
import cost.
"""

from __future__ import annotations

from pathlib import Path
from typing import List, Optional


class BarcodeImageError(RuntimeError):
    """Raised when an image cannot be opened or contains no QR/barcode."""


def _load_image(path: str):
    try:
        import cv2
        import numpy as np
    except ImportError as exc:
        raise BarcodeImageError(
            "Image decoding requires OpenCV and NumPy; enter the barcode value manually"
        ) from exc

    image_path = Path(path)
    if not image_path.is_file():
        raise BarcodeImageError("Image file not found: %s" % path)

    # np.fromfile + cv2.imdecode accepts non-ASCII Windows paths, unlike cv2.imread.
    try:
        data = np.fromfile(str(image_path), dtype=np.uint8)
    except OSError as exc:
        raise BarcodeImageError("Cannot read image: %s" % exc) from exc
    image = cv2.imdecode(data, cv2.IMREAD_COLOR)
    if image is None:
        raise BarcodeImageError("Unsupported or corrupted image file: %s" % path)
    return image


def _first_text(values) -> Optional[str]:
    if values is None:
        return None
    if isinstance(values, str):
        return values or None
    for value in values:
        if value:
            return str(value)
    return None


def _decode_qr(cv2, image) -> Optional[str]:
    detector = cv2.QRCodeDetector()
    try:
        ok, texts, _points, _straight = detector.detectAndDecodeMulti(image)
        if ok:
            text = _first_text(texts)
            if text:
                return text
    except (AttributeError, cv2.error):
        pass
    try:
        text, _points, _straight = detector.detectAndDecode(image)
        return text or None
    except cv2.error:
        return None


def _decode_barcode(cv2, image) -> Optional[str]:
    if not hasattr(cv2, "barcode"):
        return None
    try:
        detector = cv2.barcode.BarcodeDetector()
    except (AttributeError, cv2.error):
        return None
    try:
        ok, decoded, _decoded_type, _points = detector.detectAndDecodeWithType(image)
        if ok:
            text = _first_text(decoded)
            if text:
                return text
    except (AttributeError, cv2.error):
        pass
    try:
        ok, decoded, _points = detector.detectAndDecode(image)
        if ok:
            return _first_text(decoded)
    except (AttributeError, cv2.error):
        pass
    return None


def decode_barcode_image(path: str) -> str:
    """Return the text of the first QR code or barcode found in *path*."""
    image = _load_image(path)
    try:
        import cv2
    except ImportError as exc:  # pragma: no cover - handled by _load_image
        raise BarcodeImageError("OpenCV is not installed") from exc

    # Try a few scales because phone screenshots and label photos vary widely.
    scales = (1.0, 2.0, 0.5, 3.0)
    for scale in scales:
        if scale == 1.0:
            candidate = image
        else:
            candidate = cv2.resize(
                image, None, fx=scale, fy=scale, interpolation=cv2.INTER_CUBIC)
        text = _decode_qr(cv2, candidate)
        if not text:
            text = _decode_barcode(cv2, candidate)
        if text:
            if "\x00" in text:
                raise BarcodeImageError("Decoded barcode contains a NUL character")
            return text

    raise BarcodeImageError("No QR code or barcode found in the selected image")
