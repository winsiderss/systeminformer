/*
 * Loader support functions
 *
 * This file is part of System Informer.
 */

#ifndef _NTLDR_H
#define _NTLDR_H

typedef struct _ACTIVATION_CONTEXT *PACTIVATION_CONTEXT;
typedef struct _LDRP_LOAD_CONTEXT *PLDRP_LOAD_CONTEXT;

//
// DLLs
//

/**
 * The DLL_INIT_ROUTINE is the entry point for a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param Reason The reason the entry point is being called.
 * \param Context A pointer to a context.
 * \return BOOLEAN TRUE if the DLL was successfully initialized, FALSE otherwise.
 */
typedef _Function_class_(DLL_INIT_ROUTINE)
BOOLEAN NTAPI DLL_INIT_ROUTINE(
    _In_ PVOID DllHandle,
    _In_ ULONG Reason,
    _In_opt_ PVOID Context
    );
typedef DLL_INIT_ROUTINE* PDLL_INIT_ROUTINE;

/**
 * A record for a service tag associated with a loader module.
 */
typedef struct _LDR_SERVICE_TAG_RECORD
{
    struct _LDR_SERVICE_TAG_RECORD *Next;
    ULONG ServiceTag;
} LDR_SERVICE_TAG_RECORD, *PLDR_SERVICE_TAG_RECORD;

/**
 * A circular singly linked list used by the loader.
 */
typedef struct _LDRP_CSLIST
{
    PSINGLE_LIST_ENTRY Tail;
} LDRP_CSLIST, *PLDRP_CSLIST;

/**
 * The state of a Directed Dependency Acyclic Graph (DDAG) node.
 */
typedef enum _LDR_DDAG_STATE
{
    LdrModulesMerged = -5,
    LdrModulesInitError = -4,
    LdrModulesSnapError = -3,
    LdrModulesUnloaded = -2,
    LdrModulesUnloading = -1,
    LdrModulesPlaceHolder = 0,
    LdrModulesMapping = 1,
    LdrModulesMapped = 2,
    LdrModulesWaitingForDependencies = 3,
    LdrModulesSnapping = 4,
    LdrModulesSnapped = 5,
    LdrModulesCondensed = 6,
    LdrModulesReadyToInit = 7,
    LdrModulesInitializing = 8,
    LdrModulesReadyToRun = 9
} LDR_DDAG_STATE;

/**
 * A node in the Directed Dependency Acyclic Graph (DDAG) used by the loader to manage module dependencies.
 */
typedef struct _LDR_DDAG_NODE
{
    LIST_ENTRY Modules;
    PLDR_SERVICE_TAG_RECORD ServiceTagList;
    ULONG LoadCount;
#if defined(_AMD64_) && !defined(_M_ARM64EC) && PHNT_VERSION >= PHNT_WINDOWS_8 && PHNT_VERSION < PHNT_WINDOWS_10
    ULONG ReferenceCount;
    ULONG DependencyCount;
#else
    ULONG LoadWhileUnloadingCount; // ReferenceCount before WIN10
    ULONG LowestLink; // DependencyCount before WIN10
#endif
    union
    {
        LDRP_CSLIST Dependencies;
        SINGLE_LIST_ENTRY RemovalLink;
    };
    LDRP_CSLIST IncomingDependencies;
    LDR_DDAG_STATE State;
    SINGLE_LIST_ENTRY CondenseLink;
    ULONG PreorderNumber;
#if defined(_AMD64_) && !defined(_M_ARM64EC) && PHNT_VERSION >= PHNT_WINDOWS_8 && PHNT_VERSION < PHNT_WINDOWS_10
    ULONG LowestLink;
#endif
} LDR_DDAG_NODE, *PLDR_DDAG_NODE;

/**
 * A structure representing a dependency between loader modules.
 */
typedef struct _LDRP_DEPENDENCY
{
    SINGLE_LIST_ENTRY Link;
    PLDR_DDAG_NODE ChildNode;
    SINGLE_LIST_ENTRY BackLink;
    union
    {
        PLDR_DDAG_NODE ParentNode;
        struct
        {
            ULONG ForwarderLink : 1;
            ULONG SpareFlags : 2;
        };
    };
} LDRP_DEPENDENCY, *PLDR_DEPENDENCY;

/**
 * The reason a DLL was loaded.
 */
typedef enum _LDR_DLL_LOAD_REASON
{
    LoadReasonUnknown = -1,
    LoadReasonStaticDependency = 0,
    LoadReasonStaticForwarderDependency = 1,
    LoadReasonDynamicForwarderDependency = 2,
    LoadReasonDelayloadDependency = 3,
    LoadReasonDynamicLoad = 4,
    LoadReasonAsImageLoad = 5,
    LoadReasonAsDataLoad = 6,
    LoadReasonEnclavePrimary = 7, // since REDSTONE3
    LoadReasonEnclaveDependency = 8,
    LoadReasonPatchImage = 9, // since WIN11
} LDR_DLL_LOAD_REASON, *PLDR_DLL_LOAD_REASON;

// private
typedef struct _LDR_PATCH_TABLE
{
    ULONG_PTR Version;
    PVOID LdrLoadDll;
    PVOID LdrGetProcedureAddress;
} LDR_PATCH_TABLE, *PLDR_PATCH_TABLE;

// HotPatchState
/**
 * The hot-patching state of a loader module.
 */
typedef enum _LDR_HOT_PATCH_STATE
{
    LdrHotPatchBaseImage,
    LdrHotPatchNotApplied,
    LdrHotPatchAppliedReverse,
    LdrHotPatchAppliedForward,
    LdrHotPatchFailedToPatch,
    LdrHotPatchStateMax,
} LDR_HOT_PATCH_STATE, *PLDR_HOT_PATCH_STATE;

/**
 * ntdll.dll table SbSupportedOsList[5] holds one entry per supported OS
 * generation (Vista, 7, 8, 8.1, 10). A module's SwitchBackContext points at
 * the CompatibilityGuid field of the selected entry.
 * ------------------------------------------------------------------------- */
typedef struct _LDR_SWITCHBACK_CONTEXT           /* sizeof == 0x20 */
{
    ULONG ContextId;        // The array index of this LDR_SWITCHBACK_CONTEXT entry.
    GUID CompatibilityGuid; // LDR_DATA_TABLE_ENTRY->SwitchBackContext points here
    USHORT OsMajorVersion;
    USHORT OsMinorVersion;
    PCWSTR FriendlyName;
} LDR_SWITCHBACK_CONTEXT, *PLDR_SWITCHBACK_CONTEXT;

// LDR_DATA_TABLE_ENTRY->Flags
#define LDRP_PACKAGED_BINARY                    0x00000001
#define LDRP_MARKED_FOR_REMOVAL                 0x00000002
#define LDRP_IMAGE_DLL                          0x00000004
#define LDRP_LOAD_NOTIFICATIONS_SENT            0x00000008
#define LDRP_TELEMETRY_ENTRY_PROCESSED          0x00000010
#define LDRP_PROCESS_STATIC_IMPORT              0x00000020
#define LDRP_IN_LEGACY_LISTS                    0x00000040
#define LDRP_IN_INDEXES                         0x00000080
#define LDRP_SHIM_DLL                           0x00000100
#define LDRP_IN_EXCEPTION_TABLE                 0x00000200
#define LDRP_VERIFIER_PROVIDER                  0x00000400 // reserved before WIN11 24H2
#define LDRP_SHIM_ENGINE_CALLOUT_SENT           0x00000800 // reserved before WIN11 24H2
#define LDRP_LOAD_IN_PROGRESS                   0x00001000
#define LDRP_LOAD_CONFIG_PROCESSED              0x00002000 // reserved before WIN10
#define LDRP_ENTRY_PROCESSED                    0x00004000
#define LDRP_PROTECT_DELAY_LOAD                 0x00008000 // reserved before WINBLUE
#define LDRP_AUX_IAT_COPY_PRIVATE               0x00010000 // reserved before WIN11 24H2
#define LDRP_DONT_CALL_FOR_THREADS              0x00040000
#define LDRP_PROCESS_ATTACH_CALLED              0x00080000
#define LDRP_PROCESS_ATTACH_FAILED              0x00100000
#define LDRP_SCP_IN_EXCEPTION_TABLE             0x00200000 // LDRP_COR_DEFERRED_VALIDATE before WIN11 24H2
#define LDRP_COR_IMAGE                          0x00400000
#define LDRP_DONT_RELOCATE                      0x00800000
#define LDRP_COR_IL_ONLY                        0x01000000
#define LDRP_CHPE_IMAGE                         0x02000000 // reserved before REDSTONE4
#define LDRP_CHPE_EMULATOR_IMAGE                0x04000000 // reserved before WIN11
#define LDRP_REDIRECTED                         0x10000000
#define LDRP_COMPAT_DATABASE_PROCESSED          0x80000000

// LDR_DATA_TABLE_ENTRY->ImplicitPathOptions
#define LDR_PATH_IS_FLAGS                              0x00000001  // Indicates the path string is actually a set of flags.
#define LDR_PATH_WITH_ALTERED_SEARCH_PATH              0x00000008  // Corresponds to LOAD_WITH_ALTERED_SEARCH_PATH.
#define LDR_PATH_SEARCH_DLL_LOAD_DIR                   0x00000100  // Corresponds to LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR.
#define LDR_PATH_SEARCH_APPLICATION_DIR                0x00000200  // Corresponds to LOAD_LIBRARY_SEARCH_APPLICATION_DIR.
#define LDR_PATH_SEARCH_USER_DIRS                      0x00000400  // Corresponds to LOAD_LIBRARY_SEARCH_USER_DIRS.
#define LDR_PATH_SEARCH_SYSTEM32                       0x00000800  // Corresponds to LOAD_LIBRARY_SEARCH_SYSTEM32.
#define LDR_PATH_SEARCH_DEFAULT_DIRS                   0x00001000  // Corresponds to LOAD_LIBRARY_SEARCH_DEFAULT_DIRS.
#define LDR_PATH_SAFE_CURRENT_DIRS                     0x00002000  // Corresponds to LOAD_LIBRARY_SAFE_CURRENT_DIRS.
#define LDR_PATH_SEARCH_SYSTEM32_NO_FORWARDER          0x00004000  // Corresponds to LOAD_LIBRARY_SEARCH_SYSTEM32_NO_FORWARDER.

// LDR_DATA_TABLE_ENTRY->DependentLoadFlags
#define LDR_LOAD_DONT_RESOLVE_DLL_REFERENCES           0x00000001 // Do not resolve dependencies. (LDR_DONT_RESOLVE_DLL_REFERENCES)
#define LDR_LOAD_LIBRARY_AS_DATAFILE                   0x00000002 // Load as a data file.
#define LDR_LOAD_PACKAGED_LIBRARY                      0x00000004 // Load from a Windows Store package.
#define LDR_LOAD_WITH_ALTERED_SEARCH_PATH              0x00000008 // Use altered search path logic.
#define LDR_LOAD_IGNORE_CODE_AUTHZ_LEVEL               0x00000010 // Ignore code authorization levels.
#define LDR_LOAD_LIBRARY_AS_IMAGE_RESOURCE             0x00000020 // Load as an image resource.
#define LDR_LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE         0x00000040 // Exclusive data file access.
#define LDR_LOAD_LIBRARY_REQUIRE_SIGNED_TARGET         0x00000080 // Require a signed target.
#define LDR_LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR           0x00000100 // Search the DLL's load directory.
#define LDR_LOAD_LIBRARY_SEARCH_APPLICATION_DIR        0x00000200 // Search the application directory.
#define LDR_LOAD_LIBRARY_SEARCH_USER_DIRS              0x00000400 // Search user-specified directories.
#define LDR_LOAD_LIBRARY_SEARCH_SYSTEM32               0x00000800 // Search the System32 directory.
#define LDR_LOAD_LIBRARY_SEARCH_DEFAULT_DIRS           0x00001000 // Search all default directories.
#define LDR_LOAD_LIBRARY_SAFE_CURRENT_DIRS             0x00002000 // Use safe current directory search logic.
#define LDR_LOAD_LIBRARY_SEARCH_SYSTEM32_NO_FORWARDER  0x00004000 // Search System32 without following forwarders.
#define LDR_LOAD_LIBRARY_OS_INTEGRITY_CONTINUITY       0x00008000 // Enforce OS integrity continuity.

// sizeof(LDR_DATA_TABLE_ENTRY)
#define LDR_DATA_TABLE_ENTRY_SIZE_WINXP FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DdagNode)
#define LDR_DATA_TABLE_ENTRY_SIZE_WIN7 FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, BaseNameHashValue)
#define LDR_DATA_TABLE_ENTRY_SIZE_WIN8 FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, ImplicitPathOptions)
#define LDR_DATA_TABLE_ENTRY_SIZE_WIN10 FIELD_OFFSET(LDR_DATA_TABLE_ENTRY, SigningLevel)
#define LDR_DATA_TABLE_ENTRY_SIZE_WIN11 sizeof(LDR_DATA_TABLE_ENTRY)

/**
 * The LDR_DATA_TABLE_ENTRY structure contains information about a loaded module.
 */
typedef struct _LDR_DATA_TABLE_ENTRY
{
    LIST_ENTRY InLoadOrderLinks;
    LIST_ENTRY InMemoryOrderLinks;
    LIST_ENTRY InInitializationOrderLinks;
    PVOID DllBase;
    PVOID EntryPoint; // PDLL_INIT_ROUTINE
    ULONG SizeOfImage;
    UNICODE_STRING FullDllName;
    UNICODE_STRING BaseDllName;
    union
    {
        UCHAR FlagGroup[4];
        ULONG Flags;
        struct
        {
            ULONG PackagedBinary : 1;
            ULONG MarkedForRemoval : 1;
            ULONG ImageDll : 1;
            ULONG LoadNotificationsSent : 1;
            ULONG TelemetryEntryProcessed : 1;
            ULONG ProcessStaticImport : 1;
            ULONG InLegacyLists : 1;
            ULONG InIndexes : 1;
            ULONG ShimDll : 1;
            ULONG InExceptionTable : 1;
            ULONG VerifierProvider : 1; // 24H2
            ULONG ShimEngineCalloutSent : 1; // 24H2
            ULONG LoadInProgress : 1;
            ULONG LoadConfigProcessed : 1; // WIN10
            ULONG EntryProcessed : 1;
            ULONG ProtectDelayLoad : 1; // WINBLUE
            ULONG AuxIatCopyPrivate : 1; // 24H2
            ULONG ReservedFlags3 : 1;
            ULONG DontCallForThreads : 1;
            ULONG ProcessAttachCalled : 1;
            ULONG ProcessAttachFailed : 1;
            ULONG ScpInExceptionTable : 1; // CorDeferredValidate before 24H2
            ULONG CorImage : 1;
            ULONG DontRelocate : 1;
            ULONG CorILOnly : 1;
            ULONG ChpeImage : 1; // RS4
            ULONG ChpeEmulatorImage : 1; // WIN11
            ULONG ReservedFlags5 : 1;
            ULONG Redirected : 1;
            ULONG ReservedFlags6 : 2;
            ULONG CompatDatabaseProcessed : 1;
        };
    };
    USHORT ObsoleteLoadCount;
    USHORT TlsIndex;
    LIST_ENTRY HashLinks;
    ULONG TimeDateStamp;
    PACTIVATION_CONTEXT EntryPointActivationContext;
    PVOID Lock; // RtlAcquireSRWLockExclusive
    PLDR_DDAG_NODE DdagNode;
    LIST_ENTRY NodeModuleLink;
    PLDRP_LOAD_CONTEXT LoadContext;
    PVOID ParentDllBase;
    PVOID SwitchBackContext;
    RTL_BALANCED_NODE BaseAddressIndexNode;
    RTL_BALANCED_NODE MappingInfoIndexNode;
    PVOID OriginalBase;
    LARGE_INTEGER LoadTime;
    ULONG BaseNameHashValue;
    LDR_DLL_LOAD_REASON LoadReason;
    ULONG ImplicitPathOptions; // since WINBLUE
    ULONG ReferenceCount; // since WIN10
    ULONG DependentLoadFlags; // since RS1
    UCHAR SigningLevel; // since RS2
    ULONG CheckSum; // since WIN11
    PVOID ActivePatchImageBase;
    LDR_HOT_PATCH_STATE HotPatchState;
} LDR_DATA_TABLE_ENTRY, *PLDR_DATA_TABLE_ENTRY;

typedef const LDR_DATA_TABLE_ENTRY* PCLDR_DATA_TABLE_ENTRY;

#define LDR_IS_DATAFILE(DllHandle) (((ULONG_PTR)(DllHandle)) & (ULONG_PTR)1)
#define LDR_IS_IMAGEMAPPING(DllHandle) (((ULONG_PTR)(DllHandle)) & (ULONG_PTR)2)
#define LDR_IS_RESOURCE(DllHandle) (LDR_IS_IMAGEMAPPING(DllHandle) || LDR_IS_DATAFILE(DllHandle))
#define LDR_MAPPEDVIEW_TO_DATAFILE(BaseAddress) ((PVOID)(((ULONG_PTR)(BaseAddress)) | (ULONG_PTR)1))
#define LDR_MAPPEDVIEW_TO_IMAGEMAPPING(BaseAddress) ((PVOID)(((ULONG_PTR)(BaseAddress)) | (ULONG_PTR)2))
#define LDR_DATAFILE_TO_MAPPEDVIEW(DllHandle) ((PVOID)(((ULONG_PTR)(DllHandle)) & ~(ULONG_PTR)1))
#define LDR_IMAGEMAPPING_TO_MAPPEDVIEW(DllHandle) ((PVOID)(((ULONG_PTR)(DllHandle)) & ~(ULONG_PTR)2))

#if (PHNT_MODE != PHNT_MODE_KERNEL)

// rev LdrLoadDll DllCharacteristics
#define LDR_DONT_RESOLVE_DLL_REFERENCES       0x00000002 // IMAGE_FILE_EXECUTABLE_IMAGE maps to DONT_RESOLVE_DLL_REFERENCES
#define LDR_PACKAGED_LIBRARY                  0x00000004 // LOAD_PACKAGED_LIBRARY
#define LDR_SEARCH_DEFAULT_DIRS               0x00001000 // LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
#define LDR_REQUIRE_SIGNED_TARGET             0x00800000 // maps to LOAD_LIBRARY_REQUIRE_SIGNED_TARGET (requires /INTEGRITYCHECK)
#define LDR_OS_INTEGRITY_CONTINUITY           0x80000000 // maps to LOAD_LIBRARY_OS_INTEGRITY_CONTINUITY // since REDSTONE2
// rev LdrLoadDll DllPath
#define LDR_PATH_IS_FLAGS                     0x00000001
#define LDR_PATH_VALID_FLAGS                  0x00007F08
#define LDR_PATH_WITH_ALTERED_SEARCH_PATH     0x00000008 // LOAD_WITH_ALTERED_SEARCH_PATH
#define LDR_PATH_SEARCH_DLL_LOAD_DIR          0x00000100 // LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
#define LDR_PATH_SEARCH_APPLICATION_DIR       0x00000200 // LOAD_LIBRARY_SEARCH_APPLICATION_DIR
#define LDR_PATH_SEARCH_USER_DIRS             0x00000400 // LOAD_LIBRARY_SEARCH_USER_DIRS
#define LDR_PATH_SEARCH_SYSTEM32              0x00000800 // LOAD_LIBRARY_SEARCH_SYSTEM32
#define LDR_PATH_SEARCH_DEFAULT_DIRS          0x00001000 // LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
#define LDR_PATH_SAFE_CURRENT_DIRS            0x00002000 // LOAD_LIBRARY_SAFE_CURRENT_DIRS // since REDSTONE1
#define LDR_PATH_SEARCH_SYSTEM32_NO_FORWARDER 0x00004000 // LOAD_LIBRARY_SEARCH_SYSTEM32_NO_FORWARDER // since REDSTONE1

typedef union _LDR_DLL_PATH
{
    PCWSTR SearchPath;  // bit 0 clear, non-NULL: wide-string search path
    ULONG_PTR Flags;    // bit 0 set: LDR_PATH_IS_FLAGS | LDR_PATH_* combination
    struct
    {
        ULONG_PTR IsFlags : 1;                   // bit 0  (0x00001) LDR_PATH_IS_FLAGS
        ULONG_PTR Reserved1 : 2;                 // bits 1-2
        ULONG_PTR WithAlteredSearchPath : 1;     // bit 3  (0x00008) LOAD_WITH_ALTERED_SEARCH_PATH
        ULONG_PTR Reserved2 : 4;                 // bits 4-7
        ULONG_PTR SearchDllLoadDir : 1;          // bit 8  (0x00100) LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR
        ULONG_PTR SearchApplicationDir : 1;      // bit 9  (0x00200) LOAD_LIBRARY_SEARCH_APPLICATION_DIR
        ULONG_PTR SearchUserDirs : 1;            // bit 10 (0x00400) LOAD_LIBRARY_SEARCH_USER_DIRS
        ULONG_PTR SearchSystem32 : 1;            // bit 11 (0x00800) LOAD_LIBRARY_SEARCH_SYSTEM32
        ULONG_PTR SearchDefaultDirs : 1;         // bit 12 (0x01000) LOAD_LIBRARY_SEARCH_DEFAULT_DIRS
        ULONG_PTR SafeCurrentDirs : 1;           // bit 13 (0x02000) LOAD_LIBRARY_SAFE_CURRENT_DIRS // since REDSTONE1
        ULONG_PTR SearchSystem32NoForwarder : 1; // bit 14 (0x04000) LOAD_LIBRARY_SEARCH_SYSTEM32_NO_FORWARDER // since REDSTONE1
        ULONG_PTR Reserved3 : sizeof(ULONG_PTR) * 8 - 15;
    };
} LDR_DLL_PATH, *PLDR_DLL_PATH;

/**
 * The LdrLoadDll routine loads the specified DLL into the address space of the calling process.
 *
 * \param DllPath A pointer to a Unicode string specifying the search path for the DLL or a combination of LDR_PATH_* flags. If NULL, the default search order is used.
 * \param DllCharacteristics A pointer to a variable specifying DLL characteristics.
 * \param DllName A pointer to a UNICODE_STRING structure containing the name of the DLL to load.
 * \param DllHandle A pointer that receives the handle to module on success.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw
 * \remarks Loads the named image into the current process and returns a loader module base, not an Object
 * Manager handle. Successful ordinary loads acquire a reference released with LdrUnloadDll; do not use
 * NtClose. Loading executes loader callbacks and image initialization.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrLoadDll(
    _In_opt_ PLDR_DLL_PATH DllPath,
    _In_opt_ PULONG DllCharacteristics,
    _In_ PCUNICODE_STRING DllName,
    _Out_ PVOID *DllHandle
    );

/**
 * The LdrUnloadDll routine unloads the specified DLL from the address space of the calling process.
 *
 * \param DllHandle A handle to the DLL module to unload, as returned by LdrLoadDll.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibrary
 * \remarks Releases a loader reference, potentially running detach/notification callbacks and unmapping the
 * image at the last reference. Do not use it for a borrowed base from an unchanged-refcount lookup.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrUnloadDll(
    _In_ PVOID DllHandle
    );

/**
 * The LdrGetDllHandle routine retrieves a handle to a module that is already loaded in the calling process.
 *
 * \param DllPath A pointer to a Unicode string specifying the search path for the DLL or a combination of LDR_PATH_* flags. If NULL, the default search order is used.
 * \param DllCharacteristics A pointer to a variable specifying DLL characteristics. Can be NULL.
 * \param DllName A pointer to a UNICODE_STRING structure containing the name of the DLL to find.
 * \param DllHandle A pointer that receives the handle to the loaded DLL module on success.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw
 * \remarks Looks up an already loaded DLL without adding a load reference. A failed lookup can leave
 * DllHandle unchanged; initialize and consume the output only after NT_SUCCESS. Do not balance this lookup
 * with LdrUnloadDll unless a separate reference was acquired.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllHandle(
    _In_opt_ PLDR_DLL_PATH DllPath,
    _In_opt_ PULONG DllCharacteristics,
    _In_ PCUNICODE_STRING DllName,
    _Out_ PVOID *DllHandle
    );

// LdrGetDllHandleEx Flags
#define LDR_GET_DLL_HANDLE_EX_UNCHANGED_REFCOUNT 0x00000001
#define LDR_GET_DLL_HANDLE_EX_PIN 0x00000002

/**
 * The LdrGetDllHandleEx routine retrieves a handle to a module that is already loaded in the calling process, with extended control over reference counting.
 *
 * \param Flags A combination of flags that control behavior:
 *  - LDR_GET_DLL_HANDLE_EX_UNCHANGED_REFCOUNT: Do not modify the module's reference count.
 *  - LDR_GET_DLL_HANDLE_EX_PIN: Pin the module so it cannot be unloaded for the lifetime of the process.
 * \param DllPath An optional semicolon-separated search path used to resolve DllName if needed. If NULL, the default module lookup is used.
 * \param DllCharacteristics Optional pointer to the DLL characteristics (same values accepted by LdrLoadDll). Typically NULL for lookups.
 * \param DllName The Unicode name of the module to find. Can be a base name (e.g., "ntdll.dll") or a fully-qualified path.
 * \param DllHandle Receives the module handle on success.
 * \return NTSTATUS Successful or errant status.
 * \remarks For ordinary lookups Flags=0 adds a load reference, while
 * LDR_GET_DLL_HANDLE_EX_UNCHANGED_REFCOUNT avoids it. The pin flag has different lifetime semantics. A
 * failed lookup can preserve the handle output. Do not treat every successful lookup as a reference to unload.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllHandleEx(
    _In_ ULONG Flags,
    _In_opt_ PLDR_DLL_PATH DllPath,
    _In_opt_ PULONG DllCharacteristics,
    _In_ PCUNICODE_STRING DllName,
    _Out_ PVOID *DllHandle
    );

// rev
/**
 * The LdrGetDllHandleByMapping routine retrieves a module handle for an image that is already loaded in the calling process, identified by base address.
 *
 * \param BaseAddress The base address of a mapped image (image or datafile view).
 * \param DllHandle Receives the module handle corresponding to the base address.
 * \return NTSTATUS Successful or errant status.
 * \remarks Matches a mapped PE image to a loaded module and acquires a load reference on success; balance it
 * with LdrUnloadDll. The mapping must be a readable image, not an arbitrary opaque handle.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllHandleByMapping(
    _In_ PVOID BaseAddress,
    _Out_ PVOID *DllHandle
    );

// rev
/**
 * The LdrGetDllHandleByName routine retrieves a module handle by base name and/or full path for a DLL already loaded in the calling process.
 *
 * \param BaseDllName Optional base file name (e.g., "kernel32.dll"). Note: Matching is case-insensitive.
 * \param FullDllName Optional fully-qualified path of the module. Note: Matching is case-insensitive.
 * \param DllHandle Receives the module handle on success.
 * \return NTSTATUS Successful or errant status.
 * \remarks At least one of BaseDllName or FullDllName must be supplied. If both are supplied, they must refer to the same module.
 * \remarks Finds a loaded module by base/full name and increments its load count on success. Balance the
 * acquired reference with LdrUnloadDll. This is not the unchanged-refcount contract of LdrGetDllHandle.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllHandleByName(
    _In_opt_ PCUNICODE_STRING BaseDllName,
    _In_opt_ PCUNICODE_STRING FullDllName,
    _Out_ PVOID *DllHandle
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// rev
/**
 * The LdrGetDllFullName routine retrieves the full file system path of a loaded module.
 *
 * \param DllHandle A handle to the loaded module (base address).
 * \param FullDllName A pointer to a UNICODE_STRING structure that receives the full path.
 * \return NTSTATUS Successful or errant status.
 * \remarks Copies into caller-owned Buffer/MaximumLength; it does not allocate a UNICODE_STRING buffer.
 * Length is the number of bytes actually copied, including on STATUS_BUFFER_TOO_SMALL, not the required
 * full-name size. A terminator is written only when two extra bytes fit. NULL DllHandle selects the executable image.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllFullName(
    _In_opt_ PVOID DllHandle,
    _Inout_ PUNICODE_STRING FullDllName
    );

// rev
/**
 * The LdrGetDllPath routine retrieves the search path used for loading DLLs.
 *
 * \param DllName The name of the DLL being searched for.
 * \param Flags Search flags (LOAD_LIBRARY_SEARCH_*).
 * \param DllPath Receives a pointer to the search path string.
 * \param SearchPaths Receives a pointer to the search paths.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllPath(
    _In_  PCWSTR DllName,
    _In_  ULONG  Flags, // LOAD_LIBRARY_SEARCH_*
    _Out_ PWSTR* DllPath,
    _Out_ PWSTR* SearchPaths
    );

// rev
/**
 * The LdrGetDllDirectory routine retrieves the application-specific portion of the search path used to locate DLLs for the application.
 *
 * \param PathName A pointer to a buffer that receives the application-specific portion of the search path.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getdlldirectoryw
 * \remarks Reads Buffer and MaximumLength supplied by the caller. A short buffer
 * receives STATUS_BUFFER_TOO_SMALL and Length equal to the required byte count including the WCHAR
 * terminator; this differs from LdrGetDllFullName. The queried value is process DLL-directory state, not the working directory.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetDllDirectory(
    _Inout_ PUNICODE_STRING PathName
    );

// rev
/**
 * The LdrSetDllDirectory routine adds a directory to the search path used to locate DLLs for the application.
 *
 * \param PathName The directory to be added to the search path. If this parameter is NULL, the function restores the default search order.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-setdlldirectoryw
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrSetDllDirectory(
    _In_ PCUNICODE_STRING PathName
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

#define LDR_ADDREF_DLL_PIN 0x00000001

/**
 * The LdrAddRefDll routine increments the reference count of a loaded DLL or pins it so it cannot be unloaded.
 *
 * \param Flags Flags controlling the reference count (e.g., LDR_ADDREF_DLL_PIN).
 * \param DllHandle A handle to the DLL (base address).
 * \return NTSTATUS Successful or errant status.
 * \remarks Acquires another load reference for an already loaded image; Flags=0 is the ordinary
 * balanced-reference form. Pinning is a stronger lifetime operation and should not be used merely to protect a short query.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrAddRefDll(
    _In_ ULONG Flags,
    _In_ PVOID DllHandle
    );

/**
 * The LdrGetProcedureAddress routine retrieves the address of an exported function or variable from the specified DLL.
 *
 * \param DllHandle A handle to the DLL module.
 * \param ProcedureName An optional pointer to an ANSI_STRING structure containing the name of the function.
 * \param ProcedureNumber An optional ordinal of the function.
 * \param ProcedureAddress A pointer that receives the address of the exported function or variable.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getprocaddress
 * \remarks Resolves a named or ordinal export from a loaded module. This wrapper supplies Flags=0 and its
 * caller address to LdrGetProcedureAddressForCaller. Keep the module referenced while using the returned
 * code/data address; forwarders can involve other loader work.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetProcedureAddress(
    _In_ PVOID DllHandle,
    _In_opt_ PCANSI_STRING ProcedureName,
    _In_opt_ ULONG ProcedureNumber,
    _Out_ PVOID *ProcedureAddress
    );

// rev
#define LDR_GET_PROCEDURE_ADDRESS_DONT_RECORD_FORWARDER 0x00000001

// private
/**
 * The LdrGetProcedureAddressEx routine retrieves the address of an exported function or variable from the specified DLL.
 *
 * \param DllHandle A handle to the DLL module.
 * \param ProcedureName An optional pointer to an ANSI_STRING structure containing the name of the function.
 * \param ProcedureNumber An optional ordinal of the function.
 * \param ProcedureAddress A pointer that receives the address of the exported function or variable.
 * \param Flags Flags to modify the behavior of the function.
 * \return NTSTATUS Successful or errant status.
 * \remarks Resolves an export with LDR_GET_PROCEDURE_ADDRESS_* policy flags and forwards the caller address
 * to the common worker. The returned address is borrowed from loaded-image lifetime, not separately allocated storage.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetProcedureAddressEx(
    _In_ PVOID DllHandle,
    _In_opt_ PCANSI_STRING ProcedureName,
    _In_opt_ ULONG ProcedureNumber,
    _Out_ PVOID *ProcedureAddress,
    _In_ ULONG Flags // LDR_GET_PROCEDURE_ADDRESS_*
    );

/**
 * The LdrGetKnownDllSectionHandle routine retrieves a section handle for a known DLL.
 *
 * \param DllName The name of the DLL.
 * \param KnownDlls32 TRUE if the known DLL is 32-bit, FALSE otherwise.
 * \param SectionHandle A pointer to a variable that receives the section handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetKnownDllSectionHandle(
    _In_ PCWSTR DllName,
    _In_ BOOLEAN KnownDlls32,
    _Out_ PHANDLE SectionHandle
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// rev
/**
 * The LdrGetProcedureAddressForCaller routine retrieves the address of an exported function or variable from the specified DLL.
 *
 * \param DllHandle A handle to the DLL module.
 * \param ProcedureName An optional pointer to an ANSI_STRING structure containing the name of the function.
 * \param ProcedureNumber An optional ordinal of the function.
 * \param ProcedureAddress A pointer that receives the address of the exported function or variable.
 * \param Flags Flags to modify the behavior of the function.
 * \param CallerAddress The address of the caller.
 * \return NTSTATUS Successful or errant status.
 * \remarks Resolves an export with explicit caller identity for loader policy. Do not interpret the result
 * as an owning module reference; retain the relevant image lifetime while using it. Error returns must be
 * checked before consuming ProcedureAddress.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetProcedureAddressForCaller(
    _In_ PVOID DllHandle,
    _In_opt_ PCANSI_STRING ProcedureName,
    _In_opt_ ULONG ProcedureNumber,
    _Out_ PVOID *ProcedureAddress,
    _In_ ULONG Flags, // LDR_GET_PROCEDURE_ADDRESS_*
    _In_ PVOID CallerAddress
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

#define LDR_LOCK_LOADER_LOCK_FLAG_RAISE_ON_ERRORS 0x00000001
#define LDR_LOCK_LOADER_LOCK_FLAG_TRY_ONLY 0x00000002

#define LDR_LOCK_LOADER_LOCK_DISPOSITION_INVALID 0
#define LDR_LOCK_LOADER_LOCK_DISPOSITION_LOCK_ACQUIRED 1
#define LDR_LOCK_LOADER_LOCK_DISPOSITION_LOCK_NOT_ACQUIRED 2

/**
 * The LdrLockLoaderLock routine acquires the loader lock.
 *
 * \param Flags Flags to modify the behavior of the function (e.g., LDR_LOCK_LOADER_LOCK_FLAG_RAISE_ON_ERRORS).
 * \param Disposition An optional pointer to a variable that receives the disposition of the lock (LDR_LOCK_LOADER_LOCK_DISPOSITION_*).
 * \param Cookie A pointer to a variable that receives a cookie for the lock, which is used to release it.
 * \return NTSTATUS Successful or errant status.
 * \remarks Flag 0x2 is try-only and requires Disposition. STATUS_SUCCESS alone
 * does not establish acquisition: Disposition=1 means acquired, 2 means not acquired. Flag 0x1 requests
 * exception-style errors. Release an acquired opaque Cookie on the same thread; do not hold the lock across
 * arbitrary callbacks or waits.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrLockLoaderLock(
    _In_ ULONG Flags,
    _Out_opt_ PULONG Disposition,
    _Out_ PVOID *Cookie
    );

#define LDR_UNLOCK_LOADER_LOCK_FLAG_RAISE_ON_ERRORS 0x00000001

/**
 * The LdrUnlockLoaderLock routine releases the loader lock.
 *
 * \param Flags Flags to modify the behavior of the function (e.g., LDR_UNLOCK_LOADER_LOCK_FLAG_RAISE_ON_ERRORS).
 * \param Cookie The cookie received from LdrLockLoaderLock.
 * \return NTSTATUS Successful or errant status.
 * \remarks Releases the acquisition represented by the opaque cookie on its acquiring thread. Cookie=NULL is
 * a successful no-op. A non-NULL cookie is not a pointer to dereference or a general
 * handle to close.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrUnlockLoaderLock(
    _In_ ULONG Flags,
    _In_ PVOID Cookie
    );

// private
/**
 * The LdrProcessRelocationBlock routine processes a relocation block.
 *
 * \param VA The virtual address of the relocation block.
 * \param SizeOfBlock The size of the relocation block.
 * \param NextOffset A pointer to the next offset.
 * \param Diff The difference to apply to the relocations.
 * \return PIMAGE_BASE_RELOCATION A pointer to the next relocation block.
 */
_Must_inspect_result_
_Maybenull_
NTSYSAPI
PIMAGE_BASE_RELOCATION
NTAPI
LdrProcessRelocationBlock(
    _In_ ULONG_PTR VA,
    _In_ ULONG SizeOfBlock,
    _In_ PUSHORT NextOffset,
    _In_ LONG_PTR Diff
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// private
/**
 * The LdrProcessRelocationBlockEx routine processes a relocation block for a specific machine type.
 *
 * \param Machine The machine type for the relocation (e.g., IMAGE_FILE_MACHINE_AMD64).
 * \param VA The virtual address of the relocation block.
 * \param SizeOfBlock The size of the relocation block.
 * \param NextOffset A pointer to the next offset.
 * \param Diff The difference to apply to the relocations.
 * \return PIMAGE_BASE_RELOCATION A pointer to the next relocation block.
 */
_Must_inspect_result_
_Maybenull_
NTSYSAPI
PIMAGE_BASE_RELOCATION
NTAPI
LdrProcessRelocationBlockEx(
    _In_ ULONG Machine, // IMAGE_FILE_MACHINE_AMD64|IMAGE_FILE_MACHINE_ARM|IMAGE_FILE_MACHINE_THUMB|IMAGE_FILE_MACHINE_ARMNT
    _In_ ULONG_PTR VA,
    _In_ ULONG SizeOfBlock,
    _In_ PUSHORT NextOffset,
    _In_ LONG_PTR Diff
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

typedef _Function_class_(LDR_IMPORT_MODULE_CALLBACK)
VOID NTAPI LDR_IMPORT_MODULE_CALLBACK(
    _In_ PVOID Parameter,
    _In_ PCSTR ModuleName
    );
typedef LDR_IMPORT_MODULE_CALLBACK* PLDR_IMPORT_MODULE_CALLBACK;

// private
/**
 * The LdrVerifyImageMatchesChecksum routine verifies that an image matches its checksum.
 *
 * \param ImageFileHandle A handle to the image file.
 * \param ImportCallbackRoutine An optional pointer to a callback routine for imports.
 * \param ImportCallbackParameter A pointer to a parameter to pass to the callback routine.
 * \param ImageCharacteristics An optional pointer to a variable that receives the image characteristics.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrVerifyImageMatchesChecksum(
    _In_ HANDLE ImageFileHandle,
    _In_opt_ PLDR_IMPORT_MODULE_CALLBACK ImportCallbackRoutine,
    _In_ PVOID ImportCallbackParameter,
    _Out_opt_ PUSHORT ImageCharacteristics
    );

// private
typedef struct _LDR_IMPORT_CALLBACK_INFO
{
    PLDR_IMPORT_MODULE_CALLBACK ImportCallbackRoutine;
    PVOID ImportCallbackParameter;
} LDR_IMPORT_CALLBACK_INFO, *PLDR_IMPORT_CALLBACK_INFO;

// private
typedef struct _LDR_SECTION_INFO
{
    HANDLE SectionHandle;
    ACCESS_MASK DesiredAccess;
    POBJECT_ATTRIBUTES ObjA;
    ULONG SectionPageProtection;
    ULONG AllocationAttributes;
} LDR_SECTION_INFO, *PLDR_SECTION_INFO;

// rev
#define LDR_VERIFY_IMAGE_FLAG_USE_CALLBACK 0x01
#define LDR_VERIFY_IMAGE_FLAG_USE_SECTION_INFO 0x02
#define LDR_VERIFY_IMAGE_FLAG_RETURN_IMAGE_CHARACTERISTICS 0x04

// private
typedef struct _LDR_VERIFY_IMAGE_INFO
{
    ULONG Size;
    ULONG Flags; // LDR_VERIFY_IMAGE_FLAG_*
    LDR_IMPORT_CALLBACK_INFO CallbackInfo;
    LDR_SECTION_INFO SectionInfo;
    USHORT ImageCharacteristics;
} LDR_VERIFY_IMAGE_INFO, *PLDR_VERIFY_IMAGE_INFO;

// private
/**
 * The LdrVerifyImageMatchesChecksumEx routine verifies that an image matches its checksum with extended information.
 *
 * \param ImageFileHandle A handle to the image file.
 * \param VerifyInfo A pointer to a LDR_VERIFY_IMAGE_INFO structure.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrVerifyImageMatchesChecksumEx(
    _In_ HANDLE ImageFileHandle,
    _Inout_ PLDR_VERIFY_IMAGE_INFO VerifyInfo
    );

// private
/**
 * The LdrQueryModuleServiceTags routine queries the service tags associated with a module.
 *
 * \param DllHandle A handle to the DLL module.
 * \param ServiceTagBuffer A pointer to a buffer to receive the service tags.
 * \param BufferSize A pointer to a variable that specifies the size of the buffer, and receives the required size.
 * \return NTSTATUS Successful or errant status.
 * \remarks BufferSize is an input element capacity and an output total tag count, not a byte count. NULL
 * ServiceTagBuffer is usable with zero capacity for sizing. A short buffer can receive a prefix and
 * STATUS_BUFFER_TOO_SMALL; the returned count may exceed the copied prefix.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryModuleServiceTags(
    _In_ PVOID DllHandle,
    _Out_writes_to_opt_(*BufferSize, *BufferSize) PULONG ServiceTagBuffer,
    _Inout_ PULONG BufferSize
    );

// begin_msdn:"DLL Load Notification"

#define LDR_DLL_NOTIFICATION_REASON_LOADED 1
#define LDR_DLL_NOTIFICATION_REASON_UNLOADED 2

typedef struct _LDR_DLL_LOADED_NOTIFICATION_DATA
{
    ULONG Flags;
    PUNICODE_STRING FullDllName;
    PUNICODE_STRING BaseDllName;
    PVOID DllBase;
    ULONG SizeOfImage;
} LDR_DLL_LOADED_NOTIFICATION_DATA, *PLDR_DLL_LOADED_NOTIFICATION_DATA;

typedef struct _LDR_DLL_UNLOADED_NOTIFICATION_DATA
{
    ULONG Flags;
    PCUNICODE_STRING FullDllName;
    PCUNICODE_STRING BaseDllName;
    PVOID DllBase;
    ULONG SizeOfImage;
} LDR_DLL_UNLOADED_NOTIFICATION_DATA, *PLDR_DLL_UNLOADED_NOTIFICATION_DATA;

typedef union _LDR_DLL_NOTIFICATION_DATA
{
    LDR_DLL_LOADED_NOTIFICATION_DATA Loaded;
    LDR_DLL_UNLOADED_NOTIFICATION_DATA Unloaded;
} LDR_DLL_NOTIFICATION_DATA, *PLDR_DLL_NOTIFICATION_DATA;

typedef const LDR_DLL_NOTIFICATION_DATA *PCLDR_DLL_NOTIFICATION_DATA;

typedef _Function_class_(LDR_DLL_NOTIFICATION_FUNCTION)
VOID NTAPI LDR_DLL_NOTIFICATION_FUNCTION(
    _In_ ULONG NotificationReason,
    _In_ PCLDR_DLL_NOTIFICATION_DATA NotificationData,
    _In_opt_ PVOID Context
    );
typedef LDR_DLL_NOTIFICATION_FUNCTION* PLDR_DLL_NOTIFICATION_FUNCTION;

/**
 * Registers for notification when a DLL is first loaded. This notification occurs before dynamic linking takes place.
 *
 * \param Flags This parameter must be zero.
 * \param NotificationFunction A pointer to an LdrDllNotification notification callback function to call when the DLL is loaded.
 * \param Context A pointer to context data for the callback function.
 * \param Cookie A pointer to a variable to receive an identifier for the callback function. This identifier is used to unregister the notification callback function.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrregisterdllnotification
 * \remarks Registers a process-local loader notification callback; Flags must be zero. Keep callback code
 * and borrowed Context alive until unregistering the returned Cookie. Notifications execute during loader
 * activity, so avoid reentrant loader-dependent operations in the callback.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrRegisterDllNotification(
    _In_ ULONG Flags,
    _In_ PLDR_DLL_NOTIFICATION_FUNCTION NotificationFunction,
    _In_opt_ PVOID Context,
    _Out_ PVOID *Cookie
    );

/**
 * Cancels DLL load notification previously registered by calling the LdrRegisterDllNotification function.
 *
 * \param Cookie A pointer to the callback identifier received from the LdrRegisterDllNotification call that registered for notification.
 * \return NTSTATUS Successful or errant status.
 * \remarks Https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrunregisterdllnotification
 * \remarks Removes and frees the registration identified by Cookie. The implementation searches
 * for the exact cookie and returns STATUS_DLL_NOT_FOUND when it is not registered; it does not dereference a
 * missing cookie as a registration.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrUnregisterDllNotification(
    _In_ PVOID Cookie
    );

// end_msdn

#if (PHNT_VERSION >= PHNT_WINDOWS_8 && PHNT_VERSION < PHNT_WINDOWS_11)
// deprecated
/**
 * The LdrStandardizeSystemPath routine standardizes a system path.
 *
 * \param SystemPath A pointer to a UNICODE_STRING structure containing the system path.
 */
NTSYSAPI
VOID
NTAPI
LdrStandardizeSystemPath(
    _In_ PCUNICODE_STRING SystemPath
    );
#endif

typedef struct _LDR_FAILURE_DATA
{
    NTSTATUS Status;
    WCHAR DllName[0x20];
    WCHAR AdditionalInfo[0x20];
} LDR_FAILURE_DATA, *PLDR_FAILURE_DATA;

#if (PHNT_VERSION >= PHNT_WINDOWS_VISTA)
/**
 * The LdrGetFailureData routine retrieves failure data from the loader.
 *
 * \return PLDR_FAILURE_DATA A pointer to the loader failure data.
 */
NTSYSAPI
PLDR_FAILURE_DATA
NTAPI
LdrGetFailureData(
    VOID
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_VISTA)

// WIN8 to REDSTONE
typedef struct _PS_MITIGATION_OPTIONS_MAP_V1
{
    ULONG64 Map[1];
} PS_MITIGATION_OPTIONS_MAP_V1, *PPS_MITIGATION_OPTIONS_MAP_V1;

// private // REDSTONE2 to 19H2
typedef struct _PS_MITIGATION_OPTIONS_MAP_V2
{
    ULONG64 Map[2];
} PS_MITIGATION_OPTIONS_MAP_V2, *PPS_MITIGATION_OPTIONS_MAP_V2;

// private // since 20H1
typedef struct _PS_MITIGATION_OPTIONS_MAP_V3
{
    ULONG64 Map[3];
} PS_MITIGATION_OPTIONS_MAP_V3, *PPS_MITIGATION_OPTIONS_MAP_V3;

typedef PS_MITIGATION_OPTIONS_MAP_V3
    PS_MITIGATION_OPTIONS_MAP, *PPS_MITIGATION_OPTIONS_MAP;

// private // REDSTONE3 to 19H2
typedef struct _PS_MITIGATION_AUDIT_OPTIONS_MAP_V2
{
    ULONG64 Map[2];
} PS_MITIGATION_AUDIT_OPTIONS_MAP_V2, *PPS_MITIGATION_AUDIT_OPTIONS_MAP_V2;

// private // since 20H1
typedef struct _PS_MITIGATION_AUDIT_OPTIONS_MAP_V3
{
    ULONG64 Map[3];
} PS_MITIGATION_AUDIT_OPTIONS_MAP_V3, *PPS_MITIGATION_AUDIT_OPTIONS_MAP_V3,
    PS_MITIGATION_AUDIT_OPTIONS_MAP, *PPS_MITIGATION_AUDIT_OPTIONS_MAP;

// private // WIN8 to REDSTONE
_Struct_size_bytes_(Size)
typedef struct _PS_SYSTEM_DLL_INIT_BLOCK_V1
{
    ULONG Size;
    ULONG SystemDllWowRelocation;
    ULONG64 SystemDllNativeRelocation;
    ULONG Wow64SharedInformation[16]; // use WOW64_SHARED_INFORMATION as index
    ULONG RngData;
    union
    {
        ULONG Flags;
        struct
        {
            ULONG CfgOverride : 1; // since REDSTONE
            ULONG Reserved : 31;
        };
    };
    ULONG64 MitigationOptions;
    ULONG64 CfgBitMap; // since WINBLUE
    ULONG64 CfgBitMapSize;
    ULONG64 Wow64CfgBitMap; // since THRESHOLD
    ULONG64 Wow64CfgBitMapSize;
} PS_SYSTEM_DLL_INIT_BLOCK_V1, *PPS_SYSTEM_DLL_INIT_BLOCK_V1;

// RS2 - 19H2
_Struct_size_bytes_(Size)
typedef struct _PS_SYSTEM_DLL_INIT_BLOCK_V2
{
    ULONG Size;
    ULONG64 SystemDllWowRelocation;
    ULONG64 SystemDllNativeRelocation;
    ULONG64 Wow64SharedInformation[16]; // use WOW64_SHARED_INFORMATION as index
    ULONG RngData;
    union
    {
        ULONG Flags;
        struct
        {
            ULONG CfgOverride : 1;
            ULONG Reserved : 31;
        };
    };
    PS_MITIGATION_OPTIONS_MAP_V2 MitigationOptionsMap;
    ULONG64 CfgBitMap;
    ULONG64 CfgBitMapSize;
    ULONG64 Wow64CfgBitMap;
    ULONG64 Wow64CfgBitMapSize;
    PS_MITIGATION_AUDIT_OPTIONS_MAP_V2 MitigationAuditOptionsMap; // since REDSTONE3
} PS_SYSTEM_DLL_INIT_BLOCK_V2, *PPS_SYSTEM_DLL_INIT_BLOCK_V2;

// private // since 20H1
_Struct_size_bytes_(Size)
typedef struct _PS_SYSTEM_DLL_INIT_BLOCK_V3
{
    ULONG Size;
    ULONG64 SystemDllWowRelocation; // effectively since WIN8
    ULONG64 SystemDllNativeRelocation;
    ULONG64 Wow64SharedInformation[16]; // use WOW64_SHARED_INFORMATION as index
    ULONG RngData;
    union
    {
        ULONG Flags;
        struct
        {
            ULONG CfgOverride : 1; // effectively since REDSTONE
            ULONG Reserved : 31;
        };
    };
    PS_MITIGATION_OPTIONS_MAP_V3 MitigationOptionsMap;
    ULONG64 CfgBitMap; // effectively since WINBLUE
    ULONG64 CfgBitMapSize;
    ULONG64 Wow64CfgBitMap; // effectively since THRESHOLD
    ULONG64 Wow64CfgBitMapSize;
    PS_MITIGATION_AUDIT_OPTIONS_MAP_V3 MitigationAuditOptionsMap; // effectively since REDSTONE3
    ULONG64 ScpCfgCheckFunction; // since 24H2
    ULONG64 ScpCfgCheckESFunction;
    ULONG64 ScpCfgDispatchFunction;
    ULONG64 ScpCfgDispatchESFunction;
    ULONG64 ScpArm64EcCallCheck;
    ULONG64 ScpArm64EcCfgCheckFunction;
    ULONG64 ScpArm64EcCfgCheckESFunction;
} PS_SYSTEM_DLL_INIT_BLOCK_V3, *PPS_SYSTEM_DLL_INIT_BLOCK_V3,
    PS_SYSTEM_DLL_INIT_BLOCK, *PPS_SYSTEM_DLL_INIT_BLOCK;

// private
#if (PHNT_VERSION >= PHNT_WINDOWS_8)
NTSYSAPI PS_SYSTEM_DLL_INIT_BLOCK LdrSystemDllInitBlock;
#endif

// rev see also MEMORY_IMAGE_EXTENSION_INFORMATION
typedef struct _RTL_SCPCFG_NTDLL_EXPORTS
{
    PVOID ScpCfgHeader_Nop;
    PVOID ScpCfgEnd_Nop;
    PVOID ScpCfgHeader;
    PVOID ScpCfgEnd;
    PVOID ScpCfgHeader_ES;
    PVOID ScpCfgEnd_ES;
    PVOID ScpCfgHeader_Fptr;
    PVOID ScpCfgEnd_Fptr;
    PVOID LdrpGuardDispatchIcallNoESFptr;
    PVOID __guard_dispatch_icall_fptr;
    PVOID LdrpGuardCheckIcallNoESFptr;
    PVOID __guard_check_icall_fptr;
    PVOID LdrpHandleInvalidUserCallTarget;
    struct
    {
        PVOID NtOpenFile;
        PVOID NtCreateSection;
        PVOID NtQueryAttributesFile;
        PVOID NtOpenSection;
        PVOID NtMapViewOfSection;
    } LdrpCriticalLoaderFunctions;
    struct
    {
        PVOID SymCryptMd4Init;
        PVOID SymCryptMd4Append;
        PVOID SymCryptMd4AppendBlocks;
        PVOID SymCryptMd4StateCopy;
    } SymCryptMd4Algorithm_default;
} RTL_SCPCFG_NTDLL_EXPORTS, *PRTL_SCPCFG_NTDLL_EXPORTS;

// rev
#if (PHNT_VERSION >= PHNT_WINDOWS_11_24H2)
NTSYSAPI RTL_SCPCFG_NTDLL_EXPORTS RtlpScpCfgNtdllExports;
#endif

//
// Load as data table
//

// private
/**
 * The LdrAddLoadAsDataTable routine adds a loaded DLL to the loader data table.
 *
 * \param DllHandle A handle to the DLL module.
 * \param FilePath An optional pointer to a wide-character string containing the file path.
 * \param FileSize The size of the file.
 * \param FileHandle A handle to the file.
 * \param ActCtx An optional pointer to an activation context.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrAddLoadAsDataTable(
    _In_ PVOID DllHandle,
    _In_opt_ PCWSTR FilePath,
    _In_ SIZE_T FileSize,
    _In_ HANDLE FileHandle,
    _In_opt_ PACTIVATION_CONTEXT ActCtx
    );

// private
/**
 * The LdrRemoveLoadAsDataTable routine removes a loaded DLL from the loader data table.
 *
 * \param DllHandle A handle to the DLL module.
 * \param BaseModule A pointer to a variable that receives the base address of the module.
 * \param FileSize An optional pointer to a variable that receives the file size.
 * \param Flags Flags to modify the behavior of the function.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrRemoveLoadAsDataTable(
    _In_ PVOID DllHandle,
    _Out_ PVOID *BaseModule,
    _Out_opt_ PSIZE_T FileSize,
    _In_ ULONG Flags
    );

// private
/**
 * The LdrGetFileNameFromLoadAsDataTable routine retrieves the file name of a DLL loaded as a data table.
 *
 * \param DllHandle A handle to the DLL module.
 * \param FileName A pointer to a variable that receives a pointer to the file name.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrGetFileNameFromLoadAsDataTable(
    _In_ PVOID DllHandle,
    _Out_ PWSTR *FileName
    );

/**
 * The LdrDisableThreadCalloutsForDll routine disables thread callouts for the specified DLL.
 *
 * \param DllHandle A handle to the DLL module.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrDisableThreadCalloutsForDll(
    _In_ PVOID DllHandle
    );

//
// Resources
//

// NtCurrentTeb()->ResourceRetValue
// LdrFindResource* and LdrAccessResource
typedef struct _LDR_RESLOADER_RET
{
    PVOID Module;
    IMAGE_RESOURCE_DATA_ENTRY* DataEntry;
    PVOID TargetModule;
} LDR_RESLOADER_RET, *PLDR_RESLOADER_RET;

/**
 * The LdrAccessResource function returns a pointer to the first byte of the specified resource in memory.
 *
 * \param DllHandle A handle to the DLL.
 * \param ResourceDataEntry The resource information block.
 * \param ResourceBuffer The pointer to the specified resource in memory.
 * \param ResourceLength The size, in bytes, of the specified resource.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadresource
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrAccessResource(
    _In_ PVOID DllHandle,
    _In_ PIMAGE_RESOURCE_DATA_ENTRY ResourceDataEntry,
    _Out_opt_ PVOID *ResourceBuffer,
    _Out_opt_ ULONG *ResourceLength
    );

/**
 * The LdrFindResource_U function determines the location of a resource in a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param ResourcePath A pointer to an array of Type/Name/Language/(optional)AlternateType.
 * \param Count The number of elements in the ResourcePath array.
 * \param ResourceDataEntry The resource information block.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-findresourceexw
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrFindResource_U(
    _In_ PVOID DllHandle,
    _In_reads_(Count) PULONG_PTR ResourcePath,
    _In_ ULONG Count,
    _Out_ PIMAGE_RESOURCE_DATA_ENTRY *ResourceDataEntry
    );

// Flags for LdrFindResourceEx_U (LdrpSearchResourceSection_U) and (Win8+) LdrResFindResource/LdrResSearchResource
typedef enum _LDR_RESOURCE_QUERY_FLAGS
{
    LDR_RES_SEARCH_PATH_ALT_TYPE             = 0x00000001u,  // Enables 4-key path mode (requires Count==4)
    LDR_RES_SEARCH_PATH_ALLOW_SHORT          = 0x00000002u,  // Permit PathCount < 3 (else PathCount must be 3 or 4); the result is the IMAGE_RESOURCE_DIRECTORY reached by the path instead of a data entry (forced by LdrResFindResourceDirectory, rejected by LdrResFindResource)
    LDR_RES_SEARCH_SKIP_MUI                  = 0x00000004u,  // Skip language fallback chain (parent/thread/UI/system/ultimate languages); only match the exact requested language. LdrFindResourceEx_U fails with STATUS_RESOURCE_LANG_NOT_FOUND on miss
    LDR_RES_SEARCH_SKIP_CONFIG               = 0x00000008u,  // Bypass the RT_VERSION/RT_MANIFEST/"MUI" neutral-language fast-path; always evaluate the MUI RC config via LdrResGetRCConfig. Win8+ rejects it together with LDR_RES_SEARCH_MUI_CONFIG_CHECKED (STATUS_INVALID_PARAMETER_4)
    LDR_RES_SEARCH_MUI_CONFIG_CHECKED        = 0x00000010u,  // MUI configuration already resolved; skips LdrResGetRCConfig and the MUI alternate-module (.mui) search, so only the given module is searched (set internally by the fast-path and on .mun retry)
    LDR_RES_SEARCH_MUI_RECURSIVE             = 0x00000020u,  // Internal; searching inside a MUI alternate module (or fallback list exhausted): accept the first language entry of the directory. With MUI_CONFIG_CHECKED, the fallback language list is not built
    LDR_RES_SEARCH_MUI_STRINGS               = 0x00000040u,  // Enables 4-key path mode for MUI message strings; calls LdrpFindMessageInAlternateModule (requires Count==4)
    LDR_RES_SEARCH_FORCE_MUI                 = 0x00000080u,  // Reserved; forwarded by LdrpResSearchResourceMappedFile to LdrResFallbackLangList/LdrLoadAlternateResourceModuleEx but no consumer observed
    LDR_RES_INTERNAL_ALT_RETRY               = 0x01000000u,  // Internal-only; set by loader on alternate resource retry after STATUS_RESOURCE_TYPE_NOT_FOUND (except RT_VERSION/RT_MANIFEST); switches from .mui to .mun extension (callers must not set)
    LDR_RES_INTERNAL_NO_ALT_RETRY            = 0x02000000u,  // Internal-only; LdrpSearchResourceSection_U skips the .mun alternate-module retry (loader passes 0x02000030 for its own MUI/RC-config lookups). Rejected by LdrResSearchResource

    // Group masks (base flags)
    LDR_RES_SEARCH_PATH_MASK                 = (LDR_RES_SEARCH_PATH_ALT_TYPE | LDR_RES_SEARCH_PATH_ALLOW_SHORT | LDR_RES_SEARCH_MUI_STRINGS), // 0x00000043
    LDR_RES_SEARCH_KEY4_MASK                 = (LDR_RES_SEARCH_PATH_ALT_TYPE | LDR_RES_SEARCH_MUI_STRINGS),

    // Win8+ extended flags for LdrResFindResource, LdrpResGetResourceDirectory, LdrResSearchResource
    // (LdrFindResourceEx_U uses LDR_RES_SEARCH_PATH_* and LDR_RES_SEARCH_MUI_* above; it infers load mode from DllHandle LDR_IS_* bits)

    // Search load modes (mutually exclusive; Win8+ only)
    LDR_RES_SEARCH_LOAD_IMAGE                = 0x00000100u,  // DllHandle is a normal loaded image or LDR_IS_IMAGEMAPPING (default; added automatically if no mode specified)
    LDR_RES_SEARCH_LOAD_DATAFILE             = 0x00000200u,  // DllHandle is a memory-mapped datafile; bit 0 (LDR_IS_DATAFILE) is set on the address internally
    LDR_RES_SEARCH_LOAD_MAPPED               = 0x00000400u,  // DllHandle is a DOS file path (PCWSTR) opened and mapped read-only as a datafile; validated via LdrpResValidateFilePath under STRICT. Rejected by LdrResFindResource/LdrResFindResourceDirectory
    LDR_RES_SEARCH_LOAD_VIEW                 = 0x00000800u,  // DllHandle is an NT file handle (HANDLE) mapped read-only by LdrpResMapFile (handle is not closed); with LDR_RES_SEARCH_MUI_DEPENDENCY the file is read via the handle without mapping. Rejected by LdrResFindResource/LdrResFindResourceDirectory

    // Validation behavior flags (apply to all load modes; STRICT is implied unless LENIENT is set)
    LDR_RES_SEARCH_STRICT                    = 0x00001000u,  // Default (added unless LENIENT). Bounds-checked PE header/resource directory parsing, validates DllHandle, fails if the mapping size or fallback language list cannot be determined
    LDR_RES_SEARCH_LENIENT                   = 0x00002000u,  // Suppress automatic STRICT; continue if mapping size fails; LdrResGetRCConfig also skips MUI RC config structure validation. Mutually exclusive with STRICT
    LDR_RES_SEARCH_ALT_FALLBACK              = 0x00004000u,  // Reserved; behavior not confirmed by code analysis (fallback is unconditional)

    // Optimization/Dependency flags
    LDR_RES_SEARCH_MUI_DEPENDENCY            = 0x00008000u,  // Read the resource directly from the file handle (LdrpResSearchResourceHandle) without mapping; requires LDR_RES_SEARCH_LOAD_VIEW and LDR_RES_SEARCH_MUI_CONFIG_CHECKED

    // Size override flags
    LDR_RES_SEARCH_USE_INPUT_SIZE_MAPPED     = 0x00020000u,  // *ResourceLength (in, non-zero) is the maximum allowed file size; fails with STATUS_INVALID_VIEW_SIZE if the file is larger. Requires LDR_RES_SEARCH_LOAD_MAPPED
    LDR_RES_SEARCH_USE_INPUT_SIZE            = 0x00080000u,  // Trust *ResourceLength (in, non-zero) as the mapping size instead of querying it; requires IMAGE or DATAFILE mode

    // Group masks (Win8+ extended flags)
    LDR_RES_SEARCH_LOAD_MODE_MASK            = (LDR_RES_SEARCH_LOAD_IMAGE | LDR_RES_SEARCH_LOAD_DATAFILE | LDR_RES_SEARCH_LOAD_MAPPED | LDR_RES_SEARCH_LOAD_VIEW), // 0x00000F00
    LDR_RES_SEARCH_BEHAVIOR_MASK             = (LDR_RES_SEARCH_STRICT | LDR_RES_SEARCH_LENIENT), // 0x00003000
    LDR_RES_SEARCH_SIZE_OVERRIDE_MASK        = (LDR_RES_SEARCH_USE_INPUT_SIZE_MAPPED | LDR_RES_SEARCH_USE_INPUT_SIZE), // 0x000A0000
    LDR_RES_SEARCH_PUBLIC_MASK               = 0x000FFFFFu   // LdrResSearchResource rejects bits outside this mask (STATUS_INVALID_PARAMETER_4); LdrFindResourceEx_U does not
} LDR_RESOURCE_QUERY_FLAGS;

/**
 * The LdrFindResourceEx_U function determines the location of a resource in a DLL.
 *
 * \param Flags Flags for the resource search.
 * \param DllHandle A handle to the DLL.
 * \param ResourcePath A pointer to an array of Type/Name/Language/(optional)AlternateType.
 * \param Count The number of elements in the ResourcePath array.
 * \param ResourceDataEntry The resource information block.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-findresourceexw
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrFindResourceEx_U(
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags,
    _In_ PVOID DllHandle,
    _In_reads_(Count) PULONG_PTR ResourcePath,
    _In_ ULONG Count,
    _Out_ PIMAGE_RESOURCE_DATA_ENTRY *ResourceDataEntry
    );

/**
 * The LdrFindResourceDirectory_U function determines the location of a resource directory in a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param ResourcePath A pointer to an array of Type/Name/Language/(optional)AlternateType identifiers.
 * \param Count The number of elements in the ResourcePath array.
 * \param ResourceDirectory Receives a pointer to the resource directory.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrFindResourceDirectory_U(
    _In_ PVOID DllHandle,
    _In_reads_(Count) PULONG_PTR ResourcePath,
    _In_ ULONG Count,
    _Out_ PIMAGE_RESOURCE_DIRECTORY *ResourceDirectory
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)


// rev
/**
 * The LdrResFindResource function finds a resource in a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param Type The type of the resource. This parameter can also be MAKEINTRESOURCE(ID), where ID is the integer identifier of the resource.
 * \param Name The name of the resource. This parameter can also be MAKEINTRESOURCE(ID), where ID is the integer identifier of the resource.
 * \param Language The language of the resource. This parameter can also be MAKEINTRESOURCE(ID), where ID is the integer identifier of the resource.
 * \param ResourceBuffer An optional pointer to receive the resource buffer.
 * \param ResourceLength An optional pointer to receive the resource length.
 * \param CultureName An optional buffer to receive the culture name.
 * \param CultureNameLength An optional pointer to receive the length of the culture name.
 * \param Flags Flags to modify the resource search.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResFindResource(
    _In_ PVOID DllHandle,
    _In_ PCWSTR Type,
    _In_ PCWSTR Name,
    _In_ PCWSTR Language,
    _Out_opt_ PVOID* ResourceBuffer,
    _Out_opt_ PSIZE_T ResourceLength,
    _Out_writes_opt_(*CultureNameLength) PWSTR CultureName, // WCHAR buffer[6]
    _Inout_opt_ PULONG CultureNameLength,
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags
    );

// rev
/**
 * The LdrResFindResourceDirectory function finds the resource directory containing the specified resource.
 *
 * \param DllHandle A handle to the DLL.
 * \param Type The type of the resource. This parameter can also be MAKEINTRESOURCE(ID), where ID is the integer identifier of the resource.
 * \param Name The name of the resource. This parameter can also be MAKEINTRESOURCE(ID), where ID is the integer identifier of the resource.
 * \param ResourceDirectory An optional pointer to receive the resource directory.
 * \param CultureName An optional buffer to receive the culture name.
 * \param CultureNameLength An optional pointer to receive the length of the culture name.
 * \param Flags Flags for the resource search.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResFindResourceDirectory(
    _In_ PVOID DllHandle,
    _In_ PCWSTR Type,
    _In_ PCWSTR Name,
    _Out_opt_ PIMAGE_RESOURCE_DIRECTORY* ResourceDirectory,
    _Out_writes_opt_(*CultureNameLength) PWSTR CultureName, // WCHAR buffer[6]
    _Inout_opt_ PULONG CultureNameLength,
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags
    );

// rev
// LDR_FALLBACK_LANG_LIST_ENTRY Source values
#define LDR_FALLBACK_LANG_SOURCE_REQUESTED          1   // The LangId passed by the caller
#define LDR_FALLBACK_LANG_SOURCE_PARENT             2   // Parent language (LdrpGetParentLangId); LangId 0 entries of this source are skipped by the search
#define LDR_FALLBACK_LANG_SOURCE_PREFERRED_UI       3   // Thread/process preferred UI language list (TEB->MergedPrefLanguages)
#define LDR_FALLBACK_LANG_SOURCE_ULTIMATE_FALLBACK  4   // Module ultimate fallback language (RtlpResUltimateFallbackInfo)
#define LDR_FALLBACK_LANG_SOURCE_ULTIMATE_FALLBACK_ALT 10 // Ultimate fallback with attribute bit 0 set; LdrpResSearchResourceMappedFile skips these (STATUS_INVALID_PARAMETER)

// rev
/**
 * One candidate language in the MUI fallback order. The resource search walks Entries[] in order and
 * loads the matching .mui (alternate) module for each LangId until the resource is found.
 * Size 8 bytes (LangId at +0, Source at +4).
 */
typedef struct _LDR_FALLBACK_LANG_LIST_ENTRY
{
    LANGID LangId;
    ULONG Source; // LDR_FALLBACK_LANG_SOURCE_*
} LDR_FALLBACK_LANG_LIST_ENTRY, *PLDR_FALLBACK_LANG_LIST_ENTRY;

// rev
/**
 * Ordered, de-duplicated language fallback list built by LdrResFallbackLangList (size 0x208).
 */
typedef struct _LDR_FALLBACK_LANG_LIST
{
    USHORT Count;                                   // Number of valid Entries (max 64; building stops when full)
    LDR_FALLBACK_LANG_LIST_ENTRY Entries[64];
    BOOLEAN NoNeutralFallback;                      // Set when a specific (non-neutral) language was requested or LDR_RES_SEARCH_SKIP_MUI was used;
                                                    //        when FALSE and every entry misses, the directory search accepts any language (LDR_RES_SEARCH_MUI_RECURSIVE)
} LDR_FALLBACK_LANG_LIST, *PLDR_FALLBACK_LANG_LIST;

// rev
/**
 * The LdrResFallbackLangList routine builds the ordered list of languages the MUI resource loader tries for a module:
 * the requested language, its parent, the preferred UI languages, the module's ultimate fallback language,
 * then (with LDR_RES_SEARCH_RESULT_NO_RC_CONFIG) the thread locale, the user and system default locales and en-US (0x409).
 * Used by LdrpResSearchResourceMappedFile before probing alternate (.mui) modules; not exported.
 *
 * \param DllHandle The module whose MUI RC config supplies the ultimate fallback language (may be NULL to skip that step).
 * \param MappingSize The size of the DllHandle mapping, forwarded to RtlpResUltimateFallbackInfo.
 * \param LangId The requested language ID (0 = neutral; no parent step).
 * \param Flags LDR_RES_SEARCH_SKIP_MUI (0x4) stops after the requested language; LDR_RES_SEARCH_RESULT_NO_RC_CONFIG (0x80000)
 * adds the thread/default locales; LDR_LOAD_ALT_RESOURCE_LIC_FILTER (0x100000) drops LIC-restricted languages.
 * \param FallbackList Receives the fallback list.
 * \return NTSTATUS Successful or errant status (STATUS_INVALID_PARAMETER if FallbackList is NULL).
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResFallbackLangList(
    _In_opt_ PVOID DllHandle,
    _In_opt_ SIZE_T MappingSize,
    _In_ LANGID LangId,
    _In_ ULONG Flags,
    _Out_ PLDR_FALLBACK_LANG_LIST FallbackList
    );

// rev
/**
 * The LdrpResGetResourceDirectory function returns the resource directory for a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param Size The size of the image mapping.
 * \param Flags Flags for the resource search.
 * \param ResourceDirectory An optional pointer to receive the resource directory.
 * \param OutHeaders The NT headers of the image.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrpResGetResourceDirectory(
    _In_ PVOID DllHandle,
    _In_ SIZE_T Size,
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags,
    _Out_ PIMAGE_RESOURCE_DIRECTORY* ResourceDirectory,
    _Out_ PIMAGE_NT_HEADERS* OutHeaders
    );

// rev
/**
 * The LdrResSearchResource function searches for a resource in a DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param ResourcePath A pointer to an array of Type/Name/Language/(optional)AlternateType.
 * \param ResourcePathCount The number of elements in the ResourcePath array.
 * \param Flags Flags for the resource search.
 * \param ResourceBuffer An optional pointer to receive the resource buffer.
 * \param ResourceLength An optional pointer to receive the resource length.
 * \param CultureName An optional buffer to receive the culture name.
 * \param CultureNameLength An optional pointer to receive the length of the culture name.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResSearchResource(
    _In_ PVOID DllHandle,
    _In_ PULONG_PTR ResourcePath,
    _In_ ULONG ResourcePathCount,
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags,
    _Out_opt_ PVOID* ResourceBuffer,
    _Out_opt_ PSIZE_T ResourceLength,
    _Out_writes_opt_(*CultureNameLength) PWSTR CultureName, // WCHAR buffer[6]
    _Inout_opt_ PULONG CultureNameLength
    );

// MUI_RC_CONFIG constants
#define MUI_RC_CONFIG_SIGNATURE 0xFEEDFACE
#define MUI_RC_CONFIG_VERSION_1_0 0x10000

// Flags1 constants
#define MUI_RC_CONFIG_FLAGS1_LOCALIZED 0x00000001
#define MUI_RC_CONFIG_FLAGS1_MUI       0x00000002

// Flags2 constants
#define MUI_RC_CONFIG_FLAGS2_VALID_MASK 0x00000033
#define MUI_RC_CONFIG_FLAGS2_FORCE_MUI  0x00000010

// ValidationField constants
#define MUI_RC_CONFIG_VALIDATION_MASK   0x00000100
#define MUI_RC_CONFIG_VALIDATION_MUI    0x00000100

// rev
typedef struct _MUI_RC_CONFIG
{
    ULONG Signature;          // Magic signature 0xFEEDFACE
    ULONG Size;               // Total size of this structure
    ULONG Version;            // Version (0x10000 = 1.0)
    ULONG Flags1;             // Primary flags field (MUI_RC_CONFIG_FLAGS1_*)
    ULONG Flags2;             // Secondary flags field (MUI_RC_CONFIG_FLAGS2_*)
    ULONG ValidationField;    // Additional validation field (MUI_RC_CONFIG_VALIDATION_*)
    ULONG Flags3;             // Tertiary flags field
    ULONG Reserved[10];

    // Data section offset/size pairs
    ULONG Section1Offset;     // e.g. Culture name
    ULONG Section1Size;
    ULONG Section2Offset;     // e.g. Module name
    ULONG Section2Size;
    ULONG MainTypesOffset;    // Named types in the primary module: multi-string, size in bytes (Section 3)
    ULONG MainTypesSize;
    ULONG Section4Offset;     // Integer (MAKEINTRESOURCE) types in the primary module: ULONG array, size in bytes
    ULONG Section4Size;
    ULONG MuiTypesOffset;     // Named types in the MUI module: multi-string, size in bytes (Section 5)
    ULONG MuiTypesSize;
    ULONG Section6Offset;     // Integer (MAKEINTRESOURCE) types in the MUI module: ULONG array, size in bytes
    ULONG Section6Size;
    ULONG Section7Offset;
    ULONG Section7Size;
    ULONG Section8Offset;
    ULONG Section8Size;
    // Variable length data follows...
} MUI_RC_CONFIG, *PMUI_RC_CONFIG;

// Internal status flags for resource searching (returned by LdrIsResItemExist/LdrRscIsTypeExist and OR-ed into the
// search flags). They describe where the MUI RC config says a resource type lives.
#define LDR_RES_SEARCH_RESULT_NOT_IN_MUI         0x00020000u // Type is not listed in the config MUI type lists (Section5/Section6): skip .mui modules
#define LDR_RES_SEARCH_RESULT_NOT_IN_MAIN        0x00040000u // Type is not listed in the config main type lists (MainTypes/Section4): skip the main module
#define LDR_RES_SEARCH_RESULT_NO_RC_CONFIG       0x00080000u // Module has no valid MUI RC config: search the main module only
#define LDR_RES_SEARCH_RESULT_FORCE_MUI          0x00100000u // Config ValidationField & MUI_RC_CONFIG_VALIDATION_MUI; consumed as LDR_LOAD_ALT_RESOURCE_LIC_FILTER
#define LDR_RES_SEARCH_RESULT_MUI_ONLY           0x00200000u // Config Flags2 & MUI_RC_CONFIG_FLAGS2_FORCE_MUI; no consumer observed
// NOT_IN_MUI|NOT_IN_MAIN (0x60000) is also returned when the type lookup fails: STATUS_RESOURCE_TYPE_NOT_FOUND.
// Deprecated misnomers (the bits mean the type was NOT found in that list):
#define LDR_RES_SEARCH_RESULT_FOUND_MUI          LDR_RES_SEARCH_RESULT_NOT_IN_MUI
#define LDR_RES_SEARCH_RESULT_FOUND_MAIN         LDR_RES_SEARCH_RESULT_NOT_IN_MAIN

/**
 * The LdrResGetRCConfig function locates the MUI RC configuration resource (type L"MUI", name 1, neutral language)
 * of a module and returns a pointer to it inside the mapping. The loader uses it to decide whether a resource type is
 * served by the main module or by its .mui satellite and to find the ultimate fallback language.
 *
 * \param DllHandle A handle (image, or datafile with LDR_IS_DATAFILE) of the module.
 * \param MappingSize The mapping size of DllHandle; 0 = query it via LdrpResGetMappingSize (unless LDR_RES_SEARCH_LENIENT).
 * \param Config Optional; receives a pointer to the MUI_RC_CONFIG inside the mapping (not a copy; no buffer is written).
 * \param Flags LDR_RES_SEARCH_* flags; LDR_RES_SEARCH_LENIENT skips the MUI_RC_CONFIG structure validation.
 * \param UseCache TRUE to consult and update the loader's per-module MUI cache (LdrpGetFromMUIMemCache);
 * a cached negative entry returns STATUS_RESOURCE_TYPE_NOT_FOUND without searching.
 * \return NTSTATUS Successful or errant status (STATUS_RESOURCE_TYPE_NOT_FOUND if no config;
 * STATUS_INVALID_IMAGE_FORMAT / STATUS_MUI_INVALID_RC_CONFIG for a malformed config).
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResGetRCConfig(
    _In_ PVOID DllHandle,
    _In_opt_ SIZE_T MappingSize,
    _Out_opt_ PMUI_RC_CONFIG* Config,
    _In_ ULONG Flags,
    _In_ BOOLEAN UseCache
    );

/**
 * The LdrResRelease function releases the alternate resource module or section of an associated DLL.
 *
 * \param DllHandle A handle to the DLL.
 * \param CultureNameOrId An optional culture name or ID.
 * \param Flags Flags for the operation.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResRelease(
    _In_ PVOID DllHandle,
    _In_opt_ PCWSTR CultureNameOrId, // MAKEINTRESOURCE
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags
    );

// rev
/**
 * The LdrpResGetMappingSize function retrieves the size of a module's mapping.
 *
 * \param BaseAddress The base memory address of the module.
 * \param Size Receives the calculated size of the mapping in bytes.
 * \param Flags Internal flags modifying the calculation.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrpResGetMappingSize(
    _In_ PVOID BaseAddress,
    _Inout_ PSIZE_T Size,
    _In_ LDR_RESOURCE_QUERY_FLAGS Flags,
    _In_ BOOLEAN SkipFileSizeLookup
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

// private
typedef struct _LDR_ENUM_RESOURCE_ENTRY
{
    union
    {
        ULONG_PTR NameOrId;
        PIMAGE_RESOURCE_DIRECTORY_STRING Name;
        struct
        {
            USHORT Id;
            USHORT NameIsPresent;
        };
    } Path[3];
    PVOID Data;
    ULONG Size;
    ULONG Reserved;
} LDR_ENUM_RESOURCE_ENTRY, *PLDR_ENUM_RESOURCE_ENTRY;

#define NAME_FROM_RESOURCE_ENTRY(RootDirectory, Entry) \
    ((Entry)->NameIsString ? (ULONG_PTR)((PUCHAR)(RootDirectory) + (ULONG_PTR)((Entry)->NameOffset)) : (Entry)->Id)

/**
 * The LdrNameOrIdFromResourceEntry routine retrieves the resource name pointer or numeric identifier from an image resource directory entry.
 *
 * \param ResourceDirectory A pointer to the root image resource directory.
 * \param Entry A pointer to the image resource directory entry.
 * \return A pointer to the resource name string if named; otherwise, the numeric resource identifier.
 */
FORCEINLINE
ULONG_PTR
NTAPI
LdrNameOrIdFromResourceEntry(
    _In_ PIMAGE_RESOURCE_DIRECTORY ResourceDirectory,
    _In_ PIMAGE_RESOURCE_DIRECTORY_ENTRY Entry)
{
    if (Entry->NameIsString)
        return (ULONG_PTR)((PUCHAR)(ResourceDirectory) + (ULONG_PTR)(Entry->NameOffset));
    else
        return (ULONG_PTR)(Entry->Id);
}

/**
 * The LdrEnumResources routine enumerates resources of a specified DLL module.
 *
 * \param DllHandle Handle to the loaded DLL module whose resources are to be enumerated.
 * \param ResourceId A pointer to an array of Type/Name/Language/(optional)AlternateType.
 * \param Count Specifies the number of elements in the ResourceId array.
 * \param ResourceCount On input, specifies the maximum number of resources to enumerate. On output, receives the actual number of resources enumerated.
 * \param Resources Pointer to a buffer that receives an array of LDR_ENUM_RESOURCE_ENTRY structures describing the resources.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrEnumResources(
    _In_ PVOID DllHandle,
    _In_reads_(Count) PULONG_PTR ResourceId,
    _In_ ULONG Count,
    _Inout_ ULONG *ResourceCount,
    _Out_writes_to_opt_(*ResourceCount, *ResourceCount) PLDR_ENUM_RESOURCE_ENTRY Resources
    );

/**
 * The LdrFindEntryForAddress routine retrieves the loader data table entry for a given address within a loaded module.
 *
 * \param DllHandle A pointer to an address within the loaded module (such as the base address of the DLL or any address inside the module).
 * \param Entry On success, receives a pointer to the LDR_DATA_TABLE_ENTRY structure corresponding to the module containing the specified address.
 * \return NTSTATUS Successful or errant status.
 * \remarks Finds the loaded-image entry containing an address, including an address within an exported
 * function. The returned loader entry is borrowed internal state; this query does not make the entry safe across concurrent unloads.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrFindEntryForAddress(
    _In_ PVOID DllHandle,
    _Out_ PLDR_DATA_TABLE_ENTRY *Entry
    );

// Flags for LdrLoadAlternateResourceModule/LdrLoadAlternateResourceModuleEx
#define LDR_LOAD_ALT_RESOURCE_LIC_FILTER         0x00100000u  // Internal-only; exclude LIC-restricted locale nodes from MUI language fallback (derived from MUI RC config via LdrIsResItemExist)
#define LDR_LOAD_ALT_RESOURCE_REPARSE_RETRY      0x00400000u  // Internal-only; bypass negative MUI cache entry and force fresh load; set by LdrpLoadResourceFromAlternativeModule on reparse-point detection
#define LDR_LOAD_ALT_RESOURCE_MUN_MODE           0x01000000u  // Use .mun files instead of .mui files (same value as LDR_RES_INTERNAL_ALT_RETRY)

// rev
/**
 * The LdrLoadAlternateResourceModule routine returns a handle to the language-specific dynamic-link library (DLL)
 * resource module associated with a DLL that is already loaded for the calling process.
 *
 * \param DllHandle A handle to the DLL module to search for a MUI resource. If the language-specific DLL for the MUI is available,
 * loads the specified module into the address space of the calling process and returns a handle to the module.
 * \param BaseAddress The base address of the mapped view.
 * \param Size The size of the mapped view.
 * \param Flags Reserved
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrLoadAlternateResourceModule(
    _In_ PVOID DllHandle,
    _Out_ PVOID *BaseAddress,
    _Out_opt_ SIZE_T *Size,
    _In_ ULONG Flags
    );

// rev
/**
 * The LdrLoadAlternateResourceModuleEx routine loads an alternate resource module for a specific language.
 *
 * \param DllHandle A handle to the DLL module.
 * \param LanguageId The language ID for the alternate resource module.
 * \param BaseAddress A pointer to a variable that receives the base address of the loaded module.
 * \param Size An optional pointer to a variable that receives the size of the loaded module.
 * \param Flags Flags to modify the behavior of the function.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrLoadAlternateResourceModuleEx(
    _In_ PVOID DllHandle,
    _In_ LANGID LanguageId,
    _Out_ PVOID *BaseAddress,
    _Out_opt_ SIZE_T *Size,
    _In_ ULONG Flags
    );

// rev
/**
 * The LdrUnloadAlternateResourceModule routine unloads an alternate resource module.
 *
 * \param DllHandle A handle to the DLL module.
 * \return BOOLEAN TRUE if the module was successfully unloaded, FALSE otherwise.
 */
NTSYSAPI
BOOLEAN
NTAPI
LdrUnloadAlternateResourceModule(
    _In_ PVOID DllHandle
    );

// rev
/**
 * The LdrUnloadAlternateResourceModuleEx routine unmaps the alternate resource (.mui/.mun) modules cached for a module,
 * optionally only the one for a single language (e.g. LdrResRelease when a culture is released).
 *
 * \param DllHandle A handle to the DLL module whose alternate resource modules are released.
 * \param LangId Only the low 16 bits are used: the LANGID of the alternate module to unload; 0 unloads all languages.
 * \return BOOLEAN TRUE if the cache was updated (or empty), FALSE if DllHandle is NULL or the cache could not be shrunk.
 */
NTSYSAPI
BOOLEAN
NTAPI
LdrUnloadAlternateResourceModuleEx(
    _In_ PVOID DllHandle,
    _In_ ULONG LangId
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Module information
//

typedef struct _RTL_PROCESS_MODULE_INFORMATION
{
    PVOID Section;
    PVOID MappedBase;
    PVOID ImageBase;
    ULONG ImageSize;
    ULONG Flags;
    USHORT LoadOrderIndex;
    USHORT InitOrderIndex;
    USHORT LoadCount;
    USHORT OffsetToFileName;
    UCHAR FullPathName[256];
} RTL_PROCESS_MODULE_INFORMATION, *PRTL_PROCESS_MODULE_INFORMATION;

typedef struct _RTL_PROCESS_MODULES
{
    ULONG NumberOfModules;
    _Field_size_(NumberOfModules) RTL_PROCESS_MODULE_INFORMATION Modules[1];
} RTL_PROCESS_MODULES, *PRTL_PROCESS_MODULES;

// private
typedef struct _RTL_PROCESS_MODULE_INFORMATION_EX
{
    USHORT NextOffset;
    union
    {
        RTL_PROCESS_MODULE_INFORMATION BaseInfo;
        struct
        {
            PVOID Section;
            PVOID MappedBase;
            PVOID ImageBase;
            ULONG ImageSize;
            ULONG Flags;
            USHORT LoadOrderIndex;
            USHORT InitOrderIndex;
            USHORT LoadCount;
            USHORT OffsetToFileName;
            UCHAR FullPathName[256];
        };
    };
    ULONG ImageChecksum;
    ULONG TimeDateStamp;
    PVOID DefaultBase;
} RTL_PROCESS_MODULE_INFORMATION_EX, *PRTL_PROCESS_MODULE_INFORMATION_EX;

#if (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * The LdrQueryProcessModuleInformation routine queries information about the modules loaded in the process.
 *
 * \param ModuleInformation An optional pointer to a RTL_PROCESS_MODULES structure to receive the module information.
 * \param Size An optional size of the module information buffer.
 * \param ReturnedSize An optional pointer to a variable that receives the actual size of the module information.
 * \return NTSTATUS Successful or errant status.
 * \remarks Enumerates modules of the current process into caller-owned output storage. A NULL buffer with
 * Size=0 reports the needed bytes through ReturnedSize and STATUS_INFO_LENGTH_MISMATCH.
 * Retry after allocation; module activity can change the required size.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryProcessModuleInformation(
    _Out_writes_bytes_opt_(Size) PRTL_PROCESS_MODULES ModuleInformation,
    _In_ ULONG Size,
    _Out_opt_ PULONG ReturnedSize
    );

typedef _Function_class_(LDR_LOADED_MODULE_ENUMERATION_CALLBACK_FUNCTION)
VOID NTAPI LDR_LOADED_MODULE_ENUMERATION_CALLBACK_FUNCTION(
    _In_ PCLDR_DATA_TABLE_ENTRY DataTableEntry,
    _In_opt_ PVOID Context,
    _Inout_ BOOLEAN *StopEnumeration
    );
typedef LDR_LOADED_MODULE_ENUMERATION_CALLBACK_FUNCTION* PLDR_LOADED_MODULE_ENUMERATION_CALLBACK_FUNCTION;

/**
 * The LdrEnumerateLoadedModules routine enumerates the modules loaded in the current process.
 *
 * \param Flags Reserved; must be 0 (a 32-bit value; nonzero fails with STATUS_INVALID_PARAMETER).
 * \param EnumProc A pointer to a callback function to be called for each loaded module while the loader lock
 * is held; set *StopEnumeration to stop.
 * \param Context An optional context to pass to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrEnumerateLoadedModules(
    _Reserved_ ULONG Flags,
    _In_ PLDR_LOADED_MODULE_ENUMERATION_CALLBACK_FUNCTION EnumProc,
    _In_opt_ PVOID Context
    );

/**
 * The LdrOpenImageFileOptionsKey routine opens the image file options key.
 *
 * \param SubKey A pointer to a UNICODE_STRING structure containing the subkey.
 * \param Wow64 Ignored on Windows 11 24H2 (the export aliases RtlOpenImageFileOptionsKey, which always opens the native view).
 * \param NewKeyHandle A pointer to a variable that receives the new key handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrOpenImageFileOptionsKey(
    _In_ PCUNICODE_STRING SubKey,
    _In_ BOOLEAN Wow64,
    _Out_ PHANDLE NewKeyHandle
    );

/**
 * The LdrQueryImageFileKeyOption routine queries an image file key option.
 *
 * \param KeyHandle A handle to the key.
 * \param ValueName The name of the value to query.
 * \param Type The type of the value.
 * \param Buffer A pointer to a buffer to receive the value.
 * \param BufferSize The size of the buffer.
 * \param ReturnedLength An optional pointer to a variable that receives the length of the returned value.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryImageFileKeyOption(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ ULONG Type,
    _Out_ PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_opt_ PULONG ReturnedLength
    );

/**
 * The LdrQueryImageFileExecutionOptions routine queries image file execution options.
 *
 * \param SubKey A pointer to a UNICODE_STRING structure containing the subkey.
 * \param ValueName The name of the value to query.
 * \param Type The expected registry type (REG_SZ, REG_DWORD, REG_QWORD, REG_BINARY, ...); 0 returns the raw value of any type.
 * \param Buffer A pointer to a buffer to receive the value.
 * \param BufferSize The size of the buffer.
 * \param ReturnedLength An optional pointer to a variable that receives the length of the returned value.
 * \return NTSTATUS Successful or errant status (STATUS_OBJECT_NAME_NOT_FOUND in secure/IUM processes).
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryImageFileExecutionOptions(
    _In_ PCUNICODE_STRING SubKey,
    _In_ PCWSTR ValueName,
    _In_ ULONG Type,
    _Out_ PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_opt_ PULONG ReturnedLength
    );

/**
 * The LdrQueryImageFileExecutionOptionsEx routine queries image file execution options with extended information.
 *
 * \param SubKey A pointer to a UNICODE_STRING structure containing the subkey.
 * \param ValueName The name of the value to query.
 * \param Type The type of the value.
 * \param Buffer A pointer to a buffer to receive the value.
 * \param BufferSize The size of the buffer.
 * \param ReturnedLength An optional pointer to a variable that receives the length of the returned value.
 * \param Wow64 Ignored on Windows 11 24H2: the export aliases RtlQueryImageFileExecutionOptions, which takes only the first six parameters.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryImageFileExecutionOptionsEx(
    _In_ PCUNICODE_STRING SubKey,
    _In_ PCWSTR ValueName,
    _In_ ULONG Type,
    _Out_ PVOID Buffer,
    _In_ ULONG BufferSize,
    _Out_opt_ PULONG ReturnedLength,
    _In_ BOOLEAN Wow64
    );

// private
typedef struct _DELAYLOAD_PROC_DESCRIPTOR
{
    ULONG ImportDescribedByName;
    union
    {
        PCSTR Name;
        ULONG Ordinal;
    } Description;
} DELAYLOAD_PROC_DESCRIPTOR, *PDELAYLOAD_PROC_DESCRIPTOR;

// private
typedef struct _DELAYLOAD_INFO
{
    ULONG Size;
    PCIMAGE_DELAYLOAD_DESCRIPTOR DelayloadDescriptor;
    PIMAGE_THUNK_DATA ThunkAddress;
    PCSTR TargetDllName;
    DELAYLOAD_PROC_DESCRIPTOR TargetApiDescriptor;
    PVOID TargetModuleBase;
    PVOID Unused;
    ULONG LastError;
} DELAYLOAD_INFO, *PDELAYLOAD_INFO;

// private
typedef _Function_class_(DELAYLOAD_FAILURE_DLL_CALLBACK)
PVOID NTAPI DELAYLOAD_FAILURE_DLL_CALLBACK(
    _In_ ULONG NotificationReason,
    _In_ PDELAYLOAD_INFO DelayloadInfo
    );
typedef DELAYLOAD_FAILURE_DLL_CALLBACK* PDELAYLOAD_FAILURE_DLL_CALLBACK;

// rev
typedef _Function_class_(DELAYLOAD_FAILURE_SYSTEM_ROUTINE)
PVOID NTAPI DELAYLOAD_FAILURE_SYSTEM_ROUTINE(
    _In_ PCSTR DllName,
    _In_ PCSTR ProcedureName
    );
typedef DELAYLOAD_FAILURE_SYSTEM_ROUTINE* PDELAYLOAD_FAILURE_SYSTEM_ROUTINE;

#if (PHNT_VERSION >= PHNT_WINDOWS_10)
// rev from QueryOptionalDelayLoadedAPI
/**
 * The LdrQueryOptionalDelayLoadedAPI routine determines whether the specified function in a delay-loaded DLL is available on the system.
 *
 * \param[in] ParentModuleBase A handle to the calling module. (NtCurrentImageBase)
 * \param[in] DllName The file name of the delay-loaded DLL that exports the specified function. This parameter is case-insensitive.
 * \param[in] ProcedureName The address of a delay-load failure callback function for the specified DLL and process.
 * \param[in] Flags Reserved; must be 0.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi2/nf-libloaderapi2-queryoptionaldelayloadedapi
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrQueryOptionalDelayLoadedAPI(
    _In_ PVOID ParentModuleBase,
    _In_ PCSTR DllName,
    _In_ PCSTR ProcedureName,
    _Reserved_ ULONG Flags
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10)

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// rev from ResolveDelayLoadedAPI
/**
 * The LdrResolveDelayLoadedAPI routine locates the target function of the specified import and replaces the function pointer in the import thunk with the target of the function implementation.
 *
 * \param[in] ParentModuleBase The address of the base of the module importing a delay-loaded function. (NtCurrentImageBase)
 * \param[in] DelayloadDescriptor The address of the image delay import directory for the module to be loaded.
 * \param FailureDllHook The address of a delay-load failure callback function for the specified DLL and process.
 * \param FailureSystemHook The address of a delay-load failure callback function for the specified DLL and process.
 * \param ThunkAddress The thunk data for the target function. Used to find the specific name table entry of the function.
 * \param Flags Reserved; must be 0.
 * \return The address of the import, or the failure stub for it.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/devnotes/resolvedelayloadedapi
 */
NTSYSAPI
PVOID
NTAPI
LdrResolveDelayLoadedAPI(
    _In_ PVOID ParentModuleBase,
    _In_ PCIMAGE_DELAYLOAD_DESCRIPTOR DelayloadDescriptor,
    _In_opt_ PDELAYLOAD_FAILURE_DLL_CALLBACK FailureDllHook,
    _In_opt_ PDELAYLOAD_FAILURE_SYSTEM_ROUTINE FailureSystemHook, // kernel32.DelayLoadFailureHook
    _Out_ PIMAGE_THUNK_DATA ThunkAddress,
    _Reserved_ ULONG Flags
    );

// rev from ResolveDelayLoadsFromDll
/**
 * The LdrResolveDelayLoadsFromDll routine forwards the work in resolving delay-loaded imports from the parent binary to a target binary.
 *
 * \param[in] ParentModuleBase The base address of the module that delay loads another binary.
 * \param[in] TargetDllName The name of the target DLL.
 * \param[in] Flags Reserved; must be 0.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/devnotes/resolvedelayloadsfromdll
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrResolveDelayLoadsFromDll(
    _In_ PVOID ParentModuleBase,
    _In_ PCSTR TargetDllName,
    _Reserved_ ULONG Flags
    );

// rev from SetDefaultDllDirectories
/**
 * The LdrSetDefaultDllDirectories routine specifies a default set of directories to search when the calling process loads a DLL.
 *
 * \param[in] DirectoryFlags The directories to search.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-setdefaultdlldirectories
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrSetDefaultDllDirectories(
    _In_ ULONG DirectoryFlags
    );

// rev from AddDllDirectory
/**
 * The LdrAddDllDirectory routine adds a directory to the process DLL search path.
 *
 * \param[in] NewDirectory An absolute path to the directory to add to the search path. For example, to add the directory Dir2 to the process DLL search path, specify \Dir2.
 * \param[out] Cookie An opaque pointer that can be passed to RemoveDllDirectory to remove the DLL from the process DLL search path.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-adddlldirectory
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrAddDllDirectory(
    _In_ PCUNICODE_STRING NewDirectory,
    _Out_ PDLL_DIRECTORY_COOKIE Cookie
    );

// rev from RemoveDllDirectory
/**
 * The LdrRemoveDllDirectory routine removes a directory that was added to the process DLL search path by using LdrAddDllDirectory.
 *
 * \param[in] Cookie The cookie returned by LdrAddDllDirectory when the directory was added to the search path.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-removedlldirectory
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrRemoveDllDirectory(
    _In_ DLL_DIRECTORY_COOKIE Cookie
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_8)

// rev
/**
 * The LdrShutdownProcess routine forcefully terminates the calling program if it is invoked inside a loader callout. Otherwise, it has no effect.
 */
_Analysis_noreturn_
DECLSPEC_NORETURN
NTSYSAPI
VOID
NTAPI
LdrShutdownProcess(
    VOID
    );

// rev
/**
 * The LdrShutdownThread routine forcefully terminates the calling thread if it is invoked inside a loader callout. Otherwise, it has no effect.
 */
_Analysis_noreturn_
DECLSPEC_NORETURN
NTSYSAPI
VOID
NTAPI
LdrShutdownThread(
    VOID
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8_1)
// rev
/**
 * The LdrSetImplicitPathOptions routine sets implicit path options.
 *
 * \param[in] DllHandle The DLL handle.
 * \param[in] ImplicitPathOptions The implicit path options to set.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrSetImplicitPathOptions(
    _In_ PVOID DllHandle,
    _In_ ULONG ImplicitPathOptions
    );
#endif

#if (PHNT_VERSION >= PHNT_WINDOWS_10_RS3)
// private
/**
 * The LdrControlFlowGuardEnforced routine checks if Control Flow Guard is enforced.
 *
 * \return TRUE if Control Flow Guard is enforced, FALSE otherwise.
 */
NTSYSAPI
ULONG
NTAPI
LdrControlFlowGuardEnforced(
    VOID
    );
#endif

#if (PHNT_VERSION >= PHNT_WINDOWS_10_19H1)
// rev
/**
 * The LdrIsModuleSxsRedirected routine determines whether the specified module is SxS-redirected.
 *
 * \param[in] DllHandle A handle to the DLL
 */
NTSYSAPI
BOOLEAN
NTAPI
LdrIsModuleSxsRedirected(
    _In_ PVOID DllHandle
    );
#endif

#if (PHNT_VERSION >= PHNT_WINDOWS_10)
// rev
/**
 * The LdrUpdatePackageSearchPath routine updates the package search path used by the loader.
 *
 * \param[in] SearchPath The new search path.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrUpdatePackageSearchPath(
    _In_ PCWSTR SearchPath
    );
#endif

// rev
#define ENCLAVE_STATE_CREATED         0x00000000ul // LdrpCreateSoftwareEnclave initial state
#define ENCLAVE_STATE_INITIALIZED     0x00000001ul // ZwInitializeEnclave successful (LdrInitializeEnclave)
#define ENCLAVE_STATE_INITIALIZED_VBS 0x00000002ul // only for ENCLAVE_TYPE_VBS (LdrInitializeEnclave)

// rev
typedef struct _LDR_SOFTWARE_ENCLAVE
{
    LIST_ENTRY Links; // ntdll!LdrpEnclaveList
    RTL_CRITICAL_SECTION CriticalSection;
    ULONG EnclaveType; // ENCLAVE_TYPE_*
    LONG ReferenceCount;
    ULONG EnclaveState; // ENCLAVE_STATE_*
    PVOID BaseAddress;
    SIZE_T Size;
    PVOID PreviousBaseAddress;
    LIST_ENTRY Modules; // LDR_DATA_TABLE_ENTRY.InLoadOrderLinks
    PLDR_DATA_TABLE_ENTRY PrimaryModule;
    PLDR_DATA_TABLE_ENTRY BCryptModule;
    PLDR_DATA_TABLE_ENTRY BCryptPrimitivesModule;
} LDR_SOFTWARE_ENCLAVE, *PLDR_SOFTWARE_ENCLAVE;

#if (PHNT_VERSION >= PHNT_WINDOWS_10)

// rev from CreateEnclave
/**
 * The LdrCreateEnclave routine creates a new uninitialized enclave. An enclave is an isolated region of code and data within the address space for an application. Only code that runs within the enclave can access data within the same enclave.
 *
 * \param ProcessHandle A handle to the process for which you want to create an enclave.
 * \param BaseAddress The preferred base address of the enclave. Specify NULL to have the operating system assign the base address.
 * \param Reserved Reserved.
 * \param Size The size of the enclave that you want to create, including the size of the code that you will load into the enclave, in bytes.
 * \param InitialCommitment The amount of memory to commit for the enclave, in bytes. This parameter is not used for virtualization-based security (VBS) enclaves.
 * \param EnclaveType The architecture type of the enclave that you want to create. To verify that an enclave type is supported, call IsEnclaveTypeSupported.
 * \param EnclaveInformation A pointer to the architecture-specific information to use to create the enclave.
 * \param EnclaveInformationLength The length of the structure that the EnclaveInformation parameter points to, in bytes.
 * For the ENCLAVE_TYPE_SGX and ENCLAVE_TYPE_SGX2 enclave types, this value must be 4096. For the ENCLAVE_TYPE_VBS enclave type, this value must be sizeof(ENCLAVE_CREATE_INFO_VBS), which is 36 bytes.
 * \param EnclaveError An optional pointer to a variable that receives an enclave error code that is architecture-specific.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-createenclave
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrCreateEnclave(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID* BaseAddress,
    _In_ ULONG Reserved,
    _In_ SIZE_T Size,
    _In_ SIZE_T InitialCommitment,
    _In_ ULONG EnclaveType,
    _In_reads_bytes_(EnclaveInformationLength) PVOID EnclaveInformation,
    _In_ ULONG EnclaveInformationLength,
    _Out_ PULONG EnclaveError
    );

// rev from InitializeEnclave
/**
 * The LdrInitializeEnclave routine initializes an enclave that you created and loaded with data.
 *
 * \param[in] ProcessHandle A handle to the process for which the enclave was created.
 * \param[in] BaseAddress Any address within the enclave.
 * \param[in] EnclaveInformation A pointer to the architecture-specific information to use to initialize the enclave.
 * \param[in] EnclaveInformationLength The length of the structure that the EnclaveInformation parameter points to, in bytes.
 * For the ENCLAVE_TYPE_SGX and ENCLAVE_TYPE_SGX2 enclave types, this value must be 4096. For the ENCLAVE_TYPE_VBS enclave type, this value must be sizeof(ENCLAVE_CREATE_INFO_VBS), which is 36 bytes.
 * \param EnclaveError An optional pointer to a variable that receives an enclave error code that is architecture-specific.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-initializeenclave
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrInitializeEnclave(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_reads_bytes_(EnclaveInformationLength) PVOID EnclaveInformation,
    _In_ ULONG EnclaveInformationLength,
    _Out_ PULONG EnclaveError
    );

// rev from DeleteEnclave
/**
 * The LdrDeleteEnclave routine deletes the specified enclave.
 *
 * \param[in] BaseAddress The base address of the enclave that you want to delete.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-deleteenclave
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrDeleteEnclave(
    _In_ PVOID BaseAddress
    );

// rev from CallEnclave
/**
 * The LdrCallEnclave routine calls a function within an enclave. LdrCallEnclave can also be called within an enclave to call a function outside of the enclave.
 *
 * \param Routine The address of the function that you want to call.
 * \param Flags The flags to modify the call function.
 * \param RoutineParamReturn The parameter than you want to pass to the function.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-callenclave
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrCallEnclave(
    _In_ PENCLAVE_ROUTINE Routine,
    _In_ ULONG Flags, // ENCLAVE_CALL_FLAG_*
    _Inout_ PVOID* RoutineParamReturn
    );

// rev from LoadEnclaveImage
/**
 * The LdrLoadEnclaveModule routine loads an image and all of its imports into an enclave.
 *
 * \param BaseAddress The base address of the enclave in which the module will be loaded.
 * This address must correspond to an enclave previously created by using LdrCreateEnclave.
 * \param DllPath A NULL-terminated string that contains the path of the image to load.
 * \param DllName A NULL-terminated string that contains the name of the image to load.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/enclaveapi/nf-enclaveapi-loadenclaveimagew
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrLoadEnclaveModule(
    _In_ PVOID BaseAddress,
    _In_opt_ PCWSTR DllPath,
    _In_ PCUNICODE_STRING DllName
    );

#endif // (PHNT_VERSION >= PHNT_WINDOWS_10)

/**
 * The LdrFastFailInLoaderCallout routine forcefully terminates the calling program if it is invoked inside a loader callout. Otherwise, it has no effect.
 *
 * \remarks This routine does not catch all potential deadlock cases; it is possible for a thread inside a loader callout
 * to acquire a lock while some thread outside a loader callout holds the same lock and makes a call into the loader.
 * In other words, there can be a lock order inversion between the loader lock and a client lock.
 * https://learn.microsoft.com/en-us/windows/win32/devnotes/ldrfastfailinloadercallout
 */
NTSYSAPI
VOID
NTAPI
LdrFastFailInLoaderCallout(
    VOID
    );

/**
 * The LdrFlushAlternateResourceModules routine flushes the internal list of loaded alternate resource modules (MUI).
 */
NTSYSAPI
BOOLEAN
NTAPI
LdrFlushAlternateResourceModules(
    VOID
    );

// rev
/**
 * The LDR_DLL_REDIRECTION_CALLBACK routine is a callback used by the loader to allow a process to redirect DLL loading requests.
 * It is not an ntdll export (no LdrDllRedirectionCallback export exists on Windows 11 24H2), so it is declared as a callback type.
 * The registration export, LdrSetAppCompatDllRedirectionCallback, is a `return 0` stub on Windows 11 24H2; the parameter list
 * below does not establish a callable registration contract.
 *
 * \param Flags Bitwise flags indicating the context of the redirection request.
 * \param DllName The name of the DLL being requested.
 * \param DllPath The search path being used, if applicable.
 * \param DllCharacteristics A pointer to the DLL characteristics.
 * \param CallbackData User-defined context passed when the callback was registered.
 * \param EffectiveDllPath Receives a pointer to the redirected DLL path.
 * \return NTSTATUS Successful or errant status.
 */
typedef _Function_class_(LDR_DLL_REDIRECTION_CALLBACK)
NTSTATUS NTAPI LDR_DLL_REDIRECTION_CALLBACK(
    _In_ ULONG Flags,
    _In_ PCWSTR DllName,
    _In_opt_ PCWSTR DllPath,
    _Inout_opt_ PULONG DllCharacteristics,
    _In_ PVOID CallbackData,
    _Out_ PCWSTR *EffectiveDllPath
    );
typedef LDR_DLL_REDIRECTION_CALLBACK* PLDR_DLL_REDIRECTION_CALLBACK;

// rev
/**
 * The LdrSetDllManifestProber routine registers custom callbacks for probing and building activation contexts (manifests) when a DLL is loaded.
 *
 * \param ManifestProberRoutine A pointer to the manifest prober routine.
 * \param CreateActCtxLanguageW An optional pointer to the CreateActCtxLanguageW routine.
 * \param ReleaseActCtxW An optional pointer to the ReleaseActCtxW routine.
 */
NTSYSAPI
VOID
NTAPI
LdrSetDllManifestProber(
    _In_ PVOID ManifestProberRoutine,
    _In_opt_ PVOID CreateActCtxLanguageW,
    _In_opt_ PVOID ReleaseActCtxW
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10)
NTSYSAPI BOOLEAN LdrpChildNtdll; // DATA export
#endif

// rev
/**
 * The LdrAppxHandleIntegrityFailure routine handles an AppX integrity failure.
 *
 * \param Status The integrity failure status.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
LdrAppxHandleIntegrityFailure(
    _In_ NTSTATUS Status
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

// Note: Keep the static asserts below at the end of the file to ensure the structure is correct.

#if defined(_WIN64)
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks) == 0x10, "LDR_DATA_TABLE_ENTRY.InMemoryOrderLinks offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks) == 0x20, "LDR_DATA_TABLE_ENTRY.InInitializationOrderLinks offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DllBase) == 0x30, "LDR_DATA_TABLE_ENTRY.DllBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, EntryPoint) == 0x38, "LDR_DATA_TABLE_ENTRY.EntryPoint offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, SizeOfImage) == 0x40, "LDR_DATA_TABLE_ENTRY.SizeOfImage offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, ObsoleteLoadCount) == 0x6c, "LDR_DATA_TABLE_ENTRY.ObsoleteLoadCount offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, TimeDateStamp) == 0x80, "LDR_DATA_TABLE_ENTRY.TimeDateStamp offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DdagNode) == 0x98, "LDR_DATA_TABLE_ENTRY.DdagNode offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, ParentDllBase) == 0xb8, "LDR_DATA_TABLE_ENTRY.ParentDllBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, OriginalBase) == 0xf8, "LDR_DATA_TABLE_ENTRY.OriginalBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, BaseNameHashValue) == 0x108, "LDR_DATA_TABLE_ENTRY.BaseNameHashValue offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, LoadReason) == 0x10c, "LDR_DATA_TABLE_ENTRY.LoadReason offset incorrect");
static_assert(sizeof(LDR_DATA_TABLE_ENTRY) == 0x138, "LDR_DATA_TABLE_ENTRY incorrect size");
#else
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InMemoryOrderLinks) == 0x8, "LDR_DATA_TABLE_ENTRY.InMemoryOrderLinks offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, InInitializationOrderLinks) == 0x10, "LDR_DATA_TABLE_ENTRY.InInitializationOrderLinks offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DllBase) == 0x18, "LDR_DATA_TABLE_ENTRY.DllBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, EntryPoint) == 0x1c, "LDR_DATA_TABLE_ENTRY.EntryPoint offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, SizeOfImage) == 0x20, "LDR_DATA_TABLE_ENTRY.SizeOfImage offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, ObsoleteLoadCount) == 0x38, "LDR_DATA_TABLE_ENTRY.ObsoleteLoadCount offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, TimeDateStamp) == 0x44, "LDR_DATA_TABLE_ENTRY.TimeDateStamp offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, DdagNode) == 0x50, "LDR_DATA_TABLE_ENTRY.DdagNode offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, ParentDllBase) == 0x60, "LDR_DATA_TABLE_ENTRY.ParentDllBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, OriginalBase) == 0x80, "LDR_DATA_TABLE_ENTRY.OriginalBase offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, BaseNameHashValue) == 0x90, "LDR_DATA_TABLE_ENTRY.BaseNameHashValue offset incorrect");
static_assert(UFIELD_OFFSET(LDR_DATA_TABLE_ENTRY, LoadReason) == 0x94, "LDR_DATA_TABLE_ENTRY.LoadReason offset incorrect");
static_assert(sizeof(LDR_DATA_TABLE_ENTRY) == 0xB8, "LDR_DATA_TABLE_ENTRY incorrect size");
#endif

#endif // _NTLDR_H
