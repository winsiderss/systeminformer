/*
 * Copyright (c) 2026 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     Henglie    2026
 *
 */

#include "tests.h"
#include <phcrypt.h>
#include <bcrypt.h>
#include <stdio.h>
#include <stdlib.h>

static VOID PhpTestCryptFail(
    _In_ PCSTR Expression,
    _In_ ULONG Line
    )
{
    fprintf(stderr, "t_crypt assertion failed at line %lu: %s\n", Line, Expression);
    assert(FALSE);
    abort();
}

#define PH_CRYPT_TEST_ASSERT(Expression) \
    do \
    { \
        if (!(Expression)) \
        { \
            PhpTestCryptFail(#Expression, __LINE__); \
        } \
    } while (0)

static VOID Test_hmac_supported(
    VOID
    )
{
    static const BYTE key[20] =
    {
        0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
        0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b, 0x0b,
        0x0b, 0x0b, 0x0b, 0x0b
    };
    static const CHAR data[] = "Hi There";
    static const BYTE expectedSha256[PH_SYMCRYPT_HMAC_SHA256_RESULT_SIZE] =
    {
        0xb0, 0x34, 0x4c, 0x61, 0xd8, 0xdb, 0x38, 0x53,
        0x5c, 0xa8, 0xaf, 0xce, 0xaf, 0x0b, 0xf1, 0x2b,
        0x88, 0x1d, 0xc2, 0x00, 0xc9, 0x83, 0x3d, 0xa7,
        0x26, 0xe9, 0x37, 0x6c, 0x2e, 0x32, 0xcf, 0xf7
    };
    static const BYTE expectedSha512[PH_SYMCRYPT_HMAC_SHA512_RESULT_SIZE] =
    {
        0x87, 0xaa, 0x7c, 0xde, 0xa5, 0xef, 0x61, 0x9d,
        0x4f, 0xf0, 0xb4, 0x24, 0x1a, 0x1d, 0x6c, 0xb0,
        0x23, 0x79, 0xf4, 0xe2, 0xce, 0x4e, 0xc2, 0x78,
        0x7a, 0xd0, 0xb3, 0x05, 0x45, 0xe1, 0x7c, 0xde,
        0xda, 0xa8, 0x33, 0xb7, 0xd6, 0xb8, 0xa7, 0x02,
        0x03, 0x8b, 0x27, 0x4e, 0xae, 0xa3, 0xf4, 0xe4,
        0xbe, 0x9d, 0x91, 0x4e, 0xeb, 0x61, 0xf1, 0x70,
        0x2e, 0x69, 0x6c, 0x20, 0x3a, 0x12, 0x68, 0x54
    };
    static const BYTE expectedSha3_224[PH_SYMCRYPT_SHA3_224_RESULT_SIZE] =
    {
        0x3b, 0x16, 0x54, 0x6b, 0xbc, 0x7b, 0xe2, 0x70,
        0x6a, 0x03, 0x1d, 0xca, 0xfd, 0x56, 0x37, 0x3d,
        0x98, 0x84, 0x36, 0x76, 0x41, 0xd8, 0xc5, 0x9a,
        0xf3, 0xc8, 0x60, 0xf7
    };
    static const BYTE expectedSha3_256[PH_SYMCRYPT_SHA3_256_RESULT_SIZE] =
    {
        0xba, 0x85, 0x19, 0x23, 0x10, 0xdf, 0xfa, 0x96,
        0xe2, 0xa3, 0xa4, 0x0e, 0x69, 0x77, 0x43, 0x51,
        0x14, 0x0b, 0xb7, 0x18, 0x5e, 0x12, 0x02, 0xcd,
        0xcc, 0x91, 0x75, 0x89, 0xf9, 0x5e, 0x16, 0xbb
    };

    BYTE digest[64];
    SIZE_T bytesWritten;
    NTSTATUS status;

    bytesWritten = 0;
    memset(digest, 0, sizeof(digest));
    status = PhSymCryptHmac(
        L"SHA256",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        sizeof(expectedSha256),
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(bytesWritten == sizeof(expectedSha256));
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedSha256, sizeof(expectedSha256)) == 0);

    bytesWritten = 0;
    memset(digest, 0, sizeof(digest));
    status = PhSymCryptHmac(
        L"SHA512",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        sizeof(expectedSha512),
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(bytesWritten == sizeof(expectedSha512));
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedSha512, sizeof(expectedSha512)) == 0);

    // SHA3-224 has the 144-byte maximum input block supported by SymCrypt's generic HMAC.
    bytesWritten = 0;
    memset(digest, 0, sizeof(digest));
    status = PhSymCryptHmac(
        L"SHA3-224",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        sizeof(expectedSha3_224),
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(bytesWritten == sizeof(expectedSha3_224));
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedSha3_224, sizeof(expectedSha3_224)) == 0);

    bytesWritten = 0;
    memset(digest, 0, sizeof(digest));
    status = PhSymCryptHmac(
        L"SHA3-256",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        sizeof(expectedSha3_256),
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(bytesWritten == sizeof(expectedSha3_256));
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedSha3_256, sizeof(expectedSha3_256)) == 0);

    // Buffer-too-small check on a supported algorithm remains intact.
    bytesWritten = 0x1234;
    status = PhSymCryptHmac(
        L"SHA256",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        sizeof(expectedSha256) - 1,
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_BUFFER_TOO_SMALL);
    PH_CRYPT_TEST_ASSERT(bytesWritten == 0x1234);
}

static VOID Test_hmac_reject_xof(
    VOID
    )
{
    static const BYTE key[16] = { 1, 2, 3, 4 };
    static const CHAR data[] = "abc";
    BYTE digest[64];
    SIZE_T bytesWritten;
    NTSTATUS status;

    bytesWritten = 0xdeadbeef;
    memset(digest, 0xaa, sizeof(digest));
    status = PhSymCryptHmac(
        L"SHAKE128",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE,
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_NOT_SUPPORTED);
    PH_CRYPT_TEST_ASSERT(bytesWritten == 0xdeadbeef);

    // Even with a smaller output buffer, unsupported algorithms must return STATUS_NOT_SUPPORTED.
    bytesWritten = 0xdeadbeef;
    status = PhSymCryptHmac(
        L"SHAKE128",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        0,
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_NOT_SUPPORTED);
    PH_CRYPT_TEST_ASSERT(bytesWritten == 0xdeadbeef);

    bytesWritten = 0xdeadbeef;
    status = PhSymCryptHmac(
        L"SHAKE256",
        key,
        sizeof(key),
        data,
        sizeof(data) - 1,
        digest,
        PH_SYMCRYPT_SHAKE256_DEFAULT_RESULT_SIZE,
        &bytesWritten
        );
    PH_CRYPT_TEST_ASSERT(status == STATUS_NOT_SUPPORTED);
    PH_CRYPT_TEST_ASSERT(bytesWritten == 0xdeadbeef);
}

static VOID Test_shake128_hash(
    VOID
    )
{
    static const CHAR data[] = "abc";
    static const BYTE expectedShake128[PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE] =
    {
        0x58, 0x81, 0x09, 0x2d, 0xd8, 0x18, 0xbf, 0x5c,
        0xf8, 0xa3, 0xdd, 0xb7, 0x93, 0xfb, 0xcb, 0xa7,
        0x40, 0x97, 0xd5, 0xc5, 0x26, 0xa6, 0xd3, 0x5f,
        0x97, 0xb8, 0x33, 0x51, 0x94, 0x0f, 0x2c, 0xc8
    };
    BYTE digest[PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE];
    PH_SYMCRYPT_HASH_ALGORITHM algorithm;
    PH_SYMCRYPT_HASH_CONTEXT context;
    ULONG hashSize;
    ULONG propValue;
    ULONG propLen;
    NTSTATUS status;

    memset(digest, 0, sizeof(digest));
    PhSymCryptShake128(data, sizeof(data) - 1, digest, sizeof(digest));
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedShake128, sizeof(expectedShake128)) == 0);

    algorithm = 0;
    hashSize = 0;
    status = PhSymCryptHashAlgorithmIdToAlgorithm(L"SHAKE128", &algorithm, &hashSize);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(algorithm == PH_SYMCRYPT_SHAKE128_ALGORITHM);
    PH_CRYPT_TEST_ASSERT(hashSize == PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE);

    propValue = 0;
    propLen = 0;
    status = PhSymCryptGetProperty(L"SHAKE128", BCRYPT_HASH_LENGTH, &propValue, sizeof(propValue), &propLen);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(propLen == sizeof(ULONG));
    PH_CRYPT_TEST_ASSERT(propValue == PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE);

    memset(digest, 0, sizeof(digest));
    hashSize = 0;
    status = PhSymCryptOpenAlgorithmProvider(&context, &hashSize, L"SHAKE128");
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(hashSize == PH_SYMCRYPT_SHAKE128_DEFAULT_RESULT_SIZE);
    status = PhSymCryptHashDataBySize(&context, hashSize, data, sizeof(data) - 1);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    status = PhSymCryptFinishHash(&context, hashSize, digest);
    PH_CRYPT_TEST_ASSERT(status == STATUS_SUCCESS);
    PH_CRYPT_TEST_ASSERT(memcmp(digest, expectedShake128, sizeof(expectedShake128)) == 0);
}

VOID Test_crypt(
    VOID
    )
{
    PhSymCryptInitialize();

    Test_hmac_supported();
    Test_hmac_reject_xof();
    Test_shake128_hash();
}
