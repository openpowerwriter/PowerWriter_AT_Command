/**
 * @file    powerwriter_at_bridge.h
 * @brief   Flat C ABI bridge declarations.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef POWERWRITER_AT_BRIDGE_H
#define POWERWRITER_AT_BRIDGE_H

#include <stdint.h>
#include <stddef.h>

#ifdef _WIN32
#  ifdef POWERWRITER_AT_BRIDGE_EXPORTS
#    define POWERWRITER_AT_API __declspec(dllexport)
#  else
#    define POWERWRITER_AT_API __declspec(dllimport)
#  endif
#else
#  define POWERWRITER_AT_API __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* 状态类型，数值与 C 核心 E_ATStatus 一致 */
#define POWERWRITER_AT_STATUS_UNKNOWN   (-1)
#define POWERWRITER_AT_STATUS_OK        0
#define POWERWRITER_AT_STATUS_PROGRESS  1
#define POWERWRITER_AT_STATUS_ERROR     2

/* 事件类型，数值与 C 核心 S_ATCmdEvent 一致 */
#define POWERWRITER_AT_EVENT_NONE       0
#define POWERWRITER_AT_EVENT_CMD        1
#define POWERWRITER_AT_EVENT_ERROR      2

/* 发送回调：返回值非 0 表示发送成功 */
typedef int  (*POWERWRITER_AT_WRITE_CB)(void *user, const uint8_t *frame, uint32_t size, int timeout_ms);
/* 事件回调：在接收线程中触发，仅用于通知/日志 */
typedef void (*POWERWRITER_AT_EVENT_CB)(void *user, int event);
/* 工程加载进度回调 */
typedef void (*POWERWRITER_AT_PROGRESS_CB)(void *user, uint32_t total, uint32_t processed);

/* 以下结构体布局必须与 powerwriter_at_type.h 中对应结构一致 (均按 1 字节对齐) */
#pragma pack(push, 1)

typedef struct POWERWRITER_AT_WRITER_INFO {
    uint8_t oem[8];                /* S_ATCmdRspWriterInfo.m_oem */
    uint8_t sn[32];                /* m_sn */
    uint8_t hardware_version[8];   /* m_hardwareVersion */
    uint8_t bootloader_version[8]; /* m_bootloaderVersion */
    uint8_t interface_version[8];  /* m_interfaceVersion */
} POWERWRITER_AT_WRITER_INFO;                /* 64 bytes */

typedef struct POWERWRITER_AT_WRITER_CFG {
    uint8_t target_vendor[16];
    uint8_t target_series[16];
    uint8_t target_model[16];
    uint8_t erase_type;
    uint8_t output_vext_type;
    uint8_t clock_type;
    uint8_t buzzer_enable;
    uint8_t ob_update_type;
    uint8_t limit_number_enable;
    uint32_t limit_number;
    uint8_t target_auto_enable;
    uint16_t target_auto_in_debounce;
    uint16_t target_auto_out_debounce;
    uint8_t disable_power_ap;
    uint8_t run_ap;
    uint16_t power_on_debounce;
    uint16_t power_off_debounce;
    uint8_t reset_type;
} POWERWRITER_AT_WRITER_CFG;                 /* 70 bytes */

typedef struct POWERWRITER_AT_CHIP_ID {
    uint8_t size;
    uint8_t data[16];
} POWERWRITER_AT_CHIP_ID;                    /* 17 bytes */

typedef struct POWERWRITER_AT_MEM_BLOCK {
    uint32_t address;
    uint32_t size;
    uint8_t data[256];
} POWERWRITER_AT_MEM_BLOCK;                  /* 264 bytes */

typedef struct POWERWRITER_AT_OPTION_BYTE {
    uint32_t size;
    uint8_t data[1024];
} POWERWRITER_AT_OPTION_BYTE;                /* 1028 bytes */

typedef struct POWERWRITER_AT_PROJECT_INFO {
    uint8_t activate;
    uint32_t size;
    uint32_t crc32;
} POWERWRITER_AT_PROJECT_INFO;               /* 9 bytes, legacy ABI */

typedef struct POWERWRITER_AT_PROJECT_FIRMWARE_INFO {
    uint32_t flash_addr;
    uint32_t flash_size;
    uint32_t origin_data_crc32;
    uint64_t origin_data_checksum;
    uint32_t name_length; /* including trailing NUL */
} POWERWRITER_AT_PROJECT_FIRMWARE_INFO;      /* 24 bytes */

typedef struct POWERWRITER_AT_PROJECT_INFO_EXTENDED {
    uint8_t activate;
    uint8_t disable_readable; /* 0: cannot read back, 1: readable (password excluded) */
    uint16_t project_name_length; /* including trailing NUL */
    uint32_t size;
    uint32_t crc32;
    uint32_t option_byte_checksum;
    uint32_t firmwares_count;
    uint64_t total_checksum;
} POWERWRITER_AT_PROJECT_INFO_EXTENDED;      /* 28 bytes */

typedef struct POWERWRITER_AT_OFFLINE_STATUS {
    int32_t status;      /* POWERWRITER_AT_STATUS_* */
    uint32_t total;      /* 进度总数，仅 PROGRESS 有效 */
    uint32_t processed;  /* 已处理数，仅 PROGRESS 有效 */
    uint32_t error;      /* 设备错误码，仅 ERROR 有效 */
} POWERWRITER_AT_OFFLINE_STATUS;

typedef struct POWERWRITER_AT_BROADCAST {
    uint8_t keep_frame;
    int32_t direction;
    uint32_t size;
    uint8_t data[256];
} POWERWRITER_AT_BROADCAST;                  /* 265 bytes */

#pragma pack(pop)

/* ------------------------------------------------------------------ */
/* 生命周期与数据输入                                                   */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API uint32_t powerwriter_at_bridge_version(void);
POWERWRITER_AT_API void    *powerwriter_at_bridge_create(int encrypt, POWERWRITER_AT_WRITE_CB write_cb,
                              POWERWRITER_AT_EVENT_CB event_cb, void *user);
/* Configure the global AES128-CBC key and IV (16 bytes each). Pass NULL for
 * both to restore the C core defaults. Call before starting commands. */
POWERWRITER_AT_API int      powerwriter_at_bridge_set_encrypt_key_iv(void *handle,
                                          const uint8_t *key,
                                          const uint8_t *iv);
POWERWRITER_AT_API void     powerwriter_at_bridge_destroy(void *handle);
POWERWRITER_AT_API int      powerwriter_at_bridge_feed(void *handle, const uint8_t *data, uint32_t size);
POWERWRITER_AT_API uint32_t powerwriter_at_bridge_last_error(void *handle);
/**
 * @brief Get the human-readable description of an AT error code.
 * @param[in] error AT error code (E_ATCmdError value).
 * @return Constant NUL-terminated English description; never NULL.
 */
POWERWRITER_AT_API const char *powerwriter_at_bridge_error_text(uint32_t error);

/* ------------------------------------------------------------------ */
/* 系统信息与配置                                                       */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_get_writer_info(void *handle, POWERWRITER_AT_WRITER_INFO *info);
POWERWRITER_AT_API int powerwriter_at_bridge_get_writer_config(void *handle, POWERWRITER_AT_WRITER_CFG *cfg);
POWERWRITER_AT_API int powerwriter_at_bridge_set_writer_config(void *handle, const POWERWRITER_AT_WRITER_CFG *cfg);
POWERWRITER_AT_API int powerwriter_at_bridge_set_baudrate(void *handle, uint32_t baudrate);

/* ------------------------------------------------------------------ */
/* 在线操作                                                             */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_target_connect(void *handle);
POWERWRITER_AT_API int powerwriter_at_bridge_target_status(void *handle);  /* 1: 已连接, 0: 未连接或失败 */
POWERWRITER_AT_API int powerwriter_at_bridge_target_get_id(void *handle, POWERWRITER_AT_CHIP_ID *cid);
POWERWRITER_AT_API int powerwriter_at_bridge_target_read(void *handle, uint32_t addr, uint32_t size, POWERWRITER_AT_MEM_BLOCK *block);
POWERWRITER_AT_API int powerwriter_at_bridge_target_erase(void *handle, int timeout_ms);
POWERWRITER_AT_API int powerwriter_at_bridge_target_erase_sector(void *handle, uint32_t addr, uint32_t size, int timeout_ms);
POWERWRITER_AT_API int powerwriter_at_bridge_target_write_prepare(void *handle, uint32_t total);
POWERWRITER_AT_API int powerwriter_at_bridge_target_write(void *handle, uint32_t addr, const uint8_t *data, uint32_t size);
POWERWRITER_AT_API int powerwriter_at_bridge_target_read_ob(void *handle, POWERWRITER_AT_OPTION_BYTE *ob);
POWERWRITER_AT_API int powerwriter_at_bridge_target_write_vendor_ob(void *handle, int timeout_ms);
POWERWRITER_AT_API int powerwriter_at_bridge_target_write_user_ob(void *handle, int timeout_ms);
POWERWRITER_AT_API int powerwriter_at_bridge_target_reset(void *handle, uint32_t reset_type);

/* ------------------------------------------------------------------ */
/* 离线工程                                                             */
/* ------------------------------------------------------------------ */
/**
 * @brief Legacy project information query (9-byte structure).
 *
 * Kept for binary compatibility; new callers should use
 * powerwriter_at_bridge_project_info_extended().
 */
POWERWRITER_AT_API int powerwriter_at_bridge_project_info(void *handle, POWERWRITER_AT_PROJECT_INFO *info);
/**
 * @brief Query offline project information header (legacy and new firmware).
 *
 * @param handle Bridge handle.
 * @param info Receives the decoded scalar project information, including
 *             project_name_length (including NUL) and the actual
 *             firmwares_count. For legacy firmware, extended fields are zero.
 *             After success, use the name/firmware accessors below while the
 *             cached result remains valid; it is replaced by the next project
 *             info query or released by powerwriter_at_bridge_destroy().
 * @return 1 on success, 0 on failure (inspect powerwriter_at_bridge_last_error).
 */
POWERWRITER_AT_API int powerwriter_at_bridge_project_info_extended(void *handle,
                                                                    POWERWRITER_AT_PROJECT_INFO_EXTENDED *info);
/**
 * @brief Get the raw project name bytes from the last project info query.
 *
 * @param handle Bridge handle.
 * @param length Optional output receiving the byte length including the NUL.
 * @return Pointer to the cached NUL-terminated name, or NULL when unavailable.
 *         The pointer remains valid until the next project info query or
 *         destroy on this handle.
 */
POWERWRITER_AT_API const uint8_t *powerwriter_at_bridge_project_name(void *handle, uint32_t *length);
/**
 * @brief Get scalar data for one firmware entry from the last query.
 *
 * @param handle Bridge handle.
 * @param index Zero-based firmware index, 0..firmwares_count-1.
 * @param info Receives the firmware scalar fields and name_length (including
 *             the trailing NUL).
 * @return 1 on success, 0 when the handle/index/info is invalid.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_project_firmware_info(
    void *handle, uint32_t index, POWERWRITER_AT_PROJECT_FIRMWARE_INFO *info);
/**
 * @brief Get the raw name bytes for one firmware entry from the last query.
 *
 * @param handle Bridge handle.
 * @param index Zero-based firmware index, 0..firmwares_count-1.
 * @param length Optional output receiving the byte length including the NUL.
 * @return Pointer to the cached NUL-terminated firmware name, or NULL when
 *         unavailable. The pointer remains valid until the next project info
 *         query or destroy on this handle.
 */
POWERWRITER_AT_API const uint8_t *powerwriter_at_bridge_project_firmware_name(
    void *handle, uint32_t index, uint32_t *length);
POWERWRITER_AT_API int powerwriter_at_bridge_project_disable(void *handle);
POWERWRITER_AT_API int powerwriter_at_bridge_project_load(void *handle, const char *name, const char *password,
                               const uint8_t *data, uint32_t size,
                               POWERWRITER_AT_PROGRESS_CB progress_cb, void *user);
POWERWRITER_AT_API int powerwriter_at_bridge_offline_start(void *handle);
POWERWRITER_AT_API int powerwriter_at_bridge_offline_start_with_barcode(void *handle, const char *barcode_string,
                                             uint32_t value_type,
                                             uint32_t programming_type,
                                             uint32_t write_address,
                                             int align_enable,
                                             uint16_t align_to_bytes,
                                             uint8_t align_padding_value);
POWERWRITER_AT_API int powerwriter_at_bridge_offline_status(void *handle, POWERWRITER_AT_OFFLINE_STATUS *status);
POWERWRITER_AT_API int powerwriter_at_bridge_project_switch(void *handle, int reload_type,
                                 const char *name, const char *password);

/* ------------------------------------------------------------------ */
/* 广播与工厂测试                                                       */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_broadcast(void *handle, const uint8_t *data, uint32_t size,
                            int direction, int keep_frame, int wait_rsp,
                            int timeout_ms, POWERWRITER_AT_BROADCAST *response);
POWERWRITER_AT_API int powerwriter_at_bridge_factory_run_sram_fw(void *handle, int timeout_ms);
POWERWRITER_AT_API int powerwriter_at_bridge_factory_run_flash_fw(void *handle, int timeout_ms);

/* ------------------------------------------------------------------ */
/* I2C pass-through extension (ATCmdI2cTransfer = 501)                  */
/*                                                                      */
/* Extension command: available only with specific custom firmware for  */
/* specific custom chips. Not guaranteed on all PowerWriter devices;    */
/* confirm support with technical support.                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Write bytes to an I2C slave.
 *
 * @param handle Bridge handle.
 * @param flags E_ATI2cTransferFlag bit mask.
 * @param slave_address Unshifted 7-bit/10-bit slave address.
 * @param access_address Access-address prefix value (for example a
 *                       register, command, or memory address; used for
 *                       reads and writes). Its low access_address_length
 *                       bytes are sent MSB first.
 * @param access_address_length Access-address prefix length in bytes,
 *                              0..4.
 * @param data Write payload bytes; may be NULL when data_length is 0.
 * @param data_length Write payload length, 0..256.
 * @param clock_khz Requested SCL frequency in kHz, 0 = default (100 kHz).
 * @param timeout_ms Device bus timeout in ms, 0 = default (1000 ms).
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the I2C slave.
 * @param status Optional output receiving the E_ATI2cStatus value.
 * @return 1 when the transfer completed with ATI2cStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_i2c_write(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    const uint8_t *data, uint32_t data_length,
    uint32_t clock_khz, uint32_t timeout_ms, uint32_t index,
    uint32_t *status);

/**
 * @brief Read bytes from an I2C slave.
 *
 * @param handle Bridge handle.
 * @param flags E_ATI2cTransferFlag bit mask.
 * @param slave_address Unshifted 7-bit/10-bit slave address.
 * @param access_address Access-address prefix value (for example a
 *                       register, command, or memory address; used for
 *                       reads and writes). Its low access_address_length
 *                       bytes are sent MSB first.
 * @param access_address_length Access-address prefix length in bytes,
 *                              0..4.
 * @param buffer Caller buffer receiving read bytes.
 * @param buffer_size Size of buffer in bytes; must be >= requested_length.
 * @param requested_length Number of bytes to read, 1..256.
 * @param actual_length Receives the number of valid bytes in buffer.
 * @param clock_khz Requested SCL frequency in kHz, 0 = default (100 kHz).
 * @param timeout_ms Device bus timeout in ms, 0 = default (1000 ms).
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the I2C slave.
 * @param status Optional output receiving the E_ATI2cStatus value.
 * @return 1 when the transfer completed with ATI2cStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_i2c_read(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    uint8_t *buffer, uint32_t buffer_size, uint32_t requested_length,
    uint32_t *actual_length, uint32_t clock_khz, uint32_t timeout_ms,
    uint32_t index, uint32_t *status);

/**
 * @brief Read a 4-byte checksum value from the target chip.
 *
 * @param handle Bridge handle.
 * @param timeout_ms Device-side operation timeout in ms, 0 = default
 *                   (3000 ms), maximum 120000 ms.
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the target chip.
 * @param checksum Optional output receiving the 4-byte checksum value
 *                 (set to 0 on failure).
 * @param status Optional output receiving the E_ATTargetChecksumStatus value.
 * @return 1 when the device reported ATTargetChecksumStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_target_read_checksum(
    void *handle, uint32_t timeout_ms, uint32_t index,
    uint32_t *checksum, uint32_t *status);

/* ------------------------------------------------------------------ */
/* Target action extension (505..510)                                   */
/*                                                                      */
/* Extension commands: available only with specific custom firmware for */
/* specific custom chips. Not guaranteed on all PowerWriter devices;    */
/* confirm support with technical support.                              */
/* ------------------------------------------------------------------ */

/**
 * @brief Execute a board-level PowerOnReset action on the target.
 *
 * @param handle Bridge handle.
 * @param timeout_ms Device-side action timeout in ms, 0 = default
 *                   (3000 ms), maximum 120000 ms.
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the target chip.
 * @param status Optional output receiving the E_ATTargetActionStatus value.
 * @return 1 when the device reported ATTargetActionStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_target_power_on_reset(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t *status);

/**
 * @brief Enter the target test mode through a board-level action.
 *
 * @param handle Bridge handle.
 * @param timeout_ms Device-side action timeout in ms, 0 = default
 *                   (3000 ms), maximum 120000 ms.
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the target chip.
 * @param mode Device-defined test mode selector; 0 selects the firmware
 *             default test mode.
 * @param status Optional output receiving the E_ATTargetActionStatus value.
 * @return 1 when the device reported ATTargetActionStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_target_enter_test_mode(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t mode,
    uint32_t *status);

/**
 * @brief Recover the target bus (default I2C) through a board-level action.
 *
 * @param handle Bridge handle.
 * @param timeout_ms Device-side action timeout in ms, 0 = default
 *                   (3000 ms), maximum 120000 ms.
 * @param index Device-side auxiliary index (0..0xFFFFFFFF; default 0);
 *              sent to PowerWriter firmware only, never to the target chip.
 * @param bus Device-defined bus selector; 0 selects the default I2C bus.
 * @param scl_pulses SCL pulse count; 0 selects the default 9, valid range
 *                   1..255.
 * @param status Optional output receiving the E_ATTargetActionStatus value.
 * @return 1 when the device reported ATTargetActionStatusOk, 0 otherwise.
 */
POWERWRITER_AT_API int powerwriter_at_bridge_bus_recover(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t bus,
    uint32_t scl_pulses, uint32_t *status);

#ifdef __cplusplus
}
#endif

#endif /* POWERWRITER_AT_BRIDGE_H */
