/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2019-2026
 *
 */

#include <phbase.h>
#include <ntintsafe.h>
#include <ntstrsafe.h>
#include <phintrnl.h>
#include <phintrin.h>
#include <phnative.h>
#include <circbuf.h>
#include <thirdparty.h>

#include <trace.h>

#ifndef PH_NATIVE_STRING_CONVERSION
#define PH_NATIVE_STRING_CONVERSION 1
#endif

#ifndef PH_NATIVE_STRING_IN_STRING
#define PH_NATIVE_STRING_IN_STRING 1
#endif

#ifndef PH_NATIVE_NAME_WILDCARDS
#define PH_NATIVE_NAME_WILDCARDS 1
#endif

/**
 * Determines the length of the specified string, in characters.
 *
 * \param String The null-terminated string. The pointer does not need to be aligned.
 * \return The number of characters in the string, excluding the null terminator.
 */
SIZE_T PhCountStringZ(
    _In_ PCWSTR PH_RESTRICT String
    )
{
    // Misaligned (odd address) WCHAR loads are undefined behavior (and can fault with strict alignment checking),
    // aligned WCHAR/SIMD vector loads rely on alignment to never straddle a page boundary. (dmex)

    if (!IS_ALIGNED(String, sizeof(WCHAR)))
    {
        const UCHAR* p = (const UCHAR*)String;
        SIZE_T length = 0;

        // The terminator is a pair of zero bytes at an even offset from the start,
        // so a zero high byte (e.g. L'A' = 41 00) won't stop it. (dmex)

        while (p[0] || p[1])
        {
            p += sizeof(WCHAR);
            length++;
        }

        return length;
    }

    // String is WCHAR-aligned from here, so every 16-bit vector lane lines up with
    // exactly one character. Each SIMD tier rounds down to its vector size and masks
    // off the leading lanes before String ("unaligned != 0"), then continues with
    // aligned loads that never cross a page boundary. (dmex)

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512)
    {
        PWSTR p;
        ULONG unaligned;
        __m512i b;
        __m512i z;
        ULONG mask;
        ULONG index;

        // The scan is length-agnostic, so the usual "only go 512-bit on large
        // buffers" gate cannot be applied here. Loads stay 64-byte aligned so
        // the scan never reads across a page boundary.
        p = (PWSTR)((ULONG_PTR)String & ~(ULONG_PTR)0x3f);
        unaligned = (ULONG)((ULONG_PTR)String & 0x3f);
        z = _mm512_setzero_si512();

        if (unaligned != 0)
        {
            b = _mm512_loadu_si512((void const*)p);

            // One mask bit per 16-bit lane, so the leading characters that
            // precede String are discarded in lanes rather than in bytes.
            mask = (ULONG)_mm512_cmpeq_epi16_mask(b, z) >> (unaligned / sizeof(WCHAR));

            if (_BitScanForward(&index, mask))
            {
                _mm256_zeroupper();
                return index;
            }

            p += 64 / sizeof(WCHAR);
        }

        while (TRUE)
        {
            b = _mm512_load_si512((void const*)p);
            mask = (ULONG)_mm512_cmpeq_epi16_mask(b, z);

            if (_BitScanForward(&index, mask))
            {
                _mm256_zeroupper();
                return (SIZE_T)(p - String) + index;
            }

            p += 64 / sizeof(WCHAR);
        }
    }
    else
#endif
    if (PhHasAVX)
    {
        PWSTR p;
        ULONG unaligned;
        __m256i b;
        __m256i z;
        ULONG mask;
        ULONG index;

        p = (PWSTR)((ULONG_PTR)String & ~0x1f);
        unaligned = (ULONG_PTR)String & 0x1f;
        z = _mm256_setzero_si256();

        if (unaligned != 0)
        {
            b = _mm256_loadu_si256((__m256i const*)p);
            b = _mm256_cmpeq_epi16(b, z);
            mask = (ULONG)_mm256_movemask_epi8(b) >> unaligned;

            if (_BitScanForward(&index, mask))
            {
                _mm256_zeroupper();
                return index / sizeof(WCHAR);
            }

            p += 32 / sizeof(WCHAR);
        }

        while (TRUE)
        {
            b = _mm256_load_si256((__m256i const*)p);
            b = _mm256_cmpeq_epi16(b, z);
            mask = _mm256_movemask_epi8(b);

            if (_BitScanForward(&index, mask))
            {
                _mm256_zeroupper();
                return (SIZE_T)(p - String) + index / sizeof(WCHAR);
            }

            p += 32 / sizeof(WCHAR);
        }
    }
    else
#endif
    if (PhHasIntrinsics)
    {
        PWSTR p;
        ULONG unaligned;
        PH_INT128 b;
        PH_INT128 z;
        ULONG mask;
        ULONG index;

        p = (PWSTR)((ULONG_PTR)String & ~0xf);
        unaligned = (ULONG_PTR)String & 0xf;
        z = PhSetZeroINT128();

        if (unaligned != 0)
        {
            b = PhLoadINT128U((PLONG)p);
            b = PhCompareEqINT128by16(b, z);
            mask = PhMoveMaskINT128by8(b) >> unaligned;

            if (_BitScanForward(&index, mask))
            {
                return index / sizeof(WCHAR);
            }

            p += 16 / sizeof(WCHAR);
        }

        while (TRUE)
        {
            b = PhLoadINT128((PLONG)p);
            b = PhCompareEqINT128by16(b, z);
            mask = PhMoveMaskINT128by8(b);

            if (_BitScanForward(&index, mask))
            {
                return (SIZE_T)(p - String) + index / sizeof(WCHAR);
            }

            p += 16 / sizeof(WCHAR);
        }
    }
    else
    {
        return wcslen(String);
    }
}

/**
 * Allocates space for and copies a byte string.
 *
 * \param String The string to duplicate.
 * \return The new string, which can be freed using PhFree().
 */
_Use_decl_annotations_
PSTR PhDuplicateBytesZ(
    _In_ PCSTR String
    )
{
    PSTR newString;
    SIZE_T length;

    length = strlen(String) + sizeof(ANSI_NULL); // include the null terminator

    newString = PhAllocate(length);
    memcpy(newString, String, length);

    return newString;
}

/**
 * Allocates space for and copies a byte string.
 *
 * \param String The string to duplicate.
 * \return The new string, which can be freed using PhFree(), or NULL if storage could not be allocated.
 */
_Use_decl_annotations_
PSTR PhDuplicateBytesZSafe(
    _In_ PCSTR String
    )
{
    PSTR newString;
    SIZE_T length;

    length = strlen(String) + sizeof(ANSI_NULL); // include the null terminator

    newString = PhAllocateSafe(length);

    if (!newString)
        return NULL;

    memcpy(newString, String, length);

    return newString;
}

/**
 * Allocates space for and copies a 16-bit string.
 *
 * \param String The string to duplicate.
 *
 * \return The new string, which can be freed using PhFree().
 */
_Use_decl_annotations_
PWSTR PhDuplicateStringZ(
    _In_ PCWSTR String
    )
{
    PWSTR newString;
    SIZE_T length;

    length = PhCountStringZ(String) * sizeof(WCHAR) + sizeof(UNICODE_NULL); // include the null terminator

    newString = PhAllocate(length);
    memcpy(newString, String, length);

    return newString;
}

/**
 * Copies a string with optional null termination and a maximum number of characters.
 *
 * \param InputBuffer A pointer to the input string.
 * \param InputCount The maximum number of characters to copy, not including the null terminator.
 * Specify SIZE_MAX for a NUL-terminated input.
 * \param OutputBuffer A pointer to the output buffer.
 * \param OutputCount The number of characters in the output buffer, including the null terminator.
 * \param ReturnCount A variable which receives the number of characters required to contain the
 * input string, including the null terminator. On success, this variable contains
 * the number of characters written to the output buffer.
 * \return STATUS_SUCCESS on success or STATUS_BUFFER_TOO_SMALL for insufficient space.
 * \remarks The function stops copying when it encounters the first null character in the input
 * string. It will also stop copying when it reaches the character count specified in \a InputCount,
 * if \a InputCount is not SIZE_MAX.
 */
NTSTATUS PhCopyBytesZ(
    _In_ PCSTR PH_RESTRICT InputBuffer,
    _In_ SIZE_T InputCount,
    _Out_writes_opt_z_(OutputCount) PSTR PH_RESTRICT OutputBuffer,
    _In_ SIZE_T OutputCount,
    _Out_opt_ PSIZE_T ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T i;

    // Determine the length of the input string.

    if (InputCount != SIZE_MAX)
    {
        // Use an inline loop for short counts below the CRT's 32-element SIMD threshold.
        // Test via bitmask rather than '< 32' to avoid a spurious /Qspectre lfence before the CRT call.
        if ((InputCount & ~(SIZE_T)31) == 0)
        {
            i = 0;

            while (i < InputCount && InputBuffer[i])
                i++;
        }
        else
        {
            i = strnlen(InputBuffer, InputCount);
        }
    }
    else
    {
        i = strlen(InputBuffer);
    }

    // Copy the string if there is enough room.

    if (OutputBuffer && OutputCount >= i + sizeof(ANSI_NULL)) // need one character for null terminator
    {
        memcpy(OutputBuffer, InputBuffer, i);
        OutputBuffer[i] = ANSI_NULL;
        status = STATUS_SUCCESS;
    }
    else
    {
        status = STATUS_BUFFER_TOO_SMALL;
    }

    if (ReturnCount)
    {
        *ReturnCount = i + sizeof(ANSI_NULL);
    }

    return status;
}

/**
 * Copies a string with optional null termination and a maximum number of characters.
 *
 * \param InputBuffer A pointer to the input string.
 * \param InputCount The maximum number of characters to copy, not including the null terminator.
 * Specify SIZE_MAX for a NUL-terminated input.
 * \param OutputBuffer A pointer to the output buffer.
 * \param OutputCount The number of characters in the output buffer, including the null terminator.
 * \param ReturnCount A variable which receives the number of characters required to contain the
 * input string, including the null terminator. On success, this variable contains
 * the number of characters written to the output buffer. On overflow, it receives SIZE_MAX.
 * \return STATUS_SUCCESS on success, STATUS_BUFFER_TOO_SMALL for insufficient space, or STATUS_INTEGER_OVERFLOW.
 * \remarks The function stops copying when it encounters the first null character in the input
 * string. It will also stop copying when it reaches the character count specified in \a InputCount,
 * if \a InputCount is not SIZE_MAX.
 */
NTSTATUS PhCopyStringZ(
    _In_ PCWSTR PH_RESTRICT InputBuffer,
    _In_ SIZE_T InputCount,
    _Out_writes_opt_z_(OutputCount) PWSTR PH_RESTRICT OutputBuffer,
    _In_ SIZE_T OutputCount,
    _Out_opt_ PSIZE_T ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T i;
    SIZE_T inputBytes;
    SIZE_T requiredBytes;
    SIZE_T requiredCount;

    // Determine the length of the input string.

    if (InputCount != SIZE_MAX)
    {
        // Use an inline loop for short counts below the CRT's 32-element SIMD threshold.
        // Test via bitmask rather than '< 32' to avoid a spurious /Qspectre lfence before the CRT call.
        if ((InputCount & ~(SIZE_T)31) == 0)
        {
            i = 0;

            while (i < InputCount && InputBuffer[i])
                i++;
        }
        else
        {
            i = wcsnlen(InputBuffer, InputCount);
        }
    }
    else
    {
        i = PhCountStringZ(InputBuffer);
    }

    // Ensure the terminated UTF-16 string fits in a SIZE_T byte count.

    status = RtlSizeTMult(i, sizeof(WCHAR), &inputBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    status = RtlSizeTAdd(inputBytes, sizeof(UNICODE_NULL), &requiredBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    requiredCount = requiredBytes / sizeof(WCHAR);

    if (OutputBuffer && OutputCount >= requiredCount)
    {
        RtlCopyMemory(OutputBuffer, InputBuffer, inputBytes);
        OutputBuffer[i] = UNICODE_NULL;
        status = STATUS_SUCCESS;
    }
    else
    {
        status = STATUS_BUFFER_TOO_SMALL;
    }

CleanupExit:
    if (ReturnCount)
    {
        *ReturnCount = requiredCount;
    }

    return status;
}

/**
 * Copies a string with optional null termination and a maximum number of characters.
 *
 * \param InputBuffer A pointer to the input string.
 * \param InputCount The maximum number of characters to copy, not including the null terminator.
 * Specify SIZE_MAX for a NUL-terminated input.
 * \param OutputBuffer A pointer to the output buffer.
 * \param OutputCount The number of characters in the output buffer, including the null terminator.
 * \param ReturnCount A variable which receives the number of characters required to contain the
 * input string, including the null terminator. On success, this variable contains
 * the number of characters written to the output buffer. On overflow, it receives SIZE_MAX.
 * \return STATUS_SUCCESS on success, STATUS_BUFFER_TOO_SMALL for insufficient space, or STATUS_INTEGER_OVERFLOW.
 * \remarks The function stops copying when it encounters the first null character in the input
 * string. It will also stop copying when it reaches the character count specified in \a InputCount,
 * if \a InputCount is not SIZE_MAX.
 */
NTSTATUS PhCopyStringZFromBytes(
    _In_ PCSTR InputBuffer,
    _In_ SIZE_T InputCount,
    _Out_writes_opt_z_(OutputCount) PWSTR OutputBuffer,
    _In_ SIZE_T OutputCount,
    _Out_opt_ PSIZE_T ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T i;
    SIZE_T inputBytes;
    SIZE_T requiredBytes;
    SIZE_T requiredCount;

    // Determine the length of the input string.

    if (InputCount != SIZE_MAX)
    {
        // Use an inline loop for short counts below the CRT's 32-element SIMD threshold.
        // Test via bitmask rather than '< 32' to avoid a spurious /Qspectre lfence before the CRT call.
        if ((InputCount & ~(SIZE_T)31) == 0)
        {
            i = 0;

            while (i < InputCount && InputBuffer[i])
                i++;
        }
        else
        {
            i = strnlen(InputBuffer, InputCount);
        }
    }
    else
    {
        i = strlen(InputBuffer);
    }

    // Ensure the terminated UTF-16 string fits in a SIZE_T byte count.

    status = RtlSizeTMult(i, sizeof(WCHAR), &inputBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    status = RtlSizeTAdd(inputBytes, sizeof(UNICODE_NULL), &requiredBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    requiredCount = requiredBytes / sizeof(WCHAR);

    if (OutputBuffer && OutputCount >= requiredCount)
    {
        PhZeroExtendToUtf16Buffer(InputBuffer, i, OutputBuffer);
        OutputBuffer[i] = UNICODE_NULL;
        status = STATUS_SUCCESS;
    }
    else
    {
        status = STATUS_BUFFER_TOO_SMALL;
    }

CleanupExit:
    if (ReturnCount)
    {
        *ReturnCount = requiredCount;
    }

    return status;
}

/**
 * Copies a string with optional null termination and a maximum number of characters.
 *
 * \param InputBuffer A pointer to the input string.
 * \param InputCount The maximum number of characters to copy, not including the null terminator.
 * Specify SIZE_MAX for a NUL-terminated input.
 * \param OutputBuffer A pointer to the output buffer.
 * \param OutputCount The number of characters in the output buffer, including the null terminator.
 * \param ReturnCount A variable which receives the number of characters required to contain the
 * input string, including the null terminator. On success, this variable contains
 * the number of characters written to the output buffer.
 * \return STATUS_SUCCESS on success, STATUS_BUFFER_TOO_SMALL for insufficient space, or a conversion error.
 * \remarks The function stops copying when it encounters the first null character in the input
 * string. It will also stop copying when it reaches the character count specified in \a InputCount,
 * if \a InputCount is not SIZE_MAX.
 */
NTSTATUS PhCopyStringZFromMultiByte(
    _In_ PCSTR InputBuffer,
    _In_ SIZE_T InputCount,
    _Out_writes_opt_z_(OutputCount) PWSTR OutputBuffer,
    _In_ SIZE_T OutputCount,
    _Out_opt_ PSIZE_T ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T i;
    ULONG inputBytes;
    ULONG unicodeBytes;
    SIZE_T requiredBytes;
    SIZE_T requiredCount;

    // Determine the length of the input string.

    if (InputCount != SIZE_MAX)
    {
        // Use an inline loop for short counts below the CRT's 32-element SIMD threshold.
        // Test via bitmask rather than '< 32' to avoid a spurious /Qspectre lfence before the CRT call.
        if ((InputCount & ~(SIZE_T)31) == 0)
        {
            i = 0;

            while (i < InputCount && InputBuffer[i])
                i++;
        }
        else
        {
            i = strnlen(InputBuffer, InputCount);
        }
    }
    else
    {
        i = strlen(InputBuffer);
    }

    status = RtlSizeTToULong(i, &inputBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    // Determine the length of the output string.

    status = RtlMultiByteToUnicodeSize(
        &unicodeBytes,
        InputBuffer,
        inputBytes
        );

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    status = RtlSizeTAdd(unicodeBytes, sizeof(UNICODE_NULL), &requiredBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    requiredCount = requiredBytes / sizeof(WCHAR);

    // Convert the string to Unicode if there is enough room.

    if (OutputBuffer && OutputCount >= requiredCount)
    {
        status = RtlMultiByteToUnicodeN(
            OutputBuffer,
            unicodeBytes,
            NULL,
            InputBuffer,
            inputBytes
            );

        if (NT_SUCCESS(status))
        {
            // RtlMultiByteToUnicodeN doesn't null terminate the string.
            *(PWCHAR)PTR_ADD_OFFSET(OutputBuffer, unicodeBytes) = UNICODE_NULL;
        }
    }
    else
    {
        status = STATUS_BUFFER_TOO_SMALL;
    }

CleanupExit:
    if (ReturnCount)
    {
        *ReturnCount = requiredCount;
    }

    return status;
}

/**
 * Copies a UTF-8 encoded string to a wide-character (UTF-16) string buffer.
 *
 * \param InputBuffer Pointer to the input UTF-8 string buffer.
 * \param InputCount Maximum bytes to scan up to the first NUL, or SIZE_MAX for a NUL-terminated string.
 * \param OutputBuffer Pointer to the output wide-character string buffer. Can be NULL if OutputCount is 0.
 * \param OutputCount Size, in characters, of the output buffer.
 * \param ReturnCount Optional pointer to receive the required character count including the terminator, or SIZE_MAX if sizing fails.
 * \return NTSTATUS Successful or errant status.
 * \remarks The output buffer is null-terminated on success.
 */
NTSTATUS PhCopyStringZFromUtf8(
    _In_ PCSTR InputBuffer,
    _In_ SIZE_T InputCount,
    _Out_writes_opt_z_(OutputCount) PWSTR OutputBuffer,
    _In_ SIZE_T OutputCount,
    _Out_opt_ PSIZE_T ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T i;
    ULONG inputBytes;
    ULONG unicodeBytes;
    SIZE_T requiredBytes;
    SIZE_T requiredCount;

    // Determine the length of the input string.

    if (InputCount != SIZE_MAX)
    {
        // Use an inline loop for short counts below the CRT's 32-element SIMD threshold.
        // Test via bitmask rather than '< 32' to avoid a spurious /Qspectre lfence before the CRT call.
        if ((InputCount & ~(SIZE_T)31) == 0)
        {
            i = 0;

            while (i < InputCount && InputBuffer[i])
                i++;
        }
        else
        {
            i = strnlen(InputBuffer, InputCount);
        }
    }
    else
    {
        i = strlen(InputBuffer);
    }

    status = RtlSizeTToULong(i, &inputBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    // Determine the length of the output string.

    status = RtlUTF8ToUnicodeN(
        NULL,
        0,
        &unicodeBytes,
        InputBuffer,
        inputBytes
        );

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    status = RtlSizeTAdd(unicodeBytes, sizeof(UNICODE_NULL), &requiredBytes);

    if (!NT_SUCCESS(status))
    {
        requiredCount = SIZE_MAX;
        goto CleanupExit;
    }

    requiredCount = requiredBytes / sizeof(WCHAR);

    // Convert the string to Unicode if there is enough room.

    if (OutputBuffer && OutputCount >= requiredCount)
    {
        status = RtlUTF8ToUnicodeN(
            OutputBuffer,
            unicodeBytes,
            NULL,
            InputBuffer,
            inputBytes
            );

        if (NT_SUCCESS(status))
        {
            // RtlUTF8ToUnicodeN doesn't null terminate the string.
            *(PWCHAR)PTR_ADD_OFFSET(OutputBuffer, unicodeBytes) = UNICODE_NULL;
        }
    }
    else
    {
        status = STATUS_BUFFER_TOO_SMALL;
    }

CleanupExit:
    if (ReturnCount)
    {
        *ReturnCount = requiredCount;
    }

    return status;
}

/**
 * Compares the remaining digits of two natural-order string components.
 *
 * \param A The first string component.
 * \param B The second string component.
 * \return A signed value indicating the ordering of \a A and \a B.
 */
FORCEINLINE LONG PhpCompareRightNatural(
    _In_ PCWSTR A,
    _In_ PCWSTR B
    )
{
    LONG bias = 0;

    for (; ; A++, B++)
    {
        if (!PhIsDigitCharacter(*A) && !PhIsDigitCharacter(*B))
        {
            return bias;
        }
        else if (!PhIsDigitCharacter(*A))
        {
            return -1;
        }
        else if (!PhIsDigitCharacter(*B))
        {
            return 1;
        }
        else if (*A < *B)
        {
            if (bias == 0)
                bias = -1;
        }
        else if (*A > *B)
        {
            if (bias == 0)
                bias = 1;
        }
        else if (!*A && !*B)
        {
            return bias;
        }
    }

    return 0;
}

/**
 * Compares corresponding digits in two natural-order string components.
 *
 * \param A The first string component.
 * \param B The second string component.
 * \return A signed value indicating the ordering of \a A and \a B.
 */
FORCEINLINE LONG PhpCompareLeftNatural(
    _In_ PCWSTR A,
    _In_ PCWSTR B
    )
{
    for (; ; A++, B++)
    {
        if (!PhIsDigitCharacter(*A) && !PhIsDigitCharacter(*B))
        {
            return 0;
        }
        else if (!PhIsDigitCharacter(*A))
        {
            return -1;
        }
        else if (!PhIsDigitCharacter(*B))
        {
            return 1;
        }
        else if (*A < *B)
        {
            return -1;
        }
        else if (*A > *B)
        {
            return 1;
        }
    }

    return 0;
}

/**
 * Compares two null-terminated strings using natural ordering.
 *
 * \param A The first string.
 * \param B The second string.
 * \param IgnoreCase TRUE to perform a case-insensitive comparison, otherwise FALSE.
 * \return A signed value indicating the ordering of \a A and \a B.
 */
FORCEINLINE LONG PhpCompareStringZNatural(
    _In_ PCWSTR A,
    _In_ PCWSTR B,
    _In_ BOOLEAN IgnoreCase
    )
{
    /*  strnatcmp.c -- Perform 'natural order' comparisons of strings in C.
        Copyright (C) 2000, 2004 by Martin Pool <mbp sourcefrog net>

        This software is provided 'as-is', without any express or implied
        warranty.  In no event will the authors be held liable for any damages
        arising from the use of this software.

        Permission is granted to anyone to use this software for any purpose,
        including commercial applications, and to alter it and redistribute it
        freely, subject to the following restrictions:

        1. The origin of this software must not be misrepresented; you must not
         claim that you wrote the original software. If you use this software
         in a product, an acknowledgment in the product documentation would be
         appreciated but is not required.
        2. Altered source versions must be plainly marked as such, and must not be
         misrepresented as being the original software.
        3. This notice may not be removed or altered from any source distribution.

        This code has been modified for System Informer.
     */

    ULONG ai, bi;
    WCHAR ca, cb;
    LONG result;
    BOOLEAN fractional;

    ai = 0;
    bi = 0;

    while (TRUE)
    {
        ca = A[ai];
        cb = B[bi];

        /* Skip over leading spaces. */

        while (ca == ' ')
            ca = A[++ai];

        while (cb == ' ')
            cb = B[++bi];

        /* Process run of digits. */
        if (PhIsDigitCharacter(ca) && PhIsDigitCharacter(cb))
        {
            fractional = (ca == '0' || cb == '0');

            if (fractional)
            {
                if ((result = PhpCompareLeftNatural(A + ai, B + bi)) != 0)
                    return result;
            }
            else
            {
                if ((result = PhpCompareRightNatural(A + ai, B + bi)) != 0)
                    return result;
            }

            while (PhIsDigitCharacter(A[ai]))
                ai++;
            while (PhIsDigitCharacter(B[bi]))
                bi++;

            continue;
        }

        if (!ca && !cb)
        {
            /* Strings are considered the same. */
            return 0;
        }

        if (IgnoreCase)
        {
            ca = PhUpcaseUnicodeChar(ca);
            cb = PhUpcaseUnicodeChar(cb);
        }

        if (ca < cb)
            return -1;
        else if (ca > cb)
            return 1;

        ai++;
        bi++;
    }
}

/**
 * Compares two strings in natural sort order.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 * \param IgnoreCase TRUE to perform a case-insensitive comparison, otherwise FALSE.
 * \return A value less than zero if \a String1 is less than \a String2, a value greater than zero if
 * \a String1 is greater than \a String2, or zero if the strings are equal.
 */
LONG PhCompareStringZNatural(
    _In_ PCWSTR String1,
    _In_ PCWSTR String2,
    _In_ BOOLEAN IgnoreCase
    )
{
    return PhpCompareStringZNatural(String1, String2, IgnoreCase);
}

/**
 * Compares two strings.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 * \param IgnoreCase TRUE to perform a case-insensitive comparison, otherwise FALSE.
 * \return A value less than zero if \a String1 is less than \a String2, a value greater than zero if
 * \a String1 is greater than \a String2, or zero if the strings are equal.
 */
LONG PhCompareStringRef(
    _In_ PCPH_STRINGREF PH_RESTRICT String1,
    _In_ PCPH_STRINGREF PH_RESTRICT String2,
    _In_ BOOLEAN IgnoreCase
    )
{
    SIZE_T l1;
    SIZE_T l2;
    PWCHAR PH_RESTRICT s1;
    PWCHAR PH_RESTRICT s2;
    WCHAR c1;
    WCHAR c2;
    PWCHAR end;

    // Note: this function assumes that the difference between the lengths of the two strings can
    // fit inside a LONG.

    l1 = String1->Length;
    l2 = String2->Length;
    assert(!(l1 & 1));
    assert(!(l2 & 1));
    s1 = String1->Buffer;
    s2 = String2->Buffer;

    if (PhHasIntrinsics)
    {
        SIZE_T commonLength = l1 <= l2 ? l1 : l2;

#ifndef _ARM64_
        if (PhHasAVX)
        {
            SIZE_T remaining = commonLength;
            SIZE_T length;

#ifdef _WIN64
            // On a mismatch the scalar tail resumes from s1/s2, so the 512-bit
            // tier only has to leave those pointers correct; the untouched
            // bytes fall through to the AVX2 tier below.
            if (PhHasAVX512 && remaining >= 256)
            {
                SIZE_T length64 = remaining / 64;

                remaining &= 63;

                if (IgnoreCase)
                {
                    do
                    {
                        __m512i b1 = _mm512_loadu_si512((void const*)s1);
                        __m512i b2 = _mm512_loadu_si512((void const*)s2);

                        // SIMD uppercase conversion
                        __m512i ub1 = PhUppercaseLatin1INT512by16(b1);
                        __m512i ub2 = PhUppercaseLatin1INT512by16(b2);

                        if (_mm512_cmpeq_epi16_mask(ub1, ub2) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            goto CompareCharacters;
                        }

                        s1 += 64 / sizeof(WCHAR);
                        s2 += 64 / sizeof(WCHAR);
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
                else
                {
                    do
                    {
                        __m512i b1 = _mm512_loadu_si512((void const*)s1);
                        __m512i b2 = _mm512_loadu_si512((void const*)s2);

                        if (_mm512_cmpeq_epi16_mask(b1, b2) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            goto CompareCharacters;
                        }

                        s1 += 64 / sizeof(WCHAR);
                        s2 += 64 / sizeof(WCHAR);
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
            }
#endif

            length = remaining / 32;

            if (length != 0)
            {
                if (IgnoreCase)
                {
                    do
                    {
                        __m256i b1 = _mm256_loadu_si256((__m256i const*)s1);
                        __m256i b2 = _mm256_loadu_si256((__m256i const*)s2);

                        // SIMD uppercase conversion
                        __m256i ub1 = PhUppercaseLatin1INT256by16(b1);
                        __m256i ub2 = PhUppercaseLatin1INT256by16(b2);

                        // Compare uppercased values
                        __m256i cmp = _mm256_cmpeq_epi16(ub1, ub2);
                        if ((ULONG)_mm256_movemask_epi8(cmp) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            goto CompareCharacters;
                        }

                        s1 += 32 / sizeof(WCHAR);
                        s2 += 32 / sizeof(WCHAR);
                    } while (--length != 0);

                    _mm256_zeroupper();
                }
                else
                {
                    do
                    {
                        __m256i b1 = _mm256_loadu_si256((__m256i const*)s1);
                        __m256i b2 = _mm256_loadu_si256((__m256i const*)s2);
                        __m256i cmp = _mm256_cmpeq_epi16(b1, b2);

                        if ((ULONG)_mm256_movemask_epi8(cmp) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            goto CompareCharacters;
                        }

                        s1 += 32 / sizeof(WCHAR);
                        s2 += 32 / sizeof(WCHAR);
                    } while (--length != 0);

                    _mm256_zeroupper();
                }
            }
        }
        else
#endif
        if (IgnoreCase)
        {
            SIZE_T length = commonLength / 16;

            if (length != 0)
            {
                do
                {
                    PH_INT128 b1 = PhLoadINT128U((PLONG)s1);
                    PH_INT128 b2 = PhLoadINT128U((PLONG)s2);

                    // SIMD uppercase conversion
                    PH_INT128 ub1 = PhUppercaseLatin1INT128by16(b1);
                    PH_INT128 ub2 = PhUppercaseLatin1INT128by16(b2);

                    // Compare uppercased values
                    PH_INT128 cmp = PhCompareEqINT128by16(ub1, ub2);
                    if (PhMoveMaskINT128by8(cmp) != 0xffff)
                    {
                        goto CompareCharacters;
                    }

                    s1 += 16 / sizeof(WCHAR);
                    s2 += 16 / sizeof(WCHAR);
                } while (--length != 0);
            }
        }
        else
        {
            SIZE_T length = commonLength / 16;

            if (length != 0)
            {
                do
                {
                    PH_INT128 b1 = PhLoadINT128U((PLONG)s1);
                    PH_INT128 b2 = PhLoadINT128U((PLONG)s2);
                    PH_INT128 cmp = PhCompareEqINT128by16(b1, b2);

                    if (PhMoveMaskINT128by8(cmp) != 0xffff)
                    {
                        goto CompareCharacters;
                    }

                    s1 += 16 / sizeof(WCHAR);
                    s2 += 16 / sizeof(WCHAR);
                } while (--length != 0);
            }
        }
    }

CompareCharacters:
    end = PTR_ADD_OFFSET(String1->Buffer, l1 <= l2 ? l1 : l2);

    if (IgnoreCase)
    {
        while (s1 != end)
        {
            c1 = *s1;
            c2 = *s2;

            if (c1 != c2)
            {
                c1 = PhUpcaseUnicodeChar(c1);
                c2 = PhUpcaseUnicodeChar(c2);

                if (c1 != c2)
                    return (LONG)c1 - (LONG)c2;
            }

            s1++;
            s2++;
        }
    }
    else
    {
        while (s1 != end)
        {
            c1 = *s1;
            c2 = *s2;

            if (c1 != c2)
                return (LONG)c1 - (LONG)c2;

            s1++;
            s2++;
        }
    }

    return (LONG)(l1 - l2);
}

/**
 * Determines if two strings are equal.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 * \param IgnoreCase TRUE to perform a case-insensitive comparison, otherwise FALSE.
 * \return TRUE if the strings are equal, otherwise FALSE
 */
BOOLEAN PhEqualStringRef(
    _In_ PCPH_STRINGREF PH_RESTRICT String1,
    _In_ PCPH_STRINGREF PH_RESTRICT String2,
    _In_ BOOLEAN IgnoreCase
    )
{
    SIZE_T l1;
    SIZE_T l2;
    PWSTR PH_RESTRICT s1;
    PWSTR PH_RESTRICT s2;
    WCHAR c1;
    WCHAR c2;
    SIZE_T length;

    l1 = String1->Length;
    l2 = String2->Length;
    assert(!(l1 & 1));
    assert(!(l2 & 1));

    if (l1 != l2)
        return FALSE;

    s1 = String1->Buffer;
    s2 = String2->Buffer;

    if (PhHasIntrinsics)
    {
#ifndef _ARM64_
        if (PhHasAVX)
        {
            SIZE_T remaining = l1;

            if (IgnoreCase)
            {
#ifdef _WIN64
                if (PhHasAVX512 && remaining >= 256)
                {
                    SIZE_T length64 = remaining / 64;

                    remaining &= 63;

                    do
                    {
                        __m512i b1 = _mm512_loadu_si512((void const*)s1);
                        __m512i b2 = _mm512_loadu_si512((void const*)s2);

                        // SIMD uppercase conversion
                        b1 = PhUppercaseLatin1INT512by16(b1);
                        b2 = PhUppercaseLatin1INT512by16(b2);

                        if (_mm512_cmpeq_epi16_mask(b1, b2) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            l1 = (String1->Length / sizeof(WCHAR)) - (s1 - String1->Buffer);
                            goto CompareCharacters;
                        }

                        s1 += 64 / sizeof(WCHAR);
                        s2 += 64 / sizeof(WCHAR);
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length = remaining / 32;

                if (length != 0)
                {
                    do
                    {
                        __m256i b1 = _mm256_loadu_si256((__m256i const*)s1);
                        __m256i b2 = _mm256_loadu_si256((__m256i const*)s2);

                        // SIMD uppercase conversion
                        b1 = PhUppercaseLatin1INT256by16(b1);
                        b2 = PhUppercaseLatin1INT256by16(b2);

                        // Compare uppercased values
                        __m256i cmp = _mm256_cmpeq_epi16(b1, b2);
                        if ((ULONG)_mm256_movemask_epi8(cmp) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            l1 = (String1->Length / sizeof(WCHAR)) - (s1 - String1->Buffer);
                            goto CompareCharacters;
                        }

                        s1 += 32 / sizeof(WCHAR);
                        s2 += 32 / sizeof(WCHAR);
                    } while (--length != 0);

                    _mm256_zeroupper();
                }

                l1 = (remaining & 31) / sizeof(WCHAR);
            }
            else
            {
#ifdef _WIN64
                if (PhHasAVX512 && remaining >= 256)
                {
                    SIZE_T length64 = remaining / 64;

                    remaining &= 63;

                    do
                    {
                        __m512i b1 = _mm512_loadu_si512((void const*)s1);
                        __m512i b2 = _mm512_loadu_si512((void const*)s2);

                        if (_mm512_cmpeq_epi16_mask(b1, b2) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            return FALSE;
                        }

                        s1 += 64 / sizeof(WCHAR);
                        s2 += 64 / sizeof(WCHAR);
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length = remaining / 32;

                if (length != 0)
                {
                    do
                    {
                        __m256i b1 = _mm256_loadu_si256((__m256i const*)s1);
                        __m256i b2 = _mm256_loadu_si256((__m256i const*)s2);
                        __m256i cmp = _mm256_cmpeq_epi16(b1, b2);

                        if ((ULONG)_mm256_movemask_epi8(cmp) != 0xffffffff)
                        {
                            _mm256_zeroupper();
                            return FALSE;
                        }

                        s1 += 32 / sizeof(WCHAR);
                        s2 += 32 / sizeof(WCHAR);
                    } while (--length != 0);

                    _mm256_zeroupper();
                }

                l1 = (remaining & 31) / sizeof(WCHAR);
            }
        }
        else
#endif
        if (IgnoreCase)
        {
            length = l1 / 16;

            if (length != 0)
            {
                do
                {
                    PH_INT128 b1 = PhLoadINT128U((PLONG)s1);
                    PH_INT128 b2 = PhLoadINT128U((PLONG)s2);

                    // SIMD uppercase conversion
                    b1 = PhUppercaseLatin1INT128by16(b1);
                    b2 = PhUppercaseLatin1INT128by16(b2);

                    // Compare uppercased values
                    PH_INT128 cmp = PhCompareEqINT128by16(b1, b2);
                    if (PhMoveMaskINT128by8(cmp) != 0xffff)
                    {
                        // Mismatch - fall back to scalar
                        l1 = (String1->Length / sizeof(WCHAR)) - (s1 - String1->Buffer);
                        goto CompareCharacters;
                    }

                    s1 += 16 / sizeof(WCHAR);
                    s2 += 16 / sizeof(WCHAR);
                } while (--length != 0);
            }

            // Compare character-by-character because we have no more 16-byte blocks to compare.
            l1 = (l1 & 15) / sizeof(WCHAR);
        }
        else
        {
            length = l1 / 16;

            if (length != 0)
            {
                PH_INT128 b1;
                PH_INT128 b2;

                do
                {
                    b1 = PhLoadINT128U((PLONG)s1);
                    b2 = PhLoadINT128U((PLONG)s2);
                    b1 = PhCompareEqINT128by32(b1, b2);

                    if (PhMoveMaskINT128by8(b1) != 0xffff)
                    {
                        l1 = (String1->Length / sizeof(WCHAR)) - (s1 - String1->Buffer);
                        goto CompareCharacters;
                    }

                    s1 += 16 / sizeof(WCHAR);
                    s2 += 16 / sizeof(WCHAR);
                } while (--length != 0);
            }

            // Compare character-by-character because we have no more 16-byte blocks to compare.
            l1 = (l1 & 15) / sizeof(WCHAR);
        }
    }
    else
    {
        length = l1 / sizeof(ULONG_PTR);

        if (length != 0)
        {
            do
            {
                if (*s1 != *s2)
                {
                    l1 = (String1->Length / sizeof(WCHAR)) - (s1 - String1->Buffer);
                    goto CompareCharacters;
                }

                s1 += sizeof(ULONG_PTR) / sizeof(WCHAR);
                s2 += sizeof(ULONG_PTR) / sizeof(WCHAR);
            } while (--length != 0);
        }

        // Compare character-by-character because we have no more ULONG_PTR blocks to compare.
        l1 = (l1 & (sizeof(ULONG_PTR) - 1)) / sizeof(WCHAR);
    }

CompareCharacters:
    if (l1 != 0)
    {
        if (IgnoreCase)
        {
            do
            {
                c1 = *s1;
                c2 = *s2;

                if (c1 != c2)
                {
                    c1 = PhUpcaseUnicodeChar(c1);
                    c2 = PhUpcaseUnicodeChar(c2);

                    if (c1 != c2)
                        return FALSE;
                }

                s1++;
                s2++;
            } while (--l1 != 0);
        }
        else
        {
            do
            {
                c1 = *s1;
                c2 = *s2;

                if (c1 != c2)
                    return FALSE;

                s1++;
                s2++;
            } while (--l1 != 0);
        }
    }

    return TRUE;
}

/**
 * Locates a character in a string.
 *
 * \param String The string to search.
 * \param Character The character to search for.
 * \param IgnoreCase TRUE to perform a case-insensitive search, otherwise FALSE.
 * \return The index, in characters, of the first occurrence of \a Character in \a String1. If
 * \a Character was not found, -1 is returned.
 */
ULONG_PTR PhFindCharInStringRef(
    _In_ PCPH_STRINGREF String,
    _In_ WCHAR Character,
    _In_ BOOLEAN IgnoreCase
    )
{
    PWSTR buffer;
    SIZE_T length;

    buffer = String->Buffer;
    length = String->Length / sizeof(WCHAR);

    if (IgnoreCase)
    {
        // The Latin-1 vector transform equals PhUpcaseUnicodeChar for U+0000..U+00FE
        // only (U+00FF upcases to U+0178), and no other character upcases into Latin-1.
        if (Character <= 0xFE && Character != 0x00DF)
        {
#ifndef _ARM64_
            if (PhHasAVX)
            {
                SIZE_T remaining = String->Length;
                SIZE_T length32;

#ifdef _WIN64
                // 512-bit blocks only pay off on long strings; anything shorter
                // (and the tail of anything longer) falls through to AVX2.
                if (PhHasAVX512 && remaining >= 256)
                {
                    __m512i pattern;
                    __m512i block;
                    ULONG mask;
                    ULONG index;
                    SIZE_T length64 = remaining / 64;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    remaining &= 63;
                    pattern = _mm512_set1_epi16(upC);

                    do
                    {
                        block = _mm512_loadu_si512((void const*)buffer);
                        block = PhUppercaseLatin1INT512by16(block);
                        mask = (ULONG)_mm512_cmpeq_epi16_mask(block, pattern);

                        if (_BitScanForward(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index;
                        }

                        buffer += 32;
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length32 = remaining / 32;
                length = (remaining & 31) / sizeof(WCHAR);

                if (length32 != 0)
                {
                    __m256i pattern;
                    __m256i block;
                    ULONG mask;
                    ULONG index;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    pattern = _mm256_set1_epi16(upC);

                    do
                    {
                        block = _mm256_loadu_si256((__m256i*)buffer);
                        block = PhUppercaseLatin1INT256by16(block);
                        block = _mm256_cmpeq_epi16(block, pattern);
                        mask = _mm256_movemask_epi8(block);

                        if (_BitScanForward(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index / 2;
                        }

                        buffer += 16;
                    } while (--length32 != 0);

                    _mm256_zeroupper();
                }
            }
            else
#endif
            if (PhHasIntrinsics)
            {
                SIZE_T length16;

                length16 = String->Length / 16;
                length &= 7;

                if (length16 != 0)
                {
                    PH_INT128 pattern;
                    PH_INT128 block;
                    ULONG mask;
                    ULONG index;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    pattern = PhSetINT128by16(upC);

                    do
                    {
                        block = PhLoadINT128U((PLONG)buffer);
                        block = PhUppercaseLatin1INT128by16(block);
                        block = PhCompareEqINT128by16(block, pattern);
                        mask = PhMoveMaskINT128by8(block);

                        if (_BitScanForward(&index, mask))
                        {
                            return (buffer - String->Buffer) + index / 2;
                        }

                        buffer += 8;
                    } while (--length16 != 0);
                }
            }
        }
        else
        {
            WCHAR upC = PhUpcaseUnicodeChar(Character);
            WCHAR lowC = PhDowncaseUnicodeChar(Character);

            if (upC == lowC)
            {
                // Not a casing character, use standard path.
                return PhFindCharInStringRef(String, Character, FALSE);
            }

#ifndef _ARM64_
            if (PhHasAVX)
            {
                SIZE_T remaining = String->Length;
                SIZE_T length32;

#ifdef _WIN64
                if (PhHasAVX512 && remaining >= 256)
                {
                    __m512i patUp;
                    __m512i patLow;
                    __m512i block;
                    ULONG mask;
                    ULONG index;
                    SIZE_T length64 = remaining / 64;

                    remaining &= 63;
                    patUp = _mm512_set1_epi16(upC);
                    patLow = _mm512_set1_epi16(lowC);

                    do
                    {
                        block = _mm512_loadu_si512((void const*)buffer);
                        mask = (ULONG)_kor_mask32(
                            _mm512_cmpeq_epi16_mask(block, patUp),
                            _mm512_cmpeq_epi16_mask(block, patLow)
                            );

                        if (_BitScanForward(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index;
                        }

                        buffer += 32;
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length32 = remaining / 32;
                length = (remaining & 31) / sizeof(WCHAR);

                if (length32 != 0)
                {
                    __m256i patUp;
                    __m256i patLow;
                    __m256i block;
                    ULONG mask;
                    ULONG index;

                    patUp = _mm256_set1_epi16(upC);
                    patLow = _mm256_set1_epi16(lowC);

                    do
                    {
                        block = _mm256_loadu_si256((__m256i*)buffer);
                        block = _mm256_or_si256(_mm256_cmpeq_epi16(block, patUp), _mm256_cmpeq_epi16(block, patLow));
                        mask = _mm256_movemask_epi8(block);

                        if (_BitScanForward(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index / 2;
                        }

                        buffer += 16;
                    } while (--length32 != 0);

                    _mm256_zeroupper();
                }
            }
            else
#endif
            if (PhHasIntrinsics)
            {
                SIZE_T length16;

                length16 = String->Length / 16;
                length &= 7;

                if (length16 != 0)
                {
                    PH_INT128 patUp;
                    PH_INT128 patLow;
                    PH_INT128 block;
                    ULONG mask;
                    ULONG index;

                    patUp = PhSetINT128by16(upC);
                    patLow = PhSetINT128by16(lowC);

                    do
                    {
                        block = PhLoadINT128U((PLONG)buffer);
                        block = PhOrINT128(PhCompareEqINT128by16(block, patUp), PhCompareEqINT128by16(block, patLow));
                        mask = PhMoveMaskINT128by8(block);

                        if (_BitScanForward(&index, mask))
                        {
                            return (buffer - String->Buffer) + index / 2;
                        }

                        buffer += 8;
                    } while (--length16 != 0);
                }
            }
        }

        if (length != 0)
        {
            WCHAR c;

            c = PhUpcaseUnicodeChar(Character);

            do
            {
                if (PhUpcaseUnicodeChar(*buffer) == c)
                {
                    return (ULONG_PTR)(buffer - String->Buffer);
                }

                buffer++;
            } while (--length != 0);
        }
    }
    else
    {
#ifndef _ARM64_
        if (PhHasAVX)
        {
            SIZE_T remaining = String->Length;
            SIZE_T length32;

#ifdef _WIN64
            if (PhHasAVX512 && remaining >= 256)
            {
                __m512i pattern;
                __m512i block;
                ULONG mask;
                ULONG index;
                SIZE_T length64 = remaining / 64;

                remaining &= 63;
                pattern = _mm512_set1_epi16(Character);

                do
                {
                    block = _mm512_loadu_si512((void const*)buffer);
                    mask = (ULONG)_mm512_cmpeq_epi16_mask(block, pattern);

                    if (_BitScanForward(&index, mask))
                    {
                        _mm256_zeroupper();
                        return (buffer - String->Buffer) + index;
                    }

                    buffer += 32;
                } while (--length64 != 0);

                _mm256_zeroupper();
            }
#endif

            length32 = remaining / 32;
            length = (remaining & 31) / sizeof(WCHAR);

            if (length32 != 0)
            {
                __m256i pattern;
                __m256i block;
                ULONG mask;
                ULONG index;

                pattern = _mm256_set1_epi16(Character);

                do
                {
                    block = _mm256_loadu_si256((__m256i*)buffer);
                    block = _mm256_cmpeq_epi16(block, pattern);
                    mask = _mm256_movemask_epi8(block);

                    if (_BitScanForward(&index, mask))
                    {
                        _mm256_zeroupper();
                        return (buffer - String->Buffer) + index / 2;
                    }

                    buffer += 16;
                } while (--length32 != 0);

                _mm256_zeroupper();
            }
        }
        else
#endif
        if (PhHasIntrinsics)
        {
            SIZE_T length16;

            length16 = String->Length / 16;
            length &= 7;

            if (length16 != 0)
            {
                PH_INT128 pattern;
                PH_INT128 block;
                ULONG mask;
                ULONG index;

                pattern = PhSetINT128by16(Character);

                do
                {
                    block = PhLoadINT128U((PLONG)buffer);
                    block = PhCompareEqINT128by16(block, pattern);
                    mask = PhMoveMaskINT128by8(block);

                    if (_BitScanForward(&index, mask))
                    {
                        return (buffer - String->Buffer) + index / 2;
                    }

                    buffer += 16 / sizeof(WCHAR);
                } while (--length16 != 0);
            }
        }

        if (length != 0)
        {
            do
            {
                if (*buffer == Character)
                    return (ULONG_PTR)(buffer - String->Buffer);

                buffer++;
            } while (--length != 0);
        }
    }

    return SIZE_MAX;
}

/**
 * Locates a character in a string, searching backwards.
 *
 * \param String The string to search.
 * \param Character The character to search for.
 * \param IgnoreCase TRUE to perform a case-insensitive search, otherwise FALSE.
 * \return The index, in characters, of the last occurrence of \a Character in \a String1. If
 * \a Character was not found, -1 is returned.
 */
ULONG_PTR PhFindLastCharInStringRef(
    _In_ PCPH_STRINGREF String,
    _In_ WCHAR Character,
    _In_ BOOLEAN IgnoreCase
    )
{
    PWCHAR buffer;
    SIZE_T length;

    buffer = PTR_ADD_OFFSET(String->Buffer, String->Length);
    length = String->Length / sizeof(WCHAR);

    if (IgnoreCase)
    {
        // The Latin-1 vector transform equals PhUpcaseUnicodeChar for U+0000..U+00FE
        // only (U+00FF upcases to U+0178), and no other character upcases into Latin-1.
        if (Character <= 0xFE && Character != 0x00DF)
        {
#ifndef _ARM64_
            if (PhHasAVX)
            {
                SIZE_T remaining = String->Length;
                SIZE_T length32;

#ifdef _WIN64
                // Blocks are consumed from the end backwards, so the 512-bit
                // tier takes the trailing blocks and leaves the leading bytes
                // to the AVX2 tier and then the scalar head.
                if (PhHasAVX512 && remaining >= 256)
                {
                    __m512i pattern;
                    __m512i block;
                    ULONG mask;
                    ULONG index;
                    SIZE_T length64 = remaining / 64;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    remaining &= 63;
                    pattern = _mm512_set1_epi16(upC);

                    do
                    {
                        buffer -= 32;
                        block = _mm512_loadu_si512((void const*)buffer);
                        block = PhUppercaseLatin1INT512by16(block);
                        mask = (ULONG)_mm512_cmpeq_epi16_mask(block, pattern);

                        if (_BitScanReverse(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index;
                        }
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length32 = remaining / 32;
                length = (remaining & 31) / sizeof(WCHAR);

                if (length32 != 0)
                {
                    __m256i pattern;
                    __m256i block;
                    ULONG mask;
                    ULONG index;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    pattern = _mm256_set1_epi16(upC);

                    do
                    {
                        buffer -= 16;
                        block = _mm256_loadu_si256((__m256i*)buffer);
                        block = PhUppercaseLatin1INT256by16(block);
                        block = _mm256_cmpeq_epi16(block, pattern);
                        mask = _mm256_movemask_epi8(block);

                        if (_BitScanReverse(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index / 2;
                        }
                    } while (--length32 != 0);

                    _mm256_zeroupper();
                }
            }
            else
#endif
            if (PhHasIntrinsics)
            {
                SIZE_T length16;

                length16 = String->Length / 16;
                length &= 7;

                if (length16 != 0)
                {
                    PH_INT128 pattern;
                    PH_INT128 block;
                    ULONG mask;
                    ULONG index;
                    WCHAR upC = PhUpcaseUnicodeChar(Character);

                    pattern = PhSetINT128by16(upC);

                    do
                    {
                        buffer -= 8;
                        block = PhLoadINT128U((PLONG)buffer);
                        block = PhUppercaseLatin1INT128by16(block);
                        block = PhCompareEqINT128by16(block, pattern);
                        mask = PhMoveMaskINT128by8(block);

                        if (mask != 0)
                        {
                            if (_BitScanReverse(&index, mask))
                            {
                                return (buffer - String->Buffer) + index / 2;
                            }
                        }
                    } while (--length16 != 0);
                }
            }
        }
        else
        {
            WCHAR upC = PhUpcaseUnicodeChar(Character);
            WCHAR lowC = PhDowncaseUnicodeChar(Character);

            if (upC == lowC)
            {
                // Not a casing character, use standard path.
                return PhFindLastCharInStringRef(String, Character, FALSE);
            }

#ifndef _ARM64_
            if (PhHasAVX)
            {
                SIZE_T remaining = String->Length;
                SIZE_T length32;

#ifdef _WIN64
                if (PhHasAVX512 && remaining >= 256)
                {
                    __m512i patUp;
                    __m512i patLow;
                    __m512i block;
                    ULONG mask;
                    ULONG index;
                    SIZE_T length64 = remaining / 64;

                    remaining &= 63;
                    patUp = _mm512_set1_epi16(upC);
                    patLow = _mm512_set1_epi16(lowC);

                    do
                    {
                        buffer -= 32;
                        block = _mm512_loadu_si512((void const*)buffer);
                        mask = (ULONG)_kor_mask32(
                            _mm512_cmpeq_epi16_mask(block, patUp),
                            _mm512_cmpeq_epi16_mask(block, patLow)
                            );

                        if (_BitScanReverse(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index;
                        }
                    } while (--length64 != 0);

                    _mm256_zeroupper();
                }
#endif

                length32 = remaining / 32;
                length = (remaining & 31) / sizeof(WCHAR);

                if (length32 != 0)
                {
                    __m256i patUp;
                    __m256i patLow;
                    __m256i block;
                    ULONG mask;
                    ULONG index;

                    patUp = _mm256_set1_epi16(upC);
                    patLow = _mm256_set1_epi16(lowC);

                    do
                    {
                        buffer -= 16;
                        block = _mm256_loadu_si256((__m256i*)buffer);
                        block = _mm256_or_si256(_mm256_cmpeq_epi16(block, patUp), _mm256_cmpeq_epi16(block, patLow));
                        mask = _mm256_movemask_epi8(block);

                        if (_BitScanReverse(&index, mask))
                        {
                            _mm256_zeroupper();
                            return (buffer - String->Buffer) + index / 2;
                        }
                    } while (--length32 != 0);

                    _mm256_zeroupper();
                }
            }
            else
#endif
            if (PhHasIntrinsics)
            {
                SIZE_T length16;

                length16 = String->Length / 16;
                length &= 7;

                if (length16 != 0)
                {
                    PH_INT128 patUp;
                    PH_INT128 patLow;
                    PH_INT128 block;
                    ULONG mask;
                    ULONG index;

                    patUp = PhSetINT128by16(upC);
                    patLow = PhSetINT128by16(lowC);

                    do
                    {
                        buffer -= 8;
                        block = PhLoadINT128U((PLONG)buffer);
                        block = PhOrINT128(PhCompareEqINT128by16(block, patUp), PhCompareEqINT128by16(block, patLow));
                        mask = PhMoveMaskINT128by8(block);

                        if (mask != 0)
                        {
                            if (_BitScanReverse(&index, mask))
                            {
                                return (buffer - String->Buffer) + index / 2;
                            }
                        }
                    } while (--length16 != 0);
                }
            }
        }

        if (length != 0)
        {
            WCHAR c;

            c = PhUpcaseUnicodeChar(Character);
            buffer--;

            do
            {
                if (PhUpcaseUnicodeChar(*buffer) == c)
                    return (ULONG_PTR)(buffer - String->Buffer);

                buffer--;
            } while (--length != 0);
        }
    }
    else
    {
#ifndef _ARM64_
        if (PhHasAVX)
        {
            SIZE_T remaining = String->Length;
            SIZE_T length32;

#ifdef _WIN64
            if (PhHasAVX512 && remaining >= 256)
            {
                __m512i pattern;
                __m512i block;
                ULONG mask;
                ULONG index;
                SIZE_T length64 = remaining / 64;

                remaining &= 63;
                pattern = _mm512_set1_epi16(Character);

                do
                {
                    buffer -= 32;
                    block = _mm512_loadu_si512((void const*)buffer);
                    mask = (ULONG)_mm512_cmpeq_epi16_mask(block, pattern);

                    if (_BitScanReverse(&index, mask))
                    {
                        _mm256_zeroupper();
                        return (buffer - String->Buffer) + index;
                    }
                } while (--length64 != 0);

                _mm256_zeroupper();
            }
#endif

            length32 = remaining / 32;
            length = (remaining & 31) / sizeof(WCHAR);

            if (length32 != 0)
            {
                __m256i pattern;
                __m256i block;
                ULONG mask;
                ULONG index;

                pattern = _mm256_set1_epi16(Character);

                do
                {
                    buffer -= 16;
                    block = _mm256_loadu_si256((__m256i*)buffer);
                    block = _mm256_cmpeq_epi16(block, pattern);
                    mask = _mm256_movemask_epi8(block);

                    if (_BitScanReverse(&index, mask))
                    {
                        _mm256_zeroupper();
                        return (buffer - String->Buffer) + index / 2;
                    }
                } while (--length32 != 0);

                _mm256_zeroupper();
            }
        }
        else
#endif
        if (PhHasIntrinsics)
        {
            SIZE_T length16;

            length16 = String->Length / 16;
            length &= 7;

            if (length16 != 0)
            {
                PH_INT128 pattern;
                PH_INT128 block;
                ULONG mask;
                ULONG index;

                pattern = PhSetINT128by16(Character);

                do
                {
                    buffer -= 8;
                    block = PhLoadINT128U((PLONG)buffer);
                    block = PhCompareEqINT128by16(block, pattern);
                    mask = PhMoveMaskINT128by8(block);

                    if (_BitScanReverse(&index, mask))
                    {
                        return (buffer - String->Buffer) + index / 2;
                    }

                } while (--length16 != 0);
            }
        }

        if (length != 0)
        {
            buffer--;

            do
            {
                if (*buffer == Character)
                    return (ULONG_PTR)(buffer - String->Buffer);

                buffer--;
            } while (--length != 0);
        }
    }

    return SIZE_MAX;
}

#if defined(PH_NATIVE_STRING_IN_STRING)
/**
 * Locates a string in a string using a case-insensitive search.
 *
 * \param String The string to search.
 * \param SubString The string to search for.
 * \param Length1 The length of \a String, in characters.
 * \param Length2 The length of \a SubString, in characters.
 * \return The index, in characters, of the first occurrence of \a SubString in \a String, or SIZE_MAX if it is not found.
 */
DECLSPEC_NOINLINE
ULONG_PTR PhFindStringInStringRefIgnoreCase(
    _In_ PCPH_STRINGREF String,
    _In_ PCPH_STRINGREF SubString,
    _In_ SIZE_T Length1,
    _In_ SIZE_T Length2
    )
{
    PH_STRINGREF haystackRef;
    PH_STRINGREF sr1;
    PH_STRINGREF sr2;
    WCHAR c;
    WCHAR lastChar;
    PWSTR haystack;
    SIZE_T haystackCount;

    haystack = String->Buffer;
    haystackCount = Length1 - Length2 + 1;

    sr2.Buffer = SubString->Buffer + 1;
    sr2.Length = SubString->Length - sizeof(WCHAR);
    sr1.Length = sr2.Length;

    c = PhUpcaseUnicodeChar(SubString->Buffer[0]);
    lastChar = PhUpcaseUnicodeChar(SubString->Buffer[Length2 - 1]);

    // Simultaneous first+last character SIMD filter when both endpoints are Latin-1 (<= 0xFE, != 0xDF).
    if (c <= 0xFE && c != 0x00DF && lastChar <= 0xFE && lastChar != 0x00DF)
    {
#ifndef _ARM64_
#ifdef _WIN64
        if (PhHasAVX512 && haystackCount >= 32)
        {
            __m512i firstVec = _mm512_set1_epi16(c);
            __m512i lastVec = _mm512_set1_epi16(lastChar);

            while (haystackCount >= 32)
            {
                ULONG firstMask = 0;

                for (; haystackCount >= 32; haystack += 32, haystackCount -= 32)
                {
                    __m512i firstBlock = PhUppercaseLatin1INT512by16(_mm512_loadu_si512((void const*)haystack));
                    firstMask = (ULONG)_mm512_cmpeq_epi16_mask(firstBlock, firstVec);

                    if (firstMask != 0)
                        break;
                }

                if (firstMask == 0)
                    break;

                {
                    __m512i lastBlock = PhUppercaseLatin1INT512by16(_mm512_loadu_si512((void const*)(haystack + Length2 - 1)));
                    ULONG mask = firstMask & (ULONG)_mm512_cmpeq_epi16_mask(lastBlock, lastVec);

                    while (mask)
                    {
                        ULONG bit;

                        _BitScanForward(&bit, mask);
                        sr1.Buffer = haystack + bit + 1;

                        if (PhEqualStringRef(&sr1, &sr2, TRUE))
                        {
                            PhZeroUpper();
                            return (ULONG_PTR)((haystack + bit) - String->Buffer);
                        }

                        mask &= mask - 1;
                    }
                }

                haystack += 32;
                haystackCount -= 32;
            }

            PhZeroUpper();
        }
#endif
        if (PhHasAVX && haystackCount >= 16)
        {
            __m256i firstVec = _mm256_set1_epi16(c);
            __m256i lastVec = _mm256_set1_epi16(lastChar);

            while (haystackCount >= 16)
            {
                ULONG firstMask = 0;

                for (; haystackCount >= 16; haystack += 16, haystackCount -= 16)
                {
                    __m256i firstBlock = PhUppercaseLatin1INT256by16(_mm256_loadu_si256((__m256i const*)haystack));
                    firstMask = (ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(firstBlock, firstVec));

                    if (firstMask != 0)
                        break;
                }

                if (firstMask == 0)
                    break;

                {
                    __m256i lastBlock = PhUppercaseLatin1INT256by16(_mm256_loadu_si256((__m256i const*)(haystack + Length2 - 1)));
                    ULONG mask = firstMask & (ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(lastBlock, lastVec));

                    while (mask)
                    {
                        ULONG bit;

                        _BitScanForward(&bit, mask);
                        sr1.Buffer = haystack + (bit >> 1) + 1;

                        if (PhEqualStringRef(&sr1, &sr2, TRUE))
                        {
                            PhZeroUpper();
                            return (ULONG_PTR)((haystack + (bit >> 1)) - String->Buffer);
                        }

                        mask &= ~(3UL << bit);
                    }
                }

                haystack += 16;
                haystackCount -= 16;
            }

            PhZeroUpper();
        }
#endif
        if (PhHasIntrinsics && haystackCount >= 8)
        {
            PH_INT128 firstVec = PhSetINT128by16(c);
            PH_INT128 lastVec = PhSetINT128by16(lastChar);

            while (haystackCount >= 8)
            {
                ULONG firstMask = 0;

                for (; haystackCount >= 8; haystack += 8, haystackCount -= 8)
                {
                    PH_INT128 firstBlock = PhUppercaseLatin1INT128by16(PhLoadINT128U((PLONG)haystack));
                    firstMask = PhMoveMaskINT128by8(PhCompareEqINT128by16(firstBlock, firstVec));

                    if (firstMask != 0)
                        break;
                }

                if (firstMask == 0)
                    break;

                {
                    PH_INT128 lastBlock = PhUppercaseLatin1INT128by16(PhLoadINT128U((PLONG)(haystack + Length2 - 1)));
                    ULONG mask = firstMask & PhMoveMaskINT128by8(PhCompareEqINT128by16(lastBlock, lastVec));

                    while (mask)
                    {
                        ULONG bit;

                        _BitScanForward(&bit, mask);
                        sr1.Buffer = haystack + (bit >> 1) + 1;

                        if (PhEqualStringRef(&sr1, &sr2, TRUE))
                            return (ULONG_PTR)((haystack + (bit >> 1)) - String->Buffer);

                        mask &= ~(3UL << bit);
                    }
                }

                haystack += 8;
                haystackCount -= 8;
            }
        }
    }

    while (haystackCount > 0)
    {
        haystackRef.Buffer = haystack;
        haystackRef.Length = haystackCount * sizeof(WCHAR);

        ULONG_PTR offset = PhFindCharInStringRef(&haystackRef, c, TRUE);
        if (offset == SIZE_MAX)
            break;

        haystack += offset;
        haystackCount -= offset;

        sr1.Buffer = haystack + 1;
        if (PhUpcaseUnicodeChar(haystack[Length2 - 1]) == lastChar &&
            PhEqualStringRef(&sr1, &sr2, TRUE))
            return (ULONG_PTR)(haystack - String->Buffer);

        haystack++;
        haystackCount--;
    }

    return SIZE_MAX;
}

/**
 * Locates a string in a string using a case-sensitive search.
 *
 * \param String The string to search.
 * \param SubString The string to search for.
 * \param Length1 The length of \a String, in characters.
 * \param Length2 The length of \a SubString, in characters.
 * \return The index, in characters, of the first occurrence of \a SubString in \a String, or SIZE_MAX if it is not found.
 */
DECLSPEC_NOINLINE
ULONG_PTR PhFindStringInStringRefCaseSensitive(
    _In_ PCPH_STRINGREF String,
    _In_ PCPH_STRINGREF SubString,
    _In_ SIZE_T Length1,
    _In_ SIZE_T Length2
    )
{
    PH_STRINGREF haystackRef;
    PH_STRINGREF sr1;
    PH_STRINGREF sr2;
    WCHAR c;
    WCHAR lastChar;
    PWSTR haystack;
    SIZE_T haystackCount;

    haystack = String->Buffer;
    haystackCount = Length1 - Length2 + 1;

    sr2.Buffer = SubString->Buffer + 1;
    sr2.Length = SubString->Length - sizeof(WCHAR);
    sr1.Length = sr2.Length;
    c = SubString->Buffer[0];
    lastChar = SubString->Buffer[Length2 - 1];

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && haystackCount >= 32)
    {
        __m512i firstVec = _mm512_set1_epi16(c);
        __m512i lastVec = _mm512_set1_epi16(lastChar);

        while (haystackCount >= 32)
        {
            ULONG firstMask = 0;

            for (; haystackCount >= 32; haystack += 32, haystackCount -= 32)
            {
                __m512i firstBlock = _mm512_loadu_si512((void const*)haystack);
                firstMask = (ULONG)_mm512_cmpeq_epi16_mask(firstBlock, firstVec);

                if (firstMask != 0)
                    break;
            }

            if (firstMask == 0)
                break;

            {
                __m512i lastBlock = _mm512_loadu_si512((void const*)(haystack + Length2 - 1));
                ULONG mask = firstMask & (ULONG)_mm512_cmpeq_epi16_mask(lastBlock, lastVec);

                while (mask)
                {
                    ULONG bit;

                    _BitScanForward(&bit, mask);
                    sr1.Buffer = haystack + bit + 1;

                    if (PhEqualStringRef(&sr1, &sr2, FALSE))
                    {
                        PhZeroUpper();
                        return (ULONG_PTR)((haystack + bit) - String->Buffer);
                    }

                    mask &= mask - 1;
                }
            }

            haystack += 32;
            haystackCount -= 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && haystackCount >= 16)
    {
        __m256i firstVec = _mm256_set1_epi16(c);
        __m256i lastVec = _mm256_set1_epi16(lastChar);

        while (haystackCount >= 16)
        {
            ULONG firstMask = 0;

            for (; haystackCount >= 16; haystack += 16, haystackCount -= 16)
            {
                __m256i firstBlock = _mm256_loadu_si256((__m256i const*)haystack);
                firstMask = (ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(firstBlock, firstVec));

                if (firstMask != 0)
                    break;
            }

            if (firstMask == 0)
                break;

            {
                __m256i lastBlock = _mm256_loadu_si256((__m256i const*)(haystack + Length2 - 1));
                ULONG mask = firstMask & (ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(lastBlock, lastVec));

                while (mask)
                {
                    ULONG bit;

                    _BitScanForward(&bit, mask);
                    sr1.Buffer = haystack + (bit >> 1) + 1;

                    if (PhEqualStringRef(&sr1, &sr2, FALSE))
                    {
                        PhZeroUpper();
                        return (ULONG_PTR)((haystack + (bit >> 1)) - String->Buffer);
                    }

                    mask &= ~(3UL << bit);
                }
            }

            haystack += 16;
            haystackCount -= 16;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && haystackCount >= 8)
    {
        PH_INT128 firstVec = PhSetINT128by16(c);
        PH_INT128 lastVec = PhSetINT128by16(lastChar);

        while (haystackCount >= 8)
        {
            ULONG firstMask = 0;

            for (; haystackCount >= 8; haystack += 8, haystackCount -= 8)
            {
                PH_INT128 firstBlock = PhLoadINT128U((PLONG)haystack);
                firstMask = PhMoveMaskINT128by8(PhCompareEqINT128by16(firstBlock, firstVec));

                if (firstMask != 0)
                    break;
            }

            if (firstMask == 0)
                break;

            {
                PH_INT128 lastBlock = PhLoadINT128U((PLONG)(haystack + Length2 - 1));
                ULONG mask = firstMask & PhMoveMaskINT128by8(PhCompareEqINT128by16(lastBlock, lastVec));

                while (mask)
                {
                    ULONG bit;

                    _BitScanForward(&bit, mask);
                    sr1.Buffer = haystack + (bit >> 1) + 1;

                    if (PhEqualStringRef(&sr1, &sr2, FALSE))
                        return (ULONG_PTR)((haystack + (bit >> 1)) - String->Buffer);

                    mask &= ~(3UL << bit);
                }
            }

            haystack += 8;
            haystackCount -= 8;
        }
    }

    while (haystackCount > 0)
    {
        haystackRef.Buffer = haystack;
        haystackRef.Length = haystackCount * sizeof(WCHAR);

        ULONG_PTR offset = PhFindCharInStringRef(&haystackRef, c, FALSE);
        if (offset == SIZE_MAX)
            break;

        haystack += offset;
        haystackCount -= offset;

        sr1.Buffer = haystack + 1;
        if (haystack[Length2 - 1] == lastChar &&
            PhEqualStringRef(&sr1, &sr2, FALSE))
            return (ULONG_PTR)(haystack - String->Buffer);

        haystack++;
        haystackCount--;
    }

    return SIZE_MAX;
}
#endif

/**
 * Locates a string in a string.
 *
 * \param String The string to search.
 * \param SubString The string to search for.
 * \param IgnoreCase TRUE to perform a case-insensitive search, otherwise FALSE.
 * \return The index, in characters, of the first occurrence of \a SubString in \a String, or SIZE_MAX if it is not found.
 */
ULONG_PTR PhFindStringInStringRef(
    _In_ PCPH_STRINGREF String,
    _In_ PCPH_STRINGREF SubString,
    _In_ BOOLEAN IgnoreCase
    )
{
    SIZE_T length1;
    SIZE_T length2;

    length1 = String->Length / sizeof(WCHAR);
    length2 = SubString->Length / sizeof(WCHAR);

    // Can't be a substring if it's bigger than the first string.
    if (length2 > length1)
        return SIZE_MAX;
    // We always get a match if the substring is zero-length.
    if (length2 == 0)
        return 0;

#if defined(PH_NATIVE_STRING_IN_STRING)
    if (length2 == 1)
        return PhFindCharInStringRef(String, SubString->Buffer[0], IgnoreCase);

    if (IgnoreCase)
        return PhFindStringInStringRefIgnoreCase(String, SubString, length1, length2);

    return PhFindStringInStringRefCaseSensitive(String, SubString, length1, length2);
#else
    {
        PH_STRINGREF sr1;
        PH_STRINGREF sr2;
        WCHAR c;
        SIZE_T i;

        sr1.Buffer = String->Buffer;
        sr1.Length = SubString->Length - sizeof(WCHAR);
        sr2.Buffer = SubString->Buffer;
        sr2.Length = SubString->Length - sizeof(WCHAR);

        if (IgnoreCase)
        {
            c = PhUpcaseUnicodeChar(*sr2.Buffer++);

            for (i = length1 - length2 + 1; i != 0; i--)
            {
                if (PhUpcaseUnicodeChar(*sr1.Buffer++) == c && PhEqualStringRef(&sr1, &sr2, TRUE))
                {
                    goto FoundUString;
                }
            }
        }
        else
        {
            c = *sr2.Buffer++;

            for (i = length1 - length2 + 1; i != 0; i--)
            {
                if (*sr1.Buffer++ == c && PhEqualStringRef(&sr1, &sr2, FALSE))
                {
                    goto FoundUString;
                }
            }
        }

        return SIZE_MAX;
FoundUString:
        return (ULONG_PTR)(sr1.Buffer - String->Buffer - 1);
    }
#endif

    return SIZE_MAX;
}

/**
 * Splits a string.
 *
 * \param Input The input string.
 * \param Separator The character to split at.
 * \param FirstPart A variable which receives the part of \a Input before the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * \a Input.
 * \param SecondPart A variable which receives the part of \a Input after the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * an empty string.
 * \return TRUE if \a Separator was found in \a Input, otherwise FALSE.
 */
BOOLEAN PhSplitStringRefAtChar(
    _In_ PCPH_STRINGREF Input,
    _In_ WCHAR Separator,
    _Out_ PPH_STRINGREF FirstPart,
    _Out_ PPH_STRINGREF SecondPart
    )
{
    PH_STRINGREF input;
    ULONG_PTR index;

    input = *Input; // get a copy of the input because FirstPart/SecondPart may alias Input
    index = PhFindCharInStringRef(Input, Separator, FALSE);

    if (index == SIZE_MAX)
    {
        // The separator was not found.

        FirstPart->Buffer = Input->Buffer;
        FirstPart->Length = Input->Length;
        SecondPart->Buffer = NULL;
        SecondPart->Length = 0;

        return FALSE;
    }

    FirstPart->Buffer = input.Buffer;
    FirstPart->Length = index * sizeof(WCHAR);
    SecondPart->Buffer = PTR_ADD_OFFSET(input.Buffer, index * sizeof(WCHAR) + sizeof(UNICODE_NULL));
    SecondPart->Length = input.Length - index * sizeof(WCHAR) - sizeof(UNICODE_NULL);

    return TRUE;
}

/**
 * Splits a string at the last occurrence of a character.
 *
 * \param Input The input string.
 * \param Separator The character to split at.
 * \param FirstPart A variable which receives the part of \a Input before the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * \a Input.
 * \param SecondPart A variable which receives the part of \a Input after the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * an empty string.
 * \return TRUE if \a Separator was found in \a Input, otherwise FALSE.
 */
BOOLEAN PhSplitStringRefAtLastChar(
    _In_ PCPH_STRINGREF Input,
    _In_ WCHAR Separator,
    _Out_ PPH_STRINGREF FirstPart,
    _Out_ PPH_STRINGREF SecondPart
    )
{
    PH_STRINGREF input;
    ULONG_PTR index;

    input = *Input; // get a copy of the input because FirstPart/SecondPart may alias Input
    index = PhFindLastCharInStringRef(Input, Separator, FALSE);

    if (index == SIZE_MAX)
    {
        // The separator was not found.

        FirstPart->Buffer = Input->Buffer;
        FirstPart->Length = Input->Length;
        SecondPart->Buffer = NULL;
        SecondPart->Length = 0;

        return FALSE;
    }

    FirstPart->Buffer = input.Buffer;
    FirstPart->Length = index * sizeof(WCHAR);
    SecondPart->Buffer = PTR_ADD_OFFSET(input.Buffer, (index + 1) * sizeof(WCHAR));
    SecondPart->Length = input.Length - (index + 1) * sizeof(WCHAR);

    return TRUE;
}

/**
 * Splits a string.
 *
 * \param Input The input string.
 * \param Separator The string to split at.
 * \param IgnoreCase TRUE to perform a case-insensitive search, otherwise FALSE.
 * \param FirstPart A variable which receives the part of \a Input before the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * \a Input.
 * \param SecondPart A variable which receives the part of \a Input after the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * an empty string.
 * \return TRUE if \a Separator was found in \a Input, otherwise FALSE.
 */
BOOLEAN PhSplitStringRefAtString(
    _In_ PCPH_STRINGREF Input,
    _In_ PCPH_STRINGREF Separator,
    _In_ BOOLEAN IgnoreCase,
    _Out_ PPH_STRINGREF FirstPart,
    _Out_ PPH_STRINGREF SecondPart
    )
{
    PH_STRINGREF input;
    ULONG_PTR index;

    input = *Input; // get a copy of the input because FirstPart/SecondPart may alias Input
    index = PhFindStringInStringRef(Input, Separator, IgnoreCase);

    if (index == SIZE_MAX)
    {
        // The separator was not found.

        FirstPart->Buffer = Input->Buffer;
        FirstPart->Length = Input->Length;
        SecondPart->Buffer = NULL;
        SecondPart->Length = 0;

        return FALSE;
    }

    FirstPart->Buffer = input.Buffer;
    FirstPart->Length = index * sizeof(WCHAR);
    SecondPart->Buffer = PTR_ADD_OFFSET(input.Buffer, index * sizeof(WCHAR) + Separator->Length);
    SecondPart->Length = input.Length - index * sizeof(WCHAR) - Separator->Length;

    return TRUE;
}

/**
 * Splits a string.
 *
 * \param Input The input string.
 * \param Separator The character set, string or range to split at.
 * \param Flags A combination of flags.
 * \li \c PH_SPLIT_AT_CHAR_SET \a Separator specifies a character set. \a Input will be split at a
 * character which is contained in \a Separator.
 * \li \c PH_SPLIT_AT_STRING \a Separator specifies a string. \a Input will be split an occurrence
 * of \a Separator.
 * \li \c PH_SPLIT_AT_RANGE \a Separator specifies a range. The \a Buffer field contains a character
 * index cast to \c PWSTR and the \a Length field contains the length of the range, in bytes.
 * \li \c PH_SPLIT_CASE_INSENSITIVE Specifies a case-insensitive search.
 * \li \c PH_SPLIT_COMPLEMENT_CHAR_SET If used with \c PH_SPLIT_AT_CHAR_SET, the separator is a
 * character which is not contained in \a Separator.
 * \li \c PH_SPLIT_START_AT_END If used with \c PH_SPLIT_AT_CHAR_SET, the search is performed
 * starting from the end of the string.
 * \li \c PH_SPLIT_CHAR_SET_IS_UPPERCASE If used with \c PH_SPLIT_CASE_INSENSITIVE, specifies that
 * the character set in \a Separator contains only uppercase characters.
 * \param FirstPart A variable which receives the part of \a Input before the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * \a Input.
 * \param SecondPart A variable which receives the part of \a Input after the separator. This may be
 * the same variable as \a Input. If the separator is not found in \a Input, this variable is set to
 * an empty string.
 * \param SeparatorPart A variable which receives the part of \a Input that is the separator. If the
 * separator is not found in \a Input, this variable is set to an empty string.
 * \return TRUE if a separator was found in \a Input, otherwise FALSE.
 */
BOOLEAN PhSplitStringRefEx(
    _In_ PCPH_STRINGREF Input,
    _In_ PCPH_STRINGREF Separator,
    _In_ ULONG Flags,
    _Out_ PPH_STRINGREF FirstPart,
    _Out_ PPH_STRINGREF SecondPart,
    _Out_opt_ PPH_STRINGREF SeparatorPart
    )
{
    PH_STRINGREF input;
    SIZE_T separatorIndex;
    SIZE_T separatorLength;
    PWCHAR charSet;
    SIZE_T charSetCount;
    BOOLEAN charSetTable[256];
    BOOLEAN charSetTableComplete;
    SIZE_T i;
    SIZE_T j;
    USHORT c;
    PWCHAR s;
    LONG_PTR direction;

    input = *Input; // Get a copy of the input because FirstPart/SecondPart/SeparatorPart may alias Input

    if (Flags & PH_SPLIT_AT_RANGE)
    {
        separatorIndex = (SIZE_T)Separator->Buffer;
        separatorLength = Separator->Length;

        if (separatorIndex == SIZE_MAX)
            goto SeparatorNotFound;

        goto SeparatorFound;
    }
    else if (Flags & PH_SPLIT_AT_STRING)
    {
        if (Flags & PH_SPLIT_START_AT_END)
        {
            // not implemented
            goto SeparatorNotFound;
        }

        separatorIndex = PhFindStringInStringRef(Input, Separator, !!(Flags & PH_SPLIT_CASE_INSENSITIVE));

        if (separatorIndex == SIZE_MAX)
            goto SeparatorNotFound;

        separatorLength = Separator->Length;
        goto SeparatorFound;
    }

    // Special case for character sets with only one character.
    if (!(Flags & PH_SPLIT_COMPLEMENT_CHAR_SET) && Separator->Length == sizeof(WCHAR))
    {
        if (!(Flags & PH_SPLIT_START_AT_END))
            separatorIndex = PhFindCharInStringRef(Input, Separator->Buffer[0], !!(Flags & PH_SPLIT_CASE_INSENSITIVE));
        else
            separatorIndex = PhFindLastCharInStringRef(Input, Separator->Buffer[0], !!(Flags & PH_SPLIT_CASE_INSENSITIVE));

        if (separatorIndex == SIZE_MAX)
            goto SeparatorNotFound;

        separatorLength = sizeof(WCHAR);
        goto SeparatorFound;
    }

    if (input.Length == 0)
        goto SeparatorNotFound;

    // Build the character set lookup table.

    charSet = Separator->Buffer;
    charSetCount = Separator->Length / sizeof(WCHAR);
    memset(charSetTable, 0, sizeof(charSetTable));
    charSetTableComplete = TRUE;

    for (i = 0; i < charSetCount; i++)
    {
        c = charSet[i];

        if (Flags & PH_SPLIT_CASE_INSENSITIVE)
            c = PhUpcaseUnicodeChar(c);

        charSetTable[c & 0xff] = TRUE;

        if (c >= 256)
            charSetTableComplete = FALSE;
    }

    // Perform the search.

    i = input.Length / sizeof(WCHAR);
    separatorLength = sizeof(WCHAR);

    if (!(Flags & PH_SPLIT_START_AT_END))
    {
        s = input.Buffer;
        direction = 1;
    }
    else
    {
        s = PTR_ADD_OFFSET(input.Buffer, input.Length - sizeof(WCHAR));
        direction = -1;
    }

    do
    {
        c = *s;

        if (Flags & PH_SPLIT_CASE_INSENSITIVE)
            c = PhUpcaseUnicodeChar(c);

        if (c < 256 && charSetTableComplete)
        {
            if (!(Flags & PH_SPLIT_COMPLEMENT_CHAR_SET))
            {
                if (charSetTable[c])
                    goto CharFound;
            }
            else
            {
                if (!charSetTable[c])
                    goto CharFound;
            }
        }
        else
        {
            if (!(Flags & PH_SPLIT_COMPLEMENT_CHAR_SET))
            {
                if (charSetTable[c & 0xff])
                {
                    if (!(Flags & PH_SPLIT_CASE_INSENSITIVE) || (Flags & PH_SPLIT_CHAR_SET_IS_UPPERCASE))
                    {
                        for (j = 0; j < charSetCount; j++)
                        {
                            if (charSet[j] == c)
                                goto CharFound;
                        }
                    }
                    else
                    {
                        for (j = 0; j < charSetCount; j++)
                        {
                            if (PhUpcaseUnicodeChar(charSet[j]) == c)
                                goto CharFound;
                        }
                    }
                }
            }
            else
            {
                if (charSetTable[c & 0xff])
                {
                    if (!(Flags & PH_SPLIT_CASE_INSENSITIVE) || (Flags & PH_SPLIT_CHAR_SET_IS_UPPERCASE))
                    {
                        for (j = 0; j < charSetCount; j++)
                        {
                            if (charSet[j] == c)
                                break;
                        }
                    }
                    else
                    {
                        for (j = 0; j < charSetCount; j++)
                        {
                            if (PhUpcaseUnicodeChar(charSet[j]) == c)
                                break;
                        }
                    }

                    if (j == charSetCount)
                        goto CharFound;
                }
                else
                {
                    goto CharFound;
                }
            }
        }

        s += direction;
    } while (--i != 0);

    goto SeparatorNotFound;

CharFound:
    separatorIndex = s - input.Buffer;

SeparatorFound:
    FirstPart->Buffer = input.Buffer;
    FirstPart->Length = separatorIndex * sizeof(WCHAR);
    SecondPart->Buffer = PTR_ADD_OFFSET(input.Buffer, separatorIndex * sizeof(WCHAR) + separatorLength);
    SecondPart->Length = input.Length - separatorIndex * sizeof(WCHAR) - separatorLength;

    if (SeparatorPart)
    {
        SeparatorPart->Buffer = input.Buffer + separatorIndex;
        SeparatorPart->Length = separatorLength;
    }

    return TRUE;

SeparatorNotFound:
    FirstPart->Buffer = input.Buffer;
    FirstPart->Length = input.Length;
    SecondPart->Buffer = NULL;
    SecondPart->Length = 0;

    if (SeparatorPart)
    {
        SeparatorPart->Buffer = NULL;
        SeparatorPart->Length = 0;
    }

    return FALSE;
}

/**
 * Splits a string into an array of strings.
 *
 * \param Input The input string.
 * \param Separator The character to split at.
 * \param Strings Receives the allocated array of string pointers.
 * \param NumberOfStrings Receives the number of strings in the array.
 * \remarks The returned array and strings must be freed using PhFreeStringArray().
 */
VOID PhSplitStringRef(
    _In_ PCPH_STRINGREF Input,
    _In_ WCHAR Separator,
    _Out_ PVOID **Strings,
    _Out_ PULONG NumberOfStrings
    )
{
    PH_ARRAY array;
    PH_STRINGREF remainingPart;
    PH_STRINGREF part;

    PhInitializeArray(&array, sizeof(PPH_STRING), 4);
    remainingPart = *Input;

    while (PhSplitStringRefAtChar(&remainingPart, Separator, &part, &remainingPart))
    {
        if (part.Length > 0)
        {
            PPH_STRING string = PhCreateString2(&part);
            PhAddItemArray(&array, &string);
        }
    }

    if (remainingPart.Length > 0)
    {
        PPH_STRING string = PhCreateString2(&remainingPart);
        PhAddItemArray(&array, &string);
    }

    *NumberOfStrings = (ULONG)PhFinalArrayCount(&array);
    *Strings = (PVOID *)PhFinalArrayItems(&array);
}

/**
 * Frees an array created by PhSplitStringRef().
 *
 * \param Strings The array of string pointers.
 * \param NumberOfStrings The number of strings in the array.
 */
VOID PhFreeStringArray(
    _In_ PVOID *Strings,
    _In_ ULONG NumberOfStrings
    )
{
    for (ULONG i = 0; i < NumberOfStrings; i++)
    {
        PhDereferenceObject(Strings[i]);
    }

    PhFree(Strings);
}

/**
 * Trims characters from the beginning and/or end of a string reference.
 *
 * \param String Pointer to a PH_STRINGREF structure representing the string to be trimmed. The string is modified in place.
 * \param CharSet Pointer to a PH_STRINGREF structure containing the set of characters to trim from the string.
 * \param Flags Specifies trimming options. Can be used to indicate whether to trim from the left, right, or both ends.
 * \remarks This function removes all characters specified in CharSet from the start and/or end of the string referenced by String,
 * depending on the Flags provided.
 */
VOID PhTrimStringRef(
    _Inout_ PPH_STRINGREF String,
    _In_ PCPH_STRINGREF CharSet,
    _In_ ULONG Flags
    )
{
    PWCHAR charSet;
    SIZE_T charSetCount;
    BOOLEAN charSetTable[256];
    BOOLEAN charSetTableComplete;
    SIZE_T i;
    SIZE_T j;
    USHORT c;
    SIZE_T trimCount;
    SIZE_T count;
    PWCHAR s;

    if (!String->Buffer || String->Length == 0 || CharSet->Length == 0)
        return;

    if (CharSet->Length == sizeof(WCHAR))
    {
        c = CharSet->Buffer[0];

        if (!(Flags & PH_TRIM_END_ONLY))
        {
            trimCount = 0;
            count = String->Length / sizeof(WCHAR);
            s = String->Buffer;

            while (count-- != 0)
            {
                if (*s++ != c)
                    break;

                trimCount++;
            }

            PhSkipStringRef(String, trimCount * sizeof(WCHAR));
        }

        if (!(Flags & PH_TRIM_START_ONLY))
        {
            trimCount = 0;
            count = String->Length / sizeof(WCHAR);
            s = PTR_ADD_OFFSET(String->Buffer, String->Length - sizeof(WCHAR));

            while (count-- != 0)
            {
                if (*s-- != c)
                    break;

                trimCount++;
            }

            String->Length -= trimCount * sizeof(WCHAR);
        }

        return;
    }

    // Build the character set lookup table.

    charSet = CharSet->Buffer;
    charSetCount = CharSet->Length / sizeof(WCHAR);
    memset(charSetTable, 0, sizeof(charSetTable));
    charSetTableComplete = TRUE;

    for (i = 0; i < charSetCount; i++)
    {
        c = charSet[i];
        charSetTable[c & 0xff] = TRUE;

        if (c >= 256)
            charSetTableComplete = FALSE;
    }

    // Trim the string.

    if (!(Flags & PH_TRIM_END_ONLY))
    {
        trimCount = 0;
        count = String->Length / sizeof(WCHAR);
        s = String->Buffer;

        while (count-- != 0)
        {
            c = *s++;

            if (!charSetTable[c & 0xff])
                break;

            if (!charSetTableComplete)
            {
                for (j = 0; j < charSetCount; j++)
                {
                    if (charSet[j] == c)
                        goto CharFound;
                }

                break;
            }

CharFound:
            trimCount++;
        }

        PhSkipStringRef(String, trimCount * sizeof(WCHAR));
    }

    if (!(Flags & PH_TRIM_START_ONLY))
    {
        trimCount = 0;
        count = String->Length / sizeof(WCHAR);
        s = PTR_ADD_OFFSET(String->Buffer, String->Length - sizeof(WCHAR));

        while (count-- != 0)
        {
            c = *s--;

            if (!charSetTable[c & 0xff])
                break;

            if (!charSetTableComplete)
            {
                for (j = 0; j < charSetCount; j++)
                {
                    if (charSet[j] == c)
                        goto CharFound2;
                }

                break;
            }

CharFound2:
            trimCount++;
        }

        String->Length -= trimCount * sizeof(WCHAR);
    }
}

/**
 * Creates a string object using a specified length.
 *
 * \param Buffer A null-terminated Unicode string.
 * \param Length The length, in bytes, of the string.
 */
_Use_decl_annotations_
PPH_STRING PhCreateStringEx(
    _In_reads_bytes_opt_(Length) PCWCHAR Buffer,
    _In_ SIZE_T Length
    )
{
    PPH_STRING string;
    SIZE_T size;

    if (!NT_SUCCESS(RtlSizeTAdd(
        Length, 
        UFIELD_OFFSET(PH_STRING, Data) + sizeof(UNICODE_NULL), 
        &size
        )))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateObject(
        size,
        PhStringType
        );

    assert(!(Length & 1));
    string->Length = Length;
    string->Buffer = string->Data;
    *(PWCHAR)PTR_ADD_OFFSET(string->Buffer, Length) = UNICODE_NULL;

    if (Buffer)
    {
        memcpy(string->Buffer, Buffer, Length);
    }

    return string;
}

VOID PhUpperStringRefInto(
    _Inout_ PPH_STRINGREF Destination,
    _In_ PCPH_STRINGREF Source
    )
{
    SIZE_T count;
    SIZE_T i;
    SIZE_T j;

    assert(Destination->Length >= Source->Length);
    count = Source->Length / sizeof(WCHAR);
    i = 0;

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && count >= 32)
    {
        __m512i latin1Max, chunk;

        latin1Max = _mm512_set1_epi16(SHORT_C(0x00FE));

        for (; i + 32 <= count; i += 32)
        {
            chunk = _mm512_loadu_si512((void const*)&Source->Buffer[i]);

            if (_mm512_cmple_epu16_mask(chunk, latin1Max) == 0xffffffffU)
            {
                _mm512_storeu_si512(&Destination->Buffer[i], PhUppercaseLatin1INT512by16(chunk));
            }
            else
            {
                for (j = 0; j < 32; j++)
                    Destination->Buffer[i + j] = PhUpcaseUnicodeChar(Source->Buffer[i + j]);
            }
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && count - i >= 16)
    {
        __m256i latin1Max, chunk;

        latin1Max = _mm256_set1_epi16(SHORT_C(0x00FE));

        for (; i + 16 <= count; i += 16)
        {
            chunk = _mm256_loadu_si256((__m256i const*)&Source->Buffer[i]);

            if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(_mm256_max_epu16(chunk, latin1Max), latin1Max)) == 0xffffffffU)
            {
                _mm256_storeu_si256((__m256i*)&Destination->Buffer[i], PhUppercaseLatin1INT256by16(chunk));
            }
            else
            {
                for (j = 0; j < 16; j++)
                    Destination->Buffer[i + j] = PhUpcaseUnicodeChar(Source->Buffer[i + j]);
            }
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && count - i >= 8)
    {
        PH_INT128 chunk, latin1;

        for (; i + 8 <= count; i += 8)
        {
            chunk = PhLoadINT128U((PLONG)&Source->Buffer[i]);
            latin1 = PhAndNotINT128(
                PhCompareEqINT128by16(chunk, PhSetINT128by16(SHORT_C(0x00FF))),
                PhCompareEqINT128by16(PhAndINT128(chunk, PhSetINT128by16(SHORT_C(0xFF00))), PhSetZeroINT128())
                );

            if (PhMoveMaskINT128by8(latin1) == 0xffff)
            {
                PhStoreINT128U((PLONG)&Destination->Buffer[i], PhUppercaseLatin1INT128by16(chunk));
            }
            else
            {
                for (j = 0; j < 8; j++)
                    Destination->Buffer[i + j] = PhUpcaseUnicodeChar(Source->Buffer[i + j]);
            }
        }
    }

    for (; i < count; i++)
        Destination->Buffer[i] = PhUpcaseUnicodeChar(Source->Buffer[i]);

    Destination->Length = Source->Length;
}

VOID PhLowerStringRefInto(
    _Inout_ PPH_STRINGREF Destination,
    _In_ PCPH_STRINGREF Source
    )
{
    SIZE_T count;
    SIZE_T i;
    SIZE_T j;

    assert(Destination->Length >= Source->Length);
    count = Source->Length / sizeof(WCHAR);
    i = 0;

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && count >= 32)
    {
        __m512i latin1Max, chunk;

        latin1Max = _mm512_set1_epi16(SHORT_C(0x00FF));

        for (; i + 32 <= count; i += 32)
        {
            chunk = _mm512_loadu_si512((void const*)&Source->Buffer[i]);

            if (_mm512_cmple_epu16_mask(chunk, latin1Max) == 0xffffffffU)
            {
                _mm512_storeu_si512(&Destination->Buffer[i], PhLowercaseLatin1INT512by16(chunk));
            }
            else
            {
                for (j = 0; j < 32; j++)
                    Destination->Buffer[i + j] = PhDowncaseUnicodeChar(Source->Buffer[i + j]);
            }
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && count - i >= 16)
    {
        __m256i latin1Max, chunk;

        latin1Max = _mm256_set1_epi16(SHORT_C(0x00FF));

        for (; i + 16 <= count; i += 16)
        {
            chunk = _mm256_loadu_si256((__m256i const*)&Source->Buffer[i]);

            if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(_mm256_max_epu16(chunk, latin1Max), latin1Max)) == 0xffffffffU)
            {
                _mm256_storeu_si256((__m256i*)&Destination->Buffer[i], PhLowercaseLatin1INT256by16(chunk));
            }
            else
            {
                for (j = 0; j < 16; j++)
                    Destination->Buffer[i + j] = PhDowncaseUnicodeChar(Source->Buffer[i + j]);
            }
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && count - i >= 8)
    {
        PH_INT128 chunk, latin1;

        for (; i + 8 <= count; i += 8)
        {
            chunk = PhLoadINT128U((PLONG)&Source->Buffer[i]);
            latin1 = PhCompareEqINT128by16(PhAndINT128(chunk, PhSetINT128by16(SHORT_C(0xFF00))), PhSetZeroINT128());

            if (PhMoveMaskINT128by8(latin1) == 0xffff)
            {
                PhStoreINT128U((PLONG)&Destination->Buffer[i], PhLowercaseLatin1INT128by16(chunk));
            }
            else
            {
                for (j = 0; j < 8; j++)
                    Destination->Buffer[i + j] = PhDowncaseUnicodeChar(Source->Buffer[i + j]);
            }
        }
    }

    for (; i < count; i++)
        Destination->Buffer[i] = PhDowncaseUnicodeChar(Source->Buffer[i]);

    Destination->Length = Source->Length;
}

/**
 * Creates a string object using a specified length and mode.
 *
 * \param String A string reference to create a new string object from.
 * \param Flags A combination of PH_STRING flags.
 * \param TrimCharSet A string containing characters to trim. If NULL, no trimming is performed.
 */
_Use_decl_annotations_
PPH_STRING PhCreateString3(
    _In_ PCPH_STRINGREF String,
    _In_ ULONG Flags,
    _In_opt_ PCPH_STRINGREF TrimCharSet
    )
{
    PPH_STRING string;
    PH_STRINGREF sr;
    SIZE_T size;

    sr = *String;
    if (TrimCharSet)
        PhTrimStringRef(&sr, TrimCharSet, Flags & PH_STRING_TRIM_MASK);

    if (!NT_SUCCESS(RtlSizeTAdd(
        sr.Length,
        UFIELD_OFFSET(PH_STRING, Data) + sizeof(UNICODE_NULL),
        &size
        )))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateObject(
        size,
        PhStringType
        );

    assert(!(sr.Length & 1));
    string->Length = sr.Length;
    string->Buffer = string->Data;
    *(PWCHAR)PTR_ADD_OFFSET(string->Buffer, sr.Length) = UNICODE_NULL;

    if (!sr.Buffer)
        return string;

    if (!(Flags & PH_STRING_CASE_MASK))
    {
        RtlCopyMemory(string->Buffer, sr.Buffer, sr.Length);
        return string;
    }

    if (Flags & PH_STRING_UPPER_CASE)
        PhUpperStringRefInto(&string->sr, &sr);
    else
        PhLowerStringRefInto(&string->sr, &sr);

    return string;
}

/**
 * Obtains a reference to a zero-length string.
 */
PPH_STRING PhReferenceEmptyString(
    VOID
    )
{
    PPH_STRING string;
    PPH_STRING newString;

    // Initial lightweight atomic read
    string = ReadPointerAcquire(&PhSharedEmptyString);

    if (!string)
    {
        newString = PhCreateStringEx(NULL, 0);

        // Final atomic compare-and-swap
        string = InterlockedCompareExchangePointer(
            &PhSharedEmptyString,
            newString,
            NULL
            );

        if (string)
        {
            PhDereferenceObject(newString);
        }
        else
        {
            string = newString; // success
        }
    }

    return PhReferenceObject(string);
}

/**
 * Concatenates multiple strings.
 *
 * \param Count The number of strings to concatenate.
 * \param ... The list of strings.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStrings(
    _In_ ULONG Count,
    ...
    )
{
    PPH_STRING string;
    va_list argptr;

    va_start(argptr, Count);
    string = PhConcatStrings_V(Count, argptr);
    va_end(argptr);

    return string;
}

/**
 * Concatenates multiple strings.
 *
 * \param Count The number of strings to concatenate.
 * \param ArgPtr A pointer to an array of strings.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStrings_V(
    _In_ ULONG Count,
    _In_ va_list ArgPtr
    )
{
    va_list argptr;
    ULONG i;
    SIZE_T totalLength;
    SIZE_T stringLength;
    SIZE_T cachedLengths[PH_CONCAT_STRINGS_LENGTH_CACHE_SIZE];
    PWSTR arg;
    PPH_STRING string;

    // Compute the total length, in bytes, of the strings.

    totalLength = 0;
    argptr = ArgPtr;

    for (i = 0; i < Count; i++)
    {
        arg = va_arg(argptr, PWSTR);
        stringLength = PhCountStringZ(arg) * sizeof(WCHAR);

        if (!NT_SUCCESS(RtlSizeTAdd(totalLength, stringLength, &totalLength)))
        {
            PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
        }

        if (i < PH_CONCAT_STRINGS_LENGTH_CACHE_SIZE)
        {
            cachedLengths[i] = stringLength;
        }
    }

    // Create the string.

    string = PhCreateStringEx(NULL, totalLength);
    totalLength = 0;

    // Append the strings one by one.

    argptr = ArgPtr;

    for (i = 0; i < Count; i++)
    {
        arg = va_arg(argptr, PWSTR);

        if (i < PH_CONCAT_STRINGS_LENGTH_CACHE_SIZE)
            stringLength = cachedLengths[i];
        else
            stringLength = PhCountStringZ(arg) * sizeof(WCHAR);

        memcpy(
            PTR_ADD_OFFSET(string->Buffer, totalLength),
            arg,
            stringLength
            );
        totalLength += stringLength;
    }

    return string;
}

/**
 * Concatenates two strings.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStrings2(
    _In_ PCWSTR String1,
    _In_ PCWSTR String2
    )
{
    PPH_STRING string;
    SIZE_T length1;
    SIZE_T length2;
    SIZE_T length;

    length1 = PhCountStringZ(String1) * sizeof(WCHAR);
    length2 = PhCountStringZ(String2) * sizeof(WCHAR);

    if (!NT_SUCCESS(RtlSizeTAdd(length1, length2, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateStringEx(NULL, length);

    memcpy(
        string->Buffer,
        String1,
        length1
        );
    memcpy(
        PTR_ADD_OFFSET(string->Buffer, length1),
        String2,
        length2
        );

    return string;
}

/**
 * Concatenates two strings.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStringRef2(
    _In_ PCPH_STRINGREF String1,
    _In_ PCPH_STRINGREF String2
    )
{
    PPH_STRING string;
    SIZE_T length;

    assert(!(String1->Length & 1));
    assert(!(String2->Length & 1));

    if (!NT_SUCCESS(RtlSizeTAdd(String1->Length, String2->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateStringEx(NULL, length);

    memcpy(
        string->Buffer,
        String1->Buffer,
        String1->Length
        );
    memcpy(
        PTR_ADD_OFFSET(string->Buffer, String1->Length),
        String2->Buffer,
        String2->Length
        );

    return string;
}

/**
 * Concatenates three strings.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 * \param String3 The third string.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStringRef3(
    _In_ PCPH_STRINGREF String1,
    _In_ PCPH_STRINGREF String2,
    _In_ PCPH_STRINGREF String3
    )
{
    PPH_STRING string;
    SIZE_T length;
    PUCHAR buffer;

    assert(!(String1->Length & 1));
    assert(!(String2->Length & 1));
    assert(!(String3->Length & 1));

    if (!NT_SUCCESS(RtlSizeTAdd(String1->Length, String2->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    if (!NT_SUCCESS(RtlSizeTAdd(length, String3->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateStringEx(NULL, length);

    buffer = (PUCHAR)string->Buffer;
    memcpy(buffer, String1->Buffer, String1->Length);

    buffer += String1->Length;
    memcpy(buffer, String2->Buffer, String2->Length);

    buffer += String2->Length;
    memcpy(buffer, String3->Buffer, String3->Length);

    return string;
}

/**
 * Concatenates four strings.
 *
 * \param String1 The first string.
 * \param String2 The second string.
 * \param String3 The third string.
 * \param String4 The forth string.
 */
_Use_decl_annotations_
PPH_STRING PhConcatStringRef4(
    _In_ PCPH_STRINGREF String1,
    _In_ PCPH_STRINGREF String2,
    _In_ PCPH_STRINGREF String3,
    _In_ PCPH_STRINGREF String4
    )
{
    PPH_STRING string;
    SIZE_T length;
    PUCHAR buffer;

    assert(!(String1->Length & 1));
    assert(!(String2->Length & 1));
    assert(!(String3->Length & 1));
    assert(!(String4->Length & 1));

    if (!NT_SUCCESS(RtlSizeTAdd(String1->Length, String2->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    if (!NT_SUCCESS(RtlSizeTAdd(length, String3->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    if (!NT_SUCCESS(RtlSizeTAdd(length, String4->Length, &length)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateStringEx(NULL, length);

    buffer = (PUCHAR)string->Buffer;
    memcpy(buffer, String1->Buffer, String1->Length);

    buffer += String1->Length;
    memcpy(buffer, String2->Buffer, String2->Length);

    buffer += String2->Length;
    memcpy(buffer, String3->Buffer, String3->Length);

    buffer += String3->Length;
    memcpy(buffer, String4->Buffer, String4->Length);

    return string;
}

/**
 * Creates a string using format specifiers.
 *
 * \param Format The format-control string.
 * \param ... The list of arguments.
 */
_Use_decl_annotations_
PPH_STRING PhFormatString(
    _In_ _Printf_format_string_ PCWSTR Format,
    ...
    )
{
    PPH_STRING string;
    va_list argptr;

    va_start(argptr, Format);
    string = PhFormatString_V(Format, argptr);
    va_end(argptr);

    return string;
}

/**
 * Creates a string using format specifiers.
 *
 * \param Format The format-control string.
 * \param ArgPtr A pointer to the list of arguments.
 */
_Use_decl_annotations_
PPH_STRING PhFormatString_V(
    _In_ _Printf_format_string_ PCWSTR Format,
    _In_ va_list ArgPtr
    )
{
    PPH_STRING string;
    SIZE_T lengthInBytes;
    LONG length;

    length = _vscwprintf(Format, ArgPtr);

    if (length < 0 || (SIZE_T)length >= NTSTRSAFE_MAX_CCH)
    {
        return NULL;
    }

    if (!NT_SUCCESS(RtlSizeTMult((SIZE_T)length, sizeof(WCHAR), &lengthInBytes)))
    {
        return NULL;
    }

    string = PhCreateStringEx(NULL, lengthInBytes);

    if (!NT_SUCCESS(RtlStringCchVPrintfW(
        string->Buffer,
        (SIZE_T)length + 1,
        Format,
        ArgPtr
        )))
    {
        PhDereferenceObject(string);
        return NULL;
    }

    return string;
}

/**
 * Creates a bytes object.
 *
 * \param Buffer An array of bytes.
 * \param Length The length of \a Buffer, in bytes.
 */
PPH_BYTES PhCreateBytesEx(
    _In_opt_ PCCH Buffer,
    _In_ SIZE_T Length
    )
{
    PPH_BYTES bytes;
    SIZE_T size;

    if (!NT_SUCCESS(RtlSizeTAdd(
        Length, 
        UFIELD_OFFSET(PH_BYTES, Data) + sizeof(ANSI_NULL), // Null terminator for compatibility
        &size
        )))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    bytes = PhCreateObject(
        size,
        PhBytesType
        );

    bytes->Length = Length;
    bytes->Buffer = bytes->Data;
    bytes->Buffer[Length] = ANSI_NULL;

    if (Buffer)
    {
        memcpy(bytes->Buffer, Buffer, Length);
    }

    return bytes;
}

/**
 * Formats a string using the specified format and argument list.
 *
 * \param Format A printf-style format string.
 * \param ArgPtr A va_list containing the arguments to format.
 * \return A pointer to a PPH_BYTES structure containing the formatted string.
 */
PPH_BYTES PhFormatBytes_V(
    _In_ _Printf_format_string_ PCSTR Format,
    _In_ va_list ArgPtr
    )
{
    PPH_BYTES string;
    LONG length;

    length = _vscprintf(Format, ArgPtr);

    if (length < 0 || (SIZE_T)length >= NTSTRSAFE_MAX_CCH)
        return NULL;

    string = PhCreateBytesEx(NULL, (SIZE_T)length);

    if (!NT_SUCCESS(RtlStringCchVPrintfA(
        string->Buffer,
        (SIZE_T)length + 1,
        Format,
        ArgPtr
        )))
    {
        PhDereferenceObject(string);
        return NULL;
    }

    return string;
}

/**
 * Formats a sequence of bytes according to a specified format string.
 *
 * \param Format A printf-style format string that specifies how the bytes should be formatted.
 * \param ... Additional arguments required by the format string.
 * \return A pointer to a PPH_BYTES structure containing the formatted bytes.
 */
PPH_BYTES PhFormatBytes(
    _In_ _Printf_format_string_ PCSTR Format,
    ...
    )
{
    PPH_BYTES string;
    va_list argptr;

    va_start(argptr, Format);
    string = PhFormatBytes_V(Format, argptr);
    va_end(argptr);

    return string;
}

/**
 * Writes a code unit to a Unicode decoder.
 *
 * \param Decoder The Unicode decoder.
 * \param CodeUnit The code unit to write.
 * \return TRUE if the code unit was accepted, otherwise FALSE.
 */
BOOLEAN PhWriteUnicodeDecoder(
    _Inout_ PPH_UNICODE_DECODER Decoder,
    _In_ ULONG CodeUnit
    )
{
    switch (Decoder->Encoding)
    {
    case PH_UNICODE_UTF8:
        if (Decoder->InputCount >= 4)
            return FALSE;
        Decoder->u.Utf8.Input[Decoder->InputCount] = (UCHAR)CodeUnit;
        Decoder->InputCount++;
        return TRUE;
    case PH_UNICODE_UTF16:
        if (Decoder->InputCount >= 2)
            return FALSE;
        Decoder->u.Utf16.Input[Decoder->InputCount] = (USHORT)CodeUnit;
        Decoder->InputCount++;
        return TRUE;
    case PH_UNICODE_UTF32:
        if (Decoder->InputCount >= 1)
            return FALSE;
        Decoder->u.Utf32.Input = CodeUnit;
        Decoder->InputCount = 1;
        return TRUE;
    default:
        PhRaiseStatus(STATUS_UNSUCCESSFUL);
    }
}

/**
 * Reads the next buffered code unit from a Unicode decoder.
 *
 * \param Decoder The Unicode decoder.
 * \param CodeUnit Receives the code unit.
 * \return TRUE if a code unit was read, otherwise FALSE.
 */
_Success_(return)
BOOLEAN PhpReadUnicodeDecoder(
    _Inout_ PPH_UNICODE_DECODER Decoder,
    _Out_ PULONG CodeUnit
    )
{
    switch (Decoder->Encoding)
    {
    case PH_UNICODE_UTF8:
        if (Decoder->InputCount == 0)
            return FALSE;
        *CodeUnit = Decoder->u.Utf8.Input[0];
        Decoder->u.Utf8.Input[0] = Decoder->u.Utf8.Input[1];
        Decoder->u.Utf8.Input[1] = Decoder->u.Utf8.Input[2];
        Decoder->u.Utf8.Input[2] = Decoder->u.Utf8.Input[3];
        Decoder->InputCount--;
        return TRUE;
    case PH_UNICODE_UTF16:
        if (Decoder->InputCount == 0)
            return FALSE;
        *CodeUnit = Decoder->u.Utf16.Input[0];
        Decoder->u.Utf16.Input[0] = Decoder->u.Utf16.Input[1];
        Decoder->InputCount--;
        return TRUE;
    case PH_UNICODE_UTF32:
        if (Decoder->InputCount == 0)
            return FALSE;
        *CodeUnit = Decoder->u.Utf32.Input;
        Decoder->InputCount--;
        return TRUE;
    default:
        PhRaiseStatus(STATUS_UNSUCCESSFUL);
    }
}

/**
 * Pushes a code unit back into a Unicode decoder.
 *
 * \param Decoder The Unicode decoder.
 * \param CodeUnit The code unit to restore.
 */
VOID PhpUnreadUnicodeDecoder(
    _Inout_ PPH_UNICODE_DECODER Decoder,
    _In_ ULONG CodeUnit
    )
{
    switch (Decoder->Encoding)
    {
    case PH_UNICODE_UTF8:
        if (Decoder->InputCount >= 4)
            PhRaiseStatus(STATUS_UNSUCCESSFUL);
        Decoder->u.Utf8.Input[3] = Decoder->u.Utf8.Input[2];
        Decoder->u.Utf8.Input[2] = Decoder->u.Utf8.Input[1];
        Decoder->u.Utf8.Input[1] = Decoder->u.Utf8.Input[0];
        Decoder->u.Utf8.Input[0] = (UCHAR)CodeUnit;
        Decoder->InputCount++;
        break;
    case PH_UNICODE_UTF16:
        if (Decoder->InputCount >= 2)
            PhRaiseStatus(STATUS_UNSUCCESSFUL);
        Decoder->u.Utf16.Input[1] = Decoder->u.Utf16.Input[0];
        Decoder->u.Utf16.Input[0] = (USHORT)CodeUnit;
        Decoder->InputCount++;
        break;
    case PH_UNICODE_UTF32:
        if (Decoder->InputCount >= 1)
            PhRaiseStatus(STATUS_UNSUCCESSFUL);
        Decoder->u.Utf32.Input = CodeUnit;
        Decoder->InputCount = 1;
        break;
    default:
        PhRaiseStatus(STATUS_UNSUCCESSFUL);
    }
}

/**
 * Handles an invalid UTF-8 sequence by returning its lead byte as a code point.
 *
 * \param Decoder The Unicode decoder.
 * \param CodePoint Receives the replacement code point.
 * \param Which The number of buffered code units in the invalid sequence.
 * \return TRUE.
 */
BOOLEAN PhpDecodeUtf8Error(
    _Inout_ PPH_UNICODE_DECODER Decoder,
    _Out_ PULONG CodePoint,
    _In_ ULONG Which
    )
{
    if (Which >= 4)
        PhpUnreadUnicodeDecoder(Decoder, Decoder->u.Utf8.CodeUnit4);
    if (Which >= 3)
        PhpUnreadUnicodeDecoder(Decoder, Decoder->u.Utf8.CodeUnit3);
    if (Which >= 2)
        PhpUnreadUnicodeDecoder(Decoder, Decoder->u.Utf8.CodeUnit2);

    *CodePoint = (ULONG)Decoder->u.Utf8.CodeUnit1 + 0xdc00;
    Decoder->State = 0;

    return TRUE;
}

/**
 * Decodes the next available Unicode code point.
 *
 * \param Decoder The Unicode decoder.
 * \param CodePoint Receives the decoded code point.
 * \return TRUE if a code point was decoded, otherwise FALSE.
 */
_Use_decl_annotations_
BOOLEAN PhDecodeUnicodeDecoder(
    _Inout_ PPH_UNICODE_DECODER Decoder,
    _Out_ PULONG CodePoint
    )
{
    ULONG codeUnit;

    while (TRUE)
    {
        switch (Decoder->Encoding)
        {
        case PH_UNICODE_UTF8:
            if (!PhpReadUnicodeDecoder(Decoder, &codeUnit))
                return FALSE;

            switch (Decoder->State)
            {
            case 0:
                Decoder->u.Utf8.CodeUnit1 = (UCHAR)codeUnit;

                if (codeUnit < 0x80)
                {
                    *CodePoint = codeUnit;
                    return TRUE;
                }
                else if (codeUnit < 0xc2)
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 1);
                }
                else if (codeUnit < 0xe0)
                {
                    Decoder->State = 1; // 2 byte sequence
                    continue;
                }
                else if (codeUnit < 0xf0)
                {
                    Decoder->State = 2; // 3 byte sequence
                    continue;
                }
                else if (codeUnit < 0xf5)
                {
                    Decoder->State = 3; // 4 byte sequence
                    continue;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 1);
                }

                break;
            case 1: // 2 byte sequence
                Decoder->u.Utf8.CodeUnit2 = (UCHAR)codeUnit;

                if ((codeUnit & 0xc0) == 0x80)
                {
                    *CodePoint = ((ULONG)Decoder->u.Utf8.CodeUnit1 << 6) + codeUnit - 0x3080;
                    Decoder->State = 0;
                    return TRUE;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 2);
                }

                break;
            case 2: // 3 byte sequence (1)
                Decoder->u.Utf8.CodeUnit2 = (UCHAR)codeUnit;

                if (((codeUnit & 0xc0) == 0x80) &&
                    (Decoder->u.Utf8.CodeUnit1 != 0xe0 || codeUnit >= 0xa0))
                {
                    Decoder->State = 4; // 3 byte sequence (2)
                    continue;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 2);
                }

                break;
            case 3: // 4 byte sequence (1)
                Decoder->u.Utf8.CodeUnit2 = (UCHAR)codeUnit;

                if (((codeUnit & 0xc0) == 0x80) &&
                    (Decoder->u.Utf8.CodeUnit1 != 0xf0 || codeUnit >= 0x90) &&
                    (Decoder->u.Utf8.CodeUnit1 != 0xf4 || codeUnit < 0x90))
                {
                    Decoder->State = 5; // 4 byte sequence (2)
                    continue;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 2);
                }

                break;
            case 4: // 3 byte sequence (2)
                Decoder->u.Utf8.CodeUnit3 = (UCHAR)codeUnit;

                if ((codeUnit & 0xc0) == 0x80)
                {
                    *CodePoint =
                        ((ULONG)Decoder->u.Utf8.CodeUnit1 << 12) +
                        ((ULONG)Decoder->u.Utf8.CodeUnit2 << 6) +
                        codeUnit - 0xe2080;
                    Decoder->State = 0;
                    return TRUE;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 3);
                }

                break;
            case 5: // 4 byte sequence (2)
                Decoder->u.Utf8.CodeUnit3 = (UCHAR)codeUnit;

                if ((codeUnit & 0xc0) == 0x80)
                {
                    Decoder->State = 6; // 4 byte sequence (3)
                    continue;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 3);
                }

                break;
            case 6: // 4 byte sequence (3)
                Decoder->u.Utf8.CodeUnit4 = (UCHAR)codeUnit;

                if ((codeUnit & 0xc0) == 0x80)
                {
                    *CodePoint =
                        ((ULONG)Decoder->u.Utf8.CodeUnit1 << 18) +
                        ((ULONG)Decoder->u.Utf8.CodeUnit2 << 12) +
                        ((ULONG)Decoder->u.Utf8.CodeUnit3 << 6) +
                        codeUnit - 0x3c82080;
                    Decoder->State = 0;
                    return TRUE;
                }
                else
                {
                    return PhpDecodeUtf8Error(Decoder, CodePoint, 4);
                }

                break;
            }

            return FALSE;
        case PH_UNICODE_UTF16:
            if (!PhpReadUnicodeDecoder(Decoder, &codeUnit))
                return FALSE;

            switch (Decoder->State)
            {
            case 0:
                if (PH_UNICODE_UTF16_IS_HIGH_SURROGATE(codeUnit))
                {
                    Decoder->u.Utf16.CodeUnit = (USHORT)codeUnit;
                    Decoder->State = 1;
                    continue;
                }
                else
                {
                    *CodePoint = codeUnit;
                    return TRUE;
                }
                break;
            case 1:
                if (PH_UNICODE_UTF16_IS_LOW_SURROGATE(codeUnit))
                {
                    *CodePoint = PH_UNICODE_UTF16_TO_CODE_POINT(Decoder->u.Utf16.CodeUnit, codeUnit);
                    Decoder->State = 0;
                    return TRUE;
                }
                else
                {
                    *CodePoint = Decoder->u.Utf16.CodeUnit;
                    PhpUnreadUnicodeDecoder(Decoder, codeUnit);
                    Decoder->State = 0;
                    return TRUE;
                }
                break;
            }

            return FALSE;
        case PH_UNICODE_UTF32:
            if (PhpReadUnicodeDecoder(Decoder, CodePoint))
                return TRUE;
            return FALSE;
        default:
            return FALSE;
        }
    }
}

/**
 * Encodes a Unicode code point as a sequence of code units.
 *
 * \param Encoding The target encoding, specified by a \c PH_UNICODE_* value.
 * \param CodePoint The Unicode code point to encode.
 * \param CodeUnits A buffer that receives the encoded code units, or NULL to query the required count.
 * \param NumberOfCodeUnits Receives the number of code units produced.
 * \return TRUE if the code point was encoded, otherwise FALSE.
 */
_Use_decl_annotations_
BOOLEAN PhEncodeUnicode(
    _In_ UCHAR Encoding,
    _In_ ULONG CodePoint,
    _Out_opt_ PVOID CodeUnits,
    _Out_ PULONG NumberOfCodeUnits
    )
{
    switch (Encoding)
    {
    case PH_UNICODE_UTF8:
        {
            PUCHAR codeUnits = CodeUnits;

            if (CodePoint < 0x80)
            {
                *NumberOfCodeUnits = 1;

                if (codeUnits)
                    codeUnits[0] = (UCHAR)CodePoint;
            }
            else if (CodePoint <= 0x7ff)
            {
                *NumberOfCodeUnits = 2;

                if (codeUnits)
                {
                    codeUnits[0] = (UCHAR)(CodePoint >> 6) + 0xc0;
                    codeUnits[1] = (UCHAR)(CodePoint & 0x3f) + 0x80;
                }
            }
            else if (CodePoint <= 0xffff)
            {
                *NumberOfCodeUnits = 3;

                if (codeUnits)
                {
                    codeUnits[0] = (UCHAR)(CodePoint >> 12) + 0xe0;
                    codeUnits[1] = (UCHAR)((CodePoint >> 6) & 0x3f) + 0x80;
                    codeUnits[2] = (UCHAR)(CodePoint & 0x3f) + 0x80;
                }
            }
            else if (CodePoint <= PH_UNICODE_MAX_CODE_POINT)
            {
                *NumberOfCodeUnits = 4;

                if (codeUnits)
                {
                    codeUnits[0] = (UCHAR)(CodePoint >> 18) + 0xf0;
                    codeUnits[1] = (UCHAR)((CodePoint >> 12) & 0x3f) + 0x80;
                    codeUnits[2] = (UCHAR)((CodePoint >> 6) & 0x3f) + 0x80;
                    codeUnits[3] = (UCHAR)(CodePoint & 0x3f) + 0x80;
                }
            }
            else
            {
                return FALSE;
            }
        }
        return TRUE;
    case PH_UNICODE_UTF16:
        {
            PUSHORT codeUnits = CodeUnits;

            if (CodePoint < 0x10000)
            {
                *NumberOfCodeUnits = 1;

                if (codeUnits)
                    codeUnits[0] = (USHORT)CodePoint;
            }
            else if (CodePoint <= PH_UNICODE_MAX_CODE_POINT)
            {
                *NumberOfCodeUnits = 2;

                if (codeUnits)
                {
                    codeUnits[0] = PH_UNICODE_UTF16_TO_HIGH_SURROGATE(CodePoint);
                    codeUnits[1] = PH_UNICODE_UTF16_TO_LOW_SURROGATE(CodePoint);
                }
            }
            else
            {
                return FALSE;
            }
        }
        return TRUE;
    case PH_UNICODE_UTF32:
        *NumberOfCodeUnits = 1;
        if (CodeUnits)
            *(PULONG)CodeUnits = CodePoint;
        return TRUE;
    default:
        return FALSE;
    }
}

/**
 * Converts an ASCII string to a UTF-16 string by zero-extending each byte.
 *
 * \param Input The original ASCII string.
 * \param InputLength The length of \a Input.
 * \param Output A buffer which will contain the converted string.
 * \remarks Kept out of line so MSVC cannot hoist VEX encoded instructions
 * (such as the zero register) into callers ahead of the PhHasAVX check.
 */
DECLSPEC_NOINLINE
VOID PhZeroExtendToUtf16Buffer(
    _In_reads_bytes_(InputLength) PCCH Input,
    _In_ SIZE_T InputLength,
    _Out_writes_bytes_(InputLength * sizeof(WCHAR)) PWCH Output
    )
{
    SIZE_T inputLength;

    // Overlapping buffers retain the original forward scalar traversal.
    if ((ULONG_PTR)Output >= (ULONG_PTR)Input ?
        (ULONG_PTR)Output - (ULONG_PTR)Input >= InputLength :
        ((ULONG_PTR)Input - (ULONG_PTR)Output) / sizeof(WCHAR) >= InputLength)
    {
#ifdef _ARM64_
        while (InputLength >= 16)
        {
            PhStoreINT256U(Output, PhZeroExtendINT128ToINT256(PhLoadINT128U((PLONG)Input)));
            Input += 16;
            Output += 16;
            InputLength -= 16;
        }
#else
#ifdef _WIN64
        if (PhHasAVX512 && InputLength >= 64)
        {
            do
            {
                _mm512_storeu_si512(Output, _mm512_cvtepu8_epi16(_mm256_loadu_si256((const __m256i*)Input)));
                Input += 32;
                Output += 32;
                InputLength -= 32;
            } while (InputLength >= 32);
            PhZeroUpper();
        }
#endif
        if (PhHasAVX && InputLength >= 16)
        {
            do
            {
                PhStoreINT256U(Output, PhZeroExtendINT128ToINT256(PhLoadINT128U((PLONG)Input)));
                Input += 16;
                Output += 16;
                InputLength -= 16;
            } while (InputLength >= 16);
            PhZeroUpper();
        }
        if (PhHasIntrinsics)
        {
            while (InputLength >= 16)
            {
                PH_INT128 value = PhLoadINT128U((PLONG)Input);
                PhStoreINT128U((PLONG)(Output), PhUnpackLowINT128by8(value, PhSetZeroINT128()));
                PhStoreINT128U((PLONG)(Output + 8), PhUnpackHighINT128by8(value, PhSetZeroINT128()));
                Input += 16;
                Output += 16;
                InputLength -= 16;
            }
        }
#endif
    }

    inputLength = InputLength & -4;

    if (inputLength)
    {
        do
        {
            Output[0] = C_1uTo2(Input[0]);
            Output[1] = C_1uTo2(Input[1]);
            Output[2] = C_1uTo2(Input[2]);
            Output[3] = C_1uTo2(Input[3]);
            Input += 4;
            Output += 4;
            inputLength -= 4;
        } while (inputLength != 0);
    }

    switch (InputLength & 3)
    {
    case 3:
        *Output++ = C_1uTo2(*Input++);
    case 2:
        *Output++ = C_1uTo2(*Input++);
    case 1:
        *Output++ = C_1uTo2(*Input++);
    }
}

/**
 * Converts a zero-terminated ANSI string to a UTF-16 string, extending the input as needed.
 *
 * \param Input Pointer to the input ANSI string.
 * \param InputLength Length of the input string in bytes.
 * \return A pointer to a PPH_STRING containing the UTF-16 representation of the input string.
 */
PPH_STRING PhZeroExtendToUtf16Ex(
    _In_reads_bytes_(InputLength) PCCH Input,
    _In_ SIZE_T InputLength
    )
{
    PPH_STRING string;

    string = PhCreateStringEx(NULL, InputLength * sizeof(WCHAR));
    PhZeroExtendToUtf16Buffer(Input, InputLength, string->Buffer);

    return string;
}

/**
 * Converts a UTF-16 string to an ASCII string by truncating each character to 8 bits.
 * This is the inverse of PhZeroExtendToUtf16Buffer().
 *
 * \param Input The original UTF-16 string.
 * \param InputLength The length of \a Input, in characters.
 * \param Output A buffer which will contain the converted string.
 * \remarks No validation is performed. Characters above 0x7F are silently corrupted
 * (e.g. U+0100 becomes 0x00), so the caller must ensure \a Input is pure ASCII.
 * Use PhConvertUtf16ToAsciiEx() or RtlUnicodeToUTF8N() for untrusted input.
 * The output is not null-terminated.
 */
VOID PhTruncateToAsciiBuffer(
    _In_reads_(InputLength) PCWCH Input,
    _In_ SIZE_T InputLength,
    _Out_writes_bytes_(InputLength) PCH Output
    )
{
    SIZE_T inputLength;

    // Overlapping buffers retain the original forward scalar traversal.
    if ((ULONG_PTR)Output >= (ULONG_PTR)Input ?
        ((ULONG_PTR)Output - (ULONG_PTR)Input) / sizeof(WCHAR) >= InputLength :
        (ULONG_PTR)Input - (ULONG_PTR)Output >= InputLength)
    {
#ifndef _ARM64_
#ifdef _WIN64
        if (PhHasAVX512 && InputLength >= 64)
        {
            do
            {
                _mm256_storeu_si256((__m256i*)Output, _mm512_cvtepi16_epi8(_mm512_loadu_si512((const void*)Input)));
                Input += 32;
                Output += 32;
                InputLength -= 32;
            } while (InputLength >= 32);
            PhZeroUpper();
        }
#endif
        if (PhHasAVX && InputLength >= 32)
        {
            do
            {
                __m256i mask = _mm256_set1_epi16(0xff);
                __m256i low = _mm256_and_si256(_mm256_loadu_si256((const __m256i*)Input), mask);
                __m256i high = _mm256_and_si256(_mm256_loadu_si256((const __m256i*)(Input + 16)), mask);
                __m256i packed = _mm256_packus_epi16(low, high);
                packed = _mm256_permute4x64_epi64(packed, _MM_SHUFFLE(3, 1, 2, 0));
                _mm256_storeu_si256((__m256i*)Output, packed);
                Input += 32;
                Output += 32;
                InputLength -= 32;
            } while (InputLength >= 32);
            PhZeroUpper();
        }
#endif
        if (PhHasIntrinsics)
        {
            while (InputLength >= 16)
            {
                PhStoreINT128U((PLONG)(Output), PhTruncateINT128by16To8(
                    PhLoadINT128U((PLONG)Input), PhLoadINT128U((PLONG)(Input + 8))));
                Input += 16;
                Output += 16;
                InputLength -= 16;
            }
        }
    }

    inputLength = InputLength & -4;

    if (inputLength)
    {
        do
        {
            Output[0] = (CHAR)Input[0];
            Output[1] = (CHAR)Input[1];
            Output[2] = (CHAR)Input[2];
            Output[3] = (CHAR)Input[3];
            Input += 4;
            Output += 4;
            inputLength -= 4;
        } while (inputLength != 0);
    }

    switch (InputLength & 3)
    {
    case 3:
        *Output++ = (CHAR)*Input++;
    case 2:
        *Output++ = (CHAR)*Input++;
    case 1:
        *Output++ = (CHAR)*Input++;
    }
}

#ifndef _ARM64_
/**
 * Narrows leading ASCII UTF-16 characters to bytes (AVX2).
 *
 * \param Buffer Pointer to the UTF-16 characters.
 * \param Length Number of characters available in Buffer.
 * \param Output Receives the narrowed bytes.
 * \return The number of characters converted, a multiple of 16. Conversion stops
 * before the first 16-character block that contains a non-ASCII character.
 * \remarks Kept out of line so MSVC cannot hoist VEX encoded instructions
 * (such as the zero register used by PhInitializeUnicodeDecoder) into the
 * caller ahead of the PhHasAVX check.
 */
DECLSPEC_NOINLINE
SIZE_T PhpConvertUtf16ToAsciiAvx2(
    _In_reads_(Length) PCWCH Buffer,
    _In_ SIZE_T Length,
    _Out_writes_(Length) PCH Output
    )
{
    SIZE_T converted = 0;

    while (Length - converted >= 16)
    {
        __m256i value = _mm256_loadu_si256((const __m256i*)(Buffer + converted));

        if (!_mm256_testz_si256(value, _mm256_set1_epi16((SHORT)0xff80)))
            break;

        PhStoreINT128U((PLONG)(Output + converted), _mm_packus_epi16(
            _mm256_castsi256_si128(value), _mm256_extracti128_si256(value, 1)));
        converted += 16;
    }

    PhZeroUpper();
    return converted;
}
#endif

/**
 * Converts a UTF-16 string to an ASCII byte array.
 *
 * \param Buffer Pointer to the UTF-16 string buffer to convert.
 * \param Length Length of the UTF-16 string, in characters.
 * \param Replacement Character to use when a UTF-16 character cannot be represented in ASCII. Specify ANSI_NULL to omit non-ASCII characters.
 * \return Pointer to a PPH_BYTES structure containing the converted ASCII bytes.
 */
PPH_BYTES PhConvertUtf16ToAsciiEx(
    _In_ PCWCH Buffer,
    _In_ SIZE_T Length,
    _In_ CHAR Replacement
    )
{
    PPH_BYTES bytes;
    PH_UNICODE_DECODER decoder;
    PWCH in;
    SIZE_T inRemaining;
    PCH out;
    SIZE_T outLength;
    ULONG codePoint;

    bytes = PhCreateBytesEx(NULL, Length / sizeof(WCHAR));
    PhInitializeUnicodeDecoder(&decoder, PH_UNICODE_UTF16);
    in = (PWCH)Buffer;
    inRemaining = Length / sizeof(WCHAR);
    out = bytes->Buffer;
    outLength = 0;

    // Stop before the first non-ASCII block so decoder state remains untouched.
#ifndef _ARM64_
    if (PhHasAVX && inRemaining >= 16)
    {
        SIZE_T converted;

        converted = PhpConvertUtf16ToAsciiAvx2(in, inRemaining, out);
        in += converted;
        inRemaining -= converted;
        out += converted;
        outLength += converted;
    }
#endif
    if (PhHasIntrinsics)
    {
        while (inRemaining >= 16)
        {
            PH_INT128 low = PhLoadINT128U((PLONG)in);
            PH_INT128 high = PhLoadINT128U((PLONG)(in + 8));
            PH_INT128 mask = PhSetINT128by16((SHORT)0xff80);
            if (PhMoveMaskINT128by8(PhCompareEqINT128by16(
                PhAndINT128(PhOrINT128(low, high), mask), PhSetZeroINT128())) != 0xffff)
                break;
            PhStoreINT128U((PLONG)(out), PhTruncateINT128by16To8(low, high));
            in += 16;
            inRemaining -= 16;
            out += 16;
            outLength += 16;
        }
    }

    while (inRemaining != 0)
    {
        PhWriteUnicodeDecoder(&decoder, (USHORT)*in);
        in++;
        inRemaining--;

        while (PhDecodeUnicodeDecoder(&decoder, &codePoint))
        {
            if (codePoint < 0x80)
            {
                *out++ = (CHAR)codePoint;
                outLength++;
            }
            else if (Replacement)
            {
                *out++ = Replacement;
                outLength++;
            }
        }
    }

    bytes->Length = outLength;
    bytes->Buffer[outLength] = ANSI_NULL;

    return bytes;
}

/**
 * Creates a string object from an existing null-terminated multi-byte string.
 *
 * \param Buffer A null-terminated multi-byte string.
 */
PPH_STRING PhConvertMultiByteToUtf16(
    _In_ PCSTR Buffer
    )
{
    return PhConvertMultiByteToUtf16Ex(
        Buffer,
        strlen(Buffer)
        );
}

/**
 * Creates a string object from an existing null-terminated multi-byte string.
 *
 * \param Buffer A null-terminated multi-byte string.
 * \param Length The number of bytes to use.
 */
PPH_STRING PhConvertMultiByteToUtf16Ex(
    _In_ PCSTR Buffer,
    _In_ SIZE_T Length
    )
{
    NTSTATUS status;
    PPH_STRING string;
    ULONG bufferLength;
    ULONG unicodeBytes;

    status = RtlSizeTToULong(Length, &bufferLength);

    if (!NT_SUCCESS(status))
        return NULL;

    status = RtlMultiByteToUnicodeSize(
        &unicodeBytes,
        Buffer,
        bufferLength
        );

    if (!NT_SUCCESS(status))
        return NULL;

    string = PhCreateStringEx(NULL, unicodeBytes);
    status = RtlMultiByteToUnicodeN(
        string->Buffer,
        (ULONG)string->Length,
        NULL,
        Buffer,
        bufferLength
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(string);
        return NULL;
    }

    return string;
}

/**
 * Creates a multi-byte string from an existing null-terminated UTF-16 string.
 *
 * \param Buffer A null-terminated UTF-16 string.
 */
PPH_BYTES PhConvertUtf16ToMultiByte(
    _In_ PCWSTR Buffer
    )
{
    return PhConvertUtf16ToMultiByteEx(
        Buffer,
        PhCountStringZ(Buffer) * sizeof(WCHAR)
        );
}

/**
 * Creates a multi-byte string from an existing null-terminated UTF-16 string.
 *
 * \param Buffer A null-terminated UTF-16 string.
 * \param Length The number of bytes to use.
 */
PPH_BYTES PhConvertUtf16ToMultiByteEx(
    _In_ PCWCH Buffer,
    _In_ SIZE_T Length
    )
{
    NTSTATUS status;
    PPH_BYTES bytes;
    ULONG bufferLength;
    ULONG multiByteLength;

    status = RtlSizeTToULong(Length, &bufferLength);

    if (!NT_SUCCESS(status))
        return NULL;

    status = RtlUnicodeToMultiByteSize(
        &multiByteLength,
        Buffer,
        bufferLength
        );

    if (!NT_SUCCESS(status))
        return NULL;

    bytes = PhCreateBytesEx(NULL, multiByteLength);
    status = RtlUnicodeToMultiByteN(
        bytes->Buffer,
        (ULONG)bytes->Length,
        NULL,
        Buffer,
        bufferLength
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(bytes);
        return NULL;
    }

    return bytes;
}

/**
 * Converts a UTF-8 encoded string to its UTF-16 equivalent and calculates the size in bytes of the resulting UTF-16 string.
 *
 * \param BytesInUtf16String Pointer to a variable that receives the size in bytes of the UTF-16 string.
 * \param Utf8String Pointer to the UTF-8 encoded input string.
 * \param BytesInUtf8String The size in bytes of the UTF-8 input string.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhConvertUtf8ToUtf16Size(
    _Out_ PSIZE_T BytesInUtf16String,
    _In_reads_bytes_(BytesInUtf8String) PCCH Utf8String,
    _In_ SIZE_T BytesInUtf8String
    )
{
#if defined(PH_NATIVE_STRING_CONVERSION)
    NTSTATUS status;
    ULONG bytesInUtf16String;
    ULONG bytesInUtf8String;
    SIZE_T i = 0;

    status = RtlSizeTToULong(BytesInUtf8String, &bytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && BytesInUtf8String >= 64)
    {
        while (BytesInUtf8String - i >= 64)
        {
            __m512i v = _mm512_loadu_si512((void const*)(Utf8String + i));

            if (_mm512_movepi8_mask(v) != 0)
            {
                PhZeroUpper();
                goto FallbackRtl;
            }

            i += 64;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && BytesInUtf8String - i >= 32)
    {
        while (BytesInUtf8String - i >= 32)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)(Utf8String + i));

            if (_mm256_movemask_epi8(v) != 0)
            {
                PhZeroUpper();
                goto FallbackRtl;
            }

            i += 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && BytesInUtf8String - i >= 16)
    {
        while (BytesInUtf8String - i >= 16)
        {
            PH_INT128 v = PhLoadINT128U((PLONG)(Utf8String + i));

            if (PhMoveMaskINT128by8(v) != 0)
                goto FallbackRtl;

            i += 16;
        }
    }

    while (i < BytesInUtf8String)
    {
        if ((UCHAR)Utf8String[i] >= 0x80)
            goto FallbackRtl;

        i++;
    }

    if (BytesInUtf16String)
        *BytesInUtf16String = i * sizeof(WCHAR);

    return STATUS_SUCCESS;

FallbackRtl:
    status = RtlSizeTToULong(BytesInUtf8String - i, &bytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlUTF8ToUnicodeN(
        NULL,
        0,
        &bytesInUtf16String,
        Utf8String + i,
        bytesInUtf8String
        );

    if (NT_SUCCESS(status))
    {
        if (BytesInUtf16String)
        {
            *BytesInUtf16String = i * sizeof(WCHAR) + bytesInUtf16String;
        }
    }

    return status;
#else
    NTSTATUS status;
    PH_UNICODE_DECODER decoder;
    PCH in;
    SIZE_T inRemaining;
    SIZE_T bytesInUtf16String;
    ULONG codePoint;
    ULONG numberOfCodeUnits;

    status = STATUS_SUCCESS;
    PhInitializeUnicodeDecoder(&decoder, PH_UNICODE_UTF8);
    in = Utf8String;
    inRemaining = BytesInUtf8String;
    bytesInUtf16String = 0;

    while (inRemaining != 0)
    {
        PhWriteUnicodeDecoder(&decoder, (UCHAR)*in);
        in++;
        inRemaining--;

        while (PhDecodeUnicodeDecoder(&decoder, &codePoint))
        {
            if (PhEncodeUnicode(PH_UNICODE_UTF16, codePoint, NULL, &numberOfCodeUnits))
            {
                bytesInUtf16String += numberOfCodeUnits * sizeof(WCHAR);
            }
            else
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
        }

        if (!NT_SUCCESS(status))
            break;
    }

    *BytesInUtf16String = bytesInUtf16String;

    return status;
#endif
}

/**
 * Converts a UTF-8 encoded string to a UTF-16 encoded buffer.
 *
 * \param Utf16String Pointer to the buffer that receives the converted UTF-16 string.
 * \param MaxBytesInUtf16String The maximum number of bytes that can be written to Utf16String.
 * \param BytesInUtf16String Optional pointer that receives the number of bytes written to Utf16String.
 * \param Utf8String Pointer to the UTF-8 encoded input string.
 * \param BytesInUtf8String The number of bytes in the input UTF-8 string.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhConvertUtf8ToUtf16Buffer(
    _Out_writes_bytes_to_(MaxBytesInUtf16String, *BytesInUtf16String) PWCH Utf16String,
    _In_ SIZE_T MaxBytesInUtf16String,
    _Out_opt_ PSIZE_T BytesInUtf16String,
    _In_reads_bytes_(BytesInUtf8String) PCCH Utf8String,
    _In_ SIZE_T BytesInUtf8String
    )
{
#if defined(PH_NATIVE_STRING_CONVERSION)
    NTSTATUS status;
    ULONG bytesInUtf16String;
    ULONG bytesInUtf8String;
    ULONG maxBytesInUtf16String;
    SIZE_T i = 0;
    SIZE_T maxChars;

    status = RtlSizeTToULong(BytesInUtf8String, &bytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlSizeTToULong(MaxBytesInUtf16String, &maxBytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    maxChars = MaxBytesInUtf16String / sizeof(WCHAR);

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && BytesInUtf8String >= 32 && maxChars >= 32)
    {
        while (BytesInUtf8String - i >= 32 && maxChars - i >= 32)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)(Utf8String + i));

            if (_mm256_movemask_epi8(v) != 0)
            {
                PhZeroUpper();
                goto FallbackRtlBuffer;
            }

            _mm512_storeu_si512(Utf16String + i, _mm512_cvtepu8_epi16(v));
            i += 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && BytesInUtf8String - i >= 16 && maxChars - i >= 16)
    {
        while (BytesInUtf8String - i >= 16 && maxChars - i >= 16)
        {
            __m128i v = _mm_loadu_si128((__m128i const*)(Utf8String + i));

            if (_mm_movemask_epi8(v) != 0)
            {
                PhZeroUpper();
                goto FallbackRtlBuffer;
            }

            _mm256_storeu_si256((__m256i*)(Utf16String + i), _mm256_cvtepu8_epi16(v));
            i += 16;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && BytesInUtf8String - i >= 16 && maxChars - i >= 16)
    {
        while (BytesInUtf8String - i >= 16 && maxChars - i >= 16)
        {
            PH_INT128 v = PhLoadINT128U((PLONG)(Utf8String + i));

            if (PhMoveMaskINT128by8(v) != 0)
                goto FallbackRtlBuffer;

#ifdef _ARM64_
            PhStoreINT256U(Utf16String + i, PhZeroExtendINT128ToINT256(v));
#else
            PhStoreINT128U((PLONG)(Utf16String + i), PhUnpackLowINT128by8(v, PhSetZeroINT128()));
            PhStoreINT128U((PLONG)(Utf16String + i + 8), PhUnpackHighINT128by8(v, PhSetZeroINT128()));
#endif
            i += 16;
        }
    }

    while (i < BytesInUtf8String && i < maxChars)
    {
        UCHAR b0 = (UCHAR)Utf8String[i];

        if (b0 >= 0x80)
            goto FallbackRtlBuffer;

        Utf16String[i++] = (WCHAR)b0;
    }

    if (i == BytesInUtf8String)
    {
        if (BytesInUtf16String)
            *BytesInUtf16String = i * sizeof(WCHAR);

        return STATUS_SUCCESS;
    }

FallbackRtlBuffer:
    status = RtlSizeTToULong(MaxBytesInUtf16String - i * sizeof(WCHAR), &maxBytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlSizeTToULong(BytesInUtf8String - i, &bytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlUTF8ToUnicodeN(
        Utf16String + i,
        maxBytesInUtf16String,
        &bytesInUtf16String,
        Utf8String + i,
        bytesInUtf8String
        );

    if (NT_SUCCESS(status))
    {
        if (BytesInUtf16String)
        {
            *BytesInUtf16String = i * sizeof(WCHAR) + bytesInUtf16String;
        }
    }

    return status;
#else
    NTSTATUS status;
    PH_UNICODE_DECODER decoder;
    PCH in;
    SIZE_T inRemaining;
    PWCH out;
    SIZE_T outRemaining;
    SIZE_T bytesInUtf16String;
    ULONG codePoint;
    USHORT codeUnits[2];
    ULONG numberOfCodeUnits;

    status = STATUS_SUCCESS;
    PhInitializeUnicodeDecoder(&decoder, PH_UNICODE_UTF8);
    in = Utf8String;
    inRemaining = BytesInUtf8String;
    out = Utf16String;
    outRemaining = MaxBytesInUtf16String / sizeof(WCHAR);
    bytesInUtf16String = 0;

    while (inRemaining != 0)
    {
        PhWriteUnicodeDecoder(&decoder, (UCHAR)*in);
        in++;
        inRemaining--;

        while (PhDecodeUnicodeDecoder(&decoder, &codePoint))
        {
            if (PhEncodeUnicode(PH_UNICODE_UTF16, codePoint, codeUnits, &numberOfCodeUnits))
            {
                bytesInUtf16String += numberOfCodeUnits * sizeof(WCHAR);

                if (outRemaining >= numberOfCodeUnits)
                {
                    *out++ = codeUnits[0];

                    if (numberOfCodeUnits >= 2)
                        *out++ = codeUnits[1];

                    outRemaining -= numberOfCodeUnits;
                }
                else
                {
                    status = STATUS_BUFFER_TOO_SMALL;
                    break;
                }
            }
            else
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
        }

        if (!NT_SUCCESS(status))
            break;
    }

    if (BytesInUtf16String)
        *BytesInUtf16String = bytesInUtf16String;

    return status;
#endif
}

/**
 * Converts a UTF-8 encoded string to a UTF-16 encoded string.
 *
 * \param Buffer A pointer to a null-terminated UTF-8 encoded string.
 * \return A pointer to a PPH_STRING containing the converted UTF-16 string.
 * \remarks Returns NULL if the conversion fails.
 */
_Use_decl_annotations_
PPH_STRING PhConvertUtf8ToUtf16(
    _In_ PCSTR Buffer
    )
{
    return PhConvertUtf8ToUtf16Ex(
        Buffer,
        strlen(Buffer)
        );
}

/**
 * Converts a UTF-8 encoded string to a UTF-16 string.
 *
 * \param Buffer Pointer to the UTF-8 encoded input buffer.
 * \param Length Length of the input buffer in bytes.
 * \return A pointer to a PPH_STRING containing the converted UTF-16 string.
 * \remarks Returns NULL if the conversion fails.
 */
_Use_decl_annotations_
PPH_STRING PhConvertUtf8ToUtf16Ex(
    _In_ PCCH Buffer,
    _In_ SIZE_T Length
    )
{
    NTSTATUS status;
    PPH_STRING string;
    SIZE_T utf16Bytes;

    status = PhConvertUtf8ToUtf16Size(
        &utf16Bytes,
        Buffer,
        Length
        );

    if (!NT_SUCCESS(status))
        return NULL;

    string = PhCreateStringEx(NULL, utf16Bytes);
    status = PhConvertUtf8ToUtf16Buffer(
        string->Buffer,
        string->Length,
        NULL,
        Buffer,
        Length
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(string);
        return NULL;
    }

    return string;
}

/**
 * Calculates the size in bytes required to store the UTF-8 encoded version of a given UTF-16 string.
 *
 * \param BytesInUtf8String Pointer to a variable that receives the required size in bytes for the UTF-8 string.
 * \param Utf16String Pointer to the UTF-16 string to be converted.
 * \param BytesInUtf16String The size in bytes of the input UTF-16 string.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhConvertUtf16ToUtf8Size(
    _Out_ PSIZE_T BytesInUtf8String,
    _In_reads_bytes_(BytesInUtf16String) PCWCH Utf16String,
    _In_ SIZE_T BytesInUtf16String
    )
{
#if defined(PH_NATIVE_STRING_CONVERSION)
    NTSTATUS status;
    ULONG bytesInUtf8String;
    ULONG bytesInUtf16String;
    SIZE_T charCount;
    SIZE_T i = 0;

    status = RtlSizeTToULong(BytesInUtf16String, &bytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (BytesInUtf16String & 1)
        goto FallbackRtlSize16;

    charCount = BytesInUtf16String / sizeof(WCHAR);

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && charCount >= 32)
    {
        __m512i nonAscii = _mm512_set1_epi16((SHORT)0xff80);

        while (charCount - i >= 32)
        {
            __m512i v = _mm512_loadu_si512((void const*)(Utf16String + i));

            if (_mm512_test_epi16_mask(v, nonAscii) != 0)
            {
                PhZeroUpper();
                goto FallbackRtlSize16;
            }

            i += 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && charCount - i >= 16)
    {
        __m256i nonAscii = _mm256_set1_epi16((SHORT)0xff80);

        while (charCount - i >= 16)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)(Utf16String + i));

            if (!_mm256_testz_si256(v, nonAscii))
            {
                PhZeroUpper();
                goto FallbackRtlSize16;
            }

            i += 16;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && charCount - i >= 8)
    {
        PH_INT128 nonAscii = PhSetINT128by16((SHORT)0xff80);
        PH_INT128 zero = PhSetZeroINT128();

        while (charCount - i >= 8)
        {
            PH_INT128 v = PhLoadINT128U((PLONG)(Utf16String + i));

            if (PhMoveMaskINT128by8(PhCompareEqINT128by16(PhAndINT128(v, nonAscii), zero)) != 0xffff)
                goto FallbackRtlSize16;

            i += 8;
        }
    }

    while (i < charCount)
    {
        if (Utf16String[i] >= 0x80)
            goto FallbackRtlSize16;

        i++;
    }

    if (BytesInUtf8String)
        *BytesInUtf8String = i;

    return STATUS_SUCCESS;

FallbackRtlSize16:
    status = RtlSizeTToULong(BytesInUtf16String - i * sizeof(WCHAR), &bytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlUnicodeToUTF8N(
        NULL,
        0,
        &bytesInUtf8String,
        Utf16String + i,
        bytesInUtf16String
        );

    if (NT_SUCCESS(status))
    {
        if (BytesInUtf8String)
        {
            *BytesInUtf8String = i + bytesInUtf8String;
        }
    }

    return status;
#else
    NTSTATUS status;
    PH_UNICODE_DECODER decoder;
    PWCH in;
    SIZE_T inRemaining;
    SIZE_T bytesInUtf8String;
    ULONG codePoint;
    ULONG numberOfCodeUnits;

    status = STATUS_SUCCESS;
    PhInitializeUnicodeDecoder(&decoder, PH_UNICODE_UTF16);
    in = Utf16String;
    inRemaining = BytesInUtf16String / sizeof(WCHAR);
    bytesInUtf8String = 0;

    while (inRemaining != 0)
    {
        PhWriteUnicodeDecoder(&decoder, (USHORT)*in);
        in++;
        inRemaining--;

        while (PhDecodeUnicodeDecoder(&decoder, &codePoint))
        {
            if (PhEncodeUnicode(PH_UNICODE_UTF8, codePoint, NULL, &numberOfCodeUnits))
            {
                bytesInUtf8String += numberOfCodeUnits;
            }
            else
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
        }

        if (!NT_SUCCESS(status))
            break;
    }

    *BytesInUtf8String = bytesInUtf8String;

    return status;
#endif
}

/**
 * Converts a UTF-16 encoded string to a UTF-8 encoded buffer.
 *
 * \param Utf8String A pointer to the buffer that receives the UTF-8 encoded string. *
 * \param MaxBytesInUtf8String The maximum number of bytes that can be written to the Utf8String buffer.
 * \param BytesInUtf8String Optional pointer to a variable that receives the number of bytes written to Utf8String.
 * \param Utf16String A pointer to the UTF-16 encoded input string.
 * \param BytesInUtf16String The number of bytes in the UTF-16 encoded input string.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhConvertUtf16ToUtf8Buffer(
    _Out_writes_bytes_to_(MaxBytesInUtf8String, *BytesInUtf8String) PCH Utf8String,
    _In_ SIZE_T MaxBytesInUtf8String,
    _Out_opt_ PSIZE_T BytesInUtf8String,
    _In_reads_bytes_(BytesInUtf16String) PCWCH Utf16String,
    _In_ SIZE_T BytesInUtf16String
    )
{
#if defined(PH_NATIVE_STRING_CONVERSION)
    NTSTATUS status;
    ULONG bytesInUtf8String;
    ULONG bytesInUtf16String;
    ULONG maxBytesInUtf8String;
    SIZE_T charCount;
    SIZE_T i = 0;

    status = RtlSizeTToULong(BytesInUtf16String, &bytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlSizeTToULong(MaxBytesInUtf8String, &maxBytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    if (BytesInUtf16String & 1)
        goto FallbackRtlBuf16;

    charCount = BytesInUtf16String / sizeof(WCHAR);

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && charCount >= 32 && MaxBytesInUtf8String >= 32)
    {
        __m512i nonAscii = _mm512_set1_epi16((SHORT)0xff80);

        while (charCount - i >= 32 && MaxBytesInUtf8String - i >= 32)
        {
            __m512i v = _mm512_loadu_si512((void const*)(Utf16String + i));

            if (_mm512_test_epi16_mask(v, nonAscii) != 0)
            {
                PhZeroUpper();
                goto FallbackRtlBuf16;
            }

            _mm256_storeu_si256((__m256i*)(Utf8String + i), _mm512_cvtepi16_epi8(v));
            i += 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && charCount - i >= 16 && MaxBytesInUtf8String - i >= 16)
    {
        __m256i nonAscii = _mm256_set1_epi16((SHORT)0xff80);

        while (charCount - i >= 16 && MaxBytesInUtf8String - i >= 16)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)(Utf16String + i));

            if (!_mm256_testz_si256(v, nonAscii))
            {
                PhZeroUpper();
                goto FallbackRtlBuf16;
            }

            _mm_storeu_si128((__m128i*)(Utf8String + i), _mm_packus_epi16(
                _mm256_castsi256_si128(v), _mm256_extracti128_si256(v, 1)));
            i += 16;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics && charCount - i >= 16 && MaxBytesInUtf8String - i >= 16)
    {
        PH_INT128 nonAscii = PhSetINT128by16((SHORT)0xff80);
        PH_INT128 zero = PhSetZeroINT128();

        while (charCount - i >= 16 && MaxBytesInUtf8String - i >= 16)
        {
            PH_INT128 lo = PhLoadINT128U((PLONG)(Utf16String + i));
            PH_INT128 hi = PhLoadINT128U((PLONG)(Utf16String + i + 8));

            if (PhMoveMaskINT128by8(PhCompareEqINT128by16(PhAndINT128(PhOrINT128(lo, hi), nonAscii), zero)) != 0xffff)
                goto FallbackRtlBuf16;

            PhStoreINT128U((PLONG)(Utf8String + i), PhTruncateINT128by16To8(lo, hi));
            i += 16;
        }
    }

    while (i < charCount && i < MaxBytesInUtf8String)
    {
        WCHAR c = Utf16String[i];

        if (c >= 0x80)
            goto FallbackRtlBuf16;

        Utf8String[i++] = (CHAR)c;
    }

    if (i == charCount)
    {
        if (BytesInUtf8String)
            *BytesInUtf8String = i;

        return STATUS_SUCCESS;
    }

FallbackRtlBuf16:
    status = RtlSizeTToULong(MaxBytesInUtf8String - i, &maxBytesInUtf8String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlSizeTToULong(BytesInUtf16String - i * sizeof(WCHAR), &bytesInUtf16String);

    if (!NT_SUCCESS(status))
    {
        return status;
    }

    status = RtlUnicodeToUTF8N(
        Utf8String + i,
        maxBytesInUtf8String,
        &bytesInUtf8String,
        Utf16String + i,
        bytesInUtf16String
        );

    if (NT_SUCCESS(status))
    {
        if (BytesInUtf8String)
        {
            *BytesInUtf8String = i + bytesInUtf8String;
        }
    }

    return status;
#else
    NTSTATUS status;
    PH_UNICODE_DECODER decoder;
    PWCH in;
    SIZE_T inRemaining;
    PCH out;
    SIZE_T outRemaining;
    SIZE_T bytesInUtf8String;
    ULONG codePoint;
    UCHAR codeUnits[4];
    ULONG numberOfCodeUnits;

    PhInitializeUnicodeDecoder(&decoder, PH_UNICODE_UTF16);
    in = Utf16String;
    inRemaining = BytesInUtf16String / sizeof(WCHAR);
    out = Utf8String;
    outRemaining = MaxBytesInUtf8String;
    bytesInUtf8String = 0;

    while (inRemaining != 0)
    {
        PhWriteUnicodeDecoder(&decoder, (USHORT)*in);
        in++;
        inRemaining--;

        while (PhDecodeUnicodeDecoder(&decoder, &codePoint))
        {
            if (PhEncodeUnicode(PH_UNICODE_UTF8, codePoint, codeUnits, &numberOfCodeUnits))
            {
                bytesInUtf8String += numberOfCodeUnits;

                if (outRemaining >= numberOfCodeUnits)
                {
                    *out++ = codeUnits[0];

                    if (numberOfCodeUnits >= 2)
                        *out++ = codeUnits[1];
                    if (numberOfCodeUnits >= 3)
                        *out++ = codeUnits[2];
                    if (numberOfCodeUnits >= 4)
                        *out++ = codeUnits[3];

                    outRemaining -= numberOfCodeUnits;
                }
                else
                {
                    status = STATUS_BUFFER_TOO_SMALL;
                    break;
                }
            }
            else
            {
                status = STATUS_BUFFER_TOO_SMALL;
                break;
            }
        }

        if (!NT_SUCCESS(status))
            break;
    }

    if (BytesInUtf8String)
    {
        *BytesInUtf8String = bytesInUtf8String;
    }

    return status;
#endif
}

/**
 * Converts a UTF-16 encoded wide string to a UTF-8 encoded byte array.
 *
 * \param Buffer Pointer to a null-terminated UTF-16 string (PCWSTR) to be converted.
 * \return A pointer to a PPH_BYTES structure containing the UTF-8 encoded result.
 * \remarks Returns NULL if the conversion fails.
 */
 _Use_decl_annotations_
PPH_BYTES PhConvertUtf16ToUtf8(
    _In_ PCWSTR Buffer
    )
{
    return PhConvertUtf16ToUtf8Ex(
        Buffer,
        PhCountStringZ(Buffer) * sizeof(WCHAR)
        );
}

/**
 * Converts a UTF-16 string to a UTF-8 encoded byte array.
 *
 * \param Buffer The UTF-16 string to convert.
 * \param Length The length of \a Buffer, in bytes.
 * \return The UTF-8 encoded byte array, or NULL if the conversion fails.
 */
_Use_decl_annotations_
PPH_BYTES PhConvertUtf16ToUtf8Ex(
    _In_ PCWCH Buffer,
    _In_ SIZE_T Length
    )
{
    NTSTATUS status;
    PPH_BYTES bytes;
    SIZE_T utf8Bytes;

    status = PhConvertUtf16ToUtf8Size(
        &utf8Bytes,
        Buffer,
        Length
        );

    if (!NT_SUCCESS(status))
        return NULL;

    bytes = PhCreateBytesEx(NULL, utf8Bytes);
    status = PhConvertUtf16ToUtf8Buffer(
        bytes->Buffer,
        bytes->Length,
        NULL,
        Buffer,
        Length
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(bytes);
        return NULL;
    }

    return bytes;
}

/**
 * Initializes a string builder object.
 *
 * \param StringBuilder A string builder object.
 * \param InitialCapacity The number of bytes to allocate initially.
 */
VOID PhInitializeStringBuilder(
    _Out_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T InitialCapacity
    )
{
    // Make sure the initial capacity is even, as required for all string objects.

    if ((InitialCapacity & 1) && !NT_SUCCESS(RtlSizeTAdd(InitialCapacity, 1, &InitialCapacity)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    StringBuilder->AllocatedLength = InitialCapacity;

    // Allocate a PH_STRING for the string builder.
    // We will dereference it and allocate a new one when we need to resize the string.

    StringBuilder->String = PhCreateStringEx(NULL, StringBuilder->AllocatedLength);

    // We will keep modifying the Length field of the string so that:
    // 1. We know how much of the string is used, and
    // 2. The user can simply get a reference to the string and use it as-is.

    StringBuilder->String->Length = 0;

    // Write the null terminator.
    StringBuilder->String->Buffer[0] = UNICODE_NULL;

    PHLIB_INC_STATISTIC(BaseStringBuildersCreated);
}

/**
 * Frees resources used by a string builder object.
 *
 * \param StringBuilder A string builder object.
 */
VOID PhDeleteStringBuilder(
    _Inout_ PPH_STRING_BUILDER StringBuilder
    )
{
    PhDereferenceObject(StringBuilder->String);
}

/**
 * Obtains a reference to the string constructed by a string builder object and frees resources used
 * by the object.
 *
 * \param StringBuilder A string builder object.
 *
 * \return A pointer to a string. You must free the string using PhDereferenceObject() when you no
 * longer need it.
 */
PPH_STRING PhFinalStringBuilderString(
    _Inout_ PPH_STRING_BUILDER StringBuilder
    )
{
    return StringBuilder->String;
}

VOID PhpResizeStringBuilder(
    _In_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T NewCapacity
    )
{
    PPH_STRING newString;

    // Double the string size. If that still isn't enough room, just use the new length.

    StringBuilder->AllocatedLength *= 2;

    if (StringBuilder->AllocatedLength < NewCapacity)
        StringBuilder->AllocatedLength = NewCapacity;

    // Allocate a new string.
    newString = PhCreateStringEx(NULL, StringBuilder->AllocatedLength);

    // Copy the old string to the new string.
    memcpy(
        newString->Buffer,
        StringBuilder->String->Buffer,
        StringBuilder->String->Length + sizeof(UNICODE_NULL) // Include null terminator
        );

    // Copy the old string length.
    newString->Length = StringBuilder->String->Length;

    // Dereference the old string and replace it with the new string.
    PhMoveReference(&StringBuilder->String, newString);

    PHLIB_INC_STATISTIC(BaseStringBuildersResized);
}

/**
 * Writes the null terminator for a string builder string.
 *
 * \param StringBuilder A string builder object.
 */
FORCEINLINE VOID PhpWriteNullTerminatorStringBuilder(
    _In_ PPH_STRING_BUILDER StringBuilder
    )
{
    assert(!(StringBuilder->String->Length & 1));
    *(PWCHAR)PTR_ADD_OFFSET(StringBuilder->String->Buffer, StringBuilder->String->Length) = UNICODE_NULL;
}

/**
 * Appends a string to the end of a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param String The string to append. Specify NULL to simply reserve \a Length bytes.
 * \param Length The number of bytes to append.
 */
VOID PhAppendStringBuilderEx(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_opt_ PWCHAR String,
    _In_ SIZE_T Length
    )
{
    if (Length == 0)
        return;

    // See if we need to re-allocate the string.
    if (StringBuilder->AllocatedLength < StringBuilder->String->Length + Length)
    {
        PhpResizeStringBuilder(StringBuilder, StringBuilder->String->Length + Length);
    }

    // Copy the string, add the length, then write the null terminator.

    if (String)
    {
        RtlCopyMemory(
            PTR_ADD_OFFSET(StringBuilder->String->Buffer, StringBuilder->String->Length),
            String,
            Length
            );
    }

    StringBuilder->String->Length += Length;
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Appends a character to the end of a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Character The character to append.
 */
VOID PhAppendCharStringBuilder(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ WCHAR Character
    )
{
    if (StringBuilder->AllocatedLength < StringBuilder->String->Length + sizeof(WCHAR))
    {
        PhpResizeStringBuilder(StringBuilder, StringBuilder->String->Length + sizeof(WCHAR));
    }

    *(PWCHAR)PTR_ADD_OFFSET(StringBuilder->String->Buffer, StringBuilder->String->Length) = Character;
    StringBuilder->String->Length += sizeof(WCHAR);
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Appends a number of characters to the end of a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Character The character to append.
 * \param Count The number of times to append the character.
 */
VOID PhAppendCharStringBuilder2(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ WCHAR Character,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

    // See if we need to re-allocate the string.
    if (StringBuilder->AllocatedLength < StringBuilder->String->Length + Count * sizeof(WCHAR))
    {
        PhpResizeStringBuilder(StringBuilder, StringBuilder->String->Length + Count * sizeof(WCHAR));
    }

    wmemset(
        PTR_ADD_OFFSET(StringBuilder->String->Buffer, StringBuilder->String->Length),
        Character,
        Count
        );

    StringBuilder->String->Length += Count * sizeof(WCHAR);
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Appends a formatted string to the end of a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Format The format-control string.
 * \param ... The list of strings.
 */
VOID PhAppendFormatStringBuilder(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ _Printf_format_string_ PCWSTR Format,
    ...
    )
{
    va_list argptr;

    va_start(argptr, Format);
    PhAppendFormatStringBuilder_V(StringBuilder, Format, argptr);
    va_end(argptr);
}

/**
 * Appends a formatted string to the specified string builder using a variable argument list.
 *
 * \param StringBuilder A pointer to the string builder to which the formatted string will be appended.
 * \param Format A printf-style format string that specifies how to format the arguments.
 * \param ArgPtr A va_list containing the arguments to format according to the format string.
 */
VOID PhAppendFormatStringBuilder_V(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ _Printf_format_string_ PCWSTR Format,
    _In_ va_list ArgPtr
    )
{
    LONG length;
    SIZE_T lengthInBytes;

    length = _vscwprintf(Format, ArgPtr);

    if (length == INT_ERROR || length == 0)
        return;

    lengthInBytes = length * sizeof(WCHAR);

    if (StringBuilder->AllocatedLength < StringBuilder->String->Length + lengthInBytes)
        PhpResizeStringBuilder(StringBuilder, StringBuilder->String->Length + lengthInBytes);

    _vsnwprintf(
        PTR_ADD_OFFSET(StringBuilder->String->Buffer, StringBuilder->String->Length),
        length,
        Format,
        ArgPtr
        );

    StringBuilder->String->Length += lengthInBytes;
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Inserts a string into a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Index The index, in characters, at which to insert the string.
 * \param String The string to insert.
 */
VOID PhInsertStringBuilder(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T Index,
    _In_ PCPH_STRINGREF String
    )
{
    PhInsertStringBuilderEx(
        StringBuilder,
        Index,
        String->Buffer,
        String->Length
        );
}

/**
 * Inserts a string into a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Index The index, in characters, at which to insert the string.
 * \param String The string to insert.
 */
VOID PhInsertStringBuilder2(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T Index,
    _In_ PCWSTR String
    )
{
    PhInsertStringBuilderEx(
        StringBuilder,
        Index,
        String,
        PhCountStringZ(String) * sizeof(WCHAR)
        );
}

/**
 * Inserts a string into a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param Index The index, in characters, at which to insert the string.
 * \param String The string to insert. Specify NULL to simply reserve \a Length bytes at \a Index.
 * \param Length The number of bytes to insert.
 */
VOID PhInsertStringBuilderEx(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T Index,
    _In_opt_ PCWCHAR String,
    _In_ SIZE_T Length
    )
{
    if (Length == 0)
        return;

    // See if we need to re-allocate the string.
    if (StringBuilder->AllocatedLength < StringBuilder->String->Length + Length)
    {
        PhpResizeStringBuilder(StringBuilder, StringBuilder->String->Length + Length);
    }

    if (Index * sizeof(WCHAR) < StringBuilder->String->Length)
    {
        // Create some space for the string.
        RtlMoveMemory(
            &StringBuilder->String->Buffer[Index + Length / sizeof(WCHAR)],
            &StringBuilder->String->Buffer[Index],
            StringBuilder->String->Length - Index * sizeof(WCHAR)
            );
    }

    if (String)
    {
        // Copy the new string.
        RtlCopyMemory(
            &StringBuilder->String->Buffer[Index],
            String,
            Length
            );
    }

    StringBuilder->String->Length += Length;
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Removes characters from a string builder string.
 *
 * \param StringBuilder A string builder object.
 * \param StartIndex The index, in characters, at which to begin removing characters.
 * \param Count The number of characters to remove.
 */
VOID PhRemoveStringBuilder(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ SIZE_T StartIndex,
    _In_ SIZE_T Count
    )
{
    // Overwrite the removed part with the part
    // behind it.

    SIZE_T characters;

    characters = StringBuilder->String->Length / sizeof(WCHAR);
    if (StartIndex > characters || Count > characters - StartIndex)
        PhRaiseStatus(STATUS_INVALID_PARAMETER);

    RtlMoveMemory(
        &StringBuilder->String->Buffer[StartIndex],
        &StringBuilder->String->Buffer[StartIndex + Count],
        StringBuilder->String->Length - (Count + StartIndex) * sizeof(WCHAR)
        );
    StringBuilder->String->Length -= Count * sizeof(WCHAR);
    PhpWriteNullTerminatorStringBuilder(StringBuilder);
}

/**
 * Initializes a byte string builder object.
 *
 * \param BytesBuilder A byte string builder object.
 * \param InitialCapacity The number of bytes to allocate initially.
 */
VOID PhInitializeBytesBuilder(
    _Out_ PPH_BYTES_BUILDER BytesBuilder,
    _In_ SIZE_T InitialCapacity
    )
{
    BytesBuilder->AllocatedLength = InitialCapacity;
    BytesBuilder->Bytes = PhCreateBytesEx(NULL, BytesBuilder->AllocatedLength);
    BytesBuilder->Bytes->Length = 0;
    BytesBuilder->Bytes->Buffer[0] = ANSI_NULL;
}

/**
 * Frees resources used by a byte string builder object.
 *
 * \param BytesBuilder A byte string builder object.
 */
VOID PhDeleteBytesBuilder(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder
    )
{
    PhDereferenceObject(BytesBuilder->Bytes);
}

/**
 * Obtains a reference to the byte string constructed by a byte string builder object and frees
 * resources used by the object.
 *
 * \param BytesBuilder A byte string builder object.
 * \return A pointer to a byte string. You must free the byte string using PhDereferenceObject()
 * when you no longer need it.
 */
PPH_BYTES PhFinalBytesBuilderBytes(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder
    )
{
    return BytesBuilder->Bytes;
}

/**
 * Resizes a byte string builder, preserving its contents.
 *
 * \param BytesBuilder A byte string builder object.
 * \param NewCapacity The required capacity, in bytes.
 */
VOID PhpResizeBytesBuilder(
    _In_ PPH_BYTES_BUILDER BytesBuilder,
    _In_ SIZE_T NewCapacity
    )
{
    PPH_BYTES newBytes;

    // Double the byte string size. If that still isn't enough room, just use the new length.

    BytesBuilder->AllocatedLength *= 2;

    if (BytesBuilder->AllocatedLength < NewCapacity)
        BytesBuilder->AllocatedLength = NewCapacity;

    // Allocate a new byte string.
    newBytes = PhCreateBytesEx(NULL, BytesBuilder->AllocatedLength);

    // Copy the old byte string to the new byte string.
    memcpy(
        newBytes->Buffer,
        BytesBuilder->Bytes->Buffer,
        BytesBuilder->Bytes->Length + sizeof(ANSI_NULL) // Include null terminator
        );

    // Copy the old byte string length.
    newBytes->Length = BytesBuilder->Bytes->Length;

    // Dereference the old byte string and replace it with the new byte string.
    PhMoveReference(&BytesBuilder->Bytes, newBytes);
}

/**
 * Writes the null terminator for a byte string builder.
 *
 * \param BytesBuilder A byte string builder object.
 */
FORCEINLINE VOID PhpWriteNullTerminatorBytesBuilder(
    _In_ PPH_BYTES_BUILDER BytesBuilder
    )
{
    BytesBuilder->Bytes->Buffer[BytesBuilder->Bytes->Length] = ANSI_NULL;
}

/**
 * Appends a byte string to the end of a byte string builder string.
 *
 * \param BytesBuilder A byte string builder object.
 * \param Bytes The byte string to append.
 */
VOID PhAppendBytesBuilder(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder,
    _In_ PPH_BYTESREF Bytes
    )
{
    PhAppendBytesBuilderEx(
        BytesBuilder,
        Bytes->Buffer,
        Bytes->Length,
        0,
        NULL
        );
}

/**
 * Appends a byte string to the end of a byte string builder string.
 *
 * \param BytesBuilder A byte string builder object.
 * \param Buffer The byte string to append. Specify NULL to simply reserve \a Length bytes.
 * \param Length The number of bytes to append.
 * \param Alignment The required power-of-two alignment, or zero for no alignment.
 * \param Offset A variable which receives the byte offset of the appended or reserved bytes in the
 * byte string builder string.
 *
 * \return A pointer to the appended or reserved bytes.
 */
PVOID PhAppendBytesBuilderEx(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder,
    _In_opt_ PVOID Buffer,
    _In_ SIZE_T Length,
    _In_opt_ SIZE_T Alignment,
    _Out_opt_ PSIZE_T Offset
    )
{
    SIZE_T currentLength;

    currentLength = BytesBuilder->Bytes->Length;

    if (Length == 0)
        goto Done;

    if (Alignment)
        currentLength = ALIGN_UP_BY(currentLength, Alignment);

    // See if we need to re-allocate the byte string.
    if (BytesBuilder->AllocatedLength < currentLength + Length)
        PhpResizeBytesBuilder(BytesBuilder, currentLength + Length);

    // Copy the byte string, add the length, then write the null terminator.

    if (Buffer)
        memcpy(BytesBuilder->Bytes->Buffer + currentLength, Buffer, Length);

    BytesBuilder->Bytes->Length = currentLength + Length;
    PhpWriteNullTerminatorBytesBuilder(BytesBuilder);

Done:
    if (Offset)
        *Offset = currentLength;

    return BytesBuilder->Bytes->Buffer + currentLength;
}

/**
 * Appends formatted data to a bytes builder using a variable argument list.
 *
 * \param BytesBuilder Pointer to the bytes builder structure to which the formatted data will be appended.
 * \param Format A printf-style format string specifying how to format the data.
 * \param ArgPtr A variable argument list containing the values to format according to the Format string.
 */
VOID PhAppendFormatBytesBuilder_V(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder,
    _In_ _Printf_format_string_ PCSTR Format,
    _In_ va_list ArgPtr
    )
{
    LONG length;
    SIZE_T lengthInBytes;

    length = _vscprintf(Format, ArgPtr);

    if (length == INT_ERROR || length == 0)
        return;

    lengthInBytes = length * sizeof(CHAR);

    if (BytesBuilder->AllocatedLength < BytesBuilder->Bytes->Length + lengthInBytes)
        PhpResizeBytesBuilder(BytesBuilder, BytesBuilder->Bytes->Length + lengthInBytes);

    _vsnprintf(
        PTR_ADD_OFFSET(BytesBuilder->Bytes->Buffer, BytesBuilder->Bytes->Length),
        length,
        Format,
        ArgPtr
        );

    BytesBuilder->Bytes->Length += lengthInBytes;
    PhpWriteNullTerminatorBytesBuilder(BytesBuilder);
}

/**
 * Appends formatted data to a bytes builder.
 *
 * This function formats a string using the specified format and arguments,
 * then appends the resulting bytes to the provided bytes builder.
 *
 * \param BytesBuilder A pointer to the bytes builder structure to which the formatted bytes will be appended.
 * \param Format A printf-style format string specifying how to format the data.
 * \param ... Additional arguments to be formatted according to the format string.
 */
VOID PhAppendFormatBytesBuilder(
    _Inout_ PPH_BYTES_BUILDER BytesBuilder,
    _In_ _Printf_format_string_ PCSTR Format,
    ...
    )
{
    va_list argptr;

    va_start(argptr, Format);
    PhAppendFormatBytesBuilder_V(BytesBuilder, Format, argptr);
    va_end(argptr);
}

/**
 * Generates a hash code for a string.
 *
 * \param String The string to hash.
 * \param IgnoreCase TRUE for a case-insensitive hash function, otherwise FALSE.
 */
ULONG PhHashStringRefOriginal(
    _In_ PCPH_STRINGREF String,
    _In_ BOOLEAN IgnoreCase
    )
{
    ULONG hash = 0;
    SIZE_T count;
    PWCHAR p;

    if (String->Length == 0)
        return 0;

    count = String->Length / sizeof(WCHAR);
    p = String->Buffer;

    if (IgnoreCase)
    {
        while (count-- != 0)
        {
            hash ^= (USHORT)PhUpcaseUnicodeChar(*p++);
            hash *= 0x01000193;
        }
    }
    else
    {
        return PhHashBytes((PUCHAR)String->Buffer, String->Length);
    }

    return hash;
}

/**
 * Generates a hash code for a string.
 *
 * \param String The string to hash.
 * \param IgnoreCase TRUE for a case-insensitive hash function, otherwise FALSE.
 */
ULONG PhHashStringRef(
    _In_ PCPH_STRINGREF String,
    _In_ BOOLEAN IgnoreCase
    )
{
    ULONG hash = 0;
    SIZE_T count;
    PWCHAR p;

    if (String->Length == 0)
        return 0;

    count = String->Length / sizeof(WCHAR);
    p = String->Buffer;

    if (IgnoreCase)
    {
#ifndef _ARM64_
        if (PhHasAVX && count >= 16)
        {
            // AVX hash path for case-insensitive
            SIZE_T length32 = count / 16;
            WCHAR uppercased[16];
            __m256i latin1Max = _mm256_set1_epi16(0xFE);

            for (SIZE_T i = 0; i < length32; i++)
            {
                __m256i chunk;

                chunk = _mm256_loadu_si256((__m256i const*)p);

                // The Latin-1 vector transform equals PhUpcaseUnicodeChar only for
                // U+0000..U+00FE; other characters are upcased individually.
                if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(_mm256_max_epu16(chunk, latin1Max), latin1Max)) == 0xffffffff)
                {
                    chunk = PhUppercaseLatin1INT256by16(chunk);
                    _mm256_storeu_si256((__m256i*)uppercased, chunk);

                    // Hash 16 uppercased characters
                    for (ULONG j = 0; j < 16; j++)
                    {
                        hash ^= (USHORT)uppercased[j];
                        hash *= 0x01000193;
                    }
                }
                else
                {
                    for (ULONG j = 0; j < 16; j++)
                    {
                        hash ^= (USHORT)PhUpcaseUnicodeChar(p[j]);
                        hash *= 0x01000193;
                    }
                }

                p += 16;
            }

            _mm256_zeroupper();
            count %= 16;
        }
#endif

        if (PhHasIntrinsics && count >= 8)
        {
            // SIMD hash path for case-insensitive
            SIZE_T length16 = count / 8;
            WCHAR uppercased[8];

            for (SIZE_T i = 0; i < length16; i++)
            {
                PH_INT128 chunk;
                PH_INT128 latin1;

                chunk = PhLoadINT128U((PLONG)p);

                // The Latin-1 vector transform equals PhUpcaseUnicodeChar only for
                // U+0000..U+00FE (high byte zero and not U+00FF).
                latin1 = PhAndNotINT128(
                    PhCompareEqINT128by16(chunk, PhSetINT128by16(0xFF)),
                    PhCompareEqINT128by16(PhAndINT128(chunk, PhSetINT128by16((SHORT)0xFF00)), PhSetZeroINT128())
                    );

                if (PhMoveMaskINT128by8(latin1) == 0xffff)
                {
                    chunk = PhUppercaseLatin1INT128by16(chunk);
                    PhStoreINT128U((PLONG)uppercased, chunk);

                    // Hash 8 uppercased characters
                    for (ULONG j = 0; j < 8; j++)
                    {
                        hash ^= (USHORT)uppercased[j];
                        hash *= 0x01000193;
                    }
                }
                else
                {
                    for (ULONG j = 0; j < 8; j++)
                    {
                        hash ^= (USHORT)PhUpcaseUnicodeChar(p[j]);
                        hash *= 0x01000193;
                    }
                }

                p += 8;
            }

            count %= 8;
        }

        while (count-- != 0)
        {
            hash ^= (USHORT)PhUpcaseUnicodeChar(*p++);
            hash *= 0x01000193;
        }
    }
    else
    {
        return PhHashBytes((PUCHAR)String->Buffer, String->Length);
    }

    return hash;
}

#ifndef _ARM64_
/**
 * Folds sixteen characters into an X65599 hash in closed form.
 *
 * X65599 is hash = hash * 65599 + c, so over a fixed-size block it expands to
 * hash * 65599^16 + sum(c[j] * 65599^(15-j)), all modulo 2^32. The per-character
 * weights are constants, so the block reduces to a widen, a multiply and a
 * horizontal sum, replacing sixteen serially dependent multiplies. The result is
 * bit-identical to the scalar loop.
 *
 * \param[in] Hash The incoming hash value.
 * \param[in] Chunk Sixteen 16-bit characters in memory order.
 * \return The hash value after folding all sixteen characters.
 */
FORCEINLINE
ULONG
PhpHashX65599Block16(
    _In_ ULONG Hash,
    _In_ __m256i Chunk
    )
{
    __m256i low;
    __m256i high;
    __m256i sum;
    __m128i fold;

    // Weights are 65599^15 .. 65599^0 (mod 2^32), aligned to characters 0 .. 15.
    low = _mm256_mullo_epi32(
        _mm256_cvtepu16_epi32(_mm256_castsi256_si128(Chunk)),
        _mm256_setr_epi32(
            0x8da473bf, 0x50c7ac81, 0x7280233f, 0xcc881d01,
            0x0d1b92bf, 0x6698cd81, 0xb156c23f, 0xd319be01
            ));
    high = _mm256_mullo_epi32(
        _mm256_cvtepu16_epi32(_mm256_extracti128_si256(Chunk, 1)),
        _mm256_setr_epi32(
            0xa311b1bf, 0xd62aee81, 0x162c613f, 0x43ec5f01,
            0x2e86d0bf, 0x007e0f81, 0x0001003f, 0x00000001
            ));

    sum = _mm256_add_epi32(low, high);

    fold = _mm_add_epi32(_mm256_castsi256_si128(sum), _mm256_extracti128_si256(sum, 1));
    fold = _mm_add_epi32(fold, _mm_shuffle_epi32(fold, _MM_SHUFFLE(1, 0, 3, 2)));
    fold = _mm_add_epi32(fold, _mm_shuffle_epi32(fold, _MM_SHUFFLE(2, 3, 0, 1)));

    // 65599^16 (mod 2^32).
    return Hash * 0x4f377c01ul + (ULONG)_mm_cvtsi128_si32(fold);
}
#endif

/**
 * Computes a hash value for the specified string reference using the given hash algorithm.
 *
 * \param String Pointer to a PH_STRINGREF structure representing the string to hash.
 * \param IgnoreCase If TRUE, the hash computation ignores case differences; otherwise, case is considered.
 * \param HashAlgorithm The hash algorithm to use for computing the hash value.
 * \return The computed hash value as an unsigned long.
 * \remarks Kept out of line so MSVC cannot hoist VEX encoded instructions
 * (such as the zero register) into callers ahead of the PhHasAVX check.
 */
DECLSPEC_NOINLINE
ULONG PhHashStringRefEx(
    _In_ PCPH_STRINGREF String,
    _In_ BOOLEAN IgnoreCase,
    _In_ PH_STRING_HASH HashAlgorithm
    )
{
    switch (HashAlgorithm)
    {
    case PH_STRING_HASH_DEFAULT:
    case PH_STRING_HASH_FNV1A:
        return PhHashStringRef(String, IgnoreCase);
    case PH_STRING_HASH_X65599:
        {
            ULONG hash = 0;
            PWCHAR end;
            PWCHAR p;

            if (String->Length == 0)
                return 0;

            end = String->Buffer + (String->Length / sizeof(WCHAR));
            p = String->Buffer;

            if (IgnoreCase)
            {
#ifndef _ARM64_
                if (PhHasAVX && (end - p) >= 16)
                {
                    // AVX hash path for case-insensitive
                    SIZE_T count = (end - p) / 16;
                    __m256i latin1Max = _mm256_set1_epi16(0xFE);

                    for (SIZE_T i = 0; i < count; i++)
                    {
                        __m256i chunk;

                        chunk = _mm256_loadu_si256((__m256i const*)p);

                        // The Latin-1 vector transform equals PhUpcaseUnicodeChar only for
                        // U+0000..U+00FE; hash any other block one character at a time.
                        if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(_mm256_max_epu16(chunk, latin1Max), latin1Max)) == 0xffffffff)
                        {
                            chunk = PhUppercaseLatin1INT256by16(chunk);
                            hash = PhpHashX65599Block16(hash, chunk);
                        }
                        else
                        {
                            for (ULONG j = 0; j < 16; j++)
                            {
                                hash = 65599 * hash + (ULONG)PhUpcaseUnicodeChar(p[j]);
                            }
                        }

                        p += 16;
                    }

                    _mm256_zeroupper();
                }
#endif
                // Same result as RtlHashUnicodeString(CaseInSensitive = TRUE), which the
                // loader uses for LDR_DATA_TABLE_ENTRY::BaseNameHashValue. (dmex)
                for (; p != end; p++)
                {
                    WCHAR c = *p;

                    if (c < 0x80)
                        c = (c >= L'a' && c <= L'z') ? c - L'a' + L'A' : c;
                    else
                        c = PhUpcaseUnicodeChar(c);

                    hash = ((65599 * (hash)) + (ULONG)c);
                }

                // Medium fast
                //UNICODE_STRING unicodeString;
                //
                //if (!PhStringRefToUnicodeString(String, &unicodeString))
                //    return 0;
                //
                //if (!NT_SUCCESS(RtlHashUnicodeString(&unicodeString, TRUE, HASH_STRING_ALGORITHM_X65599, &hash)))
                //    return 0;
                //
                // Slower than the above two (based on PhHashBytes) (dmex)
                //SIZE_T count = String->Length / sizeof(WCHAR);
                //PWCHAR p = String->Buffer;
                //do
                //{
                //    hash += (USHORT)PhUpcaseUnicodeChar(*p++); // __ascii_towupper(*p++);
                //    hash *= 0x1003F;
                //} while (--count != 0);
            }
            else
            {
#ifndef _ARM64_
                if (PhHasAVX && (end - p) >= 16)
                {
                    // AVX hash path for case-sensitive
                    SIZE_T count = (end - p) / 16;

                    for (SIZE_T i = 0; i < count; i++)
                    {
                        __m256i chunk;

                        chunk = _mm256_loadu_si256((__m256i const*)p);
                        hash = PhpHashX65599Block16(hash, chunk);

                        p += 16;
                    }

                    _mm256_zeroupper();
                }
#endif
                for (; p != end; p++)
                {
                    hash = ((65599 * (hash)) + (ULONG)(*p));
                }
            }

            return hash;
        }
    case PH_STRING_HASH_XXH32:
        {
            if (String->Length == 0)
                return 0;

            return PhHashXXH32(String->Buffer, String->Length, 0);
        }
    }

    return 0;
}

/**
 * Converts a sequence of hexadecimal digits into a byte array.
 *
 * \param String A string containing hexadecimal digits to convert. The string must have an even
 * number of digits, because each pair of hexadecimal digits represents one byte. Example:
 * "129a2eff5c0b".
 * \param Buffer The output buffer.
 * \return TRUE if the string was successfully converted, otherwise FALSE.
 */
BOOLEAN PhHexStringToBuffer(
    _In_ PCPH_STRINGREF String,
    _Out_writes_bytes_(String->Length / sizeof(WCHAR) / 2) PUCHAR Buffer
    )
{
    return PhHexStringToBufferEx(String, String->Length / sizeof(WCHAR) / 2, Buffer);
}

/**
 * Converts a hexadecimal string to a binary buffer.
 *
 * \param String Pointer to a PH_STRINGREF structure containing the hexadecimal string to convert.
 * \param BufferLength The length, in bytes, of the output buffer.
 * \param Buffer Pointer to the buffer that receives the converted binary data. Must be at least BufferLength bytes.
 * \return TRUE if the conversion was successful; FALSE otherwise.
 */
BOOLEAN PhHexStringToBufferEx(
    _In_ PCPH_STRINGREF String,
    _In_ SIZE_T BufferLength,
    _Out_writes_bytes_(BufferLength) PVOID Buffer
    )
{
    SIZE_T length;
    SIZE_T i;

    if (String->Length % (2 * sizeof(WCHAR)))
        return FALSE;

    length = String->Length / sizeof(WCHAR) / 2;

    if (length > BufferLength)
        return FALSE;

    i = 0;

#ifdef _ARM64_
    if (length >= 8)
    {
        PCWCH src = String->Buffer;

        while (i + 8 <= length)
        {
            uint16x8_t w0 = vld1q_u16((const uint16_t*)&src[i * 2]);
            uint16x8_t w1 = vld1q_u16((const uint16_t*)&src[i * 2 + 8]);
            uint8x16_t chars = vcombine_u8(vqmovn_u16(w0), vqmovn_u16(w1));
            uint8x16_t lower = vorrq_u8(chars, vdupq_n_u8(0x20));
            uint8x16_t isDigit = vandq_u8(vcgeq_u8(chars, vdupq_n_u8('0')), vcleq_u8(chars, vdupq_n_u8('9')));
            uint8x16_t isAlpha = vandq_u8(vcgeq_u8(lower, vdupq_n_u8('a')), vcleq_u8(lower, vdupq_n_u8('f')));
            uint8x16_t valid = vorrq_u8(isDigit, isAlpha);
            uint8x16_t nib;
            uint8x8x2_t paired;
            uint8x8_t packed;

            if (vminvq_u8(valid) == 0)
                break;

            nib = vorrq_u8(
                vandq_u8(isDigit, vsubq_u8(chars, vdupq_n_u8('0'))),
                vandq_u8(isAlpha, vsubq_u8(lower, vdupq_n_u8('a' - 10)))
                );
            paired = vuzp_u8(vget_low_u8(nib), vget_high_u8(nib));
            packed = vorr_u8(vshl_n_u8(paired.val[0], 4), paired.val[1]);
            vst1_u8(&((PBYTE)Buffer)[i], packed);
            i += 8;
        }
    }
#else
#ifdef _WIN64
    if (PhHasAVX512 && length >= 32)
    {
        PCWCH src = String->Buffer;
        __m512i weights = _mm512_set1_epi16(0x0110);

        while (i + 32 <= length)
        {
            __m512i w0 = _mm512_loadu_si512((void const*)&src[i * 2]);
            __m512i w1 = _mm512_loadu_si512((void const*)&src[i * 2 + 32]);
            __m256i c0 = _mm512_cvtusepi16_epi8(w0);
            __m256i c1 = _mm512_cvtusepi16_epi8(w1);
            __m512i chars = _mm512_inserti64x4(_mm512_castsi256_si512(c0), c1, 1);
            __m512i lower = _mm512_or_si512(chars, _mm512_set1_epi8(0x20));
            __mmask64 isDigit = _mm512_cmple_epu8_mask(_mm512_sub_epi8(chars, _mm512_set1_epi8('0')), _mm512_set1_epi8(9));
            __mmask64 isAlpha = _mm512_cmple_epu8_mask(_mm512_sub_epi8(lower, _mm512_set1_epi8('a')), _mm512_set1_epi8(5));
            __m512i nib;
            __m512i bytes32;

            if ((isDigit | isAlpha) != ~0ULL)
                break;

            nib = _mm512_mask_sub_epi8(
                _mm512_sub_epi8(chars, _mm512_set1_epi8('0')),
                isAlpha,
                lower,
                _mm512_set1_epi8('a' - 10)
                );
            bytes32 = _mm512_maddubs_epi16(nib, weights);
            _mm256_storeu_si256((__m256i*)&((PBYTE)Buffer)[i], _mm512_cvtepi16_epi8(bytes32));
            i += 32;
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && length - i >= 16)
    {
        // Saturating packing maps non-ASCII WCHARs outside the hex digit ranges.
        PCWCH src = String->Buffer;
        __m256i weights = _mm256_set1_epi16(0x0110); // [hi*16 + lo*1] per byte pair

        while (i + 16 <= length)
        {
            __m256i w0 = _mm256_loadu_si256((__m256i const*)&src[i * 2]);
            __m256i w1 = _mm256_loadu_si256((__m256i const*)&src[i * 2 + 16]);
            __m256i chars = _mm256_permute4x64_epi64(_mm256_packus_epi16(w0, w1), 0xD8); // 32 ASCII chars in source order
            __m256i lower = _mm256_or_si256(chars, _mm256_set1_epi8(0x20));
            __m256i isDigit = _mm256_and_si256(_mm256_cmpgt_epi8(chars, _mm256_set1_epi8(0x2f)), _mm256_cmpgt_epi8(_mm256_set1_epi8(0x3a), chars));
            __m256i isAlpha = _mm256_and_si256(_mm256_cmpgt_epi8(lower, _mm256_set1_epi8(0x60)), _mm256_cmpgt_epi8(_mm256_set1_epi8(0x67), lower));
            __m256i dv;
            __m256i av;
            __m256i nib;
            __m256i bytes16;

            if ((ULONG)_mm256_movemask_epi8(_mm256_or_si256(isDigit, isAlpha)) != 0xffffffff)
                break;

            dv = _mm256_sub_epi8(chars, _mm256_set1_epi8(0x30));  // '0'-'9' -> 0-9
            av = _mm256_sub_epi8(lower, _mm256_set1_epi8(0x57));  // 'a'-'f' -> 10-15
            nib = _mm256_or_si256(_mm256_and_si256(isDigit, dv), _mm256_and_si256(isAlpha, av));
            bytes16 = _mm256_maddubs_epi16(nib, weights);         // lane0: bytes 0..7, lane1: bytes 8..15
            // Pack 16 u16 byte values -> 16 bytes, restore lane order, store low 128.
            _mm_storeu_si128((__m128i*)&((PBYTE)Buffer)[i],
                _mm256_castsi256_si128(_mm256_permute4x64_epi64(_mm256_packus_epi16(bytes16, bytes16), 0xD8)));
            i += 16;
        }

        _mm256_zeroupper();
    }

    if (PhHasSSSE3 && (length - i) >= 8)
    {
        PCWCH src = String->Buffer;
        __m128i weights = _mm_set1_epi16(SHORT_C(0x0110)); // [hi*16 + lo*1] per byte pair
        __m128i zero = _mm_setzero_si128();

        while (i + 8 <= length)
        {
            __m128i w0 = _mm_loadu_si128((__m128i const*)&src[i * 2]);
            __m128i w1 = _mm_loadu_si128((__m128i const*)&src[i * 2 + 8]);
            __m128i chars = _mm_packus_epi16(w0, w1); // 16 ASCII chars
            __m128i lower = _mm_or_si128(chars, _mm_set1_epi8(0x20));
            __m128i isDigit = _mm_and_si128(_mm_cmpgt_epi8(chars, _mm_set1_epi8(0x2f)), _mm_cmpgt_epi8(_mm_set1_epi8(0x3a), chars));
            __m128i isAlpha = _mm_and_si128(_mm_cmpgt_epi8(lower, _mm_set1_epi8(0x60)), _mm_cmpgt_epi8(_mm_set1_epi8(0x67), lower));
            __m128i valid = _mm_or_si128(isDigit, isAlpha);
            __m128i dv;
            __m128i av;
            __m128i nib;
            __m128i bytes16;

            if ((USHORT)_mm_movemask_epi8(valid) != 0xffff)
                break;

            dv = _mm_sub_epi8(chars, _mm_set1_epi8(0x30));         // '0'-'9' -> 0-9
            av = _mm_sub_epi8(lower, _mm_set1_epi8(0x57));         // 'a'-'f' -> 10-15
            nib = _mm_or_si128(_mm_and_si128(isDigit, dv), _mm_and_si128(isAlpha, av));
            bytes16 = PhMultiplyAddSaturateUINT128by8(nib, weights);
            _mm_storel_epi64((__m128i*)&((PBYTE)Buffer)[i], _mm_packus_epi16(bytes16, zero));
            i += 8;
        }
    }
#endif

    for (; i < length; i++)
    {
        WCHAR high;
        WCHAR low;
        ULONG highValue;
        ULONG lowValue;

        high = String->Buffer[i * 2];
        low = String->Buffer[i * 2 + 1];
        if (high > 0x7f || low > 0x7f)
            return FALSE;

        highValue = PhCharToInteger[high];
        lowValue = PhCharToInteger[low];
        if (highValue > 15 || lowValue > 15)
            return FALSE;

        ((PBYTE)Buffer)[i] = (BYTE)((highValue << 4) | lowValue);
    }

    return TRUE;
}

/**
 * Converts a byte array into a sequence of hexadecimal digits.
 *
 * \param Buffer The input buffer.
 * \param Length The number of bytes to convert.
 * \return A string containing a sequence of hexadecimal digits.
 */
_Use_decl_annotations_
PPH_STRING PhBufferToHexString(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length
    )
{
    return PhBufferToHexStringEx(Buffer, Length, FALSE);
}

/**
 * Converts a byte array into a sequence of hexadecimal digits.
 *
 * \param Buffer The input buffer.
 * \param Length The number of bytes to convert.
 * \param UpperCase TRUE to use uppercase characters, otherwise FALSE.
 * \return A string containing a sequence of hexadecimal digits.
 */
_Use_decl_annotations_
PPH_STRING PhBufferToHexStringEx(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length,
    _In_ BOOLEAN UpperCase
    )
{
    PPH_STRING string;
    SIZE_T outputLength;
    BOOLEAN success;

    if (!NT_SUCCESS(RtlSizeTMult(Length, sizeof(WCHAR) * 2, &outputLength)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    string = PhCreateStringEx(NULL, outputLength);

    // Delegate to the buffer variant so the SIMD fast path is shared. The string
    // allocation includes the implicit null terminator slot the buffer variant writes.
    success = PhBufferToHexStringBuffer(
        Buffer,
        Length,
        UpperCase,
        string->Buffer,
        string->Length + sizeof(UNICODE_NULL),
        NULL
        );

    if (!success)
    {
        PhDereferenceObject(string);
        return NULL;
    }

    return string;
}

/**
 * Converts a binary buffer to a hexadecimal string representation.
 *
 * \param InputBuffer Pointer to the input buffer containing binary data.
 * \param InputLength Length of the input buffer, in bytes.
 * \param UpperCase If TRUE, output hex digits in uppercase; otherwise, lowercase.
 * \param OutputBuffer Pointer to the buffer that receives the hexadecimal string.
 * \param OutputLength Size of the output buffer, in bytes.
 * \param ReturnLength Optional pointer to receive the number of bytes written to OutputBuffer.
 * \return TRUE if the conversion was successful and the output buffer was large enough; FALSE otherwise.
 */
_Use_decl_annotations_
BOOLEAN PhBufferToHexStringBuffer(
    _In_reads_bytes_(InputLength) PUCHAR InputBuffer,
    _In_ SIZE_T InputLength,
    _In_ BOOLEAN UpperCase,
    _Out_writes_bytes_to_(OutputLength, *ReturnLength) PWSTR OutputBuffer,
    _In_ SIZE_T OutputLength,
    _Out_opt_ PSIZE_T ReturnLength
    )
{
    PCCH table;
    SIZE_T i;
    SIZE_T outputBytes;
    SIZE_T requiredBytes;

    if (!NT_SUCCESS(RtlSizeTMult(InputLength, sizeof(WCHAR) * 2, &outputBytes)))
        return FALSE;
    if (!NT_SUCCESS(RtlSizeTAdd(outputBytes, sizeof(WCHAR), &requiredBytes)))
        return FALSE;

    if (OutputLength < requiredBytes)
    {
        if (ReturnLength)
            *ReturnLength = outputBytes;
        return FALSE;
    }

    if (UpperCase)
        table = PhIntegerToCharUpper;
    else
        table = PhIntegerToChar;

    i = 0;

#ifndef _ARM64_
#ifdef _WIN64
    if (PhHasAVX512 && InputLength >= 64)
    {
        __m256i hexTable = _mm256_broadcastsi128_si256(_mm_loadu_si128((__m128i const*)table));
        __m256i lowMask = _mm256_set1_epi8(0x0f);

        for (; i + 32 <= InputLength; i += 32)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)&InputBuffer[i]);
            __m256i hi = _mm256_and_si256(_mm256_srli_epi16(v, 4), lowMask);
            __m256i lo = _mm256_and_si256(v, lowMask);
            __m256i hiChars = _mm256_shuffle_epi8(hexTable, hi);
            __m256i loChars = _mm256_shuffle_epi8(hexTable, lo);
            __m256i lanes0 = _mm256_unpacklo_epi8(hiChars, loChars);
            __m256i lanes1 = _mm256_unpackhi_epi8(hiChars, loChars);
            __m256i first16 = _mm256_permute2x128_si256(lanes0, lanes1, 0x20);
            __m256i second16 = _mm256_permute2x128_si256(lanes0, lanes1, 0x31);
            PWSTR out = &OutputBuffer[i * 2];

            _mm512_storeu_si512(&out[0], _mm512_cvtepu8_epi16(first16));
            _mm512_storeu_si512(&out[32], _mm512_cvtepu8_epi16(second16));
        }

        PhZeroUpper();
    }
#endif
    if (PhHasAVX && InputLength - i >= 32)
    {
        __m256i hexTable = _mm256_broadcastsi128_si256(_mm_loadu_si128((__m128i const*)table));
        __m256i lowMask = _mm256_set1_epi8(0x0f);

        for (; i + 32 <= InputLength; i += 32)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)&InputBuffer[i]);
            __m256i hi = _mm256_and_si256(_mm256_srli_epi16(v, 4), lowMask);
            __m256i lo = _mm256_and_si256(v, lowMask);
            __m256i hiChars = _mm256_shuffle_epi8(hexTable, hi);
            __m256i loChars = _mm256_shuffle_epi8(hexTable, lo);
            __m256i lanes0 = _mm256_unpacklo_epi8(hiChars, loChars);
            __m256i lanes1 = _mm256_unpackhi_epi8(hiChars, loChars);
            __m128i c0 = _mm256_castsi256_si128(lanes0);
            __m128i c1 = _mm256_castsi256_si128(lanes1);
            __m128i c2 = _mm256_extracti128_si256(lanes0, 1);
            __m128i c3 = _mm256_extracti128_si256(lanes1, 1);
            PWSTR out = &OutputBuffer[i * 2];

            _mm256_storeu_si256((__m256i*)&out[0], _mm256_cvtepu8_epi16(c0));
            _mm256_storeu_si256((__m256i*)&out[16], _mm256_cvtepu8_epi16(c1));
            _mm256_storeu_si256((__m256i*)&out[32], _mm256_cvtepu8_epi16(c2));
            _mm256_storeu_si256((__m256i*)&out[48], _mm256_cvtepu8_epi16(c3));
        }

        PhZeroUpper();
    }
#endif

    if (PhHasShuffleBytes && (InputLength - i) >= 16)
    {
        // 128-bit byte-shuffle tier: split each byte into high/low nibbles, map
        // to ASCII through a 16-entry hex table via pshufb/tbl, interleave into
        // 32 ASCII bytes, then zero-extend to WCHARs. Built on PH_INT128 wrappers
        // so it runs on x86 (SSSE3) and ARM64 (NEON vqtbl). Handles the sub-32-byte
        // AVX2 remainder on x86 and is the primary vector tier on ARM64. The first
        // 16 entries of PhIntegerToChar[Upper] are "0-9a-f"/"0-9A-F".
        PH_INT128 hexTable = PhLoadINT128U((PLONG)table);
        PH_INT128 lowMask = PhSetINT128by16(0x0f0f); // 0x0f per byte
        PH_INT128 zero = PhSetZeroINT128();

        for (; i + 16 <= InputLength; i += 16)
        {
            PH_INT128 v = PhLoadINT128U((PLONG)&InputBuffer[i]);
            PH_INT128 hi = PhAndINT128(PhShiftRight4INT128by16(v), lowMask);
            PH_INT128 lo = PhAndINT128(v, lowMask);
            PH_INT128 hiChars = PhShuffleINT128by8(hexTable, hi);
            PH_INT128 loChars = PhShuffleINT128by8(hexTable, lo);
            PH_INT128 bytes0 = PhUnpackLowINT128by8(hiChars, loChars);  // chars for bytes 0..7
            PH_INT128 bytes1 = PhUnpackHighINT128by8(hiChars, loChars); // chars for bytes 8..15
            PWSTR out = &OutputBuffer[i * 2];

            PhStoreINT128U((PLONG)&out[0], PhUnpackLowINT128by8(bytes0, zero));
            PhStoreINT128U((PLONG)&out[8], PhUnpackHighINT128by8(bytes0, zero));
            PhStoreINT128U((PLONG)&out[16], PhUnpackLowINT128by8(bytes1, zero));
            PhStoreINT128U((PLONG)&out[24], PhUnpackHighINT128by8(bytes1, zero));
        }
    }

    for (; i < InputLength; i++)
    {
        OutputBuffer[i * sizeof(WCHAR)] = table[InputBuffer[i] >> 4];
        OutputBuffer[i * sizeof(WCHAR) + 1] = table[InputBuffer[i] & 0xf];
    }

    OutputBuffer[i * sizeof(WCHAR)] = UNICODE_NULL;

    if (ReturnLength)
        *ReturnLength = i * sizeof(WCHAR) * 2;

    return TRUE;
}

/**
 * Accumulates one digit into an integer value with overflow detection.
 *
 * \param Previous The previous accumulated value.
 * \param Scale The numeric base to multiply by.
 * \param Digit The digit to add.
 * \param Result Receives the new accumulated value.
 * \return TRUE if the operation did not overflow, otherwise FALSE.
 */
FORCEINLINE BOOLEAN PhpAccumulateDigit(
    _In_ ULONG64 Previous,
    _In_ ULONG64 Scale,
    _In_ ULONG64 Digit,
    _Out_ PULONG64 Result
    )
{
    ULONG64 product;
    NTSTATUS status;

    status = RtlULongLongMult(Previous, Scale, &product);

    if (!NT_SUCCESS(status))
    {
        // Integer parsing exposes the low 64 bits even on overflow.
        *Result = Previous * Scale + Digit;
        return FALSE;
    }

    status = RtlULongLongAdd(product, Digit, Result);

    if (!NT_SUCCESS(status))
    {
        // Integer parsing exposes the low 64 bits even on overflow.
        *Result = Previous * Scale + Digit;
        return FALSE;
    }

    return TRUE;
}

/**
 * Converts a string to an integer.
 *
 * \param String The string to process.
 * \param Base The base which the string uses to represent the integer. The maximum value is 69.
 * \param Integer The resulting integer.
 */
BOOLEAN PhpStringToInteger64(
    _In_ PCPH_STRINGREF String,
    _In_ ULONG Base,
    _Out_opt_ PULONG64 Integer
    )
{
    BOOLEAN valid;
    ULONG64 result;
    SIZE_T length;
    SIZE_T i;

    length = String->Length / sizeof(WCHAR);
    valid = length != 0;
    result = 0;
    i = 0;

#ifndef _ARM64_
    // SWAR fast path for base-10 / base-16 over 16-char chunks. Each chunk is
    // decoded only when all 16 characters are valid digits; the moment a chunk
    // contains a non-digit (or a non-Latin1 char) we fall through to the scalar
    // loop from the chunk start, preserving the scalar "skip invalid digit but
    // keep accumulating" semantics exactly. Folding is result = result * Base^16
    // + chunkValue, which is associative modulo 2^64 (Base^16 for base-16 is
    // 0 mod 2^64), so the wrapping behaviour matches the scalar accumulation.
    // Aligned loads gated on IS_ALIGNED(., 32) (matching PhFillMemoryUlong);
    // 16-char advancement keeps the pointer aligned for the SSSE3 and scalar
    // tiers that consume the remainder.
    if (PhHasAVX && (Base == 10 || Base == 16) && (length - i) >= 16)
    {
        ULONG64 chunkScale = (Base == 10) ? 10000000000000000ULL : 0ULL;

        while (i + 16 <= length)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)&String->Buffer[i]);
            __m256i masked = _mm256_and_si256(v, _mm256_set1_epi16(0x00ff));
            __m128i chars;
            ULONG64 chunkValue;

            // Reject any character with a non-zero high byte (not Latin1).
            if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(masked, v)) != 0xffffffff)
                break;

            // Narrow 16 WCHARs (low bytes) to 16 bytes in source order.
            chars = _mm_packus_epi16(_mm256_castsi256_si128(masked), _mm256_extracti128_si256(masked, 1));

            if (Base == 10)
            {
                __m128i d = _mm_sub_epi8(chars, _mm_set1_epi8(0x30));
                __m128i t1;
                __m128i t2;
                __m128i t3;
                __m128i t4;

                // Validate every byte is a decimal digit (unsigned d <= 9).
                if ((USHORT)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(d, _mm_set1_epi8(9)), d)) != 0xffff)
                    break;

                // Lemire 16-digit SWAR: pairs->2-digit->4-digit->8-digit halves.
                t1 = PhMultiplyAddSaturateUINT128by8(d, _mm_setr_epi8(10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1));
                t2 = _mm_madd_epi16(t1, _mm_setr_epi16(100, 1, 100, 1, 100, 1, 100, 1));
                t3 = _mm_packus_epi32(t2, t2);
                t4 = _mm_madd_epi16(t3, _mm_setr_epi16(10000, 1, 10000, 1, 10000, 1, 10000, 1));
                chunkValue = (ULONG64)(ULONG)_mm_cvtsi128_si32(t4) * 100000000ULL + (ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t4, 4));
            }
            else
            {
                __m128i lower = _mm_or_si128(chars, _mm_set1_epi8(0x20));
                __m128i digv = _mm_sub_epi8(chars, _mm_set1_epi8(0x30));
                __m128i alphav = _mm_sub_epi8(lower, _mm_set1_epi8(0x57)); // 'a'->10
                __m128i isDigit = _mm_cmpeq_epi8(_mm_min_epu8(digv, _mm_set1_epi8(9)), digv);
                __m128i alphaOff = _mm_sub_epi8(lower, _mm_set1_epi8(0x61));
                __m128i isAlpha = _mm_cmpeq_epi8(_mm_min_epu8(alphaOff, _mm_set1_epi8(5)), alphaOff);
                __m128i nib;
                __m128i t1;
                __m128i t2;

                // Valid hex digit = decimal digit OR 'a'..'f' (case-insensitive).
                if ((USHORT)_mm_movemask_epi8(_mm_or_si128(isDigit, isAlpha)) != 0xffff)
                    break;

                nib = _mm_or_si128(_mm_and_si128(isDigit, digv), _mm_and_si128(isAlpha, alphav));
                t1 = PhMultiplyAddSaturateUINT128by8(nib, _mm_setr_epi8(16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1));
                t2 = _mm_madd_epi16(t1, _mm_setr_epi16(256, 1, 256, 1, 256, 1, 256, 1));
                chunkValue =
                    ((ULONG64)(ULONG)_mm_cvtsi128_si32(t2) << 48) |
                    ((ULONG64)(ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t2, 4)) << 32) |
                    ((ULONG64)(ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t2, 8)) << 16) |
                    (ULONG64)(ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t2, 12));
            }

            if (chunkScale == 0)
            {
                // A 16-digit hexadecimal chunk replaces all 64 bits.
                if (result != 0)
                    valid = FALSE;
                result = chunkValue;
            }
            else if (!PhpAccumulateDigit(result, chunkScale, chunkValue, &result))
            {
                valid = FALSE;
            }

            i += 16;
        }

        _mm256_zeroupper();
    }

    // SSSE3: same SWAR decode at 128-bit width over 8-char chunks, aligned loads
    // gated on IS_ALIGNED(., 16). Handles the sub-16-char AVX2 remainder and
    // hosts without AVX2. The fold scale is Base^8 (16^8 = 2^32; 10^8).
    if (PhHasSSSE3 && (Base == 10 || Base == 16) && (length - i) >= 8)
    {
        ULONG64 chunkScale = (Base == 10) ? 100000000ULL : 0x100000000ULL;

        while (i + 8 <= length)
        {
            __m128i v = _mm_loadu_si128((__m128i const*)&String->Buffer[i]);
            __m128i masked = _mm_and_si128(v, _mm_set1_epi16(SHORT_C(0x00ff)));
            __m128i chars;
            ULONG64 chunkValue;

            // Reject any character with a non-zero high byte (not Latin1).
            if ((USHORT)_mm_movemask_epi8(_mm_cmpeq_epi16(masked, v)) != 0xffff)
                break;

            // Narrow 8 WCHARs (low bytes) to bytes 0..7 (8..15 duplicate them).
            chars = _mm_packus_epi16(masked, masked);

            if (Base == 10)
            {
                __m128i d = _mm_sub_epi8(chars, _mm_set1_epi8(0x30));
                __m128i t1;
                __m128i t2;

                // Validate every byte is a decimal digit (unsigned d <= 9).
                if ((USHORT)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_min_epu8(d, _mm_set1_epi8(9)), d)) != 0xffff)
                    break;

                // Lemire 8-digit SWAR: pairs -> 2-digit -> 4-digit halves.
                t1 = PhMultiplyAddSaturateUINT128by8(d, _mm_setr_epi8(10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1, 10, 1));
                t2 = _mm_madd_epi16(t1, _mm_setr_epi16(100, 1, 100, 1, 100, 1, 100, 1));
                chunkValue = (ULONG64)(ULONG)_mm_cvtsi128_si32(t2) * 10000ULL + (ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t2, 4));
            }
            else
            {
                __m128i lower = _mm_or_si128(chars, _mm_set1_epi8(0x20));
                __m128i digv = _mm_sub_epi8(chars, _mm_set1_epi8(0x30));
                __m128i alphav = _mm_sub_epi8(lower, _mm_set1_epi8(0x57)); // 'a'->10
                __m128i isDigit = _mm_cmpeq_epi8(_mm_min_epu8(digv, _mm_set1_epi8(9)), digv);
                __m128i alphaOff = _mm_sub_epi8(lower, _mm_set1_epi8(0x61));
                __m128i isAlpha = _mm_cmpeq_epi8(_mm_min_epu8(alphaOff, _mm_set1_epi8(5)), alphaOff);
                __m128i nib;
                __m128i t1;
                __m128i t2;

                // Valid hex digit = decimal digit OR 'a'..'f' (case-insensitive).
                if ((USHORT)_mm_movemask_epi8(_mm_or_si128(isDigit, isAlpha)) != 0xffff)
                    break;

                nib = _mm_or_si128(_mm_and_si128(isDigit, digv), _mm_and_si128(isAlpha, alphav));
                t1 = PhMultiplyAddSaturateUINT128by8(nib, _mm_setr_epi8(16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1, 16, 1));
                t2 = _mm_madd_epi16(t1, _mm_setr_epi16(256, 1, 256, 1, 256, 1, 256, 1));
                chunkValue =
                    ((ULONG64)(ULONG)_mm_cvtsi128_si32(t2) << 16) |
                    (ULONG64)(ULONG)_mm_cvtsi128_si32(_mm_srli_si128(t2, 4));
            }

            if (!PhpAccumulateDigit(result, chunkScale, chunkValue, &result))
                valid = FALSE;
            i += 8;
        }
    }
#endif

    for (; i < length; i++)
    {
        ULONG value;

        if (String->Buffer[i] > 0x7f)
        {
            valid = FALSE;
            continue;
        }

        value = PhCharToInteger[String->Buffer[i]];

        if (value < Base)
        {
            if (!PhpAccumulateDigit(result, Base, value, &result))
                valid = FALSE;
        }
        else
            valid = FALSE;
    }

    if (Integer)
    {
        *Integer = result;
    }

    return valid;
}

/**
 * Converts a string to an integer.
 *
 * \param String The string to process.
 * \param Base The base which the string uses to represent the integer. The maximum value is 69. If
 * the parameter is 0, the base is inferred from the string.
 * \param Integer The resulting integer.
 * \remarks If \a Base is 0, the following prefixes may be used to indicate bases:
 * \li \c 0x Base 16.
 * \li \c 0o Base 8.
 * \li \c 0b Base 2.
 * \li \c 0t Base 3.
 * \li \c 0q Base 4.
 * \li \c 0w Base 12.
 * \li \c 0r Base 32.
 * If there is no recognized prefix, base 10 is used.
 */
_Use_decl_annotations_
BOOLEAN PhStringToInteger64(
    _In_ PCPH_STRINGREF String,
    _In_opt_ ULONG Base,
    _Out_opt_ PLONG64 Integer
    )
{
    BOOLEAN valid;
    ULONG64 result;
    PH_STRINGREF string;
    BOOLEAN negative;
    ULONG base;

    if (Base > 69)
        return FALSE;

    string = *String;
    negative = FALSE;

    if (string.Length != 0 && (string.Buffer[0] == L'-' || string.Buffer[0] == L'+'))
    {
        if (string.Buffer[0] == L'-')
            negative = TRUE;

        PhSkipStringRef(&string, sizeof(WCHAR));
    }

    // If the caller specified a base, don't perform any additional processing.

    if (Base)
    {
        base = Base;
    }
    else
    {
        base = 10;

        if (string.Length >= 2 * sizeof(WCHAR) && string.Buffer[0] == L'0')
        {
            switch (string.Buffer[1])
            {
            case L'x':
            case L'X':
                base = 16;
                break;
            case L'o':
            case L'O':
                base = 8;
                break;
            case L'b':
            case L'B':
                base = 2;
                break;
            case L't': // ternary
            case L'T':
                base = 3;
                break;
            case L'q': // quaternary
            case L'Q':
                base = 4;
                break;
            case L'w': // base 12
            case L'W':
                base = 12;
                break;
            case L'r': // base 32
            case L'R':
                base = 32;
                break;
            }

            if (base != 10)
                PhSkipStringRef(&string, 2 * sizeof(WCHAR));
        }
    }

    valid = PhpStringToInteger64(&string, base, &result);

    if (Integer)
        *Integer = (LONG64)(negative ? 0ULL - result : result);

    return valid;
}

/**
 * Converts a string reference to an unsigned 64-bit integer.
 *
 * \param String Pointer to a PH_STRINGREF structure containing the string to convert.
 * \param Base Optional base for conversion (e.g., 10 for decimal, 16 for hexadecimal).
 * \param Integer Optional pointer to a ULONG64 variable that receives the converted value.
 * \return TRUE if the conversion was successful; otherwise, FALSE.
 */
_Use_decl_annotations_
BOOLEAN PhStringToUInt64(
    _In_ PCPH_STRINGREF String,
    _In_opt_ ULONG Base,
    _Out_opt_ PULONG64 Integer
    )
{
    PH_STRINGREF string;
    ULONG base;

    if (Base > 69)
        return FALSE;

    string = *String;

    if (string.Length != 0 && (string.Buffer[0] == L'-' || string.Buffer[0] == L'+'))
    {
        PhSkipStringRef(&string, sizeof(WCHAR));
    }

    // If the caller specified a base, don't perform any additional processing.

    if (Base)
    {
        base = Base;
    }
    else
    {
        base = 10;

        if (string.Length >= 2 * sizeof(WCHAR) && string.Buffer[0] == L'0')
        {
            switch (string.Buffer[1])
            {
            case L'x':
            case L'X':
                base = 16;
                break;
            case L'o':
            case L'O':
                base = 8;
                break;
            case L'b':
            case L'B':
                base = 2;
                break;
            case L't': // ternary
            case L'T':
                base = 3;
                break;
            case L'q': // quaternary
            case L'Q':
                base = 4;
                break;
            case L'w': // base 12
            case L'W':
                base = 12;
                break;
            case L'r': // base 32
            case L'R':
                base = 32;
                break;
            }

            if (base != 10)
                PhSkipStringRef(&string, 2 * sizeof(WCHAR));
        }
    }

    return PhpStringToInteger64(&string, base, Integer);
}

/**
 * Converts the digits of a string to a double-precision floating point value.
 *
 * \param String The string to process.
 * \param Base The base which the digits are represented with.
 * \param Double The resulting double value.
 * \return TRUE if the string is a valid number, otherwise FALSE.
 * \remarks The digits are gathered into one integer and scaled once at the end, so a value with
 * up to 15 significant digits and up to 22 decimal places (such as "0.29") is correctly rounded.
 * Adding each fractional digit separately would round at every step and could miss by one ulp.
 */
BOOLEAN PhpStringToDouble(
    _In_ PCPH_STRINGREF String,
    _In_ ULONG Base,
    _Out_ DOUBLE *Double
    )
{
    BOOLEAN valid;
    BOOLEAN digitSeen;
    BOOLEAN dotSeen;
    BOOLEAN mantissaFull;
    ULONG64 mantissa;
    LONG exponent;
    DOUBLE result;
    SIZE_T length;
    SIZE_T i;

    length = String->Length / sizeof(WCHAR);
    valid = TRUE;
    digitSeen = FALSE;
    dotSeen = FALSE;
    mantissaFull = FALSE;
    mantissa = 0;
    exponent = 0;

    for (i = 0; i < length; i++)
    {
        if (String->Buffer[i] == L'.')
        {
            if (!dotSeen)
                dotSeen = TRUE;
            else
                valid = FALSE;
        }
        else
        {
            ULONG value;

            if (String->Buffer[i] > 0x7f)
            {
                valid = FALSE;
                continue;
            }

            value = PhCharToInteger[String->Buffer[i]];

            if (value < Base)
            {
                ULONG64 nextMantissa;

                digitSeen = TRUE;

                if (!mantissaFull)
                    mantissaFull = !PhpAccumulateDigit(mantissa, Base, value, &nextMantissa);

                if (!mantissaFull)
                {
                    mantissa = nextMantissa;

                    if (dotSeen)
                        exponent--;
                }
                else
                {
                    // Digits past what 64 bits can hold are dropped; an integer digit still
                    // moves the value up by one place.
                    if (!dotSeen)
                        exponent++;
                }
            }
            else
            {
                valid = FALSE;
            }
        }
    }

    // Remove trailing fractional zeros before converting the mantissa to double.
    // This preserves exactly representable integers written with a decimal suffix.
    while (exponent < 0 && mantissa != 0 && mantissa % Base == 0)
    {
        mantissa /= Base;
        exponent++;
    }

    result = (DOUBLE)mantissa;

    if (result != 0 && exponent != 0)
    {
        DOUBLE scale;
        LONG count;
        LONG step;

        // 10^22 is the largest power of ten a double holds exactly, so for base 10 a scale of up to
        // 22 places is a single correctly rounded multiply or divide.

        count = exponent < 0 ? -exponent : exponent;

        while (count != 0)
        {
            step = count < 22 ? count : 22;
            scale = 1;

            for (LONG j = 0; j < step; j++)
                scale *= Base;

            if (exponent < 0)
                result /= scale;
            else
                result *= scale;

            count -= step;
        }
    }

    *Double = result;

    return valid && digitSeen;
}

/**
 * Converts a string to a double-precision floating point value.
 *
 * \param String The string to process.
 * \param Base Reserved.
 * \param Double The resulting double value.
 */
BOOLEAN PhStringToDouble(
    _In_ PCPH_STRINGREF String,
    _Reserved_ ULONG Base,
    _Out_opt_ DOUBLE *Double
    )
{
    BOOLEAN valid;
    DOUBLE result;
    PH_STRINGREF string;
    BOOLEAN negative;

    string = *String;
    negative = FALSE;

    if (string.Length != 0 && (string.Buffer[0] == L'-' || string.Buffer[0] == L'+'))
    {
        if (string.Buffer[0] == L'-')
            negative = TRUE;

        PhSkipStringRef(&string, sizeof(WCHAR));
    }

    valid = PhpStringToDouble(&string, 10, &result);

    if (Double)
        *Double = negative ? -result : result;

    return valid;
}

/**
 * Converts an integer to a string.
 *
 * \param Integer The integer to process.
 * \param Base The base which the integer is represented with. The maximum value is 69. The base
 * cannot be 1. If the parameter is 0, the base used is 10.
 * \param Signed TRUE if \a Integer is a signed value, otherwise FALSE.
 *
 * \return The resulting string, or NULL if an error occurred.
 */
_Use_decl_annotations_
PPH_STRING PhIntegerToString64(
    _In_ LONG64 Integer,
    _In_opt_ ULONG Base,
    _In_ BOOLEAN Signed
    )
{
    PH_FORMAT format;

    if (Base == 1 || Base > 69)
        return NULL;

    if (Signed)
        PhInitFormatI64D(&format, Integer);
    else
        PhInitFormatI64U(&format, Integer);

    if (Base != 0)
    {
        format.Type |= FormatUseRadix;
        format.Radix = (UCHAR)Base;
    }

    return PhFormat(&format, 1, 0);
}

// PhDoesNameContainWildCards and PhIsNameInExpression compared to
// RtlDoesNameContainWildCards and RtlIsNameInExpression (dmex)
// - Full wildcard support:
// - * -Standard wildcard - zero or more any chars
// - ? -Single character wildcard
// - < (ANSI_DOS_STAR) - Zero or more chars until dot
// - > (ANSI_DOS_QM) - Zero or one char (not dot)
// - " (ANSI_DOS_DOT) - Zero or one dot
// - DOS semantics:
// -  -DOS_STAR(<) stops matching at dots (for filename matching like file<.txt)
// -  -DOS_QM(>) matches 0 or 1 non-dot character.
// -  -DOS_DOT(") matches optional dot character.
//
// Example patterns:
// - *chrome* - matches anything with "chrome"
// - chrome.??? - matches chrome.exe, chrome.dll(3 - char extension)
// - file<.txt - matches file.txt, fileabc.txt(< stops at dot)
// - test>" - matches test, testa, test. (> is 0-1 char, " is optional dot)

// replacement RtlDoesNameContainWildCards (dmex)
/**
 * Determines whether a string contains wildcard characters.
 *
 * \param Expression A pointer to the string to be checked.
 * \return TRUE if one or more wildcard characters were found, FALSE otherwise.
 * \remarks The following are wildcard characters: *, ?, ANSI_DOS_STAR (<), ANSI_DOS_DOT ("), and ANSI_DOS_QM (>).
 */
BOOLEAN PhDoesNameContainWildCards(
    _In_ PCPH_STRINGREF Expression
    )
{
#if defined(PH_NATIVE_NAME_WILDCARDS)
    static const WCHAR wildcards[5] = { L'*', L'?', ANSI_DOS_STAR_W, ANSI_DOS_DOT_W, ANSI_DOS_QM_W };
    SIZE_T length = Expression->Length / sizeof(WCHAR);

    return PhFindFirstOfCharsW(Expression->Buffer, length, wildcards, RTL_NUMBER_OF(wildcards)) != length;
#else
    UNICODE_STRING expression;

    if (!PhStringRefToUnicodeString(Expression, &expression))
        return FALSE;

    return RtlDoesNameContainWildCards(&expression);
#endif
}

// replacement RtlIsNameInExpression (dmex)
/**
 * Determines whether a string matches the specified wildcard pattern.
 *
 * \param Expression A pointer to the pattern string. Can contain wildcards: *, ?, < (DOS_STAR), > (DOS_QM), " (DOS_DOT).
 * \param Name A pointer to the string to match against the pattern.
 * \param IgnoreCase TRUE for case-insensitive matching, FALSE for case-sensitive matching.
 * \return TRUE if the string matches the pattern, FALSE otherwise.
 * \remarks Wildcard semantics:
 *   * - Matches zero or more characters
 *   ? - Matches exactly one character
 *   < (ANSI_DOS_STAR) - Matches zero or more characters until dot or end
 *   > (ANSI_DOS_QM) - Matches zero or one character (not dot)
 *   " (ANSI_DOS_DOT) - Matches zero or one dot
 */
BOOLEAN PhIsNameInExpression(
    _In_ PCPH_STRINGREF Expression,
    _In_ PCPH_STRINGREF Name,
    _In_ BOOLEAN IgnoreCase
    )
{
#if defined(PH_NATIVE_NAME_WILDCARDS)
    SIZE_T exprLen = Expression->Length / sizeof(WCHAR);
    SIZE_T nameLen = Name->Length / sizeof(WCHAR);
    SIZE_T e = 0; // expression index
    SIZE_T n = 0; // name index
    SIZE_T starE = SIZE_MAX; // last * or < position in expression
    SIZE_T starN = SIZE_MAX; // name position when * or < was encountered
    BOOLEAN dosStarMode = FALSE; // TRUE if last star was DOS_STAR (<)

    while (n < nameLen)
    {
        if (e < exprLen)
        {
            WCHAR exprChar = Expression->Buffer[e];
            WCHAR nameChar = Name->Buffer[n];

            // Literal-run fast path: a maximal run of non-wildcard expression
            // characters is compared against the name in a single
            // PhEqualStringRef call (SIMD-accelerated) instead of one character
            // at a time. On a full match both indices advance past the run; on
            // a mismatch (or insufficient name characters) control falls through
            // to the shared backtracking logic below, identical to the
            // per-character path it replaces.
            if (exprChar != L'*' &&
                exprChar != L'?' &&
                exprChar != ANSI_DOS_STAR_W &&
                exprChar != ANSI_DOS_QM_W &&
                exprChar != ANSI_DOS_DOT_W)
            {
                static const WCHAR wildcards[5] = { L'*', L'?', ANSI_DOS_STAR_W, ANSI_DOS_QM_W, ANSI_DOS_DOT_W };
                SIZE_T runLength = PhFindFirstOfCharsW(
                    &Expression->Buffer[e],
                    exprLen - e,
                    wildcards,
                    RTL_NUMBER_OF(wildcards)
                    );

                if (n + runLength <= nameLen)
                {
                    PH_STRINGREF exprRun;
                    PH_STRINGREF nameRun;

                    exprRun.Length = runLength * sizeof(WCHAR);
                    exprRun.Buffer = (PWCH)&Expression->Buffer[e];
                    nameRun.Length = runLength * sizeof(WCHAR);
                    nameRun.Buffer = (PWCH)&Name->Buffer[n];

                    if (PhEqualStringRef(&exprRun, &nameRun, IgnoreCase))
                    {
                        e += runLength;
                        n += runLength;
                        continue;
                    }
                }

                // Literal run did not match; fall through to backtracking.
            }
            // * - matches zero or more of any character
            else if (exprChar == L'*')
            {
                starE = e++;
                starN = n;
                dosStarMode = FALSE;
                continue;
            }
            // < (ANSI_DOS_STAR) - matches zero or more characters until dot or end
            else if (exprChar == ANSI_DOS_STAR_W)
            {
                starE = e++;
                starN = n;
                dosStarMode = TRUE;
                continue;
            }
            // " (ANSI_DOS_DOT) - matches zero or one dot
            else if (exprChar == ANSI_DOS_DOT_W)
            {
                if (nameChar == L'.')
                {
                    e++;
                    n++;
                }
                else
                {
                    e++; // skip the DOS_DOT, match zero dots
                }
                continue;
            }
            // > (ANSI_DOS_QM) - matches zero or one character (not dot)
            else if (exprChar == ANSI_DOS_QM_W)
            {
                if (nameChar != L'.')
                {
                    e++;
                    n++; // consume one character
                }
                else
                {
                    e++; // skip DOS_QM, match zero characters
                }
                continue;
            }
            // ? - matches exactly one character
            else if (exprChar == L'?')
            {
                e++;
                n++;
                continue;
            }
        }

        // Mismatch - backtrack if we saw a * or <
        if (starE != SIZE_MAX)
        {
            e = starE + 1;
            n = ++starN;

            // If in DOS_STAR mode, stop backtracking at dot
            if (dosStarMode && starN < nameLen && Name->Buffer[starN] == L'.')
            {
                dosStarMode = FALSE;
                starE = SIZE_MAX; // can't backtrack past dot
            }
            continue;
        }

        return FALSE;
    }

    // Consume remaining wildcards in expression
    while (e < exprLen)
    {
        WCHAR c = Expression->Buffer[e];

        if (
            c == L'*' ||
            c == ANSI_DOS_STAR_W ||
            c == ANSI_DOS_DOT_W ||
            c == ANSI_DOS_QM_W
            )
        {
            e++;
        }
        else
        {
            break;
        }
    }

    return e == exprLen;
#else
    UNICODE_STRING expression;
    UNICODE_STRING name;

    if (!PhStringRefToUnicodeString(Expression, &expression) ||
        !PhStringRefToUnicodeString(Name, &name))
    {
        return FALSE;
    }

    return RtlIsNameInExpression(&expression, &name, IgnoreCase, NULL);
#endif
}

/**
 * Performs fuzzy matching between a pattern and a text string.
 *
 * \param Pattern A pointer to the search pattern.
 * \param Text A pointer to the text to match against.
 * \param IgnoreCase TRUE for case-insensitive matching, FALSE for case-sensitive matching.
 * \return TRUE if the text fuzzy-matches the pattern, FALSE otherwise.
 * \remarks Fuzzy matching allows characters from the pattern to appear in order
 * in the text, but not necessarily consecutively. his is useful for quick
 * filtering where users type a few key characters.
 */
BOOLEAN PhStringFuzzyMatch(
    _In_ PCPH_STRINGREF Pattern,
    _In_ PCPH_STRINGREF Text,
    _In_ BOOLEAN IgnoreCase
    )
{
    SIZE_T patternLength = Pattern->Length / sizeof(WCHAR);
    SIZE_T textLength = Text->Length / sizeof(WCHAR);
    SIZE_T p = 0; // pattern index
    SIZE_T t = 0; // text index

    if (patternLength == 0)
        return TRUE;
    if (textLength == 0)
        return FALSE;

    while (p < patternLength)
    {
        PH_STRINGREF remaining;
        ULONG_PTR found;

        if (textLength - t < patternLength - p)
            return FALSE;

        remaining.Buffer = Text->Buffer + t;
        remaining.Length = (textLength - t) * sizeof(WCHAR);

        found = PhFindCharInStringRef(&remaining, Pattern->Buffer[p], IgnoreCase);

        if (found == SIZE_MAX)
            return FALSE;

        t += found + 1;
        p++;
    }

    return TRUE;
}

/**
 * Finds the first character in a buffer that matches any of a small set of characters.
 *
 * \param Buffer The buffer to scan.
 * \param Length The number of characters in \a Buffer.
 * \param Chars The set of characters to search for.
 * \param Count The number of characters in \a Chars.
 * \return The index of the first matching character, or \a Length if none match.
 */
SIZE_T PhFindFirstOfCharsW(
    _In_reads_(Length) PCWCH Buffer,
    _In_ SIZE_T Length,
    _In_reads_(Count) PCWCH Chars,
    _In_ ULONG Count
    )
{
    SIZE_T i = 0;

    if (Count == 0)
        return Length;

#ifdef _ARM64_
    if (Count <= 8 && Length >= 8)
    {
        uint16x8_t needles[8];
        ULONG c;

        for (c = 0; c < Count; c++)
            needles[c] = vdupq_n_u16(Chars[c]);

        while (i + 8 <= Length)
        {
            uint16x8_t v = vld1q_u16((const uint16_t*)&Buffer[i]);
            uint16x8_t match = vceqq_u16(v, needles[0]);

            for (c = 1; c < Count; c++)
                match = vorrq_u16(match, vceqq_u16(v, needles[c]));

            if (vmaxvq_u16(match) != 0)
            {
                ULONG mask = PhMoveMaskINT128by8(vreinterpretq_s64_u16(match));
                ULONG index;

                _BitScanForward(&index, mask);
                return i + index / sizeof(WCHAR);
            }

            i += 8;
        }
    }
#else
    // The vectorized paths OR one equality compare per needle. They are gated on
    // a small needle count (callers pass <= 4 typically); larger sets fall back
    // to the scalar scan.
#ifdef _WIN64
    // Runs ahead of (not instead of) the AVX2 tier: the running index carries
    // over, so whatever the 512-bit loop leaves is picked up below.
    if (PhHasAVX512 && Count <= 8 && Length >= 128)
    {
        __m512i needles[8];
        ULONG c;

        for (c = 0; c < Count; c++)
            needles[c] = _mm512_set1_epi16((SHORT)Chars[c]);

        while (i + 32 <= Length)
        {
            __m512i v = _mm512_loadu_si512((void const*)&Buffer[i]);
            __mmask32 match = _mm512_cmpeq_epi16_mask(v, needles[0]);

            for (c = 1; c < Count; c++)
                match = _kor_mask32(match, _mm512_cmpeq_epi16_mask(v, needles[c]));

            if (match != 0)
            {
                ULONG index;

                _BitScanForward(&index, (ULONG)match);
                _mm256_zeroupper();
                return i + index;
            }

            i += 32;
        }

        _mm256_zeroupper();
    }
#endif

    if (PhHasAVX && Count <= 8)
    {
        __m256i needles[8];
        ULONG c;

        for (c = 0; c < Count; c++)
            needles[c] = _mm256_set1_epi16((SHORT)Chars[c]);

        while (i + 16 <= Length)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)&Buffer[i]);
            __m256i match = _mm256_cmpeq_epi16(v, needles[0]);
            ULONG mask;

            for (c = 1; c < Count; c++)
                match = _mm256_or_si256(match, _mm256_cmpeq_epi16(v, needles[c]));

            mask = (ULONG)_mm256_movemask_epi8(match);

            if (mask != 0)
            {
                ULONG index;

                _BitScanForward(&index, mask);
                _mm256_zeroupper();
                return i + index / sizeof(WCHAR);
            }

            i += 16;
        }

        _mm256_zeroupper();
    }
    else if (PhHasIntrinsics && Count <= 8)
    {
        __m128i needles[8];
        ULONG c;

        for (c = 0; c < Count; c++)
            needles[c] = _mm_set1_epi16((SHORT)Chars[c]);

        while (i + 8 <= Length)
        {
            __m128i v = _mm_loadu_si128((__m128i const*)&Buffer[i]);
            __m128i match = _mm_cmpeq_epi16(v, needles[0]);
            ULONG mask;

            for (c = 1; c < Count; c++)
                match = _mm_or_si128(match, _mm_cmpeq_epi16(v, needles[c]));

            mask = (ULONG)_mm_movemask_epi8(match);

            if (mask != 0)
            {
                ULONG index;

                _BitScanForward(&index, mask);
                return i + index / sizeof(WCHAR);
            }

            i += 8;
        }
    }
#endif

    for (; i < Length; i++)
    {
        for (ULONG c = 0; c < Count; c++)
        {
            if (Buffer[i] == Chars[c])
                return i;
        }
    }

    return Length;
}

/**
 * Builds a mask identifying control and formatting characters in eight UTF-16 code units.
 *
 * \param Value The UTF-16 code units to test.
 * \return A vector mask with all bits set for matching code units.
 */
FORCEINLINE 
PH_INT128 ControlMask128(
    _In_ PH_INT128 Value
    )
{
    PH_INT128 mask;

    // All ranges are below 0x8000; signed lower bounds exclude high words.
    mask = PhAndINT128(PhCompareGtINT128by16(Value, PhSetINT128by16(-1)), PhCompareGtINT128by16(PhSetINT128by16(0x20), Value));
    mask = PhOrINT128(mask, PhAndINT128(PhCompareGtINT128by16(Value, PhSetINT128by16(0x7e)), PhCompareGtINT128by16(PhSetINT128by16(0xa0), Value)));
    mask = PhOrINT128(mask, PhAndINT128(PhCompareGtINT128by16(Value, PhSetINT128by16(0x200a)), PhCompareGtINT128by16(PhSetINT128by16(0x2010), Value)));
    mask = PhOrINT128(mask, PhAndINT128(PhCompareGtINT128by16(Value, PhSetINT128by16(0x2029)), PhCompareGtINT128by16(PhSetINT128by16(0x202f), Value)));

    return PhOrINT128(mask, PhCompareEqINT128by16(Value, PhSetINT128by16((SHORT)0xfeff)));
}

#ifndef _ARM64_
/**
 * Builds a mask identifying control and formatting characters in sixteen UTF-16 code units.
 *
 * \param Value The UTF-16 code units to test.
 * \return A vector mask with all bits set for matching code units.
 */
FORCEINLINE 
__m256i ControlMask256(
    _In_ __m256i Value
    )
{
    __m256i mask;

    // All ranges are below 0x8000; signed lower bounds exclude high words.
    mask = _mm256_and_si256(_mm256_cmpgt_epi16(Value, _mm256_set1_epi16(-1)), _mm256_cmpgt_epi16(_mm256_set1_epi16(0x20), Value));
    mask = _mm256_or_si256(mask, _mm256_and_si256(_mm256_cmpgt_epi16(Value, _mm256_set1_epi16(0x7e)), _mm256_cmpgt_epi16(_mm256_set1_epi16(0xa0), Value)));
    mask = _mm256_or_si256(mask, _mm256_and_si256(_mm256_cmpgt_epi16(Value, _mm256_set1_epi16(0x200a)), _mm256_cmpgt_epi16(_mm256_set1_epi16(0x2010), Value)));
    mask = _mm256_or_si256(mask, _mm256_and_si256(_mm256_cmpgt_epi16(Value, _mm256_set1_epi16(0x2029)), _mm256_cmpgt_epi16(_mm256_set1_epi16(0x202f), Value)));

    return _mm256_or_si256(mask, _mm256_cmpeq_epi16(Value, _mm256_set1_epi16((SHORT)0xfeff)));
}

#endif

/**
 * Validate the string does not contain control or formatting content.
 *
 * Returns FALSE if the string is NULL, empty, all whitespace, or contains
 * control/formatting characters (RTLO, zero-width chars, etc.).
 *
 * \param String The string to validate.
 * \return TRUE if the string is valid; otherwise, FALSE.
 */
BOOLEAN PhIsControlOrFormattingString(
    _In_opt_ PPH_STRING String
    )
{
    SIZE_T length;
    SIZE_T i = 0;
    BOOLEAN hasVisibleContent = FALSE;

    if (!String || String->Length == 0)
        return FALSE;

    length = String->Length / sizeof(WCHAR);

    if (length == 0)
        return FALSE;

    // Preserve the cheap early rejection for control characters at the start.
    if (PhIsControlOrFormattingUnicodeChar(String->Buffer[0]))
        return FALSE;
    hasVisibleContent = !PhIsWhiteSpaceUnicodeChar(String->Buffer[0]);
    i = 1;

#ifndef _ARM64_
    if (PhHasAVX && length >= 16)
    {
        while (length - i >= 16)
        {
            __m256i value = _mm256_loadu_si256((const __m256i*)(String->Buffer + i));
            __m256i mask = ControlMask256(value);
            ULONG bits = (ULONG)_mm256_movemask_epi8(mask);
            if (bits)
            {
                PhZeroUpper();
                return FALSE;
            }
            if ((ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi16(value, _mm256_set1_epi16(L' '))) != 0xffffffff)
                hasVisibleContent = TRUE;
            i += 16;
        }
        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics)
    {
        while (length - i >= 8)
        {
            PH_INT128 value = PhLoadINT128U((PLONG)(String->Buffer + i));
            PH_INT128 mask = ControlMask128(value);
            ULONG bits = (ULONG)PhMoveMaskINT128by8(mask);
            if (bits)
            {
                return FALSE;
            }
            if ((ULONG)PhMoveMaskINT128by8(PhCompareEqINT128by16(value, PhSetINT128by16(L' '))) != 0xffff)
                hasVisibleContent = TRUE;
            i += 8;
        }
    }

    for (; i < length; i++)
    {
        WCHAR c = String->Buffer[i];

        // Reject strings with control/formatting characters.
        if (PhIsControlOrFormattingUnicodeChar(c))
            return FALSE;

        // Check if we have non-whitespace content.
        if (!PhIsWhiteSpaceUnicodeChar(c))
        {
            hasVisibleContent = TRUE;
        }
    }

    // String must have at least one visible character
    return hasVisibleContent;
}

/**
 * Sanitizes a string in-place by replacing control and formatting characters.
 *
 * Replaces unicode characters (RTLO, zero-width chars, control chars, etc.)
 * with a visible replacement character directly in the string buffer.
 *
 * \param String The string to sanitize in-place.
 * \param ReplacementChar The character to use as a replacement (e.g., L'?' or PH_UNICODE_REPLACEMENT_CHARACTER).
 * \return The number of characters replaced.
 */
ULONG PhFilterControlOrFormattingString(
    _Inout_ PPH_STRINGREF String,
    _In_ WCHAR ReplacementChar
    )
{
    SIZE_T length;
    SIZE_T i = 0;
    ULONG replaced = 0;

    if (!String || String->Length == 0)
        return 0;

    length = String->Length / sizeof(WCHAR);

#ifndef _ARM64_
    if (PhHasAVX && length >= 16)
    {
        while (length - i >= 16)
        {
            __m256i value = _mm256_loadu_si256((const __m256i*)(String->Buffer + i));
            __m256i mask = ControlMask256(value);
            ULONG bits = (ULONG)_mm256_movemask_epi8(mask);
            
            if (bits)
            {
                _mm256_storeu_si256((__m256i*)(String->Buffer + i),
                    _mm256_blendv_epi8(value, _mm256_set1_epi16(ReplacementChar), mask));

                // One of the two mask bits per WCHAR is sufficient.
                replaced += PhPopulationCount32(bits & 0x55555555U);
            }
            i += 16;
        }
        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics)
    {
        while (length - i >= 8)
        {
            PH_INT128 value = PhLoadINT128U((PLONG)(String->Buffer + i));
            PH_INT128 mask = ControlMask128(value);
            ULONG bits = (ULONG)PhMoveMaskINT128by8(mask);
            
            if (bits)
            {
                PhStoreINT128U((PLONG)(String->Buffer + i), PhOrINT128(
                    PhAndINT128(mask, PhSetINT128by16(ReplacementChar)),
                    PhAndNotINT128(mask, value)));

                // One of the two mask bits per WCHAR is sufficient.
                if (PhHasPopulationCount)
                {
                    replaced += PhPopulationCount32(bits & 0x55555555U);
                }
                else
                {
                    bits &= 0x55555555U;

                    while (bits)
                    {
                        bits &= bits - 1;
                        replaced++;
                    }
                }
            }
            i += 8;
        }
    }

    for (; i < length; i++)
    {
        if (PhIsControlOrFormattingUnicodeChar(String->Buffer[i]))
        {
            String->Buffer[i] = ReplacementChar;
            replaced++;
        }
    }

    return replaced;
}

/**
 * Replaces null characters in a buffer with spaces.
 *
 * \param Buffer The characters to update in-place.
 * \param Count The number of characters in the buffer.
 */
DECLSPEC_NOINLINE
VOID PhReplaceNullCharsWithSpace(
    _Inout_updates_(Count) PWCHAR Buffer,
    _In_ SIZE_T Count
    )
{
    SIZE_T i = 0;

#ifndef _ARM64_
    if (PhHasAVX && Count >= 16)
    {
        __m256i vZero = _mm256_setzero_si256();
        __m256i vSpace = _mm256_set1_epi16(L' ');

        for (; i + 16 <= Count; i += 16)
        {
            __m256i v = _mm256_loadu_si256((__m256i const*)&Buffer[i]);
            __m256i mask = _mm256_cmpeq_epi16(v, vZero);
            _mm256_storeu_si256((__m256i*)&Buffer[i], _mm256_blendv_epi8(v, vSpace, mask));
        }

        PhZeroUpper();
    }
    else if (PhHasIntrinsics && Count >= 8)
    {
        __m128i vZero = _mm_setzero_si128();
        __m128i vSpace = _mm_set1_epi16(L' ');

        for (; i + 8 <= Count; i += 8)
        {
            __m128i v = _mm_loadu_si128((__m128i const*)&Buffer[i]);
            __m128i mask = _mm_cmpeq_epi16(v, vZero);
            _mm_storeu_si128((__m128i*)&Buffer[i], _mm_or_si128(_mm_and_si128(mask, vSpace), _mm_andnot_si128(mask, v)));
        }
    }
#else
    if (Count >= 8)
    {
        uint16x8_t vZero = vdupq_n_u16(0);
        uint16x8_t vSpace = vdupq_n_u16(L' ');

        for (; i + 8 <= Count; i += 8)
        {
            uint16x8_t v = vld1q_u16((const uint16_t*)&Buffer[i]);
            uint16x8_t mask = vceqq_u16(v, vZero);
            vst1q_u16((uint16_t*)&Buffer[i], vbslq_u16(mask, vSpace, v));
        }
    }
#endif

    for (; i < Count; i++)
    {
        if (Buffer[i] == UNICODE_NULL)
            Buffer[i] = L' ';
    }
}
