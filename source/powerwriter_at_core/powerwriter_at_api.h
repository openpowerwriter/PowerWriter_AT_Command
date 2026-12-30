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
	/**
	 * @brief Initialize a PowerWriter AT command channel.
	 * @details The channel must not hold dynamic project info resources from a
	 * previous session; call powerwriter_at_deinit() first when reusing a
	 * previously active channel.
	 */
	extern bool powerwriter_at_init(S_ATChannel *, bool, ATCmdStreamOut, ATCmdEventOut);
	/**
	 * @brief Release resources owned by an AT channel.
	 *
	 * @details Frees the dynamically allocated offline project information
	 * cache (blob and firmware array) and clears the channel. Call this before
	 * reinitializing a channel that previously completed
	 * powerwriter_at_project_info(), or when shutting down a channel.
	 *
	 * @param[in,out] ch AT command channel; NULL is ignored.
	 */
	extern void powerwriter_at_deinit(S_ATChannel *ch);
/** @brief Fill data to PowerWriter AT commander */
	extern bool powerwriter_at_datain(S_ATChannel *ch, void *data, size_t size);
/** @brief Get received frame object */
	extern const S_ATCmdFrame *powerwriter_at_received_frame(S_ATChannel *ch);
/** @brief Get last error code */
	extern E_ATCmdError powerwriter_at_last_error(S_ATChannel *ch);
	/**
	 * @brief Get the human-readable description of an AT error code.
	 *
	 * @param[in] error AT error code from E_ATCmdError.
	 * @return A constant NUL-terminated English description; never NULL.
	 *         Unknown values return "Unknown error".
	 */
	extern const char *powerwriter_at_error_text(E_ATCmdError error);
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

	/**
	 * @brief Get offline project information.
	 *
	 * @details Sends ATCmdGetProjectInfo (200). New firmware replies with
	 * ATCmdRspBlobObjectData (207) chunks carrying a serialized
	 * S_ATCmdRspProjectInfoObject; the function keeps requesting chunks until
	 * `totalSize` bytes have been received, validates the object and decodes it
	 * into the returned structure. Old firmware replies with the legacy
	 * ATCmdRspProjectInfo (201) payload; the function returns success with only
	 * `m_activate`, `m_projectSize` and `m_projectCrc32` populated and all
	 * extended fields zeroed (pointers NULL).
	 *
	 * Each request uses a 15000 ms maximum wait timeout so the first
	 * firmware-side object build has enough time to finish; an immediate
	 * legacy 201 response or a fast blob response returns as soon as the
	 * frame arrives without waiting for the timeout to expire.
	 *
	 * Firmware count, object size and name lengths are dynamic: the function
	 * allocates the blob and firmware array with PowerWriterATMemoryAllocate()
	 * based on the received object, and reports ATErrorStorageLess when the
	 * platform allocator cannot satisfy the request. No fixed host-side count
	 * or size limit is imposed.
	 *
	 * @param[in,out] ch AT command channel.
	 * @param[out] pp_project Receives a pointer to the channel-owned decoded
	 *                        object; set to NULL on failure. The object and its
	 *                        string/firmware pointers remain valid until the next
	 *                        call to this function on the same channel or until
	 *                        powerwriter_at_deinit() is called.
	 * @return true on success, false on failure (inspect powerwriter_at_last_error()).
	 */
	extern bool powerwriter_at_project_info(S_ATChannel *ch, S_ATCmdRspProjectInfoObject **pp_project);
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

	/**
	 * @brief Write bytes to an I2C slave through PowerWriter pass-through.
	 *
	 * @details Extension command (ATCmdI2cTransfer = 501). I2C pass-through is
	 * available only with specific custom firmware for specific custom chips.
	 * Confirm support with technical support
	 * before use; this API is not guaranteed to work on every device.
	 *
	 * The transfer sends START, the slave address with write direction, the
	 * access-address prefix, then `write_length` bytes of `write_data`, and
	 * finally STOP. A single call transfers at most
	 * POWERWRITER_AT_I2C_PAGE_SIZE (256) write-data bytes plus at most
	 * POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES (4) access-address prefix bytes.
	 *
	 * @param[in,out] ch              AT command channel created by powerwriter_at_init.
	 * @param[in] flags               E_ATI2cTransferFlag bit mask. Only
	 *                                ATI2cFlagTenBitAddress is accepted for a
	 *                                write; ATI2cFlagRepeatedStart is rejected
	 *                                because a write has no read phase.
	 * @param[in] slave_address       Unshifted slave address: 0x00..0x7F for
	 *                                7-bit addressing, 0x000..0x3FF for 10-bit
	 *                                addressing. Do not include the R/W bit.
	 * @param[in] access_address      Access-address prefix value (for example
	 *                                a register, command, or memory address;
	 *                                used for both reads and writes). Its low
	 *                                `access_address_length` bytes are sent most
	 *                                significant byte first. Ignored when
	 *                                `access_address_length` is 0.
	 * @param[in] access_address_length Access-address prefix length in
	 *                                bytes, 0..4. When
	 *                                `access_address_length` is 0 and
	 *                                `write_length` is 0, the call performs an
	 *                                address-only probe (START, address, STOP)
	 *                                and succeeds when the slave ACKs.
	 * @param[in] write_data          Write payload bytes; may be NULL only
	 *                                when `write_length` is 0.
	 * @param[in] write_length        Number of write payload bytes, 0..256.
	 * @param[in] clock_khz           Requested SCL frequency in kHz. 0 selects
	 *                                POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ
	 *                                (100 kHz); maximum 3400 kHz.
	 * @param[in] timeout_ms          Device bus timeout in milliseconds. 0
	 *                                selects POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS
	 *                                (1000 ms); maximum 60000 ms.
	 * @param[in] index               Device-side auxiliary index, full 32-bit
	 *                                unsigned range 0x00000000..0xFFFFFFFF
	 *                                (POWERWRITER_AT_I2C_INDEX_DEFAULT = 0).
	 *                                It is sent to PowerWriter firmware only
	 *                                and never to the I2C slave. A multi-channel
	 *                                programmer may use it as a channel index;
	 *                                firmware that does not use it must accept
	 *                                and ignore it.
	 * @param[out] status             Optional. Receives the I2C bus status.
	 *                                Set to ATI2cStatusOk on success; on a
	 *                                device-reported failure receives the
	 *                                precise E_ATI2cStatus; on a local
	 *                                validation failure receives
	 *                                ATI2cStatusInvalidParameter; on a
	 *                                transport failure receives
	 *                                ATI2cStatusTransportError, Timeout,
	 *                                NotSupported or Busy according to
	 *                                powerwriter_at_last_error().
	 *
	 * @return true only when the device reports a complete transfer
	 *         (ATI2cStatusOk). Returns false for invalid parameters, transport
	 *         errors, unsupported commands and any non-OK device status.
	 *
	 * @note On failure, powerwriter_at_last_error() carries the corresponding
	 *       E_ATCmdError (for example ATErrorI2cAddressNack, ATErrorI2cDataNack,
	 *       ATErrorI2cNotSupported or ATErrorTimeout). Device firmware that does
	 *       not implement ATCmdI2cTransfer may instead answer with
	 *       ATCmdStatusError(ATErrorCmd); the API maps that to
	 *       ATI2cStatusNotSupported.
	 * @note For an address NACK, access-address NACK or timeout in the write phase,
	 *       `status` identifies the failed phase. Only complete acknowledged
	 *       write-data bytes count; a partially transferred byte is never
	 *       reported as written.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_i2c_write(
		S_ATChannel *ch,
		uint32_t flags,
		uint32_t slave_address,
		uint32_t access_address,
		uint32_t access_address_length,
		const void *write_data,
		size_t write_length,
		uint32_t clock_khz,
		uint32_t timeout_ms,
		uint32_t index,
		E_ATI2cStatus *status);

	/**
	 * @brief Read bytes from an I2C slave through PowerWriter pass-through.
	 *
	 * @details Extension command (ATCmdI2cTransfer = 501). I2C pass-through is
	 * available only with specific custom firmware for specific custom chips.
	 * Confirm support with technical support
	 * before use; this API is not guaranteed to work on every device.
	 *
	 * The transfer sends START, the slave address with write direction and
	 * the optional access-address prefix, then either a Repeated START (when
	 * ATI2cFlagRepeatedStart is set) or a STOP followed by a new START, then
	 * the slave address with read direction, reads `requested_length` bytes,
	 * and sends STOP. When `access_address_length` is 0, the transfer starts
	 * directly with the read address phase and the Repeated START flag has no
	 * effect.
	 *
	 * @param[in,out] ch              AT command channel created by powerwriter_at_init.
	 * @param[in] flags               E_ATI2cTransferFlag bit mask. Supports
	 *                                ATI2cFlagTenBitAddress and
	 *                                ATI2cFlagRepeatedStart.
	 * @param[in] slave_address       Unshifted slave address: 0x00..0x7F for
	 *                                7-bit addressing, 0x000..0x3FF for 10-bit
	 *                                addressing. Do not include the R/W bit.
	 * @param[in] access_address      Access-address prefix value (for example
	 *                                a register, command, or memory address;
	 *                                used for both reads and writes). Its low
	 *                                `access_address_length` bytes are sent most
	 *                                significant byte first. Ignored when
	 *                                `access_address_length` is 0.
	 * @param[in] access_address_length Access-address prefix length in
	 *                                bytes, 0..4.
	 * @param[out] read_buffer        Caller buffer receiving the read bytes.
	 * @param[in] read_buffer_size    Size of `read_buffer` in bytes; must be
	 *                                at least `requested_length`.
	 * @param[in] requested_length    Requested read length, 1..POWERWRITER_AT_I2C_PAGE_SIZE (256).
	 * @param[out] read_length        Receives the number of valid bytes in
	 *                                `read_buffer`. Set to 0 on validation or
	 *                                transport failure. If the device reports
	 *                                a non-OK status after returning partial
	 *                                data, it receives the number of bytes
	 *                                actually read and the API returns false.
	 * @param[in] clock_khz           Requested SCL frequency in kHz. 0 selects
	 *                                POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ
	 *                                (100 kHz); maximum 3400 kHz.
	 * @param[in] timeout_ms          Device bus timeout in milliseconds. 0
	 *                                selects POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS
	 *                                (1000 ms); maximum 60000 ms.
	 * @param[in] index               Device-side auxiliary index, full 32-bit
	 *                                unsigned range 0x00000000..0xFFFFFFFF
	 *                                (POWERWRITER_AT_I2C_INDEX_DEFAULT = 0).
	 *                                It is sent to PowerWriter firmware only
	 *                                and never to the I2C slave. A multi-channel
	 *                                programmer may use it as a channel index;
	 *                                firmware that does not use it must accept
	 *                                and ignore it.
	 * @param[out] status             Optional. Receives the I2C bus status.
	 *                                Same semantics as powerwriter_at_i2c_write().
	 *                                On a device-reported failure with partial
	 *                                data, `status` identifies the cause and
	 *                                `read_length`/`read_buffer` contain the
	 *                                bytes received before the failure.
	 *
	 * @return true only when the device reports a complete transfer
	 *         (ATI2cStatusOk) and the received length equals the requested
	 *         length. Returns false for invalid parameters, transport errors,
	 *         unsupported commands and any non-OK device status.
	 *
	 * @note On failure, powerwriter_at_last_error() carries the corresponding
	 *       E_ATCmdError. Partial read data is returned only when a valid
	 *       device response was received; on transport failure `read_buffer`
	 *       is left unmodified and `*read_length` is 0.
	 * @note For failures during the access-address prefix phase, `status` is
	 *       ATI2cStatusAccessNack and `*read_length` is 0. A failure in the
	 *       read address phase yields ATI2cStatusAddressNack.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_i2c_read(
		S_ATChannel *ch,
		uint32_t flags,
		uint32_t slave_address,
		uint32_t access_address,
		uint32_t access_address_length,
		void *read_buffer,
		size_t read_buffer_size,
		uint32_t requested_length,
		size_t *read_length,
		uint32_t clock_khz,
		uint32_t timeout_ms,
		uint32_t index,
		E_ATI2cStatus *status);

	/**
	 * @brief Get a short English description of an I2C status code.
	 *
	 * @param[in] status E_ATI2cStatus value.
	 * @return A constant NUL-terminated string; never NULL.
	 */
	extern const char *powerwriter_at_i2c_status_text(E_ATI2cStatus status);

	/**
	 * @brief Read a 4-byte checksum value from the target chip through PowerWriter.
	 *
	 * @details Extension command (ATCmdReadTargetChecksum = 503 /
	 * ATCmdRspTargetChecksum = 504). Target checksum reading is available only
	 * with specific custom firmware for specific custom chips. Confirm support
	 * with technical support before use; this API is not guaranteed to work on
	 * every device.
	 *
	 * The device firmware may obtain the checksum from the target chip or
	 * compute it on the programmer; the returned value is 4 bytes treated as a
	 * 32-bit unsigned value (for example CRC32 or a vendor-defined check
	 * value). The device's effective operation timeout is `timeout_ms` when
	 * non-zero, otherwise POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS
	 * (3000 ms). The host waits up to PW_AT_TIMEOUT_BASE (5000 ms) plus the
	 * effective operation timeout for the device response.
	 *
	 * @param[in,out] ch         AT command channel created by powerwriter_at_init.
	 * @param[in] timeout_ms     Device-side operation timeout in milliseconds.
	 *                           0 selects POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS
	 *                           (3000 ms). Valid range is 0..POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS
	 *                           (120000 ms). Values above the maximum are rejected
	 *                           locally with ATErrorTargetChecksumInvalidParameter.
	 * @param[in] index          Device-side auxiliary index, full 32-bit unsigned
	 *                           range 0x00000000..0xFFFFFFFF
	 *                           (POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT = 0).
	 *                           It is passed to PowerWriter firmware only (for
	 *                           example as a channel index on a multi-channel
	 *                           programmer) and is never sent to the target chip.
	 *                           Firmware that does not use it must accept and
	 *                           ignore it.
	 * @param[out] checksum      Receives the 4-byte checksum value as an unsigned
	 *                           32-bit integer on success; set to 0 on failure.
	 *                           Must not be NULL.
	 * @param[out] status        Optional. Receives the detailed operation status.
	 *                           Set to ATTargetChecksumStatusOk on success; on a
	 *                           device-reported failure receives the precise
	 *                           E_ATTargetChecksumStatus; on a local validation
	 *                           failure receives ATTargetChecksumStatusInvalidParameter;
	 *                           on a transport failure receives
	 *                           ATTargetChecksumStatusTransportError, Timeout,
	 *                           NotSupported or Busy according to
	 *                           powerwriter_at_last_error().
	 *
	 * @return true only when the device reports success
	 *         (ATTargetChecksumStatusOk). Returns false for invalid parameters,
	 *         transport errors, unsupported commands and any non-OK device
	 *         status. On failure, powerwriter_at_last_error() carries the
	 *         corresponding E_ATCmdError (for example ATErrorTimeout,
	 *         ATErrorBusy, ATErrorTargetChecksumFailed,
	 *         ATErrorTargetChecksumNotSupported or ATErrorTargetChecksumInvalidParameter).
	 *         Device firmware that does not implement ATCmdReadTargetChecksum may
	 *         instead answer with ATCmdStatusError(ATErrorCmd); the API maps that
	 *         to ATTargetChecksumStatusNotSupported.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_target_read_checksum(
		S_ATChannel *ch,
		uint32_t timeout_ms,
		uint32_t index,
		uint32_t *checksum,
		E_ATTargetChecksumStatus *status);

	/**
	 * @brief Get a short English description of a target checksum status code.
	 *
	 * @param[in] status E_ATTargetChecksumStatus value.
	 * @return A constant NUL-terminated string; never NULL.
	 */
	extern const char *powerwriter_at_target_checksum_status_text(
		E_ATTargetChecksumStatus status);

	/**
	 * @brief Execute a board-level PowerOnReset action on the target.
	 *
	 * @details Extension command (ATCmdTargetPowerOnReset = 505 /
	 * ATCmdRspTargetPowerOnReset = 506). Target action commands are available
	 * only with specific custom firmware for specific custom chips. Confirm
	 * support with technical support before use; this API is not guaranteed to
	 * work on every device.
	 *
	 * The device executes one complete PowerOnReset sequence using its board
	 * defaults (power off, discharge, power on, reset hold, reset release and
	 * settle). Voltage, timing and pin details are owned by the device
	 * firmware. The effective operation timeout is `timeout_ms` when non-zero,
	 * otherwise POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS (3000 ms). The
	 * host waits up to PW_AT_TIMEOUT_BASE (5000 ms) plus the effective
	 * operation timeout for the device response.
	 *
	 * @param[in,out] ch        AT command channel created by powerwriter_at_init.
	 * @param[in] timeout_ms    Device-side operation timeout in milliseconds.
	 *                          0 selects POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS
	 *                          (3000 ms). Valid range is 0..POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS
	 *                          (120000 ms). Values above the maximum are rejected
	 *                          locally with ATErrorTargetActionInvalidParameter.
	 * @param[in] index         Device-side auxiliary index, full 32-bit unsigned
	 *                          range 0x00000000..0xFFFFFFFF
	 *                          (POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT = 0).
	 *                          It is passed to PowerWriter firmware only (for
	 *                          example as a channel index on a multi-channel
	 *                          programmer) and is never sent to the target chip.
	 *                          Firmware that does not use it must accept and
	 *                          ignore it.
	 * @param[out] status       Optional. Receives the detailed operation status.
	 *                          Set to ATTargetActionStatusOk on success; on a
	 *                          device-reported failure receives the precise
	 *                          E_ATTargetActionStatus; on a local validation
	 *                          failure receives ATTargetActionStatusInvalidParameter;
	 *                          on a transport failure receives
	 *                          ATTargetActionStatusTransportError, Timeout,
	 *                          NotSupported or Busy according to
	 *                          powerwriter_at_last_error().
	 *
	 * @return true only when the device reports success
	 *         (ATTargetActionStatusOk). Returns false for invalid parameters,
	 *         transport errors, unsupported commands and any non-OK device
	 *         status. On failure, powerwriter_at_last_error() carries the
	 *         corresponding E_ATCmdError (for example ATErrorTimeout,
	 *         ATErrorBusy, ATErrorTargetActionFailed,
	 *         ATErrorTargetActionNotSupported or ATErrorTargetActionInvalidParameter).
	 *         Device firmware that does not implement ATCmdTargetPowerOnReset may
	 *         instead answer with ATCmdStatusError(ATErrorCmd); the API maps that
	 *         to ATTargetActionStatusNotSupported.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_target_power_on_reset(
		S_ATChannel *ch,
		uint32_t timeout_ms,
		uint32_t index,
		E_ATTargetActionStatus *status);

	/**
	 * @brief Enter the target test mode through a board-level action.
	 *
	 * @details Extension command (ATCmdTargetEnterTestMode = 507 /
	 * ATCmdRspTargetEnterTestMode = 508). Target action commands are available
	 * only with specific custom firmware for specific custom chips. Confirm
	 * support with technical support before use; this API is not guaranteed to
	 * work on every device.
	 *
	 * The device enters the target test mode using its board defaults (pin
	 * states, reset timing and related details). `mode` selects a
	 * device-defined test mode; 0 selects the firmware default test mode
	 * (POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT). The effective operation
	 * timeout is `timeout_ms` when non-zero, otherwise
	 * POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS (3000 ms). The host waits
	 * up to PW_AT_TIMEOUT_BASE (5000 ms) plus the effective operation timeout
	 * for the device response.
	 *
	 * @param[in,out] ch        AT command channel created by powerwriter_at_init.
	 * @param[in] timeout_ms    Device-side operation timeout in milliseconds.
	 *                          0 selects POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS
	 *                          (3000 ms). Valid range is 0..POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS
	 *                          (120000 ms). Values above the maximum are rejected
	 *                          locally with ATErrorTargetActionInvalidParameter.
	 * @param[in] index         Device-side auxiliary index, full 32-bit unsigned
	 *                          range 0x00000000..0xFFFFFFFF
	 *                          (POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT = 0).
	 *                          Passed to PowerWriter firmware only; firmware that
	 *                          does not use it must accept and ignore it.
	 * @param[in] mode          Device-defined test mode selector. 0 selects the
	 *                          firmware default test mode
	 *                          (POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT). Other
	 *                          values are device-defined; an unsupported value
	 *                          is reported as ATTargetActionStatusNotSupported.
	 * @param[out] status       Optional. Receives the detailed operation status;
	 *                          same semantics as powerwriter_at_target_power_on_reset().
	 *
	 * @return true only when the device reports success
	 *         (ATTargetActionStatusOk); false otherwise.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_target_enter_test_mode(
		S_ATChannel *ch,
		uint32_t timeout_ms,
		uint32_t index,
		uint32_t mode,
		E_ATTargetActionStatus *status);

	/**
	 * @brief Recover the target bus (default I2C) through a board-level action.
	 *
	 * @details Extension command (ATCmdBusRecover = 509 / ATCmdRspBusRecover
	 * = 510). Target action commands are available only with specific custom
	 * firmware for specific custom chips. Confirm support with technical
	 * support before use; this API is not guaranteed to work on every device.
	 *
	 * The device recovers the selected bus using its board defaults. The
	 * default bus is I2C (bus = POWERWRITER_AT_BUS_RECOVER_BUS_I2C = 0); the
	 * default pulse count is POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES = 9
	 * when `scl_pulses` is 0. The effective operation timeout is `timeout_ms`
	 * when non-zero, otherwise POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS
	 * (3000 ms). The host waits up to PW_AT_TIMEOUT_BASE (5000 ms) plus the
	 * effective operation timeout for the device response.
	 *
	 * @param[in,out] ch        AT command channel created by powerwriter_at_init.
	 * @param[in] timeout_ms    Device-side operation timeout in milliseconds.
	 *                          0 selects POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS
	 *                          (3000 ms). Valid range is 0..POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS
	 *                          (120000 ms). Values above the maximum are rejected
	 *                          locally with ATErrorTargetActionInvalidParameter.
	 * @param[in] index         Device-side auxiliary index, full 32-bit unsigned
	 *                          range 0x00000000..0xFFFFFFFF
	 *                          (POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT = 0).
	 *                          Passed to PowerWriter firmware only; firmware that
	 *                          does not use it must accept and ignore it.
	 * @param[in] bus           Device-defined bus selector. 0 selects the
	 *                          default I2C bus (POWERWRITER_AT_BUS_RECOVER_BUS_I2C).
	 *                          Other values are device-defined; an unsupported
	 *                          bus is reported as ATTargetActionStatusNotSupported.
	 * @param[in] scl_pulses    Number of SCL clock pulses. 0 selects
	 *                          POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES (9).
	 *                          Valid explicit values are 1..POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES
	 *                          (255). Larger values are rejected locally with
	 *                          ATErrorTargetActionInvalidParameter.
	 * @param[out] status       Optional. Receives the detailed operation status;
	 *                          same semantics as powerwriter_at_target_power_on_reset().
	 *
	 * @return true only when the device reports success
	 *         (ATTargetActionStatusOk); false otherwise.
	 * @warning Extension command: chip/device-specific, not guaranteed on all
	 *          PowerWriter devices. Confirm support with technical support.
	 */
	extern bool powerwriter_at_bus_recover(
		S_ATChannel *ch,
		uint32_t timeout_ms,
		uint32_t index,
		uint32_t bus,
		uint32_t scl_pulses,
		E_ATTargetActionStatus *status);

	/**
	 * @brief Get a short English description of a target action status code.
	 *
	 * @param[in] status E_ATTargetActionStatus value.
	 * @return A constant NUL-terminated string; never NULL.
	 */
	extern const char *powerwriter_at_target_action_status_text(
		E_ATTargetActionStatus status);

#ifdef __cplusplus
}
#endif

#endif
