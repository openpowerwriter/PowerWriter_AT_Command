/**
 * @file    powerwriter_at_bridge.c
 * @brief   Flat C ABI bridge between the AT core and Python/C#.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#define POWERWRITER_AT_BRIDGE_EXPORTS
#include "powerwriter_at_bridge.h"
#include "powerwriter_at_crypto.h"

#include "powerwriter_at_api.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#define POWERWRITER_AT_VERSION 0x00010000u

/* 结构体布局一致性检查（编译期失败即说明与 C 核心定义不一致） */
typedef char powerwriter_at_check_writer_info[
    (sizeof(POWERWRITER_AT_WRITER_INFO) == sizeof(S_ATCmdRspWriterInfo)) ? 1 : -1];
typedef char powerwriter_at_check_writer_cfg[
    (sizeof(POWERWRITER_AT_WRITER_CFG) == sizeof(S_ATCmdRspWriterCfg)) ? 1 : -1];
typedef char powerwriter_at_check_chip_id[
    (sizeof(POWERWRITER_AT_CHIP_ID) == sizeof(S_ATCmdRspTargetChipID)) ? 1 : -1];
typedef char powerwriter_at_check_mem_block[
    (sizeof(POWERWRITER_AT_MEM_BLOCK) == sizeof(S_ATCmdRspTargetMemory)) ? 1 : -1];
typedef char powerwriter_at_check_option_byte[
    (sizeof(POWERWRITER_AT_OPTION_BYTE) == sizeof(S_ATCmdRspTargetOptionByte)) ? 1 : -1];
typedef char powerwriter_at_check_project_info[
    (sizeof(POWERWRITER_AT_PROJECT_INFO) == sizeof(S_ATCmdRspProjectInfo)) ? 1 : -1];
typedef char powerwriter_at_check_project_firmware_info[
    (sizeof(POWERWRITER_AT_PROJECT_FIRMWARE_INFO) == 24) ? 1 : -1];
typedef char powerwriter_at_check_project_info_extended[
    (sizeof(POWERWRITER_AT_PROJECT_INFO_EXTENDED) == 28) ? 1 : -1];
typedef char powerwriter_at_check_broadcast[
    (sizeof(POWERWRITER_AT_BROADCAST) == sizeof(S_ATCmdBroadcast)) ? 1 : -1];

/* 每个通道额外保存 Python 回调信息。ch 必须是第一个成员，
 * 这样可以从回调参数中的 S_ATChannel* 直接还原 POWERWRITER_AT_CTX*。 */
typedef struct POWERWRITER_AT_CTX
{
    S_ATChannel ch;
    POWERWRITER_AT_WRITE_CB write_cb;
    POWERWRITER_AT_EVENT_CB event_cb;
    void *user;
} POWERWRITER_AT_CTX;

#define CTX(h) ((POWERWRITER_AT_CTX *)(h))

/* 工程加载进度回调没有 user 参数，使用线程局部变量传递上下文。
 * Python 客户端串行调用，且该回调与 powerwriter_at_project_load 在同一线程执行。 */
#if defined(_MSC_VER)
#  define POWERWRITER_AT_TLS __declspec(thread)
#else
#  define POWERWRITER_AT_TLS __thread
#endif

static POWERWRITER_AT_TLS POWERWRITER_AT_PROGRESS_CB g_progress_cb = NULL;
static POWERWRITER_AT_TLS void *g_progress_user = NULL;

/* ------------------------------------------------------------------ */
/* 回调转换                                                             */
/* ------------------------------------------------------------------ */
static bool _write_trampoline(S_ATCmdFrame *frame, int timeout)
{
    /* frame == &ch->m_cmdOutput，据此还原 POWERWRITER_AT_CTX */
    POWERWRITER_AT_CTX *ctx = (POWERWRITER_AT_CTX *)((uint8_t *)frame - offsetof(S_ATChannel, m_cmdOutput));
    if (!ctx || !ctx->write_cb)
    {
        return false;
    }
    return ctx->write_cb(ctx->user, (const uint8_t *)frame, frame->m_frameLength, timeout) != 0;
}

static void _event_trampoline(void *obj, S_ATCmdEvent event)
{
    POWERWRITER_AT_CTX *ctx = (POWERWRITER_AT_CTX *)obj;
    if (ctx && ctx->event_cb)
    {
        ctx->event_cb(ctx->user, (int)event);
    }
}

static void _progress_trampoline(S_ATCmdStatusProgress *progress)
{
    if (g_progress_cb && progress)
    {
        g_progress_cb(g_progress_user, progress->m_total, progress->m_processed);
    }
}

/* ------------------------------------------------------------------ */
/* 生命周期                                                             */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API uint32_t powerwriter_at_bridge_version(void)
{
    return POWERWRITER_AT_VERSION;
}

POWERWRITER_AT_API void *powerwriter_at_bridge_create(int encrypt, POWERWRITER_AT_WRITE_CB write_cb,
                           POWERWRITER_AT_EVENT_CB event_cb, void *user)
{
    POWERWRITER_AT_CTX *ctx;

    if (!write_cb)
    {
        return NULL;
    }
    ctx = (POWERWRITER_AT_CTX *)calloc(1, sizeof(POWERWRITER_AT_CTX));
    if (!ctx)
    {
        return NULL;
    }
    ctx->write_cb = write_cb;
    ctx->event_cb = event_cb;
    ctx->user = user;

    if (!powerwriter_at_init(&ctx->ch, encrypt != 0,
                             _write_trampoline, _event_trampoline))
    {
        free(ctx);
        return NULL;
    }
    return ctx;
}

POWERWRITER_AT_API int powerwriter_at_bridge_set_encrypt_key_iv(void *handle, const uint8_t *key,
                                     const uint8_t *iv)
{
    if (!handle)
    {
        return 0;
    }
    powerwriter_at_crypto_set_key_iv(key, iv);
    return 1;
}

POWERWRITER_AT_API void powerwriter_at_bridge_destroy(void *handle)
{
    if (handle)
    {
        powerwriter_at_deinit(&CTX(handle)->ch);
        free(handle);
    }
}

POWERWRITER_AT_API int powerwriter_at_bridge_feed(void *handle, const uint8_t *data, uint32_t size)
{
    if (!handle || (!data && size))
    {
        return 0;
    }
    return powerwriter_at_datain(&CTX(handle)->ch, (void *)data, size) ? 1 : 0;
}

POWERWRITER_AT_API uint32_t powerwriter_at_bridge_last_error(void *handle)
{
    if (!handle)
    {
        return (uint32_t)ATErrorNullValue;
    }
    return (uint32_t)powerwriter_at_last_error(&CTX(handle)->ch);
}

/**
 * @brief Get the human-readable description of an AT error code.
 * @param[in] error AT error code (E_ATCmdError value).
 * @return Constant NUL-terminated English description; never NULL.
 */
POWERWRITER_AT_API const char *powerwriter_at_bridge_error_text(uint32_t error)
{
    return powerwriter_at_error_text((E_ATCmdError)error);
}

/* ------------------------------------------------------------------ */
/* 系统信息与配置                                                       */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_get_writer_info(void *handle, POWERWRITER_AT_WRITER_INFO *info)
{
    S_ATCmdRspWriterInfo value;
    if (!handle || !info)
    {
        return 0;
    }
    if (!powerwriter_at_get_writer_info(&CTX(handle)->ch, &value))
    {
        return 0;
    }
    memcpy(info, &value, sizeof(value));
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_get_writer_config(void *handle, POWERWRITER_AT_WRITER_CFG *cfg)
{
    S_ATCmdRspWriterCfg value;
    if (!handle || !cfg)
    {
        return 0;
    }
    if (!powerwriter_at_get_writer_config(&CTX(handle)->ch, &value))
    {
        return 0;
    }
    memcpy(cfg, &value, sizeof(value));
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_set_writer_config(void *handle, const POWERWRITER_AT_WRITER_CFG *cfg)
{
    S_ATCmdRspWriterCfg value;
    if (!handle || !cfg)
    {
        return 0;
    }
    memcpy(&value, cfg, sizeof(value));
    return powerwriter_at_set_writer_config(&CTX(handle)->ch, &value) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_set_baudrate(void *handle, uint32_t baudrate)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_set_baudrate(&CTX(handle)->ch, (int)baudrate) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* 在线操作                                                             */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_target_connect(void *handle)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_connect(&CTX(handle)->ch) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_status(void *handle)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_status(&CTX(handle)->ch) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_get_id(void *handle, POWERWRITER_AT_CHIP_ID *cid)
{
    S_ATCmdRspTargetChipID value;
    if (!handle || !cid)
    {
        return 0;
    }
    if (!powerwriter_at_target_id(&CTX(handle)->ch, &value))
    {
        return 0;
    }
    memcpy(cid, &value, sizeof(value));
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_read(void *handle, uint32_t addr, uint32_t size,
                              POWERWRITER_AT_MEM_BLOCK *block)
{
    S_ATCmdRspTargetMemory *memory = NULL;
    if (!handle || !block || !size)
    {
        return 0;
    }
    if (!powerwriter_at_target_read(&CTX(handle)->ch, addr, size, &memory) || !memory)
    {
        return 0;
    }
    block->address = memory->m_address;
    block->size = memory->m_size;
    memcpy(block->data, memory->m_buffer, sizeof(block->data));
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_erase(void *handle, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_erase(&CTX(handle)->ch, timeout_ms) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_erase_sector(void *handle, uint32_t addr,
                                      uint32_t size, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_erase_sector(&CTX(handle)->ch, addr, size, timeout_ms) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_write_prepare(void *handle, uint32_t total)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_write_prepare(&CTX(handle)->ch, total) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_write(void *handle, uint32_t addr,
                               const uint8_t *data, uint32_t size)
{
    if (!handle || !data || !size)
    {
        return 0;
    }
    return powerwriter_at_target_write(&CTX(handle)->ch, addr, (void *)data, size) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_read_ob(void *handle, POWERWRITER_AT_OPTION_BYTE *ob)
{
    S_ATCmdRspTargetOptionByte *value = NULL;
    if (!handle || !ob)
    {
        return 0;
    }
    if (!powerwriter_at_target_read_ob(&CTX(handle)->ch, &value) || !value)
    {
        return 0;
    }
    ob->size = value->m_OBsize;
    memcpy(ob->data, value->m_OBData, sizeof(ob->data));
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_write_vendor_ob(void *handle, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_write_vendor_ob(&CTX(handle)->ch, timeout_ms) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_write_user_ob(void *handle, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_write_user_ob(&CTX(handle)->ch, timeout_ms) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_reset(void *handle, uint32_t reset_type)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_target_reset(&CTX(handle)->ch, (E_resetType)reset_type) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* 离线工程                                                             */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_project_info(void *handle, POWERWRITER_AT_PROJECT_INFO *info)
{
    S_ATCmdRspProjectInfoObject *value = NULL;
    if (!handle || !info)
    {
        return 0;
    }
    if (!powerwriter_at_project_info(&CTX(handle)->ch, &value) || !value)
    {
        return 0;
    }
    memset(info, 0, sizeof(*info));
    info->activate = value->m_activate;
    info->size = value->m_projectSize;
    info->crc32 = value->m_projectCrc32;
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_project_info_extended(
    void *handle, POWERWRITER_AT_PROJECT_INFO_EXTENDED *info)
{
    S_ATCmdRspProjectInfoObject *value = NULL;

    if (!handle || !info)
    {
        return 0;
    }
    memset(info, 0, sizeof(*info));
    if (!powerwriter_at_project_info(&CTX(handle)->ch, &value) || !value)
    {
        return 0;
    }
    info->activate = value->m_activate;
    info->disable_readable = value->m_disableReadable;
    info->project_name_length = value->m_projectNameLength;
    info->size = value->m_projectSize;
    info->crc32 = value->m_projectCrc32;
    info->option_byte_checksum = value->m_option_byte_checksum;
    info->firmwares_count = value->m_firmwares_count;
    info->total_checksum = value->m_totalchecksum;
    return 1;
}

POWERWRITER_AT_API const uint8_t *powerwriter_at_bridge_project_name(
    void *handle, uint32_t *length)
{
    S_ATCmdRspProjectInfoObject *value;

    if (length)
    {
        *length = 0;
    }
    if (!handle)
    {
        return NULL;
    }
    value = &CTX(handle)->ch.m_projectInfoObject;
    if (!value->m_projectName)
    {
        return NULL;
    }
    if (length)
    {
        *length = value->m_projectNameLength;
    }
    return (const uint8_t *)value->m_projectName;
}

POWERWRITER_AT_API int powerwriter_at_bridge_project_firmware_info(
    void *handle, uint32_t index, POWERWRITER_AT_PROJECT_FIRMWARE_INFO *info)
{
    S_ATCmdRspProjectInfoObject *value;
    const S_ATCmdRspProjectFirmwareInfo *source;

    if (!handle || !info)
    {
        return 0;
    }
    value = &CTX(handle)->ch.m_projectInfoObject;
    if (index >= value->m_firmwares_count || !value->m_firmwares_info)
    {
        return 0;
    }
    source = &value->m_firmwares_info[index];
    memset(info, 0, sizeof(*info));
    info->flash_addr = source->flashAddr;
    info->flash_size = source->flashSize;
    info->origin_data_crc32 = source->m_origin_data_crc32;
    info->origin_data_checksum = source->m_origin_data_checksum;
    info->name_length = source->m_firmwareNameLength;
    return 1;
}

POWERWRITER_AT_API const uint8_t *powerwriter_at_bridge_project_firmware_name(
    void *handle, uint32_t index, uint32_t *length)
{
    S_ATCmdRspProjectInfoObject *value;
    const S_ATCmdRspProjectFirmwareInfo *source;

    if (length)
    {
        *length = 0;
    }
    if (!handle)
    {
        return NULL;
    }
    value = &CTX(handle)->ch.m_projectInfoObject;
    if (index >= value->m_firmwares_count || !value->m_firmwares_info)
    {
        return NULL;
    }
    source = &value->m_firmwares_info[index];
    if (!source->m_firmwareName)
    {
        return NULL;
    }
    if (length)
    {
        *length = source->m_firmwareNameLength;
    }
    return (const uint8_t *)source->m_firmwareName;
}

POWERWRITER_AT_API int powerwriter_at_bridge_project_disable(void *handle)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_project_disable(&CTX(handle)->ch) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_project_load(void *handle, const char *name, const char *password,
                               const uint8_t *data, uint32_t size,
                               POWERWRITER_AT_PROGRESS_CB progress_cb, void *user)
{
    POWERWRITER_AT_PROGRESS_CB old_cb;
    void *old_user;
    int result;

    if (!handle || !name || !password || !data || !size)
    {
        return 0;
    }

    old_cb = g_progress_cb;
    old_user = g_progress_user;
    g_progress_cb = progress_cb;
    g_progress_user = user;

    result = powerwriter_at_project_load(&CTX(handle)->ch, name, password,
                                         data, size,
                                         progress_cb ? _progress_trampoline : NULL)
                 ? 1 : 0;

    g_progress_cb = old_cb;
    g_progress_user = old_user;
    return result;
}

POWERWRITER_AT_API int powerwriter_at_bridge_offline_start(void *handle)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_offline_start(&CTX(handle)->ch) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_offline_start_with_barcode(void *handle, const char *barcode_string,
                                             uint32_t value_type,
                                             uint32_t programming_type,
                                             uint32_t write_address,
                                             int align_enable,
                                             uint16_t align_to_bytes,
                                             uint8_t align_padding_value)
{
    if (!handle || !barcode_string)
    {
        return 0;
    }
    return powerwriter_at_offline_start_with_barcode(
               &CTX(handle)->ch, barcode_string,
               (E_BarcodeValueType)value_type,
               (E_BarcodeProgramType)programming_type,
               write_address, align_enable != 0,
               align_to_bytes, align_padding_value)
               ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_offline_status(void *handle, POWERWRITER_AT_OFFLINE_STATUS *status)
{
    S_ATCmdStatus value;
    const S_ATCmdFrame *frame;
    E_ATCmdError err;

    if (!handle || !status)
    {
        return 0;
    }
    memset(status, 0, sizeof(*status));
    memset(&value, 0, sizeof(value));

    if (powerwriter_at_offline_status(&CTX(handle)->ch, &value))
    {
        status->status = (int32_t)value.m_statusType;
        if (value.m_statusType == ATStatusProgress)
        {
            status->total = value.param.m_progress.m_total;
            status->processed = value.param.m_progress.m_processed;
        }
        return 1;
    }

    err = powerwriter_at_last_error(&CTX(handle)->ch);
    status->error = (uint32_t)err;
    frame = powerwriter_at_received_frame(&CTX(handle)->ch);

    /* 设备明确返回 ATCmdStatusError 时，按"烧录失败"上报；
     * 超时/端口错误等通信故障则返回 0。 */
    if (err != ATErrorTimeout && err != ATErrorPort &&
        frame && frame->m_payload.m_cmdType == ATCmdStatusError)
    {
        status->status = POWERWRITER_AT_STATUS_ERROR;
        return 1;
    }
    status->status = POWERWRITER_AT_STATUS_UNKNOWN;
    return 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_project_switch(void *handle, int reload_type,
                                 const char *name, const char *password)
{
    if (!handle || !name || !password)
    {
        return 0;
    }
    return powerwriter_at_project_switch(&CTX(handle)->ch,
                                         (S_SwitchPrjReloadType)reload_type,
                                         name, password)
               ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* 广播与工厂测试                                                       */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_broadcast(void *handle, const uint8_t *data, uint32_t size,
                            int direction, int keep_frame, int wait_rsp,
                            int timeout_ms, POWERWRITER_AT_BROADCAST *response)
{
    S_ATCmdBroadcast value;

    if (!handle || !data || !size)
    {
        return 0;
    }
    memset(&value, 0, sizeof(value));

    if (!powerwriter_at_broadcast(&CTX(handle)->ch, data, size,
                                  (S_ATCmdBroadcastDir)direction,
                                  keep_frame != 0, wait_rsp != 0,
                                  &value, timeout_ms))
    {
        return 0;
    }
    if (wait_rsp && response)
    {
        response->keep_frame = value.m_keepATFrame;
        response->direction = (int32_t)value.m_dirType;
        response->size = value.m_size;
        memcpy(response->data, value.m_data, sizeof(response->data));
    }
    return 1;
}

POWERWRITER_AT_API int powerwriter_at_bridge_factory_run_sram_fw(void *handle, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_run_factory_sram_fw(&CTX(handle)->ch, timeout_ms) ? 1 : 0;
}

POWERWRITER_AT_API int powerwriter_at_bridge_factory_run_flash_fw(void *handle, int timeout_ms)
{
    if (!handle)
    {
        return 0;
    }
    return powerwriter_at_run_factory_flash_fw(&CTX(handle)->ch, timeout_ms) ? 1 : 0;
}

/* ------------------------------------------------------------------ */
/* I2C pass-through extension                                           */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_i2c_write(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    const uint8_t *data, uint32_t data_length,
    uint32_t clock_khz, uint32_t timeout_ms, uint32_t index, uint32_t *status)
{
    E_ATI2cStatus value = ATI2cStatusOk;
    int result;

    if (!handle)
    {
        if (status)
        {
            *status = (uint32_t)ATI2cStatusInvalidParameter;
        }
        return 0;
    }
    result = powerwriter_at_i2c_write(&CTX(handle)->ch, flags, slave_address,
                                      access_address, access_address_length,
                                      data, (size_t)data_length,
                                      clock_khz, timeout_ms, index, &value) ? 1 : 0;
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}

POWERWRITER_AT_API int powerwriter_at_bridge_i2c_read(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    uint8_t *buffer, uint32_t buffer_size, uint32_t requested_length,
    uint32_t *actual_length, uint32_t clock_khz, uint32_t timeout_ms,
    uint32_t index, uint32_t *status)
{
    E_ATI2cStatus value = ATI2cStatusOk;
    size_t actual = 0;
    int result;

    if (actual_length)
    {
        *actual_length = 0;
    }
    if (status)
    {
        *status = (uint32_t)ATI2cStatusInvalidParameter;
    }
    if (!handle)
    {
        return 0;
    }
    result = powerwriter_at_i2c_read(&CTX(handle)->ch, flags, slave_address,
                                     access_address, access_address_length,
                                     buffer, (size_t)buffer_size,
                                     requested_length, &actual,
                                     clock_khz, timeout_ms, index, &value) ? 1 : 0;
    if (actual_length)
    {
        *actual_length = (uint32_t)actual;
    }
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/* Target checksum extension (ATCmdReadTargetChecksum = 503)           */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_target_read_checksum(
    void *handle, uint32_t timeout_ms, uint32_t index,
    uint32_t *checksum, uint32_t *status)
{
    E_ATTargetChecksumStatus value = ATTargetChecksumStatusInvalidParameter;
    uint32_t result_checksum = 0;
    int result;

    if (checksum)
    {
        *checksum = 0;
    }
    if (status)
    {
        *status = (uint32_t)ATTargetChecksumStatusInvalidParameter;
    }
    if (!handle)
    {
        return 0;
    }
    result = powerwriter_at_target_read_checksum(&CTX(handle)->ch,
                                                timeout_ms, index,
                                                &result_checksum,
                                                &value) ? 1 : 0;
    if (checksum)
    {
        *checksum = result_checksum;
    }
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}

/* ------------------------------------------------------------------ */
/* Target action extension (505..510)                                   */
/* ------------------------------------------------------------------ */
POWERWRITER_AT_API int powerwriter_at_bridge_target_power_on_reset(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t *status)
{
    E_ATTargetActionStatus value = ATTargetActionStatusInvalidParameter;
    int result;

    if (status)
    {
        *status = (uint32_t)ATTargetActionStatusInvalidParameter;
    }
    if (!handle)
    {
        return 0;
    }
    result = powerwriter_at_target_power_on_reset(&CTX(handle)->ch, timeout_ms,
                                                  index, &value) ? 1 : 0;
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}

POWERWRITER_AT_API int powerwriter_at_bridge_target_enter_test_mode(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t mode,
    uint32_t *status)
{
    E_ATTargetActionStatus value = ATTargetActionStatusInvalidParameter;
    int result;

    if (status)
    {
        *status = (uint32_t)ATTargetActionStatusInvalidParameter;
    }
    if (!handle)
    {
        return 0;
    }
    result = powerwriter_at_target_enter_test_mode(&CTX(handle)->ch, timeout_ms,
                                                   index, mode, &value) ? 1 : 0;
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}

POWERWRITER_AT_API int powerwriter_at_bridge_bus_recover(
    void *handle, uint32_t timeout_ms, uint32_t index, uint32_t bus,
    uint32_t scl_pulses, uint32_t *status)
{
    E_ATTargetActionStatus value = ATTargetActionStatusInvalidParameter;
    int result;

    if (status)
    {
        *status = (uint32_t)ATTargetActionStatusInvalidParameter;
    }
    if (!handle)
    {
        return 0;
    }
    result = powerwriter_at_bus_recover(&CTX(handle)->ch, timeout_ms, index, bus,
                                        scl_pulses, &value) ? 1 : 0;
    if (status)
    {
        *status = (uint32_t)value;
    }
    return result;
}
