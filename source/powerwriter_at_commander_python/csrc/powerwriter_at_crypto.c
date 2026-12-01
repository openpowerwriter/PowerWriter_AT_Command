/**
 * @file    powerwriter_at_crypto.c
 * @brief   Runtime AES128-CBC key/IV wrapper for the bridge.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "powerwriter_at_crypto.h"
#include "powerwriter_at_cert.h"
#include "3rd/aes/aes.h"

#include <string.h>

#ifdef POWERWRITER_AT_ENCRYPT_ENABLE

static uint8_t g_key[AES_KEYLEN];
static uint8_t g_iv[AES_BLOCKLEN];
static bool g_ready = false;

static void powerwriter_at_crypto_ensure_defaults(void)
{
    if (!g_ready)
    {
        memcpy(g_key, m_at_encrypt_key, AES_KEYLEN);
        memcpy(g_iv, m_at_encrypt_iv_, AES_BLOCKLEN);
        g_ready = true;
    }
}

void powerwriter_at_crypto_set_key_iv(const uint8_t *key, const uint8_t *iv)
{
    if (!key && !iv)
    {
        g_ready = false;
        return;
    }
    if (!key || !iv)
    {
        return;
    }
    memcpy(g_key, key, AES_KEYLEN);
    memcpy(g_iv, iv, AES_BLOCKLEN);
    g_ready = true;
}

bool powerwriter_at_encrypt(void *data, size_t size, bool encrypt)
{
    struct AES_ctx ctx;

    powerwriter_at_crypto_ensure_defaults();
    AES_init_ctx_iv(&ctx, g_key, g_iv);
    if (encrypt)
    {
        AES_CBC_encrypt_buffer(&ctx, (uint8_t *)data, (uint32_t)size);
    }
    else
    {
        AES_CBC_decrypt_buffer(&ctx, (uint8_t *)data, (uint32_t)size);
    }
    return true;
}

#else

void powerwriter_at_crypto_set_key_iv(const uint8_t *key, const uint8_t *iv)
{
    (void)key;
    (void)iv;
}

bool powerwriter_at_encrypt(void *data, size_t size, bool encrypt)
{
    (void)data;
    (void)size;
    (void)encrypt;
    return true;
}

#endif /* POWERWRITER_AT_ENCRYPT_ENABLE */
