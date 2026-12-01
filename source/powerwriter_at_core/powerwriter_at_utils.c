/**
 * @file    powerwriter_at_utils.c
 * @brief   Utility helpers for the AT protocol.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "powerwriter_at_utils.h"
#include "powerwriter_at_log.h"

// round up
size_t utils_round_up(size_t number, size_t base)
{
	if (number % base)
	{
		return (number / base + 1) * base;
	}
	return number;
}

// print object
void object_print(void *obj, size_t size, const char *objname)
{
	powerwriter_at_log(LOGD, "$%s[%zu]:{", objname, size);
	uint8_t *p = (uint8_t *)obj;
	do
	{
		powerwriter_at_log(LOGN, "0x%02X,", *p++);
	} while (--size);
	powerwriter_at_log(LOGN, "}\r\n");
}