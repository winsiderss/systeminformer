/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2016
 *     dmex    2017-2026
 *     jx-s    2023
 *
 */

#ifndef _PH_MAPIMG_H
#define _PH_MAPIMG_H

EXTERN_C_START

#include <exlf.h>
#include <exprodid.h>

// Section mapping type flags
#define PH_MAPPED_IMAGE_FLAG_SEC_COMMIT      0x0  // File mapping (default)
#define PH_MAPPED_IMAGE_FLAG_SEC_IMAGE       0x1  // Image mapping (SEC_IMAGE*)

// Pointers into a file-backed view remain faultable after initialization or probing.
// Protect every dereference, including reads of pointers returned by mapped-image APIs,
// with SEH for access violations and in-page errors. Probing does not pin the pages.
typedef struct _PH_MAPPED_IMAGE
{
    USHORT Signature;
    USHORT Flags;
    ULONG Spare;
    PVOID ViewBase;
    SIZE_T ViewSize;

    union
    {
        struct // PE image
        {
            union
            {
                PIMAGE_NT_HEADERS32 NtHeaders32;
                PIMAGE_NT_HEADERS64 NtHeaders64;
                PIMAGE_NT_HEADERS NtHeaders;
            };

            USHORT Magic;
            USHORT NumberOfSections;
            PIMAGE_SECTION_HEADER Sections;
        };

        struct // ELF image
        {
            struct _ELF_IMAGE_HEADER *Header;
            union
            {
                struct _ELF_IMAGE_HEADER32 *Headers32;
                struct _ELF_IMAGE_HEADER64 *Headers64;
            };
        };
    };
} PH_MAPPED_IMAGE, *PPH_MAPPED_IMAGE;

FORCEINLINE
VOID
NTAPI
PhMappedImageProbe(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PVOID Address,
    _In_ SIZE_T Length
    )
{
    PhProbeAddress(Address, Length, MappedImage->ViewBase, MappedImage->ViewSize, __alignof(UCHAR));
}

FORCEINLINE
VOID
NTAPI
PhMappedImageProbeUnaligned(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ VOID UNALIGNED* Address,
    _In_ SIZE_T Length
    )
{
    // Note: __unaligned only changes codegen where the pointer is dereferenced.
    // Neither helper ever reads *Address (only (ULONG_PTR) arithmetic + IS_ALIGNED),
    // so the new functions are inert on every target purely a type-level
    // accommodation for improved diagnostics.
    PhMappedImageProbe(MappedImage, (PVOID)Address, Length);
}

PHLIBAPI
NTSTATUS
NTAPI
PhInitializeMappedImage(
    _Out_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadMappedImage(
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadMappedImageEx(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadMappedImageHeaderPageSize(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadMappedImage(
    _Inout_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadMappedImageHeaderFromFile(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadMappedImageHeaderFromFile(
    _Inout_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMapViewOfEntireFile(
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PVOID *ViewBase,
    _Out_ PSIZE_T ViewSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMapViewOfEntireFileEx(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PVOID* ViewBase,
    _Out_ PSIZE_T ViewSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImagePrefetch(
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
PIMAGE_SECTION_HEADER
NTAPI
PhMappedImageSectionByName(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ BOOLEAN IgnoreCase
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImageRvaToSection(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Rva,
    _Out_ PIMAGE_SECTION_HEADER *Section
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImageRvaToVa(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Rva,
    _Out_ PVOID *Va
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImageVaToVa(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Va,
    _Out_ PVOID *MappedVa,
    _Out_opt_ PIMAGE_SECTION_HEADER* Section
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageSectionName(
    _In_ PIMAGE_SECTION_HEADER Section,
    _Out_writes_opt_z_(Count) PWSTR Buffer,
    _In_ ULONG Count,
    _Out_opt_ PULONG ReturnCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDataDirectory(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Index,
    _Out_ PIMAGE_DATA_DIRECTORY *Entry
    );

PHLIBAPI
NTSTATUS
NTAPI
PhRelocateMappedImageDataEntryARM64X(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DATA_DIRECTORY Entry,
    _Out_ PIMAGE_DATA_DIRECTORY RelocatedEntry
    );

PHLIBAPI
PVOID
NTAPI
PhGetMappedImageDirectoryEntry(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Index
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageLoadConfig32(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PIMAGE_LOAD_CONFIG_DIRECTORY32 *LoadConfig
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageLoadConfig64(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PIMAGE_LOAD_CONFIG_DIRECTORY64 *LoadConfig
    );

// Remote mapped image

typedef _Function_class_(PH_READ_VIRTUAL_MEMORY_CALLBACK)
NTSTATUS NTAPI PH_READ_VIRTUAL_MEMORY_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _Out_writes_bytes_(BufferSize) PVOID Buffer,
    _In_ SIZE_T BufferSize,
    _Out_opt_ PSIZE_T NumberOfBytesRead,
    _In_opt_ PVOID Context
    );
typedef PH_READ_VIRTUAL_MEMORY_CALLBACK* PPH_READ_VIRTUAL_MEMORY_CALLBACK;

typedef struct _PH_REMOTE_MAPPED_IMAGE
{
    HANDLE ProcessHandle;
    PVOID ViewBase;
    SIZE_T ViewSize;
    union
    {
        PIMAGE_NT_HEADERS32 NtHeaders32;
        PIMAGE_NT_HEADERS64 NtHeaders64;
        PIMAGE_NT_HEADERS NtHeaders;
    };
    USHORT Magic;
    USHORT NumberOfSections;
    PIMAGE_SECTION_HEADER Sections;
    PVOID PageCache;

    PPH_READ_VIRTUAL_MEMORY_CALLBACK ReadVirtualMemoryCallback;
    PVOID Context;
} PH_REMOTE_MAPPED_IMAGE, *PPH_REMOTE_MAPPED_IMAGE;

FORCEINLINE
VOID
NTAPI
RemoteMappedImageProbe(
    _In_ PPH_REMOTE_MAPPED_IMAGE MappedImage,
    _In_ PVOID Address,
    _In_ SIZE_T Length
    )
{
    PhProbeAddress(Address, Length, MappedImage->ViewBase, MappedImage->ViewSize, 1);
}

PHLIBAPI
NTSTATUS
NTAPI
PhInitializeRemoteMappedImage(
    _Out_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_opt_ PPH_READ_VIRTUAL_MEMORY_CALLBACK ReadVirtualMemoryCallback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadRemoteMappedImage(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ HANDLE ProcessHandle,
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadRemoteMappedImage(
    _Inout_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage
    );

typedef struct _PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE
{
    PVOID VtableAddress;
    PVOID LocatorAddress;
    PVOID TypeDescriptorAddress;
    PCSTR MangledName; // Borrowed until the callback returns.
    SIZE_T MangledNameLength; // In bytes, excluding the terminator.
} PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE, *PPH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE;

typedef _Function_class_(PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK)
BOOLEAN NTAPI PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK(
    _In_ const PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE* Vtable,
    _In_opt_ PVOID Context
    );
typedef PH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK* PPH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumRemoteMappedImageRttiVtables(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ HANDLE ProcessHandle,
    _In_ PPH_REMOTE_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

typedef struct _PH_MAPPED_IMAGE_RTTI_VTABLE
{
    ULONG VtableRva;
    ULONG LocatorRva;
    ULONG TypeDescriptorRva;
    PCSTR MangledName; // Borrowed until the callback returns.
    SIZE_T MangledNameLength;
} PH_MAPPED_IMAGE_RTTI_VTABLE, *PPH_MAPPED_IMAGE_RTTI_VTABLE;

typedef BOOLEAN (NTAPI *PPH_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK)(
    _In_ const PH_MAPPED_IMAGE_RTTI_VTABLE* Vtable,
    _In_opt_ PVOID Context
    );

typedef BOOLEAN (NTAPI *PPH_MAPPED_IMAGE_RTTI_CANCEL_CALLBACK)(
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumMappedImageRttiVtables(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_MAPPED_IMAGE_RTTI_VTABLE_CALLBACK Callback,
    _In_opt_ PPH_MAPPED_IMAGE_RTTI_CANCEL_CALLBACK CancelCallback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetRemoteMappedImageDataEntry(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Index,
    _Out_ PIMAGE_DATA_DIRECTORY* Entry
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetRemoteMappedImageDirectoryEntry(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Index,
    _Out_ PVOID* DataBuffer,
    _Out_opt_ ULONG* DataLength
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetRemoteMappedImageDebugEntryByType(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Type,
    _Out_opt_ PULONG DataLength,
    _Out_ PPVOID DataBuffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetRemoteMappedImageGuardFlags(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _Out_ PULONG GuardFlags
    );

typedef struct _PH_MAPPED_IMAGE_EXPORTS
{
    PPH_MAPPED_IMAGE MappedImage;
    ULONG NumberOfEntries;

    PIMAGE_DATA_DIRECTORY DataDirectory;
    IMAGE_DATA_DIRECTORY DataDirectoryARM64X;
    PIMAGE_EXPORT_DIRECTORY ExportDirectory;
    PULONG AddressTable;
    PULONG NamePointerTable;
    PUSHORT OrdinalTable;
    PULONG NameIndexByOrdinal; // Call PhDeleteMappedImageExports after a successful initialization.
} PH_MAPPED_IMAGE_EXPORTS, *PPH_MAPPED_IMAGE_EXPORTS;

typedef struct _PH_MAPPED_IMAGE_EXPORT_ENTRY
{
    USHORT Ordinal;
    ULONG Hint;
    PCSTR Name;
} PH_MAPPED_IMAGE_EXPORT_ENTRY, *PPH_MAPPED_IMAGE_EXPORT_ENTRY;

typedef struct _PH_MAPPED_IMAGE_EXPORT_FUNCTION
{
    PVOID Function;
    PCSTR ForwardedName;
} PH_MAPPED_IMAGE_EXPORT_FUNCTION, *PPH_MAPPED_IMAGE_EXPORT_FUNCTION;

#define PH_GET_IMAGE_EXPORTS_ARM64X 0x00000001ul

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExportsEx(
    _Out_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Flags
    );

PHLIBAPI
VOID
NTAPI
PhDeleteMappedImageExports(
    _Inout_ PPH_MAPPED_IMAGE_EXPORTS Exports
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExports(
    _Out_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExportEntry(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_EXPORT_ENTRY Entry
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExportFunction(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_opt_ PCSTR Name,
    _In_opt_ USHORT Ordinal,
    _Out_ PPH_MAPPED_IMAGE_EXPORT_FUNCTION Function
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExportFunctionRemote(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_opt_ PCSTR Name,
    _In_opt_ USHORT Ordinal,
    _In_ PVOID RemoteBase,
    _Out_ PVOID *Function
    );

#define PH_MAPPED_IMAGE_DELAY_IMPORTS 0x1

typedef struct _PH_MAPPED_IMAGE_IMPORTS
{
    PPH_MAPPED_IMAGE MappedImage;
    ULONG Flags;
    ULONG NumberOfDlls;

    union
    {
        PIMAGE_IMPORT_DESCRIPTOR DescriptorTable;
        PIMAGE_DELAYLOAD_DESCRIPTOR DelayDescriptorTable;
    };
} PH_MAPPED_IMAGE_IMPORTS, *PPH_MAPPED_IMAGE_IMPORTS;

typedef struct _PH_MAPPED_IMAGE_IMPORT_DLL
{
    PPH_MAPPED_IMAGE MappedImage;
    ULONG Flags;
    ULONG NumberOfEntries;
    PCSTR Name;

    union
    {
        PIMAGE_IMPORT_DESCRIPTOR Descriptor;
        PIMAGE_DELAYLOAD_DESCRIPTOR DelayDescriptor;
    };
    PVOID LookupTable;
} PH_MAPPED_IMAGE_IMPORT_DLL, *PPH_MAPPED_IMAGE_IMPORT_DLL;

typedef struct _PH_MAPPED_IMAGE_IMPORT_ENTRY
{
    PCSTR Name;
    union
    {
        USHORT Ordinal;
        USHORT NameHint;
    };
} PH_MAPPED_IMAGE_IMPORT_ENTRY, *PPH_MAPPED_IMAGE_IMPORT_ENTRY;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageImports(
    _Out_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageImportDll(
    _In_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageImportEntry(
    _In_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_IMPORT_ENTRY Entry
    );

PHLIBAPI
ULONG
NTAPI
PhGetMappedImageImportEntryRva(
    _In_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll,
    _In_ ULONG Index,
    _In_ BOOLEAN DelayImport
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDelayImports(
    _Out_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
USHORT
NTAPI
PhCheckSum(
    _In_ ULONG Sum,
    _In_reads_(Count) PUSHORT Buffer,
    _In_ ULONG Count
    );

PHLIBAPI
ULONG
NTAPI
PhCheckSumMappedImage(
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

typedef struct _IMAGE_CFG_ENTRY
{
    ULONG Rva;
    struct
    {
        BOOLEAN SuppressedCall : 1;
        BOOLEAN ExportSuppressed : 1;
        BOOLEAN LangExcptHandler : 1;
        BOOLEAN Xfg : 1;
        BOOLEAN Reserved : 4;
    };
    ULONG64 XfgHash;
} IMAGE_CFG_ENTRY, *PIMAGE_CFG_ENTRY;

typedef struct _PH_MAPPED_IMAGE_CFG
{
    PPH_MAPPED_IMAGE MappedImage;
    ULONG EntrySize;

    union
    {
        ULONG GuardFlags;
        struct
        {
            ULONG CfgInstrumented : 1;
            ULONG WriteIntegrityChecks : 1;
            ULONG CfgFunctionTablePresent : 1;
            ULONG SecurityCookieUnused : 1;
            ULONG ProtectDelayLoadedIat : 1;
            ULONG DelayLoadInDidatSection : 1;
            ULONG HasExportSuppressionInfos : 1;
            ULONG EnableExportSuppression : 1;
            ULONG CfgLongJumpTablePresent : 1;
            ULONG Spare : 23;
        };
    };

    PULONGLONG GuardFunctionTable;
    ULONGLONG NumberOfGuardFunctionEntries;

    PULONGLONG GuardAddressIatTable;
    ULONGLONG NumberOfGuardAddressIatEntries;

    PULONGLONG GuardLongJumpTable;
    ULONGLONG NumberOfGuardLongJumpEntries;
} PH_MAPPED_IMAGE_CFG, *PPH_MAPPED_IMAGE_CFG;

typedef enum _CFG_ENTRY_TYPE
{
    ControlFlowGuardFunction,
    ControlFlowGuardTakenIatEntry,
    ControlFlowGuardLongJump
} CFG_ENTRY_TYPE;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageCfg(
    _Out_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageCfgEntry(
    _In_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ ULONGLONG Index,
    _In_ CFG_ENTRY_TYPE Type,
    _Out_ PIMAGE_CFG_ENTRY Entry
    );

typedef struct _PH_IMAGE_RESOURCE_ENTRY
{
    ULONG_PTR Type;
    ULONG_PTR Name;
    ULONG_PTR Language;
    ULONG Offset;
    ULONG Size;
    ULONG CodePage;
    //PVOID Data; // PhMappedImageRvaToVa(MappedImage, resourceData->OffsetToData, &Data);
} PH_IMAGE_RESOURCE_ENTRY, *PPH_IMAGE_RESOURCE_ENTRY;

typedef struct _PH_MAPPED_IMAGE_RESOURCES
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;
    PIMAGE_RESOURCE_DIRECTORY ResourceDirectory;
    PPH_IMAGE_RESOURCE_ENTRY ResourceEntries;
    SIZE_T NumberOfEntries;
} PH_MAPPED_IMAGE_RESOURCES, *PPH_MAPPED_IMAGE_RESOURCES;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageResources(
    _Out_ PPH_MAPPED_IMAGE_RESOURCES Resources,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageResource(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_opt_ USHORT Language,
    _Out_opt_ PULONG ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageResourceBinarySearch(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_opt_ USHORT Language,
    _Out_opt_ PULONG ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageResourceIndex(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ LONG ResourceIndex,
    _In_ PCWSTR ResourceType,
    _Out_opt_ ULONG* ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    );

typedef struct _PH_IMAGE_TLS_CALLBACK_ENTRY
{
    ULONGLONG Index;
    ULONGLONG Address;
} PH_IMAGE_TLS_CALLBACK_ENTRY, *PPH_IMAGE_TLS_CALLBACK_ENTRY;

typedef struct _PH_MAPPED_IMAGE_TLS_CALLBACKS
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;

    union
    {
        PIMAGE_TLS_DIRECTORY32 TlsDirectory32;
        PIMAGE_TLS_DIRECTORY64 TlsDirectory64;
    };

    //PVOID CallbackIndexes;
    PVOID CallbackAddress;

    ULONG NumberOfEntries;
    PPH_IMAGE_TLS_CALLBACK_ENTRY Entries;
} PH_MAPPED_IMAGE_TLS_CALLBACKS, *PPH_MAPPED_IMAGE_TLS_CALLBACKS;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageTlsCallbacks(
    _Out_ PPH_MAPPED_IMAGE_TLS_CALLBACKS TlsCallbacks,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

typedef struct _PH_MAPPED_IMAGE_PRODID_ENTRY
{
    USHORT ProductId;
    USHORT ProductBuild;
    ULONG ProductCount;
} PH_MAPPED_IMAGE_PRODID_ENTRY, *PPH_MAPPED_IMAGE_PRODID_ENTRY;

typedef struct _PH_MAPPED_IMAGE_PRODID
{
    //WCHAR Key[PH_PTR_STR_LEN_1];
    BOOLEAN Valid;
    PPH_STRING Key;
    PPH_STRING RawHash;
    PPH_STRING Hash;
    SIZE_T NumberOfEntries;
    PPH_MAPPED_IMAGE_PRODID_ENTRY ProdIdEntries;
} PH_MAPPED_IMAGE_PRODID, *PPH_MAPPED_IMAGE_PRODID;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageProdIdHeader(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_PRODID ProdIdHeader
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageProdIdExtents(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PULONG ProdIdHeaderStart,
    _Out_ PULONG ProdIdHeaderEnd
    );

typedef struct _PH_IMAGE_DEBUG_ENTRY
{
    ULONG Characteristics;
    ULONG TimeDateStamp;
    USHORT MajorVersion;
    USHORT MinorVersion;
    ULONG Type;
    ULONG SizeOfData;
    ULONG AddressOfRawData;
    ULONG PointerToRawData;
} PH_IMAGE_DEBUG_ENTRY, *PPH_IMAGE_DEBUG_ENTRY;

typedef struct _PH_MAPPED_IMAGE_DEBUG
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;
    PIMAGE_DEBUG_DIRECTORY DebugDirectory;

    ULONG NumberOfEntries;
    PPH_IMAGE_DEBUG_ENTRY DebugEntries;
} PH_MAPPED_IMAGE_DEBUG, *PPH_MAPPED_IMAGE_DEBUG;

// Note: Remove once they've been added to the Windows SDK. (dmex)
#ifndef IMAGE_DEBUG_TYPE_EMBEDDEDPORTABLEPDB
#define IMAGE_DEBUG_TYPE_EMBEDDEDPORTABLEPDB 17
#endif

#ifndef IMAGE_DEBUG_TYPE_PDBCHECKSUM
#define IMAGE_DEBUG_TYPE_PDBCHECKSUM 19
#endif

#ifndef IMAGE_DEBUG_TYPE_PERFMAP
#define IMAGE_DEBUG_TYPE_PERFMAP 21
#endif

#ifndef IMAGE_DEBUG_TYPE_REPRO
#define IMAGE_DEBUG_TYPE_REPRO 16
#endif

typedef struct _IMAGE_DEBUG_TYPE_PERFMAPV1
{
    ULONG Magic; // 0x4D523252
    BYTE Signature[16];
    ULONG Version;
    // BYTE Data[1];
} IMAGE_DEBUG_TYPE_PERFMAPV1, *PIMAGE_DEBUG_TYPE_PERFMAPV1;

#define CODEVIEW_SIGNATURE_NB10 '01BN'
#define CODEVIEW_SIGNATURE_RSDS 'SDSR'

typedef struct _CODEVIEW_HEADER
{
    ULONG Signature;
    LONG Offset;
} CODEVIEW_HEADER, *PCODEVIEW_HEADER;

typedef struct _CODEVIEW_INFO_PDB20
{
    CODEVIEW_HEADER Header;
    ULONG Timestamp; // seconds since 1970
    ULONG Age;
    CHAR PdbFileName[1];
} CODEVIEW_INFO_PDB20, *PCODEVIEW_INFO_PDB20;

typedef struct _CODEVIEW_INFO_PDB70
{
    ULONG Signature;
    GUID PdbGuid;
    ULONG PdbAge;
    CHAR ImageName[1];
} CODEVIEW_INFO_PDB70, *PCODEVIEW_INFO_PDB70;

// IMAGE_GUARD_EH_CONTINUATION_TABLE_PRESENT, Windows 20H1 and 21H1 have different values
#define IMAGE_GUARD_EH_CONTINUATION_TABLE_PRESENT_V1 0x00200000
#define IMAGE_GUARD_EH_CONTINUATION_TABLE_PRESENT_V2 0x00400000

#ifndef IMAGE_GUARD_XFG_ENABLED
#define IMAGE_GUARD_XFG_ENABLED 0x00800000 // Module was built with xfg
#endif

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDebug(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DEBUG Debug
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDebugEntryByType(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Type,
    _Out_opt_ ULONG* DataLength,
    _Out_opt_ PVOID* DataBuffer
    );

typedef struct _IMAGE_DEBUG_REPRO_ENTRY
{
    ULONG Length;
    BYTE Buffer[1];
} IMAGE_DEBUG_REPRO_ENTRY, *PIMAGE_DEBUG_REPRO_ENTRY;

// maplib

typedef struct _PH_MAPPED_ARCHIVE *PPH_MAPPED_ARCHIVE;

typedef enum _PH_MAPPED_ARCHIVE_MEMBER_TYPE
{
    NormalArchiveMemberType,
    LinkerArchiveMemberType,
    LongnamesArchiveMemberType
} PH_MAPPED_ARCHIVE_MEMBER_TYPE;

typedef struct _PH_MAPPED_ARCHIVE_MEMBER
{
    PPH_MAPPED_ARCHIVE MappedArchive;
    PH_MAPPED_ARCHIVE_MEMBER_TYPE Type;
    PCSTR Name;
    ULONG Size;
    PVOID Data;

    PIMAGE_ARCHIVE_MEMBER_HEADER Header;
    CHAR NameBuffer[20];
} PH_MAPPED_ARCHIVE_MEMBER, *PPH_MAPPED_ARCHIVE_MEMBER;

typedef struct _PH_MAPPED_ARCHIVE
{
    PVOID ViewBase;
    SIZE_T Size;

    PH_MAPPED_ARCHIVE_MEMBER FirstLinkerMember;
    PH_MAPPED_ARCHIVE_MEMBER SecondLinkerMember;
    PH_MAPPED_ARCHIVE_MEMBER LongnamesMember;
    BOOLEAN HasLongnamesMember;

    PPH_MAPPED_ARCHIVE_MEMBER FirstStandardMember;
    PPH_MAPPED_ARCHIVE_MEMBER LastStandardMember;
} PH_MAPPED_ARCHIVE, *PPH_MAPPED_ARCHIVE;

typedef struct _PH_MAPPED_ARCHIVE_IMPORT_ENTRY
{
    PCSTR Name;
    PCSTR DllName;
    union
    {
        USHORT Ordinal;
        USHORT NameHint;
    };
    BYTE Type;
    BYTE NameType;
    USHORT Machine;
} PH_MAPPED_ARCHIVE_IMPORT_ENTRY, *PPH_MAPPED_ARCHIVE_IMPORT_ENTRY;

PHLIBAPI
NTSTATUS
NTAPI
PhInitializeMappedArchive(
    _Out_ PPH_MAPPED_ARCHIVE MappedArchive,
    _In_ PVOID ViewBase,
    _In_ SIZE_T Size
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadMappedArchive(
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_ARCHIVE MappedArchive
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadMappedArchive(
    _Inout_ PPH_MAPPED_ARCHIVE MappedArchive
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetNextMappedArchiveMember(
    _In_ PPH_MAPPED_ARCHIVE_MEMBER Member,
    _Out_ PPH_MAPPED_ARCHIVE_MEMBER NextMember
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsMappedArchiveMemberShortFormat(
    _In_ PPH_MAPPED_ARCHIVE_MEMBER Member
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedArchiveImportEntry(
    _In_ PPH_MAPPED_ARCHIVE_MEMBER Member,
    _Out_ PPH_MAPPED_ARCHIVE_IMPORT_ENTRY Entry
    );

typedef struct _PH_MAPPED_IMAGE_EH_CONT
{
    PULONGLONG EhContTable;
    ULONGLONG NumberOfEhContEntries;
    ULONG EntrySize;
} PH_MAPPED_IMAGE_EH_CONT, *PPH_MAPPED_IMAGE_EH_CONT;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageEhCont(
    _Out_ PPH_MAPPED_IMAGE_EH_CONT EhContConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

typedef struct _PH_IMAGE_DEBUG_POGO_ENTRY
{
    ULONG Rva;
    ULONG Size;
    PVOID Data;
    WCHAR Name[0x100];
} PH_IMAGE_DEBUG_POGO_ENTRY, *PPH_IMAGE_DEBUG_POGO_ENTRY;

typedef struct _PH_MAPPED_IMAGE_DEBUG_POGO
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DEBUG_POGO_SIGNATURE PogoDirectory;

    ULONG NumberOfEntries;
    PPH_IMAGE_DEBUG_POGO_ENTRY PogoEntries;
} PH_MAPPED_IMAGE_DEBUG_POGO, *PPH_MAPPED_IMAGE_DEBUG_POGO;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImagePogo(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DEBUG_POGO PogoDebug
    );

typedef struct _PH_IMAGE_RELOC_ENTRY
{
    ULONG BlockIndex;
    ULONG BlockRva;
    IMAGE_RELOCATION_RECORD Record;
    PVOID ImageBaseVa;
    PVOID MappedImageVa;
} PH_IMAGE_RELOC_ENTRY, *PPH_IMAGE_RELOC_ENTRY;

typedef struct _PH_MAPPED_IMAGE_RELOC
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;
    PIMAGE_BASE_RELOCATION FirstRelocationDirectory;

    ULONG NumberOfEntries;
    PPH_IMAGE_RELOC_ENTRY RelocationEntries;
} PH_MAPPED_IMAGE_RELOC, *PPH_MAPPED_IMAGE_RELOC;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_RELOC Relocations
    );

PHLIBAPI
VOID
NTAPI
PhFreeMappedImageRelocations(
    _In_opt_ PPH_MAPPED_IMAGE_RELOC Relocations
    );

typedef struct _PH_IMAGE_SECURITY_ENTRY
{
    USHORT Revision;          // WIN_CERTIFICATE.wRevision
    USHORT CertificateType;   // WIN_CERTIFICATE.wCertificateType (WIN_CERT_TYPE_*)
    ULONG CertificateLength;  // payload length = dwLength - UFIELD_OFFSET(WIN_CERTIFICATE, bCertificate)
    PBYTE Certificate;        // pointer into the mapped view (bCertificate); zero-copy
} PH_IMAGE_SECURITY_ENTRY, *PPH_IMAGE_SECURITY_ENTRY;

typedef struct _PH_MAPPED_IMAGE_SECURITY
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;

    ULONG NumberOfEntries;
    PPH_IMAGE_SECURITY_ENTRY Entries;
} PH_MAPPED_IMAGE_SECURITY, *PPH_MAPPED_IMAGE_SECURITY;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageSecurity(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_SECURITY Security
    );

PHLIBAPI
VOID
NTAPI
PhFreeMappedImageSecurity(
    _In_opt_ PPH_MAPPED_IMAGE_SECURITY Security
    );

typedef struct _PH_IMAGE_DYNAMIC_RELOC_ENTRY
{
    ULONGLONG Symbol;

    union
    {
        // IMAGE_DYNAMIC_RELOCATION_GUARD_IMPORT_CONTROL_TRANSFER
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION Record;
        } ImportControl;

        // IMAGE_DYNAMIC_RELOCATION_GUARD_INDIR_CONTROL_TRANSFER
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION Record;
        } IndirControl;

        // IMAGE_DYNAMIC_RELOCATION_GUARD_SWITCHTABLE_BRANCH
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION Record;
        } SwitchBranch;

        // IMAGE_DYNAMIC_RELOCATION_FUNCTION_OVERRIDE
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_RELOCATION_RECORD Record;
            PIMAGE_BDD_DYNAMIC_RELOCATION BDDNodes;
            ULONG BDDNodesCount;
            ULONG OriginalRva;
            ULONG BDDOffset;
            PULONG Rvas;
            ULONG RvasCount;
            PVOID BDDRegion;
            ULONG BDDRegionSize;
        } FuncOverride;

        // IMAGE_DYNAMIC_RELOCATION_ARM64X
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            union
            {
                LONG64 Delta;
                ULONG64 Value8;
                ULONG Value4;
                USHORT Value2;
            };
            union
            {
                IMAGE_DVRT_ARM64X_FIXUP_RECORD RecordFixup;
                IMAGE_DVRT_ARM64X_DELTA_FIXUP_RECORD RecordDelta;
            };
        } ARM64X;

        // IMAGE_DYNAMIC_RELOCATION_ARM64_KERNEL_IMPORT_CALL_TRANSFER
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_IMPORT_CONTROL_TRANSFER_ARM64_RELOCATION Record;
        } ARM64ImportControl;

        // IMAGE_DYNAMIC_RELOCATION_GUARD_RF_PROLOGUE
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            UCHAR PrologueByteCount;
            PVOID PrologueBytes;  // Pointer to prologue byte array
        } RFPrologue;

        // IMAGE_DYNAMIC_RELOCATION_GUARD_RF_EPILOGUE
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            ULONG EpilogueCount;
            UCHAR EpilogueByteCount;
            UCHAR BranchDescriptorElementSize;
            USHORT BranchDescriptorCount;
            PVOID BranchDescriptors;      // Pointer to branch descriptors
            PVOID BranchDescriptorBitMap; // Pointer to branch descriptor bitmap
        } RFEpilogue;

        // IMAGE_DYNAMIC_RELOCATION_KI_USER_SHARED_DATA64 or similar
        struct
        {
            ULONG BlockIndex;
            ULONG BlockRva;
            IMAGE_RELOCATION_RECORD Record;
        } Other;
    };

    PVOID ImageBaseVa;
    PVOID MappedImageVa;
} PH_IMAGE_DYNAMIC_RELOC_ENTRY, *PPH_IMAGE_DYNAMIC_RELOC_ENTRY;

typedef struct _PH_MAPPED_IMAGE_DYNAMIC_RELOC
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DYNAMIC_RELOCATION_TABLE RelocationTable;

    ULONG NumberOfEntries;
    PPH_IMAGE_DYNAMIC_RELOC_ENTRY RelocationEntries;
} PH_MAPPED_IMAGE_DYNAMIC_RELOC, *PPH_MAPPED_IMAGE_DYNAMIC_RELOC;

typedef _Function_class_(PH_MAPPED_IMAGE_RELOC_CALLBACK)
NTSTATUS NTAPI PH_MAPPED_IMAGE_RELOC_CALLBACK(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DATA_DIRECTORY DataDirectory,
    _In_ PIMAGE_BASE_RELOCATION RelocationDirectory,
    _In_ PIMAGE_RELOCATION_RECORD Relocations,
    _In_ ULONG RelocationCount,
    _In_opt_ PVOID Context
    );
typedef PH_MAPPED_IMAGE_RELOC_CALLBACK *PPH_MAPPED_IMAGE_RELOC_CALLBACK;

typedef _Function_class_(PH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK)
NTSTATUS NTAPI PH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_opt_ PVOID Context
    );
typedef PH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK *PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImageEnumerateRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_MAPPED_IMAGE_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMappedImageEnumerateDynamicRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDynamicRelocationsTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_opt_ PIMAGE_DYNAMIC_RELOCATION_TABLE* Table
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageDynamicRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC Relocations
    );

PHLIBAPI
VOID
NTAPI
PhFreeMappedImageDynamicRelocations(
    _In_opt_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC Relocations
    );

typedef enum _PH_FUNCTION_OVERRIDE_OUTCOME_TYPE
{
    PhFunctionOverrideKeepOriginal = 0,
    PhFunctionOverrideReplace = 1,
    PhFunctionOverrideInvalid = 2,
} PH_FUNCTION_OVERRIDE_OUTCOME_TYPE;

typedef struct _PH_FUNCTION_OVERRIDE_OUTCOME
{
    PH_FUNCTION_OVERRIDE_OUTCOME_TYPE Type;
    ULONG NodeIndex;
    ULONG Rva;
    ULONG RvaIndex;
} PH_FUNCTION_OVERRIDE_OUTCOME, *PPH_FUNCTION_OVERRIDE_OUTCOME;

typedef _Function_class_(PH_FUNCTION_OVERRIDE_BDD_CALLBACK)
BOOLEAN NTAPI PH_FUNCTION_OVERRIDE_BDD_CALLBACK(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_OUTCOME Outcome,
    _In_opt_ PVOID Context
    );
typedef PH_FUNCTION_OVERRIDE_BDD_CALLBACK *PPH_FUNCTION_OVERRIDE_BDD_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhFunctionOverrideEnumerateBdd(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_BDD_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
BOOLEAN
NTAPI
PhFunctionOverrideIsFeatureAlwaysAbsent(
    _In_ ULONG Feature
    );

typedef struct _PH_FUNCTION_OVERRIDE_BDD_NODE
{
    ULONG Index;
    BOOLEAN IsTerminal;
    union
    {
        struct
        {
            ULONG FeatureNumber;
            ULONG FalseEdge;
            ULONG TrueEdge;
        } Internal;
        PH_FUNCTION_OVERRIDE_OUTCOME Terminal;
    };
} PH_FUNCTION_OVERRIDE_BDD_NODE, *PPH_FUNCTION_OVERRIDE_BDD_NODE;

typedef _Function_class_(PH_FUNCTION_OVERRIDE_NODE_CALLBACK)
BOOLEAN NTAPI PH_FUNCTION_OVERRIDE_NODE_CALLBACK(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_BDD_NODE Node,
    _In_opt_ PVOID Context
    );
typedef PH_FUNCTION_OVERRIDE_NODE_CALLBACK *PPH_FUNCTION_OVERRIDE_NODE_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhFunctionOverrideEnumerateBddNodes(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_NODE_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

typedef struct _PH_MAPPED_IMAGE_EXCEPTIONS
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_DATA_DIRECTORY DataDirectory;
    IMAGE_DATA_DIRECTORY DataDirectoryARM64X;
    PVOID ExceptionDirectory;

    ULONG NumberOfEntries;
    PVOID ExceptionEntries;
} PH_MAPPED_IMAGE_EXCEPTIONS, *PPH_MAPPED_IMAGE_EXCEPTIONS;

#define PH_GET_IMAGE_EXCEPTIONS_ARM64X 0x00000001ul

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExceptionsEx(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_EXCEPTIONS Exceptions,
    _In_ ULONG Flags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageExceptions(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_EXCEPTIONS Exceptions
    );

// Note: Remove if/when added to the Windows SDK. (dmex)
#ifndef _IMAGE_VOLATILE_METADATA
typedef struct _IMAGE_VOLATILE_METADATA
{
    ULONG Size;
    ULONG Version;
    ULONG VolatileAccessTable;
    ULONG VolatileAccessTableSize;
    ULONG VolatileInfoRangeTable;
    ULONG VolatileInfoRangeTableSize;
} IMAGE_VOLATILE_METADATA, *PIMAGE_VOLATILE_METADATA;
#endif

// Note: Remove if/when added to the Windows SDK. (dmex)
#ifndef _IMAGE_VOLATILE_RVA_METADATA
typedef struct _IMAGE_VOLATILE_RVA_METADATA
{
    ULONG Rva;
} IMAGE_VOLATILE_RVA_METADATA, *PIMAGE_VOLATILE_RVA_METADATA;
#endif

// Note: Remove if/when added to the Windows SDK. (dmex)
#ifndef _IMAGE_VOLATILE_RANGE_METADATA
typedef struct _IMAGE_VOLATILE_RANGE_METADATA
{
    ULONG Rva;
    ULONG Size;
} IMAGE_VOLATILE_RANGE_METADATA, *PIMAGE_VOLATILE_RANGE_METADATA;
#endif

typedef struct _PH_IMAGE_VOLATILE_ENTRY
{
    ULONG Rva;
    ULONG Size;
} PH_IMAGE_VOLATILE_ENTRY, *PPH_IMAGE_VOLATILE_ENTRY;

typedef struct _PH_MAPPED_IMAGE_VOLATILE_METADATA
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_VOLATILE_METADATA VolatileMetadata;

    ULONG NumberOfAccessEntries;
    ULONG NumberOfRangeEntries;
    PPH_IMAGE_VOLATILE_ENTRY AccessEntries;
    PPH_IMAGE_VOLATILE_ENTRY RangeEntries;
} PH_MAPPED_IMAGE_VOLATILE_METADATA, *PPH_MAPPED_IMAGE_VOLATILE_METADATA;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageVolatileMetadata(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_VOLATILE_METADATA VolatileMetadata
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageAuthenticodeHash(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _Out_ PPH_STRING* AuthenticodeHash
    );

// Append zero bytes to the hash stream after the file regions to align the file
// size to 8 bytes when either security directory field is zero (Windows PE SIP).
#define PH_GET_IMAGE_AUTHENTICODE_PADDED 0x00000001

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageAuthenticodeHashEx(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _In_ ULONG Flags,
    _Out_ PPH_STRING* AuthenticodeHash
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageWdacHash(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _Out_ PPH_STRING* WdacHash
    );

// maphash

PHLIBAPI
NTSTATUS
NTAPI
PhGetLsHashBufferHash(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* ShortHashString,
    _Outptr_result_nullonfailure_ PPH_STRING* LongHashString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDefenderPartialCrcHashes(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length,
    _Out_writes_all_(3) PPH_STRING* PartialCrcStrings
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDefenderExtendedKCrcHashes(
    _In_reads_bytes_(Length) PUCHAR Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* ExtendedKCrcString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDefenderKCrcHashes(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_writes_all_(3) PPH_STRING* KCrcStrings,
    _Outptr_result_maybenull_ _On_failure_(_Deref_post_null_) PPH_STRING* KCrc3nString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDefenderCtphHash(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ SIZE_T Length,
    _Outptr_result_nullonfailure_ PPH_STRING* HashString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDefenderCertificateHashes(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Outptr_result_nullonfailure_ PPH_STRING* SignerHashString,
    _Outptr_result_maybenull_ _On_failure_(_Deref_post_null_) PPH_STRING* IssuerHashString
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGetMappedImageEntropy(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PFLOAT ImageEntropy,
    _Out_ PFLOAT ImageMean,
    _Out_ PFLOAT ImageVariance
    );

PHLIBAPI
ULONG
NTAPI
PhGetMappedImageCHPEVersion(
    _In_ PPH_MAPPED_IMAGE MappedImage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetRemoteMappedImageCHPEVersion(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _Out_ PULONG CHPEVersion
    );

typedef struct _PH_MAPPED_IMAGE_LOCK_PREFIX
{
    PPH_MAPPED_IMAGE MappedImage;

    ULONG NumberOfEntries;
    PULONGLONG Entries; // heap-allocated, free with PhFree
} PH_MAPPED_IMAGE_LOCK_PREFIX, *PPH_MAPPED_IMAGE_LOCK_PREFIX;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageLockPrefixTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_LOCK_PREFIX LockPrefix
    );

typedef struct _PH_MAPPED_IMAGE_ENCLAVE_CONFIG
{
    PPH_MAPPED_IMAGE MappedImage;
    PVOID EnclaveConfig; // PIMAGE_ENCLAVE_CONFIG32/64 (points into the mapped view)

    ULONG NumberOfImports;
    PIMAGE_ENCLAVE_IMPORT Imports; // points into the mapped view (NULL when none)
} PH_MAPPED_IMAGE_ENCLAVE_CONFIG, *PPH_MAPPED_IMAGE_ENCLAVE_CONFIG;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageEnclaveConfig(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_ENCLAVE_CONFIG EnclaveConfig
    );

typedef struct _PH_MAPPED_IMAGE_CHPE
{
    PPH_MAPPED_IMAGE MappedImage;
    PVOID Metadata; // PIMAGE_CHPE_METADATA_X86 / PIMAGE_ARM64EC_METADATA (points into the mapped view)
    ULONG Version;
    BOOLEAN IsArm64ec;

    // ARM64EC tables (valid when IsArm64ec; point into the mapped view)
    ULONG NumberOfCodeMapEntries;
    PIMAGE_ARM64EC_CODE_MAP_ENTRY CodeMap;
    ULONG NumberOfCodeRangeEntryPoints;
    PIMAGE_ARM64EC_CODE_RANGE_ENTRY_POINT CodeRangesToEntryPoints;
    ULONG NumberOfRedirectionEntries;
    PIMAGE_ARM64EC_REDIRECTION_ENTRY RedirectionMetadata;

    // x86 CHPE table (valid when !IsArm64ec; points into the mapped view)
    ULONG NumberOfCodeRangeEntries;
    PIMAGE_CHPE_RANGE_ENTRY CodeRanges;
} PH_MAPPED_IMAGE_CHPE, *PPH_MAPPED_IMAGE_CHPE;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageCHPE(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_CHPE Chpe
    );

typedef struct _PH_IMAGE_HOT_PATCH_RECORD
{
    ULONG BaseIndex;
    ULONG Chunk; // IMAGE_HOT_PATCH_CHUNK_* bits of the chunk that holds the record.
    ULONG NumberOfValues;
    PULONG Values; // points into the mapped view
} PH_IMAGE_HOT_PATCH_RECORD, *PPH_IMAGE_HOT_PATCH_RECORD;

typedef struct _PH_MAPPED_IMAGE_HOT_PATCH
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_HOT_PATCH_INFO Info; // points into the mapped view
    ULONG InfoSize; // Bytes of Info valid for its version.

    ULONG NumberOfBases;
    PIMAGE_HOT_PATCH_BASE* Bases; // heap-allocated, entries point into the mapped view

    ULONG NumberOfRecords;
    PPH_IMAGE_HOT_PATCH_RECORD Records; // heap-allocated
} PH_MAPPED_IMAGE_HOT_PATCH, *PPH_MAPPED_IMAGE_HOT_PATCH;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageHotPatch(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_HOT_PATCH HotPatch
    );

PHLIBAPI
VOID
NTAPI
PhFreeMappedImageHotPatch(
    _In_ PPH_MAPPED_IMAGE_HOT_PATCH HotPatch
    );

#ifndef IMAGE_HOTSWAP_ENDPOINT_INFO_V2
#define IMAGE_HOTSWAP_ENDPOINT_TABLE_SECTION ".shsept"

typedef enum _IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_CC_RETURN
{
    EndpointReturnTypeNone = 0,
    EndpointReturnTypeX0,
    EndpointReturnTypeX0_X1,
    EndpointReturnTypeX0_X2,
    EndpointReturnTypeX0_X3,
    EndpointReturnTypeQ0,
    EndpointReturnTypeQ0_Q1,
    EndpointReturnTypeQ0_Q2,
    EndpointReturnTypeQ0_Q3,
    EndpointReturnTypeX8
} IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_CC_RETURN, *PIMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_CC_RETURN;

typedef enum _IMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG
{
    EndpointParamRegNone = 0x00,
    EndpointParamRegRAX = 0x01,
    EndpointParamRegRCX = 0x02,
    EndpointParamRegRDX = 0x03,
    EndpointParamRegR8 = 0x09,
    EndpointParamRegR9 = 0x0A,
    EndpointParamRegXMM0 = 0xC8,
    EndpointParamRegXMM1 = 0xC9,
    EndpointParamRegXMM2 = 0xCA,
    EndpointParamRegXMM3 = 0xCB
} IMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG, *PIMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG;

typedef struct _IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_COMMON
{
    ULONG Version;
    ULONG Size;
} IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_COMMON, *PIMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_COMMON;

typedef struct _IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON
{
    ULONG Size; // Size of this current entry structure.
    ULONG Rva;  // RVA of the endpoint within the image.
    ULONG NameSize;
    ULONG NameOffset;
} IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON, *PIMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON;

#define IMAGE_HOTSWAP_ENDPOINT_INFO_V2 2

typedef struct _IMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2
{
    IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON Common;
    IMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG ArgRegs[4];
    ULONG ArgStackSize;
    IMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG RetReg;
    UCHAR Name[ANYSIZE_ARRAY];
} IMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2, *PIMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2;

typedef struct _IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2
{
    IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON Common;
    ULONG IntArgs;
    ULONG FloatArgs;
    ULONG ArgStackSize;
    IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_CC_RETURN ReturnType;
    UCHAR Name[ANYSIZE_ARRAY];
} IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, *PIMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2;

typedef struct _IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2
{
    IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_COMMON Common;
    ULONG Count;
} IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2, *PIMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2;
#endif

typedef struct _PH_IMAGE_HOTSWAP_ENDPOINT
{
    PIMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON Entry; // points into the mapped view
    PCSTR Name; // points into the mapped view, null-terminated
} PH_IMAGE_HOTSWAP_ENDPOINT, *PPH_IMAGE_HOTSWAP_ENDPOINT;

typedef struct _PH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS
{
    PPH_MAPPED_IMAGE MappedImage;
    PIMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2 Header; // points into the mapped view

    ULONG NumberOfEntries;
    PPH_IMAGE_HOTSWAP_ENDPOINT Entries; // heap-allocated
} PH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS, *PPH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS;

PHLIBAPI
NTSTATUS
NTAPI
PhGetMappedImageHotSwapEndpoints(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS Endpoints
    );

PHLIBAPI
VOID
NTAPI
PhFreeMappedImageHotSwapEndpoints(
    _In_ PPH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS Endpoints
    );

// ELF binary support

NTSTATUS PhInitializeMappedWslImage(
    _Out_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ PVOID ViewBase,
    _In_ SIZE_T Size
    );

ULONG64 PhGetMappedWslImageBaseAddress(
    _In_ PPH_MAPPED_IMAGE MappedWslImage
    );

typedef struct _PH_ELF_IMAGE_SECTION
{
    UINT32 Type;
    ULONGLONG Flags;
    ULONGLONG Address;
    ULONGLONG Offset;
    ULONGLONG Size;
    WCHAR Name[MAX_PATH];
} PH_ELF_IMAGE_SECTION, *PPH_ELF_IMAGE_SECTION;

BOOLEAN PhGetMappedWslImageSections(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ USHORT *NumberOfSections,
    _Out_ PPH_ELF_IMAGE_SECTION *ImageSections
    );

typedef struct _PH_ELF_IMAGE_SYMBOL_ENTRY
{
    union
    {
        BOOLEAN Flags;
        struct
        {
            BOOLEAN ImportSymbol : 1;
            BOOLEAN ExportSymbol : 1;
            BOOLEAN UnknownSymbol : 1;
            BOOLEAN Spare : 5;
        };
    };
    UCHAR TypeInfo;
    UCHAR OtherInfo;
    ULONG SectionIndex;
    ULONGLONG Address;
    ULONGLONG Size;
    WCHAR Name[MAX_PATH * 2];
    WCHAR Module[MAX_PATH * 2];
} PH_ELF_IMAGE_SYMBOL_ENTRY, *PPH_ELF_IMAGE_SYMBOL_ENTRY;

BOOLEAN PhGetMappedWslImageSymbols(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ PPH_LIST *ImageSymbols
    );

VOID PhFreeMappedWslImageSymbols(
    _In_ PPH_LIST ImageSymbols
    );

typedef struct _PH_ELF_IMAGE_DYNAMIC_ENTRY
{
    LONGLONG Tag;
    PWSTR Type;
    PPH_STRING Value;
} PH_ELF_IMAGE_DYNAMIC_ENTRY, *PPH_ELF_IMAGE_DYNAMIC_ENTRY;

BOOLEAN PhGetMappedWslImageDynamic(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ PPH_LIST *DynamicSymbols
    );

VOID PhFreeMappedWslImageDynamic(
    _In_ PPH_LIST ImageDynamic
    );

EXTERN_C_END

#include <TraceLoggingProvider.h>

#define TLG_SIGNATURE "ETW0"

#define TLG_BLOB_END 0
#define TLG_BLOB_PROVIDER 1
#define TLG_BLOB_EVENT 2 // Legacy
#define TLG_BLOB_PROVIDER3 4
#define TLG_BLOB_EVENT2 5 // Legacy
#define TLG_BLOB_EVENT_V2 6

typedef struct _PH_TLG_HEADER
{
    UCHAR Signature[4];
    USHORT Size;
    UCHAR Version;
    UCHAR Flags;
    ULONGLONG Magic;
} PH_TLG_HEADER, *PPH_TLG_HEADER;

typedef struct _PH_TLG_PROVIDER_META
{
    GUID ProviderGuid;
    GUID ProviderGroupGuid;
    PCHAR Name;
    SIZE_T NameLength;
} PH_TLG_PROVIDER_META, *PPH_TLG_PROVIDER_META;

typedef struct _PH_TLG_EVENT_META
{
    ULONG EventId;
    UCHAR Channel;
    UCHAR Level;
    UCHAR Opcode;
    ULONGLONG Keyword;
    PCHAR Name;
    SIZE_T NameLength;
} PH_TLG_EVENT_META, *PPH_TLG_EVENT_META;

// Skip variable length trace logging extensions
FORCEINLINE
BOOLEAN
PhpSkipTlgExtensions(
    _Inout_ PVOID* Address,
    _In_ PVOID EndAddress
    )
{
    UCHAR b = 0;

    do
    {
        if (!PhPtrReadBytes(Address, EndAddress, &b, sizeof(b)))
            return FALSE;

    } while (b & 0x80);

    return TRUE;
}



#endif
