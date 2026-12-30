/**
 * @file    powerwriter_at_port.c
 * @brief   Monotonic clock and sleep implementation for the AT core.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>

#include "3rd/crc/crc.h"

#if defined(_WIN32)

#  ifndef _WIN32_WINNT
#    define _WIN32_WINNT 0x0600 /* GetTickCount64 */
#  endif
#  define WIN32_LEAN_AND_MEAN
#  include <windows.h>

uint32_t GetSystemTick(void)
{
    return (uint32_t)GetTickCount64();
}

void ATSleep(uint32_t ms)
{
    Sleep(ms);
}

#else

#  include <time.h>
#  include <errno.h>

uint32_t GetSystemTick(void)
{
    struct timespec ts;
#if defined(CLOCK_MONOTONIC)
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0)
#else
    if (clock_gettime(CLOCK_REALTIME, &ts) != 0)
#endif
    {
        return 0;
    }
    return (uint32_t)((uint64_t)ts.tv_sec * 1000ULL +
                      (uint64_t)ts.tv_nsec / 1000000ULL);
}

void ATSleep(uint32_t ms)
{
    struct timespec ts;
    ts.tv_sec = (time_t)(ms / 1000U);
    ts.tv_nsec = (long)(ms % 1000U) * 1000000L;
    while (nanosleep(&ts, &ts) != 0 && errno == EINTR)
    {
        /* 被信号打断时继续剩余时间 */
    }
}

#endif

/** @brief Allocate dynamic memory for the AT core. */
void *PowerWriterATMemoryAllocate(size_t size)
{
    return malloc(size);
}

/** @brief Release dynamic memory allocated by PowerWriterATMemoryAllocate. */
void PowerWriterATMemoryFree(void *pointer)
{
    free(pointer);
}

uint32_t GetCrc32(const void *data, size_t size)
{
    return crc32(data, (int)size);
}
