/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010
 *
 */

#include <peview.h>
#include <mapimg.h>
#include <mapcoff.h>
#include <strsrch.h>

typedef enum _PV_LIB_TAB
{
    LibGeneral, LibMembers, LibSymbols, LibImports, LibSections, LibDirectives,
    LibRelocations, LibStrings, LibTabCount
} PV_LIB_TAB;

typedef struct _PV_LIB_ROW
{
    PPH_COFF_MEMBER Member;
    PBYTE Data;
    SIZE_T Size;
    PPH_STRING Text;
    PCWSTR Object;
    ULONG Flags;
} PV_LIB_ROW, *PPV_LIB_ROW;

typedef struct _PV_LIB_CACHE_ENTRY
{
    PPH_STRING Name;
    PPH_STRING Plain;
} PV_LIB_CACHE_ENTRY, *PPV_LIB_CACHE_ENTRY;

typedef struct _PV_LIB_PAGE
{
    PV_LIB_TAB Tab;
    PPH_COFF_FILE File;
    HWND Window;
    HWND List;
    HANDLE Thread;
    volatile LONG Cancel;
    BOOLEAN Limited;
    ULONG Count;
    ULONG Capacity;
    PPV_LIB_ROW Rows;
    PPV_LIB_ROW *Visible;
    ULONG Matches;
    ULONG Columns;
    ULONG Sort;
    BOOLEAN Reverse;
    SIZE_T Bytes;
    PPH_COFF_MEMBER Filter;
    ULONG Minimum;
    PPV_LIB_CACHE_ENTRY Cache;
    BOOLEAN HasIndex;
    PPH_STRING *Names;
} PV_LIB_PAGE, *PPV_LIB_PAGE;

typedef struct _PV_LIB_SCHEMA
{
    PCWSTR Title;
    PCWSTR Setting;
    PCWSTR Columns;
    ULONG Numeric;
} PV_LIB_SCHEMA;

typedef struct _PV_LIB_BYTES
{
    PBYTE Data;
    SIZE_T Size;
    SIZE_T Offset;
} PV_LIB_BYTES, *PPV_LIB_BYTES;

INT_PTR CALLBACK PvpLibDlgProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam);
INT_PTR CALLBACK PvpLibHexProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam);

const PV_LIB_SCHEMA PvLibSchemas[] =
{
    { L"General", L"LibGeneralColumns", L"Property|Value", 0 },
    { L"Members", L"LibMembersColumns", L"#|Name|Type|Machine|Offset|Data offset|Size|Timestamp|Sections|Symbols|Characteristics", 0x7f1 },
    { L"Symbols", L"LibSymbolsColumns", L"#|Name|Undecorated name|Member|Machine|Value|Section|Type|Storage class|Auxiliary|Offset|Source", 0x621 },
    { L"Imports", L"LibImportsColumns", L"#|DLL|Name|Undecorated name|Export name|Ordinal|Hint|Type|Name type|Machine|Member|Offset|Format", 0x861 },
    { L"Sections", L"LibSectionsColumns", L"#|Member|Name|Machine|Offset|Raw offset|Raw size|Virtual size|Relocations|Alignment|Characteristics|COMDAT|Entropy", 0x13f1 },
    { L"Directives", L"LibDirectivesColumns", L"#|Member|Directive|Value|Raw directive|Offset", 0x21 },
    { L"Relocations", L"LibRelocationsColumns", L"#|Member|Section|Address|File offset|Type|Symbol index|Symbol|Machine", 0x59 },
    { L"Strings", L"LibStringsColumns", L"#|Member|Section|Offset|Length|Encoding|String", 0x19 }
};

PCWSTR PvLibKinds[] =
{
    L"Unknown", L"Linker index", L"Second linker index", L"Longnames", L"COFF",
    L"BigObj", L"Short import", L"Anonymous", L"LTCG", L"LLVM bitcode", L"External", L"BSD index"
};

const PCWSTR PvImportTypes[] = { L"Code", L"Data", L"Constant" };
const PCWSTR PvImportNames[] = { L"Ordinal", L"Name", L"No prefix", L"Undecorate", L"Export as" };
const PCWSTR PvLibSymbolFilters[] =
{
    L"All symbols", L"Public", L"External", L"Defined", L"Undefined",
    L"Weak external", L"Static", L"Import", L"C++"
};
const PCWSTR PvLibStringFilters[] = { L"All encodings", L"ANSI", L"UTF-8", L"UTF-16LE" };

PCWSTR PvLibMachine(USHORT Machine)
{
    switch (Machine)
    {
    case IMAGE_FILE_MACHINE_I386: return L"x86";
    case IMAGE_FILE_MACHINE_AMD64: return L"AMD64";
    case IMAGE_FILE_MACHINE_ARM: return L"ARM";
    case IMAGE_FILE_MACHINE_ARMNT: return L"ARMNT";
    case IMAGE_FILE_MACHINE_ARM64: return L"ARM64";
    case IMAGE_FILE_MACHINE_ARM64EC: return L"ARM64EC";
    case IMAGE_FILE_MACHINE_ARM64X: return L"ARM64X";
    case IMAGE_FILE_MACHINE_CHPE_X86: return L"CHPE x86";
    case IMAGE_FILE_MACHINE_THUMB: return L"Thumb";
    case IMAGE_FILE_MACHINE_IA64: return L"IA64";
    default: return L"";
    }
}

VOID PvLibDecode(PWSTR Output, ULONG Capacity, PCSTR Input, ULONG Length)
{
    INT count;
    ULONG i;

    count = 0;
    if (Input && Length)
    {
        Length = min(Length, Capacity - 1);
        count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, Input, Length, Output, Capacity - 1);
        if (!count)
            count = MultiByteToWideChar(CP_ACP, 0, Input, Length, Output, Capacity - 1);
    }
    for (i = 0; i < (ULONG)count; i++)
        if (Output[i] < 32)
            Output[i] = ' ';
    Output[count] = 0;
}

VOID PvLibMemberName(PPH_COFF_MEMBER Member, PWSTR Name)
{
    if (Member->Name)
        PvLibDecode(Name, 1024, Member->Name, Member->NameLength);
    else
        PhCopyStringZ(PhGetString(PvFileName), SIZE_MAX, Name, 1024, NULL);
}

VOID PvLibField(PPH_COFF_MEMBER Member, PVOID Field, BOOLEAN Section, PWSTR Name, ULONG Capacity)
{
    PCSTR text;
    ULONG length;

    text = PhCoffName(Member, Field, Section, &length);
    PvLibDecode(Name, Capacity, text, length);
}

BOOLEAN PvLibStopped(PPV_LIB_PAGE Page)
{
    return Page->Cancel || Page->Limited;
}

// One allocation for all cells. Embedded separators are sanitized at decoding time.
VOID PvLibAdd(
    PPV_LIB_PAGE Page,
    PPH_COFF_MEMBER Member,
    PBYTE Data,
    SIZE_T Size,
    ULONG Flags,
    _Printf_format_string_ PCWSTR Format,
    ...
    )
{
    va_list args;
    PPV_LIB_ROW row;
    PPV_LIB_ROW rows;
    SIZE_T i;
    ULONG capacity;
    ULONG index;
    WCHAR name[1024];

    if (PvLibStopped(Page))
        return;
    if (Page->Bytes >= 192 * 1024 * 1024 || Page->Count >= 2097152)
    {
        Page->Limited = TRUE;
        return;
    }
    if (Page->Capacity == Page->Count)
    {
        capacity = Page->Capacity ? Page->Capacity * 2 : 64;
        rows = PhReAllocateSafe(Page->Rows, capacity * sizeof(PV_LIB_ROW));
        if (!rows)
        {
            Page->Limited = TRUE;
            return;
        }
        Page->Rows = rows;
        Page->Capacity = capacity;
    }
    row = Page->Rows + Page->Count;
    row->Object = NULL;
    if (Page->Tab == LibStrings || Page->Tab == LibRelocations || Page->Tab == LibSections)
    {
        // Large object paths can otherwise dominate the memory cost of a page.
        if (!Page->Names)
            Page->Names = PhAllocateZero(Page->File->Count * sizeof(PPH_STRING));
        index = (ULONG)(Member - Page->File->Members);
        if (!Page->Names[index])
        {
            PvLibMemberName(Member, name);
            Page->Names[index] = PhCreateString(name);
        }
        row->Object = Page->Names[index]->Buffer;
    }
    row->Member = Member;
    row->Data = Data;
    row->Size = Size;
    row->Flags = Flags;
    va_start(args, Format);
    row->Text = PhFormatString_V(Format, args);
    va_end(args);
    if (!row->Text)
    {
        Page->Limited = TRUE;
        return;
    }
    for (i = 0; i < row->Text->Length / sizeof(WCHAR); i++)
        if (row->Text->Buffer[i] == '\t')
            row->Text->Buffer[i] = 0;
    Page->Bytes += row->Text->Length + sizeof(PV_LIB_ROW) + 64;
    Page->Count++;
}

PCWSTR PvLibCell(PPV_LIB_ROW Row, ULONG Column)
{
    PCWSTR cell;
    PCWSTR end;

    if (Row->Object && Column == 1)
        return Row->Object;
    cell = Row->Text->Buffer;
    end = cell + Row->Text->Length / sizeof(WCHAR);
    while (Column--)
    {
        if (cell >= end)
            return L"";
        cell += wcslen(cell) + 1;
    }
    return cell;
}

// Each worker owns a bounded direct-mapped cache. An entry remains valid
// until the next lookup, by which time the row owns its formatted text.
PPH_STRING PvLibUndecorate(PPV_LIB_PAGE Page, PCWSTR Name)
{
    PH_STRINGREF key;
    PPV_LIB_CACHE_ENTRY entry;

    if (!PvSymbolProvider)
        return NULL;
    if (!wcschr(Name, '?'))
        return NULL;
    if (!wcsncmp(Name, L"__imp_", 6))
        Name += 6;
    PhInitializeStringRef(&key, Name);
    if (!Page->Cache)
        Page->Cache = PhAllocateZero(1024 * sizeof(PV_LIB_CACHE_ENTRY));
    entry = &Page->Cache[PhHashStringRef(&key, FALSE) % 1024];
    if (entry->Name)
    {
        if (PhEqualStringRef(&entry->Name->sr, &key, FALSE))
            return entry->Plain;
    }
    PhClearReference(&entry->Name);
    PhClearReference(&entry->Plain);
    entry->Name = PhCreateString2(&key);
    entry->Plain = PhUndecorateSymbolName(PvSymbolProvider, Name);
    return entry->Plain;
}

VOID PvLibSymbol(
    PPV_LIB_PAGE Page,
    PPH_COFF_MEMBER Member,
    PCWSTR Object,
    PCWSTR Name,
    ULONG Index,
    PBYTE Record
    )
{
    LONG section;
    USHORT type;
    UCHAR storage;
    ULONG flags;
    ULONG value;
    PCWSTR category;
    WCHAR label[256];
    WCHAR kind[48];
    PPH_STRING plain;

    flags = 0;
    if (wcschr(Name, '?'))
        flags |= 128;
    if (!wcsncmp(Name, L"__imp_", 6) || Member->Kind == CoffImport)
        flags |= 64;
    plain = PvLibUndecorate(Page, Name);
    if (!Record)
    {
        PvLibAdd(Page, Member, Member->Data, Member->Size, flags | 1,
            L"%lu\t%s\t%s\t%s\t%s\t\t\t\t\t\t0x%Ix\tLinker index",
            Index, Name, PhGetStringOrEmpty(plain), Object, PvLibMachine(Member->Machine), Member->Offset);
    }
    else
    {
        value = *(UNALIGNED ULONG *)(Record + 8);
        section = Member->Kind == CoffBig ? *(UNALIGNED LONG *)(Record + 12) : *(UNALIGNED SHORT *)(Record + 12);
        type = *(UNALIGNED USHORT *)(Record + Member->Stride - 4);
        storage = Record[Member->Stride - 2];
        flags |= section || value ? 4 : 8;
        switch (storage)
        {
        case IMAGE_SYM_CLASS_EXTERNAL: category = L"External"; flags |= 2; break;
        case IMAGE_SYM_CLASS_WEAK_EXTERNAL: category = L"Weak external"; flags |= 18; break;
        case IMAGE_SYM_CLASS_STATIC: category = L"Static"; flags |= 32; break;
        case IMAGE_SYM_CLASS_LABEL: category = L"Label"; break;
        case IMAGE_SYM_CLASS_FILE: category = L"File"; break;
        case IMAGE_SYM_CLASS_FUNCTION: category = L"Function"; break;
        case IMAGE_SYM_CLASS_SECTION: category = L"Section"; break;
        default: category = L"Other"; break;
        }
        if ((flags & 2) && (flags & 4) && !Page->HasIndex)
            flags |= 1;
        if (section > 0 && (ULONG)section <= Member->SectionCount)
            PvLibField(Member, Member->Sections[section - 1].Name, TRUE, label, RTL_NUMBER_OF(label));
        else
            PhPrintInt32(label, section);
        swprintf_s(kind, RTL_NUMBER_OF(kind), L"%s (0x%x)", ISFCN(type) ? L"Function" : L"Symbol", type);
        PvLibAdd(Page, Member, Record, Member->Stride, flags,
            L"%lu\t%s\t%s\t%s\t%s\t0x%lx\t%s\t%s\t%s (%u)\t%u\t0x%Ix\tCOFF",
            Index, Name, PhGetStringOrEmpty(plain), Object, PvLibMachine(Member->Machine), value,
            section == 0 ? (value ? L"Common" : L"Undefined") : section == -1 ? L"Absolute" :
            section == -2 ? L"Debug" : label, kind, category, storage, Record[Member->Stride - 1], Member->Offset);
    }
}

ULONG PvLibIndex(PPV_LIB_PAGE Page, PPH_COFF_INDEX Result)
{
    NTSTATUS status;
    ULONG i;
    ULONG j;
    PH_COFF_INDEX index;
    PCSTR name;
    PCSTR zero;
    PPH_COFF_MEMBER member;

    RtlZeroMemory(Result, sizeof(PH_COFF_INDEX));
    for (i = 0; i < Page->File->Count; i++)
    {
        member = Page->File->Members + i;
        if (member->Kind != CoffIndex && member->Kind != CoffSecondIndex)
            continue;

        status = PhCoffIndex(member, &index);

        if (!NT_SUCCESS(status))
            continue;

        name = index.Names;
        for (j = 0; j < index.Count && !Page->Cancel; j++)
        {
            zero = memchr(name, 0, index.End - name);
            if (!zero)
                break;
            if (!PhCoffLookup(Page->File, &index, j))
                break;
            name = zero + 1;
        }
        if (j == index.Count && index.Count)
        {
            *Result = index;
            if (index.Indices)
                break;
        }
    }
    return Result->Count;
}

int __cdecl PvLibNameCompare(const void *Left, const void *Right)
{
    return strcmp(*(PCSTR *)Left, *(PCSTR *)Right);
}

ULONG PvLibUnique(PCSTR *Names, ULONG Count)
{
    ULONG i;
    ULONG unique;

    unique = 0;
    if (Count)
    {
        qsort(Names, Count, sizeof(PCSTR), PvLibNameCompare);
        for (i = 0; i < Count; i++)
            if (!i || strcmp(Names[i - 1], Names[i]))
                unique++;
    }
    return unique;
}

VOID PvLibPublic(PPV_LIB_PAGE Page, PPH_COFF_INDEX Index)
{
    PCSTR name;
    PCSTR zero;
    PPH_COFF_MEMBER member;
    WCHAR object[1024];
    WCHAR symbol[4096];
    ULONG i;

    name = Index->Names;
    for (i = 0; i < Index->Count && !PvLibStopped(Page); i++)
    {
        zero = memchr(name, 0, Index->End - name);
        if (!zero)
            break;
        member = PhCoffLookup(Page->File, Index, i);
        if (member)
        {
            PvLibMemberName(member, object);
            PvLibDecode(symbol, RTL_NUMBER_OF(symbol), name, (ULONG)(zero - name));
            PvLibSymbol(Page, member, object, symbol, i, NULL);
        }
        name = zero + 1;
    }
}

typedef struct _PV_LIB_IMPORT
{
    WCHAR Dll[512];
    WCHAR Name[4096];
    WCHAR Export[4096];
    ULONG Hint;
    ULONG Type;
    ULONG Naming;
} PV_LIB_IMPORT, *PPV_LIB_IMPORT;

// Import descriptors can reside in a different member. Match their external
// symbol before reading a Microsoft (.idata$6) or GNU (.idata$7) DLL string.
BOOLEAN PvLibDescriptor(PPV_LIB_PAGE Page, PCWSTR Reference, PWSTR Dll)
{
    ULONG i;
    ULONG j;
    ULONG aux;
    PPH_COFF_MEMBER member;
    PIMAGE_SECTION_HEADER section;
    PBYTE record;
    PBYTE data;
    PBYTE zero;
    WCHAR symbol[1024];
    BOOLEAN descriptor;
    BOOLEAN match;

    for (i = 0; i < Page->File->Count && !Page->Cancel; i++)
    {
        member = Page->File->Members + i;
        descriptor = FALSE;
        for (j = 0; j < member->SectionCount; j++)
        {
            if (!memcmp(member->Sections[j].Name, ".idata$2", 8))
            {
                descriptor = TRUE;
                break;
            }
        }
        if (!descriptor)
            continue;
        match = FALSE;
        for (j = 0; j < member->SymbolCount; j += aux + 1)
        {
            record = member->Symbols + (SIZE_T)j * member->Stride;
            aux = record[member->Stride - 1];
            if (aux >= member->SymbolCount - j)
                break;
            if (record[member->Stride - 2] != IMAGE_SYM_CLASS_EXTERNAL)
                continue;
            PvLibField(member, record, FALSE, symbol, RTL_NUMBER_OF(symbol));
            if (!wcscmp(symbol, Reference))
            {
                match = TRUE;
                break;
            }
        }
        if (!match)
            continue;
        for (j = 0; j < member->SectionCount; j++)
        {
            section = member->Sections + j;
            if (memcmp(section->Name, ".idata$6", 8))
            {
                if (memcmp(section->Name, ".idata$7", 8))
                    continue;
            }
            data = PhCoffSectionData(member, section);
            if (!data)
                continue;
            zero = memchr(data, 0, section->SizeOfRawData);
            if (!zero || zero == data)
                continue;
            PvLibDecode(Dll, 512, (PCSTR)data, (ULONG)(zero - data));
            return TRUE;
        }
    }
    return FALSE;
}

BOOLEAN PvLibImport(PPV_LIB_PAGE Page, PPH_COFF_MEMBER Member, PPV_LIB_IMPORT Import)
{
    IMPORT_OBJECT_HEADER UNALIGNED *header;
    PIMAGE_SECTION_HEADER section;
    PBYTE data;
    PBYTE end;
    PBYTE record;
    ULONG i;
    ULONG aux;
    ULONG count;
    ULONG64 thunk;
    BOOLEAN wide;
    WCHAR symbol[4096];
    BOOLEAN slot;
    BOOLEAN byName;

    RtlZeroMemory(Import, sizeof(PV_LIB_IMPORT));
    if (Member->Kind == CoffImport)
    {
        header = (PVOID)Member->Data;
        PvLibDecode(Import->Dll, 512, Member->Dll, (ULONG)strlen(Member->Dll));
        PvLibDecode(Import->Name, 4096, Member->ImportName, (ULONG)strlen(Member->ImportName));
        if (Member->ExportName)
            PvLibDecode(Import->Export, 4096, Member->ExportName, (ULONG)strlen(Member->ExportName));
        Import->Type = header->Type;
        Import->Naming = header->NameType;
        Import->Hint = header->Ordinal;
        return TRUE;
    }

    // Long imports use an IAT slot and either a hint/name record or an ordinal thunk.
    slot = FALSE;
    byName = FALSE;
    wide = FALSE;
    thunk = 0;
    Import->Type = IMPORT_OBJECT_DATA;
    for (i = 0; i < Member->SectionCount; i++)
    {
        section = Member->Sections + i;
        data = PhCoffSectionData(Member, section);
        if (!data)
            continue;
        if (section->Characteristics & IMAGE_SCN_CNT_CODE && section->SizeOfRawData)
            Import->Type = IMPORT_OBJECT_CODE;
        if (!memcmp(section->Name, ".idata$5", 8))
        {
            if (section->SizeOfRawData != 4 && section->SizeOfRawData != 8)
                continue;
            wide = section->SizeOfRawData == 8;
            thunk = wide ? *(UNALIGNED ULONG64 *)data : *(UNALIGNED ULONG *)data;
            slot = TRUE;
            if (PhCoffRelocations(Member, section, &count))
                byName = TRUE;
        }
        if (!memcmp(section->Name, ".idata$6", 8) && section->SizeOfRawData > 3)
        {
            end = memchr(data + 2, 0, section->SizeOfRawData - 2);
            if (end && end > data + 2)
            {
                Import->Hint = *(UNALIGNED USHORT *)data;
                PvLibDecode(Import->Export, 4096, (PCSTR)data + 2, (ULONG)(end - data - 2));
            }
        }
    }
    if (!slot)
        return FALSE;
    if (thunk & (wide ? IMAGE_ORDINAL_FLAG64 : IMAGE_ORDINAL_FLAG32))
        Import->Hint = (ULONG)(thunk & 0xffff);
    else if (byName && Import->Export[0])
        Import->Naming = IMPORT_OBJECT_NAME;
    else
        return FALSE;

    for (i = 0; i < Member->SymbolCount; i += aux + 1)
    {
        record = Member->Symbols + (SIZE_T)i * Member->Stride;
        aux = record[Member->Stride - 1];
        if (aux >= Member->SymbolCount - i)
            break;
        if (record[Member->Stride - 2] != IMAGE_SYM_CLASS_EXTERNAL)
            continue;
        PvLibField(Member, record, FALSE, symbol, RTL_NUMBER_OF(symbol));
        if (!wcsncmp(symbol, L"__imp_", 6))
            PhCopyStringZ(symbol + 6, SIZE_MAX, Import->Name, 4096, NULL);
        if (!wcsncmp(symbol, L"__IMPORT_DESCRIPTOR_", 20))
        {
            if (!PvLibDescriptor(Page, symbol, Import->Dll))
                swprintf_s(Import->Dll, 512, L"%.500s.dll", symbol + 20);
        }
        else if (!wcsncmp(symbol, L"_head_", 6))
        {
            if (!PvLibDescriptor(Page, symbol, Import->Dll))
                swprintf_s(Import->Dll, 512, L"%.500s", symbol + 6);
        }
    }
    if (!Import->Dll[0] && Member->Name)
        PvLibDecode(Import->Dll, 512, Member->Name, Member->NameLength);
    if (!Import->Name[0])
        PhCopyStringZ(Import->Export, SIZE_MAX, Import->Name, 4096, NULL);
    return TRUE;
}

VOID PvLibShowImport(PPV_LIB_PAGE Page, PPH_COFF_MEMBER Member, PCWSTR Object, PPV_LIB_IMPORT Import)
{
    WCHAR number[32];
    PPH_STRING plain;

    PhPrintUInt32(number, Import->Hint);
    plain = PvLibUndecorate(Page, Import->Name);
    PvLibAdd(Page, Member, Member->Data, Member->Size, 0,
        L"%lu\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t0x%Ix\t%s",
        Page->Count + 1, Import->Dll, Import->Name, PhGetStringOrEmpty(plain), Import->Export,
        Import->Naming ? L"" : number, Import->Naming ? number : L"", PvImportTypes[Import->Type],
        PvImportNames[Import->Naming], PvLibMachine(Member->Machine), Object, Member->Offset,
        Member->Kind == CoffImport ? L"Short" : L"Long");
}

#define PV_LIB_INFO(Format, ...) PvLibAdd(Page, NULL, NULL, 0, 0, Format, __VA_ARGS__)

VOID PvLibGeneral(PPV_LIB_PAGE Page, PPH_COFF_INDEX Index)
{
    PPH_COFF_FILE file;
    PPH_COFF_MEMBER m;
    PV_LIB_IMPORT entry;
    ULONG i;
    ULONG j;
    ULONG count;
    ULONG objects;
    ULONG imports;
    ULONG longImports;
    ULONG unknown;
    ULONG dllCount;
    ULONG indexes;
    ULONG longCount;
    PPH_STRING *longNames;
    BOOLEAN found;
    SIZE_T names;
    ULONG64 sections;
    ULONG64 relocations;
    PCSTR *strings;
    PCSTR name;
    PPH_STRING formatted;
    PPH_STRING hash;
    PH_HASH_CONTEXT context;
    NTSTATUS status;
    WCHAR machines[256];
    BOOLEAN seen[65536];
    ULONG machine;
    PCWSTR format;
    BOOLEAN hasCode;
    BOOLEAN descriptor;

    file = Page->File;
    objects = imports = longImports = unknown = indexes = dllCount = 0;
    sections = relocations = names = 0;
    machines[0] = 0;
    RtlZeroMemory(seen, sizeof(seen));
    hasCode = FALSE;
    strings = PhAllocateSafe(sizeof(PCSTR) * ((SIZE_T)file->Count + 1));
    longNames = PhAllocateZero(1024 * sizeof(PPH_STRING));
    longCount = 0;
    for (i = 0; i < file->Count && !Page->Cancel; i++)
    {
        m = file->Members + i;
        if (*PvLibMachine(m->Machine))
        {
            machine = m->Machine;
            if (!seen[machine])
            {
                seen[machine] = TRUE;
                if (machines[0])
                    wcscat_s(machines, RTL_NUMBER_OF(machines), L", ");
                wcscat_s(machines, RTL_NUMBER_OF(machines), PvLibMachine(m->Machine));
            }
        }
        if (m->Kind == CoffIndex || m->Kind == CoffSecondIndex)
            indexes++;
        if (m->Kind == CoffNames)
            names = m->Size;
        if (m->Kind == CoffUnknown || m->Invalid)
            unknown++;
        if (m->Kind == CoffImport)
        {
            imports++;
            if (strings)
                strings[dllCount++] = m->Dll;
            continue;
        }
        if (m->Kind != CoffObject && m->Kind != CoffBig)
            continue;
        objects++;
        sections += m->SectionCount;
        descriptor = FALSE;
        for (j = 0; j < m->SectionCount && !Page->Cancel; j++)
        {
            if (!memcmp(m->Sections[j].Name, ".idata$", 7))
                descriptor = TRUE;
            PhCoffRelocations(m, m->Sections + j, &count);
            relocations += count;
        }
        if (!descriptor)
            hasCode = TRUE;
        else if (PvLibImport(Page, m, &entry))
        {
            longImports++;
            found = FALSE;
            for (j = 0; j < longCount; j++)
            {
                if (!_wcsicmp(longNames[j]->Buffer, entry.Dll))
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found && longCount < 1024 && entry.Dll[0])
                longNames[longCount++] = PhCreateString(entry.Dll);
        }
    }
    format = file->Thin ? L"Thin archive" : !file->Archive ? PvLibKinds[file->Members->Kind] :
        Index->Indices ? L"Microsoft COFF archive" : L"Archive (ar)";
    PV_LIB_INFO(L"File\t%s", PhGetString(PvFileName));
    PV_LIB_INFO(L"Format\t%s", format);
    PV_LIB_INFO(L"Library type\t%s", !file->Archive ? L"Standalone" : imports || longImports ?
        (hasCode ? L"Mixed" : L"Import") : objects ? L"Static" : L"Unknown");
    formatted = PhFormatSize(file->Size, ULONG_MAX);
    PV_LIB_INFO(L"File size\t%s (%Iu bytes)", PhGetString(formatted), file->Size);
    PhDereferenceObject(formatted);
    PV_LIB_INFO(L"Machine\t%s", machines);
    PV_LIB_INFO(L"Members\t%lu", file->Count);
    PV_LIB_INFO(L"COFF objects\t%lu", objects);
    PV_LIB_INFO(L"Short imports\t%lu", imports);
    PV_LIB_INFO(L"Long imports\t%lu", longImports);
    if (strings)
    {
        count = PvLibUnique(strings, dllCount);
        for (i = 0; i < longCount; i++)
        {
            found = FALSE;
            for (j = 0; j < dllCount; j++)
            {
                PvLibDecode(entry.Dll, RTL_NUMBER_OF(entry.Dll), strings[j], (ULONG)strlen(strings[j]));
                if (!_wcsicmp(entry.Dll, longNames[i]->Buffer))
                {
                    found = TRUE;
                    break;
                }
            }
            if (!found)
                count++;
        }
        PV_LIB_INFO(L"Distinct import DLLs\t%lu%s", count, longCount == 1024 ? L" or more" : L"");
        PhFree(strings);
    }
    for (i = 0; i < longCount; i++)
        PhDereferenceObject(longNames[i]);
    PhFree(longNames);
    PV_LIB_INFO(L"Indexed symbols\t%lu", Index->Count);
    if (Index->Count && Index->Count <= 2097152)
    {
        strings = PhAllocateSafe(sizeof(PCSTR) * Index->Count);
        if (strings)
        {
            name = Index->Names;
            for (i = 0; i < Index->Count; i++)
            {
                strings[i] = name;
                name += strlen(name) + 1;
            }
            PV_LIB_INFO(L"Unique indexed symbols\t%lu", PvLibUnique(strings, Index->Count));
            PhFree(strings);
        }
    }
    PV_LIB_INFO(L"Sections\t%llu", sections);
    PV_LIB_INFO(L"Relocations\t%llu", relocations);
    PV_LIB_INFO(L"Linker indexes\t%lu", indexes);
    PV_LIB_INFO(L"Longnames\t%Iu bytes", names);
    PV_LIB_INFO(L"Unknown or invalid members\t%lu", unknown);
    PV_LIB_INFO(L"Archive structure\t%s", file->Partial ? L"Incomplete or invalid" : L"Parsed");
    if (Page->Cancel)
        return;
    status = PhInitializeHash(&context, Sha256HashAlgorithm);
    if (NT_SUCCESS(status))
    {
        status = PhUpdateHash(&context, file->Base, file->Size);
        if (NT_SUCCESS(status))
        {
            status = PhFinalHashString(&context, &hash);
            if (NT_SUCCESS(status))
            {
                PV_LIB_INFO(L"SHA-256\t%s", hash->Buffer);
                PhDereferenceObject(hash);
            }
        }
    }
}

PCWSTR PvLibRelocName(USHORT Machine, USHORT Type)
{
    switch (Machine)
    {
    case IMAGE_FILE_MACHINE_I386:
        switch (Type)
        {
        case IMAGE_REL_I386_ABSOLUTE: return L"ABSOLUTE";
        case IMAGE_REL_I386_DIR16: return L"DIR16";
        case IMAGE_REL_I386_REL16: return L"REL16";
        case IMAGE_REL_I386_DIR32: return L"DIR32";
        case IMAGE_REL_I386_DIR32NB: return L"DIR32NB";
        case IMAGE_REL_I386_SEG12: return L"SEG12";
        case IMAGE_REL_I386_SECTION: return L"SECTION";
        case IMAGE_REL_I386_SECREL: return L"SECREL";
        case IMAGE_REL_I386_TOKEN: return L"TOKEN";
        case IMAGE_REL_I386_SECREL7: return L"SECREL7";
        case IMAGE_REL_I386_REL32: return L"REL32";
        }
        break;
    case IMAGE_FILE_MACHINE_AMD64:
        switch (Type)
        {
        case IMAGE_REL_AMD64_ABSOLUTE: return L"ABSOLUTE";
        case IMAGE_REL_AMD64_ADDR64: return L"ADDR64";
        case IMAGE_REL_AMD64_ADDR32: return L"ADDR32";
        case IMAGE_REL_AMD64_ADDR32NB: return L"ADDR32NB";
        case IMAGE_REL_AMD64_REL32: return L"REL32";
        case IMAGE_REL_AMD64_REL32_1: return L"REL32_1";
        case IMAGE_REL_AMD64_REL32_2: return L"REL32_2";
        case IMAGE_REL_AMD64_REL32_3: return L"REL32_3";
        case IMAGE_REL_AMD64_REL32_4: return L"REL32_4";
        case IMAGE_REL_AMD64_REL32_5: return L"REL32_5";
        case IMAGE_REL_AMD64_SECTION: return L"SECTION";
        case IMAGE_REL_AMD64_SECREL: return L"SECREL";
        case IMAGE_REL_AMD64_SECREL7: return L"SECREL7";
        case IMAGE_REL_AMD64_TOKEN: return L"TOKEN";
        case IMAGE_REL_AMD64_SREL32: return L"SREL32";
        case IMAGE_REL_AMD64_PAIR: return L"PAIR";
        case IMAGE_REL_AMD64_SSPAN32: return L"SSPAN32";
        case IMAGE_REL_AMD64_EHANDLER: return L"EHANDLER";
        case IMAGE_REL_AMD64_IMPORT_BR: return L"IMPORT_BR";
        case IMAGE_REL_AMD64_IMPORT_CALL: return L"IMPORT_CALL";
        case IMAGE_REL_AMD64_CFG_BR: return L"CFG_BR";
        case IMAGE_REL_AMD64_CFG_BR_REX: return L"CFG_BR_REX";
        case IMAGE_REL_AMD64_CFG_CALL: return L"CFG_CALL";
        case IMAGE_REL_AMD64_INDIR_BR: return L"INDIR_BR";
        case IMAGE_REL_AMD64_INDIR_BR_REX: return L"INDIR_BR_REX";
        case IMAGE_REL_AMD64_INDIR_CALL: return L"INDIR_CALL";
        case IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_FIRST: return L"INDIR_BR_SWITCHTABLE_FIRST";
        case IMAGE_REL_AMD64_INDIR_BR_SWITCHTABLE_LAST: return L"INDIR_BR_SWITCHTABLE_LAST";
        }
        break;
    case IMAGE_FILE_MACHINE_ARMNT:
    case IMAGE_FILE_MACHINE_ARM:
        switch (Type)
        {
        case IMAGE_REL_ARM_ABSOLUTE: return L"ABSOLUTE";
        case IMAGE_REL_ARM_ADDR32: return L"ADDR32";
        case IMAGE_REL_ARM_ADDR32NB: return L"ADDR32NB";
        case IMAGE_REL_ARM_BRANCH24: return L"BRANCH24";
        case IMAGE_REL_ARM_BRANCH11: return L"BRANCH11";
        case IMAGE_REL_ARM_TOKEN: return L"TOKEN";
        case IMAGE_REL_ARM_GPREL12: return L"GPREL12";
        case IMAGE_REL_ARM_GPREL7: return L"GPREL7";
        case IMAGE_REL_ARM_BLX24: return L"BLX24";
        case IMAGE_REL_ARM_BLX11: return L"BLX11";
        case IMAGE_REL_ARM_SECTION: return L"SECTION";
        case IMAGE_REL_ARM_SECREL: return L"SECREL";
        case IMAGE_REL_ARM_MOV32A: return L"MOV32A";
        case IMAGE_REL_ARM_MOV32T: return L"MOV32T";
        case IMAGE_REL_ARM_BRANCH20T: return L"BRANCH20T";
        case IMAGE_REL_ARM_BRANCH24T: return L"BRANCH24T";
        case IMAGE_REL_ARM_BLX23T: return L"BLX23T";
        }
        break;
    case IMAGE_FILE_MACHINE_ARM64EC:
    case IMAGE_FILE_MACHINE_ARM64X:
    case IMAGE_FILE_MACHINE_ARM64:
        switch (Type)
        {
        case IMAGE_REL_ARM64_ABSOLUTE: return L"ABSOLUTE";
        case IMAGE_REL_ARM64_ADDR32: return L"ADDR32";
        case IMAGE_REL_ARM64_ADDR32NB: return L"ADDR32NB";
        case IMAGE_REL_ARM64_BRANCH26: return L"BRANCH26";
        case IMAGE_REL_ARM64_PAGEBASE_REL21: return L"PAGEBASE_REL21";
        case IMAGE_REL_ARM64_REL21: return L"REL21";
        case IMAGE_REL_ARM64_PAGEOFFSET_12A: return L"PAGEOFFSET_12A";
        case IMAGE_REL_ARM64_PAGEOFFSET_12L: return L"PAGEOFFSET_12L";
        case IMAGE_REL_ARM64_SECREL: return L"SECREL";
        case IMAGE_REL_ARM64_SECREL_LOW12A: return L"SECREL_LOW12A";
        case IMAGE_REL_ARM64_SECREL_HIGH12A: return L"SECREL_HIGH12A";
        case IMAGE_REL_ARM64_SECREL_LOW12L: return L"SECREL_LOW12L";
        case IMAGE_REL_ARM64_TOKEN: return L"TOKEN";
        case IMAGE_REL_ARM64_SECTION: return L"SECTION";
        case IMAGE_REL_ARM64_ADDR64: return L"ADDR64";
        case IMAGE_REL_ARM64_BRANCH19: return L"BRANCH19";
        }
        break;
    case IMAGE_FILE_MACHINE_IA64:
        switch (Type)
        {
        case IMAGE_REL_IA64_ABSOLUTE: return L"ABSOLUTE";
        case IMAGE_REL_IA64_IMM14: return L"IMM14";
        case IMAGE_REL_IA64_IMM22: return L"IMM22";
        case IMAGE_REL_IA64_IMM64: return L"IMM64";
        case IMAGE_REL_IA64_DIR32: return L"DIR32";
        case IMAGE_REL_IA64_DIR64: return L"DIR64";
        case IMAGE_REL_IA64_PCREL21B: return L"PCREL21B";
        case IMAGE_REL_IA64_PCREL21M: return L"PCREL21M";
        case IMAGE_REL_IA64_PCREL21F: return L"PCREL21F";
        case IMAGE_REL_IA64_GPREL22: return L"GPREL22";
        case IMAGE_REL_IA64_LTOFF22: return L"LTOFF22";
        case IMAGE_REL_IA64_SECTION: return L"SECTION";
        case IMAGE_REL_IA64_SECREL22: return L"SECREL22";
        case IMAGE_REL_IA64_SECREL64I: return L"SECREL64I";
        case IMAGE_REL_IA64_SECREL32: return L"SECREL32";
        case IMAGE_REL_IA64_DIR32NB: return L"DIR32NB";
        case IMAGE_REL_IA64_SREL14: return L"SREL14";
        case IMAGE_REL_IA64_SREL22: return L"SREL22";
        case IMAGE_REL_IA64_SREL32: return L"SREL32";
        case IMAGE_REL_IA64_UREL32: return L"UREL32";
        case IMAGE_REL_IA64_PCREL60X: return L"PCREL60X";
        case IMAGE_REL_IA64_PCREL60B: return L"PCREL60B";
        case IMAGE_REL_IA64_PCREL60F: return L"PCREL60F";
        case IMAGE_REL_IA64_PCREL60I: return L"PCREL60I";
        case IMAGE_REL_IA64_PCREL60M: return L"PCREL60M";
        case IMAGE_REL_IA64_IMMGPREL64: return L"IMMGPREL64";
        case IMAGE_REL_IA64_TOKEN: return L"TOKEN";
        case IMAGE_REL_IA64_GPREL32: return L"GPREL32";
        case IMAGE_REL_IA64_ADDEND: return L"ADDEND";
        }
        break;
    }
    return L"Unknown";
}

VOID PvLibDirectives(PPV_LIB_PAGE Page, PPH_COFF_MEMBER Member, PCWSTR Object, PBYTE Data, ULONG Size)
{
    ULONG cursor;
    ULONG start;
    ULONG length;
    WCHAR text[4096];
    PWSTR value;

    cursor = 0;
    while (cursor < Size && !PvLibStopped(Page))
    {
        start = PhCoffDirective((PCSTR)Data, Size, &cursor, &length);
        if (!length)
            break;
        PvLibDecode(text, RTL_NUMBER_OF(text), (PCSTR)Data + start, length);
        value = wcschr(text, ':');
        PvLibAdd(Page, Member, Data + start, length, 0, L"%lu\t%s\t%.*s\t%s\t%s\t0x%Ix",
            Page->Count + 1, Object, value ? (INT)(value - text) : (INT)wcslen(text),
            text, value ? value + 1 : L"", text, (SIZE_T)(Data + start - Page->File->Base));
    }
}

typedef struct _PV_LIB_SCAN
{
    PPV_LIB_PAGE Page;
    ULONG Next;
    PPH_COFF_MEMBER Member;
    SIZE_T LastEnd;
    ULONG LastEncoding;
} PV_LIB_SCAN, *PPV_LIB_SCAN;

NTSTATUS NTAPI PvLibNextBuffer(PVOID *Buffer, PSIZE_T Length, PVOID Context)
{
    PPV_LIB_SCAN scan;
    PPH_COFF_MEMBER member;

    scan = Context;
    *Length = 0;
    *Buffer = NULL;
    while (scan->Next < scan->Page->File->Count && !PvLibStopped(scan->Page))
    {
        member = scan->Page->File->Members + scan->Next++;
        if (!member->Data || !member->Size)
            continue;
        scan->Member = member;
        scan->LastEnd = 0;
        *Buffer = member->Data;
        *Length = member->Size;
        break;
    }
    return STATUS_SUCCESS;
}

BOOLEAN NTAPI PvLibFoundString(PPH_STRING_SEARCH_RESULT Result, PVOID Context)
{
    PPV_LIB_SCAN scan;
    PPH_COFF_MEMBER member;
    PIMAGE_SECTION_HEADER section;
    SIZE_T start;
    SIZE_T length;
    ULONG i;
    ULONG encoding;
    WCHAR name[256];
    WCHAR text[4096];

    scan = Context;
    member = scan->Member;
    if (PvLibStopped(scan->Page))
        return TRUE;
    start = (PBYTE)Result->Address - member->Data;
    if (start > member->Size || Result->Length > member->Size - start)
        return FALSE;
    encoding = 1u << Result->Encoding;
    if (scan->LastEncoding == encoding && start < scan->LastEnd)
        return FALSE;
    scan->LastEncoding = encoding;
    scan->LastEnd = start + Result->Length;
    length = min(Result->String.Length / sizeof(WCHAR), RTL_NUMBER_OF(text) - 1);
    for (i = 0; i < length; i++)
        text[i] = Result->String.Buffer[i] < 32 ? ' ' : Result->String.Buffer[i];
    text[length] = 0;
    name[0] = 0;
    for (i = 0; i < member->SectionCount; i++)
    {
        section = member->Sections + i;
        if (start >= section->PointerToRawData && start - section->PointerToRawData < section->SizeOfRawData)
        {
            if (PhCoffSectionData(member, section))
            {
                PvLibField(member, section->Name, TRUE, name, RTL_NUMBER_OF(name));
                break;
            }
        }
    }
    PvLibAdd(scan->Page, member, Result->Address, Result->Length, encoding,
        L"%lu\t%s\t%s\t0x%Ix\t%Iu\t%s\t%s", scan->Page->Count + 1, L"", name,
        member->DataOffset + start, Result->String.Length / sizeof(WCHAR),
        encoding == 4 ? L"UTF-16LE" : encoding == 2 ? L"UTF-8" : L"ANSI", text);
    return PvLibStopped(scan->Page);
}

VOID PvLibSections(PPV_LIB_PAGE Page, PPH_COFF_MEMBER Member, PCWSTR Object)
{
    ULONG i;
    ULONG j;
    ULONG count;
    ULONG symbol;
    ULONG aux;
    ULONG alignment;
    PIMAGE_SECTION_HEADER section;
    PIMAGE_RELOCATION records;
    PBYTE data;
    PBYTE record;
    PBYTE selections;
    WCHAR name[256];
    WCHAR target[4096];
    WCHAR offset[32];
    WCHAR entropy[32];
    FLOAT bits;
    PCWSTR selection;

    selections = NULL;
    if (Page->Tab == LibSections && Member->SectionCount && Member->SectionCount < 16777216)
    {
        selections = PhAllocateZero(Member->SectionCount);
        for (j = 0; j < Member->SymbolCount && !Page->Cancel; j += aux + 1)
        {
            record = Member->Symbols + (SIZE_T)j * Member->Stride;
            aux = record[Member->Stride - 1];
            if (aux >= Member->SymbolCount - j)
                break;
            if (!aux || record[Member->Stride - 2] != IMAGE_SYM_CLASS_STATIC)
                continue;
            symbol = Member->Kind == CoffBig ? *(UNALIGNED ULONG *)(record + 12) : *(UNALIGNED USHORT *)(record + 12);
            if (symbol && symbol <= Member->SectionCount)
                selections[symbol - 1] = record[Member->Stride + 14];
        }
    }
    for (i = 0; i < Member->SectionCount && !PvLibStopped(Page); i++)
    {
        section = Member->Sections + i;
        data = PhCoffSectionData(Member, section);
        PvLibField(Member, section->Name, TRUE, name, RTL_NUMBER_OF(name));
        if (Page->Tab == LibDirectives)
        {
            if (data && !wcscmp(name, L".drectve"))
                PvLibDirectives(Page, Member, Object, data, section->SizeOfRawData);
            continue;
        }
        records = PhCoffRelocations(Member, section, &count);
        if (Page->Tab == LibRelocations)
        {
            for (j = 0; j < count && !PvLibStopped(Page); j++)
            {
                symbol = records[j].SymbolTableIndex;
                target[0] = 0;
                if (symbol < Member->SymbolCount)
                    PvLibField(Member, Member->Symbols + (SIZE_T)symbol * Member->Stride, FALSE, target, RTL_NUMBER_OF(target));
                offset[0] = 0;
                if (data && records[j].VirtualAddress < section->SizeOfRawData)
                    swprintf_s(offset, RTL_NUMBER_OF(offset), L"0x%Ix",
                        Member->DataOffset + section->PointerToRawData + records[j].VirtualAddress);
                PvLibAdd(Page, Member, (PBYTE)&records[j], sizeof(IMAGE_RELOCATION), 0,
                    L"%lu\t%s\t%s\t0x%lx\t%s\t%s (0x%x)\t%lu\t%s\t%s", j, L"", name,
                    records[j].VirtualAddress, offset, PvLibRelocName(Member->Machine, records[j].Type),
                    records[j].Type, symbol, target, PvLibMachine(Member->Machine));
            }
            continue;
        }
        alignment = (section->Characteristics & IMAGE_SCN_ALIGN_MASK) >> 20;
        entropy[0] = offset[0] = 0;
        if (data)
        {
            swprintf_s(offset, RTL_NUMBER_OF(offset), L"0x%Ix", Member->DataOffset + section->PointerToRawData);
            if (section->SizeOfRawData)
            {
                if (PhCalculateEntropy(data, section->SizeOfRawData, &bits, NULL, NULL))
                    swprintf_s(entropy, RTL_NUMBER_OF(entropy), L"%.4f", bits);
            }
        }
        selection = L"";
        if (section->Characteristics & IMAGE_SCN_LNK_COMDAT)
        {
            switch (selections ? selections[i] : 0)
            {
            case 1: selection = L"No duplicates"; break;
            case 2: selection = L"Any"; break;
            case 3: selection = L"Same size"; break;
            case 4: selection = L"Exact match"; break;
            case 5: selection = L"Associative"; break;
            case 6: selection = L"Largest"; break;
            case 7: selection = L"Newest"; break;
            default: selection = L"Yes"; break;
            }
        }
        PvLibAdd(Page, Member, data, section->SizeOfRawData, 0,
            L"%lu\t%s\t%s\t%s\t%s\t0x%lx\t%lu\t%lu\t%lu\t%lu\t0x%08lx %s%s%s%s%s%s\t%s\t%s",
            i + 1, L"", name, PvLibMachine(Member->Machine), offset, section->PointerToRawData,
            section->SizeOfRawData, section->Misc.VirtualSize, count, alignment ? 1u << (alignment - 1) : 0,
            section->Characteristics, section->Characteristics & IMAGE_SCN_MEM_READ ? L"R" : L"",
            section->Characteristics & IMAGE_SCN_MEM_WRITE ? L"W" : L"",
            section->Characteristics & IMAGE_SCN_MEM_EXECUTE ? L"X" : L"",
            section->Characteristics & IMAGE_SCN_CNT_CODE ? L" Code" : L"",
            section->Characteristics & IMAGE_SCN_CNT_INITIALIZED_DATA ? L" Data" : L"",
            section->Characteristics & IMAGE_SCN_CNT_UNINITIALIZED_DATA ? L" BSS" : L"", selection, entropy);
    }
    if (selections)
        PhFree(selections);
}

NTSTATUS NTAPI PvLibWorker(PVOID Parameter)
{
    PPV_LIB_PAGE page;
    PPH_COFF_MEMBER m;
    PH_COFF_INDEX index;
    PV_LIB_IMPORT entry;
    WCHAR object[1024];
    WCHAR symbol[4096];
    ULONG i;
    ULONG j;
    ULONG aux;
    PBYTE record;
    PV_LIB_SCAN scan;

    page = Parameter;
    if (page->Tab == LibStrings)
    {
        RtlZeroMemory(&scan, sizeof(scan));
        scan.Page = page;
        return PhSearchStrings(page->Minimum, TRUE, PvLibNextBuffer, PvLibFoundString, &scan);
    }
    if (page->Tab == LibGeneral || page->Tab == LibSymbols)
        page->HasIndex = PvLibIndex(page, &index) != 0;
    if (page->Tab == LibGeneral)
    {
        PvLibGeneral(page, &index);
        return STATUS_SUCCESS;
    }
    if (page->Tab == LibSymbols)
        PvLibPublic(page, &index);
    for (i = 0; i < page->File->Count && !PvLibStopped(page); i++)
    {
        m = page->File->Members + i;
        PvLibMemberName(m, object);
        switch (page->Tab)
        {
        case LibMembers:
            PvLibAdd(page, m, m->Data, m->Size, 0,
                L"%lu\t%s\t%s%s\t%s\t0x%Ix\t0x%Ix\t%Iu\t%lu\t%lu\t%lu\t0x%04x",
                i + 1, object, PvLibKinds[m->Kind], m->Invalid ? L" (invalid)" : L"",
                PvLibMachine(m->Machine), m->Offset, m->DataOffset, m->Size, m->Timestamp,
                m->SectionCount, m->SymbolCount, m->Characteristics);
            break;
        case LibSymbols:
            for (j = 0; j < m->SymbolCount && !PvLibStopped(page); j += aux + 1)
            {
                record = m->Symbols + (SIZE_T)j * m->Stride;
                aux = record[m->Stride - 1];
                if (aux >= m->SymbolCount - j)
                    break;
                PvLibField(m, record, FALSE, symbol, RTL_NUMBER_OF(symbol));
                PvLibSymbol(page, m, object, symbol, j, record);
            }
            break;
        case LibImports:
            if (PvLibImport(page, m, &entry))
                PvLibShowImport(page, m, object, &entry);
            break;
        default:
            PvLibSections(page, m, object);
            break;
        }
    }
    return STATUS_SUCCESS;
}

int __cdecl PvLibCompare(void *Context, const void *Left, const void *Right)
{
    PPV_LIB_PAGE page;
    PCWSTR a;
    PCWSTR b;
    INT order;
    ULONG64 first;
    ULONG64 second;

    page = Context;
    a = PvLibCell(*(PPV_LIB_ROW *)Left, page->Sort);
    b = PvLibCell(*(PPV_LIB_ROW *)Right, page->Sort);
    if (PvLibSchemas[page->Tab].Numeric & (1u << page->Sort))
    {
        if (page->Tab == LibSections && page->Sort == 12)
        {
            first = (ULONG64)(wcstod(a, NULL) * 10000);
            second = (ULONG64)(wcstod(b, NULL) * 10000);
        }
        else
        {
            first = _wcstoui64(a, NULL, 0);
            second = _wcstoui64(b, NULL, 0);
        }
        order = (first > second) - (first < second);
    }
    else
        order = _wcsicmp(a, b);
    return page->Reverse ? -order : order;
}

VOID PvLibFilter(PPV_LIB_PAGE Page)
{
    ULONG i;
    ULONG j;
    ULONG mask;
    ULONG choice;
    ULONG minimum;
    PPV_LIB_ROW row;
    PH_STRINGREF field;
    WCHAR query[512];
    WCHAR caption[256];

    if (Page->Thread || !Page->Window)
        return;
    GetDlgItemText(Page->Window, IDC_SEARCH, query, RTL_NUMBER_OF(query));
    choice = (ULONG)SendDlgItemMessage(Page->Window, IDC_FILTER, CB_GETCURSEL, 0, 0);
    mask = choice && choice <= 8 ? 1u << (choice - 1) : 0;
    minimum = GetDlgItemInt(Page->Window, IDC_MINIMUMLENGTH, NULL, FALSE);
    if (Page->Tab == LibStrings && minimum && minimum != Page->Minimum)
    {
        Page->Minimum = minimum;
        Page->Matches = 0;
        ListView_SetItemCount(Page->List, 0);
        for (i = 0; i < Page->Count; i++)
            PhDereferenceObject(Page->Rows[i].Text);
        Page->Count = 0;
        Page->Bytes = 0;
        Page->Limited = FALSE;
        if (Page->Visible)
        {
            PhFree(Page->Visible);
            Page->Visible = NULL;
        }
        SetDlgItemText(Page->Window, IDC_TEXT, L"Loading...");
        Page->Thread = PhCreateThread(0, PvLibWorker, Page);
        if (Page->Thread)
            SetTimer(Page->Window, 1, 75, NULL);
        else
            SetDlgItemText(Page->Window, IDC_TEXT, L"Unable to start enumeration.");
        return;
    }
    Page->Matches = 0;
    ListView_SetItemState(Page->List, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCount(Page->List, 0);
    for (i = 0; i < Page->Count; i++)
    {
        row = Page->Rows + i;
        if (Page->Filter && Page->Filter != row->Member)
            continue;
        if (mask && !(row->Flags & mask))
            continue;
        if (*query)
        {
            for (j = 0; j < Page->Columns; j++)
            {
                PhInitializeStringRef(&field, PvLibCell(row, j));
                if (PhFindStringInStringRefZ(&field, query, TRUE) != SIZE_MAX)
                    break;
            }
            if (j == Page->Columns)
                continue;
        }
        Page->Visible[Page->Matches++] = row;
    }
    if (Page->Sort < Page->Columns && Page->Matches > 1)
        qsort_s(Page->Visible, Page->Matches, sizeof(PPV_LIB_ROW), PvLibCompare, Page);
    ListView_SetItemCount(Page->List, Page->Matches);
    swprintf_s(caption, RTL_NUMBER_OF(caption), L"%lu of %lu%s%s%s", Page->Matches, Page->Count,
        Page->Filter ? L"   |   Member filter (right-click to clear)" : L"",
        Page->Limited ? L"   |   Display limit reached" : L"",
        Page->Tab == LibStrings ? L"   |   Minimum length at top right" : L"");
    SetDlgItemText(Page->Window, IDC_TEXT, caption);
}

VOID PvLibCopy(PPV_LIB_PAGE Page, LONG Column)
{
    PH_STRING_BUILDER builder;
    PPH_STRING text;
    LONG i;
    ULONG j;

    PhInitializeStringBuilder(&builder, 1024);
    i = -1;
    while ((i = ListView_GetNextItem(Page->List, i, LVNI_SELECTED)) != -1)
    {
        if ((ULONG)i >= Page->Matches)
            break;
        if (Column >= 0)
            PhAppendStringBuilder2(&builder, PvLibCell(Page->Visible[i], Column));
        else
        {
            for (j = 0; j < Page->Columns; j++)
            {
                if (j)
                    PhAppendCharStringBuilder(&builder, '\t');
                PhAppendStringBuilder2(&builder, PvLibCell(Page->Visible[i], j));
            }
        }
        PhAppendStringBuilder2(&builder, L"\r\n");
        if (builder.String->Length > 64 * 1024 * 1024)
        {
            PhDeleteStringBuilder(&builder);
            PhShowError(Page->Window, L"%s", L"Select fewer rows to copy.");
            return;
        }
    }
    text = PhFinalStringBuilderString(&builder);
    PhSetClipboardString(Page->Window, &text->sr);
    PhDereferenceObject(text);
}

VOID PvLibSave(HWND Window, PPV_LIB_ROW Row)
{
    PVOID dialog;
    PPH_STRING path;
    HANDLE handle;
    SIZE_T done;
    ULONG written;
    ULONG length;
    BOOLEAN success;

    dialog = PhCreateSaveFileDialog();
    if (!dialog)
        return;
    PhSetFileDialogFileName(dialog, L"data.bin");
    if (PhShowFileDialog(Window, dialog))
    {
        path = PhGetFileDialogFileName(dialog);
        if (path)
        {
            handle = CreateFile(path->Buffer, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (handle != INVALID_HANDLE_VALUE)
            {
                done = 0;
                while (done < Row->Size)
                {
                    length = (ULONG)min(Row->Size - done, 1048576);
                    success = !!WriteFile(handle, Row->Data + done, length, &written, NULL);
                    if (!success || !written)
                        break;
                    done += written;
                }
                CloseHandle(handle);
                if (done != Row->Size)
                    PhShowError(Window, L"The output is incomplete. Only %Iu bytes were saved.", done);
            }
            else
                PhShowError(Window, L"%s", L"Unable to create the file. Choose a new filename.");
            PhDereferenceObject(path);
        }
    }
    PhFreeFileDialog(dialog);
}

INT_PTR CALLBACK PvpLibHexProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
    PPV_LIB_BYTES bytes;
    HWND list;
    NMLVDISPINFO *info;
    SIZE_T position;
    ULONG i;
    ULONG length;
    WCHAR text[96];

    list = GetDlgItem(Window, IDC_LIST);
    if (Message == WM_INITDIALOG)
    {
        bytes = (PPV_LIB_BYTES)LParam;
        PhSetWindowContext(Window, ULONG_MAX, bytes);
        PhSetListViewStyle(list, TRUE, TRUE);
        PhAddListViewColumn(list, 0, 0, 0, LVCFMT_LEFT, 115, L"File offset");
        PhAddListViewColumn(list, 1, 1, 1, LVCFMT_LEFT, 365, L"Bytes");
        PhAddListViewColumn(list, 2, 2, 2, LVCFMT_LEFT, 145, L"Text");
        ListView_SetItemCount(list, (INT)min(100000000, (bytes->Size + 15) / 16));
        PhInitializeWindowTheme(Window, PhEnableThemeSupport);
        return TRUE;
    }
    if (Message == WM_DESTROY)
        PhRemoveWindowContext(Window, ULONG_MAX);
    if (Message == WM_COMMAND && (LOWORD(WParam) == IDOK || LOWORD(WParam) == IDCANCEL))
        EndDialog(Window, 0);
    if (Message != WM_NOTIFY)
        return FALSE;
    bytes = PhGetWindowContext(Window, ULONG_MAX);
    info = (NMLVDISPINFO *)LParam;
    if (!bytes || info->hdr.code != LVN_GETDISPINFO || !(info->item.mask & LVIF_TEXT))
        return FALSE;
    position = (SIZE_T)info->item.iItem * 16;
    if (position >= bytes->Size)
        return FALSE;
    length = (ULONG)min(bytes->Size - position, 16);
    if (!info->item.iSubItem)
        swprintf_s(text, RTL_NUMBER_OF(text), L"0x%Ix", bytes->Offset + position);
    else if (info->item.iSubItem == 1)
    {
        for (i = 0; i < length; i++)
            swprintf_s(text + i * 3, 4, L"%02X ", bytes->Data[position + i]);
    }
    else
    {
        for (i = 0; i < length; i++)
            text[i] = bytes->Data[position + i] >= 32 && bytes->Data[position + i] < 127 ? bytes->Data[position + i] : '.';
        text[length] = 0;
    }
    PhCopyStringZ(text, SIZE_MAX, info->item.pszText, info->item.cchTextMax, NULL);
    return TRUE;
}

VOID PvLibInspect(PPV_LIB_PAGE Page, PPV_LIB_ROW Row)
{
    PV_LIB_BYTES bytes;

    if (!Row->Data)
        return;
    bytes.Data = Row->Data;
    bytes.Size = Row->Size;
    bytes.Offset = Row->Data - Page->File->Base;
    PhDialogBox(PhInstanceHandle, MAKEINTRESOURCE(IDD_LIBHEX), Page->Window, PvpLibHexProc, &bytes);
}

VOID PvLibNavigate(PPV_LIB_PAGE Page, PPH_COFF_MEMBER Member, ULONG Tab)
{
    PPV_LIB_PAGE target;

    target = Page - Page->Tab + Tab;
    target->Filter = Member;
    PropSheet_SetCurSel(GetParent(Page->Window), NULL, Tab);
    if (target->Window)
    {
        SetDlgItemText(target->Window, IDC_SEARCH, L"");
        SendDlgItemMessage(target->Window, IDC_FILTER, CB_SETCURSEL, 0, 0);
        PvLibFilter(target);
    }
}

VOID PvLibMenu(PPV_LIB_PAGE Page, LPARAM Position)
{
    HMENU menu;
    INT index;
    INT command;
    PPV_LIB_ROW row;
    LVHITTESTINFO hit;
    POINT point;
    ULONG i;
    WCHAR name[1024];

    index = ListView_GetNextItem(Page->List, -1, LVNI_SELECTED);
    row = (ULONG)index < Page->Matches ? Page->Visible[index] : NULL;
    point.x = GET_X_LPARAM(Position);
    point.y = GET_Y_LPARAM(Position);
    if (Position == -1)
        GetCursorPos(&point);
    RtlZeroMemory(&hit, sizeof(hit));
    hit.pt = point;
    ScreenToClient(Page->List, &hit.pt);
    ListView_SubItemHitTest(Page->List, &hit);
    menu = CreatePopupMenu();
    if (!menu)
        return;
    if (row)
    {
        AppendMenu(menu, MF_STRING, 1, L"&Copy\tCtrl+C");
        AppendMenu(menu, MF_STRING, 2, L"Copy column");
        AppendMenu(menu, MF_STRING, 3, L"Copy name");
        if (row->Data)
        {
            AppendMenu(menu, MF_SEPARATOR, 0, NULL);
            AppendMenu(menu, MF_STRING, 4, L"View hexadecimal data");
            AppendMenu(menu, MF_STRING, 5, L"Save data as...");
        }
        if (row->Member)
        {
            AppendMenu(menu, MF_STRING, 6, L"Member properties");
            AppendMenu(menu, MF_SEPARATOR, 0, NULL);
            for (i = LibMembers; i < LibTabCount; i++)
                AppendMenu(menu, MF_STRING, 100 + i, PvLibSchemas[i].Title);
        }
    }
    AppendMenu(menu, MF_SEPARATOR, 0, NULL);
    AppendMenu(menu, MF_STRING, 7, L"Select all\tCtrl+A");
    AppendMenu(menu, MF_STRING, 8, L"Clear filters");
    command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, point.x, point.y, 0, Page->Window, NULL);
    DestroyMenu(menu);
    if (command == 7)
        ListView_SetItemState(Page->List, -1, LVIS_SELECTED, LVIS_SELECTED);
    if (command == 8)
    {
        if (Page->Tab == LibStrings)
            SetDlgItemInt(Page->Window, IDC_MINIMUMLENGTH, 4, FALSE);
        PvLibNavigate(Page, NULL, Page->Tab);
    }
    if (!row)
        return;
    switch (command)
    {
    case 1: PvLibCopy(Page, -1); break;
    case 2: PvLibCopy(Page, hit.iSubItem); break;
    case 3:
        PvLibCopy(Page, Page->Tab == LibImports || Page->Tab == LibSections || Page->Tab == LibDirectives ? 2 :
            Page->Tab == LibRelocations ? 7 : Page->Tab == LibStrings ? 6 : Page->Tab == LibGeneral ? 0 : 1);
        break;
    case 4: PvLibInspect(Page, row); break;
    case 5: PvLibSave(Page->Window, row); break;
    case 6:
        PvLibMemberName(row->Member, name);
        PhShowInformation(Page->Window, L"%s\n%s %s\nOffset 0x%Ix\nSize %Iu bytes\n%lu sections\n%lu symbols",
            name, PvLibKinds[row->Member->Kind], PvLibMachine(row->Member->Machine), row->Member->DataOffset,
            row->Member->Size, row->Member->SectionCount, row->Member->SymbolCount);
        break;
    default:
        if (command > 100 && command < 100 + LibTabCount)
            PvLibNavigate(Page, row->Member, command - 100);
        break;
    }
}

VOID PvLibInit(PPV_LIB_PAGE Page, HWND Window)
{
    HWND combo;
    ULONG i;
    ULONG width;
    WCHAR columns[512];
    PWSTR state;
    PWSTR name;

    Page->Window = Window;
    Page->List = GetDlgItem(Window, IDC_LIST);
    Page->Sort = ULONG_MAX;
    Page->Minimum = 4;
    PhSetListViewStyle(Page->List, TRUE, TRUE);
    PhSetControlTheme(Page->List, L"explorer");
    ListView_SetExtendedListViewStyleEx(Page->List, LVS_EX_HEADERDRAGDROP | LVS_EX_DOUBLEBUFFER,
        LVS_EX_HEADERDRAGDROP | LVS_EX_DOUBLEBUFFER);
    PhCopyStringZ(PvLibSchemas[Page->Tab].Columns, SIZE_MAX, columns, RTL_NUMBER_OF(columns), NULL);
    name = wcstok_s(columns, L"|", &state);
    while (name)
    {
        i = Page->Columns++;
        width = i == 0 ? 60 : 105;
        if (Page->Tab == LibGeneral)
            width = i ? 490 : 180;
        else if (!wcscmp(name, L"Name") || !wcscmp(name, L"Member") || !wcscmp(name, L"Undecorated name"))
            width = 220;
        else if (!wcscmp(name, L"String") || !wcscmp(name, L"Raw directive"))
            width = 420;
        PhAddListViewColumn(Page->List, i, i, i, LVCFMT_LEFT, width, name);
        name = wcstok_s(NULL, L"|", &state);
    }
    PhLoadListViewColumnsFromSetting(PvLibSchemas[Page->Tab].Setting, Page->List);
    combo = GetDlgItem(Window, IDC_FILTER);
    if (Page->Tab == LibSymbols)
    {
        for (i = 0; i < RTL_NUMBER_OF(PvLibSymbolFilters); i++)
            SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)PvLibSymbolFilters[i]);
    }
    else if (Page->Tab == LibStrings)
    {
        for (i = 0; i < RTL_NUMBER_OF(PvLibStringFilters); i++)
            SendMessage(combo, CB_ADDSTRING, 0, (LPARAM)PvLibStringFilters[i]);
    }
    else
        ShowWindow(combo, SW_HIDE);
    SendMessage(combo, CB_SETCURSEL, 0, 0);
    SendDlgItemMessage(Window, IDC_SEARCH, EM_SETCUEBANNER, TRUE, (LPARAM)L"Search all columns");
    if (Page->Tab == LibStrings)
        SetDlgItemInt(Window, IDC_MINIMUMLENGTH, 4, FALSE);
    else
        ShowWindow(GetDlgItem(Window, IDC_MINIMUMLENGTH), SW_HIDE);
    PhInitializeWindowTheme(Window, PhEnableThemeSupport);
    Page->Thread = PhCreateThread(0, PvLibWorker, Page);
    if (Page->Thread)
        SetTimer(Window, 1, 75, NULL);
    else
        SetDlgItemText(Window, IDC_TEXT, L"Unable to start enumeration.");
}

INT_PTR CALLBACK PvpLibDlgProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
    LPPROPSHEETPAGE sheet;
    PPV_PROPPAGECONTEXT context;
    PPV_LIB_PAGE page;
    PPH_LAYOUT_ITEM parent;
    NMLVDISPINFO *info;
    NM_LISTVIEW *item;
    NMLVKEYDOWN *key;
    ULONG i;
    PCWSTR cell;

    if (!PvPropPageDlgProcHeader(Window, Message, LParam, &sheet, &context))
        return FALSE;
    page = context->Context;
    switch (Message)
    {
    case WM_INITDIALOG:
        PvLibInit(page, Window);
        return TRUE;
    case WM_SHOWWINDOW:
        if (!context->LayoutInitialized)
        {
            parent = PvAddPropPageLayoutItem(Window, Window, PH_PROP_PAGE_TAB_CONTROL_PARENT, PH_ANCHOR_ALL);
            PvAddPropPageLayoutItem(Window, page->List, parent, PH_ANCHOR_ALL);
            PvAddPropPageLayoutItem(Window, GetDlgItem(Window, IDC_SEARCH), parent, PH_ANCHOR_TOP | PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT);
            PvAddPropPageLayoutItem(Window, GetDlgItem(Window, IDC_FILTER), parent, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PvAddPropPageLayoutItem(Window, GetDlgItem(Window, IDC_MINIMUMLENGTH), parent, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PvAddPropPageLayoutItem(Window, GetDlgItem(Window, IDC_TEXT), parent, PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT);
            PvDoPropPageLayout(Window);
            context->LayoutInitialized = TRUE;
        }
        break;
    case WM_TIMER:
        if (WParam == 1 && page->Thread)
        {
            if (WaitForSingleObject(page->Thread, 0) != WAIT_OBJECT_0)
                break;
            KillTimer(Window, 1);
            NtClose(page->Thread);
            page->Thread = NULL;
            if (page->Count)
                page->Visible = PhAllocate(sizeof(PPV_LIB_ROW) * page->Count);
            PvLibFilter(page);
        }
        else if (WParam == 2)
        {
            KillTimer(Window, 2);
            PvLibFilter(page);
        }
        break;
    case WM_COMMAND:
        if (HIWORD(WParam) == EN_CHANGE || HIWORD(WParam) == CBN_SELCHANGE)
            SetTimer(Window, 2, 180, NULL);
        break;
    case WM_CONTEXTMENU:
        if ((HWND)WParam == page->List)
            PvLibMenu(page, LParam);
        break;
    case WM_NOTIFY:
        info = (NMLVDISPINFO *)LParam;
        if (info->hdr.hwndFrom != page->List)
            break;
        switch (info->hdr.code)
        {
        case LVN_GETDISPINFO:
            if ((info->item.mask & LVIF_TEXT) && (ULONG)info->item.iItem < page->Matches)
            {
                cell = PvLibCell(page->Visible[info->item.iItem], info->item.iSubItem);
                info->item.pszText = (PWSTR)cell;
            }
            break;
        case LVN_COLUMNCLICK:
            item = (NM_LISTVIEW *)LParam;
            page->Reverse = page->Sort == (ULONG)item->iSubItem && !page->Reverse;
            page->Sort = item->iSubItem;
            PvLibFilter(page);
            break;
        case LVN_KEYDOWN:
            key = (NMLVKEYDOWN *)LParam;
            if (GetKeyState(VK_CONTROL) < 0)
            {
                if (key->wVKey == 'C')
                    PvLibCopy(page, -1);
                if (key->wVKey == 'A')
                    ListView_SetItemState(page->List, -1, LVIS_SELECTED, LVIS_SELECTED);
                if (key->wVKey == 'F')
                    SetFocus(GetDlgItem(Window, IDC_SEARCH));
            }
            break;
        case NM_DBLCLK:
            item = (NM_LISTVIEW *)LParam;
            if ((ULONG)item->iItem < page->Matches)
                PvLibInspect(page, page->Visible[item->iItem]);
            break;
        }
        break;
    case WM_DESTROY:
        InterlockedExchange(&page->Cancel, TRUE);
        if (page->Thread)
        {
            WaitForSingleObject(page->Thread, INFINITE);
            NtClose(page->Thread);
            page->Thread = NULL;
        }
        PhSaveListViewColumnsToSetting(PvLibSchemas[page->Tab].Setting, page->List);
        page->Matches = 0;
        page->Window = NULL;
        for (i = 0; i < page->Count; i++)
            PhDereferenceObject(page->Rows[i].Text);
        if (page->Rows)
            PhFree(page->Rows);
        if (page->Visible)
            PhFree(page->Visible);
        if (page->Names)
        {
            for (i = 0; i < page->File->Count; i++)
                PhClearReference(&page->Names[i]);
            PhFree(page->Names);
        }
        if (page->Cache)
        {
            for (i = 0; i < 1024; i++)
            {
                PhClearReference(&page->Cache[i].Name);
                PhClearReference(&page->Cache[i].Plain);
            }
            PhFree(page->Cache);
        }
        PhRemoveWindowContext(Window, ULONG_MAX);
        break;
    }
    return FALSE;
}

NTSTATUS PvLibProperties(
    _In_ HANDLE FileHandle
    )
{
    NTSTATUS status;
    PVOID base;
    SIZE_T size;
    PH_COFF_FILE file;
    PV_LIB_PAGE pages[LibTabCount];
    PPV_PROPCONTEXT context;
    PPV_PROPPAGECONTEXT page;
    ULONG i;

    status = PhMapViewOfEntireFile(NULL, FileHandle, &base, &size);
    if (!NT_SUCCESS(status))
        return status;

    status = PhCoffOpen(&file, base, size);

    if (!NT_SUCCESS(status))
    {
        PhUnmapViewOfSection(NtCurrentProcess(), base);

        if (status == STATUS_NOT_SUPPORTED)
            return STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT;

        return status;
    }

    PvStartPageFinishLoading();
    context = PvCreatePropContext(PvFileName);
    if (context)
    {
        RtlZeroMemory(pages, sizeof(pages));
        if (!PvSymbolProvider)
            PvpLoadDbgHelp(&PvSymbolProvider);
        for (i = 0; i < LibTabCount; i++)
        {
            pages[i].Tab = i;
            pages[i].File = &file;
            page = PvCreatePropPageContext(MAKEINTRESOURCE(IDD_LIBEXPORTS), PvpLibDlgProc, &pages[i]);
            if (!page)
                break;
            page->PropSheetPage.dwFlags |= PSP_USETITLE;
            page->PropSheetPage.pszTitle = PvLibSchemas[i].Title;
            if (!PvAddPropPage(context, page))
                break;
        }
        PhModalPropertySheet(&context->PropSheetHeader);
        PhDereferenceObject(context);
    }
    PhCoffClose(&file);
    PhUnmapViewOfSection(NtCurrentProcess(), base);
    return status;
}
