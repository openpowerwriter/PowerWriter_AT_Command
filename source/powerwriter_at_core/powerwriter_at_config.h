/**
 * @file    powerwriter_at_config.h
 * @brief   Compile-time configuration for the AT core.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_at_CONFIG_h
#define __powerwriter_at_CONFIG_h

#include <stdint.h>
#include <string.h>

// The global control
#if !defined(POWERWRITER_AT_LOGGER_DISABLE)
#define POWERWRITER_AT_LOGGER_ENABLE /* Enable Logger       */
#endif
//#define POWERWRITER_AT_HW_CRC_ENABLE /* Use hardware CRC32  */
//#define POWERWRITER_AT_ENCRYPT_ENABLE /* Enable Data Encrypt */
#define POWERWRITER_AT_ASSERT_ENABLE /*Enable AT ASSERT */

// Const defined
#define POWERWRITER_AT_PACKAGE_ALIGN 16 /* package align size */

// AES128-CBC Config
#if defined(POWERWRITER_AT_ENCRYPT_ENABLE)
//#define POWERWRITER_AT_ENCRYPT_HW_AES     /* Use hardware AES */
// AES128Bit-CBC Encrypt Key & IV For PowerWriter AT Command
//AES128Bit-CBC Encrypt Key & IV For PowerWriter AT Command
//72C634F2CF2EF3D5F740DA5CEEBE4018
static  uint8_t m_at_encrypt_key[] = { 0x72, 0xc6, 0x34, 0xf2, 0xcf, 0x2e, 0xf3, 0xd5, 0xf7, 0x40, 0xda, 0x5c, 0xee, 0xbe, 0x40, 0x18 };
//4BFEB618B2F1F1C92C7E4C376DF0B28A
static  uint8_t m_at_encrypt_iv_[] = { 0x4b, 0xfe, 0xb6, 0x18, 0xb2, 0xf1, 0xf1, 0xc9, 0x2c, 0x7e, 0x4c, 0x37, 0x6d, 0xf0, 0xb2, 0x8a };
#endif

// PowerWriter open communication interface types
/* Do not try to change the following definitions !!!! */
#define PW_OEM_LENGTH 8                         // PowerWriter OEM length
#define PW_SN_LENGTH 32                         // PowerWriter SN length
#define PW_VERSION_LENGTH 8                     // PowerWriter version information length
#define PW_TARGET_NAME_MAX 16                   // PowerWriter target name max length
#define PW_TARGET_ID_MAX 16                     // Target chip ID MAX size
#define PW_PACKAGE_SIZE 256                     // Buffer size of block data
#define PW_OB_MAX 1024                          // Target chip option byte MAX size;
#define PW_MAX_FILE_NAME    255                 // PowerWriter max path size
#define PW_PROJECT_PWD_SIZE 16                  // PowerWriter project password max size
#define PW_ENUM_MAX INT32_MAX                   // PowerWriter default enum max value
#define PW_AT_CACHE_CMDS_MIN 1                  // The number of instructions allowed to be cached ( >= 1)
#define PW_AT_FRAME_HDR_SIZE 4                  // PowerWriter AT command frame header size
#define PW_AT_FRAME_HDR_STR "PWAT"              // PowerWriter AT command frame header string
#define PW_AT_DEFAULT_BAUDRATE 9600             // PowerWriter AT command default baud rate
#define PW_AT_TIMEOUT_BASE 5000                 // PowerWriter AT command timeout general

// Barcode string buffer size, including the terminating NUL.
// 2332 = 2331 data bytes (QR Code version 40, byte mode, ECC level M) + NUL.
#define BARCODE_MAX_STRING_SIZE		(2332)
// Target flash write can take much longer on OTP devices.
// Use a longer timeout for ATCmdWriteTargetMemory.
#define PW_AT_TIMEOUT_WRITE 20000
#define PW_AT_TIMEOUT_MIN 100                   // PowerWriter AT command timeout min

/* ------------------------------------------------------------------------- */
/* I2C pass-through extension constants                                      */
/*                                                                           */
/* ATCmdI2cTransfer/ATCmdRspI2cTransfer are extension commands for specific  */
/* custom firmware and specific custom chips. These limits and defaults are  */
/* part of the host-device wire contract.                                    */
/* ------------------------------------------------------------------------- */
/** @brief Maximum I2C write-data or read-data bytes per transfer. */
#define POWERWRITER_AT_I2C_PAGE_SIZE 256
/** @brief Maximum access-address prefix length in bytes. */
#define POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES 4
/** @brief Access-address prefix value used when a request omits it. */
#define POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS 0u
/** @brief Access-address prefix byte count used when a request omits it. */
#define POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH 1u
/** @brief Standard I2C maximum SCL clock in kHz (Hs-mode, 3.4 MHz). */
#define POWERWRITER_AT_I2C_CLOCK_MAX_KHZ 3400
/** @brief SCL clock in kHz used when the request clock is 0. */
#define POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ 100
/** @brief Maximum accepted device bus timeout in milliseconds. */
#define POWERWRITER_AT_I2C_TIMEOUT_MAX_MS 60000
/** @brief Device bus timeout in milliseconds used when the request timeout is 0. */
#define POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS 1000
/** @brief Device-side auxiliary index used when no index is specified. */
#define POWERWRITER_AT_I2C_INDEX_DEFAULT 0u

/* ------------------------------------------------------------------------- */
/* Target checksum extension constants                                       */
/*                                                                           */
/* ATCmdReadTargetChecksum/ATCmdRspTargetChecksum are extension commands for */
/* specific custom firmware and specific custom chips. These limits and     */
/* defaults are part of the host-device wire contract.                       */
/* ------------------------------------------------------------------------- */
/** @brief Size of the target checksum value in bytes. */
#define POWERWRITER_AT_TARGET_CHECKSUM_VALUE_BYTES 4u
/** @brief Target checksum timeout in milliseconds used when request timeout is 0. */
#define POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS 3000u
/** @brief Maximum accepted target checksum timeout in milliseconds. */
#define POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS 120000u
/** @brief Device-side auxiliary index used when no index is specified. */
#define POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT 0u

/* ------------------------------------------------------------------------- */
/* Target action extension constants                                         */
/*                                                                           */
/* ATCmdTargetPowerOnReset/ATCmdRspTargetPowerOnReset (505/506),             */
/* ATCmdTargetEnterTestMode/ATCmdRspTargetEnterTestMode (507/508) and        */
/* ATCmdBusRecover/ATCmdRspBusRecover (509/510) are extension commands for   */
/* specific custom firmware and specific custom chips. These limits and     */
/* defaults are part of the host-device wire contract.                       */
/* ------------------------------------------------------------------------- */
/** @brief Target action timeout in milliseconds used when request timeout is 0. */
#define POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS 3000u
/** @brief Maximum accepted target action timeout in milliseconds. */
#define POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS 120000u
/** @brief Device-side auxiliary index used when no index is specified. */
#define POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT 0u
/** @brief Maximum accepted device-side auxiliary index. */
#define POWERWRITER_AT_TARGET_ACTION_INDEX_MAX 0xFFFFFFFFu
/** @brief Test mode selector value meaning the firmware default test mode. */
#define POWERWRITER_AT_TARGET_TEST_MODE_DEFAULT 0u
/** @brief Bus selector value meaning the default I2C bus. */
#define POWERWRITER_AT_BUS_RECOVER_BUS_I2C 0u
/** @brief Number of SCL pulses used when the request selects the default. */
#define POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES 9u
/** @brief Maximum accepted SCL pulse count for a bus-recover request. */
#define POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES 255u

/* ------------------------------------------------------------------------- */
/* Offline project information object                                        */
/*                                                                           */
/* ATCmdGetProjectInfo (200) returns either the legacy ATCmdRspProjectInfo   */
/* (201) or a stream of ATCmdRspBlobObjectData (207) chunks carrying a       */
/* serialized S_ATCmdRspProjectInfoObject. The object layout is dynamic:     */
/* neither the firmware count nor the serialized object size is artificially */
/* capped by the host; memory is allocated from the porting layer according  */
/* to totalSize and firmware count, and allocation failure is reported.      */
/* ------------------------------------------------------------------------- */
/** @brief Default wait timeout in milliseconds for one project info request. */
#define POWERWRITER_AT_PROJECT_INFO_DEFAULT_TIMEOUT_MS 15000u
/** @brief Serialized fixed part of S_ATCmdRspProjectInfoObject. */
#define POWERWRITER_AT_PROJECT_INFO_OBJECT_HEADER_SIZE 28u
/** @brief Serialized fixed part of S_ATCmdRspProjectFirmwareInfo. */
#define POWERWRITER_AT_PROJECT_FIRMWARE_HEADER_SIZE 24u

#define PW_AT_DEFAULT_PASSWORD 0x00             // Default powerwriter project key
/* multi threading */
#ifndef __arm__
//#include <thread>
//#include <mutex>
#define MACRO_THREAD_TYPE                       // std::mutex   m_thread_lock;
#define MACRO_THREAD_LOCK(ch)                   // std::lock_guard<std::mutex> m_thread_mutex(ch->m_ATConfig.m_thread_lock);
#define MACRO_THREAD_EXIT
#else
#define MACRO_THREAD_TYPE                       /* Threads locked to your operating system!  */
#define MACRO_THREAD_LOCK(ch)                   /* Threads locked to your operating system! */
#define MACRO_THREAD_EXIT                       /* Threads locked to your operating system! */
#endif                                          // ! __arm__

/* Macro utils */
#ifdef POWERWRITER_AT_ASSERT_ENABLE
#define AT_CHECK_PARAM(CH, RET) \
    if (NULL == CH)             \
    {                           \
        return RET;             \
    }
#else
#define AT_CHECK_PARAM(CH, RET)
#endif

#define AT_CHECK_PARAM_VOID(CH) AT_CHECK_PARAM(CH, )

#define ZERO(obj) memset(&obj, 0, sizeof(obj))
#define ZERO_PTR(p_obj) memset(p_obj, 0, sizeof(*p_obj))

#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#ifndef ARRAYSIZE
#define ARRAY_SIZE(T) (sizeof(T) / sizeof(T[0]))
#endif

/* check struct overflow */
/*
 * Compile-time check that sizeof(type) does not exceed limit.
 *
 * The typedef trick (negative array size) is used instead of _Static_assert
 * because it also works on C99 toolchains and in MSVC C mode.  Two details
 * matter:
 *   - __LINE__ must be expanded by the outer macro; ## blocks expansion, so
 *     it is passed as an argument to the inner macro.
 *   - limit must be non-negative: comparing size_t against a negative value
 *     promotes it to SIZE_MAX and would silently pass. The (long) cast
 *     rejects negative limits at compile time.
 *
 * Only the total size is checked; field offsets need their own assertions.
 */
#define POWERWRITER_STRUCT_SIZE_CHECK_IMPL(type, limit, line) \
	typedef char __powerwriter_size_check_##line              \
			[2 * (sizeof(type) <= (limit) && (long)(limit) >= 0) - 1]

 /* One extra indirection so that __LINE__ is expanded before ## pastes it. */
#define POWERWRITER_STRUCT_SIZE_CHECK(type, limit, line) \
	POWERWRITER_STRUCT_SIZE_CHECK_IMPL(type, limit, line)

#define CHECK_STRUCT_SIZE(type, limit) \
	POWERWRITER_STRUCT_SIZE_CHECK(type, limit, __LINE__)

#endif
