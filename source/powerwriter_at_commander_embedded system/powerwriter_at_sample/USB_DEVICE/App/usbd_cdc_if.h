/**
 * @file    usbd_cdc_if.h
 * @brief   USB Device CDC interface for the STM32F407 sample.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef POWERWRITER_USBD_CDC_IF_H
#define POWERWRITER_USBD_CDC_IF_H

#include "usbd_cdc.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief CDC class callbacks registered with the USB Device stack. */
extern USBD_CDC_ItfTypeDef USBD_CDC_fops;

/**
 * @brief Send one console block to the PC over the USB Device CDC port.
 * @param data UTF-8 text bytes.
 * @param size Number of bytes (typically <= 256).
 * @return true when the transfer completed, false on timeout or disconnect.
 */
bool powerwriter_at_usb_device_send(const uint8_t *data, uint16_t size);

#ifdef __cplusplus
}
#endif

#endif /* POWERWRITER_USBD_CDC_IF_H */
