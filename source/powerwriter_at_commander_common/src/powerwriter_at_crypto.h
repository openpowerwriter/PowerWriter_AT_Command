/**
 * @file    powerwriter_at_crypto.h
 * @brief   Runtime AES128-CBC key/IV interface.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#ifndef POWERWRITER_AT_CRYPTO_H
#define POWERWRITER_AT_CRYPTO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Set the AES128-CBC key and IV used by powerwriter_at_encrypt().
 * Passing NULL for both resets the compile-time defaults.
 */
void powerwriter_at_crypto_set_key_iv(const uint8_t *key, const uint8_t *iv);

#ifdef __cplusplus
}
#endif

#endif /* POWERWRITER_AT_CRYPTO_H */
