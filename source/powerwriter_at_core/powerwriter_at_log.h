/**
 * @file    powerwriter_at_log.h
 * @brief   Logging macros for the AT core.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __POWERWRITER_AT_LOG_h
#define __POWERWRITER_AT_LOG_h

#include <stdio.h>
#include "powerwriter_at_config.h"

#ifdef POWERWRITER_AT_LOGGER_ENABLE

// Log type
typedef enum E_POWERWRITER_AT_LOG_TYPE
{
	LOGN,
	LOGI,
	LOGD,
	LOGW,
	LOGE,
	__LOG_TYPE_MAX
} E_POWERWRITER_AT_LOG_TYPE;

// log type
static const char *S_POWERWRITER_AT_LOG_PREFIX[__LOG_TYPE_MAX] = {
	"",
	"[Info ]:",
	"[Debug]:",
	"[Warn ]:",
	"[Error]:"};

/* exports api */
// print log
#define powerwriter_at_log(type, format, ...) printf("%s" format, S_POWERWRITER_AT_LOG_PREFIX[type], ##__VA_ARGS__)
#else
#define powerwriter_at_log(type, format, ...)
#endif

#endif
