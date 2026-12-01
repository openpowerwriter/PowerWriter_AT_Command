/**
 * @file    powerwriter_at_cert.h
 * @brief   AES128-CBC encryption interface for the AT protocol.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef __powerwriter_at_encrypt_h
#define __powerwriter_at_encrypt_h
#include <stdbool.h>
#include "powerwriter_at_config.h"

#ifdef __cplusplus
extern "C"
{
#endif
    /** @brief Encrypt or decrypt an AT payload in place (AES128-CBC). */
    bool powerwriter_at_encrypt(void *object, size_t size, bool encrypt);
#ifdef __cplusplus
}
#endif

#endif
