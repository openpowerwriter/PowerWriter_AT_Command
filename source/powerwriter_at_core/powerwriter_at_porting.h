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
    /**
     * @brief Allocate dynamic memory for the AT core.
     *
     * @details Used for the dynamic offline project info blob and firmware
     * array. The default desktop implementations call malloc(); embedded
     * targets may map this to their own heap or pool. Must return NULL when
     * the requested size cannot be satisfied.
     *
     * @param[in] size Number of bytes to allocate; always greater than 0.
     * @return Pointer to the allocated memory, or NULL on failure.
     */
    void *PowerWriterATMemoryAllocate(size_t size);
    /**
     * @brief Release memory previously returned by PowerWriterATMemoryAllocate.
     *
     * @param[in] pointer Pointer to free; NULL is ignored.
     */
    void PowerWriterATMemoryFree(void *pointer);

#ifdef __cplusplus
}
#endif

#endif
