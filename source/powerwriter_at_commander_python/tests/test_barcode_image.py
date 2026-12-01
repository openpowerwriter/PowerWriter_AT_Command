# -*- coding: utf-8 -*-
##
# @file    test_barcode_image.py
# @brief   test_barcode_image for the PowerWriter AT project.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Image-based barcode decoding tests (skipped when OpenCV is unavailable)."""

import os
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, ROOT)

from powerwriter_at.barcode_image import BarcodeImageError, decode_barcode_image  # noqa: E402

try:
    import cv2
    import numpy as np
    CV2_AVAILABLE = True
except ImportError:
    cv2 = None
    np = None
    CV2_AVAILABLE = False


@unittest.skipUnless(CV2_AVAILABLE, "OpenCV and NumPy are not installed")
class BarcodeImageTests(unittest.TestCase):
    def test_decode_generated_qr_code(self):
        params = cv2.QRCodeEncoder_Params()
        params.correction_level = cv2.QRCodeEncoder_CORRECT_LEVEL_M
        encoder = cv2.QRCodeEncoder_create(params)
        matrix = encoder.encode("1234567890")
        image = cv2.cvtColor(matrix, cv2.COLOR_GRAY2BGR)
        image = cv2.resize(image, None, fx=8, fy=8,
                           interpolation=cv2.INTER_NEAREST)
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "qr.png")
            self.assertTrue(cv2.imwrite(path, image))
            self.assertEqual(decode_barcode_image(path), "1234567890")

    def test_missing_image(self):
        with self.assertRaises(BarcodeImageError):
            decode_barcode_image(os.path.join(tempfile.gettempdir(),
                                              "powerwriter_at-missing-image.png"))

    def test_corrupted_image(self):
        with tempfile.TemporaryDirectory() as directory:
            path = os.path.join(directory, "bad.png")
            with open(path, "wb") as fp:
                fp.write(b"not an image")
            with self.assertRaises(BarcodeImageError):
                decode_barcode_image(path)


if __name__ == "__main__":
    unittest.main(verbosity=2)
