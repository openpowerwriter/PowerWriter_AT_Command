/**
 * @file    usbd_cdc_if.c
 * @brief   USB Device CDC interface for the STM32F407 sample console.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 *
 * The USB Device CDC port is the command console in "usb to uart" mode.
 * Received bytes are only queued for the main loop; command execution and
 * console replies never run inside the USB interrupt.
 */
#include "usbd_cdc_if.h"

#include "powerwriter_at_app.h"
#include "usb_device.h"

#include <string.h>

#define POWERWRITER_CDC_RX_SIZE CDC_DATA_FS_MAX_PACKET_SIZE
#define POWERWRITER_CDC_TX_SIZE 256U
#define POWERWRITER_CDC_TX_TIMEOUT_MS 200U

static uint8_t g_cdc_rx_buffer[POWERWRITER_CDC_RX_SIZE];
static uint8_t g_cdc_tx_buffer[POWERWRITER_CDC_TX_SIZE];
static volatile bool g_cdc_tx_busy;

static int8_t powerwriter_cdc_init(void)
{
    (void)USBD_CDC_SetTxBuffer(&hUsbDeviceFS, g_cdc_tx_buffer, 0U);
    (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, g_cdc_rx_buffer);
    return (int8_t)USBD_OK;
}

static int8_t powerwriter_cdc_deinit(void)
{
    g_cdc_tx_busy = false;
    return (int8_t)USBD_OK;
}

static int8_t powerwriter_cdc_control(uint8_t command, uint8_t *buffer,
                                      uint16_t length)
{
    (void)command;
    (void)buffer;
    (void)length;
    return (int8_t)USBD_OK;
}

static int8_t powerwriter_cdc_receive(uint8_t *buffer, uint32_t *length)
{
    if (length != NULL && *length > 0U) {
        powerwriter_at_console_feed(POWERWRITER_AT_CONSOLE_USB, buffer, *length);
    }
    (void)USBD_CDC_SetRxBuffer(&hUsbDeviceFS, g_cdc_rx_buffer);
    (void)USBD_CDC_ReceivePacket(&hUsbDeviceFS);
    return (int8_t)USBD_OK;
}

static int8_t powerwriter_cdc_transmit_complete(uint8_t *buffer, uint32_t *length,
                                                uint8_t endpoint)
{
    (void)buffer;
    (void)length;
    (void)endpoint;
    g_cdc_tx_busy = false;
    return (int8_t)USBD_OK;
}

USBD_CDC_ItfTypeDef USBD_CDC_fops = {
    powerwriter_cdc_init,
    powerwriter_cdc_deinit,
    powerwriter_cdc_control,
    powerwriter_cdc_receive,
    powerwriter_cdc_transmit_complete,
};

static bool powerwriter_cdc_wait_idle(uint32_t timeout_ms)
{
    uint32_t start = HAL_GetTick();
    while (g_cdc_tx_busy) {
        if ((HAL_GetTick() - start) >= timeout_ms) {
            return false;
        }
    }
    return true;
}

static bool powerwriter_cdc_send_block(const uint8_t *data, uint16_t size)
{
    if (!powerwriter_at_usb_device_ready() || !powerwriter_cdc_wait_idle(
            POWERWRITER_CDC_TX_TIMEOUT_MS)) {
        return false;
    }

    memcpy(g_cdc_tx_buffer, data, size);
    if (USBD_CDC_SetTxBuffer(&hUsbDeviceFS, g_cdc_tx_buffer, size) != USBD_OK) {
        return false;
    }
    g_cdc_tx_busy = true;
    if (USBD_CDC_TransmitPacket(&hUsbDeviceFS) != USBD_OK) {
        g_cdc_tx_busy = false;
        return false;
    }
    if (!powerwriter_cdc_wait_idle(POWERWRITER_CDC_TX_TIMEOUT_MS)) {
        g_cdc_tx_busy = false;
        return false;
    }
    return true;
}

bool powerwriter_at_usb_device_send(const uint8_t *data, uint16_t size)
{
    if (data == NULL) {
        return false;
    }
    while (size > 0U) {
        uint16_t block = size > POWERWRITER_CDC_TX_SIZE
                             ? (uint16_t)POWERWRITER_CDC_TX_SIZE
                             : size;
        if (!powerwriter_cdc_send_block(data, block)) {
            return false;
        }
        data += block;
        size = (uint16_t)(size - block);
    }
    return true;
}
