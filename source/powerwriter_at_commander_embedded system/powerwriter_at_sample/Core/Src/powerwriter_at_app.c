/**
 * @file    powerwriter_at_app.c
 * @brief   PowerWriter AT host application for the STM32F407 sample.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 *
 * Two exclusive routing modes share the same OTG FS peripheral and UART4:
 *
 *   usb to uart (default)
 *     PC --USB Device CDC--> STM32 --UART4--> PowerWriter
 *     USB Device CDC is the command console; UART4 carries AT frames.
 *
 *   uart to usb
 *     PC --UART4--> STM32 --USB Host CDC--> PowerWriter
 *     UART4 is the command console; USB Host carries AT frames.
 *
 * USART2 (PA2/PA3, 115200 8N1) always accepts commands as a recovery
 * console. Replies go to the interface that issued the command, with a
 * copy on USART2.
 *
 * @note Reference demo only. This file is statically reviewed and builds, but
 *       USB Device/Host enumeration, VBUS polarity and real timing have not
 *       been validated on hardware or in a chip-level USB simulator. See the
 *       README "定位与验证边界" section before production use.
 */
#include "powerwriter_at_app.h"

#include "main.h"
#include "usb_device.h"
#include "usb_host.h"
#include "usbd_cdc_if.h"
#include "usbh_cdc.h"
#include "usbh_platform.h"

#include "powerwriter_at_api.h"
#include "3rd/crc/crc.h"

#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define POWERWRITER_AT_CONSOLE_BAUDRATE 115200U
#define POWERWRITER_AT_UART_BAUDRATE 9600U
#define POWERWRITER_AT_CONSOLE_LINE_SIZE 512U
#define POWERWRITER_AT_CONSOLE_PRINT_SIZE 512U
/* One USB FS bulk packet per request: the CDC class completes a request only
 * on a short packet, so a one-packet buffer keeps the callback prompt. */
#define POWERWRITER_AT_USB_RECEIVE_SIZE CDC_DATA_FS_MAX_PACKET_SIZE
#define POWERWRITER_AT_PROJECT_BUFFER_SIZE (64U * 1024U)
#define POWERWRITER_AT_PROJECT_NAME_SIZE (PW_MAX_FILE_NAME + 1U)
#define POWERWRITER_AT_PROJECT_PASSWORD_SIZE 32U
#define POWERWRITER_AT_READ_MAX_SIZE (1024U * 1024U)
#define POWERWRITER_AT_TIMEOUT_MAX 0x7FFFFFFFU
#define POWERWRITER_AT_COMMAND_TOKENS 32
#define POWERWRITER_AT_PROJECT_PROGRESS_STEP 10
#define POWERWRITER_AT_CONSOLE_SLOTS 2U

extern UART_HandleTypeDef huart4;

typedef struct PowerWriterConsoleLines
{
    char lines[POWERWRITER_AT_CONSOLE_SLOTS][POWERWRITER_AT_CONSOLE_LINE_SIZE];
    volatile uint16_t lengths[POWERWRITER_AT_CONSOLE_SLOTS];
    volatile uint8_t write_slot;
    volatile uint8_t read_slot;
    volatile uint8_t count;
    volatile bool discarding;
} PowerWriterConsoleLines;

static UART_HandleTypeDef g_console_uart;
static PowerWriterConsoleLines g_console_lines[POWERWRITER_AT_CONSOLE_UART4 + 1];
static E_PowerWriterConsole g_active_console = POWERWRITER_AT_CONSOLE_NONE;
static E_PowerWriterConsole g_mode_console = POWERWRITER_AT_CONSOLE_USB;

static S_ATChannel g_channel;
static bool g_channel_initialized;
static E_PowerWriterMode g_mode = POWERWRITER_AT_MODE_USB_TO_UART;
static bool g_mode_ready;
static bool g_usb_is_host;
static bool g_usb_role_ready;
static bool g_host_cdc_ready;
static bool g_demo_running;

static uint8_t g_uart_at_byte;
static uint8_t g_console_byte;
static uint8_t g_usb_receive_buffer[POWERWRITER_AT_USB_RECEIVE_SIZE];
static uint32_t g_at_baudrate = POWERWRITER_AT_UART_BAUDRATE;

static uint8_t g_project_buffer[POWERWRITER_AT_PROJECT_BUFFER_SIZE];
static size_t g_project_length;
static char g_project_name[POWERWRITER_AT_PROJECT_NAME_SIZE];
static char g_project_password[POWERWRITER_AT_PROJECT_PASSWORD_SIZE];
static bool g_project_upload_active;
static int g_project_progress_percent = -1;

static bool g_write_active;
static uint32_t g_write_total;

static void powerwriter_at_console_printf(const char *format, ...);
static bool powerwriter_at_stream_out(S_ATCmdFrame *frame, int timeout);
static void powerwriter_at_event_out(void *object, S_ATCmdEvent event);

/* ------------------------------------------------------------------------- */
/* Small helpers                                                             */
/* ------------------------------------------------------------------------- */
static bool powerwriter_text_equals(const char *left, const char *right)
{
    return left != NULL && right != NULL && strcmp(left, right) == 0;
}

static bool powerwriter_text_equals_ignore_case(const char *left, const char *right)
{
    if (left == NULL || right == NULL) {
        return false;
    }
    while (*left != '\0' && *right != '\0') {
        if (tolower((unsigned char)*left) != tolower((unsigned char)*right)) {
            return false;
        }
        ++left;
        ++right;
    }
    return *left == '\0' && *right == '\0';
}

static uint32_t powerwriter_parse_u32(const char *text, uint32_t fallback)
{
    if (text == NULL || *text == '\0') {
        return fallback;
    }
    char *end = NULL;
    unsigned long value = strtoul(text, &end, 0);
    if (end == text || (end != NULL && *end != '\0')) {
        return fallback;
    }
    return (uint32_t)value;
}

/** @brief Strict unsigned parser: rejects signs, trailing text and overflow. */
static bool powerwriter_parse_u32_strict(const char *text, uint32_t *value)
{
    if (text == NULL || *text == '\0' || *text == '-' || *text == '+') {
        return false;
    }
    errno = 0;
    char *end = NULL;
    unsigned long parsed = strtoul(text, &end, 0);
    if (end == text || *end != '\0' || errno == ERANGE ||
        parsed > (unsigned long)UINT32_MAX) {
        return false;
    }
    *value = (uint32_t)parsed;
    return true;
}

/** @brief Read an optional "-t <ms>" value; returns false on invalid input. */
static bool powerwriter_parse_timeout_option(char *tokens[], int count,
                                             uint32_t fallback,
                                             uint32_t *timeout)
{
    uint32_t result = fallback;
    for (int index = 1; index < count; ++index) {
        if (strcmp(tokens[index], "-t") != 0) {
            continue;
        }
        uint32_t parsed = 0U;
        if (index + 1 >= count ||
            !powerwriter_parse_u32_strict(tokens[index + 1], &parsed) ||
            parsed > POWERWRITER_AT_TIMEOUT_MAX) {
            return false;
        }
        result = parsed;
        ++index;
    }
    *timeout = result;
    return true;
}

static int powerwriter_hex_digit(char value)
{
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

static bool powerwriter_parse_hex(const char *text, uint8_t *buffer, size_t capacity,
                                   size_t *length)
{
    size_t count = 0;
    int high = -1;
    if (text == NULL || buffer == NULL || length == NULL) {
        return false;
    }
    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
        text += 2;
    }
    for (; *text != '\0'; ++text) {
        char value = *text;
        if (value == ' ' || value == ':' || value == ',' || value == '-') {
            continue;
        }
        int digit = powerwriter_hex_digit(value);
        if (digit < 0) {
            return false;
        }
        if (high < 0) {
            high = digit;
        } else {
            if (count >= capacity) {
                return false;
            }
            buffer[count++] = (uint8_t)((high << 4) | digit);
            high = -1;
        }
    }
    if (high >= 0) {
        return false;
    }
    *length = count;
    return true;
}

static int powerwriter_tokenize(char *line, char *tokens[], int capacity)
{
    int count = 0;
    char *cursor = line;
    while (*cursor != '\0' && count < capacity) {
        while (*cursor == ' ' || *cursor == '\t') {
            ++cursor;
        }
        if (*cursor == '\0') {
            break;
        }
        tokens[count++] = cursor;
        while (*cursor != '\0' && *cursor != ' ' && *cursor != '\t') {
            ++cursor;
        }
        if (*cursor != '\0') {
            *cursor++ = '\0';
        }
    }
    return count;
}

static bool powerwriter_tokens_contain(char *tokens[], int count, const char *value)
{
    for (int index = 0; index < count; ++index) {
        if (strcmp(tokens[index], value) == 0) {
            return true;
        }
    }
    return false;
}

static bool powerwriter_require_confirmation(char *tokens[], int count,
                                             const char *action)
{
    if (powerwriter_tokens_contain(tokens, count, "-y")) {
        return true;
    }
    powerwriter_at_console_printf(
        "%s modifies device or target chip data; add -y to confirm\r\n", action);
    return false;
}

/* ------------------------------------------------------------------------- */
/* Console                                                                   */
/* ------------------------------------------------------------------------- */
static bool powerwriter_console_valid(E_PowerWriterConsole source)
{
    if (source == POWERWRITER_AT_CONSOLE_USART2) {
        return true;
    }
    if (source == POWERWRITER_AT_CONSOLE_USB) {
        return powerwriter_at_usb_device_ready();
    }
    if (source == POWERWRITER_AT_CONSOLE_UART4) {
        return g_mode == POWERWRITER_AT_MODE_UART_TO_USB;
    }
    return false;
}

static void powerwriter_console_write_raw(E_PowerWriterConsole source,
                                          const char *text, uint16_t size)
{
    if (text == NULL || size == 0U) {
        return;
    }
    if (source == POWERWRITER_AT_CONSOLE_USART2) {
        (void)HAL_UART_Transmit(&g_console_uart, (uint8_t *)text, size, 1000U);
    } else if (source == POWERWRITER_AT_CONSOLE_USB) {
        (void)powerwriter_at_usb_device_send((const uint8_t *)text, size);
    } else if (source == POWERWRITER_AT_CONSOLE_UART4 &&
               g_mode == POWERWRITER_AT_MODE_UART_TO_USB) {
        (void)HAL_UART_Transmit(&huart4, (uint8_t *)text, size, 1000U);
    }
}

static void powerwriter_console_write_string(E_PowerWriterConsole source,
                                             const char *text)
{
    if (text == NULL) {
        return;
    }
    size_t length = strlen(text);
    if (length > UINT16_MAX) {
        length = UINT16_MAX;
    }
    powerwriter_console_write_raw(source, text, (uint16_t)length);
}

static void powerwriter_console_write(const char *text, uint16_t size)
{
    E_PowerWriterConsole sink = g_active_console;
    if (!powerwriter_console_valid(sink)) {
        sink = g_mode_console;
    }
    if (!powerwriter_console_valid(sink)) {
        sink = POWERWRITER_AT_CONSOLE_USART2;
    }
    powerwriter_console_write_raw(sink, text, size);
    if (sink != POWERWRITER_AT_CONSOLE_USART2) {
        powerwriter_console_write_raw(POWERWRITER_AT_CONSOLE_USART2, text, size);
    }
}

static void powerwriter_at_console_printf(const char *format, ...)
{
    char output[POWERWRITER_AT_CONSOLE_PRINT_SIZE];
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(output, sizeof(output), format, arguments);
    va_end(arguments);
    if (length <= 0) {
        return;
    }
    if ((size_t)length >= sizeof(output)) {
        length = (int)sizeof(output) - 1;
    }
    powerwriter_console_write(output, (uint16_t)length);
}

/** @brief Print an asynchronous event to USART2 and the current mode console. */
static void powerwriter_console_event(const char *format, ...)
{
    char output[POWERWRITER_AT_CONSOLE_PRINT_SIZE];
    va_list arguments;
    va_start(arguments, format);
    int length = vsnprintf(output, sizeof(output), format, arguments);
    va_end(arguments);
    if (length <= 0) {
        return;
    }
    if ((size_t)length >= sizeof(output)) {
        length = (int)sizeof(output) - 1;
    }
    powerwriter_console_write_raw(POWERWRITER_AT_CONSOLE_USART2, output,
                                  (uint16_t)length);
    if (g_mode_console != POWERWRITER_AT_CONSOLE_USART2) {
        powerwriter_console_write_raw(g_mode_console, output, (uint16_t)length);
    }
}

void powerwriter_at_console_feed(E_PowerWriterConsole source, const uint8_t *data,
                                 size_t size)
{
    if (source <= POWERWRITER_AT_CONSOLE_NONE ||
        source > POWERWRITER_AT_CONSOLE_UART4 || data == NULL) {
        return;
    }
    PowerWriterConsoleLines *console = &g_console_lines[source];
    for (size_t index = 0; index < size; ++index) {
        char value = (char)data[index];
        bool end_of_line = (value == '\r' || value == '\n');

        if (console->discarding) {
            if (end_of_line) {
                console->discarding = false;
            }
            continue;
        }
        if (console->count >= POWERWRITER_AT_CONSOLE_SLOTS) {
            /* The main loop has not drained the queue yet; drop this line. */
            if (!end_of_line) {
                console->discarding = true;
            }
            continue;
        }
        if (end_of_line) {
            uint8_t slot = console->write_slot;
            if (console->lengths[slot] > 0U) {
                console->lines[slot][console->lengths[slot]] = '\0';
                console->count++;
                if (console->count < POWERWRITER_AT_CONSOLE_SLOTS) {
                    console->write_slot = (uint8_t)((slot + 1U) %
                                                    POWERWRITER_AT_CONSOLE_SLOTS);
                    console->lengths[console->write_slot] = 0U;
                }
            }
            continue;
        }
        if (value == 8 || value == 127) {
            if (console->lengths[console->write_slot] > 0U) {
                console->lengths[console->write_slot]--;
            }
            continue;
        }
        uint16_t length = console->lengths[console->write_slot];
        if (length < (POWERWRITER_AT_CONSOLE_LINE_SIZE - 1U)) {
            console->lines[console->write_slot][length] = value;
            console->lengths[console->write_slot] = (uint16_t)(length + 1U);
        } else {
            /* Drop the whole overlong line; never execute a truncated command. */
            console->lengths[console->write_slot] = 0U;
            console->discarding = true;
        }
    }
}

static void powerwriter_console_uart_init(void)
{
    __HAL_RCC_USART2_CLK_ENABLE();
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef gpio = {0};
    gpio.Pin = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode = GPIO_MODE_AF_PP;
    gpio.Pull = GPIO_PULLUP;
    gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    g_console_uart.Instance = USART2;
    g_console_uart.Init.BaudRate = POWERWRITER_AT_CONSOLE_BAUDRATE;
    g_console_uart.Init.WordLength = UART_WORDLENGTH_8B;
    g_console_uart.Init.StopBits = UART_STOPBITS_1;
    g_console_uart.Init.Parity = UART_PARITY_NONE;
    g_console_uart.Init.Mode = UART_MODE_TX_RX;
    g_console_uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
    g_console_uart.Init.OverSampling = UART_OVERSAMPLING_16;
    if (HAL_UART_Init(&g_console_uart) != HAL_OK) {
        Error_Handler();
    }

    HAL_NVIC_SetPriority(USART2_IRQn, 5U, 0U);
    HAL_NVIC_EnableIRQ(USART2_IRQn);
    (void)HAL_UART_Receive_IT(&g_console_uart, &g_console_byte, 1U);
}

/* ------------------------------------------------------------------------- */
/* Core porting                                                              */
/* ------------------------------------------------------------------------- */
uint32_t GetSystemTick(void)
{
    return HAL_GetTick();
}

void ATSleep(uint32_t milliseconds)
{
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < milliseconds) {
        if (g_usb_is_host && g_usb_role_ready) {
            MX_USB_HOST_Process();
        }
        HAL_Delay(1U);
    }
}

uint32_t GetCrc32(const void *data, size_t size)
{
    return crc32(data, (int)size);
}

/** @brief Allocate dynamic memory for the AT core from the MCU heap. */
void *PowerWriterATMemoryAllocate(size_t size)
{
    return malloc(size);
}

/** @brief Release dynamic memory allocated by PowerWriterATMemoryAllocate. */
void PowerWriterATMemoryFree(void *pointer)
{
    free(pointer);
}

int __io_putchar(int character)
{
    (void)character;
    return character;
}

/* ------------------------------------------------------------------------- */
/* USB role and mode                                                         */
/* ------------------------------------------------------------------------- */
bool powerwriter_at_app_usb_is_host(void)
{
    return g_usb_is_host;
}

E_PowerWriterMode powerwriter_at_app_mode(void)
{
    return g_mode;
}

const char *powerwriter_at_app_mode_name(void)
{
    return g_mode == POWERWRITER_AT_MODE_USB_TO_UART ? "usb to uart"
                                                     : "uart to usb";
}

static bool powerwriter_usb_select_role(bool host)
{
    if (g_usb_role_ready && host == g_usb_is_host) {
        return true;
    }

    HAL_NVIC_DisableIRQ(OTG_FS_IRQn);

    if (g_usb_role_ready) {
        if (g_usb_is_host) {
            powerwriter_at_usb_host_stop();
        } else {
            powerwriter_at_usb_device_stop();
        }
    }
    g_host_cdc_ready = false;
    g_usb_is_host = host;
    HAL_NVIC_ClearPendingIRQ(OTG_FS_IRQn);

    bool started;
    if (host) {
        started = powerwriter_at_usb_host_start();
        if (!started) {
            powerwriter_at_usb_host_stop();
        }
    } else {
        started = powerwriter_at_usb_device_start();
        if (!started) {
            powerwriter_at_usb_device_stop();
        }
    }
    g_usb_role_ready = started;

    if (started) {
        HAL_NVIC_ClearPendingIRQ(OTG_FS_IRQn);
        HAL_NVIC_EnableIRQ(OTG_FS_IRQn);
    } else {
        HAL_NVIC_DisableIRQ(OTG_FS_IRQn);
    }
    return started;
}

static void powerwriter_uart4_configure(uint32_t baudrate)
{
    (void)HAL_UART_DeInit(&huart4);
    huart4.Init.BaudRate = baudrate;
    if (HAL_UART_Init(&huart4) != HAL_OK) {
        return;
    }
    (void)HAL_UART_Receive_IT(&huart4, &g_uart_at_byte, 1U);
}

static bool powerwriter_core_start(void)
{
    if (g_channel_initialized) {
        powerwriter_at_deinit(&g_channel);
        g_channel_initialized = false;
    }
    g_channel_initialized = powerwriter_at_init(&g_channel, false,
                                                powerwriter_at_stream_out,
                                                powerwriter_at_event_out);
    return g_channel_initialized;
}

static bool powerwriter_mode_select(E_PowerWriterMode mode)
{
    if (g_mode_ready && mode == g_mode && g_usb_role_ready) {
        return true;
    }

    HAL_NVIC_DisableIRQ(UART4_IRQn);
    bool usb_ok;
    if (mode == POWERWRITER_AT_MODE_USB_TO_UART) {
        usb_ok = powerwriter_usb_select_role(false);
        powerwriter_uart4_configure(g_at_baudrate);
        g_mode = POWERWRITER_AT_MODE_USB_TO_UART;
        g_mode_console = POWERWRITER_AT_CONSOLE_USB;
    } else {
        usb_ok = powerwriter_usb_select_role(true);
        powerwriter_uart4_configure(POWERWRITER_AT_CONSOLE_BAUDRATE);
        g_mode = POWERWRITER_AT_MODE_UART_TO_USB;
        g_mode_console = POWERWRITER_AT_CONSOLE_UART4;
    }
    g_mode_ready = true;
    g_active_console = g_mode_console;
    (void)powerwriter_core_start();

    HAL_NVIC_ClearPendingIRQ(UART4_IRQn);
    HAL_NVIC_EnableIRQ(UART4_IRQn);
    return usb_ok;
}

/* ------------------------------------------------------------------------- */
/* AT transport                                                              */
/* ------------------------------------------------------------------------- */
static bool powerwriter_at_stream_out(S_ATCmdFrame *frame, int timeout)
{
    (void)timeout;
    if (frame == NULL) {
        return false;
    }
    if (g_mode == POWERWRITER_AT_MODE_USB_TO_UART) {
        uint32_t baudrate = huart4.Init.BaudRate;
        if (baudrate == 0U) {
            baudrate = POWERWRITER_AT_UART_BAUDRATE;
        }
        /* Cover the wire time of the whole frame plus a margin; the AT
         * response timeout must not truncate a long broadcast frame. */
        uint32_t wait =
            1000U + (frame->m_frameLength * 10U * 1000U) / baudrate;
        if (wait > 60000U) {
            wait = 60000U;
        }
        return HAL_UART_Transmit(&huart4, (uint8_t *)frame, frame->m_frameLength,
                                 wait) == HAL_OK;
    }
    if (!g_host_cdc_ready) {
        return false;
    }
    return USBH_CDC_Transmit(powerwriter_at_usb_host_handle(),
                             (uint8_t *)frame, frame->m_frameLength) == USBH_OK;
}

static void powerwriter_at_event_out(void *object, S_ATCmdEvent event)
{
    (void)object;
    (void)event;
}

static bool powerwriter_at_link_ready(void)
{
    if (!g_channel_initialized) {
        return false;
    }
    if (g_mode == POWERWRITER_AT_MODE_USB_TO_UART) {
        return true;
    }
    return g_host_cdc_ready;
}

void powerwriter_at_app_usb_event(uint8_t event)
{
    switch (event) {
    case HOST_USER_CONNECTION:
        g_host_cdc_ready = false;
        powerwriter_console_event("USB device connected, enumerating...\r\n");
        break;
    case HOST_USER_CLASS_ACTIVE:
        g_host_cdc_ready = true;
        powerwriter_console_event(
            "USB CDC ready (VID:PID %04X:%04X)\r\n",
            (unsigned)powerwriter_at_usb_host_handle()->device.DevDesc.idVendor,
            (unsigned)powerwriter_at_usb_host_handle()->device.DevDesc.idProduct);
        (void)USBH_CDC_Receive(powerwriter_at_usb_host_handle(),
                               g_usb_receive_buffer,
                               POWERWRITER_AT_USB_RECEIVE_SIZE);
        break;
    case HOST_USER_DISCONNECTION:
        g_host_cdc_ready = false;
        powerwriter_console_event("USB device disconnected\r\n");
        break;
    default:
        break;
    }
}

void USBH_CDC_ReceiveCallback(USBH_HandleTypeDef *host)
{
    uint16_t size = USBH_CDC_GetLastReceivedDataSize(host);
    if (g_mode == POWERWRITER_AT_MODE_UART_TO_USB && g_channel_initialized &&
        size > 0U) {
        (void)powerwriter_at_datain(&g_channel, g_usb_receive_buffer, (size_t)size);
    }
    (void)USBH_CDC_Receive(host, g_usb_receive_buffer,
                           POWERWRITER_AT_USB_RECEIVE_SIZE);
}

void USBH_CDC_TransmitCallback(USBH_HandleTypeDef *host)
{
    (void)host;
}

/* ------------------------------------------------------------------------- */
/* UART interrupts                                                           */
/* ------------------------------------------------------------------------- */
void UART4_IRQHandler(void)
{
    HAL_UART_IRQHandler(&huart4);
}

void USART2_IRQHandler(void)
{
    HAL_UART_IRQHandler(&g_console_uart);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *uart)
{
    if (uart->Instance == UART4) {
        if (g_mode == POWERWRITER_AT_MODE_UART_TO_USB) {
            powerwriter_at_console_feed(POWERWRITER_AT_CONSOLE_UART4,
                                        &g_uart_at_byte, 1U);
        } else if (g_channel_initialized) {
            (void)powerwriter_at_datain(&g_channel, &g_uart_at_byte, 1U);
        }
        (void)HAL_UART_Receive_IT(&huart4, &g_uart_at_byte, 1U);
        return;
    }
    if (uart->Instance == USART2) {
        powerwriter_at_console_feed(POWERWRITER_AT_CONSOLE_USART2,
                                    &g_console_byte, 1U);
        (void)HAL_UART_Receive_IT(&g_console_uart, &g_console_byte, 1U);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *uart)
{
    /* An overrun aborts HAL RX; re-arm so a noisy console cannot go deaf. */
    if (uart->Instance == UART4) {
        __HAL_UART_CLEAR_OREFLAG(uart);
        __HAL_UART_CLEAR_NEFLAG(uart);
        __HAL_UART_CLEAR_FEFLAG(uart);
        __HAL_UART_CLEAR_PEFLAG(uart);
        (void)HAL_UART_Receive_IT(&huart4, &g_uart_at_byte, 1U);
        return;
    }
    if (uart->Instance == USART2) {
        __HAL_UART_CLEAR_OREFLAG(uart);
        __HAL_UART_CLEAR_NEFLAG(uart);
        __HAL_UART_CLEAR_FEFLAG(uart);
        __HAL_UART_CLEAR_PEFLAG(uart);
        (void)HAL_UART_Receive_IT(&g_console_uart, &g_console_byte, 1U);
    }
}

/* ------------------------------------------------------------------------- */
/* AT operations                                                             */
/* ------------------------------------------------------------------------- */
static int powerwriter_at_show_info(void)
{
    S_ATCmdRspWriterInfo information;
    if (!powerwriter_at_get_writer_info(&g_channel, &information)) {
        powerwriter_at_console_printf(
            "info failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf(
        "Model       : %.*s\r\nSN          : %.*s\r\nHardware    : %.*s\r\n"
        "Bootloader  : %.*s\r\nInterface FW: %.*s\r\n",
        PW_OEM_LENGTH, (const char *)information.m_oem,
        PW_SN_LENGTH, (const char *)information.m_sn,
        PW_VERSION_LENGTH, (const char *)information.m_hardwareVersion,
        PW_VERSION_LENGTH, (const char *)information.m_bootloaderVersion,
        PW_VERSION_LENGTH, (const char *)information.m_interfaceVersion);
    return 0;
}

static int powerwriter_at_show_config(void)
{
    S_ATCmdRspWriterCfg configuration;
    if (!powerwriter_at_get_writer_config(&g_channel, &configuration)) {
        powerwriter_at_console_printf(
            "config failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf(
        "Target       : %.*s / %.*s / %.*s\r\n"
        "Erase type   : %u\r\nVEXT         : %u\r\nClock        : %u\r\n"
        "Buzzer       : %u\r\nOB update    : %u\r\nAuto detect  : %u\r\n"
        "Auto debounce: %u / %u ms\r\nReset pin    : %u\r\n",
        PW_TARGET_NAME_MAX, (const char *)configuration.m_targetName.m_targetVendor,
        PW_TARGET_NAME_MAX, (const char *)configuration.m_targetName.m_targetSeries,
        PW_TARGET_NAME_MAX, (const char *)configuration.m_targetName.m_targetModel,
        (unsigned)configuration.m_baseCfg.m_eraseType,
        (unsigned)configuration.m_baseCfg.m_outputVEXTType,
        (unsigned)configuration.m_baseCfg.m_clockType,
        (unsigned)configuration.m_baseCfg.m_buzzerEnable,
        (unsigned)configuration.m_baseCfg.m_obUpdateType,
        (unsigned)configuration.m_offlineCfg.m_targetAutoEnable,
        (unsigned)configuration.m_offlineCfg.m_targetAutoInDebounce,
        (unsigned)configuration.m_offlineCfg.m_targetAutoOutDebounce,
        (unsigned)configuration.m_outputCtrlCfg.m_resetType);
    return 0;
}

static int powerwriter_at_connect_target(void)
{
    if (!powerwriter_at_target_connect(&g_channel)) {
        powerwriter_at_console_printf(
            "connect failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Target connect command sent\r\n");
    return 0;
}

static int powerwriter_at_show_status(void)
{
    uint32_t start = HAL_GetTick();
    while ((HAL_GetTick() - start) < 5000U) {
        if (powerwriter_at_target_status(&g_channel)) {
            powerwriter_at_console_printf("Target chip connected\r\n");
            return 0;
        }
        ATSleep(50U);
    }
    powerwriter_at_console_printf(
        "Target chip not connected (0x%08X)\r\n",
        (unsigned)powerwriter_at_last_error(&g_channel));
    return -1;
}

static int powerwriter_at_show_chip_id(void)
{
    S_ATCmdRspTargetChipID chip;
    if (!powerwriter_at_target_id(&g_channel, &chip)) {
        powerwriter_at_console_printf(
            "id failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    uint32_t size = chip.m_CIDSize;
    if (size > sizeof(chip.m_CIDData)) {
        size = sizeof(chip.m_CIDData);
    }
    powerwriter_at_console_printf("Target chip ID:");
    for (uint32_t index = 0U; index < size; ++index) {
        powerwriter_at_console_printf(" %02X", chip.m_CIDData[index]);
    }
    powerwriter_at_console_printf("\r\n");
    return 0;
}

static int powerwriter_at_read_memory(uint32_t address, uint32_t size)
{
    if (size == 0U) {
        powerwriter_at_console_printf("Read size must be greater than 0\r\n");
        return -1;
    }
    if (size > POWERWRITER_AT_READ_MAX_SIZE) {
        powerwriter_at_console_printf("Read size must be 1..%u bytes\r\n",
                                      (unsigned)POWERWRITER_AT_READ_MAX_SIZE);
        return -1;
    }
    uint32_t offset = 0U;
    while (offset < size) {
        uint32_t chunk = size - offset;
        if (chunk > PW_PACKAGE_SIZE) {
            chunk = PW_PACKAGE_SIZE;
        }
        S_ATCmdRspTargetMemory *memory = NULL;
        if (!powerwriter_at_target_read(&g_channel, address + offset, chunk,
                                        &memory) ||
            memory == NULL) {
            powerwriter_at_console_printf(
                "read failed at 0x%08X (0x%08X)\r\n",
                (unsigned)(address + offset),
                (unsigned)powerwriter_at_last_error(&g_channel));
            return -1;
        }
        uint32_t received = memory->m_size;
        if (received > PW_PACKAGE_SIZE) {
            received = PW_PACKAGE_SIZE;
        }
        uint32_t printed = 0U;
        while (printed < received) {
            char line[128];
            int position = snprintf(line, sizeof(line), "\r\n%08X:",
                                    (unsigned)(address + offset + printed));
            if (position < 0) {
                position = 0;
            }
            uint32_t column = 0U;
            while (column < 16U && (printed + column) < received &&
                   (size_t)position + 4U < sizeof(line)) {
                position += snprintf(line + position, sizeof(line) - (size_t)position,
                                     " %02X", memory->m_buffer[printed + column]);
                ++column;
            }
            powerwriter_console_write(line, (uint16_t)position);
            printed += column;
        }
        offset += received;
        if (received == 0U) {
            break;
        }
    }
    powerwriter_at_console_printf("\r\n");
    return 0;
}

static int powerwriter_at_erase_sector(uint32_t address, uint32_t size,
                                       uint32_t timeout)
{
    if (!powerwriter_at_target_erase_sector(&g_channel, address, size, (int)timeout)) {
        powerwriter_at_console_printf(
            "erase-sector failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Sector erase complete\r\n");
    return 0;
}

static int powerwriter_at_erase_chip(uint32_t timeout)
{
    if (!powerwriter_at_target_erase(&g_channel, (int)timeout)) {
        powerwriter_at_console_printf(
            "erase failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Full-chip erase complete\r\n");
    return 0;
}

static int powerwriter_at_write_block(uint32_t address, const uint8_t *data,
                                      size_t size)
{
    if (size == 0U || size > PW_PACKAGE_SIZE) {
        powerwriter_at_console_printf("Write size must be 1..%u bytes\r\n",
                                      (unsigned)PW_PACKAGE_SIZE);
        return -1;
    }
    if (!powerwriter_at_target_write(&g_channel, address, (void *)data, size)) {
        powerwriter_at_console_printf(
            "write failed at 0x%08X (0x%08X)\r\n", (unsigned)address,
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Write complete: %u bytes @ 0x%08X\r\n",
                                  (unsigned)size, (unsigned)address);
    return 0;
}

static int powerwriter_at_show_target_ob(void)
{
    S_ATCmdRspTargetOptionByte *option_byte = NULL;
    if (!powerwriter_at_target_read_ob(&g_channel, &option_byte) ||
        option_byte == NULL) {
        powerwriter_at_console_printf(
            "ob-read failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    uint32_t size = option_byte->m_OBsize;
    if (size > sizeof(option_byte->m_OBData)) {
        size = sizeof(option_byte->m_OBData);
    }
    powerwriter_at_console_printf("OptionByte (%u bytes):\r\n", (unsigned)size);
    uint32_t printed = 0U;
    while (printed < size) {
        char line[128];
        int position = snprintf(line, sizeof(line), "\r\n%04X:", (unsigned)printed);
        if (position < 0) {
            position = 0;
        }
        uint32_t column = 0U;
        while (column < 16U && (printed + column) < size &&
               (size_t)position + 4U < sizeof(line)) {
            position += snprintf(line + position, sizeof(line) - (size_t)position,
                                 " %02X", option_byte->m_OBData[printed + column]);
            ++column;
        }
        powerwriter_console_write(line, (uint16_t)position);
        printed += column;
    }
    powerwriter_at_console_printf("\r\n");
    return 0;
}

static int powerwriter_at_reset_target(uint32_t type)
{
    if (type > 7U) {
        powerwriter_at_console_printf("Reset type must be 0..7\r\n");
        return -1;
    }
    if (!powerwriter_at_target_reset(&g_channel, (E_resetType)type)) {
        powerwriter_at_console_printf(
            "reset failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Reset command sent (type=%u)\r\n",
                                  (unsigned)type);
    return 0;
}

static int powerwriter_at_show_project(void)
{
    S_ATCmdRspProjectInfoObject *project = NULL;
    if (!powerwriter_at_project_info(&g_channel, &project) || project == NULL) {
        powerwriter_at_console_printf(
            "project-info failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf(
        "Project status: %s\r\nProject size: %u bytes\r\nCRC32: 0x%08X\r\n",
        project->m_activate ? "valid" : "invalid",
        (unsigned)project->m_projectSize, (unsigned)project->m_projectCrc32);
    return 0;
}

static int powerwriter_at_show_offline_status(void)
{
    S_ATCmdStatus status;
    if (!powerwriter_at_offline_status(&g_channel, &status)) {
        powerwriter_at_console_printf(
            "offline-status failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    if (status.m_statusType == ATStatusOk) {
        powerwriter_at_console_printf("Offline programming complete\r\n");
        return 0;
    }
    if (status.m_statusType == ATStatusError) {
        powerwriter_at_console_printf(
            "Offline programming failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    if (status.m_statusType == ATStatusProgress) {
        powerwriter_at_console_printf(
            "Offline programming: %u/%u\r\n",
            (unsigned)status.param.m_progress.m_processed,
            (unsigned)status.param.m_progress.m_total);
        return 0;
    }
    powerwriter_at_console_printf("Offline programming status unknown\r\n");
    return -1;
}

static void powerwriter_at_project_progress(S_ATCmdStatusProgress *progress)
{
    if (progress == NULL || progress->m_total == 0U) {
        return;
    }
    int percent = (int)((uint64_t)progress->m_processed * 100U /
                        progress->m_total);
    if (percent / POWERWRITER_AT_PROJECT_PROGRESS_STEP ==
        g_project_progress_percent / POWERWRITER_AT_PROJECT_PROGRESS_STEP) {
        return;
    }
    g_project_progress_percent = percent;
    powerwriter_at_console_printf("\rLoading project: %3d%% (%u/%u)", percent,
                                  (unsigned)progress->m_processed,
                                  (unsigned)progress->m_total);
    if (percent >= 100) {
        powerwriter_at_console_printf("\r\n");
    }
}

static int powerwriter_at_start_offline_with_barcode(const char *code,
                                                     uint32_t address,
                                                     uint32_t value_type,
                                                     uint32_t program_type,
                                                     bool align,
                                                     uint32_t align_to,
                                                     uint32_t padding)
{
    if (!powerwriter_at_offline_start_with_barcode(
            &g_channel, code, (E_BarcodeValueType)value_type,
            (E_BarcodeProgramType)program_type, address, align, (uint16_t)align_to,
            (uint8_t)padding)) {
        powerwriter_at_console_printf(
            "barcode-start failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf(
        "Offline programming started with barcode\r\n");
    return 0;
}

static int powerwriter_at_broadcast_data(const uint8_t *data, size_t size,
                                         S_ATCmdBroadcastDir direction,
                                         bool keep_frame, bool wait_response,
                                         uint32_t timeout)
{
    S_ATCmdBroadcast response;
    memset(&response, 0, sizeof(response));
    if (!powerwriter_at_broadcast(&g_channel, data, size, direction, keep_frame,
                                  wait_response,
                                  wait_response ? &response : NULL,
                                  (int)timeout)) {
        powerwriter_at_console_printf(
            "broadcast failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Broadcast sent: %u bytes\r\n",
                                  (unsigned)size);
    if (wait_response) {
        powerwriter_at_console_printf("Broadcast reply: %u bytes\r\n",
                                      (unsigned)response.m_size);
    }
    return 0;
}

static int powerwriter_at_config_set_field(const char *field, const char *value)
{
    S_ATCmdRspWriterCfg configuration;
    if (!powerwriter_at_get_writer_config(&g_channel, &configuration)) {
        powerwriter_at_console_printf(
            "config read failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }

    bool applied = true;
    if (powerwriter_text_equals(field, "erase-type")) {
        if (powerwriter_text_equals_ignore_case(value, "none")) {
            configuration.m_baseCfg.m_eraseType = 0U;
        } else if (powerwriter_text_equals_ignore_case(value, "chip")) {
            configuration.m_baseCfg.m_eraseType = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "sector")) {
            configuration.m_baseCfg.m_eraseType = 2U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "vext")) {
        if (powerwriter_text_equals_ignore_case(value, "1.8")) {
            configuration.m_baseCfg.m_outputVEXTType = 0U;
        } else if (powerwriter_text_equals_ignore_case(value, "3.3")) {
            configuration.m_baseCfg.m_outputVEXTType = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "5.0")) {
            configuration.m_baseCfg.m_outputVEXTType = 2U;
        } else if (powerwriter_text_equals_ignore_case(value, "external")) {
            configuration.m_baseCfg.m_outputVEXTType = 3U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "clock")) {
        if (powerwriter_text_equals(value, "20")) {
            configuration.m_baseCfg.m_clockType = 0U;
        } else if (powerwriter_text_equals(value, "10")) {
            configuration.m_baseCfg.m_clockType = 1U;
        } else if (powerwriter_text_equals(value, "5")) {
            configuration.m_baseCfg.m_clockType = 2U;
        } else if (powerwriter_text_equals(value, "2")) {
            configuration.m_baseCfg.m_clockType = 3U;
        } else if (powerwriter_text_equals(value, "1")) {
            configuration.m_baseCfg.m_clockType = 4U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "buzzer")) {
        uint32_t parsed = powerwriter_parse_u32(value, 2U);
        if (parsed <= 1U) {
            configuration.m_baseCfg.m_buzzerEnable = (uint8_t)parsed;
        } else if (powerwriter_text_equals_ignore_case(value, "on")) {
            configuration.m_baseCfg.m_buzzerEnable = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "off")) {
            configuration.m_baseCfg.m_buzzerEnable = 0U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "ob-update")) {
        uint32_t parsed = powerwriter_parse_u32(value, 0xFFU);
        if (parsed <= 3U) {
            configuration.m_baseCfg.m_obUpdateType = (uint8_t)parsed;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "auto")) {
        uint32_t parsed = powerwriter_parse_u32(value, 2U);
        if (parsed <= 1U) {
            configuration.m_offlineCfg.m_targetAutoEnable = (uint8_t)parsed;
        } else if (powerwriter_text_equals_ignore_case(value, "on")) {
            configuration.m_offlineCfg.m_targetAutoEnable = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "off")) {
            configuration.m_offlineCfg.m_targetAutoEnable = 0U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "in-debounce")) {
        uint32_t parsed = 0U;
        if (!powerwriter_parse_u32_strict(value, &parsed) || parsed > 0xFFFFU) {
            applied = false;
        } else {
            configuration.m_offlineCfg.m_targetAutoInDebounce = (uint16_t)parsed;
        }
    } else if (powerwriter_text_equals(field, "out-debounce")) {
        uint32_t parsed = 0U;
        if (!powerwriter_parse_u32_strict(value, &parsed) || parsed > 0xFFFFU) {
            applied = false;
        } else {
            configuration.m_offlineCfg.m_targetAutoOutDebounce = (uint16_t)parsed;
        }
    } else if (powerwriter_text_equals(field, "disable-power-ap")) {
        uint32_t parsed = powerwriter_parse_u32(value, 2U);
        if (parsed <= 1U) {
            configuration.m_outputCtrlCfg.m_disablePowerAP = (uint8_t)parsed;
        } else if (powerwriter_text_equals_ignore_case(value, "on")) {
            configuration.m_outputCtrlCfg.m_disablePowerAP = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "off")) {
            configuration.m_outputCtrlCfg.m_disablePowerAP = 0U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "run-ap")) {
        uint32_t parsed = powerwriter_parse_u32(value, 2U);
        if (parsed <= 1U) {
            configuration.m_outputCtrlCfg.m_runAP = (uint8_t)parsed;
        } else if (powerwriter_text_equals_ignore_case(value, "on")) {
            configuration.m_outputCtrlCfg.m_runAP = 1U;
        } else if (powerwriter_text_equals_ignore_case(value, "off")) {
            configuration.m_outputCtrlCfg.m_runAP = 0U;
        } else {
            applied = false;
        }
    } else if (powerwriter_text_equals(field, "power-on-debounce")) {
        uint32_t parsed = 0U;
        if (!powerwriter_parse_u32_strict(value, &parsed) || parsed > 0xFFFFU) {
            applied = false;
        } else {
            configuration.m_outputCtrlCfg.m_powerOnDebounce = (uint16_t)parsed;
        }
    } else if (powerwriter_text_equals(field, "power-off-debounce")) {
        uint32_t parsed = 0U;
        if (!powerwriter_parse_u32_strict(value, &parsed) || parsed > 0xFFFFU) {
            applied = false;
        } else {
            configuration.m_outputCtrlCfg.m_powerOffDebounce = (uint16_t)parsed;
        }
    } else if (powerwriter_text_equals(field, "reset-pin")) {
        uint32_t parsed = powerwriter_parse_u32(value, 0xFFU);
        if (parsed <= 7U) {
            configuration.m_outputCtrlCfg.m_resetType = (uint8_t)parsed;
        } else {
            applied = false;
        }
    } else {
        applied = false;
    }

    if (!applied) {
        powerwriter_at_console_printf("Unknown field or value: %s %s\r\n",
                                      field != NULL ? field : "?",
                                      value != NULL ? value : "?");
        return -1;
    }
    if (!powerwriter_at_set_writer_config(&g_channel, &configuration)) {
        powerwriter_at_console_printf(
            "config write failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return -1;
    }
    powerwriter_at_console_printf("Configuration updated\r\n");
    (void)powerwriter_at_show_config();
    return 0;
}

/* ------------------------------------------------------------------------- */
/* Demo workflow                                                             */
/* ------------------------------------------------------------------------- */
static void powerwriter_at_run_demo(void)
{
    if (g_demo_running) {
        powerwriter_at_console_printf("demo already running\r\n");
        return;
    }
    g_demo_running = true;
    powerwriter_at_console_printf("\r\n=== PowerWriter AT demo (%s) ===\r\n",
                                  powerwriter_at_app_mode_name());
    (void)powerwriter_at_show_info();
    (void)powerwriter_at_show_config();
    (void)powerwriter_at_connect_target();
    (void)powerwriter_at_show_status();
    (void)powerwriter_at_show_chip_id();
    (void)powerwriter_at_read_memory(0x08000000U, 16U);
    (void)powerwriter_at_show_project();
    (void)powerwriter_at_show_offline_status();
    powerwriter_at_console_printf("=== demo finished ===\r\n");
    g_demo_running = false;
}

/* ------------------------------------------------------------------------- */
/* Console commands                                                          */
/* ------------------------------------------------------------------------- */
static void powerwriter_at_print_help(void)
{
    static const char help[] =
        "\r\nPowerWriter AT STM32F407 sample\r\n"
        "Mode    : see 'switch' (default usb to uart)\r\n"
        "Console : USART2 PA2/PA3 115200 | USB Device CDC or UART4 (by mode)\r\n"
        "AT link : UART4 9600 (usb to uart) | USB Host CDC (uart to usb)\r\n"
        "Commands:\r\n"
        "  help                         show this text\r\n"
        "  switch usb to uart           USB console -> UART4 to PowerWriter (default)\r\n"
        "  switch uart to usb           UART4 console -> USB Host to PowerWriter\r\n"
        "  switch                       show the current mode\r\n"
        "  demo                         run the safe sample workflow\r\n"
        "  info | config                writer information / configuration\r\n"
        "  config-set <field> <value>   update one writer configuration field\r\n"
        "  connect | status | id        target connection and chip ID\r\n"
        "  read <addr> <size>           read target memory\r\n"
        "  write <addr> <hex> -y        prepare and write one block\r\n"
        "  write-begin <total> -y       prepare a streamed write\r\n"
        "  write-data <addr> <hex>      write one streamed block\r\n"
        "  write-end                    finish the streamed write\r\n"
        "  erase [-t ms] -y             full-chip erase\r\n"
        "  erase-sector <addr> <size> [-t ms] -y\r\n"
        "  ob-read                      read target OptionByte\r\n"
        "  ob-write-vendor [-t ms] -y   write vendor OptionByte\r\n"
        "  ob-write-user [-t ms] -y     write user OptionByte\r\n"
        "  reset [type]                 reset target (0..7, default 3)\r\n"
        "  project-info                 offline project information\r\n"
        "  project-disable -y           disable the offline project\r\n"
        "  project-switch <name> [-password P] [-reload]\r\n"
        "  project-begin <name> [-password P]  start a console project upload\r\n"
        "  project-data <hex>           append project bytes\r\n"
        "  project-end -y               load the uploaded project\r\n"
        "  offline-start -y             start offline programming\r\n"
        "  offline-status               offline programming status\r\n"
        "  barcode-start <code> -addr A [-type N] [-program N]\r\n"
        "                [-align] [-align-to N] [-padding N] -y\r\n"
        "  broadcast <text> [-hex] [-wait-rsp] [-timeout ms]\r\n"
        "            [-dir cdc2uart|uart2cdc] [-keep]\r\n"
        "  factory-sram [-t ms]         run factory SRAM firmware\r\n"
        "  factory-flash [-t ms]        run factory Flash firmware\r\n"
        "  set-baud <baudrate>          change the PowerWriter AT UART baudrate\r\n"
        "\r\nconfig-set fields: erase-type, vext, clock, buzzer, ob-update, auto,\r\n"
        "in-debounce, out-debounce, disable-power-ap, run-ap,\r\n"
        "power-on-debounce, power-off-debounce, reset-pin\r\n\r\n";
    powerwriter_console_write(help, (uint16_t)(sizeof(help) - 1U));
}

static void powerwriter_at_command_switch(char *tokens[], int count)
{
    E_PowerWriterMode target;
    if (count == 1) {
        powerwriter_at_console_printf("Mode: %s\r\n",
                                      powerwriter_at_app_mode_name());
        return;
    }
    if (count == 4 && powerwriter_text_equals_ignore_case(tokens[1], "usb") &&
        powerwriter_text_equals_ignore_case(tokens[2], "to") &&
        powerwriter_text_equals_ignore_case(tokens[3], "uart")) {
        target = POWERWRITER_AT_MODE_USB_TO_UART;
    } else if (count == 4 &&
               powerwriter_text_equals_ignore_case(tokens[1], "uart") &&
               powerwriter_text_equals_ignore_case(tokens[2], "to") &&
               powerwriter_text_equals_ignore_case(tokens[3], "usb")) {
        target = POWERWRITER_AT_MODE_UART_TO_USB;
    } else if (count == 2 &&
               powerwriter_text_equals_ignore_case(tokens[1], "usb")) {
        target = POWERWRITER_AT_MODE_USB_TO_UART;
    } else if (count == 2 &&
               powerwriter_text_equals_ignore_case(tokens[1], "uart")) {
        target = POWERWRITER_AT_MODE_UART_TO_USB;
    } else {
        powerwriter_at_console_printf(
            "usage: switch usb to uart | switch uart to usb\r\n");
        return;
    }

    if (g_mode_ready && target == g_mode && g_usb_role_ready) {
        powerwriter_at_console_printf("Already in mode: %s\r\n",
                                      powerwriter_at_app_mode_name());
        return;
    }

    powerwriter_console_write_string(POWERWRITER_AT_CONSOLE_USART2,
                                     "\r\nSwitching mode...\r\n");
    if (g_active_console != POWERWRITER_AT_CONSOLE_USART2) {
        powerwriter_console_write_string(g_active_console,
                                         "\r\nSwitching mode...\r\n");
    }

    bool usb_ok = powerwriter_mode_select(target);

    if (target == POWERWRITER_AT_MODE_USB_TO_UART) {
        powerwriter_console_write_string(
            POWERWRITER_AT_CONSOLE_USART2,
            "Mode: usb to uart. USB Device CDC is the console; UART4 is the AT link.\r\n");
    } else {
        powerwriter_console_write_string(
            POWERWRITER_AT_CONSOLE_USART2,
            "Mode: uart to usb. UART4 is the console; USB Host CDC is the AT link.\r\n");
    }
    if (!usb_ok) {
        powerwriter_console_write_string(
            POWERWRITER_AT_CONSOLE_USART2,
            "USB role start failed; the other console and USART2 are still usable.\r\n");
    }
    if (powerwriter_console_valid(g_mode_console) &&
        g_mode_console != POWERWRITER_AT_CONSOLE_USART2) {
        powerwriter_console_write_string(g_mode_console,
                                         "Mode ready. Type 'help'.\r\n");
    }
    g_active_console = g_mode_console;
}

static void powerwriter_at_command_erase_sector(char *tokens[], int count)
{
    uint32_t address = 0U;
    uint32_t size = 0U;
    uint32_t timeout = 10000U;
    if (count < 3 || !powerwriter_parse_u32_strict(tokens[1], &address) ||
        !powerwriter_parse_u32_strict(tokens[2], &size) || size == 0U ||
        !powerwriter_parse_timeout_option(tokens, count, 10000U, &timeout)) {
        powerwriter_at_console_printf(
            "usage: erase-sector <addr> <size> [-t ms] -y\r\n");
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "erase-sector")) {
        return;
    }
    (void)powerwriter_at_erase_sector(address, size, timeout);
}

static void powerwriter_at_command_erase(char *tokens[], int count)
{
    uint32_t timeout = 10000U;
    if (!powerwriter_parse_timeout_option(tokens, count, 10000U, &timeout)) {
        powerwriter_at_console_printf("usage: erase [-t ms] -y\r\n");
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "erase")) {
        return;
    }
    (void)powerwriter_at_erase_chip(timeout);
}

static void powerwriter_at_command_write(char *tokens[], int count)
{
    uint32_t address = 0U;
    uint8_t data[PW_PACKAGE_SIZE];
    size_t length = 0;
    if (count < 3 || !powerwriter_parse_u32_strict(tokens[1], &address) ||
        !powerwriter_parse_hex(tokens[2], data, sizeof(data), &length) ||
        length == 0U) {
        powerwriter_at_console_printf(
            "usage: write <addr> <hex> -y (hex max %u bytes)\r\n",
            (unsigned)PW_PACKAGE_SIZE);
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "write")) {
        return;
    }
    if (!powerwriter_at_target_write_prepare(&g_channel, (uint32_t)length)) {
        powerwriter_at_console_printf(
            "write-prepare failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return;
    }
    (void)powerwriter_at_write_block(address, data, length);
}

static void powerwriter_at_command_write_begin(char *tokens[], int count)
{
    uint32_t total = 0U;
    if (count < 2 || !powerwriter_parse_u32_strict(tokens[1], &total) ||
        total == 0U) {
        powerwriter_at_console_printf("usage: write-begin <total> -y\r\n");
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "write-begin")) {
        return;
    }
    if (!powerwriter_at_target_write_prepare(&g_channel, total)) {
        powerwriter_at_console_printf(
            "write-prepare failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return;
    }
    g_write_active = true;
    g_write_total = total;
    powerwriter_at_console_printf("Write prepared: %u bytes\r\n",
                                  (unsigned)total);
}

static void powerwriter_at_command_write_data(char *tokens[], int count)
{
    if (!g_write_active) {
        powerwriter_at_console_printf("run write-begin first\r\n");
        return;
    }
    uint32_t address = 0U;
    uint8_t data[PW_PACKAGE_SIZE];
    size_t length = 0;
    if (count < 3 || !powerwriter_parse_u32_strict(tokens[1], &address) ||
        !powerwriter_parse_hex(tokens[2], data, sizeof(data), &length) ||
        length == 0U) {
        powerwriter_at_console_printf(
            "usage: write-data <addr> <hex> (hex max %u bytes)\r\n",
            (unsigned)PW_PACKAGE_SIZE);
        return;
    }
    (void)powerwriter_at_write_block(address, data, length);
}

static void powerwriter_at_command_write_end(void)
{
    g_write_active = false;
    g_write_total = 0U;
    powerwriter_at_console_printf("Write session closed\r\n");
}

static void powerwriter_at_command_ob_write(char *tokens[], int count, bool vendor)
{
    const char *action = vendor ? "ob-write-vendor" : "ob-write-user";
    uint32_t timeout = PW_AT_TIMEOUT_BASE;
    if (!powerwriter_parse_timeout_option(tokens, count, PW_AT_TIMEOUT_BASE,
                                          &timeout)) {
        powerwriter_at_console_printf("usage: %s [-t ms] -y\r\n", action);
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, action)) {
        return;
    }
    bool ok = vendor ? powerwriter_at_target_write_vendor_ob(&g_channel, (int)timeout)
                     : powerwriter_at_target_write_user_ob(&g_channel, (int)timeout);
    if (!ok) {
        powerwriter_at_console_printf(
            "%s failed (0x%08X)\r\n", action,
            (unsigned)powerwriter_at_last_error(&g_channel));
        return;
    }
    powerwriter_at_console_printf("%s complete\r\n", action);
}

static void powerwriter_at_command_set_baud(char *tokens[], int count)
{
    if (count < 2) {
        powerwriter_at_console_printf("usage: set-baud <baudrate>\r\n");
        return;
    }
    uint32_t baudrate = 0U;
    if (!powerwriter_parse_u32_strict(tokens[1], &baudrate) || baudrate == 0U ||
        baudrate > 10000000U) {
        powerwriter_at_console_printf("invalid baudrate\r\n");
        return;
    }
    if (!powerwriter_at_set_baudrate(&g_channel, (int)baudrate)) {
        powerwriter_at_console_printf(
            "set-baud failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return;
    }
    g_at_baudrate = baudrate;
    if (g_mode == POWERWRITER_AT_MODE_USB_TO_UART) {
        powerwriter_uart4_configure(baudrate);
    }
    powerwriter_at_console_printf("AT baud rate set to %u\r\n",
                                  (unsigned)baudrate);
}

static void powerwriter_at_command_project_switch(char *tokens[], int count)
{
    if (count < 2) {
        powerwriter_at_console_printf(
            "usage: project-switch <name> [-password P] [-reload]\r\n");
        return;
    }
    const char *name = tokens[1];
    const char *password = "";
    bool reload = false;
    for (int index = 2; index < count; ++index) {
        if ((strcmp(tokens[index], "-password") == 0 ||
             strcmp(tokens[index], "-pwd") == 0) && index + 1 < count) {
            password = tokens[++index];
        } else if (strcmp(tokens[index], "-reload") == 0) {
            reload = true;
        }
    }
    if (!powerwriter_at_project_switch(
            &g_channel,
            reload ? SWITCH_PROJECT_TYPE_RELOAD : SWITCH_PROJECT_TYPE_RESUME,
            name, password)) {
        powerwriter_at_console_printf(
            "project-switch failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
        return;
    }
    powerwriter_at_console_printf("Switched project: %s\r\n", name);
}

static void powerwriter_at_command_barcode_start(char *tokens[], int count)
{
    const char *code = count >= 2 ? tokens[1] : NULL;
    bool has_address = false;
    bool align = false;
    bool invalid = false;
    uint32_t address = 0U;
    uint32_t value_type = 0U;
    uint32_t program_type = 1U;
    uint32_t align_to = 4U;
    uint32_t padding = 0xFFU;
    for (int index = 2; index < count && !invalid; ++index) {
        if (strcmp(tokens[index], "-addr") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &address)) {
                invalid = true;
            } else {
                has_address = true;
            }
        } else if (strcmp(tokens[index], "-type") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &value_type)) {
                invalid = true;
            }
        } else if (strcmp(tokens[index], "-program") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &program_type)) {
                invalid = true;
            }
        } else if (strcmp(tokens[index], "-align") == 0) {
            align = true;
        } else if (strcmp(tokens[index], "-y") == 0) {
            /* Confirmation flag; checked by powerwriter_require_confirmation. */
        } else if (strcmp(tokens[index], "-align-to") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &align_to) ||
                align_to > 0xFFFFU) {
                invalid = true;
            }
        } else if (strcmp(tokens[index], "-padding") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &padding) ||
                padding > 0xFFU) {
                invalid = true;
            }
        } else {
            invalid = true;
        }
    }
    if (invalid || code == NULL || !has_address ||
        value_type > (uint32_t)Barcode4charBig ||
        program_type > (uint32_t)BarcodeProgramWithOffline) {
        powerwriter_at_console_printf(
            "usage: barcode-start <code> -addr A [-type N] [-program N] "
            "[-align] [-align-to N] [-padding N] -y\r\n");
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "barcode-start")) {
        return;
    }
    (void)powerwriter_at_start_offline_with_barcode(
        code, address, value_type, program_type, align, align_to, padding);
}

static void powerwriter_at_command_broadcast(char *tokens[], int count)
{
    bool hex = false;
    bool wait_response = false;
    bool keep_frame = false;
    bool invalid = false;
    uint32_t timeout = PW_AT_TIMEOUT_BASE;
    S_ATCmdBroadcastDir direction = DIR_CDC2UART;
    for (int index = 2; index < count && !invalid; ++index) {
        if (strcmp(tokens[index], "-hex") == 0) {
            hex = true;
        } else if (strcmp(tokens[index], "-wait-rsp") == 0) {
            wait_response = true;
        } else if (strcmp(tokens[index], "-keep") == 0) {
            keep_frame = true;
        } else if (strcmp(tokens[index], "-timeout") == 0) {
            if (index + 1 >= count ||
                !powerwriter_parse_u32_strict(tokens[++index], &timeout) ||
                timeout > POWERWRITER_AT_TIMEOUT_MAX) {
                invalid = true;
            }
        } else if (strcmp(tokens[index], "-dir") == 0) {
            if (index + 1 >= count) {
                invalid = true;
                break;
            }
            const char *value = tokens[++index];
            if (powerwriter_text_equals_ignore_case(value, "cdc2uart")) {
                direction = DIR_CDC2UART;
            } else if (powerwriter_text_equals_ignore_case(value, "uart2cdc")) {
                direction = DIR_UART2CDC;
            } else {
                invalid = true;
            }
        } else {
            invalid = true;
        }
    }
    if (count < 2 || invalid) {
        powerwriter_at_console_printf(
            "usage: broadcast <text> [-hex] [-wait-rsp] [-timeout ms] "
            "[-dir cdc2uart|uart2cdc] [-keep]\r\n");
        return;
    }
    if (hex) {
        uint8_t data[PW_PACKAGE_SIZE];
        size_t length = 0;
        if (!powerwriter_parse_hex(tokens[1], data, sizeof(data), &length) ||
            length == 0U) {
            powerwriter_at_console_printf(
                "invalid hex data (max %u bytes)\r\n",
                (unsigned)PW_PACKAGE_SIZE);
            return;
        }
        (void)powerwriter_at_broadcast_data(data, length, direction, keep_frame,
                                            wait_response, timeout);
    } else {
        size_t length = strlen(tokens[1]);
        if (length > PW_PACKAGE_SIZE) {
            powerwriter_at_console_printf(
                "broadcast text is limited to %u bytes; split it or use -hex\r\n",
                (unsigned)PW_PACKAGE_SIZE);
            return;
        }
        (void)powerwriter_at_broadcast_data((const uint8_t *)tokens[1], length,
                                            direction, keep_frame, wait_response,
                                            timeout);
    }
}

static void powerwriter_at_command_project_begin(char *tokens[], int count)
{
    if (count < 2) {
        powerwriter_at_console_printf(
            "usage: project-begin <name> [-password P]\r\n");
        return;
    }
    const char *password = "";
    for (int index = 2; index < count; ++index) {
        if ((strcmp(tokens[index], "-password") == 0 ||
             strcmp(tokens[index], "-pwd") == 0) && index + 1 < count) {
            password = tokens[++index];
        }
    }
    strncpy(g_project_name, tokens[1], sizeof(g_project_name) - 1U);
    g_project_name[sizeof(g_project_name) - 1U] = '\0';
    strncpy(g_project_password, password, sizeof(g_project_password) - 1U);
    g_project_password[sizeof(g_project_password) - 1U] = '\0';
    g_project_length = 0U;
    g_project_upload_active = true;
    g_project_progress_percent = -1;
    powerwriter_at_console_printf(
        "Project upload started: %s (buffer %u bytes)\r\n", g_project_name,
        (unsigned)sizeof(g_project_buffer));
}

static void powerwriter_at_command_project_data(char *tokens[], int count)
{
    if (!g_project_upload_active) {
        powerwriter_at_console_printf("run project-begin first\r\n");
        return;
    }
    if (count < 2) {
        powerwriter_at_console_printf("usage: project-data <hex>\r\n");
        return;
    }
    uint8_t data[PW_PACKAGE_SIZE];
    size_t length = 0;
    if (!powerwriter_parse_hex(tokens[1], data, sizeof(data), &length)) {
        powerwriter_at_console_printf("invalid hex data (max %u bytes)\r\n",
                                      (unsigned)PW_PACKAGE_SIZE);
        return;
    }
    if (g_project_length + length > sizeof(g_project_buffer)) {
        powerwriter_at_console_printf("project buffer overflow\r\n");
        return;
    }
    memcpy(g_project_buffer + g_project_length, data, length);
    g_project_length += length;
    powerwriter_at_console_printf("Project data: %u bytes\r\n",
                                  (unsigned)g_project_length);
}

static void powerwriter_at_command_project_end(char *tokens[], int count)
{
    if (!g_project_upload_active) {
        powerwriter_at_console_printf("run project-begin first\r\n");
        return;
    }
    if (!powerwriter_require_confirmation(tokens, count, "project-end")) {
        return;
    }
    if (g_project_length == 0U) {
        powerwriter_at_console_printf("project is empty\r\n");
        return;
    }
    g_project_progress_percent = -1;
    if (!powerwriter_at_project_load(&g_channel, g_project_name, g_project_password,
                                     g_project_buffer, g_project_length,
                                     powerwriter_at_project_progress)) {
        powerwriter_at_console_printf(
            "\r\nproject-end failed (0x%08X)\r\n",
            (unsigned)powerwriter_at_last_error(&g_channel));
    } else {
        powerwriter_at_console_printf("\r\nProject loaded: %s (%u bytes)\r\n",
                                      g_project_name,
                                      (unsigned)g_project_length);
    }
    g_project_upload_active = false;
    g_project_length = 0U;
}

static void powerwriter_at_process_command(char *line)
{
    char *tokens[POWERWRITER_AT_COMMAND_TOKENS];
    int count = powerwriter_tokenize(line, tokens, POWERWRITER_AT_COMMAND_TOKENS);
    if (count == 0) {
        return;
    }
    const char *command = tokens[0];

    if (strcmp(command, "help") == 0) {
        powerwriter_at_print_help();
        return;
    }
    if (strcmp(command, "switch") == 0) {
        powerwriter_at_command_switch(tokens, count);
        return;
    }
    if (!powerwriter_at_link_ready()) {
        powerwriter_at_console_printf(
            "AT link not ready (mode %s); connect the PowerWriter or use USART2 "
            "to inspect the mode\r\n", powerwriter_at_app_mode_name());
        return;
    }
    if (strcmp(command, "demo") == 0) {
        powerwriter_at_run_demo();
        return;
    }
    if (strcmp(command, "info") == 0) {
        (void)powerwriter_at_show_info();
        return;
    }
    if (strcmp(command, "config") == 0) {
        (void)powerwriter_at_show_config();
        return;
    }
    if (strcmp(command, "config-set") == 0) {
        if (count < 3) {
            powerwriter_at_console_printf("usage: config-set <field> <value>\r\n");
            return;
        }
        (void)powerwriter_at_config_set_field(tokens[1], tokens[2]);
        return;
    }
    if (strcmp(command, "connect") == 0) {
        (void)powerwriter_at_connect_target();
        return;
    }
    if (strcmp(command, "status") == 0) {
        (void)powerwriter_at_show_status();
        return;
    }
    if (strcmp(command, "id") == 0) {
        (void)powerwriter_at_show_chip_id();
        return;
    }
    if (strcmp(command, "read") == 0) {
        uint32_t address = 0U;
        uint32_t size = 0U;
        if (count < 3 ||
            !powerwriter_parse_u32_strict(tokens[1], &address) ||
            !powerwriter_parse_u32_strict(tokens[2], &size)) {
            powerwriter_at_console_printf(
                "usage: read <addr> <size> (0 < size <= %u)\r\n",
                (unsigned)POWERWRITER_AT_READ_MAX_SIZE);
            return;
        }
        (void)powerwriter_at_read_memory(address, size);
        return;
    }
    if (strcmp(command, "write") == 0) {
        powerwriter_at_command_write(tokens, count);
        return;
    }
    if (strcmp(command, "write-begin") == 0) {
        powerwriter_at_command_write_begin(tokens, count);
        return;
    }
    if (strcmp(command, "write-data") == 0) {
        powerwriter_at_command_write_data(tokens, count);
        return;
    }
    if (strcmp(command, "write-end") == 0) {
        powerwriter_at_command_write_end();
        return;
    }
    if (strcmp(command, "erase") == 0) {
        powerwriter_at_command_erase(tokens, count);
        return;
    }
    if (strcmp(command, "erase-sector") == 0) {
        powerwriter_at_command_erase_sector(tokens, count);
        return;
    }
    if (strcmp(command, "ob-read") == 0) {
        (void)powerwriter_at_show_target_ob();
        return;
    }
    if (strcmp(command, "ob-write-vendor") == 0) {
        powerwriter_at_command_ob_write(tokens, count, true);
        return;
    }
    if (strcmp(command, "ob-write-user") == 0) {
        powerwriter_at_command_ob_write(tokens, count, false);
        return;
    }
    if (strcmp(command, "reset") == 0) {
        uint32_t type = 3U;
        if (count >= 2 && !powerwriter_parse_u32_strict(tokens[1], &type)) {
            powerwriter_at_console_printf("usage: reset [type 0..7]\r\n");
            return;
        }
        (void)powerwriter_at_reset_target(type);
        return;
    }
    if (strcmp(command, "project-info") == 0) {
        (void)powerwriter_at_show_project();
        return;
    }
    if (strcmp(command, "project-disable") == 0) {
        if (!powerwriter_require_confirmation(tokens, count, "project-disable")) {
            return;
        }
        if (!powerwriter_at_project_disable(&g_channel)) {
            powerwriter_at_console_printf(
                "project-disable failed (0x%08X)\r\n",
                (unsigned)powerwriter_at_last_error(&g_channel));
            return;
        }
        powerwriter_at_console_printf("Offline project disabled\r\n");
        return;
    }
    if (strcmp(command, "project-switch") == 0) {
        powerwriter_at_command_project_switch(tokens, count);
        return;
    }
    if (strcmp(command, "project-begin") == 0) {
        powerwriter_at_command_project_begin(tokens, count);
        return;
    }
    if (strcmp(command, "project-data") == 0) {
        powerwriter_at_command_project_data(tokens, count);
        return;
    }
    if (strcmp(command, "project-end") == 0) {
        powerwriter_at_command_project_end(tokens, count);
        return;
    }
    if (strcmp(command, "offline-start") == 0) {
        if (!powerwriter_require_confirmation(tokens, count, "offline-start")) {
            return;
        }
        if (!powerwriter_at_offline_start(&g_channel)) {
            powerwriter_at_console_printf(
                "offline-start failed (0x%08X)\r\n",
                (unsigned)powerwriter_at_last_error(&g_channel));
            return;
        }
        powerwriter_at_console_printf("Offline programming started\r\n");
        return;
    }
    if (strcmp(command, "offline-status") == 0) {
        (void)powerwriter_at_show_offline_status();
        return;
    }
    if (strcmp(command, "barcode-start") == 0) {
        powerwriter_at_command_barcode_start(tokens, count);
        return;
    }
    if (strcmp(command, "broadcast") == 0) {
        powerwriter_at_command_broadcast(tokens, count);
        return;
    }
    if (strcmp(command, "set-baud") == 0) {
        powerwriter_at_command_set_baud(tokens, count);
        return;
    }
    if (strcmp(command, "factory-sram") == 0 ||
        strcmp(command, "factory-flash") == 0) {
        uint32_t timeout = PW_AT_TIMEOUT_BASE;
        if (!powerwriter_parse_timeout_option(tokens, count, PW_AT_TIMEOUT_BASE,
                                              &timeout)) {
            powerwriter_at_console_printf("usage: %s [-t ms]\r\n", command);
            return;
        }
        bool ok = strcmp(command, "factory-sram") == 0
                      ? powerwriter_at_run_factory_sram_fw(&g_channel, (int)timeout)
                      : powerwriter_at_run_factory_flash_fw(&g_channel, (int)timeout);
        if (!ok) {
            powerwriter_at_console_printf(
                "%s failed (0x%08X)\r\n", command,
                (unsigned)powerwriter_at_last_error(&g_channel));
            return;
        }
        powerwriter_at_console_printf("%s complete\r\n", command);
        return;
    }
    powerwriter_at_console_printf("Unknown command: %s (try 'help')\r\n", command);
}

static void powerwriter_at_poll_consoles(void)
{
    static const E_PowerWriterConsole order[] = {
        POWERWRITER_AT_CONSOLE_USART2,
        POWERWRITER_AT_CONSOLE_USB,
        POWERWRITER_AT_CONSOLE_UART4,
    };
    for (size_t index = 0; index < sizeof(order) / sizeof(order[0]); ++index) {
        E_PowerWriterConsole source = order[index];
        PowerWriterConsoleLines *console = &g_console_lines[source];
        for (;;) {
            char command[POWERWRITER_AT_CONSOLE_LINE_SIZE];
            uint16_t length;

            __disable_irq();
            if (console->count == 0U) {
                __enable_irq();
                break;
            }
            uint8_t slot = console->read_slot;
            length = console->lengths[slot];
            if (length >= POWERWRITER_AT_CONSOLE_LINE_SIZE) {
                length = POWERWRITER_AT_CONSOLE_LINE_SIZE - 1U;
            }
            memcpy(command, console->lines[slot], length);
            command[length] = '\0';
            console->lengths[slot] = 0U;
            console->read_slot = (uint8_t)((slot + 1U) %
                                           POWERWRITER_AT_CONSOLE_SLOTS);
            console->count--;
            if (console->count == (POWERWRITER_AT_CONSOLE_SLOTS - 1U)) {
                console->write_slot = slot;
            }
            __enable_irq();

            g_active_console = source;
            powerwriter_at_process_command(command);
            g_active_console = g_mode_console;
        }
    }
}

/* ------------------------------------------------------------------------- */
/* Application lifecycle                                                     */
/* ------------------------------------------------------------------------- */
void powerwriter_at_app_init(void)
{
    powerwriter_console_uart_init();

    g_mode = POWERWRITER_AT_MODE_USB_TO_UART;
    g_mode_console = POWERWRITER_AT_CONSOLE_USB;
    g_active_console = g_mode_console;
    g_mode_ready = false;
    g_usb_is_host = false;
    g_usb_role_ready = false;
    /* A regenerated main.c may call MX_USB_HOST_Init() at boot; undo it so the
     * default Device role owns the OTG core. */
    if (powerwriter_at_usb_host_handle()->pData != NULL) {
        powerwriter_at_usb_host_stop();
    }
    HAL_NVIC_SetPriority(UART4_IRQn, 5U, 0U);
    (void)powerwriter_mode_select(POWERWRITER_AT_MODE_USB_TO_UART);

    powerwriter_console_event("\r\nPowerWriter AT STM32F407 sample ready\r\n");
    powerwriter_console_event("Mode: %s\r\n", powerwriter_at_app_mode_name());
    powerwriter_console_event(
        "Console: USB Device CDC (usb to uart) or UART4 (uart to usb); "
        "USART2 recovery\r\n");
    powerwriter_at_print_help();
}

void powerwriter_at_app_poll(void)
{
    if (g_usb_is_host && g_usb_role_ready) {
        MX_USB_HOST_Process();
    }
    powerwriter_at_poll_consoles();
}
