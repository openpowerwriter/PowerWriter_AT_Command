/**
 * @file    powerwriter_at_type.h
 * @brief   Frame, command and payload type definitions.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_at_type_h
#define __powerwriter_at_type_h

#include <stdint.h>
#include <stdbool.h>
#include "powerwriter_at_error.h"
#include "powerwriter_at_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

	// PowerWriter AT command type
	typedef enum E_ATCmdType
	{
		// Null command for reserved
		ATCmdNull = 0,

		// Query and configuration
		ATCmdGetWriterInfo = 1, // Get writer information
		ATCmdRspWriterInfo,		// Response writer information

		ATCmdGetWriterCfg, // Get writer configuration
		ATCmdRspWriterCfg, // Response writer configuration
		ATCmdSetWriterCfg, // Update writer configuration
		ATCmdSetBaudRate,  // Set AT hardware commander baudRate

		// Online mode target chip operation
		ATCmdConnectTarget = 100, // Connect target chip (manual operation)
		ATCmdGetTargetStatus,	  // Get target chip status

		ATCmdGetTargetChipID, // Get target chip id
		ATCmdRspTargetChipID, // Response target chip id

		ATCmdReadTargetMemory, // Read target memory
		ATCmdRspTargetMemory,  // Response target memory content

		ATCmdEraseTarget,		 // Erase target chip (full)
		ATCmdEraseTargetSectors, // Erase target sectors

		ATCmdWriteTargetMemoryPrepare, // Prepare to Write target memory, ( Note:
									   // Reports the total length of data that needs to be written)
									   // Double buffering to improve write speed

		ATCmdWriteTargetMemory, // Write target memory

		ATCmdReadTargetOptionByte,		  // Read target option byte
		ATCmdRspTargetOptionByte,		  // Response target option byte
		ATCmdWriteTargetVendorOptionByte, // Write vendor's default option byte to target
		ATCmdWriteTargetUserOptionByte,	  // Write user's option byte to target

		ATCmdTargetReset, // AT Reset target

		// Offline mode target chip operation
		ATCmdGetProjectInfo = 200, // Get project info from PowerWriter
		ATCmdRspProjectInfo,

		ATCmdLoadProject,	  // Load project to PowerWriter
		ATCmdLoadProjectSend, // Load project to PowerWriter send package
		ATCmdDisableProject,  // Delete project from PowerWriter (Mark as invalid)

		ATCmdStartOffline,	   // Start offline programming
		ATCmdGetOfflineStatus, // Get offline programming status

		ATCmdSwitchOfflineProject, // Switch offline project (host -> device request, wire id 207)
								   // Benchmark instruction
		// Device -> host blob response (wire id 207, shared numerically with the
		// ATCmdSwitchOfflineProject request; direction disambiguates them).
		ATCmdRspBlobObjectData = 207, // Response blob object data
		ATCmdStartOfflineWithBarcode = 208, // Start offline programming with barcode

		ATCmdFactoryRunSRAMFW = 300, // Load & run factory SRAM firmware
		ATCmdFactoryRunFlashFW,		 // Load & run factory Flash firmware

		// Other command fields
		ATCmdBroadcast = 400, // Broadcast data
							  //...
		ATCmdSleep = 500,	  // Sleep

		/**
		 * @brief Extension command area (501+).
		 * @details Extension commands provide chip/device-specific
		 * capabilities and are not guaranteed to be available on every
		 * PowerWriter device. I2C pass-through (501/502), target checksum
		 * reading (503/504) and target actions (505..510) are provided only by
		 * specific custom firmware for specific custom chips. Confirm support
		 * with technical support before relying on these commands.
		 */
		ATCmdI2cTransfer = 501,			/**< I2C pass-through transfer request (extension). */
		ATCmdRspI2cTransfer,			/**< I2C pass-through transfer response (extension). */
		ATCmdReadTargetChecksum = 503,	/**< Read target checksum request (extension). */
		ATCmdRspTargetChecksum,			/**< Read target checksum response (extension). */
		ATCmdTargetPowerOnReset = 505,	/**< Target PowerOnReset action request (extension). */
		ATCmdRspTargetPowerOnReset,		/**< Target PowerOnReset action response (extension). */
		ATCmdTargetEnterTestMode = 507, /**< Enter target test mode action request (extension). */
		ATCmdRspTargetEnterTestMode,	/**< Enter target test mode action response (extension). */
		ATCmdBusRecover = 509,			/**< Bus recovery action request (extension). */
		ATCmdRspBusRecover,				/**< Bus recovery action response (extension). */

		// State instruction
		ATCmdStatusOK = (PW_ENUM_MAX - 100), // Status Ok
		ATCmdStatusError,					 // Status error with error code
		ATCmdStatusProgress,				 // Status busy (progress)

		// Align to 4 bytes, compiler independent
		_ATCmdTypeMax = PW_ENUM_MAX
	} E_ATCmdType;

	/* command payload */
#pragma pack(push, 1)
	// No arguments command standard structure
	typedef struct S_ATCmdDefault
	{
		union powerwriter_at_type
		{
			uint32_t m_placeholder; // An placeholder for empty structure
			uint32_t m_baudRate;	// Set UART AT new baudRate;
			uint32_t m_errorCode;	// Status error code
			uint32_t m_totalsize;	// total size
			uint32_t m_resetType;	// Reset type
		} property;
	} S_ATCmdGetWriterInfo,
		S_ATCmdGetWriterCfg,
		S_ATCmdStatusOK,
		S_ATCmdStatusError,
		S_ATCmdConnectTarget,
		S_ATCmdGetTargetStatus,
		S_ATCmdSetBaudRate,
		S_ATCmdGetTargetChipID,
		S_ATCmdEraseTarget,
		S_ATCmdWriteTargetMemoryPrepare,
		S_ATCmdReadTargetOptionByte,
		S_ATCmdWriteTargetVendorOptionByte,
		S_ATCmdGetProjectInfo,
		S_ATCmdWriteTargetUserOptionByte,
		S_ATCmdDisableProject,
		S_ATCmdStartOffline,
		S_ATCmdGetOfflineStatus,
		S_ATCmdFactoryRunSRAMFW,
		S_ATCmdFactoryRunFlashFW,
		S_ATCmdTargetReset;

	/* start offline with barcode (data code )*/
	/* user defined barcode value type */
	typedef enum E_BarcodeValueType 
	{
		BarcodeStringLittle = 0,			/* string type (little endian) */
		BarcodeStringBig,					/* string type (big endian) */
		BarcodeBCD8421CompressedLittle,		/* 8421 BCD compressed type (little endian)  */
		BarcodeBCD8421CompressedBig,		/* 8421 BCD compressed type (big endian)  */
		BarcodeBCD8421UncompressedLittle,	/* 8421 BCD uncompressed type (little endian)  */
		BarcodeBCD8421UncompressedBig,		/* 8421 BCD uncompressed type (big endian)  */
		BarcodeDecimalLittle,				/* decimal type (little endian)  */
		BarcodeDecimalBig,					/* decimal type (big endian)  */
		BarcodeHexadecimalLittle,			/* hexadecimal type (little endian)  */
		BarcodeHexadecimalBig,				/* hexadecimal type (big endian)  */
		Barcode4charBig,					/* four byte char string */

		BarcodeMaxType = UINT32_MAX
	}E_BarcodeValueType;

	/* user defined barcode align type */
	typedef struct S_BarcodeAlignType
	{
		bool			m_enable;			/* Enable align */
		uint16_t		m_align_to_bytes;	/* 0~1 : keep origin size */
		uint8_t			m_padding_byte;		/* padding byte when not aligned */
	}S_BarcodeAlignType;

	/* user defined barcode program type */
	typedef enum E_BarcodeProgramType
	{
		BarcodeProgramOnly = 0,				/* programming barcode only */
		BarcodeProgramWithOffline,			/* program barcode data during offline programming */

		BarcodeProgramMaxType = UINT32_MAX
	}E_BarcodeProgramType;

	/* user defined barcode scanner data */
	typedef struct S_ATCmdStartOfflineWithBarcode
	{
		E_BarcodeValueType			m_barcode_type;		/* Barcode type */
		S_BarcodeAlignType			m_align_type;		/* align type */
		E_BarcodeProgramType		m_program_type;		/* program type */
		uint32_t					m_write_address;	/* write address */
		char						m_barcode_string[BARCODE_MAX_STRING_SIZE];	/* barcode string */	
	}S_ATCmdStartOfflineWithBarcode;

	// ATCmdStatusProgress
	typedef struct S_ATCmdStatusProgress
	{
		uint32_t m_total;	  // Total size
		uint32_t m_processed; // Processed size
	} S_ATCmdStatusProgress;

	// AT Cmd Status
	typedef enum E_ATStatus
	{
		ATStatusUnknown = -1,
		ATStatusOk = 0,
		ATStatusProgress,
		ATStatusError,
		_ATStatusMax = PW_ENUM_MAX
	} E_ATStatus;
	typedef struct S_ATCmdStatus
	{
		E_ATStatus m_statusType;
		union
		{
			S_ATCmdStatusProgress m_progress;
		} param;
	} S_ATCmdStatus;

	// ATCmdRspWriterInfo
	typedef struct S_ATCmdRspWriterInfo
	{
		uint8_t m_oem[PW_OEM_LENGTH]; // PowerWriter oem, such as PW200,PW300 etc...
		uint8_t m_sn[PW_SN_LENGTH];	  // PowerWriter sn, formatted as "XXX..."

		uint8_t m_hardwareVersion[PW_VERSION_LENGTH];	// PowerWriter hardware version, formatted as "x.xx.xx"
		uint8_t m_bootloaderVersion[PW_VERSION_LENGTH]; // PowerWriter bootloader(hal driver) version, formatted as "x.xx.xx"
		uint8_t m_interfaceVersion[PW_VERSION_LENGTH];	// PowerWriter interface(application) version, formatted as "x.xx.xx"
	} S_ATCmdRspWriterInfo;

	// ATCmdRspWriterCfg,
	// Target names
	typedef struct S_TargetName
	{
		uint8_t m_targetVendor[PW_TARGET_NAME_MAX]; // target chip vendor,such as 'nations' (notice: You can only view, but cannot change !!!)
		uint8_t m_targetSeries[PW_TARGET_NAME_MAX]; // target chip series,such as 'N32G020' (notice: You can only view, but cannot change !!!)
		uint8_t m_targetModel[PW_TARGET_NAME_MAX];	// target chip model,such as 'N32G020G5' (notice: You can only view, but cannot change !!!)
	} S_TargetName;

	// Base setting
	typedef struct S_BaseWriterCfg
	{
		uint8_t m_eraseType;	  // Erase type: 0(no erase),1(chip erase),2(sector erase)
		uint8_t m_outputVEXTType; // Output VDD: 0(1.8V),1(3.3V),2(5.0V),3(refer to external power supply)
		uint8_t m_clockType;	  // Clock: 0(20Mhz fast mode),1(10Mhz default),2(5Mhz),3(2Mhz),4(1Mhz), etc ...
		uint8_t m_buzzerEnable;	  // 0: disable 1: enable
		uint8_t m_obUpdateType;	  // 0: No operation before programming, no operation after programming
								  // 1: No operation is performed before programming, and user - defined OptionByte is written after flash programming
								  // 2: Restore default values is performed before programming, no operation after programming.
								  // 3: Restore default values is performed before programming, and user - defined OptionByte is written after flash programming

	} S_BaseWriterCfg;
	// Offline configure
	typedef struct S_OfflineWriterCfg
	{
		uint8_t m_limitOfNumberEnable;	  // 0 : disable 1: enable    (notice: You can only view, but cannot change !!!)
		uint32_t m_limitOfNumber;		  // Current remaining quantity (notice: You can only view, but cannot change !!!)
		uint8_t m_targetAutoEnable;		  // 0: disable 1:enable
		uint16_t m_targetAutoInDebounce;  // Target connected debounce time
		uint16_t m_targetAutoOutDebounce; // Target disconnected debounce time
	} S_OfflineWriterCfg;
	// Output Ctrl configure
	typedef struct S_OutputCtrlWriterCfg
	{
		uint8_t m_disablePowerAP;	 // 0 : disable 1:enable (Power off when programming is complete)
		uint8_t m_runAP;			 // 0 : disable 1:enable (Run when programming is complete)
		uint16_t m_powerOnDebounce;	 // Debounce the output power supply (ms)
		uint16_t m_powerOffDebounce; // Debounce the output power off (ms)
		uint8_t m_resetType;		 // 0 : Keep low
									 // 1 : Off, high resistance
									 // 2 : Reset output then to off
	} S_OutputCtrlWriterCfg;

	// Writer configure for current project
	typedef struct S_ATCmdWriterCfg
	{
		S_TargetName m_targetName;			   // Target names
		S_BaseWriterCfg m_baseCfg;			   // Base config
		S_OfflineWriterCfg m_offlineCfg;	   // Offline configure
		S_OutputCtrlWriterCfg m_outputCtrlCfg; // Output control configure
	} S_ATCmdRspWriterCfg, S_ATCmdSetWriterCfg;

	// Target chip id response
	typedef struct S_ATCmdRspTargetChipID
	{
		uint8_t m_CIDSize;					 // Target chip ID size
		uint8_t m_CIDData[PW_TARGET_ID_MAX]; // Target chip ID data
	} S_ATCmdRspTargetChipID;

	// Read target chip memory
	// Erase target chip
	typedef struct S_ATCmdReadTargetMemory
	{
		uint32_t m_address; // Target chip address, support such as SRAM、Flash、EEPROM、OTP etc...
		uint32_t m_size;	// Data size of a single read (Must be less than 256)
	} S_ATCmdReadTargetMemory,
		S_ATCmdEraseTargetSectors;

	// Response target chip memory
	// Write target chip memory
	typedef struct S_ATCmdTargetMemory
	{
		uint32_t m_address;				   // Current data address
		uint32_t m_size;				   // Current data size
		uint8_t m_buffer[PW_PACKAGE_SIZE]; // Current data buffer (fixed length)
	} S_ATCmdRspTargetMemory,
		S_ATCmdWriteTargetMemory;

	// Response target chip option byte
	typedef struct S_ATCmdRspTargetOptionByte
	{
		uint32_t m_OBsize;			 // Option byte size
		uint8_t m_OBData[PW_OB_MAX]; // Option byte data buffer
	} S_ATCmdRspTargetOptionByte;

	// Reset Target type
	typedef enum E_resetType
	{
		HWKeepLow,	   // Hardware keep low
		HWNoneReset,   // Hardware high resistance state
		HWReset,	   // Hardware reset
		HWCoreReset,   // Hardware & core reset
		CoreReset,	   // Soft Core Reset
		VectorReset,   // Soft Vector Reset
		POROnly,	   // Power On Reset
		PORAndRelease, // Power On Reset and release port

		_TARGET_RESET_ = PW_ENUM_MAX
	} E_resetType;

	/**
	 * @brief Information about one firmware imported into an offline project.
	 *
	 * @details This is the host-side decoded view returned by
	 * powerwriter_at_project_info(). On the wire (inside the project info blob)
	 * the fixed 24-byte header is followed immediately by
	 * `m_firmwareNameLength` bytes of `m_firmwareName`, including the trailing
	 * NUL byte. `m_firmwareName` points into channel-owned storage and remains
	 * valid until the next powerwriter_at_project_info() call on that channel.
	 */
	typedef struct S_ATCmdRspProjectFirmwareInfo
	{
		uint32_t	flashAddr;					/**< Flash address of the firmware in the target. */
		uint32_t	flashSize;					/**< Flash size of the firmware in the target. */
		uint32_t	m_origin_data_crc32;		/**< Original data CRC32 of the firmware. */
		uint64_t	m_origin_data_checksum;		/**< Original data checksum of the firmware. */
		uint32_t	m_firmwareNameLength;		/**< Length of m_firmwareName, including the trailing NUL. */
		char		* m_firmwareName;			/**< Firmware name (PWX1: UTF-8; other devices: multibyte encoding). */
	} S_ATCmdRspProjectFirmwareInfo;

	/**
	 * @brief Legacy offline project information response (ATCmdRspProjectInfo = 201).
	 *
	 * @details Fixed 9-byte payload returned by old firmware. New firmware
	 * returns S_ATCmdRspProjectInfoObject through ATCmdRspBlobObjectData chunks
	 * instead; the host API converts this legacy payload into the new object
	 * with the extended fields zeroed.
	 */
	typedef struct S_ATCmdRspProjectInfo
	{
		uint8_t  m_activate;	/**< 0: inactive, 1: active. */
		uint32_t m_projectSize;	/**< Offline project size. */
		uint32_t m_projectCrc32;/**< Offline project CRC32. */
	} S_ATCmdRspProjectInfo;

	/**
	 * @brief Decoded offline project information object.
	 *
	 * @details The host API fills this object from either the legacy 201
	 * response or the new 207 blob stream. For legacy firmware only
	 * `m_activate`, `m_projectSize` and `m_projectCrc32` are populated; all
	 * other scalar fields are zero and both pointers are NULL.
	 *
	 * On the wire the fixed 28-byte header (all multi-byte fields little-endian,
	 * packed) is followed by m_projectNameLength bytes of project name and then
	 * m_firmwares_count firmware entries; see the firmware device guide for the
	 * exact serialized layout. Firmware count, serialized object size and name
	 * lengths are dynamic (no fixed host-side limits); returned pointers
	 * reference dynamically allocated storage owned by the channel and remain
	 * valid until the next powerwriter_at_project_info() call or until
	 * powerwriter_at_deinit() is called on the same channel.
	 */
	typedef struct S_ATCmdRspProjectInfoObject
	{
		uint8_t		m_activate;					/**< 0: inactive, 1: active. */
		uint8_t		m_disableReadable;			/**< 0: project file cannot be read back; 1: can be read back (excluding password). */
		uint16_t	m_projectNameLength;		/**< Project name length in bytes, including the trailing NUL. */
		uint32_t	m_projectSize;				/**< Offline project size. */
		uint32_t	m_projectCrc32;				/**< Offline project CRC32. */
		uint32_t	m_option_byte_checksum;		/**< Project option byte checksum or CRC32. */
		uint32_t	m_firmwares_count;			/**< Number of imported firmware entries (0..N). */
		uint64_t	m_totalchecksum;			/**< Cumulative checksum of all firmwares. */
		char		* m_projectName;			/**< Project file name (PWX1: UTF-8; other devices: multibyte encoding); NUL-terminated, length includes NUL. */
		S_ATCmdRspProjectFirmwareInfo	* m_firmwares_info;	/**< Firmware entries, or NULL when m_firmwares_count is 0. */
	} S_ATCmdRspProjectInfoObject;

	/**
	 * @brief Chunked blob response payload (ATCmdRspBlobObjectData = 207).
	 *
	 * @details `totalSize` is the total serialized object size, `sendedSize` is
	 * the cumulative number of bytes sent including this chunk, `packSize` is
	 * the number of valid bytes in `packData` (1..PW_PACKAGE_SIZE), and
	 * `packData` carries the current chunk. Device firmware may send either
	 * `m_cmdSize = offsetof(S_ATCmdRspBlobObjectData, packData) + packSize` or
	 * the fixed `sizeof(S_ATCmdRspBlobObjectData)`; the host accepts both when
	 * `m_cmdSize >= 12 + packSize`.
	 */
	typedef struct S_ATCmdRspBlobObjectData
	{
		uint32_t			totalSize;			/**< Total serialized object size in bytes. */
		uint32_t			sendedSize;			/**< Cumulative bytes sent, including this chunk. */
		uint32_t			packSize;			/**< Valid bytes in packData, 1..PW_PACKAGE_SIZE. */
		uint8_t				packData[PW_PACKAGE_SIZE]; /**< Current chunk data. */
	} S_ATCmdRspBlobObjectData;

	CHECK_STRUCT_SIZE(S_ATCmdRspProjectInfo, 9);
	CHECK_STRUCT_SIZE(S_ATCmdRspBlobObjectData, 12 + PW_PACKAGE_SIZE);

	// Load offline project to PowerWriter
	typedef struct S_ATCmdLoadProject
	{
		uint8_t m_password[PW_PROJECT_PWD_SIZE]; // Project password
		uint32_t m_projectSize;					 // Project Size
		uint32_t m_projectCRC32;				 // Project crc32
		char m_name[PW_MAX_FILE_NAME];			 // Project name
	} S_ATCmdLoadProject;

	// Load offline project to PowerWriter send
	typedef struct S_ATCmdLoadProjectSend
	{
		uint32_t m_offset;				 // offset of project
		uint32_t m_Size;				 // current activated size
		uint8_t m_data[PW_PACKAGE_SIZE]; // data buffer
	} S_ATCmdLoadProjectSend;

	// Mode when switching projects
	typedef enum S_SwitchPrjReloadType
	{
		SWITCH_PROJECT_TYPE_RESUME = 0, /* Resume previous project progress */
		SWITCH_PROJECT_TYPE_RELOAD,		/* Reload project */

		SWITCH_PROJECT_TYPE_MAX = PW_ENUM_MAX
	} S_SwitchPrjReloadType;

	typedef struct S_ATCmdSwitchOfflineProject
	{
		S_SwitchPrjReloadType m_reloadType;		 // Reload type
		uint8_t m_password[PW_PROJECT_PWD_SIZE]; // Project password
		char m_name[PW_MAX_FILE_NAME];			 // Project name
	} S_ATCmdSwitchOfflineProject;

	// Broadcast
	typedef enum S_ATCmdBroadcastDir
	{
		DIR_CDC2UART, // Forwarding from USB to UART
		DIR_UART2CDC, // Forwarding from UART to USB

		_DIR_MAX_ = PW_ENUM_MAX
	} S_ATCmdBroadcastDir;

	typedef struct S_ATCmdBroadcast
	{
		uint8_t m_keepATFrame;			 // 0 : Forwarding valid data, 1: forwarding Full AT frame data
		S_ATCmdBroadcastDir m_dirType;	 // Direction
		uint32_t m_size;				 // Activate size
		uint8_t m_data[PW_PACKAGE_SIZE]; // data
	} S_ATCmdBroadcast;

	/**
	 * @brief Flags for S_ATCmdI2cTransfer::m_flags.
	 *
	 * @details The flags are bit values combined with a bitwise OR. Unknown
	 * flag bits are rejected by the host API and must be rejected by device
	 * firmware with ATI2cStatusInvalidParameter.
	 */
	typedef enum E_ATI2cTransferFlag
	{
		ATI2cFlagNone = 0,				   /**< No flags. */
		ATI2cFlagTenBitAddress = (1u << 0), /**< Slave address is a 10-bit address (0x000..0x3FF). */
		ATI2cFlagRepeatedStart = (1u << 1), /**< Read phase uses Repeated START instead of STOP + START. */
		_ATI2cFlagMax = PW_ENUM_MAX
	} E_ATI2cTransferFlag;

	/**
	 * @brief Bus/protocol status returned by the I2C pass-through extension.
	 *
	 * @details Values 0..10 are wire values carried in
	 * S_ATCmdRspI2cTransfer::m_status. ATI2cStatusTransportError and
	 * ATI2cStatusInvalidParameter are also used by the host API when the
	 * failure occurs before a valid device response is available.
	 */
	typedef enum E_ATI2cStatus
	{
		ATI2cStatusOk = 0,				 /**< Transfer completed successfully. */
		ATI2cStatusInvalidParameter = 1, /**< Request fields are out of range or inconsistent. */
		ATI2cStatusAddressNack = 2,		 /**< Slave did not acknowledge its address. */
		ATI2cStatusAccessNack = 3,	 /**< Slave did not acknowledge an access-address prefix byte. */
		ATI2cStatusDataNack = 4,		 /**< Slave did not acknowledge a write-data byte. */
		ATI2cStatusTimeout = 5,			 /**< Bus, clock-stretch or host response timeout. */
		ATI2cStatusBusError = 6,		 /**< Bus error (for example misplaced START/STOP). */
		ATI2cStatusArbitrationLost = 7,	 /**< Multi-master arbitration was lost. */
		ATI2cStatusNotSupported = 8,	 /**< I2C pass-through or requested mode/clock is unsupported. */
		ATI2cStatusBusy = 9,			 /**< I2C peripheral or device is busy. */
		ATI2cStatusTransportError = 10,	 /**< No valid AT response or malformed response. */
		ATI2cStatusUnknown = PW_ENUM_MAX /**< Unrecognized or unavailable status. */
	} E_ATI2cStatus;

	/**
	 * @brief Request payload for ATCmdI2cTransfer (501).
	 *
	 * @details Extension command: I2C pass-through is available only with
	 * specific custom firmware for specific custom chips. Confirm support with
	 * technical support before use; the command is not guaranteed to be
	 * available on every device.
	 *
	 * A transfer is executed as one I2C transaction:
	 * 1. START and the slave address with write direction.
	 * 2. `m_accessAddressLength` access-address prefix bytes (most significant byte
	 *    first), followed by `m_writeLength` data bytes from `m_writeData`.
	 * 3. If `m_readLength` is non-zero, either a Repeated START (when
	 *    ATI2cFlagRepeatedStart is set) or a STOP followed by a new START.
	 * 4. Slave address with read direction, then `m_readLength` read bytes.
	 * 5. STOP.
	 *
	 * Field semantics:
	 * - `m_slaveAddress` is the unsifted slave address: 7-bit 0x00..0x7F,
	 *   or 10-bit 0x000..0x3FF when ATI2cFlagTenBitAddress is set. Device
	 *   firmware adds the R/W bit and, for 10-bit addressing, uses the
	 *   standard two-byte 11110xx address sequence.
	 * - `m_accessAddress` is sent using its low `m_accessAddressLength` bytes,
	 *   most significant byte first. For example, length 2 with value
	 *   0x1234 sends 0x12 then 0x34. Length 0 sends no access-address prefix
	 *   and ignores `m_accessAddress`. The prefix is commonly a register,
	 *   command, or memory address and applies to both reads and writes.
	 * - `m_writeLength` is the number of bytes used from `m_writeData`
	 *   (0..POWERWRITER_AT_I2C_PAGE_SIZE). The frame payload is
	 *   `offsetof(S_ATCmdI2cTransfer, m_writeData) + m_writeLength` bytes;
	 *   unused bytes at the end of `m_writeData` are not transmitted.
	 * - `m_readLength` is the number of bytes to read
	 *   (0..POWERWRITER_AT_I2C_PAGE_SIZE). A write-only request sets it to 0.
	 * - `m_clockKhz` is the requested SCL frequency in kHz. 0 selects
	 *   POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ (100 kHz). The maximum accepted
	 *   value is POWERWRITER_AT_I2C_CLOCK_MAX_KHZ (3400 kHz).
	 * - `m_timeoutMs` is the device bus timeout in milliseconds. 0 selects
	 *   POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS (1000 ms). The maximum accepted
	 *   value is POWERWRITER_AT_I2C_TIMEOUT_MAX_MS (60000 ms).
	 * - `m_index` is a device-side auxiliary parameter. It is passed to the
	 *   PowerWriter firmware only and is never transmitted to the I2C slave.
	 *   A multi-channel ("one-to-many") programmer may use it as a channel
	 *   index; other devices may use it for their own auxiliary purpose.
	 *   The default value is POWERWRITER_AT_I2C_INDEX_DEFAULT (0). The full
	 *   32-bit unsigned range 0..0xFFFFFFFF is available for device-defined
	 *   semantics. Firmware that does not use the index must accept and
	 *   ignore it.
	 * - ATI2cFlagRepeatedStart applies only when both a write phase and a
	 *   read phase exist (for example an access-address write followed by a
	 *   read). It is ignored for a
	 *   direct read with no write phase and for a write-only transfer.
	 *
	 * All multi-byte integer fields use the native little-endian layout of
	 * the AT protocol.
	 */
	typedef struct S_ATCmdI2cTransfer
	{
		uint32_t m_flags;							  /**< E_ATI2cTransferFlag bit mask. */
		uint32_t m_slaveAddress;					  /**< Unshifted 7-bit or 10-bit slave address. */
		uint32_t m_accessAddressLength;				  /**< Access-address prefix byte count, 0..4. */
		uint32_t m_accessAddress;					  /**< Access-address prefix value, sent MSB first. */
		uint32_t m_writeLength;						  /**< Number of valid bytes in m_writeData, 0..256. */
		uint32_t m_readLength;						  /**< Number of bytes to read, 0..256. */
		uint32_t m_clockKhz;						  /**< Requested SCL frequency in kHz, 0 = default. */
		uint32_t m_timeoutMs;						  /**< Device bus timeout in ms, 0 = default. */
		uint32_t m_index;							  /**< Device-side auxiliary index (channel or device-defined), default 0. */
		uint8_t m_writeData[POWERWRITER_AT_I2C_PAGE_SIZE]; /**< Write-phase data bytes. */
	} S_ATCmdI2cTransfer;

	/**
	 * @brief Response payload for ATCmdRspI2cTransfer (502).
	 *
	 * @details Fixed-size payload of sizeof(S_ATCmdRspI2cTransfer) bytes.
	 * - `m_status` is an E_ATI2cStatus wire value.
	 * - `m_writeLength` is the number of request `m_writeData` bytes
	 *   acknowledged by the slave. Access-address prefix bytes are not counted.
	 *   It equals request `m_writeLength` when `m_status` is
	 *   ATI2cStatusOk; on failure it is the number of complete write-data
	 *   bytes acknowledged before the error.
	 * - `m_readLength` is the number of valid bytes in `m_readData`. It
	 *   equals request `m_readLength` when `m_status` is ATI2cStatusOk; on
	 *   failure it may contain fewer bytes (including 0). For a write
	 *   request it is always 0.
	 * - Bytes in `m_readData` at indexes >= `m_readLength` must be zero.
	 */
	typedef struct S_ATCmdRspI2cTransfer
	{
		uint32_t m_status;		 /**< E_ATI2cStatus wire value. */
		uint32_t m_writeLength;	 /**< Actual write-data bytes acknowledged. */
		uint32_t m_readLength;	 /**< Actual bytes valid in m_readData. */
		uint8_t m_readData[POWERWRITER_AT_I2C_PAGE_SIZE]; /**< Read data bytes. */
	} S_ATCmdRspI2cTransfer;

	CHECK_STRUCT_SIZE(S_ATCmdI2cTransfer, 36 + POWERWRITER_AT_I2C_PAGE_SIZE);
	CHECK_STRUCT_SIZE(S_ATCmdRspI2cTransfer, 12 + POWERWRITER_AT_I2C_PAGE_SIZE);

	/**
	 * @brief Operation status returned by the target checksum extension.
	 *
	 * @details Values 0..5 are wire values carried in
	 * S_ATCmdRspTargetChecksum::m_status. ATTargetChecksumStatusTransportError
	 * and ATTargetChecksumStatusInvalidParameter are also used by the host API
	 * for failures that happen before a valid device response is available.
	 * Device firmware must not return ATTargetChecksumStatusTransportError (6)
	 * or ATTargetChecksumStatusUnknown.
	 */
	typedef enum E_ATTargetChecksumStatus
	{
		ATTargetChecksumStatusOk = 0,				/**< Checksum read completed successfully. */
		ATTargetChecksumStatusInvalidParameter = 1,	/**< Request parameter is out of range or inconsistent. */
		ATTargetChecksumStatusTimeout = 2,			/**< Checksum operation timed out. */
		ATTargetChecksumStatusBusy = 3,				/**< Target/programmer resource is busy. */
		ATTargetChecksumStatusNotSupported = 4,		/**< Target checksum extension or requested mode is unsupported. */
		ATTargetChecksumStatusFailed = 5,			/**< Target checksum read or calculation failed. */
		ATTargetChecksumStatusTransportError = 6,	/**< No valid AT response or malformed response (host-side only). */
		ATTargetChecksumStatusUnknown = PW_ENUM_MAX /**< Unrecognized or unavailable status. */
	} E_ATTargetChecksumStatus;

	/**
	 * @brief Request payload for ATCmdReadTargetChecksum (503).
	 *
	 * @details Extension command: target checksum reading is available only
	 * with specific custom firmware for specific custom chips. Confirm support
	 * with technical support before use; the command is not guaranteed to be
	 * available on every device.
	 *
	 * The request has a fixed size of sizeof(S_ATCmdReadTargetChecksum) bytes
	 * (m_cmdSize = 8). All multi-byte integer fields use the native
	 * little-endian layout of the AT protocol.
	 */
	typedef struct S_ATCmdReadTargetChecksum
	{
		uint32_t m_timeoutMs; /**< Device-side operation timeout in ms; 0 selects the default 3000 ms; max 120000 ms. */
		uint32_t m_index;	  /**< Device-side auxiliary index (channel or device-defined), default 0. */
	} S_ATCmdReadTargetChecksum;

	/**
	 * @brief Response payload for ATCmdRspTargetChecksum (504).
	 *
	 * @details Fixed-size payload of sizeof(S_ATCmdRspTargetChecksum) bytes
	 * (m_cmdSize = 8).
	 * - `m_status` is an E_ATTargetChecksumStatus wire value (0..5; device
	 *   firmware must not return 6 or Unknown).
	 * - `m_checksum` is the 4-byte checksum value returned by the target /
	 *   programmer, carried as a little-endian uint32. It is valid only when
	 *   `m_status` is ATTargetChecksumStatusOk; device firmware must set it to
	 *   0 on every failure.
	 */
	typedef struct S_ATCmdRspTargetChecksum
	{
		uint32_t m_status;	 /**< E_ATTargetChecksumStatus wire value. */
		uint32_t m_checksum; /**< 4-byte checksum value (valid only when m_status is Ok). */
	} S_ATCmdRspTargetChecksum;

	CHECK_STRUCT_SIZE(S_ATCmdReadTargetChecksum, 8);
	CHECK_STRUCT_SIZE(S_ATCmdRspTargetChecksum, 8);

	/**
	 * @brief Operation status returned by the target action extensions.
	 *
	 * @details Values 0..5 are wire values carried in the response
	 * `m_status` field of ATCmdRspTargetPowerOnReset (506),
	 * ATCmdRspTargetEnterTestMode (508) and ATCmdRspBusRecover (510).
	 * ATTargetActionStatusTransportError and ATTargetActionStatusUnknown are
	 * used by the host API for failures that happen before a valid device
	 * response is available. Device firmware must not return
	 * ATTargetActionStatusTransportError (6) or ATTargetActionStatusUnknown.
	 */
	typedef enum E_ATTargetActionStatus
	{
		ATTargetActionStatusOk = 0,				   /**< Action completed successfully. */
		ATTargetActionStatusInvalidParameter = 1,  /**< Request parameter is out of range or inconsistent. */
		ATTargetActionStatusTimeout = 2,		   /**< Action timed out. */
		ATTargetActionStatusBusy = 3,			   /**< Target/programmer resource is busy. */
		ATTargetActionStatusNotSupported = 4,	   /**< Action command, mode or bus is unsupported. */
		ATTargetActionStatusFailed = 5,			   /**< Action execution failed. */
		ATTargetActionStatusTransportError = 6,	   /**< No valid AT response or malformed response (host-side only). */
		ATTargetActionStatusUnknown = PW_ENUM_MAX /**< Unrecognized or unavailable status. */
	} E_ATTargetActionStatus;

	/**
	 * @brief Request payload for ATCmdTargetPowerOnReset (505).
	 *
	 * @details Extension command: target action commands are available only
	 * with specific custom firmware for specific custom chips. Confirm support
	 * with technical support before use; the command is not guaranteed to be
	 * available on every device.
	 *
	 * The device executes one board-level PowerOnReset sequence using its
	 * board defaults (power off, discharge, power on, reset hold, reset release
	 * and settle). `m_timeoutMs` covers the complete sequence. The request has
	 * a fixed size of sizeof(S_ATCmdTargetPowerOnReset) bytes (m_cmdSize = 8).
	 * All multi-byte integer fields use the native little-endian layout of the
	 * AT protocol.
	 */
	typedef struct S_ATCmdTargetPowerOnReset
	{
		uint32_t m_timeoutMs; /**< Device-side action timeout in ms; 0 selects the default 3000 ms; max 120000 ms. */
		uint32_t m_index;	  /**< Device-side auxiliary index (channel or device-defined), default 0. */
	} S_ATCmdTargetPowerOnReset;

	/**
	 * @brief Response payload for ATCmdRspTargetPowerOnReset (506).
	 *
	 * @details Fixed-size payload of sizeof(S_ATCmdRspTargetPowerOnReset) bytes
	 * (m_cmdSize = 8).
	 * - `m_status` is an E_ATTargetActionStatus wire value (0..5; device
	 *   firmware must not return 6 or Unknown).
	 * - `m_reserved` is reserved for future use; device firmware must write 0
	 *   and the host ignores it.
	 */
	typedef struct S_ATCmdRspTargetPowerOnReset
	{
		uint32_t m_status;	 /**< E_ATTargetActionStatus wire value. */
		uint32_t m_reserved; /**< Reserved; firmware must write 0. */
	} S_ATCmdRspTargetPowerOnReset;

	/**
	 * @brief Request payload for ATCmdTargetEnterTestMode (507).
	 *
	 * @details Extension command: target action commands are available only
	 * with specific custom firmware for specific custom chips. Confirm support
	 * with technical support before use; the command is not guaranteed to be
	 * available on every device.
	 *
	 * The device enters the target test mode using its board defaults.
	 * `m_mode` selects a device-defined test mode; 0 selects the firmware
	 * default test mode (POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT). The request
	 * has a fixed size of sizeof(S_ATCmdTargetEnterTestMode) bytes
	 * (m_cmdSize = 12). All multi-byte integer fields use the native
	 * little-endian layout of the AT protocol.
	 */
	typedef struct S_ATCmdTargetEnterTestMode
	{
		uint32_t m_timeoutMs; /**< Device-side action timeout in ms; 0 selects the default 3000 ms; max 120000 ms. */
		uint32_t m_index;	  /**< Device-side auxiliary index (channel or device-defined), default 0. */
		uint32_t m_mode;	  /**< Device-defined test mode selector; 0 selects the firmware default. */
	} S_ATCmdTargetEnterTestMode;

	/**
	 * @brief Response payload for ATCmdRspTargetEnterTestMode (508).
	 *
	 * @details Fixed-size payload of sizeof(S_ATCmdRspTargetEnterTestMode) bytes
	 * (m_cmdSize = 8). Field semantics match S_ATCmdRspTargetPowerOnReset.
	 */
	typedef struct S_ATCmdRspTargetEnterTestMode
	{
		uint32_t m_status;	 /**< E_ATTargetActionStatus wire value. */
		uint32_t m_reserved; /**< Reserved; firmware must write 0. */
	} S_ATCmdRspTargetEnterTestMode;

	/**
	 * @brief Request payload for ATCmdBusRecover (509).
	 *
	 * @details Extension command: target action commands are available only
	 * with specific custom firmware for specific custom chips. Confirm support
	 * with technical support before use; the command is not guaranteed to be
	 * available on every device.
	 *
	 * The device recovers the selected bus using its board defaults. `m_bus`
	 * selects the bus; 0 selects I2C (POWERWRITER_AT_BUS_RECOVER_BUS_I2C) and
	 * other values are device-defined. `m_sclPulses` selects the number of SCL
	 * clock pulses; 0 selects the default 9
	 * (POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES) and the maximum accepted
	 * value is 255 (POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES). The request has
	 * a fixed size of sizeof(S_ATCmdBusRecover) bytes (m_cmdSize = 16). All
	 * multi-byte integer fields use the native little-endian layout of the AT
	 * protocol.
	 */
	typedef struct S_ATCmdBusRecover
	{
		uint32_t m_timeoutMs; /**< Device-side action timeout in ms; 0 selects the default 3000 ms; max 120000 ms. */
		uint32_t m_index;	  /**< Device-side auxiliary index (channel or device-defined), default 0. */
		uint32_t m_bus;		  /**< Device-defined bus selector; 0 selects the default I2C bus. */
		uint32_t m_sclPulses; /**< SCL pulse count; 0 selects the default 9; valid range 1..255. */
	} S_ATCmdBusRecover;

	/**
	 * @brief Response payload for ATCmdRspBusRecover (510).
	 *
	 * @details Fixed-size payload of sizeof(S_ATCmdRspBusRecover) bytes
	 * (m_cmdSize = 8). Field semantics match S_ATCmdRspTargetPowerOnReset.
	 */
	typedef struct S_ATCmdRspBusRecover
	{
		uint32_t m_status;	 /**< E_ATTargetActionStatus wire value. */
		uint32_t m_reserved; /**< Reserved; firmware must write 0. */
	} S_ATCmdRspBusRecover;

	CHECK_STRUCT_SIZE(S_ATCmdTargetPowerOnReset, 8);
	CHECK_STRUCT_SIZE(S_ATCmdRspTargetPowerOnReset, 8);
	CHECK_STRUCT_SIZE(S_ATCmdTargetEnterTestMode, 12);
	CHECK_STRUCT_SIZE(S_ATCmdRspTargetEnterTestMode, 8);
	CHECK_STRUCT_SIZE(S_ATCmdBusRecover, 16);
	CHECK_STRUCT_SIZE(S_ATCmdRspBusRecover, 8);

	typedef struct S_ChipMemoryCfg
	{
		uint32_t m_s_addr;
		uint32_t m_e_addr;
		char *m_name;
	} S_ChipMemoryCfg;

#pragma pack(pop)

	// PowerWriter AT command property (union)
	typedef union U_ATCmdProperty
	{
		S_ATCmdGetWriterInfo m_ATCmdGetWriterInfo;
		S_ATCmdRspWriterInfo m_ATCmdRspWriterInfo;

		S_ATCmdGetWriterCfg m_ATCmdGetWriterCfg;
		S_ATCmdRspWriterCfg m_ATCmdRspWriterCfg;
		S_ATCmdSetWriterCfg m_ATCmdSetWriterCfg;
		S_ATCmdSetBaudRate m_ATCmdSetBaudRate;

		S_ATCmdConnectTarget m_ATCmdConnectTarget;
		S_ATCmdGetTargetStatus m_ATCmdGetTargetStatus;
		S_ATCmdGetTargetChipID m_ATCmdGetTargetChipID;
		S_ATCmdRspTargetChipID m_ATCmdRspTargetChipID;
		S_ATCmdReadTargetMemory m_ATCmdReadTargetMemory;
		S_ATCmdRspTargetMemory m_ATCmdRspTargetMemory;
		S_ATCmdEraseTarget m_ATCmdEraseTarget;
		S_ATCmdEraseTargetSectors m_ATCmdEraseTargetSectors;
		S_ATCmdWriteTargetMemoryPrepare m_ATCmdWriteTargetMemoryPrepare;
		S_ATCmdWriteTargetMemory m_ATCmdWriteTargetMemory;
		S_ATCmdReadTargetOptionByte m_ATCmdReadTargetOptionByte;
		S_ATCmdRspTargetOptionByte m_ATCmdRspTargetOptionByte;
		S_ATCmdWriteTargetVendorOptionByte m_ATCmdWriteTargetVendorOptionByte;
		S_ATCmdWriteTargetUserOptionByte m_ATCmdWriteTargetUserOptionByte;
		S_ATCmdTargetReset m_ATCmdTargetReset;

		S_ATCmdGetProjectInfo m_ATCmdGetProjectInfo;
		S_ATCmdRspProjectInfo m_ATCmdRspProjectInfo;
		S_ATCmdRspBlobObjectData m_ATCmdRspBlobObjectData;
		S_ATCmdLoadProject m_ATCmdLoadProject;
		S_ATCmdLoadProjectSend m_ATCmdLoadProjectSend;
		S_ATCmdSwitchOfflineProject m_ATCmdSwitchOfflineProject;
		S_ATCmdDisableProject m_ATCmdDisableProject;
		S_ATCmdStartOffline m_ATCmdStartOffline;
		S_ATCmdGetOfflineStatus m_ATCmdGetOfflineStatus;
		S_ATCmdStartOfflineWithBarcode m_ATCmdStartOfflineWithBarcode;

		S_ATCmdFactoryRunSRAMFW m_ATCmdFactoryRunSRAMFW;
		S_ATCmdFactoryRunFlashFW m_ATCmdFactoryRunFlashFW;

		S_ATCmdBroadcast m_ATCmdBroadcast;

		S_ATCmdI2cTransfer m_ATCmdI2cTransfer;
		S_ATCmdRspI2cTransfer m_ATCmdRspI2cTransfer;
		S_ATCmdReadTargetChecksum m_ATCmdReadTargetChecksum;
		S_ATCmdRspTargetChecksum m_ATCmdRspTargetChecksum;
		S_ATCmdTargetPowerOnReset m_ATCmdTargetPowerOnReset;
		S_ATCmdRspTargetPowerOnReset m_ATCmdRspTargetPowerOnReset;
		S_ATCmdTargetEnterTestMode m_ATCmdTargetEnterTestMode;
		S_ATCmdRspTargetEnterTestMode m_ATCmdRspTargetEnterTestMode;
		S_ATCmdBusRecover m_ATCmdBusRecover;
		S_ATCmdRspBusRecover m_ATCmdRspBusRecover;

		S_ATCmdStatusOK m_ATCmdStatusOk;
		S_ATCmdStatusError m_ATCmdStatusError;
		S_ATCmdStatusProgress m_ATCmdStatusProgress;
	} U_ATCmdProperty;

	// PowerWriter AT command payload
	typedef struct S_ATCmdPayload
	{
		E_ATCmdType m_cmdType;							// Type
		uint32_t m_cmdSize;								// Size
		U_ATCmdProperty m_cmdProperty;					// Payload
		uint8_t _m_align[POWERWRITER_AT_PACKAGE_ALIGN]; // align for encrypt
	} S_ATCmdPayload;

	// PowerWriter AT Command Frame
	typedef struct S_ATCmdFrame
	{
		uint8_t m_frameHeader[PW_AT_FRAME_HDR_SIZE]; // Frame header
		uint32_t m_frameLength;						 // Frame length
		S_ATCmdPayload m_payload;					 // Frame payload
		uint32_t m_crc32;							 // Frame Crc32
	} S_ATCmdFrame;

	// PowerWriter AT command buffer
	typedef struct S_ATCmdBuffer
	{
		uint32_t m_index;											   // current buffer
		uint8_t m_buffer[sizeof(S_ATCmdFrame) * PW_AT_CACHE_CMDS_MIN]; // cache buffer
	} S_ATCmdBuffer;

	// PowerWriter AT command event
	typedef enum S_ATCmdEvent
	{
		ATEventNone = 0, /* No event */
		ATEventCmd,		 /* Command event */
		ATEventError,	 /* Error event */
		_MaxATEvent = PW_ENUM_MAX
	} S_ATCmdEvent;

	// PowerWriter AT command config
	typedef void (*ATCmdEventOut)(void *obj, S_ATCmdEvent event);
	typedef bool (*ATCmdStreamOut)(S_ATCmdFrame *pf, int timeout);
	typedef void (*ATProgress)(S_ATCmdStatusProgress *pp);

	typedef struct S_ATCmdConfig
	{
		bool m_encryptEnable;		/* encrypt ? */
		ATCmdStreamOut m_streamOut; /* Stream out */
		ATCmdEventOut m_eventOut;	/* Event out */
		/* Status */
		S_ATCmdEvent m_lastEvent; /* Last event */
		E_ATCmdError m_lastError; /* Last error */
								  /* multithreading */
								  // MACRO_THREAD_TYPE  m_thread_lock;    /* multithreading lock */
	} S_ATCmdConfig;

	// Complete configuration of a single AT command channel
	typedef struct S_ATChannel
	{
		/* Cache RX buffer */
		volatile S_ATCmdBuffer m_rxBuffer;

		/*PowerWriter AT command config */
		S_ATCmdConfig m_config;

		/* Stores the current input/output commands */
		S_ATCmdFrame m_cmdInput;  // AT command Input
		S_ATCmdFrame m_cmdOutput; // AT command Output

		/** @brief Decoded offline project info object (channel-owned).
		 *  @details The pointers returned by powerwriter_at_project_info()
		 *  reference the dynamically allocated blob and firmware array below;
		 *  they remain valid until the next call to that function or until
		 *  powerwriter_at_deinit() is called on this channel. */
		S_ATCmdRspProjectInfoObject m_projectInfoObject;
		/** @brief Dynamically allocated serialized project info blob. */
		uint8_t *m_projectInfoBlob;
		/** @brief Dynamically allocated decoded firmware array. */
		S_ATCmdRspProjectFirmwareInfo *m_projectInfoFirmwareInfo;
	} S_ATChannel;

#ifdef __cplusplus
}
#endif

#endif
