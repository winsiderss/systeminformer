/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010
 *     dmex    2017-2026
 *     jxy-s   2023
 *
 */

#include <ph.h>
#include <phintrin.h>
#include <mapimg.h>

/**
 * Initializes a mapped PE image structure from a memory view.
 *
 * \param MappedImage A pointer to a structure that receives the mapped image information.
 * \param ViewBase The base address of the mapped view containing the PE image.
 * \param ViewSize The size of the mapped view in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function validates the DOS and NT headers, verifies signatures, and initializes
 * the MappedImage structure with pointers to key PE structures. All memory accesses are
 * protected with structured exception handling.
 */
NTSTATUS PhInitializeMappedImage(
    _Out_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize
    )
{
    PIMAGE_DOS_HEADER dosHeader;
    PIMAGE_NT_HEADERS ntHeaders;
    ULONG_PTR dosHeaderOffset;
    ULONG_PTR ntHeadersOffset;
    ULONG directoryOffset;

    memset(MappedImage, 0, sizeof(PH_MAPPED_IMAGE));
    MappedImage->ViewBase = ViewBase;
    MappedImage->ViewSize = ViewSize;

    if (ViewSize < sizeof(IMAGE_DOS_HEADER))
        return STATUS_INVALID_VIEW_SIZE;

    // Get a pointer to the base address and probe it.

    dosHeaderOffset = (ULONG_PTR)ViewBase;

    if (dosHeaderOffset == 0 || dosHeaderOffset == SIZE_MAX)
        return STATUS_INVALID_PARAMETER;

    // Get a pointer to the dos headers and probe it.

    dosHeader = (PIMAGE_DOS_HEADER)dosHeaderOffset;

    __try
    {
        PhMappedImageProbe(MappedImage, dosHeader, sizeof(IMAGE_DOS_HEADER));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    MappedImage->Signature = dosHeader->e_magic;

    // Check the initial MZ.

    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE)
        return STATUS_INVALID_IMAGE_NOT_MZ;

    // Get a pointer to the nt headers and probe it.

    ntHeadersOffset = (ULONG_PTR)dosHeader->e_lfanew;

    if (ntHeadersOffset >= ViewSize || ntHeadersOffset >= RTL_IMAGE_MAX_DOS_HEADER)
        return STATUS_INVALID_IMAGE_FORMAT;

    // Get a pointer to the optional headers and probe it.

    ntHeaders = (PIMAGE_NT_HEADERS)PTR_ADD_OFFSET(dosHeader, ntHeadersOffset);

    __try
    {
        // Through Magic, not up to it: the checks below read Magic before SizeOfOptionalHeader has
        // said whether an optional header is there at all.
        PhMappedImageProbe(
            MappedImage,
            ntHeaders,
            RTL_SIZEOF_THROUGH_FIELD(IMAGE_NT_HEADERS, OptionalHeader.Magic)
            );
        PhMappedImageProbe(
            MappedImage,
            ntHeaders,
            UFIELD_OFFSET(IMAGE_NT_HEADERS, OptionalHeader) +
            ntHeaders->FileHeader.SizeOfOptionalHeader +
            ntHeaders->FileHeader.NumberOfSections * IMAGE_SIZEOF_SECTION_HEADER
            );
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // Check the signature and verify the magic.

    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (
        ntHeaders->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
        ntHeaders->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC
        )
        return STATUS_INVALID_IMAGE_FORMAT;

    // The magic says which optional header this is, but only SizeOfOptionalHeader says how much of
    // one the file actually carries, and everything below reads the fields the magic implies.

    if (ntHeaders->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        directoryOffset = UFIELD_OFFSET(IMAGE_OPTIONAL_HEADER32, DataDirectory);
    else
        directoryOffset = UFIELD_OFFSET(IMAGE_OPTIONAL_HEADER64, DataDirectory);

    // The header has to reach NumberOfRvaAndSizes. What that count claims is not judged here:
    // Windows runs an image claiming more directories than the header carries, so the count is
    // held to the header where a directory is read rather than refusing the image outright.

    if (ntHeaders->FileHeader.SizeOfOptionalHeader < directoryOffset)
        return STATUS_INVALID_IMAGE_FORMAT;

    // Get a pointer to the first section.

    MappedImage->NtHeaders = ntHeaders;
    MappedImage->Magic = ntHeaders->OptionalHeader.Magic;
    MappedImage->NumberOfSections = ntHeaders->FileHeader.NumberOfSections;
    MappedImage->Sections = IMAGE_FIRST_SECTION(ntHeaders);

    return STATUS_SUCCESS;
}

/**
 * Loads a PE image file into memory and initializes a mapped image structure.
 *
 * \param FileName The path to the PE image file. Specify NULL to use FileHandle.
 * \param FileHandle A handle to an open file. Specify NULL to use FileName.
 * \param MappedImage A pointer to a structure that receives the mapped image information.
 * \return NTSTATUS Successful or errant status.
 * \remarks The entire file is mapped into memory using a section object. The caller must
 * call PhUnloadMappedImage() to release resources when finished.
 */
NTSTATUS PhLoadMappedImage(
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PVOID viewBase;
    SIZE_T viewSize;

    status = PhMapViewOfEntireFile(
        FileName,
        FileHandle,
        &viewBase,
        &viewSize
        );

    if (NT_SUCCESS(status))
    {
        status = PhInitializeMappedImage(
            MappedImage,
            viewBase,
            viewSize
            );

        if (!NT_SUCCESS(status))
        {
            PhUnloadMappedImage(MappedImage);
        }
    }

    return status;
}

/**
 * Loads an image file into memory and initializes a mapped image structure, with support for
 * multiple image formats (PE and ELF).
 *
 * \param FileName The path to the image file as a string reference. Specify NULL to use FileHandle.
 * \param FileHandle A handle to an open file. Specify NULL to use FileName.
 * \param MappedImage A pointer to a structure that receives the mapped image information.
 * \return NTSTATUS Successful or errant status.
 * \retval STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT The image format is not recognized.
 * \remarks This function detects the image type based on the signature and initializes it
 * appropriately. Supported formats include PE (IMAGE_DOS_SIGNATURE) and ELF (IMAGE_ELF_SIGNATURE).
 */
NTSTATUS PhLoadMappedImageEx(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PVOID viewBase;
    SIZE_T viewSize;

    status = PhMapViewOfEntireFileEx(
        FileName,
        FileHandle,
        &viewBase,
        &viewSize
        );

    if (NT_SUCCESS(status))
    {
        MappedImage->Signature = *(PUSHORT)viewBase;
        MappedImage->ViewBase = viewBase;
        MappedImage->ViewSize = viewSize;
        MappedImage->Flags = 0;
        MappedImage->Spare = 0;

        switch (MappedImage->Signature)
        {
        case IMAGE_DOS_SIGNATURE:
            {
                status = PhInitializeMappedImage(
                    MappedImage,
                    viewBase,
                    viewSize
                    );
            }
            break;
        case IMAGE_ELF_SIGNATURE:
            {
                status = PhInitializeMappedWslImage(
                    MappedImage,
                    viewBase,
                    viewSize
                    );
            }
            break;
        default:
            status = STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT;
            break;
        }

        if (!NT_SUCCESS(status))
        {
            PhUnloadMappedImage(MappedImage);
        }
    }

    return status;
}

/**
 * Loads mapped image no execute.
 *
 * \param FileName The FileName parameter.
 * \param FileHandle The FileHandle parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhLoadMappedImageNoExecute(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    BOOLEAN openedFile = FALSE;
    HANDLE sectionHandle;
    PVOID viewBase;
    SIZE_T viewSize;

    if (!FileName && !FileHandle)
        return STATUS_INVALID_PARAMETER_MIX;

    if (!FileHandle)
    {
        status = PhCreateFile(
            &FileHandle,
            FileName,
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | FILE_EXECUTE | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (!NT_SUCCESS(status))
            return status;

        openedFile = TRUE;
    }

    status = PhCreateSection(
        &sectionHandle,
        SECTION_QUERY | SECTION_MAP_READ,
        NULL,
        PAGE_READONLY,
        SEC_IMAGE_NO_EXECUTE,
        FileHandle
        );

    if (openedFile)
        NtClose(FileHandle);

    if (!NT_SUCCESS(status))
        return status;

    viewBase = NULL;
    viewSize = 0;

    status = PhMapViewOfSection(
        sectionHandle,
        NtCurrentProcess(),
        &viewBase,
        0,
        NULL,
        &viewSize,
        ViewUnmap,
        WindowsVersion < WINDOWS_10_RS2 ? 0 : MEM_MAPPED,
        PAGE_READONLY
        );

    NtClose(sectionHandle);

    if (status == STATUS_IMAGE_NOT_AT_BASE)
        status = STATUS_SUCCESS;

    if (!NT_SUCCESS(status))
        return status;

    status = PhInitializeMappedImage(
        MappedImage,
        viewBase,
        viewSize
        );

    if (NT_SUCCESS(status))
    {
        MappedImage->Flags |= PH_MAPPED_IMAGE_FLAG_SEC_IMAGE;
    }
    else
    {
        PhUnloadMappedImage(MappedImage);
    }

    return status;
}

/**
 * Loads mapped image header page size.
 *
 * \param FileName The FileName parameter.
 * \param FileHandle The FileHandle parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhLoadMappedImageHeaderPageSize(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    BOOLEAN openedFile = FALSE;
    LARGE_INTEGER sectionSize;
    HANDLE sectionHandle;
    SIZE_T viewSize;
    PVOID viewBase;

    if (!FileName && !FileHandle)
        return STATUS_INVALID_PARAMETER_MIX;

    if (!FileHandle)
    {
        status = PhCreateFile(
            &FileHandle,
            FileName,
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (!NT_SUCCESS(status))
            return status;

        openedFile = TRUE;
    }

    sectionSize.QuadPart = PAGE_SIZE;

    status = PhCreateSection(
        &sectionHandle,
        SECTION_QUERY | SECTION_MAP_READ,
        &sectionSize,
        PAGE_READONLY,
        SEC_COMMIT,
        FileHandle
        );

    if (openedFile)
        NtClose(FileHandle);

    if (!NT_SUCCESS(status))
        return status;

    viewSize = PAGE_SIZE;
    viewBase = NULL;

    status = PhMapViewOfSection(
        sectionHandle,
        NtCurrentProcess(),
        &viewBase,
        0,
        NULL,
        &viewSize,
        ViewUnmap,
        0,
        PAGE_READONLY
        );

    NtClose(sectionHandle);

    if (!NT_SUCCESS(status))
        return status;

    status = PhInitializeMappedImage(
        MappedImage,
        viewBase,
        viewSize
        );

    return status;
}

/**
 * Releases resources associated with a mapped image.
 *
 * \param MappedImage A pointer to the mapped image structure to unload.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function unmaps the view and releases associated memory. The MappedImage
 * structure should not be used after this function is called.
 */
NTSTATUS PhUnloadMappedImage(
    _Inout_ PPH_MAPPED_IMAGE MappedImage
    )
{
    if (MappedImage->ViewBase)
    {
        PhUnmapViewOfSection(NtCurrentProcess(), MappedImage->ViewBase);
        MappedImage->ViewBase = NULL;
    }

    return STATUS_SUCCESS;
}

/**
 * Loads only the header portion of a PE image file into memory.
 *
 * \param FileName The path to the PE image file as a string reference. Specify NULL to use FileHandle.
 * \param FileHandle A handle to an open file. Specify NULL to use FileName.
 * \param MappedImage A pointer to a structure that receives the mapped image header information.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function reads only the first page (4KB) of the file, which contains the DOS
 * and NT headers. This is more efficient than mapping the entire file when only header
 * information is needed. Call PhUnloadMappedImageHeaderFromFile() to release resources.
 */
NTSTATUS PhLoadMappedImageHeaderFromFile(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    BOOLEAN openedFile = FALSE;
    PVOID viewBase;
    LARGE_INTEGER byteOffset;
    ULONG bytesRead;

    if (!FileName && !FileHandle)
        return STATUS_INVALID_PARAMETER_MIX;

    if (!FileHandle)
    {
        status = PhCreateFile(
            &FileHandle,
            FileName,
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (!NT_SUCCESS(status))
            return status;

        openedFile = TRUE;
    }

    viewBase = PhAllocatePageZero(PAGE_SIZE);

    if (!viewBase)
    {
        if (openedFile)
            NtClose(FileHandle);

        return STATUS_NO_MEMORY;
    }

    byteOffset.QuadPart = 0;
    bytesRead = 0;

    status = PhReadFile(
        FileHandle,
        viewBase,
        PAGE_SIZE,
        &byteOffset,
        &bytesRead
        );

    if (status == STATUS_END_OF_FILE && bytesRead > 0)
        status = STATUS_SUCCESS;

    if (openedFile)
        NtClose(FileHandle);

    if (!NT_SUCCESS(status))
    {
        PhFreePage(viewBase);
        return status;
    }

    status = PhInitializeMappedImage(
        MappedImage,
        viewBase,
        PAGE_SIZE
        );

    if (!NT_SUCCESS(status))
    {
        PhUnloadMappedImageHeaderFromFile(MappedImage);
    }

    return status;
}

/**
 * Releases resources associated with a mapped image header loaded from a file.
 *
 * \param MappedImage A pointer to the mapped image header structure to unload.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhUnloadMappedImageHeaderFromFile(
    _Inout_ PPH_MAPPED_IMAGE MappedImage
    )
{
    if (MappedImage->ViewBase)
    {
        PhFreePage(MappedImage->ViewBase);
        MappedImage->ViewBase = NULL;
    }

    return STATUS_SUCCESS;
}

/**
 * Maps an entire file into memory using a section object.
 *
 * \param FileName The path to the file. Specify NULL to use FileHandle.
 * \param FileHandle A handle to an open file. Specify NULL to use FileName.
 * \param ViewBase A pointer that receives the base address of the mapped view.
 * \param ViewSize A pointer that receives the size of the mapped view.
 * \return NTSTATUS Successful or errant status.
 * \remarks The file is mapped read-only. The caller must unmap the view using
 * PhUnmapViewOfSection() when finished.
 */
NTSTATUS PhMapViewOfEntireFile(
    _In_opt_ PCWSTR FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PVOID *ViewBase,
    _Out_ PSIZE_T ViewSize
    )
{
    NTSTATUS status;
    BOOLEAN openedFile = FALSE;
    LARGE_INTEGER sectionSize;
    HANDLE sectionHandle;
    SIZE_T viewSize;
    PVOID viewBase;

    if (!FileName && !FileHandle)
        return STATUS_INVALID_PARAMETER_MIX;

    // Open the file if we weren't supplied a file handle.

    if (!FileHandle)
    {
        status = PhCreateFileWin32(
            &FileHandle,
            FileName,
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (!NT_SUCCESS(status))
            return status;

        openedFile = TRUE;
    }

    // Get the file size and create the section.

    status = PhGetFileSize(FileHandle, &sectionSize);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhCreateSection(
        &sectionHandle,
        SECTION_QUERY | SECTION_MAP_READ,
        &sectionSize,
        PAGE_READONLY,
        SEC_COMMIT,
        FileHandle
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Map the section.

    viewSize = (SIZE_T)sectionSize.QuadPart;
    viewBase = NULL;

    status = PhMapViewOfSection(
        sectionHandle,
        NtCurrentProcess(),
        &viewBase,
        0,
        NULL,
        &viewSize,
        ViewUnmap,
        0,
        PAGE_READONLY
        );

    NtClose(sectionHandle);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    *ViewBase = viewBase;
    *ViewSize = (SIZE_T)sectionSize.QuadPart;

CleanupExit:
    if (openedFile)
        NtClose(FileHandle);

    return status;
}

/**
 * Maps view of entire file ex.
 *
 * \param FileName The FileName parameter.
 * \param FileHandle The FileHandle parameter.
 * \param ViewBase The ViewBase parameter.
 * \param ViewSize The ViewSize parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMapViewOfEntireFileEx(
    _In_opt_ PCPH_STRINGREF FileName,
    _In_opt_ HANDLE FileHandle,
    _Out_ PVOID *ViewBase,
    _Out_ PSIZE_T ViewSize
    )
{
    NTSTATUS status;
    BOOLEAN openedFile = FALSE;
    LARGE_INTEGER sectionSize;
    HANDLE sectionHandle;
    SIZE_T viewSize;
    PVOID viewBase;

    if (!FileName && !FileHandle)
        return STATUS_INVALID_PARAMETER_MIX;

    // Open the file if we weren't supplied a file handle.

    if (!FileHandle)
    {
        status = PhCreateFile(
            &FileHandle,
            FileName,
            FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (!NT_SUCCESS(status))
            return status;

        openedFile = TRUE;
    }

    // Get the file size and create the section.

    status = PhGetFileSize(FileHandle, &sectionSize);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhCreateSection(
        &sectionHandle,
        SECTION_QUERY | SECTION_MAP_READ,
        &sectionSize,
        PAGE_READONLY,
        SEC_COMMIT,
        FileHandle
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    viewSize = (SIZE_T)sectionSize.QuadPart;
    viewBase = NULL;

    // Map the section.

    status = PhMapViewOfSection(
        sectionHandle,
        NtCurrentProcess(),
        &viewBase,
        0,
        NULL,
        &viewSize,
        ViewUnmap,
        0,
        PAGE_READONLY
        );

    NtClose(sectionHandle);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    *ViewBase = viewBase;
    *ViewSize = (SIZE_T)sectionSize.QuadPart;

CleanupExit:
    if (openedFile)
        NtClose(FileHandle);

    return status;
}

/**
 * The PhMappedImagePrefetch function allows efficient use of disk hardware by issuing large,
 * concurrent I/Os where possible when the application provides a list of process address ranges
 * that are going to be accessed. Even for a single address range (e.g. a file mapping),
 * the PhMappedImagePrefetch function can provide performance improvements by issuing
 * single large I/O rather than the many smaller I/Os that would be issued via page faulting.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImagePrefetch(
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    MEMORY_RANGE_ENTRY prefetchMemoryRange[1];

    memset(prefetchMemoryRange, 0, sizeof(prefetchMemoryRange));
    prefetchMemoryRange[0].NumberOfBytes = MappedImage->ViewSize;
    prefetchMemoryRange[0].VirtualAddress = MappedImage->ViewBase;

    return PhPrefetchVirtualMemory(NtCurrentProcess(), RTL_NUMBER_OF(prefetchMemoryRange), prefetchMemoryRange);
}

/**
 * Retrieves the section alignment of a mapped PE image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \return The section alignment of the mapped image, or PAGE_SIZE if the alignment is invalid.
 */
ULONG_PTR PhMappedImageGetSectionAlignment(
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    ULONG_PTR alignment = 0;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        alignment = MappedImage->NtHeaders32->OptionalHeader.SectionAlignment;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        alignment = MappedImage->NtHeaders->OptionalHeader.SectionAlignment;
    }

    if (alignment == 0 || alignment > (ULONG_PTR_C(16) * ULONG_PTR_C(1024) * ULONG_PTR_C(1024)))
        alignment = PAGE_SIZE;

    return alignment;
}

/**
 * Retrieves a section header by name from a mapped image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Name The name of the section to find (e.g., ".text", ".data").
 * \param IgnoreCase TRUE to perform a case-insensitive comparison, FALSE for case-sensitive.
 * \return A pointer to the section header if found, otherwise NULL.
 */
PIMAGE_SECTION_HEADER PhMappedImageSectionByName(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ BOOLEAN IgnoreCase
    )
{
    for (USHORT i = 0; i < MappedImage->NumberOfSections; i++)
    {
        WCHAR sectionName[IMAGE_SIZEOF_SHORT_NAME + 1];

        if (NT_SUCCESS(PhGetMappedImageSectionName(
            &MappedImage->Sections[i],
            sectionName,
            RTL_NUMBER_OF(sectionName),
            NULL
            )) && PhEqualStringZ(sectionName, Name, IgnoreCase))
        {
            return &MappedImage->Sections[i];
        }
    }

    return NULL;
}

/**
 * Locates the section that contains a given relative virtual address (RVA).
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Rva The 64-bit relative virtual address to locate.
 * \return A pointer to the section header containing the RVA, otherwise NULL.
 * \remarks This is a 64-bit variant that handles extended RVA values. Note that standard
 * PE section headers use 32-bit fields, so this is primarily for compatibility with
 * extended formats or calculations that produce 64-bit intermediates.
 */
NTSTATUS PhMappedImageRvaToSection(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Rva,
    _Out_ PIMAGE_SECTION_HEADER *Section
    )
{
    ULONG_PTR alignment = PhMappedImageGetSectionAlignment(MappedImage);

    if (!Section)
        return STATUS_INVALID_PARAMETER;

    for (USHORT i = 0; i < MappedImage->NumberOfSections; i++)
    {
        PIMAGE_SECTION_HEADER section = &MappedImage->Sections[i];
        ULONG_PTR minAddress = (ULONG_PTR)section->VirtualAddress;
        ULONG_PTR sizeOfRawData = (ULONG_PTR)section->SizeOfRawData;
        ULONG_PTR virtualSize = (ULONG_PTR)section->Misc.VirtualSize;
        ULONG_PTR maxAddress, size;

        //
        // Calculate offset within the section
        //

        if (FlagOn(MappedImage->Flags, PH_MAPPED_IMAGE_FLAG_SEC_IMAGE) && section->Misc.VirtualSize)
        {
            size = ALIGN_UP_BY(__max(virtualSize, sizeOfRawData), alignment);
        }
        else
        {
            size = ALIGN_UP_BY(sizeOfRawData, alignment);
        }

        if (!NT_SUCCESS(RtlULongPtrAdd(minAddress, size, &maxAddress)))
        {
            continue;
        }

        //
        // Check if RVA falls within this section
        //

        if (Rva >= minAddress && Rva < maxAddress)
        {
            *Section = section;
            return STATUS_SUCCESS;
        }
    }

    return STATUS_NOT_FOUND;
}

/**
 * Converts a relative virtual address (RVA) to a virtual address within the mapped image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Rva The relative virtual address to convert.
 * \return A pointer to the virtual address in the mapped view, otherwise NULL.
 * \remarks This function handles both memory-mapped images (SEC_IMAGE) and file-mapped images (SEC_COMMIT),
 * adjusting for section alignment differences.
 */
NTSTATUS PhMappedImageRvaToVa(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Rva,
    _Out_ PVOID *Va
    )
{
    ULONG_PTR imageAddress = (ULONG_PTR)MappedImage->ViewBase;
    NTSTATUS status;

    // Null RVA is invalid

    if (!Va || Rva == 0)
        return STATUS_INVALID_PARAMETER;

    // Find the section containing the RVA

    if (FlagOn(MappedImage->Flags, PH_MAPPED_IMAGE_FLAG_SEC_IMAGE))
    {
        ULONG_PTR mappedAddress;

        // Ensure RVA is within the mapped view.

        if (Rva >= MappedImage->ViewSize)
            return STATUS_FAIL_CHECK;

        // Compute mapped address: ViewBase + RVA (overflow-checked).

        status = RtlULongPtrAdd(imageAddress, Rva, &mappedAddress);

        if (!NT_SUCCESS(status))
            return status;

        *Va = (PVOID)mappedAddress;
    }
    else
    {
        PIMAGE_SECTION_HEADER section;
        ULONG_PTR fileAddress;
        ULONG_PTR sectionAddress;
        ULONG_PTR mappedAddress;

        // Find the section containing the RVA

        status = PhMappedImageRvaToSection(MappedImage, Rva, &section);

        if (!NT_SUCCESS(status))
            return status;

        // Calculate offset within the section: RVA - Section->VirtualAddress.

        status = RtlULongPtrSub(Rva, section->VirtualAddress, &sectionAddress);

        if (!NT_SUCCESS(status))
            return status;

        // Add section's file offset: SectionOffset + section->PointerToRawData.

        status = RtlULongPtrAdd(sectionAddress, section->PointerToRawData, &fileAddress);

        if (!NT_SUCCESS(status))
            return status;

        // Ensure file offset is within the mapped view.

        if (fileAddress >= MappedImage->ViewSize)
            return STATUS_FAIL_CHECK;

        // Compute mapped address: ViewBase + fileOffset (overflow-checked).

        status = RtlULongPtrAdd(imageAddress, fileAddress, &mappedAddress);

        if (!NT_SUCCESS(status))
            return status;

        *Va = (PVOID)mappedAddress;
    }

    return STATUS_SUCCESS;
}

/**
 * Converts a virtual address (VA) to a pointer within the mapped image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Va The virtual address to convert.
 * \param Section An optional pointer that receives the section header containing the address.
 * \return A pointer to the address in the mapped view, otherwise NULL.
 */
NTSTATUS PhMappedImageVaToVa(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Va,
    _Out_ PVOID *MappedVa,
    _Out_opt_ PIMAGE_SECTION_HEADER *Section
    )
{
    NTSTATUS status;
    PIMAGE_SECTION_HEADER section;
    ULONG_PTR rva;

    if (!MappedVa)
        return STATUS_INVALID_PARAMETER;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        status = RtlULongPtrSub(Va, (ULONG_PTR)MappedImage->NtHeaders32->OptionalHeader.ImageBase, &rva);

        if (!NT_SUCCESS(status))
            return status;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        status = RtlULongPtrSub(Va, (ULONG_PTR)MappedImage->NtHeaders->OptionalHeader.ImageBase, &rva);

        if (!NT_SUCCESS(status))
            return status;
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    status = PhMappedImageRvaToSection(MappedImage, rva, &section);

    if (!NT_SUCCESS(status))
        return status;

    // For SEC_IMAGE: ViewBase + RVA (direct mapping)

    if (FlagOn(MappedImage->Flags, PH_MAPPED_IMAGE_FLAG_SEC_IMAGE))
    {
        // Validate the computed offset is within the view.

        if (rva >= MappedImage->ViewSize)
            return STATUS_INVALID_PARAMETER;

        *MappedVa = PTR_ADD_OFFSET(MappedImage->ViewBase, rva);
    }
    else
    {
        ULONG_PTR fileOffset;
        ULONG_PTR sectionOffset;
        ULONG_PTR mappedAddress;

        // Calculate offset within the section: RVA - Section->VirtualAddress.

        status = RtlULongPtrSub(rva, section->VirtualAddress, &sectionOffset);

        if (!NT_SUCCESS(status))
            return status;

        // Add section's file offset: SectionOffset + section->PointerToRawData.

        status = RtlULongPtrAdd(sectionOffset, section->PointerToRawData, &fileOffset);

        if (!NT_SUCCESS(status))
            return status;

        // Ensure file offset is within the mapped view.

        if (fileOffset >= MappedImage->ViewSize)
            return STATUS_INVALID_PARAMETER;

        // Compute mapped address: ViewBase + fileOffset (overflow-checked).

        status = RtlULongPtrAdd((ULONG_PTR)MappedImage->ViewBase, fileOffset, &mappedAddress);

        if (!NT_SUCCESS(status))
            return status;

        *MappedVa = (PVOID)mappedAddress;
    }

    if (Section)
        *Section = section;

    return STATUS_SUCCESS;
}

/**
 * Converts a relative virtual address (RVA) to a file offset within the mapped image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Rva The relative virtual address to convert.
 * \param Section An optional pointer that receives the section header containing the RVA.
 * \return A pointer representing the file offset, or NULL if the RVA is invalid or not found.
 * \remarks This function differs from PhMappedImageRvaToVa by returning a file offset pointer
 * rather than a mapped view pointer. For SEC_IMAGE mappings, it returns ViewBase + RVA.
 * For file mappings (SEC_COMMIT), it calculates the file offset by adjusting for the difference
 * between the section's virtual address and its raw data pointer. The returned pointer represents
 * an offset value and should not be dereferenced directly as memory.
 */
_Success_(return != NULL)
PVOID PhMappedImageRvaToFileOffset(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG_PTR Rva,
    _Out_opt_ PIMAGE_SECTION_HEADER *Section
    )
{
    PIMAGE_SECTION_HEADER section;

    if (Rva == 0)
        return NULL;

    if (!NT_SUCCESS(PhMappedImageRvaToSection(MappedImage, Rva, &section)))
        return NULL;

    if (Section)
        *Section = section;

    if (FlagOn(MappedImage->Flags, PH_MAPPED_IMAGE_FLAG_SEC_IMAGE))
    {
        return PTR_ADD_OFFSET(MappedImage->ViewBase, Rva);
    }
    else
    {
        ULONG_PTR fileOffset;
        ULONG_PTR sectionOffset;

        // For SEC_COMMIT: ViewBase + (RVA - VirtualAddress) + PointerToRawData
        // Calculate file offset using 64-bit intermediate to prevent overflow
        //
        // (RVA - section->VirtualAddress) + section->PointerToRawData

        if (!NT_SUCCESS(RtlULongPtrSub(Rva, section->VirtualAddress, &sectionOffset)))
            return NULL;

        // Validate the computed offset is within the view.

        if (sectionOffset >= section->Misc.VirtualSize)
            return NULL;
        if (sectionOffset >= section->SizeOfRawData)
            return NULL;

        // Validate the computed offset is within the view.

        if (!NT_SUCCESS(RtlULongPtrAdd(sectionOffset, section->PointerToRawData, &fileOffset)))
            return NULL;

        // Validate the computed offset is within the view.

        if (fileOffset >= MappedImage->ViewSize)
            return NULL;

        return PTR_ADD_OFFSET(MappedImage->ViewBase, fileOffset);
    }
}

/**
 * Retrieves the name of a PE section as a Unicode string.
 *
 * \param Section A pointer to the section header.
 * \param Buffer An optional buffer that receives the section name.
 * \param Count The size of the buffer in characters.
 * \param ReturnCount An optional pointer that receives the number of characters written.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageSectionName(
    _In_ PIMAGE_SECTION_HEADER Section,
    _Out_writes_opt_z_(Count) PWSTR Buffer,
    _In_ ULONG Count,
    _Out_opt_ PULONG ReturnCount
    )
{
    NTSTATUS status;
    SIZE_T returnCount = 0;

    status = PhCopyStringZFromUtf8(
        (PCSTR)Section->Name,
        IMAGE_SIZEOF_SHORT_NAME,
        Buffer,
        Count,
        &returnCount
        );

    if (ReturnCount)
        *ReturnCount = (ULONG)returnCount;

    return status;
}

/**
 * Answers whether a data directory of the given index lies inside the optional header.
 *
 * NumberOfRvaAndSizes may claim more directories than SizeOfOptionalHeader carries, and Windows
 * runs such an image, so the header is what bounds the read.
 */
BOOLEAN PhpMappedImageDataDirectoryInHeader(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG DirectoryOffset,
    _In_ ULONG Index
    )
{
    ULONG end;

    if (!NT_SUCCESS(RtlULongAdd(Index, 1, &end)))
        return FALSE;
    if (!NT_SUCCESS(RtlULongMult(end, sizeof(IMAGE_DATA_DIRECTORY), &end)))
        return FALSE;
    if (!NT_SUCCESS(RtlULongAdd(end, DirectoryOffset, &end)))
        return FALSE;

    return end <= MappedImage->NtHeaders->FileHeader.SizeOfOptionalHeader;
}

/**
 * Retrieves a data directory from the PE optional header.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Index The data directory index (e.g., IMAGE_DIRECTORY_ENTRY_EXPORT).
 * \param Entry A pointer that receives the data directory structure.
 * \return NTSTATUS Successful or errant status.
 * \remarks Data directories contain RVAs and sizes for various PE structures such as
 * exports, imports, resources, base relocations, and debug information.
 */
NTSTATUS PhGetMappedImageDataDirectory(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Index,
    _Out_ PIMAGE_DATA_DIRECTORY *Entry
    )
{
    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_OPTIONAL_HEADER32 optionalHeader;
        PIMAGE_DATA_DIRECTORY dataDirectory;

        optionalHeader = (PIMAGE_OPTIONAL_HEADER32)&MappedImage->NtHeaders32->OptionalHeader;

        if (!PhpMappedImageDataDirectoryInHeader(MappedImage, UFIELD_OFFSET(IMAGE_OPTIONAL_HEADER32, DataDirectory), Index))
            return STATUS_INVALID_PARAMETER_2;

        if (Index >= optionalHeader->NumberOfRvaAndSizes)
            return STATUS_INVALID_PARAMETER_2;

        dataDirectory = &optionalHeader->DataDirectory[Index];

        if (dataDirectory->VirtualAddress && dataDirectory->Size)
        {
            *Entry = dataDirectory;
            return STATUS_SUCCESS;
        }
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_OPTIONAL_HEADER64 optionalHeader;
        PIMAGE_DATA_DIRECTORY dataDirectory;

        optionalHeader = (PIMAGE_OPTIONAL_HEADER64)&MappedImage->NtHeaders->OptionalHeader;

        if (!PhpMappedImageDataDirectoryInHeader(MappedImage, UFIELD_OFFSET(IMAGE_OPTIONAL_HEADER64, DataDirectory), Index))
            return STATUS_INVALID_PARAMETER_2;

        if (Index >= optionalHeader->NumberOfRvaAndSizes)
            return STATUS_INVALID_PARAMETER_2;

        dataDirectory = &optionalHeader->DataDirectory[Index];

        if (dataDirectory->VirtualAddress && dataDirectory->Size)
        {
            *Entry = dataDirectory;
            return STATUS_SUCCESS;
        }
    }

    return STATUS_NOT_FOUND;
}

/**
 * Gets mapped image directory entry.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Index The Index parameter.
 * \return PVOID A pointer to the requested data, or NULL if unavailable.
 */
PVOID PhGetMappedImageDirectoryEntry(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Index
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PVOID directoryEntry;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        Index,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return NULL;

    if (!NT_SUCCESS(PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &directoryEntry)))
        return NULL;

    return directoryEntry;
}

/**
 * Retrieves the load configuration directory for a mapped PE image (internal helper).
 *
 * \param MappedImage The MappedImage parameter.
 * \param Magic The Magic parameter.
 * \param ProbeLength The ProbeLength parameter.
 * \param LoadConfig The LoadConfig parameter.
 * \return NTSTATUS Successful or errant status.
 */
FORCEINLINE NTSTATUS PhpGetMappedImageLoadConfig(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ USHORT Magic,
    _In_ ULONG ProbeLength,
    _Out_ PVOID *LoadConfig
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY entry;
    PVOID loadConfig;

    if (MappedImage->Magic != Magic)
        return STATUS_INVALID_PARAMETER;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG,
        &entry
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        entry->VirtualAddress,
        &loadConfig);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, loadConfig, ProbeLength);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    *LoadConfig = loadConfig;

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image load config32.
 *
 * \param MappedImage The MappedImage parameter.
 * \param LoadConfig The LoadConfig parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageLoadConfig32(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PIMAGE_LOAD_CONFIG_DIRECTORY32 *LoadConfig
    )
{
    return PhpGetMappedImageLoadConfig(
        MappedImage,
        IMAGE_NT_OPTIONAL_HDR32_MAGIC,
        sizeof(IMAGE_LOAD_CONFIG_DIRECTORY32),
        LoadConfig
        );
}

/**
 * Gets mapped image load config64.
 *
 * \param MappedImage The MappedImage parameter.
 * \param LoadConfig The LoadConfig parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageLoadConfig64(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PIMAGE_LOAD_CONFIG_DIRECTORY64 *LoadConfig
    )
{
    return PhpGetMappedImageLoadConfig(
        MappedImage,
        IMAGE_NT_OPTIONAL_HDR64_MAGIC,
        sizeof(IMAGE_LOAD_CONFIG_DIRECTORY64),
        LoadConfig
        );
}

// Remote mapped image routines

/**
 * Initializes remote mapped image.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param ReadVirtualMemoryCallback The ReadVirtualMemoryCallback parameter.
 * \param Context The Context parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhInitializeRemoteMappedImage(
    _Out_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_opt_ PPH_READ_VIRTUAL_MEMORY_CALLBACK ReadVirtualMemoryCallback,
    _In_opt_ PVOID Context
    )
{
    memset(RemoteMappedImage, 0, sizeof(PH_REMOTE_MAPPED_IMAGE));
    RemoteMappedImage->ReadVirtualMemoryCallback = ReadVirtualMemoryCallback;
    RemoteMappedImage->Context = Context;
    return STATUS_SUCCESS;
}

/**
 * Loads remote mapped image page size.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param ProcessHandle The ProcessHandle parameter.
 * \param ViewBase The ViewBase parameter.
 * \param ViewSize The ViewSize parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhLoadRemoteMappedImagePageSize(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ HANDLE ProcessHandle,
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize
    )
{
    NTSTATUS status;
    PIMAGE_DOS_HEADER dosHeader;
    PIMAGE_NT_HEADERS ntHeaders;
    ULONG_PTR dosHeaderOffset;
    ULONG_PTR ntHeadersOffset;
    SIZE_T ntHeadersSize;

    RemoteMappedImage->ViewBase = ViewBase;
    RemoteMappedImage->ViewSize = ViewSize;

    if (ViewSize < PAGE_SIZE)
        return STATUS_INSUFFICIENT_RESOURCES;

    // Get a pointer to the base address and probe it.

    dosHeaderOffset = (ULONG_PTR)ViewBase;

    if (dosHeaderOffset == 0 || dosHeaderOffset == SIZE_MAX)
        return STATUS_INVALID_PARAMETER;

    // Read one page and validate both headers.

    dosHeader = PhAllocatePageZero(PAGE_SIZE);

    if (!dosHeader)
    {
        return STATUS_NO_MEMORY;
    }

    if (RemoteMappedImage->ReadVirtualMemoryCallback)
    {
        status = RemoteMappedImage->ReadVirtualMemoryCallback(
            ProcessHandle,
            ViewBase,
            dosHeader,
            PAGE_SIZE,
            NULL,
            RemoteMappedImage->Context
            );
    }
    else
    {
        status = PhReadVirtualMemory(
            ProcessHandle,
            ViewBase,
            dosHeader,
            PAGE_SIZE,
            NULL
            );
    }

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Check the initial MZ.

    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE)
    {
        status = STATUS_INVALID_IMAGE_NOT_MZ;
        goto CleanupExit;
    }

    // Get a pointer to the IMAGE_NT_HEADERS and probe it.

    ntHeadersOffset = (ULONG_PTR)dosHeader->e_lfanew;

    if (ntHeadersOffset == 0 || ntHeadersOffset >= ViewSize || ntHeadersOffset >= RTL_IMAGE_MAX_DOS_HEADER)
    {
        status = STATUS_INVALID_IMAGE_NOT_MZ;
        goto CleanupExit;
    }

    if (ntHeadersOffset + sizeof(IMAGE_NT_HEADERS) >= PAGE_SIZE)
    {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto CleanupExit;
    }

    ntHeaders = (PIMAGE_NT_HEADERS)PTR_ADD_OFFSET(dosHeader, ntHeadersOffset);

    // Check the signature and verify the magic.

    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE)
    {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto CleanupExit;
    }

    if (
        ntHeaders->FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER32) &&
        ntHeaders->FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64)
        )
    {
        status = STATUS_BAD_FILE_TYPE;
        goto CleanupExit;
    }

    RemoteMappedImage->Magic = ntHeaders->OptionalHeader.Magic;

    if (
        RemoteMappedImage->Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
        RemoteMappedImage->Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC
        )
    {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto CleanupExit;
    }

    RemoteMappedImage->NumberOfSections = ntHeaders->FileHeader.NumberOfSections;

    if (RemoteMappedImage->NumberOfSections >= SCHAR_MAX)
    {
        status = STATUS_INVALID_IMAGE_FORMAT;
        goto CleanupExit;
    }

    // Get the total size and verify in the whole thing.

    ntHeadersSize = UFIELD_OFFSET(IMAGE_NT_HEADERS, OptionalHeader) +
        ntHeaders->FileHeader.SizeOfOptionalHeader +
        RemoteMappedImage->NumberOfSections * IMAGE_SIZEOF_SECTION_HEADER;

    if (ntHeadersSize + ntHeadersOffset + sizeof(IMAGE_NT_HEADERS) >= PAGE_SIZE)
    {
        status = STATUS_INSUFFICIENT_RESOURCES;
        goto CleanupExit;
    }

    RemoteMappedImage->ProcessHandle = ProcessHandle;
    RemoteMappedImage->NtHeaders = ntHeaders;
    RemoteMappedImage->Sections = IMAGE_FIRST_SECTION(RemoteMappedImage->NtHeaders);
    RemoteMappedImage->PageCache = dosHeader;

CleanupExit:

    if (!NT_SUCCESS(status))
    {
        PhFreePage(dosHeader);
    }

    return status;
}

/**
 * Loads remote mapped image.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param ProcessHandle The ProcessHandle parameter.
 * \param ViewBase The ViewBase parameter.
 * \param ViewSize The ViewSize parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhLoadRemoteMappedImage(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ HANDLE ProcessHandle,
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize
    )
{
    NTSTATUS status;
    IMAGE_DOS_HEADER dosHeader;
    IMAGE_NT_HEADERS ntHeaders;
    ULONG_PTR dosHeaderOffset;
    ULONG_PTR ntHeadersOffset;
    SIZE_T ntHeadersSize;

    status = PhLoadRemoteMappedImagePageSize(
        RemoteMappedImage,
        ProcessHandle,
        ViewBase,
        ViewSize
        );

    if (NT_SUCCESS(status) || status != STATUS_INSUFFICIENT_RESOURCES)
        return status;

    RemoteMappedImage->ViewBase = ViewBase;
    RemoteMappedImage->ViewSize = ViewSize;

    if (ViewSize < sizeof(IMAGE_DOS_HEADER))
        return STATUS_INVALID_IMAGE_FORMAT;

    // Get a pointer to the base address and probe it.

    dosHeaderOffset = (ULONG_PTR)ViewBase;

    if (dosHeaderOffset == 0 || dosHeaderOffset == SIZE_MAX)
        return STATUS_INVALID_PARAMETER;

    if (RemoteMappedImage->ReadVirtualMemoryCallback)
    {
        status = RemoteMappedImage->ReadVirtualMemoryCallback(
            ProcessHandle,
            ViewBase,
            &dosHeader,
            sizeof(IMAGE_DOS_HEADER),
            NULL,
            RemoteMappedImage->Context
            );
    }
    else
    {
        status = PhReadVirtualMemory(
            ProcessHandle,
            ViewBase,
            &dosHeader,
            sizeof(IMAGE_DOS_HEADER),
            NULL
            );
    }

    if (!NT_SUCCESS(status))
        return status;

    // Check the initial MZ.

    if (dosHeader.e_magic != IMAGE_DOS_SIGNATURE)
        return STATUS_INVALID_IMAGE_NOT_MZ;

    // Get a pointer to the IMAGE_NT_HEADERS and probe it.

    ntHeadersOffset = (ULONG_PTR)dosHeader.e_lfanew;

    if (ntHeadersOffset == 0 || ntHeadersOffset >= ViewSize || ntHeadersOffset >= RTL_IMAGE_MAX_DOS_HEADER)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (RemoteMappedImage->ReadVirtualMemoryCallback)
    {
        status = RemoteMappedImage->ReadVirtualMemoryCallback(
            ProcessHandle,
            PTR_ADD_OFFSET(ViewBase, ntHeadersOffset),
            &ntHeaders,
            sizeof(IMAGE_NT_HEADERS),
            NULL,
            RemoteMappedImage->Context
            );
    }
    else
    {
        status = PhReadVirtualMemory(
            ProcessHandle,
            PTR_ADD_OFFSET(ViewBase, ntHeadersOffset),
            &ntHeaders,
            sizeof(IMAGE_NT_HEADERS),
            NULL
            );
    }

    if (!NT_SUCCESS(status))
        return status;

    // Check the signature and verify the magic.

    if (ntHeaders.Signature != IMAGE_NT_SIGNATURE)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (
        ntHeaders.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER32) &&
        ntHeaders.FileHeader.SizeOfOptionalHeader != sizeof(IMAGE_OPTIONAL_HEADER64)
        )
    {
        return STATUS_BAD_FILE_TYPE;
    }

    RemoteMappedImage->Magic = ntHeaders.OptionalHeader.Magic;

    if (
        RemoteMappedImage->Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC &&
        RemoteMappedImage->Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC
        )
        return STATUS_INVALID_IMAGE_FORMAT;

    RemoteMappedImage->NumberOfSections = ntHeaders.FileHeader.NumberOfSections;

    if (RemoteMappedImage->NumberOfSections >= SCHAR_MAX)
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    // Get the real size and read in the whole thing.

    ntHeadersSize = UFIELD_OFFSET(IMAGE_NT_HEADERS, OptionalHeader) +
        ntHeaders.FileHeader.SizeOfOptionalHeader +
        RemoteMappedImage->NumberOfSections * IMAGE_SIZEOF_SECTION_HEADER;

    if (ntHeadersSize > UInt32x32To64(1024, 1024)) // 1 MB
        return STATUS_INVALID_IMAGE_FORMAT;

    RemoteMappedImage->NtHeaders = PhAllocatePageZero(ntHeadersSize);

    if (!RemoteMappedImage->NtHeaders)
    {
        return STATUS_NO_MEMORY;
    }

    if (RemoteMappedImage->ReadVirtualMemoryCallback)
    {
        status = RemoteMappedImage->ReadVirtualMemoryCallback(
            ProcessHandle,
            PTR_ADD_OFFSET(ViewBase, ntHeadersOffset),
            RemoteMappedImage->NtHeaders,
            ntHeadersSize,
            NULL,
            RemoteMappedImage->Context
            );
    }
    else
    {
        status = PhReadVirtualMemory(
            ProcessHandle,
            PTR_ADD_OFFSET(ViewBase, ntHeadersOffset),
            RemoteMappedImage->NtHeaders,
            ntHeadersSize,
            NULL
            );
    }

    if (!NT_SUCCESS(status))
    {
        PhFreePage(RemoteMappedImage->NtHeaders);
        RemoteMappedImage->NtHeaders = NULL;
        return status;
    }

    RemoteMappedImage->ProcessHandle = ProcessHandle;
    RemoteMappedImage->Sections = IMAGE_FIRST_SECTION(RemoteMappedImage->NtHeaders);

    return STATUS_SUCCESS;
}

/**
 * Unloads remote mapped image.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhUnloadRemoteMappedImage(
    _Inout_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage
    )
{
    if (RemoteMappedImage->PageCache)
    {
        PhFreePage(RemoteMappedImage->PageCache);
        RemoteMappedImage->PageCache = NULL;
    }
    else if (RemoteMappedImage->NtHeaders)
    {
        PhFreePage(RemoteMappedImage->NtHeaders);
        RemoteMappedImage->NtHeaders = NULL;
    }

    return STATUS_SUCCESS;
}

/**
 * Gets remote mapped image data entry.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param Index The Index parameter.
 * \param Entry The Entry parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetRemoteMappedImageDataEntry(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Index,
    _Out_ PIMAGE_DATA_DIRECTORY* Entry
    )
{
    PIMAGE_DATA_DIRECTORY dataDirectory;

    if (RemoteMappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_OPTIONAL_HEADER32 optionalHeader;

        optionalHeader = (PIMAGE_OPTIONAL_HEADER32)&RemoteMappedImage->NtHeaders32->OptionalHeader;

        if (Index >= optionalHeader->NumberOfRvaAndSizes)
            return STATUS_INVALID_PARAMETER_2;

        dataDirectory = &optionalHeader->DataDirectory[Index];
    }
    else if (RemoteMappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_OPTIONAL_HEADER64 optionalHeader;

        optionalHeader = (PIMAGE_OPTIONAL_HEADER64)&RemoteMappedImage->NtHeaders->OptionalHeader;

        if (Index >= optionalHeader->NumberOfRvaAndSizes)
            return STATUS_INVALID_PARAMETER_2;

        dataDirectory = &optionalHeader->DataDirectory[Index];
    }
    else
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    if (!(dataDirectory->VirtualAddress && dataDirectory->Size))
        return STATUS_UNSUCCESSFUL;

    *Entry = dataDirectory;
    return STATUS_SUCCESS;
}

/**
 * Gets remote mapped image directory entry.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param Index The Index parameter.
 * \param DataBuffer The DataBuffer parameter.
 * \param DataLength The DataLength parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetRemoteMappedImageDirectoryEntry(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Index,
    _Out_ PVOID* DataBuffer,
    _Out_opt_ ULONG* DataLength
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PVOID dataBuffer;
    ULONG dataLength;

    status = PhGetRemoteMappedImageDataEntry(
        RemoteMappedImage,
        Index,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    if (dataDirectory->Size > 16 * 1024 * 1024) // 16 MB
        return STATUS_FAIL_CHECK;

    dataLength = dataDirectory->Size;
    dataBuffer = PhAllocatePageZero(dataLength);

    if (!dataBuffer)
        return STATUS_NO_MEMORY;

    if (RemoteMappedImage->ReadVirtualMemoryCallback)
    {
        status = RemoteMappedImage->ReadVirtualMemoryCallback(
            RemoteMappedImage->ProcessHandle,
            PTR_ADD_OFFSET(RemoteMappedImage->ViewBase, dataDirectory->VirtualAddress),
            dataBuffer,
            dataLength,
            NULL,
            RemoteMappedImage->Context
            );
    }
    else
    {
        status = PhReadVirtualMemory(
            RemoteMappedImage->ProcessHandle,
            PTR_ADD_OFFSET(RemoteMappedImage->ViewBase, dataDirectory->VirtualAddress),
            dataBuffer,
            dataLength,
            NULL
            );
    }

    if (!NT_SUCCESS(status))
    {
        PhFreePage(dataBuffer);
        return status;
    }

    if (DataBuffer)
        *DataBuffer = dataBuffer;
    if (DataLength)
        *DataLength = dataLength;

    return status;
}

/**
 * Gets remote mapped image debug entry by type.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param Type The Type parameter.
 * \param DataLength The DataLength parameter.
 * \param DataBuffer The DataBuffer parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetRemoteMappedImageDebugEntryByType(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _In_ ULONG Type,
    _Out_opt_ PULONG DataLength,
    _Out_ PPVOID DataBuffer
    )
{
    NTSTATUS status;
    PIMAGE_DEBUG_DIRECTORY debugDirectory;
    ULONG debugDirectoryLength;

    status = PhGetRemoteMappedImageDirectoryEntry(
        RemoteMappedImage,
        IMAGE_DIRECTORY_ENTRY_DEBUG,
        &debugDirectory,
        &debugDirectoryLength
        );

    if (!NT_SUCCESS(status))
        return status;

    status = STATUS_NOT_FOUND;

    for (ULONG i = 0; i < debugDirectoryLength / sizeof(IMAGE_DEBUG_DIRECTORY); i++)
    {
        PIMAGE_DEBUG_DIRECTORY entry = PTR_ADD_OFFSET(debugDirectory, UInt32x32To64(i, sizeof(IMAGE_DEBUG_DIRECTORY)));

        if (entry->Type == Type)
        {
            PVOID dataBuffer;
            ULONG dataLength;

            if (entry->SizeOfData > 16 * 1024 * 1024) // 16 MB
            {
                status = STATUS_FAIL_CHECK;
                break;
            }

            dataLength = entry->SizeOfData;
            dataBuffer = PhAllocatePageZero(dataLength);

            if (!dataBuffer)
                return STATUS_NO_MEMORY;

            if (RemoteMappedImage->ReadVirtualMemoryCallback)
            {
                status = RemoteMappedImage->ReadVirtualMemoryCallback(
                    RemoteMappedImage->ProcessHandle,
                    PTR_ADD_OFFSET(RemoteMappedImage->ViewBase, entry->AddressOfRawData),
                    dataBuffer,
                    dataLength,
                    NULL,
                    RemoteMappedImage->Context
                    );
            }
            else
            {
                status = PhReadVirtualMemory(
                    RemoteMappedImage->ProcessHandle,
                    PTR_ADD_OFFSET(RemoteMappedImage->ViewBase, entry->AddressOfRawData),
                    dataBuffer,
                    dataLength,
                    NULL
                    );
            }

            if (NT_SUCCESS(status))
            {
                if (DataLength)
                    *DataLength = dataLength;

                *DataBuffer = dataBuffer;

                status = STATUS_SUCCESS;
            }
            else
            {
                PhFreePage(dataBuffer);
            }

            break;
        }
    }

    PhFreePage(debugDirectory);

    return status;
}

/**
 * Gets remote mapped image guard flags.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param GuardFlags The GuardFlags parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetRemoteMappedImageGuardFlags(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _Out_ PULONG GuardFlags
    )
{
    NTSTATUS status;
    ULONG guardFlags = ULONG_MAX;

    if (RemoteMappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32 = NULL;
        ULONG config32Length = 0;

        status = PhGetRemoteMappedImageDirectoryEntry(
            RemoteMappedImage,
            IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG,
            &config32,
            &config32Length
            );

        if (NT_SUCCESS(status))
        {
            if (RTL_CONTAINS_FIELD(config32, min(config32->Size, config32Length), GuardFlags))
            {
                guardFlags = config32->GuardFlags;
            }
            else
            {
                status = STATUS_NOT_FOUND;
            }

            PhFreePage(config32);
        }
    }
    else
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64 = NULL;
        ULONG config64Length = 0;

        status = PhGetRemoteMappedImageDirectoryEntry(
            RemoteMappedImage,
            IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG,
            &config64,
            &config64Length
            );

        if (NT_SUCCESS(status))
        {
            if (RTL_CONTAINS_FIELD(config64, min(config64->Size, config64Length), GuardFlags))
            {
                guardFlags = config64->GuardFlags;
            }
            else
            {
                status = STATUS_NOT_FOUND;
            }

            PhFreePage(config64);
        }
    }

    if (NT_SUCCESS(status))
    {
        if (guardFlags != ULONG_MAX)
        {
            *GuardFlags = guardFlags;
        }
        else
        {
            status = STATUS_NOT_FOUND;
        }
    }

    return status;
}

/**
 * Gets remote mapped image chpeversion.
 *
 * \param RemoteMappedImage The RemoteMappedImage parameter.
 * \param CHPEVersion The CHPEVersion parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetRemoteMappedImageCHPEVersion(
    _In_ PPH_REMOTE_MAPPED_IMAGE RemoteMappedImage,
    _Out_ PULONG CHPEVersion
    )
{
    NTSTATUS status;
    PVOID entry;
    ULONG entryLength;

    *CHPEVersion = 0;

    if (!NT_SUCCESS(status = PhGetRemoteMappedImageDirectoryEntry(
        RemoteMappedImage,
        IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG,
        &entry,
        &entryLength
        )))
        return status;

    if (RemoteMappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;
        IMAGE_CHPE_METADATA_X86 chpe32;

        if (entryLength < sizeof(IMAGE_LOAD_CONFIG_DIRECTORY32))
        {
            status = STATUS_BUFFER_TOO_SMALL;
            goto CleanupExit;
        }

        config32 = entry;

        if (!RTL_CONTAINS_FIELD(config32, config32->Size, CHPEMetadataPointer) ||
            !config32->CHPEMetadataPointer)
        {
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }

        if (RemoteMappedImage->ReadVirtualMemoryCallback)
        {
            status = RemoteMappedImage->ReadVirtualMemoryCallback(
                RemoteMappedImage->ProcessHandle,
                ULongToPtr(config32->CHPEMetadataPointer),
                &chpe32,
                sizeof(chpe32),
                NULL,
                RemoteMappedImage->Context
                );
        }
        else
        {
            status = PhReadVirtualMemory(
                RemoteMappedImage->ProcessHandle,
                ULongToPtr(config32->CHPEMetadataPointer),
                &chpe32,
                sizeof(chpe32),
                NULL
                );
        }

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        *CHPEVersion = chpe32.Version;
    }
    else if (RemoteMappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;
        IMAGE_ARM64EC_METADATA chpe64;

        if (entryLength < sizeof(IMAGE_LOAD_CONFIG_DIRECTORY64))
        {
            status = STATUS_BUFFER_TOO_SMALL;
            goto CleanupExit;
        }

        config64 = entry;

        if (!RTL_CONTAINS_FIELD(config64, config64->Size, CHPEMetadataPointer) ||
            !config64->CHPEMetadataPointer)
        {
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }

        if (RemoteMappedImage->ReadVirtualMemoryCallback)
        {
            status = RemoteMappedImage->ReadVirtualMemoryCallback(
                RemoteMappedImage->ProcessHandle,
                (PVOID)config64->CHPEMetadataPointer,
                &chpe64,
                sizeof(chpe64),
                NULL,
                RemoteMappedImage->Context
                );
        }
        else
        {
            status = PhReadVirtualMemory(
                RemoteMappedImage->ProcessHandle,
                (PVOID)config64->CHPEMetadataPointer,
                &chpe64,
                sizeof(chpe64),
                NULL
                );
        }

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        *CHPEVersion = chpe64.Version;
    }

CleanupExit:

    PhFreePage(entry);

    return status;
}

// Mapped image

/**
 * Resolves an ARM64X data directory entry using dynamic relocation fixups.
 *
 * \param MappedImage A mapped 64-bit PE image.
 * \param Entry The data directory entry whose fields are to be resolved.
 * \param RelocatedEntry Receives the replacement RVA and size. The entry is
 * zeroed before the relocation table is examined.
 * \return STATUS_SUCCESS if fixups for both fields are found; otherwise an
 * error from the relocation table lookup, STATUS_NOT_SUPPORTED for an
 * unsupported table version, or STATUS_INVALID_PARAMETER.
 */
NTSTATUS PhRelocateMappedImageDataEntryARM64X(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DATA_DIRECTORY Entry,
    _Out_ PIMAGE_DATA_DIRECTORY RelocatedEntry
    )
{
    NTSTATUS status;
    ULONG vaRva;
    ULONG sizeRva;
    PIMAGE_DYNAMIC_RELOCATION_TABLE table;
    PIMAGE_DYNAMIC_RELOCATION64 reloc;
    PVOID end;

    RtlZeroMemory(RelocatedEntry, sizeof(IMAGE_DATA_DIRECTORY));

    if (MappedImage->Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        return STATUS_INVALID_PARAMETER;

    status = PhGetMappedImageDynamicRelocationsTable(MappedImage, &table);
    if (!NT_SUCCESS(status))
        return status;

    if (table->Version != 1)
        return STATUS_NOT_SUPPORTED;

    vaRva = PtrToUlong(PTR_SUB_OFFSET(Entry, MappedImage->ViewBase));
    sizeRva = PtrToUlong(PTR_SUB_OFFSET(PTR_ADD_OFFSET(Entry, sizeof(ULONG)), MappedImage->ViewBase));

#define PH_ARM64X_DIR_FIX_DONE() (vaRva == 0 && sizeRva == 0)

    reloc = PTR_ADD_OFFSET(table, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION_TABLE, Size));
    end = PTR_ADD_OFFSET(table, table->Size);

    while ((ULONG_PTR)reloc < (ULONG_PTR)end)
    {
        // Stop if the remaining table bytes cannot hold a relocation header.
        if ((ULONG_PTR)end - (ULONG_PTR)reloc < RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize))
            break;

        if (reloc->Symbol == IMAGE_DYNAMIC_RELOCATION_ARM64X)
        {
            PIMAGE_BASE_RELOCATION base;
            PVOID baseEnd;

            base = PTR_ADD_OFFSET(reloc, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize));

            // Bound the ARM64X blocks to the relocation payload and table end.
            if (reloc->BaseRelocSize > (ULONG_PTR)end - (ULONG_PTR)base)
                baseEnd = end;
            else
                baseEnd = PTR_ADD_OFFSET(base, reloc->BaseRelocSize);

            for (;;)
            {
                PIMAGE_DVRT_ARM64X_FIXUP_RECORD record;
                PVOID recordsEnd;

                if ((ULONG_PTR)baseEnd - (ULONG_PTR)base < sizeof(IMAGE_BASE_RELOCATION))
                    break;
                if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
                    break;

                record = (PIMAGE_DVRT_ARM64X_FIXUP_RECORD)base;

                if (base->SizeOfBlock > (ULONG_PTR)baseEnd - (ULONG_PTR)base)
                    recordsEnd = baseEnd;
                else
                    recordsEnd = PTR_ADD_OFFSET(base, base->SizeOfBlock);

                if (!PhPtrAdvance(&record, recordsEnd, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock)))
                    break;

                for (;;)
                {
                    SIZE_T remaining;
                    SIZE_T consumed;

                    remaining = (ULONG_PTR)recordsEnd - (ULONG_PTR)record;

                    if (remaining < sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD))
                        break;

                    if (record->Offset == 0 && record->Type == 0 && record->Size == 0)
                    {
                        // A zero record marks padding at the end of this block.
                        break;
                    }

                    if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_ZEROFILL)
                    {
                        consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD);
                    }
                    else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE)
                    {
                        consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD);
                        if (record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_2BYTES)
                            consumed += sizeof(USHORT);
                        else if (record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_4BYTES)
                            consumed += sizeof(ULONG);
                        else if (record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_8BYTES)
                            consumed += sizeof(ULONG64);
                        else
                            break;
                    }
                    else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_DELTA)
                    {
                        consumed = sizeof(IMAGE_DVRT_ARM64X_DELTA_FIXUP_RECORD);
                        consumed += sizeof(USHORT);
                    }
                    else
                    {
                        break;
                    }

                    //
                    // The complete fixup, including any value, must fit in this block.
                    //

                    if (consumed > remaining)
                        break;

                    if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE && record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_4BYTES)
                    {
                        ULONG rva = base->VirtualAddress + record->Offset;
                        ULONG value = *(ULONG UNALIGNED*)PTR_ADD_OFFSET(record, sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD));

                        if (vaRva != 0 && vaRva == rva)
                        {
                            RelocatedEntry->VirtualAddress = value;
                            vaRva = 0;
                        }
                        else if (sizeRva != 0 && sizeRva == rva)
                        {
                            RelocatedEntry->Size = value;
                            sizeRva = 0;
                        }
                    }

                    if (PH_ARM64X_DIR_FIX_DONE())
                        break;

                    if (!PhPtrAdvance(&record, recordsEnd, consumed))
                        break;
                }

                if (PH_ARM64X_DIR_FIX_DONE())
                    break;

                if (!PhPtrAdvance(&base, baseEnd, base->SizeOfBlock))
                    break;
            }
        }

        if (PH_ARM64X_DIR_FIX_DONE())
            break;

        if (!PhPtrAdvance(&reloc, end, reloc->BaseRelocSize))
            break;

        if (!PhPtrAdvance(&reloc, end, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize)))
            break;
    }

    return PH_ARM64X_DIR_FIX_DONE() ? STATUS_SUCCESS : STATUS_INVALID_PARAMETER;
}

/**
 * Retrieves export information from a mapped PE image with advanced options.
 *
 * \param Exports A pointer to a structure that receives the export information.
 * \param MappedImage A pointer to the mapped image.
 * \param Flags Flags that control the retrieval (e.g., PH_GET_IMAGE_EXPORTS_ARM64X).
 * \return NTSTATUS Successful or errant status.
 * \retval STATUS_INVALID_PARAMETER The export directory is invalid or not found.
 * \remarks This function retrieves pointers to the export directory and associated tables
 * (address table, name pointer table, ordinal table). For ARM64X images, it can relocate
 * the export directory using dynamic relocations. All memory accesses are validated with
 * structured exception handling.
 */
NTSTATUS PhGetMappedImageExportsEx(
    _Out_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Flags
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_EXPORT_DIRECTORY exportDirectory;
    ULONG nameIndex;

    Exports->NameIndexByOrdinal = NULL;
    Exports->DataDirectoryARM64X.VirtualAddress = 0;
    Exports->DataDirectoryARM64X.Size = 0;

    // Get a pointer to the export directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_EXPORT,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    if (Flags & PH_GET_IMAGE_EXPORTS_ARM64X)
    {
        status = PhRelocateMappedImageDataEntryARM64X(
            MappedImage,
            dataDirectory,
            &Exports->DataDirectoryARM64X
            );

        if (!NT_SUCCESS(status))
            return status;

        status = PhMappedImageRvaToVa(
            MappedImage,
            Exports->DataDirectoryARM64X.VirtualAddress,
            &exportDirectory);
    }
    else
    {
        status = PhMappedImageRvaToVa(
            MappedImage,
            dataDirectory->VirtualAddress,
            &exportDirectory);
    }

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, exportDirectory, sizeof(IMAGE_EXPORT_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    Exports->MappedImage = MappedImage;
    Exports->DataDirectory = dataDirectory;
    Exports->ExportDirectory = exportDirectory;
    Exports->NumberOfEntries = exportDirectory->NumberOfFunctions;

    // Get pointers to the various tables and probe them.

    status = PhMappedImageRvaToVa(
        MappedImage,
        exportDirectory->AddressOfFunctions,
        &Exports->AddressTable
        );

    if (!NT_SUCCESS(status))
        return status;

    if (!NT_SUCCESS(PhMappedImageRvaToVa(
        MappedImage,
        exportDirectory->AddressOfNames,
        &Exports->NamePointerTable
        )))
    {
        Exports->NamePointerTable = NULL;
    }

    if (!NT_SUCCESS(PhMappedImageRvaToVa(
        MappedImage,
        exportDirectory->AddressOfNameOrdinals,
        &Exports->OrdinalTable
        )))
    {
        Exports->OrdinalTable = NULL;
    }

    // Note: NamePointerTable and OrdinalTable are null for binaries
    // such as mfc140u.dll yet contain valid exports (dmex)

    // The counts come from the file, so the table sizes must not wrap on 32-bit builds.
#ifndef _WIN64
    if (exportDirectory->NumberOfFunctions > SIZE_MAX / sizeof(ULONG))
        return STATUS_INVALID_IMAGE_FORMAT;
    if (exportDirectory->NumberOfNames > SIZE_MAX / sizeof(ULONG))
        return STATUS_INVALID_IMAGE_FORMAT;
#else
    // The 32-bit counts cannot overflow SIZE_T when multiplied by sizeof(ULONG).
#endif

    __try
    {
        PhMappedImageProbe(
            MappedImage,
            Exports->AddressTable,
            (SIZE_T)exportDirectory->NumberOfFunctions * sizeof(ULONG)
            );

        if (Exports->NamePointerTable)
        {
            PhMappedImageProbe(
                MappedImage,
                Exports->NamePointerTable,
                (SIZE_T)exportDirectory->NumberOfNames * sizeof(ULONG)
                );
        }

        if (Exports->OrdinalTable)
        {
            PhMappedImageProbe(
                MappedImage,
                Exports->OrdinalTable,  // ordinal list for named exports
                (SIZE_T)exportDirectory->NumberOfNames * sizeof(USHORT)
                );
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // The ordinal and name tables are parallel.
    // Getting an index into the name table (e.g. by doing a binary
    // search) and indexing into the ordinal table will produce the
    // ordinal for that name, *unbiased* (unlike in the specification).
    // The unbiased ordinal is an index into the address table.

    if (Exports->OrdinalTable && Exports->NamePointerTable &&
        exportDirectory->NumberOfNames && exportDirectory->NumberOfFunctions)
    {
        Exports->NameIndexByOrdinal = PhAllocateZero((SIZE_T)min(exportDirectory->NumberOfFunctions, 0x10000) * sizeof(ULONG));

        // Reverse traversal preserves the first matching name in the ordinal table.
        for (nameIndex = exportDirectory->NumberOfNames; nameIndex != 0; nameIndex--)
        {
            USHORT ordinal = Exports->OrdinalTable[nameIndex - 1];

            if (ordinal < exportDirectory->NumberOfFunctions)
                Exports->NameIndexByOrdinal[ordinal] = nameIndex;
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Releases the name index allocated by PhGetMappedImageExportsEx.
 */
VOID PhDeleteMappedImageExports(
    _Inout_ PPH_MAPPED_IMAGE_EXPORTS Exports
    )
{
    PhFree(Exports->NameIndexByOrdinal);
    Exports->NameIndexByOrdinal = NULL;
}

/**
 * Retrieves export information from a mapped PE image.
 *
 * \param Exports A pointer to a structure that receives the export information.
 * \param MappedImage A pointer to the mapped image.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageExports(
    _Out_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    return PhGetMappedImageExportsEx(Exports, MappedImage, 0);
}

/**
 * Answers whether a string in the mapped view terminates before the view ends.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param String A pointer inside the mapped view.
 * \return TRUE when the string terminates inside the view.
 */
BOOLEAN PhpMappedImageStringTerminates(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCSTR String
    )
{
    PCSTR end;
    PCSTR i;

    end = PTR_ADD_OFFSET(MappedImage->ViewBase, MappedImage->ViewSize);

    for (i = String; i < end; i++)
    {
        if (*i == ANSI_NULL)
            return TRUE;
    }

    return FALSE;
}

/**
 * Retrieves information about a specific export entry by index.
 *
 * \param Exports A pointer to the export information structure.
 * \param Index The zero-based index into the export address table.
 * \param Entry A pointer to a structure that receives the export entry information.
 * \return NTSTATUS Successful or errant status.
 * \retval STATUS_PROCEDURE_NOT_FOUND The index is out of range.
 * \retval STATUS_INVALID_PARAMETER The export name pointer is invalid.
 * \remarks The function populates the entry with the ordinal, name (if exported by name),
 * and hint. The ordinal is biased (index + base ordinal).
 */
NTSTATUS PhGetMappedImageExportEntry(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_EXPORT_ENTRY Entry
    )
{
    NTSTATUS status;
    ULONG nameIndex = 0;
    BOOLEAN exportByName = FALSE;
    PCSTR name;

    if (Index >= Exports->ExportDirectory->NumberOfFunctions)
        return STATUS_PROCEDURE_NOT_FOUND;

    Entry->Ordinal = (USHORT)Index + (USHORT)Exports->ExportDirectory->Base;

    if (Exports->NameIndexByOrdinal && Index < 0x10000 && Exports->NameIndexByOrdinal[Index])
    {
        nameIndex = Exports->NameIndexByOrdinal[Index] - 1;
        exportByName = TRUE;
    }

    if (Exports->NamePointerTable && exportByName)
    {
        status = PhMappedImageRvaToVa(
            Exports->MappedImage,
            Exports->NamePointerTable[nameIndex],
            &name);

        if (!NT_SUCCESS(status))
            return status;

        // Every caller reads this as a string, so it has to end inside the view.
        if (!PhpMappedImageStringTerminates(Exports->MappedImage, name))
            return STATUS_INVALID_IMAGE_FORMAT;

        Entry->Name = name;
        Entry->Hint = nameIndex;
    }
    else
    {
        Entry->Name = NULL;
        Entry->Hint = 0;
    }

    return STATUS_SUCCESS;
}

/**
 * Locates an export by name using binary search.
 *
 * \param Exports A pointer to the export information structure.
 * \param Name The name of the export to find.
 * \return The index of the export in the name table, or ULONG_MAX if not found.
 * \remarks The export name table is sorted alphabetically, allowing for efficient binary search.
 * The returned index can be used with the ordinal table to obtain the unbiased ordinal.
 */
ULONG PhLookupMappedImageExportName(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_ PCSTR Name
    )
{
    SIZE_T length;
    LONG low;
    LONG high;
    LONG i;

    if (Exports->ExportDirectory->NumberOfNames == 0)
        return ULONG_MAX;
    if (!Exports->NamePointerTable || !Exports->OrdinalTable)
        return ULONG_MAX;

    length = strlen(Name) + sizeof(ANSI_NULL);
    low = 0;
    high = Exports->ExportDirectory->NumberOfNames - 1;

    do
    {
        PCSTR name;
        SIZE_T remaining;
        INT comparison;

        i = (low + high) / 2;

        if (!NT_SUCCESS(PhMappedImageRvaToVa(
            Exports->MappedImage,
            Exports->NamePointerTable[i],
            &name
            )))
        {
            return ULONG_MAX;
        }

        // The name lives in the image and need not terminate inside the view, so the comparison is
        // bounded by what is mapped rather than by a terminator that may not be there.
        remaining = (SIZE_T)PTR_SUB_OFFSET(
            PTR_ADD_OFFSET(Exports->MappedImage->ViewBase, Exports->MappedImage->ViewSize),
            name
            );

        comparison = strncmp(Name, name, remaining);

        // A name the view cuts short is not the name that was asked for, however far the two agree;
        // what is mapped is a prefix of it, and a prefix sorts before it.
        if (comparison == 0 && remaining < length)
            comparison = 1;

        if (comparison == 0)
            return i;
        else if (comparison < 0)
            high = i - 1;
        else
            low = i + 1;
    } while (low <= high);

    return ULONG_MAX;
}

/**
 * Retrieves the address of an exported function by name or ordinal.
 *
 * \param Exports A pointer to the export information structure.
 * \param Name The name of the exported function. Specify NULL to use Ordinal.
 * \param Ordinal The ordinal of the exported function. Specify 0 to use Name.
 * \param Function A pointer to a structure that receives the function information.
 * \return NTSTATUS Successful or errant status.
 * \retval STATUS_PROCEDURE_NOT_FOUND The function was not found.
 * \retval STATUS_INVALID_PARAMETER The forwarder name is invalid.
 * \remarks This function returns the RVA of the export. If the export is a forwarder,
 * the ForwardedName field will point to the forwarding string (e.g., "NTDLL.RtlAllocateHeap").
 */
NTSTATUS PhGetMappedImageExportFunction(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_opt_ PCSTR Name,
    _In_opt_ USHORT Ordinal,
    _Out_ PPH_MAPPED_IMAGE_EXPORT_FUNCTION Function
    )
{
    ULONG rva;

    if (Name)
    {
        ULONG index;

        index = PhLookupMappedImageExportName(Exports, Name);

        if (index == ULONG_MAX)
            return STATUS_PROCEDURE_NOT_FOUND;

        Ordinal = Exports->OrdinalTable[index] + (USHORT)Exports->ExportDirectory->Base;
    }

    Ordinal -= (USHORT)Exports->ExportDirectory->Base;

    if (Ordinal >= Exports->ExportDirectory->NumberOfFunctions)
        return STATUS_PROCEDURE_NOT_FOUND;

    rva = Exports->AddressTable[Ordinal];

    if (
        (rva >= Exports->DataDirectory->VirtualAddress) &&
        (rva < Exports->DataDirectory->VirtualAddress + Exports->DataDirectory->Size)
        )
    {
        NTSTATUS status;
        PVOID forwardedName;

        // This is a forwarder RVA.

        status = PhMappedImageRvaToVa(
            Exports->MappedImage,
            rva,
            &forwardedName
            );

        if (!NT_SUCCESS(status))
            return status;

        if (!PhpMappedImageStringTerminates(Exports->MappedImage, forwardedName))
            return STATUS_INVALID_IMAGE_FORMAT;

        Function->Function = UlongToPtr(rva);
        Function->ForwardedName = forwardedName;
    }
    else
    {
        Function->Function = UlongToPtr(rva);
        Function->ForwardedName = NULL;
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image export function remote.
 *
 * \param Exports The Exports parameter.
 * \param Name The Name parameter.
 * \param Ordinal The Ordinal parameter.
 * \param RemoteBase The RemoteBase parameter.
 * \param Function The Function parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageExportFunctionRemote(
    _In_ PPH_MAPPED_IMAGE_EXPORTS Exports,
    _In_opt_ PCSTR Name,
    _In_opt_ USHORT Ordinal,
    _In_ PVOID RemoteBase,
    _Out_ PVOID *Function
    )
{
    ULONG rva;

    if (Name)
    {
        ULONG index;

        index = PhLookupMappedImageExportName(Exports, Name);

        if (index == ULONG_MAX)
            return STATUS_PROCEDURE_NOT_FOUND;

        Ordinal = Exports->OrdinalTable[index] + (USHORT)Exports->ExportDirectory->Base;
    }

    Ordinal -= (USHORT)Exports->ExportDirectory->Base;

    if (Ordinal >= Exports->ExportDirectory->NumberOfFunctions)
        return STATUS_PROCEDURE_NOT_FOUND;

    rva = Exports->AddressTable[Ordinal];

    if (
        (rva >= Exports->DataDirectory->VirtualAddress) &&
        (rva < Exports->DataDirectory->VirtualAddress + Exports->DataDirectory->Size)
        )
    {
        // This is a forwarder RVA. Not supported for remote lookup.
        return STATUS_NOT_SUPPORTED;
    }
    else
    {
        *Function = PTR_ADD_OFFSET(RemoteBase, rva);
    }

    return STATUS_SUCCESS;
}

/**
 * Retrieves import information from a mapped PE image.
 *
 * \param Imports A pointer to a structure that receives the import information.
 * \param MappedImage A pointer to the mapped image.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageImports(
    _Out_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_IMPORT_DESCRIPTOR descriptor;
    ULONG i;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_IMPORT,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &descriptor
        );

    if (!NT_SUCCESS(status))
        return status;

    Imports->MappedImage = MappedImage;
    Imports->Flags = 0;
    Imports->DescriptorTable = descriptor;

    // Do a scan to determine how many import descriptors there are.

    i = 0;

    __try
    {
        while (TRUE)
        {
            PhMappedImageProbe(MappedImage, descriptor, sizeof(IMAGE_IMPORT_DESCRIPTOR));

            if (descriptor->OriginalFirstThunk == 0 && descriptor->FirstThunk == 0)
                break;

            descriptor++;
            i++;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    Imports->NumberOfDlls = i;

    return STATUS_SUCCESS;
}

/**
 * Retrieves information about a specific imported DLL by index.
 *
 * \param Imports A pointer to the import information structure.
 * \param Index The zero-based index of the imported DLL.
 * \param ImportDll A pointer to a structure that receives the import DLL information.
 * \return NTSTATUS Successful or errant status.
 * \retval STATUS_INVALID_PARAMETER_2 The index is out of range.
 * \retval STATUS_INVALID_PARAMETER The DLL name or thunk data is invalid.
 *
 * \remarks This function retrieves the import descriptor, DLL name, and import/name tables
 * for a specific DLL. The lookup table (OriginalFirstThunk) contains import information,
 * while the address table (FirstThunk) is patched by the loader with actual addresses.
 */
NTSTATUS PhGetMappedImageImportDll(
    _In_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll
    )
{
    NTSTATUS status;
    ULONG i;

    if (Index >= Imports->NumberOfDlls)
        return STATUS_INVALID_PARAMETER_2;

    ImportDll->MappedImage = Imports->MappedImage;
    ImportDll->Flags = Imports->Flags;

    if (!FlagOn(ImportDll->Flags, PH_MAPPED_IMAGE_DELAY_IMPORTS))
    {
        ImportDll->Descriptor = &Imports->DescriptorTable[Index];

        status = PhMappedImageRvaToVa(
            ImportDll->MappedImage,
            ImportDll->Descriptor->Name,
            &ImportDll->Name
            );

        if (!NT_SUCCESS(status))
            return status;

        if (!PhpMappedImageStringTerminates(ImportDll->MappedImage, ImportDll->Name))
            return STATUS_INVALID_IMAGE_FORMAT;

        if (ImportDll->Descriptor->OriginalFirstThunk)
        {
            if (!NT_SUCCESS(PhMappedImageRvaToVa(
                ImportDll->MappedImage,
                ImportDll->Descriptor->OriginalFirstThunk,
                &ImportDll->LookupTable
                )))
            {
                ImportDll->LookupTable = NULL;
            }
        }
        else
        {
            if (!NT_SUCCESS(PhMappedImageRvaToVa(
                ImportDll->MappedImage,
                ImportDll->Descriptor->FirstThunk,
                &ImportDll->LookupTable
                )))
            {
                ImportDll->LookupTable = NULL;
            }
        }
    }
    else
    {
        ImportDll->DelayDescriptor = &Imports->DelayDescriptorTable[Index];

        if (ImportDll->DelayDescriptor->Attributes.RvaBased)
        {
            status = PhMappedImageRvaToVa(
                ImportDll->MappedImage,
                ImportDll->DelayDescriptor->DllNameRVA,
                &ImportDll->Name
                );

            if (!NT_SUCCESS(status))
                return status;

            if (!PhpMappedImageStringTerminates(ImportDll->MappedImage, ImportDll->Name))
                return STATUS_INVALID_IMAGE_FORMAT;

            if (!NT_SUCCESS(PhMappedImageRvaToVa(
                ImportDll->MappedImage,
                ImportDll->DelayDescriptor->ImportNameTableRVA,
                &ImportDll->LookupTable
                )))
            {
                ImportDll->LookupTable = NULL;
            }
        }
        else
        {
            if (!NT_SUCCESS(PhMappedImageVaToVa(
                ImportDll->MappedImage,
                ImportDll->DelayDescriptor->DllNameRVA,
                &ImportDll->Name,
                NULL
                )))
            {
                return STATUS_INVALID_PARAMETER;
            }

            if (!PhpMappedImageStringTerminates(ImportDll->MappedImage, ImportDll->Name))
                return STATUS_INVALID_IMAGE_FORMAT;

            if (!NT_SUCCESS(PhMappedImageVaToVa(
                ImportDll->MappedImage,
                ImportDll->DelayDescriptor->ImportNameTableRVA,
                &ImportDll->LookupTable,
                NULL
                )))
            {
                ImportDll->LookupTable = NULL;
            }
        }
    }

    if (!ImportDll->LookupTable)
        return STATUS_INVALID_PARAMETER;

    // Do a scan to determine how many entries there are.

    i = 0;

    if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        UNALIGNED_PIMAGE_THUNK_DATA32 entry;

        entry = (UNALIGNED_PIMAGE_THUNK_DATA32)ImportDll->LookupTable;

        __try
        {
            while (TRUE)
            {
                PhMappedImageProbe(ImportDll->MappedImage, entry, sizeof(IMAGE_THUNK_DATA32));

                if (entry->u1.AddressOfData == 0)
                    break;

                entry++;
                i++;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }
    else if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        UNALIGNED_PIMAGE_THUNK_DATA64 entry;

        entry = (UNALIGNED_PIMAGE_THUNK_DATA64)ImportDll->LookupTable;

        __try
        {
            while (TRUE)
            {
                PhMappedImageProbe(ImportDll->MappedImage, entry, sizeof(IMAGE_THUNK_DATA64));

                if (entry->u1.AddressOfData == 0)
                    break;

                entry++;
                i++;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    ImportDll->NumberOfEntries = i;

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image import entry.
 *
 * \param ImportDll The ImportDll parameter.
 * \param Index The Index parameter.
 * \param Entry The Entry parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageImportEntry(
    _In_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll,
    _In_ ULONG Index,
    _Out_ PPH_MAPPED_IMAGE_IMPORT_ENTRY Entry
    )
{
    PIMAGE_IMPORT_BY_NAME importByName = NULL;
    NTSTATUS status;

    if (Index >= ImportDll->NumberOfEntries)
        return STATUS_INVALID_PARAMETER_2;

    if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        IMAGE_THUNK_DATA32 entry = ((PIMAGE_THUNK_DATA32)ImportDll->LookupTable)[Index];

        if (IMAGE_SNAP_BY_ORDINAL32(entry.u1.Ordinal))
        {
            Entry->Name = NULL;
            Entry->Ordinal = IMAGE_ORDINAL32(entry.u1.Ordinal);

            return STATUS_SUCCESS;
        }
        else
        {
            if (FlagOn(ImportDll->Flags, PH_MAPPED_IMAGE_DELAY_IMPORTS) && !ImportDll->DelayDescriptor->Attributes.RvaBased)
            {
                status = PhMappedImageVaToVa(ImportDll->MappedImage, entry.u1.AddressOfData, &importByName, NULL);
            }
            else
            {
                status = PhMappedImageRvaToVa(ImportDll->MappedImage, entry.u1.AddressOfData, &importByName);
            }

            if (!NT_SUCCESS(status))
                return status;
        }
    }
    else if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        IMAGE_THUNK_DATA64 entry = ((PIMAGE_THUNK_DATA64)ImportDll->LookupTable)[Index];

        if (IMAGE_SNAP_BY_ORDINAL64(entry.u1.Ordinal))
        {
            Entry->Name = NULL;
            Entry->Ordinal = IMAGE_ORDINAL64(entry.u1.Ordinal);

            return STATUS_SUCCESS;
        }
        else
        {
            if (FlagOn(ImportDll->Flags, PH_MAPPED_IMAGE_DELAY_IMPORTS) && !ImportDll->DelayDescriptor->Attributes.RvaBased)
            {
                status = PhMappedImageVaToVa(ImportDll->MappedImage, (ULONG_PTR)entry.u1.AddressOfData, &importByName, NULL);
            }
            else
            {
                status = PhMappedImageRvaToVa(ImportDll->MappedImage, (ULONG_PTR)entry.u1.AddressOfData, &importByName);
            }

            if (!NT_SUCCESS(status))
                return status;
        }
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (!importByName)
        return STATUS_INVALID_PARAMETER;

    __try
    {
        PhMappedImageProbe(ImportDll->MappedImage, importByName, sizeof(IMAGE_IMPORT_BY_NAME));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (!PhpMappedImageStringTerminates(ImportDll->MappedImage, (PCSTR)importByName->Name))
        return STATUS_INVALID_IMAGE_FORMAT;

    Entry->Name = (PSTR)importByName->Name;
    Entry->NameHint = importByName->Hint;

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image import entry rva.
 *
 * \param ImportDll The ImportDll parameter.
 * \param Index The Index parameter.
 * \param DelayImport The DelayImport parameter.
 * \return ULONG The requested value.
 */
ULONG PhGetMappedImageImportEntryRva(
    _In_ PPH_MAPPED_IMAGE_IMPORT_DLL ImportDll,
    _In_ ULONG Index,
    _In_ BOOLEAN DelayImport
    )
{
    ULONG rva = 0;
    //PVOID va;

    if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        if (DelayImport)
        {
            rva = ImportDll->DelayDescriptor->ImportAddressTableRVA + Index * sizeof(IMAGE_THUNK_DATA32);
            //va = PTR_ADD_OFFSET(ImportDll->MappedImage->NtHeaders32->OptionalHeader.ImageBase, rva);
        }
        else
        {
            rva = ImportDll->Descriptor->FirstThunk + Index * sizeof(IMAGE_THUNK_DATA32);
            //va = PTR_ADD_OFFSET(ImportDll->MappedImage->NtHeaders32->OptionalHeader.ImageBase, rva);
        }
    }
    else if (ImportDll->MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        if (DelayImport)
        {
            rva = ImportDll->DelayDescriptor->ImportAddressTableRVA + Index * sizeof(IMAGE_THUNK_DATA64);
            //va = PTR_ADD_OFFSET(ImportDll->MappedImage->NtHeaders->OptionalHeader.ImageBase, rva);
        }
        else
        {
            rva = ImportDll->Descriptor->FirstThunk + Index * sizeof(IMAGE_THUNK_DATA64);
            //va = PTR_ADD_OFFSET(ImportDll->MappedImage->NtHeaders->OptionalHeader.ImageBase, rva);
        }
    }

    return rva;
}

/**
 * Retrieves delay-load import information from a mapped PE image.
 *
 * \param Imports A pointer to a structure that receives the delay-load import information.
 * \param MappedImage A pointer to the mapped image.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageDelayImports(
    _Out_ PPH_MAPPED_IMAGE_IMPORTS Imports,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_DELAYLOAD_DESCRIPTOR descriptor;
    ULONG i;

    Imports->MappedImage = MappedImage;
    Imports->Flags = PH_MAPPED_IMAGE_DELAY_IMPORTS;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &descriptor);

    if (!NT_SUCCESS(status))
        return status;

    Imports->DelayDescriptorTable = descriptor;

    // Do a scan to determine how many import descriptors there are.

    i = 0;

    __try
    {
        while (TRUE)
        {
            PhMappedImageProbe(MappedImage, descriptor, sizeof(IMAGE_DELAYLOAD_DESCRIPTOR));

            if (descriptor->ImportAddressTableRVA == 0 && descriptor->ImportNameTableRVA == 0)
                break;

            descriptor++;
            i++;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    Imports->NumberOfDlls = i;

    return STATUS_SUCCESS;
}

/**
 * Computes a partial checksum for PE image validation.
 *
 * \param Sum The initial sum value.
 * \param Buffer A pointer to the buffer to checksum.
 * \param Count The number of 16-bit words to process.
 * \return The computed checksum value.
 * \remarks This implements the standard PE checksum algorithm used by Windows loaders
 * to verify image integrity. The algorithm processes 16-bit words with carry folding.
 */
USHORT PhCheckSum(
    _In_ ULONG Sum,
    _In_reads_(Count) PUSHORT Buffer,
    _In_ ULONG Count
    )
{
    // Preserve ULONG wraparound for an arbitrary initial Sum.
    if (Count)
    {
        Sum += *Buffer++;
        Sum = (Sum >> 16) + (Sum & 0xffff);
        Count--;
    }

#ifndef _ARM64_
    if (PhHasAVX && Count >= 16)
    {
        while (Count >= 16)
        {
            ULONG batch = min(Count / 16, 4096UL);
            ULONG lanes[8];
            __m256i total = _mm256_setzero_si256();

            Count -= batch * 16;
            do
            {
                total = _mm256_add_epi32(total, _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)Buffer)));
                total = _mm256_add_epi32(total, _mm256_cvtepu16_epi32(_mm_loadu_si128((const __m128i*)(Buffer + 8))));
                Buffer += 16;
            } while (--batch);
            _mm256_storeu_si256((__m256i*)lanes, total);
            for (ULONG i = 0; i < RTL_NUMBER_OF(lanes); i++)
            {
                Sum += lanes[i];
                Sum = (Sum >> 16) + (Sum & 0xffff);
            }
        }
        PhZeroUpper();
    }
#endif
    if (PhHasIntrinsics)
    {
        while (Count >= 8)
        {
            ULONG batch = min(Count / 8, 4096UL);
            ULONG lanes[4];
#ifdef _ARM64_
            uint32x4_t total = vdupq_n_u32(0);
#else
            __m128i total = _mm_setzero_si128();
#endif
            Count -= batch * 8;
            do
            {
#ifdef _ARM64_
                uint16x8_t value = vld1q_u16(Buffer);
                total = vaddq_u32(total, vmovl_u16(vget_low_u16(value)));
                total = vaddq_u32(total, vmovl_u16(vget_high_u16(value)));
#else
                __m128i value = _mm_loadu_si128((const __m128i*)Buffer);
                total = _mm_add_epi32(total, _mm_unpacklo_epi16(value, _mm_setzero_si128()));
                total = _mm_add_epi32(total, _mm_unpackhi_epi16(value, _mm_setzero_si128()));
#endif
                Buffer += 8;
            } while (--batch);
#ifdef _ARM64_
            vst1q_u32(lanes, total);
#else
            _mm_storeu_si128((__m128i*)lanes, total);
#endif
            for (ULONG i = 0; i < RTL_NUMBER_OF(lanes); i++)
            {
                Sum += lanes[i];
                Sum = (Sum >> 16) + (Sum & 0xffff);
            }
        }
    }

    while (Count--)
    {
        Sum += *Buffer++;
        Sum = (Sum >> 16) + (Sum & 0xffff);
    }

    Sum = (Sum >> 16) + Sum;

    return (USHORT)Sum;
}

/**
 * Computes the checksum of a mapped PE image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \return The computed checksum value.
 * \remarks This function calculates the PE image checksum using the standard algorithm.
 * The checksum field in the optional header is excluded from the calculation. The result
 * can be compared with OptionalHeader.CheckSum to verify image integrity.
 */
ULONG PhCheckSumMappedImage(
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    ULONG checkSum;
    USHORT partialSum;
    PUSHORT adjust;

    partialSum = PhCheckSum(0, (PUSHORT)MappedImage->ViewBase, (ULONG)(MappedImage->ViewSize + 1) / 2);

    // This is actually the same for 32-bit and 64-bit executables.
    adjust = (PUSHORT)&MappedImage->NtHeaders->OptionalHeader.CheckSum;

    // Subtract the existing check sum (with carry).
    partialSum -= partialSum < adjust[0];
    partialSum -= adjust[0];
    partialSum -= partialSum < adjust[1];
    partialSum -= adjust[1];

    checkSum = partialSum + (ULONG)MappedImage->ViewSize;

    return checkSum;
}

/**
 * Probes a CFG table whose size is derived from counts stored in the image.
 *
 * \param MappedImage The mapped image.
 * \param Table A pointer to the table inside the mapped view.
 * \param EntrySize The size of each table entry.
 * \param NumberOfEntries The number of entries in the table.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpMappedImageProbeCfgTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PVOID Table,
    _In_ ULONG EntrySize,
    _In_ ULONGLONG NumberOfEntries
    )
{
    SIZE_T tableSize;

    // The count comes from the file, so the product must not wrap (or truncate on 32-bit builds).
    if (NumberOfEntries > SIZE_MAX)
        return STATUS_INVALID_IMAGE_FORMAT;
    if (!NT_SUCCESS(RtlSIZETMult(EntrySize, (SIZE_T)NumberOfEntries, &tableSize)))
        return STATUS_INVALID_IMAGE_FORMAT;

    __try
    {
        PhMappedImageProbe(MappedImage, Table, tableSize);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image cfg64.
 *
 * \param CfgConfig The CfgConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageCfg64(
    _Out_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

    if (!NT_SUCCESS(status = PhGetMappedImageLoadConfig64(MappedImage, &config64)))
        return status;

    // Not every load configuration defines CFG characteristics
    if (!RTL_CONTAINS_FIELD(config64, config64->Size, GuardFlags))
        return STATUS_INVALID_VIEW_SIZE;

    CfgConfig->MappedImage = MappedImage;
    CfgConfig->EntrySize = RTL_FIELD_SIZE(IMAGE_CFG_ENTRY, Rva) +
        (ULONG)((config64->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_MASK) >> IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_SHIFT);
    CfgConfig->CfgInstrumented = !!(config64->GuardFlags & IMAGE_GUARD_CF_INSTRUMENTED);
    CfgConfig->WriteIntegrityChecks = !!(config64->GuardFlags & IMAGE_GUARD_CFW_INSTRUMENTED);
    CfgConfig->CfgFunctionTablePresent = !!(config64->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_PRESENT);
    CfgConfig->SecurityCookieUnused = !!(config64->GuardFlags & IMAGE_GUARD_SECURITY_COOKIE_UNUSED);
    CfgConfig->ProtectDelayLoadedIat = !!(config64->GuardFlags & IMAGE_GUARD_PROTECT_DELAYLOAD_IAT);
    CfgConfig->DelayLoadInDidatSection = !!(config64->GuardFlags & IMAGE_GUARD_DELAYLOAD_IAT_IN_ITS_OWN_SECTION);
    CfgConfig->EnableExportSuppression = !!(config64->GuardFlags & IMAGE_GUARD_CF_ENABLE_EXPORT_SUPPRESSION);
    CfgConfig->HasExportSuppressionInfos = !!(config64->GuardFlags & IMAGE_GUARD_CF_EXPORT_SUPPRESSION_INFO_PRESENT);
    CfgConfig->CfgLongJumpTablePresent = !!(config64->GuardFlags & IMAGE_GUARD_CF_LONGJUMP_TABLE_PRESENT);

    CfgConfig->NumberOfGuardFunctionEntries = config64->GuardCFFunctionCount;

    if (!NT_SUCCESS(PhMappedImageVaToVa(
        MappedImage,
        (ULONG_PTR)config64->GuardCFFunctionTable,
        &CfgConfig->GuardFunctionTable,
        NULL
        )))
    {
        CfgConfig->GuardFunctionTable = NULL;
    }

    if (CfgConfig->GuardFunctionTable && CfgConfig->NumberOfGuardFunctionEntries)
    {
        status = PhpMappedImageProbeCfgTable(
            MappedImage,
            CfgConfig->GuardFunctionTable,
            CfgConfig->EntrySize,
            CfgConfig->NumberOfGuardFunctionEntries
            );

        if (!NT_SUCCESS(status))
            return status;
    }

    CfgConfig->NumberOfGuardAddressIatEntries = 0;
    CfgConfig->GuardAddressIatTable = 0;

    if (RTL_CONTAINS_FIELD(config64, config64->Size, GuardAddressTakenIatEntryTable))
    {
        CfgConfig->NumberOfGuardAddressIatEntries = config64->GuardAddressTakenIatEntryCount;

        PhMappedImageVaToVa(
            MappedImage,
            (ULONG_PTR)config64->GuardAddressTakenIatEntryTable,
            &CfgConfig->GuardAddressIatTable,
            NULL
            );

        if (CfgConfig->GuardAddressIatTable && CfgConfig->NumberOfGuardAddressIatEntries)
        {
            status = PhpMappedImageProbeCfgTable(
                MappedImage,
                CfgConfig->GuardAddressIatTable,
                CfgConfig->EntrySize,
                CfgConfig->NumberOfGuardAddressIatEntries
                );

            if (!NT_SUCCESS(status))
                return status;
        }
    }

    CfgConfig->NumberOfGuardLongJumpEntries = 0;
    CfgConfig->GuardLongJumpTable = 0;

    if (RTL_CONTAINS_FIELD(config64, config64->Size, GuardLongJumpTargetTable))
    {
        CfgConfig->NumberOfGuardLongJumpEntries = config64->GuardLongJumpTargetCount;

        PhMappedImageVaToVa(
            MappedImage,
            (ULONG_PTR)config64->GuardLongJumpTargetTable,
            &CfgConfig->GuardLongJumpTable,
            NULL
            );

        if (CfgConfig->GuardLongJumpTable && CfgConfig->NumberOfGuardLongJumpEntries)
        {
            status = PhpMappedImageProbeCfgTable(
                MappedImage,
                CfgConfig->GuardLongJumpTable,
                CfgConfig->EntrySize,
                CfgConfig->NumberOfGuardLongJumpEntries
                );

            if (!NT_SUCCESS(status))
                return status;
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image cfg32.
 *
 * \param CfgConfig The CfgConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageCfg32(
    _Out_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

    if (!NT_SUCCESS(status = PhGetMappedImageLoadConfig32(MappedImage, &config32)))
        return status;

    // Not every load configuration defines CFG characteristics
    if (!RTL_CONTAINS_FIELD(config32, config32->Size, GuardFlags))
        return STATUS_INVALID_VIEW_SIZE;

    CfgConfig->MappedImage = MappedImage;
    CfgConfig->EntrySize = RTL_FIELD_SIZE(IMAGE_CFG_ENTRY, Rva) +
        (ULONG)((config32->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_MASK) >> IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_SHIFT);
    CfgConfig->CfgInstrumented = !!(config32->GuardFlags & IMAGE_GUARD_CF_INSTRUMENTED);
    CfgConfig->WriteIntegrityChecks = !!(config32->GuardFlags & IMAGE_GUARD_CFW_INSTRUMENTED);
    CfgConfig->CfgFunctionTablePresent = !!(config32->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_PRESENT);
    CfgConfig->SecurityCookieUnused = !!(config32->GuardFlags & IMAGE_GUARD_SECURITY_COOKIE_UNUSED);
    CfgConfig->ProtectDelayLoadedIat = !!(config32->GuardFlags & IMAGE_GUARD_PROTECT_DELAYLOAD_IAT);
    CfgConfig->DelayLoadInDidatSection = !!(config32->GuardFlags & IMAGE_GUARD_DELAYLOAD_IAT_IN_ITS_OWN_SECTION);
    CfgConfig->EnableExportSuppression = !!(config32->GuardFlags & IMAGE_GUARD_CF_ENABLE_EXPORT_SUPPRESSION);
    CfgConfig->HasExportSuppressionInfos = !!(config32->GuardFlags & IMAGE_GUARD_CF_EXPORT_SUPPRESSION_INFO_PRESENT);
    CfgConfig->CfgLongJumpTablePresent = !!(config32->GuardFlags & IMAGE_GUARD_CF_LONGJUMP_TABLE_PRESENT);

    CfgConfig->NumberOfGuardFunctionEntries = config32->GuardCFFunctionCount;

    if (!NT_SUCCESS(PhMappedImageVaToVa(
        MappedImage,
        config32->GuardCFFunctionTable,
        &CfgConfig->GuardFunctionTable,
        NULL
        )))
    {
        CfgConfig->GuardFunctionTable = NULL;
    }

    if (CfgConfig->GuardFunctionTable && CfgConfig->NumberOfGuardFunctionEntries)
    {
        status = PhpMappedImageProbeCfgTable(
            MappedImage,
            CfgConfig->GuardFunctionTable,
            CfgConfig->EntrySize,
            CfgConfig->NumberOfGuardFunctionEntries
            );

        if (!NT_SUCCESS(status))
            return status;
    }

    CfgConfig->NumberOfGuardAddressIatEntries = 0;
    CfgConfig->GuardAddressIatTable = 0;

    if (RTL_CONTAINS_FIELD(config32, config32->Size, GuardAddressTakenIatEntryTable))
    {
        CfgConfig->NumberOfGuardAddressIatEntries = config32->GuardAddressTakenIatEntryCount;

        PhMappedImageVaToVa(
            MappedImage,
            config32->GuardAddressTakenIatEntryTable,
            &CfgConfig->GuardAddressIatTable,
            NULL
            );

        if (CfgConfig->GuardAddressIatTable && CfgConfig->NumberOfGuardAddressIatEntries)
        {
            status = PhpMappedImageProbeCfgTable(
                MappedImage,
                CfgConfig->GuardAddressIatTable,
                CfgConfig->EntrySize,
                CfgConfig->NumberOfGuardAddressIatEntries
                );

            if (!NT_SUCCESS(status))
                return status;
        }
    }

    CfgConfig->NumberOfGuardLongJumpEntries = 0;
    CfgConfig->GuardLongJumpTable = 0;

    if (RTL_CONTAINS_FIELD(config32, config32->Size, GuardLongJumpTargetTable))
    {
        CfgConfig->NumberOfGuardLongJumpEntries = config32->GuardLongJumpTargetCount;

        PhMappedImageVaToVa(
            MappedImage,
            config32->GuardLongJumpTargetTable,
            &CfgConfig->GuardLongJumpTable,
            NULL
            );

        if (CfgConfig->GuardLongJumpTable && CfgConfig->NumberOfGuardLongJumpEntries)
        {
            status = PhpMappedImageProbeCfgTable(
                MappedImage,
                CfgConfig->GuardLongJumpTable,
                CfgConfig->EntrySize,
                CfgConfig->NumberOfGuardLongJumpEntries
                );

            if (!NT_SUCCESS(status))
                return status;
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image cfg.
 *
 * \param CfgConfig The CfgConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageCfg(
    _Out_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        return PhGetMappedImageCfg32(CfgConfig, MappedImage);
    }
    else
    {
        return PhGetMappedImageCfg64(CfgConfig, MappedImage);
    }
}

/**
 * Gets mapped image cfg entry.
 *
 * \param CfgConfig The CfgConfig parameter.
 * \param Index The Index parameter.
 * \param Type The Type parameter.
 * \param Entry The Entry parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageCfgEntry(
    _In_ PPH_MAPPED_IMAGE_CFG CfgConfig,
    _In_ ULONGLONG Index,
    _In_ CFG_ENTRY_TYPE Type,
    _Out_ PIMAGE_CFG_ENTRY Entry
    )
{
    PULONGLONG guardTable;
    ULONGLONG numberofGuardEntries;
    PIMAGE_CFG_ENTRY cfgMappedEntry;

    switch (Type)
    {
    case ControlFlowGuardFunction:
        {
            guardTable = CfgConfig->GuardFunctionTable;
            numberofGuardEntries = CfgConfig->NumberOfGuardFunctionEntries;
        }
        break;
    case ControlFlowGuardTakenIatEntry:
        {
            guardTable = CfgConfig->GuardAddressIatTable;
            numberofGuardEntries = CfgConfig->NumberOfGuardAddressIatEntries;
        }
        break;
    case ControlFlowGuardLongJump:
        {
            guardTable = CfgConfig->GuardLongJumpTable;
            numberofGuardEntries = CfgConfig->NumberOfGuardLongJumpEntries;
        }
        break;
    default:
        return STATUS_INVALID_PARAMETER_3;
    }

    if (!guardTable || Index >= numberofGuardEntries)
        return STATUS_PROCEDURE_NOT_FOUND;

    cfgMappedEntry = (PIMAGE_CFG_ENTRY)PTR_ADD_OFFSET(guardTable, Index * CfgConfig->EntrySize);

    Entry->Rva = cfgMappedEntry->Rva;

    // Optional header after the rva entry

    if (CfgConfig->EntrySize > RTL_FIELD_SIZE(IMAGE_CFG_ENTRY, Rva))
    {
        Entry->SuppressedCall = cfgMappedEntry->SuppressedCall;
        Entry->ExportSuppressed = cfgMappedEntry->ExportSuppressed;
        Entry->LangExcptHandler = cfgMappedEntry->LangExcptHandler;
        Entry->Xfg = cfgMappedEntry->Xfg;
        Entry->Reserved = cfgMappedEntry->Reserved;

        if (cfgMappedEntry->Xfg)
        {
            PVOID xfgHashAddress;

            Entry->XfgHash = 0;

            // XFG hashes are stored immediately before the function (dmex)
            // The rva comes from the file, so translate it rather than adding it to the view base;
            // for file mappings an rva is not a file offset.
            if (Entry->Rva >= sizeof(ULONG64) && NT_SUCCESS(PhMappedImageRvaToVa(
                CfgConfig->MappedImage,
                Entry->Rva - sizeof(ULONG64),
                &xfgHashAddress
                )))
            {
                __try
                {
                    PhMappedImageProbe(CfgConfig->MappedImage, xfgHashAddress, sizeof(ULONG64));
                    Entry->XfgHash = *(ULONG64 UNALIGNED*)xfgHashAddress;
                }
                __except (EXCEPTION_EXECUTE_HANDLER)
                {
                    NOTHING;
                }
            }
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Validates a resource directory header and its entry array against the mapped view.
 *
 * \param MappedImage The mapped image.
 * \param ResourceDirectory The root resource directory.
 * \param DirectorySize The size of the resource data directory (IMAGE_DIRECTORY_ENTRY_RESOURCE).
 * \param Directory The nested directory to validate.
 * \param EntryCount A variable that receives the number of directory entries.
 * \return NTSTATUS Successful or errant status.
 */
static NTSTATUS PhpProbeMappedImageResourceDirectory(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ ULONG DirectorySize,
    _In_ PIMAGE_RESOURCE_DIRECTORY Directory,
    _Out_ PULONG EntryCount
    )
{
    ULONG count;
    SIZE_T entriesSize;

    // The directory header must lie within the resource data directory region.

    if (
        (ULONG_PTR)Directory < (ULONG_PTR)ResourceDirectory ||
        (ULONG_PTR)PTR_ADD_OFFSET(Directory, sizeof(IMAGE_RESOURCE_DIRECTORY)) >
        (ULONG_PTR)PTR_ADD_OFFSET(ResourceDirectory, DirectorySize)
        )
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    __try
    {
        PhMappedImageProbe(MappedImage, Directory, sizeof(IMAGE_RESOURCE_DIRECTORY));

        count = Directory->NumberOfNamedEntries + Directory->NumberOfIdEntries;
        entriesSize = (SIZE_T)count * sizeof(IMAGE_RESOURCE_DIRECTORY_ENTRY);

        PhMappedImageProbe(
            MappedImage,
            PTR_ADD_OFFSET(Directory, sizeof(IMAGE_RESOURCE_DIRECTORY)),
            entriesSize
            );
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // The entry array must also stay within the resource data directory region.

    if (
        (ULONG_PTR)PTR_ADD_OFFSET(Directory, sizeof(IMAGE_RESOURCE_DIRECTORY) + entriesSize) >
        (ULONG_PTR)PTR_ADD_OFFSET(ResourceDirectory, DirectorySize)
        )
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    *EntryCount = count;

    return STATUS_SUCCESS;
}

/**
 * Validates the name string referenced by a resource directory entry.
 *
 * \param MappedImage The mapped image.
 * \param ResourceDirectory The root resource directory.
 * \param DirectorySize The size of the resource data directory (IMAGE_DIRECTORY_ENTRY_RESOURCE).
 * \param Entry The directory entry whose name string is validated.
 * \return NTSTATUS Successful or errant status.
 */
static NTSTATUS PhpProbeMappedImageResourceEntryString(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ ULONG DirectorySize,
    _In_ PIMAGE_RESOURCE_DIRECTORY_ENTRY Entry
    )
{
    PIMAGE_RESOURCE_DIR_STRING_U resourceString;

    if (!Entry->NameIsString)
        return STATUS_SUCCESS;

    if (
        Entry->NameOffset > DirectorySize ||
        DirectorySize - Entry->NameOffset < sizeof(IMAGE_RESOURCE_DIR_STRING_U)
        )
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    resourceString = PTR_ADD_OFFSET(ResourceDirectory, Entry->NameOffset);

    __try
    {
        PhMappedImageProbe(MappedImage, resourceString, sizeof(IMAGE_RESOURCE_DIR_STRING_U));
        PhMappedImageProbe(
            MappedImage,
            resourceString,
            FIELD_OFFSET(IMAGE_RESOURCE_DIR_STRING_U, NameString) +
            (SIZE_T)resourceString->Length * sizeof(WCHAR)
            );
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    return STATUS_SUCCESS;
}

/**
 * Validates the resource data entry referenced by a leaf directory entry.
 *
 * \param MappedImage The mapped image.
 * \param ResourceDirectory The root resource directory.
 * \param DirectorySize The size of the resource data directory (IMAGE_DIRECTORY_ENTRY_RESOURCE).
 * \param OffsetToData The offset (from the root directory) of the data entry.
 * \param DataEntry A variable that receives the validated data entry pointer.
 * \return NTSTATUS Successful or errant status.
 */
static NTSTATUS PhpProbeMappedImageResourceDataEntry(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ ULONG DirectorySize,
    _In_ ULONG OffsetToData,
    _Out_ PIMAGE_RESOURCE_DATA_ENTRY* DataEntry
    )
{
    PIMAGE_RESOURCE_DATA_ENTRY dataEntry;

    if (
        OffsetToData > DirectorySize ||
        DirectorySize - OffsetToData < sizeof(IMAGE_RESOURCE_DATA_ENTRY)
        )
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    dataEntry = PTR_ADD_OFFSET(ResourceDirectory, OffsetToData);

    __try
    {
        PhMappedImageProbe(MappedImage, dataEntry, sizeof(IMAGE_RESOURCE_DATA_ENTRY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    *DataEntry = dataEntry;

    return STATUS_SUCCESS;
}

/**
 * Resolves the bytes a resource data entry points at.
 *
 * \param MappedImage The mapped image.
 * \param DataEntry The resource data entry.
 * \param ResourceLength A variable which receives the length of the resource.
 * \param ResourceBuffer A variable which receives a pointer to the resource.
 * \return NTSTATUS Successful or errant status.
 * \remarks Both the offset and the size come from the image, so the span they describe is checked
 * against the view before either is handed back. Neither output is written unless both hold.
 */
static NTSTATUS PhpGetMappedImageResourceData(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DATA_ENTRY DataEntry,
    _Out_opt_ ULONG* ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    )
{
    NTSTATUS status;
    PVOID buffer;
    ULONG_PTR offset;
    ULONG_PTR end;

    status = PhMappedImageRvaToVa(MappedImage, DataEntry->OffsetToData, &buffer);

    if (!NT_SUCCESS(status))
        return status;

    offset = (ULONG_PTR)PTR_SUB_OFFSET(buffer, MappedImage->ViewBase);

    status = RtlULongPtrAdd(offset, DataEntry->Size, &end);

    if (!NT_SUCCESS(status))
        return status;

    if (end > MappedImage->ViewSize)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (ResourceLength)
        *ResourceLength = DataEntry->Size;
    if (ResourceBuffer)
        *ResourceBuffer = buffer;

    return STATUS_SUCCESS;
}

/**
 * Searches a resource directory for a given name or ID using binary search.
 *
 * \param MappedImage The MappedImage parameter.
 * \param ResourceDirectory The root resource directory.
 * \param DirectorySize The size of the resource data directory (IMAGE_DIRECTORY_ENTRY_RESOURCE).
 * \param SearchDirectory The directory to search in.
 * \param Name The Name parameter (ID or string).
 * \param Entry A pointer to a variable that receives the directory entry.
 * \return NTSTATUS Successful or errant status.
 */
static NTSTATUS PhpSearchMappedImageResourceDirectory(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ ULONG DirectorySize,
    _In_ PIMAGE_RESOURCE_DIRECTORY SearchDirectory,
    _In_ PCWSTR Name,
    _Out_ PIMAGE_RESOURCE_DIRECTORY_ENTRY* Entry
    )
{
    PIMAGE_RESOURCE_DIRECTORY_ENTRY entries;
    LONG low;
    LONG high;
    LONG i;

    entries = PTR_ADD_OFFSET(SearchDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    if (IS_INTRESOURCE(Name))
    {
        USHORT id = PtrToUshort(Name);

        low = SearchDirectory->NumberOfNamedEntries;
        high = (LONG)(SearchDirectory->NumberOfNamedEntries + SearchDirectory->NumberOfIdEntries) - 1;

        while (low <= high)
        {
            i = (low + high) / 2;

            if (id == entries[i].Id)
            {
                *Entry = &entries[i];
                return STATUS_SUCCESS;
            }
            else if (id < entries[i].Id)
            {
                high = i - 1;
            }
            else
            {
                low = i + 1;
            }
        }
    }
    else
    {
        PH_STRINGREF string1;
        PH_STRINGREF string2;

        PhInitializeStringRefLongHint(&string1, Name);

        low = 0;
        high = (LONG)SearchDirectory->NumberOfNamedEntries - 1;

        while (low <= high)
        {
            PIMAGE_RESOURCE_DIR_STRING_U resourceString;
            INT comparison;

            i = (low + high) / 2;

            if (!entries[i].NameIsString)
            {
                // This should not happen in a valid PE file for the named entries section.
                high = i - 1;
                continue;
            }

            if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
                MappedImage,
                ResourceDirectory,
                DirectorySize,
                &entries[i]
                )))
            {
                // The name string points outside the resource directory; skip this entry.
                high = i - 1;
                continue;
            }

            resourceString = PTR_ADD_OFFSET(ResourceDirectory, entries[i].NameOffset);
            string2.Buffer = resourceString->NameString;
            string2.Length = resourceString->Length * sizeof(WCHAR);

            comparison = PhCompareStringRef(&string1, &string2, TRUE);

            if (comparison == 0)
            {
                *Entry = &entries[i];
                return STATUS_SUCCESS;
            }
            else if (comparison < 0)
            {
                high = i - 1;
            }
            else
            {
                low = i + 1;
            }
        }
    }

    return STATUS_RESOURCE_NAME_NOT_FOUND;
}

/**
 * Gets mapped image resources.
 *
 * \param Resources The Resources parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageResources(
    _Out_ PPH_MAPPED_IMAGE_RESOURCES Resources,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_RESOURCE_DIRECTORY resourceDirectory;
    PIMAGE_RESOURCE_DIRECTORY nameDirectory;
    PIMAGE_RESOURCE_DIRECTORY languageDirectory;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceType;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceName;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceLanguage;
    ULONG resourceCount = 0;
    ULONG resourceTypeCount;
    ULONG resourceNameCount;
    ULONG resourceLanguageCount;
    PH_ARRAY resourceArray;

    // Get a pointer to the resource directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_RESOURCE,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &resourceDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // NOTE: We can't use LdrEnumResources here because we're using an image mapped with SEC_COMMIT.

    // Validate the root directory and its entry array against the mapped view.

    status = PhpProbeMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        resourceDirectory,
        &resourceTypeCount
        );

    if (!NT_SUCCESS(status))
        return status;

    // Do a scan to determine how many resources there are.

    resourceType = PTR_ADD_OFFSET(resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    for (ULONG i = 0; i < resourceTypeCount; ++i, ++resourceType)
    {
        if (!resourceType->DataIsDirectory)
            continue; // return STATUS_RESOURCE_TYPE_NOT_FOUND;

        nameDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceType->OffsetToDirectory);

        if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            nameDirectory,
            &resourceNameCount
            )))
        {
            continue;
        }

        resourceName = PTR_ADD_OFFSET(nameDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

        for (ULONG j = 0; j < resourceNameCount; ++j, ++resourceName)
        {
            if (!resourceName->DataIsDirectory)
                continue; // return STATUS_RESOURCE_NAME_NOT_FOUND;

            languageDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceName->OffsetToDirectory);

            if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
                MappedImage,
                resourceDirectory,
                dataDirectory->Size,
                languageDirectory,
                &resourceLanguageCount
                )))
            {
                continue;
            }

            resourceLanguage = PTR_ADD_OFFSET(languageDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

            for (ULONG k = 0; k < resourceLanguageCount; ++k, ++resourceLanguage)
            {
                if (resourceLanguage->DataIsDirectory)
                    continue; // return STATUS_RESOURCE_DATA_NOT_FOUND;

                resourceCount++;
            }
        }
    }

    if (resourceCount == 0)
        return STATUS_INVALID_IMAGE_FORMAT;

    // Allocate the number of resources.

    PhInitializeArray(&resourceArray, sizeof(PH_IMAGE_RESOURCE_ENTRY), resourceCount);

    // Enumerate the resources adding them into our buffer.

    resourceType = PTR_ADD_OFFSET(resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    for (ULONG i = 0; i < resourceTypeCount; ++i, ++resourceType)
    {
        if (!resourceType->DataIsDirectory)
            continue;

        nameDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceType->OffsetToDirectory);

        if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            nameDirectory,
            &resourceNameCount
            )))
        {
            continue;
        }

        // Validate the type name string before NAME_FROM_RESOURCE_ENTRY dereferences it.

        if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            resourceType
            )))
        {
            continue;
        }

        resourceName = PTR_ADD_OFFSET(nameDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

        for (ULONG j = 0; j < resourceNameCount; ++j, ++resourceName)
        {
            if (!resourceName->DataIsDirectory)
                continue;

            languageDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceName->OffsetToDirectory);

            if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
                MappedImage,
                resourceDirectory,
                dataDirectory->Size,
                languageDirectory,
                &resourceLanguageCount
                )))
            {
                continue;
            }

            if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
                MappedImage,
                resourceDirectory,
                dataDirectory->Size,
                resourceName
                )))
            {
                continue;
            }

            resourceLanguage = PTR_ADD_OFFSET(languageDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

            for (ULONG k = 0; k < resourceLanguageCount; ++k, ++resourceLanguage)
            {
                PIMAGE_RESOURCE_DATA_ENTRY resourceData;

                if (resourceLanguage->DataIsDirectory)
                    continue;

                if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
                    MappedImage,
                    resourceDirectory,
                    dataDirectory->Size,
                    resourceLanguage
                    )))
                {
                    continue;
                }

                if (!NT_SUCCESS(PhpProbeMappedImageResourceDataEntry(
                    MappedImage,
                    resourceDirectory,
                    dataDirectory->Size,
                    resourceLanguage->OffsetToData,
                    &resourceData
                    )))
                {
                    continue;
                }

                {
                    PH_IMAGE_RESOURCE_ENTRY entry;

                    entry.Type = NAME_FROM_RESOURCE_ENTRY(resourceDirectory, resourceType);
                    entry.Name = NAME_FROM_RESOURCE_ENTRY(resourceDirectory, resourceName);
                    entry.Language = NAME_FROM_RESOURCE_ENTRY(resourceDirectory, resourceLanguage);
                    entry.Offset = resourceData->OffsetToData;
                    entry.Size = resourceData->Size;
                    entry.CodePage = resourceData->CodePage;
                    //PhMappedImageRvaToVa(MappedImage, resourceData->OffsetToData, &entry.Data);

                    PhAddItemArray(&resourceArray, &entry);
                }
            }
        }
    }

    Resources->MappedImage = MappedImage;
    Resources->DataDirectory = dataDirectory;
    Resources->ResourceDirectory = resourceDirectory;
    Resources->NumberOfEntries = PhFinalArrayCount(&resourceArray);
    Resources->ResourceEntries = PhFinalArrayItems(&resourceArray);

    return status;
}

/**
 * Gets mapped image resource.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Name The Name parameter.
 * \param Type The Type parameter.
 * \param Language The Language parameter.
 * \param ResourceLength The ResourceLength parameter.
 * \param ResourceBuffer The ResourceBuffer parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageResource(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_opt_ USHORT Language,
    _Out_opt_ PULONG ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_RESOURCE_DIRECTORY resourceDirectory;
    PIMAGE_RESOURCE_DIRECTORY nameDirectory;
    PIMAGE_RESOURCE_DIRECTORY languageDirectory;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceType;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceName;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceLanguage;
    ULONG resourceTypeCount;
    ULONG resourceNameCount;
    ULONG resourceLanguageCount;

    // Get a pointer to the resource directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_RESOURCE,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &resourceDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    status = PhpProbeMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        resourceDirectory,
        &resourceTypeCount
        );

    if (!NT_SUCCESS(status))
        return status;

    resourceType = PTR_ADD_OFFSET(resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    for (ULONG i = 0; i < resourceTypeCount; ++i, ++resourceType)
    {
        if (!resourceType->DataIsDirectory)
            continue;

        nameDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceType->OffsetToDirectory);

        if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            nameDirectory,
            &resourceNameCount
            )))
        {
            continue;
        }

        resourceName = PTR_ADD_OFFSET(nameDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

        for (ULONG j = 0; j < resourceNameCount; ++j, ++resourceName)
        {
            if (!resourceName->DataIsDirectory)
                continue;

            languageDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceName->OffsetToDirectory);

            if (!NT_SUCCESS(PhpProbeMappedImageResourceDirectory(
                MappedImage,
                resourceDirectory,
                dataDirectory->Size,
                languageDirectory,
                &resourceLanguageCount
                )))
            {
                continue;
            }

            resourceLanguage = PTR_ADD_OFFSET(languageDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

            for (ULONG k = 0; k < resourceLanguageCount; ++k, ++resourceLanguage)
            {
                PIMAGE_RESOURCE_DATA_ENTRY resourceData;

                if (resourceLanguage->DataIsDirectory)
                    continue;

                if (IS_INTRESOURCE(Type))
                {
                    if (resourceType->NameIsString)
                        continue;
                    if (resourceType->Id != PtrToUshort(Type))
                        continue;
                }
                else
                {
                    PIMAGE_RESOURCE_DIR_STRING_U resourceString;
                    PH_STRINGREF string1;
                    PH_STRINGREF string2;

                    if (!resourceType->NameIsString)
                        continue;

                    if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
                        MappedImage,
                        resourceDirectory,
                        dataDirectory->Size,
                        resourceType
                        )))
                    {
                        continue;
                    }

                    resourceString = PTR_ADD_OFFSET(resourceDirectory, resourceType->NameOffset);
                    string1.Buffer = resourceString->NameString;
                    string1.Length = resourceString->Length * sizeof(WCHAR);
                    PhInitializeStringRefLongHint(&string2, Type);

                    if (!PhEqualStringRef(&string1, &string2, TRUE))
                        continue;
                }

                if (IS_INTRESOURCE(Name))
                {
                    if (resourceName->NameIsString)
                        continue;
                    if (resourceName->Id != PtrToUshort(Name))
                        continue;
                }
                else
                {
                    PIMAGE_RESOURCE_DIR_STRING_U resourceString;
                    PH_STRINGREF string1;
                    PH_STRINGREF string2;

                    if (!resourceName->NameIsString)
                        continue;

                    if (!NT_SUCCESS(PhpProbeMappedImageResourceEntryString(
                        MappedImage,
                        resourceDirectory,
                        dataDirectory->Size,
                        resourceName
                        )))
                    {
                        continue;
                    }

                    resourceString = PTR_ADD_OFFSET(resourceDirectory, resourceName->NameOffset);
                    string1.Buffer = resourceString->NameString;
                    string1.Length = resourceString->Length * sizeof(WCHAR);
                    PhInitializeStringRefLongHint(&string2, Name);

                    if (!PhEqualStringRef(&string1, &string2, TRUE))
                        continue;
                }

                if (Language)
                {
                    if (resourceLanguage->NameIsString)
                        continue;
                    if (resourceLanguage->Id != Language)
                        continue;
                }

                if (!NT_SUCCESS(PhpProbeMappedImageResourceDataEntry(
                    MappedImage,
                    resourceDirectory,
                    dataDirectory->Size,
                    resourceLanguage->OffsetToData,
                    &resourceData
                    )))
                {
                    continue;
                }

                return PhpGetMappedImageResourceData(
                    MappedImage,
                    resourceData,
                    ResourceLength,
                    ResourceBuffer
                    );
            }
        }
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Gets mapped image resource using binary search.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Name The Name parameter.
 * \param Type The Type parameter.
 * \param Language The Language parameter.
 * \param ResourceLength The ResourceLength parameter.
 * \param ResourceBuffer The ResourceBuffer parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageResourceBinarySearch(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_opt_ USHORT Language,
    _Out_opt_ PULONG ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_RESOURCE_DIRECTORY resourceDirectory;
    PIMAGE_RESOURCE_DIRECTORY nameDirectory;
    PIMAGE_RESOURCE_DIRECTORY languageDirectory;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceType;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceName;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceLanguage;
    ULONG resourceTypeCount;
    ULONG resourceNameCount;
    ULONG resourceLanguageCount;

    // Get a pointer to the resource directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_RESOURCE,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &resourceDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, resourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // Level 1: Type
    status = PhpProbeMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        resourceDirectory,
        &resourceTypeCount
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhpSearchMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        resourceDirectory,
        Type,
        &resourceType
        );

    if (!NT_SUCCESS(status))
        return status;

    if (!resourceType->DataIsDirectory)
        return STATUS_RESOURCE_TYPE_NOT_FOUND;

    // Level 2: Name
    nameDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceType->OffsetToDirectory);

    status = PhpProbeMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        nameDirectory,
        &resourceNameCount
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhpSearchMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        nameDirectory,
        Name,
        &resourceName
        );

    if (!NT_SUCCESS(status))
        return status;

    if (!resourceName->DataIsDirectory)
        return STATUS_RESOURCE_NAME_NOT_FOUND;

    // Level 3: Language
    languageDirectory = PTR_ADD_OFFSET(resourceDirectory, resourceName->OffsetToDirectory);

    status = PhpProbeMappedImageResourceDirectory(
        MappedImage,
        resourceDirectory,
        dataDirectory->Size,
        languageDirectory,
        &resourceLanguageCount
        );

    if (!NT_SUCCESS(status))
        return status;

    if (Language)
    {
        status = PhpSearchMappedImageResourceDirectory(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            languageDirectory,
            UlongToPtr(Language),
            &resourceLanguage
            );

        if (!NT_SUCCESS(status))
            return status;
    }
    else
    {
        // Use the first available language if none specified.
        PIMAGE_RESOURCE_DIRECTORY_ENTRY entries;
        entries = PTR_ADD_OFFSET(languageDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

        if (resourceLanguageCount == 0)
            return STATUS_RESOURCE_LANG_NOT_FOUND;

        resourceLanguage = &entries[0];
    }

    if (resourceLanguage->DataIsDirectory)
        return STATUS_RESOURCE_DATA_NOT_FOUND;

    {
        PIMAGE_RESOURCE_DATA_ENTRY resourceData;

        status = PhpProbeMappedImageResourceDataEntry(
            MappedImage,
            resourceDirectory,
            dataDirectory->Size,
            resourceLanguage->OffsetToData,
            &resourceData
            );

        if (!NT_SUCCESS(status))
            return status;

        status = PhpGetMappedImageResourceData(
            MappedImage,
            resourceData,
            ResourceLength,
            ResourceBuffer
            );
    }

    return status;
}

/**
 * Gets mapped image resource index.
 *
 * \param MappedImage The MappedImage parameter.
 * \param ResourceDirectory The ResourceDirectory parameter.
 * \param ResourceIndex The ResourceIndex parameter.
 * \param ResourceType The ResourceType parameter.
 * \param ResourceLength The ResourceLength parameter.
 * \param ResourceBuffer The ResourceBuffer parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageResourceIndex(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ LONG ResourceIndex,
    _In_ PCWSTR ResourceType,
    _Out_opt_ ULONG* ResourceLength,
    _Out_opt_ PVOID* ResourceBuffer
    )
{
    ULONG resourceIndex;
    ULONG resourceCount;
    PIMAGE_RESOURCE_DIRECTORY nameDirectory;
    PIMAGE_RESOURCE_DIRECTORY languageDirectory;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceType;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceName;
    PIMAGE_RESOURCE_DIRECTORY_ENTRY resourceLanguage;
    PIMAGE_RESOURCE_DATA_ENTRY resourceData;

    // Find the type
    resourceCount = ResourceDirectory->NumberOfIdEntries + ResourceDirectory->NumberOfNamedEntries;
    resourceType = PTR_ADD_OFFSET(ResourceDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    for (resourceIndex = 0; resourceIndex < resourceCount; resourceIndex++)
    {
        if (resourceType[resourceIndex].NameIsString)
            continue;
        if (resourceType[resourceIndex].Name == PtrToUlong(ResourceType))
            break;
    }

    if (resourceIndex == resourceCount)
        return STATUS_RESOURCE_TYPE_NOT_FOUND;
    if (!resourceType[resourceIndex].DataIsDirectory)
        return STATUS_RESOURCE_TYPE_NOT_FOUND;

    // Find the name
    nameDirectory = PTR_ADD_OFFSET(ResourceDirectory, resourceType[resourceIndex].OffsetToDirectory);
    resourceCount = nameDirectory->NumberOfIdEntries + nameDirectory->NumberOfNamedEntries;
    resourceName = PTR_ADD_OFFSET(nameDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));

    if (ResourceIndex < 0) // RT_ICON and DEVPKEY_DeviceClass_IconPath
    {
        for (resourceIndex = 0; resourceIndex < resourceCount; resourceIndex++)
        {
            if (resourceName[resourceIndex].NameIsString)
                continue;
            if (resourceName[resourceIndex].Name == (ULONG)-ResourceIndex)
                break;
        }
    }
    else // RT_GROUP_ICON
    {
        resourceIndex = ResourceIndex;
    }

    if (resourceIndex >= resourceCount)
        return STATUS_RESOURCE_NAME_NOT_FOUND;
    if (!resourceName[resourceIndex].DataIsDirectory)
        return STATUS_RESOURCE_NAME_NOT_FOUND;

    // Find the language
    languageDirectory = PTR_ADD_OFFSET(ResourceDirectory, resourceName[resourceIndex].OffsetToDirectory);
    //resourceCount = languageDirectory->NumberOfIdEntries + languageDirectory->NumberOfNamedEntries;
    resourceLanguage = PTR_ADD_OFFSET(languageDirectory, sizeof(IMAGE_RESOURCE_DIRECTORY));
    resourceIndex = 0; // use the first entry

    if (resourceLanguage[resourceIndex].DataIsDirectory)
        return STATUS_RESOURCE_LANG_NOT_FOUND;

    resourceData = PTR_ADD_OFFSET(ResourceDirectory, resourceLanguage[resourceIndex].OffsetToData);

    if (!resourceData)
        return STATUS_RESOURCE_DATA_NOT_FOUND;

    if (!NT_SUCCESS(PhpGetMappedImageResourceData(MappedImage, resourceData, ResourceLength, ResourceBuffer)))
        return STATUS_RESOURCE_DATA_NOT_FOUND;

    // if (LDR_IS_IMAGEMAPPING(ImageBaseAddress))
    // PhLoaderEntryImageRvaToVa(ImageBaseAddress, resourceData->OffsetToData, resourceBuffer);
    // PhLoadResource(ImageBaseAddress, MAKEINTRESOURCE(ResourceIndex), ResourceType, &resourceLength, &resourceBuffer);

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image tls callback directory32.
 *
 * \param TlsCallbacks The TlsCallbacks parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageTlsCallbackDirectory32(
    _Out_ PPH_MAPPED_IMAGE_TLS_CALLBACKS TlsCallbacks,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_TLS_DIRECTORY32 tlsDirectory;
    ULONG tlsCallbacksOffset;

    // Get a pointer to the TLS directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_TLS,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &tlsDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, tlsDirectory, sizeof(IMAGE_TLS_DIRECTORY32));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    TlsCallbacks->DataDirectory = dataDirectory;
    TlsCallbacks->TlsDirectory32 = tlsDirectory;

    if (tlsDirectory->StartAddressOfRawData > MappedImage->NtHeaders32->OptionalHeader.ImageBase)
        tlsCallbacksOffset = MappedImage->NtHeaders32->OptionalHeader.ImageBase;
    else
        tlsCallbacksOffset = 0;

    //PhMappedImageRvaToVa(MappedImage, PtrToUlong(PTR_SUB_OFFSET(tlsDirectory->AddressOfIndex, tlsCallbacksOffset)), &TlsCallbacks->CallbackIndexes);
    if (NT_SUCCESS(PhMappedImageRvaToVa(MappedImage, (tlsDirectory->AddressOfCallBacks - tlsCallbacksOffset), &TlsCallbacks->CallbackAddress)))
        return STATUS_SUCCESS;

    return STATUS_INVALID_PARAMETER;
}

/**
 * Gets mapped image tls callback directory64.
 *
 * \param TlsCallbacks The TlsCallbacks parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageTlsCallbackDirectory64(
    _Out_ PPH_MAPPED_IMAGE_TLS_CALLBACKS TlsCallbacks,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_TLS_DIRECTORY64 tlsDirectory;
    ULONG_PTR tlsCallbacksOffset;

    // Get a pointer to the TLS directory.

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_TLS,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &tlsDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, tlsDirectory, sizeof(IMAGE_TLS_DIRECTORY64));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    TlsCallbacks->DataDirectory = dataDirectory;
    TlsCallbacks->TlsDirectory64 = tlsDirectory;

    if (tlsDirectory->StartAddressOfRawData > MappedImage->NtHeaders->OptionalHeader.ImageBase)
        tlsCallbacksOffset = MappedImage->NtHeaders->OptionalHeader.ImageBase;
    else
        tlsCallbacksOffset = 0;

    //PhMappedImageRvaToVa(MappedImage, PtrToUlong(PTR_SUB_OFFSET(tlsDirectory->AddressOfIndex, tlsCallbacksOffset)), &TlsCallbacks->CallbackIndexes);
    if (NT_SUCCESS(PhMappedImageRvaToVa(MappedImage, PtrToUlong(PTR_SUB_OFFSET(tlsDirectory->AddressOfCallBacks, tlsCallbacksOffset)), &TlsCallbacks->CallbackAddress)))
        return STATUS_SUCCESS;

    return STATUS_INVALID_PARAMETER;
}

/**
 * Gets mapped image tls callbacks.
 *
 * \param TlsCallbacks The TlsCallbacks parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageTlsCallbacks(
    _Out_ PPH_MAPPED_IMAGE_TLS_CALLBACKS TlsCallbacks,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    ULONG count = 0;
    PH_ARRAY entryArray;

    // Get a pointer to the TLS directory.

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        status = PhGetMappedImageTlsCallbackDirectory32(TlsCallbacks, MappedImage);
    else
        status = PhGetMappedImageTlsCallbackDirectory64(TlsCallbacks, MappedImage);

    if (!NT_SUCCESS(status))
        return status;

    // Do a scan to determine how many callbacks there are. The callback array is scanned until a
    // zero terminator, but a malformed image can place the array near the end of the mapping without
    // a terminator; bound the scan by the mapped view to avoid an out-of-bounds read (and guard with
    // SEH as defense-in-depth, matching the other parsers in this file).

    if (TlsCallbacks->CallbackAddress)
    {
        ULONG_PTR viewEnd = (ULONG_PTR)MappedImage->ViewBase + MappedImage->ViewSize;
        ULONG_PTR callbackAddress = (ULONG_PTR)TlsCallbacks->CallbackAddress;

        __try
        {
            if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
            {
                PULONG array = (PULONG)(PULONG_PTR)TlsCallbacks->CallbackAddress;
                ULONG_PTR maxCount = callbackAddress < viewEnd ? (viewEnd - callbackAddress) / sizeof(ULONG) : 0;

                for (ULONG i = 0; i < maxCount && array[i]; i++)
                    count++;
            }
            else
            {
                PULONGLONG array = (PULONGLONG)(PULONG_PTR)TlsCallbacks->CallbackAddress;
                ULONG_PTR maxCount = callbackAddress < viewEnd ? (viewEnd - callbackAddress) / sizeof(ULONGLONG) : 0;

                for (ULONG i = 0; i < maxCount && array[i]; i++)
                    count++;
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }

    if (count == 0)
        return STATUS_INVALID_IMAGE_FORMAT;

    // Allocate the number of TLS callbacks.

    PhInitializeArray(&entryArray, sizeof(PH_IMAGE_TLS_CALLBACK_ENTRY), count);

    // Add the TLS callbacks into our buffer.

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PULONG array = (PULONG)(PULONG_PTR)TlsCallbacks->CallbackAddress;

        for (ULONG i = 0; i < count; i++)
        {
            PH_IMAGE_TLS_CALLBACK_ENTRY entry;

            entry.Address = array[i];
            entry.Index = 0; // CallbackIndexes

            PhAddItemArray(&entryArray, &entry);
        }
    }
    else
    {
        PULONGLONG array = (PULONGLONG)(PULONG_PTR)TlsCallbacks->CallbackAddress;

        for (ULONG i = 0; i < count; i++)
        {
            PH_IMAGE_TLS_CALLBACK_ENTRY entry;

            entry.Address = array[i];
            entry.Index = 0; // CallbackIndexes

            PhAddItemArray(&entryArray, &entry);
        }
    }

    TlsCallbacks->NumberOfEntries = count;
    TlsCallbacks->Entries = PhFinalArrayItems(&entryArray);

    return status;
}

/**
 * Gets mapped image prod id header.
 *
 * \param MappedImage The MappedImage parameter.
 * \param ProdIdHeader The ProdIdHeader parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageProdIdHeader(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_PRODID ProdIdHeader
    )
{
    PIMAGE_DOS_HEADER imageDosHeader = NULL;
    PIMAGE_NT_HEADERS imageNtHeader = NULL;
    PPRODITEM richHeaderStart = NULL; // PTR_ADD_OFFSET(imageDosHeader, 0x80)
    PPRODITEM richHeaderEnd = NULL; // PTR_SUB_OFFSET(imageNtHeader, 0x0);
    PPRODITEM richHeaderChecksum = NULL; // PTR_SUB_OFFSET(imageNtHeader, 0x10);
    ULONG ntHeadersOffset = ULONG_MAX;
    ULONG richHeaderKey = ULONG_MAX;
    ULONG richHeaderValue = ULONG_MAX;
    ULONG richStartSignature = ULONG_MAX;
    ULONG richEndSignature = ULONG_MAX;
    ULONG richHeaderStartOffset = ULONG_MAX;
    ULONG richHeaderEndOffset = ULONG_MAX;
    ULONG richHeaderLength = ULONG_MAX;
    PH_ARRAY richHeaderEntryArray;

    imageDosHeader = (PIMAGE_DOS_HEADER)MappedImage->ViewBase;

    if (imageDosHeader->e_magic != IMAGE_DOS_SIGNATURE)
        return STATUS_INVALID_IMAGE_NOT_MZ;

    ntHeadersOffset = (ULONG)imageDosHeader->e_lfanew;

    if (ntHeadersOffset == 0 || ntHeadersOffset >= RTL_IMAGE_MAX_DOS_HEADER)
        return STATUS_INVALID_IMAGE_FORMAT;

    imageNtHeader = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);

    if (imageNtHeader->Signature == IMAGE_NT_SIGNATURE)
    {
        PBYTE startHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);
        PBYTE endHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, sizeof(IMAGE_DOS_HEADER));

        for (PBYTE i = startHeaderAddress; i >= endHeaderAddress; i -= sizeof(ULONG))
        {
            __try
            {
                if (*(PULONG)i == ProdIdTagStart)
                {
                    richHeaderEndOffset = PtrToUlong(PTR_SUB_OFFSET(i, MappedImage->ViewBase));
                    break;
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
            }
        }
    }

    if (richHeaderEndOffset == ULONG_MAX)
        return STATUS_FAIL_CHECK;

    richHeaderChecksum = PTR_ADD_OFFSET(MappedImage->ViewBase, richHeaderEndOffset);

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderChecksum, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richHeaderKey = richHeaderChecksum->dwCount;
    richStartSignature = richHeaderChecksum->dwProdid;

    if (richHeaderKey && richStartSignature)
    {
        PBYTE startHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);
        PBYTE endHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, sizeof(IMAGE_DOS_HEADER));

        for (PBYTE i = startHeaderAddress; i >= endHeaderAddress; i -= sizeof(ULONG))
        {
            __try
            {
                if ((*(PULONG)i ^ richHeaderKey) == ProdIdTagEnd)
                {
                    richHeaderStartOffset = PtrToUlong(PTR_SUB_OFFSET(i, MappedImage->ViewBase));
                    break;
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
            }
        }
    }

    if (richHeaderStartOffset == ULONG_MAX)
        return STATUS_FAIL_CHECK;

    richHeaderValue = richHeaderStartOffset;
    richHeaderStart = PTR_ADD_OFFSET(MappedImage->ViewBase, richHeaderStartOffset);

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderStart, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richHeaderEnd = PTR_ADD_OFFSET(MappedImage->ViewBase, UInt32Add32To64(richHeaderEndOffset, sizeof(PRODITEM)));

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderEnd, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richHeaderLength = PtrToUlong(PTR_SUB_OFFSET(richHeaderEnd, richHeaderStart));
    richEndSignature = richHeaderStart->dwProdid ^ richHeaderKey;

    if (richStartSignature == ProdIdTagStart && richEndSignature == ProdIdTagEnd)
    {
        PPH_STRING hashRawContentString = NULL;
        PPH_STRING hashContentString = NULL;
        ULONG currentCount = 0;
        PBYTE currentAddress;
        PBYTE currentEnd;

        currentAddress = PTR_ADD_OFFSET(richHeaderStart, 0);
        currentEnd = PTR_SUB_OFFSET(richHeaderEnd, 0);

        __try
        {
            PH_HASH_CONTEXT hashContext;
            PPH_STRING hashString = NULL;

            if (NT_SUCCESS(PhInitializeHash(&hashContext, Md5HashAlgorithm)))
            {
                if (NT_SUCCESS(PhUpdateHash(&hashContext, richHeaderStart, richHeaderLength)))
                {
                    if (NT_SUCCESS(PhFinalHashString(&hashContext, &hashString)))
                    {
                        hashRawContentString = hashString;
                    }
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        if (PhIsNullOrEmptyString(hashRawContentString))
            return STATUS_FAIL_CHECK;

        // VT creates a different hash based on the decrypted header while other tools
        // (including this one) create the hash based on the raw header. So create a second hash
        // from the decrypted header so we can show and search both hashes (dmex)
        {
            PVOID richHeaderContentEnd;
            ULONG richHeaderContentLength;
            PULONG richHeaderContentBuffer;
            PULONG richHeaderContentBufferEnd;
            PH_HASH_CONTEXT hashContext;
            ULONG hashLength = PH_HASH_SHA256_LENGTH;
            UCHAR hash[PH_HASH_SHA256_LENGTH];

            // Recalculate the length needed for the hash since VT doesn't include the remaining entry.
            richHeaderContentEnd = PTR_ADD_OFFSET(MappedImage->ViewBase, richHeaderEndOffset);
            richHeaderContentLength = PtrToUlong(PTR_SUB_OFFSET(richHeaderContentEnd, richHeaderStart));

            // We already probed above so this isn't really needed but probe again just to be sure.
            __try
            {
                PhMappedImageProbe(MappedImage, richHeaderStart, richHeaderContentLength);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                PhDereferenceObject(hashRawContentString);
                return GetExceptionCode();
            }

            richHeaderContentBuffer = PhAllocateZeroSafe(richHeaderContentLength);

            if (!richHeaderContentBuffer)
            {
                PhDereferenceObject(hashRawContentString);
                return STATUS_NO_MEMORY;
            }

            {
                richHeaderContentBufferEnd = (PULONG)PTR_ADD_OFFSET(richHeaderContentBuffer, richHeaderContentLength);

                memcpy(richHeaderContentBuffer, richHeaderStart, richHeaderContentLength);

                for (PULONG p = richHeaderContentBuffer; p < richHeaderContentBufferEnd; p++)
                {
                    *p ^= richHeaderKey;
                }
            }

            if (NT_SUCCESS(PhInitializeHash(&hashContext, Md5HashAlgorithm)))
            {
                if (NT_SUCCESS(PhUpdateHash(&hashContext, richHeaderContentBuffer, richHeaderContentLength)))
                {
                    if (NT_SUCCESS(PhFinalHash(&hashContext, hash, hashLength, &hashLength)))
                    {
                        hashContentString = PhBufferToHexString(hash, hashLength);
                    }
                }
            }

            PhFree(richHeaderContentBuffer);
        }

        if (PhIsNullOrEmptyString(hashContentString))
        {
            PhDereferenceObject(hashRawContentString);
            return STATUS_FAIL_CHECK;
        }

        __try
        {
            PhMappedImageProbe(MappedImage, imageDosHeader, richHeaderStartOffset);
            PhMappedImageProbe(MappedImage, richHeaderStart, richHeaderLength);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        if (richHeaderLength % sizeof(PRODITEM) != 0)
            return STATUS_FAIL_CHECK;

        currentCount = richHeaderLength / sizeof(PRODITEM);

        // Compute the DOS header and DOS stub checksums.

        for (ULONG i = 0; i < richHeaderStartOffset; i++)
        {
            BYTE value;

            // Skip the e_lfanew field.

            if (i >= UFIELD_OFFSET(IMAGE_DOS_HEADER, e_lfanew) &&
                i <= UFIELD_OFFSET(IMAGE_DOS_HEADER, e_lfanew) + RTL_FIELD_SIZE(IMAGE_DOS_HEADER, e_lfanew) - sizeof(BYTE))
            {
                continue;
            }

            value = *(PBYTE)PTR_ADD_OFFSET(imageDosHeader, UInt32x32To64(i, sizeof(BYTE)));

            richHeaderValue += _rotl(value, i);
        }

        // Allocate the product entries.

        PhInitializeArray(&richHeaderEntryArray, sizeof(PH_MAPPED_IMAGE_PRODID_ENTRY), currentCount);

        // Compute checksums and products.

        for (ULONG i = 0; i < currentCount; i++)
        {
            PPRODITEM item;
            ULONG prodid;
            ULONG count;
            BOOLEAN markerEntry;

            item = PTR_ADD_OFFSET(currentAddress, UInt32x32To64(i, sizeof(PRODITEM)));

            prodid = item->dwProdid ^ richHeaderKey;
            count = item->dwCount ^ richHeaderKey;
            markerEntry = (prodid == ProdIdTagEnd || prodid == ProdIdTagStart);

            if (!markerEntry && count > 0 && count != richHeaderKey)
            {
                richHeaderValue += _rotl((ProdidFromDwProdid(prodid) << 16 | WBuildFromDwProdid(prodid)), count & 0x1F);
            }

            // Include optional checksum-like entries which may appear due to padding/format variants.
            if (!markerEntry && (prodid != 0 || count != 0))
            {
                PH_MAPPED_IMAGE_PRODID_ENTRY entry;

                entry.ProductId = ProdidFromDwProdid(prodid);
                entry.ProductBuild = WBuildFromDwProdid(prodid);
                entry.ProductCount = count;

                PhAddItemArray(&richHeaderEntryArray, &entry);
            }
        }

        assert(richHeaderKey == richHeaderValue);

        //PhPrintPointer(ProdIdHeader->Key, UlongToPtr(richHeaderKey));
        ProdIdHeader->Valid = richHeaderKey == richHeaderValue;
        ProdIdHeader->Key = PhFormatString(L"%lx", richHeaderKey);
        ProdIdHeader->RawHash = hashRawContentString;
        ProdIdHeader->Hash = hashContentString;
        ProdIdHeader->NumberOfEntries = PhFinalArrayCount(&richHeaderEntryArray);
        ProdIdHeader->ProdIdEntries = PhFinalArrayItems(&richHeaderEntryArray);

        //for (offset = currentAddress; offset < currentEnd; offset += sizeof(PRODITEM))
        //{
        //    PPRODITEM entry = (PPRODITEM)offset;
        //    ULONG prodid = ProdidFromDwProdid(entry->dwProdid ^ richHeaderKey);
        //    ULONG build = WBuildFromDwProdid(entry->dwProdid ^ richHeaderKey);
        //    ULONG count = entry->dwCount ^ richHeaderKey;
        //    dprintf("%x %x %x\n", prodid, build, count);
        //}

        return STATUS_SUCCESS;
    }

    return STATUS_FAIL_CHECK;
}

/**
 * Retrieves the extents (start and end offsets) of the Rich/ProdId header in a mapped PE image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param ProdIdHeaderStart A pointer that receives the start offset of the Rich header.
 * \param ProdIdHeaderEnd A pointer that receives the end offset of the Rich header.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function locates the Rich header (also known as ProdId header) which contains
 * metadata about the tools used to build the PE image. The Rich header is located between the
 * DOS stub and the PE header, starting with "DanS" (0x536E6144 XOR key) and ending with "Rich"
 * (0x68636952). The function validates the header by computing and verifying the checksum.
 */
NTSTATUS PhGetMappedImageProdIdExtents(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PULONG ProdIdHeaderStart,
    _Out_ PULONG ProdIdHeaderEnd
    )
{
    PIMAGE_DOS_HEADER imageDosHeader = NULL;
    PIMAGE_NT_HEADERS imageNtHeader = NULL;
    PPRODITEM richHeaderStart = NULL;
    PPRODITEM richHeaderEnd = NULL;
    PPRODITEM richHeaderChecksum = NULL;
    ULONG ntHeadersOffset = ULONG_MAX;
    ULONG richHeaderKey = ULONG_MAX;
    ULONG richStartSignature = ULONG_MAX;
    ULONG richEndSignature = ULONG_MAX;
    ULONG richHeaderStartOffset = ULONG_MAX;
    ULONG richHeaderEndOffset = ULONG_MAX;

    imageDosHeader = (PIMAGE_DOS_HEADER)MappedImage->ViewBase;

    if (imageDosHeader->e_magic != IMAGE_DOS_SIGNATURE)
        return STATUS_INVALID_IMAGE_NOT_MZ;

    ntHeadersOffset = (ULONG)imageDosHeader->e_lfanew;

    if (ntHeadersOffset == 0 || ntHeadersOffset >= RTL_IMAGE_MAX_DOS_HEADER)
        return STATUS_INVALID_IMAGE_FORMAT;

    imageNtHeader = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);

    if (imageNtHeader->Signature == IMAGE_NT_SIGNATURE)
    {
        PBYTE startHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);
        PBYTE endHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, sizeof(IMAGE_DOS_HEADER));

        for (PBYTE i = startHeaderAddress; i >= endHeaderAddress; i -= sizeof(ULONG))
        {
            __try
            {
                if (*(PULONG)i == ProdIdTagStart)
                {
                    richHeaderEndOffset = PtrToUlong(PTR_SUB_OFFSET(i, MappedImage->ViewBase));
                    break;
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
            }
        }
    }

    if (richHeaderEndOffset == ULONG_MAX)
        return STATUS_FAIL_CHECK;

    richHeaderChecksum = PTR_ADD_OFFSET(MappedImage->ViewBase, richHeaderEndOffset);

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderChecksum, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richHeaderKey = richHeaderChecksum->dwCount;
    richStartSignature = richHeaderChecksum->dwProdid;

    if (richHeaderKey && richStartSignature)
    {
        PBYTE startHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, ntHeadersOffset);
        PBYTE endHeaderAddress = PTR_ADD_OFFSET(MappedImage->ViewBase, sizeof(IMAGE_DOS_HEADER));

        for (PBYTE i = startHeaderAddress; i >= endHeaderAddress; i -= sizeof(ULONG))
        {
            __try
            {
                if ((*(PULONG)i ^ richHeaderKey) == ProdIdTagEnd)
                {
                    richHeaderStartOffset = PtrToUlong(PTR_SUB_OFFSET(i, MappedImage->ViewBase));
                    break;
                }
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
            }
        }
    }

    if (richHeaderStartOffset == ULONG_MAX)
        return STATUS_FAIL_CHECK;

    richHeaderStart = PTR_ADD_OFFSET(MappedImage->ViewBase, richHeaderStartOffset);

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderStart, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richHeaderEnd = PTR_ADD_OFFSET(MappedImage->ViewBase, UInt32Add32To64(richHeaderEndOffset, sizeof(PRODITEM)));

    __try
    {
        PhMappedImageProbe(MappedImage, richHeaderEnd, sizeof(PRODITEM));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    richEndSignature = richHeaderStart->dwProdid ^ richHeaderKey;

    if (richStartSignature == ProdIdTagStart && richEndSignature == ProdIdTagEnd)
    {
        ULONG richHeaderTotalLength;
        ULONG currentCount = 0;
        PBYTE currentAddress;
        PBYTE currentEnd;
        PBYTE offset;
        ULONG computedChecksum;
        ULONG i;

        currentAddress = PTR_ADD_OFFSET(richHeaderStart, 0);
        currentEnd = PTR_SUB_OFFSET(richHeaderEnd, 0);

        // Do a scan to determine how many entries there are.
        for (offset = currentAddress; offset < currentEnd; offset += sizeof(PRODITEM))
        {
            currentCount++;
        }

        // Generate and validate the Rich header checksum.
        // Checksum algorithm:
        // 1. Initialize the accumulator with the Rich header byte offset from image base.
        // 2. Add rotated byte values from the DOS header/stub up to Rich start, excluding IMAGE_DOS_HEADER.e_lfanew.
        // 3. For each decoded Rich entry, add:
        //     _rotl((ProdidFromDwProdid(prodid) << 16) | WBuildFromDwProdid(prodid), count & 0x1F)
        //    skipping entries where count is 0 or equals richHeaderKey (these are extra padding).
        // 4. The computed checksum must match richHeaderKey.

        computedChecksum = richHeaderStartOffset;

        __try
        {
            // Compute checksum from DOS header and stub
            for (i = 0; i < richHeaderStartOffset; i++)
            {
                BYTE value;

                // Skip the e_lfanew field (4 bytes at offset 0x3C)
                if (i >= UFIELD_OFFSET(IMAGE_DOS_HEADER, e_lfanew) &&
                    i < UFIELD_OFFSET(IMAGE_DOS_HEADER, e_lfanew) + sizeof(ULONG))
                {
                    continue;
                }

                value = *(PBYTE)PTR_ADD_OFFSET(imageDosHeader, i);
                computedChecksum += _rotl(value, i);
            }

            // Add contribution from each Rich entry
            for (i = 0; i < currentCount; i++)
            {
                PPRODITEM entry = PTR_ADD_OFFSET(currentAddress, UInt32x32To64(i, sizeof(PRODITEM)));
                ULONG prodid;
                ULONG count;

                PhMappedImageProbe(MappedImage, entry, sizeof(PRODITEM));

                prodid = entry->dwProdid ^ richHeaderKey;
                count = entry->dwCount ^ richHeaderKey;

                // Skip padding entries and the key itself
                if (count > 0 && count != richHeaderKey)
                {
                    // Combine product ID (high word) and build number (low word)
                    ULONG combined = (ProdidFromDwProdid(prodid) << 16) | WBuildFromDwProdid(prodid);

                    // Rotate left by count and add to checksum
                    computedChecksum += _rotl(combined, count & 0x1F);
                }
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        // Validate the computed checksum against the stored key
        if (computedChecksum != richHeaderKey)
        {
            // Checksum mismatch indicates corrupted or tampered Rich header
            return STATUS_INVALID_IMAGE_HASH;
        }

        // Calculate rich header total length including padding
        richHeaderTotalLength = (richHeaderKey >> 5) % 3;
        richHeaderTotalLength += currentCount - 3; // remove 3 fixed checksum entries.
        richHeaderTotalLength *= sizeof(PRODITEM);
        richHeaderTotalLength += sizeof(PRODITEM) * 4; // add 3 fixed checksums and 1 null entry (0x20).
        richHeaderTotalLength += richHeaderStartOffset;

        // Verify the calculated length matches the NT headers offset
        // If assertion fails, the image may contain hidden data or the Rich format has changed
        if (richHeaderTotalLength != ntHeadersOffset)
        {
            // This is not necessarily an error, but indicates non-standard padding
            // Some tools deliberately add extra data between Rich header and PE header
#ifdef DEBUG
            // In debug builds, assert to catch unexpected cases
            assert(richHeaderTotalLength == ntHeadersOffset);
#endif
            // Use the actual NT headers offset as the end boundary
            richHeaderTotalLength = ntHeadersOffset;
        }

        *ProdIdHeaderStart = richHeaderStartOffset;
        *ProdIdHeaderEnd = richHeaderTotalLength;
        return STATUS_SUCCESS;
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Gets mapped image debug.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Debug The Debug parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageDebug(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DEBUG Debug
    )
{
    NTSTATUS status;
    ULONG currentCount;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_DEBUG_DIRECTORY debugDirectory;
    PH_ARRAY debugEntryArray;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_DEBUG,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &debugDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, debugDirectory, sizeof(IMAGE_DEBUG_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    currentCount = dataDirectory->Size / sizeof(IMAGE_DEBUG_DIRECTORY);

    // Allocate the number of debug entries.

    PhInitializeArray(&debugEntryArray, sizeof(PH_IMAGE_DEBUG_ENTRY), currentCount);

    // Add the debug entries into our buffer.

    for (ULONG i = 0; i < currentCount; i++)
    {
        PIMAGE_DEBUG_DIRECTORY item = PTR_ADD_OFFSET(debugDirectory, UInt32x32To64(i, sizeof(IMAGE_DEBUG_DIRECTORY)));

        __try
        {
            PhMappedImageProbe(MappedImage, item, sizeof(IMAGE_DEBUG_DIRECTORY));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            break;
        }

        PH_IMAGE_DEBUG_ENTRY entry;

        entry.Characteristics = item->Characteristics;
        entry.TimeDateStamp = item->TimeDateStamp;
        entry.MajorVersion = item->MajorVersion;
        entry.MinorVersion = item->MinorVersion;
        entry.Type = item->Type;
        entry.SizeOfData = item->SizeOfData;
        entry.AddressOfRawData = item->AddressOfRawData;
        entry.PointerToRawData = item->PointerToRawData;

        PhAddItemArray(&debugEntryArray, &entry);
    }

    Debug->MappedImage = MappedImage;
    Debug->DataDirectory = dataDirectory;
    Debug->DebugDirectory = debugDirectory;
    Debug->NumberOfEntries = (ULONG)PhFinalArrayCount(&debugEntryArray);
    Debug->DebugEntries = PhFinalArrayItems(&debugEntryArray);

    return status;
}

/**
 * Gets mapped image debug entry by type.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Type The Type parameter.
 * \param DataLength The DataLength parameter.
 * \param DataBuffer The DataBuffer parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageDebugEntryByType(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG Type,
    _Out_opt_ ULONG* DataLength,
    _Out_opt_ PVOID* DataBuffer
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_DEBUG_DIRECTORY debugDirectory;
    PIMAGE_DEBUG_DIRECTORY debugEntry;
    ULONG currentCount;
    ULONG i;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_DEBUG,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &debugDirectory);

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, debugDirectory, sizeof(IMAGE_DEBUG_DIRECTORY));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    currentCount = dataDirectory->Size / sizeof(IMAGE_DEBUG_DIRECTORY);

    for (i = 0; i < currentCount; i++)
    {
        debugEntry = PTR_ADD_OFFSET(debugDirectory, UInt32x32To64(i, sizeof(IMAGE_DEBUG_DIRECTORY)));

        __try
        {
            PhMappedImageProbe(MappedImage, debugEntry, sizeof(IMAGE_DEBUG_DIRECTORY));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            break;
        }

        if (debugEntry->Type == Type)
        {
            if (DataLength)
                *DataLength = debugEntry->SizeOfData;
            if (DataBuffer)
                *DataBuffer = PTR_ADD_OFFSET(MappedImage->ViewBase, debugEntry->PointerToRawData);
            return STATUS_SUCCESS;
        }
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Gets mapped image eh cont32.
 *
 * \param EhContConfig The EhContConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageEhCont32(
    _Out_ PPH_MAPPED_IMAGE_EH_CONT EhContConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

    if (!NT_SUCCESS(status = PhGetMappedImageLoadConfig32(MappedImage, &config32)))
        return status;

    // Not every load configuration contains eh continuation
    if (!RTL_CONTAINS_FIELD(config32, config32->Size, GuardEHContinuationCount))
        return STATUS_INVALID_VIEW_SIZE;

    PhMappedImageVaToVa(MappedImage, config32->GuardEHContinuationTable, &EhContConfig->EhContTable, NULL);
    EhContConfig->NumberOfEhContEntries = config32->GuardEHContinuationCount;

    // taken from nt!RtlGuardRestoreContext
    EhContConfig->EntrySize = ((config32->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_MASK) >> IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_SHIFT) + sizeof(ULONG);

    if (EhContConfig->EhContTable && EhContConfig->NumberOfEhContEntries)
    {
        __try
        {
            PhMappedImageProbe(
                MappedImage,
                EhContConfig->EhContTable,
                (SIZE_T)(EhContConfig->NumberOfEhContEntries * EhContConfig->EntrySize)
                );
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image eh cont64.
 *
 * \param EhContConfig The EhContConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageEhCont64(
    _Out_ PPH_MAPPED_IMAGE_EH_CONT EhContConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    NTSTATUS status;
    PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

    if (!NT_SUCCESS(status = PhGetMappedImageLoadConfig64(MappedImage, &config64)))
        return status;

    // Not every load configuration contains eh continuation
    if (!RTL_CONTAINS_FIELD(config64, config64->Size, GuardEHContinuationCount))
        return STATUS_INVALID_VIEW_SIZE;

    // nt!RtlGuardRestoreContext
    EhContConfig->NumberOfEhContEntries = config64->GuardEHContinuationCount;
    EhContConfig->EntrySize = ((config64->GuardFlags & IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_MASK) >> IMAGE_GUARD_CF_FUNCTION_TABLE_SIZE_SHIFT) + sizeof(ULONG);

    if (EhContConfig->NumberOfEhContEntries && NT_SUCCESS(PhMappedImageVaToVa(
        MappedImage,
        (ULONG_PTR)config64->GuardEHContinuationTable,
        &EhContConfig->EhContTable,
        NULL
        )) && EhContConfig->EhContTable)
    {
        __try
        {
            PhMappedImageProbe(
                MappedImage,
                EhContConfig->EhContTable,
                (SIZE_T)(EhContConfig->NumberOfEhContEntries * EhContConfig->EntrySize)
                );
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image eh cont.
 *
 * \param EhContConfig The EhContConfig parameter.
 * \param MappedImage The MappedImage parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageEhCont(
    _Out_ PPH_MAPPED_IMAGE_EH_CONT EhContConfig,
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        return PhGetMappedImageEhCont32(EhContConfig, MappedImage);
    }
    else
    {
        return PhGetMappedImageEhCont64(EhContConfig, MappedImage);
    }
}

/**
 * Gets mapped image pogo entry by name.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Name The Name parameter.
 * \param DataLength The DataLength parameter.
 * \param DataBuffer The DataBuffer parameter.
 * \return BOOLEAN TRUE if successful; otherwise, FALSE.
 */
NTSTATUS PhGetMappedImagePogoEntryByName(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PCSTR Name,
    _Out_opt_ ULONG* DataLength,
    _Out_opt_ PVOID* DataBuffer
    )
{
    NTSTATUS status;
    ULONG debugEntryLength;
    PIMAGE_DEBUG_POGO_SIGNATURE debugEntry;
    PIMAGE_DEBUG_POGO_ENTRY debugPogoEntry;

    status = PhGetMappedImageDebugEntryByType(
        MappedImage,
        IMAGE_DEBUG_TYPE_POGO,
        &debugEntryLength,
        &debugEntry
        );

    if (!NT_SUCCESS(status))
        return status;

    __try
    {
        PhMappedImageProbe(MappedImage, debugEntry, sizeof(IMAGE_DEBUG_POGO_SIGNATURE));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_LTCG &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGI &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGO &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGU &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_SPGO
        )
    {
        // The signature can be zero but still contain valid entries.
        if (!(debugEntry->Signature == 0 && debugEntryLength > sizeof(IMAGE_DEBUG_POGO_SIGNATURE)))
            return STATUS_FAIL_CHECK;
    }

    debugPogoEntry = PTR_ADD_OFFSET(debugEntry, sizeof(IMAGE_DEBUG_POGO_SIGNATURE));

    while ((ULONG_PTR)debugPogoEntry < (ULONG_PTR)PTR_ADD_OFFSET(debugEntry, debugEntryLength))
    {
        __try
        {
            PhMappedImageProbe(MappedImage, debugPogoEntry, sizeof(IMAGE_DEBUG_POGO_ENTRY));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        if (!(debugPogoEntry->Rva && debugPogoEntry->Size))
            break;

        if (PhEqualBytesZ(debugPogoEntry->Name, Name, TRUE))
        {
            if (DataLength)
            {
                *DataLength = debugPogoEntry->Size;
            }

            if (DataBuffer)
            {
                *DataBuffer = PTR_ADD_OFFSET(MappedImage->ViewBase, debugPogoEntry->Rva);
            }

            return STATUS_SUCCESS;
        }

        debugPogoEntry = PTR_ADD_OFFSET(debugPogoEntry, ALIGN_UP(UFIELD_OFFSET(IMAGE_DEBUG_POGO_ENTRY, Name) + PhCountBytesZ(debugPogoEntry->Name) + sizeof(ANSI_NULL), ULONG));
    }

    return STATUS_NOT_FOUND;
}

/**
 * Gets mapped image pogo.
 *
 * \param MappedImage The MappedImage parameter.
 * \param PogoDebug The PogoDebug parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImagePogo(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DEBUG_POGO PogoDebug
    )
{
    ULONG debugEntryCount = 0;
    ULONG debugEntryLength = 0;
    PIMAGE_DEBUG_POGO_SIGNATURE debugEntry;
    PIMAGE_DEBUG_POGO_ENTRY debugPogoEntry;
    PH_ARRAY pogoArray;

    if (!NT_SUCCESS(PhGetMappedImageDebugEntryByType(
        MappedImage,
        IMAGE_DEBUG_TYPE_POGO,
        &debugEntryLength,
        &debugEntry
        )))
    {
        return STATUS_UNSUCCESSFUL;
    }

    __try
    {
        PhMappedImageProbe(MappedImage, debugEntry, sizeof(IMAGE_DEBUG_POGO_SIGNATURE));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_LTCG &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGI &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGO &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_PGU &&
        debugEntry->Signature != IMAGE_DEBUG_POGO_SIGNATURE_SPGO
        )
    {
        // The signature can be zero but still contain valid entries.
        if (!(debugEntry->Signature == 0 && debugEntryLength > sizeof(IMAGE_DEBUG_POGO_SIGNATURE)))
            return STATUS_UNSUCCESSFUL;
    }

    // Skip the signature.

    debugPogoEntry = PTR_ADD_OFFSET(debugEntry, sizeof(IMAGE_DEBUG_POGO_SIGNATURE));

    // Do a scan to determine how many entries there are.

    while ((ULONG_PTR)debugPogoEntry < (ULONG_PTR)PTR_ADD_OFFSET(debugEntry, debugEntryLength))
    {
        __try
        {
            PhMappedImageProbe(MappedImage, debugPogoEntry, sizeof(IMAGE_DEBUG_POGO_ENTRY));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        debugEntryCount++;

        debugPogoEntry = PTR_ADD_OFFSET(debugPogoEntry, ALIGN_UP(UFIELD_OFFSET(IMAGE_DEBUG_POGO_ENTRY, Name) + strlen(debugPogoEntry->Name) + sizeof(ANSI_NULL), ULONG));
    }

    // Allocate the number of pogo entries.

    PhInitializeArray(&pogoArray, sizeof(PH_IMAGE_DEBUG_POGO_ENTRY), debugEntryCount);

    // Add the debug entries into our buffer.

    debugPogoEntry = PTR_ADD_OFFSET(debugEntry, sizeof(IMAGE_DEBUG_POGO_SIGNATURE));

    while ((ULONG_PTR)debugPogoEntry < (ULONG_PTR)PTR_ADD_OFFSET(debugEntry, debugEntryLength))
    {
        if (!(debugPogoEntry->Rva && debugPogoEntry->Size))
            break;

        {
            PH_IMAGE_DEBUG_POGO_ENTRY entry;

            memset(entry.Name, ANSI_NULL, sizeof(entry.Name));
            entry.Rva = debugPogoEntry->Rva;
            entry.Size = debugPogoEntry->Size;
            if (!NT_SUCCESS(PhMappedImageRvaToVa(MappedImage, debugPogoEntry->Rva, &entry.Data)))
                entry.Data = NULL;

            PhCopyStringZFromUtf8(
                debugPogoEntry->Name,
                SIZE_MAX,
                entry.Name,
                RTL_NUMBER_OF(entry.Name),
                NULL
                );

            PhAddItemArray(&pogoArray, &entry);
        }

        debugPogoEntry = PTR_ADD_OFFSET(debugPogoEntry, ALIGN_UP(UFIELD_OFFSET(IMAGE_DEBUG_POGO_ENTRY, Name) + strlen(debugPogoEntry->Name) + sizeof(ANSI_NULL), ULONG));
    }

    PogoDebug->PogoDirectory = debugEntry;
    PogoDebug->NumberOfEntries = debugEntryCount;
    PogoDebug->PogoEntries = PhFinalArrayItems(&pogoArray);

    return STATUS_SUCCESS;
}

/**
 * Retrieves base relocation information from a mapped PE image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Relocations A pointer to a structure that receives the relocation information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_RELOC Relocations
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_BASE_RELOCATION relocationDirectory;
    PVOID relocationDirectoryEnd;
    PH_ARRAY relocationArray;
    ULONG relocationTotal = 0;
    ULONG relocationIndex = 0;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_BASERELOC,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &relocationDirectory);

    if (!NT_SUCCESS(status))
        return status;

    Relocations->MappedImage = MappedImage;
    Relocations->DataDirectory = dataDirectory;
    Relocations->FirstRelocationDirectory = relocationDirectory;

    //
    // Do a scan to determine how many entries there are. And validate the
    // blocks are within the mapping.
    //

    relocationDirectory = Relocations->FirstRelocationDirectory;
    relocationDirectoryEnd = PTR_ADD_OFFSET(relocationDirectory, dataDirectory->Size);

    while ((ULONG_PTR)relocationDirectory < (ULONG_PTR)relocationDirectoryEnd)
    {
        __try
        {
            PhMappedImageProbeUnaligned(MappedImage, relocationDirectory, sizeof(IMAGE_BASE_RELOCATION));
            PhMappedImageProbeUnaligned(MappedImage, relocationDirectory, relocationDirectory->SizeOfBlock);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        if (relocationDirectory->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
        {
            //
            // Prevent runaway.
            //
            return STATUS_INVALID_IMAGE_FORMAT;
        }

        relocationTotal += (relocationDirectory->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_RELOCATION_RECORD);
        relocationDirectory = PTR_ADD_OFFSET(relocationDirectory, relocationDirectory->SizeOfBlock);
    }

    // Allocate the number of relocation entries.

    PhInitializeArray(&relocationArray, sizeof(PH_IMAGE_RELOC_ENTRY), relocationTotal);

    // Add the relocation entries into our buffer.

    relocationDirectory = Relocations->FirstRelocationDirectory;

    while ((ULONG_PTR)relocationDirectory < (ULONG_PTR)relocationDirectoryEnd)
    {
        ULONG relocationCount;
        PIMAGE_RELOCATION_RECORD relocations;

        relocationCount = (relocationDirectory->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_RELOCATION_RECORD);
        relocations = PTR_ADD_OFFSET(relocationDirectory, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

        for (ULONG i = 0; i < relocationCount; i++)
        {
            PH_IMAGE_RELOC_ENTRY entry;

            entry.BlockIndex = relocationIndex;
            entry.Record.Type = relocations[i].Type;
            entry.Record.Offset = relocations[i].Offset;
            entry.BlockRva = relocationDirectory->VirtualAddress;

            if (entry.Record.Type == IMAGE_REL_BASED_ABSOLUTE)
            {
                entry.ImageBaseVa = NULL;
                entry.MappedImageVa = NULL;
            }
            else
            {
                if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
                    entry.ImageBaseVa = PTR_ADD_OFFSET(MappedImage->NtHeaders->OptionalHeader.ImageBase, UInt32Add32To64(entry.BlockRva, entry.Record.Offset));
                else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
                    entry.ImageBaseVa = PTR_ADD_OFFSET(UlongToPtr(MappedImage->NtHeaders32->OptionalHeader.ImageBase), UInt32Add32To64(entry.BlockRva, entry.Record.Offset));

                if (!NT_SUCCESS(PhMappedImageRvaToVa(MappedImage, UInt32Add32To64(entry.BlockRva, entry.Record.Offset), &entry.MappedImageVa)))
                    entry.MappedImageVa = NULL;
            }

            PhAddItemArray(&relocationArray, &entry);
        }

        relocationDirectory = PTR_ADD_OFFSET(relocationDirectory, relocationDirectory->SizeOfBlock);
        relocationIndex++;
    }

    Relocations->NumberOfEntries = (ULONG)PhFinalArrayCount(&relocationArray);
    Relocations->RelocationEntries = PhFinalArrayItems(&relocationArray);

    return status;
}

/**
 * Releases resources associated with mapped image relocations.
 *
 * \param Relocations A pointer to the relocation information structure.
 *
 * \remarks This function frees the relocation entries array allocated by
 * PhGetMappedImageRelocations().
 */
VOID PhFreeMappedImageRelocations(
    _In_opt_ PPH_MAPPED_IMAGE_RELOC Relocations
    )
{
    if (Relocations && Relocations->RelocationEntries)
    {
        PhFree(Relocations->RelocationEntries);
        Relocations->RelocationEntries = NULL;
        Relocations->NumberOfEntries = 0;
    }
}

/**
 * Enumerates base relocations in a mapped PE image using a callback function.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Callback A callback function invoked for each relocation entry.
 * \param Context An optional context pointer passed to the callback.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageEnumerateRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_MAPPED_IMAGE_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_BASE_RELOCATION relocationDirectory;
    PVOID relocationDirectoryEnd;

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_BASERELOC,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhMappedImageRvaToVa(
        MappedImage,
        dataDirectory->VirtualAddress,
        &relocationDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    relocationDirectoryEnd = PTR_ADD_OFFSET(relocationDirectory, dataDirectory->Size);

    __try
    {
        PhMappedImageProbeUnaligned(MappedImage, relocationDirectory, dataDirectory->Size);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    while ((ULONG_PTR)relocationDirectory < (ULONG_PTR)relocationDirectoryEnd)
    {
        ULONG relocationCount;
        PIMAGE_RELOCATION_RECORD relocations;

        __try
        {
            PhMappedImageProbeUnaligned(MappedImage, relocationDirectory, sizeof(IMAGE_BASE_RELOCATION));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        if (relocationDirectory->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
        {
            //
            // Prevent runaway.
            //
            return STATUS_INVALID_IMAGE_FORMAT;
        }

        relocationCount = (relocationDirectory->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_RELOCATION_RECORD);
        relocations = PTR_ADD_OFFSET(relocationDirectory, sizeof(IMAGE_BASE_RELOCATION));

        __try
        {
            PhMappedImageProbe(MappedImage, relocations, relocationCount * sizeof(IMAGE_RELOCATION_RECORD));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        status = Callback(
            MappedImage,
            dataDirectory,
            relocationDirectory,
            relocations,
            relocationCount,
            Context
            );

        if (status == STATUS_NO_MORE_ENTRIES)
            break;

        relocationDirectory = PTR_ADD_OFFSET(relocationDirectory, relocationDirectory->SizeOfBlock);
    }

    return status;
}

/**
 * Retrieves the dynamic relocation table from a mapped PE image.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Table An optional pointer that receives the dynamic relocation table.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageDynamicRelocationsTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_opt_ PIMAGE_DYNAMIC_RELOCATION_TABLE* Table
    )
{
    NTSTATUS status;
    PIMAGE_DYNAMIC_RELOCATION_TABLE table = NULL;
    PVOID reloc;

    if (Table)
        *Table = NULL;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;

        if (RTL_CONTAINS_FIELD(config32, config32->Size, DynamicValueRelocTable) && config32->DynamicValueRelocTable)
        {
            PhMappedImageRvaToVa(MappedImage, config32->DynamicValueRelocTable, &table);
        }
        else if (
            RTL_CONTAINS_FIELD(config32, config32->Size, DynamicValueRelocTableOffset) && config32->DynamicValueRelocTableOffset &&
            RTL_CONTAINS_FIELD(config32, config32->Size, DynamicValueRelocTableSection) && config32->DynamicValueRelocTableSection
            )
        {
            if (config32->DynamicValueRelocTableSection <= MappedImage->NumberOfSections)
            {
                const PIMAGE_SECTION_HEADER section = &MappedImage->Sections[config32->DynamicValueRelocTableSection - 1];
                const SIZE_T offset = UInt32Add32To64(section->PointerToRawData, config32->DynamicValueRelocTableOffset);

                if (offset < UInt32Add32To64(section->PointerToRawData, section->SizeOfRawData))
                {
                    table = PTR_ADD_OFFSET(MappedImage->ViewBase, offset);
                }
            }
        }
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;

        if (RTL_CONTAINS_FIELD(config64, config64->Size, DynamicValueRelocTable) && config64->DynamicValueRelocTable)
        {
            PhMappedImageRvaToVa(MappedImage, (ULONG)config64->DynamicValueRelocTable, &table);
        }
        else if (
            RTL_CONTAINS_FIELD(config64, config64->Size, DynamicValueRelocTableOffset) && config64->DynamicValueRelocTableOffset &&
            RTL_CONTAINS_FIELD(config64, config64->Size, DynamicValueRelocTableSection) && config64->DynamicValueRelocTableSection
            )
        {
            if (config64->DynamicValueRelocTableSection <= MappedImage->NumberOfSections)
            {
                const PIMAGE_SECTION_HEADER section = &MappedImage->Sections[config64->DynamicValueRelocTableSection - 1];
                const SIZE_T offset = UInt32Add32To64(section->PointerToRawData, config64->DynamicValueRelocTableOffset);

                if (offset < UInt32Add32To64(section->PointerToRawData, section->SizeOfRawData))
                {
                    table = PTR_ADD_OFFSET(MappedImage->ViewBase, offset);
                }
            }
        }
    }
    else
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    if (!table)
        return STATUS_INVALID_PARAMETER;

    __try
    {
        PhMappedImageProbe(MappedImage, table, sizeof(IMAGE_DYNAMIC_RELOCATION_TABLE));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    reloc = PTR_ADD_OFFSET(table, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION_TABLE, Size));

    __try
    {
        PhMappedImageProbe(MappedImage, reloc, table->Size);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (Table)
    {
        *Table = table;
    }

    return STATUS_SUCCESS;
}

/**
 * Fills dynamic relocation entries for a relocation symbol from a base relocation range.
 *
 * \param MappedImage A pointer to the mapped image used for bounds checking and RVA resolution.
 * \param Symbol The dynamic relocation symbol identifier that determines how entries are interpreted.
 * \param BaseRelocs A pointer to the first IMAGE_BASE_RELOCATION block to process.
 * \param BaseRelocsEnd A pointer to the end of the relocation block range (one past the last valid byte).
 * \param Callback A caller-supplied routine invoked for each decoded dynamic relocation entry.
 * \param Context Optional caller-defined context passed through to Callback on each invocation.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpFillDynamicRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONGLONG Symbol,
    _In_ PIMAGE_BASE_RELOCATION BaseRelocs,
    _In_ PVOID BaseRelocsEnd,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status = STATUS_SUCCESS;

    if (Symbol == IMAGE_DYNAMIC_RELOCATION_ARM64X)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            PIMAGE_DVRT_ARM64X_FIXUP_RECORD record;
            PVOID blockEnd;

            // SizeOfBlock comes from the file, so the block is bounded by the relocation range as well.
            if ((ULONG_PTR)BaseRelocsEnd - (ULONG_PTR)base < sizeof(IMAGE_BASE_RELOCATION))
                break;
            if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
                break;

            record = (PIMAGE_DVRT_ARM64X_FIXUP_RECORD)base;

            if (base->SizeOfBlock > (ULONG_PTR)BaseRelocsEnd - (ULONG_PTR)base)
                blockEnd = BaseRelocsEnd;
            else
                blockEnd = PTR_ADD_OFFSET(base, base->SizeOfBlock);

            if (!PhPtrAdvance(&record, blockEnd, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock)))
                break;

            for (;;)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;
                SIZE_T remaining;
                SIZE_T consumed;

                remaining = (ULONG_PTR)blockEnd - (ULONG_PTR)record;

                if (remaining < sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD))
                    break;

                if (record->Offset == 0 && record->Type == 0 && record->Size == 0)
                {
                    // padding block(s), we're done
                    break;
                }

                // The value follows the record and must lie inside the block before it is read.
                if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_ZEROFILL)
                    consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD);
                else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE && record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_2BYTES)
                    consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD) + sizeof(USHORT);
                else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE && record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_4BYTES)
                    consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD) + sizeof(ULONG);
                else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE && record->Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_8BYTES)
                    consumed = sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD) + sizeof(ULONG64);
                else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_DELTA)
                    consumed = sizeof(IMAGE_DVRT_ARM64X_DELTA_FIXUP_RECORD) + sizeof(USHORT);
                else
                    break;

                if (consumed > remaining)
                    break;

                RtlZeroMemory(&entry, sizeof(entry));
                entry.Symbol = IMAGE_DYNAMIC_RELOCATION_ARM64X;
                entry.ARM64X.BlockIndex = blockIndex;
                entry.ARM64X.BlockRva = base->VirtualAddress;
                entry.ARM64X.RecordFixup = *record;

                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.ARM64X.BlockRva, entry.ARM64X.RecordFixup.Offset)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.ARM64X.BlockRva, entry.ARM64X.RecordFixup.Offset),
                    &entry.MappedImageVa);

                if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_ZEROFILL)
                {
                    entry.ARM64X.Value8 = 0;
                }
                else if (record->Type == IMAGE_DVRT_ARM64X_FIXUP_TYPE_VALUE)
                {
                    PVOID value = PTR_ADD_OFFSET(record, sizeof(IMAGE_DVRT_ARM64X_FIXUP_RECORD));

                    if (entry.ARM64X.RecordFixup.Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_2BYTES)
                        entry.ARM64X.Value2 = *(USHORT UNALIGNED*)value;
                    else if (entry.ARM64X.RecordFixup.Size == IMAGE_DVRT_ARM64X_FIXUP_SIZE_4BYTES)
                        entry.ARM64X.Value4 = *(ULONG UNALIGNED*)value;
                    else
                        entry.ARM64X.Value8 = *(ULONG64 UNALIGNED*)value;
                }
                else
                {
                    entry.ARM64X.Delta = *(USHORT UNALIGNED*)PTR_ADD_OFFSET(record, sizeof(IMAGE_DVRT_ARM64X_DELTA_FIXUP_RECORD));
                    entry.ARM64X.Delta *= entry.ARM64X.RecordDelta.Scale ? 8 : 4;
                    entry.ARM64X.Delta *= entry.ARM64X.RecordDelta.Sign ? -1 : 1;
                }

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;

                if (!PhPtrAdvance(&record, blockEnd, consumed))
                    break;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_GUARD_RF_PROLOGUE)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            PIMAGE_PROLOGUE_DYNAMIC_RELOCATION_HEADER header;
            PVOID prologueBytes;
            PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

            if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION) + sizeof(IMAGE_PROLOGUE_DYNAMIC_RELOCATION_HEADER))
            {
                break;
            }

            header = PTR_ADD_OFFSET(base, sizeof(IMAGE_BASE_RELOCATION));
            prologueBytes = PTR_ADD_OFFSET(header, sizeof(IMAGE_PROLOGUE_DYNAMIC_RELOCATION_HEADER));

            // Validate prologue bytes are within block bounds
            if ((ULONG_PTR)PTR_ADD_OFFSET(prologueBytes, header->PrologueByteCount) >
                (ULONG_PTR)PTR_ADD_OFFSET(base, base->SizeOfBlock))
            {
                break;
            }

            RtlZeroMemory(&entry, sizeof(entry));
            entry.Symbol = IMAGE_DYNAMIC_RELOCATION_GUARD_RF_PROLOGUE;
            entry.RFPrologue.BlockIndex = blockIndex;
            entry.RFPrologue.BlockRva = base->VirtualAddress;
            entry.RFPrologue.PrologueByteCount = header->PrologueByteCount;
            entry.RFPrologue.PrologueBytes = prologueBytes;

            entry.ImageBaseVa = PTR_ADD_OFFSET(
                MappedImage->NtHeaders->OptionalHeader.ImageBase,
                base->VirtualAddress
                );
            PhMappedImageRvaToVa(
                MappedImage,
                base->VirtualAddress,
                &entry.MappedImageVa
                );

            status = Callback(MappedImage, &entry, Context);

            if (!NT_SUCCESS(status))
                return status;

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_GUARD_RF_EPILOGUE)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            PIMAGE_EPILOGUE_DYNAMIC_RELOCATION_HEADER header;
            PVOID branchDescriptors;
            PVOID branchDescriptorBitMap;
            PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;
            SIZE_T descriptorsSize;
            SIZE_T bitMapSize;

            if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION) + sizeof(IMAGE_EPILOGUE_DYNAMIC_RELOCATION_HEADER))
            {
                break;
            }

            header = PTR_ADD_OFFSET(base, sizeof(IMAGE_BASE_RELOCATION));
            branchDescriptors = PTR_ADD_OFFSET(header, sizeof(IMAGE_EPILOGUE_DYNAMIC_RELOCATION_HEADER));

            // Calculate sizes and validate bounds
            descriptorsSize = (SIZE_T)header->BranchDescriptorElementSize * header->BranchDescriptorCount;
            branchDescriptorBitMap = PTR_ADD_OFFSET(branchDescriptors, descriptorsSize);

            // Bitmap size: (BranchDescriptorCount + 7) / 8 bytes
            bitMapSize = (header->BranchDescriptorCount + 7) / 8;

            if ((ULONG_PTR)PTR_ADD_OFFSET(branchDescriptorBitMap, bitMapSize) >
                (ULONG_PTR)PTR_ADD_OFFSET(base, base->SizeOfBlock))
            {
                break;
            }

            RtlZeroMemory(&entry, sizeof(entry));
            entry.Symbol = IMAGE_DYNAMIC_RELOCATION_GUARD_RF_EPILOGUE;
            entry.RFEpilogue.BlockIndex = blockIndex;
            entry.RFEpilogue.BlockRva = base->VirtualAddress;
            entry.RFEpilogue.EpilogueCount = header->EpilogueCount;
            entry.RFEpilogue.EpilogueByteCount = header->EpilogueByteCount;
            entry.RFEpilogue.BranchDescriptorElementSize = header->BranchDescriptorElementSize;
            entry.RFEpilogue.BranchDescriptorCount = header->BranchDescriptorCount;
            entry.RFEpilogue.BranchDescriptors = branchDescriptors;
            entry.RFEpilogue.BranchDescriptorBitMap = branchDescriptorBitMap;

            entry.ImageBaseVa = PTR_ADD_OFFSET(
                MappedImage->NtHeaders->OptionalHeader.ImageBase,
                base->VirtualAddress
                );
            PhMappedImageRvaToVa(
                MappedImage,
                base->VirtualAddress,
                &entry.MappedImageVa);

            status = Callback(MappedImage, &entry, Context);

            if (!NT_SUCCESS(status))
                return status;

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_GUARD_IMPORT_CONTROL_TRANSFER)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            ULONG relocationCount;
            PIMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION relocations;

            if (base->SizeOfBlock < sizeof(IMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION))
            {
                break;
            }

            relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_IMPORT_CONTROL_TRANSFER_DYNAMIC_RELOCATION);
            relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

            for (ULONG i = 0; i < relocationCount; i++)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                RtlZeroMemory(&entry, sizeof(entry));
                entry.Symbol = IMAGE_DYNAMIC_RELOCATION_GUARD_IMPORT_CONTROL_TRANSFER;
                entry.ImportControl.Record = relocations[i];
                entry.ImportControl.BlockIndex = blockIndex;
                entry.ImportControl.BlockRva = base->VirtualAddress;

                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.ImportControl.BlockRva, entry.ImportControl.Record.PageRelativeOffset)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.ImportControl.BlockRva, entry.ImportControl.Record.PageRelativeOffset),
                    &entry.MappedImageVa);

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_GUARD_INDIR_CONTROL_TRANSFER)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            ULONG relocationCount;
            PIMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION relocations;

            if (base->SizeOfBlock < sizeof(IMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION))
            {
                break;
            }

            relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_INDIR_CONTROL_TRANSFER_DYNAMIC_RELOCATION);
            relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

            for (ULONG i = 0; i < relocationCount; i++)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                if (relocations[i].PageRelativeOffset == 0)
                {
                    break;
                }

                RtlZeroMemory(&entry, sizeof(PH_IMAGE_DYNAMIC_RELOC_ENTRY));
                entry.Symbol = IMAGE_DYNAMIC_RELOCATION_GUARD_INDIR_CONTROL_TRANSFER;
                entry.IndirControl.Record = relocations[i];
                entry.IndirControl.BlockIndex = blockIndex;
                entry.IndirControl.BlockRva = base->VirtualAddress;

                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.IndirControl.BlockRva, entry.IndirControl.Record.PageRelativeOffset)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.IndirControl.BlockRva, entry.IndirControl.Record.PageRelativeOffset),
                    &entry.MappedImageVa);

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_GUARD_SWITCHTABLE_BRANCH)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            ULONG relocationCount;
            PIMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION relocations;

            if (base->SizeOfBlock < sizeof(IMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION))
            {
                break;
            }

            relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_SWITCHTABLE_BRANCH_DYNAMIC_RELOCATION);
            relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

            for (ULONG i = 0; i < relocationCount; i++)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                if (relocations[i].PageRelativeOffset == 0)
                {
                    break;
                }

                RtlZeroMemory(&entry, sizeof(PH_IMAGE_DYNAMIC_RELOC_ENTRY));
                entry.Symbol = IMAGE_DYNAMIC_RELOCATION_GUARD_SWITCHTABLE_BRANCH;
                entry.SwitchBranch.Record.PageRelativeOffset = relocations[i].PageRelativeOffset;
                entry.SwitchBranch.Record.RegisterNumber = relocations[i].RegisterNumber;
                entry.SwitchBranch.BlockIndex = blockIndex;
                entry.SwitchBranch.BlockRva = base->VirtualAddress;

                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.SwitchBranch.BlockRva, entry.SwitchBranch.Record.PageRelativeOffset)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.SwitchBranch.BlockRva, entry.SwitchBranch.Record.PageRelativeOffset),
                    &entry.MappedImageVa);

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_FUNCTION_OVERRIDE)
    {
        PIMAGE_FUNCTION_OVERRIDE_HEADER header;
        PVOID end;
        PIMAGE_BDD_INFO bddInfo;
        ULONG bddInfoSize;
        PIMAGE_FUNCTION_OVERRIDE_DYNAMIC_RELOCATION funcOverride;
        PIMAGE_BDD_DYNAMIC_RELOCATION bddNodes = NULL;
        ULONG bddNodesCount = 0;

        header = (PIMAGE_FUNCTION_OVERRIDE_HEADER)BaseRelocs;
        end = header;
        if (!PhPtrAdvance(&end, BaseRelocsEnd, header->FuncOverrideSize))
            return STATUS_INVALID_PARAMETER;

        funcOverride = PTR_ADD_OFFSET(header, RTL_SIZEOF_THROUGH_FIELD(IMAGE_FUNCTION_OVERRIDE_HEADER, FuncOverrideSize));
        bddInfo = PTR_ADD_OFFSET(funcOverride, header->FuncOverrideSize);
        bddInfoSize = PtrToUlong(PTR_SUB_OFFSET(BaseRelocsEnd, BaseRelocs));
        bddInfoSize -= (bddInfoSize > sizeof(IMAGE_FUNCTION_OVERRIDE_HEADER) ? sizeof(IMAGE_FUNCTION_OVERRIDE_HEADER) : bddInfoSize);
        bddInfoSize -= (bddInfoSize > header->FuncOverrideSize ? header->FuncOverrideSize : bddInfoSize);

        if (bddInfoSize >= RTL_SIZEOF_THROUGH_FIELD(IMAGE_BDD_INFO, BDDSize) &&
            bddInfo->Version == 1 &&
            bddInfo->BDDSize >= sizeof(IMAGE_BDD_DYNAMIC_RELOCATION) &&
            bddInfo->BDDSize <= bddInfoSize - RTL_SIZEOF_THROUGH_FIELD(IMAGE_BDD_INFO, BDDSize))
        {
            bddNodes = PTR_ADD_OFFSET(bddInfo, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BDD_INFO, BDDSize));
            bddNodesCount = bddInfo->BDDSize / sizeof(IMAGE_BDD_DYNAMIC_RELOCATION);
        }

        for (ULONG blockIndex = 0;;)
        {
            PVOID next;
            PULONG rvas = NULL;
            ULONG rvasCount = 0;

            if (funcOverride->RvaSize >= sizeof(ULONG))
            {
                rvas = PTR_ADD_OFFSET(funcOverride, RTL_SIZEOF_THROUGH_FIELD(IMAGE_FUNCTION_OVERRIDE_DYNAMIC_RELOCATION, BaseRelocSize));
                rvasCount = funcOverride->RvaSize / sizeof(ULONG);
            }

            if (funcOverride->BaseRelocSize)
            {
                PIMAGE_BASE_RELOCATION base;
                PVOID baseEnd;

                base = PTR_ADD_OFFSET(funcOverride, RTL_SIZEOF_THROUGH_FIELD(IMAGE_FUNCTION_OVERRIDE_DYNAMIC_RELOCATION, BaseRelocSize));
                base = PTR_ADD_OFFSET(base, funcOverride->RvaSize);
                baseEnd = PTR_ADD_OFFSET(base, funcOverride->BaseRelocSize);

                for (;; blockIndex++)
                {
                    ULONG relocationCount;
                    PIMAGE_RELOCATION_RECORD relocations;

                    if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
                    {
                        break;
                    }

                    relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_RELOCATION_RECORD);
                    relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

                    for (ULONG i = 0; i < relocationCount; i++)
                    {
                        PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                        if (relocations[i].Type == IMAGE_FUNCTION_OVERRIDE_INVALID)
                        {
                            break;
                        }

                        RtlZeroMemory(&entry, sizeof(PH_IMAGE_DYNAMIC_RELOC_ENTRY));
                        entry.Symbol = Symbol;
                        entry.FuncOverride.BlockIndex = blockIndex;
                        entry.FuncOverride.BlockRva = base->VirtualAddress;
                        entry.FuncOverride.Record.Offset = relocations[i].Offset;
                        entry.FuncOverride.Record.Type = relocations[i].Type;
                        entry.FuncOverride.BDDNodes = bddNodes;
                        entry.FuncOverride.BDDNodesCount = bddNodesCount;
                        entry.FuncOverride.OriginalRva = funcOverride->OriginalRva;
                        entry.FuncOverride.BDDOffset = funcOverride->BDDOffset;
                        entry.FuncOverride.Rvas = rvas;
                        entry.FuncOverride.RvasCount = rvasCount;
                        entry.FuncOverride.BDDRegion = bddInfoSize ? bddInfo : NULL;
                        entry.FuncOverride.BDDRegionSize = bddInfoSize;

                        entry.ImageBaseVa = PTR_ADD_OFFSET(
                            MappedImage->NtHeaders->OptionalHeader.ImageBase,
                            UInt32Add32To64(entry.FuncOverride.BlockRva, entry.FuncOverride.Record.Offset)
                            );
                        PhMappedImageRvaToVa(
                            MappedImage,
                            UInt32Add32To64(entry.FuncOverride.BlockRva, entry.FuncOverride.Record.Offset),
                            &entry.MappedImageVa);

                        status = Callback(MappedImage, &entry, Context);

                        if (!NT_SUCCESS(status))
                            return status;
                    }

                    if (!PhPtrAdvance(&base, baseEnd, base->SizeOfBlock))
                        break;
                }
            }

            next = funcOverride;
            if (!PhPtrAdvance(&next, bddInfo, RTL_SIZEOF_THROUGH_FIELD(IMAGE_FUNCTION_OVERRIDE_DYNAMIC_RELOCATION, BaseRelocSize)))
                break;
            if (!PhPtrAdvance(&next, bddInfo, funcOverride->RvaSize))
                break;
            if (!PhPtrAdvance(&next, bddInfo, funcOverride->BaseRelocSize))
                break;
            funcOverride = next;
        }
    }
    else if (Symbol == IMAGE_DYNAMIC_RELOCATION_ARM64_KERNEL_IMPORT_CALL_TRANSFER)
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            ULONG relocationCount;
            PIMAGE_IMPORT_CONTROL_TRANSFER_ARM64_RELOCATION relocations;

            if (base->SizeOfBlock < sizeof(IMAGE_IMPORT_CONTROL_TRANSFER_ARM64_RELOCATION))
                break;

            relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_IMPORT_CONTROL_TRANSFER_ARM64_RELOCATION);
            relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

            for (ULONG i = 0; i < relocationCount; i++)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                if (relocations[i].PageRelativeOffset == 0)
                    break;

                RtlZeroMemory(&entry, sizeof(entry));
                entry.Symbol = IMAGE_DYNAMIC_RELOCATION_ARM64_KERNEL_IMPORT_CALL_TRANSFER;
                entry.ARM64ImportControl.Record = relocations[i];
                entry.ARM64ImportControl.BlockIndex = blockIndex;
                entry.ARM64ImportControl.BlockRva = base->VirtualAddress;

                // ARM64 instructions are 4-byte aligned, so PageRelativeOffset is shifted left by 2
                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.ARM64ImportControl.BlockRva, entry.ARM64ImportControl.Record.PageRelativeOffset << 2)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.ARM64ImportControl.BlockRva, entry.ARM64ImportControl.Record.PageRelativeOffset << 2),
                    &entry.MappedImageVa);

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }
    else if (Symbol > 0xff) // assumes IMAGE_DYNAMIC_RELOCATION_KI_USER_SHARED_DATA64 or similar
    {
        PIMAGE_BASE_RELOCATION base = BaseRelocs;

        for (ULONG blockIndex = 0; ; blockIndex++)
        {
            ULONG relocationCount;
            PIMAGE_RELOCATION_RECORD relocations;

            if (base->SizeOfBlock < sizeof(IMAGE_BASE_RELOCATION))
            {
                break;
            }

            relocationCount = (base->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(IMAGE_RELOCATION_RECORD);
            relocations = PTR_ADD_OFFSET(base, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BASE_RELOCATION, SizeOfBlock));

            for (ULONG i = 0; i < relocationCount; i++)
            {
                PH_IMAGE_DYNAMIC_RELOC_ENTRY entry;

                RtlZeroMemory(&entry, sizeof(PH_IMAGE_DYNAMIC_RELOC_ENTRY));
                entry.Symbol = Symbol;
                entry.Other.Record.Offset = relocations[i].Offset;
                entry.Other.Record.Type = relocations[i].Type;
                entry.Other.BlockIndex = blockIndex;
                entry.Other.BlockRva = base->VirtualAddress;

                entry.ImageBaseVa = PTR_ADD_OFFSET(
                    MappedImage->NtHeaders->OptionalHeader.ImageBase,
                    UInt32Add32To64(entry.Other.BlockRva, entry.Other.Record.Offset)
                    );
                PhMappedImageRvaToVa(
                    MappedImage,
                    UInt32Add32To64(entry.Other.BlockRva, entry.Other.Record.Offset),
                    &entry.MappedImageVa
                    );

                status = Callback(MappedImage, &entry, Context);

                if (!NT_SUCCESS(status))
                    return status;
            }

            if (!PhPtrAdvance(&base, BaseRelocsEnd, base->SizeOfBlock))
                break;
        }
    }

    return status;
}

/**
 * p Fill Dynamic Relocations Array32.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Relocs The Relocs parameter.
 * \param RelocsEnd The RelocsEnd parameter.
 * \param Callback The Callback parameter.
 * \param Context The Context parameter.
 * \return PVOID A pointer to the requested data, or NULL if unavailable.
 */
PVOID PhpFillDynamicRelocationsArray32(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DYNAMIC_RELOCATION32 Relocs,
    _In_ PVOID RelocsEnd,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PVOID next;
    PIMAGE_BASE_RELOCATION base;
    PVOID end;

    // The relocation header must fit inside the table before it is read.
    if ((ULONG_PTR)RelocsEnd - (ULONG_PTR)Relocs < RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION32, BaseRelocSize))
        return RelocsEnd;

    base = PTR_ADD_OFFSET(Relocs, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION32, BaseRelocSize));
    end = PTR_ADD_OFFSET(Relocs, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION32, BaseRelocSize));
    end = PTR_ADD_OFFSET(end, Relocs->BaseRelocSize);

    if (end > RelocsEnd)
        end = RelocsEnd;

    PhpFillDynamicRelocations(MappedImage, (ULONGLONG)Relocs->Symbol, base, end, Callback, Context);

    next = Relocs;
    if (!PhPtrAdvance(&next, RelocsEnd, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION32, BaseRelocSize)))
        return RelocsEnd;

    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->BaseRelocSize))
        return RelocsEnd;

    return next;
}

/**
 * p Fill Dynamic Relocations Array64.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Relocs The Relocs parameter.
 * \param RelocsEnd The RelocsEnd parameter.
 * \param Callback The Callback parameter.
 * \param Context The Context parameter.
 * \return PVOID A pointer to the requested data, or NULL if unavailable.
 */
PVOID PhpFillDynamicRelocationsArray64(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DYNAMIC_RELOCATION64 Relocs,
    _In_ PVOID RelocsEnd,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PVOID next;
    PIMAGE_BASE_RELOCATION base;
    PVOID end;

    // The relocation header must fit inside the table before it is read.
    if ((ULONG_PTR)RelocsEnd - (ULONG_PTR)Relocs < RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize))
        return RelocsEnd;

    base = PTR_ADD_OFFSET(Relocs, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize));
    end = PTR_ADD_OFFSET(Relocs, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize));
    end = PTR_ADD_OFFSET(end, Relocs->BaseRelocSize);

    if (end > RelocsEnd)
        end = RelocsEnd;

    PhpFillDynamicRelocations(MappedImage, Relocs->Symbol, base, end, Callback, Context);

    next = Relocs;
    if (!PhPtrAdvance(&next, RelocsEnd, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION64, BaseRelocSize)))
        return RelocsEnd;

    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->BaseRelocSize))
        return RelocsEnd;

    return next;
}

/**
 * p Fill Dynamic Relocations Array32v2.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Relocs The Relocs parameter.
 * \param RelocsEnd The RelocsEnd parameter.
 * \param Callback The Callback parameter.
 * \param Context The Context parameter.
 * \return PVOID A pointer to the requested data, or NULL if unavailable.
 */
PVOID PhpFillDynamicRelocationsArray32v2(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DYNAMIC_RELOCATION32_V2 Relocs,
    _In_ PVOID RelocsEnd,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PVOID next;
    PIMAGE_BASE_RELOCATION base;
    PVOID end;

    base = PTR_ADD_OFFSET(Relocs, Relocs->HeaderSize);
    end = PTR_ADD_OFFSET(base, Relocs->FixupInfoSize);

    if ((PVOID)base > RelocsEnd)
        base = RelocsEnd;
    if (end > RelocsEnd)
        end = RelocsEnd;

    PhpFillDynamicRelocations(MappedImage, (ULONGLONG)Relocs->Symbol, base, end, Callback, Context);

    next = Relocs;
    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->HeaderSize))
        return RelocsEnd;

    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->FixupInfoSize))
        return RelocsEnd;

    return next;
}

/**
 * p Fill Dynamic Relocations Array64v2.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Relocs The Relocs parameter.
 * \param RelocsEnd The RelocsEnd parameter.
 * \param Callback The Callback parameter.
 * \param Context The Context parameter.
 * \return PVOID A pointer to the requested data, or NULL if unavailable.
 */
PVOID PhpFillDynamicRelocationsArray64v2(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PIMAGE_DYNAMIC_RELOCATION64_V2 Relocs,
    _In_ PVOID RelocsEnd,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PVOID next;
    PIMAGE_BASE_RELOCATION base;
    PVOID end;

    base = PTR_ADD_OFFSET(Relocs, Relocs->HeaderSize);
    end = PTR_ADD_OFFSET(base, Relocs->FixupInfoSize);

    if ((PVOID)base > RelocsEnd)
        base = RelocsEnd;
    if (end > RelocsEnd)
        end = RelocsEnd;

    PhpFillDynamicRelocations(MappedImage, Relocs->Symbol, base, end, Callback, Context);

    next = Relocs;
    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->HeaderSize))
        return RelocsEnd;

    if (!PhPtrAdvance(&next, RelocsEnd, Relocs->FixupInfoSize))
        return RelocsEnd;

    return next;
}

/**
 * Enumerates dynamic relocations in a mapped PE image using a callback function.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Callback A callback function invoked for each dynamic relocation entry.
 * \param Context An optional context pointer passed to the callback.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageEnumerateDynamicRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    PIMAGE_DYNAMIC_RELOCATION_TABLE table;
    PVOID reloc;
    PVOID end;

    status = PhGetMappedImageDynamicRelocationsTable(MappedImage, &table);

    if (!NT_SUCCESS(status))
        return status;

    if (table->Version != 1 && table->Version != 2)
    {
        return STATUS_UNKNOWN_REVISION;
    }

    reloc = PTR_ADD_OFFSET(table, RTL_SIZEOF_THROUGH_FIELD(IMAGE_DYNAMIC_RELOCATION_TABLE, Size));
    end = PTR_ADD_OFFSET(table, table->Size);

    while (reloc < end)
    {
        if (table->Version == 1)
        {
            if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
            {
                reloc = PhpFillDynamicRelocationsArray32(MappedImage, reloc, end, Callback, Context);
            }
            else
            {
                assert(MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC);
                reloc = PhpFillDynamicRelocationsArray64(MappedImage, reloc, end, Callback, Context);
            }
        }
        else
        {
            assert(table->Version == 2);
            if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
            {
                reloc = PhpFillDynamicRelocationsArray32v2(MappedImage, reloc, end, Callback, Context);
            }
            else
            {
                assert(MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC);
                reloc = PhpFillDynamicRelocationsArray64v2(MappedImage, reloc, end, Callback, Context);
            }
        }
    }

    return STATUS_SUCCESS;
}

typedef struct _PHP_DYNAMIC_RELOC_CONTEXT
{
    PPH_ARRAY Array;
} PHP_DYNAMIC_RELOC_CONTEXT, *PPHP_DYNAMIC_RELOC_CONTEXT;

_Function_class_(PH_MAPPED_IMAGE_DYNAMIC_RELOC_CALLBACK)
NTSTATUS NTAPI PhpGetMappedImageDynamicRelocationsCallback(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_opt_ PVOID Context
    )
{
    PPHP_DYNAMIC_RELOC_CONTEXT context = Context;

    PhAddItemArray(context->Array, Entry);

    return STATUS_SUCCESS;
}

/**
 * Retrieves all dynamic relocations from a mapped PE image into an array.
 *
 * \param MappedImage A pointer to the mapped image.
 * \param Relocations A pointer to a structure that receives the dynamic relocation information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageDynamicRelocations(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC Relocations
    )
{
    NTSTATUS status;
    PIMAGE_DYNAMIC_RELOCATION_TABLE table;
    PH_ARRAY relocationArray;
    PHP_DYNAMIC_RELOC_CONTEXT context;

    status = PhGetMappedImageDynamicRelocationsTable(MappedImage, &table);

    if (!NT_SUCCESS(status))
        return status;

    PhInitializeArray(&relocationArray, sizeof(PH_IMAGE_DYNAMIC_RELOC_ENTRY), 1);
    context.Array = &relocationArray;

    status = PhMappedImageEnumerateDynamicRelocations(
        MappedImage,
        PhpGetMappedImageDynamicRelocationsCallback,
        &context
        );

    if (!NT_SUCCESS(status))
    {
        PhDeleteArray(&relocationArray);
        return status;
    }

    Relocations->MappedImage = MappedImage;
    Relocations->RelocationTable = table;
    Relocations->NumberOfEntries = (ULONG)relocationArray.Count;
    Relocations->RelocationEntries = PhFinalArrayItems(&relocationArray);

    return STATUS_SUCCESS;
}

/**
 * Releases resources associated with dynamic relocations.
 *
 * \param Relocations A pointer to the dynamic relocation information structure.
 */
VOID PhFreeMappedImageDynamicRelocations(
    _In_opt_ PPH_MAPPED_IMAGE_DYNAMIC_RELOC Relocations
    )
{
    if (Relocations && Relocations->RelocationEntries)
    {
        PhFree(Relocations->RelocationEntries);
        Relocations->RelocationEntries = NULL;
        Relocations->NumberOfEntries = 0;
    }
}

#define PH_OVRDCAP_NAMESPACE_WIDTH 0x00010000
#define PH_OVRDCAP_AMD64_FIRST     0x00000000
#define PH_OVRDCAP_ARM64_FIRST     0x00010000

BOOLEAN PhFunctionOverrideIsFeatureAlwaysAbsent(
    _In_ ULONG Feature
    )
{
    // OVRDCAP_ALWAYS_OFF (0x7FFFFFFF) is defined never to be set.
    if (Feature == 0x7FFFFFFF)
        return TRUE;

    // A set top bit marks an "OS Special Function"
    if (Feature & 0x80000000)
        return FALSE;

    if (Feature - PH_OVRDCAP_AMD64_FIRST < PH_OVRDCAP_NAMESPACE_WIDTH)
        return FALSE;

    if (Feature - PH_OVRDCAP_ARM64_FIRST < PH_OVRDCAP_NAMESPACE_WIDTH)
        return FALSE;

    return TRUE;
}

/**
 * Locates the sub-BDD (nodes + count) for a function-override entry.
 *
 * The BDD region begins with an IMAGE_BDD_INFO header; each override entry names a byte
 * offset (BDDOffset) into that region where its own IMAGE_BDD_INFO header lives, followed
 * by BDDSize bytes of nodes. This mirrors the region walk in RtlpParseBinaryDecisionDiagram.
 *
 * \param Entry The function-override relocation entry.
 * \param Nodes Receives a pointer to the entry's BDD node array.
 * \param NodesCount Receives the number of nodes.
 * \return NTSTATUS Successful or errant status.
 */
static NTSTATUS PhpGetFunctionOverrideBddNodes(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _Out_ PIMAGE_BDD_DYNAMIC_RELOCATION* Nodes,
    _Out_ PULONG NodesCount
    )
{
    PIMAGE_BDD_INFO bddInfo;
    PIMAGE_BDD_DYNAMIC_RELOCATION nodes;
    ULONG nodesCount;
    ULONG available;
    ULONG headerEnd;

    *Nodes = NULL;
    *NodesCount = 0;

    if (!Entry->FuncOverride.BDDRegion || Entry->FuncOverride.BDDRegionSize < sizeof(IMAGE_BDD_INFO))
        return STATUS_INVALID_PARAMETER;

    // The header must sit wholly within the region.
    if (Entry->FuncOverride.BDDOffset > Entry->FuncOverride.BDDRegionSize - sizeof(IMAGE_BDD_INFO))
        return STATUS_INVALID_PARAMETER;
    headerEnd = Entry->FuncOverride.BDDOffset + sizeof(IMAGE_BDD_INFO);

    bddInfo = PTR_ADD_OFFSET(Entry->FuncOverride.BDDRegion, Entry->FuncOverride.BDDOffset);

    if (bddInfo->Version != 1)
        return STATUS_NOT_SUPPORTED;
    if (bddInfo->BDDSize < sizeof(IMAGE_BDD_DYNAMIC_RELOCATION))
        return STATUS_INVALID_PARAMETER;

    // BDDSize bytes of nodes must fit after the header, inside the region.
    available = Entry->FuncOverride.BDDRegionSize - headerEnd;
    if (bddInfo->BDDSize > available)
        return STATUS_INVALID_PARAMETER;

    nodes = PTR_ADD_OFFSET(bddInfo, RTL_SIZEOF_THROUGH_FIELD(IMAGE_BDD_INFO, BDDSize));
    nodesCount = bddInfo->BDDSize / sizeof(IMAGE_BDD_DYNAMIC_RELOCATION);

    for (ULONG i = 0; i < nodesCount; i++)
    {
        if (nodes[i].Left == 0 && nodes[i].Right == 0)
            continue;
        if (nodes[i].Left == i && nodes[i].Right == i)
            continue;

        if (nodes[i].Left >= nodesCount || nodes[i].Right >= nodesCount)
            return STATUS_INVALID_PARAMETER;
        if (nodes[i].Right <= i)
            return STATUS_INVALID_PARAMETER;
    }

    *Nodes = nodes;
    *NodesCount = nodesCount;
    return STATUS_SUCCESS;
}

/**
 * Builds a terminal outcome from a reached leaf node.
 */
static NTSTATUS PhpFunctionOverrideBuildOutcome(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PIMAGE_BDD_DYNAMIC_RELOCATION Node,
    _In_ ULONG NodeIndex,
    _Out_ PPH_FUNCTION_OVERRIDE_OUTCOME Outcome
    )
{
    Outcome->Type = PhFunctionOverrideInvalid;
    Outcome->NodeIndex = NodeIndex;
    Outcome->Rva = 0;
    Outcome->RvaIndex = ULONG_MAX;

    // A node with both edges zero is the "keep original" terminal; otherwise the terminal is
    // a self-loop (Left == Right == its own index) whose Value indexes the candidate RVAs.
    if (Node->Left == 0 && Node->Right == 0)
    {
        Outcome->Type = PhFunctionOverrideKeepOriginal;
        Outcome->Rva = Entry->FuncOverride.OriginalRva;
        return STATUS_SUCCESS;
    }

    if (Node->Value >= Entry->FuncOverride.RvasCount || !Entry->FuncOverride.Rvas)
        return STATUS_INVALID_PARAMETER;

    Outcome->Type = PhFunctionOverrideReplace;
    Outcome->Rva = Entry->FuncOverride.Rvas[Node->Value];
    Outcome->RvaIndex = Node->Value;
    return STATUS_SUCCESS;
}

#define PHP_FUNCTION_OVERRIDE_MAX_BDD_DEPTH 128

typedef struct _PHP_FUNCTION_OVERRIDE_ENUM_CONTEXT
{
    PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry;
    PPH_FUNCTION_OVERRIDE_BDD_CALLBACK Callback;
    PVOID Context;
    PIMAGE_BDD_DYNAMIC_RELOCATION Nodes;
    ULONG NodesCount;
    PULONG Visited;    // node indices already emitted as terminals (dedupes shared leaves)
    ULONG VisitedCount;
    PBOOLEAN Expanded; // internal nodes already recursed into (a BDD is a DAG; avoids exponential re-walk)
    BOOLEAN Stopped;
} PHP_FUNCTION_OVERRIDE_ENUM_CONTEXT, *PPHP_FUNCTION_OVERRIDE_ENUM_CONTEXT;

/**
 * Depth-first walk of a function-override BDD emitting each distinct terminal once.
 *
 * Depth counts only TRUE-edge nesting: the FALSE edge is the else spine, a chain of sibling rungs
 * rather than nesting, so it is followed in this frame. Root call passes Index = 0, Depth = 0.
 */
static NTSTATUS PhpFunctionOverrideWalk(
    _Inout_ PPHP_FUNCTION_OVERRIDE_ENUM_CONTEXT Context,
    _In_ ULONG Index,
    _In_ ULONG Depth
    )
{
    if (Depth >= PHP_FUNCTION_OVERRIDE_MAX_BDD_DEPTH)
        return STATUS_INVALID_PARAMETER;

    for (;;)
    {
        PIMAGE_BDD_DYNAMIC_RELOCATION node;

        if (Context->Stopped)
            return STATUS_SUCCESS;

        if (Index >= Context->NodesCount)
            return STATUS_INVALID_PARAMETER;

        node = &Context->Nodes[Index];

        if ((node->Left == 0 && node->Right == 0) ||
            (node->Left == Index && node->Right == Index))
        {
            PH_FUNCTION_OVERRIDE_OUTCOME outcome;
            NTSTATUS status;

            // Emit each terminal node only once even when multiple paths converge on it.
            for (ULONG i = 0; i < Context->VisitedCount; i++)
            {
                if (Context->Visited[i] == Index)
                    return STATUS_SUCCESS;
            }

            status = PhpFunctionOverrideBuildOutcome(Context->Entry, node, Index, &outcome);

            if (!NT_SUCCESS(status))
                return status;

            Context->Visited[Context->VisitedCount++] = Index;

            if (!Context->Callback(Context->Entry, &outcome, Context->Context))
                Context->Stopped = TRUE;

            return STATUS_SUCCESS;
        }

        // A BDD is a DAG: internal nodes are shared across paths. Expand each at most once so a
        // diamond-shaped diagram is walked in O(nodes) rather than exponentially (and so any
        // malformed back-edge terminates). This is also what bounds the loop below.
        if (Context->Expanded[Index])
            return STATUS_SUCCESS;

        Context->Expanded[Index] = TRUE;

        if (!PhFunctionOverrideIsFeatureAlwaysAbsent(node->Value))
        {
            NTSTATUS status;

            // Both edges are reachable for a real feature; the TRUE edge is a genuine sub-decision.
            status = PhpFunctionOverrideWalk(Context, node->Right, Depth + 1);

            if (!NT_SUCCESS(status))
                return status;
        }

        // A feature outside every known namespace only ever takes the FALSE edge.
        Index = node->Left;
    }
}

/**
 * Enumerates every distinct terminal reachable in a function-override BDD.
 *
 * \param Entry The function-override relocation entry.
 * \param Callback Invoked once per distinct terminal; return FALSE to stop.
 * \param Context Optional caller context passed to \a Callback.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhFunctionOverrideEnumerateBdd(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_BDD_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    PHP_FUNCTION_OVERRIDE_ENUM_CONTEXT context;
    PIMAGE_BDD_DYNAMIC_RELOCATION nodes;
    ULONG nodesCount;

    if (Entry->Symbol != IMAGE_DYNAMIC_RELOCATION_FUNCTION_OVERRIDE)
        return STATUS_INVALID_PARAMETER;

    status = PhpGetFunctionOverrideBddNodes(Entry, &nodes, &nodesCount);

    if (!NT_SUCCESS(status))
        return status;

    RtlZeroMemory(&context, sizeof(context));
    context.Entry = Entry;
    context.Callback = Callback;
    context.Context = Context;
    context.Nodes = nodes;
    context.NodesCount = nodesCount;

    context.Visited = PhAllocateSafe(nodesCount * sizeof(ULONG));
    if (!context.Visited)
        return STATUS_NO_MEMORY;

    context.Expanded = PhAllocateZeroSafe(nodesCount * sizeof(BOOLEAN));
    if (!context.Expanded)
    {
        PhFree(context.Visited);
        return STATUS_NO_MEMORY;
    }

    status = PhpFunctionOverrideWalk(&context, 0, 0);

    PhFree(context.Expanded);
    PhFree(context.Visited);

    return status;
}

/**
 * Enumerates every node of a function-override sub-BDD in index order for tree layout.
 *
 * Each node is classified as an internal capability-test (feature number + FALSE/TRUE edges)
 * or a terminal (resolved outcome). Nodes are reported in index order so callers can build the
 * tree directly from the edges without a second pass.
 *
 * \param Entry The function-override relocation entry.
 * \param Callback Invoked once per node; return FALSE to stop.
 * \param Context Optional caller context passed to \a Callback.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhFunctionOverrideEnumerateBddNodes(
    _In_ PPH_IMAGE_DYNAMIC_RELOC_ENTRY Entry,
    _In_ PPH_FUNCTION_OVERRIDE_NODE_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status;
    PIMAGE_BDD_DYNAMIC_RELOCATION nodes;
    ULONG nodesCount;

    if (Entry->Symbol != IMAGE_DYNAMIC_RELOCATION_FUNCTION_OVERRIDE)
        return STATUS_INVALID_PARAMETER;

    status = PhpGetFunctionOverrideBddNodes(Entry, &nodes, &nodesCount);

    if (!NT_SUCCESS(status))
        return status;

    for (ULONG index = 0; index < nodesCount; index++)
    {
        PIMAGE_BDD_DYNAMIC_RELOCATION node = &nodes[index];
        PH_FUNCTION_OVERRIDE_BDD_NODE item;

        RtlZeroMemory(&item, sizeof(item));
        item.Index = index;

        if ((node->Left == 0 && node->Right == 0) ||
            (node->Left == index && node->Right == index))
        {
            item.IsTerminal = TRUE;

            // A malformed leaf (out-of-range RVA index) is still reported so the caller sees the node
            // exists; PhpFunctionOverrideBuildOutcome marks it Invalid rather than leaving it zeroed,
            // since zero is KeepOriginal and would make a corrupt leaf look like a genuine one.
            PhpFunctionOverrideBuildOutcome(Entry, node, index, &item.Terminal);
        }
        else
        {
            item.IsTerminal = FALSE;
            item.Internal.FeatureNumber = node->Value;
            item.Internal.FalseEdge = node->Left;
            item.Internal.TrueEdge = node->Right;
        }

        if (!Callback(Entry, &item, Context))
            break;
    }

    return STATUS_SUCCESS;
}

/**
 * Gets mapped image exceptions.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Exceptions The Exceptions parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageExceptions(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_EXCEPTIONS Exceptions
    )
{
    return PhGetMappedImageExceptionsEx(MappedImage, Exceptions, 0);
}

/**
 * Gets mapped image exceptions ex.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Exceptions The Exceptions parameter.
 * \param Flags The Flags parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageExceptionsEx(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_EXCEPTIONS Exceptions,
    _In_ ULONG Flags
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PVOID exceptionDirectory;
    PH_ARRAY exceptionArray;
    ULONG imageMachine;
    ULONG exceptionTotal = 0;
    ULONG exceptionEntrySize = 0;

    Exceptions->DataDirectoryARM64X.VirtualAddress = 0;
    Exceptions->DataDirectoryARM64X.Size = 0;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        imageMachine = MappedImage->NtHeaders32->FileHeader.Machine;
    else
        imageMachine = MappedImage->NtHeaders->FileHeader.Machine;

    // 32bit images require special handling for the SEH table.
    switch (imageMachine)
    {
    case IMAGE_FILE_MACHINE_I386:
        {
            PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;
            PULONG exceptionHandlerTable = NULL;

            status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

            if (!NT_SUCCESS(status))
                return status;

            if (config32->SEHandlerTable)
            {
                exceptionTotal = config32->SEHandlerCount;
                PhMappedImageVaToVa(MappedImage, config32->SEHandlerTable, &exceptionHandlerTable, NULL);
            }

            if (!exceptionHandlerTable)
                return STATUS_UNSUCCESSFUL;

            __try
            {
                PhMappedImageProbe(MappedImage, exceptionHandlerTable, UInt32x32To64(exceptionTotal, sizeof(ULONG)));
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                return GetExceptionCode();
            }

            // Allocate the number of exception entries.

            PhInitializeArray(&exceptionArray, sizeof(ULONG), exceptionTotal);

            // Add the exception entries into our buffer.

            for (ULONG i = 0; i < exceptionTotal; i++)
            {
                ULONG rva = *(PULONG)PTR_ADD_OFFSET(exceptionHandlerTable, UInt32x32To64(i, sizeof(ULONG)));

                PhAddItemArray(&exceptionArray, &rva);
            }

            Exceptions->MappedImage = MappedImage;
            Exceptions->DataDirectory = NULL;
            Exceptions->ExceptionDirectory = NULL;
            Exceptions->NumberOfEntries = (ULONG)exceptionArray.Count;
            Exceptions->ExceptionEntries = PhFinalArrayItems(&exceptionArray);

            return STATUS_SUCCESS;
        }
        break;
    }

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_EXCEPTION,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    if (Flags & PH_GET_IMAGE_EXCEPTIONS_ARM64X)
    {
        status = PhRelocateMappedImageDataEntryARM64X(
            MappedImage,
            dataDirectory,
            &Exceptions->DataDirectoryARM64X
            );

        if (!NT_SUCCESS(status))
            return status;

        status = PhMappedImageRvaToVa(
            MappedImage,
            Exceptions->DataDirectoryARM64X.VirtualAddress,
            &exceptionDirectory
            );

        if (!NT_SUCCESS(status))
            return status;

        __try
        {
            PhMappedImageProbe(MappedImage, exceptionDirectory, Exceptions->DataDirectoryARM64X.Size);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        // N.B. intentionally inverted
        switch (imageMachine)
        {
        //case IMAGE_FILE_MACHINE_AMD64:
        //    {
        //        exceptionEntrySize = sizeof(IMAGE_ARM64_RUNTIME_FUNCTION_ENTRY);
        //        exceptionTotal = Exceptions->DataDirectoryARM64X.Size / exceptionEntrySize;
        //    }
        //    break;
        case IMAGE_FILE_MACHINE_ARM64:
            {
                exceptionEntrySize = sizeof(IMAGE_RUNTIME_FUNCTION_ENTRY);
                exceptionTotal = Exceptions->DataDirectoryARM64X.Size / exceptionEntrySize;
            }
            break;
        default:
            return STATUS_NOT_SUPPORTED;
        }
    }
    else
    {
        status = PhMappedImageRvaToVa(
            MappedImage,
            dataDirectory->VirtualAddress,
            &exceptionDirectory
            );

        if (!NT_SUCCESS(status))
            return status;

        __try
        {
            PhMappedImageProbe(MappedImage, exceptionDirectory, dataDirectory->Size);
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        switch (imageMachine)
        {
        case IMAGE_FILE_MACHINE_AMD64:
        case IMAGE_FILE_MACHINE_IA64:
            {
                exceptionEntrySize = sizeof(IMAGE_RUNTIME_FUNCTION_ENTRY);
                exceptionTotal = dataDirectory->Size / exceptionEntrySize;
            }
            break;
        case IMAGE_FILE_MACHINE_ARMNT:
            {
                exceptionEntrySize = sizeof(IMAGE_ARM_RUNTIME_FUNCTION_ENTRY);
                exceptionTotal = dataDirectory->Size / exceptionEntrySize;
            }
            break;
        case IMAGE_FILE_MACHINE_ARM64:
            {
                exceptionEntrySize = sizeof(IMAGE_ARM64_RUNTIME_FUNCTION_ENTRY);
                exceptionTotal = dataDirectory->Size / exceptionEntrySize;
            }
            break;
        }
    }

    Exceptions->MappedImage = MappedImage;
    Exceptions->DataDirectory = dataDirectory;
    Exceptions->ExceptionDirectory = exceptionDirectory;

    // Allocate the number of exception entries.

    PhInitializeArray(&exceptionArray, exceptionEntrySize, exceptionTotal);

    // Add the exception entries into our buffer.

    for (ULONG i = 0; i < exceptionTotal; i++)
    {
        PVOID entry = PTR_ADD_OFFSET(exceptionDirectory, UInt32x32To64(i, exceptionEntrySize));

        PhAddItemArray(&exceptionArray, entry);
    }

    Exceptions->NumberOfEntries = (ULONG)exceptionArray.Count;
    Exceptions->ExceptionEntries = PhFinalArrayItems(&exceptionArray);

    return status;
}

/**
 * Gets mapped image volatile metadata.
 *
 * \param MappedImage The MappedImage parameter.
 * \param VolatileMetadata The VolatileMetadata parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageVolatileMetadata(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_VOLATILE_METADATA VolatileMetadata
    )
{
    NTSTATUS status;
    PIMAGE_VOLATILE_METADATA metadata;
    ULONG metadataAccessTotal = 0;
    ULONG metadataRangeTotal = 0;
    PH_ARRAY metadataAccessArray = { 0 };
    PH_ARRAY metadataRangeArray = { 0 };

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config32, config32->Size, VolatileMetadataPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config32->VolatileMetadataPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(
            MappedImage,
            config32->VolatileMetadataPointer,
            &metadata,
            NULL
            );

        if (!NT_SUCCESS(status))
            return status;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config64, config64->Size, VolatileMetadataPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config64->VolatileMetadataPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(
            MappedImage,
            (ULONG_PTR)config64->VolatileMetadataPointer,
            &metadata,
            NULL
            );

        if (!NT_SUCCESS(status))
            return status;
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (!metadata)
        return STATUS_INVALID_PARAMETER;

    __try
    {
        PhMappedImageProbe(MappedImage, metadata, sizeof(IMAGE_VOLATILE_METADATA));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (metadata->Size != sizeof(IMAGE_VOLATILE_METADATA))
        return STATUS_NOT_IMPLEMENTED;

    //USHORT metadataVersionMin = HIWORD(metadata->Version) & 0xff;
    //USHORT metadataVersionMax = LOWORD(metadata->Version) & 0xff;
    //if (metadataVersionMin != 2 && metadataVersionMax != 2)
    //    return STATUS_NOT_IMPLEMENTED;

    if (metadata->VolatileAccessTable && metadata->VolatileAccessTableSize)
    {
        PVOID volatileAccessTable;
        PIMAGE_VOLATILE_RVA_METADATA entry;

        status = PhMappedImageRvaToVa(
            MappedImage,
            metadata->VolatileAccessTable,
            &volatileAccessTable
            );

        if (!NT_SUCCESS(status))
            return status;

        if (volatileAccessTable)
        {
            ULONG count;
            ULONG i;

            count = metadata->VolatileAccessTableSize / sizeof(IMAGE_VOLATILE_RVA_METADATA);

            PhInitializeArray(&metadataAccessArray, sizeof(PH_IMAGE_VOLATILE_ENTRY), count);

            for (i = 0; i < count; i++)
            {
                entry = PTR_ADD_OFFSET(volatileAccessTable, UInt32x32To64(i, sizeof(IMAGE_VOLATILE_RVA_METADATA)));

                __try
                {
                    PhMappedImageProbe(MappedImage, entry, sizeof(IMAGE_VOLATILE_RVA_METADATA));
                }
                __except (EXCEPTION_EXECUTE_HANDLER)
                {
                    continue;
                }

                {
                    PH_IMAGE_VOLATILE_ENTRY volatileRvaEntry;

                    volatileRvaEntry.Rva = entry->Rva;
                    volatileRvaEntry.Size = 0;

                    PhAddItemArray(&metadataAccessArray, &volatileRvaEntry);
                }
            }

            metadataAccessTotal = (ULONG)metadataAccessArray.Count;
        }
    }

    if (metadata->VolatileInfoRangeTable && metadata->VolatileInfoRangeTableSize)
    {
        PVOID volatileRangeTable;
        PIMAGE_VOLATILE_RANGE_METADATA entry;

        status = PhMappedImageRvaToVa(
            MappedImage,
            metadata->VolatileInfoRangeTable,
            &volatileRangeTable
            );

        if (!NT_SUCCESS(status))
            return status;

        if (volatileRangeTable)
        {
            ULONG count;
            ULONG i;

            count = metadata->VolatileInfoRangeTableSize / sizeof(IMAGE_VOLATILE_RANGE_METADATA);

            PhInitializeArray(&metadataRangeArray, sizeof(PH_IMAGE_VOLATILE_ENTRY), count);

            for (i = 0; i < count; i++)
            {
                entry = PTR_ADD_OFFSET(volatileRangeTable, UInt32x32To64(i, sizeof(IMAGE_VOLATILE_RANGE_METADATA)));

                __try
                {
                    PhMappedImageProbe(MappedImage, entry, sizeof(IMAGE_VOLATILE_RANGE_METADATA));
                }
                __except (EXCEPTION_EXECUTE_HANDLER)
                {
                    continue;
                }

                {
                    PH_IMAGE_VOLATILE_ENTRY volatileRangeEntry;

                    volatileRangeEntry.Rva = entry->Rva;
                    volatileRangeEntry.Size = entry->Size;

                    PhAddItemArray(&metadataRangeArray, &volatileRangeEntry);
                }
            }

            metadataRangeTotal = (ULONG)metadataRangeArray.Count;
        }
    }

    VolatileMetadata->MappedImage = MappedImage;
    VolatileMetadata->VolatileMetadata = metadata;
    VolatileMetadata->NumberOfAccessEntries = metadataAccessTotal;
    VolatileMetadata->NumberOfRangeEntries = metadataRangeTotal;
    VolatileMetadata->AccessEntries = PhFinalArrayItems(&metadataAccessArray);
    VolatileMetadata->RangeEntries = PhFinalArrayItems(&metadataRangeArray);

    return status;
}

/**
 * Gets the lock prefix table from the load configuration directory.
 *
 * \param MappedImage The MappedImage parameter.
 * \param LockPrefix Receives the enumerated lock prefix entries. The caller must free the
 * \a Entries array with PhFree.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageLockPrefixTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_LOCK_PREFIX LockPrefix
    )
{
    NTSTATUS status;
    PVOID table;
    BOOLEAN image64;
    PH_ARRAY entryArray = { 0 };

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config32, config32->Size, LockPrefixTable))
            return STATUS_INVALID_VIEW_SIZE;
        if (config32->LockPrefixTable == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        image64 = FALSE;
        PhMappedImageVaToVa(MappedImage, config32->LockPrefixTable, &table, NULL);
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config64, config64->Size, LockPrefixTable))
            return STATUS_INVALID_VIEW_SIZE;
        if (config64->LockPrefixTable == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        image64 = TRUE;
        PhMappedImageVaToVa(MappedImage, (ULONG_PTR)config64->LockPrefixTable, &table, NULL);
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (!table)
        return STATUS_INVALID_PARAMETER;

    PhInitializeArray(&entryArray, sizeof(ULONGLONG), 1);

    for (;;)
    {
        ULONGLONG value;
        PVOID slot = PTR_ADD_OFFSET(table, UInt32x32To64((ULONG)entryArray.Count, image64 ? sizeof(ULONGLONG) : sizeof(ULONG)));

        __try
        {
            PhMappedImageProbe(MappedImage, slot, image64 ? sizeof(ULONGLONG) : sizeof(ULONG));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            break;
        }

        value = image64 ? *(PULONGLONG)slot : *(PULONG)slot;

        if (value == 0) // NULL-terminated list
            break;

        PhAddItemArray(&entryArray, &value);
    }

    LockPrefix->MappedImage = MappedImage;
    LockPrefix->NumberOfEntries = (ULONG)entryArray.Count;
    LockPrefix->Entries = PhFinalArrayItems(&entryArray);

    return STATUS_SUCCESS;
}

/**
 * Gets the enclave configuration and its import list from the load configuration directory.
 *
 * \param MappedImage The MappedImage parameter.
 * \param EnclaveConfig Receives the enclave configuration. The \a EnclaveConfig and \a Imports
 * pointers reference the mapped view and must not be freed.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageEnclaveConfig(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_ENCLAVE_CONFIG EnclaveConfig
    )
{
    NTSTATUS status;
    PVOID enclave;
    ULONG numberOfImports = 0;
    ULONG importList = 0;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config32, config32->Size, EnclaveConfigurationPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config32->EnclaveConfigurationPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(MappedImage, config32->EnclaveConfigurationPointer, &enclave, NULL);

        if (!NT_SUCCESS(status))
            return status;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config64, config64->Size, EnclaveConfigurationPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config64->EnclaveConfigurationPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(MappedImage, (ULONG_PTR)config64->EnclaveConfigurationPointer, &enclave, NULL);

        if (!NT_SUCCESS(status))
            return status;
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (!enclave)
        return STATUS_INVALID_PARAMETER;

    // The enclave configuration is identical between 32-bit and 64-bit images through the
    // ImportEntrySize field, so a single read covers both variants.

    __try
    {
        PhMappedImageProbe(MappedImage, enclave, RTL_SIZEOF_THROUGH_FIELD(IMAGE_ENCLAVE_CONFIG32, ImportEntrySize));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    numberOfImports = ((PIMAGE_ENCLAVE_CONFIG32)enclave)->NumberOfImports;
    importList = ((PIMAGE_ENCLAVE_CONFIG32)enclave)->ImportList;

    EnclaveConfig->MappedImage = MappedImage;
    EnclaveConfig->EnclaveConfig = enclave;
    EnclaveConfig->NumberOfImports = numberOfImports;
    EnclaveConfig->Imports = NULL;

    if (numberOfImports && importList)
    {
        PIMAGE_ENCLAVE_IMPORT imports = NULL;

        PhMappedImageRvaToVa(MappedImage, importList, &imports);

        if (imports)
        {
            __try
            {
                PhMappedImageProbe(MappedImage, imports, UInt32x32To64(numberOfImports, sizeof(IMAGE_ENCLAVE_IMPORT)));
                EnclaveConfig->Imports = imports;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                EnclaveConfig->NumberOfImports = 0;
            }
        }
        else
        {
            EnclaveConfig->NumberOfImports = 0;
        }
    }
    else
    {
        EnclaveConfig->NumberOfImports = 0;
    }

    return STATUS_SUCCESS;
}

/**
 * Resolves an ARM64EC/CHPE metadata table and validates the entry count against the mapped view.
 */
VOID PhpGetMappedImageChpeTable(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG TableRva,
    _In_ ULONG Count,
    _In_ SIZE_T EntrySize,
    _Out_ PVOID *Table,
    _Out_ PULONG NumberOfEntries
    )
{
    PVOID table;

    *Table = NULL;
    *NumberOfEntries = 0;

    if (TableRva == 0 || Count == 0)
        return;

    if (!NT_SUCCESS(PhMappedImageRvaToVa(MappedImage, TableRva, &table)))
        return;

    __try
    {
        PhMappedImageProbe(MappedImage, table, UInt32x32To64(Count, EntrySize));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return;
    }

    *Table = table;
    *NumberOfEntries = Count;
}

/**
 * Gets the CHPE (x86) or ARM64EC hybrid metadata and its tables from the load configuration directory.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Chpe Receives the hybrid metadata. The \a Metadata and table pointers reference the
 * mapped view and must not be freed.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageCHPE(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_CHPE Chpe
    )
{
    NTSTATUS status;
    PVOID metadata;

    memset(Chpe, 0, sizeof(PH_MAPPED_IMAGE_CHPE));

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config32, config32->Size, CHPEMetadataPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config32->CHPEMetadataPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(MappedImage, config32->CHPEMetadataPointer, &metadata, NULL);
        if (!NT_SUCCESS(status))
            return status;

        // The trailing CompilerIATPointer/WowA64RdtscFunctionPointer fields are version-gated, so
        // probe only the portion present in every version (callers gate on Version for the rest).
        __try
        {
            PhMappedImageProbe(MappedImage, metadata, RTL_SIZEOF_THROUGH_FIELD(IMAGE_CHPE_METADATA_X86, WowA64DispatchJumpFunctionPointer));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        {
            PIMAGE_CHPE_METADATA_X86 chpe32 = metadata;

            Chpe->MappedImage = MappedImage;
            Chpe->Metadata = metadata;
            Chpe->Version = chpe32->Version;
            Chpe->IsArm64ec = FALSE;

            PhpGetMappedImageChpeTable(
                MappedImage,
                chpe32->CHPECodeAddressRangeOffset,
                chpe32->CHPECodeAddressRangeCount,
                sizeof(IMAGE_CHPE_RANGE_ENTRY),
                (PVOID*)&Chpe->CodeRanges,
                &Chpe->NumberOfCodeRangeEntries
                );
        }
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;
        if (!RTL_CONTAINS_FIELD(config64, config64->Size, CHPEMetadataPointer))
            return STATUS_INVALID_VIEW_SIZE;
        if (config64->CHPEMetadataPointer == 0)
            return STATUS_INVALID_FILE_FOR_SECTION;

        status = PhMappedImageVaToVa(MappedImage, (ULONG_PTR)config64->CHPEMetadataPointer, &metadata, NULL);
        if (!NT_SUCCESS(status))
            return status;

        __try
        {
            PhMappedImageProbe(MappedImage, metadata, sizeof(IMAGE_ARM64EC_METADATA));
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            return GetExceptionCode();
        }

        {
            PIMAGE_ARM64EC_METADATA chpe64 = metadata;

            Chpe->MappedImage = MappedImage;
            Chpe->Metadata = metadata;
            Chpe->Version = chpe64->Version;
            Chpe->IsArm64ec = TRUE;

            PhpGetMappedImageChpeTable(
                MappedImage,
                chpe64->CodeMap,
                chpe64->CodeMapCount,
                sizeof(IMAGE_ARM64EC_CODE_MAP_ENTRY),
                (PVOID*)&Chpe->CodeMap,
                &Chpe->NumberOfCodeMapEntries
                );
            PhpGetMappedImageChpeTable(
                MappedImage,
                chpe64->CodeRangesToEntryPoints,
                chpe64->CodeRangesToEntryPointsCount,
                sizeof(IMAGE_ARM64EC_CODE_RANGE_ENTRY_POINT),
                (PVOID*)&Chpe->CodeRangesToEntryPoints,
                &Chpe->NumberOfCodeRangeEntryPoints
                );
            PhpGetMappedImageChpeTable(
                MappedImage,
                chpe64->RedirectionMetadata,
                chpe64->RedirectionMetadataCount,
                sizeof(IMAGE_ARM64EC_REDIRECTION_ENTRY),
                (PVOID*)&Chpe->RedirectionMetadata,
                &Chpe->NumberOfRedirectionEntries
                );
        }
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    return STATUS_SUCCESS;
}

/**
 * Gets the hot patch table of a hot patch image, its base images and its patch records.
 *
 * \param MappedImage The mapped image.
 * \param HotPatch Receives the hot patch information. Free it with PhFreeMappedImageHotPatch.
 * \return NTSTATUS Successful or errant status.
 * \remarks The table is accepted only if the kernel would accept it (RtlFindHotPatchInformation
 * and RtlValidateHotPatchBase). The kernel also checks patch source and target ranges against the
 * loaded base and patch images; those checks need the base image and are not made here.
 */
NTSTATUS PhGetMappedImageHotPatch(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_HOT_PATCH HotPatch
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY directory;
    USHORT machine;
    ULONG imageMachine;
    ULONG imageSize;
    ULONG tableOffset;
    BOOLEAN hybrid;
    PIMAGE_HOT_PATCH_INFO info;
    ULONG infoSize;
    PULONG baseList;
    ULONG recordSize;
    ULONG machines;
    PIMAGE_HOT_PATCH_BASE previousBase;
    PH_ARRAY baseArray;
    PH_ARRAY recordArray;

    memset(HotPatch, 0, sizeof(PH_MAPPED_IMAGE_HOT_PATCH));

    status = PhGetMappedImageDataDirectory(MappedImage, IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG, &directory);

    if (!NT_SUCCESS(status))
        return status;

    machine = MappedImage->NtHeaders->FileHeader.Machine;

    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        if (machine != IMAGE_FILE_MACHINE_I386)
            return STATUS_NOT_SUPPORTED;

        status = PhGetMappedImageLoadConfig32(MappedImage, &config32);

        if (!NT_SUCCESS(status))
            return status;
        // 32-bit images may declare the original 64 byte directory whatever the real size is.
        if (directory->Size != 64 && directory->Size != config32->Size)
            return STATUS_INVALID_IMAGE_FORMAT;
        if (!RTL_CONTAINS_FIELD(config32, config32->Size, HotPatchTableOffset))
            return STATUS_INVALID_VIEW_SIZE;

        tableOffset = config32->HotPatchTableOffset;
        imageSize = ((PIMAGE_OPTIONAL_HEADER32)&MappedImage->NtHeaders32->OptionalHeader)->SizeOfImage;
        imageMachine = IMAGE_HOT_PATCH_BASE_MACHINE_I386;
        hybrid = FALSE;
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        if (machine == IMAGE_FILE_MACHINE_AMD64)
            imageMachine = IMAGE_HOT_PATCH_BASE_MACHINE_AMD64;
        else if (machine == IMAGE_FILE_MACHINE_ARM64)
            imageMachine = IMAGE_HOT_PATCH_BASE_MACHINE_ARM64;
        else
            return STATUS_NOT_SUPPORTED;

        status = PhGetMappedImageLoadConfig64(MappedImage, &config64);

        if (!NT_SUCCESS(status))
            return status;
        if (directory->Size != config64->Size)
            return STATUS_INVALID_IMAGE_FORMAT;
        if (!RTL_CONTAINS_FIELD(config64, config64->Size, HotPatchTableOffset))
            return STATUS_INVALID_VIEW_SIZE;

        tableOffset = config64->HotPatchTableOffset;
        imageSize = ((PIMAGE_OPTIONAL_HEADER64)&MappedImage->NtHeaders->OptionalHeader)->SizeOfImage;
        hybrid = config64->CHPEMetadataPointer != 0;
    }
    else
    {
        return STATUS_INVALID_PARAMETER;
    }

    if (tableOffset == 0)
        return STATUS_INVALID_FILE_FOR_SECTION;
    if (tableOffset > imageSize || imageSize - tableOffset < RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, Size))
        return STATUS_INVALID_IMAGE_FORMAT;

    status = PhMappedImageRvaToVa(MappedImage, tableOffset, &info);

    if (!NT_SUCCESS(status))
        return status;
    if (!info)
        return STATUS_INVALID_PARAMETER;

    __try
    {
        PhMappedImageProbe(MappedImage, info, RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, Size));
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    switch (info->Version)
    {
    case 1:
        infoSize = RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, BaseImageCount);
        break;
    case 2:
        infoSize = RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, BufferOffset);
        break;
    case 3:
        infoSize = RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, ExtraPatchSize);
        break;
    case 4:
        infoSize = RTL_SIZEOF_THROUGH_FIELD(IMAGE_HOT_PATCH_INFO, Flags);
        break;
    default:
        return STATUS_UNKNOWN_REVISION;
    }

    if (info->Size < infoSize || info->Size > imageSize - tableOffset)
        return STATUS_INVALID_IMAGE_FORMAT;

    __try
    {
        PhMappedImageProbe(MappedImage, info, info->Size);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (info->SequenceNumber == 0 || info->BaseImageList == 0)
        return STATUS_INVALID_IMAGE_FORMAT;
    if (info->BaseImageCount > (MAXULONG - info->BaseImageList) / sizeof(ULONG))
        return STATUS_INVALID_IMAGE_FORMAT;
    if (info->BaseImageList + info->BaseImageCount * sizeof(ULONG) > info->Size)
        return STATUS_INVALID_IMAGE_FORMAT;

    if (hybrid)
    {
        if (info->BaseImageCount == 0)
            return STATUS_INVALID_IMAGE_FORMAT;
    }
    else if (info->BaseImageCount != 1)
    {
        return STATUS_INVALID_IMAGE_FORMAT;
    }

    if (info->Version >= 3)
    {
        if (info->ExtraPatchSize > MAXUSHORT)
            return STATUS_INVALID_IMAGE_FORMAT;

        recordSize = 2 + info->ExtraPatchSize;
    }
    else
    {
        recordSize = 2;
    }

    baseList = PTR_ADD_OFFSET(info, info->BaseImageList);
    machines = 0;
    previousBase = NULL;
    status = STATUS_INVALID_IMAGE_FORMAT;

    PhInitializeArray(&baseArray, sizeof(PIMAGE_HOT_PATCH_BASE), 3);
    PhInitializeArray(&recordArray, sizeof(PH_IMAGE_HOT_PATCH_RECORD), 16);

    for (ULONG i = 0; i < info->BaseImageCount; i++)
    {
        PIMAGE_HOT_PATCH_BASE base;
        ULONG baseMachine;
        PULONG patchTable;
        ULONG remaining;

        if (baseList[i] == 0 || (ULONG64)baseList[i] + sizeof(IMAGE_HOT_PATCH_BASE) > info->Size)
            goto CleanupExit;

        base = PTR_ADD_OFFSET(info, baseList[i]);

        if (base->Flags & IMAGE_HOT_PATCH_BASE_MACHINE_I386)
            baseMachine = IMAGE_HOT_PATCH_BASE_MACHINE_I386;
        else if (base->Flags & IMAGE_HOT_PATCH_BASE_MACHINE_AMD64)
            baseMachine = IMAGE_HOT_PATCH_BASE_MACHINE_AMD64;
        else
            baseMachine = base->Flags & IMAGE_HOT_PATCH_BASE_MACHINE_ARM64;

        if (hybrid)
        {
            if (baseMachine == 0 || FlagOn(machines, baseMachine))
                goto CleanupExit;

            machines |= baseMachine;
        }
        else if (baseMachine != 0 && baseMachine != imageMachine)
        {
            goto CleanupExit;
        }

        // The base images of a hybrid patch describe one original image.
        if (previousBase && (
            base->SequenceNumber != previousBase->SequenceNumber ||
            base->OriginalTimeDateStamp != previousBase->OriginalTimeDateStamp ||
            base->OriginalCheckSum != previousBase->OriginalCheckSum ||
            base->CodeIntegritySize != previousBase->CodeIntegritySize
            ))
        {
            goto CleanupExit;
        }

        previousBase = base;
        PhAddItemArray(&baseArray, &base);

        if (base->PatchTable == 0 || base->PatchTable >= info->Size)
            goto CleanupExit;

        patchTable = PTR_ADD_OFFSET(info, base->PatchTable);
        remaining = (ULONG)((info->Size - base->PatchTable) / sizeof(ULONG));

        while (TRUE)
        {
            ULONG chunk;
            ULONG type;
            ULONG count;

            if (remaining == 0)
                goto CleanupExit;

            chunk = *patchTable++;
            remaining--;

            if (chunk == 0)
                break;

            type = chunk & IMAGE_HOT_PATCH_CHUNK_TYPE;
            count = chunk & IMAGE_HOT_PATCH_CHUNK_SIZE;

            if (chunk & (IMAGE_HOT_PATCH_CHUNK_RESERVED | IMAGE_HOT_PATCH_CHUNK_OBLIGATORY))
                goto CleanupExit;
            if (!(chunk & IMAGE_HOT_PATCH_CHUNK_INVERSE) && type != IMAGE_HOT_PATCH_FUNCTION)
                goto CleanupExit;
            if (count > remaining / recordSize)
                goto CleanupExit;

            remaining -= count * recordSize;

            for (ULONG j = 0; j < count; j++)
            {
                PH_IMAGE_HOT_PATCH_RECORD record;

                if (type == IMAGE_HOT_PATCH_DYNAMIC_VALUE && patchTable[1] == MAXULONG)
                    goto CleanupExit;

                record.BaseIndex = i;
                record.Chunk = chunk;
                record.NumberOfValues = recordSize;
                record.Values = patchTable;
                PhAddItemArray(&recordArray, &record);

                patchTable += recordSize;
            }
        }
    }

    HotPatch->MappedImage = MappedImage;
    HotPatch->Info = info;
    HotPatch->InfoSize = infoSize;
    HotPatch->NumberOfBases = (ULONG)baseArray.Count;
    HotPatch->Bases = PhFinalArrayItems(&baseArray);
    HotPatch->NumberOfRecords = (ULONG)recordArray.Count;
    HotPatch->Records = PhFinalArrayItems(&recordArray);

    return STATUS_SUCCESS;

CleanupExit:
    PhDeleteArray(&baseArray);
    PhDeleteArray(&recordArray);

    return status;
}

/**
 * Frees the hot patch information returned by PhGetMappedImageHotPatch.
 *
 * \param HotPatch The hot patch information.
 */
VOID PhFreeMappedImageHotPatch(
    _In_ PPH_MAPPED_IMAGE_HOT_PATCH HotPatch
    )
{
    if (HotPatch->Bases)
    {
        PhFree(HotPatch->Bases);
        HotPatch->Bases = NULL;
    }

    if (HotPatch->Records)
    {
        PhFree(HotPatch->Records);
        HotPatch->Records = NULL;
    }

    HotPatch->NumberOfBases = 0;
    HotPatch->NumberOfRecords = 0;
}

static int __cdecl PhpCompareHotSwapEndpointNames(
    _In_ const void *Name1,
    _In_ const void *Name2
    )
{
    return strcmp(*(PCSTR *)Name1, *(PCSTR *)Name2);
}

/**
 * Gets the driver hot-swap (DriverProxy) endpoint table from the .shsept section.
 *
 * \param MappedImage The mapped image.
 * \param Endpoints Receives the endpoint table. Free it with PhFreeMappedImageHotSwapEndpoints.
 * \return NTSTATUS Successful or errant status.
 * \remarks The table is accepted only if the secure kernel would accept it
 * (SkmiValidateDriverProxyEndpointInfo): the entries fill the section exactly, their number
 * matches the header, and every name starts right after the machine-specific fields and is unique.
 * Callers pick the x64 or ARM64 entry layout from the image machine.
 */
NTSTATUS PhGetMappedImageHotSwapEndpoints(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS Endpoints
    )
{
    NTSTATUS status;
    PIMAGE_SECTION_HEADER section;
    PIMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2 header;
    ULONG sectionSize;
    ULONG nameOffset;
    ULONG offset;
    ULONG entryCapacity;
    PH_ARRAY entryArray;
    PCSTR *names;

    memset(Endpoints, 0, sizeof(PH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS));

    if (!(section = PhMappedImageSectionByName(MappedImage, L"" IMAGE_HOTSWAP_ENDPOINT_TABLE_SECTION, FALSE)))
        return STATUS_NOT_FOUND;

    switch (MappedImage->NtHeaders->FileHeader.Machine)
    {
    case IMAGE_FILE_MACHINE_AMD64:
        nameOffset = UFIELD_OFFSET(IMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2, Name);
        break;
    case IMAGE_FILE_MACHINE_ARM64:
        nameOffset = UFIELD_OFFSET(IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, Name);
        break;
    default:
        return STATUS_NOT_SUPPORTED;
    }

    // The secure kernel validates VirtualSize bytes of the loaded section. A file that backs
    // fewer of them cannot be walked the same way.
    sectionSize = section->Misc.VirtualSize;

    if (!FlagOn(MappedImage->Flags, PH_MAPPED_IMAGE_FLAG_SEC_IMAGE) && sectionSize > section->SizeOfRawData)
        return STATUS_INVALID_IMAGE_FORMAT;
    if (sectionSize < sizeof(IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2))
        return STATUS_INVALID_IMAGE_FORMAT;

    status = PhMappedImageRvaToVa(MappedImage, section->VirtualAddress, &header);

    if (!NT_SUCCESS(status))
        return status;
    if (!header)
        return STATUS_INVALID_PARAMETER;

    __try
    {
        PhMappedImageProbe(MappedImage, header, sectionSize);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    if (header->Common.Version != IMAGE_HOTSWAP_ENDPOINT_INFO_V2)
        return STATUS_UNKNOWN_REVISION;
    if (header->Common.Size < sizeof(IMAGE_HOTSWAP_ENDPOINT_INFO_HEADER_V2) || header->Common.Size > sectionSize)
        return STATUS_INVALID_IMAGE_FORMAT;
    if (header->Count == 0)
        return STATUS_INVALID_IMAGE_FORMAT;

    entryCapacity = (sectionSize - header->Common.Size) / sizeof(IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON);

    if (entryCapacity > header->Count)
        entryCapacity = header->Count;

    PhInitializeArray(&entryArray, sizeof(PH_IMAGE_HOTSWAP_ENDPOINT), entryCapacity);
    status = STATUS_INVALID_IMAGE_FORMAT;

    for (offset = header->Common.Size; offset < sectionSize; )
    {
        PIMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON entry;
        PH_IMAGE_HOTSWAP_ENDPOINT endpoint;
        PCSTR name;

        if (sectionSize - offset < sizeof(IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON))
            goto CleanupExit;

        entry = PTR_ADD_OFFSET(header, offset);

        if (
            entry->Size < sizeof(IMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON) ||
            entry->Size > sectionSize - offset ||
            entry->NameSize == 0 ||
            entry->NameOffset != nameOffset ||
            entry->NameOffset > entry->Size ||
            entry->NameSize > entry->Size - entry->NameOffset
            )
        {
            goto CleanupExit;
        }

        name = PTR_ADD_OFFSET(entry, entry->NameOffset);

        if (name[entry->NameSize - 1] != ANSI_NULL)
            goto CleanupExit;
        if (entryArray.Count == header->Count)
            goto CleanupExit;

        endpoint.Entry = entry;
        endpoint.Name = name;
        PhAddItemArray(&entryArray, &endpoint);

        offset += entry->Size;
    }

    if (entryArray.Count != header->Count)
        goto CleanupExit;

    names = PhAllocate(entryArray.Count * sizeof(PCSTR));

    for (SIZE_T i = 0; i < entryArray.Count; i++)
        names[i] = ((PPH_IMAGE_HOTSWAP_ENDPOINT)PhItemArray(&entryArray, i))->Name;

    qsort(names, entryArray.Count, sizeof(PCSTR), PhpCompareHotSwapEndpointNames);

    for (SIZE_T i = 1; i < entryArray.Count; i++)
    {
        if (strcmp(names[i], names[i - 1]) == 0)
        {
            PhFree(names);
            goto CleanupExit;
        }
    }

    PhFree(names);

    Endpoints->MappedImage = MappedImage;
    Endpoints->Header = header;
    Endpoints->NumberOfEntries = (ULONG)entryArray.Count;
    Endpoints->Entries = PhFinalArrayItems(&entryArray);

    return STATUS_SUCCESS;

CleanupExit:
    PhDeleteArray(&entryArray);

    return status;
}

/**
 * Frees the endpoint table returned by PhGetMappedImageHotSwapEndpoints.
 *
 * \param Endpoints The endpoint table.
 */
VOID PhFreeMappedImageHotSwapEndpoints(
    _In_ PPH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS Endpoints
    )
{
    if (Endpoints->Entries)
    {
        PhFree(Endpoints->Entries);
        Endpoints->Entries = NULL;
    }

    Endpoints->NumberOfEntries = 0;
}

/**
 * Maps PE image update hash data.
 *
 * \param HashContext The HashContext parameter.
 * \param Buffer The Buffer parameter.
 * \param BufferLength The BufferLength parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageUpdateHashData(
    _In_ PPH_HASH_CONTEXT HashContext,
    _In_ PVOID Buffer,
    _In_ ULONG64 BufferLength
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;

    __try
    {
#if defined(_WIN64)
        status = PhUpdateHash(HashContext, Buffer, (SIZE_T)BufferLength);
#else
        if (BufferLength >= ULONG_MAX)
        {
            PBYTE address;
            ULONG64 numberOfBytes;
            ULONG blockSize;

            // Chunk the data into smaller blocks when the buffer length
            // overflows the 32-bit SIZE_T length of the PhUpdateHash function.

            address = (PBYTE)Buffer;
            numberOfBytes = BufferLength;
            blockSize = PAGE_SIZE * 64;

            while (numberOfBytes != 0)
            {
                if (blockSize > numberOfBytes)
                    blockSize = (ULONG)numberOfBytes;

                status = PhUpdateHash(HashContext, address, blockSize);

                if (!NT_SUCCESS(status))
                    break;

                address += blockSize;
                numberOfBytes -= blockSize;
            }
        }
        else
        {
            status = PhUpdateHash(HashContext, Buffer, (SIZE_T)BufferLength);
        }
#endif
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

    return status;
}

typedef struct _PH_MAPPED_IMAGE_HASH_REGION
{
    ULONG64 Offset;
    ULONG64 Length;
} PH_MAPPED_IMAGE_HASH_REGION;

// WIN_CERTIFICATE header layout (wintrust.h) decoded locally to avoid the
// heavy wintrust.h dependency. The attribute certificate table is a packed
// array of these, each 8-byte (quadword) aligned. N.B. the security data
// directory's VirtualAddress is a file offset, not an RVA.
typedef struct _PH_WIN_CERTIFICATE_HEADER
{
    ULONG Length;            // dwLength: size of the whole entry incl. this header
    USHORT Revision;         // wRevision
    USHORT CertificateType;  // wCertificateType
    // BYTE bCertificate[] follows
} PH_WIN_CERTIFICATE_HEADER, *PPH_WIN_CERTIFICATE_HEADER;

/**
 * Enumerates the WIN_CERTIFICATE entries in the image security directory
 * (IMAGE_DIRECTORY_ENTRY_SECURITY).
 *
 * \param MappedImage The mapped image to inspect.
 * \param Security Receives the enumerated entries. Free with PhFreeMappedImageSecurity.
 * \return NTSTATUS Successful or errant status. STATUS_NOT_FOUND when the image has no
 * security directory.
 */
NTSTATUS PhGetMappedImageSecurity(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_MAPPED_IMAGE_SECURITY Security
    )
{
    NTSTATUS status;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PBYTE directoryBase;
    ULONG directorySize;
    ULONG offset;
    ULONG count;
    PPH_IMAGE_SECURITY_ENTRY entries = NULL;

    memset(Security, 0, sizeof(PH_MAPPED_IMAGE_SECURITY));

    status = PhGetMappedImageDataDirectory(
        MappedImage,
        IMAGE_DIRECTORY_ENTRY_SECURITY,
        &dataDirectory
        );

    if (!NT_SUCCESS(status))
        return status;

    if (dataDirectory->VirtualAddress == 0 || dataDirectory->Size == 0)
        return STATUS_NOT_FOUND;

    directorySize = dataDirectory->Size;

    // The security directory VirtualAddress is a file offset (not an RVA).

    directoryBase = PTR_ADD_OFFSET(MappedImage->ViewBase, dataDirectory->VirtualAddress);

    __try
    {
        PhMappedImageProbe(MappedImage, directoryBase, directorySize);
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        return GetExceptionCode();
    }

    // First count valid, in-bounds entries.
    count = 0;
    offset = 0;

    while (offset < directorySize)
    {
        PPH_WIN_CERTIFICATE_HEADER header;
        ULONG entryLength;

        if (directorySize - offset < sizeof(PH_WIN_CERTIFICATE_HEADER))
            break;

        header = (PPH_WIN_CERTIFICATE_HEADER)PTR_ADD_OFFSET(directoryBase, offset);
        entryLength = header->Length;

        if (entryLength < sizeof(PH_WIN_CERTIFICATE_HEADER))
            break;
        if (entryLength > directorySize - offset)
            break;

        count++;

        // Advance to the next 8-byte aligned entry.
        offset += ALIGN_UP_BY(entryLength, 8);
    }

    if (count == 0)
        return STATUS_NOT_FOUND;

    entries = PhAllocateSafe(count * sizeof(PH_IMAGE_SECURITY_ENTRY));
    if (!entries) return STATUS_NO_MEMORY;

    // Second pass: fill the entry array.

    count = 0;
    offset = 0;

    while (offset < directorySize)
    {
        PPH_WIN_CERTIFICATE_HEADER header;
        ULONG entryLength;

        if (directorySize - offset < sizeof(PH_WIN_CERTIFICATE_HEADER))
            break;

        header = (PPH_WIN_CERTIFICATE_HEADER)PTR_ADD_OFFSET(directoryBase, offset);
        entryLength = header->Length;

        if (entryLength < sizeof(PH_WIN_CERTIFICATE_HEADER))
            break;
        if (entryLength > directorySize - offset)
            break;

        entries[count].Revision = header->Revision;
        entries[count].CertificateType = header->CertificateType;
        entries[count].CertificateLength = entryLength - sizeof(PH_WIN_CERTIFICATE_HEADER);
        entries[count].Certificate = PTR_ADD_OFFSET(header, sizeof(PH_WIN_CERTIFICATE_HEADER));
        count++;

        offset += ALIGN_UP_BY(entryLength, 8);
    }

    Security->MappedImage = MappedImage;
    Security->DataDirectory = dataDirectory;
    Security->NumberOfEntries = count;
    Security->Entries = entries;

    return STATUS_SUCCESS;
}

/**
 * Frees the entries returned by PhGetMappedImageSecurity.
 *
 * \param Security The structure populated by PhGetMappedImageSecurity.
 */
VOID PhFreeMappedImageSecurity(
    _In_opt_ PPH_MAPPED_IMAGE_SECURITY Security
    )
{
    if (Security && Security->Entries)
    {
        PhFree(Security->Entries);
        Security->Entries = NULL;
        Security->NumberOfEntries = 0;
    }
}

/**
 * Gets mapped image authenticode hash.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Algorithm The Algorithm parameter.
 * \param Flags PH_GET_IMAGE_AUTHENTICODE_* flags (e.g. PH_GET_IMAGE_AUTHENTICODE_PADDED).
 * \param AuthenticodeHash The AuthenticodeHash parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageAuthenticodeHashEx(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _In_ ULONG Flags,
    _Out_ PPH_STRING* AuthenticodeHash
    )
{
    NTSTATUS status;
    PIMAGE_DOS_HEADER imageDosHeader;
    PPH_STRING hashString = NULL;
    ULONG imageChecksumOffset;
    ULONG imageSecurityOffset;
    ULONG imageSecurityAddress = 0;
    ULONG imageSecuritySize = 0;
    PH_MAPPED_IMAGE_HASH_REGION imageHashBlock[4] = { 0 };
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PH_HASH_CONTEXT hashContext;

    __try
    {
        imageDosHeader = (PIMAGE_DOS_HEADER)MappedImage->ViewBase;

        if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
        }
        else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
        }
        else
        {
            return STATUS_INVALID_IMAGE_FORMAT;
        }

        PhMappedImagePrefetch(MappedImage);

        if (NT_SUCCESS(PhGetMappedImageDataDirectory(MappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &dataDirectory)))
        {
            imageSecurityAddress = dataDirectory->VirtualAddress;
            imageSecuritySize = dataDirectory->Size;
        }

        // BaseAddress -> Checksum
        imageHashBlock[0].Offset = 0;
        imageHashBlock[0].Length = imageChecksumOffset;

        // Checksum -> Security directory
        imageHashBlock[1].Offset = imageChecksumOffset + RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);
        imageHashBlock[1].Length = imageSecurityOffset - imageHashBlock[1].Offset;

        if (imageSecurityAddress && imageSecuritySize)
        {
            // Security directory -> Certificate data
            imageHashBlock[2].Offset = UInt32Add32To64(imageSecurityOffset, sizeof(IMAGE_DATA_DIRECTORY));
            imageHashBlock[2].Length = imageSecurityAddress - imageHashBlock[2].Offset;

            // Certificate data -> End of file
            imageHashBlock[3].Offset = UInt32Add32To64(imageSecurityAddress, imageSecuritySize);
            imageHashBlock[3].Length = MappedImage->ViewSize - imageHashBlock[3].Offset;
        }
        else
        {
            // Security directory -> End of file
            imageHashBlock[2].Offset = UInt32Add32To64(imageSecurityOffset, sizeof(IMAGE_DATA_DIRECTORY));
            imageHashBlock[2].Length = MappedImage->ViewSize - imageHashBlock[2].Offset;
        }

        status = PhInitializeHash(&hashContext, Algorithm);

        if (!NT_SUCCESS(status))
            return status;

        for (ULONG i = 0; i < RTL_NUMBER_OF(imageHashBlock); i++)
        {
            if (imageHashBlock[i].Length)
            {
                status = PhMappedImageUpdateHashData(
                    &hashContext,
                    PTR_ADD_OFFSET(MappedImage->ViewBase, imageHashBlock[i].Offset),
                    imageHashBlock[i].Length
                    );

                if (!NT_SUCCESS(status))
                    break;
            }
        }

        // Append zero bytes to the hash stream to align the file size to 8 bytes
        // when either security directory field is zero, matching the Windows PE
        // SIP. Use the same condition as the region selection above. (dmex)
        if (NT_SUCCESS(status) &&
            FlagOn(Flags, PH_GET_IMAGE_AUTHENTICODE_PADDED) &&
            (!imageSecurityAddress || !imageSecuritySize))
        {
            ULONG padding = (8 - (ULONG)(MappedImage->ViewSize & 7)) & 7;

            if (padding)
            {
                UCHAR zeros[8] = { 0 };

                status = PhMappedImageUpdateHashData(&hashContext, zeros, padding);
            }
        }

        if (NT_SUCCESS(status))
        {
            ULONG hashLength = PH_HASH_SHA256_LENGTH;
            UCHAR hash[PH_HASH_SHA256_LENGTH];

            status = PhFinalHash(&hashContext, hash, hashLength, &hashLength);

            if (NT_SUCCESS(status))
            {
                hashString = PhBufferToHexString(hash, hashLength);
            }
        }

        if (NT_SUCCESS(status))
        {
            *AuthenticodeHash = hashString;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

    return status;
}

/**
 * Gets mapped image authenticode hash.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Algorithm The Algorithm parameter.
 * \param AuthenticodeHash The AuthenticodeHash parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageAuthenticodeHash(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _Out_ PPH_STRING* AuthenticodeHash
    )
{
    return PhGetMappedImageAuthenticodeHashEx(MappedImage, Algorithm, 0, AuthenticodeHash);
}

/**
 * Gets mapped image authenticode legacy.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Algorithm The Algorithm parameter.
 * \param AuthenticodeHash The AuthenticodeHash parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageAuthenticodeLegacy(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _Out_ PPH_STRING* AuthenticodeHash
    )
{
    NTSTATUS status;
    PIMAGE_DOS_HEADER imageDosHeader;
    PPH_STRING hashString = NULL;
    ULONG64 offset = 0;
    ULONG imageChecksumOffset;
    ULONG imageSecurityOffset;
    ULONG directoryAddress = 0;
    ULONG directorySize = 0;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PH_HASH_CONTEXT hashContext;

    __try
    {
        imageDosHeader = (PIMAGE_DOS_HEADER)MappedImage->ViewBase;

        if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
        }
        else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
        }
        else
        {
            return STATUS_INVALID_IMAGE_FORMAT;
        }

        PhMappedImagePrefetch(MappedImage);

        if (NT_SUCCESS(PhGetMappedImageDataDirectory(MappedImage, IMAGE_DIRECTORY_ENTRY_SECURITY, &dataDirectory)))
        {
            directoryAddress = dataDirectory->VirtualAddress;
            directorySize = dataDirectory->Size;
        }

        status = PhInitializeHash(&hashContext, Algorithm);

        if (!NT_SUCCESS(status))
            return status;

        while (offset < imageChecksumOffset)
        {
            if (!NT_SUCCESS(status = PhUpdateHash(&hashContext, PTR_ADD_OFFSET(MappedImage->ViewBase, offset), sizeof(BYTE))))
                break;

            offset++;
        }

        if (NT_SUCCESS(status))
        {
            offset += RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);

            while (offset < imageSecurityOffset)
            {
                if (!NT_SUCCESS(status = PhUpdateHash(&hashContext, PTR_ADD_OFFSET(MappedImage->ViewBase, offset), sizeof(BYTE))))
                    break;

                offset++;
            }
        }

        if (NT_SUCCESS(status))
        {
            offset += sizeof(IMAGE_DATA_DIRECTORY);

            while (offset < directoryAddress)
            {
                if (!NT_SUCCESS(status = PhUpdateHash(&hashContext, PTR_ADD_OFFSET(MappedImage->ViewBase, offset), sizeof(BYTE))))
                    break;

                offset++;
            }
        }

        if (NT_SUCCESS(status))
        {
            offset += directorySize;

            while (offset < MappedImage->ViewSize)
            {
                if (!NT_SUCCESS(status = PhUpdateHash(&hashContext, PTR_ADD_OFFSET(MappedImage->ViewBase, offset), sizeof(BYTE))))
                    break;

                offset++;
            }
        }

        if (NT_SUCCESS(status))
        {
            ULONG hashLength = PH_HASH_SHA256_LENGTH;
            UCHAR hash[PH_HASH_SHA256_LENGTH];

            status = PhFinalHash(&hashContext, hash, hashLength, &hashLength);

            if (NT_SUCCESS(status))
            {
                hashString = PhBufferToHexString(hash, hashLength);
            }
        }

        if (NT_SUCCESS(status))
        {
            *AuthenticodeHash = hashString;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

    return status;
}

/**
 * Gets mapped image wdac hash.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Algorithm The Algorithm parameter.
 * \param WdacHash The WdacHash parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageWdacHash(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PH_HASH_ALGORITHM Algorithm,
    _Out_ PPH_STRING* WdacHash
    )
{
    NTSTATUS status;
    PIMAGE_DOS_HEADER imageDosHeader;
    PPH_STRING hashString = NULL;
    ULONG offset = 0;
    ULONG imageChecksumOffset;
    ULONG imageSecurityOffset;
    ULONG imageSizeOfHeaders;
    PH_HASH_CONTEXT hashContext;

    __try
    {
        imageDosHeader = (PIMAGE_DOS_HEADER)MappedImage->ViewBase;

        if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS32, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
            imageSizeOfHeaders = ((PIMAGE_OPTIONAL_HEADER32)&MappedImage->NtHeaders32->OptionalHeader)->SizeOfHeaders;
        }
        else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
        {
            imageChecksumOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.CheckSum);
            imageSecurityOffset = imageDosHeader->e_lfanew + UFIELD_OFFSET(IMAGE_NT_HEADERS64, OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY]);
            imageSizeOfHeaders = ((PIMAGE_OPTIONAL_HEADER64)&MappedImage->NtHeaders->OptionalHeader)->SizeOfHeaders;
        }
        else
        {
            return STATUS_INVALID_IMAGE_FORMAT;
        }

        status = PhInitializeHash(&hashContext, Algorithm);

        if (!NT_SUCCESS(status))
            return status;

        while (offset < PAGE_SIZE)
        {
            if (offset == imageChecksumOffset)
                offset += RTL_FIELD_SIZE(IMAGE_OPTIONAL_HEADER, CheckSum);
            if (offset == imageSecurityOffset)
                offset += sizeof(IMAGE_DATA_DIRECTORY);
            if (offset >= imageSizeOfHeaders)
                break;

            {
                ULONG end = min(PAGE_SIZE, imageSizeOfHeaders);

                if (imageChecksumOffset > offset && imageChecksumOffset < end)
                    end = imageChecksumOffset;
                if (imageSecurityOffset > offset && imageSecurityOffset < end)
                    end = imageSecurityOffset;

                // The original loop hashes one byte after a skip, even if the
                // skip crosses PAGE_SIZE. Retain that behavior for malformed headers.

                if (end <= offset)
                {
                    end = offset + 1;
                }

                status = PhMappedImageUpdateHashData(
                    &hashContext,
                    PTR_ADD_OFFSET(MappedImage->ViewBase, offset),
                    end - offset
                    );

                if (!NT_SUCCESS(status))
                    break;

                offset = end;
            }
        }

        if (NT_SUCCESS(status))
        {
            if (offset < PAGE_SIZE)
            {
                ULONG paddingLength;
                PVOID paddingBuffer;

                paddingLength = PAGE_SIZE - offset;
                paddingBuffer = PhAllocateZeroSafe(paddingLength);
                if (!paddingBuffer) return STATUS_NO_MEMORY;

                status = PhUpdateHash(&hashContext, paddingBuffer, paddingLength);
                PhFree(paddingBuffer);
            }
        }

        if (NT_SUCCESS(status))
        {
            ULONG hashLength = PH_HASH_SHA256_LENGTH;
            UCHAR hash[PH_HASH_SHA256_LENGTH];

            status = PhFinalHash(&hashContext, hash, hashLength, &hashLength);

            if (NT_SUCCESS(status))
            {
                hashString = PhBufferToHexString(hash, hashLength);
            }
        }

        if (NT_SUCCESS(status))
        {
            *WdacHash = hashString;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

    return status;
}

/**
 * Gets mapped image entropy.
 *
 * \param MappedImage The MappedImage parameter.
 * \param ImageEntropy The ImageEntropy parameter.
 * \param ImageMean The ImageMean parameter.
 * \param ImageVariance The ImageVariance parameter.
 * \return BOOLEAN TRUE if successful; otherwise, FALSE.
 */
BOOLEAN PhGetMappedImageEntropy(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PFLOAT ImageEntropy,
    _Out_ PFLOAT ImageMean,
    _Out_ PFLOAT ImageVariance
    )
{
    BOOLEAN status = FALSE;

    __try
    {
        status = PhCalculateEntropy(
            MappedImage->ViewBase,
            MappedImage->ViewSize,
            ImageEntropy,
            ImageMean,
            ImageVariance
            );
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = FALSE;
    }

    return status;
}

/**
 * Gets mapped image chpeversion.
 *
 * \param MappedImage The MappedImage parameter.
 * \return ULONG The requested value.
 */
ULONG PhGetMappedImageCHPEVersion(
    _In_ PPH_MAPPED_IMAGE MappedImage
    )
{
    if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY32 config32;

        if (
            NT_SUCCESS(PhGetMappedImageLoadConfig32(MappedImage, &config32)) &&
            RTL_CONTAINS_FIELD(config32, config32->Size, CHPEMetadataPointer) &&
            config32->CHPEMetadataPointer
            )
        {
            PIMAGE_CHPE_METADATA_X86 chpe32;

            if (NT_SUCCESS(PhMappedImageVaToVa(MappedImage, (ULONG_PTR)config32->CHPEMetadataPointer, &chpe32, NULL)))
            {
                return chpe32->Version;
            }
        }
    }
    else if (MappedImage->Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC)
    {
        PIMAGE_LOAD_CONFIG_DIRECTORY64 config64;

        if (
            NT_SUCCESS(PhGetMappedImageLoadConfig64(MappedImage, &config64)) &&
            RTL_CONTAINS_FIELD(config64, config64->Size, CHPEMetadataPointer) &&
            config64->CHPEMetadataPointer
            )
        {
            PIMAGE_ARM64EC_METADATA chpe64;

            if (NT_SUCCESS(PhMappedImageVaToVa(MappedImage, (ULONG_PTR)config64->CHPEMetadataPointer, &chpe64, NULL)))
            {
                return chpe64->Version;
            }
        }
    }

    return 0;
}

/**
 * Maps ETW TraceLogging provider blobs.
 *
 * \param Address The Address parameter.
 * \param EndAddress The EndAddress parameter.
 * \param Providers The Providers parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageParseTlgProviderBlob(
    _Inout_ PVOID* Address,
    _In_ PVOID EndAddress,
    _Inout_ PPH_ARRAY Providers
    )
{
    USHORT remaining;
    PVOID blockEnd;
    PH_TLG_PROVIDER_META meta;

    RtlZeroMemory(&meta, sizeof(PH_TLG_PROVIDER_META));

    if (!PhPtrReadBytes(Address, EndAddress, &remaining, sizeof(remaining)))
        return STATUS_INVALID_VIEW_SIZE;

    if (remaining == 0)
        return STATUS_SUCCESS;

    blockEnd = *Address;
    if (!PhPtrAdvance(&blockEnd, EndAddress, (SIZE_T)remaining - 2)) // -2 for the size field itself often accounted for
        return STATUS_INVALID_VIEW_SIZE;

    // Name
    if (!PhPtrReadUtf8Z(Address, blockEnd, &meta.Name, &meta.NameLength))
    {
        *Address = (PUCHAR)blockEnd;
        return STATUS_SUCCESS; // Skip invalid provider
    }

    // Optional Group GUID Chunk
    if ((PUCHAR)*Address < (PUCHAR)blockEnd)
    {
        USHORT chunkSize = 0;

        if (PhPtrReadBytes(
            Address,
            blockEnd,
            &chunkSize,
            sizeof(chunkSize)
            ))
        {
            if (chunkSize > 0 && (PUCHAR)*Address < (PUCHAR)blockEnd)
            {
                UCHAR traitType = 0;

                if (PhPtrReadBytes(
                    Address,
                    blockEnd,
                    &traitType,
                    sizeof(traitType)
                    ))
                {
                    if (traitType == _TlgOptionGroup)
                    {
                        PhPtrReadBytes(
                            Address,
                            blockEnd,
                            &meta.ProviderGroupGuid,
                            sizeof(meta.ProviderGroupGuid)
                            );
                    }
                }
            }
        }
    }

    PhAddItemArray(Providers, &meta);
    *Address = (PUCHAR)blockEnd;

    return STATUS_SUCCESS;
}

/**
 * Maps ETW TraceLogging provider3 blobs.
 *
 * \param Address The Address parameter.
 * \param EndAddress The EndAddress parameter.
 * \param Providers The Providers parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageParseTlgProvider3Blob(
    _Inout_ PUCHAR* Address,
    _In_ PVOID EndAddress,
    _Inout_ PPH_ARRAY Providers
    )
{
    GUID providerId;
    USHORT remainingSize;
    PVOID blockEnd;
    PH_TLG_PROVIDER_META meta;

    RtlZeroMemory(&meta, sizeof(PH_TLG_PROVIDER_META));

    if (!PhPtrReadBytes(Address, EndAddress, &providerId, sizeof(providerId)))
        return STATUS_INVALID_VIEW_SIZE;

    meta.ProviderGuid = providerId;

    if (!PhPtrReadBytes(Address, EndAddress, &remainingSize, sizeof(remainingSize)))
        return STATUS_INVALID_VIEW_SIZE;

    if (remainingSize == 0)
    {
        PhAddItemArray(Providers, &meta);
        return STATUS_SUCCESS;
    }

    blockEnd = *Address;
    if (!PhPtrAdvance(&blockEnd, EndAddress, (SIZE_T)remainingSize - 2))
        return STATUS_INVALID_VIEW_SIZE;

    // Name
    if (!PhPtrReadUtf8Z(Address, blockEnd, &meta.Name, &meta.NameLength))
    {
        *Address = (PUCHAR)blockEnd;
        PhAddItemArray(Providers, &meta);
        return STATUS_SUCCESS;
    }

    // Optional Traits (Group GUID)
    while (*Address < (PUCHAR)blockEnd)
    {
        USHORT chunkSize = 0;

        if (!PhPtrReadBytes(Address, blockEnd, &chunkSize, sizeof(chunkSize)))
            break;

        if (chunkSize < 2)
            continue; // Should not happen in valid TLG

        // Peek trait type
        if (*Address < (PUCHAR)blockEnd)
        {
            UCHAR traitType = **Address; // Peek
            if (traitType == _TlgOptionGroup)
            {
                // Consume type
                PhPtrAdvance(Address, blockEnd, 1);
                // Read GUID
                PhPtrReadBytes(Address, blockEnd, &meta.ProviderGroupGuid, sizeof(meta.ProviderGroupGuid));
            }
            else
            {
                // Skip unknown chunk payload
                PhPtrAdvance(Address, blockEnd, (SIZE_T)chunkSize - 2); // -2 for size
            }
        }
    }

    PhAddItemArray(Providers, &meta);
    *Address = (PUCHAR)blockEnd;

    return STATUS_SUCCESS;
}

/**
 * Maps ETW TraceLogging event blobs.
 *
 * \param BlobType The BlobType parameter.
 * \param HeaderStart The HeaderStart parameter.
 * \param Address The Address parameter.
 * \param End The End parameter.
 * \param Events The Events parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageParseTlgEventBlob(
    _In_ UCHAR BlobType,
    _In_ PUCHAR HeaderStart,
    _Inout_ PUCHAR* Address,
    _In_ PVOID End,
    _Inout_ PPH_ARRAY Events
    )
{
    PH_TLG_EVENT_META meta;
    USHORT remaining;
    PVOID blockEnd;

    RtlZeroMemory(&meta, sizeof(meta));

    // 1. Read Header based on version
    if (BlobType == TLG_BLOB_EVENT_V2)
    {
        meta.EventId = 0; // Not implicit in offset
        if (!PhPtrReadBytes(Address, End, &meta.Channel, sizeof(meta.Channel))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Level, sizeof(meta.Level))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Opcode, sizeof(meta.Opcode))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Keyword, sizeof(meta.Keyword))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &remaining, sizeof(remaining))) return STATUS_INVALID_VIEW_SIZE;
    }
    else if (BlobType == TLG_BLOB_EVENT2)
    {
        USHORT task;
        meta.EventId = (ULONG)(*Address - HeaderStart); // Approximate offset ID
        if (!PhPtrReadBytes(Address, End, &meta.Level, sizeof(meta.Level))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Opcode, sizeof(meta.Opcode))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &task, sizeof(task))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Keyword, sizeof(meta.Keyword))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &remaining, sizeof(remaining))) return STATUS_INVALID_VIEW_SIZE;
        meta.Channel = 11; // Default
    }
    else // Type 3 (TLG_BLOB_EVENT)
    {
        meta.EventId = (ULONG)(*Address - HeaderStart);
        if (!PhPtrReadBytes(Address, End, &meta.Channel, sizeof(meta.Channel))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Level, sizeof(meta.Level))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Opcode, sizeof(meta.Opcode))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &meta.Keyword, sizeof(meta.Keyword))) return STATUS_INVALID_VIEW_SIZE;
        if (!PhPtrReadBytes(Address, End, &remaining, sizeof(remaining))) return STATUS_INVALID_VIEW_SIZE;
    }

    if (remaining == 0)
    {
        PhAddItemArray(Events, &meta);
        return STATUS_SUCCESS;
    }

    // 2. Determine Block Boundaries
    blockEnd = *Address;
    if (!PhPtrAdvance(&blockEnd, End, (SIZE_T)remaining - 2))
        return STATUS_INVALID_VIEW_SIZE;

    // 3. Skip Extensions (Tags)
    if (*Address < (PUCHAR)blockEnd)
    {
        if (!PhpSkipTlgExtensions(Address, blockEnd))
            return STATUS_INVALID_VIEW_SIZE;
    }

    // 4. Read Name
    if (*Address < (PUCHAR)blockEnd)
    {
        if (!PhPtrReadUtf8Z(Address, blockEnd, &meta.Name, &meta.NameLength))
        {
            // Name read failed, just consume block and add what we have
            *Address = (PUCHAR)blockEnd;
            PhAddItemArray(Events, &meta);
            return STATUS_SUCCESS;
        }
    }

    // 5. Skip Fields to validate format
    while (*Address < (PUCHAR)blockEnd)
    {
        PCHAR fieldName;
        SIZE_T fieldNameLen;
        UCHAR inType;

        // Field Name
        if (!PhPtrReadUtf8Z(Address, blockEnd, &fieldName, &fieldNameLen))
            break;
        if (!PhPtrReadBytes(Address, blockEnd, &inType, sizeof(inType)))
            break;

        // OutType + Tags
        if (inType & 0x80)
        {
            UCHAR outType;

            if (!PhPtrReadBytes(Address, blockEnd, &outType, sizeof(outType)))
                break;

            if (outType & 0x80)
            {
                if (!PhpSkipTlgExtensions(Address, blockEnd))
                    break;
            }
        }

        // Value Count
        if (inType & 0x20)
        {
            USHORT valCount;
            if (!PhPtrReadBytes(Address, blockEnd, &valCount, sizeof(valCount))) break;
        }

        // Custom Type Info
        if ((inType & (0x20 | 0x40)) == (0x20 | 0x40))
        {
            USHORT typeLen;
            if (PhPtrReadBytes(Address, blockEnd, &typeLen, sizeof(typeLen)))
            {
                PhPtrAdvance(Address, blockEnd, typeLen);
            }
        }
    }

    *Address = (PUCHAR)blockEnd;
    PhAddItemArray(Events, &meta);
    return STATUS_SUCCESS;
}

/**
 * Maps ETW TraceLogging blocks.
 *
 * \param ViewBase The ViewBase parameter.
 * \param ViewSize The ViewSize parameter.
 * \param HeaderPtr The HeaderPtr parameter.
 * \param NextScan The NextScan parameter.
 * \param Providers The Providers parameter.
 * \param Events The Events parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhMappedImageParseTraceLoggingBlock(
    _In_ PVOID ViewBase,
    _In_ SIZE_T ViewSize,
    _Inout_ PUCHAR HeaderPtr,
    _Out_ PUCHAR* NextScan,
    _Inout_ PPH_ARRAY Providers,
    _Inout_ PPH_ARRAY Events
    )
{
    NTSTATUS status;
    PH_TLG_HEADER header;
    PVOID end;
    PUCHAR p;

    end = RTL_PTR_ADD(ViewBase, ViewSize);
    p = HeaderPtr;

    //
    // Validate Header
    //

    if (!PhPtrReadBytes((PVOID*)&p, end, &header, sizeof(header)))
        return STATUS_INVALID_VIEW_SIZE;

    if (!RtlEqualMemory(header.Signature, TLG_SIGNATURE, 4) || header.Magic != _tlg_MetadataMagic)
        return STATUS_INVALID_IMAGE_FORMAT;

    //
    // Parse GUIDs
    //

    for (;;)
    {
        UCHAR blobType = 0;

        if (!PhPtrReadBytes((PVOID*)&p, end, &blobType, sizeof(blobType)))
            return STATUS_INVALID_VIEW_SIZE;

        if (blobType == TLG_BLOB_END)
            break;

        switch (blobType)
        {
        case TLG_BLOB_PROVIDER:
            status = PhMappedImageParseTlgProviderBlob(&p, end, Providers);
            break;
        case TLG_BLOB_PROVIDER3:
            status = PhMappedImageParseTlgProvider3Blob(&p, end, Providers);
            break;
        case TLG_BLOB_EVENT:
        case _TlgBlobEvent2:
        case TLG_BLOB_EVENT_V2:
            status = PhMappedImageParseTlgEventBlob(blobType, HeaderPtr, &p, end, Events);
            break;
        default:
            status = STATUS_NOT_SUPPORTED;
            break;
        }

        if (!NT_SUCCESS(status))
            return status;
    }

    *NextScan = HeaderPtr + 4;
    return STATUS_SUCCESS;
}

/**
 * Gets mapped image trace logging.
 *
 * \param MappedImage The MappedImage parameter.
 * \param Providers The Providers parameter.
 * \param Events The Events parameter.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetMappedImageTraceLogging(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _Out_ PPH_ARRAY Providers,
    _Out_ PPH_ARRAY Events
    )
{
    NTSTATUS status;
    PVOID baseAddress;
    PVOID endAddress;

    baseAddress = MappedImage->ViewBase;
    endAddress = RTL_PTR_ADD(baseAddress, MappedImage->ViewSize);

    // Try to find the tracelogging data via POGO
    // since it contains the exact offset.

    if (!NT_SUCCESS(PhGetMappedImagePogoEntryByName(
        MappedImage,
        "_tlg_SegMetadata_Begin",
        NULL,
        &baseAddress
        )))
    {
        // Fallback to image scan
        baseAddress = MappedImage->ViewBase;
    }

    PhInitializeArray(Providers, sizeof(PH_TLG_PROVIDER_META), 8);
    PhInitializeArray(Events, sizeof(PH_TLG_EVENT_META), 16);

    //
    // Scan for "ETW0" signature
    //

    while (
        (ULONG_PTR)baseAddress <= (ULONG_PTR)endAddress &&
        (ULONG_PTR)endAddress - (ULONG_PTR)baseAddress >= sizeof(BYTE[4])
        )
    {
        if (
            ((PUCHAR)baseAddress)[0] == 'E' &&
            ((PUCHAR)baseAddress)[1] == 'T' &&
            ((PUCHAR)baseAddress)[2] == 'W' &&
            ((PUCHAR)baseAddress)[3] == '0'
            )
        {
            PUCHAR nextScan = NULL;

            status = PhMappedImageParseTraceLoggingBlock(
                MappedImage->ViewBase,
                MappedImage->ViewSize,
                baseAddress,
                &nextScan,
                Providers,
                Events
                );

            if (NT_SUCCESS(status) && nextScan)
            {
                baseAddress = nextScan;
                continue;
            }

            // If parsing failed, just step over the signature and keep searching
        }

        baseAddress = PTR_ADD_OFFSET(baseAddress, sizeof(BYTE));
    }

    return STATUS_SUCCESS;
}
