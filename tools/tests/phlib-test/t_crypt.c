/*
 * Copyright (c) 2026 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     Henglie 2026
 *
 */

#include "tests.h"
#include <phcrypt.h>

#define PH_CRYPT_TEST_ASSERT(Expression) \
    do \
    { \
        assert(Expression); \
        if (!(Expression)) \
            RtlRaiseStatus(STATUS_ASSERTION_FAILURE); \
    } while (0)

static const UCHAR TestGcmKey[16] =
{
    0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
    0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F
};

static const UCHAR TestGcmNonce[12] =
{
    0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x1B
};

static const UCHAR TestGcmAuthData[5] = { 'A', 'A', 'D', '-', '1' };
static const UCHAR TestGcmPlaintext[19] = "Hello, SymCryptGCM!";

static VOID Test_gcm_valid_tag_length(
    _In_ SIZE_T TagLength
    )
{
    NTSTATUS status;
    PH_SYMCRYPT_AUTH_STATE_HANDLE encState = NULL;
    PH_SYMCRYPT_AUTH_STATE_HANDLE decState = NULL;
    UCHAR ciphertext[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR decrypted[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR tag[16] = { 0 };
    UCHAR tamperedTag[16] = { 0 };
    const SIZE_T firstChunk = 7;

    status = PhSymCryptGcmInit(&encState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmAuthPart(encState, TestGcmAuthData, sizeof(TestGcmAuthData));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmEncryptPart(encState, TestGcmPlaintext, ciphertext, firstChunk);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmEncryptPart(
        encState,
        TestGcmPlaintext + firstChunk,
        ciphertext + firstChunk,
        sizeof(TestGcmPlaintext) - firstChunk
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmEncryptFinal(encState, tag, TagLength);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PhSymCryptDestroyAuthState(encState);

    // Decrypt and verify matching tag.
    status = PhSymCryptGcmInit(&decState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmAuthPart(decState, TestGcmAuthData, sizeof(TestGcmAuthData));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptPart(decState, ciphertext, decrypted, firstChunk);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptPart(
        decState,
        ciphertext + firstChunk,
        decrypted + firstChunk,
        sizeof(ciphertext) - firstChunk
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptFinal(decState, tag, TagLength);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(memcmp(decrypted, TestGcmPlaintext, sizeof(TestGcmPlaintext)) == 0);
    PhSymCryptDestroyAuthState(decState);

    // Verify tampered tag is rejected.
    memcpy(tamperedTag, tag, TagLength);
    tamperedTag[0] ^= 0xFF;
    memset(decrypted, 0, sizeof(decrypted));

    status = PhSymCryptGcmInit(&decState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmAuthPart(decState, TestGcmAuthData, sizeof(TestGcmAuthData));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptPart(decState, ciphertext, decrypted, sizeof(ciphertext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptFinal(decState, tamperedTag, TagLength);
    PH_CRYPT_TEST_ASSERT(status == STATUS_AUTH_TAG_MISMATCH);
    PhSymCryptDestroyAuthState(decState);
}

static VOID Test_gcm_invalid_tag_length(
    _In_ SIZE_T InvalidTagLength
    )
{
    NTSTATUS status;
    PH_SYMCRYPT_AUTH_STATE_HANDLE encState = NULL;
    PH_SYMCRYPT_AUTH_STATE_HANDLE decState = NULL;
    UCHAR ciphertext[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR decrypted[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR sentinelTag[32];
    UCHAR validTag[16] = { 0 };
    UCHAR retryTag[16] = { 0 };
    SIZE_T i;

    memset(sentinelTag, 0xAA, sizeof(sentinelTag));

    // Produce valid ciphertext and 16-byte tag first.
    status = PhSymCryptGcmInit(&encState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptPart(encState, TestGcmPlaintext, ciphertext, sizeof(TestGcmPlaintext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptFinal(encState, validTag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PhSymCryptDestroyAuthState(encState);
    encState = NULL;

    // EncryptFinal must reject out-of-range TagLength without touching the output buffer or state.
    status = PhSymCryptGcmInit(&encState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptPart(encState, TestGcmPlaintext, ciphertext, sizeof(TestGcmPlaintext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmEncryptFinal(encState, sentinelTag, InvalidTagLength);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);

    for (i = 0; i < sizeof(sentinelTag); i++)
        PH_CRYPT_TEST_ASSERT(sentinelTag[i] == 0xAA);

    // State remains usable for a valid finalization call.
    status = PhSymCryptGcmEncryptFinal(encState, retryTag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(memcmp(retryTag, validTag, 16) == 0);
    PhSymCryptDestroyAuthState(encState);

    // DecryptFinal must reject out-of-range TagLength without consuming the state.
    status = PhSymCryptGcmInit(&decState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptPart(decState, ciphertext, decrypted, sizeof(ciphertext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);

    status = PhSymCryptGcmDecryptFinal(decState, sentinelTag, InvalidTagLength);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);

    // State remains usable for a valid finalization call.
    status = PhSymCryptGcmDecryptFinal(decState, validTag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(memcmp(decrypted, TestGcmPlaintext, sizeof(TestGcmPlaintext)) == 0);
    PhSymCryptDestroyAuthState(decState);
}

static VOID Test_gcm_null_tag(
    VOID
    )
{
    NTSTATUS status;
    PH_SYMCRYPT_AUTH_STATE_HANDLE encState = NULL;
    PH_SYMCRYPT_AUTH_STATE_HANDLE decState = NULL;
    UCHAR ciphertext[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR decrypted[sizeof(TestGcmPlaintext)] = { 0 };

    status = PhSymCryptGcmInit(&encState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptPart(encState, TestGcmPlaintext, ciphertext, sizeof(TestGcmPlaintext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptFinal(encState, NULL, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);
    PhSymCryptDestroyAuthState(encState);

    status = PhSymCryptGcmInit(&decState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptPart(decState, ciphertext, decrypted, sizeof(ciphertext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptFinal(decState, NULL, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);
    PhSymCryptDestroyAuthState(decState);
}

static VOID Test_gcm_double_final(
    VOID
    )
{
    NTSTATUS status;
    PH_SYMCRYPT_AUTH_STATE_HANDLE encState = NULL;
    PH_SYMCRYPT_AUTH_STATE_HANDLE decState = NULL;
    UCHAR ciphertext[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR decrypted[sizeof(TestGcmPlaintext)] = { 0 };
    UCHAR tag[16] = { 0 };

    status = PhSymCryptGcmInit(&encState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptPart(encState, TestGcmPlaintext, ciphertext, sizeof(TestGcmPlaintext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptFinal(encState, tag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmEncryptFinal(encState, tag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);
    PhSymCryptDestroyAuthState(encState);

    status = PhSymCryptGcmInit(&decState, TestGcmKey, sizeof(TestGcmKey), TestGcmNonce, sizeof(TestGcmNonce));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptPart(decState, ciphertext, decrypted, sizeof(ciphertext));
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptFinal(decState, tag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptGcmDecryptFinal(decState, tag, 16);
    PH_CRYPT_TEST_ASSERT(status == STATUS_INVALID_PARAMETER);
    PhSymCryptDestroyAuthState(decState);
}

VOID Test_crypt(
    VOID
    )
{
    PhSymCryptInitialize();

    Test_gcm_valid_tag_length(12);
    Test_gcm_valid_tag_length(16);

    Test_gcm_invalid_tag_length(0);
    Test_gcm_invalid_tag_length(11);
    Test_gcm_invalid_tag_length(17);
    Test_gcm_invalid_tag_length((SIZE_T)-1);

    Test_gcm_null_tag();
    Test_gcm_double_final();
}
