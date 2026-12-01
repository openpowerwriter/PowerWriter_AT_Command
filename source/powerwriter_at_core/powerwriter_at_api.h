/**
 * @file    powerwriter_at_api.h
 * @brief   Public PowerWriter AT command API.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_at_api_h
#define __powerwriter_at_api_h

#include "powerwriter_at_type.h"
#include "powerwriter_at_utils.h"
#include "powerwriter_at_cert.h"
#include "powerwriter_at_porting.h"

#ifdef __cplusplus
extern "C"
{
#endif

#include "powerwriter_at_log.h"

	/* export api for powerwriter AT commander */
	extern void powerwriter_at_introduction(void);
/** @brief Run PowerWriter AT command self benchmark */
	extern bool powerwriter_at_benchmark(S_ATChannel *, bool, ATCmdStreamOut, ATCmdEventOut);
/** @brief Initial PowerWriter AT commander */
	extern bool powerwriter_at_init(S_ATChannel *, bool, ATCmdStreamOut, ATCmdEventOut);
/** @brief Fill data to PowerWriter AT commander */
	extern bool powerwriter_at_datain(S_ATChannel *ch, void *data, size_t size);
/** @brief Get received frame object */
	extern const S_ATCmdFrame *powerwriter_at_received_frame(S_ATChannel *ch);
/** @brief Get last error code */
	extern E_ATCmdError powerwriter_at_last_error(S_ATChannel *ch);
/** @brief Get PowerWriter Information */
	extern bool powerwriter_at_get_writer_info(S_ATChannel *ch, S_ATCmdRspWriterInfo *info);
/** @brief Get PowerWriter configuration */
	extern bool powerwriter_at_get_writer_config(S_ATChannel *ch, S_ATCmdRspWriterCfg *cfg);
/** @brief Set PowerWriter configuration */
	extern bool powerwriter_at_set_writer_config(S_ATChannel *ch, const S_ATCmdRspWriterCfg *cfg);
/** @brief Set PowerWriter AT baudrate */
	extern bool powerwriter_at_set_baudrate(S_ATChannel *ch, int baudrate);
/** @brief Init target connect */
	extern bool powerwriter_at_target_connect(S_ATChannel *ch);
/** @brief Get target status */
	extern bool powerwriter_at_target_status(S_ATChannel *ch);
/** @brief Get target id */
	extern bool powerwriter_at_target_id(S_ATChannel *ch, S_ATCmdRspTargetChipID *rsp);
/** @brief Read target memory */
	extern bool powerwriter_at_target_read(S_ATChannel *ch, uint32_t addr, uint32_t size, S_ATCmdRspTargetMemory **memory);
/** @brief Erase target chip */
	extern bool powerwriter_at_target_erase(S_ATChannel *ch, int timeout_ms);
/** @brief Erase target flash memory */
	extern bool powerwriter_at_target_erase_sector(S_ATChannel *ch, uint32_t addr, uint32_t size, int timeout_ms);
/** @brief Prepare writing target flash memory (expected total size). */
	extern bool powerwriter_at_target_write_prepare(S_ATChannel *ch, uint32_t total);
	/** @brief Write one chunk of target flash memory (at most PW_PACKAGE_SIZE bytes). */
	extern bool powerwriter_at_target_write(S_ATChannel *ch, uint32_t addr, void *buffer, size_t buffersize);
/** @brief Read target option byte */
	extern bool powerwriter_at_target_read_ob(S_ATChannel *ch, S_ATCmdRspTargetOptionByte **pp_ob);
/** @brief Write target vendor default option byte */
	extern bool powerwriter_at_target_write_vendor_ob(S_ATChannel *ch, int timeout_ms);
/** @brief Write target user's option byte */
	extern bool powerwriter_at_target_write_user_ob(S_ATChannel *ch, int timeout_ms);
/** @brief Reset target chip */
	extern bool powerwriter_at_target_reset(S_ATChannel *ch, E_resetType type);

/** @brief Get offline project information */
	extern bool powerwriter_at_project_info(S_ATChannel *ch, S_ATCmdRspProjectInfo **pp_project);
/** @brief Disable offline project */
	extern bool powerwriter_at_project_disable(S_ATChannel *ch);
	// Load offline project
/** @brief Note: */
	// The Chinese file names in PW200/PW300 device should use GB2312 encoding (default),
	// The Chinese file names for PWX1 device should use UTF-8 encoding,
/** @brief Using powerwriter_at_get_writer_info to get device type. */
	extern bool powerwriter_at_project_load(S_ATChannel *ch, const char * prj_name, const char *password, const void *prj_data, size_t prj_size, ATProgress p_cb);
/** @brief start offline program */
	extern bool powerwriter_at_offline_start(S_ATChannel *ch);
/** @brief query offline status */
	extern bool powerwriter_at_offline_status(S_ATChannel *ch, S_ATCmdStatus *ps);
/** @brief start offline program with barcode */
	extern bool powerwriter_at_offline_start_with_barcode(S_ATChannel *ch,	const char *barcode_string, E_BarcodeValueType value_type,	
														E_BarcodeProgramType programming_type,	uint32_t write_address,
														bool align_enable,	uint16_t align_to_bytes,uint8_t align_padding_value);
	// switch offline project
/** @brief Note: */
	// The Chinese file names in PW200/PW300 device should use GB2312 encoding (default),
	// The Chinese file names for PWX1 device should use UTF-8 encoding,
/** @brief Using powerwriter_at_get_writer_info to get device type. */
	extern bool powerwriter_at_project_switch(S_ATChannel *ch,S_SwitchPrjReloadType reload_type, const char * prj_name, const char *password);

/** @brief easy broadcast no rsp */
	extern bool powerwriter_at_easy_broadcast_no_rsp(S_ATChannel *ch, const void *bcdata, size_t bc_size, S_ATCmdBroadcastDir bc_dir);
/** @brief broadcast */
	extern bool powerwriter_at_broadcast(S_ATChannel *ch, const void *bcdata, size_t bc_size, S_ATCmdBroadcastDir bc_dir, bool keepframe,
										 bool wait_rsp, S_ATCmdBroadcast *p_rsp, int wait_rsp_timeout);
	/* factory test */
/** @brief run factory sram firmware */
	bool powerwriter_at_run_factory_sram_fw(S_ATChannel *ch, int timeout);
/** @brief run factory flash firmware */
	bool powerwriter_at_run_factory_flash_fw(S_ATChannel *ch, int timeout);

#ifdef __cplusplus
}
#endif

#endif
