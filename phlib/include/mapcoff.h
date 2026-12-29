/*
 * This file is part of System Informer.
 *
 * Read-only COFF views. All byte ranges borrow the original mapping.
 */

#ifndef PH_MAPCOFF_H
#define PH_MAPCOFF_H

EXTERN_C_START

typedef enum _PH_COFF_KIND
{
    CoffUnknown,
    CoffIndex,
    CoffSecondIndex,
    CoffNames,
    CoffObject,
    CoffBig,
    CoffImport,
    CoffAnonymous,
    CoffLtcg,
    CoffBitcode,
    CoffExternal,
    CoffBsdIndex
} PH_COFF_KIND;

typedef struct _PH_COFF_MEMBER
{
    SIZE_T Offset;
    SIZE_T DataOffset;
    SIZE_T Size;
    PBYTE Data;
    PCSTR Name;
    ULONG NameLength;
    ULONG Timestamp;
    PH_COFF_KIND Kind;
    USHORT Machine;
    USHORT Characteristics;
    PIMAGE_SECTION_HEADER Sections;
    ULONG SectionCount;
    PBYTE Symbols;
    ULONG SymbolCount;
    ULONG Stride;
    PBYTE Strings;
    ULONG StringSize;
    PCSTR ImportName;
    PCSTR Dll;
    PCSTR ExportName;
    BOOLEAN Invalid;
} PH_COFF_MEMBER, *PPH_COFF_MEMBER;

typedef struct _PH_COFF_FILE
{
    PBYTE Base;
    SIZE_T Size;
    PPH_COFF_MEMBER Members;
    ULONG Count;
    BOOLEAN Archive;
    BOOLEAN Thin;
    BOOLEAN Partial;
} PH_COFF_FILE, *PPH_COFF_FILE;

typedef struct _PH_COFF_INDEX
{
    PBYTE Offsets;
    PBYTE Indices;
    ULONG Members;
    ULONG Count;
    ULONG Width;
    PCSTR Names;
    PCSTR End;
} PH_COFF_INDEX, *PPH_COFF_INDEX;

_Success_(return)
PHLIBAPI
BOOLEAN
NTAPI
PhCoffShortImport(
    _Inout_ PPH_COFF_MEMBER Member
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCoffOpen(
    _Out_ PPH_COFF_FILE File,
    _In_reads_bytes_(Size) PVOID Base,
    _In_ SIZE_T Size
    );

PHLIBAPI
VOID
NTAPI
PhCoffClose(
    _Inout_ PPH_COFF_FILE File
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCoffIndex(
    _In_ PPH_COFF_MEMBER Member,
    _Out_ PPH_COFF_INDEX Index
    );

_Ret_maybenull_
PHLIBAPI
PPH_COFF_MEMBER
NTAPI
PhCoffLookup(
    _In_ PPH_COFF_FILE File,
    _In_ PPH_COFF_INDEX Index,
    _In_ ULONG Position
    );

_Ret_maybenull_
PHLIBAPI
PCSTR
NTAPI
PhCoffName(
    _In_ PPH_COFF_MEMBER Member,
    _In_reads_bytes_(IMAGE_SIZEOF_SHORT_NAME) PCSTR Field,
    _In_ BOOLEAN Section,
    _Out_ PULONG Length
    );

_Ret_maybenull_
PHLIBAPI
PIMAGE_RELOCATION
NTAPI
PhCoffRelocations(
    _In_ PPH_COFF_MEMBER Member,
    _In_ PIMAGE_SECTION_HEADER Section,
    _Out_ PULONG Count
    );

_Ret_maybenull_
PHLIBAPI
PBYTE
NTAPI
PhCoffSectionData(
    _In_ PPH_COFF_MEMBER Member,
    _In_ PIMAGE_SECTION_HEADER Section
    );

PHLIBAPI
ULONG
NTAPI
PhCoffDirective(
    _In_reads_bytes_(Size) PCSTR Text,
    _In_ ULONG Size,
    _Inout_ PULONG Cursor,
    _Out_ PULONG Length
    );

EXTERN_C_END

#endif
