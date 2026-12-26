/*
 * Memory Manager Support functions
 *
 * This file is part of System Informer.
 */

#ifndef _NTMMAPI_H
#define _NTMMAPI_H

typedef struct _IO_STATUS_BLOCK* PIO_STATUS_BLOCK;

//
// Memory Protection Constants
//

#define PAGE_NOACCESS                   0x01 // Disables all access to the committed region of pages. An attempt to read from, write to, or execute the committed region results in an access violation.
#define PAGE_READONLY                   0x02 // Enables read-only access to the committed region of pages. An attempt to write or execute the committed region results in an access violation.
#define PAGE_READWRITE                  0x04 // Enables read-only or read/write access to the committed region of pages.
#define PAGE_WRITECOPY                  0x08 // Enables read-only or copy-on-write access to a mapped view of a file mapping object.
#define PAGE_EXECUTE                    0x10 // Enables execute access to the committed region of pages. An attempt to write to the committed region results in an access violation.
#define PAGE_EXECUTE_READ               0x20 // Enables execute or read-only access to the committed region of pages. An attempt to write to the committed region results in an access violation.
#define PAGE_EXECUTE_READWRITE          0x40 // Enables execute, read-only, or read/write access to the committed region of pages.
#define PAGE_EXECUTE_WRITECOPY          0x80 // Enables execute, read-only, or copy-on-write access to a mapped view of a file mapping object.
#define PAGE_GUARD                     0x100 // Pages in the region become guard pages. Any attempt to access a guard page causes the system to raise a STATUS_GUARD_PAGE_VIOLATION exception.
#define PAGE_NOCACHE                   0x200 // Sets all pages to be non-cachable. Applications should not use this attribute. Using interlocked functions with memory that is mapped with SEC_NOCACHE can result in an EXCEPTION_ILLEGAL_INSTRUCTION exception.
#define PAGE_WRITECOMBINE              0x400 // Sets all pages to be write-combined. Applications should not use this attribute. Using interlocked functions with memory that is mapped with SEC_NOCACHE can result in an EXCEPTION_ILLEGAL_INSTRUCTION exception.

#define PAGE_GRAPHICS_NOACCESS          0x0800  // Disables all GPU access to the region.
#define PAGE_GRAPHICS_READONLY          0x1000  // Enables read-only GPU access to the region.
#define PAGE_GRAPHICS_READWRITE         0x2000  // Enables read/write GPU access to the region.
#define PAGE_GRAPHICS_EXECUTE           0x4000  // Enables execute GPU access to the region.
#define PAGE_GRAPHICS_EXECUTE_READ      0x8000  // Enables execute or read-only GPU access to the region.
#define PAGE_GRAPHICS_EXECUTE_READWRITE 0x10000 // Enables execute, read-only, or read/write GPU access to the region.
#define PAGE_GRAPHICS_COHERENT          0x20000 // GPU access to the region is cache-coherent with the CPU.
#define PAGE_GRAPHICS_NOCACHE           0x40000 // GPU access to the region is non-cached.

#define PAGE_REVERT_TO_FILE_MAP     0x80000000 // Pages in the region can revert modified copy-on-write pages to the original unmodified page when using the mapped view of a file mapping object.
#define PAGE_ENCLAVE_THREAD_CONTROL 0x80000000 // Pages in the region contain a thread control structure (TCS) from the Intel Software Guard Extensions programming model.
#define PAGE_TARGETS_NO_UPDATE      0x40000000 // Pages in the region will not update the CFG bitmap when the protection changes. The default behavior for VirtualProtect is to mark all locations as valid call targets for CFG.
#define PAGE_TARGETS_INVALID        0x40000000 // Pages in the region are excluded from the CFG bitmap as valid targets. Any indirect call to locations in those pages will terminate the process using the __fastfail intrinsic.
#define PAGE_ENCLAVE_UNVALIDATED    0x20000000 // Pages in the region are excluded from measurement with the EEXTEND instruction of the Intel Software Guard Extensions programming model.
#define PAGE_ENCLAVE_NO_CHANGE      0x20000000
#define PAGE_ENCLAVE_MASK           0x10000000
#define PAGE_ENCLAVE_DECOMMIT       (PAGE_ENCLAVE_MASK | 0)
#define PAGE_ENCLAVE_SS_FIRST       (PAGE_ENCLAVE_MASK | 1)
#define PAGE_ENCLAVE_SS_REST        (PAGE_ENCLAVE_MASK | 2)

//
// Memory Region and Section Constants
//

// Allocation type flags for NtAllocateVirtualMemory/VirtualAlloc and related APIs.

#define MEM_COMMIT                      0x00001000 // Allocates physical storage (RAM or pagefile) and charges it against the commit limit for the pages in the range.
#define MEM_RESERVE                     0x00002000 // Reserves a range of virtual address space without allocating physical storage or charging the commit limit.
#define MEM_DECOMMIT                    0x00004000 // Decommits the pages in the range, releasing their physical storage; the pages become reserved (not free).
#define MEM_RELEASE                     0x00008000 // Releases the entire region previously reserved or committed; the size parameter must be zero.
#define MEM_FREE                        0x00010000 // Reports pages that are free (neither reserved nor committed). Returned by memory queries; not valid for allocation.
#define MEM_PRIVATE                     0x00020000 // Reports pages that are private to the process. Returned by memory queries; not valid for allocation.
#define MEM_MAPPED                      0x00040000 // Reports pages that are mapped from a section object. Returned by memory queries; not valid for allocation.
#define MEM_RESET                       0x00080000 // Indicates the data in the range is no longer of interest, so it need not be written to the pagefile. The pages are not decommitted.
#define MEM_TOP_DOWN                    0x00100000 // Allocates the memory at the highest possible address within the range instead of the lowest.
#define MEM_WRITE_WATCH                 0x00200000 // Tracks pages that are written to; requires MEM_RESERVE. Used with GetWriteWatch and ResetWriteWatch.
#define MEM_PHYSICAL                    0x00400000 // Allocates physical memory for use with Address Windowing Extensions (AWE). Requires MEM_RESERVE and no other flags.
#define MEM_ROTATE                      0x00800000 // Used with MEM_PHYSICAL to rotate AWE physical pages into a reserved region.
#define MEM_DIFFERENT_IMAGE_BASE_OK     0x00800000 // Allows an image section to be mapped at a base address other than its preferred base, relocating it as needed.
#define MEM_RESET_UNDO                  0x01000000 // Reverts a range previously marked with MEM_RESET, restoring the original contents where possible.
#define MEM_LARGE_PAGES                 0x20000000 // Allocates memory using large pages. The range must be a multiple of the minimum large page size.
#define MEM_DOS_LIM                     0x40000000 // Undocumented. Maps the view at 4 KB granularity instead of 64 KB. Only valid for processes that have this enabled.
#define MEM_4MB_PAGES                   0x80000000 // Undocumented. Requests allocation using 4 MB pages.
#define MEM_64K_PAGES                   (MEM_LARGE_PAGES | MEM_PHYSICAL) // Combination: allocates AWE physical memory using 64 KB large pages.

// Memory map, unmap and placeholder flags for NtMapViewOfSection(Ex), NtUnmapViewOfSectionEx, VirtualFree and the placeholder APIs.

#define MEM_UNMAP_WITH_TRANSIENT_BOOST  0x00000001 // Unmaps the view and temporarily boosts the calling thread's priority.
#define MEM_COALESCE_PLACEHOLDERS       0x00000001 // Merges adjacent placeholder regions when freeing or unmapping (VirtualFree/UnmapViewOfFile2).
#define MEM_PRESERVE_PLACEHOLDER        0x00000002 // Keeps the placeholder when a view is mapped over it (MapViewOfFile3).
#define MEM_REPLACE_PLACEHOLDER         0x00004000 // Replaces a placeholder region with a mapped view (MapViewOfFile3).
#define MEM_RESERVE_PLACEHOLDER         0x00040000 // Reserves a placeholder region that can later be replaced by a mapped view.
#define MEM_MAP_NO_CHANGE               0x00400000 // Applies SEC_NO_CHANGE to this view only (NtMapViewOfSection). The view's protection can not be changed and the view can not be unmapped. Data sections only. Undocumented; unofficial name.

// Section object allocation attributes for NtCreateSection and related APIs.

#define SEC_HUGE_PAGE_RANGES            0x00010000 // Allocates the huge pages of a user-physical (AWE) section as 1 GB-aligned physical ranges. Requires SEC_HUGE_PAGES; not valid for images. Undocumented; unofficial name.
#define SEC_HUGE_PAGES                  0x00020000 // Section is backed by huge pages.
#define SEC_PARTITION_OWNER_HANDLE      0x00040000 // Section is associated with a partition owner handle. Undocumented.
#define SEC_64K_PAGES                   0x00080000 // Section is backed by 64 KB pages.
#define SEC_DRIVER_IMAGE                0x00100000 // Section is a driver image. Revised; undocumented.
#define SEC_BASED                       0x00200000 // Section is a based section (its base address is relative to a specific process). Undocumented.
#define SEC_NO_CHANGE                   0x00400000 // Marks the mapping as permanent. Memory protections can not be changed and the view can not be unmapped.
#define SEC_FILE                        0x00800000 // Section is backed by a file. This is the default for file mappings.
#define SEC_IMAGE                       0x01000000 // Section is mapped as a PE image, with its sections laid out according to the image headers.
#define SEC_PROTECTED_IMAGE             0x02000000 // Section is a protected image (Windows protected image layout).
#define SEC_RESERVE                     0x04000000 // Reserves pagefile-backed section pages without committing them.
#define SEC_COMMIT                      0x08000000 // Commits pagefile-backed section pages. This is the default for pagefile-backed sections.
#define SEC_NOCACHE                     0x10000000 // Maps the pages as non-cached.
#define SEC_GLOBAL                      0x20000000 // Section is global, visible across terminal services sessions.
#define SEC_WRITECOMBINE                0x40000000 // Maps the pages as write-combined.
#define SEC_LARGE_PAGES                 0x80000000 // Section is backed by large pages.
#define SEC_IMAGE_NO_EXECUTE            (SEC_IMAGE | SEC_NOCACHE)  // Combination: maps an image non-executable and non-cached.
#if (PHNT_MODE == PHNT_MODE_KERNEL)
#define MEM_IMAGE SEC_IMAGE // Kernel-mode alias for SEC_IMAGE.
#endif

// Extended parameter types for MEM_EXTENDED_PARAMETER, used with VirtualAlloc2 and related APIs.

#define MEM_EXTENDED_PARAMETER_GRAPHICS             0x00000001 // Allocates memory suitable for graphics use.
#define MEM_EXTENDED_PARAMETER_NONPAGED             0x00000002 // Allocates non-pageable memory.
#define MEM_EXTENDED_PARAMETER_ZERO_PAGES_OPTIONAL  0x00000004 // Allows the system to skip zeroing the pages when allocating.
#define MEM_EXTENDED_PARAMETER_NONPAGED_LARGE       0x00000008 // Allocates non-pageable memory using large pages.
#define MEM_EXTENDED_PARAMETER_NONPAGED_HUGE        0x00000010 // Allocates non-pageable memory using huge pages.
#define MEM_EXTENDED_PARAMETER_SOFT_FAULT_PAGES     0x00000020 // Pages are soft-faulted (mapped without an immediate hard fault).
#define MEM_EXTENDED_PARAMETER_EC_CODE              0x00000040 // Allocates memory for Enclave/EC (Arm64EC) code.
#define MEM_EXTENDED_PARAMETER_SECURE_PAGES         0x00000080 // Allocates memory with secure page protection.
#define MEM_EXTENDED_PARAMETER_TAGGED               0x00000100 // Tags the allocation with a memory tag.
//#define MEM_EXTENDED_PARAMETER_TYPE_BITS          8          // Number of bits in the MEM_EXTENDED_PARAMETER Type field.

//#define MEM_DEDICATED_ATTRIBUTE_NOT_SPECIFIED MAXULONG64      // Sentinel for the dedicated-memory attribute, meaning no dedicated attribute is specified.
#define MEM_EXTENDED_PARAMETER_NUMA_NODE_MANDATORY  MINLONG64 // Flag ORed into the NUMA node value to make the node preference mandatory.
#define MEM_SECTION_ATTRIBUTE_SECURE_PAGES          0x00000001 // MemSectionExtendedParameterAttributeFlags

// typedef enum MEM_SECTION_EXTENDED_PARAMETER_TYPE
// {
//     MemSectionExtendedParameterInvalidType = 0,
//     MemSectionExtendedParameterUserPhysicalFlags,
//     MemSectionExtendedParameterNumaNode,
//     MemSectionExtendedParameterSigningLevel,
//     MemSectionExtendedParameterAttributeFlags,
//     MemSectionExtendedParameterMax
// } MEM_SECTION_EXTENDED_PARAMETER_TYPE, *PMEM_SECTION_EXTENDED_PARAMETER_TYPE;

#define MemSectionExtendedParameterInvalidType 0x0       // Invalid or unset parameter type.
#define MemSectionExtendedParameterUserPhysicalFlags 0x1 // Sets user-defined physical page flags for the section.
#define MemSectionExtendedParameterNumaNode 0x2          // Sets the preferred NUMA node for the section.
#define MemSectionExtendedParameterSigningLevel 0x3      // Sets the code signing level for the section. Kernel-mode only.
#define MemSectionExtendedParameterAttributeFlags 0x4    // Sets section attribute flags.
#define MemSectionExtendedParameterMax 0x5               // Number of defined section extended parameter types. Not a valid type.

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * The MEMORY_INFORMATION_CLASS enumeration selects the information queried by NtQueryVirtualMemory.
 */
typedef enum _MEMORY_INFORMATION_CLASS
{
    MemoryBasicInformation,                     // q: MEMORY_BASIC_INFORMATION
    MemoryWorkingSetInformation,                // q: MEMORY_WORKING_SET_INFORMATION
    MemoryMappedFilenameInformation,            // q: UNICODE_STRING
    MemoryRegionInformation,                    // q: MEMORY_REGION_INFORMATION/MEMORY_REGION_INFORMATION_EX
    MemoryWorkingSetExInformation,              // q: MEMORY_WORKING_SET_EX_INFORMATION // since VISTA
    MemorySharedCommitInformation,              // q: MEMORY_SHARED_COMMIT_INFORMATION // since WIN8
    MemoryImageInformation,                     // q: MEMORY_IMAGE_INFORMATION
    MemoryRegionInformationEx,                  // q: MEMORY_REGION_INFORMATION/MEMORY_REGION_INFORMATION_EX
    MemoryPrivilegedBasicInformation,           // q: MEMORY_BASIC_INFORMATION
    MemoryEnclaveImageInformation,              // q: MEMORY_ENCLAVE_IMAGE_INFORMATION // since REDSTONE3
    MemoryBasicInformationCapped,               // q: MEMORY_BASIC_INFORMATION
    MemoryPhysicalContiguityInformation,        // q: MEMORY_PHYSICAL_CONTIGUITY_INFORMATION // since 20H1
    MemoryBadInformation,                       // q: MEMORY_BAD_INFORMATION[] // since WIN11
    MemoryBadInformationAllProcesses,           // qs: not implemented // since 22H1
    MemoryImageExtensionInformation,            // q: MEMORY_IMAGE_EXTENSION_INFORMATION // since 24H2
    MaxMemoryInfoClass
} MEMORY_INFORMATION_CLASS;
#else
#define MemoryBasicInformation 0x0
#define MemoryWorkingSetInformation 0x1
#define MemoryMappedFilenameInformation 0x2
#define MemoryRegionInformation 0x3
#define MemoryWorkingSetExInformation 0x4
#define MemorySharedCommitInformation 0x5
#define MemoryImageInformation 0x6
#define MemoryRegionInformationEx 0x7
#define MemoryPrivilegedBasicInformation 0x8
#define MemoryEnclaveImageInformation 0x9
#define MemoryBasicInformationCapped 0xA
#define MemoryPhysicalContiguityInformation 0xB
#define MemoryBadInformation 0xC
#define MemoryBadInformationAllProcesses 0xD
#define MemoryImageExtensionInformation 0xE
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * Memory protection constants used by MEMORY_WORKING_SET_BLOCK.Protection.
 *
 * \remarks These constants define all 5-bit protection combinations reported by
 * working-set queries (0..31), including cacheability and guard-page variants.
 * \sa MEMORY_WORKING_SET_BLOCK
 */
#define MEMORY_BLOCK_NOT_ACCESSED 0
#define MEMORY_BLOCK_READONLY 1
#define MEMORY_BLOCK_EXECUTABLE 2
#define MEMORY_BLOCK_EXECUTABLE_READONLY 3
#define MEMORY_BLOCK_READWRITE 4
#define MEMORY_BLOCK_COPYONWRITE 5
#define MEMORY_BLOCK_EXECUTABLE_READWRITE 6
#define MEMORY_BLOCK_EXECUTABLE_COPYONWRITE 7
#define MEMORY_BLOCK_NOT_ACCESSED_2 8
#define MEMORY_BLOCK_NON_CACHEABLE_READONLY 9
#define MEMORY_BLOCK_NON_CACHEABLE_EXECUTABLE 10
#define MEMORY_BLOCK_NON_CACHEABLE_EXECUTABLE_READONLY 11
#define MEMORY_BLOCK_NON_CACHEABLE_READWRITE 12
#define MEMORY_BLOCK_NON_CACHEABLE_COPYONWRITE 13
#define MEMORY_BLOCK_NON_CACHEABLE_EXECUTABLE_READWRITE 14
#define MEMORY_BLOCK_NON_CACHEABLE_EXECUTABLE_COPYONWRITE 15
#define MEMORY_BLOCK_NOT_ACCESSED_3 16
#define MEMORY_BLOCK_GUARD_READONLY 17
#define MEMORY_BLOCK_GUARD_EXECUTABLE 18
#define MEMORY_BLOCK_GUARD_EXECUTABLE_READONLY 19
#define MEMORY_BLOCK_GUARD_READWRITE 20
#define MEMORY_BLOCK_GUARD_COPYONWRITE 21
#define MEMORY_BLOCK_GUARD_EXECUTABLE_READWRITE 22
#define MEMORY_BLOCK_GUARD_EXECUTABLE_COPYONWRITE 23
#define MEMORY_BLOCK_NOT_ACCESSED_4 24
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_READONLY 25
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_EXECUTABLE 26
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_EXECUTABLE_READONLY 27
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_READWRITE 28
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_COPYONWRITE 29
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_EXECUTABLE_READWRITE 30
#define MEMORY_BLOCK_NON_CACHEABLE_GUARD_EXECUTABLE_COPYONWRITE 31

/**
 * The MEMORY_WORKING_SET_BLOCK structure contains working set information for a page.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_block
 */
typedef struct _MEMORY_WORKING_SET_BLOCK
{
    ULONG_PTR Protection : 5;       // The protection attributes of the page. This member can be one of above MEMORY_BLOCK_* values.
    ULONG_PTR ShareCount : 3;       // The number of processes that share this page. The maximum value of this member is 7.
    ULONG_PTR Shared : 1;           // If this bit is 1, the page is sharable; otherwise, the page is not sharable.
    ULONG_PTR Node : 3;             // The NUMA node where the physical memory should reside.
#ifdef _WIN64
    ULONG_PTR VirtualPage : 52;     // The address of the page in the virtual address space.
#else
    ULONG VirtualPage : 20;         // The address of the page in the virtual address space.
#endif
} MEMORY_WORKING_SET_BLOCK, *PMEMORY_WORKING_SET_BLOCK;

/**
 * The MEMORY_WORKING_SET_INFORMATION structure contains working set information for a process.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_information
 */
typedef struct _MEMORY_WORKING_SET_INFORMATION
{
    ULONG_PTR NumberOfEntries;
    _Field_size_(NumberOfEntries) MEMORY_WORKING_SET_BLOCK WorkingSetInfo[ANYSIZE_ARRAY];
} MEMORY_WORKING_SET_INFORMATION, *PMEMORY_WORKING_SET_INFORMATION;

/**
 * The MEMORY_REGION_INFORMATION_TYPE union decodes the region-type bitfield returned by MemoryRegionInformationEx.
 *
 * The union overlays the 32-bit RegionType member of MEMORY_REGION_INFORMATION
 * and MEMORY_REGION_INFORMATION_EX with individual allocation-type and page-size
 * indicators. A set bit describes the corresponding property of the allocation.
 */
typedef union _MEMORY_REGION_INFORMATION_TYPE
{
    ULONG RegionType;                           // Combined 32-bit region-type flags returned by class 7.
    struct
    {
        ULONG Private : 1;                      // Bit 0: Private allocation belonging to the process.
        ULONG MappedDataFile : 1;               // Bit 1: Mapped view of a data file.
        ULONG MappedImage : 1;                  // Bit 2: Mapped view of an executable image.
        ULONG MappedPageFile : 1;               // Bit 3: Mapped view of a pagefile-backed section.
        ULONG MappedPhysical : 1;               // Bit 4: View of the physical-memory section.
        ULONG DirectMapped : 1;                 // Bit 5: Mapped view of a direct-mapped file.
        ULONG SoftwareEnclave : 1;              // Bit 6: Software-enclave allocation. Since REDSTONE3.
        ULONG PageSize64K : 1;                  // Bit 7: Uses 65536-byte pages.
        ULONG PlaceholderReservation : 1;       // Bit 8: Placeholder reservation. Since REDSTONE4.
        ULONG MappedAwe : 1;                    // Bit 9: Address Windowing Extensions (AWE) allocation. Since 21H1.
        ULONG MappedWriteWatch : 1;             // Bit 10: Allocation uses write-watch tracking.
        ULONG PageSizeLarge : 1;                // Bit 11: Uses large pages (2097152 bytes on x64).
        ULONG PageSizeHuge : 1;                 // Bit 12: Uses huge pages (1073741824 bytes on x64).
        ULONG Reserved : 19;                    // Bits 13 through 31: Reserved; do not interpret.
    } DUMMYSTRUCTNAME;
} MEMORY_REGION_INFORMATION_TYPE, *PMEMORY_REGION_INFORMATION_TYPE;

/**
 * The MEMORY_REGION_INFORMATION structure contains summary information about a virtual memory region.
 * The RegionType encoding is selected by the information class, not by the buffer size.
 * On x64, MemoryRegionInformation accepts a 24-byte prefix without CommitSize;
 * MemoryRegionInformationEx requires at least 32 bytes.
 */
typedef struct _MEMORY_REGION_INFORMATION
{
    PVOID AllocationBase;                  // Base address of the allocation.
    ULONG AllocationProtect;               // Page protection when the allocation was created (individual pages can be different from this value).
    ULONG RegionType;                      // MemoryRegionInformation: legacy MEM_* values; MemoryRegionInformationEx: MEMORY_REGION_INFORMATION_TYPE bits.
    SIZE_T RegionSize;                     // The combined size of pages in the region.
    SIZE_T CommitSize;                     // The commit charge associated with the allocation.
} MEMORY_REGION_INFORMATION, *PMEMORY_REGION_INFORMATION;

/**
 * The MEMORY_REGION_INFORMATION_EX structure extends MEMORY_REGION_INFORMATION
 * with partition and NUMA preference metadata. On x64,
 * PartitionId is returned when the buffer is at least 40 bytes and NodePreference
 * when it is at least 48 bytes. Both classes 3 and 7 accept these extensions.
 */
typedef struct _MEMORY_REGION_INFORMATION_EX
{
    PVOID AllocationBase;                  // Base address of the allocation.
    ULONG AllocationProtect;               // Page protection when the allocation was created (individual pages can be different from this value).
    ULONG RegionType;                      // MemoryRegionInformation: legacy MEM_* values; MemoryRegionInformationEx: MEMORY_REGION_INFORMATION_TYPE bits.
    SIZE_T RegionSize;                     // The combined size of pages in the region.
    SIZE_T CommitSize;                     // The commit charge associated with the allocation.
    ULONG_PTR PartitionId;                 // 19H1
    ULONG_PTR NodePreference;              // 20H1
} MEMORY_REGION_INFORMATION_EX, *PMEMORY_REGION_INFORMATION_EX;

/**
 * The MEMORY_WORKING_SET_EX_LOCATION enumeration describes where a page is located
 * when returned through extended working-set information.
 */
typedef enum _MEMORY_WORKING_SET_EX_LOCATION
{
    MemoryLocationInvalid,
    MemoryLocationResident,
    MemoryLocationPagefile,
    MemoryLocationReserved
} MEMORY_WORKING_SET_EX_LOCATION;

/**
 * The MEMORY_WORKING_SET_EX_BLOCK structure contains extended working set information for a page.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_ex_block
 */
typedef union _MEMORY_WORKING_SET_EX_BLOCK
{
    ULONG_PTR Flags;
    union
    {
        struct
        {
            ULONG_PTR Valid : 1;                    // If this bit is 1, the subsequent members are valid; otherwise they should be ignored.
            ULONG_PTR ShareCount : 3;               // The number of processes that share this page. The maximum value of this member is 7.
            ULONG_PTR Win32Protection : 11;         // The memory protection attributes of the page.
            ULONG_PTR Shared : 1;                   // If this bit is 1, the page can be shared.
            ULONG_PTR Node : 6;                     // The NUMA node. The maximum value of this member is 63.
            ULONG_PTR Locked : 1;                   // If this bit is 1, the virtual page is locked in physical memory.
            ULONG_PTR LargePage : 1;                // If this bit is 1, the page is a large page.
            ULONG_PTR Priority : 3;                 // The memory priority attributes of the page.
            ULONG_PTR Reserved : 3;
            ULONG_PTR SharedOriginal : 1;           // If this bit is 1, the page was not modified.
            ULONG_PTR Bad : 1;                      // If this bit is 1, the page is has been reported as bad.
#ifdef _WIN64
            ULONG_PTR Win32GraphicsProtection : 8;  // The memory protection attributes of the page. // since 19H1, 4 bits in 24H2
            ULONG_PTR ReservedUlong : 24;
#endif
        };
        struct
        {
            ULONG_PTR Valid : 1;                    // If this bit is 0, the subsequent members are valid; otherwise they should be ignored.
            ULONG_PTR Reserved0 : 14;
            ULONG_PTR Shared : 1;                   // If this bit is 1, the page can be shared.
            ULONG_PTR Reserved1 : 5;
            ULONG_PTR PageTable : 1;                // If this bit is 1, the page is a page table entry.
            ULONG_PTR Location : 2;                 // The memory location of the page.  MEMORY_WORKING_SET_EX_LOCATION
            ULONG_PTR Priority : 3;                 // The memory priority of the page.
            ULONG_PTR ModifiedList : 1;             // If this bit is 1, the page is on the modified standby list.
            ULONG_PTR Reserved2 : 2;
            ULONG_PTR SharedOriginal : 1;           // If this bit is 1, the page was not modified.
            ULONG_PTR Bad : 1;                      // If this bit is 1, the page is has been reported as bad.
#ifdef _WIN64
            ULONG_PTR ReservedUlong : 32;
#endif
        } Invalid;
    } DUMMYUNIONNAME;
} MEMORY_WORKING_SET_EX_BLOCK, *PMEMORY_WORKING_SET_EX_BLOCK;

/**
 * The MEMORY_WORKING_SET_EX_INFORMATION structure contains extended working set information for a process.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_working_set_ex_information
 */
typedef struct _MEMORY_WORKING_SET_EX_INFORMATION
{
    PVOID VirtualAddress;                             // The virtual address.
    MEMORY_WORKING_SET_EX_BLOCK VirtualAttributes;    // The attributes of the page at VirtualAddress.
} MEMORY_WORKING_SET_EX_INFORMATION, *PMEMORY_WORKING_SET_EX_INFORMATION;

/**
 * The MEMORY_SHARED_COMMIT_INFORMATION structure contains the total commit size
 * for a region of memory that is shared between processes.
 */
typedef struct _MEMORY_SHARED_COMMIT_INFORMATION
{
    SIZE_T CommitSize;
} MEMORY_SHARED_COMMIT_INFORMATION, *PMEMORY_SHARED_COMMIT_INFORMATION;

/**
 * The MEMORY_IMAGE_INFORMATION structure describes image mapping details
 * for a region of memory that is backed by an image.
 */
typedef struct _MEMORY_IMAGE_INFORMATION
{
    PVOID ImageBase;
    SIZE_T SizeOfImage;
    union
    {
        ULONG ImageFlags;
        struct
        {
            ULONG ImagePartialMap : 1;
            ULONG ImageNotExecutable : 1;
            ULONG ImageSigningLevel : 4; // REDSTONE3
            ULONG ImageExtensionPresent : 1; // since 24H2
            ULONG Reserved : 25;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} MEMORY_IMAGE_INFORMATION, *PMEMORY_IMAGE_INFORMATION;

/**
 * The MEMORY_ENCLAVE_IMAGE_INFORMATION structure contains extended image
 * information with enclave identity metadata.
 */
typedef struct _MEMORY_ENCLAVE_IMAGE_INFORMATION
{
    MEMORY_IMAGE_INFORMATION ImageInfo;
    UCHAR UniqueID[32]; // 32-byte unique identifier for the enclave image.
    UCHAR AuthorID[32]; // 32-byte identifier for the author/creator of the enclave image.
} MEMORY_ENCLAVE_IMAGE_INFORMATION, *PMEMORY_ENCLAVE_IMAGE_INFORMATION;

/**
 * The MEMORY_PHYSICAL_CONTIGUITY_UNIT_STATE structure describes the eligibility state or contiguity unit.
 */
typedef enum _MEMORY_PHYSICAL_CONTIGUITY_UNIT_STATE
{
    MemoryNotContiguous,
    MemoryAlignedAndContiguous,
    MemoryNotResident,
    MemoryNotEligibleToMakeContiguous,
    MemoryContiguityStateMax,
} MEMORY_PHYSICAL_CONTIGUITY_UNIT_STATE;

/**
 * The MEMORY_PHYSICAL_CONTIGUITY_UNIT_INFORMATION structure describes the per-unit contiguity state.
 */
typedef struct _MEMORY_PHYSICAL_CONTIGUITY_UNIT_INFORMATION
{
    union
    {
        ULONG AllInformation;
        struct
        {
            ULONG State : 2;
            ULONG Reserved : 30;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} MEMORY_PHYSICAL_CONTIGUITY_UNIT_INFORMATION, *PMEMORY_PHYSICAL_CONTIGUITY_UNIT_INFORMATION;

/**
 * The MEMORY_PHYSICAL_CONTIGUITY_INFORMATION structure describes a virtual range and contiguity unit characteristics for physical contiguity queries.
 */
typedef struct _MEMORY_PHYSICAL_CONTIGUITY_INFORMATION
{
    PVOID VirtualAddress;
    ULONG_PTR Size;
    ULONG_PTR ContiguityUnitSize;
    ULONG Flags; // Only bit 0 is accepted (values 0 or 1).
    PMEMORY_PHYSICAL_CONTIGUITY_UNIT_INFORMATION ContiguityUnitInformation;
} MEMORY_PHYSICAL_CONTIGUITY_INFORMATION, *PMEMORY_PHYSICAL_CONTIGUITY_INFORMATION;

// rev
// MEMORY_BAD_INFORMATION Flags
#define MEMORY_BAD_INFORMATION_FLAG_SOURCE 0x1
#define MEMORY_BAD_INFORMATION_FLAG_TYPE 0x2

// rev
/**
 * The MEMORY_BAD_INFORMATION structure describes one element in the output
 * array returned by MemoryBadInformation. The records are 16 bytes on
 * x64. BaseAddress must be NULL and ReturnLength is the
 * required record count multiplied by sizeof(MEMORY_BAD_INFORMATION).
 */
typedef struct _MEMORY_BAD_INFORMATION
{
    PVOID BadAddress; // Starting address associated with the bad-memory entry.
    ULONG_PTR Flags;  // MEMORY_BAD_INFORMATION_FLAG_SOURCE | MEMORY_BAD_INFORMATION_FLAG_TYPE
} MEMORY_BAD_INFORMATION, *PMEMORY_BAD_INFORMATION;

// The 24-byte temporary records used by MmQueryBadAddresses on
// x64 are MMPFN_IDENTITY records, not an extended
// (BadAddress, Length, Flags) output format.

/**
 * The RTL_SCP_CFG_ARM64_HEADER structure contains ARM64 SCP/CFG descriptors; RVAs to handlers
 * and helper routines used when configuring CFG/SCP emulation on ARM64.
 */
typedef struct _RTL_SCP_CFG_ARM64_HEADER
{
    ULONG EcInvalidCallHandlerRva;        // RVA to invalid EC call handler.
    ULONG EcCfgCheckRva;                  // RVA to EC CFG check routine.
    ULONG EcCfgCheckESRva;                // RVA to EC CFG check exception stub RVA.
    ULONG EcCallCheckRva;                 // RVA to EC call-check routine.
    ULONG CpuInitializationCompleteLoadRva; // RVA related to CPU init completion load.
    ULONG LdrpValidateEcCallTargetInitRva; // RVA used by loader validation init.
    ULONG SyscallFfsSizeRva;               // RVA describing syscall FFS size.
    ULONG SyscallFfsBaseRva;               // RVA describing syscall FFS base.
} RTL_SCP_CFG_ARM64_HEADER, *PRTL_SCP_CFG_ARM64_HEADER;

/**
 * The RTL_SCP_CFG_PAGE_TYPE enumeration describes page types used by SCP/CFG image extensions.
 */
typedef enum _RTL_SCP_CFG_PAGE_TYPE
{
    RtlScpCfgPageTypeNop,                 // No-op / placeholder page.
    RtlScpCfgPageTypeDefault,             // Default handling page.
    RtlScpCfgPageTypeExportSuppression,   // Export-suppression descriptor page.
    RtlScpCfgPageTypeFptr,                // Page that contains function pointers.
    RtlScpCfgPageTypeMax,                 // Upper bound for the enum.
    RtlScpCfgPageTypeNone = RtlScpCfgPageTypeMax // Both are 4 in kernel symbols.
} RTL_SCP_CFG_PAGE_TYPE;

/**
 * The RTL_SCP_CFG_COMMON_HEADER structure contains RVAs to dispatch and check
 * routines used by SCP/CFG configuration blocks.
 */
typedef struct _RTL_SCP_CFG_COMMON_HEADER
{
    ULONG CfgDispatchRva;         // RVA to CFG dispatch routine.
    ULONG CfgDispatchESRva;       // RVA to CFG dispatch exception stub.
    ULONG CfgCheckRva;            // RVA to CFG checking routine.
    ULONG CfgCheckESRva;          // RVA to CFG checking exception stub.
    ULONG InvalidCallHandlerRva;  // RVA to invalid-call handler.
    ULONG FnTableRva;             // RVA to function-pointer table.
} RTL_SCP_CFG_COMMON_HEADER, *PRTL_SCP_CFG_COMMON_HEADER;

/**
 * The RTL_SCP_CFG_HEADER structure contains the common SCP/CFG configuration header.
 */
typedef struct _RTL_SCP_CFG_HEADER
{
    RTL_SCP_CFG_COMMON_HEADER Common;
} RTL_SCP_CFG_HEADER, *PRTL_SCP_CFG_HEADER;

/**
 * The RTL_SCP_CFG_REGION_BOUNDS structure describes inclusive start/end
 * addresses of an SCP/CFG-protected region.
 */
typedef struct _RTL_SCP_CFG_REGION_BOUNDS
{
    PVOID StartAddress; // Inclusive start address of the region.
    PVOID EndAddress;   // Inclusive end address of the region.
} RTL_SCP_CFG_REGION_BOUNDS, *PRTL_SCP_CFG_REGION_BOUNDS;

/**
 * The RTL_SCP_CFG_NTDLL_EXPORTS structure contains ntdll export descriptors and
 * region bounds used to implement or validate CFG/SCP behavior at runtime.
 */
typedef struct _RTL_SCP_CFG_NTDLL_EXPORTS
{
    RTL_SCP_CFG_REGION_BOUNDS ScpRegions[4]; // Array of SCP region bounds (max 4).
    PVOID CfgDispatchFptr;                   // Pointer to CFG dispatch function.
    PVOID CfgDispatchESFptr;                 // Pointer to CFG dispatch exception stub.
    PVOID CfgCheckFptr;                      // Pointer to CFG check function.
    PVOID CfgCheckESFptr;                    // Pointer to CFG check exception stub.
    PVOID IllegalCallHandler;                // Pointer to handler invoked for illegal calls.
} RTL_SCP_CFG_NTDLL_EXPORTS, *PRTL_SCP_CFG_NTDLL_EXPORTS;

/**
 * The RTL_SCP_CFG_NTDLL_EXPORTS_ARM64EC structure contains ARM64-specific ntdll
 * export descriptors used for EC / ARM64EC handling.
 */
typedef struct _RTL_SCP_CFG_NTDLL_EXPORTS_ARM64EC
{
    PVOID EcInvalidCallHandler;           // Pointer to invalid EC call handler.
    PVOID EcCfgCheckFptr;                 // Pointer to EC CFG check function.
    PVOID EcCfgCheckESFptr;               // Pointer to EC CFG check exception stub.
    PVOID EcCallCheckFptr;                // Pointer to EC call-check routine.
    PVOID CpuInitializationComplete;      // Pointer to CPU initialization completion routine.
    PVOID LdrpValidateEcCallTargetInit;   // Pointer to loader validation init routine.
    union
    {
        PULONG Ptr;                       // Pointer to the syscall FFS size.
        ULONG Value;                      // Syscall FFS size.
    } SyscallFfsSize;
    PVOID SyscallFfsBase;                 // Pointer to syscall FFS base.
} RTL_SCP_CFG_NTDLL_EXPORTS_ARM64EC, *PRTL_SCP_CFG_NTDLL_EXPORTS_ARM64EC;

/**
 * The RTL_RETPOLINE_ROUTINES structure contains indices/offsets and jump-table
 * descriptors used for retpoline/runtime patching.
 */
typedef struct _RTL_RETPOLINE_ROUTINES
{
    ULONG SwitchtableJump[16]; // Jump offsets for switchtable entries.
    ULONG CfgIndirectRax;      // Index/offset for indirect calls using RAX under CFG.
    ULONG NonCfgIndirectRax;   // Index/offset for indirect calls not under CFG.
    ULONG ImportR10;           // Import slot/index for R10-based imports.
    ULONG JumpHpat;            // Hot-spot jump table offset.
} RTL_RETPOLINE_ROUTINES, *PRTL_RETPOLINE_ROUTINES;

// private
/**
 * The RTL_UMA_KSCP_ROUTINES structure contains the offsets of the kernel's user memory access routines.
 */
typedef struct _RTL_UMA_KSCP_ROUTINES
{
    ULONG CopyFromUser;
    ULONG CopyToUser;
    ULONG CopyToUserFromUser;
    ULONG MoveToUserFromUser;
    ULONG SetUserMemory;
    ULONG ReadUCharFromUser;
    ULONG WriteUCharToUser;
    ULONG ReadUShortFromUser;
    ULONG WriteUShortToUser;
    ULONG ReadULongFromUser;
    ULONG WriteULongToUser;
    ULONG ReadULong64FromUser;
    ULONG WriteULong64ToUser;
    ULONG StringLengthFromUser;
    ULONG WideStringLengthFromUser;
} RTL_UMA_KSCP_ROUTINES, *PRTL_UMA_KSCP_ROUTINES;

/**
 * The RTL_KSCP_ROUTINES structure contains the kernel-side
 * SCP-related routine descriptors used for XFG/CFG/retpoline support.
 */
typedef struct _RTL_KSCP_ROUTINES
{
    ULONG UnwindDataOffset;  // Offset to unwind data for the routines.
    RTL_RETPOLINE_ROUTINES RetpolineRoutines;
    ULONG CfgDispatchSmep;   // CFG dispatch variant when SMEP is enabled.
    ULONG CfgDispatchNoSmep; // CFG dispatch variant when SMEP is not enabled.
    RTL_UMA_KSCP_ROUTINES UmaRoutines; // newer than 24H2
} RTL_KSCP_ROUTINES, *PRTL_KSCP_ROUTINES;

/**
 * The MEMORY_IMAGE_EXTENSION_TYPE enumeration specifies the supported image extension types.
 */
typedef enum _MEMORY_IMAGE_EXTENSION_TYPE
{
    MemoryImageExtensionCfgScp,
    MemoryImageExtensionCfgEmulatedScp,
    MemoryImageExtensionTypeMax,
} MEMORY_IMAGE_EXTENSION_TYPE;

/**
 * The MEMORY_IMAGE_EXTENSION_INFORMATION structure describes an optional image extension
 * containing additional metadata or features (for example, CFG/SCP related extensions).
 * Initialize ExtensionType and Flags before querying.
 * Type 0 is supported, type 1 returns STATUS_NOT_SUPPORTED, and other types
 * return STATUS_INVALID_PARAMETER. ExtensionImageBaseRva is relative to the image base.
 */
typedef struct _MEMORY_IMAGE_EXTENSION_INFORMATION
{
    MEMORY_IMAGE_EXTENSION_TYPE ExtensionType; // Type of the image extension (MEMORY_IMAGE_EXTENSION_TYPE).
    ULONG Flags;                              // Must be zero.
    PVOID ExtensionImageBaseRva;               // Relative virtual address of the extension image base.
    SIZE_T ExtensionSize;                      // Size, in bytes, of the extension region.
} MEMORY_IMAGE_EXTENSION_INFORMATION, *PMEMORY_IMAGE_EXTENSION_INFORMATION;

#define MMPFNLIST_ZERO 0
#define MMPFNLIST_FREE 1
#define MMPFNLIST_STANDBY 2
#define MMPFNLIST_MODIFIED 3
#define MMPFNLIST_MODIFIEDNOWRITE 4
#define MMPFNLIST_BAD 5
#define MMPFNLIST_ACTIVE 6
#define MMPFNLIST_TRANSITION 7

//typedef enum _MMLISTS
//{
//    ZeroedPageList = 0,
//    FreePageList = 1,
//    StandbyPageList = 2,
//    ModifiedPageList = 3,
//    ModifiedNoWritePageList = 4,
//    BadPageList = 5,
//    ActiveAndValid = 6,
//    TransitionPage = 7
//} MMLISTS;

#define MMPFNUSE_PROCESSPRIVATE 0
#define MMPFNUSE_FILE 1
#define MMPFNUSE_PAGEFILEMAPPED 2
#define MMPFNUSE_PAGETABLE 3
#define MMPFNUSE_PAGEDPOOL 4
#define MMPFNUSE_NONPAGEDPOOL 5
#define MMPFNUSE_SYSTEMPTE 6
#define MMPFNUSE_SESSIONPRIVATE 7
#define MMPFNUSE_METAFILE 8
#define MMPFNUSE_AWEPAGE 9
#define MMPFNUSE_DRIVERLOCKPAGE 10
#define MMPFNUSE_KERNELSTACK 11

// rev - Additional MiIdentifyPfn use codes.
// Numeric placeholder names: canonical Microsoft names have not been recovered.
#define MMPFNUSE_UNKNOWN12 12 // Hyper-page/process-associated kernel address paths.
#define MMPFNUSE_UNKNOWN13 13 // Resident large-page user-address path.
#define MMPFNUSE_UNKNOWN14 14 // Huge-PFN path.

//typedef enum _MMPFNUSE
//{
//    ProcessPrivatePage,
//    MemoryMappedFilePage,
//    PageFileMappedPage,
//    PageTablePage,
//    PagedPoolPage,
//    NonPagedPoolPage,
//    SystemPTEPage,
//    SessionPrivatePage,
//    MetafilePage,
//    AWEPage,
//    DriverLockedPage,
//    KernelStackPage
//} MMPFNUSE;

// private
typedef struct _MEMORY_FRAME_INFORMATION
{
    ULONGLONG UseDescription : 4; // MMPFNUSE_*
    ULONGLONG ListDescription : 3; // MMPFNLIST_*
    ULONGLONG Cold : 1; // 19H1
    ULONGLONG Pinned : 1; // 1 - pinned, 0 - not pinned
    ULONGLONG DontUse : 48; // *_INFORMATION overlay
    ULONGLONG Priority : 3;
    ULONGLONG NonTradeable : 1;
    ULONGLONG Reserved : 3;
} MEMORY_FRAME_INFORMATION, *PMEMORY_FRAME_INFORMATION;

// private
typedef struct _FILEOFFSET_INFORMATION
{
    ULONGLONG DontUse : 9; // MEMORY_FRAME_INFORMATION overlay
    ULONGLONG Offset : 48; // mapped files
    ULONGLONG Reserved : 7;
} FILEOFFSET_INFORMATION, *PFILEOFFSET_INFORMATION;

// private
typedef struct _PAGEDIR_INFORMATION
{
    ULONGLONG DontUse : 9; // MEMORY_FRAME_INFORMATION overlay
    ULONGLONG PageDirectoryBase : 48; // private pages
    ULONGLONG Reserved : 7;
} PAGEDIR_INFORMATION, *PPAGEDIR_INFORMATION;

// private
typedef struct _UNIQUE_PROCESS_INFORMATION
{
    ULONGLONG DontUse : 9; // MEMORY_FRAME_INFORMATION overlay
    ULONGLONG UniqueProcessKey : 48; // ProcessId
    ULONGLONG Reserved  : 7;
} UNIQUE_PROCESS_INFORMATION, *PUNIQUE_PROCESS_INFORMATION;

// private
typedef struct _MMPFN_IDENTITY
{
    union
    {
        MEMORY_FRAME_INFORMATION e1; // all
        FILEOFFSET_INFORMATION e2; // mapped files
        PAGEDIR_INFORMATION e3; // private pages
        UNIQUE_PROCESS_INFORMATION e4; // owning process
    } u1;
    ULONG_PTR PageFrameIndex; // all
    union
    {
        struct
        {
            ULONG_PTR Image : 1;
            ULONG_PTR Mismatch : 1;
        } e1;
        struct
        {
            ULONG_PTR CombinedPage : 1;
        } e2;
        ULONG_PTR FileObject; // mapped files
        ULONG_PTR UniqueFileObjectKey;
        ULONG_PTR ProtoPteAddress;
        ULONG_PTR VirtualAddress;  // everything else
    } u2;
} MMPFN_IDENTITY, *PMMPFN_IDENTITY;

typedef struct _MMPFN_MEMSNAP_INFORMATION
{
    ULONG_PTR InitialPageFrameIndex;
    ULONG_PTR Count;
} MMPFN_MEMSNAP_INFORMATION, *PMMPFN_MEMSNAP_INFORMATION;

// Flags directly correspond to KPROCESS.Flags, of type KEXECUTE_OPTIONS (named bitfields available).
// Flags adjust OS behavior for 32-bit processes only. They are effectively ignored for ARM64 and x64 processes.
// [nt!Mi]canGrantExecute = KF_GLOBAL_32BIT_EXECUTE || MEM_EXECUTE_OPTION_ENABLE || (!KF_GLOBAL_32BIT_NOEXECUTE && !MEM_EXECUTE_OPTION_DISABLE)
#define MEM_EXECUTE_OPTION_DISABLE 0x1      // respect the NX bit: DEP on, only run code from executable pages
#define MEM_EXECUTE_OPTION_ENABLE 0x2       // ignore the NX bit: DEP off, enable executing most of ro/rw memory; trumps over the _DISABLE option
#define MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION 0x4  // do not emulate NX code sequences which look like ATL thunks
#define MEM_EXECUTE_OPTION_PERMANENT 0x8                // changing any MEM_EXECUTE_* option for the process is not allowed [anymore]
#define MEM_EXECUTE_OPTION_EXECUTE_DISPATCH_ENABLE 0x10 // allow non-executable exception handlers (ntdll!RtlIsValidHandler)
#define MEM_EXECUTE_OPTION_IMAGE_DISPATCH_ENABLE 0x20   // allow non-MEM_IMAGE exception handlers (ntdll!RtlIsValidHandler)
#define MEM_EXECUTE_OPTION_DISABLE_EXCEPTION_CHAIN_VALIDATION 0x40  // don't invoke ntdll!RtlpIsValidExceptionChain to check SEH chain
#define MEM_EXECUTE_OPTION_VALID_FLAGS 0x7f

//
// Virtual memory
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * The NtAllocateVirtualMemory routine reserves, commits, or both, a region of pages within the user-mode virtual address space of a specified process.
 *
 * \param ProcessHandle A handle for the process for which the mapping should be done.
 * \param BaseAddress A pointer to a variable that will receive the base address of the allocated region of pages.
 * If the initial value is not zero, the region is allocated at the specified virtual address.
 * \param ZeroBits The number of high-order address bits that must be zero in the base address of the section view.
 * This value must be less than 21 and the initial value of BaseAddress must be zero.
 * \param RegionSize A pointer to a variable that will receive the actual size, in bytes, of the allocated region of pages.
 * \param AllocationType A bitmask containing flags that specify the type of allocation to be performed.
 * \param PageProtection A bitmask containing page protection flags that specify the protection desired for the committed region of pages.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwallocatevirtualmemory
 * \remarks Use for private process storage, not section-backed views. BaseAddress and RegionSize are
 * captured in/out values; successful ordinary allocations return page-rounded size and zero-filled committed pages.
 * MEM_RESERVE retains address space without committing every page; release the original reservation with NtFreeVirtualMemory.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAllocateVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*RegionSize) _Writable_bytes_(*RegionSize) _Post_readable_byte_size_(*RegionSize)) PVOID *BaseAddress,
    _In_ ULONG_PTR ZeroBits,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10_RS4)
/**
 * The NtAllocateVirtualMemoryEx routine reserves, commits, or both, a region of pages within the user-mode virtual address space of a specified process.
 *
 * \param ProcessHandle A handle for the process for which the mapping should be done.
 * \param BaseAddress A pointer to a variable that will receive the base address of the allocated region of pages. If the initial value is not zero, the region is allocated at the specified virtual address.
 * \param RegionSize A pointer to a variable that will receive the actual size, in bytes, of the allocated region of pages.
 * \param AllocationType A bitmask containing flags that specify the type of allocation to be performed.
 * \param PageProtection A bitmask containing page protection flags that specify the protection desired for the committed region of pages.
 * \param ExtendedParameters An optional pointer to one or more extended parameters of type MEM_EXTENDED_PARAMETER.
 * \param ExtendedParameterCount Specifies the number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwallocatevirtualmemory
 * \remarks The NULL/zero extended-parameter form supports ordinary private reserve/commit allocation.
 * This entry forwards to MmAllocateVirtualMemory; extended parameter types, placeholders and large-page policy
 * require their own validation and are not interchangeable with the ordinary zero-parameter contract.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAllocateVirtualMemoryEx(
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*RegionSize) _Writable_bytes_(*RegionSize) _Post_readable_byte_size_(*RegionSize)) PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection,
    _Inout_updates_opt_(ExtendedParameterCount) PMEM_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_RS4)

/**
 * The NtFreeVirtualMemory routine frees virtual memory allocated for a process.
 *
 * \param ProcessHandle A handle to the process whose virtual memory is to be freed.
 * \param BaseAddress A pointer to the base address of the region of pages to be freed.
 * \param RegionSize A pointer to a variable that specifies the size of the region of memory to be freed.
 * \param FreeType The type of free operation. This parameter can be MEM_DECOMMIT or MEM_RELEASE.
 * \return NTSTATUS Successful or errant status.
 * \remarks For an ordinary MEM_RELEASE, pass the original reservation base and RegionSize equal to zero;
 * this releases the entire reservation. MEM_DECOMMIT instead returns committed pages to the reserved state.
 * Recommitting those pages supplies zero-filled storage. Use NtUnmapViewOfSection for section views, not this routine.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFreeVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ __drv_freesMem(Mem) PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG FreeType
    );

 /**
 * The NtReadVirtualMemory routine reads virtual memory from a process.
 *
 * \param ProcessHandle A handle to the process whose memory is to be read.
 * \param BaseAddress A pointer to the base address in the specified process from which to read.
 * \param Buffer A pointer to a buffer that receives the contents from the address space of the specified process.
 * \param NumberOfBytesToRead The number of bytes to be read from the specified process.
 * \param NumberOfBytesRead A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use the returned byte count together with status when reading process storage.
 * The copy helper initializes the optional count to zero and requires PROCESS_VM_READ for a nonzero transfer.
 * A zero-byte request skips the process-handle lookup; success in that case does not validate the handle.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtReadVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _Out_writes_bytes_to_(NumberOfBytesToRead, *NumberOfBytesRead) PVOID Buffer,
    _In_ SIZE_T NumberOfBytesToRead,
    _Out_opt_ PSIZE_T NumberOfBytesRead
    );

// rev
/**
 * The NtWow64ReadVirtualMemory64 routine reads virtual memory of a 64-bit process from a 32-bit process.
 *
 * \param ProcessHandle A handle to the process whose memory is to be read.
 * \param BaseAddress A pointer to the base address in the specified process from which to read.
 * \param Buffer A pointer to a buffer that receives the contents from the address space of the specified process.
 * \param NumberOfBytesToRead The number of bytes to be read from the specified process.
 * \param NumberOfBytesRead A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
NtWow64ReadVirtualMemory64(
    _In_ HANDLE ProcessHandle,
    _In_opt_ ULONGLONG BaseAddress,
    _Out_writes_bytes_to_(NumberOfBytesToRead, *NumberOfBytesRead) PVOID Buffer,
    _In_ ULONGLONG NumberOfBytesToRead,
    _Out_opt_ PULONGLONG NumberOfBytesRead
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_11)

// rev - NtReadVirtualMemoryEx Flags.
// VM_READ_FLAG_NO_IO and VM_READ_FLAG_ALLOW_IO are mutually exclusive.
#define VM_READ_FLAG_DEFAULT    ULONG_C(0x00000000) // VM_READ_FLAG_NO_IO is selected by default.
#define VM_READ_FLAG_NO_IO      ULONG_C(0x00000001) // Check physical mappings and stop before device-mapped I/O-space pages.
#define VM_READ_FLAG_ALLOW_IO   ULONG_C(0x00000002) // Omit the device-mapped I/O exclusion check; without bypassing other access checks.

/**
 * The NtReadVirtualMemoryEx routine reads virtual memory from a process with extended options.
 *
 * \param ProcessHandle A handle to the process whose memory is to be read.
 * \param BaseAddress A pointer to the base address in the specified process from which to read.
 * \param Buffer A pointer to a buffer that receives the contents from the address space of the specified process.
 * \param NumberOfBytesToRead The number of bytes to be read from the specified process.
 * \param NumberOfBytesRead A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \param Flags VM_READ_FLAG_DEFAULT (0), VM_READ_FLAG_NO_IO (1), or VM_READ_FLAG_ALLOW_IO (2).
 * \return NTSTATUS Successful or errant status.
 * \remarks The copy helper accepts Flags 0, 1 or 2 for reads, rejecting 3 and bits outside 0x3.
 * Flags 0 selects the default read mode; the nonzero modes are not independent combinable bits.
 * Successful current-process readback does not establish cross-process policy or partial-copy behavior.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtReadVirtualMemoryEx(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _Out_writes_bytes_to_(NumberOfBytesToRead, *NumberOfBytesRead) PVOID Buffer,
    _In_ SIZE_T NumberOfBytesToRead,
    _Out_opt_ PSIZE_T NumberOfBytesRead,
    _In_ ULONG Flags
    );

#endif // (PHNT_VERSION >= PHNT_WINDOWS_11)

/**
 * The NtWriteVirtualMemory routine writes virtual memory to a process.
 *
 * \param ProcessHandle A handle to the process whose memory is to be written.
 * \param BaseAddress A pointer to the base address in the specified process to which to write.
 * \param Buffer A pointer to the buffer that contains the data to be written to the address space of the specified process.
 * \param NumberOfBytesToWrite The number of bytes to be written to the specified process.
 * \param NumberOfBytesWritten A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \return NTSTATUS Successful or errant status.
 * \remarks The copy helper requires PROCESS_VM_WRITE for a nonzero transfer; an inaccessible
 * target can still prevent or shorten the copy. A zero-byte request skips process-handle lookup and reports zero
 * bytes written. Do not treat zero-byte success as proof of write access.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtWriteVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_reads_bytes_(NumberOfBytesToWrite) PVOID Buffer,
    _In_ SIZE_T NumberOfBytesToWrite,
    _Out_opt_ PSIZE_T NumberOfBytesWritten
    );

// rev
/**
 * The NtWow64WriteVirtualMemory64 routine writes virtual memory to a 64-bit process from a 32-bit process.
 *
 * \param ProcessHandle A handle to the process whose memory is to be written.
 * \param BaseAddress A pointer to the base address in the specified process to which to write.
 * \param Buffer A pointer to the buffer that contains the data to be written to the address space of the specified process.
 * \param NumberOfBytesToWrite The number of bytes to be written to the specified process.
 * \param NumberOfBytesWritten A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
NtWow64WriteVirtualMemory64(
    _In_ HANDLE ProcessHandle,
    _In_opt_ ULONGLONG BaseAddress,
    _In_reads_bytes_(NumberOfBytesToWrite) PVOID Buffer,
    _In_ ULONGLONG NumberOfBytesToWrite,
    _Out_opt_ PULONGLONG NumberOfBytesWritten
    );

/**
 * The NtProtectVirtualMemory routine changes the protection on a region of virtual memory.
 *
 * \param ProcessHandle A handle to the process whose memory protection is to be changed.
 * \param BaseAddress A pointer to the base address of the region of pages whose access protection attributes are to be changed.
 * \param RegionSize A pointer to a variable that specifies the size of the region whose access protection attributes are to be changed.
 * \param NewProtection The memory protection option. This parameter can be one of the memory protection constants.
 * \param OldProtection A pointer to a variable that receives the previous access protection of the first page in the specified region of pages.
 * \return NTSTATUS Successful or errant status.
 * \remarks For ordinary private pages, an unaligned address and length are expanded to page boundaries
 * and OldProtection describes the prior protection of the first affected page. After successful process reference,
 * the entry copies its captured base, size and old-protection values back even when the helper fails;
 * do not assume failure leaves all output storage untouched.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtProtectVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG NewProtection,
    _Out_ PULONG OldProtection
    );

/**
 * The NtQueryVirtualMemory routine queries information about a region of virtual memory in a process.
 *
 * \param ProcessHandle A handle to the process whose memory information is to be queried.
 * \param BaseAddress A pointer to the base address of the region of pages to be queried.
 * \param MemoryInformationClass The type of information to be queried.
 * \param MemoryInformation A pointer to the class-specific information buffer.
 * MemoryPhysicalContiguityInformation and MemoryImageExtensionInformation require
 * initialized input fields as well as writable output storage.
 * \param MemoryInformationLength The size of the buffer pointed to by the MemoryInformation parameter.
 * \param ReturnLength A pointer to a variable that receives the number of bytes returned in the MemoryInformation buffer.
 * \return NTSTATUS Successful or errant status.
 * \remarks MemoryBasicInformation reports the containing region, including allocation base, state,
 * protection and type, and uses the caller architecture's MEMORY_BASIC_INFORMATION layout. Other Infoclass
 * have separate capture, access, sizing and input/output requirements; this is not a uniform output-only query family.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueryVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ MEMORY_INFORMATION_CLASS MemoryInformationClass,
    _Out_writes_bytes_(MemoryInformationLength) PVOID MemoryInformation,
    _In_ SIZE_T MemoryInformationLength,
    _Out_opt_ PSIZE_T ReturnLength
    );

// rev
/**
 * The NtWow64QueryVirtualMemory64 routine queries information about a region of virtual memory in a 64-bit process from a 32-bit process.
 *
 * \param ProcessHandle A handle to the process whose memory information is to be queried.
 * \param BaseAddress A pointer to the base address of the region of pages to be queried.
 * \param MemoryInformationClass The type of information to be queried.
 * \param MemoryInformation A pointer to a buffer that receives the memory information.
 * \param MemoryInformationLength The size of the buffer pointed to by the MemoryInformation parameter.
 * \param ReturnLength A pointer to a variable that receives the number of bytes returned in the MemoryInformation buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
NtWow64QueryVirtualMemory64(
    _In_ HANDLE ProcessHandle,
    _In_opt_ ULONGLONG BaseAddress,
    _In_ MEMORY_INFORMATION_CLASS MemoryInformationClass,
    _Out_writes_bytes_(MemoryInformationLength) PVOID MemoryInformation,
    _In_ ULONGLONG MemoryInformationLength,
    _Out_opt_ PULONGLONG ReturnLength
    );

/**
 * The NtFlushVirtualMemory routine flushes the instruction cache for a specified process.
 *
 * \param ProcessHandle A handle to the process whose instruction cache is to be flushed.
 * \param BaseAddress A pointer to the base address of the memory region to be flushed.
 * \param RegionSize A pointer to a variable that specifies the size of the region to be flushed.
 * \param IoStatus A pointer to an IO_STATUS_BLOCK structure that receives the status of the flush operation.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use for flushing modifications in a mapped data-file view. On the native path,
 * after process reference, BaseAddress is rounded down to a page and RegionSize and IoStatus are copied back
 * even if the flush helper fails. Inspect both the returned status and I/O status rather than relying on preserved inputs.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFlushVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _Out_ PIO_STATUS_BLOCK IoStatus
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#if (PHNT_MODE != PHNT_MODE_KERNEL)
typedef enum _VIRTUAL_MEMORY_INFORMATION_CLASS
{
    VmPrefetchInformation,                      // s: MEMORY_PREFETCH_INFORMATION
    VmPagePriorityInformation,                  // s: MEMORY_PAGE_PRIORITY_INFORMATION (PagePriority 0..5)
    VmCfgCallTargetInformation,                 // s: CFG_CALL_TARGET_LIST_INFORMATION // REDSTONE2
    VmPageDirtyStateInformation,                // s: MEMORY_PAGE_DIRTY_STATE_INFORMATION // REDSTONE3
    VmImageHotPatchInformation,                 // s: ULONG // since 19H1
    VmPhysicalContiguityInformation,            // s: ULONG (page count) // since 20H1 // (requires SeLockMemoryPrivilege)
    VmVirtualMachinePrepopulateInformation,     // s: ULONG (must be zero)
    VmRemoveFromWorkingSetInformation,          // s: MEMORY_REMOVE_WORKING_SET_INFORMATION
    VmDiscardInformation,                       // s: MEMORY_DISCARD_INFORMATION // since 27H2
    MaxVmInfoClass
} VIRTUAL_MEMORY_INFORMATION_CLASS;
#else
#define VmPrefetchInformation 0x0
#define VmPagePriorityInformation 0x1
#define VmCfgCallTargetInformation 0x2
#define VmPageDirtyStateInformation 0x3
#define VmImageHotPatchInformation 0x4
#define VmPhysicalContiguityInformation 0x5
#define VmVirtualMachinePrepopulateInformation 0x6
#define VmRemoveFromWorkingSetInformation 0x7
#define VmDiscardInformation 0x8
#define MaxVmInfoClass 0x9
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#if (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * Attempt to populate specified single or multiple address ranges
 * into the process working set (bring pages into physical memory).
 */
#define VM_PREFETCH_TO_WORKING_SET 0x1

// rev
/**
 * The MEMORY_PREFETCH_INFORMATION structure defines prefetch-control flags that
 * determine how prefetch operations are executed on the supplied address ranges.
 *
 * \remarks The behavior and success of prefetch operations depend on OS policy,
 * working set limits, privileges, and presence of backing storage.
 * \sa NtSetInformationVirtualMemory, VIRTUAL_MEMORY_INFORMATION_CLASS, VmPrefetchInformation
 */
typedef struct _MEMORY_PREFETCH_INFORMATION
{
    ULONG Flags; // VM_PREFETCH_TO_WORKING_SET (other bits are unsupported)
} MEMORY_PREFETCH_INFORMATION, *PMEMORY_PREFETCH_INFORMATION;

// rev - VmPhysicalContiguityInformation consumes a ULONG page count, not a
// MiPageSizes index. On x64 the accepted values are 512 and 16
// (2097152 and 65536 bytes, respectively, with 4096-byte base pages).
// The operation requires SeLockMemoryPrivilege.
typedef struct _MEMORY_PHYSICAL_CONTIGUITY_SET_INFORMATION
{
    ULONG NumberOfPages;
} MEMORY_PHYSICAL_CONTIGUITY_SET_INFORMATION, *PMEMORY_PHYSICAL_CONTIGUITY_SET_INFORMATION;

//
// Page/memory priorities.
//

#define MEMORY_PRIORITY_LOWEST           0
#define MEMORY_PRIORITY_VERY_LOW         1
#define MEMORY_PRIORITY_LOW              2
#define MEMORY_PRIORITY_MEDIUM           3
#define MEMORY_PRIORITY_BELOW_NORMAL     4
#define MEMORY_PRIORITY_NORMAL           5
#define MEMORY_PRIORITY_ABOVE_NORMAL     6 // rev
#define MEMORY_PRIORITY_HIGH             7 // rev

// rev
#define VM_PAGE_PRIORITY_MIN MEMORY_PRIORITY_LOWEST
#define VM_PAGE_PRIORITY_MAX MEMORY_PRIORITY_NORMAL

// VmPagePriorityInformation
typedef struct _MEMORY_PAGE_PRIORITY_INFORMATION
{
    ULONG PagePriority; // VM_PAGE_PRIORITY_MIN..VM_PAGE_PRIORITY_MAX
} MEMORY_PAGE_PRIORITY_INFORMATION, *PMEMORY_PAGE_PRIORITY_INFORMATION;

// VmCfgCallTargetInformation
typedef struct _CFG_CALL_TARGET_LIST_INFORMATION
{
    ULONG NumberOfEntries;
    ULONG Reserved;
    PULONG NumberOfEntriesProcessed;
    PCFG_CALL_TARGET_INFO CallTargetInfo;
    PVOID Section; // since REDSTONE5
    ULONGLONG FileOffset;
} CFG_CALL_TARGET_LIST_INFORMATION, *PCFG_CALL_TARGET_LIST_INFORMATION;

// rev
// VmPageDirtyStateInformation
/**
 * The MEMORY_PAGE_DIRTY_STATE_INFORMATION structure controls dirty-state processing
 * for selected virtual address ranges. The operation requires
 * Flags == 0, applies only to the current process, and moves dirty PTE bits to PFNs
 * for eligible ranges. It is not the ResetWriteWatch interface.
 */
typedef struct _MEMORY_PAGE_DIRTY_STATE_INFORMATION
{
    ULONG Flags; // Must be zero
} MEMORY_PAGE_DIRTY_STATE_INFORMATION, *PMEMORY_PAGE_DIRTY_STATE_INFORMATION;

// rev
/**
 * Valid flags for MEMORY_REMOVE_WORKING_SET_INFORMATION.Flags.
 *
 * \remarks Used with NtSetInformationVirtualMemory(VmRemoveFromWorkingSetInformation)
 * to request trimming pages from the process working set for the supplied ranges.
 * This does not decommit memory and does not change protection; trimmed pages remain
 * valid virtual memory and are faulted back on next access.
 */
// Descriptive PHNT names for the kernel flags.
// DEFAULT permits the kernel to recognize eligible all-zero pages and replace
// their trimmed PTEs with demand-zero entries. It does not zero nonzero data.
// Bit 0 maps to internal trim flag 4, which skips MiConfirmPageIsZero and
// MiRewriteTrimPteAsDemandZero in MiWsleFree. It does not force additional pages
// out of the working set or bypass the normal page-eligibility checks.
#define MEMORY_REMOVE_WORKING_SET_FLAG_DEFAULT 0x00000000ul
#define MEMORY_REMOVE_WORKING_SET_FLAG_NO_ZERO_PAGE_OPTIMIZATION 0x00000001ul

// rev
/**
 * The MEMORY_REMOVE_WORKING_SET_INFORMATION structure defines control flags for
 * VmRemoveFromWorkingSetInformation operations.
 *
 * \remarks The memory manager processes each MEMORY_RANGE_ENTRY and attempts to
 * remove resident pages from the target process working set. This is a trim
 * operation (resident-set management), not an unmap or free operation.
 *
 * Removing resident pages from a process reduces its working set,
 * which frees physical RAM for other work without destroying the process's
 * virtual memory mappings. Use MEMORY_REMOVE_WORKING_SET_FLAG_DEFAULT (0) for
 * normal trimming, or MEMORY_REMOVE_WORKING_SET_FLAG_NO_ZERO_PAGE_OPTIMIZATION (1)
 * to disable the eligible-zero-page demand-zero optimization. Both preserve the
 * contents of the virtual allocation; neither decommits it or changes protection.
 * All other flag bits are rejected with
 * STATUS_INVALID_PARAMETER_5. Whether a particular page can be trimmed is decided
 * by the kernel; disabling the optimization does not guarantee physical residency.
 */
typedef struct _MEMORY_REMOVE_WORKING_SET_INFORMATION
{
    ULONG Flags; // MEMORY_REMOVE_WORKING_SET_FLAG_DEFAULT or MEMORY_REMOVE_WORKING_SET_FLAG_NO_ZERO_PAGE_OPTIMIZATION.
} MEMORY_REMOVE_WORKING_SET_INFORMATION, *PMEMORY_REMOVE_WORKING_SET_INFORMATION;

// private
/**
 * The MEMORY_DISCARD_INFORMATION structure is used with VmDiscardInformation.
 */
typedef struct _MEMORY_DISCARD_INFORMATION
{
    ULONG Flags;
    SIZE_T PagesProcessed;
} MEMORY_DISCARD_INFORMATION, *PMEMORY_DISCARD_INFORMATION;

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
/**
 * The MEMORY_RANGE_ENTRY structure describes a contiguous region of virtual address space.
 */
typedef struct _MEMORY_RANGE_ENTRY
{
    PVOID VirtualAddress;        // A pointer to the starting virtual address of the region.
    SIZE_T NumberOfBytes;        // The size, in bytes, of the region.
} MEMORY_RANGE_ENTRY, *PMEMORY_RANGE_ENTRY;

/**
 * The NtSetInformationVirtualMemory routine performs an operation on a specified list of address ranges in the user address space of a process.
 *
 * \param ProcessHandle Specifies an open handle for the process in the context of which the operation is to be performed. This handle cannot be invalid.
 * \param VmInformationClass Specifies the type of operation to perform.
 * \param NumberOfEntries Number of entries in the array pointed to by the VirtualAddresses parameter. This parameter cannot be 0.
 * \param VirtualAddresses Pointer to an array of MEMORY_RANGE_ENTRY structures in which each entry specifies a virtual address range to be processed.
 * The virtual address ranges may cover any part of the process address space accessible by the target process.
 * \param VmInformation A pointer to a buffer that contains memory information.
 * For VmPrefetchInformation this parameter cannot be NULL and points to
 * MEMORY_PREFETCH_INFORMATION. Use Flags == 0 for compatibility;
 * the kernel also accepts VM_PREFETCH_TO_WORKING_SET (1).
 * \param VmInformationLength The size of the buffer pointed to by VmInformation.
 * If VmInformationClass is VmPrefetchInformation, this must be sizeof (ULONG).
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/nf-ntifs-zwsetinformationvirtualmemory
 * \remarks The VmPhysicalContiguityInformation path can
 * reach on-demand large-page coalescing, which records an internal timestamp
 * using KeQueryUnbiasedInterruptTimePrecise.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetInformationVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_ VIRTUAL_MEMORY_INFORMATION_CLASS VmInformationClass,
    _In_ SIZE_T NumberOfEntries,
    _In_reads_(NumberOfEntries) PMEMORY_RANGE_ENTRY VirtualAddresses,
    _In_reads_bytes_(VmInformationLength) PVOID VmInformation,
    _In_ ULONG VmInformationLength
    );

#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

#define MAP_PROCESS 1 // Process WorkingSet
#define MAP_SYSTEM 2 // Physical Memory // (requires SeLockMemoryPrivilege)

/**
 * The NtLockVirtualMemory routine locks the specified region of the process's virtual address space into physical memory,
 * ensuring that subsequent access to the region will not incur a page fault.
 *
 * \param ProcessHandle A handle to the process whose virtual address space is to be locked.
 * \param BaseAddress A pointer to the base address of the region of pages to be locked.
 * \param RegionSize The size of the region to be locked, in bytes. The size is rounded up to the nearest multiple of PAGE_SIZE.
 * \param MapType A bitmask containing one or more flags that specify the type of operations to be performed.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtuallock
 * \remarks MapType must be nonzero and contain only bits 0x1 and 0x2. The common capture helper
 * checks SeLockMemoryPrivilege when bit 0x2 is requested; ordinary bit 0x1 still depends on working-set limits.
 * Pair successful locking with NtUnlockVirtualMemory; locking is not allocation or a permanent pin for device DMA.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtLockVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG MapType
    );

/**
 * The NtUnlockVirtualMemory routine unlocks a specified range of pages in the virtual address space of a process,
 * enabling the system to swap the pages out to the paging file if necessary.
 *
 * \param ProcessHandle A handle to the process whose virtual address space is to be unlocked.
 * \param BaseAddress A pointer to the base address of the region of pages to be unlocked.
 * \param RegionSize The size of the region to be unlocked, in bytes. The size is rounded up to the nearest multiple of PAGE_SIZE.
 * \param MapType A bitmask containing one or more flags that specify the type of operations to be performed.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualunlock
 * \remarks Shares MapType and range validation with NtLockVirtualMemory: nonzero bits within 0x3,
 * with SeLockMemoryPrivilege checked for bit 0x2. Unlocking changes residency policy, not reservation ownership;
 * it neither releases a private allocation nor unmaps a section view.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtUnlockVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG MapType
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Sections
//

// NtQuerySection accepts classes 0..3 only.
// Class 4 is implemented by the internal MmGetSectionInformation helper,
// but is rejected by NtQuerySection. Retain it for other implementations.
typedef enum _SECTION_INFORMATION_CLASS
{
    SectionBasicInformation,            // q; SECTION_BASIC_INFORMATION
    SectionImageInformation,            // q; SECTION_IMAGE_INFORMATION
    SectionRelocationInformation,       // q; SECTION_RELOCATION_INFORMATION // since WIN7
    SectionOriginalBaseInformation,     // q; SECTION_ORIGINAL_BASE_INFORMATION // since REDSTONE
    SectionInternalImageInformation,    // q; SECTION_INTERNAL_IMAGE_INFORMATION // since REDSTONE2
    MaxSectionInfoClass
} SECTION_INFORMATION_CLASS;

/**
 * The SECTION_BASIC_INFORMATION structure contains basic information about an image section.
 * \sa https://learn.microsoft.com/en-us/windows/win32/devnotes/ntquerysection
 */
typedef struct _SECTION_BASIC_INFORMATION
{
    PVOID BaseAddress;              // The base virtual address of the section if the section is based.
    ULONG AllocationAttributes;     // The allocation attributes flags.
    LARGE_INTEGER MaximumSize;      // The maximum size of the section in bytes.
} SECTION_BASIC_INFORMATION, *PSECTION_BASIC_INFORMATION;

/**
 * The SECTION_IMAGE_INFORMATION structure contains detailed information about an image section.
 */
typedef struct _SECTION_IMAGE_INFORMATION
{
    PVOID TransferAddress;          // The address of the image entry point function.
    ULONG ZeroBits;                 // The number of high-order address bits that must be zero in the image base address.
    SIZE_T MaximumStackSize;        // The maximum stack size of threads from the PE file header.
    SIZE_T CommittedStackSize;      // The initial stack size of threads from the PE file header.
    ULONG SubSystemType;            // The image subsystem from the PE file header (e.g., Windows GUI, Windows CUI, POSIX).
    union
    {
        struct
        {
            USHORT SubSystemMinorVersion;
            USHORT SubSystemMajorVersion;
        };
        ULONG SubSystemVersion;
    };
#if !defined(_AMD64_) || PHNT_VERSION >= PHNT_WINDOWS_10
    union
    {
        struct
        {
            USHORT MajorOperatingSystemVersion;
            USHORT MinorOperatingSystemVersion;
        };
        ULONG OperatingSystemVersion;
    };
#else
    ULONG GpValue;
#endif
    USHORT ImageCharacteristics;    // The image characteristics from the PE file header.
    USHORT DllCharacteristics;      // The DLL characteristics flags (e.g., ASLR, NX compatibility).
    USHORT Machine;                 // The image architecture (e.g., x86, x64, ARM).
    BOOLEAN ImageContainsCode;      // The image contains native executable code.
    union
    {
        UCHAR ImageFlags;
        struct
        {
            UCHAR ComPlusNativeReady : 1;           // The image contains precompiled .NET assembly generated by NGEN (Native Image Generator).
            UCHAR ComPlusILOnly : 1;                // the image contains only Microsoft Intermediate Language (IL) assembly.
            UCHAR ImageDynamicallyRelocated : 1;    // The image was mapped using a random base address rather than the preferred base address.
            UCHAR ImageMappedFlat : 1;              // The image was mapped using a single contiguous region, rather than separate regions for each section.
#if defined(_AMD64_) && PHNT_VERSION < PHNT_WINDOWS_8
            UCHAR Reserved : 4;
#elif defined(_AMD64_) && PHNT_VERSION < PHNT_WINDOWS_10
            UCHAR BaseBelow4gb : 1;
            UCHAR Reserved : 3;
#else
            UCHAR BaseBelow4gb : 1;                 // The image was mapped using a base address below the 4 GB boundary.
            UCHAR ComPlusPrefer32bit : 1;           // The image prefers to run as a 32-bit process, even on a 64-bit system.
            UCHAR Reserved : 2;
#endif
        };
    };
    ULONG LoaderFlags;               // Reserved by ntdll.dll for the Windows loader.
    ULONG ImageFileSize;             // The size of the image, in bytes, including all headers.
    ULONG CheckSum;                  // The image file checksum, from the PE optional header.
} SECTION_IMAGE_INFORMATION, *PSECTION_IMAGE_INFORMATION;

/**
 * The SECTION_RELOCATION_INFORMATION structure receives the relocation delta of an image section.
 *
 * Returned by NtQuerySection with SectionRelocationInformation (class 2).
 * The value describes the section's image relocation, not the base address of
 * an arbitrary view mapped by the caller.
 */
typedef struct _SECTION_RELOCATION_INFORMATION
{
    ULONG_PTR RelocationDelta;                  // Pointer-sized image relocation displacement, in bytes.
} SECTION_RELOCATION_INFORMATION, *PSECTION_RELOCATION_INFORMATION;

/**
 * The SECTION_ORIGINAL_BASE_INFORMATION structure receives the original image base address of an image section.
 *
 * Returned by NtQuerySection with SectionOriginalBaseInformation (class 3).
 * This is the image base before relocation, not necessarily the address of a
 * view in the calling process. The value is informational and must not be
 * dereferenced merely because the query succeeded.
 */
typedef struct _SECTION_ORIGINAL_BASE_INFORMATION
{
    PVOID BaseAddress;                          // Original image base address before the section's relocation.
} SECTION_ORIGINAL_BASE_INFORMATION, *PSECTION_ORIGINAL_BASE_INFORMATION;

/**
 * The SECTION_INTERNAL_IMAGE_INFORMATION structure contains information about Control Flow Guard (CFG) features required by the image section.
 */
typedef struct _SECTION_INTERNAL_IMAGE_INFORMATION
{
    SECTION_IMAGE_INFORMATION SectionInformation;
    union
    {
        ULONG ExtendedFlags;
        struct
        {
            ULONG ImageExportSuppressionEnabled : 1;
            ULONG ImageCetShadowStacksReady : 1; // 20H1
            ULONG ImageXfgEnabled : 1; // 20H2
            ULONG ImageCetShadowStacksStrictMode : 1;
            ULONG ImageCetSetContextIpValidationRelaxedMode : 1;
            ULONG ImageCetDynamicApisAllowInProc : 1;
            ULONG ImageCetDowngradeReserved1 : 1;
            ULONG ImageCetDowngradeReserved2 : 1;
            ULONG ImageExportSuppressionInfoPresent : 1;
            ULONG ImageCfgEnabled : 1;
            ULONG Reserved : 22;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} SECTION_INTERNAL_IMAGE_INFORMATION, *PSECTION_INTERNAL_IMAGE_INFORMATION;

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * The SECTION_INHERIT structure specifies how the mapped view of the section is to be shared with child processes.
 */
typedef enum _SECTION_INHERIT
{
    ViewShare = 1, // The mapped view of the section will be mapped into any child processes created by the process.
    ViewUnmap = 2  // The mapped view of the section will not be mapped into any child processes created by the process.
} SECTION_INHERIT;
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * The NtCreateSection routine creates a section object.
 *
 * \param SectionHandle Pointer to a variable that receives a handle to the section object.
 * \param DesiredAccess The access mask that specifies the requested access to the section object.
 * \param ObjectAttributes Optional object name, attributes and security descriptor for the section object.
 * \param MaximumSize The maximum size, in bytes, of the section. The actual size when backed by the paging file,
 * or the maximum the file can be extended or mapped when backed by an ordinary file.
 * \param SectionPageProtection Specifies the protection to place on each page in the section.
 * \param AllocationAttributes A bitmask of SEC_XXX flags that determines the allocation attributes of the section.
 * \param FileHandle Optionally specifies a handle for an open file object. If the value of FileHandle is NULL,
 * the section is backed by the paging file. Otherwise, the section is backed by the specified file.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwcreatesection
 * \remarks The section handle and mapped views have separate lifetimes: close each ordinary handle
 * with NtClose and remove each mapped view with NtUnmapViewOfSection. A NULL FileHandle with SEC_COMMIT
 * creates paging-file-backed shared storage; it does not create or reconfigure a system paging file.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateSection(
    _Out_ PHANDLE SectionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PLARGE_INTEGER MaximumSize,
    _In_ ULONG SectionPageProtection,
    _In_ ULONG AllocationAttributes,
    _In_opt_ HANDLE FileHandle
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10_RS5)
/**
 * The NtCreateSectionEx routine creates a section object.
 *
 * \param SectionHandle Pointer to a variable that receives a handle to the section object.
 * \param DesiredAccess The access mask that specifies the requested access to the section object.
 * \param ObjectAttributes Optional object name, attributes and security descriptor for the section object.
 * \param MaximumSize The maximum size, in bytes, of the section. The actual size when backed by the paging file,
 * or the maximum the file can be extended or mapped when backed by an ordinary file.
 * \param SectionPageProtection Specifies the protection to place on each page in the section.
 * \param AllocationAttributes A bitmask of SEC_XXX flags that determines the allocation attributes of the section.
 * \param FileHandle Optionally specifies a handle for an open file object. If the value of FileHandle is NULL,
 * the section is backed by the paging file. Otherwise, the section is backed by the specified file.
 * \param ExtendedParameters An optional pointer to one or more extended parameters of type MEM_EXTENDED_PARAMETER.
 * \param ExtendedParameterCount Specifies the number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwcreatesection
 * \remarks The NULL/zero extended-parameter form creates ordinary sections like NtCreateSection.
 * The returned section is an ordinary object-manager handle, unlike the ALPC section identifier returned by
 * NtAlpcCreatePortSection. Mapping and view cleanup remain separate operations.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateSectionEx(
    _Out_ PHANDLE SectionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PLARGE_INTEGER MaximumSize,
    _In_ ULONG SectionPageProtection,
    _In_ ULONG AllocationAttributes,
    _In_opt_ HANDLE FileHandle,
    _Inout_updates_opt_(ExtendedParameterCount) PMEM_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_RS5)

/**
 * The NtOpenSection routine opens a handle for an existing section object.
 *
 * \param SectionHandle Handle to a process object that was previously passed to NtMapViewOfSection.
 * \param DesiredAccess The access mask that specifies the requested access to the section object.
 * \param ObjectAttributes Pointer to an OBJECT_ATTRIBUTES structure that specifies the object name and other attributes.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwopensection
 * \remarks Opens a named section for the requested access; it does not map the section.
 * The native entry copies its initially NULL handle slot to SectionHandle even on a name-lookup failure.
 * Close a successful handle with NtClose; closing the final named-section reference removes its temporary name.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenSection(
    _Out_ PHANDLE SectionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes
    );

/**
 * The NtMapViewOfSection routine maps a view of a section into the virtual address space of a subject process.
 *
 * \param SectionHandle A handle to an existing section object.
 * \param ProcessHandle A handle to the object that represents the process that the view should be mapped into. The handle must have been opened with PROCESS_VM_OPERATION access.
 * \param BaseAddress A pointer to a variable that receives the base address of the view. If the value is not NULL, the view is allocated starting at the specified virtual address rounded down to the next 64-kilobyte address boundary.
 * \param ZeroBits The number of high-order address bits that must be zero in the base address of the section view. The value of this parameter must be less than 21 and is used only if BaseAddress is NULL.
 * \param CommitSize Specifies the size, in bytes, of the initially committed region of the view. CommitSize is meaningful only for page-file backed sections and is rounded up to the nearest multiple of PAGE_SIZE.
 * \param SectionOffset A pointer to a variable that receives the offset, in bytes, from the beginning of the section to the view.
 * \param ViewSize A pointer to a variable that specifies the size of the view in bytes. If the initial value is zero, NtMapViewOfSection maps a view of the section that starts at SectionOffset and continues to the end of the section.
 * \param InheritDisposition A value that specifies how the view is to be shared with child processes.
 * \param AllocationType Specifies the type of allocation to be performed for the specified region of pages. The valid flags are MEM_RESERVE, MEM_TOP_DOWN, MEM_LARGE_PAGES, MEM_DIFFERENT_IMAGE_BASE_OK and MEM_REPLACE_PLACEHOLDER. Although MEM_COMMIT is not allowed, it is implied unless MEM_RESERVE is specified.
 * \param PageProtection Specifies the page protection to be applied to the mapped view. Not used with SEC_IMAGE, must be set to PAGE_READONLY for SEC_IMAGE_NO_EXECUTE. For non-image sections, the value must be compatible with the section's page protection from NtCreateSection.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwmapviewofsection
 * \remarks Use to establish a view of a section in a process. Ordinary section offsets obey allocation
 * granularity constraints while the resulting view size is page-rounded. Two writable views of one paging-file-backed
 * section share the same storage; each view must be unmapped separately, independently of closing section handles.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtMapViewOfSection(
    _In_ HANDLE SectionHandle,
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*ViewSize) _Writable_bytes_(*ViewSize) _Post_readable_byte_size_(*ViewSize)) PVOID *BaseAddress,
    _In_ ULONG_PTR ZeroBits,
    _In_ SIZE_T CommitSize,
    _Inout_opt_ PLARGE_INTEGER SectionOffset,
    _Inout_ PSIZE_T ViewSize,
    _In_ SECTION_INHERIT InheritDisposition,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10_RS4)
/**
 * The NtMapViewOfSectionEx routine maps a view of a section into the virtual address space of a subject process.
 *
 * \param SectionHandle A handle to an existing section object.
 * \param ProcessHandle A handle to the object that represents the process that the view should be mapped into. The handle must have been opened with PROCESS_VM_OPERATION access.
 * \param BaseAddress A pointer to a variable that receives the base address of the view. If the value is not NULL, the view is allocated starting at the specified virtual address rounded down to the next 64-kilobyte address boundary.
 * \param SectionOffset A pointer to a variable that receives the offset, in bytes, from the beginning of the section to the view.
 * \param ViewSize A pointer to a variable that specifies the size of the view in bytes. If the initial value is zero, NtMapViewOfSection maps a view of the section that starts at SectionOffset and continues to the end of the section.
 * \param AllocationType Specifies the type of allocation to be performed for the specified region of pages. The valid flags are MEM_RESERVE, MEM_TOP_DOWN, MEM_LARGE_PAGES, MEM_DIFFERENT_IMAGE_BASE_OK and MEM_REPLACE_PLACEHOLDER. Although MEM_COMMIT is not allowed, it is implied unless MEM_RESERVE is specified.
 * \param PageProtection Specifies the page protection to be applied to the mapped view. Not used with SEC_IMAGE, must be set to PAGE_READONLY for SEC_IMAGE_NO_EXECUTE. For non-image sections, the value must be compatible with the section's page protection from NtCreateSection.
 * \param ExtendedParameters An optional pointer to one or more extended parameters of type MEM_EXTENDED_PARAMETER.
 * \param ExtendedParameterCount Specifies the number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwmapviewofsectionex
 * \remarks The NULL/zero extended-parameter form supports ordinary shared mappings. It does not
 * take the legacy ZeroBits, CommitSize or InheritDisposition arguments; do not copy a legacy call argument list
 * into this declaration. Placeholder replacement and nonzero extended parameters require additional contracts.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtMapViewOfSectionEx(
    _In_ HANDLE SectionHandle,
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*ViewSize) _Writable_bytes_(*ViewSize) _Post_readable_byte_size_(*ViewSize)) PVOID *BaseAddress,
    _Inout_opt_ PLARGE_INTEGER SectionOffset,
    _Inout_ PSIZE_T ViewSize,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection,
    _Inout_updates_opt_(ExtendedParameterCount) PMEM_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_RS4)

/**
 * The NtUnmapViewOfSection routine unmaps a view of a section from the virtual address space of a subject process.
 *
 * \param ProcessHandle Handle to a process object that was previously passed to NtMapViewOfSection.
 * \param BaseAddress Pointer to the base virtual address of the view to unmap. This value can be any virtual address within the view.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwunmapviewofsection
 * \remarks An address within a mapped view identifies the whole view to remove; this is not a
 * subrange decommit. Other views and ordinary section handles remain valid and retain separate cleanup obligations.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtUnmapViewOfSection(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
/**
 * The NtUnmapViewOfSectionEx routine unmaps a view of a section from the virtual address space of a subject process.
 *
 * \param ProcessHandle Handle to a process object that was previously passed to NtMapViewOfSection.
 * \param BaseAddress Pointer to the base virtual address of the view to unmap. This value can be any virtual address within the view.
 * \param Flags Additional flags for the unmap operation.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/wdm/nf-wdm-zwunmapviewofsection
 * \remarks The entry rejects Flags containing bits outside 0x3 with STATUS_INVALID_PARAMETER_3.
 * Flags zero performs ordinary view removal. The special nonzero modes must not be inferred from successful
 * zero-flag unmapping or substituted for MEM_RELEASE on a private reservation.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtUnmapViewOfSectionEx(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ ULONG Flags
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

/**
 * The NtExtendSection routine extends the size of an existing section object.
 *
 * \param SectionHandle A handle to the section object to extend.
 * \param NewSectionSize A pointer to a LARGE_INTEGER that specifies the new section size, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Extends eligible file-backed sections, not private reservations. The native LARGE_INTEGER
 * in/out size is probed with 4-byte alignment and is copied back after the extension helper returns.
 * Query SectionBasicInformation to observe the resulting section size; existing views do not automatically grow.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtExtendSection(
    _In_ HANDLE SectionHandle,
    _Inout_ PLARGE_INTEGER NewSectionSize
    );

/**
 * The NtQuerySection routine provides the capability to determine the base address, size, granted access, and allocation of an opened section object.
 *
 * \param SectionHandle An open handle to a section object.
 * \param SectionInformationClass The section information class about which to retrieve information.
 * \param SectionInformation A pointer to a buffer that receives the specified information. The format and content of the buffer depend on the specified section class.
 * \param SectionInformationLength Specifies the length in bytes of the section information buffer.
 * \param ReturnLength An optional pointer which, if specified, receives the number of bytes placed in the section information buffer.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/devnotes/ntquerysection
 * \remarks On the native x64 entry, minimum lengths are 24 bytes for class 0, 64 for class 1,
 * and 8 for classes 2 and 3, with 4-byte output alignment. The optional ReturnLength is native SIZE_T.
 * WoW64 converts supported records and lengths; use the architecture-specific declaration, not x64 constants
 * as the size of a 32-bit SectionBasicInformation buffer.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQuerySection(
    _In_ HANDLE SectionHandle,
    _In_ SECTION_INFORMATION_CLASS SectionInformationClass,
    _Out_writes_bytes_(SectionInformationLength) PVOID SectionInformation,
    _In_ SIZE_T SectionInformationLength,
    _Out_opt_ PSIZE_T ReturnLength
    );

/**
 * The NtAreMappedFilesTheSame routine determines whether two mapped files are the same.
 *
 * \param File1MappedAsAnImage A pointer to the base address of the first file mapped as an image.
 * \param File2MappedAsFile A pointer to the base address of the second file mapped as a file.
 * \return NTSTATUS Returns STATUS_SUCCESS if the files are the same; otherwise, an appropriate NTSTATUS error code.
 * \remarks The first address normally identifies an image mapping and the second a data-file mapping in the
 * current process. This is not a general equality test for two data views or two paging-file-backed views.
 * Distinct data views of the same ordinary file return STATUS_NOT_SAME_DEVICE, and distinct
 * paging-file-backed views return STATUS_CONFLICTING_ADDRESSES; image/data views of the same file succeed.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAreMappedFilesTheSame(
    _In_ PVOID File1MappedAsAnImage,
    _In_ PVOID File2MappedAsFile
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Memory Partitions
//

#ifndef MEMORY_CURRENT_PARTITION_HANDLE
#define MEMORY_CURRENT_PARTITION_HANDLE         ((HANDLE)(LONG_PTR)-1)
#endif // MEMORY_CURRENT_PARTITION_HANDLE

#ifndef MEMORY_SYSTEM_PARTITION_HANDLE
#define MEMORY_SYSTEM_PARTITION_HANDLE          ((HANDLE)(LONG_PTR)-2)
#endif // MEMORY_SYSTEM_PARTITION_HANDLE

#ifndef MEMORY_EXISTING_VAD_PARTITION_HANDLE
#define MEMORY_EXISTING_VAD_PARTITION_HANDLE    ((HANDLE)(LONG_PTR)-3)
#endif // MEMORY_EXISTING_VAD_PARTITION_HANDLE

#ifndef MEMORY_PARTITION_QUERY_ACCESS
#define MEMORY_PARTITION_QUERY_ACCESS 0x0001
#define MEMORY_PARTITION_MODIFY_ACCESS 0x0002
#define MEMORY_PARTITION_ALL_ACCESS \
    (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | MEMORY_PARTITION_QUERY_ACCESS | MEMORY_PARTITION_MODIFY_ACCESS)
#endif // MEMORY_PARTITION_QUERY_ACCESS

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * The PARTITION_INFORMATION_CLASS enumeration selects a memory-partition query or management operation for NtManagePartition.
 *
 * The selected class determines the PartitionInformation buffer layout, its
 * input/output direction, required access rights, and whether SourceHandle is
 * used in addition to TargetHandle. SourceHandle is required by the move-memory
 * operation; the other classes require it to be NULL.
 */
typedef enum _PARTITION_INFORMATION_CLASS
{
    SystemMemoryPartitionInformation,                   // q: MEMORY_PARTITION_CONFIGURATION_INFORMATION
    SystemMemoryPartitionMoveMemory,                    // s: MEMORY_PARTITION_TRANSFER_INFORMATION
    SystemMemoryPartitionAddPagefile,                   // s: MEMORY_PARTITION_PAGEFILE_INFORMATION
    SystemMemoryPartitionCombineMemory,                 // qs: MEMORY_PARTITION_PAGE_COMBINE_INFORMATION
    SystemMemoryPartitionInitialAddMemory,              // qs: MEMORY_PARTITION_INITIAL_ADD_INFORMATION
    SystemMemoryPartitionGetMemoryEvents,               // qs: MEMORY_PARTITION_MEMORY_EVENTS_INFORMATION // since REDSTONE2
    SystemMemoryPartitionSetAttributes,                 // s: MEMORY_PARTITION_ATTRIBUTES_INFORMATION
    SystemMemoryPartitionNodeInformation,               // qs: MEMORY_PARTITION_NODE_INFORMATION
    SystemMemoryPartitionCreateLargePages,              // qs: MEMORY_PARTITION_LARGE_PAGE_INFORMATION
    SystemMemoryPartitionDedicatedMemoryInformation,    // q: MEMORY_PARTITION_DEDICATED_MEMORY_INFORMATION (variable-length)
    SystemMemoryPartitionOpenDedicatedMemory,           // qs: MEMORY_PARTITION_OPEN_DEDICATED_MEMORY_INFORMATION // 10
    SystemMemoryPartitionMemoryChargeAttributes,        // qs: MEMORY_PARTITION_MEMORY_CHARGE_INFORMATION
    SystemMemoryPartitionClearAttributes,               // s: MEMORY_PARTITION_ATTRIBUTES_INFORMATION
    SystemMemoryPartitionSetMemoryThresholds,           // s: MEMORY_PARTITION_MEMORY_THRESHOLDS // since WIN11
    SystemMemoryPartitionMemoryListCommand,             // s: MEMORY_PARTITION_MEMORY_LIST_COMMAND // since 24H2
    SystemMemoryPartitionSetTraceOptions,               // s: MEMORY_PARTITION_TRACE_OPTIONS // since 27H2
    SystemMemoryPartitionSetAgingOptions,               // s: MEMORY_PARTITION_SET_AGING_OPTIONS_INFORMATION
    SystemMemoryPartitionQueryPagefileInformation,      // q: MEMORY_PARTITION_PAGEFILE_QUERY_INFORMATION
    SystemMemoryPartitionQueryPhysicalContiguityInformation, // q: MEMORY_PARTITION_PHYSICAL_CONTIGUITY_INFORMATION
    SystemMemoryPartitionSetNodeInformation,            // s: MEMORY_PARTITION_SET_NODE_INFORMATION
    SystemMemoryPartitionMax
} PARTITION_INFORMATION_CLASS, *PPARTITION_INFORMATION_CLASS;
#else
#define SystemMemoryPartitionInformation 0x0
#define SystemMemoryPartitionMoveMemory 0x1
#define SystemMemoryPartitionAddPagefile 0x2
#define SystemMemoryPartitionCombineMemory 0x3
#define SystemMemoryPartitionInitialAddMemory 0x4
#define SystemMemoryPartitionGetMemoryEvents 0x5
#define SystemMemoryPartitionSetAttributes 0x6
#define SystemMemoryPartitionNodeInformation 0x7
#define SystemMemoryPartitionCreateLargePages 0x8
#define SystemMemoryPartitionDedicatedMemoryInformation 0x9
#define SystemMemoryPartitionOpenDedicatedMemory 0xA
#define SystemMemoryPartitionMemoryChargeAttributes 0xB
#define SystemMemoryPartitionClearAttributes 0xC
#define SystemMemoryPartitionSetMemoryThresholds 0xD
#define SystemMemoryPartitionMemoryListCommand 0xE
#define SystemMemoryPartitionSetTraceOptions 0xF
#define SystemMemoryPartitionSetAgingOptions 0x10
#define SystemMemoryPartitionQueryPagefileInformation 0x11
#define SystemMemoryPartitionQueryPhysicalContiguityInformation 0x12
#define SystemMemoryPartitionSetNodeInformation 0x13
#define SystemMemoryPartitionMax 0x14
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * The MEMORY_PARTITION_CONFIGURATION_INFORMATION structure supplies query Infoclass and receives memory usage statistics for a partition.
 *
 * Used with NtManagePartition(SystemMemoryPartitionInformation). Initialize
 * Flags, NumaNode, and Channel before calling. Counts and commitment limits
 * are expressed in pages, not bytes; the x64 build uses 4096-byte
 * base pages, including when reporting huge-page counts.
 */
typedef struct _MEMORY_PARTITION_CONFIGURATION_INFORMATION
{
    ULONG Flags;                                        // Input query mode: 0 or 1.
    ULONG NumaNode;                                     // Input NUMA node index, or MAXULONG to aggregate all nodes.
    ULONG Channel;                                      // Input channel selector; must be MAXULONG.
    ULONG NumberOfNumaNodes;                            // Output system node count for an all-node query; zero for a node-specific query.
    SIZE_T ResidentAvailablePages;                      // Resident-available page accounting for the partition; zero for node-specific or huge-page queries.
    SIZE_T CommittedPages;                              // Current partition commit charge, in pages; zero for node-specific or huge-page queries.
    SIZE_T CommitLimit;                                 // Current partition commitment limit, in pages; zero for node-specific or huge-page queries.
    SIZE_T PeakCommitment;                              // Peak partition commitment, in pages; zero for node-specific or huge-page queries.
    SIZE_T TotalNumberOfPages;                          // Total physical pages reported for the selected query scope.
    SIZE_T AvailablePages;                              // Available pages, computed as ZeroPages + FreePages + StandbyPages.
    SIZE_T ZeroPages;                                   // Pages reported on the zeroed list for the selected scope.
    SIZE_T FreePages;                                   // Pages reported on the free list for the selected scope.
    SIZE_T StandbyPages;                                // Pages reported on the standby lists; zero for the huge-page query.
    SIZE_T StandbyPageCountByPriority[8];               // Standby page counts for priorities 0 through 7. Since REDSTONE2; zero for node-specific or huge-page queries.
    SIZE_T RepurposedPagesByPriority[8];                // Repurposed page counts for priorities 0 through 7; zero for node-specific or huge-page queries.
    SIZE_T MaximumCommitLimit;                          // Maximum partition commitment limit, in pages; zero for node-specific or huge-page queries.
    SIZE_T Reserved;                                    // Historical DonatedPagesToPartitions slot; returned as zero.
    ULONG PartitionId;                                  // Output identifier of the queried partition. Since REDSTONE3.
    //SIZE_T BadPages; // newer than 24H2
} MEMORY_PARTITION_CONFIGURATION_INFORMATION, *PMEMORY_PARTITION_CONFIGURATION_INFORMATION;

/**
 * The MEMORY_PARTITION_TRANSFER_INFORMATION structure describes a physical-page transfer between memory partitions.
 *
 * Input to NtManagePartition(SystemMemoryPartitionMoveMemory). SourceHandle
 * identifies the source partition and TargetHandle identifies the destination.
 * NumberOfPages is a count of physical base pages, not a byte count.
 */
typedef struct _MEMORY_PARTITION_TRANSFER_INFORMATION
{
    SIZE_T NumberOfPages;                               // Requested number of physical base pages to transfer; the helper treats zero as a no-op after handle validation.
    ULONG NumaNode;                                     // NUMA node index, or MAXULONG for the current thread's ideal node.
    ULONG Flags;                                        // Build-dependent transfer controls; use only a combination supported by the target kernel, not allocation MEM_* flags.
} MEMORY_PARTITION_TRANSFER_INFORMATION, *PMEMORY_PARTITION_TRANSFER_INFORMATION;

/**
 * The MEMORY_PARTITION_PAGEFILE_INFORMATION structure describes a paging file to add to a memory partition.
 *
 * Input to NtManagePartition(SystemMemoryPartitionAddPagefile). TargetHandle
 * identifies the partition and SourceHandle must be NULL. The counted file name
 * and its backing buffer must remain accessible for the duration of the call.
 * MinimumSize and MaximumSize are byte sizes, unlike the page counts in the
 * partition configuration and transfer structures.
 */
typedef struct _MEMORY_PARTITION_PAGEFILE_INFORMATION
{
    UNICODE_STRING PageFileName;                        // Input counted NT path naming the paging file; Length and MaximumLength are in bytes.
    LARGE_INTEGER MinimumSize;                          // Input minimum paging-file size, in bytes.
    LARGE_INTEGER MaximumSize;                          // Input maximum paging-file size, in bytes; must be at least MinimumSize.
    ULONG Flags;                                        // Input paging-file creation flags accepted by the target kernel.
} MEMORY_PARTITION_PAGEFILE_INFORMATION, *PMEMORY_PARTITION_PAGEFILE_INFORMATION;

typedef struct _MEMORY_PARTITION_PAGE_COMBINE_INFORMATION
{
    HANDLE StopHandle;
    ULONG Flags;
    SIZE_T TotalNumberOfPages;
} MEMORY_PARTITION_PAGE_COMBINE_INFORMATION, *PMEMORY_PARTITION_PAGE_COMBINE_INFORMATION;

typedef struct _MEMORY_PARTITION_PAGE_RANGE
{
    ULONG_PTR StartPage;
    ULONG_PTR NumberOfPages;
} MEMORY_PARTITION_PAGE_RANGE, *PMEMORY_PARTITION_PAGE_RANGE;

// Legacy layout, retained for older kernels. This is not the layout accepted
// by the kernel; use MEMORY_PARTITION_INITIAL_ADD_INFORMATION_EX there.
typedef struct _MEMORY_PARTITION_INITIAL_ADD_INFORMATION
{
    ULONG Flags;
    ULONG NumberOfRanges;
    SIZE_T NumberOfPagesAdded;
    MEMORY_PARTITION_PAGE_RANGE PartitionRanges[1];
} MEMORY_PARTITION_INITIAL_ADD_INFORMATION, *PMEMORY_PARTITION_INITIAL_ADD_INFORMATION;

// rev - x64 layout; introduction version is unspecified.
// The one-range structure is 64 bytes, with PartitionRanges at offset 0x30.
// NtManagePartition requires PartitionInformationLength == 64 on that build,
// even when NumberOfRanges describes additional ranges in the allocated buffer.
// Allocate storage for every range. This operation is kernel-mode-only there.
// The four attribute values are used when Flags contains 0x10; their individual
// meanings/names have not been recovered. Other architectures may use different layouts.
typedef struct _MEMORY_PARTITION_INITIAL_ADD_INFORMATION_EX
{
    ULONG Flags;
    ULONG NumberOfRanges;
    SIZE_T NumberOfPagesAdded;
    ULONGLONG SpecialPurposeAttributes[4];
    _Field_size_(NumberOfRanges) MEMORY_PARTITION_PAGE_RANGE PartitionRanges[ANYSIZE_ARRAY];
} MEMORY_PARTITION_INITIAL_ADD_INFORMATION_EX, *PMEMORY_PARTITION_INITIAL_ADD_INFORMATION_EX;

typedef struct _MEMORY_PARTITION_MEMORY_EVENTS_INFORMATION
{
    union
    {
        struct
        {
            ULONG CommitEvents : 1;
            ULONG Spare : 31;
        };
        ULONG AllFlags;
    } Flags;

    ULONG HandleAttributes;
    ACCESS_MASK DesiredAccess;
    HANDLE LowCommitCondition; // \KernelObjects\LowCommitCondition
    HANDLE HighCommitCondition; // \KernelObjects\HighCommitCondition
    HANDLE MaximumCommitCondition; // \KernelObjects\MaximumCommitCondition
} MEMORY_PARTITION_MEMORY_EVENTS_INFORMATION, *PMEMORY_PARTITION_MEMORY_EVENTS_INFORMATION;

typedef struct _MEMORY_PARTITION_ATTRIBUTES_INFORMATION
{
    ULONG64 Attributes;
} MEMORY_PARTITION_ATTRIBUTES_INFORMATION, *PMEMORY_PARTITION_ATTRIBUTES_INFORMATION;

// private - Per-node x64 payload (72 bytes).
// Small, medium, large and huge pages are 4096, 65536, 2097152 and 1073741824 bytes.
// Layout and semantics are architecture-dependent.
typedef struct _MEMORY_PARTITION_NODE_PAGE_INFORMATION
{
    SIZE_T TotalPageCount;
    SIZE_T SmallFreePageCount;
    SIZE_T SmallZeroPageCount;
    SIZE_T MediumFreePageCount;
    SIZE_T MediumZeroPageCount;
    SIZE_T LargeFreePageCount;
    SIZE_T LargeZeroPageCount;
    SIZE_T HugeFreePageCount;
    SIZE_T HugeZeroPageCount;
} MEMORY_PARTITION_NODE_PAGE_INFORMATION, *PMEMORY_PARTITION_NODE_PAGE_INFORMATION;

typedef struct _MEMORY_PARTITION_NODE_INFORMATION
{
    ULONG NumaNodeCount; // Must equal KeNumberNodes.
    ULONG Flags; // Must be zero.
    _Field_size_(NumaNodeCount) PMEMORY_PARTITION_NODE_PAGE_INFORMATION NodePageInformation;
} MEMORY_PARTITION_NODE_INFORMATION, *PMEMORY_PARTITION_NODE_INFORMATION;

typedef struct _MEMORY_PARTITION_LARGE_PAGE_INFORMATION
{
    ULONG Flags;
    ULONG NumaNode;
    SIZE_T LargePageSizeInBytes;
    SIZE_T NumberOfLargePages;
    SIZE_T NumberOfPagesCreated;
} MEMORY_PARTITION_LARGE_PAGE_INFORMATION, *PMEMORY_PARTITION_LARGE_PAGE_INFORMATION;

// The fixed header is 32 bytes. NextEntryOffset includes randomized padding:
// strides are 40, 48, 56, or 64 bytes not sizeof(this type).
// Attribute offsets are relative to this record. Validate all offsets/counts
// against the supplied buffer before following them; do not use a C array stride.
// The producer reserves an additional header slot after the populated headers.
// For a buffer of at least 4 bytes that is too small, the first ULONG receives
// the required total size and STATUS_BUFFER_TOO_SMALL is returned. It is not a
// NextEntryOffset in that case. Buffers below 4 bytes get STATUS_INFO_LENGTH_MISMATCH.

// SystemMemoryPartitionDedicatedMemoryInformation payload. Recent SDKs/WDKs
// define these types alongside DEDICATED_MEMORY_CACHE_ELIGIBLE. Provide the
// layout for older headers without redefining the SDK types. The Type member
// uses ULONG in this fallback (the SDK uses MEM_DEDICATED_ATTRIBUTE_TYPE).
// Attributes are 16-byte records. Types 0..3 are emitted; values equal to
// MAXULONGLONG are omitted by the producer.
#ifndef DEDICATED_MEMORY_CACHE_ELIGIBLE
#define DEDICATED_MEMORY_CACHE_ELIGIBLE 0x1

typedef struct DECLSPEC_ALIGN(8) _MEMORY_PARTITION_DEDICATED_MEMORY_ATTRIBUTE
{
    ULONG Type;
    ULONG Reserved;
    ULONGLONG Value;
} MEMORY_PARTITION_DEDICATED_MEMORY_ATTRIBUTE, *PMEMORY_PARTITION_DEDICATED_MEMORY_ATTRIBUTE;

typedef struct DECLSPEC_ALIGN(8) _MEMORY_PARTITION_DEDICATED_MEMORY_INFORMATION
{
    ULONG NextEntryOffset;
    ULONG SizeOfInformation; // 32 on x64.
    ULONG Flags; // DEDICATED_MEMORY_CACHE_ELIGIBLE.
    ULONG AttributesOffset; // MEMORY_PARTITION_DEDICATED_MEMORY_ATTRIBUTE[AttributeCount].
    ULONG AttributeCount;
    ULONG Reserved;
    ULONGLONG TypeId;
} MEMORY_PARTITION_DEDICATED_MEMORY_INFORMATION, *PMEMORY_PARTITION_DEDICATED_MEMORY_INFORMATION;
#endif // !DEDICATED_MEMORY_CACHE_ELIGIBLE

typedef struct _MEMORY_PARTITION_OPEN_DEDICATED_MEMORY_INFORMATION
{
    ULONGLONG DedicatedMemoryTypeId;
    ULONG HandleAttributes; // Offset 0x08.
    ACCESS_MASK DesiredAccess; // Offset 0x0C.
    HANDLE PartitionHandle;
} MEMORY_PARTITION_OPEN_DEDICATED_MEMORY_INFORMATION, *PMEMORY_PARTITION_OPEN_DEDICATED_MEMORY_INFORMATION;

// rev - x64 layout. The operation flags are mutually exclusive.
#define MEMORY_PARTITION_MEMORY_CHARGE_QUERY 0x1
#define MEMORY_PARTITION_MEMORY_CHARGE_SET 0x2 // Requires SeLockMemoryPrivilege.

// rev - 40-byte entry on x64; descriptive field names.
// Types 0 and 1 are accepted, without duplicates. Reserved is alignment padding.
// Counter layout is architecture-dependent.
typedef struct _MEMORY_PARTITION_MEMORY_CHARGE_ENTRY
{
    ULONG Type;
    ULONG Reserved;
    SIZE_T CurrentCharges;
    SIZE_T ChargePeak;
    SIZE_T MaximumAllowed;
    SIZE_T ChargeFailures;
} MEMORY_PARTITION_MEMORY_CHARGE_ENTRY, *PMEMORY_PARTITION_MEMORY_CHARGE_ENTRY;

// On x64 the one-entry structure is 48 bytes and Charges starts
// at offset 8. NtManagePartition requires PartitionInformationLength == 48 even
// when more records are allocated. The initial count check accepts 1..31, but
// only distinct Types 0 and 1 pass validation (at most two valid entries).
// Allocate storage for all NumberOfCharges entries; do not pass sizeof a byte array.
typedef struct _MEMORY_PARTITION_MEMORY_CHARGE_INFORMATION
{
    ULONG Flags; // MEMORY_PARTITION_MEMORY_CHARGE_QUERY or MEMORY_PARTITION_MEMORY_CHARGE_SET.
    ULONG NumberOfCharges;
    _Field_size_(NumberOfCharges) MEMORY_PARTITION_MEMORY_CHARGE_ENTRY Charges[ANYSIZE_ARRAY];
} MEMORY_PARTITION_MEMORY_CHARGE_INFORMATION, *PMEMORY_PARTITION_MEMORY_CHARGE_INFORMATION;

typedef struct _MEMORY_PARTITION_MEMORY_THRESHOLDS
{
    ULONG Flags; // Must be zero.
    ULONG Reserved;
    SIZE_T LowThreshold;
    SIZE_T HighThreshold; // Zero, or at least LowThreshold.
} MEMORY_PARTITION_MEMORY_THRESHOLDS, *PMEMORY_PARTITION_MEMORY_THRESHOLDS;

typedef struct _MEMORY_PARTITION_MEMORY_LIST_COMMAND
{
    ULONG Command;
} MEMORY_PARTITION_MEMORY_LIST_COMMAND, *PMEMORY_PARTITION_MEMORY_LIST_COMMAND;

// private
/**
 * The MEMORY_PARTITION_TRACE_OPTIONS structure is used with SystemMemoryPartitionSetTraceOptions.
 */
typedef struct _MEMORY_PARTITION_TRACE_OPTIONS
{
    BOOLEAN EnableFiltering;
} MEMORY_PARTITION_TRACE_OPTIONS, *PMEMORY_PARTITION_TRACE_OPTIONS;

// private
/**
 * The MEMORY_PARTITION_TRIM_WHILE_AGING_STATE enumeration defines how pages are trimmed while working sets are aged.
 */
typedef enum _MEMORY_PARTITION_TRIM_WHILE_AGING_STATE
{
    MmTrimWhileAgingOff,
    MmTrimWhileAgingLowPriority,
    MmTrimWhileAgingPassive,
    MmTrimWhileAgingNormal,
    MmTrimWhileAgingAggressive,
    MmTrimWhileAgingExplicit,
    MmTrimWhileAgingMax
} MEMORY_PARTITION_TRIM_WHILE_AGING_STATE, *PMEMORY_PARTITION_TRIM_WHILE_AGING_STATE;

// private
/**
 * The MEMORY_PARTITION_SET_AGING_OPTIONS_INFORMATION structure is used with SystemMemoryPartitionSetAgingOptions.
 */
typedef struct _MEMORY_PARTITION_SET_AGING_OPTIONS_INFORMATION
{
    ULONG OptionsToConfigure;
    ULONG SecondsToOldestAge;
    MEMORY_PARTITION_TRIM_WHILE_AGING_STATE TrimWhileAgingState;
    UCHAR PrivatePageTrimAge;
    UCHAR SharedPageTrimAge;
    SIZE_T HighThreshold;
    SIZE_T LowThreshold;
} MEMORY_PARTITION_SET_AGING_OPTIONS_INFORMATION, *PMEMORY_PARTITION_SET_AGING_OPTIONS_INFORMATION;

// private
/**
 * The MEMORY_PARTITION_PAGEFILE_QUERY_INFORMATION structure is used with SystemMemoryPartitionQueryPagefileInformation.
 */
typedef struct _MEMORY_PARTITION_PAGEFILE_QUERY_INFORMATION
{
    PVOID PagefileInformation;
    ULONG PagefileInformationLength;
    ULONG Flags;
} MEMORY_PARTITION_PAGEFILE_QUERY_INFORMATION, *PMEMORY_PARTITION_PAGEFILE_QUERY_INFORMATION;

// private
/**
 * The MEMORY_PARTITION_PHYSICAL_CONTIGUITY_INFORMATION structure is used with SystemMemoryPartitionQueryPhysicalContiguityInformation.
 */
typedef struct _MEMORY_PARTITION_PHYSICAL_CONTIGUITY_INFORMATION
{
    ULONG Flags;
    ULONG NumaNode;
    SIZE_T NumberOfMediumPages;
    SIZE_T NumberOfLargePages;
    SIZE_T NumberOfHugePages;
} MEMORY_PARTITION_PHYSICAL_CONTIGUITY_INFORMATION, *PMEMORY_PARTITION_PHYSICAL_CONTIGUITY_INFORMATION;

// private
/**
 * The MEMORY_PARTITION_SET_NODE_INFO_CLASS enumeration defines the node information classes for SystemMemoryPartitionSetNodeInformation.
 */
typedef enum _MEMORY_PARTITION_SET_NODE_INFO_CLASS
{
    MemoryPartitionNodeInfoMinStandbySwapPriority,
    MemoryPartitionNodeInfoPurgeStandbyPages, // MEMORY_PARTITION_NODE_PURGE_STANDBY_PAGES_INFORMATION
    MemoryPartitionNodeInfoMax
} MEMORY_PARTITION_SET_NODE_INFO_CLASS, *PMEMORY_PARTITION_SET_NODE_INFO_CLASS;

// private
/**
 * The MEMORY_PARTITION_NODE_PURGE_STANDBY_PAGES_INFORMATION structure is used with MemoryPartitionNodeInfoPurgeStandbyPages.
 */
typedef struct _MEMORY_PARTITION_NODE_PURGE_STANDBY_PAGES_INFORMATION
{
    ULONG Priority;
    SIZE_T MaximumNumberOfPages;
} MEMORY_PARTITION_NODE_PURGE_STANDBY_PAGES_INFORMATION, *PMEMORY_PARTITION_NODE_PURGE_STANDBY_PAGES_INFORMATION;

// private
/**
 * The MEMORY_PARTITION_SET_NODE_INFORMATION structure is used with SystemMemoryPartitionSetNodeInformation.
 */
typedef struct _MEMORY_PARTITION_SET_NODE_INFORMATION
{
    ULONG Flags;
    MEMORY_PARTITION_SET_NODE_INFO_CLASS NodeInfoClass;
    ULONG NumaNode;
    _Field_size_bytes_(InfoSize) PVOID Info;
    SIZE_T InfoSize;
} MEMORY_PARTITION_SET_NODE_INFORMATION, *PMEMORY_PARTITION_SET_NODE_INFORMATION;

#if (PHNT_MODE != PHNT_MODE_KERNEL)
#if (PHNT_VERSION >= PHNT_WINDOWS_10)

/**
 * The NtCreatePartition routine creates a memory partition object.
 *
 * \param ParentPartitionHandle An optional handle to the parent partition. If NULL, the implementation uses the default parent context.
 * \param PartitionHandle A pointer to a variable that receives a handle to the created partition object.
 * \param DesiredAccess The access mask that specifies the requested access to the partition object.
 * \param ObjectAttributes An optional pointer to an OBJECT_ATTRIBUTES structure that specifies the object name and attributes.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreatePartition(
    _In_opt_ HANDLE ParentPartitionHandle,
    _Out_ PHANDLE PartitionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes
    );

/**
 * The NtOpenPartition routine opens a handle to an existing memory partition object.
 *
 * \param PartitionHandle A pointer to a variable that receives a handle to the opened partition object.
 * \param DesiredAccess The access mask that specifies the requested access to the partition object.
 * \param ObjectAttributes A pointer to an OBJECT_ATTRIBUTES structure that specifies the object name and attributes.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenPartition(
    _Out_ PHANDLE PartitionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes
    );

/**
 * The NtManagePartition routine queries or updates partition state according to the specified partition information class.
 *
 * \param TargetHandle A handle to the target partition object.
 * \param SourceHandle An optional handle to a source partition object for operations that transfer or reference state across partitions.
 * \param PartitionInformationClass The partition information class that selects the operation and buffer contract.
 * \param PartitionInformation A pointer to an input/output buffer whose format depends on PartitionInformationClass.
 * \param PartitionInformationLength The size, in bytes, of the buffer pointed to by PartitionInformation.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtManagePartition(
    _In_ HANDLE TargetHandle,
    _In_opt_ HANDLE SourceHandle,
    _In_ PARTITION_INFORMATION_CLASS PartitionInformationClass,
    _Inout_updates_bytes_(PartitionInformationLength) PVOID PartitionInformation,
    _In_ ULONG PartitionInformationLength
    );

#endif // (PHNT_VERSION >= PHNT_WINDOWS_10)

//
// User physical pages
//

/**
 * Maps previously allocated physical memory pages at a specified address in an Address Windowing Extensions (AWE) region.
 *
 * \param VirtualAddress A pointer to the starting address of the region of memory to remap. The value of VirtualAddress must be within the address range that the VirtualAlloc function returns when the Address Windowing Extensions (AWE) region is allocated.
 * \param NumberOfPages The size of the physical memory and virtual address space for which to establish translations, in pages.
 * \param UserPfnArray A pointer to an array of physical page frame numbers.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-mapuserphysicalpages
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtMapUserPhysicalPages(
    _In_ PVOID VirtualAddress,
    _In_ SIZE_T NumberOfPages,
    _In_reads_opt_(NumberOfPages) PULONG_PTR UserPfnArray
    );

/**
 * Maps previously allocated physical memory pages at a specified address in an Address Windowing Extensions (AWE) region.
 *
 * \param VirtualAddresses A pointer to an array of starting addresses of the regions of memory to remap. The value of VirtualAddress must be within the address range that the VirtualAlloc function returns when the Address Windowing Extensions (AWE) region is allocated.
 * \param NumberOfPages The size of the physical memory and virtual address space for which to establish translations, in pages.
 * \param UserPfnArray A pointer to an array of values that indicates how each corresponding page in VirtualAddresses should be treated. A 0 (zero) indicates the entry should be unmapped, and any nonzero value should be mapped.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-mapuserphysicalpagesscatter
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtMapUserPhysicalPagesScatter(
    _In_reads_(NumberOfPages) PVOID *VirtualAddresses,
    _In_ SIZE_T NumberOfPages,
    _In_reads_opt_(NumberOfPages) PULONG_PTR UserPfnArray
    );

/**
 * Allocates physical memory pages to be mapped and unmapped within any Address Windowing Extensions (AWE) region of a specified process.
 *
 * \param ProcessHandle A handle to the process whose physical memory pages are to be allocated within the virtual address space of this process.
 * \param NumberOfPages The size of the physical memory to allocate, in pages.
 * \param UserPfnArray A pointer to an array to store the page frame numbers of the allocated memory. Do not attempt to modify this buffer. It contains operating system data, and corruption could be catastrophic. The information in the buffer is not useful to an application.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-allocateuserphysicalpages
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAllocateUserPhysicalPages(
    _In_ HANDLE ProcessHandle,
    _Inout_ PSIZE_T NumberOfPages,
    _Out_writes_(*NumberOfPages) PULONG_PTR UserPfnArray
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10_20H1)
/**
 * Allocates physical memory pages to be mapped and unmapped within any Address Windowing Extensions (AWE) region of a specified process, with extended parameters.
 *
 * \param ProcessHandle A handle to the process whose physical memory pages are to be allocated within the virtual address space of this process.
 * \param NumberOfPages The size of the physical memory to allocate, in pages.
 * \param UserPfnArray A pointer to an array to store the page frame numbers of the allocated memory. Do not attempt to modify this buffer. It contains operating system data, and corruption could be catastrophic. The information in the buffer is not useful to an application.
 * \param ExtendedParameters Pointer to an array of MEM_EXTENDED_PARAMETER structures.
 * \param ExtendedParameterCount The number of MEM_EXTENDED_PARAMETER in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-allocateuserphysicalpages
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAllocateUserPhysicalPagesEx(
    _In_ HANDLE ProcessHandle,
    _Inout_ PULONG_PTR NumberOfPages,
    _Out_writes_(*NumberOfPages) PULONG_PTR UserPfnArray,
    _Inout_updates_opt_(ExtendedParameterCount) PMEM_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_20H1)

/**
 * Frees physical memory pages that are allocated previously by using NtAllocateUserPhysicalPages.
 *
 * \param ProcessHandle A handle to the process. The function frees memory within the virtual address space of this process.
 * \param NumberOfPages The size of the physical memory to free, in pages. On return, if the function fails, this parameter indicates the number of pages that are freed.
 * \param UserPfnArray A pointer to an array of page frame numbers of the allocated memory to be freed.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-freeuserphysicalpages
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFreeUserPhysicalPages(
    _In_ HANDLE ProcessHandle,
    _Inout_ PULONG_PTR NumberOfPages,
    _In_reads_(*NumberOfPages) PULONG_PTR UserPfnArray
    );

//
// Misc.
//

/**
 * Retrieves the addresses of the pages that are written to in a region of virtual memory.
 *
 * \param ProcessHandle A handle to the process whose watch information is to be queried.
 * \param Flags Additional flags for the operation. To reset the write-tracking state, set this parameter to WRITE_WATCH_FLAG_RESET. Otherwise, set this parameter to zero.
 * \param BaseAddress The base address of the memory region for which to retrieve write-tracking information. This address must a region that is allocated using MEM_WRITE_WATCH.
 * \param RegionSize The size of the memory region for which to retrieve write-tracking information, in bytes.
 * \param UserAddressArray A pointer to a buffer that receives an array of page addresses that have been written to since the region has been allocated or the write-tracking state has been reset.
 * \param EntriesInUserAddressArray On input, this variable indicates the size of the UserAddressArray array. On output, the variable receives the number of page addresses that are returned in the array.
 * \param Granularity A pointer to a variable that receives the page size, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-getwritewatch
 * \remarks Use with a private MEM_WRITE_WATCH reservation. The address-count input is output capacity,
 * not the number of dirty pages already known to the caller. Flags accepts only bit 0x1, which resets the reported
 * write-watch state; Flags zero preserves it. The output granularity is needed to interpret each returned address.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtGetWriteWatch(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG Flags,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T RegionSize,
    _Out_writes_(*EntriesInUserAddressArray) PVOID *UserAddressArray,
    _Inout_ PULONG_PTR EntriesInUserAddressArray,
    _Out_ PULONG Granularity
    );

/**
 * Resets the write-tracking state for a region of virtual memory.
 *
 * \param ProcessHandle A handle to the process whose watch information is to be reset.
 * \param BaseAddress A pointer to the base address of the memory region for which to reset the write-tracking state.
 * \param RegionSize The size of the memory region for which to reset the write-tracking information, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-resetwritewatch
 * \remarks Resets tracking for an existing write-watch allocation without freeing its pages or
 * changing their contents. Use NtGetWriteWatch afterwards to distinguish an empty dirty-page set from a failed query.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtResetWriteWatch(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T RegionSize
    );

/**
 * Creates or extends a paging file.
 *
 * \param PageFileName The NT path of the paging file to create or extend.
 * \param MinimumSize A pointer to the minimum size of the paging file, in bytes.
 * \param MaximumSize A pointer to the maximum size of the paging file, in bytes.
 * \param Priority The paging file priority.
 * \return NTSTATUS Successful or errant status.
 * \remarks The caller must have the SeCreatePagefilePrivilege privilege.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreatePagingFile(
    _In_ PCUNICODE_STRING PageFileName,
    _In_ PLARGE_INTEGER MinimumSize,
    _In_ PLARGE_INTEGER MaximumSize,
    _In_ ULONG Priority
    );

/**
 * Flushes the instruction cache for the specified process.
 *
 * \param ProcessHandle A handle to the process whose instruction cache is to be flushed.
 * \param BaseAddress A pointer to the base address of the memory region to be flushed. This parameter can be NULL.
 * \param RegionSize The size of the memory region to be flushed, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Applications should call NtFlushInstructionCache if they generate or modify code in memory.
 * The CPU cannot detect the change, and may execute the old code it cached.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-flushinstructioncache
 * \remarks The kernel service returns constant STATUS_SUCCESS. This must not be
 * generalized to WoW64: its wrapper invokes CpuFlushInstructionCache before returning success. Callers generating
 * code should retain the documented cache-maintenance call rather than assume every architecture is a no-op.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFlushInstructionCache(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ SIZE_T RegionSize
    );

/**
 * The NtFlushWriteBuffer routine flushes the write queue of the current processor that is running a thread of the current process.
 *
 * \return NTSTATUS Successful or errant status.
 * \remarks The native service is a constant-success stub and the matching WoW64 wrapper
 * forwards to it. This is distinct from NtFlushProcessWriteBuffers and does not establish cross-processor ordering
 * merely because the status is successful.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFlushWriteBuffer(
    VOID
    );

/**
 * The NtFlushProcessWriteBuffers routine flushes the write queue of each processor that is running a thread of the current process.
 *
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-flushprocesswritebuffers
 * \remarks The entry calls KeFlushProcessWriteBuffers with argument zero. It is not
 * the shared constant-success service used by NtFlushWriteBuffer; its purpose is process write-buffer synchronization,
 * not flushing mapped-file contents to backing storage.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtFlushProcessWriteBuffers(
    VOID
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Enclave support
//

#if (PHNT_VERSION >= PHNT_WINDOWS_10_TH2)

/**
 * Creates a new uninitialized enclave. An enclave is an isolated region of code and data within the address space for an application.
 * Only code that runs within the enclave can access data within the same enclave.
 *
 * \param ProcessHandle A handle to the process for which you want to create an enclave.
 * \param BaseAddress The preferred base address of the enclave. Specify NULL to have the operating system assign the base address.
 * \param ZeroBits The number of high-order address bits that must be zero in the base address of the section view. This value must be less than 21 and the initial value of BaseAddress must be zero.
 * \param Size The size of the enclave that you want to create, including the size of the code that you will load into the enclave, in bytes. VBS enclaves must be a multiple of 2 MB in size.
 * SGX enclaves must be a power of 2 in size and must have their base aligned to the same power of 2 as the size, with a minimum alignment of 2 MB. As an example, if the enclave is 128 MB, then its base must be aligned to a 128 MB boundary.
 * \param InitialCommitment The amount of memory to commit for the enclave, in bytes.
 * \param EnclaveType The architecture type of the enclave that you want to create. To verify that an enclave type is supported, call IsEnclaveTypeSupported.
 * \param EnclaveInformation A pointer to the architecture-specific information to use to create the enclave.
 * \param EnclaveInformationLength The length of the structure that the EnclaveInformation parameter points to, in bytes.
 * For the ENCLAVE_TYPE_SGX and ENCLAVE_TYPE_SGX2 enclave types, this value must be 4096. For the ENCLAVE_TYPE_VBS enclave type, this value must be sizeof(ENCLAVE_CREATE_INFO_VBS), which is 36 bytes.
 * \param EnclaveError An optional pointer to a variable that receives an enclave error code that is architecture-specific.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-createenclave
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateEnclave(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID* BaseAddress,
    _In_ ULONG_PTR ZeroBits,
    _In_ SIZE_T Size,
    _In_ SIZE_T InitialCommitment,
    _In_ ULONG EnclaveType,
    _In_reads_bytes_(EnclaveInformationLength) PVOID EnclaveInformation,
    _In_ ULONG EnclaveInformationLength,
    _Out_opt_ PULONG EnclaveError
    );

/**
 * Loads data into an uninitialized enclave that you created by calling NtCreateEnclave.
 *
 * \param ProcessHandle A handle to the process for which the enclave was created.
 * \param BaseAddress The address in the enclave where you want to load the data.
 * \param Buffer A pointer to the data the you want to load into the enclave.
 * \param BufferSize The size of the data that you want to load into the enclave, in bytes. This value must be a whole-number multiple of the page size.
 * \param Protect The memory protection to use for the pages that you want to add to the enclave.
 * \param PageInformation A pointer to information that describes the pages that you want to add to the enclave.
 * \param PageInformationLength The length of the structure that the PageInformation parameter points to, in bytes.
 * \param NumberOfBytesWritten A pointer to a variable that receives the number of bytes that NtLoadEnclaveData copied into the enclave.
 * \param EnclaveError An optional pointer to a variable that receives an enclave error code that is architecture-specific.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-loadenclavedata
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtLoadEnclaveData(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_reads_bytes_(BufferSize) PVOID Buffer,
    _In_ SIZE_T BufferSize,
    _In_ ULONG Protect,
    _In_reads_bytes_(PageInformationLength) PVOID PageInformation,
    _In_ ULONG PageInformationLength,
    _Out_opt_ PSIZE_T NumberOfBytesWritten,
    _Out_opt_ PULONG EnclaveError
    );

/**
 * Initializes an enclave that you created and loaded with data.
 *
 * \param ProcessHandle A handle to the process for which the enclave was created.
 * \param BaseAddress Any address within the enclave.
 * \param EnclaveInformation A pointer to architecture-specific information to use to initialize the enclave.
 * \param EnclaveInformationLength The length of the structure that the EnclaveInformation parameter points to, in bytes.
 * \param EnclaveError An optional pointer to a variable that receives an enclave error code that is architecture-specific.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-initializeenclave
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtInitializeEnclave(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_reads_bytes_(EnclaveInformationLength) PVOID EnclaveInformation,
    _In_ ULONG EnclaveInformationLength,
    _Out_opt_ PULONG EnclaveError
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_TH2)

#if (PHNT_VERSION >= PHNT_WINDOWS_10_RS3)
// rev
#define TERMINATE_ENCLAVE_VALID_FLAGS     0x00000005ul
#define TERMINATE_ENCLAVE_FLAG_NO_WAIT    0x00000001ul
#define TERMINATE_ENCLAVE_FLAG_WAIT_ERROR 0x00000004ul // STATUS_PENDING -> STATUS_ENCLAVE_NOT_TERMINATED

// rev
/**
 * Ends the execution of the threads that are running within an enclave.
 *
 * \param BaseAddress The base address of the enclave in which to end the execution of the threads.
 * \param Flags Additional flags for the termination operation.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-terminateenclave
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtTerminateEnclave(
    _In_ PVOID BaseAddress,
    _In_ ULONG Flags // TERMINATE_ENCLAVE_FLAG_*
    );

#if (PHNT_MODE != PHNT_MODE_KERNEL)
// rev
#define ENCLAVE_CALL_VALID_FLAGS  0x00000001ul
#define ENCLAVE_CALL_FLAG_NO_WAIT 0x00000001ul

// rev
/**
 * Calls a function within an enclave. NtCallEnclave can also be called within an enclave to call a function outside of the enclave.
 *
 * \param Routine The address of the function to call, or NULL for number-based internal dispatch.
 * \param EnclaveNumber Opaque enclave number for internal dispatch, or zero for address-based selection.
 * \param Flags Additional flags for the call operation.
 * \param RoutineParamReturn The parameter than you want to pass to the function and return value of the function.
 * \return NTSTATUS Successful or errant status.
 * \see https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-callenclave
 * \remarks The PsCallEnclave path uses a nonzero EnclaveNumber for PspSelectVsmEnclaveByNumber,
 * requiring Routine to be NULL in that mode. Zero selects the address-based path. The number is an opaque
 * pointer-sized scalar, not a pointer to a descriptor. This is internal dispatch plumbing, not a public allocation
 * handle or a documented way to manufacture enclave identities. The syscall has special trap-frame return handling.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCallEnclave(
    _In_opt_ PENCLAVE_ROUTINE Routine,
    _In_ ULONG_PTR EnclaveNumber,     // zero for address-based dispatch
    _In_ ULONG Flags,                 // ENCLAVE_CALL_FLAG_*
    _Inout_ PVOID* RoutineParamReturn // input routine parameter, output routine return value
    );
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_RS3)

#endif // _NTMMAPI_H
