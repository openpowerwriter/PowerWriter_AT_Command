/**
 * @file    usb_device.c
 * @brief   USB Device CDC stack startup for the STM32F407 sample.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 *
 * The Device role is exclusive with the USB Host role on the same OTG FS
 * peripheral. The application starts one role at a time.
 */
#include "usb_device.h"

#include "usbd_cdc.h"
#include "usbd_cdc_if.h"
#include "usbd_desc.h"

USBD_HandleTypeDef hUsbDeviceFS;

bool powerwriter_at_usb_device_start(void)
{
    if (USBD_Init(&hUsbDeviceFS, &VCP_Desc, 0U) != USBD_OK) {
        return false;
    }
    if (USBD_RegisterClass(&hUsbDeviceFS, USBD_CDC_CLASS) != USBD_OK) {
        return false;
    }
    if (USBD_CDC_RegisterInterface(&hUsbDeviceFS, &USBD_CDC_fops) != USBD_OK) {
        return false;
    }
    if (USBD_Start(&hUsbDeviceFS) != USBD_OK) {
        return false;
    }
    return true;
}

void powerwriter_at_usb_device_stop(void)
{
    (void)USBD_Stop(&hUsbDeviceFS);
    (void)USBD_DeInit(&hUsbDeviceFS);
}

bool powerwriter_at_usb_device_ready(void)
{
    return hUsbDeviceFS.dev_state == USBD_STATE_CONFIGURED;
}
