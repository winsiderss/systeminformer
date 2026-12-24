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

#include <peview.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <wintrust.h>
#include <thirdparty.h>
#include <phcrypt.h>

#include "../thirdparty/tlsh/tlsh_wrapper.h"
#include "../thirdparty/ssdeep/fuzzy.h"

#define WM_PV_HASH_FINISHED (WM_APP + 701)

typedef struct _PV_PE_HASHWND_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
} PV_PE_HASHWND_CONTEXT, *PPV_PE_HASHWND_CONTEXT;

typedef struct _PV_HASH_CONTEXT
{
    BCRYPT_ALG_HANDLE HashAlgHandle;
    BCRYPT_KEY_HANDLE KeyHandle;
    BCRYPT_HASH_HANDLE HashHandle;
    ULONG HashObjectSize;
    ULONG HashSize;
    PVOID HashObject;
    PVOID Hash;
#ifndef PH_NATIVE_CRYPT
    PH_SYMCRYPT_HASH_CONTEXT SymCryptContext;
#endif
} PV_HASH_CONTEXT, *PPV_HASH_CONTEXT;

typedef struct _PV_PE_HASH_RESULTS
{
    BOOLEAN ImageHasImports;

    PPH_STRING Crc32HashString;
    PPH_STRING Crc32CHashString;
    PPH_STRING Md5HashString;
    PPH_STRING Sha1HashString;
    PPH_STRING Sha2HashString;
    PPH_STRING Sha384HashString;
    PPH_STRING Sha512HashString;
    PPH_STRING AuthentihashSha1String;
    PPH_STRING AuthentihashSha256String;
    PPH_STRING AuthentihashMsftSha1String;
    PPH_STRING AuthentihashMsftSha256String;
    PPH_STRING WdaghashSha1String;
    PPH_STRING WdaghashSha256String;
    PPH_STRING ImphashString;
    PPH_STRING ImphashFuzzyString;
    PPH_STRING ImpMsftHashString;
    PPH_STRING SsdeepHashString;
    PPH_STRING TlshHashString;
    PPH_STRING LsHashShortString;
    PPH_STRING LsHashLongString;

    PPH_LIST PageHashList;
} PV_PE_HASH_RESULTS, *PPV_PE_HASH_RESULTS;

#include <pshpack1.h>
typedef struct _SPC_PE_IMAGE_PAGE_HASHES_V1
{
    ULONG PageOffset;
    BYTE PageHash[20]; // SHA-1
} SPC_PE_IMAGE_PAGE_HASHES_V1, *PSPC_PE_IMAGE_PAGE_HASHES_V1;

typedef struct _SPC_PE_IMAGE_PAGE_HASHES_V2
{
    ULONG PageOffset;
    BYTE PageHash[32]; // SHA-256
} SPC_PE_IMAGE_PAGE_HASHES_V2, *PSPC_PE_IMAGE_PAGE_HASHES_V2;
#include <poppack.h>

typedef enum _PV_HASHLIST_CATEGORY
{
    PV_HASHLIST_CATEGORY_FILEHASH,
    PV_HASHLIST_CATEGORY_IMPORTHASH,
    PV_HASHLIST_CATEGORY_FUZZYHASH,
    PV_HASHLIST_CATEGORY_AUTHENTIHASH,
    PV_HASHLIST_CATEGORY_WDACPAGEHASH,
    PV_HASHLIST_CATEGORY_PAGEHASH,
    PV_HASHLIST_CATEGORY_MAXIMUM
} PV_HASHLIST_CATEGORY;

typedef enum _PV_HASHLIST_INDEX
{
    PV_HASHLIST_INDEX_CRC32,
    PV_HASHLIST_INDEX_CRC32C,
    PV_HASHLIST_INDEX_MD5,
    PV_HASHLIST_INDEX_SHA1,
    PV_HASHLIST_INDEX_SHA256,
    PV_HASHLIST_INDEX_SHA348,
    PV_HASHLIST_INDEX_SHA512,
    PV_HASHLIST_INDEX_IMPHASH,
    PV_HASHLIST_INDEX_IMPHASHMSFT,
    PV_HASHLIST_INDEX_IMPFUZZY,
    PV_HASHLIST_INDEX_SSDEEP,
    PV_HASHLIST_INDEX_TLSH,
    PV_HASHLIST_INDEX_LSHASHS,
    PV_HASHLIST_INDEX_LSHASH,
    PV_HASHLIST_INDEX_AUTHENTIHASH_SHA1,
    PV_HASHLIST_INDEX_AUTHENTIHASH_SHA256,
    PV_HASHLIST_INDEX_AUTHENTIHASH_MSFT_SHA1,
    PV_HASHLIST_INDEX_AUTHENTIHASH_MSFT_SHA256,
    PV_HASHLIST_INDEX_WDACPAGEHASH_SHA1,
    PV_HASHLIST_INDEX_WDACPAGEHASH_SHA256,
    PV_HASHLIST_INDEX_MAXIMUM
} PV_HASHLIST_INDEX;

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

#define PV_LSHASH_BUCKETS 256
#define PV_LSHASH_SHORT_LENGTH 32
#define PV_LSHASH_LONG_LENGTH 64

// mpengine clamps the fuzzy hashers to this many bytes before streaming: the
// 0x10000000 default is a power of two and gets decremented before use. 
#define PV_LSHASH_MAXIMUM_LENGTH 0x0FFFFFFF

typedef struct _PV_LSHASH_CONTEXT
{
    ULONG64 Accumulators[PV_LSHASH_BUCKETS];
    UCHAR Window[4]; // Window[0] is the oldest of the four preceding bytes.
} PV_LSHASH_CONTEXT, *PPV_LSHASH_CONTEXT;

VOID PvpLsHashInitialize(
    _Out_ PPV_LSHASH_CONTEXT Context
    )
{
    memset(Context, 0, sizeof(PV_LSHASH_CONTEXT));
}

VOID PvpLsHashUpdate(
    _Inout_ PPV_LSHASH_CONTEXT Context,
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length
    )
{
    CONST ULONG* table = PhCrc32Table;
    PUCHAR bytes = Buffer;
    UCHAR b3 = Context->Window[0];
    UCHAR b2 = Context->Window[1];
    UCHAR b1 = Context->Window[2];
    UCHAR b0 = Context->Window[3];

    for (SIZE_T i = 0; i < Length; i++)
    {
        UCHAR value = bytes[i];
        UCHAR oldest;

        if (value == b0 && value == b1 && value == b2 && value == b3)
            continue;

        oldest = b3;
        b3 = b2;
        b2 = b1;
        b1 = b0;
        b0 = value;

#define PV_LSHASH_LANE0(x) ((UCHAR)(table[(x)]))
#define PV_LSHASH_LANE1(x) ((UCHAR)(table[(x)] >> 8))
#define PV_LSHASH_LANE2(x) ((UCHAR)(table[(x)] >> 16))

        Context->Accumulators[PV_LSHASH_LANE0(value) ^ PV_LSHASH_LANE2(oldest) ^ PV_LSHASH_LANE1(b2)]++;
        Context->Accumulators[PV_LSHASH_LANE0(oldest) ^ PV_LSHASH_LANE2(b3) ^ PV_LSHASH_LANE1(b1)]++;
        Context->Accumulators[PV_LSHASH_LANE0(b3) ^ PV_LSHASH_LANE2(b2) ^ PV_LSHASH_LANE1(value)]++;
        Context->Accumulators[PV_LSHASH_LANE0(b2) ^ PV_LSHASH_LANE2(b1) ^ PV_LSHASH_LANE1(oldest)]++;
        Context->Accumulators[PV_LSHASH_LANE0(b1) ^ PV_LSHASH_LANE2(value) ^ PV_LSHASH_LANE1(b3)]++;

#undef PV_LSHASH_LANE0
#undef PV_LSHASH_LANE1
#undef PV_LSHASH_LANE2
    }

    Context->Window[0] = b3;
    Context->Window[1] = b2;
    Context->Window[2] = b1;
    Context->Window[3] = b0;
}

static int __cdecl PvpLsHashCompareAccumulator(
    _In_ const void* Left,
    _In_ const void* Right
    )
{
    ULONG64 left = *(CONST ULONG64*)Left;
    ULONG64 right = *(CONST ULONG64*)Right;

    if (left != right)
        return left < right ? -1 : 1;

    return 0;
}

/**
 * Sorts the accumulators and returns the index of the first non-zero entry.
 *
 * \param Context The hash context.
 * \param Sorted Receives the accumulators in ascending order.
 * \return The index of the first non-zero accumulator, or PV_LSHASH_BUCKETS when all are zero.
 */
ULONG PvpLsHashSortAccumulators(
    _In_ PPV_LSHASH_CONTEXT Context,
    _Out_writes_(PV_LSHASH_BUCKETS) PULONG64 Sorted
    )
{
    ULONG index = 0;

    memcpy(Sorted, Context->Accumulators, sizeof(Context->Accumulators));
    qsort(Sorted, PV_LSHASH_BUCKETS, sizeof(ULONG64), PvpLsHashCompareAccumulator);

    while (index < PV_LSHASH_BUCKETS && Sorted[index] == 0)
        index++;

    return index;
}

VOID PvpLsHashFinalShort(
    _In_ PPV_LSHASH_CONTEXT Context,
    _Out_writes_bytes_(PV_LSHASH_SHORT_LENGTH) PUCHAR Hash
    )
{
    ULONG64 sorted[PV_LSHASH_BUCKETS];
    ULONG64 threshold = 0;
    ULONG index;

    memset(Hash, 0, PV_LSHASH_SHORT_LENGTH);
    index = PvpLsHashSortAccumulators(Context, sorted);

    if (index < PV_LSHASH_BUCKETS)
        threshold = sorted[index + (PV_LSHASH_BUCKETS - 1 - index) / 2];

    for (ULONG i = 0; i < PV_LSHASH_BUCKETS; i++)
    {
        if (Context->Accumulators[i] > threshold)
            Hash[i >> 3] |= (UCHAR)(1 << (i & 7));
    }
}

VOID PvpLsHashFinalLong(
    _In_ PPV_LSHASH_CONTEXT Context,
    _Out_writes_bytes_(PV_LSHASH_LONG_LENGTH) PUCHAR Hash
    )
{
    ULONG64 sorted[PV_LSHASH_BUCKETS];
    ULONG64 lower = 0;
    ULONG64 upper = 0;
    ULONG index;

    memset(Hash, 0, PV_LSHASH_LONG_LENGTH);
    index = PvpLsHashSortAccumulators(Context, sorted);

    if (index < PV_LSHASH_BUCKETS)
    {
        ULONG span = PV_LSHASH_BUCKETS - 1 - index;

        lower = sorted[index + span / 3];
        upper = sorted[index + 2 * span / 3];
    }

    for (ULONG i = 0; i < PV_LSHASH_BUCKETS; i++)
    {
        ULONG64 value = Context->Accumulators[i];
        UCHAR code;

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
 * PV_LSHASH_MAXIMUM_LENGTH are truncated, matching the engine.
 * \param ShortHashString A variable which receives the 32-byte digest as a hexadecimal string.
 * \param LongHashString A variable which receives the 64-byte digest as a hexadecimal string.
 */
VOID PvGetLsHashBufferHash(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length,
    _Out_ PPH_STRING* ShortHashString,
    _Out_ PPH_STRING* LongHashString
    )
{
    PPV_LSHASH_CONTEXT context;
    UCHAR shortHash[PV_LSHASH_SHORT_LENGTH];
    UCHAR longHash[PV_LSHASH_LONG_LENGTH];

    if (Length > PV_LSHASH_MAXIMUM_LENGTH)
        Length = PV_LSHASH_MAXIMUM_LENGTH;

    context = PhAllocate(sizeof(PV_LSHASH_CONTEXT));
    PvpLsHashInitialize(context);
    PvpLsHashUpdate(context, Buffer, Length);
    PvpLsHashFinalShort(context, shortHash);
    PvpLsHashFinalLong(context, longHash);
    PhFree(context);

    *ShortHashString = PhBufferToHexString(shortHash, sizeof(shortHash));
    *LongHashString = PhBufferToHexString(longHash, sizeof(longHash));
}

PPV_HASH_CONTEXT PvCreateHashHandle(
    _In_ PCWSTR AlgorithmId
    )
{
    PPV_HASH_CONTEXT hashContext;

    hashContext = PhAllocate(sizeof(PV_HASH_CONTEXT));
    memset(hashContext, 0, sizeof(PV_HASH_CONTEXT));

#ifndef PH_NATIVE_CRYPT
    {
        PH_SYMCRYPT_HASH_ALGORITHM hashAlgorithm;

        if (!NT_SUCCESS(PhSymCryptHashAlgorithmIdToAlgorithm(
            AlgorithmId,
            &hashAlgorithm,
            &hashContext->HashSize
            )))
        {
            PhFree(hashContext);
            return NULL;
        }

        if (!NT_SUCCESS(PhSymCryptHashInit(hashAlgorithm, &hashContext->SymCryptContext)))
        {
            PhFree(hashContext);
            return NULL;
        }

        hashContext->Hash = PhAllocate(hashContext->HashSize);
        return hashContext;
    }
#else
    {
    ULONG querySize;

    if (!NT_SUCCESS(BCryptOpenAlgorithmProvider(
        &hashContext->HashAlgHandle,
        AlgorithmId,
        NULL,
        0
        )))
    {
        goto CleanupExit;
    }

    if (!NT_SUCCESS(BCryptGetProperty(
        hashContext->HashAlgHandle,
        BCRYPT_OBJECT_LENGTH,
        (PUCHAR)&hashContext->HashObjectSize,
        sizeof(ULONG),
        &querySize,
        0
        )))
    {
        goto CleanupExit;
    }

    if (!NT_SUCCESS(BCryptGetProperty(
        hashContext->HashAlgHandle,
        BCRYPT_HASH_LENGTH,
        (PUCHAR)&hashContext->HashSize,
        sizeof(ULONG),
        &querySize,
        0
        )))
    {
        goto CleanupExit;
    }

    if (!(hashContext->HashObject = PhAllocate(hashContext->HashObjectSize)))
    {
        goto CleanupExit;
    }

    if (!(hashContext->Hash = PhAllocate(hashContext->HashSize)))
    {
        goto CleanupExit;
    }

    if (!NT_SUCCESS(BCryptCreateHash(
        hashContext->HashAlgHandle,
        &hashContext->HashHandle,
        hashContext->HashObject,
        hashContext->HashObjectSize,
        NULL,
        0,
        0
        )))
    {
        goto CleanupExit;
    }

    return hashContext;

CleanupExit:

    if (hashContext->HashObject)
        PhFree(hashContext->HashObject);
    if (hashContext->Hash)
        PhFree(hashContext->Hash);
    if (hashContext)
        PhFree(hashContext);

    return NULL;
    }
#endif
}

VOID PvDestroyHashHandle(
    _In_ PPV_HASH_CONTEXT Context
    )
{
#ifdef PH_NATIVE_CRYPT
    if (Context->HashHandle)
        BCryptDestroyHash(Context->HashHandle);

    if (Context->HashAlgHandle)
        BCryptCloseAlgorithmProvider(Context->HashAlgHandle, 0);

    if (Context->KeyHandle)
        BCryptDestroyKey(Context->KeyHandle);

    if (Context->HashObject)
        PhFree(Context->HashObject);
#else
    if (Context->SymCryptContext.Algorithm)
    {
        PhSymCryptDestroyHash(&Context->SymCryptContext, Context->HashSize);
    }
#endif

    if (Context->Hash)
        PhFree(Context->Hash);

    PhFree(Context);
}

PPH_STRING PvGetFinalHash(
    _In_ PPV_HASH_CONTEXT HashContext
    )
{
#ifdef PH_NATIVE_CRYPT
    if (NT_SUCCESS(BCryptFinishHash(
        HashContext->HashHandle,
        HashContext->Hash,
        HashContext->HashSize,
        0
        )))
    {
        return PhBufferToHexString(HashContext->Hash, HashContext->HashSize);
    }

    return NULL;
#else
    if (NT_SUCCESS(PhSymCryptHashFinal(
        &HashContext->SymCryptContext,
        HashContext->Hash,
        HashContext->HashSize
        )))
    {
        return PhBufferToHexString(HashContext->Hash, HashContext->HashSize);
    }

    return NULL;
#endif
}

NTSTATUS PvHashMappedImageData(
    _In_ PPV_HASH_CONTEXT HashContext,
    _In_ PVOID Buffer,
    _In_ ULONG64 BufferLength
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;

#ifdef PH_NATIVE_CRYPT
    if (BufferLength >= ULONG_MAX)
    {
        PBYTE address;
        ULONG64 numberOfBytes;
        ULONG blockSize;

        // Chunk the data into smaller blocks when the buffer length
        // overflows the maximum length of the BCryptHashData function.

        address = (PBYTE)Buffer;
        numberOfBytes = BufferLength;
        blockSize = PAGE_SIZE * 64;

        while (numberOfBytes != 0)
        {
            if (blockSize > numberOfBytes)
                blockSize = (ULONG)numberOfBytes;

            status = BCryptHashData(HashContext->HashHandle, address, blockSize, 0);

            if (!NT_SUCCESS(status))
                break;

            address += blockSize;
            numberOfBytes -= blockSize;
        }
    }
    else
    {
        status = BCryptHashData(HashContext->HashHandle, Buffer, (ULONG)BufferLength, 0);
    }
#else
    status = PhSymCryptHashData(
        &HashContext->SymCryptContext,
        Buffer,
        (SIZE_T)BufferLength
        );
#endif

    return status;
}

// rev from "signtool verify /ph /v C:\\Windows\\explorer.exe" (dmex)
PPH_LIST PvEnumSpcAuthenticodePageHashes(
    VOID
    )
{
    PPH_LIST pageHashList = NULL;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    HCRYPTMSG cryptMessageHandle = NULL;
    PVOID cryptInnerContentBuffer = NULL;
    ULONG cryptInnerContentLength = 0;
    PSPC_INDIRECT_DATA_CONTENT spcIndirectDataContentBuffer = NULL;
    ULONG spcIndirectDataContentLength = 0;
    PSPC_PE_IMAGE_DATA spcPeImageDataBuffer = NULL;
    ULONG spcPeImageDataLength = 0;

    if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &dataDirectory)))
    {
        LPWIN_CERTIFICATE certificateDirectory = PTR_ADD_OFFSET(PvMappedImage.ViewBase, dataDirectory->VirtualAddress);
        CERT_BLOB certificateBlob = { certificateDirectory->dwLength, certificateDirectory->bCertificate };

        if (certificateDirectory->wCertificateType == WIN_CERT_TYPE_PKCS_SIGNED_DATA)
        {
            CryptQueryObject(
                CERT_QUERY_OBJECT_BLOB,
                &certificateBlob,
                CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED,
                CERT_QUERY_FORMAT_FLAG_BINARY,
                0,
                NULL,
                NULL,
                NULL,
                NULL,
                &cryptMessageHandle,
                NULL
                );
        }
    }

    if (!cryptMessageHandle)
    {
        CryptQueryObject(
            CERT_QUERY_OBJECT_FILE,
            PhGetString(PvFileName),
            CERT_QUERY_CONTENT_FLAG_PKCS7_SIGNED_EMBED,
            CERT_QUERY_FORMAT_FLAG_BINARY,
            0,
            NULL,
            NULL,
            NULL,
            NULL,
            &cryptMessageHandle,
            NULL
            );
    }

    if (!cryptMessageHandle)
        goto CleanupExit;

    if (!CryptMsgGetParam(
        cryptMessageHandle,
        CMSG_CONTENT_PARAM,
        0,
        NULL,
        &cryptInnerContentLength
        ))
    {
        goto CleanupExit;
    }

    cryptInnerContentBuffer = PhAllocateZero(cryptInnerContentLength);

    if (!CryptMsgGetParam(
        cryptMessageHandle,
        CMSG_CONTENT_PARAM,
        0,
        cryptInnerContentBuffer,
        &cryptInnerContentLength
        ))
    {
        goto CleanupExit;
    }

    if (!CryptDecodeObjectEx(
        X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
        SPC_INDIRECT_DATA_CONTENT_STRUCT,
        cryptInnerContentBuffer,
        cryptInnerContentLength,
        CRYPT_DECODE_NOCOPY_FLAG,
        NULL,
        &spcIndirectDataContentBuffer,
        &spcIndirectDataContentLength
        ))
    {
        goto CleanupExit;
    }

    if (!PhEqualBytesZ(spcIndirectDataContentBuffer->Data.pszObjId, SPC_PE_IMAGE_DATA_OBJID, FALSE))
        goto CleanupExit;

    if (!CryptDecodeObjectEx(
        X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
        SPC_PE_IMAGE_DATA_STRUCT,
        spcIndirectDataContentBuffer->Data.Value.pbData,
        spcIndirectDataContentBuffer->Data.Value.cbData,
        CRYPT_DECODE_NOCOPY_FLAG,
        NULL,
        &spcPeImageDataBuffer,
        &spcPeImageDataLength
        ))
    {
        goto CleanupExit;
    }

    if (
        spcPeImageDataBuffer->pFile->dwLinkChoice == SPC_MONIKER_LINK_CHOICE &&
        RtlEqualMemory(spcPeImageDataBuffer->pFile->Moniker.ClassId, (SPC_UUID)SpcSerializedObjectAttributesClassId, sizeof((SPC_UUID)SpcSerializedObjectAttributesClassId))
        )
    {
        ULONG spcSerializedObjectAttributesLength = 0;
        PCRYPT_ATTRIBUTES spcSerializedObjectAttributesBuffer = NULL;

        pageHashList = PhCreateList(100);

        if (CryptDecodeObjectEx(
            X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
            PKCS_ATTRIBUTES,
            spcPeImageDataBuffer->pFile->Moniker.SerializedData.pbData,
            spcPeImageDataBuffer->pFile->Moniker.SerializedData.cbData,
            CRYPT_DECODE_NOCOPY_FLAG,
            NULL,
            &spcSerializedObjectAttributesBuffer,
            &spcSerializedObjectAttributesLength
            ))
        {
            for (ULONG i = 0; i < spcSerializedObjectAttributesBuffer->cAttr; i++)
            {
                CRYPT_ATTRIBUTE spcSerializedObjectBuffer = spcSerializedObjectAttributesBuffer->rgAttr[i];
                PCRYPT_DATA_BLOB spcImagePageHashesBuffer = NULL;
                ULONG spcImagePageHashesLength = 0;

                // for (ULONG j = 0; j < spcSerializedObjectBuffer.cValue; j++)

                if (!CryptDecodeObjectEx(
                    X509_ASN_ENCODING | PKCS_7_ASN_ENCODING,
                    X509_OCTET_STRING,
                    spcSerializedObjectBuffer.rgValue->pbData,
                    spcSerializedObjectBuffer.rgValue->cbData,
                    CRYPT_DECODE_NOCOPY_FLAG,
                    NULL,
                    &spcImagePageHashesBuffer,
                    &spcImagePageHashesLength
                    ))
                {
                    continue;
                }

                if (PhEqualBytesZ(spcSerializedObjectBuffer.pszObjId, SPC_PE_IMAGE_PAGE_HASHES_V1_OBJID, FALSE))
                {
                    ULONG count = spcImagePageHashesBuffer->cbData / sizeof(SPC_PE_IMAGE_PAGE_HASHES_V1);

                    for (ULONG k = 0; k < count; k++)
                    {
                        PSPC_PE_IMAGE_PAGE_HASHES_V1 entry = PTR_ADD_OFFSET(spcImagePageHashesBuffer->pbData, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V1) * k);
                        PSPC_PE_IMAGE_PAGE_HASHES_V2 thunk;

                        thunk = PhAllocateZero(sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2));
                        thunk->PageOffset = entry->PageOffset;
                        memcpy_s(thunk->PageHash, sizeof(thunk->PageHash), entry->PageHash, sizeof(entry->PageHash));
                        PhAddItemList(pageHashList, thunk);
                    }
                }
                else if (PhEqualBytesZ(spcSerializedObjectBuffer.pszObjId, SPC_PE_IMAGE_PAGE_HASHES_V2_OBJID, FALSE))
                {
                    ULONG count = spcImagePageHashesBuffer->cbData / sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2);

                    for (ULONG k = 0; k < count; k++)
                    {
                        PSPC_PE_IMAGE_PAGE_HASHES_V2 entry = PTR_ADD_OFFSET(spcImagePageHashesBuffer->pbData, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2) * k);

                        PhAddItemList(pageHashList, PhAllocateCopy(entry, sizeof(SPC_PE_IMAGE_PAGE_HASHES_V2)));
                    }
                }

                LocalFree(spcImagePageHashesBuffer);
            }

            LocalFree(spcSerializedObjectAttributesBuffer);
        }
    }

CleanupExit:
    if (spcPeImageDataBuffer)
    {
        LocalFree(spcPeImageDataBuffer);
    }

    if (spcIndirectDataContentBuffer)
    {
        LocalFree(spcIndirectDataContentBuffer);
    }

    if (cryptInnerContentBuffer)
    {
        PhFree(cryptInnerContentBuffer);
    }

    if (cryptMessageHandle)
    {
        CryptMsgClose(cryptMessageHandle);
    }

    return pageHashList;
}

VOID PvGetFileHashes(
    _In_ HANDLE FileHandle,
    _Out_ PPH_STRING* CrcHashString,
    _Out_ PPH_STRING* Crc32CHashString,
    _Out_ PPH_STRING* Md5HashString,
    _Out_ PPH_STRING* Sha1HashString,
    _Out_ PPH_STRING* Sha2HashString,
    _Out_ PPH_STRING* Sha384HashString,
    _Out_ PPH_STRING* Sha512HashString,
    _Out_ PPH_STRING* AuthentihashSha1String,
    _Out_ PPH_STRING* AuthentihashSha256String
    )
{
    PPV_HASH_CONTEXT hashContextMd5 = NULL;
    PPV_HASH_CONTEXT hashContextSha1 = NULL;
    PPV_HASH_CONTEXT hashContextSha256 = NULL;
    PPV_HASH_CONTEXT hashContextSha384 = NULL;
    PPV_HASH_CONTEXT hashContextSha512 = NULL;
    ULONG crc32Hash = 0;
    ULONG crc32CHash = 0;
    ULONG returnLength;
    IO_STATUS_BLOCK isb;
    PBYTE buffer;
    BOOLEAN kphSuccess = FALSE;

    *AuthentihashSha1String = NULL;
    *AuthentihashSha256String = NULL;

    if (KsiLevel() == KphLevelMax)
    {
        KPH_HASH_INFORMATION hashInfo[7];

        hashInfo[0].Algorithm = KphHashAlgorithmMd5;
        hashInfo[1].Algorithm = KphHashAlgorithmSha1;
        hashInfo[2].Algorithm = KphHashAlgorithmSha256;
        hashInfo[3].Algorithm = KphHashAlgorithmSha384;
        hashInfo[4].Algorithm = KphHashAlgorithmSha512;
        hashInfo[5].Algorithm = KphHashAlgorithmSha1Authenticode;
        hashInfo[6].Algorithm = KphHashAlgorithmSha256Authenticode;

        if (NT_SUCCESS(KsiQueryHashInformationFile(FileHandle, hashInfo, sizeof(hashInfo))))
        {
            *Md5HashString = PhBufferToHexString(hashInfo[0].Hash, hashInfo[0].Length);
            *Sha1HashString = PhBufferToHexString(hashInfo[1].Hash, hashInfo[1].Length);
            *Sha2HashString = PhBufferToHexString(hashInfo[2].Hash, hashInfo[2].Length);
            *Sha384HashString = PhBufferToHexString(hashInfo[3].Hash, hashInfo[3].Length);
            *Sha512HashString = PhBufferToHexString(hashInfo[4].Hash, hashInfo[4].Length);
            *AuthentihashSha1String = PhBufferToHexString(hashInfo[5].Hash, hashInfo[5].Length);
            *AuthentihashSha256String = PhBufferToHexString(hashInfo[6].Hash, hashInfo[6].Length);
            kphSuccess = TRUE;
        }
    }

    buffer = PhAllocate(PAGE_SIZE * 2);
    if (!kphSuccess)
    {
        hashContextMd5 = PvCreateHashHandle(BCRYPT_MD5_ALGORITHM);
        hashContextSha1 = PvCreateHashHandle(BCRYPT_SHA1_ALGORITHM);
        hashContextSha256 = PvCreateHashHandle(BCRYPT_SHA256_ALGORITHM);
        hashContextSha384 = PvCreateHashHandle(BCRYPT_SHA384_ALGORITHM);
        hashContextSha512 = PvCreateHashHandle(BCRYPT_SHA512_ALGORITHM);
    }

    while (NT_SUCCESS(NtReadFile(
        FileHandle,
        NULL,
        NULL,
        NULL,
        &isb,
        buffer,
        PAGE_SIZE * 2,
        NULL,
        NULL
        )))
    {
        returnLength = (ULONG)isb.Information;

        if (returnLength == 0)
            break;

        crc32Hash = PhCrc32(crc32Hash, buffer, returnLength);
        crc32CHash = PhCrc32C(crc32CHash, buffer, returnLength);
        if (!kphSuccess)
        {
            PvHashMappedImageData(hashContextMd5, buffer, returnLength);
            PvHashMappedImageData(hashContextSha1, buffer, returnLength);
            PvHashMappedImageData(hashContextSha256, buffer, returnLength);
            PvHashMappedImageData(hashContextSha384, buffer, returnLength);
            PvHashMappedImageData(hashContextSha512, buffer, returnLength);
        }
    }

    crc32Hash = _byteswap_ulong(crc32Hash);
    crc32CHash = _byteswap_ulong(crc32CHash);
    *CrcHashString = PhBufferToHexString((PUCHAR)&crc32Hash, sizeof(ULONG));
    *Crc32CHashString = PhBufferToHexString((PUCHAR)&crc32CHash, sizeof(ULONG));
    if (!kphSuccess)
    {
        *Md5HashString = PvGetFinalHash(hashContextMd5);
        *Sha1HashString = PvGetFinalHash(hashContextSha1);
        *Sha2HashString = PvGetFinalHash(hashContextSha256);
        *Sha384HashString = PvGetFinalHash(hashContextSha384);
        *Sha512HashString = PvGetFinalHash(hashContextSha512);

        PvDestroyHashHandle(hashContextSha512);
        PvDestroyHashHandle(hashContextSha384);
        PvDestroyHashHandle(hashContextSha256);
        PvDestroyHashHandle(hashContextSha1);
        PvDestroyHashHandle(hashContextMd5);
    }

    PhFree(buffer);
}

NTSTATUS PvGetMappedImageMicrosoftImpHash(
    _In_ HANDLE FileHandle,
    _Out_ PPH_STRING* HashResult
    )
{
    NTSTATUS status;
    UCHAR importTableMd5Hash[16];

    status = RtlComputeImportTableHash(
        FileHandle,
        importTableMd5Hash,
        RTL_IMPORT_TABLE_HASH_REVISION
        );

    if (NT_SUCCESS(status))
    {
        *HashResult = PhBufferToHexString(importTableMd5Hash, sizeof(importTableMd5Hash));
        return STATUS_SUCCESS;
    }

    return status;
}

//PPH_STRING PvGetMappedImageAuthentihash(
//    _In_ PCWSTR AlgorithmId
//    )
//{
//    PIMAGE_DOS_HEADER imageDosHeader = (PIMAGE_DOS_HEADER)PvMappedImage.ViewBase;
//    PPH_STRING hashString = NULL;
//    ULONG imageChecksumOffset;
//    ULONG imageSecurityOffset;
//    PIMAGE_DATA_DIRECTORY dataDirectory;
//    PPV_HASH_CONTEXT hashContext;
//
//    if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//    }
//    else if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//    }
//    else
//    {
//        return NULL;
//    }
//
//    if (!(hashContext = PvCreateHashHandle(AlgorithmId)))
//        return NULL;
//
//    {
//        ULONG64 offset = 0;
//        ULONG64 length = imageChecksumOffset - offset;
//
//        if (!NT_SUCCESS(PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), length)))
//            return NULL;
//    }
//
//    {
//        ULONG64 offset = imageChecksumOffset + RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);
//        ULONG64 length = imageSecurityOffset - offset;
//
//        if (!NT_SUCCESS(PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), length)))
//            return NULL;
//    }
//
//    if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &dataDirectory)))
//    {
//        {
//            ULONG64 offset = imageSecurityOffset + sizeof(IMAGE_DATA_DIRECTORY);
//            ULONG64 length = dataDirectory->VirtualAddress - offset;
//
//            if (!NT_SUCCESS(PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), length)))
//                return NULL;
//        }
//
//        {
//            ULONG64 offset = dataDirectory->VirtualAddress + dataDirectory->Size;
//            ULONG64 length = PvMappedImage.Size - offset;
//
//            if (!NT_SUCCESS(PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), length)))
//                return NULL;
//        }
//    }
//    else
//    {
//        ULONG64 offset = imageSecurityOffset + sizeof(IMAGE_DATA_DIRECTORY);
//        ULONG64 length = PvMappedImage.Size - offset;
//
//        if (!NT_SUCCESS(PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), length)))
//            return NULL;
//    }
//
//    hashString = PvGetFinalHash(hashContext);
//    PvDestroyHashHandle(hashContext);
//
//    return hashString;
//}
//
//PPH_STRING PvGetMappedImageAuthentihashLegacy(
//    _In_ PCWSTR AlgorithmId
//)
//{
//    PIMAGE_DOS_HEADER imageDosHeader = (PIMAGE_DOS_HEADER)PvMappedImage.ViewBase;
//    PPH_STRING hashString = NULL;
//    ULONG64 offset = 0;
//    ULONG imageChecksumOffset;
//    ULONG imageSecurityOffset;
//    ULONG directoryAddress = 0;
//    ULONG directorySize= 0;
//    PIMAGE_DATA_DIRECTORY dataDirectory;
//    PPV_HASH_CONTEXT hashContext;
//
//    if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//    }
//    else if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//    }
//    else
//    {
//        return NULL;
//    }
//
//    if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &dataDirectory)))
//    {
//        directoryAddress = dataDirectory->VirtualAddress;
//        directorySize = dataDirectory->Size;
//    }
//
//    if (!(hashContext = PvCreateHashHandle(AlgorithmId)))
//        return NULL;
//
//    while (offset < imageChecksumOffset)
//    {
//        PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), sizeof(BYTE));
//        offset++;
//    }
//
//    offset += RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);
//
//    while (offset < imageSecurityOffset)
//    {
//        PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), sizeof(BYTE));
//        offset++;
//    }
//
//    offset += sizeof(IMAGE_DATA_DIRECTORY);
//
//    while (offset < directoryAddress)
//    {
//        PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), sizeof(BYTE));
//        offset++;
//    }
//
//    offset += directorySize;
//
//    while (offset < PvMappedImage.Size)
//    {
//        PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), sizeof(BYTE));
//        offset++;
//    }
//
//    hashString = PvGetFinalHash(hashContext);
//    PvDestroyHashHandle(hashContext);
//
//    return hashString;
//}
//
//PPH_STRING PvGetMappedImageWdacPageHash(
//    _In_ PCWSTR AlgorithmId
//    )
//{
//    PIMAGE_DOS_HEADER imageDosHeader = (PIMAGE_DOS_HEADER)PvMappedImage.ViewBase;
//    PPH_STRING hashString = NULL;
//    ULONG offset = 0;
//    ULONG imageChecksumOffset;
//    ULONG imageSecurityOffset;
//    ULONG imageSizeOfHeaders;
//    PPV_HASH_CONTEXT hashContext;
//
//    if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//        imageSizeOfHeaders = ((PIMAGE_OPTIONAL_HEADER32)&PvMappedImage.NtHeaders32->OptionalHeader)->SizeOfHeaders;
//    }
//    else if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
//    {
//        imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
//        imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
//        imageSizeOfHeaders = ((PIMAGE_OPTIONAL_HEADER64)&PvMappedImage.NtHeaders->OptionalHeader)->SizeOfHeaders;
//    }
//    else
//    {
//        return NULL;
//    }
//
//    if (!(hashContext = PvCreateHashHandle(AlgorithmId)))
//        return NULL;
//
//    while (offset < PAGE_SIZE)
//    {
//        if (offset == imageChecksumOffset)
//            offset += RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);
//        if (offset == imageSecurityOffset)
//            offset += sizeof(IMAGE_DATA_DIRECTORY);
//        if (offset >= imageSizeOfHeaders)
//            break;
//
//        PvHashMappedImageData(hashContext, PTR_ADD_OFFSET(PvMappedImage.ViewBase, offset), sizeof(BYTE));
//        offset++;
//    }
//
//    if (offset < PAGE_SIZE)
//    {
//        ULONG paddingLength;
//        PVOID paddingBuffer;
//
//        paddingLength = PAGE_SIZE - offset;
//        paddingBuffer = PhAllocateZero(paddingLength);
//
//        PvHashMappedImageData(hashContext, paddingBuffer, paddingLength);
//        PhFree(paddingBuffer);
//    }
//
//    hashString = PvGetFinalHash(hashContext);
//    PvDestroyHashHandle(hashContext);
//
//    return hashString;
//}

PPH_HASHTABLE PvGenerateOrdinalHashtableStringRef(
    _In_ PPH_STRINGREF FileName
    )
{
    PPH_HASHTABLE ordinalHashtable = NULL;
    PH_MAPPED_IMAGE mappedImage;
    PH_MAPPED_IMAGE_EXPORTS exports;
    PH_MAPPED_IMAGE_EXPORT_ENTRY exportEntry;
    PH_MAPPED_IMAGE_EXPORT_FUNCTION exportFunction;

    if (NT_SUCCESS(PhLoadMappedImageEx(FileName, NULL, &mappedImage)))
    {
        if (NT_SUCCESS(PhGetMappedImageExports(&exports, &mappedImage)))
        {
            ordinalHashtable = PhCreateSimpleHashtable(exports.ExportDirectory->NumberOfNames);

            for (ULONG i = 0; i < exports.NumberOfEntries; i++)
            {
                if (
                    NT_SUCCESS(PhGetMappedImageExportEntry(&exports, i, &exportEntry)) &&
                    NT_SUCCESS(PhGetMappedImageExportFunction(&exports, NULL, exportEntry.Ordinal, &exportFunction))
                    )
                {
                    if (exportEntry.Name)
                    {
                        PhAddItemSimpleHashtable(
                            ordinalHashtable,
                            UlongToPtr(exportEntry.Ordinal),
                            PhZeroExtendToUtf16(exportEntry.Name)
                            );
                    }
                }
            }
            PhDeleteMappedImageExports(&exports);
        }

        PhUnloadMappedImage(&mappedImage);
    }

    return ordinalHashtable;
}

FORCEINLINE
PPH_HASHTABLE
NTAPI
PvGenerateOrdinalHashtable(
    _In_ PWSTR FileName
    )
{
    PH_STRINGREF fileName;

    PhInitializeStringRef(&fileName, FileName);

    return PvGenerateOrdinalHashtableStringRef(&fileName);
}

typedef struct _PV_IMPHASH_ORDINAL_CACHE
{
    PPH_HASHTABLE Oleaut32Hashtable;
    PPH_HASHTABLE Ws232Hashtable;
    PPH_HASHTABLE WinsockHashtable;
} PV_IMPHASH_ORDINAL_CACHE, *PPV_IMPHASH_ORDINAL_CACHE;

PPV_IMPHASH_ORDINAL_CACHE PvImpHashCreateOrdinalCache(
    VOID
    )
{
    PPV_IMPHASH_ORDINAL_CACHE ordinalCache;

    ordinalCache = PhAllocateZero(sizeof(PV_IMPHASH_ORDINAL_CACHE));
    ordinalCache->Oleaut32Hashtable = PvGenerateOrdinalHashtable(L"\\SystemRoot\\System32\\oleaut32.dll");
    ordinalCache->Ws232Hashtable = PvGenerateOrdinalHashtable(L"\\SystemRoot\\System32\\ws2_32.dll");
    ordinalCache->WinsockHashtable = PvGenerateOrdinalHashtable(L"\\SystemRoot\\System32\\wsock32.dll");

    return ordinalCache;
}

VOID PvImpHashDestroyHashTable(
    _In_ PPH_HASHTABLE Hashtable
    )
{
    PPH_KEY_VALUE_PAIR entry;
    ULONG enumerationKey;

    enumerationKey = 0;

    while (PhEnumHashtable(Hashtable, &entry, &enumerationKey))
    {
        if ((*entry).Value)
        {
            PhDereferenceObject((*entry).Value);
        }
    }

    PhDereferenceObject(Hashtable);
}

VOID PvImpHashDestroyOrdinalCache(
    _In_ PPV_IMPHASH_ORDINAL_CACHE OrdinalCache
    )
{
    if (OrdinalCache->Oleaut32Hashtable)
        PvImpHashDestroyHashTable(OrdinalCache->Oleaut32Hashtable);
    if (OrdinalCache->Ws232Hashtable)
        PvImpHashDestroyHashTable(OrdinalCache->Ws232Hashtable);
    if (OrdinalCache->WinsockHashtable)
        PvImpHashDestroyHashTable(OrdinalCache->WinsockHashtable);
}

PPH_STRING PvImpHashQueryOrdinalName(
    _In_ PPV_IMPHASH_ORDINAL_CACHE OrdinalCache,
    _In_ PPH_STRING FileName,
    _In_ USHORT Ordinal
    )
{
    PPH_STRING exportName;

    // ImpHash will only lookup the ordinal names for imports from these 3 DLLs.
    // Online implementations and other tools hard-code every string... (dmex)

    if (PhStartsWithString2(FileName, L"oleaut32.dll", TRUE) && OrdinalCache->Oleaut32Hashtable)
    {
        if (exportName = PhFindItemSimpleHashtable2(OrdinalCache->Oleaut32Hashtable, UlongToPtr(Ordinal)))
            return PhReferenceObject(exportName);
    }

    if (PhStartsWithString2(FileName, L"ws2_32.dll", TRUE) && OrdinalCache->Ws232Hashtable)
    {
        if (exportName = PhFindItemSimpleHashtable2(OrdinalCache->Ws232Hashtable, UlongToPtr(Ordinal)))
            return PhReferenceObject(exportName);
    }

    if (PhStartsWithString2(FileName, L"wsock32.dll", TRUE) && OrdinalCache->WinsockHashtable)
    {
        if (exportName = PhFindItemSimpleHashtable2(OrdinalCache->WinsockHashtable, UlongToPtr(Ordinal)))
            return PhReferenceObject(exportName);
    }

    //PH_MAPPED_IMAGE mappedImage;
    //PPH_STRING filePath;
    //PPH_STRING exportName = NULL;
    //
    //if (!(filePath = PhSearchFilePath(PhGetString(FileName), L".dll")))
    //{
    //    PhSetReference(&filePath, FileName);
    //}
    //
    //if (NT_SUCCESS(PhLoadMappedImage(PhGetString(filePath), NULL, &mappedImage)))
    //{
    //    PH_MAPPED_IMAGE_EXPORTS exports;
    //    PH_MAPPED_IMAGE_EXPORT_ENTRY exportEntry;
    //    PH_MAPPED_IMAGE_EXPORT_FUNCTION exportFunction;
    //    ULONG i;
    //
    //    if (NT_SUCCESS(PhGetMappedImageExports(&exports, &mappedImage)))
    //    {
    //        for (i = 0; i < exports.NumberOfEntries; i++)
    //        {
    //            if (
    //                NT_SUCCESS(PhGetMappedImageExportEntry(&exports, i, &exportEntry)) &&
    //                NT_SUCCESS(PhGetMappedImageExportFunction(&exports, NULL, exportEntry.Ordinal, &exportFunction))
    //                )
    //            {
    //                if (exportEntry.Ordinal == Ordinal && exportEntry.Name)
    //                {
    //                    exportName = PhZeroExtendToUtf16(exportEntry.Name);
    //                    break;
    //                }
    //            }
    //        }
    //    }
    //
    //    PhUnloadMappedImage(&mappedImage);
    //}
    //
    //PhDereferenceObject(filePath);

    return NULL;
}

BOOLEAN PvGetMappedImageImphash(
    _Out_opt_ PPH_STRING *ImpHash,
    _Out_opt_ PPH_STRING *ImpHashFuzzy
    )
{
    static PH_STRINGREF separator = PH_STRINGREF_INIT(L".");
    PPH_STRING hashString = NULL;
    PPH_STRING hashFuzzyString = NULL;
    PH_STRING_BUILDER stringBuilder;
    PH_MAPPED_IMAGE_IMPORTS imports;
    PPV_IMPHASH_ORDINAL_CACHE ordinals;

    PhInitializeStringBuilder(&stringBuilder, 0x100);
    ordinals = PvImpHashCreateOrdinalCache();

    if (NT_SUCCESS(PhGetMappedImageImports(&imports, &PvMappedImage)))
    {
        PH_MAPPED_IMAGE_IMPORT_DLL importDll;
        PH_MAPPED_IMAGE_IMPORT_ENTRY importEntry;

        for (ULONG i = 0; i < imports.NumberOfDlls; i++)
        {
            if (NT_SUCCESS(PhGetMappedImageImportDll(&imports, i, &importDll)))
            {
                for (ULONG ii = 0; ii < importDll.NumberOfEntries; ii++)
                {
                    if (NT_SUCCESS(PhGetMappedImageImportEntry(&importDll, ii, &importEntry)))
                    {
                        ULONG_PTR indexOfExtension = SIZE_MAX;
                        PPH_STRING importDllString;
                        PPH_STRING importDllName;
                        PPH_STRING importFuncName;
                        PPH_STRING importImphashName;

                        importDllString = PhZeroExtendToUtf16(importDll.Name);

                        if (
                            PhEndsWithString2(importDllString, L".dll", TRUE) ||
                            PhEndsWithString2(importDllString, L".sys", TRUE) ||
                            PhEndsWithString2(importDllString, L".ocx", TRUE)
                            )
                        {
                            indexOfExtension = PhFindLastCharInString(importDllString, 0, L'.');
                        }

                        if (indexOfExtension != SIZE_MAX)
                            importDllName = PhSubstring(importDllString, 0, indexOfExtension);
                        else
                            importDllName = PhReferenceObject(importDllString);

                        if (importEntry.Name)
                            importFuncName = PhZeroExtendToUtf16(importEntry.Name);
                        else
                        {
                            PPH_STRING ordinalImportFuncName;

                            if (ordinalImportFuncName = PvImpHashQueryOrdinalName(ordinals, importDllString, importEntry.Ordinal))
                                importFuncName = ordinalImportFuncName;
                            else
                                importFuncName = PhFormatString(L"ord%u", importEntry.Ordinal);
                        }

                        importImphashName = PhConcatStringRef3(
                            &importDllName->sr,
                            &separator,
                            &importFuncName->sr);
                        PhLowerStringRef(&importImphashName->sr);

                        // "%s,"
                        PhAppendStringBuilder(&stringBuilder, &importImphashName->sr);
                        PhAppendStringBuilder2(&stringBuilder,L",");

                        PhDereferenceObject(importDllString);
                        PhDereferenceObject(importDllName);
                        PhDereferenceObject(importFuncName);
                        PhDereferenceObject(importImphashName);
                    }
                }
            }
        }
    }

    // Ignore the delay imports just like everyone else...

    if (PhEndsWithString2(stringBuilder.String, L",", FALSE))
        PhRemoveEndStringBuilder(&stringBuilder, 1);

    if (!PhIsNullOrEmptyString(stringBuilder.String))
    {
        PPH_STRING importStringFinal;
        PPH_BYTES importStringUtf8;
        char* importStringFuzzy;

        importStringFinal = PhFinalStringBuilderString(&stringBuilder);
        importStringUtf8 = PhConvertUtf16ToUtf8Ex(importStringFinal->Buffer, importStringFinal->Length);

        hashString = PvHashBuffer(importStringUtf8->Buffer, (ULONG)importStringUtf8->Length);
        PhUpperStringRef(&hashString->sr);

        // Generate the "impfuzzy" hash:
        // https://blogs.jpcert.or.jp/en/2016/05/classifying-mal-a988.html
        // https://blogs.jpcert.or.jp/ja/2016/05/impfuzzy.html

        if (fuzzy_hash_buffer((PBYTE)importStringUtf8->Buffer, importStringUtf8->Length, &importStringFuzzy))
        {
            hashFuzzyString = PhConvertUtf8ToUtf16(importStringFuzzy);
            free(importStringFuzzy);
        }

        PhDereferenceObject(importStringUtf8);
    }

    PhDeleteStringBuilder(&stringBuilder);

    if (ImpHash)
        *ImpHash = hashString;
    else
        PhDereferenceObject(hashString);

    if (ImpHashFuzzy)
        *ImpHashFuzzy = hashFuzzyString;
    else
        PhDereferenceObject(hashFuzzyString);

    PvImpHashDestroyOrdinalCache(ordinals);

    return TRUE;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PvPeFileHashThread(
    _In_ PVOID Parameter
    )
{
    // N.B. The worker gets only the window handle, never the page context: hashing can run for
    // a long time and the context is freed as soon as the page is destroyed.
    HWND windowHandle = Parameter;
    HANDLE fileHandle;
    BOOLEAN checkImports = !!PhGetMappedImageDirectoryEntry(&PvMappedImage, IMAGE_DIRECTORY_ENTRY_IMPORT);
    PPH_LIST pagehashesList = NULL;
    PPH_STRING crc32HashString = NULL;
    PPH_STRING crc32CHashString = NULL;
    PPH_STRING md5HashString = NULL;
    PPH_STRING sha1HashString = NULL;
    PPH_STRING sha2HashString = NULL;
    PPH_STRING sha384HashString = NULL;
    PPH_STRING sha512HashString = NULL;
    PPH_STRING authentihashSha1String = NULL;
    PPH_STRING authentihashSha256String = NULL;
    PPH_STRING authentihashMsftSha1String = NULL;
    PPH_STRING authentihashMsftSha256String = NULL;
    PPH_STRING wdaghashSha1String = NULL;
    PPH_STRING wdaghashSha256String = NULL;
    PPH_STRING imphashString = NULL;
    PPH_STRING imphashFuzzyString = NULL;
    PPH_STRING impMsftHashString = NULL;
    PPH_STRING ssdeepHashString = NULL;
    PPH_STRING lsHashShortString = NULL;
    PPH_STRING lsHashLongString = NULL;
    char* tlshHashString = NULL;
    char* ssdeepHashStringUtf8 = NULL;

    // File hashes

    if (NT_SUCCESS(PhCreateFileWin32(
        &fileHandle,
        PhGetString(PvFileName),
        FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_SEQUENTIAL_ONLY
        )))
    {
        PvGetFileHashes(
            fileHandle,
            &crc32HashString,
            &crc32CHashString,
            &md5HashString,
            &sha1HashString,
            &sha2HashString,
            &sha384HashString,
            &sha512HashString,
            &authentihashSha1String,
            &authentihashSha256String
            );

        if (checkImports)
        {
            PhSetFilePosition(fileHandle, NULL);
            PvGetMappedImageMicrosoftImpHash(fileHandle, &impMsftHashString);
        }

        PhSetFilePosition(fileHandle, NULL);
        fuzzy_hash_file(fileHandle, &ssdeepHashStringUtf8);

        PhSetFilePosition(fileHandle, NULL);
        PvGetTlshFileHash(fileHandle, &tlshHashString);

        NtClose(fileHandle);
    }

    // Import hashes

    if (checkImports)
    {
        PvGetMappedImageImphash(&imphashString, &imphashFuzzyString);
    }

    // Fuzzy hashes

    if (!ssdeepHashStringUtf8)
    {
        fuzzy_hash_buffer(PvMappedImage.ViewBase, PvMappedImage.ViewSize, &ssdeepHashStringUtf8);
    }

    if (!tlshHashString)
    {
        PvGetTlshBufferHash(PvMappedImage.ViewBase, PvMappedImage.ViewSize, &tlshHashString);
    }

    PvGetLsHashBufferHash(PvMappedImage.ViewBase, PvMappedImage.ViewSize, &lsHashShortString, &lsHashLongString);

    // Authentihash (Authenticode)

    if (!authentihashSha1String)
    {
        PhGetMappedImageAuthenticodeHash(&PvMappedImage, Sha1HashAlgorithm, &authentihashSha1String);
    }

    if (!authentihashSha256String)
    {
        PhGetMappedImageAuthenticodeHash(&PvMappedImage, Sha256HashAlgorithm, &authentihashSha256String);
    }

    // Authentihash (Microsoft/padded)
    // Always computed in user mode: there is no padded KPH algorithm, and the
    // kernel/VirusTotal value above is unpadded. (dmex)

    PhGetMappedImageAuthenticodeHashEx(&PvMappedImage, Sha1HashAlgorithm, PH_GET_IMAGE_AUTHENTICODE_PADDED, &authentihashMsftSha1String);
    PhGetMappedImageAuthenticodeHashEx(&PvMappedImage, Sha256HashAlgorithm, PH_GET_IMAGE_AUTHENTICODE_PADDED, &authentihashMsftSha256String);

    // Page hash (WDAC)

    if (!wdaghashSha1String)
    {
        PhGetMappedImageWdacHash(&PvMappedImage, Sha1HashAlgorithm, &wdaghashSha1String);
    }

    if (!wdaghashSha256String)
    {
        PhGetMappedImageWdacHash(&PvMappedImage, Sha256HashAlgorithm, &wdaghashSha256String);
    }

    // Page hash (Authenticode)

    pagehashesList = PvEnumSpcAuthenticodePageHashes();

    // Update results...
    {
        PPV_PE_HASH_RESULTS results;

        results = PhAllocateZero(sizeof(PV_PE_HASH_RESULTS));
        results->ImageHasImports = checkImports;
        results->Crc32HashString = crc32HashString;
        results->Crc32CHashString = crc32CHashString;
        results->Md5HashString = md5HashString;
        results->Sha1HashString = sha1HashString;
        results->Sha2HashString = sha2HashString;
        results->Sha384HashString = sha384HashString;
        results->Sha512HashString = sha512HashString;
        results->AuthentihashSha1String = authentihashSha1String;
        results->AuthentihashSha256String = authentihashSha256String;
        results->AuthentihashMsftSha1String = authentihashMsftSha1String;
        results->AuthentihashMsftSha256String = authentihashMsftSha256String;
        results->WdaghashSha1String = wdaghashSha1String;
        results->WdaghashSha256String = wdaghashSha256String;
        results->ImphashString = imphashString;
        results->ImphashFuzzyString = imphashFuzzyString;
        results->ImpMsftHashString = impMsftHashString;
        if (ssdeepHashStringUtf8)
            results->SsdeepHashString = PhConvertUtf8ToUtf16(ssdeepHashStringUtf8);
        if (tlshHashString)
            results->TlshHashString = PhConvertUtf8ToUtf16(tlshHashString);
        results->LsHashShortString = lsHashShortString;
        results->LsHashLongString = lsHashLongString;
        results->PageHashList = pagehashesList;
        free(ssdeepHashStringUtf8);
        free(tlshHashString);

        PostMessage(windowHandle, WM_PV_HASH_FINISHED, 0, (LPARAM)results);
    }

    return STATUS_SUCCESS;
}

VOID PvPeHashesAddListViewItem(
    _In_ HWND ListViewHandle,
    _In_ INT ListViewGroup,
    _In_ INT ListViewIndex,
    _In_ PULONG Count,
    _In_ BOOLEAN UpperCase,
    _In_opt_ PWSTR ErrorText,
    _In_ PWSTR Text,
    _In_opt_ PPH_STRING Result
    )
{
    INT lvItemIndex;
    WCHAR number[PH_PTR_STR_LEN_1];

    PhPrintUInt32(number, ++(*Count));
    lvItemIndex = PhAddListViewGroupItem(ListViewHandle, ListViewGroup, ListViewIndex, number, NULL);
    PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, Text);

    if (!PhIsNullOrEmptyString(Result))
    {
        if (UpperCase) PhUpperStringRef(&Result->sr);

        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 2, PhGetString(Result));
        PhDereferenceObject(Result);
    }
    else
    {
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 2, ErrorText ? ErrorText : L"ERROR");
    }
}

INT_PTR CALLBACK PvpPeHashesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPV_PE_HASHWND_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PV_PE_HASHWND_CONTEXT));
        PhSetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT, context);

        if (lParam)
        {
            LPPROPSHEETPAGE propSheetPage = (LPPROPSHEETPAGE)lParam;
            context->PropSheetContext = (PPV_PROPPAGECONTEXT)propSheetPage->lParam;
        }
    }
    else
    {
        context = PhGetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
    }

    if (!context)
        return FALSE;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            context->WindowHandle = hwndDlg;
            context->ListViewHandle = GetDlgItem(hwndDlg, IDC_LIST);

            PhSetListViewStyle(context->ListViewHandle, TRUE, TRUE);
            PvConfigListViewFont(hwndDlg, context->ListViewHandle);
            PhAddListViewColumn(context->ListViewHandle, 0, 0, 0, LVCFMT_LEFT, 40, L"#");
            PhAddListViewColumn(context->ListViewHandle, 1, 1, 1, LVCFMT_LEFT, 100, L"Name");
            PhAddListViewColumn(context->ListViewHandle, 2, 2, 2, LVCFMT_LEFT, 250, L"Hash");
            PhSetExtendedListView(context->ListViewHandle);
            PhLoadListViewColumnsFromSetting(L"ImageHashesListViewColumns", context->ListViewHandle);
            PvConfigTreeBorders(context->ListViewHandle);
            PvSetListViewImageList(context->WindowHandle, context->ListViewHandle);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->ListViewHandle, NULL, PH_ANCHOR_ALL);

            ListView_EnableGroupView(context->ListViewHandle, TRUE);
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, L"File hashes");
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_IMPORTHASH, L"Import hashes");
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, L"Fuzzy hashes");
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_AUTHENTIHASH, L"Authenticode hashes");
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_WDACPAGEHASH, L"Page hashes (WDAC)");
            PhAddListViewGroup(context->ListViewHandle, PV_HASHLIST_CATEGORY_PAGEHASH, L"Page hashes (Authenticode)");

            PhCreateThread2(PvPeFileHashThread, hwndDlg);

            // Must run before PvThemeApplyListView: phlib's initializer resets the
            // listview colors to its own palette. (dmex)
            PvThemeInitializePageDialog(hwndDlg, PhEnableThemeSupport);
            PvThemeApplyListView(context->ListViewHandle);
        }
        break;
    case WM_THEMECHANGED:
        {
            PvThemeApplyListView(context->ListViewHandle);
        }
        break;
    case WM_DESTROY:
        {
            PhSaveListViewColumnsToSetting(L"ImageHashesListViewColumns", context->ListViewHandle);
            PhDeleteLayoutManager(&context->LayoutManager);
            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            PvSetListViewImageList(context->WindowHandle, context->ListViewHandle);
        }
        break;
    case WM_SHOWWINDOW:
        {
            if (context->PropSheetContext && !context->PropSheetContext->LayoutInitialized)
            {
                PvAddPropPageLayoutItem(hwndDlg, hwndDlg, PH_PROP_PAGE_TAB_CONTROL_PARENT, PH_ANCHOR_ALL);
                PvDoPropPageLayout(hwndDlg);

                context->PropSheetContext->LayoutInitialized = TRUE;
            }
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case LVN_GETEMPTYMARKUP:
                {
                    NMLVEMPTYMARKUP* listview = (NMLVEMPTYMARKUP*)lParam;

                    listview->dwFlags = EMF_CENTERED;
                    wcsncpy_s(listview->szMarkup, RTL_NUMBER_OF(listview->szMarkup), L"Generating hashes...", _TRUNCATE);

                    SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, TRUE);
                    return TRUE;
                }
                break;
            }

            PvHandleListViewNotifyForCopy(lParam, context->ListViewHandle);
        }
        break;
    case WM_CONTEXTMENU:
        {
            PvHandleListViewCommandCopy(hwndDlg, lParam, wParam, context->ListViewHandle);
        }
        break;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
        {
            SetBkMode((HDC)wParam, TRANSPARENT);
            SetTextColor((HDC)wParam, RGB(0, 0, 0));
            SetDCBrushColor((HDC)wParam, RGB(255, 255, 255));
            return (INT_PTR)PhStockDcBrush;
        }
        break;
    case WM_PV_HASH_FINISHED:
        {
            PPV_PE_HASH_RESULTS results = (PPV_PE_HASH_RESULTS)lParam;
            ULONG count = 0;

            ExtendedListView_SetRedraw(context->ListViewHandle, FALSE);
            ListView_DeleteAllItems(context->ListViewHandle);

            // File hashes

            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_CRC32, &count, TRUE, NULL, L"CRC32", results->Crc32HashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_CRC32C, &count, TRUE, NULL, L"CRC32C", results->Crc32CHashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_MD5, &count, TRUE, NULL, L"MD5", results->Md5HashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_SHA1, &count, TRUE, NULL, L"SHA-1", results->Sha1HashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_SHA256, &count, TRUE, NULL, L"SHA-256", results->Sha2HashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_SHA348, &count, TRUE, NULL, L"SHA-384", results->Sha384HashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FILEHASH, PV_HASHLIST_INDEX_SHA512, &count, TRUE, NULL, L"SHA-512", results->Sha512HashString);

            // Import hashes

            if (results->ImageHasImports)
            {
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_IMPORTHASH, PV_HASHLIST_INDEX_IMPHASH, &count, FALSE, NULL, L"Imphash", results->ImphashString);
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_IMPORTHASH, PV_HASHLIST_INDEX_IMPHASHMSFT, &count, TRUE, NULL, L"Imphash (Microsoft)", results->ImpMsftHashString);
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_IMPFUZZY, &count, FALSE, NULL, L"Impfuzzy", results->ImphashFuzzyString);
            }
            else
            {
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_IMPORTHASH, PV_HASHLIST_INDEX_IMPHASH, &count, FALSE, L"N/A", L"Imphash", NULL);
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_IMPORTHASH, PV_HASHLIST_INDEX_IMPHASHMSFT, &count, FALSE, L"N/A", L"Imphash (Microsoft)", NULL);
                PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_IMPFUZZY, &count, FALSE, L"N/A", L"Impfuzzy", NULL);
            }

            // Fuzzy hashes

            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_SSDEEP, &count, FALSE, NULL, L"SSDEEP", results->SsdeepHashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_TLSH, &count, FALSE, NULL, L"TLSH", results->TlshHashString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_LSHASHS, &count, FALSE, NULL, L"LSHASHS", results->LsHashShortString);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_FUZZYHASH, PV_HASHLIST_INDEX_LSHASH, &count, FALSE, NULL, L"LSHASH", results->LsHashLongString);

            // Authentihash (Authenticode)

            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_AUTHENTIHASH, PV_HASHLIST_INDEX_AUTHENTIHASH_SHA1, &count, TRUE, NULL, L"Authentihash (VirusTotal, SHA-1)", results->AuthentihashSha1String);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_AUTHENTIHASH, PV_HASHLIST_INDEX_AUTHENTIHASH_SHA256, &count, TRUE, NULL, L"Authentihash (VirusTotal, SHA-256)", results->AuthentihashSha256String);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_AUTHENTIHASH, PV_HASHLIST_INDEX_AUTHENTIHASH_MSFT_SHA1, &count, TRUE, NULL, L"Authentihash (Microsoft, SHA-1)", results->AuthentihashMsftSha1String);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_AUTHENTIHASH, PV_HASHLIST_INDEX_AUTHENTIHASH_MSFT_SHA256, &count, TRUE, NULL, L"Authentihash (Microsoft, SHA-256)", results->AuthentihashMsftSha256String);

            // Page hash (WDAC)

            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_WDACPAGEHASH, PV_HASHLIST_INDEX_WDACPAGEHASH_SHA1, &count, TRUE, NULL, L"WDAC (SHA-1)", results->WdaghashSha1String);
            PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_WDACPAGEHASH, PV_HASHLIST_INDEX_WDACPAGEHASH_SHA256, &count, TRUE, NULL, L"WDAC (SHA-256)", results->WdaghashSha256String);

            // Page hash (Authenticode)

            if (results->PageHashList)
            {
                for (ULONG i = 0; i < results->PageHashList->Count; i++)
                {
                    PSPC_PE_IMAGE_PAGE_HASHES_V2 entry = results->PageHashList->Items[i];
                    PPH_STRING hashString;
                    WCHAR number[PH_PTR_STR_LEN_1];

                    PhPrintPointer(number, UlongToPtr(entry->PageOffset));
                    hashString = PhBufferToHexString(entry->PageHash, sizeof(entry->PageHash));

                    PvPeHashesAddListViewItem(context->ListViewHandle, PV_HASHLIST_CATEGORY_PAGEHASH, MAXINT, &count, TRUE, NULL, number, hashString);
                    PhFree(entry);
                }

                PhDereferenceObject(results->PageHashList);
            }

            PhFree(results);

            ExtendedListView_SetRedraw(context->ListViewHandle, TRUE);
        }
        break;
    }

    return FALSE;
}


