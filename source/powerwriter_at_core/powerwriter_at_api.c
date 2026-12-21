/**
 * @file    powerwriter_at_api.c
 * @brief   PowerWriter AT command API: framing, CRC, timeouts and response validation.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifdef _MSC_VER
#define _CRT_SECURE_NO_WARNINGS
#endif

#include <stddef.h>
#include "powerwriter_at_api.h"

/*
 * @brief   Initialize the AT command interface
 * @pram 	ch: AT channel object
 *          encrypt: Whether the encryption
 *          pfDataOut: AT commander send package callback
 *          pfEvent: AT commander event output callback
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_init(
	S_ATChannel *ch,
	bool encrypt,
	ATCmdStreamOut pfDataOut,
	ATCmdEventOut pfEvent)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(pfDataOut, false)
	// AT_CHECK_PARAM(pfEvent, false)

	ZERO_PTR(ch);

	ch->m_config.m_encryptEnable = encrypt;
	ch->m_config.m_streamOut = pfDataOut;
	ch->m_config.m_eventOut = pfEvent;

	// Initial AT cmd frame header
	// Note: the header is exactly PW_AT_FRAME_HDR_SIZE bytes and is not
	// NUL-terminated. Use memcpy instead of strcpy to avoid writing the
	// terminating NUL past the 4-byte array (caught by _FORTIFY_SOURCE).
	memcpy(ch->m_cmdOutput.m_frameHeader, PW_AT_FRAME_HDR_STR, PW_AT_FRAME_HDR_SIZE);

	return true;
}

/*
 * @brief Get the last error code
 * @pram 	ch: AT channel object
 * @return  E_ATCmdError
 */
E_ATCmdError powerwriter_at_last_error(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, ATErrorNone)
	return ch->m_config.m_lastError;
}

/* Set last error */
static void _cmdSetLastError(S_ATChannel *ch, E_ATCmdError error)
{
	ch->m_config.m_lastError = error;
}

/* set Writer last error from response */
static bool _cmdRspLastErrorUpdate(S_ATChannel *ch)
{
	if (ch)
	{
		switch (ch->m_cmdInput.m_payload.m_cmdType)
		{
		case ATCmdStatusError:
			_cmdSetLastError(ch, ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdStatusError.property.m_errorCode);
			return false;
		case ATCmdStatusOK:
			_cmdSetLastError(ch, ATErrorNone);
			break;
		default:
			break;
		}
	}
	return true;
}

/* Reset Last Event */
static void _cmdResetLastEvent(S_ATChannel *ch)
{
	ch->m_config.m_lastEvent = ATEventNone;
}

/* Get last Event */
static S_ATCmdEvent _cmdGetLastEvent(S_ATChannel *ch)
{
	return ch->m_config.m_lastEvent;
}

/* Set last Event */
static void _cmdSetLastEvent(S_ATChannel *ch, S_ATCmdEvent event)
{
	ch->m_config.m_lastEvent = event;
}

/* send event */
static void _cmdCallEvent(
	S_ATChannel *ch,
	S_ATCmdEvent event)
{
	_cmdSetLastEvent(ch, event);
	if (ch->m_config.m_eventOut)
	{
		(*ch->m_config.m_eventOut)(ch, event);
	}
}

/* Reset RX & send event */
void _cmdResetRXSendErrorEvent(S_ATChannel *ch)
{
	ch->m_rxBuffer.m_index = 0;
	_cmdSetLastError(ch, ATErrorPacket);
	_cmdCallEvent(ch, ATEventError);
}
/* Data analysis */
bool _cmdDataAnalysis(S_ATChannel *ch)
{
	S_ATCmdFrame *pf = (S_ATCmdFrame *)&ch->m_rxBuffer.m_buffer;
	/* check header */
	if (memcmp(pf->m_frameHeader, PW_AT_FRAME_HDR_STR, sizeof(pf->m_frameHeader)))
	{
		if (ch->m_rxBuffer.m_index >= sizeof(pf->m_frameHeader))
		{
			_cmdResetRXSendErrorEvent(ch);
		}
		return false;
	}
	/* check frame length */
	if (ch->m_rxBuffer.m_index < sizeof(pf->m_frameHeader) + sizeof(pf->m_frameLength))
	{
		return false; /* continue */
	}
	/* frame overflow */
	if (pf->m_frameLength >= sizeof(ch->m_rxBuffer.m_buffer))
	{
		_cmdResetRXSendErrorEvent(ch);
		return false;
	}
	/* waiting or check */
	if (ch->m_rxBuffer.m_index >= pf->m_frameLength)
	{
		/* size */
		size_t crc_size = pf->m_frameLength - sizeof(pf->m_crc32);

		size_t payload_size = crc_size -
							  sizeof(pf->m_frameHeader) -
							  sizeof(pf->m_frameLength);

		/* decryption */
		if (ch->m_config.m_encryptEnable)
		{
			powerwriter_at_encrypt(&pf->m_payload, payload_size, false);
		}
		/* crc32 */
		uint32_t m_crc_c = GetCrc32(&pf->m_frameHeader, crc_size);
		uint32_t m_crc_r = *((uint32_t *)((uint8_t *)pf + crc_size));
		if (m_crc_c != m_crc_r)
		{
			_cmdResetRXSendErrorEvent(ch);
			return false;
		}
		/* Copy to Input frame */
		memcpy(&ch->m_cmdInput, pf, crc_size);
		ch->m_cmdInput.m_crc32 = m_crc_r;

		/* Notify event */
		_cmdCallEvent(ch, ATEventCmd);

		return true;
	}
	return false;
}

/*
 * @brief   Fill data to AT command interface
 * @pram 	ch: AT channel object
 *          data: Whether the encryption
 *          size: AT commander send package callback
 * @return  none
 */
bool powerwriter_at_datain(
	S_ATChannel *ch,
	void *data,
	size_t size)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(data, false)

	size_t i = 0;
	uint8_t *p_data = (uint8_t *)data;

	for (i = 0; i < size; i++)
	{
		if (ch->m_rxBuffer.m_index >= sizeof(ch->m_rxBuffer.m_buffer))
		{
			ch->m_rxBuffer.m_index = 0;
		}
		ch->m_rxBuffer.m_buffer[ch->m_rxBuffer.m_index++] = *p_data++;
	}

	return _cmdDataAnalysis(ch);
}

/*
 * @brief Get the received package
 * @pram 	ch: AT channel object
 * @return  const S_ATCmdFrame
 *
 */
const S_ATCmdFrame *powerwriter_at_received_frame(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, NULL)
	return &ch->m_cmdInput;
}

/* command property size */
static size_t _cmdGetPropertySize(
	S_ATCmdFrame *pf,
	E_ATCmdType cmd)
{
	switch (cmd)
	{
	case ATCmdGetWriterInfo:
		return sizeof(S_ATCmdGetWriterInfo); // Get information
	case ATCmdGetWriterCfg:
		return sizeof(S_ATCmdGetWriterCfg); // Get configuration
	case ATCmdSetWriterCfg:
		return sizeof(S_ATCmdSetWriterCfg); // Set Writer configure
	case ATCmdSetBaudRate:
		return sizeof(S_ATCmdSetBaudRate); // Set baud rate
	case ATCmdConnectTarget:
		return sizeof(S_ATCmdConnectTarget); // Init target connect
	case ATCmdGetTargetStatus:
		return sizeof(S_ATCmdGetTargetStatus); // Get target status
	case ATCmdGetTargetChipID:
		return sizeof(S_ATCmdGetTargetChipID); // Get target id
	case ATCmdReadTargetMemory:
		return sizeof(S_ATCmdReadTargetMemory); // Read target memory
	case ATCmdEraseTarget:
		return sizeof(S_ATCmdEraseTarget); // Erase target chip
	case ATCmdEraseTargetSectors:
		return sizeof(S_ATCmdEraseTargetSectors); // Erase target chip sector
	case ATCmdWriteTargetMemoryPrepare:
		return sizeof(S_ATCmdWriteTargetMemoryPrepare); // Prepare write target memory
	case ATCmdWriteTargetMemory:						// Write target memory
		return sizeof(pf->m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_address) +
			   sizeof(pf->m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_size) +
			   pf->m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_size;
	case ATCmdReadTargetOptionByte:
		return sizeof(S_ATCmdReadTargetOptionByte); // Read target option byte
	case ATCmdWriteTargetVendorOptionByte:
		return sizeof(S_ATCmdWriteTargetVendorOptionByte); // Write target vendor default option byte
	case ATCmdWriteTargetUserOptionByte:
		return sizeof(S_ATCmdWriteTargetUserOptionByte); // Write target user's option byte
	case ATCmdTargetReset:
		return sizeof(S_ATCmdTargetReset);		//Reset target 
	case ATCmdGetProjectInfo:
		return sizeof(S_ATCmdGetProjectInfo); // Get project info
	case ATCmdLoadProject:
		return sizeof(S_ATCmdLoadProject); // Load project start
	case ATCmdLoadProjectSend:
		return sizeof(S_ATCmdLoadProjectSend); // Load project send pack
	case ATCmdSwitchOfflineProject:
		return sizeof(S_ATCmdSwitchOfflineProject); // Switch offline project
	case ATCmdDisableProject:
		return sizeof(S_ATCmdDisableProject); // Disable project
	case ATCmdStartOffline:
		return sizeof(S_ATCmdStartOffline); // Start offline program
	case ATCmdStartOfflineWithBarcode:
		// The barcode string is sent as a variable-length, NUL-terminated field.
		return offsetof(S_ATCmdStartOfflineWithBarcode, m_barcode_string) +
			   strlen(pf->m_payload.m_cmdProperty
						  .m_ATCmdStartOfflineWithBarcode.m_barcode_string) + 1;
	case ATCmdGetOfflineStatus:
		return sizeof(S_ATCmdGetOfflineStatus); // Get offline program status
	case ATCmdBroadcast:						// Broadcast
		return sizeof(pf->m_payload.m_cmdProperty.m_ATCmdBroadcast.m_keepATFrame) +
			   sizeof(pf->m_payload.m_cmdProperty.m_ATCmdBroadcast.m_dirType) +
			   sizeof(pf->m_payload.m_cmdProperty.m_ATCmdBroadcast.m_size) +
			   pf->m_payload.m_cmdProperty.m_ATCmdBroadcast.m_size;
	case ATCmdFactoryRunSRAMFW:
		return sizeof(S_ATCmdFactoryRunSRAMFW); // Run factory plug-in SRAM firmware
	case ATCmdFactoryRunFlashFW:
		return sizeof(S_ATCmdFactoryRunFlashFW); // Run factory plug-in Flash firmware
	case ATCmdI2cTransfer:
		// I2C pass-through request: fixed header plus variable write payload.
		// Reject an out-of-range write length instead of computing a payload
		// size outside the request structure.
		if (pf->m_payload.m_cmdProperty.m_ATCmdI2cTransfer.m_writeLength >
			POWERWRITER_AT_I2C_PAGE_SIZE)
		{
			return 0;
		}
		return offsetof(S_ATCmdI2cTransfer, m_writeData) +
			   pf->m_payload.m_cmdProperty.m_ATCmdI2cTransfer.m_writeLength;
	case ATCmdRspI2cTransfer:
		return sizeof(S_ATCmdRspI2cTransfer); // I2C pass-through response (fixed size)
	case ATCmdReadTargetChecksum:
		return sizeof(S_ATCmdReadTargetChecksum); // Read target checksum request (fixed size)
	case ATCmdRspTargetChecksum:
		return sizeof(S_ATCmdRspTargetChecksum); // Read target checksum response (fixed size)
	case ATCmdTargetPowerOnReset:
		return sizeof(S_ATCmdTargetPowerOnReset); // Target PowerOnReset request (fixed size)
	case ATCmdRspTargetPowerOnReset:
		return sizeof(S_ATCmdRspTargetPowerOnReset); // Target PowerOnReset response (fixed size)
	case ATCmdTargetEnterTestMode:
		return sizeof(S_ATCmdTargetEnterTestMode); // Enter target test mode request (fixed size)
	case ATCmdRspTargetEnterTestMode:
		return sizeof(S_ATCmdRspTargetEnterTestMode); // Enter target test mode response (fixed size)
	case ATCmdBusRecover:
		return sizeof(S_ATCmdBusRecover); // Bus recovery request (fixed size)
	case ATCmdRspBusRecover:
		return sizeof(S_ATCmdRspBusRecover); // Bus recovery response (fixed size)
	default:
		return 0;
	}
}

/* command payload size*/
static size_t _cmdGetPayloadSize(
	S_ATCmdFrame *pf,
	E_ATCmdType cmd)
{
	size_t size = _cmdGetPropertySize(pf, cmd);
	size += sizeof(pf->m_payload.m_cmdType);
	size += sizeof(pf->m_payload.m_cmdSize);
	return size;
}

/* Fill send Package */
/* cmd : cmd type */
/* cmd Data: cmd data*/
static bool _cmdSetOutPackageData(
	S_ATChannel *ch,
	E_ATCmdType cmd)
{

	S_ATCmdFrame *pf = &ch->m_cmdOutput;

	/* Set payload  information */
	pf->m_payload.m_cmdType = cmd;
	pf->m_payload.m_cmdSize = (uint32_t)_cmdGetPropertySize(pf, cmd);

	/* frame length */
	// payload_size
	size_t payload_size = _cmdGetPayloadSize(pf, cmd);
	if (ch->m_config.m_encryptEnable)
	{
		payload_size = utils_round_up(payload_size, POWERWRITER_AT_PACKAGE_ALIGN);
	}
	// crc size
	size_t crc_size = sizeof(pf->m_frameHeader) + sizeof(pf->m_frameLength) + payload_size;

	// frame length
	pf->m_frameLength = (uint32_t)(crc_size + sizeof(pf->m_crc32));

	/* crc32 */
	pf->m_crc32 = GetCrc32(&pf->m_frameHeader, crc_size);

	/* encryption */
	if (ch->m_config.m_encryptEnable)
	{
		powerwriter_at_encrypt(&pf->m_payload, payload_size, true);
	}
	/* move crc16 to  linear addresses*/
	uint32_t *p_crc = (uint32_t *)(((uint8_t *)&pf->m_payload) + payload_size);
	*p_crc = pf->m_crc32;

	return true;
}

/* Reset RX Buffer */
static void _cmdResetRXBuffer(S_ATChannel *ch)
{
	ch->m_rxBuffer.m_index = 0;
}

/* Wait event */
/*
 *notes: the CPU usage is released by sleep,
 *But here, for simplicity and cross-platform purposes,
 *the simplest approach is used
 *You can use the event bus instead event flag, such as
 *(1): CreatEvent,ResetEvent,SetEvent,WaitSingleObject at Windows platform , or
 *(2): boost signals and slots,thread in unix (like)...
 *(3): pevents ,eventbus in opensource c++ library...
 *							by:csh@icworkshop.com
 */
static bool _cmdWaitEvent(
	S_ATChannel *ch,
	S_ATCmdEvent event,
	uint32_t timeout)
{
	uint32_t ts = GetSystemTick();
	while (GetSystemTick() - ts < timeout)
	{
		ATSleep(1);
		if (_cmdGetLastEvent(ch) == event)
		{
			return _cmdRspLastErrorUpdate(ch);
		}
	}
	/* time out */
	_cmdSetLastError(ch, ATErrorTimeout);
	return false;
}

/* Send AT command & Read back response package */
static bool _cmdSendCommand(
	S_ATChannel *ch,
	E_ATCmdType cmd,
	int timeout)
{

	/* fill command package */
	_cmdSetOutPackageData(ch, cmd);
	/*reset*/
	_cmdResetLastEvent(ch);
	_cmdResetRXBuffer(ch);

	if (ch->m_config.m_streamOut)
	{
		/* Send frame */
		if (false == (ch->m_config.m_streamOut)(&ch->m_cmdOutput, timeout))
		{
			_cmdSetLastError(ch, ATErrorPort);
			return false;
		}
		// wait event
		return _cmdWaitEvent(ch, ATEventCmd, timeout);
	}
	_cmdSetLastError(ch, ATErrorNullValue);
	return false;
}

/*
 * @brief Send PowerWriter AT command & return E_ATCmdStatusOk
 * @pram 	ch: AT channel object
 *				cmd: command type
 *				timeout:	time out
 * @return  Returns true on success, false otherwise
 */
bool _powerwriter_at_send_command(S_ATChannel *ch, E_ATCmdType cmd, int timeout)
{
	if (_cmdSendCommand(ch, cmd, timeout))
	{
		return ch->m_cmdInput.m_payload.m_cmdType == ATCmdStatusOK;
	}
	return false;
}

/*
 * @brief Get PowerWriter information
 * @pram 	ch: AT channel object
 *				info: Out PowerWriter information
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_get_writer_info(
	S_ATChannel *ch,
	S_ATCmdRspWriterInfo *info)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(info, false)

	if (_cmdSendCommand(ch, ATCmdGetWriterInfo, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspWriterInfo)
		{
			*info = ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspWriterInfo;
			return true;
		}
	}
	return false;
}

/*
 * @brief Get PowerWriter configuration
 * @pram 	ch: AT channel object
 *				cfg: Out PowerWriter configuration
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_get_writer_config(
	S_ATChannel *ch,
	S_ATCmdRspWriterCfg *cfg)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(cfg, false)

	if (_cmdSendCommand(ch, ATCmdGetWriterCfg, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspWriterCfg)
		{
			*cfg = ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspWriterCfg;
			return true;
		}
	}
	return false;
}

/*
 * @brief Set PowerWriter configuration
 * @pram 	ch: AT channel object
 *				cfg: In PowerWriter configuration
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_set_writer_config(
	S_ATChannel *ch,
	const S_ATCmdRspWriterCfg *cfg)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(cfg, false)
	// Set property
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSetWriterCfg = *cfg;
	return _powerwriter_at_send_command(ch, ATCmdSetWriterCfg, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief Set PowerWriter AT baud rate
 * @pram 	ch: AT channel object
 *				cfg: In PowerWriter configuration
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_set_baudrate(
	S_ATChannel *ch,
	int baudrate)
{
	AT_CHECK_PARAM(ch, false)
	// Set property
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSetBaudRate.property.m_baudRate = baudrate;
	return _powerwriter_at_send_command(ch, ATCmdSetBaudRate, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief Init target connect
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_connect(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdConnectTarget, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief Get target connect status
 * @pram 	ch: AT channel object
 *				timeout:	time out
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_status(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdGetTargetStatus, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief Get target id
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_id(
	S_ATChannel *ch,
	S_ATCmdRspTargetChipID *rsp)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(rsp, false)
	if (_cmdSendCommand(ch, ATCmdGetTargetChipID, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspTargetChipID)
		{
			*rsp = ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetChipID;
			return true;
		}
	}
	return false;
}

/*
 * @brief Read target memory
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_read(
	S_ATChannel *ch,
	uint32_t addr,
	uint32_t size,
	S_ATCmdRspTargetMemory **memory)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(memory, false);
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdReadTargetMemory.m_address = addr;
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdReadTargetMemory.m_size = MIN(PW_PACKAGE_SIZE, size);
	if (_cmdSendCommand(ch, ATCmdReadTargetMemory, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspTargetMemory)
		{
			*memory = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetMemory;
			return true;
		}
	}
	*memory = NULL;
	return false;
}

/*
 * @brief erase target chip
 * @pram 	ch: AT channel object
 *				timeout: time out
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_target_erase(
	S_ATChannel *ch,
	int timeout_ms)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdEraseTarget, timeout_ms);
}

/*
 * @brief erase target memory sector
 * @pram 	ch: AT channel object
 *				addr: erase flash addr
 *				size:	erase length
 *				timeout: time out
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_target_erase_sector(
	S_ATChannel *ch,
	uint32_t addr,
	uint32_t size,
	int timeout_ms)
{
	AT_CHECK_PARAM(ch, false)
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdEraseTargetSectors.m_address = addr;
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdEraseTargetSectors.m_size = size;
	return _powerwriter_at_send_command(ch, ATCmdEraseTargetSectors, timeout_ms);
}

/*
 * @brief Write target memory
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_write_prepare(
	S_ATChannel *ch,
	uint32_t total)
{
	AT_CHECK_PARAM(ch, false)
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdWriteTargetMemoryPrepare.property.m_totalsize = total;
	return _powerwriter_at_send_command(ch, ATCmdWriteTargetMemoryPrepare, PW_AT_TIMEOUT_BASE);
}
bool powerwriter_at_target_write(
	S_ATChannel *ch,
	uint32_t addr,
	void *buffer,
	size_t buffersize)
{
	AT_CHECK_PARAM(ch, false)
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_size = (uint32_t)MIN(PW_PACKAGE_SIZE, buffersize);
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_address = addr;
	memcpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_buffer, buffer,
		   ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdWriteTargetMemory.m_size);

	return _powerwriter_at_send_command(ch, ATCmdWriteTargetMemory, PW_AT_TIMEOUT_WRITE);
}

/*
 * @brief Read target option byte
 * @pram 	ch: AT channel object
 *				pp_ob: out put option byte
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_target_read_ob(
	S_ATChannel *ch,
	S_ATCmdRspTargetOptionByte **pp_ob)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(pp_ob, false)
	if (_cmdSendCommand(ch, ATCmdReadTargetOptionByte, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspTargetOptionByte)
		{
			*pp_ob = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetOptionByte;
			return true;
		}
	}
	*pp_ob = NULL;
	return false;
}

/*
 * @brief write target vendor default option byte
 * @pram 	ch: AT channel object
 *				timeout: time out
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_target_write_vendor_ob(
	S_ATChannel *ch,
	int timeout_ms)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdWriteTargetVendorOptionByte, timeout_ms);
}

/*
 * @brief write target usr's option byte
 * @pram 	ch: AT channel object
 *				timeout: time out
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_target_write_user_ob(
	S_ATChannel *ch,
	int timeout_ms)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdWriteTargetUserOptionByte, timeout_ms);
}

/*
 * @brief Reset target chip
 * @pram 	ch: AT channel object
 *				type: reset type, refer to E_resetType
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_target_reset(
	S_ATChannel *ch,
	E_resetType type)
{
	AT_CHECK_PARAM(ch, false)
	// Set property
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdTargetReset.property.m_resetType = type;
	return _powerwriter_at_send_command(ch, ATCmdTargetReset, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief Get powerwriter project info
 * @pram 	ch: AT channel object
 *				pp_project: out put project info
 * @return  Returns true on success, false otherwise
 */

bool powerwriter_at_project_info(
	S_ATChannel *ch,
	S_ATCmdRspProjectInfo **pp_project)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(pp_project, false)
	if (_cmdSendCommand(ch, ATCmdGetProjectInfo, PW_AT_TIMEOUT_BASE))
	{
		if (ch->m_cmdInput.m_payload.m_cmdType == ATCmdRspProjectInfo)
		{
			*pp_project = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspProjectInfo;
			return true;
		}
	}
	*pp_project = NULL;
	return false;
}

/*
 * @brief disable powerwriter stored project
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_project_disable(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdDisableProject, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief load powerwriter project
 * @pram 	ch: AT channel object
 *        password: project password
 *				prj_data: project data
 *        prj_size: project size
 *        p_cb: progress call back
 * @return  Returns true on success, false otherwise
 */
bool _powerwriter_at_project_load_send(S_ATChannel *ch, uint8_t *data, uint32_t size, uint32_t offset)
{
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProjectSend.m_offset = offset;
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProjectSend.m_Size = size;
	memcpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProjectSend.m_data, data, size);
	return _powerwriter_at_send_command(ch, ATCmdLoadProjectSend, PW_AT_TIMEOUT_BASE);
}

bool powerwriter_at_project_load(
	S_ATChannel *ch,
	const char *prj_name,
	const char *password,
	const void *prj_data,
	size_t prj_size,
	ATProgress p_cb)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(password, false)
	AT_CHECK_PARAM(prj_data, false)
	/* start signal */
	if (strlen(password) >
		sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_password))
	{
		_cmdSetLastError(ch, ATErrorKey);
		return false;
	}
	// name
	memset(&ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_name, 0,
		sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_name));
	strncpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_name, prj_name,
		MIN(sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_name) - 1, strlen(prj_name)));

	// password
	memset(&ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_password, PW_AT_DEFAULT_PASSWORD,
		   sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_password));
	memcpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_password, password, strlen(password));
	// size
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_projectSize = (uint32_t)prj_size;
	// crc
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdLoadProject.m_projectCRC32 = GetCrc32(prj_data, prj_size);
	if (_powerwriter_at_send_command(ch, ATCmdLoadProject, PW_AT_TIMEOUT_BASE))
	{
		size_t packlength = 0;
		S_ATCmdStatusProgress progress;
		progress.m_total = (uint32_t)prj_size;
		progress.m_processed = 0;
		while (progress.m_processed < progress.m_total)
		{
			packlength = MIN(progress.m_total - progress.m_processed, PW_PACKAGE_SIZE);
			if (!_powerwriter_at_project_load_send(ch, (uint8_t *)prj_data + progress.m_processed, (uint32_t)packlength, progress.m_processed))
			{
				return false;
			}
			progress.m_processed += (uint32_t)packlength;
			if (p_cb)
			{
				p_cb(&progress);
			}
		}
		return true;
	}
	return false;
}
/*
 * @brief switch powerwriter offline project
 * @pram 	ch: AT channel object
 *        reload_type: reload type
 *        prj_name: project name
 *        password: project password
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_project_switch(
	S_ATChannel *ch,
	S_SwitchPrjReloadType reload_type,
	const char *prj_name,
	const char *password)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(password, false)
	/* start signal */
	if (strlen(password) >
		sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_password))
	{
		_cmdSetLastError(ch, ATErrorKey);
		return false;
	}
	// reload type
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_reloadType = reload_type;

	// name
	memset(&ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_name, 0,
		sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_name));
	strncpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_name, prj_name,
		MIN(sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_name) - 1, strlen(prj_name)));

	// password
	memset(&ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_password, PW_AT_DEFAULT_PASSWORD,
		   sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_password));
	memcpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdSwitchOfflineProject.m_password, password, strlen(password));
	
	return _powerwriter_at_send_command(ch, ATCmdSwitchOfflineProject, PW_AT_TIMEOUT_BASE *3);
}

/*
 * @brief start offline program
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_offline_start(
	S_ATChannel *ch)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdStartOffline, PW_AT_TIMEOUT_BASE);
}

/*
 * @brief start offline program with barcode
 * @pram 	ch: AT channel object
 *        value_type: barcode value type
 *        programming_type: programming type
 *        write_address: write address
 *        align_enable: whether to enable alignment
 *        align_to_bytes: alignment to bytes
 *        align_padding_value: alignment padding value	
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_offline_start_with_barcode(
	S_ATChannel *ch,
	const char *barcode_string,
	E_BarcodeValueType value_type,	
	E_BarcodeProgramType programming_type,
	uint32_t write_address,
	bool align_enable,
	uint16_t align_to_bytes,
	uint8_t align_padding_value)
{
	AT_CHECK_PARAM(ch, false)

	// barcode string
	if (barcode_string == NULL || barcode_string[0] == '\0')
	{
		_cmdSetLastError(ch, ATErrorNullValue);
		return false;
	}
	if (strlen(barcode_string) > sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_string) - 1)
	{
		_cmdSetLastError(ch, ATErrorSize);
		return false;
	}
	memset(&ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_string, 0,
		sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_string));
	strncpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_string, barcode_string,
		MIN(sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_string) - 1, strlen(barcode_string)));

	// barcode type
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_barcode_type = value_type;

	// padding
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_align_type.m_enable = align_enable;
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_align_type.m_align_to_bytes = align_to_bytes;
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_align_type.m_padding_byte = align_padding_value;	

	//programming type
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_program_type = programming_type;

	// write address
	ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdStartOfflineWithBarcode.m_write_address = write_address;

	return _powerwriter_at_send_command(ch, ATCmdStartOfflineWithBarcode, PW_AT_TIMEOUT_BASE * 3);
}

/*
 * @brief start offline program
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_offline_status(
	S_ATChannel *ch, S_ATCmdStatus *ps)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(ps, false)
	if (_cmdSendCommand(ch, ATCmdGetOfflineStatus, PW_AT_TIMEOUT_BASE))
	{
		switch (ch->m_cmdInput.m_payload.m_cmdType)
		{
		case ATCmdStatusOK:
			ps->m_statusType = ATStatusOk;
			break;
		case ATCmdStatusError:
			ps->m_statusType = ATStatusError;
			break;
		case ATCmdStatusProgress:
			ps->m_statusType = ATStatusProgress;
			ps->param.m_progress = ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdStatusProgress;
			break;
		default:
			ps->m_statusType = ATStatusUnknown;
			break;
		}
		return true;
	}
	return false;
}

/*
 * @brief powerwriter at broadcast
 * @pram 	ch: AT channel object
 *				bcdata:broadcast data
 *				bc_size:broadcast data size
 *				bc_dir:broadcast direction
 *				keepframe:Whether to keep the original AT frame
 *				wait_rsp:Whether to wait for a response
 *				wait_rsp_timeout:if (wait_rsp == true), set timeout for response
 * notice:
 * 				The maximum data length for a single broadcast is 256.
 *				If the maximum data length exceeds 256, you need to subcontract the broadcast
 *
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_broadcast(
	S_ATChannel *ch,
	const void *bcdata,
	size_t bc_size,
	S_ATCmdBroadcastDir bc_dir,
	bool keepframe,
	bool wait_rsp,
	S_ATCmdBroadcast *p_rsp,
	int wait_rsp_timeout)
{
	AT_CHECK_PARAM(ch, false)
	AT_CHECK_PARAM(bcdata, false)
	bc_size = MIN(bc_size, sizeof(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBroadcast.m_data));
	if (bc_size)
	{
		// set broadcast property
		ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBroadcast.m_keepATFrame = keepframe;
		ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBroadcast.m_dirType = bc_dir;
		ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBroadcast.m_size = (uint32_t)bc_size;
		memcpy(ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBroadcast.m_data, bcdata, bc_size);
		// set timeout
		int timeout = wait_rsp ? wait_rsp_timeout : 0;
		if (timeout < PW_AT_TIMEOUT_MIN)
		{
			timeout = PW_AT_TIMEOUT_MIN;
		}
		if (_cmdSendCommand(ch, ATCmdBroadcast, timeout))
		{
			switch (ch->m_cmdInput.m_payload.m_cmdType)
			{
			case ATCmdBroadcast:
				if (p_rsp)
				{
					*p_rsp = ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdBroadcast;
				}
				return true;
				break;
			case ATCmdStatusError: /* response is error, */
			default:
				return false;
			}
		}
		else
		{
			return wait_rsp ? false : true;
		}
	}
	_cmdSetLastError(ch, ATErrorSize);
	return false;
}
// easy broadcast for no response
bool powerwriter_at_easy_broadcast_no_rsp(
	S_ATChannel *ch,
	const void *bcdata,
	size_t bc_size,
	S_ATCmdBroadcastDir bc_dir)
{
	return powerwriter_at_broadcast(ch, bcdata, bc_size, bc_dir, false, false, NULL, 0);
}

/*
 * @brief run factory sram firmware
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_run_factory_sram_fw(
	S_ATChannel *ch, int timeout)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdFactoryRunSRAMFW, timeout);
}

/*
 * @brief run factory flash firmware
 * @pram 	ch: AT channel object
 * @return  Returns true on success, false otherwise
 */
bool powerwriter_at_run_factory_flash_fw(
	S_ATChannel *ch, int timeout)
{
	AT_CHECK_PARAM(ch, false)
	return _powerwriter_at_send_command(ch, ATCmdFactoryRunFlashFW, timeout);
}

/* ------------------------------------------------------------------------- */
/* I2C pass-through extension (ATCmdI2cTransfer = 501 / response 502)         */
/*                                                                           */
/* Extension command: available only with specific custom firmware for      */
/* specific custom chips. Not guaranteed on all devices.                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Store an optional I2C status output value.
 * @param[out] status Optional output pointer.
 * @param[in] value Status value to store.
 */
static void _i2cSetStatus(E_ATI2cStatus *status, E_ATI2cStatus value)
{
	if (status)
	{
		*status = value;
	}
}

/**
 * @brief Convert a wire status value to the public I2C status enum.
 * @param[in] value Raw uint32 status from the response payload.
 * @return The matching E_ATI2cStatus, or ATI2cStatusUnknown.
 */
static E_ATI2cStatus _i2cStatusFromWire(uint32_t value)
{
	if (value <= (uint32_t)ATI2cStatusTransportError)
	{
		return (E_ATI2cStatus)value;
	}
	return ATI2cStatusUnknown;
}

/**
 * @brief Map a device I2C status to the core last-error code.
 * @param[in] status I2C status.
 * @return Corresponding E_ATCmdError value.
 */
static E_ATCmdError _i2cStatusToError(E_ATI2cStatus status)
{
	switch (status)
	{
	case ATI2cStatusOk:
		return ATErrorNone;
	case ATI2cStatusInvalidParameter:
		return ATErrorI2cInvalidParameter;
	case ATI2cStatusAddressNack:
		return ATErrorI2cAddressNack;
	case ATI2cStatusAccessNack:
		return ATErrorI2cAccessNack;
	case ATI2cStatusDataNack:
		return ATErrorI2cDataNack;
	case ATI2cStatusTimeout:
		return ATErrorTimeout;
	case ATI2cStatusBusError:
		return ATErrorI2cBusError;
	case ATI2cStatusArbitrationLost:
		return ATErrorI2cArbitrationLost;
	case ATI2cStatusNotSupported:
		return ATErrorI2cNotSupported;
	case ATI2cStatusBusy:
		return ATErrorBusy;
	case ATI2cStatusTransportError:
		return ATErrorPacket;
	default:
		return ATErrorPacket;
	}
}

/**
 * @brief Map a transport failure (no valid I2C response) to an I2C status.
 *
 * @details The core last-error value is preserved so callers can distinguish
 * the underlying transport failure via powerwriter_at_last_error().
 *
 * @param[in] ch AT command channel.
 * @return I2C status describing the pre-response failure.
 */
static E_ATI2cStatus _i2cTransportStatus(S_ATChannel *ch)
{
	switch (ch->m_config.m_lastError)
	{
	case ATErrorTimeout:
		return ATI2cStatusTimeout;
	case ATErrorCmd:
	case ATErrorType:
	case ATErrorI2cNotSupported:
		return ATI2cStatusNotSupported;
	case ATErrorBusy:
		return ATI2cStatusBusy;
	default:
		return ATI2cStatusTransportError;
	}
}

/**
 * @brief Validate common I2C request fields before filling the frame.
 *
 * @param[in,out] ch AT command channel; its last error is updated on failure.
 * @param[in] flags Transfer flags.
 * @param[in] slave_address Unshifted 7-bit or 10-bit slave address.
 * @param[in] access_address Access-address prefix value.
 * @param[in] access_address_length Access-address prefix byte count.
 * @param[in] clock_khz Requested SCL frequency, or 0 for the default.
 * @param[in] timeout_ms Device bus timeout, or 0 for the default.
 * @param[in] read_transfer true for a read request, false for a write.
 * @param[out] status Optional I2C status output.
 * @return true when all fields are valid.
 */
static bool _i2cValidateRequest(
	S_ATChannel *ch,
	uint32_t flags,
	uint32_t slave_address,
	uint32_t access_address,
	uint32_t access_address_length,
	uint32_t clock_khz,
	uint32_t timeout_ms,
	bool read_transfer,
	E_ATI2cStatus *status)
{
	uint32_t allowed_flags = (uint32_t)ATI2cFlagTenBitAddress;
	if (read_transfer)
	{
		allowed_flags |= (uint32_t)ATI2cFlagRepeatedStart;
	}
	if ((flags & ~allowed_flags) != 0)
	{
		goto invalid;
	}
	if (flags & (uint32_t)ATI2cFlagTenBitAddress)
	{
		if (slave_address > 0x3FFu)
		{
			goto invalid;
		}
	}
	else if (slave_address > 0x7Fu)
	{
		goto invalid;
	}
	if (access_address_length > POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES)
	{
		goto invalid;
	}
	if (access_address_length > 0 && access_address_length < 4)
	{
		uint32_t maximum = (1u << (access_address_length * 8u)) - 1u;
		if (access_address > maximum)
		{
			goto invalid;
		}
	}
	if (clock_khz > POWERWRITER_AT_I2C_CLOCK_MAX_KHZ)
	{
		goto invalid;
	}
	if (timeout_ms > POWERWRITER_AT_I2C_TIMEOUT_MAX_MS)
	{
		goto invalid;
	}
	return true;

invalid:
	_cmdSetLastError(ch, ATErrorI2cInvalidParameter);
	_i2cSetStatus(status, ATI2cStatusInvalidParameter);
	return false;
}

/**
 * @brief Compute the host wait timeout for one I2C extension command.
 *
 * @details The device may wait up to its configured bus timeout before
 * replying, so the host adds PW_AT_TIMEOUT_BASE for framing and transport
 * overhead. Validated timeout_ms values and the default keep the sum far below
 * INT_MAX.
 *
 * @param[in] timeout_ms Requested device timeout, or 0 for the default.
 * @return Host response timeout in milliseconds.
 */
static int _i2cCommandWaitTimeout(uint32_t timeout_ms)
{
	uint32_t bus_timeout = timeout_ms ? timeout_ms : POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS;
	return (int)(PW_AT_TIMEOUT_BASE + bus_timeout);
}

/**
 * @brief Write bytes to an I2C slave through PowerWriter pass-through.
 * @param[in,out] ch AT command channel.
 * @param[in] flags E_ATI2cTransferFlag bit mask.
 * @param[in] slave_address Unshifted 7-bit or 10-bit slave address.
 * @param[in] access_address Access-address prefix value.
 * @param[in] access_address_length Access-address prefix byte count.
 * @param[in] write_data Write payload bytes.
 * @param[in] write_length Write payload length in bytes.
 * @param[in] clock_khz Requested SCL frequency, or 0 for the default.
 * @param[in] timeout_ms Device bus timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the I2C slave).
 * @param[out] status Optional I2C bus status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_i2c_write
 */
bool powerwriter_at_i2c_write(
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
	E_ATI2cStatus *status)
{
	S_ATCmdI2cTransfer *request;
	const S_ATCmdRspI2cTransfer *response;
	E_ATI2cStatus response_status;
	uint32_t requested_write_length;
	int wait_timeout;

	_i2cSetStatus(status, ATI2cStatusInvalidParameter);
	if (!ch)
	{
		return false;
	}
	if (write_length > (size_t)POWERWRITER_AT_I2C_PAGE_SIZE)
	{
		_cmdSetLastError(ch, ATErrorSize);
		return false;
	}
	if (write_length > 0 && !write_data)
	{
		_cmdSetLastError(ch, ATErrorNullValue);
		return false;
	}
	if (!_i2cValidateRequest(ch, flags, slave_address, access_address, access_address_length,
							 clock_khz, timeout_ms, false, status))
	{
		return false;
	}

	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdI2cTransfer;
	memset(request, 0, sizeof(*request));
	request->m_flags = flags;
	request->m_slaveAddress = slave_address;
	request->m_accessAddressLength = access_address_length;
	if (access_address_length > 0)
	{
		request->m_accessAddress = access_address;
	}
	requested_write_length = (uint32_t)write_length;
	request->m_writeLength = requested_write_length;
	request->m_readLength = 0;
	request->m_clockKhz = clock_khz;
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;
	if (write_length > 0)
	{
		memcpy(request->m_writeData, write_data, write_length);
	}

	wait_timeout = _i2cCommandWaitTimeout(timeout_ms);
	if (!_cmdSendCommand(ch, ATCmdI2cTransfer, wait_timeout))
	{
		_i2cSetStatus(status, _i2cTransportStatus(ch));
		return false;
	}
	if (ch->m_cmdInput.m_payload.m_cmdType != ATCmdRspI2cTransfer ||
		ch->m_cmdInput.m_payload.m_cmdSize != sizeof(S_ATCmdRspI2cTransfer))
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusTransportError);
		return false;
	}

	response = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspI2cTransfer;
	response_status = _i2cStatusFromWire(response->m_status);
	if (response_status == ATI2cStatusUnknown)
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusUnknown);
		return false;
	}
	if (response->m_writeLength > requested_write_length ||
		response->m_readLength != 0 ||
		(response_status == ATI2cStatusOk &&
		 response->m_writeLength != requested_write_length))
	{
		/* The response is inconsistent with the write request contract.
		 * The request fields are kept in locals because the encrypted
		 * outbound payload in ch->m_cmdOutput is no longer plaintext. */
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusTransportError);
		return false;
	}

	_i2cSetStatus(status, response_status);
	_cmdSetLastError(ch, _i2cStatusToError(response_status));
	return response_status == ATI2cStatusOk;
}

/**
 * @brief Read bytes from an I2C slave through PowerWriter pass-through.
 * @param[in,out] ch AT command channel.
 * @param[in] flags E_ATI2cTransferFlag bit mask.
 * @param[in] slave_address Unshifted 7-bit or 10-bit slave address.
 * @param[in] access_address Access-address prefix value.
 * @param[in] access_address_length Access-address prefix byte count.
 * @param[out] read_buffer Caller buffer receiving read bytes.
 * @param[in] read_buffer_size Size of read_buffer in bytes.
 * @param[in] requested_length Number of bytes to read.
 * @param[out] read_length Receives the actual number of bytes in read_buffer.
 * @param[in] clock_khz Requested SCL frequency, or 0 for the default.
 * @param[in] timeout_ms Device bus timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the I2C slave).
 * @param[out] status Optional I2C bus status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_i2c_read
 */
bool powerwriter_at_i2c_read(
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
	E_ATI2cStatus *status)
{
	S_ATCmdI2cTransfer *request;
	const S_ATCmdRspI2cTransfer *response;
	E_ATI2cStatus response_status;
	int wait_timeout;

	_i2cSetStatus(status, ATI2cStatusInvalidParameter);
	if (read_length)
	{
		*read_length = 0;
	}
	if (!ch)
	{
		return false;
	}
	if (!read_buffer || !read_length)
	{
		_cmdSetLastError(ch, ATErrorNullValue);
		return false;
	}
	if (requested_length == 0 ||
		requested_length > (uint32_t)POWERWRITER_AT_I2C_PAGE_SIZE)
	{
		_cmdSetLastError(ch, ATErrorI2cInvalidParameter);
		return false;
	}
	if (read_buffer_size < (size_t)requested_length)
	{
		_cmdSetLastError(ch, ATErrorSize);
		return false;
	}
	if (!_i2cValidateRequest(ch, flags, slave_address, access_address, access_address_length,
							 clock_khz, timeout_ms, true, status))
	{
		return false;
	}

	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdI2cTransfer;
	memset(request, 0, sizeof(*request));
	request->m_flags = flags;
	request->m_slaveAddress = slave_address;
	request->m_accessAddressLength = access_address_length;
	if (access_address_length > 0)
	{
		request->m_accessAddress = access_address;
	}
	request->m_writeLength = 0;
	request->m_readLength = requested_length;
	request->m_clockKhz = clock_khz;
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;

	wait_timeout = _i2cCommandWaitTimeout(timeout_ms);
	if (!_cmdSendCommand(ch, ATCmdI2cTransfer, wait_timeout))
	{
		_i2cSetStatus(status, _i2cTransportStatus(ch));
		return false;
	}
	if (ch->m_cmdInput.m_payload.m_cmdType != ATCmdRspI2cTransfer ||
		ch->m_cmdInput.m_payload.m_cmdSize != sizeof(S_ATCmdRspI2cTransfer))
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusTransportError);
		return false;
	}

	response = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspI2cTransfer;
	response_status = _i2cStatusFromWire(response->m_status);
	if (response_status == ATI2cStatusUnknown)
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusUnknown);
		return false;
	}
	if (response->m_writeLength != 0 ||
		response->m_readLength > requested_length ||
		(response_status == ATI2cStatusOk &&
		 response->m_readLength != requested_length))
	{
		/* The response is inconsistent with the read request contract.
		 * Use the validated local requested_length because the encrypted
		 * outbound payload in ch->m_cmdOutput is no longer plaintext. */
		_cmdSetLastError(ch, ATErrorPacket);
		_i2cSetStatus(status, ATI2cStatusTransportError);
		return false;
	}

	if (response->m_readLength > 0)
	{
		memcpy(read_buffer, response->m_readData, response->m_readLength);
	}
	*read_length = response->m_readLength;
	_i2cSetStatus(status, response_status);
	_cmdSetLastError(ch, _i2cStatusToError(response_status));
	return response_status == ATI2cStatusOk;
}

/**
 * @brief Get a short English description of an I2C status code.
 * @param[in] status I2C status code.
 * @return Constant NUL-terminated string; never NULL.
 */
const char *powerwriter_at_i2c_status_text(E_ATI2cStatus status)
{
	switch (status)
	{
	case ATI2cStatusOk:
		return "OK";
	case ATI2cStatusInvalidParameter:
		return "invalid parameter";
	case ATI2cStatusAddressNack:
		return "slave address not acknowledged (NACK)";
	case ATI2cStatusAccessNack:
		return "access address not acknowledged (NACK)";
	case ATI2cStatusDataNack:
		return "write data not acknowledged (NACK)";
	case ATI2cStatusTimeout:
		return "timeout";
	case ATI2cStatusBusError:
		return "bus error";
	case ATI2cStatusArbitrationLost:
		return "arbitration lost";
	case ATI2cStatusNotSupported:
		return "not supported";
	case ATI2cStatusBusy:
		return "busy";
	case ATI2cStatusTransportError:
		return "transport error";
	default:
		return "unknown status";
	}
}

/* ------------------------------------------------------------------------- */
/* Target checksum extension (ATCmdReadTargetChecksum = 503 / response 504)  */
/*                                                                           */
/* Extension command: available only with specific custom firmware for      */
/* specific custom chips. Not guaranteed on all devices.                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Store an optional target checksum status output value.
 * @param[out] status Optional output pointer.
 * @param[in] value Status value to store.
 */
static void _targetChecksumSetStatus(
	E_ATTargetChecksumStatus *status,
	E_ATTargetChecksumStatus value)
{
	if (status)
	{
		*status = value;
	}
}

/**
 * @brief Convert a wire status value to the public target checksum status enum.
 * @param[in] value Raw uint32 status from the response payload.
 * @return The matching E_ATTargetChecksumStatus, or ATTargetChecksumStatusUnknown.
 */
static E_ATTargetChecksumStatus _targetChecksumStatusFromWire(uint32_t value)
{
	if (value <= (uint32_t)ATTargetChecksumStatusTransportError)
	{
		return (E_ATTargetChecksumStatus)value;
	}
	return ATTargetChecksumStatusUnknown;
}

/**
 * @brief Map a device target checksum status to the core last-error code.
 * @param[in] status Target checksum status.
 * @return Corresponding E_ATCmdError value.
 */
static E_ATCmdError _targetChecksumStatusToError(E_ATTargetChecksumStatus status)
{
	switch (status)
	{
	case ATTargetChecksumStatusOk:
		return ATErrorNone;
	case ATTargetChecksumStatusInvalidParameter:
		return ATErrorTargetChecksumInvalidParameter;
	case ATTargetChecksumStatusTimeout:
		return ATErrorTimeout;
	case ATTargetChecksumStatusBusy:
		return ATErrorBusy;
	case ATTargetChecksumStatusNotSupported:
		return ATErrorTargetChecksumNotSupported;
	case ATTargetChecksumStatusFailed:
		return ATErrorTargetChecksumFailed;
	case ATTargetChecksumStatusTransportError:
		return ATErrorPacket;
	default:
		return ATErrorPacket;
	}
}

/**
 * @brief Map a transport failure (no valid target checksum response) to a status.
 *
 * @details The core last-error value is preserved so callers can distinguish
 * the underlying transport failure via powerwriter_at_last_error().
 *
 * @param[in] ch AT command channel.
 * @return Target checksum status describing the pre-response failure.
 */
static E_ATTargetChecksumStatus _targetChecksumTransportStatus(S_ATChannel *ch)
{
	switch (ch->m_config.m_lastError)
	{
	case ATErrorTimeout:
		return ATTargetChecksumStatusTimeout;
	case ATErrorCmd:
	case ATErrorType:
	case ATErrorTargetChecksumNotSupported:
		return ATTargetChecksumStatusNotSupported;
	case ATErrorBusy:
		return ATTargetChecksumStatusBusy;
	default:
		return ATTargetChecksumStatusTransportError;
	}
}

/**
 * @brief Compute the host wait timeout for one target checksum command.
 *
 * @details The device may wait up to its configured operation timeout before
 * replying, so the host adds PW_AT_TIMEOUT_BASE for framing and transport
 * overhead. Validated timeout_ms values and the default keep the sum far below
 * INT_MAX.
 *
 * @param[in] timeout_ms Requested device timeout, or 0 for the default.
 * @return Host response timeout in milliseconds.
 */
static int _targetChecksumCommandWaitTimeout(uint32_t timeout_ms)
{
	uint32_t operation_timeout = timeout_ms ? timeout_ms
											: POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS;
	return (int)(PW_AT_TIMEOUT_BASE + operation_timeout);
}

/**
 * @brief Read a 4-byte checksum value from the target chip.
 * @param[in,out] ch AT command channel.
 * @param[in] timeout_ms Device-side operation timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the target chip).
 * @param[out] checksum Receives the 4-byte checksum value on success.
 * @param[out] status Optional target checksum status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_target_read_checksum
 */
bool powerwriter_at_target_read_checksum(
	S_ATChannel *ch,
	uint32_t timeout_ms,
	uint32_t index,
	uint32_t *checksum,
	E_ATTargetChecksumStatus *status)
{
	S_ATCmdReadTargetChecksum *request;
	const S_ATCmdRspTargetChecksum *response;
	E_ATTargetChecksumStatus response_status;
	int wait_timeout;

	_targetChecksumSetStatus(status, ATTargetChecksumStatusInvalidParameter);
	if (checksum)
	{
		*checksum = 0;
	}
	if (!ch)
	{
		return false;
	}
	if (!checksum)
	{
		_cmdSetLastError(ch, ATErrorNullValue);
		return false;
	}
	if (timeout_ms > POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS)
	{
		_cmdSetLastError(ch, ATErrorTargetChecksumInvalidParameter);
		return false;
	}

	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdReadTargetChecksum;
	memset(request, 0, sizeof(*request));
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;

	wait_timeout = _targetChecksumCommandWaitTimeout(timeout_ms);
	if (!_cmdSendCommand(ch, ATCmdReadTargetChecksum, wait_timeout))
	{
		_targetChecksumSetStatus(status, _targetChecksumTransportStatus(ch));
		return false;
	}
	if (ch->m_cmdInput.m_payload.m_cmdType != ATCmdRspTargetChecksum ||
		ch->m_cmdInput.m_payload.m_cmdSize != sizeof(S_ATCmdRspTargetChecksum))
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_targetChecksumSetStatus(status, ATTargetChecksumStatusTransportError);
		return false;
	}

	response = &ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetChecksum;
	response_status = _targetChecksumStatusFromWire(response->m_status);
	if (response_status == ATTargetChecksumStatusUnknown)
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_targetChecksumSetStatus(status, ATTargetChecksumStatusUnknown);
		return false;
	}
	if (response_status == ATTargetChecksumStatusOk)
	{
		*checksum = response->m_checksum;
	}

	_targetChecksumSetStatus(status, response_status);
	_cmdSetLastError(ch, _targetChecksumStatusToError(response_status));
	return response_status == ATTargetChecksumStatusOk;
}

/**
 * @brief Get a short English description of a target checksum status code.
 * @param[in] status Target checksum status code.
 * @return Constant NUL-terminated string; never NULL.
 */
const char *powerwriter_at_target_checksum_status_text(
	E_ATTargetChecksumStatus status)
{
	switch (status)
	{
	case ATTargetChecksumStatusOk:
		return "OK";
	case ATTargetChecksumStatusInvalidParameter:
		return "invalid parameter";
	case ATTargetChecksumStatusTimeout:
		return "timeout";
	case ATTargetChecksumStatusBusy:
		return "busy";
	case ATTargetChecksumStatusNotSupported:
		return "not supported";
	case ATTargetChecksumStatusFailed:
		return "failed";
	case ATTargetChecksumStatusTransportError:
		return "transport error";
	default:
		return "unknown status";
	}
}

/* ------------------------------------------------------------------------- */
/* Target action extensions (505/506, 507/508, 509/510)                      */
/*                                                                           */
/* Extension commands: available only with specific custom firmware for      */
/* specific custom chips. Not guaranteed on all devices.                    */
/* ------------------------------------------------------------------------- */

/**
 * @brief Store an optional target action status output value.
 * @param[out] status Optional output pointer.
 * @param[in] value Status value to store.
 */
static void _targetActionSetStatus(
	E_ATTargetActionStatus *status,
	E_ATTargetActionStatus value)
{
	if (status)
	{
		*status = value;
	}
}

/**
 * @brief Convert a wire status value to the public target action status enum.
 * @param[in] value Raw uint32 status from the response payload.
 * @return The matching E_ATTargetActionStatus, or ATTargetActionStatusUnknown.
 */
static E_ATTargetActionStatus _targetActionStatusFromWire(uint32_t value)
{
	if (value <= (uint32_t)ATTargetActionStatusTransportError)
	{
		return (E_ATTargetActionStatus)value;
	}
	return ATTargetActionStatusUnknown;
}

/**
 * @brief Map a device target action status to the core last-error code.
 * @param[in] status Target action status.
 * @return Corresponding E_ATCmdError value.
 */
static E_ATCmdError _targetActionStatusToError(E_ATTargetActionStatus status)
{
	switch (status)
	{
	case ATTargetActionStatusOk:
		return ATErrorNone;
	case ATTargetActionStatusInvalidParameter:
		return ATErrorTargetActionInvalidParameter;
	case ATTargetActionStatusTimeout:
		return ATErrorTimeout;
	case ATTargetActionStatusBusy:
		return ATErrorBusy;
	case ATTargetActionStatusNotSupported:
		return ATErrorTargetActionNotSupported;
	case ATTargetActionStatusFailed:
		return ATErrorTargetActionFailed;
	case ATTargetActionStatusTransportError:
		return ATErrorPacket;
	default:
		return ATErrorPacket;
	}
}

/**
 * @brief Map a transport failure (no valid target action response) to a status.
 *
 * @details The core last-error value is preserved so callers can distinguish
 * the underlying transport failure via powerwriter_at_last_error().
 *
 * @param[in] ch AT command channel.
 * @return Target action status describing the pre-response failure.
 */
static E_ATTargetActionStatus _targetActionTransportStatus(S_ATChannel *ch)
{
	switch (ch->m_config.m_lastError)
	{
	case ATErrorTimeout:
		return ATTargetActionStatusTimeout;
	case ATErrorCmd:
	case ATErrorType:
	case ATErrorTargetActionNotSupported:
		return ATTargetActionStatusNotSupported;
	case ATErrorBusy:
		return ATTargetActionStatusBusy;
	default:
		return ATTargetActionStatusTransportError;
	}
}

/**
 * @brief Compute the host wait timeout for one target action command.
 *
 * @details The device may wait up to its configured operation timeout before
 * replying, so the host adds PW_AT_TIMEOUT_BASE for framing and transport
 * overhead. Validated timeout_ms values and the default keep the sum far below
 * INT_MAX.
 *
 * @param[in] timeout_ms Requested device timeout, or 0 for the default.
 * @return Host response timeout in milliseconds.
 */
static int _targetActionCommandWaitTimeout(uint32_t timeout_ms)
{
	uint32_t operation_timeout = timeout_ms ? timeout_ms
											: POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS;
	return (int)(PW_AT_TIMEOUT_BASE + operation_timeout);
}

/**
 * @brief Validate the common target action parameters before sending.
 *
 * @param[in,out] ch AT command channel.
 * @param[in] timeout_ms Device-side action timeout, or 0 for the default.
 * @param[out] status Optional target action status.
 * @return true when the channel and timeout are valid; false otherwise.
 */
static bool _targetActionValidate(
	S_ATChannel *ch,
	uint32_t timeout_ms,
	E_ATTargetActionStatus *status)
{
	_targetActionSetStatus(status, ATTargetActionStatusInvalidParameter);
	if (!ch)
	{
		return false;
	}
	if (timeout_ms > POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS)
	{
		_cmdSetLastError(ch, ATErrorTargetActionInvalidParameter);
		return false;
	}
	return true;
}

/**
 * @brief Send one target action request and map its fixed response payload.
 *
 * @param[in,out] ch AT command channel.
 * @param[in] request_command Request command type.
 * @param[in] response_command Expected response command type.
 * @param[in] response_size Expected response property size in bytes.
 * @param[in] wait_timeout Host response timeout in milliseconds.
 * @param[out] status Optional target action status.
 * @return true only when the device reports ATTargetActionStatusOk.
 */
static bool _targetActionSend(
	S_ATChannel *ch,
	E_ATCmdType request_command,
	E_ATCmdType response_command,
	size_t response_size,
	int wait_timeout,
	E_ATTargetActionStatus *status)
{
	E_ATTargetActionStatus response_status;
	uint32_t wire_status;

	if (!_cmdSendCommand(ch, request_command, wait_timeout))
	{
		_targetActionSetStatus(status, _targetActionTransportStatus(ch));
		return false;
	}
	if (ch->m_cmdInput.m_payload.m_cmdType != response_command ||
		ch->m_cmdInput.m_payload.m_cmdSize != response_size)
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_targetActionSetStatus(status, ATTargetActionStatusTransportError);
		return false;
	}
	switch (response_command)
	{
	case ATCmdRspTargetPowerOnReset:
		wire_status =
			ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetPowerOnReset.m_status;
		break;
	case ATCmdRspTargetEnterTestMode:
		wire_status =
			ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspTargetEnterTestMode.m_status;
		break;
	case ATCmdRspBusRecover:
		wire_status =
			ch->m_cmdInput.m_payload.m_cmdProperty.m_ATCmdRspBusRecover.m_status;
		break;
	default:
		wire_status = (uint32_t)ATTargetActionStatusUnknown;
		break;
	}
	response_status = _targetActionStatusFromWire(wire_status);
	if (response_status == ATTargetActionStatusUnknown)
	{
		_cmdSetLastError(ch, ATErrorPacket);
		_targetActionSetStatus(status, ATTargetActionStatusUnknown);
		return false;
	}
	_targetActionSetStatus(status, response_status);
	_cmdSetLastError(ch, _targetActionStatusToError(response_status));
	return response_status == ATTargetActionStatusOk;
}

/**
 * @brief Execute a board-level PowerOnReset action on the target.
 * @param[in,out] ch AT command channel.
 * @param[in] timeout_ms Device-side action timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the target chip).
 * @param[out] status Optional target action status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_target_power_on_reset
 */
bool powerwriter_at_target_power_on_reset(
	S_ATChannel *ch,
	uint32_t timeout_ms,
	uint32_t index,
	E_ATTargetActionStatus *status)
{
	S_ATCmdTargetPowerOnReset *request;

	if (!_targetActionValidate(ch, timeout_ms, status))
	{
		return false;
	}
	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdTargetPowerOnReset;
	memset(request, 0, sizeof(*request));
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;
	return _targetActionSend(ch, ATCmdTargetPowerOnReset, ATCmdRspTargetPowerOnReset,
							 sizeof(S_ATCmdRspTargetPowerOnReset),
							 _targetActionCommandWaitTimeout(timeout_ms), status);
}

/**
 * @brief Enter the target test mode through a board-level action.
 * @param[in,out] ch AT command channel.
 * @param[in] timeout_ms Device-side action timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the target chip).
 * @param[in] mode Device-defined test mode selector; 0 selects the default.
 * @param[out] status Optional target action status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_target_enter_test_mode
 */
bool powerwriter_at_target_enter_test_mode(
	S_ATChannel *ch,
	uint32_t timeout_ms,
	uint32_t index,
	uint32_t mode,
	E_ATTargetActionStatus *status)
{
	S_ATCmdTargetEnterTestMode *request;

	if (!_targetActionValidate(ch, timeout_ms, status))
	{
		return false;
	}
	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdTargetEnterTestMode;
	memset(request, 0, sizeof(*request));
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;
	request->m_mode = mode;
	return _targetActionSend(ch, ATCmdTargetEnterTestMode, ATCmdRspTargetEnterTestMode,
							 sizeof(S_ATCmdRspTargetEnterTestMode),
							 _targetActionCommandWaitTimeout(timeout_ms), status);
}

/**
 * @brief Recover the target bus (default I2C) through a board-level action.
 * @param[in,out] ch AT command channel.
 * @param[in] timeout_ms Device-side action timeout, or 0 for the default.
 * @param[in] index Device-side auxiliary index (not sent to the target chip).
 * @param[in] bus Device-defined bus selector; 0 selects the default I2C bus.
 * @param[in] scl_pulses SCL pulse count; 0 selects the default 9.
 * @param[out] status Optional target action status.
 * @return true on complete success; false otherwise.
 * @see powerwriter_at_bus_recover
 */
bool powerwriter_at_bus_recover(
	S_ATChannel *ch,
	uint32_t timeout_ms,
	uint32_t index,
	uint32_t bus,
	uint32_t scl_pulses,
	E_ATTargetActionStatus *status)
{
	S_ATCmdBusRecover *request;

	if (!_targetActionValidate(ch, timeout_ms, status))
	{
		return false;
	}
	if (scl_pulses > POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES)
	{
		_cmdSetLastError(ch, ATErrorTargetActionInvalidParameter);
		_targetActionSetStatus(status, ATTargetActionStatusInvalidParameter);
		return false;
	}
	request = &ch->m_cmdOutput.m_payload.m_cmdProperty.m_ATCmdBusRecover;
	memset(request, 0, sizeof(*request));
	request->m_timeoutMs = timeout_ms;
	request->m_index = index;
	request->m_bus = bus;
	request->m_sclPulses = scl_pulses;
	return _targetActionSend(ch, ATCmdBusRecover, ATCmdRspBusRecover,
							 sizeof(S_ATCmdRspBusRecover),
							 _targetActionCommandWaitTimeout(timeout_ms), status);
}

/**
 * @brief Get a short English description of a target action status code.
 * @param[in] status Target action status code.
 * @return Constant NUL-terminated string; never NULL.
 */
const char *powerwriter_at_target_action_status_text(
	E_ATTargetActionStatus status)
{
	switch (status)
	{
	case ATTargetActionStatusOk:
		return "OK";
	case ATTargetActionStatusInvalidParameter:
		return "invalid parameter";
	case ATTargetActionStatusTimeout:
		return "timeout";
	case ATTargetActionStatusBusy:
		return "busy";
	case ATTargetActionStatusNotSupported:
		return "not supported";
	case ATTargetActionStatusFailed:
		return "failed";
	case ATTargetActionStatusTransportError:
		return "transport error";
	default:
		return "unknown status";
	}
}
