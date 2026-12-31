/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010
 *     dmex    2017-2026
 *     jxy-s   2024
 *
 */

#include <ph.h>
#include <strsrch.h>
#include <phintrin.h>

typedef struct _PH_STRING_SEARCH_CONEXT
{
    ULONG MinimumLength;
    BOOLEAN ExtendedCharSet;
    PPH_STRING_SEARCH_CALLBACK Callback;
    PVOID CallbackContext;
    WCHAR Buffer[PAGE_SIZE * 2];
} PH_STRING_SEARCH_CONEXT, *PPH_STRING_SEARCH_CONEXT;

typedef enum _PH_CHAR_TYPE
{
    PhCharTypeNone,
    PhCharTypePrintable,
    PhCharTypeNULL,
    PhCharTypeUTF16High,
} PH_CHAR_TYPE, *PPH_CHAR_TYPE;

typedef enum _PH_CHAR_PATTERN
{
    PhCharPatternNone = 0,
    PhCharPatternASCII,
    PhCharPatternUnicode,
} PH_CHAR_PATTERN, *PPH_CHAR_PATTERN;

FORCEINLINE
PH_CHAR_TYPE PhpClassifyByte(
    _In_ BYTE Byte,
    _In_ BOOLEAN ExtendedCharSet,
    _In_ BOOLEAN CheckUTF16High
    )
{
    if (Byte == 0)
    {
        return PhCharTypeNULL;
    }
    else if (ExtendedCharSet ? PhCharIsPrintableEx[Byte] : PhCharIsPrintable[Byte])
    {
        return PhCharTypePrintable;
    }
    else if (CheckUTF16High &&
             !PhIsUTF16HighSurrogateHighByte[Byte] &&
             !PhIsUTF16LowSurrogateHighByte[Byte] &&
             PhIsUTF16StandaloneHighByte[Byte] &&
             (ExtendedCharSet ? TRUE : PhIsUTF16PrintableHighByte[Byte]))
    {
        return PhCharTypeUTF16High;
    }
    else
    {
        return PhCharTypeNone;
    }
}

// Combined per-byte classification LUT, indexed [ExtendedCharSet][byte]. Each
// entry is PhpClassifyByte(byte, Ext, Ext) i.e. the classification assuming the
// UTF-16-high check is enabled (the maximal result). The runtime gate only ever
// downgrades a PhCharTypeUTF16High result to PhCharTypeNone, so a single LUT load
// plus the cheap inline gate is exactly equivalent to PhpClassifyByte while
// replacing its 4-5 boolean table loads per byte.
static PH_INITONCE PhpCharTypeTableInitOnce = PH_INITONCE_INIT;
static BYTE PhpCharTypeTable[2][256];

static VOID PhpInitializeCharTypeTable(
    VOID
    )
{
    if (PhBeginInitOnce(&PhpCharTypeTableInitOnce))
    {
        ULONG ext;
        ULONG value;

        for (ext = 0; ext < 2; ext++)
        {
            for (value = 0; value < 256; value++)
                PhpCharTypeTable[ext][value] = (BYTE)PhpClassifyByte((BYTE)value, (BOOLEAN)ext, (BOOLEAN)ext);
        }

        PhEndInitOnce(&PhpCharTypeTableInitOnce);
    }
}

FORCEINLINE BOOLEAN PhpIsUtf8ContinuationByte(
    _In_ BYTE Byte
    )
{
    return (Byte & 0xc0) == 0x80;
}

// Consume only complete printable ASCII blocks. TAB, LF and CR match the
// printable tables; non-ASCII bytes and transitions stay in the scalar parser.
static ULONG PhpPrintableAsciiBlock(
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length
    )
{
#ifndef _ARM64_
    if (PhHasAVX512 && Length >= 64)
    {
        __m512i bytes = _mm512_loadu_si512(Buffer);
        __mmask64 printable =
            (_mm512_cmpgt_epi8_mask(bytes, _mm512_set1_epi8(0x1f)) &
             _mm512_cmplt_epi8_mask(bytes, _mm512_set1_epi8(0x7f))) |
            _mm512_cmpeq_epi8_mask(bytes, _mm512_set1_epi8('\t')) |
            _mm512_cmpeq_epi8_mask(bytes, _mm512_set1_epi8('\n')) |
            _mm512_cmpeq_epi8_mask(bytes, _mm512_set1_epi8('\r'));

        PhZeroUpper();

        if (printable == MAXULONG64)
            return 64;
        if ((printable & 0xffffffffULL) == 0xffffffffULL)
            return 32;
        if ((printable & 0xffffULL) == 0xffffULL)
            return 16;

        return 0;
    }
    else if (PhHasAVX && Length >= 32)
    {
        __m256i bytes = _mm256_loadu_si256((__m256i const*)Buffer);
        __m256i printable = _mm256_and_si256(
            _mm256_cmpgt_epi8(bytes, _mm256_set1_epi8(0x1f)),
            _mm256_cmpgt_epi8(_mm256_set1_epi8(0x7f), bytes)
            );

        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi8(bytes, _mm256_set1_epi8('\t')));
        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi8(bytes, _mm256_set1_epi8('\n')));
        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi8(bytes, _mm256_set1_epi8('\r')));

        ULONG mask = (ULONG)_mm256_movemask_epi8(printable);

        PhZeroUpper();

        if (mask == 0xffffffff)
            return 32;
        if ((mask & 0xffff) == 0xffff)
            return 16;

        return 0;
    }
    else
#endif
    if (PhHasIntrinsics && Length >= 16)
    {
        PH_INT128 bytes = PhLoadINT128U((PLONG)Buffer);
        PH_INT128 printable = PhAndINT128(
            PhCompareGtINT128by8(bytes, PhSetINT128by8(0x1f)),
            PhCompareGtINT128by8(PhSetINT128by8(0x7f), bytes)
            );

        printable = PhOrINT128(printable, PhCompareEqINT128by8(bytes, PhSetINT128by8('\t')));
        printable = PhOrINT128(printable, PhCompareEqINT128by8(bytes, PhSetINT128by8('\n')));
        printable = PhOrINT128(printable, PhCompareEqINT128by8(bytes, PhSetINT128by8('\r')));

        if ((USHORT)PhMoveMaskINT128by8(printable) == 0xffff)
            return 16;
    }

    return 0;
}

// Count contiguous zero bytes in full SIMD blocks (returns a multiple of 16/32/64, or 0).
static SIZE_T PhpSkipZeroByteBlocks(
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length
    )
{
    SIZE_T offset = 0;

#ifndef _ARM64_
    if (PhHasAVX512 && Length >= 64)
    {
        while (Length - offset >= 64)
        {
            __m512i v = _mm512_loadu_si512(Buffer + offset);
            if (_mm512_test_epi64_mask(v, v) != 0)
                break;
            offset += 64;
        }
        PhZeroUpper();
        return offset;
    }

    if (PhHasAVX && Length >= 32)
    {
        while (Length - offset >= 32)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)(Buffer + offset));
            if (!_mm256_testz_si256(v, v))
                break;
            offset += 32;
        }
        PhZeroUpper();
        return offset;
    }
#endif

    if (PhHasIntrinsics && Length >= 16)
    {
        PH_INT128 zero = PhSetZeroINT128();
        while (Length - offset >= 16)
        {
            PH_INT128 v = PhLoadINT128U((PLONG)(Buffer + offset));
            if ((USHORT)PhMoveMaskINT128by8(PhCompareEqINT128by8(v, zero)) != 0xffff)
                break;
            offset += 16;
        }
    }

    return offset;
}

// Consume a complete block of [NULL][PrintableASCII] byte pairs, writing the
// printable ASCII characters as UTF-16LE into Dest (up to MaxChars).
// Returns the number of characters consumed (half the bytes consumed), or 0.
static ULONG PhpCopyUtf16AsciiBlock(
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length,
    _Out_writes_(MaxChars) PWCHAR Dest,
    _In_ ULONG MaxChars
    )
{
#ifndef _ARM64_
    if (PhHasAVX512 && Length >= 64)
    {
        __m512i raw = _mm512_loadu_si512(Buffer);
        __m512i chars = _mm512_srli_epi16(raw, 8);
        __mmask32 zeroEven = _mm512_cmpeq_epi16_mask(_mm512_slli_epi16(chars, 8), raw);
        __mmask32 printable =
            (_mm512_cmpgt_epi16_mask(chars, _mm512_set1_epi16(0x1f)) &
             _mm512_cmplt_epi16_mask(chars, _mm512_set1_epi16(0x7f))) |
            _mm512_cmpeq_epi16_mask(chars, _mm512_set1_epi16('\t')) |
            _mm512_cmpeq_epi16_mask(chars, _mm512_set1_epi16('\n')) |
            _mm512_cmpeq_epi16_mask(chars, _mm512_set1_epi16('\r'));
        ULONG valid = (ULONG)(zeroEven & printable);

        if (valid == 0xffffffffU)
        {
            if (MaxChars >= 32)
            {
                _mm512_storeu_si512(Dest, chars);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[32];
                _mm512_storeu_si512(temp, chars);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            PhZeroUpper();
            return 32;
        }
        else if ((valid & 0xffffU) == 0xffffU)
        {
            __m256i chars16 = _mm512_castsi512_si256(chars);

            if (MaxChars >= 16)
            {
                _mm256_storeu_si256((__m256i*)Dest, chars16);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[16];
                _mm256_storeu_si256((__m256i*)temp, chars16);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            PhZeroUpper();
            return 16;
        }
        else if ((valid & 0xffU) == 0xffU)
        {
            __m128i chars8 = _mm512_castsi512_si128(chars);

            if (MaxChars >= 8)
            {
                _mm_storeu_si128((__m128i*)Dest, chars8);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[8];
                _mm_storeu_si128((__m128i*)temp, chars8);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            PhZeroUpper();
            return 8;
        }

        PhZeroUpper();
        return 0;
    }
    else if (PhHasAVX && Length >= 32)
    {
        __m256i raw = _mm256_loadu_si256((__m256i const*)Buffer);
        __m256i chars = _mm256_srli_epi16(raw, 8);
        __m256i zeroEven = _mm256_cmpeq_epi16(_mm256_slli_epi16(chars, 8), raw);
        __m256i printable = _mm256_and_si256(
            _mm256_cmpgt_epi16(chars, _mm256_set1_epi16(0x1f)),
            _mm256_cmpgt_epi16(_mm256_set1_epi16(0x7f), chars)
            );

        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi16(chars, _mm256_set1_epi16('\t')));
        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi16(chars, _mm256_set1_epi16('\n')));
        printable = _mm256_or_si256(printable, _mm256_cmpeq_epi16(chars, _mm256_set1_epi16('\r')));

        ULONG valid = (ULONG)_mm256_movemask_epi8(_mm256_and_si256(zeroEven, printable));

        if (valid == 0xffffffffU)
        {
            if (MaxChars >= 16)
            {
                _mm256_storeu_si256((__m256i*)Dest, chars);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[16];
                _mm256_storeu_si256((__m256i*)temp, chars);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            PhZeroUpper();
            return 16;
        }
        else if ((valid & 0xffffU) == 0xffffU)
        {
            __m128i chars8 = _mm256_castsi256_si128(chars);

            if (MaxChars >= 8)
            {
                _mm_storeu_si128((__m128i*)Dest, chars8);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[8];
                _mm_storeu_si128((__m128i*)temp, chars8);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            PhZeroUpper();
            return 8;
        }

        PhZeroUpper();
        return 0;
    }
    else
#endif
    if (PhHasIntrinsics && Length >= 16)
    {
#ifndef _ARM64_
        __m128i raw = _mm_loadu_si128((__m128i const*)Buffer);
        __m128i chars = _mm_srli_epi16(raw, 8);
        __m128i zeroEven = _mm_cmpeq_epi16(_mm_slli_epi16(chars, 8), raw);
        __m128i printable = _mm_and_si128(
            _mm_cmpgt_epi16(chars, _mm_set1_epi16(SHORT_C(0x1f))),
            _mm_cmpgt_epi16(_mm_set1_epi16(SHORT_C(0x7f)), chars)
            );

        printable = _mm_or_si128(printable, _mm_cmpeq_epi16(chars, _mm_set1_epi16('\t')));
        printable = _mm_or_si128(printable, _mm_cmpeq_epi16(chars, _mm_set1_epi16('\n')));
        printable = _mm_or_si128(printable, _mm_cmpeq_epi16(chars, _mm_set1_epi16('\r')));

        if ((USHORT)_mm_movemask_epi8(_mm_and_si128(zeroEven, printable)) == 0xffff)
        {
            if (MaxChars >= 8)
            {
                _mm_storeu_si128((__m128i*)Dest, chars);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[8];
                _mm_storeu_si128((__m128i*)temp, chars);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            return 8;
        }
#else
        uint16x8_t raw = vld1q_u16((const uint16_t*)Buffer);
        uint16x8_t chars = vshrq_n_u16(raw, 8);
        uint16x8_t zeroEven = vceqq_u16(vshlq_n_u16(chars, 8), raw);
        uint16x8_t printable = vandq_u16(
            vcgtq_u16(chars, vdupq_n_u16(0x1f)),
            vcltq_u16(chars, vdupq_n_u16(0x7f))
            );

        printable = vorrq_u16(printable, vceqq_u16(chars, vdupq_n_u16('\t')));
        printable = vorrq_u16(printable, vceqq_u16(chars, vdupq_n_u16('\n')));
        printable = vorrq_u16(printable, vceqq_u16(chars, vdupq_n_u16('\r')));

        if (vminvq_u16(vandq_u16(zeroEven, printable)) == 0xffff)
        {
            if (MaxChars >= 8)
            {
                vst1q_u16((uint16_t*)Dest, chars);
            }
            else if (MaxChars > 0)
            {
                WCHAR temp[8];
                vst1q_u16((uint16_t*)temp, chars);
                memcpy(Dest, temp, MaxChars * sizeof(WCHAR));
            }

            return 8;
        }
#endif
    }

    return 0;
}

static BOOLEAN PhpDecodeUtf8CodePoint(
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length,
    _Out_ PULONG CodePoint,
    _Out_ PULONG Bytes
    )
{
    BYTE byte;
    ULONG codePoint;
    ULONG bytes;

    if (!Length)
        return FALSE;

    byte = Buffer[0];

    if (byte < 0x80)
    {
        *CodePoint = byte;
        *Bytes = 1;
        return TRUE;
    }
    else if (byte >= 0xc2 && byte <= 0xdf)
    {
        bytes = 2;

        if (Length < bytes || !PhpIsUtf8ContinuationByte(Buffer[1]))
            return FALSE;

        codePoint = ((ULONG)(byte & 0x1f) << 6) | (Buffer[1] & 0x3f);
    }
    else if (byte >= 0xe0 && byte <= 0xef)
    {
        bytes = 3;

        if (Length < bytes ||
            !PhpIsUtf8ContinuationByte(Buffer[1]) ||
            !PhpIsUtf8ContinuationByte(Buffer[2]))
            return FALSE;

        if ((byte == 0xe0 && Buffer[1] < 0xa0) ||
            (byte == 0xed && Buffer[1] >= 0xa0))
            return FALSE;

        codePoint =
            ((ULONG)(byte & 0x0f) << 12) |
            ((ULONG)(Buffer[1] & 0x3f) << 6) |
            (Buffer[2] & 0x3f);
    }
    else if (byte >= 0xf0 && byte <= 0xf4)
    {
        bytes = 4;

        if (Length < bytes ||
            !PhpIsUtf8ContinuationByte(Buffer[1]) ||
            !PhpIsUtf8ContinuationByte(Buffer[2]) ||
            !PhpIsUtf8ContinuationByte(Buffer[3]))
            return FALSE;

        if ((byte == 0xf0 && Buffer[1] < 0x90) ||
            (byte == 0xf4 && Buffer[1] >= 0x90))
            return FALSE;

        codePoint =
            ((ULONG)(byte & 0x07) << 18) |
            ((ULONG)(Buffer[1] & 0x3f) << 12) |
            ((ULONG)(Buffer[2] & 0x3f) << 6) |
            (Buffer[3] & 0x3f);
    }
    else
    {
        return FALSE;
    }

    *CodePoint = codePoint;
    *Bytes = bytes;
    return TRUE;
}

BOOLEAN PhpSearchUtf8Strings(
    _In_ PPH_STRING_SEARCH_CONEXT Context,
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length
    )
{
    SIZE_T i;

    for (i = 0; i < Length;)
    {
        SIZE_T start;
        SIZE_T runBytes;
        SIZE_T convertBytes;
        ULONG characters;
        BOOLEAN hasNonAscii;

        start = i;
        runBytes = 0;
        convertBytes = 0;
        characters = 0;
        hasNonAscii = FALSE;

        while (i < Length)
        {
            ULONG codePoint;
            ULONG bytes;
            ULONG blockLimit;

            bytes = 0;
            if (Length - i >= 16 && PhCharIsPrintable[Buffer[i]])
            {
                if (NT_SUCCESS(RtlULongAdd(characters, 64, &blockLimit)))
                    bytes = PhpPrintableAsciiBlock(&Buffer[i], Length - i);
            }

            if (bytes)
            {
                if (characters < RTL_NUMBER_OF(Context->Buffer))
                    convertBytes = runBytes + min(bytes, RTL_NUMBER_OF(Context->Buffer) - characters);

                i += bytes;
                runBytes += bytes;
                characters += bytes;
                continue;
            }

            if (!PhpDecodeUtf8CodePoint(&Buffer[i], Length - i, &codePoint, &bytes))
                break;

            if (bytes == 1 && !PhCharIsPrintable[Buffer[i]])
                break;

            if (bytes != 1)
                hasNonAscii = TRUE;

            i += bytes;
            runBytes += bytes;
            characters++;

            if (characters <= RTL_NUMBER_OF(Context->Buffer))
                convertBytes = runBytes;
        }

        if (hasNonAscii && characters >= Context->MinimumLength)
        {
            PH_STRING_SEARCH_RESULT result;
            SIZE_T bytesInUtf16String;
            BOOLEAN isFinished;

            if (NT_SUCCESS(PhConvertUtf8ToUtf16Buffer(
                Context->Buffer,
                sizeof(Context->Buffer),
                &bytesInUtf16String,
                &Buffer[start],
                convertBytes
                )))
            {
                result.Encoding = PH_STRING_SEARCH_ENCODING_UTF8;
                result.Address = PTR_ADD_OFFSET(Buffer, start);
                result.Length = runBytes;
                result.String.Buffer = Context->Buffer;
                result.String.Length = bytesInUtf16String;

                isFinished = Context->Callback(&result, Context->CallbackContext);

                if (isFinished)
                    return TRUE;
            }
        }

        if (i == start)
            i++;
    }

    return FALSE;
}

BOOLEAN PhpSearchStrings(
    _In_ PPH_STRING_SEARCH_CONEXT Context,
    _In_reads_bytes_(Length) PBYTE Buffer,
    _In_ SIZE_T Length
    )
{
    BYTE byte = 0; // current byte
    BYTE byte1 = 0; // byte at position i-1
    BYTE byte2 = 0; // byte at position i-2
    BYTE byte3 = 0; // byte at position i-3
    PH_CHAR_TYPE charType = PhCharTypeNone;  // classification of byte
    PH_CHAR_TYPE charType1 = PhCharTypeNone; // classification of byte1
    PH_CHAR_TYPE charType2 = PhCharTypeNone; // classification of byte2
    PH_CHAR_TYPE charType3 = PhCharTypeNone; // classification of byte3
    PH_CHAR_PATTERN pattern = PhCharPatternNone;
    ULONG length = 0;

    for (SIZE_T i = 0; i < Length; i++)
    {
        BOOLEAN checkUTF8High = FALSE;

        // When idle, skip full SIMD blocks of NUL padding bytes. Any NUL byte
        // leaves pattern == PhCharPatternNone and length == 0, and >= 3 NUL
        // bytes fully determine the 3-byte history window.
        if (pattern == PhCharPatternNone && Length - i >= 16 && *(PULONG64 UNALIGNED)&Buffer[i] == 0)
        {
            SIZE_T zeroCount = PhpSkipZeroByteBlocks(&Buffer[i], Length - i);

            if (zeroCount)
            {
                byte1 = 0;
                byte2 = 0;
                byte3 = 0;
                charType1 = PhCharTypeNULL;
                charType2 = PhCharTypeNULL;
                charType3 = PhCharTypeNULL;
                i += zeroCount - 1;
                continue;
            }
        }

        // Once the ASCII pattern is established, a printable block cannot
        // change state. Keep the final three bytes for the scalar transition.
        if (pattern == PhCharPatternASCII &&
            charType1 == PhCharTypePrintable && charType2 == PhCharTypePrintable &&
            Length - i >= 16 && PhCharIsPrintable[Buffer[i]])
        {
            ULONG count = PhpPrintableAsciiBlock(&Buffer[i], Length - i);

            if (count)
            {
                ULONG copyCount = min(count, RTL_NUMBER_OF(Context->Buffer) - length);

                PhZeroExtendToUtf16Buffer((PSTR)&Buffer[i], copyCount, &Context->Buffer[length]);
                length += copyCount;
                byte1 = Buffer[i + count - 1];
                byte2 = Buffer[i + count - 2];
                byte3 = Buffer[i + count - 3];
                charType1 = PhCharTypePrintable;
                charType2 = PhCharTypePrintable;
                charType3 = PhCharTypePrintable;
                i += count - 1;
                continue;
            }
        }
        else if (pattern == PhCharPatternUnicode &&
                 charType1 == PhCharTypePrintable && charType2 == PhCharTypeNULL &&
                 Length - i >= 16 && Buffer[i] == 0 && PhCharIsPrintable[Buffer[i + 1]])
        {
            ULONG charsCount = PhpCopyUtf16AsciiBlock(
                &Buffer[i],
                Length - i,
                &Context->Buffer[length],
                RTL_NUMBER_OF(Context->Buffer) - length
                );

            if (charsCount)
            {
                ULONG bytesCount = charsCount * 2;

                length += min(charsCount, RTL_NUMBER_OF(Context->Buffer) - length);
                byte1 = Buffer[i + bytesCount - 1];
                byte2 = 0;
                byte3 = Buffer[i + bytesCount - 3];
                charType1 = PhCharTypePrintable;
                charType2 = PhCharTypeNULL;
                charType3 = PhCharTypePrintable;
                i += bytesCount - 1;
                continue;
            }
        }

        byte = Buffer[i];

        // Classify the current byte.
        // Only check for UTF-16 high bytes when extended character sets is
        // enabled and NOT preceded by UTF-16 high or NULL. This prevents
        // misclassifying low bytes in UTF-16 sequences as high bytes.

        if (Context->ExtendedCharSet &&
            charType1 != PhCharTypeUTF16High &&
            charType1 != PhCharTypeNULL)
        {
            checkUTF8High = TRUE;
        }

        charType = (PH_CHAR_TYPE)PhpCharTypeTable[Context->ExtendedCharSet ? 1 : 0][byte];

        if (charType == PhCharTypeUTF16High && !checkUTF8High)
            charType = PhCharTypeNone;

        // Pattern: [Printable][Printable][Printable] - ANSI string detection
        if (charType2 == PhCharTypePrintable &&
            charType1 == PhCharTypePrintable &&
            charType == PhCharTypePrintable)
        {
            if (pattern == PhCharPatternNone)
            {
                assert(length == 0);
                pattern = PhCharPatternASCII;
                Context->Buffer[length++] = byte2;
                Context->Buffer[length++] = byte1;
                Context->Buffer[length++] = byte;
            }
            else if (pattern == PhCharPatternASCII)
            {
                if (length < RTL_NUMBER_OF(Context->Buffer))
                    Context->Buffer[length++] = byte;
            }
            else if (length >= Context->MinimumLength)
            {
                goto CreateResult;
            }
            else
            {
                length = 0;
                pattern = PhCharPatternNone;
            }
        }
        // Pattern: [Printable][NULL][Printable] - ASCII-Unicode string detection
        else if (charType2 == PhCharTypePrintable &&
                 charType1 == PhCharTypeNULL &&
                 charType == PhCharTypePrintable)
        {
            if (pattern == PhCharPatternNone)
            {
                assert(length == 0);
                pattern = PhCharPatternUnicode;
                Context->Buffer[length++] = byte2;
                Context->Buffer[length++] = byte;
            }
            else if (pattern == PhCharPatternUnicode)
            {
                if (length < RTL_NUMBER_OF(Context->Buffer))
                    Context->Buffer[length++] = byte;
            }
            else if (length >= Context->MinimumLength)
            {
                goto CreateResult;
            }
            else
            {
                length = 0;
                pattern = PhCharPatternNone;
            }
        }
        // Pattern: [NULL][Printable][NULL] - ASCII-Unicode continuation
        // Handles the NULL between printable characters in ASCII-Unicode strings
        else if (pattern == PhCharPatternUnicode &&
                 charType2 == PhCharTypeNULL &&
                 charType1 == PhCharTypePrintable &&
                 charType == PhCharTypeNULL)
        {
            NOTHING; // Keep tracking, waiting for next printable or UTF-16 high byte
        }
        // Pattern: [NULL][Printable][NULL][None] - ASCII-Unicode to UTF-16 BMP transition
        // Handles transition point where ASCII-Unicode meets UTF-16 BMP
        else if (pattern == PhCharPatternUnicode &&
                 charType3 == PhCharTypeNULL &&
                 charType2 == PhCharTypePrintable &&
                 charType1 == PhCharTypeNULL &&
                 charType == PhCharTypeNone)
        {
            NOTHING; // Keep tracking, next byte should be UTF-16 high byte
        }
        // Pattern: [UTF16High|NULL][!UTF16High][UTF16High] - UTF-16 BMP character detection
        // Detects UTF-16 characters: [low_byte][high_byte]
        else if ((charType2 == PhCharTypeUTF16High || charType2 == PhCharTypeNULL) &&
                 charType1 != PhCharTypeUTF16High &&
                 charType == PhCharTypeUTF16High)
        {
            if (pattern == PhCharPatternNone)
            {
                assert(length == 0);
                pattern = PhCharPatternUnicode;
                Context->Buffer[length++] = MAKEWORD(byte1, byte);
            }
            else if (pattern == PhCharPatternUnicode)
            {
                if (length < RTL_NUMBER_OF(Context->Buffer))
                    Context->Buffer[length++] = MAKEWORD(byte1, byte);
            }
            else if (length >= Context->MinimumLength)
            {
                goto CreateResult;
            }
            else
            {
                length = 0;
                pattern = PhCharPatternNone;
            }
        }
        // Pattern: [UTF16High|NULL][!UTF16High][UTF16High][!UTF16High] - UTF-16 BMP continuation
        // Handles the low byte of the next character in a UTF-16 sequence
        else if (pattern == PhCharPatternUnicode &&
                 (charType3 == PhCharTypeUTF16High || charType3 == PhCharTypeNULL) &&
                 charType2 != PhCharTypeUTF16High &&
                 charType1 == PhCharTypeUTF16High &&
                 charType != PhCharTypeUTF16High)
        {
            NOTHING; // Keep tracking, waiting for next UTF-16 high byte
        }
        // Pattern: [!UTF16High][UTF16High][Printable][NULL] - UTF-16 BMP to ASCII-Unicode transition
        // Handles transition from UTF-16 BMP back to ASCII-Unicode
        else if (pattern == PhCharPatternUnicode &&
                 charType3 != PhCharTypeUTF16High &&
                 charType2 == PhCharTypeUTF16High &&
                 charType1 == PhCharTypePrintable &&
                 charType == PhCharTypeNULL)
        {
            if (length < RTL_NUMBER_OF(Context->Buffer))
                Context->Buffer[length++] = byte1;
        }
        else if (pattern != PhCharPatternNone &&
                 length >= Context->MinimumLength)
        {
            goto CreateResult;
        }
        else
        {
            length = 0;
            pattern = PhCharPatternNone;
        }

        goto AfterCreateResult;

CreateResult:
        {
            PH_STRING_SEARCH_RESULT result;
            ULONG lengthInBytes;
            ULONG bias;
            BOOLEAN isWide;
            BOOLEAN isFinished;

            lengthInBytes = length;
            bias = (charType == PhCharTypePrintable);
            isWide = (pattern != PhCharPatternASCII);

            if (isWide)
            {
                lengthInBytes *= 2;
            }

            result.Encoding = isWide ? PH_STRING_SEARCH_ENCODING_UTF16 : PH_STRING_SEARCH_ENCODING_ANSI;
            result.Address = PTR_ADD_OFFSET(Buffer, i - bias - lengthInBytes);
            result.Length = lengthInBytes;
            result.String.Buffer = Context->Buffer;
            result.String.Length = min(length, RTL_NUMBER_OF(Context->Buffer)) * sizeof(WCHAR);

            isFinished = Context->Callback(&result, Context->CallbackContext);

            pattern = PhCharPatternNone;
            length = 0;

            if (isFinished)
                return TRUE;
        }
AfterCreateResult:

        byte3 = byte2;
        byte2 = byte1;
        byte1 = byte;
        charType3 = charType2;
        charType2 = charType1;
        charType1 = charType;
    }

    return FALSE;
}

NTSTATUS PhSearchStrings(
    _In_ ULONG MinimumLength,
    _In_ BOOLEAN ExtendedCharSet,
    _In_ PPH_STRING_SEARCH_NEXT_BUFFER NextBuffer,
    _In_ PPH_STRING_SEARCH_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    PPH_STRING_SEARCH_CONEXT context;
    PVOID buffer;
    SIZE_T length;

    if (!MinimumLength)
        return STATUS_INVALID_PARAMETER;

    PhpInitializeCharTypeTable();

    context = PhAllocateZero(sizeof(PH_STRING_SEARCH_CONEXT));
    context->MinimumLength = MinimumLength;
    context->ExtendedCharSet = ExtendedCharSet;
    context->Callback = Callback;
    context->CallbackContext = Context;

    buffer = NULL;
    length = 0;

    __try
    {
        while (NT_SUCCESS(status = NextBuffer(&buffer, &length, Context)))
        {
            if (!length)
                break;
    
            if (PhpSearchUtf8Strings(context, buffer, length))
                break;
    
            if (PhpSearchStrings(context, buffer, length))
                break;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

    PhFree(context);

    return status;
}
