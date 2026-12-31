/*
 * This file is part of System Informer.
 *
 * This file contains functions for reading COFF archives and object files.
 */

#include <ph.h>
#include <mapcoff.h>

#define PH_COFF_BITCODE_MAGIC 0xDEC04342
#define PH_COFF_BITCODE_WRAPPER_MAGIC 0x0B17C0DE
#define PH_COFF_BIGOBJ_MIN_VERSION 2

// Class identifiers in the byte order stored in the object header.
#define PH_COFF_BIGOBJ_CLASS_ID "\xc7\xa1\xba\xd1\xee\xba\xa9\x4b\xaf\x20\xfa\xf6\x6a\xa4\xdc\xb8"
#define PH_COFF_LTCG_CLASS_ID "\x38\xfe\xb3\x0c\xa5\xd9\xab\x4d\xac\x9b\xd6\xb6\x22\x26\x53\xc2"

#define PH_COFF_THIN_ARCHIVE_START "!<thin>\n"
#define PH_COFF_NAME_SEPARATOR '/'
#define PH_COFF_SYM64_NAME "/SYM64/"
#define PH_COFF_LONGNAMES_MEMBER "//"
#define PH_COFF_BSD_INDEX_PREFIX "__.SYMDEF"
#define PH_COFF_BSD_NAME_PREFIX "#1/"

#define PH_COFF_SYM64_NAME_LENGTH (sizeof(PH_COFF_SYM64_NAME) - 1)
#define PH_COFF_LONGNAMES_MEMBER_LENGTH (sizeof(PH_COFF_LONGNAMES_MEMBER) - 1)
#define PH_COFF_BSD_INDEX_PREFIX_LENGTH (sizeof(PH_COFF_BSD_INDEX_PREFIX) - 1)
#define PH_COFF_BSD_NAME_PREFIX_LENGTH (sizeof(PH_COFF_BSD_NAME_PREFIX) - 1)

#define PH_COFF_INITIAL_MEMBER_CAPACITY 64
#define PH_COFF_MAXIMUM_MEMBER_COUNT 1048576

C_ASSERT(sizeof(PH_COFF_BIGOBJ_CLASS_ID) - 1 == sizeof(GUID));
C_ASSERT(sizeof(PH_COFF_LTCG_CLASS_ID) - 1 == sizeof(GUID));
C_ASSERT(sizeof(PH_COFF_THIN_ARCHIVE_START) - 1 == IMAGE_ARCHIVE_START_SIZE);

/**
 * Parses a space-padded decimal field in an archive header.
 *
 * \param Text The field to parse.
 * \param Length The field size in bytes.
 * \param Value Receives the parsed value.
 * \return TRUE if the field contains a valid number that fits in SIZE_T.
 */
_Success_(return)
BOOLEAN PhpCoffDecimal(
    _In_reads_bytes_(Length) PCSTR Text,
    _In_ SIZE_T Length,
    _Out_ PSIZE_T Value
    )
{
    SIZE_T i;
    SIZE_T number;
    ULONG digit;

    number = 0;

    for (i = 0; i < Length && Text[i] != ' '; i++)
    {
        digit = (ULONG)(Text[i] - '0');

        if (digit > 9)
            return FALSE;

        if (!NT_SUCCESS(RtlSizeTMult(number, 10, &number)))
            return FALSE;

        if (!NT_SUCCESS(RtlSizeTAdd(number, digit, &number)))
            return FALSE;
    }

    if (!i)
        return FALSE;

    for (; i < Length; i++)
    {
        if (Text[i] != ' ')
            return FALSE;
    }

    *Value = number;

    return TRUE;
}

/**
 * Checks that a table fits in its containing view.
 *
 * \param Size The size of the view in bytes.
 * \param Offset The byte offset of the first entry.
 * \param Count The number of entries.
 * \param Stride The size of each entry in bytes.
 * \param EndOffset Receives the offset immediately after the table.
 * \return TRUE if the complete table lies within the view.
 */
_Success_(return)
BOOLEAN PhpCoffTableEnd(
    _In_ SIZE_T Size,
    _In_ SIZE_T Offset,
    _In_ SIZE_T Count,
    _In_ SIZE_T Stride,
    _Out_ PSIZE_T EndOffset
    )
{
    SIZE_T length;

    if (!NT_SUCCESS(RtlSizeTMult(Count, Stride, &length)))
        return FALSE;

    if (!NT_SUCCESS(RtlSizeTAdd(Offset, length, EndOffset)))
        return FALSE;

    return *EndOffset <= Size;
}

/**
 * Reads a short import object and its names.
 *
 * \param Member The member that receives the import metadata and pointers into its data.
 * \return TRUE if the member contains a valid short import.
 */
_Success_(return)
BOOLEAN PhCoffShortImport(
    _Inout_ PPH_COFF_MEMBER Member
    )
{
    IMPORT_OBJECT_HEADER UNALIGNED *header;
    PCSTR next;
    PCSTR end;
    PCSTR zero;

    if (Member->Size < sizeof(IMPORT_OBJECT_HEADER))
        return FALSE;

    header = (PVOID)Member->Data;

    if (header->Sig1 ||
        header->Sig2 != IMPORT_OBJECT_HDR_SIG2 ||
        header->Version ||
        header->Type > IMPORT_OBJECT_CONST ||
        header->NameType > IMPORT_OBJECT_NAME_EXPORTAS ||
        header->SizeOfData > Member->Size - sizeof(IMPORT_OBJECT_HEADER))
    {
        return FALSE;
    }

    next = PTR_ADD_OFFSET(header, sizeof(IMPORT_OBJECT_HEADER));
    end = PTR_ADD_OFFSET(next, header->SizeOfData);
    zero = memchr(next, 0, end - next);

    if (!zero || zero == next)
        return FALSE;

    Member->ImportName = next;
    next = PTR_ADD_OFFSET(zero, 1);
    zero = memchr(next, 0, end - next);

    if (!zero || zero == next)
        return FALSE;

    Member->Dll = next;

    if (header->NameType == IMPORT_OBJECT_NAME_EXPORTAS)
    {
        next = PTR_ADD_OFFSET(zero, 1);
        zero = memchr(next, 0, end - next);

        if (!zero || zero == next)
            return FALSE;

        Member->ExportName = next;
    }

    Member->Machine = header->Machine;
    Member->Kind = CoffImport;

    return TRUE;
}

/**
 * Locates the raw data for a COFF section.
 *
 * \param Member The object containing the section.
 * \param Section The section header.
 * \return A pointer into the member, or NULL if the raw data is absent or out of bounds.
 */
_Ret_maybenull_
PBYTE PhCoffSectionData(
    _In_ PPH_COFF_MEMBER Member,
    _In_ PIMAGE_SECTION_HEADER Section
    )
{
    ULONG offset;
    SIZE_T endOffset;

    offset = Section->PointerToRawData;

    if (!offset)
        return NULL;

    if (!NT_SUCCESS(RtlSizeTAdd(offset, Section->SizeOfRawData, &endOffset)))
        return NULL;

    if (endOffset > Member->Size)
        return NULL;

    return PTR_ADD_OFFSET(Member->Data, offset);
}

/**
 * Locates the relocation records for a COFF section.
 *
 * \param Member The object containing the section.
 * \param Section The section header.
 * \param Count Receives the number of relocations, excluding any overflow record.
 * \return The first relocation, or NULL if the table is absent or invalid.
 */
_Ret_maybenull_
PIMAGE_RELOCATION PhCoffRelocations(
    _In_ PPH_COFF_MEMBER Member,
    _In_ PIMAGE_SECTION_HEADER Section,
    _Out_ PULONG Count
    )
{
    PIMAGE_RELOCATION records;
    ULONG offset;
    ULONG count;
    ULONG skip;
    SIZE_T endOffset;

    *Count = 0;
    offset = Section->PointerToRelocations;
    count = Section->NumberOfRelocations;

    if (!count || !offset || offset > Member->Size)
        return NULL;

    records = PTR_ADD_OFFSET(Member->Data, offset);
    skip = 0;

    if (Section->Characteristics & IMAGE_SCN_LNK_NRELOC_OVFL)
    {
        if (count != MAXUSHORT || Member->Size - offset < sizeof(IMAGE_RELOCATION))
            return NULL;

        count = records->VirtualAddress;

        if (count <= MAXUSHORT)
            return NULL;

        skip = 1;
    }

    if (!PhpCoffTableEnd(Member->Size, offset, count, sizeof(IMAGE_RELOCATION), &endOffset))
        return NULL;

    *Count = count - skip;

    return PTR_ADD_OFFSET(records, skip * sizeof(IMAGE_RELOCATION));
}

/**
 * Resolves an inline COFF name or a reference to the string table.
 *
 * \param Member The object containing the string table.
 * \param Field The eight-byte name field.
 * \param Section TRUE for a section name or FALSE for a symbol name.
 * \param Length Receives the name length in bytes, excluding any terminating null.
 * \return A pointer into the field or string table, or NULL for an invalid reference.
 * \remarks An inline name need not be null-terminated. Use the returned length.
 */
_Ret_maybenull_
PCSTR PhCoffName(
    _In_ PPH_COFF_MEMBER Member,
    _In_reads_bytes_(IMAGE_SIZEOF_SHORT_NAME) PCSTR Field,
    _In_ BOOLEAN Section,
    _Out_ PULONG Length
    )
{
    SIZE_T offset;
    PCSTR zero;
    SIZE_T size;

    *Length = 0;
    size = IMAGE_SIZEOF_SHORT_NAME;
    zero = memchr(Field, 0, size);

    if (zero)
        size = zero - Field;

    if (Section && Field[0] == PH_COFF_NAME_SEPARATOR)
    {
        if (!PhpCoffDecimal(PTR_ADD_OFFSET(Field, 1), size - 1, &offset))
            return NULL;
    }
    else if (!Section && !*(UNALIGNED ULONG *)Field)
    {
        offset = *(UNALIGNED ULONG *)PTR_ADD_OFFSET(Field, sizeof(ULONG));
    }
    else
    {
        *Length = (ULONG)size;

        return Field;
    }

    if (offset < sizeof(ULONG) || offset >= Member->StringSize)
        return NULL;

    Field = PTR_ADD_OFFSET(Member->Strings, offset);
    zero = memchr(Field, 0, Member->StringSize - offset);

    if (!zero)
        return NULL;

    *Length = (ULONG)(zero - Field);

    return Field;
}

/**
 * Identifies the object format and locates its section, symbol and string tables.
 *
 * \param Member The member to inspect and populate.
 * \return STATUS_SUCCESS for a recognized object, STATUS_NOT_SUPPORTED for other formats,
 * or STATUS_INVALID_IMAGE_FORMAT for malformed headers. Invalid tables can set Member->Invalid.
 */
NTSTATUS PhpCoffObject(
    _Inout_ PPH_COFF_MEMBER Member
    )
{
    PIMAGE_FILE_HEADER header;
    ANON_OBJECT_HEADER_BIGOBJ UNALIGNED *big;
    SIZE_T offset;
    SIZE_T sectionsEnd;
    ULONG symbols;
    ULONG count;
    ULONG sections;
    ULONG stride;
    ULONG length;
    BOOLEAN extended;

    if (Member->Size < sizeof(ULONG))
        return STATUS_INVALID_IMAGE_FORMAT;

    if (*(UNALIGNED ULONG *)Member->Data == PH_COFF_BITCODE_MAGIC ||
        *(UNALIGNED ULONG *)Member->Data == PH_COFF_BITCODE_WRAPPER_MAGIC)
    {
        Member->Kind = CoffBitcode;

        return STATUS_SUCCESS;
    }

    if (Member->Size < sizeof(IMAGE_FILE_HEADER))
        return STATUS_INVALID_IMAGE_FORMAT;

    header = (PVOID)Member->Data;
    extended = !header->Machine && header->NumberOfSections == MAXUSHORT;

    if (extended)
    {
        if (PhCoffShortImport(Member))
            return STATUS_SUCCESS;

        if (Member->Size < sizeof(ANON_OBJECT_HEADER))
            return STATUS_INVALID_IMAGE_FORMAT;

        big = (PVOID)Member->Data;

        if (!big->Version)
            return STATUS_INVALID_IMAGE_FORMAT;

        Member->Machine = big->Machine;

        if (big->Version < PH_COFF_BIGOBJ_MIN_VERSION ||
            !RtlEqualMemory(&big->ClassID, PH_COFF_BIGOBJ_CLASS_ID, sizeof(big->ClassID)))
        {
            Member->Kind = RtlEqualMemory(&big->ClassID, PH_COFF_LTCG_CLASS_ID, sizeof(big->ClassID))
                ? CoffLtcg : CoffAnonymous;

            return STATUS_SUCCESS;
        }

        if (Member->Size < sizeof(ANON_OBJECT_HEADER_BIGOBJ))
            return STATUS_INVALID_IMAGE_FORMAT;

        offset = sizeof(ANON_OBJECT_HEADER_BIGOBJ);
        sections = big->NumberOfSections;
        symbols = big->PointerToSymbolTable;
        count = big->NumberOfSymbols;
        stride = sizeof(IMAGE_SYMBOL_EX);
    }
    else
    {
        switch (header->Machine)
        {
        case IMAGE_FILE_MACHINE_I386:
        case IMAGE_FILE_MACHINE_AMD64:
        case IMAGE_FILE_MACHINE_ARM:
        case IMAGE_FILE_MACHINE_ARMNT:
        case IMAGE_FILE_MACHINE_ARM64:
        case IMAGE_FILE_MACHINE_ARM64EC:
        case IMAGE_FILE_MACHINE_ARM64X:
        case IMAGE_FILE_MACHINE_IA64:
        case IMAGE_FILE_MACHINE_THUMB:
        case IMAGE_FILE_MACHINE_CHPE_X86:
            break;
        default:
            return STATUS_NOT_SUPPORTED;
        }

        if (header->SizeOfOptionalHeader || (header->Characteristics & IMAGE_FILE_EXECUTABLE_IMAGE))
            return STATUS_NOT_SUPPORTED;

        Member->Machine = header->Machine;
        Member->Characteristics = header->Characteristics;
        offset = sizeof(IMAGE_FILE_HEADER);
        sections = header->NumberOfSections;
        symbols = header->PointerToSymbolTable;
        count = header->NumberOfSymbols;
        stride = sizeof(IMAGE_SYMBOL);
    }

    if (!PhpCoffTableEnd(Member->Size, offset, sections, sizeof(IMAGE_SECTION_HEADER), &sectionsEnd))
        return STATUS_INVALID_IMAGE_FORMAT;

    if (!sections && !symbols)
        return STATUS_INVALID_IMAGE_FORMAT;

    Member->Sections = PTR_ADD_OFFSET(Member->Data, offset);
    Member->SectionCount = sections;
    Member->Kind = extended ? CoffBig : CoffObject;
    Member->Stride = stride;

    if (!symbols && !count)
        return STATUS_SUCCESS;

    if (symbols < sectionsEnd)
    {
        Member->Invalid = TRUE;

        return STATUS_SUCCESS;
    }

    if (!PhpCoffTableEnd(Member->Size, symbols, count, stride, &offset))
    {
        Member->Invalid = TRUE;

        return STATUS_SUCCESS;
    }

    Member->Symbols = PTR_ADD_OFFSET(Member->Data, symbols);
    Member->SymbolCount = count;

    if (Member->Size - offset >= sizeof(ULONG))
    {
        length = *(UNALIGNED ULONG *)PTR_ADD_OFFSET(Member->Data, offset);

        if (length >= sizeof(ULONG) && length <= Member->Size - offset)
        {
            Member->Strings = PTR_ADD_OFFSET(Member->Data, offset);
            Member->StringSize = length;
        }
        else if (length)
        {
            Member->Invalid = TRUE;
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Frees the member array and clears the COFF view without unmapping the file.
 *
 * \param File The view to close.
 */
VOID PhCoffClose(
    _Inout_ PPH_COFF_FILE File
    )
{
    if (File->Members)
        PhFree(File->Members);

    RtlZeroMemory(File, sizeof(PH_COFF_FILE));
}

/**
 * Initializes a COFF view over a mapped object or archive.
 *
 * \param File Receives the view. Release it with PhCoffClose.
 * \param Base The mapped file. Keep the mapping valid until the view is closed.
 * \param Size The size of the mapping in bytes.
 * \return STATUS_SUCCESS if the view was initialized, or an error status on failure.
 * \remarks Incomplete archives can still be opened. Check File->Partial before using the view.
 */
NTSTATUS PhCoffOpen(
    _Out_ PPH_COFF_FILE File,
    _In_reads_bytes_(Size) PVOID Base,
    _In_ SIZE_T Size
    )
{
    NTSTATUS status;
    SIZE_T position;
    SIZE_T dataOffset;
    SIZE_T nextPosition;
    SIZE_T size;
    SIZE_T prefix;
    SIZE_T number;
    SIZE_T names;
    SIZE_T length;
    PCSTR table;
    PCSTR name;
    PCSTR end;
    ULONG i;
    ULONG indexes;
    ULONG capacity;
    PPH_COFF_MEMBER member;
    PPH_COFF_MEMBER buffer;
    PIMAGE_ARCHIVE_MEMBER_HEADER header;

    RtlZeroMemory(File, sizeof(PH_COFF_FILE));
    File->Base = Base;
    File->Size = Size;

    if (Size < sizeof(ULONG))
        return STATUS_INVALID_IMAGE_FORMAT;

    if (Size >= IMAGE_ARCHIVE_START_SIZE)
    {
        File->Thin = RtlEqualMemory(Base, PH_COFF_THIN_ARCHIVE_START, IMAGE_ARCHIVE_START_SIZE);
        File->Archive = File->Thin || RtlEqualMemory(Base, IMAGE_ARCHIVE_START, IMAGE_ARCHIVE_START_SIZE);
    }

    if (!File->Archive)
    {
        member = PhAllocateZeroSafe(sizeof(PH_COFF_MEMBER));

        if (!member)
            return STATUS_NO_MEMORY;

        member->Data = Base;
        member->Size = Size;

        status = PhpCoffObject(member);

        if (!NT_SUCCESS(status))
        {
            PhFree(member);

            return status;
        }

        File->Members = member;
        File->Count = 1;

        return STATUS_SUCCESS;
    }

    indexes = 0;
    capacity = 0;
    names = 0;
    table = NULL;
    position = IMAGE_ARCHIVE_START_SIZE;

    while (position < Size)
    {
        if (!NT_SUCCESS(RtlSizeTAdd(position, sizeof(IMAGE_ARCHIVE_MEMBER_HEADER), &dataOffset)))
            break;

        if (dataOffset > Size)
            break;

        header = PTR_ADD_OFFSET(File->Base, position);

        if (!RtlEqualMemory(header->EndHeader, IMAGE_ARCHIVE_END, sizeof(header->EndHeader)))
            break;

        if (!PhpCoffDecimal((PCSTR)header->Size, sizeof(header->Size), &size))
            break;

        if (File->Count == capacity)
        {
            SIZE_T allocationSize;

            if (capacity >= PH_COFF_MAXIMUM_MEMBER_COUNT)
                break;

            if (!capacity)
                capacity = PH_COFF_INITIAL_MEMBER_CAPACITY;
            else if (!NT_SUCCESS(RtlULongMult(capacity, 2, &capacity)))
                break;

            if (!NT_SUCCESS(RtlSizeTMult(capacity, sizeof(PH_COFF_MEMBER), &allocationSize)))
                break;

            buffer = PhReAllocateSafe(File->Members, allocationSize);

            if (!buffer)
            {
                PhCoffClose(File);
                return STATUS_NO_MEMORY;
            }

            File->Members = buffer;
        }

        member = &File->Members[File->Count];
        RtlZeroMemory(member, sizeof(PH_COFF_MEMBER));
        member->Offset = position;
        position = dataOffset;
        member->DataOffset = position;
        member->Data = PTR_ADD_OFFSET(File->Base, position);
        member->Size = size;

        if (PhpCoffDecimal((PCSTR)header->Date, sizeof(header->Date), &number))
        {
            ULONG timestamp;

            if (NT_SUCCESS(RtlSizeTToULong(number, &timestamp)))
                member->Timestamp = timestamp;
        }

        name = (PCSTR)header->Name;
        length = sizeof(header->Name);

        while (length && (name[length - 1] == ' ' || !name[length - 1]))
            length--;

        member->Name = name;
        member->NameLength = (ULONG)length;

        if (length == 1 && *name == PH_COFF_NAME_SEPARATOR)
        {
            member->Kind = indexes++ ? CoffSecondIndex : CoffIndex;
        }
        else if (length == PH_COFF_SYM64_NAME_LENGTH &&
            RtlEqualMemory(name, PH_COFF_SYM64_NAME, PH_COFF_SYM64_NAME_LENGTH))
        {
            member->Kind = CoffIndex;
        }
        else if (length == PH_COFF_LONGNAMES_MEMBER_LENGTH &&
            RtlEqualMemory(name, PH_COFF_LONGNAMES_MEMBER, PH_COFF_LONGNAMES_MEMBER_LENGTH))
        {
            member->Kind = CoffNames;
        }
        else if (length >= PH_COFF_BSD_INDEX_PREFIX_LENGTH &&
            RtlEqualMemory(name, PH_COFF_BSD_INDEX_PREFIX, PH_COFF_BSD_INDEX_PREFIX_LENGTH))
        {
            member->Kind = CoffBsdIndex;
        }
        else if (File->Thin)
        {
            member->Kind = CoffExternal;
            member->Data = NULL;
            size = 0;
        }

        if (!NT_SUCCESS(RtlSizeTAdd(position, size, &nextPosition)))
        {
            File->Partial = TRUE;
            break;
        }

        if (nextPosition > Size)
        {
            File->Partial = TRUE;
            break;
        }

        if (member->Kind == CoffNames)
        {
            names = size;
            table = (PCSTR)member->Data;
        }

        if (member->Kind == CoffUnknown &&
            length > PH_COFF_BSD_NAME_PREFIX_LENGTH &&
            RtlEqualMemory(name, PH_COFF_BSD_NAME_PREFIX, PH_COFF_BSD_NAME_PREFIX_LENGTH))
        {
            BOOLEAN success;

            success = PhpCoffDecimal(
                PTR_ADD_OFFSET(name, PH_COFF_BSD_NAME_PREFIX_LENGTH),
                length - PH_COFF_BSD_NAME_PREFIX_LENGTH,
                &prefix
                );

            if (!success)
                break;

            if (prefix > size)
                break;

            if (!NT_SUCCESS(RtlSizeTToULong(prefix, &member->NameLength)))
                break;

            if (!NT_SUCCESS(RtlSizeTAdd(position, prefix, &member->DataOffset)))
                break;

            member->Name = (PCSTR)member->Data;
            member->Data = PTR_ADD_OFFSET(member->Data, prefix);
            member->Size -= prefix;

            if (prefix >= PH_COFF_BSD_INDEX_PREFIX_LENGTH &&
                RtlEqualMemory(member->Name, PH_COFF_BSD_INDEX_PREFIX, PH_COFF_BSD_INDEX_PREFIX_LENGTH))
            {
                member->Kind = CoffBsdIndex;
            }
        }

        File->Count++;
        position = nextPosition;

        if ((size & 1) && position < Size)
            position++;
    }

    if (position != Size)
        File->Partial = TRUE;

    for (i = 0; i < File->Count; i++)
    {
        member = &File->Members[i];

        if (member->Kind != CoffUnknown && member->Kind != CoffExternal)
            continue;

        name = member->Name;
        length = member->NameLength;

        if (length > 1 && *name == PH_COFF_NAME_SEPARATOR)
        {
            if (!PhpCoffDecimal(PTR_ADD_OFFSET(name, 1), length - 1, &number))
                member->Invalid = TRUE;
            else if (number >= names)
                member->Invalid = TRUE;
            else
            {
                PCSTR tableEnd;
                ULONG nameLength;

                tableEnd = PTR_ADD_OFFSET(table, names);
                name = PTR_ADD_OFFSET(table, number);
                end = name;

                while (end < tableEnd && *end && *end != '\n')
                    end = PTR_ADD_OFFSET(end, 1);

                if (end == tableEnd)
                    member->Invalid = TRUE;
                else if (!NT_SUCCESS(RtlSizeTToULong((SIZE_T)(end - name), &nameLength)))
                    member->Invalid = TRUE;
                else
                {
                    member->Name = name;
                    member->NameLength = nameLength;
                }
            }
        }

        if (member->NameLength && member->Name[member->NameLength - 1] == PH_COFF_NAME_SEPARATOR)
            member->NameLength--;

        if (member->Data)
        {
            // Archives may contain non-object members.
            PhpCoffObject(member);
        }

        if (member->Invalid)
            File->Partial = TRUE;
    }

    return STATUS_SUCCESS;
}

/**
 * Reads the layout of an archive linker member.
 *
 * \param Member The linker member to inspect.
 * \param Index Receives the index tables and symbol count.
 * \return STATUS_SUCCESS for a valid index, STATUS_NOT_SUPPORTED for an unsupported member,
 * STATUS_INTEGER_OVERFLOW for an unrepresentable count, or STATUS_INVALID_IMAGE_FORMAT for malformed data.
 */
NTSTATUS PhCoffIndex(
    _In_ PPH_COFF_MEMBER Member,
    _Out_ PPH_COFF_INDEX Index
    )
{
    PBYTE data;
    SIZE_T size;
    SIZE_T offset;
    ULONG count;
    ULONG width;

    RtlZeroMemory(Index, sizeof(PH_COFF_INDEX));

    if (Member->Kind != CoffIndex && Member->Kind != CoffSecondIndex)
        return STATUS_NOT_SUPPORTED;

    data = Member->Data;
    size = Member->Size;
    width = Member->NameLength == PH_COFF_SYM64_NAME_LENGTH ? sizeof(ULONG64) : sizeof(ULONG);

    if (!data || size < width)
        return STATUS_INVALID_IMAGE_FORMAT;

    Index->End = PTR_ADD_OFFSET(data, size);
    Index->Width = width;
    Index->Offsets = PTR_ADD_OFFSET(data, width);
    count = *(UNALIGNED ULONG *)data;

    if (Member->Kind == CoffSecondIndex)
    {
        if (!PhpCoffTableEnd(size, sizeof(ULONG), count, sizeof(ULONG), &offset))
            return STATUS_INVALID_IMAGE_FORMAT;

        if (size - offset < sizeof(ULONG))
            return STATUS_INVALID_IMAGE_FORMAT;

        Index->Members = count;
        count = *(UNALIGNED ULONG *)PTR_ADD_OFFSET(data, offset);

        if (!NT_SUCCESS(RtlSizeTAdd(offset, sizeof(ULONG), &offset)))
            return STATUS_INTEGER_OVERFLOW;

        Index->Indices = PTR_ADD_OFFSET(data, offset);

        if (!PhpCoffTableEnd(size, offset, count, sizeof(USHORT), &offset))
            return STATUS_INVALID_IMAGE_FORMAT;
    }
    else
    {
        if (width == sizeof(ULONG64))
        {
            if (count)
                return STATUS_INTEGER_OVERFLOW;

            count = *(UNALIGNED ULONG *)PTR_ADD_OFFSET(data, sizeof(ULONG));
        }

        count = _byteswap_ulong(count);

        if (!PhpCoffTableEnd(size, width, count, width, &offset))
            return STATUS_INVALID_IMAGE_FORMAT;
    }

    if (count > size - offset)
        return STATUS_INVALID_IMAGE_FORMAT;

    Index->Names = PTR_ADD_OFFSET(data, offset);
    Index->Count = count;

    return STATUS_SUCCESS;
}

/**
 * Finds the archive member referenced by a linker symbol.
 *
 * \param File The archive to search.
 * \param Index The linker index for the archive.
 * \param Position The zero-based symbol position in the index.
 * \return The matching member, or NULL if the position or member reference is invalid.
 */
_Ret_maybenull_
PPH_COFF_MEMBER PhCoffLookup(
    _In_ PPH_COFF_FILE File,
    _In_ PPH_COFF_INDEX Index,
    _In_ ULONG Position
    )
{
    ULONG low;
    ULONG high;
    ULONG middle;
    SIZE_T byteOffset;
    ULONG64 offset;

    if (Position >= Index->Count)
        return NULL;

    if (Index->Indices)
    {
        if (!NT_SUCCESS(RtlSizeTMult(Position, sizeof(USHORT), &byteOffset)))
            return NULL;

        Position = *(UNALIGNED USHORT *)PTR_ADD_OFFSET(Index->Indices, byteOffset);

        if (!Position || Position > Index->Members)
            return NULL;

        if (!NT_SUCCESS(RtlSizeTMult(Position - 1, sizeof(ULONG), &byteOffset)))
            return NULL;

        offset = *(UNALIGNED ULONG *)PTR_ADD_OFFSET(Index->Offsets, byteOffset);
    }
    else if (Index->Width == sizeof(ULONG64))
    {
        if (!NT_SUCCESS(RtlSizeTMult(Position, sizeof(ULONG64), &byteOffset)))
            return NULL;

        offset = _byteswap_uint64(*(UNALIGNED ULONG64 *)PTR_ADD_OFFSET(Index->Offsets, byteOffset));
    }
    else
    {
        if (!NT_SUCCESS(RtlSizeTMult(Position, sizeof(ULONG), &byteOffset)))
            return NULL;

        offset = _byteswap_ulong(*(UNALIGNED ULONG *)PTR_ADD_OFFSET(Index->Offsets, byteOffset));
    }

    low = 0;
    high = File->Count;

    while (low < high)
    {
        middle = low + (high - low) / 2;

        if (File->Members[middle].Offset == offset)
            return PTR_ADD_OFFSET(File->Members, (SIZE_T)middle * sizeof(PH_COFF_MEMBER));

        if (File->Members[middle].Offset < offset)
            low = middle + 1;
        else
            high = middle;
    }

    return NULL;
}

/**
 * Scans a directive while preserving quoted whitespace and escaped quotes.
 *
 * \param Text The directive section data.
 * \param Size The section size in bytes.
 * \param Cursor The starting byte offset. Receives the offset immediately after the directive.
 * \param Length Receives the directive length in bytes, or zero if no directive was found.
 * \return The byte offset of the first character after leading whitespace.
 */
ULONG PhCoffDirective(
    _In_reads_bytes_(Size) PCSTR Text,
    _In_ ULONG Size,
    _Inout_ PULONG Cursor,
    _Out_ PULONG Length
    )
{
    BOOLEAN quoted;
    ULONG start;
    ULONG i;
    ULONG slashes;

    quoted = FALSE;
    slashes = 0;
    i = *Cursor;

    while (i < Size && (UCHAR)Text[i] <= ' ')
        i++;

    start = i;

    for (; i < Size; i++)
    {
        if (!Text[i] || (!quoted && (UCHAR)Text[i] <= ' '))
            break;

        if (Text[i] == '"' && !(slashes & 1))
            quoted = !quoted;

        slashes = Text[i] == '\\' ? slashes + 1 : 0;
    }

    *Length = i - start;
    *Cursor = i;

    return start;
}
