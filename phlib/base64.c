/*
 * Copyright (c) 2026 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 */

#include <phbase.h>
#include <phintrin.h>
#include "include\base64.h"

static const CHAR PhBase64EncodeTable[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static const UCHAR PhBase64DecodeTable[256] =
{
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 62,   0xFF, 0xFF, 0xFF, 63,
    52,   53,   54,   55,   56,   57,   58,   59,   60,   61,   0xFF, 0xFF, 0xFF, 0xFE, 0xFF, 0xFF,
    0xFF, 0,    1,    2,    3,    4,    5,    6,    7,    8,    9,    10,   11,   12,   13,   14,
    15,   16,   17,   18,   19,   20,   21,   22,   23,   24,   25,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 26,   27,   28,   29,   30,   31,   32,   33,   34,   35,   36,   37,   38,   39,   40,
    41,   42,   43,   44,   45,   46,   47,   48,   49,   50,   51,   0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
};

FORCEINLINE
BOOLEAN
PhBase64IsWhitespace(
    _In_ UCHAR Value
    )
{
    return Value == ' ' || Value == '\t' || Value == '\r' || Value == '\n';
}

/**
 * \brief SSSE3 base64 encode of one 12-input-byte block to 16 output chars
 * (Wojciech Muła's pshufb-based encoder). Produces the standard alphabet
 * (A-Za-z0-9+/), identical to PhBase64EncodeTable.
 */
PH_INT128 PhBase64EncodeBlock(
    _In_ PH_INT128 Input
    )
{
    PH_INT128 in;
    PH_INT128 t0;
    PH_INT128 t1;
    PH_INT128 t2;
    PH_INT128 t3;
    PH_INT128 indices;
    PH_INT128 mask;
    const PH_INT128 lut = PhSetReverseINT128by8(65, 71, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -19, -16, 0, 0);

    // Rearrange so each 32-bit lane holds 3 source bytes ready for 6-bit splitting.
    in = PhShuffleINT128by8(Input, PhSetReverseINT128by8(1, 0, 2, 1, 4, 3, 5, 4, 7, 6, 8, 7, 10, 9, 11, 10));

    // Split each lane into four 6-bit fields (0..63).
    t0 = PhAndINT128(in, PhSetINT128by32(0x0fc0fc00));
    t1 = PhMultiplyHighUINT128by16(t0, PhSetINT128by32(0x04000040));
    t2 = PhAndINT128(in, PhSetINT128by32(0x003f03f0));
    t3 = PhMultiplyLowINT128by16(t2, PhSetINT128by32(0x01000010));
    indices = PhOrINT128(t1, t3);

    // Translate 6-bit indices to ASCII via range-offset LUT.
    mask = PhCompareGtINT128by8(indices, PhSetINT128by8(25));
    t0 = PhSubSaturateUINT128by8(indices, PhSetINT128by8(51));
    t0 = PhSubINT128by8(t0, mask);
    return PhAddINT128by8(indices, PhShuffleINT128by8(lut, t0));
}

#ifndef _ARM64_
#ifdef _WIN64
/**
 * \brief AVX-512 VBMI base64 encode of one 48-input-byte block to 64 output chars.
 */
FORCEINLINE __m512i PhpBase64EncodeBlock512(
    _In_ __m512i Input,
    _In_ __m512i ShuffleIndices,
    _In_ __m512i EncodeTable
    )
{
    __m512i in;
    __m512i t0;
    __m512i t1;
    __m512i t2;
    __m512i t3;
    __m512i indices;

    in = _mm512_permutexvar_epi8(ShuffleIndices, Input);

    t0 = _mm512_and_si512(in, _mm512_set1_epi32(0x0fc0fc00));
    t1 = _mm512_mulhi_epu16(t0, _mm512_set1_epi32(0x04000040));
    t2 = _mm512_and_si512(in, _mm512_set1_epi32(0x003f03f0));
    t3 = _mm512_mullo_epi16(t2, _mm512_set1_epi32(0x01000010));
    indices = _mm512_or_si512(t1, t3);

    return _mm512_permutexvar_epi8(indices, EncodeTable);
}
#endif

/**
 * \brief AVX2 base64 encode of two 12-input-byte lanes to 32 output chars.
 */
FORCEINLINE __m256i PhpBase64EncodeBlock256(
    _In_ __m256i Input
    )
{
    __m256i in;
    __m256i t0;
    __m256i t1;
    __m256i t2;
    __m256i t3;
    __m256i indices;
    __m256i mask;
    const __m256i lut = _mm256_broadcastsi128_si256(
        _mm_setr_epi8(65, 71, -4, -4, -4, -4, -4, -4, -4, -4, -4, -4, -19, -16, 0, 0)
        );
    const __m256i shuf = _mm256_broadcastsi128_si256(
        _mm_setr_epi8(1, 0, 2, 1, 4, 3, 5, 4, 7, 6, 8, 7, 10, 9, 11, 10)
        );

    in = _mm256_shuffle_epi8(Input, shuf);

    t0 = _mm256_and_si256(in, _mm256_set1_epi32(0x0fc0fc00));
    t1 = _mm256_mulhi_epu16(t0, _mm256_set1_epi32(0x04000040));
    t2 = _mm256_and_si256(in, _mm256_set1_epi32(0x003f03f0));
    t3 = _mm256_mullo_epi16(t2, _mm256_set1_epi32(0x01000010));
    indices = _mm256_or_si256(t1, t3);

    mask = _mm256_cmpgt_epi8(indices, _mm256_set1_epi8(25));
    t0 = _mm256_subs_epu8(indices, _mm256_set1_epi8(51));
    t0 = _mm256_sub_epi8(t0, mask);
    return _mm256_add_epi8(indices, _mm256_shuffle_epi8(lut, t0));
}
#endif

_Success_(return)
DECLSPEC_NOINLINE
BOOLEAN PhBase64Encode(
    _In_reads_bytes_(InputLength) const UCHAR* Input,
    _In_ SIZE_T InputLength,
    _Out_writes_z_(OutputLength) PSTR Output,
    _In_ SIZE_T OutputLength,
    _Out_opt_ PSIZE_T ResultLength
    )
{
    SIZE_T requiredLength = ((InputLength + 2) / 3) * 4 + 1;
    SIZE_T inputIndex = 0;
    SIZE_T outputIndex = 0;

    if (ResultLength)
        *ResultLength = 0;

    if (OutputLength < requiredLength)
        return FALSE;

#ifndef _ARM64_
#ifdef _WIN64
    // AVX-512 VBMI path: encode 48 input bytes -> 64 output chars per iteration.
    // The 64-byte load overshoots the 48 consumed bytes by 16, so require 64 readable bytes.
    if (InputLength >= 64 && PhHasAVX512VBMI)
    {
        static const DECLSPEC_ALIGN(64) UCHAR shuffleBytes[64] =
        {
             1,  0,  2,  1,  4,  3,  5,  4,  7,  6,  8,  7, 10,  9, 11, 10,
            13, 12, 14, 13, 16, 15, 17, 16, 19, 18, 20, 19, 22, 21, 23, 22,
            25, 24, 26, 25, 28, 27, 29, 28, 31, 30, 32, 31, 34, 33, 35, 34,
            37, 36, 38, 37, 40, 39, 41, 40, 43, 42, 44, 43, 46, 45, 47, 46
        };
        __m512i shuffleIndices = _mm512_load_si512((void const*)shuffleBytes);
        __m512i encodeTable = _mm512_loadu_si512((void const*)PhBase64EncodeTable);

        while (inputIndex + 64 <= InputLength)
        {
            __m512i block = _mm512_loadu_si512((void const*)&Input[inputIndex]);
            _mm512_storeu_si512(&Output[outputIndex], PhpBase64EncodeBlock512(block, shuffleIndices, encodeTable));
            inputIndex += 48;
            outputIndex += 64;
        }

        PhZeroUpper();
    }
#endif

    // AVX2 path: encode 24 input bytes -> 32 output chars per iteration.
    // The high 128-bit lane loads from +12, so require 28 readable bytes.
    if (PhHasAVX && InputLength - inputIndex >= 28)
    {
        while (inputIndex + 28 <= InputLength)
        {
            __m128i lo = _mm_loadu_si128((__m128i const*)&Input[inputIndex]);
            __m128i hi = _mm_loadu_si128((__m128i const*)&Input[inputIndex + 12]);
            __m256i block = _mm256_inserti128_si256(_mm256_castsi128_si256(lo), hi, 1);
            _mm256_storeu_si256((__m256i*)&Output[outputIndex], PhpBase64EncodeBlock256(block));
            inputIndex += 24;
            outputIndex += 32;
        }

        PhZeroUpper();
    }
#endif

    // Vector path (SSSE3/NEON): encode 12 input bytes -> 16 output chars per iteration.
    // The 16-byte load overshoots the 12 consumed bytes by 4, so require 16 readable
    // bytes; the trailing groups (and any padding) fall through to the scalar loop.
    if (PhHasShuffleBytes)
    {
        while (inputIndex + 16 <= InputLength)
        {
            PH_INT128 block = PhLoadINT128U((PLONG)&Input[inputIndex]);
            PhStoreINT128U((PLONG)&Output[outputIndex], PhBase64EncodeBlock(block));
            inputIndex += 12;
            outputIndex += 16;
        }
    }

    while (inputIndex + 3 <= InputLength)
    {
        ULONG value = ((ULONG)Input[inputIndex] << 16) | ((ULONG)Input[inputIndex + 1] << 8) | Input[inputIndex + 2];

        Output[outputIndex++] = PhBase64EncodeTable[(value >> 18) & 0x3F];
        Output[outputIndex++] = PhBase64EncodeTable[(value >> 12) & 0x3F];
        Output[outputIndex++] = PhBase64EncodeTable[(value >> 6) & 0x3F];
        Output[outputIndex++] = PhBase64EncodeTable[value & 0x3F];
        inputIndex += 3;
    }

    if (inputIndex < InputLength)
    {
        ULONG value = (ULONG)Input[inputIndex] << 16;

        Output[outputIndex++] = PhBase64EncodeTable[(value >> 18) & 0x3F];

        if (inputIndex + 1 < InputLength)
        {
            value |= (ULONG)Input[inputIndex + 1] << 8;
            Output[outputIndex++] = PhBase64EncodeTable[(value >> 12) & 0x3F];
            Output[outputIndex++] = PhBase64EncodeTable[(value >> 6) & 0x3F];
            Output[outputIndex++] = '=';
        }
        else
        {
            Output[outputIndex++] = PhBase64EncodeTable[(value >> 12) & 0x3F];
            Output[outputIndex++] = '=';
            Output[outputIndex++] = '=';
        }
    }

    Output[outputIndex] = ANSI_NULL;

    if (ResultLength)
        *ResultLength = outputIndex;

    return TRUE;
}

#ifdef _ARM64_
_Success_(return)
BOOLEAN PhpBase64DecodeBlockNeon(
    _In_ uint8x16_t Input,
    _Out_ uint8x16_t* Output
    )
{
    uint8x16_t upper = vandq_u8(vcgeq_u8(Input, vdupq_n_u8('A')), vcleq_u8(Input, vdupq_n_u8('Z')));
    uint8x16_t lower = vandq_u8(vcgeq_u8(Input, vdupq_n_u8('a')), vcleq_u8(Input, vdupq_n_u8('z')));
    uint8x16_t digit = vandq_u8(vcgeq_u8(Input, vdupq_n_u8('0')), vcleq_u8(Input, vdupq_n_u8('9')));
    uint8x16_t plus = vceqq_u8(Input, vdupq_n_u8('+'));
    uint8x16_t slash = vceqq_u8(Input, vdupq_n_u8('/'));
    uint8x16_t valid;
    uint8x16_t value;
    PH_INT128 packed16;
    uint32x4_t lanes;
    uint32x4_t low16;
    uint32x4_t high16;
    uint32x4_t packed32;
    static const UCHAR packIdx[16] = { 2, 1, 0, 6, 5, 4, 10, 9, 8, 14, 13, 12, 0x80, 0x80, 0x80, 0x80 };

    valid = vorrq_u8(vorrq_u8(upper, lower), vorrq_u8(digit, vorrq_u8(plus, slash)));

    if (vminvq_u8(valid) == 0)
        return FALSE;

    value = vorrq_u8(
        vandq_u8(upper, vsubq_u8(Input, vdupq_n_u8('A'))),
        vandq_u8(lower, vsubq_u8(Input, vdupq_n_u8('a' - 26)))
        );
    value = vorrq_u8(value, vandq_u8(digit, vaddq_u8(Input, vdupq_n_u8(52 - '0'))));
    value = vorrq_u8(value, vandq_u8(plus, vdupq_n_u8(62)));
    value = vorrq_u8(value, vandq_u8(slash, vdupq_n_u8(63)));

    // Pair adjacent 6-bit values: [v0, v1] -> (v0 * 64 + v1) in 16-bit lanes.
    packed16 = PhMultiplyAddSaturateUINT128by8(
        vreinterpretq_s64_u8(value),
        PhSetINT128by16(0x0140)
        );
    // Combine pairs of 12-bit values into 24-bit integers in 32-bit lanes: (lo16 << 12) | hi16.
    lanes = vreinterpretq_u32_s64(packed16);
    low16 = vandq_u32(lanes, vdupq_n_u32(0x0000ffff));
    high16 = vshrq_n_u32(lanes, 16);
    packed32 = vorrq_u32(vshlq_n_u32(low16, 12), high16);

    *Output = vqtbl1q_u8(vreinterpretq_u8_u32(packed32), vld1q_u8(packIdx));
    return TRUE;
}
#else
#ifdef _WIN64
_Success_(return)
BOOLEAN PhpBase64DecodeBlock512(
    _In_ __m512i Input,
    _In_ __m512i LutLo,
    _In_ __m512i LutHi,
    _In_ __m512i PackIdx,
    _Out_ __m512i* Output
    )
{
    __m512i value;

    // Reject any byte >= 0x80 (high bit set), as well as any invalid/whitespace/padding byte
    // whose table entry has bit 7 set (0xFF or 0xFE).
    if (_mm512_movepi8_mask(Input) != 0)
        return FALSE;

    value = _mm512_permutex2var_epi8(LutLo, Input, LutHi);

    if (_mm512_movepi8_mask(value) != 0)
        return FALSE;

    value = _mm512_maddubs_epi16(value, _mm512_set1_epi16(0x0140));
    value = _mm512_madd_epi16(value, _mm512_set1_epi32(0x00011000));
    *Output = _mm512_permutexvar_epi8(PackIdx, value);
    return TRUE;
}
#endif

// Translate alphabet bytes and pack each four sextets into three bytes.
// Whitespace, padding and invalid bytes are handled by the scalar decoder. (dmex)
_Success_(return)
BOOLEAN PhpBase64DecodeBlock128(
    _In_ __m128i Input,
    _Out_ __m128i* Output
    )
{
    __m128i upper = _mm_and_si128(
        _mm_cmpgt_epi8(Input, _mm_set1_epi8('A' - 1)),
        _mm_cmpgt_epi8(_mm_set1_epi8('Z' + 1), Input)
        );
    __m128i lower = _mm_and_si128(
        _mm_cmpgt_epi8(Input, _mm_set1_epi8('a' - 1)),
        _mm_cmpgt_epi8(_mm_set1_epi8('z' + 1), Input)
        );
    __m128i digit = _mm_and_si128(
        _mm_cmpgt_epi8(Input, _mm_set1_epi8('0' - 1)),
        _mm_cmpgt_epi8(_mm_set1_epi8('9' + 1), Input)
        );
    __m128i plus = _mm_cmpeq_epi8(Input, _mm_set1_epi8('+'));
    __m128i slash = _mm_cmpeq_epi8(Input, _mm_set1_epi8('/'));
    __m128i valid;
    __m128i value;

    valid = _mm_or_si128(_mm_or_si128(upper, lower),
        _mm_or_si128(digit, _mm_or_si128(plus, slash)));

    if ((USHORT)_mm_movemask_epi8(valid) != 0xffff)
        return FALSE;

    value = _mm_or_si128(
        _mm_and_si128(upper, _mm_sub_epi8(Input, _mm_set1_epi8('A'))),
        _mm_and_si128(lower, _mm_sub_epi8(Input, _mm_set1_epi8('a' - 26)))
        );
    value = _mm_or_si128(value, _mm_and_si128(digit, _mm_add_epi8(Input, _mm_set1_epi8(52 - '0'))));
    value = _mm_or_si128(value, _mm_and_si128(plus, _mm_set1_epi8(62)));
    value = _mm_or_si128(value, _mm_and_si128(slash, _mm_set1_epi8(63)));
    value = _mm_maddubs_epi16(value, _mm_set1_epi16(SHORT_C(0x0140)));
    value = _mm_madd_epi16(value, _mm_set1_epi32(0x00011000));
    *Output = _mm_shuffle_epi8(value, _mm_setr_epi8(2, 1, 0, 6, 5, 4, 10, 9, 8, 14, 13, 12, -1, -1, -1, -1));
    return TRUE;
}

// Translate alphabet bytes and pack each four sextets into three bytes.
// Whitespace, padding and invalid bytes are handled by the scalar decoder.
_Success_(return)
BOOLEAN PhpBase64DecodeBlock256(
    _In_ __m256i Input,
    _Out_ __m256i* Output
    )
{
    __m256i upper = _mm256_and_si256(
        _mm256_cmpgt_epi8(Input, _mm256_set1_epi8('A' - 1)),
        _mm256_cmpgt_epi8(_mm256_set1_epi8('Z' + 1), Input)
        );
    __m256i lower = _mm256_and_si256(
        _mm256_cmpgt_epi8(Input, _mm256_set1_epi8('a' - 1)),
        _mm256_cmpgt_epi8(_mm256_set1_epi8('z' + 1), Input)
        );
    __m256i digit = _mm256_and_si256(
        _mm256_cmpgt_epi8(Input, _mm256_set1_epi8('0' - 1)),
        _mm256_cmpgt_epi8(_mm256_set1_epi8('9' + 1), Input)
        );
    __m256i plus = _mm256_cmpeq_epi8(Input, _mm256_set1_epi8('+'));
    __m256i slash = _mm256_cmpeq_epi8(Input, _mm256_set1_epi8('/'));
    __m256i valid;
    __m256i value;

    valid = _mm256_or_si256(_mm256_or_si256(upper, lower),
        _mm256_or_si256(digit, _mm256_or_si256(plus, slash)));

    if ((ULONG)_mm256_movemask_epi8(valid) != 0xffffffff)
        return FALSE;

    value = _mm256_or_si256(
        _mm256_and_si256(upper, _mm256_sub_epi8(Input, _mm256_set1_epi8('A'))),
        _mm256_and_si256(lower, _mm256_sub_epi8(Input, _mm256_set1_epi8('a' - 26)))
        );
    value = _mm256_or_si256(value, _mm256_and_si256(digit, _mm256_add_epi8(Input, _mm256_set1_epi8(52 - '0'))));
    value = _mm256_or_si256(value, _mm256_and_si256(plus, _mm256_set1_epi8(62)));
    value = _mm256_or_si256(value, _mm256_and_si256(slash, _mm256_set1_epi8(63)));
    value = _mm256_maddubs_epi16(value, _mm256_set1_epi16(0x0140));
    value = _mm256_madd_epi16(value, _mm256_set1_epi32(0x00011000));
    *Output = _mm256_shuffle_epi8(value, _mm256_broadcastsi128_si256(_mm_setr_epi8(2, 1, 0, 6, 5, 4, 10, 9, 8, 14, 13, 12, -1, -1, -1, -1)));
    return TRUE;
}
#endif // _ARM64_

_Success_(return)
BOOLEAN PhBase64Decode(
    _In_reads_(InputLength) PCSTR Input,
    _In_ SIZE_T InputLength,
    _Out_writes_bytes_(OutputLength) PUCHAR Output,
    _In_ SIZE_T OutputLength,
    _Out_opt_ PSIZE_T ResultLength
    )
{
    BOOLEAN seenPadding = FALSE;
    SIZE_T outputIndex = 0;
    SIZE_T index = 0;
    SIZE_T quartetCount = 0;
    CHAR quartet[4];

    if (ResultLength)
        *ResultLength = 0;

    while (index < InputLength)
    {
        CHAR value;

#ifdef _ARM64_
        if (!seenPadding && !quartetCount && InputLength - index >= 16 && OutputLength - outputIndex >= 12)
        {
            BOOLEAN advanced = FALSE;

            while (InputLength - index >= 16 && OutputLength - outputIndex >= 12)
            {
                uint8x16_t decoded;
                UCHAR bytes[16];

                if (!PhpBase64DecodeBlockNeon(vld1q_u8((const uint8_t*)&Input[index]), &decoded))
                    break;

                vst1q_u8(bytes, decoded);
                memcpy(&Output[outputIndex], bytes, 12);
                index += 16;
                outputIndex += 12;
                advanced = TRUE;
            }

            if (advanced && index >= InputLength)
                break;
        }
#else
        if (!seenPadding && !quartetCount)
        {
#ifdef _WIN64
            if (InputLength - index >= 64 && OutputLength - outputIndex >= 48 && PhHasAVX512VBMI)
            {
                static const DECLSPEC_ALIGN(64) UCHAR packIdxBytes[64] =
                {
                     2,  1,  0,  6,  5,  4, 10,  9,  8, 14, 13, 12,
                    18, 17, 16, 22, 21, 20, 26, 25, 24, 30, 29, 28,
                    34, 33, 32, 38, 37, 36, 42, 41, 40, 46, 45, 44,
                    50, 49, 48, 54, 53, 52, 58, 57, 56, 62, 61, 60,
                     0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
                     0,  0,  0,  0
                };
                __m512i lutLo = _mm512_loadu_si512((void const*)&PhBase64DecodeTable[0]);
                __m512i lutHi = _mm512_loadu_si512((void const*)&PhBase64DecodeTable[64]);
                __m512i packIdx = _mm512_load_si512((void const*)packIdxBytes);
                BOOLEAN advanced = FALSE;

                while (InputLength - index >= 64 && OutputLength - outputIndex >= 48)
                {
                    __m512i decoded;

                    if (!PhpBase64DecodeBlock512(
                        _mm512_loadu_si512((void const*)&Input[index]),
                        lutLo,
                        lutHi,
                        packIdx,
                        &decoded
                        ))
                    {
                        break;
                    }

                    _mm512_mask_storeu_epi8(&Output[outputIndex], 0x0000ffffffffffffULL, decoded);
                    index += 64;
                    outputIndex += 48;
                    advanced = TRUE;
                }

                PhZeroUpper();

                if (advanced)
                    continue;
            }
#endif
            if (PhHasAVX && InputLength - index >= 32 && OutputLength - outputIndex >= 24)
            {
                BOOLEAN advanced = FALSE;

                while (InputLength - index >= 32 && OutputLength - outputIndex >= 24)
                {
                    __m256i decoded;
                    UCHAR bytes[32];

                    if (!PhpBase64DecodeBlock256(
                        _mm256_loadu_si256((__m256i const*)&Input[index]),
                        &decoded
                        ))
                    {
                        break;
                    }

                    _mm256_storeu_si256((__m256i*)bytes, decoded);
                    // Each 128-bit lane contains 12 bytes. Store exactly 24,
                    // including when the caller supplies an exact-size buffer.
                    memcpy(&Output[outputIndex], bytes, 12);
                    memcpy(&Output[outputIndex + 12], bytes + 16, 12);
                    index += 32;
                    outputIndex += 24;
                    advanced = TRUE;
                }

                PhZeroUpper();

                if (advanced)
                    continue;
            }
            if (PhHasSSSE3 && InputLength - index >= 16 && OutputLength - outputIndex >= 12)
            {
                BOOLEAN advanced = FALSE;

                while (InputLength - index >= 16 && OutputLength - outputIndex >= 12)
                {
                    __m128i decoded;
                    UCHAR bytes[16];

                    if (!PhpBase64DecodeBlock128(_mm_loadu_si128((__m128i const*)&Input[index]), &decoded))
                        break;

                    _mm_storeu_si128((__m128i*)bytes, decoded);
                    memcpy(&Output[outputIndex], bytes, 12);
                    index += 16;
                    outputIndex += 12;
                    advanced = TRUE;
                }

                if (advanced)
                    continue;
            }
        }
#endif // _ARM64_

        value = Input[index++];

        if (PhBase64IsWhitespace((UCHAR)value))
            continue;

        if (seenPadding)
            return FALSE;

        quartet[quartetCount++] = value;

        if (quartetCount == 4)
        {
            UCHAR decoded0;
            UCHAR decoded1;

            if (quartet[0] == '=' || quartet[1] == '=')
                return FALSE;

            decoded0 = PhBase64DecodeTable[(UCHAR)quartet[0]];
            decoded1 = PhBase64DecodeTable[(UCHAR)quartet[1]];

            if (decoded0 == 0xFF || decoded1 == 0xFF || decoded0 == 0xFE || decoded1 == 0xFE)
                return FALSE;

            if (quartet[2] == '=')
            {
                if (quartet[3] != '=')
                    return FALSE;

                if (OutputLength - outputIndex < 1)
                    return FALSE;

                Output[outputIndex++] = (UCHAR)((decoded0 << 2) | (decoded1 >> 4));
                seenPadding = TRUE;
            }
            else if (quartet[3] == '=')
            {
                UCHAR decoded2 = PhBase64DecodeTable[(UCHAR)quartet[2]];

                if (decoded2 == 0xFF || decoded2 == 0xFE)
                    return FALSE;

                if (OutputLength - outputIndex < 2)
                    return FALSE;

                Output[outputIndex++] = (UCHAR)((decoded0 << 2) | (decoded1 >> 4));
                Output[outputIndex++] = (UCHAR)((decoded1 << 4) | (decoded2 >> 2));
                seenPadding = TRUE;
            }
            else
            {
                UCHAR decoded2 = PhBase64DecodeTable[(UCHAR)quartet[2]];
                UCHAR decoded3 = PhBase64DecodeTable[(UCHAR)quartet[3]];

                if (decoded2 == 0xFF || decoded3 == 0xFF || decoded2 == 0xFE || decoded3 == 0xFE)
                    return FALSE;

                if (OutputLength - outputIndex < 3)
                    return FALSE;

                Output[outputIndex++] = (UCHAR)((decoded0 << 2) | (decoded1 >> 4));
                Output[outputIndex++] = (UCHAR)((decoded1 << 4) | (decoded2 >> 2));
                Output[outputIndex++] = (UCHAR)((decoded2 << 6) | decoded3);
            }
            quartetCount = 0;
        }
    }

    if (quartetCount != 0)
    {
        return FALSE;
    }

    if (ResultLength)
        *ResultLength = outputIndex;

    return TRUE;
}
