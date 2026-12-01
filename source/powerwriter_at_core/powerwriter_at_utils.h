/**
 * @file    powerwriter_at_utils.h
 * @brief   Utility helper declarations.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_at_utils_h
#define __powerwriter_at_utils_h

#include "powerwriter_at_config.h"

#ifdef __cplusplus
extern "C"
{
#endif
	/** @brief Round a size up to the next multiple of base. */
	size_t utils_round_up(size_t number, size_t base);
	/** @brief Print an object as hexadecimal bytes (debug helper). */
	void object_print(void *obj, size_t size, const char *objname);
#ifdef __cplusplus
}
#endif

#endif
