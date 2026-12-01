/**
 * @file    powerwriter_at_cert.c
 * @brief   AES128-CBC frame encryption wrapper for the AT protocol.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "powerwriter_at_cert.h"
#include "3rd/crc/crc.h"
#include "3rd/aes/aes.h"
/*
 * @brief   Decrypt PowerWriter At command frame data
 * @param
 * 			data	:The object data
 * 			size	:The object size
 * 			encrypt	:true for encrypt, otherwise for decrypt
 * @RetVal 	True indicates success
 */

bool powerwriter_at_encrypt(void *data, size_t size, bool encrypt)
{
#ifdef POWERWRITER_AT_ENCRYPT_ENABLE

#ifdef POWERWRITER_AT_ENCRYPT_HW_AES
#error "You must implement the hardware AES128-CBC on the current platform"
#else
    struct AES_ctx ctx;
    AES_init_ctx_iv(&ctx, m_at_encrypt_key, m_at_encrypt_iv_);
    if (encrypt)
    {
        AES_CBC_encrypt_buffer(&ctx, data, (uint32_t)size);
    }
    else
    {
        AES_CBC_decrypt_buffer(&ctx, data, (uint32_t)size);
    }
    return true;
#endif
#else
    return true;
#endif
}
