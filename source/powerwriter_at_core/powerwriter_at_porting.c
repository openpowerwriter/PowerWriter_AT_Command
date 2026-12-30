/**
 * @file    powerwriter_at_porting.c
 * @brief   Platform porting layer: system tick, sleep and CRC32.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "powerwriter_at_porting.h"
#include "3rd/crc/crc.h"
#include <stdlib.h>

#ifdef __arm__
#include <stdio.h>
#include "stm32f1xx_hal.h"
#else
#include <time.h>
#endif

// Sleep
#ifdef WIN32
#include <windows.h>
#elif defined(__GNUC__)
#include <unistd.h>
#endif

/*
 Get System ticks
 */
uint32_t GetSystemTick()
{
#ifdef __arm__ /* arm compiler */
	return HAL_GetTick();
#else /* other compiler in client */
	return (int)clock();
#endif
}

/*
 Sleep
*/
void ATSleep(uint32_t ms)
{
#ifdef WIN32
	Sleep(ms);
#elif defined(__GNUC__)
	usleep(ms);
#else
	uint32_t ts = GetSystemTick();
	while (GetSystemTick() - ts < ms)
		;
#endif
	// add a sleep interface to your platform or operating system ...
	//...
}

/* log enable ?*/
#ifdef POWERWRITER_AT_LOGGER_ENABLE
#ifdef __arm__

extern UART_HandleTypeDef huart1;
extern "C"
{
	int fputc(int ch, FILE *f)
	{
		HAL_UART_Transmit(&huart1, (uint8_t *)&ch, 1, 10);
		return (ch);
	}
}
#endif
#endif

/** @brief Allocate dynamic memory for the AT core (default libc allocator). */
void *PowerWriterATMemoryAllocate(size_t size)
{
	return malloc(size);
}

/** @brief Release dynamic memory allocated by PowerWriterATMemoryAllocate. */
void PowerWriterATMemoryFree(void *pointer)
{
	free(pointer);
}

/* crc */
uint32_t GetCrc32(const void *data, size_t size)
{
#ifdef POWERWRITER_AT_HW_CRC_ENABLE
	/*
		CRC Setting Reference
		Polynomial 				: 0x04C11DB7
		Initial/Final remainder	: 0xffffffff
		Input/Output reverse	: yes
	*/
#error "You must implement the hardware AES128-CBC on the current platform"
#else
	return crc32(data, (int)size);
#endif
}
