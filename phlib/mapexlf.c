/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2017
 *
 */

#include <ph.h>
#include <mapimg.h>

NTSTATUS PhInitializeMappedWslImage(
    _Out_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ PVOID ViewBase,
    _In_ SIZE_T Size
    )
{
    NTSTATUS status;

    __try
    {
        MappedWslImage->Signature = IMAGE_ELF_SIGNATURE;
        MappedWslImage->ViewBase = ViewBase;
        MappedWslImage->ViewSize = Size;
        MappedWslImage->Header = (PELF_IMAGE_HEADER)ViewBase;

        __try
        {
            PhProbeAddress(
                MappedWslImage->Header,
                sizeof(ELF_IMAGE_HEADER),
                MappedWslImage->ViewBase,
                MappedWslImage->ViewSize,
                1
                );
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            status = GetExceptionCode();
            goto MappedReadExit;
        }

        // Check the magic number.

        if (!RtlEqualMemory(MappedWslImage->Header->e_ident, ELFMAG, sizeof(ELFMAG)))
        {
            status = STATUS_FAIL_CHECK;
            goto MappedReadExit;
        }

        // Check the class type.

        if (MappedWslImage->Header->e_ident[EI_CLASS] == ELFCLASS64)
        {
            MappedWslImage->Headers64 = PTR_ADD_OFFSET(MappedWslImage->Header, sizeof(ELF_IMAGE_HEADER));

            __try
            {
                PhProbeAddress(
                    MappedWslImage->Headers64,
                    sizeof(ELF64_IMAGE_SECTION_HEADER),
                    MappedWslImage->ViewBase,
                    MappedWslImage->ViewSize,
                    1
                    );
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                status = GetExceptionCode();
                goto MappedReadExit;
            }
        }
        else
        {
            // TODO: Add 32bit ELF support.
            status = STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT;
            goto MappedReadExit;
        }

        //if (MappedWslImage->Headers64->e_phentsize != sizeof(ELF64_IMAGE_SEGMENT_HEADER))
        //    { status = STATUS_FAIL_CHECK; goto MappedReadExit; }
        if (MappedWslImage->Headers64->e_shentsize != sizeof(ELF64_IMAGE_SECTION_HEADER))
            status = STATUS_FAIL_CHECK;
        else
            status = STATUS_SUCCESS;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

MappedReadExit:
    return status;
}

PELF64_IMAGE_SEGMENT_HEADER PhGetMappedWslImageSegment(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ USHORT Index
    )
{
    __try
    {
        return IMAGE_ELF64_SEGMENT_BY_INDEX(IMAGE_FIRST_ELF64_SEGMENT(MappedWslImage), Index);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

PELF64_IMAGE_SEGMENT_HEADER PhGetWslImageSegmentByType(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_opt_ USHORT Type
    )
{
    __try
    {
        PELF64_IMAGE_SEGMENT_HEADER segmentHeader;
        USHORT i;

        segmentHeader = IMAGE_FIRST_ELF64_SEGMENT(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_phnum; i++)
        {
            if (segmentHeader[i].p_type == Type)
                return segmentHeader;
        }

        return NULL;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

// These helpers run inside the mapped image readers' exception handlers.
PVOID PhpWslRange(
    _In_ PPH_MAPPED_IMAGE Image,
    _In_ ULONG64 Offset,
    _In_ ULONG64 Length
    )
{
    if (Offset > Image->ViewSize || Length > Image->ViewSize - Offset)
        PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

    return PTR_ADD_OFFSET(Image->ViewBase, (SIZE_T)Offset);
}

PELF64_IMAGE_SECTION_HEADER PhpWslSectionHeaders(
    _In_ PPH_MAPPED_IMAGE Image
    )
{
    return PhpWslRange(
        Image,
        Image->Headers64->e_shoff,
        Image->Headers64->e_shnum * sizeof(ELF64_IMAGE_SECTION_HEADER)
        );
}

VOID PhpWslStringTable(
    _In_ PPH_MAPPED_IMAGE Image,
    _In_ PELF64_IMAGE_SECTION_HEADER Headers,
    _In_ ULONG Index,
    _Out_ PPH_BYTESREF Table
    )
{
    PELF64_IMAGE_SECTION_HEADER section;

    if (Index >= Image->Headers64->e_shnum)
        PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

    section = &Headers[Index];
    if (section->sh_type != SHT_STRTAB)
        PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

    Table->Buffer = PhpWslRange(Image, section->sh_offset, section->sh_size);
    Table->Length = (SIZE_T)section->sh_size;

    // Every valid offset in a nonempty ELF string table must reach a NUL.
    if (Table->Length && Table->Buffer[Table->Length - 1] != ANSI_NULL)
        PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);
}

PSTR PhpWslString(
    _In_ PCPH_BYTESREF Table,
    _In_ ULONG64 Offset
    )
{
    if (Offset >= Table->Length)
        PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

    return Table->Buffer + (SIZE_T)Offset;
}

PVOID PhGetMappedWslImageSectionData(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_opt_ PCSTR Name,
    _In_opt_ USHORT Index
    )
{
    __try
    {
        if (Name)
        {
            PELF64_IMAGE_SECTION_HEADER sectionHeader;
            PELF64_IMAGE_SECTION_HEADER section;
            PH_BYTESREF stringTable;
            USHORT i;

            sectionHeader = PhpWslSectionHeaders(MappedWslImage);
            PhpWslStringTable(MappedWslImage, sectionHeader, MappedWslImage->Headers64->e_shstrndx, &stringTable);

            for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
            {
                section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

                if (PhEqualBytesZ(Name, PhpWslString(&stringTable, section->sh_name), FALSE))
                {
                    return PTR_ADD_OFFSET(MappedWslImage->Header, section->sh_offset);
                }
            }

            return NULL;
        }
        else
        {
            PELF64_IMAGE_SECTION_HEADER sectionHeader;
            PELF64_IMAGE_SECTION_HEADER section;

            sectionHeader = PhpWslSectionHeaders(MappedWslImage);
            if (Index >= MappedWslImage->Headers64->e_shnum)
                return NULL;

            section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, Index);

            return PTR_ADD_OFFSET(MappedWslImage->Header, section->sh_offset);
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

PVOID PhGetMappedWslImageSectionDataByType(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ UINT32 Type
    )
{
    __try
    {
        PELF64_IMAGE_SECTION_HEADER sectionHeader;
        PELF64_IMAGE_SECTION_HEADER section;
        USHORT i;

        sectionHeader = PhpWslSectionHeaders(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
        {
            section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

            if (section->sh_type == Type)
            {
                return PTR_ADD_OFFSET(MappedWslImage->Header, section->sh_offset);
            }
        }

        return NULL;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

PELF64_IMAGE_SECTION_HEADER PhGetMappedWslImageSectionByIndex(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ USHORT Index
    )
{
    __try
    {
        PELF64_IMAGE_SECTION_HEADER headers;

        if (Index >= MappedWslImage->Headers64->e_shnum)
            return NULL;

        headers = PhpWslSectionHeaders(MappedWslImage);
        return &headers[Index];
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

PELF64_IMAGE_SECTION_HEADER PhGetMappedWslImageSectionByType(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ UINT32 Type
    )
{
    __try
    {
        PELF64_IMAGE_SECTION_HEADER sectionHeader;
        PELF64_IMAGE_SECTION_HEADER section;
        USHORT i;

        sectionHeader = PhpWslSectionHeaders(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
        {
            section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

            if (section->sh_type == Type)
                return section;
        }

        return NULL;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

PELF64_IMAGE_SECTION_HEADER PhGetMappedWslImageSectionByName(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ PCSTR Name
    )
{
    __try
    {
        if (Name)
        {
            PELF64_IMAGE_SECTION_HEADER sectionHeader;
            PELF64_IMAGE_SECTION_HEADER section;
            PH_BYTESREF stringTable;
            USHORT i;

            sectionHeader = PhpWslSectionHeaders(MappedWslImage);
            PhpWslStringTable(MappedWslImage, sectionHeader, MappedWslImage->Headers64->e_shstrndx, &stringTable);

            for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
            {
                section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

                if (PhEqualBytesZ(Name, PhpWslString(&stringTable, section->sh_name), FALSE))
                {
                    return section;
                }
            }
        }

        return NULL;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return NULL;
    }
}

ULONG64 PhGetMappedWslImageBaseAddress(
    _In_ PPH_MAPPED_IMAGE MappedWslImage
    )
{
    __try
    {
        ULONG64 baseAddress = MAXULONG64;
        PELF64_IMAGE_SEGMENT_HEADER segment;
        ULONG loadBias = 0;
        USHORT i;

        segment = IMAGE_FIRST_ELF64_SEGMENT(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_phnum; i++)
        {
            if (segment[i].p_type == PT_LOAD)
            {
                loadBias = (ULONG)ALIGN_DOWN_BY(segment[i].p_vaddr, PAGE_SIZE);
                break;
            }
        }

        for (i = 0; i < MappedWslImage->Headers64->e_phnum; i++)
        {
            if (segment[i].p_type == PT_LOAD)
            {
                if (segment[i].p_paddr < baseAddress)
                    baseAddress = segment[i].p_paddr;
            }
        }

        if (baseAddress == MAXULONG64)
            baseAddress = 0;

        return baseAddress;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return 0;
    }
}

BOOLEAN PhGetMappedWslImageSections(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ USHORT *NumberOfSections,
    _Out_ PPH_ELF_IMAGE_SECTION *ImageSections
    )
{
    PPH_ELF_IMAGE_SECTION sections = NULL;

    __try
    {
        USHORT count;
        USHORT i;

        PELF64_IMAGE_SECTION_HEADER sectionHeader;
        PH_BYTESREF stringTable;

        count = MappedWslImage->Headers64->e_shnum;
        sections = PhAllocate(sizeof(PH_ELF_IMAGE_SECTION) * count);
        memset(sections, 0, sizeof(PH_ELF_IMAGE_SECTION) * count);

        // Get the first section.
        sectionHeader = PhpWslSectionHeaders(MappedWslImage);

        if (MappedWslImage->Headers64->e_shstrndx == SHN_UNDEF)
            RtlZeroMemory(&stringTable, sizeof(stringTable));
        else
            PhpWslStringTable(MappedWslImage, sectionHeader, MappedWslImage->Headers64->e_shstrndx, &stringTable);

        // Enumerate the sections.
        for (i = 0; i < count; i++)
        {
            sections[i].Type = sectionHeader[i].sh_type;
            sections[i].Flags = sectionHeader[i].sh_flags;
            sections[i].Address = sectionHeader[i].sh_addr;
            sections[i].Offset = sectionHeader[i].sh_offset;
            sections[i].Size = sectionHeader[i].sh_size;

            if (sectionHeader[i].sh_name)
            {
                // Get the section name from the ELF string table and convert to unicode.
                PhCopyStringZFromUtf8(
                    PhpWslString(&stringTable, sectionHeader[i].sh_name),
                    stringTable.Length - sectionHeader[i].sh_name,
                    sections[i].Name,
                    RTL_NUMBER_OF(sections[i].Name),
                    NULL
                    );
            }
        }

        *NumberOfSections = count;
        *ImageSections = sections;
        sections = NULL;
        return TRUE;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        if (sections) PhFree(sections);
        return FALSE;
    }
}

typedef struct _PH_ELF_VERSION_RECORD
{
    USHORT Version;
    PCSTR Name;
    PCSTR FileName;
} PH_ELF_VERSION_RECORD, *PPH_ELF_VERSION_RECORD;

PPH_LIST PhpParseMappedWslImageVersionRecords(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _In_ ULONG StringIndex,
    _In_ PCPH_BYTESREF SymbolStringTable
    )
{
    PPH_LIST recordsList;

    recordsList = NULL;

    __try
    {
        PELF64_IMAGE_SECTION_HEADER section;
        PELF_VERSION_NEED version;
        SIZE_T remaining;

        section = PhGetMappedWslImageSectionByType(MappedWslImage, SHT_SUNW_verneed);
        if (!section || section->sh_link != StringIndex)
            return NULL;

        version = PhpWslRange(MappedWslImage, section->sh_offset, section->sh_size);
        remaining = (SIZE_T)section->sh_size;
        recordsList = PhCreateList(10);

        while (TRUE)
        {
            PELF_VERSION_AUX versionAux;
            SIZE_T auxRemaining;

            if (remaining < sizeof(ELF_VERSION_NEED))
                PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

            if (version->vn_aux > remaining)
                PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

            versionAux = PTR_ADD_OFFSET(version, version->vn_aux);
            auxRemaining = remaining - version->vn_aux;

            while (TRUE)
            {
                PPH_ELF_VERSION_RECORD versionInfo;

                if (auxRemaining < sizeof(ELF_VERSION_AUX))
                    PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

                versionInfo = PhAllocateZero(sizeof(PH_ELF_VERSION_RECORD));
                PhAddItemList(recordsList, versionInfo);
                versionInfo->Version = versionAux->vna_other;
                versionInfo->Name = PhpWslString(SymbolStringTable, versionAux->vna_name);
                versionInfo->FileName = PhpWslString(SymbolStringTable, version->vn_file);

                if (versionAux->vna_next == 0)
                    break;

                if (versionAux->vna_next > auxRemaining)
                    PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

                auxRemaining -= versionAux->vna_next;
                versionAux = PTR_ADD_OFFSET(versionAux, versionAux->vna_next);
            }

            if (version->vn_next == 0)
                break;

            if (version->vn_next > remaining)
                PhRaiseStatus(STATUS_INVALID_IMAGE_FORMAT);

            remaining -= version->vn_next;
            version = PTR_ADD_OFFSET(version, version->vn_next);
        }

        return recordsList;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        if (recordsList)
        {
            for (ULONG i = 0; i < recordsList->Count; i++)
                PhFree(recordsList->Items[i]);
            PhDereferenceObject(recordsList);
        }
        return NULL;
    }
}

static VOID PhpFreeMappedWslImageVersionRecords(
    _In_ PPH_LIST RecordsList
    )
{
    for (ULONG i = 0; i < RecordsList->Count; i++)
        PhFree(RecordsList->Items[i]);

    PhDereferenceObject(RecordsList);
}

static PCSTR PhpFindWslImageVersionRecordName(
    _In_ PPH_LIST VersionRecordList,
    _In_ USHORT VersionIndex
    )
{
    // Note: 'ldconfig -v' and 'ldconfig -p' can be used to locate the path from the FileName.
    for (ULONG i = 0; i < VersionRecordList->Count; i++)
    {
        PPH_ELF_VERSION_RECORD versionInfo = VersionRecordList->Items[i];

        if (versionInfo->Version == VersionIndex)
            return versionInfo->FileName;
    }

    return NULL;
}

BOOLEAN PhGetMappedWslImageSymbols(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ PPH_LIST *ImageSymbols
    )
{
    PPH_LIST sectionSymbols = NULL;
    PPH_LIST versionRecords = NULL;

    __try
    {
        PELF64_IMAGE_SECTION_HEADER sectionHeader;
        PELF64_IMAGE_SECTION_HEADER section;
        USHORT i;

        sectionSymbols = PhCreateList(0x800);
        sectionHeader = PhpWslSectionHeaders(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
        {
            ULONGLONG count;
            ULONGLONG ii;
            PELF_IMAGE_SYMBOL_ENTRY entry;
            PH_BYTESREF stringTable;
            PELF_VERSION_TABLE versionTable;
            PELF64_IMAGE_SECTION_HEADER versionSection;

            section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

            // NOTE: The below code needs some improvements for SHT_SYMTAB -dmex
            if (section->sh_type != SHT_SYMTAB && section->sh_type != SHT_DYNSYM)
                continue;

            if (section->sh_entsize != sizeof(ELF_IMAGE_SYMBOL_ENTRY))
                goto CleanupExit;

            count = section->sh_size / sizeof(ELF_IMAGE_SYMBOL_ENTRY);
            entry = PhpWslRange(MappedWslImage, section->sh_offset, section->sh_size);
            PhpWslStringTable(MappedWslImage, sectionHeader, section->sh_link, &stringTable);

            // NOTE: SHT_DYNSYM entries include the version in the symbol name (e.g. printf@GLIBC_2.2.5)
            // instead of using a version record entry from the SHT_SUNW_versym section -dmex
            versionTable = NULL;
            versionSection = PhGetMappedWslImageSectionByType(MappedWslImage, SHT_SUNW_versym);
            if (versionSection && versionSection->sh_link == i && versionSection->sh_size / sizeof(ELF_VERSION_TABLE) >= count)
            {
                versionTable = PhpWslRange(MappedWslImage, versionSection->sh_offset, versionSection->sh_size);
                versionRecords = PhpParseMappedWslImageVersionRecords(MappedWslImage, section->sh_link, &stringTable);
            }

            for (ii = 1; ii < count; ii++)
            {
                if (entry[ii].st_shndx == SHN_UNDEF)
                {
                    PPH_ELF_IMAGE_SYMBOL_ENTRY import;

                    import = PhAllocateZero(sizeof(PH_ELF_IMAGE_SYMBOL_ENTRY));
                    PhAddItemList(sectionSymbols, import);
                    import->ImportSymbol = TRUE;
                    import->Address = entry[ii].st_value;
                    import->Size = entry[ii].st_size;
                    import->TypeInfo = entry[ii].st_info;
                    import->OtherInfo = entry[ii].st_other;
                    import->SectionIndex = entry[ii].st_shndx;

                    // function name
                    PhCopyStringZFromBytes(
                        PhpWslString(&stringTable, entry[ii].st_name),
                        stringTable.Length - entry[ii].st_name,
                        import->Name,
                        RTL_NUMBER_OF(import->Name),
                        NULL
                        );

                    // import library name
                    if (versionTable && versionRecords)
                    {
                        PCSTR moduleName;

                        if (moduleName = PhpFindWslImageVersionRecordName(versionRecords, versionTable[ii].vs_vers))
                        {
                            PhCopyStringZFromUtf8(
                                moduleName,
                                stringTable.Length - (moduleName - stringTable.Buffer),
                                import->Module,
                                RTL_NUMBER_OF(import->Module),
                                NULL
                                );
                        }
                    }

                }
                else if (entry[ii].st_shndx != SHN_UNDEF && entry[ii].st_value != 0)
                {
                    PPH_ELF_IMAGE_SYMBOL_ENTRY export;

                    if (ELF_ST_TYPE(entry[ii].st_info) == STT_SECTION) // Ignore section symbol types.
                        continue;

                    export = PhAllocateZero(sizeof(PH_ELF_IMAGE_SYMBOL_ENTRY));
                    PhAddItemList(sectionSymbols, export);
                    export->ExportSymbol = TRUE;
                    export->Address = entry[ii].st_value;
                    export->Size = entry[ii].st_size;
                    export->TypeInfo = entry[ii].st_info;
                    export->OtherInfo = entry[ii].st_other;
                    export->SectionIndex = entry[ii].st_shndx;

                    // function name
                    PhCopyStringZFromUtf8(
                        PhpWslString(&stringTable, entry[ii].st_name),
                        stringTable.Length - entry[ii].st_name,
                        export->Name,
                        RTL_NUMBER_OF(export->Name),
                        NULL
                        );

                }
                else
                {
                    PPH_ELF_IMAGE_SYMBOL_ENTRY export;

                    export = PhAllocateZero(sizeof(PH_ELF_IMAGE_SYMBOL_ENTRY));
                    PhAddItemList(sectionSymbols, export);
                    export->UnknownSymbol = TRUE;
                    export->Address = entry[ii].st_value;
                    export->Size = entry[ii].st_size;
                    export->TypeInfo = entry[ii].st_info;
                    export->OtherInfo = entry[ii].st_other;
                    export->SectionIndex = entry[ii].st_shndx;

                    // function name
                    PhCopyStringZFromUtf8(
                        PhpWslString(&stringTable, entry[ii].st_name),
                        stringTable.Length - entry[ii].st_name,
                        export->Name,
                        RTL_NUMBER_OF(export->Name),
                        NULL
                        );

                }
            }

            if (versionRecords)
            {
                PhpFreeMappedWslImageVersionRecords(versionRecords);
                versionRecords = NULL;
            }
        }

        *ImageSymbols = sectionSymbols;
        sectionSymbols = NULL;

        return TRUE;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        NOTHING;
    }

CleanupExit:
    if (versionRecords) PhpFreeMappedWslImageVersionRecords(versionRecords);
    if (sectionSymbols) PhFreeMappedWslImageSymbols(sectionSymbols);
    return FALSE;
}

VOID PhFreeMappedWslImageSymbols(
    _In_ PPH_LIST ImageSymbols
    )
{
    for (ULONG i = 0; i < ImageSymbols->Count; i++)
        PhFree(ImageSymbols->Items[i]);

    PhDereferenceObject(ImageSymbols);
}

static PPH_STRING CopyWslImageString(
    _In_ PCSTR Address
    )
{
    PSTR copy = NULL;
    PPH_STRING string = NULL;

    __try
    {
        SIZE_T length = strlen(Address);

        copy = PhAllocate(length);
        memcpy(copy, Address, length);
        string = PhConvertUtf8ToUtf16Ex(copy, length);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        NOTHING;
    }

    PhFree(copy);
    return string;
}

BOOLEAN PhGetMappedWslImageDynamic(
    _In_ PPH_MAPPED_IMAGE MappedWslImage,
    _Out_ PPH_LIST *ImageDynamic
    )
{
    PPH_LIST dynamicSymbols = NULL;

    __try
    {
        PELF64_IMAGE_SECTION_HEADER sectionHeader;
        PELF64_IMAGE_SECTION_HEADER section;
        USHORT i;

        dynamicSymbols = PhCreateList(0x40);
        sectionHeader = PhpWslSectionHeaders(MappedWslImage);

        for (i = 0; i < MappedWslImage->Headers64->e_shnum; i++)
        {
            ULONGLONG count;
            ULONGLONG ii;
            PELF64_IMAGE_DYNAMIC_ENTRY entry;
            PH_BYTESREF stringTable;

            section = IMAGE_ELF64_SECTION_BY_INDEX(sectionHeader, i);

            if (section->sh_type != SHT_DYNAMIC)
                continue;

            if (section->sh_entsize != sizeof(ELF64_IMAGE_DYNAMIC_ENTRY))
                goto CleanupExit;

            count = section->sh_size / sizeof(ELF64_IMAGE_DYNAMIC_ENTRY);
            entry = PhpWslRange(MappedWslImage, section->sh_offset, section->sh_size);
            PhpWslStringTable(MappedWslImage, sectionHeader, section->sh_link, &stringTable);

            for (ii = 0; ii < count; ii++)
            {
                PPH_ELF_IMAGE_DYNAMIC_ENTRY dynamic;

                dynamic = PhAllocateZero(sizeof(PH_ELF_IMAGE_DYNAMIC_ENTRY));
                PhAddItemList(dynamicSymbols, dynamic);
                dynamic->Tag = entry[ii].d_tag;

                switch (dynamic->Tag)
                {
                case DT_NEEDED:
                case DT_SONAME:
                case DT_RPATH:
                case DT_RUNPATH:
                    dynamic->Value = CopyWslImageString(PhpWslString(&stringTable, entry[ii].d_val));
                    if (!dynamic->Value) goto CleanupExit;
                    break;
                case DT_PLTRELSZ:
                case DT_RELASZ:
                case DT_RELAENT:
                case DT_STRSZ:
                case DT_SYMENT:
                case DT_RELSZ:
                case DT_RELENT:
                case DT_INIT_ARRAYSZ:
                case DT_FINI_ARRAYSZ:
                case DT_PREINIT_ARRAYSZ:
                    dynamic->Value = PhFormatSize(entry[ii].d_val, ULONG_MAX);
                    break;
                case DT_RELACOUNT:
                case DT_RELCOUNT:
                case DT_VERDEFNUM:
                case DT_VERNEEDNUM:
                    dynamic->Value = PhFormatUInt64(entry[ii].d_val, TRUE);
                    break;
                default:
                    dynamic->Value = PhFormatString(L"0x%llx", entry[ii].d_val);
                    break;
                }

                if (entry[ii].d_tag == DT_NULL)
                    break;
            }
        }

        *ImageDynamic = dynamicSymbols;
        dynamicSymbols = NULL;

        return TRUE;
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        NOTHING;
    }

CleanupExit:
    if (dynamicSymbols) PhFreeMappedWslImageDynamic(dynamicSymbols);
    return FALSE;
}

VOID PhFreeMappedWslImageDynamic(
    _In_ PPH_LIST ImageDynamic
    )
{
    for (ULONG i = 0; i < ImageDynamic->Count; i++)
    {
        PPH_ELF_IMAGE_DYNAMIC_ENTRY dynamic = ImageDynamic->Items[i];

        PhClearReference(&dynamic->Value);
        PhFree(dynamic);
    }

    PhDereferenceObject(ImageDynamic);
}
