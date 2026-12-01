/**
 * @file    powerwriter_at_app.h
 * @brief   PowerWriter AT host application for the STM32F407 sample.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 *
 * The sample exposes two exclusive modes on the same OTG FS peripheral and
 * UART4 pair:
 *
 *   USB_TO_UART (default)
 *     PC --USB Device CDC--> STM32 --UART4--> PowerWriter
 *
 *   UART_TO_USB
 *     PC --UART4--> STM32 --USB Host CDC--> PowerWriter
 *
 * USART2 stays available as a recovery console in both modes.
 *
 * @note Reference demo only. Static review and build verification completed;
 *       USB enumeration and hardware timing are not validated.
 */
#ifndef POWERWRITER_AT_APP_H
#define POWERWRITER_AT_APP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** @brief Console/AT routing modes. */
typedef enum E_PowerWriterMode
{
    POWERWRITER_AT_MODE_USB_TO_UART = 0, /**< USB Device console, UART4 AT link. */
    POWERWRITER_AT_MODE_UART_TO_USB,     /**< UART4 console, USB Host AT link. */
} E_PowerWriterMode;

/** @brief Command console sources. */
typedef enum E_PowerWriterConsole
{
    POWERWRITER_AT_CONSOLE_NONE = 0,
    POWERWRITER_AT_CONSOLE_USART2,
    POWERWRITER_AT_CONSOLE_USB,
    POWERWRITER_AT_CONSOLE_UART4,
} E_PowerWriterConsole;

/** @brief Initialize the consoles, the default mode and the AT core. */
void powerwriter_at_app_init(void);

/** @brief Poll consoles, USB roles and the AT core. */
void powerwriter_at_app_poll(void);

/** @brief Queue bytes received from one console into its line buffer. */
void powerwriter_at_console_feed(E_PowerWriterConsole source, const uint8_t *data,
                                 size_t size);

/** @brief Notify the application about USB Host state changes. */
void powerwriter_at_app_usb_event(uint8_t event);

/** @brief Whether the OTG FS peripheral currently runs in Host mode. */
bool powerwriter_at_app_usb_is_host(void);

/** @brief Return the current mode. */
E_PowerWriterMode powerwriter_at_app_mode(void);

/** @brief Return a short mode name ("usb to uart" / "uart to usb"). */
const char *powerwriter_at_app_mode_name(void);

#ifdef __cplusplus
}
#endif

#endif /* POWERWRITER_AT_APP_H */
