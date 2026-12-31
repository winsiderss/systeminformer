/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2021-2026
 *
 */

#include <ph.h>
#include <phintrin.h>
#include <mapimg.h>
#include <wincrypt.h>
#include <wintrust.h>

#include "../tools/thirdparty/ssdeep/fuzzy.h"

// LsHash - the locality-sensitive digest Microsoft Defender reports as the
// Lshash (64 byte, "long") and LsHashs (32 byte, "short") static file attributes.
//
// A Nilsimsa-style bucketed digest over 256 accumulators. The substitution table is
// the standard CRC-32 table, with byte lanes 0/1/2 of each entry used as three
// independent S-boxes. Each accepted byte bumps five accumulators over a 5-byte
// sliding window; a byte equal to all four of its predecessors is skipped, so runs
// of identical bytes contribute nothing.
//
// The accumulators are quantized by rank over their non-zero range: the short form
// emits one bit per bucket above the median, the long form a two-bit tercile code
// (with code zero reserved for empty buckets). Both pack LSB-first.
//
// Recovered from mpengine.dll and validated against reference digests; see
// tools/peview/lshash_research/ for the reference implementation and test harness.

#define PH_LSHASH_BUCKETS 256
#define PH_LSHASH_SHORT_LENGTH 32
#define PH_LSHASH_LONG_LENGTH 64

// mpengine clamps the fuzzy hashers to this many bytes before streaming: the
// 0x10000000 default is a power of two and gets decremented before use.
#define PH_LSHASH_MAXIMUM_LENGTH 0x0FFFFFFF

typedef struct _PH_LSHASH_CONTEXT
{
    ULONG64 Accumulators[PH_LSHASH_BUCKETS];
    UCHAR Window[4]; // Window[0] is the oldest of the four preceding bytes.
} PH_LSHASH_CONTEXT, *PPH_LSHASH_CONTEXT;

/**
 * Initializes an LsHash context.
 *
 * \param Context Receives the empty hash state.
 */
VOID PhLsHashInitialize(
    _Out_ PPH_LSHASH_CONTEXT Context
    )
{
    RtlZeroMemory(Context, sizeof(PH_LSHASH_CONTEXT));
}

/**
 * Updates the LsHash accumulators and retains the sliding window for the next buffer.
 *
 * \param Context The initialized hash state.
 * \param Buffer The bytes to process.
 * \param Length The size of the buffer in bytes.
 */
VOID PhLsHashUpdate(
    _Inout_ PPH_LSHASH_CONTEXT Context,
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length
    )
{
    SIZE_T i;
    CONST ULONG* table;
    PUCHAR bytes;
    UCHAR b3;
    UCHAR b2;
    UCHAR b1;
    UCHAR b0;

    table = PhCrc32Table;
    bytes = Buffer;
    b3 = Context->Window[0];
    b2 = Context->Window[1];
    b1 = Context->Window[2];
    b0 = Context->Window[3];

    for (i = 0; i < Length; i++)
    {
        UCHAR value;
        UCHAR oldest;

        value = bytes[i];

        if (value == b0 && value == b1 && value == b2 && value == b3)
        {
            SIZE_T rem;

            // Skip contiguous runs of repeated bytes (e.g. PE section padding) via SIMD.

            rem = Length - (i + 1);

#ifndef _ARM64_
            if (PhHasAVX512 && rem >= 64)
            {
                __m512i vRun;
                SIZE_T j;

                vRun = _mm512_set1_epi8((CHAR)value);
                j = i + 1;

                while (Length - j >= 64)
                {
                    __mmask64 neq;

                    neq = _mm512_cmpneq_epi8_mask(_mm512_loadu_si512(&bytes[j]), vRun);

                    if (neq != 0)
                    {
                        ULONG idx;

                        PhBitScanForward64(&idx, neq);
                        j += idx;
                        break;
                    }

                    j += 64;
                }

                PhZeroUpper();
                i = j - 1;
            }
            else if (PhHasAVX && rem >= 32)
            {
                __m256i vRun;
                SIZE_T j;

                vRun = _mm256_set1_epi8((CHAR)value);
                j = i + 1;

                while (Length - j >= 32)
                {
                    ULONG eqMask;
                    ULONG neqMask;

                    eqMask = (ULONG)_mm256_movemask_epi8(_mm256_cmpeq_epi8(_mm256_loadu_si256((__m256i const*)&bytes[j]), vRun));
                    neqMask = ~eqMask;

                    if (neqMask != 0)
                    {
                        ULONG idx;

                        _BitScanForward(&idx, neqMask);
                        j += idx;
                        break;
                    }

                    j += 32;
                }

                PhZeroUpper();
                i = j - 1;
            }
            else if (PhHasIntrinsics && rem >= 16)
            {
                __m128i vRun;
                SIZE_T j;

                vRun = _mm_set1_epi8((CHAR)value);
                j = i + 1;

                while (Length - j >= 16)
                {
                    ULONG eqMask;
                    ULONG neqMask;

                    eqMask = (ULONG)_mm_movemask_epi8(_mm_cmpeq_epi8(_mm_loadu_si128((__m128i const*)&bytes[j]), vRun));
                    neqMask = (~eqMask) & 0xffffU;

                    if (neqMask != 0)
                    {
                        ULONG idx;

                        _BitScanForward(&idx, neqMask);
                        j += idx;
                        break;
                    }

                    j += 16;
                }

                i = j - 1;
            }
#else
            if (rem >= 16)
            {
                uint8x16_t vRun;
                SIZE_T j;

                vRun = vdupq_n_u8(value);
                j = i + 1;

                while (Length - j >= 16)
                {
                    uint8x16_t eq;

                    eq = vceqq_u8(vld1q_u8(&bytes[j]), vRun);

                    if (vminvq_u8(eq) != 0xff)
                    {
                        ULONG neqMask;
                        ULONG idx;

                        neqMask = (~(ULONG)PhMoveMaskINT128by8(vreinterpretq_s32_u8(eq))) & 0xffffU;

                        _BitScanForward(&idx, neqMask);
                        j += idx;
                        break;
                    }

                    j += 16;
                }

                i = j - 1;
            }
#endif
            continue;
        }

        oldest = b3;
        b3 = b2;
        b2 = b1;
        b1 = b0;
        b0 = value;

#define PH_LSHASH_LANE0(x) ((UCHAR)(table[(x)]))
#define PH_LSHASH_LANE1(x) ((UCHAR)(table[(x)] >> 8))
#define PH_LSHASH_LANE2(x) ((UCHAR)(table[(x)] >> 16))

        Context->Accumulators[PH_LSHASH_LANE0(value) ^ PH_LSHASH_LANE2(oldest) ^ PH_LSHASH_LANE1(b2)]++;
        Context->Accumulators[PH_LSHASH_LANE0(oldest) ^ PH_LSHASH_LANE2(b3) ^ PH_LSHASH_LANE1(b1)]++;
        Context->Accumulators[PH_LSHASH_LANE0(b3) ^ PH_LSHASH_LANE2(b2) ^ PH_LSHASH_LANE1(value)]++;
        Context->Accumulators[PH_LSHASH_LANE0(b2) ^ PH_LSHASH_LANE2(b1) ^ PH_LSHASH_LANE1(oldest)]++;
        Context->Accumulators[PH_LSHASH_LANE0(b1) ^ PH_LSHASH_LANE2(value) ^ PH_LSHASH_LANE1(b3)]++;

#undef PH_LSHASH_LANE0
#undef PH_LSHASH_LANE1
#undef PH_LSHASH_LANE2
    }

    Context->Window[0] = b3;
    Context->Window[1] = b2;
    Context->Window[2] = b1;
    Context->Window[3] = b0;
}

/**
 * Compares two accumulator values for ascending order.
 *
 * \param Left The first accumulator.
 * \param Right The second accumulator.
 * \return A negative value, zero or a positive value if Left is less than, equal to or greater than Right.
 */
int __cdecl PhLsHashCompareAccumulator(
    _In_reads_bytes_(sizeof(ULONG64)) PCVOID Left,
    _In_reads_bytes_(sizeof(ULONG64)) PCVOID Right
    )
{
    ULONG64 left;
    ULONG64 right;

    left = *(CONST ULONG64*)Left;
    right = *(CONST ULONG64*)Right;

    if (left != right)
        return left < right ? -1 : 1;

    return 0;
}

/**
 * Sorts the accumulators and returns the index of the first non-zero entry.
 *
 * \param Context The hash context.
 * \param Sorted Receives the accumulators in ascending order.
 * \return The index of the first non-zero accumulator, or PH_LSHASH_BUCKETS when all are zero.
 */
ULONG PhLsHashSortAccumulators(
    _In_ PPH_LSHASH_CONTEXT Context,
    _Out_writes_(PH_LSHASH_BUCKETS) PULONG64 Sorted
    )
{
    ULONG index;

    index = 0;

    RtlCopyMemory(Sorted, Context->Accumulators, RTL_FIELD_SIZE(PH_LSHASH_CONTEXT, Accumulators));
    qsort(Sorted, PH_LSHASH_BUCKETS, sizeof(ULONG64), PhLsHashCompareAccumulator);

    while (index < PH_LSHASH_BUCKETS && Sorted[index] == 0)
        index++;

    return index;
}

/**
 * Encodes the short LsHash digest using one bit per accumulator.
 *
 * \param Context The hash state.
 * \param Hash Receives the 32-byte digest.
 */
VOID PhLsHashFinalShort(
    _In_ PPH_LSHASH_CONTEXT Context,
    _Out_writes_bytes_(PH_LSHASH_SHORT_LENGTH) PUCHAR Hash
    )
{
    ULONG i;
    ULONG64 sorted[PH_LSHASH_BUCKETS];
    ULONG64 threshold;
    ULONG index;

    threshold = 0;

    RtlZeroMemory(Hash, PH_LSHASH_SHORT_LENGTH);
    index = PhLsHashSortAccumulators(Context, sorted);

    if (index < PH_LSHASH_BUCKETS)
        threshold = sorted[index + (PH_LSHASH_BUCKETS - 1 - index) / 2];

    for (i = 0; i < PH_LSHASH_BUCKETS; i++)
    {
        if (Context->Accumulators[i] > threshold)
            Hash[i >> 3] |= (UCHAR)(1 << (i & 7));
    }
}

/**
 * Encodes the long LsHash digest using two bits per accumulator.
 *
 * \param Context The hash state.
 * \param Hash Receives the 64-byte digest.
 */
VOID PhLsHashFinalLong(
    _In_ PPH_LSHASH_CONTEXT Context,
    _Out_writes_bytes_(PH_LSHASH_LONG_LENGTH) PUCHAR Hash
    )
{
    ULONG i;
    ULONG64 sorted[PH_LSHASH_BUCKETS];
    ULONG64 lower;
    ULONG64 upper;
    ULONG index;

    lower = 0;
    upper = 0;

    RtlZeroMemory(Hash, PH_LSHASH_LONG_LENGTH);
    index = PhLsHashSortAccumulators(Context, sorted);

    if (index < PH_LSHASH_BUCKETS)
    {
        ULONG span;

        span = PH_LSHASH_BUCKETS - 1 - index;

        lower = sorted[index + span / 3];
        upper = sorted[index + 2 * span / 3];
    }

    for (i = 0; i < PH_LSHASH_BUCKETS; i++)
    {
        ULONG64 value;
        UCHAR code;

        value = Context->Accumulators[i];

        if (value > upper)
            code = 3;
        else if (value > lower)
            code = 2;
        else if (value != 0)
            code = 1;
        else
            continue;

        Hash[i >> 2] |= (UCHAR)(code << (2 * (i & 3)));
    }
}

/**
 * Computes the short and long LsHash digests of a buffer.
 *
 * \param Buffer The buffer to hash.
 * \param Length The length of the buffer, in bytes. Lengths above
 * PH_LSHASH_MAXIMUM_LENGTH are truncated, matching the engine.
 * \param ShortHashString A variable which receives the 32-byte digest as a hexadecimal string.
 * \param LongHashString A variable which receives the 64-byte digest as a hexadecimal string.
 * \return STATUS_SUCCESS if both digests were created, or STATUS_NO_MEMORY if the context allocation failed.
 */
NTSTATUS PhGetLsHashBufferHash(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* ShortHashString,
    _Outptr_result_nullonfailure_ PPH_STRING* LongHashString
    )
{
    PPH_LSHASH_CONTEXT context;
    UCHAR shortHash[PH_LSHASH_SHORT_LENGTH];
    UCHAR longHash[PH_LSHASH_LONG_LENGTH];

    *ShortHashString = NULL;
    *LongHashString = NULL;

    if (Length > PH_LSHASH_MAXIMUM_LENGTH)
        Length = PH_LSHASH_MAXIMUM_LENGTH;

    context = PhAllocateSafe(sizeof(PH_LSHASH_CONTEXT));

    if (!context)
        return STATUS_NO_MEMORY;

    PhLsHashInitialize(context);
    PhLsHashUpdate(context, Buffer, Length);
    PhLsHashFinalShort(context, shortHash);
    PhLsHashFinalLong(context, longHash);
    PhFree(context);

    *ShortHashString = PhBufferToHexString(shortHash, PH_LSHASH_SHORT_LENGTH);
    *LongHashString = PhBufferToHexString(longHash, PH_LSHASH_LONG_LENGTH);

    return STATUS_SUCCESS;
}

// Defender partial checksums - the PartialCRC1-3 and KCRC1-3/KCRC3n static file
// attributes mpengine.dll stores in its FileHashes cache (CObjHashInfo, CPeFileInfo).
//
// Every value is a CRC-32 (reflected 0xEDB88320) seeded with 0xFFFFFFFF without the
// final inversion, so each is the bitwise complement of the standard CRC-32.
//
// PartialCRC1 covers the first page of the file and PartialCRC3 the last page, both
// zero padded to a full page (the last page is right-aligned). PartialCRC2 covers the
// first 64KB. KCRC1 covers 32 bytes at the entry point. KCRC2, KCRC3 and KCRC3n cover
// 256, 1024 and 4096 bytes at the start of the first section with at least 1024 bytes
// of raw data. The KCRC reads use the mapped image layout (RVA based, zero filled).

#define PH_DEFENDER_CRC_PAGE_LENGTH 0x1000
#define PH_DEFENDER_CRC_CHUNK_LENGTH 0x10000
#define PH_DEFENDER_KCRC1_LENGTH 0x20
#define PH_DEFENDER_KCRC2_LENGTH 0x100
#define PH_DEFENDER_KCRC3_LENGTH 0x400
#define PH_DEFENDER_KCRC3N_LENGTH 0x1000
#define PH_DEFENDER_KCRCE_LENGTH 0x400
#define PH_DEFENDER_KCRCE_FLAGS (0x80000000 | PH_DEFENDER_KCRCE_LENGTH)

/**
 * Computes a CRC-32 checksum without the final inversion.
 *
 * \param Buffer The bytes to checksum.
 * \param Length The size of the buffer in bytes.
 * \return The checksum.
 */
ULONG PhDefenderCrc32(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length
    )
{
    return ~PhCrc32(0, Buffer, Length);
}

/**
 * Formats a checksum as eight lowercase hexadecimal digits.
 *
 * \param Crc The checksum to format.
 * \return The formatted string, or NULL on failure.
 */
_Ret_maybenull_
PPH_STRING PhFormatDefenderCrc32(
    _In_ ULONG Crc
    )
{
    return PhFormatString(L"%08lx", Crc);
}

/**
 * Computes the Defender PartialCRC1, PartialCRC2 and PartialCRC3 checksums of a file.
 *
 * \param Buffer The file contents.
 * \param Length The length of the file, in bytes.
 * \param PartialCrcStrings An array which receives the three checksums as hexadecimal strings.
 * \return STATUS_SUCCESS if all three checksums were formatted, or an error status on failure.
 */
NTSTATUS PhGetDefenderPartialCrcHashes(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length,
    _Out_writes_all_(3) PPH_STRING* PartialCrcStrings
    )
{
    UCHAR page[PH_DEFENDER_CRC_PAGE_LENGTH];
    SIZE_T pageLength;

    RtlZeroMemory(PartialCrcStrings, 3 * sizeof(PPH_STRING));

    pageLength = min(Length, PH_DEFENDER_CRC_PAGE_LENGTH);

    RtlZeroMemory(page, PH_DEFENDER_CRC_PAGE_LENGTH);
    RtlCopyMemory(page, Buffer, pageLength);
    PartialCrcStrings[0] = PhFormatDefenderCrc32(PhDefenderCrc32(page, PH_DEFENDER_CRC_PAGE_LENGTH));

    if (!PartialCrcStrings[0])
        goto FormatError;

    PartialCrcStrings[1] = PhFormatDefenderCrc32(PhDefenderCrc32(Buffer, min(Length, PH_DEFENDER_CRC_CHUNK_LENGTH)));

    if (!PartialCrcStrings[1])
        goto FormatError;

    RtlZeroMemory(page, PH_DEFENDER_CRC_PAGE_LENGTH);
    RtlCopyMemory(
        PTR_ADD_OFFSET(page, PH_DEFENDER_CRC_PAGE_LENGTH - pageLength),
        PTR_ADD_OFFSET(Buffer, Length - pageLength),
        pageLength
        );

    PartialCrcStrings[2] = PhFormatDefenderCrc32(PhDefenderCrc32(page, PH_DEFENDER_CRC_PAGE_LENGTH));

    if (!PartialCrcStrings[2])
        goto FormatError;

    return STATUS_SUCCESS;

FormatError:
    PhClearReference(&PartialCrcStrings[0]);
    PhClearReference(&PartialCrcStrings[1]);
    PhClearReference(&PartialCrcStrings[2]);

    return STATUS_UNSUCCESSFUL;
}

/**
 * Computes the Defender extended KCRCs (extendedkcrcs) of a file.
 *
 * \param Buffer The file contents.
 * \param Length The length of the file, in bytes.
 * \param ExtendedKCrcString A variable which receives the extended KCRCs.
 * \return STATUS_SUCCESS if the extended checksums were formatted, or an error status on failure.
 * \remarks The engine reports KHEA (CRCs of the first 0x40, 0x80 and 0x400 bytes of the
 * header page) and KFOO (CRCs of the last 0x20, 0x40 and 0x400 bytes of the tail page),
 * using the same zero-padded pages as PartialCRC1 and PartialCRC3. The engine prepends
 * KVBN, KVBP, KFWD, KREV and KSTD only for files already flagged as detected or
 * suspicious, so they are not computed here. (dmex)
 */
NTSTATUS PhGetDefenderExtendedKCrcHashes(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* ExtendedKCrcString
    )
{
    UCHAR headerPage[PH_DEFENDER_CRC_PAGE_LENGTH];
    UCHAR footerPage[PH_DEFENDER_CRC_PAGE_LENGTH];
    PUCHAR footer;
    SIZE_T pageLength;

    *ExtendedKCrcString = NULL;

    pageLength = min(Length, PH_DEFENDER_CRC_PAGE_LENGTH);

    RtlZeroMemory(headerPage, PH_DEFENDER_CRC_PAGE_LENGTH);
    RtlCopyMemory(headerPage, Buffer, pageLength);

    RtlZeroMemory(footerPage, PH_DEFENDER_CRC_PAGE_LENGTH);
    RtlCopyMemory(
        PTR_ADD_OFFSET(footerPage, PH_DEFENDER_CRC_PAGE_LENGTH - pageLength),
        PTR_ADD_OFFSET(Buffer, Length - pageLength),
        pageLength
        );

    footer = PTR_ADD_OFFSET(footerPage, PH_DEFENDER_CRC_PAGE_LENGTH);

    *ExtendedKCrcString = PhFormatString(
        L"KHEA:%08lx:%08lx:%08lx:%08lx,KFOO:%08lx:%08lx:%08lx:%08lx",
        PhDefenderCrc32(headerPage, 0x40),
        PhDefenderCrc32(headerPage, 0x80),
        PhDefenderCrc32(headerPage, PH_DEFENDER_KCRCE_LENGTH),
        PH_DEFENDER_KCRCE_FLAGS,
        PhDefenderCrc32(PTR_SUB_OFFSET(footer, 0x20), 0x20),
        PhDefenderCrc32(PTR_SUB_OFFSET(footer, 0x40), 0x40),
        PhDefenderCrc32(PTR_SUB_OFFSET(footer, PH_DEFENDER_KCRCE_LENGTH), PH_DEFENDER_KCRCE_LENGTH),
        PH_DEFENDER_KCRCE_FLAGS
        );

    return *ExtendedKCrcString ? STATUS_SUCCESS : STATUS_UNSUCCESSFUL;
}

/**
 * Maps an RVA to the backing file data of the image.
 *
 * \param MappedImage The mapped image.
 * \param Rva The RVA to map.
 * \param SizeOfHeaders The size of the image headers.
 * \param FileOffset A variable which receives the file offset of the RVA, or ULONG_MAX
 * when the RVA is not backed by file data and reads as zero.
 * \return The number of bytes from the RVA that share the same mapping.
 */
ULONG PhDefenderMapImageRva(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Rva,
    _In_ ULONG SizeOfHeaders,
    _Out_ PULONG FileOffset
    )
{
    ULONG i;
    ULONG nextSection;

    nextSection = ULONG_MAX;

    for (i = 0; i < MappedImage->NumberOfSections; i++)
    {
        PIMAGE_SECTION_HEADER section;
        ULONG virtualSize;
        ULONG rawSize;

        section = &MappedImage->Sections[i];
        virtualSize = section->Misc.VirtualSize ? section->Misc.VirtualSize : section->SizeOfRawData;
        rawSize = min(section->SizeOfRawData, virtualSize);

        if (Rva >= section->VirtualAddress && Rva - section->VirtualAddress < virtualSize)
        {
            ULONG delta;

            delta = Rva - section->VirtualAddress;

            if (delta < rawSize)
            {
                *FileOffset = section->PointerToRawData + delta;
                return rawSize - delta;
            }

            *FileOffset = ULONG_MAX;
            return virtualSize - delta;
        }

        if (section->VirtualAddress > Rva && section->VirtualAddress < nextSection)
            nextSection = section->VirtualAddress;
    }

    if (Rva < SizeOfHeaders)
    {
        *FileOffset = Rva;
        return min(SizeOfHeaders, nextSection) - Rva;
    }

    *FileOffset = ULONG_MAX;
    return nextSection == ULONG_MAX ? ULONG_MAX : nextSection - Rva;
}

/**
 * Reads image data by RVA the way the engine reads its mapped image.
 *
 * \param MappedImage The mapped image.
 * \param Rva The RVA to read from.
 * \param Buffer The buffer which receives the data. Bytes not backed by file data read as zero.
 * \param Length The number of bytes to read.
 * \param SizeOfImage The size of the image.
 * \param SizeOfHeaders The size of the image headers.
 * \return The number of bytes read, which is less than Length near the end of the image.
 */
ULONG PhDefenderReadImageRva(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Rva,
    _Out_writes_bytes_to_(Length, return) PUCHAR Buffer,
    _In_ ULONG Length,
    _In_ ULONG SizeOfImage,
    _In_ ULONG SizeOfHeaders
    )
{
    ULONG imageLimit;
    ULONG offset;

    imageLimit = (ULONG)ROUND_TO_PAGES(SizeOfImage);
    offset = 0;

    if (Rva > imageLimit)
        return 0;

    if (Length > imageLimit - Rva)
        Length = imageLimit - Rva;

    RtlZeroMemory(Buffer, Length);

    while (offset < Length)
    {
        ULONG fileOffset;
        ULONG runLength;

        runLength = PhDefenderMapImageRva(MappedImage, Rva + offset, SizeOfHeaders, &fileOffset);

        if (runLength == 0)
            break;

        runLength = min(runLength, Length - offset);

        if (fileOffset != ULONG_MAX && fileOffset < MappedImage->ViewSize)
        {
            SIZE_T copyLength;

            copyLength = min((SIZE_T)runLength, MappedImage->ViewSize - fileOffset);

            RtlCopyMemory(
                PTR_ADD_OFFSET(Buffer, offset),
                PTR_ADD_OFFSET(MappedImage->ViewBase, fileOffset),
                copyLength
                );
        }

        offset += runLength;
    }

    return Length;
}

/**
 * Computes the Defender KCRC1, KCRC2, KCRC3 and KCRC3n checksums of the image.
 *
 * \param MappedImage The mapped image.
 * \param KCrcStrings An array which receives KCRC1, KCRC2 and KCRC3 as hexadecimal strings.
 * \param KCrc3nString Receives KCRC3n as a hexadecimal string, or NULL if unavailable.
 * \return STATUS_SUCCESS for KCRC1 through KCRC3, STATUS_NOT_FOUND if the image lacks the required data,
 * or an error status on failure. KCRC3n is optional.
 */
NTSTATUS PhGetDefenderKCrcHashes(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_writes_all_(3) PPH_STRING* KCrcStrings,
    _Outptr_result_maybenull_ _On_failure_(_Deref_post_null_) PPH_STRING* KCrc3nString
    )
{
    UCHAR buffer[PH_DEFENDER_KCRC3N_LENGTH];
    PIMAGE_SECTION_HEADER section;
    ULONG entryPoint;
    ULONG sizeOfImage;
    ULONG sizeOfHeaders;
    ULONG readLength;
    ULONG kcrc1;
    ULONG i;

    section = NULL;

    RtlZeroMemory(KCrcStrings, 3 * sizeof(PPH_STRING));
    *KCrc3nString = NULL;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        entryPoint = MappedImage->NtHeaders32->OptionalHeader.AddressOfEntryPoint;
        sizeOfImage = MappedImage->NtHeaders32->OptionalHeader.SizeOfImage;
        sizeOfHeaders = MappedImage->NtHeaders32->OptionalHeader.SizeOfHeaders;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        entryPoint = MappedImage->NtHeaders64->OptionalHeader.AddressOfEntryPoint;
        sizeOfImage = MappedImage->NtHeaders64->OptionalHeader.SizeOfImage;
        sizeOfHeaders = MappedImage->NtHeaders64->OptionalHeader.SizeOfHeaders;
    }
    else
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    // The engine reports KCRC1-3 together, and only when the entry point
    // read succeeds and a section has at least 1024 bytes of raw data.

    if (entryPoint == 0)
        return STATUS_NOT_FOUND;

    RtlZeroMemory(buffer, PH_DEFENDER_KCRC3N_LENGTH);

    readLength = PhDefenderReadImageRva(
        MappedImage,
        entryPoint,
        buffer,
        PH_DEFENDER_KCRC1_LENGTH,
        sizeOfImage,
        sizeOfHeaders
        );

    if (readLength == 0)
        return STATUS_INVALID_IMAGE_FORMAT;

    kcrc1 = PhDefenderCrc32(buffer, PH_DEFENDER_KCRC1_LENGTH);

    for (i = 0; i < MappedImage->NumberOfSections; i++)
    {
        if (MappedImage->Sections[i].SizeOfRawData >= PH_DEFENDER_KCRC3_LENGTH)
        {
            section = &MappedImage->Sections[i];
            break;
        }
    }

    if (!section)
        return STATUS_NOT_FOUND;

    // N.B. The engine reuses the entry point buffer without clearing it. (dmex)
    readLength = PhDefenderReadImageRva(
        MappedImage,
        section->VirtualAddress,
        buffer,
        PH_DEFENDER_KCRC3_LENGTH,
        sizeOfImage,
        sizeOfHeaders
        );

    if (readLength == 0)
        return STATUS_INVALID_IMAGE_FORMAT;

    KCrcStrings[0] = PhFormatDefenderCrc32(kcrc1);

    if (!KCrcStrings[0])
        goto FormatError;

    KCrcStrings[1] = PhFormatDefenderCrc32(PhDefenderCrc32(buffer, PH_DEFENDER_KCRC2_LENGTH));

    if (!KCrcStrings[1])
        goto FormatError;

    KCrcStrings[2] = PhFormatDefenderCrc32(PhDefenderCrc32(buffer, PH_DEFENDER_KCRC3_LENGTH));

    if (!KCrcStrings[2])
        goto FormatError;

    RtlZeroMemory(buffer, PH_DEFENDER_KCRC3N_LENGTH);

    readLength = PhDefenderReadImageRva(
        MappedImage,
        section->VirtualAddress,
        buffer,
        PH_DEFENDER_KCRC3N_LENGTH,
        sizeOfImage,
        sizeOfHeaders
        );

    if (readLength == PH_DEFENDER_KCRC3N_LENGTH)
    {
        *KCrc3nString = PhFormatDefenderCrc32(PhDefenderCrc32(buffer, PH_DEFENDER_KCRC3N_LENGTH));
    }

    return STATUS_SUCCESS;

FormatError:
    PhClearReference(&KCrcStrings[0]);
    PhClearReference(&KCrcStrings[1]);
    PhClearReference(&KCrcStrings[2]);

    return STATUS_UNSUCCESSFUL;
}

/**
 * Computes the Defender CTPH digest of a buffer.
 *
 * The engine's CTPH is the ssdeep (spamsum) digest of the first PH_LSHASH_MAXIMUM_LENGTH
 * bytes, the same clamp it applies to LsHash.
 *
 * \param Buffer The buffer to hash.
 * \param Length The length of the buffer, in bytes.
 * \param HashString Receives the digest, or NULL on failure.
 * \return STATUS_SUCCESS if the digest was created, or an error status on failure.
 */
NTSTATUS PhGetDefenderCtphHash(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* HashString
    )
{
    PSTR hashStringUtf8;

    hashStringUtf8 = NULL;

    *HashString = NULL;

    if (Length > PH_LSHASH_MAXIMUM_LENGTH)
        Length = PH_LSHASH_MAXIMUM_LENGTH;

    if (!fuzzy_hash_buffer(Buffer, Length, &hashStringUtf8))
        return STATUS_UNSUCCESSFUL;

    if (!hashStringUtf8)
        return STATUS_NO_MEMORY;

    *HashString = PhConvertUtf8ToUtf16(hashStringUtf8);
    free(hashStringUtf8);

    return *HashString ? STATUS_SUCCESS : STATUS_UNSUCCESSFUL;
}

/**
 * Queries the SHA-1 thumbprint of a certificate as a lowercase hexadecimal string.
 *
 * \param CertificateContext The certificate.
 * \return The thumbprint, or NULL on failure.
 */
_Ret_maybenull_
PPH_STRING PhGetDefenderCertificateThumbprint(
    _In_ PCCERT_CONTEXT CertificateContext
    )
{
    BOOL result;
    BYTE thumbprint[PH_HASH_SHA1_LENGTH];
    ULONG thumbprintLength;

    thumbprintLength = PH_HASH_SHA1_LENGTH;

    result = CertGetCertificateContextProperty(
        CertificateContext,
        CERT_SHA1_HASH_PROP_ID,
        thumbprint,
        &thumbprintLength
        );

    if (!result)
        return NULL;

    return PhBufferToHexStringEx(thumbprint, thumbprintLength, FALSE);
}

/**
 * Computes the signer and issuer certificate hashes the engine reports for signed images.
 *
 * \param MappedImage The mapped image.
 * \param SignerHashString A variable which receives the signer certificate hash, or NULL if unavailable.
 * \param IssuerHashString A variable which receives the issuer certificate hash, or NULL if unavailable.
 * \return STATUS_SUCCESS if the signer thumbprint was obtained, or an error status on failure.
 * The issuer thumbprint is optional.
 * \remarks The engine reports these as signerhash and issuerhash: the lowercase SHA-1
 * thumbprints of the signer certificate and of its issuer certificate taken from the
 * certificates embedded in the PKCS #7 signature. The issuer is the embedded certificate
 * whose subject matches the signer's issuer name and whose key verifies the signer. (dmex)
 */
NTSTATUS PhGetDefenderCertificateHashes(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Outptr_result_nullonfailure_ PPH_STRING* SignerHashString,
    _Outptr_result_maybenull_ _On_failure_(_Deref_post_null_) PPH_STRING* IssuerHashString
    )
{
    NTSTATUS status;
    ULONG encodingType;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    LPWIN_CERTIFICATE certificateDirectory;
    CERT_BLOB certificateBlob;
    HCERTSTORE certificateStore;
    HCRYPTMSG cryptMessageHandle;
    PCERT_INFO signerInfo;
    ULONG signerInfoLength;
    PCCERT_CONTEXT signerCertificate;
    PCCERT_CONTEXT issuerCertificate;
    PCCERT_CONTEXT candidateCertificate;
    BOOL result;

    encodingType = X509_ASN_ENCODING | PKCS_7_ASN_ENCODING;
    certificateStore = NULL;
    cryptMessageHandle = NULL;
    signerInfo = NULL;
    signerInfoLength = 0;
    signerCertificate = NULL;
    issuerCertificate = NULL;
    candidateCertificate = NULL;

    *SignerHashString = NULL;
    *IssuerHashString = NULL;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_SECURITY,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    // N.B. The security directory holds a file offset, not an RVA. (dmex)

    if (dataDirectory->Size < sizeof(WIN_CERTIFICATE))
        return STATUS_INVALID_IMAGE_FORMAT;

    if (dataDirectory->VirtualAddress >= MappedImage->ViewSize)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (dataDirectory->Size > MappedImage->ViewSize - dataDirectory->VirtualAddress)
        return STATUS_INVALID_IMAGE_FORMAT;

    certificateDirectory = PTR_ADD_OFFSET(MappedImage->ViewBase, dataDirectory->VirtualAddress);

    if (certificateDirectory->wCertificateType != WIN_CERT_TYPE_PKCS_SIGNED_DATA)
        return STATUS_NOT_SUPPORTED;

    if (certificateDirectory->dwLength <= UFIELD_OFFSET(WIN_CERTIFICATE, bCertificate))
        return STATUS_INVALID_IMAGE_FORMAT;

    if (certificateDirectory->dwLength > dataDirectory->Size)
        return STATUS_INVALID_IMAGE_FORMAT;

    certificateBlob.cbData = certificateDirectory->dwLength - UFIELD_OFFSET(WIN_CERTIFICATE, bCertificate);
    certificateBlob.pbData = certificateDirectory->bCertificate;

    result = CryptQueryObject(
        CERT_QUERY_OBJECT_BLOB,
        &certificateBlob,
        CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED,
        CERT_QUERY_FORMAT_FLAG_BINARY,
        0,
        NULL,
        NULL,
        NULL,
        &certificateStore,
        &cryptMessageHandle,
        NULL
        );

    if (!result)
    {
        status = NTSTATUS_FROM_WIN32(PhGetLastError());
        goto CleanupExit;
    }

    result = CryptMsgGetParam(cryptMessageHandle, CMSG_SIGNER_CERT_INFO_PARAM, 0, NULL, &signerInfoLength);

    if (!result)
    {
        status = NTSTATUS_FROM_WIN32(PhGetLastError());
        goto CleanupExit;
    }

    if (signerInfoLength < sizeof(CERT_INFO))
    {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto CleanupExit;
    }

    signerInfo = PhAllocateZeroSafe(signerInfoLength);

    if (!signerInfo)
    {
        status = STATUS_NO_MEMORY;
        goto CleanupExit;
    }

    result = CryptMsgGetParam(cryptMessageHandle, CMSG_SIGNER_CERT_INFO_PARAM, 0, signerInfo, &signerInfoLength);

    if (!result)
    {
        status = NTSTATUS_FROM_WIN32(PhGetLastError());
        goto CleanupExit;
    }

    signerCertificate = CertGetSubjectCertificateFromStore(certificateStore, encodingType, signerInfo);

    if (!signerCertificate)
    {
        status = STATUS_NOT_FOUND;
        goto CleanupExit;
    }

    *SignerHashString = PhGetDefenderCertificateThumbprint(signerCertificate);

    if (!*SignerHashString)
    {
        status = STATUS_UNSUCCESSFUL;
        goto CleanupExit;
    }

    while (TRUE)
    {
        candidateCertificate = CertFindCertificateInStore(
            certificateStore,
            encodingType,
            0,
            CERT_FIND_SUBJECT_NAME,
            &signerCertificate->pCertInfo->Issuer,
            candidateCertificate
            );

        if (!candidateCertificate)
            break;

        result = CryptVerifyCertificateSignatureEx(
            0,
            encodingType,
            CRYPT_VERIFY_CERT_SIGN_SUBJECT_CERT,
            (PVOID)signerCertificate,
            CRYPT_VERIFY_CERT_SIGN_ISSUER_CERT,
            (PVOID)candidateCertificate,
            0,
            NULL
            );

        if (result)
        {
            if (issuerCertificate)
                CertFreeCertificateContext(issuerCertificate);

            issuerCertificate = CertDuplicateCertificateContext(candidateCertificate);
            CertFreeCertificateContext(candidateCertificate);
            break;
        }

        // Fall back to the first certificate with a matching name when none verifies.

        if (!issuerCertificate)
        {
            issuerCertificate = CertDuplicateCertificateContext(candidateCertificate);
        }
    }

    if (issuerCertificate)
    {
        *IssuerHashString = PhGetDefenderCertificateThumbprint(issuerCertificate);
    }

    status = STATUS_SUCCESS;

CleanupExit:
    if (NT_SUCCESS(status) && !*SignerHashString)
        status = STATUS_UNSUCCESSFUL;

    if (issuerCertificate)
    {
        CertFreeCertificateContext(issuerCertificate);
    }

    if (signerCertificate)
    {
        CertFreeCertificateContext(signerCertificate);
    }

    if (signerInfo)
    {
        PhFree(signerInfo);
    }

    if (cryptMessageHandle)
    {
        CryptMsgClose(cryptMessageHandle);
    }

    if (certificateStore)
    {
        CertCloseStore(certificateStore, 0);
    }

    return status;
}
