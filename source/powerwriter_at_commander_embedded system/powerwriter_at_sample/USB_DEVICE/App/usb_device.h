/**
 * @file    usb_device.h
 * @brief   USB Device CDC role for the STM32F407 sample.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef POWERWRITER_USB_DEVICE_H
#define POWERWRITER_USB_DEVICE_H

#include "usbd_core.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief USB Device handle (CDC virtual COM port). */
extern USBD_HandleTypeDef hUsbDeviceFS;

/** @brief Start the USB Device CDC stack. Returns false on failure. */
bool powerwriter_at_usb_device_start(void);

/** @brief Stop and de-initialize the USB Device CDC stack. */
void powerwriter_at_usb_device_stop(void);

/** @brief Whether the PC has enumerated and configured the CDC interface. */
bool powerwriter_at_usb_device_ready(void);

#ifdef __cplusplus
}
#endif

#endif /* POWERWRITER_USB_DEVICE_H */
