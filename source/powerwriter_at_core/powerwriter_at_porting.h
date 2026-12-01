/**
 * @file    powerwriter_at_porting.h
 * @brief   Platform porting interface for the AT core.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef powerwriter_at_porting_h
#define powerwriter_at_porting_h

#include <stddef.h>
#include "powerwriter_at_config.h"

#ifdef __cplusplus
extern "C"
{
#endif

    /** @brief Get the monotonic system tick in milliseconds. */
    uint32_t GetSystemTick(void);
    /** @brief Sleep for the given number of milliseconds. */
    void ATSleep(uint32_t milliseconds);
    /** @brief Compute CRC32 for the given buffer. */
    uint32_t GetCrc32(const void *data, size_t size);

#ifdef __cplusplus
}
#endif

#endif
