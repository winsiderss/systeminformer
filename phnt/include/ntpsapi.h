/*
 * Process support functions
 *
 * This file is part of System Informer.
 */

#ifndef _NTPSAPI_H
#define _NTPSAPI_H

//
// Process Object Specific Access Rights
//

#ifndef PROCESS_TERMINATE
#define PROCESS_TERMINATE 0x0001
#endif
#ifndef PROCESS_CREATE_THREAD
#define PROCESS_CREATE_THREAD 0x0002
#endif
#ifndef PROCESS_SET_SESSIONID
#define PROCESS_SET_SESSIONID 0x0004
#endif
#ifndef PROCESS_VM_OPERATION
#define PROCESS_VM_OPERATION 0x0008
#endif
#ifndef PROCESS_VM_READ
#define PROCESS_VM_READ 0x0010
#endif
#ifndef PROCESS_VM_WRITE
#define PROCESS_VM_WRITE 0x0020
#endif
#ifndef PROCESS_DUP_HANDLE
#define PROCESS_DUP_HANDLE 0x0040
#endif
#ifndef PROCESS_CREATE_PROCESS
#define PROCESS_CREATE_PROCESS 0x0080
#endif
#ifndef PROCESS_SET_QUOTA
#define PROCESS_SET_QUOTA 0x0100
#endif
#ifndef PROCESS_SET_INFORMATION
#define PROCESS_SET_INFORMATION 0x0200
#endif
#ifndef PROCESS_QUERY_INFORMATION
#define PROCESS_QUERY_INFORMATION 0x0400
#endif
#ifndef PROCESS_SET_PORT
#define PROCESS_SET_PORT 0x0800
#endif
#ifndef PROCESS_SUSPEND_RESUME
#define PROCESS_SUSPEND_RESUME 0x0800
#endif
#ifndef PROCESS_QUERY_LIMITED_INFORMATION
#define PROCESS_QUERY_LIMITED_INFORMATION 0x1000
#endif
#ifndef PROCESS_SET_LIMITED_INFORMATION
#define PROCESS_SET_LIMITED_INFORMATION 0x2000
#endif
#ifndef PROCESS_ALL_ACCESS
#if (PHNT_VERSION >= PHNT_WINDOWS_VISTA)
#define PROCESS_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | SPECIFIC_RIGHTS_ALL)
#else
#define PROCESS_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | 0xFFF)
#endif
#endif

//
// Thread Object Specific Access Rights
//

#ifndef THREAD_TERMINATE
#define THREAD_TERMINATE 0x0001
#endif
#ifndef THREAD_SUSPEND_RESUME
#define THREAD_SUSPEND_RESUME 0x0002
#endif
#ifndef THREAD_ALERT
#define THREAD_ALERT 0x0004
#endif
#ifndef THREAD_GET_CONTEXT
#define THREAD_GET_CONTEXT 0x0008
#endif
#ifndef THREAD_SET_CONTEXT
#define THREAD_SET_CONTEXT 0x0010
#endif
#ifndef THREAD_SET_INFORMATION
#define THREAD_SET_INFORMATION 0x0020
#endif
#ifndef THREAD_QUERY_INFORMATION
#define THREAD_QUERY_INFORMATION 0x0040
#endif
#ifndef THREAD_SET_THREAD_TOKEN
#define THREAD_SET_THREAD_TOKEN 0x0080
#endif
#ifndef THREAD_IMPERSONATE
#define THREAD_IMPERSONATE 0x0100
#endif
#ifndef THREAD_DIRECT_IMPERSONATION
#define THREAD_DIRECT_IMPERSONATION 0x0200
#endif
#ifndef THREAD_SET_LIMITED_INFORMATION
#define THREAD_SET_LIMITED_INFORMATION 0x0400
#endif
#ifndef THREAD_QUERY_LIMITED_INFORMATION
#define THREAD_QUERY_LIMITED_INFORMATION 0x0800
#endif
#ifndef THREAD_RESUME
#define THREAD_RESUME 0x1000
#endif
#ifndef THREAD_ALL_ACCESS
#if (PHNT_VERSION >= PHNT_WINDOWS_VISTA)
#define THREAD_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | SPECIFIC_RIGHTS_ALL)
#else
#define THREAD_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | 0x3FF)
#endif
#endif

//
// Job Object Specific Access Rights
//

#ifndef JOB_OBJECT_ASSIGN_PROCESS
#define JOB_OBJECT_ASSIGN_PROCESS 0x0001
#endif
#ifndef JOB_OBJECT_SET_ATTRIBUTES
#define JOB_OBJECT_SET_ATTRIBUTES 0x0002
#endif
#ifndef JOB_OBJECT_QUERY
#define JOB_OBJECT_QUERY 0x0004
#endif
#ifndef JOB_OBJECT_TERMINATE
#define JOB_OBJECT_TERMINATE 0x0008
#endif
#ifndef JOB_OBJECT_SET_SECURITY_ATTRIBUTES
#define JOB_OBJECT_SET_SECURITY_ATTRIBUTES 0x0010
#endif
#ifndef JOB_OBJECT_ALL_ACCESS
#if (PHNT_VERSION >= PHNT_WINDOWS_VISTA)
#define JOB_OBJECT_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | 0x3F)
#else
#define JOB_OBJECT_ALL_ACCESS (STANDARD_RIGHTS_REQUIRED | SYNCHRONIZE | 0x1f) // pre-Vista full access
#endif
#endif

#if defined(NTDDI_WIN11_GE) && !defined(_M_CEE_PURE) && (defined(_M_IX86) || defined(_M_AMD64) || defined(_M_ARM64) || defined(_M_ARM64EC))
#define PHNT_TEB_INTRINSICS

/**
 * Returns the calling process's PEB from the calling thread's TEB.
 */
#define NtCurrentPeb() ((PPEB)NtReadCurrentTebPVOID(UFIELD_OFFSET(TEB, ProcessEnvironmentBlock)))

/**
 * Returns the process identifier stored in the calling thread's TEB.
 */
#define NtCurrentProcessId() ((HANDLE)NtReadCurrentTebPVOID(UFIELD_OFFSET(TEB, ClientId.UniqueProcess)))

/**
 * Returns the thread identifier stored in the calling thread's TEB.
 */
#define NtCurrentThreadId() ((HANDLE)NtReadCurrentTebPVOID(UFIELD_OFFSET(TEB, ClientId.UniqueThread)))

#else

/**
 * Returns the calling process's PEB from the calling thread's TEB.
 */
#define NtCurrentPeb() (NtCurrentTeb()->ProcessEnvironmentBlock)

/**
 * Returns the process identifier stored in the calling thread's TEB.
 */
#define NtCurrentProcessId() (NtCurrentTeb()->ClientId.UniqueProcess)

/**
 * Returns the thread identifier stored in the calling thread's TEB.
 */
#define NtCurrentThreadId() (NtCurrentTeb()->ClientId.UniqueThread)

#endif

#if (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * Returns a pseudo-handle to the calling process.
 */
#define NtCurrentProcess() ((HANDLE)(LONG_PTR)-1)
#define ZwCurrentProcess() NtCurrentProcess()

/**
 * Returns a pseudo-handle to the calling thread.
 */
#define NtCurrentThread() ((HANDLE)(LONG_PTR)-2)
#define ZwCurrentThread() NtCurrentThread()

/**
 * Returns a pseudo-handle to the current session.
 */
#define NtCurrentSession() ((HANDLE)(LONG_PTR)-3)
#define ZwCurrentSession() NtCurrentSession()

/**
 * Returns a pseudo-handle to the calling process's primary token.
 */
#define NtCurrentProcessToken() ((HANDLE)(LONG_PTR)-4)

/**
 * Returns a pseudo-handle to the calling thread's impersonation token, if present.
 */
#define NtCurrentThreadToken() ((HANDLE)(LONG_PTR)-5)

/**
 * Returns a pseudo-handle to the calling thread's effective token.
 *
 * \remarks Uses the thread's impersonation token, or the process's primary token if the thread is not impersonating.
 */
#define NtCurrentThreadEffectiveToken() ((HANDLE)(LONG_PTR)-6)

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * Returns a pseudo-handle to the current silo for APIs that accept a silo handle.
 */
#define NtCurrentSilo() ((HANDLE)(LONG_PTR)-1)

/**
 * Returns the base address of the containing image (the executable or DLL, as applicable).
 */
#define NtCurrentImageBase() ((PVOID)((PIMAGE_DOS_HEADER)&__ImageBase))

/**
 * Returns the active console session identifier.
 *
 * \remarks This can differ from the calling process's session identifier.
 * Uses RtlGetActiveConsoleId to access USER_SHARED_DATA->ActiveConsoleId.
 */
#define NtCurrentSessionId() (RtlGetActiveConsoleId())

//
// Process information structures
//

/**
 * The INITIAL_TEB structure contains information about the initial stack for a thread.
 * This structure is used when creating a new thread to specify the stack boundaries and allocation base.
 * It also contains information about the previous stack if the thread is being recreated.
 */
typedef struct _INITIAL_TEB
{
    struct
    {
        PVOID OldStackBase;     // Pointer to the base address of the previous stack.
        PVOID OldStackLimit;    // Pointer to the limit address of the previous stack.
    } OldInitialTeb;
    PVOID StackBase;            // Pointer to the base address of the new stack.
    PVOID StackLimit;           // Pointer to the limit address of the new stack.
    PVOID StackAllocationBase;  // Pointer to the base address where the stack was allocated.
} INITIAL_TEB, *PINITIAL_TEB;

#if (PHNT_MODE != PHNT_MODE_KERNEL)

//
// NtQueryInformationProcess/NtSetInformationProcess types
//

typedef enum _PROCESSINFOCLASS
{
    ProcessBasicInformation,                        // q: PROCESS_BASIC_INFORMATION, PROCESS_EXTENDED_BASIC_INFORMATION
    ProcessQuotaLimits,                             // qs: QUOTA_LIMITS, QUOTA_LIMITS_EX
    ProcessIoCounters,                              // q: IO_COUNTERS
    ProcessVmCounters,                              // q: VM_COUNTERS, VM_COUNTERS_EX, VM_COUNTERS_EX2
    ProcessTimes,                                   // q: KERNEL_USER_TIMES // since VISTA
    ProcessBasePriority,                            // s: KPRIORITY (raising priority requires SeIncreaseBasePriorityPrivilege)
    ProcessRaisePriority,                           // s: PROCESS_RAISE_PRIORITY
    ProcessDebugPort,                               // q: HANDLE
    ProcessExceptionPort,                           // s: HANDLE or PROCESS_EXCEPTION_PORT (requires SeTcbPrivilege)
    ProcessAccessToken,                             // s: PROCESS_ACCESS_TOKEN
    ProcessLdtInformation,                          // qs: PROCESS_LDT_INFORMATION // 10
    ProcessLdtSize,                                 // s: PROCESS_LDT_SIZE
    ProcessDefaultHardErrorMode,                    // qs: PROCESS_DEFAULT_HARD_ERROR_MODE
    ProcessIoPortHandlers,                          // s: PROCESS_IO_PORT_HANDLER_INFORMATION // (kernel-mode only)
    ProcessPooledUsageAndLimits,                    // q: POOLED_USAGE_AND_LIMITS
    ProcessWorkingSetWatch,                         // q: PROCESS_WS_WATCH_INFORMATION[]; s: void
    ProcessUserModeIOPL,                            // s: PROCESS_USER_MODE_IOPL (requires SeTcbPrivilege)
    ProcessEnableAlignmentFaultFixup,               // s: BOOLEAN
    ProcessPriorityClass,                           // qs: PROCESS_PRIORITY_CLASS
    ProcessWx86Information,                         // qs: ULONG (requires SeTcbPrivilege) (VdmAllowed)
    ProcessHandleCount,                             // q: ULONG, PROCESS_HANDLE_INFORMATION // 20
    ProcessAffinityMask,                            // qs: KAFFINITY, GROUP_AFFINITY
    ProcessPriorityBoost,                           // qs: PROCESS_PRIORITY_BOOST
    ProcessDeviceMap,                               // q: PROCESS_DEVICEMAP_INFORMATION.Query, PROCESS_DEVICEMAP_INFORMATION_EX; s: PROCESS_DEVICEMAP_INFORMATION.Set
    ProcessSessionInformation,                      // qs: PROCESS_SESSION_INFORMATION (s: requires SeTcbPrivilege)
    ProcessForegroundInformation,                   // s: PROCESS_FOREGROUND_BACKGROUND
    ProcessWow64Information,                        // q: ULONG_PTR
    ProcessImageFileName,                           // q: UNICODE_STRING
    ProcessLUIDDeviceMapsEnabled,                   // q: PROCESS_LUID_DEVICE_MAPS_ENABLED
    ProcessBreakOnTermination,                      // qs: ULONG (s: requires SeDebugPrivilege)
    ProcessDebugObjectHandle,                       // q: HANDLE // 30
    ProcessDebugFlags,                              // qs: PROCESS_DEBUG_FLAGS
    ProcessHandleTracing,                           // q: PROCESS_HANDLE_TRACING_QUERY; s: PROCESS_HANDLE_TRACING_ENABLE[_EX] or void to disable
    ProcessIoPriority,                              // qs: IO_PRIORITY_HINT; s: PROCESS_IO_PRIORITY_INFORMATION (IoPriorityHigh requires SeIncreaseBasePriorityPrivilege)
    ProcessExecuteFlags,                            // qs: PROCESS_EXECUTE_FLAGS (s: NtCurrentProcess only)
    ProcessTlsInformation,                          // s: PROCESS_TLS_INFORMATION (NtCurrentProcess, user-mode only) // ProcessResourceManagement
    ProcessCookie,                                  // q: ULONG
    ProcessImageInformation,                        // q: SECTION_IMAGE_INFORMATION
    ProcessCycleTime,                               // q: PROCESS_CYCLE_TIME_INFORMATION // since VISTA
    ProcessPagePriority,                            // qs: PAGE_PRIORITY_INFORMATION
    ProcessInstrumentationCallback,                 // s: PVOID or PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION // 40
    ProcessThreadStackAllocation,                   // s: PROCESS_STACK_ALLOCATION_INFORMATION, PROCESS_STACK_ALLOCATION_INFORMATION_EX (NtCurrentProcess only)
    ProcessWorkingSetWatchEx,                       // q: PROCESS_WS_WATCH_INFORMATION_EX[]; s: void
    ProcessImageFileNameWin32,                      // q: UNICODE_STRING
    ProcessImageFileMapping,                        // q: HANDLE (input)
    ProcessAffinityUpdateMode,                      // qs: PROCESS_AFFINITY_UPDATE_MODE (s: NtCurrentProcess only)
    ProcessMemoryAllocationMode,                    // qs: PROCESS_MEMORY_ALLOCATION_MODE
    ProcessGroupInformation,                        // q: USHORT[] (group numbers; ReturnLength required)
    ProcessTokenVirtualizationEnabled,              // s: ULONG
    ProcessConsoleHostProcess,                      // qs: PROCESS_CONSOLE_HOST_PROCESS_INFORMATION (s: NtCurrentProcess only)
    ProcessWindowInformation,                       // q: PROCESS_WINDOW_INFORMATION // 50
    ProcessHandleInformation,                       // q: PROCESS_HANDLE_SNAPSHOT_INFORMATION // since WIN8
    ProcessMitigationPolicy,                        // qs: PROCESS_MITIGATION_POLICY_INFORMATION
    ProcessDynamicFunctionTableInformation,         // s: PROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION (NtCurrentProcess only)
    ProcessHandleCheckingMode,                      // qs: PROCESS_HANDLE_CHECKING_MODE; s: 0 disables, 1 enables, other values invalid
    ProcessKeepAliveCount,                          // q: PROCESS_KEEPALIVE_COUNT_INFORMATION
    ProcessRevokeFileHandles,                       // s: PROCESS_REVOKE_FILE_HANDLES_INFORMATION
    ProcessWorkingSetControl,                       // s: PROCESS_WORKING_SET_CONTROL
    ProcessHandleTable,                             // q: ULONG[] // since WINBLUE
    ProcessCheckStackExtentsMode,                   // qs: ULONG (s: remote process only, requires SeDebugPrivilege) // KPROCESS->CheckStackExtents (CFG)
    ProcessCommandLineInformation,                  // q: UNICODE_STRING // 60
    ProcessProtectionInformation,                   // q: PS_PROTECTION
    ProcessMemoryExhaustion,                        // s: PROCESS_MEMORY_EXHAUSTION_INFO // since THRESHOLD
    ProcessFaultInformation,                        // s: PROCESS_FAULT_INFORMATION
    ProcessTelemetryIdInformation,                  // q: PROCESS_TELEMETRY_ID_INFORMATION
    ProcessCommitReleaseInformation,                // qs: PROCESS_COMMIT_RELEASE_INFORMATION
    ProcessDefaultCpuSetsInformation,               // qs: ULONG64[] (CPU-set masks; length 0..256 bytes, multiple of 8) // ProcessReserved1Information
    ProcessAllowedCpuSetsInformation,               // qs: ULONG64[] (CPU-set masks; length 0..256 bytes, multiple of 8; s: CPU-set resource-manager access check) // ProcessReserved2Information
    ProcessSubsystemProcess,                        // s: void // EPROCESS->SubsystemProcess
    ProcessJobMemoryInformation,                    // q: PROCESS_JOB_MEMORY_INFO
    ProcessInPrivate,                               // q: BOOLEAN; s: void // ETW // since THRESHOLD2 // 70
    ProcessRaiseUMExceptionOnInvalidHandleClose,    // qs: PROCESS_RAISE_UM_EXCEPTION_ON_INVALID_HANDLE_CLOSE; s: 0 disables, 1 enables, other values leave unchanged
    ProcessIumChallengeResponse,                    // qs: PROCESS_IUM_CHALLENGE_RESPONSE
    ProcessChildProcessInformation,                 // q: PROCESS_CHILD_PROCESS_INFORMATION
    ProcessHighGraphicsPriorityInformation,         // qs: BOOLEAN (s: requires SeTcbPrivilege)
    ProcessSubsystemInformation,                    // q: SUBSYSTEM_INFORMATION_TYPE // since REDSTONE2
    ProcessEnergyValues,                            // q: PROCESS_ENERGY_VALUES, PROCESS_EXTENDED_ENERGY_VALUES, PROCESS_EXTENDED_ENERGY_VALUES_V1
    ProcessPowerThrottlingState,                    // qs: POWER_THROTTLING_PROCESS_STATE
    ProcessActivityThrottlePolicy,                  // qs: Obsolete // PROCESS_ACTIVITY_THROTTLE_POLICY // ProcessReserved3Information
    ProcessWin32kSyscallFilterInformation,          // q: WIN32K_SYSCALL_FILTER
    ProcessDisableSystemAllowedCpuSets,             // s: BOOLEAN (CPU-set resource-manager access check) // 80
    ProcessWakeInformation,                         // q: PROCESS_WAKE_INFORMATION // (kernel-mode only)
    ProcessEnergyTrackingState,                     // qs: PROCESS_ENERGY_TRACKING_STATE
    ProcessManageWritesToExecutableMemory,          // s: MANAGE_WRITES_TO_EXECUTABLE_MEMORY // since REDSTONE3
    ProcessCaptureTrustletLiveDump,                 // q: ULONG
    ProcessTelemetryCoverage,                       // q: TELEMETRY_COVERAGE_HEADER; s: TELEMETRY_COVERAGE_POINT
    ProcessEnclaveInformation,                      // qs: Obsolete
    ProcessEnableReadWriteVmLogging,                // qs: PROCESS_READWRITEVM_LOGGING_INFORMATION (s: requires SeDebugPrivilege or SeTcbPrivilege, and security-logger access)
    ProcessUptimeInformation,                       // q: PROCESS_UPTIME_INFORMATION
    ProcessImageSection,                            // q: HANDLE (NtCurrentProcess, not attached to another process)
    ProcessDebugAuthInformation,                    // s: PROCESS_DEBUG_AUTH_INFORMATION // CiTool.exe -- device-id // PplDebugAuthorization // since RS4 // 90
    ProcessSystemResourceManagement,                // s: PROCESS_SYSTEM_RESOURCE_MANAGEMENT (requires SeTcbPrivilege)
    ProcessSequenceNumber,                          // q: ULONGLONG
    ProcessLoaderDetour,                            // qs: Obsolete // since RS5
    ProcessSecurityDomainInformation,               // q: PROCESS_SECURITY_DOMAIN_INFORMATION
    ProcessCombineSecurityDomainsInformation,       // s: PROCESS_COMBINE_SECURITY_DOMAINS_INFORMATION
    ProcessEnableLogging,                           // qs: PROCESS_LOGGING_INFORMATION (s: requires SeDebugPrivilege or SeTcbPrivilege, and security-logger access)
    ProcessLeapSecondInformation,                   // qs: PROCESS_LEAP_SECOND_INFORMATION (NtCurrentProcess only)
    ProcessFiberShadowStackAllocation,              // s: PROCESS_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION (NtCurrentProcess, user-mode only) // since 19H1
    ProcessFreeFiberShadowStackAllocation,          // s: PROCESS_FREE_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION (NtCurrentProcess, user-mode only)
    ProcessAltSystemCallInformation,                // s: PROCESS_SYSCALL_PROVIDER_INFORMATION // since 20H1 // 100
    ProcessDynamicEHContinuationTargets,            // s: PROCESS_DYNAMIC_EH_CONTINUATION_TARGETS_INFORMATION
    ProcessDynamicEnforcedCetCompatibleRanges,      // s: PROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGES_INFORMATION // since 20H2
    ProcessCreateStateChange,                       // qs: Obsolete // since WIN11
    ProcessApplyStateChange,                        // qs: Obsolete
    ProcessEnableOptionalXStateFeatures,            // s: ULONG64 (current process, user-mode only) // EnableProcessOptionalXStateFeatures
    ProcessAltPrefetchParam,                        // qs: OVERRIDE_PREFETCH_PARAMETER // App Launch Prefetch (ALPF) // since 22H1
    ProcessAssignCpuPartitions,                     // s: PROCESS_ASSIGN_CPU_PARTITIONS_INFORMATION
    ProcessPriorityClassEx,                         // s: PROCESS_PRIORITY_CLASS_EX
    ProcessMembershipInformation,                   // q: PROCESS_MEMBERSHIP_INFORMATION
    ProcessEffectiveIoPriority,                     // q: IO_PRIORITY_HINT // 110
    ProcessEffectivePagePriority,                   // q: ULONG
    ProcessSchedulerSharedData,                     // s: PROCESS_SCHEDULER_SHARED_DATA_SLOT_INFORMATION (output) // since 24H2
    ProcessSlistRollbackInformation,                // s: void (length 0, NtCurrentProcess only)
    ProcessNetworkIoCounters,                       // q: PROCESS_NETWORK_COUNTERS
    ProcessFindFirstThreadByTebValue,               // q: PROCESS_TEB_VALUE_INFORMATION // NtCurrentProcess
    ProcessEnclaveAddressSpaceRestriction,          // qs: Obsolete // since 25H2
    ProcessAvailableCpus,                           // q: PROCESS_AVAILABLE_CPUS_INFORMATION // implemented since 27H2
    ProcessDebugRemoteBreakinAddress,               // q: PROCESS_DEBUG_REMOTE_BREAKIN_ADDRESS_INFORMATION // since 27H2
    MaxProcessInfoClass
} PROCESSINFOCLASS;

//
// NtQueryInformationThread/NtSetInformationThread types
//

typedef enum _THREADINFOCLASS
{
    ThreadBasicInformation,                         // q: THREAD_BASIC_INFORMATION
    ThreadTimes,                                    // q: KERNEL_USER_TIMES // since VISTA
    ThreadPriority,                                 // s: KPRIORITY (16 through 31 require SeIncreaseBasePriorityPrivilege)
    ThreadBasePriority,                             // s: KPRIORITY
    ThreadAffinityMask,                             // s: KAFFINITY
    ThreadImpersonationToken,                       // s: HANDLE
    ThreadDescriptorTableEntry,                     // q: DESCRIPTOR_TABLE_ENTRY (or WOW64_DESCRIPTOR_TABLE_ENTRY) // not implemented on x64
    ThreadEnableAlignmentFaultFixup,                // s: BOOLEAN
    ThreadEventPair,                                // q: Obsolete
    ThreadQuerySetWin32StartAddress,                // q: PVOID
    ThreadZeroTlsCell,                              // s: ULONG // TlsIndex; current thread only // 10
    ThreadPerformanceCount,                         // q: LARGE_INTEGER (returns zero)
    ThreadAmILastThread,                            // q: ULONG (current process; ThreadHandle is ignored)
    ThreadIdealProcessor,                           // s: ULONG; returns the previous ideal processor in NTSTATUS
    ThreadPriorityBoost,                            // qs: ULONG
    ThreadSetTlsArrayAddress,                       // s: ULONG_PTR // STATUS_NOT_IMPLEMENTED on Windows 11 24H2
    ThreadIsIoPending,                              // q: ULONG
    ThreadHideFromDebugger,                         // q: BOOLEAN; s: void (ThreadInformationLength must be zero)
    ThreadBreakOnTermination,                       // qs: ULONG (s: requires SeDebugPrivilege)
    ThreadSwitchLegacyState,                        // s: void // NtCurrentThread // NPX/FPU
    ThreadIsTerminated,                             // q: ULONG // 20
    ThreadLastSystemCall,                           // q: THREAD_LAST_SYSCALL_INFORMATION
    ThreadIoPriority,                               // qs: IO_PRIORITY_HINT; s: THREAD_IO_PRIORITY_INFORMATION (IoPriorityHigh requires SeIncreaseBasePriorityPrivilege)
    ThreadCycleTime,                                // q: THREAD_CYCLE_TIME_INFORMATION (requires THREAD_QUERY_LIMITED_INFORMATION)
    ThreadPagePriority,                             // qs: PAGE_PRIORITY_INFORMATION
    ThreadActualBasePriority,                       // qs: LONG (s: 1 through 31; 16 through 31 require SeIncreaseBasePriorityPrivilege unless the process is real-time)
    ThreadTebInformation,                           // q: THREAD_TEB_INFORMATION (requires THREAD_GET_CONTEXT + THREAD_SET_CONTEXT)
    ThreadCSwitchMon,                               // q: Obsolete
    ThreadCSwitchPmu,                               // q: Obsolete
    ThreadWow64Context,                             // qs: WOW64_CONTEXT, ARM_NT_CONTEXT since 20H1
    ThreadGroupInformation,                         // qs: GROUP_AFFINITY // 30
    ThreadUmsInformation,                           // q: THREAD_UMS_INFORMATION // Obsolete
    ThreadCounterProfiling,                         // q: BOOLEAN; s: THREAD_PROFILING_INFORMATION (current thread only)
    ThreadIdealProcessorEx,                         // qs: PROCESSOR_NUMBER; s: previous PROCESSOR_NUMBER on return
    ThreadCpuAccountingInformation,                 // q: BOOLEAN; s: HANDLE (session object; NtCurrentThread only) // since WIN8
    ThreadSuspendCount,                             // q: THREAD_SUSPEND_COUNT_INFORMATION // since WINBLUE
    ThreadHeterogeneousCpuPolicy,                   // q: KHETERO_CPU_POLICY; s: STATUS_NOT_SUPPORTED on Windows 11 24H2 // since THRESHOLD
    ThreadContainerId,                              // q: THREAD_CONTAINER_ID_INFORMATION // NtCurrentThread only
    ThreadNameInformation,                          // qs: THREAD_NAME_INFORMATION (q: THREAD_QUERY_LIMITED_INFORMATION; s: THREAD_SET_LIMITED_INFORMATION)
    ThreadSelectedCpuSets,                          // qs: ULONGLONG[] (per-group masks; length must be a multiple of 8, at most 256 bytes on Windows 11 24H2)
    ThreadSystemThreadInformation,                  // q: SYSTEM_THREAD_INFORMATION // 40
    ThreadActualGroupAffinity,                      // q: GROUP_AFFINITY // since THRESHOLD2
    ThreadDynamicCodePolicyInfo,                    // qs: THREAD_DYNAMIC_CODE_POLICY_INFORMATION (s: 0 or 1; NtCurrentThread only)
    ThreadExplicitCaseSensitivity,                  // qs: ULONG; s: 0 disables, otherwise enables (requires SeDebugPrivilege and PsProtectedSignerAntimalware)
    ThreadWorkOnBehalfTicket,                       // q: RTL_WORK_ON_BEHALF_TICKET_EX; s: ALPC_WORK_ON_BEHALF_TICKET // NtCurrentThread
    ThreadSubsystemInformation,                     // q: SUBSYSTEM_INFORMATION_TYPE // since REDSTONE2
    ThreadDbgkWerReportActive,                      // s: THREAD_DBGK_WER_REPORT_ACTIVE_INFORMATION
    ThreadAttachContainer,                          // s: HANDLE (job object) // NtCurrentThread
    ThreadManageWritesToExecutableMemory,           // s: MANAGE_WRITES_TO_EXECUTABLE_MEMORY // STATUS_NOT_SUPPORTED on Windows 11 24H2 // since REDSTONE3
    ThreadPowerThrottlingState,                     // qs: POWER_THROTTLING_THREAD_STATE // since REDSTONE3 (set), WIN11 22H2 (query)
    ThreadWorkloadClass,                            // s: THREAD_WORKLOAD_CLASS (kernel-mode, NtCurrentThread only) // since REDSTONE5 // 50
    ThreadCreateStateChange,                        // s: Obsolete // since WIN11
    ThreadApplyStateChange,                         // s: Obsolete
    ThreadStrongerBadHandleChecks,                  // s: ULONG (0 or 1; NtCurrentThread only) // since 22H1
    ThreadEffectiveIoPriority,                      // q: IO_PRIORITY_HINT
    ThreadEffectivePagePriority,                    // q: ULONG
    ThreadUpdateLockOwnership,                      // s: THREAD_LOCK_OWNERSHIP (current thread only) // since 24H2
    ThreadSchedulerSharedDataSlot,                  // q: PVOID; s: THREAD_SCHEDULER_SHARED_DATA_SLOT_INFORMATION
    ThreadTebInformationAtomic,                     // q: THREAD_TEB_INFORMATION (requires THREAD_GET_CONTEXT | THREAD_SET_CONTEXT; same process; aligned 1, 2, 4 or 8-byte read)
    ThreadIndexInformation,                         // q: THREAD_INDEX_INFORMATION
    ThreadHardwareFeedbackClass,                    // qs: THREAD_HARDWARE_FEEDBACK_CLASS_INFORMATION // since 27H2 // 60
    MaxThreadInfoClass
} THREADINFOCLASS;

// Use with both ProcessPagePriority and ThreadPagePriority
typedef struct _PAGE_PRIORITY_INFORMATION
{
    ULONG PagePriority;
} PAGE_PRIORITY_INFORMATION, *PPAGE_PRIORITY_INFORMATION;

//
// Process information structures
//

/**
 * The PROCESS_BASIC_INFORMATION structure contains basic information about a process.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/winternl/nf-winternl-ntqueryinformationprocess#process_basic_information
 */
typedef struct _PROCESS_BASIC_INFORMATION
{
    NTSTATUS ExitStatus;                    // The exit status of the process. (GetExitCodeProcess)
    PPEB PebBaseAddress;                    // A pointer to the process environment block (PEB) of the process.
    KAFFINITY AffinityMask;                 // The affinity mask of the process. (GetProcessAffinityMask) (deprecated)
    KPRIORITY BasePriority;                 // The base priority of the process. (GetPriorityClass)
    HANDLE UniqueProcessId;                 // The unique identifier of the process. (GetProcessId)
    HANDLE InheritedFromUniqueProcessId;    // The unique identifier of the parent process.
} PROCESS_BASIC_INFORMATION, *PPROCESS_BASIC_INFORMATION;

/**
 * The PROCESS_EXTENDED_BASIC_INFORMATION structure contains extended basic information about a process.
 */
_Struct_size_bytes_(Size)
typedef struct _PROCESS_EXTENDED_BASIC_INFORMATION
{
    _In_ SIZE_T Size; // The size of the structure, in bytes. This member must be set to sizeof(PROCESS_EXTENDED_BASIC_INFORMATION).
    union
    {
        PROCESS_BASIC_INFORMATION BasicInfo;
        struct
        {
            NTSTATUS ExitStatus;                    // The exit status of the process. (GetExitCodeProcess)
            PPEB PebBaseAddress;                    // A pointer to the process environment block (PEB) of the process.
            KAFFINITY AffinityMask;                 // The affinity mask of the process. (GetProcessAffinityMask) (deprecated)
            KPRIORITY BasePriority;                 // The base priority of the process. (GetPriorityClass)
            HANDLE UniqueProcessId;                 // The unique identifier of the process. (GetProcessId)
            HANDLE InheritedFromUniqueProcessId;    // The unique identifier of the parent process.
        };
    };
    union
    {
        ULONG Flags;
        struct
        {
            ULONG IsProtectedProcess : 1;
            ULONG IsWow64Process : 1;
            ULONG IsProcessDeleting : 1;
            ULONG IsCrossSessionCreate : 1;
            ULONG IsFrozen : 1;
            ULONG IsBackground : 1; // WIN://BGKD
            ULONG IsStronglyNamed : 1; // WIN://SYSAPPID
            ULONG IsSecureProcess : 1;
            ULONG IsSubsystemProcess : 1;
            ULONG IsTrustedApp : 1; // since 24H2, reserved again in 27H2
            ULONG SpareBits : 22;
        };
    };
} PROCESS_EXTENDED_BASIC_INFORMATION, *PPROCESS_EXTENDED_BASIC_INFORMATION;

/**
 * The VM_COUNTERS structure contains various memory usage statistics for a process.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters
 */
typedef struct _VM_COUNTERS
{
    SIZE_T PeakVirtualSize;             // The peak virtual address space size of this process, in bytes.
    SIZE_T VirtualSize;                 // The virtual address space size of this process, in bytes.
    ULONG PageFaultCount;               // The number of page faults.
    SIZE_T PeakWorkingSetSize;          // The peak working set size, in bytes.
    SIZE_T WorkingSetSize;              // The current working set size, in bytes
    SIZE_T QuotaPeakPagedPoolUsage;     // The peak paged pool usage, in bytes.
    SIZE_T QuotaPagedPoolUsage;         // The current paged pool usage, in bytes.
    SIZE_T QuotaPeakNonPagedPoolUsage;  // The peak non-paged pool usage, in bytes.
    SIZE_T QuotaNonPagedPoolUsage;      // The current non-paged pool usage, in bytes.
    SIZE_T PagefileUsage;               // The Commit Charge value in bytes for this process. Commit Charge is the total amount of private memory that the memory manager has committed for a running process.
    SIZE_T PeakPagefileUsage;           // The peak value in bytes of the Commit Charge during the lifetime of this process.
} VM_COUNTERS, *PVM_COUNTERS;

/**
 * The VM_COUNTERS_EX structure extends VM_COUNTERS to include private memory usage.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex2
 */
typedef struct _VM_COUNTERS_EX
{
    SIZE_T PeakVirtualSize;             // The peak virtual address space size of this process, in bytes.
    SIZE_T VirtualSize;                 // The virtual address space size of this process, in bytes.
    ULONG PageFaultCount;               // The number of page faults.
    SIZE_T PeakWorkingSetSize;          // The peak working set size, in bytes.
    SIZE_T WorkingSetSize;              // The current working set size, in bytes
    SIZE_T QuotaPeakPagedPoolUsage;     // The peak paged pool usage, in bytes.
    SIZE_T QuotaPagedPoolUsage;         // The current paged pool usage, in bytes.
    SIZE_T QuotaPeakNonPagedPoolUsage;  // The peak non-paged pool usage, in bytes.
    SIZE_T QuotaNonPagedPoolUsage;      // The current non-paged pool usage, in bytes.
    SIZE_T PagefileUsage;               // The Commit Charge value in bytes for this process. Commit Charge is the total amount of private memory that the memory manager has committed for a running process.
    SIZE_T PeakPagefileUsage;           // The peak value in bytes of the Commit Charge during the lifetime of this process.
    SIZE_T PrivateUsage;                // Same as PagefileUsage. The Commit Charge value in bytes for this process. Commit Charge is the total amount of private memory that the memory manager has committed for a running process.
} VM_COUNTERS_EX, *PVM_COUNTERS_EX;

/**
 * The VM_COUNTERS_EX2 structure extends VM_COUNTERS_EX to include private working set size and shared commit usage.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex2
 */
typedef struct _VM_COUNTERS_EX2
{
    union
    {
        VM_COUNTERS_EX CountersEx;
        struct
        {
            SIZE_T PeakVirtualSize;             // The peak virtual address space size of this process, in bytes.
            SIZE_T VirtualSize;                 // The virtual address space size of this process, in bytes.
            ULONG PageFaultCount;               // The number of page faults.
            SIZE_T PeakWorkingSetSize;          // The peak working set size, in bytes.
            SIZE_T WorkingSetSize;              // The current working set size, in bytes
            SIZE_T QuotaPeakPagedPoolUsage;     // The peak paged pool usage, in bytes.
            SIZE_T QuotaPagedPoolUsage;         // The current paged pool usage, in bytes.
            SIZE_T QuotaPeakNonPagedPoolUsage;  // The peak non-paged pool usage, in bytes.
            SIZE_T QuotaNonPagedPoolUsage;      // The current non-paged pool usage, in bytes.
            SIZE_T PagefileUsage;               // The Commit Charge value in bytes for this process. Commit Charge is the total amount of private memory that the memory manager has committed for a running process.
            SIZE_T PeakPagefileUsage;           // The peak value in bytes of the Commit Charge during the lifetime of this process.
            SIZE_T PrivateUsage;                // Same as PagefileUsage. The Commit Charge value in bytes for this process. Commit Charge is the total amount of private memory that the memory manager has committed for a running process.
        };
    };
    SIZE_T PrivateWorkingSetSize;               // The current private working set size, in bytes.
    SIZE_T SharedCommitUsage;                   // The current shared commit usage, in bytes.
} VM_COUNTERS_EX2, *PVM_COUNTERS_EX2;

/**
 * The KERNEL_USER_TIMES structure contains timing information for a process or thread.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getthreadtimes
 */
typedef struct _KERNEL_USER_TIMES
{
    LARGE_INTEGER CreateTime;        // The creation time of the process or thread.
    LARGE_INTEGER ExitTime;          // The exit time of the process or thread.
    LARGE_INTEGER KernelTime;        // The amount of time the process has executed in kernel mode.
    LARGE_INTEGER UserTime;          // The amount of time the process has executed in user mode.
} KERNEL_USER_TIMES, *PKERNEL_USER_TIMES;

/**
 * The POOLED_USAGE_AND_LIMITS structure contains information about the usage and limits of paged and non-paged pool memory.
 */
typedef struct _POOLED_USAGE_AND_LIMITS
{
    SIZE_T PeakPagedPoolUsage;       // The peak paged pool usage.
    SIZE_T PagedPoolUsage;           // The current paged pool usage.
    SIZE_T PagedPoolLimit;           // The limit on paged pool usage.
    SIZE_T PeakNonPagedPoolUsage;    // The peak non-paged pool usage.
    SIZE_T NonPagedPoolUsage;        // The current non-paged pool usage.
    SIZE_T NonPagedPoolLimit;        // The limit on non-paged pool usage.
    SIZE_T PeakPagefileUsage;        // The peak pagefile usage.
    SIZE_T PagefileUsage;            // The current pagefile usage.
    SIZE_T PagefileLimit;            // The limit on pagefile usage.
} POOLED_USAGE_AND_LIMITS, *PPOOLED_USAGE_AND_LIMITS;

/**
 * Flags used to manage exception ports for a process.
 */
#define PROCESS_EXCEPTION_PORT_ALL_STATE_BITS 0x00000003
#define PROCESS_EXCEPTION_PORT_ALL_STATE_FLAGS ((ULONG_PTR)((1UL << PROCESS_EXCEPTION_PORT_ALL_STATE_BITS) - 1))

/**
 * The PROCESS_EXCEPTION_PORT structure is used to manage exception ports for a process.
 */
typedef struct _PROCESS_EXCEPTION_PORT
{
    //
    // Handle to the exception port. No particular access required.
    //
    _In_ HANDLE ExceptionPortHandle;

    //
    // Miscellaneous state flags to be cached along with the exception
    // port in the kernel.
    //
    _Inout_ ULONG StateFlags;

} PROCESS_EXCEPTION_PORT, *PPROCESS_EXCEPTION_PORT;

/**
 * The PROCESS_ACCESS_TOKEN structure is used to manage the security context of a process or thread.
 *
 * A process's access token can only be changed if the process has no threads or a single thread that has not yet begun execution.
 */
typedef struct _PROCESS_ACCESS_TOKEN
{
    //
    // Handle to Primary token to assign to the process.
    // TOKEN_ASSIGN_PRIMARY access to this token is needed.
    //
    HANDLE Token;

    //
    // Handle to the initial thread of the process.
    // THREAD_QUERY_INFORMATION access to this thread is needed.
    //
    // N.B. This field is unused.
    //
    HANDLE Thread;

} PROCESS_ACCESS_TOKEN, *PPROCESS_ACCESS_TOKEN;

#ifndef _LDT_ENTRY_DEFINED
#define _LDT_ENTRY_DEFINED
/**
 * The LDT_ENTRY structure describes an entry in a descriptor table.
 */
typedef struct _LDT_ENTRY
{
    USHORT LimitLow;
    USHORT BaseLow;
    union
    {
        struct
        {
            UCHAR BaseMid;
            UCHAR Flags1;
            UCHAR Flags2;
            UCHAR BaseHi;
        } Bytes;
        struct
        {
            ULONG BaseMid : 8;
            ULONG Type : 5;
            ULONG Dpl : 2;
            ULONG Pres : 1;
            ULONG LimitHi : 4;
            ULONG Sys : 1;
            ULONG Reserved_0 : 1;
            ULONG Default_Big : 1;
            ULONG Granularity : 1;
            ULONG BaseHi : 8;
        } Bits;
    } HighWord;
} LDT_ENTRY, *PLDT_ENTRY;
#endif // _LDT_ENTRY_DEFINED

/**
 * The DESCRIPTOR_TABLE_ENTRY structure contains a selector and its descriptor table entry.
 * \remarks The selector is the input. The layout matches WOW64_DESCRIPTOR_TABLE_ENTRY.
 */
typedef struct _DESCRIPTOR_TABLE_ENTRY
{
    ULONG Selector;
    LDT_ENTRY Descriptor;
} DESCRIPTOR_TABLE_ENTRY, *PDESCRIPTOR_TABLE_ENTRY;

/**
 * The PROCESS_LDT_INFORMATION structure is used to manage Local Descriptor Table (LDT) entries for a process.
 */
typedef struct _PROCESS_LDT_INFORMATION
{
    ULONG Start;
    ULONG Length;
    LDT_ENTRY LdtEntries[1];
} PROCESS_LDT_INFORMATION, *PPROCESS_LDT_INFORMATION;

/**
 * The PROCESS_LDT_SIZE structure is used to specify the size of the Local Descriptor Table (LDT) for a process.
 */
typedef struct _PROCESS_LDT_SIZE
{
    ULONG Length;
} PROCESS_LDT_SIZE, *PPROCESS_LDT_SIZE;

/**
 * The PROCESS_WS_WATCH_INFORMATION structure is used to store information about working set watch events for a process.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_ws_watch_information
 */
typedef struct _PROCESS_WS_WATCH_INFORMATION
{
    PVOID FaultingPc; // A pointer to the instruction that caused the page fault.
    PVOID FaultingVa; // A pointer to the page that was added to the working set.
} PROCESS_WS_WATCH_INFORMATION, *PPROCESS_WS_WATCH_INFORMATION;

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * The PROCESS_WS_WATCH_INFORMATION_EX structure contains extended information about a page added to a process working set.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-psapi_ws_watch_information_ex
 */
typedef struct _PROCESS_WS_WATCH_INFORMATION_EX
{
    union
    {
        PROCESS_WS_WATCH_INFORMATION BasicInfo;
        struct
        {
            PVOID FaultingPc;   // The address of the instruction that caused the page fault.
            PVOID FaultingVa;   // The virtual address that caused the page fault.
        };
    };
    HANDLE FaultingThreadId;    // The identifier of the thread that caused the page fault.
    ULONG_PTR Flags;            // This member is reserved for future use.
} PROCESS_WS_WATCH_INFORMATION_EX, *PPROCESS_WS_WATCH_INFORMATION_EX;

typedef enum _PROCESS_PRIORITY_CLASS_TYPE
{
    PROCESS_PRIORITY_CLASS_UNKNOWN,
    PROCESS_PRIORITY_CLASS_IDLE,
    PROCESS_PRIORITY_CLASS_NORMAL,
    PROCESS_PRIORITY_CLASS_HIGH,
    PROCESS_PRIORITY_CLASS_REALTIME,
    PROCESS_PRIORITY_CLASS_BELOW_NORMAL,
    PROCESS_PRIORITY_CLASS_ABOVE_NORMAL,
} PROCESS_PRIORITY_CLASS_TYPE;

#define PROCESS_PRIORITY_CLASS_UNKNOWN 0
#define PROCESS_PRIORITY_CLASS_IDLE 1
#define PROCESS_PRIORITY_CLASS_NORMAL 2
#define PROCESS_PRIORITY_CLASS_HIGH 3
#define PROCESS_PRIORITY_CLASS_REALTIME 4
#define PROCESS_PRIORITY_CLASS_BELOW_NORMAL 5
#define PROCESS_PRIORITY_CLASS_ABOVE_NORMAL 6

/**
 * The PROCESS_PRIORITY_CLASS structure is used to manage the priority class of a process.
 */
typedef struct _PROCESS_PRIORITY_CLASS
{
    BOOLEAN Foreground;
    UCHAR PriorityClass;
} PROCESS_PRIORITY_CLASS, *PPROCESS_PRIORITY_CLASS;

/**
 * The PROCESS_PRIORITY_CLASS_EX structure extends PROCESS_PRIORITY_CLASS to include validity flags.
 */
typedef struct _PROCESS_PRIORITY_CLASS_EX
{
    union
    {
        struct
        {
            USHORT ForegroundValid : 1;
            USHORT PriorityClassValid : 1;
        };
        USHORT AllFlags;
    };
    UCHAR PriorityClass;
    BOOLEAN Foreground;
} PROCESS_PRIORITY_CLASS_EX, *PPROCESS_PRIORITY_CLASS_EX;

/**
 * The PROCESS_FOREGROUND_BACKGROUND structure is used to manage the priority class of a process, specifically whether it runs in the foreground or background.
 */
typedef struct _PROCESS_FOREGROUND_BACKGROUND
{
    BOOLEAN Foreground;
} PROCESS_FOREGROUND_BACKGROUND, *PPROCESS_FOREGROUND_BACKGROUND;

#if (PHNT_MODE != PHNT_MODE_KERNEL)

// DriveType
#define DRIVE_UNKNOWN     0
#define DRIVE_NO_ROOT_DIR 1
#define DRIVE_REMOVABLE   2
#define DRIVE_FIXED       3
#define DRIVE_REMOTE      4
#define DRIVE_CDROM       5
#define DRIVE_RAMDISK     6

/**
 * The PROCESS_DEVICEMAP_INFORMATION structure contains information about a process's device map.
 */
typedef struct _PROCESS_DEVICEMAP_INFORMATION
{
    union
    {
        struct
        {
            HANDLE DirectoryHandle; // A handle to a directory object that can be set as the new device map for the process. This handle must have DIRECTORY_TRAVERSE access.
        } Set;
        struct
        {
            ULONG DriveMap;         // A bitmask that indicates which drive letters are currently in use in the process's device map.
            UCHAR DriveType[32];    // A value that indicates the type of each drive (e.g., local disk, network drive, etc.). // DRIVE_* WinBase.h
        } Query;
    };
} PROCESS_DEVICEMAP_INFORMATION, *PPROCESS_DEVICEMAP_INFORMATION;

/**
 * The PROCESS_LUID_DOSDEVICES_ONLY flag limits the device map to only devices from the current process or logon session.
 */
#define PROCESS_LUID_DOSDEVICES_ONLY 0x00000001

/**
 * The PROCESS_DEVICEMAP_INFORMATION_EX structure contains information about a process's device map.
 */
typedef struct _PROCESS_DEVICEMAP_INFORMATION_EX
{
    union
    {
        struct
        {
            HANDLE DirectoryHandle; // A handle to a directory object that can be set as the new device map for the process. This handle must have DIRECTORY_TRAVERSE access.
        } Set;
        struct
        {
            ULONG DriveMap;         // A bitmask that indicates which drive letters are currently in use in the process's device map.
            UCHAR DriveType[32];    // A value that indicates the type of each drive (e.g., local disk, network drive, etc.). // DRIVE_* WinBase.h
        } Query;
    };
    ULONG Flags; // PROCESS_LUID_DOSDEVICES_ONLY
} PROCESS_DEVICEMAP_INFORMATION_EX, *PPROCESS_DEVICEMAP_INFORMATION_EX;

/**
 * The PROCESS_SESSION_INFORMATION structure is used to store information about the session ID of a process.
 */
typedef struct _PROCESS_SESSION_INFORMATION
{
    ULONG SessionId;
} PROCESS_SESSION_INFORMATION, *PPROCESS_SESSION_INFORMATION;

/**
 * The PROCESS_DEFAULT_HARD_ERROR_MODE structure is used to query or set the process default hard error mode.
 */
typedef struct _PROCESS_DEFAULT_HARD_ERROR_MODE
{
    ULONG DefaultHardErrorMode;
} PROCESS_DEFAULT_HARD_ERROR_MODE, *PPROCESS_DEFAULT_HARD_ERROR_MODE;

/**
 * The PROCESS_USER_MODE_IOPL structure is used to query or set the process user-mode IOPL state.
 */
typedef struct _PROCESS_USER_MODE_IOPL
{
    ULONG UserModeIOPL;
} PROCESS_USER_MODE_IOPL, *PPROCESS_USER_MODE_IOPL;

/**
 * The PROCESS_LUID_DEVICE_MAPS_ENABLED structure is used to query whether LUID device maps are enabled for a process.
 */
typedef struct _PROCESS_LUID_DEVICE_MAPS_ENABLED
{
    ULONG LuidDeviceMapsEnabled;
} PROCESS_LUID_DEVICE_MAPS_ENABLED, *PPROCESS_LUID_DEVICE_MAPS_ENABLED;

/**
 * The PROCESS_GROUP_INFORMATION structure is used to query the group numbers associated with a process.
 *
 * The buffer is an array of USHORT group numbers without a count prefix.
 * NtQueryInformationProcess requires ReturnLength, which receives the required byte count.
 */
typedef struct _PROCESS_GROUP_INFORMATION
{
    USHORT Groups[ANYSIZE_ARRAY];
} PROCESS_GROUP_INFORMATION, *PPROCESS_GROUP_INFORMATION;

// Console host information masks (ProcessConsoleHostProcess)
#define PS_CONSOLE_HOST_PROCESS_MASK     (~(ULONG_PTR)3)
#define PS_CONSOLE_HOST_CONSOLE_APP_FLAG ((ULONG_PTR)2)

typedef union _PROCESS_CONSOLE_HOST_PROCESS_INFORMATION
{
    ULONG_PTR ConsoleHostProcessId;
    struct
    {
        ULONG_PTR Reserved : 1;
        ULONG_PTR ConsoleApplication : 1;
        ULONG_PTR ProcessId : (sizeof(ULONG_PTR) * 8 - 2); // ProcessId >> 2 (use PS_CONSOLE_HOST_PROCESS_MASK for the full value)
    };
} PROCESS_CONSOLE_HOST_PROCESS_INFORMATION, *PPROCESS_CONSOLE_HOST_PROCESS_INFORMATION;

#define PROCESS_HANDLE_EXCEPTIONS_ENABLED 0x00000001
#define PROCESS_HANDLE_RAISE_EXCEPTION_ON_INVALID_HANDLE_CLOSE_DISABLED 0x00000000
#define PROCESS_HANDLE_RAISE_EXCEPTION_ON_INVALID_HANDLE_CLOSE_ENABLED 0x00000001

/**
 * The PROCESS_HANDLE_CHECKING_MODE structure is used to query or set process handle checking mode.
 */
typedef struct _PROCESS_HANDLE_CHECKING_MODE
{
    ULONG HandleCheckingMode;
} PROCESS_HANDLE_CHECKING_MODE, *PPROCESS_HANDLE_CHECKING_MODE;

typedef PROCESS_HANDLE_CHECKING_MODE PROCESS_RAISE_UM_EXCEPTION_ON_INVALID_HANDLE_CLOSE, *PPROCESS_RAISE_UM_EXCEPTION_ON_INVALID_HANDLE_CLOSE;

/**
 * The PROCESS_RAISE_PRIORITY structure is used to raise the priority of a process.
 */
typedef struct _PROCESS_RAISE_PRIORITY
{
    ULONG RaisePriority;
} PROCESS_RAISE_PRIORITY, *PPROCESS_RAISE_PRIORITY;

/**
 * The PROCESS_PRIORITY_BOOST structure is used to query or set process priority boost behavior.
 */
typedef struct _PROCESS_PRIORITY_BOOST
{
    ULONG PriorityBoost;
} PROCESS_PRIORITY_BOOST, *PPROCESS_PRIORITY_BOOST;

// rev
/**
 * Extended set input for ProcessIoPriority.
 *
 * The legacy IO_PRIORITY_HINT input is 4 bytes; this input is 8 bytes.
 * IoPriority accepts values 0 through 3. IoPriorityHigh (3) requires
 * SeIncreaseBasePriorityPrivilege. When BoostThreads is TRUE (1), threads
 * whose I/O priority is lower than the requested priority are also boosted.
 */
typedef struct _PROCESS_IO_PRIORITY_INFORMATION
{
    ULONG IoPriority; // IO_PRIORITY_HINT
    BOOLEAN BoostThreads;
} PROCESS_IO_PRIORITY_INFORMATION, *PPROCESS_IO_PRIORITY_INFORMATION;

/**
 * The PROCESS_DEBUG_FLAGS structure is used to query or set process debug inheritance behavior.
 */
typedef struct _PROCESS_DEBUG_FLAGS
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG NoDebugInherit : 1;
            ULONG Spare : 31;
        };
    };
} PROCESS_DEBUG_FLAGS, *PPROCESS_DEBUG_FLAGS;

// rev
/**
 * The PROCESS_DEBUG_REMOTE_BREAKIN_ADDRESS_INFORMATION structure contains the address of the remote break-in routine for a process.
 *
 * \remarks The query requires PROCESS_QUERY_INFORMATION access and a buffer of exactly this size. The kernel returns
 * the address of ntdll!DbgUiRemoteBreakin for basic processes and NULL for every other process. The structure and
 * member names are inferred.
 */
typedef struct _PROCESS_DEBUG_REMOTE_BREAKIN_ADDRESS_INFORMATION
{
    PVOID RemoteBreakinAddress;
} PROCESS_DEBUG_REMOTE_BREAKIN_ADDRESS_INFORMATION, *PPROCESS_DEBUG_REMOTE_BREAKIN_ADDRESS_INFORMATION;

/**
 * The PROCESS_EXECUTE_FLAGS structure is used to query or set per-process execute options.
 */
typedef struct _PROCESS_EXECUTE_FLAGS
{
    union
    {
        ULONG Flags; // MEM_EXECUTE_OPTION_*
        struct
        {
            ULONG Disable : 1; // MEM_EXECUTE_OPTION_DISABLE
            ULONG Enable : 1; // MEM_EXECUTE_OPTION_ENABLE
            ULONG DisableThunkEmulation : 1; // MEM_EXECUTE_OPTION_DISABLE_THUNK_EMULATION
            ULONG Permanent : 1; // MEM_EXECUTE_OPTION_PERMANENT
            ULONG ExecuteDispatchEnable : 1; // MEM_EXECUTE_OPTION_EXECUTE_DISPATCH_ENABLE
            ULONG ImageDispatchEnable : 1; // MEM_EXECUTE_OPTION_IMAGE_DISPATCH_ENABLE
            ULONG DisableExceptionChainValidation : 1; // MEM_EXECUTE_OPTION_DISABLE_EXCEPTION_CHAIN_VALIDATION
            ULONG Spare : 25;
        };
    };
} PROCESS_EXECUTE_FLAGS, *PPROCESS_EXECUTE_FLAGS;

/**
 * The PROCESS_HANDLE_TRACING_ENABLE structure is used to enable handle tracing for a process.
 */
typedef struct _PROCESS_HANDLE_TRACING_ENABLE
{
    union
    {
        ULONG Flags; // Flags that control handle tracing.
        struct
        {
            ULONG Enable : 1;
            ULONG Spare : 31;
        };
    };
} PROCESS_HANDLE_TRACING_ENABLE, *PPROCESS_HANDLE_TRACING_ENABLE;

/**
 * The PROCESS_HANDLE_TRACING_MAX_SLOTS macro specifies the maximum number of slots.
 */
#define PROCESS_HANDLE_TRACING_MAX_SLOTS 0x20000

/**
 * The PROCESS_HANDLE_TRACING_ENABLE_EX structure extends PROCESS_HANDLE_TRACING_ENABLE to include the total number of slots.
 */
typedef struct _PROCESS_HANDLE_TRACING_ENABLE_EX
{
    union
    {
        ULONG Flags; // Flags that control handle tracing.
        struct
        {
            ULONG Enable : 1;
            ULONG Spare : 31;
        };
    };
    ULONG TotalSlots;   // Total number of handle tracing slots.
} PROCESS_HANDLE_TRACING_ENABLE_EX, *PPROCESS_HANDLE_TRACING_ENABLE_EX;

#define PROCESS_HANDLE_TRACE_TYPE_OPEN 1
#define PROCESS_HANDLE_TRACE_TYPE_CLOSE 2
#define PROCESS_HANDLE_TRACE_TYPE_BADREF 3

/**
 * The PROCESS_HANDLE_TRACING_ENTRY structure contains information about the handle operation associated with the event.
 */
typedef struct _PROCESS_HANDLE_TRACING_ENTRY
{
    HANDLE Handle;          // The handle associated with the event.
    CLIENT_ID ClientId;     // The process and thread associated with the event.
    ULONG Type;             // The type of handle operation associated with the event.
    PVOID Stacks[16];
} PROCESS_HANDLE_TRACING_ENTRY, *PPROCESS_HANDLE_TRACING_ENTRY;

/**
 * The PROCESS_HANDLE_TRACING_QUERY structure is used to query all handle events or a specific handle event for a process.
 */
typedef struct _PROCESS_HANDLE_TRACING_QUERY
{
    _In_opt_ HANDLE Handle;
    _Out_ ULONG TotalTraces;
    _Out_ _Field_size_(TotalTraces) PROCESS_HANDLE_TRACING_ENTRY HandleTrace[1];
} PROCESS_HANDLE_TRACING_QUERY, *PPROCESS_HANDLE_TRACING_QUERY;

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * The THREAD_TLS_INFORMATION structure contains information about the Thread Local Storage (TLS) data for a thread.
 */
typedef struct _THREAD_TLS_INFORMATION
{
    ULONG Flags;         // Flags that provide additional information about the TLS data.
    union
    {
        PVOID NewTlsData;    // Pointer to the new TLS data.
        PVOID OldTlsData;    // Pointer to the old TLS data.
    };
    HANDLE ThreadId;     // Handle to the thread associated with the TLS data.
} THREAD_TLS_INFORMATION, *PTHREAD_TLS_INFORMATION;

/**
 * The PROCESS_TLS_INFORMATION_TYPE enumeration defines the types of TLS operations that can be performed on a process.
 */
typedef enum _PROCESS_TLS_INFORMATION_TYPE
{
    ProcessTlsReplaceIndex,     // Replace the TLS index.
    ProcessTlsReplaceVector,    // Replace the TLS vector.
    MaxProcessTlsOperation      // Maximum value for the enumeration.
} PROCESS_TLS_INFORMATION_TYPE, *PPROCESS_TLS_INFORMATION_TYPE;

/**
 * The PROCESS_TLS_INFORMATION structure contains information about the TLS operations for a process.
 */
typedef struct _PROCESS_TLS_INFORMATION
{
    ULONG Flags;                // Flags that provide additional information about the TLS operation.
    ULONG OperationType;        // The type of TLS operation to be performed.
    ULONG ThreadDataCount;      // The number of THREAD_TLS_INFORMATION structures in the ThreadData array.
    union
    {
        ULONG TlsIndex;             // The TLS index to be replaced.
        ULONG PreviousCount;        // The previous count of TLS data.
    };
    _Field_size_(ThreadDataCount) THREAD_TLS_INFORMATION ThreadData[1]; // Array of THREAD_TLS_INFORMATION structures.
} PROCESS_TLS_INFORMATION, *PPROCESS_TLS_INFORMATION;

/**
 * The PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION structure contains information about the instrumentation callback for a process.
 */
#define PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION_VERSION 0

typedef _Function_class_(PROCESS_INSTRUMENTATION_CALLBACK)
VOID NTAPI PROCESS_INSTRUMENTATION_CALLBACK(
    VOID
    );
typedef PROCESS_INSTRUMENTATION_CALLBACK* PPROCESS_INSTRUMENTATION_CALLBACK;

/**
 * The PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION structure contains information about the instrumentation callback for a process.
 */
typedef struct _PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION
{
    ULONG Version;  // The version of the instrumentation callback information.
    ULONG Reserved; // Reserved for future use.
    PPROCESS_INSTRUMENTATION_CALLBACK Callback; // Pointer to the callback function.
} PROCESS_INSTRUMENTATION_CALLBACK_INFORMATION, *PPROCESS_INSTRUMENTATION_CALLBACK_INFORMATION;

/**
 * The PROCESS_STACK_ALLOCATION_INFORMATION structure contains information about the stack allocation for a process.
 */
typedef struct _PROCESS_STACK_ALLOCATION_INFORMATION
{
    SIZE_T ReserveSize; // The size of the stack to be reserved.
    SIZE_T ZeroBits;    // The number of zero bits in the stack base address.
    PVOID StackBase;    // Pointer to the base of the stack.
} PROCESS_STACK_ALLOCATION_INFORMATION, *PPROCESS_STACK_ALLOCATION_INFORMATION;

/**
 * The PROCESS_STACK_ALLOCATION_INFORMATION_EX structure extends PROCESS_STACK_ALLOCATION_INFORMATION to include additional fields.
 */
typedef struct _PROCESS_STACK_ALLOCATION_INFORMATION_EX
{
    ULONG PreferredNode; // The preferred NUMA node for the stack allocation.
    ULONG Reserved0;     // Reserved for future use.
    ULONG Reserved1;     // Reserved for future use.
    ULONG Reserved2;     // Reserved for future use.
    PROCESS_STACK_ALLOCATION_INFORMATION AllocInfo; // The stack allocation information.
} PROCESS_STACK_ALLOCATION_INFORMATION_EX, *PPROCESS_STACK_ALLOCATION_INFORMATION_EX;

/**
 * The PROCESS_AFFINITY_UPDATE_MODE union is used to specify the affinity update mode for a process.
 */
typedef struct _PROCESS_AFFINITY_UPDATE_MODE
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG EnableAutoUpdate : 1; // Indicates whether auto-update of affinity is enabled.
            ULONG Permanent : 1;        // Indicates whether the affinity update is permanent.
            ULONG Reserved : 30;        // Reserved for future use.
        };
    };
} PROCESS_AFFINITY_UPDATE_MODE, *PPROCESS_AFFINITY_UPDATE_MODE;

/**
 * The PROCESS_MEMORY_ALLOCATION_MODE union is used to specify the memory allocation mode for a process.
 */
typedef struct _PROCESS_MEMORY_ALLOCATION_MODE
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG TopDown : 1;      // Indicates whether memory allocation should be top-down.
            ULONG Reserved : 31;    // Reserved for future use.
        };
    };
} PROCESS_MEMORY_ALLOCATION_MODE, *PPROCESS_MEMORY_ALLOCATION_MODE;

/**
 * The PROCESS_HANDLE_INFORMATION structure contains information about the handles of a process.
 */
typedef struct _PROCESS_HANDLE_INFORMATION
{
    ULONG HandleCount;              // The number of handles in the process.
    ULONG HandleCountHighWatermark; // The highest number of handles that the process has had.
} PROCESS_HANDLE_INFORMATION, *PPROCESS_HANDLE_INFORMATION;

/**
 * The PROCESS_CYCLE_TIME_INFORMATION structure contains information about the cycle time of a process.
 */
typedef struct _PROCESS_CYCLE_TIME_INFORMATION
{
    ULONGLONG AccumulatedCycles; // The total number of cycles accumulated by the process.
    ULONGLONG CurrentCycleCount; // The current cycle count of the process.
} PROCESS_CYCLE_TIME_INFORMATION, *PPROCESS_CYCLE_TIME_INFORMATION;

/**
 * The PROCESS_WINDOW_INFORMATION structure contains information about the windows of a process.
 */
typedef struct _PROCESS_WINDOW_INFORMATION
{
    ULONG WindowFlags;          // Flags that provide information about the window.
    USHORT WindowTitleLength;   // The length of the window title.
    _Field_size_bytes_(WindowTitleLength) WCHAR WindowTitle[1]; // The title of the window.
} PROCESS_WINDOW_INFORMATION, *PPROCESS_WINDOW_INFORMATION;

/**
 * The PROCESS_HANDLE_TABLE_ENTRY_INFO structure contains information about a handle table entry of a process.
 */
typedef struct _PROCESS_HANDLE_TABLE_ENTRY_INFO
{
    HANDLE HandleValue;         // The value of the handle.
    SIZE_T HandleCount;         // The number of references to the handle.
    SIZE_T PointerCount;        // The number of pointers to the handle.
    ACCESS_MASK GrantedAccess;  // The access rights granted to the handle.
    ULONG ObjectTypeIndex;      // The index of the object type.
    ULONG HandleAttributes;     // The attributes of the handle.
    ULONG Reserved;             // Reserved for future use.
} PROCESS_HANDLE_TABLE_ENTRY_INFO, *PPROCESS_HANDLE_TABLE_ENTRY_INFO;

/**
 * The PROCESS_HANDLE_SNAPSHOT_INFORMATION structure contains information about the handle snapshot of a process.
 */
typedef struct _PROCESS_HANDLE_SNAPSHOT_INFORMATION
{
    ULONG_PTR NumberOfHandles;
    ULONG_PTR Reserved;
    _Field_size_(NumberOfHandles) PROCESS_HANDLE_TABLE_ENTRY_INFO Handles[1];
} PROCESS_HANDLE_SNAPSHOT_INFORMATION, *PPROCESS_HANDLE_SNAPSHOT_INFORMATION;

#if (PHNT_MODE != PHNT_MODE_KERNEL)

#if !defined(NTDDI_WIN10_FE) || (NTDDI_VERSION < NTDDI_WIN10_FE)
typedef struct _PROCESS_MITIGATION_REDIRECTION_TRUST_POLICY
{
    union {
        ULONG Flags;
        struct {
            ULONG EnforceRedirectionTrust : 1;
            ULONG AuditRedirectionTrust : 1;
            ULONG ReservedFlags : 30;
        };
    };
} PROCESS_MITIGATION_REDIRECTION_TRUST_POLICY, *PPROCESS_MITIGATION_REDIRECTION_TRUST_POLICY;
#endif // NTDDI_WIN10_FE

#if !defined(NTDDI_WIN10_NI) || (NTDDI_VERSION < NTDDI_WIN10_NI)
typedef struct _PROCESS_MITIGATION_USER_POINTER_AUTH_POLICY {
    union {
        ULONG Flags;
        struct {
            ULONG EnablePointerAuthUserIp : 1;
            ULONG ReservedFlags : 31;
        };
    };
} PROCESS_MITIGATION_USER_POINTER_AUTH_POLICY, *PPROCESS_MITIGATION_USER_POINTER_AUTH_POLICY;

typedef struct _PROCESS_MITIGATION_SEHOP_POLICY {
    union {
        ULONG Flags;
        struct {
            ULONG EnableSehop : 1;
            ULONG ReservedFlags : 31;
        };
    };
} PROCESS_MITIGATION_SEHOP_POLICY, *PPROCESS_MITIGATION_SEHOP_POLICY;
#endif // NTDDI_WIN10_NI

typedef struct _PROCESS_MITIGATION_ACTIVATION_CONTEXT_TRUST_POLICY2
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG AssemblyManifestRedirectionTrust : 1;
            ULONG ReservedFlags : 31;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} PROCESS_MITIGATION_ACTIVATION_CONTEXT_TRUST_POLICY2, *PPROCESS_MITIGATION_ACTIVATION_CONTEXT_TRUST_POLICY2;

// private
/**
 * The PROCESS_MITIGATION_NTLM_AUTHENTICATION_BLOCK_POLICY structure contains the NTLM authentication block policy of a process.
 */
typedef struct _PROCESS_MITIGATION_NTLM_AUTHENTICATION_BLOCK_POLICY
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG SMB_BlockAlways : 1;
            ULONG SMB_BlockInternetZone : 1;
            ULONG SMB_AuditBlock : 1;
            ULONG ReservedFlags : 29;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
} PROCESS_MITIGATION_NTLM_AUTHENTICATION_BLOCK_POLICY, *PPROCESS_MITIGATION_NTLM_AUTHENTICATION_BLOCK_POLICY;

#if defined(_PHLIB_)
// enum PROCESS_MITIGATION_POLICY
#define PROCESS_MITIGATION_POLICY ULONG
#define ProcessDEPPolicy 0                      // The data execution prevention (DEP) policy of the process.
#define ProcessASLRPolicy 1                     // The Address Space Layout Randomization (ASLR) policy of the process.
#define ProcessDynamicCodePolicy 2              // Disables the ability to generate dynamic code or modify existing executable code.
#define ProcessStrictHandleCheckPolicy 3        // Enables the ability to generate a fatal error if the process manipulates an invalid handle.
#define ProcessSystemCallDisablePolicy 4        // Disables the ability of the process to use NTUser/GDI functions at the lowest layer.
#define ProcessMitigationOptionsMask 5          // Returns the mask of valid bits for all the mitigation options on the system.
#define ProcessExtensionPointDisablePolicy 6    // Disables the ability of the process to load legacy extension point DLLs.
#define ProcessControlFlowGuardPolicy 7
#define ProcessSignaturePolicy 8                // Disables the ability of the process to load images not signed by Microsoft, the Windows Store and the Windows Hardware Quality Labs (WHQL).
#define ProcessFontDisablePolicy 9              // Disables the ability of the process to load non-system fonts.
#define ProcessImageLoadPolicy 10               // Disables the ability of the process to load images from some locations, such a remote devices or files that have the low mandatory label.
#define ProcessSystemCallFilterPolicy 11
#define ProcessPayloadRestrictionPolicy 12
#define ProcessChildProcessPolicy 13            // Disables the ability to create child processes.
#define ProcessSideChannelIsolationPolicy 14
#define ProcessUserShadowStackPolicy 15         // since 20H1
#define ProcessRedirectionTrustPolicy 16
#define ProcessUserPointerAuthPolicy 17
#define ProcessSEHOPPolicy 18
#define ProcessActivationContextTrustPolicy 19
#define ProcessNTLMAuthenticationBlockPolicy 20 // since 27H2
#define MaxProcessMitigationPolicy 21
#endif // _PHLIB_

/**
 * The PROCESS_MITIGATION_POLICY_INFORMATION structure represents the different process mitigation policies.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-process_mitigation_policy
 */
typedef struct _PROCESS_MITIGATION_POLICY_INFORMATION
{
    PROCESS_MITIGATION_POLICY Policy;
    union
    {
        PROCESS_MITIGATION_ASLR_POLICY ASLRPolicy;
        PROCESS_MITIGATION_STRICT_HANDLE_CHECK_POLICY StrictHandleCheckPolicy;
        PROCESS_MITIGATION_SYSTEM_CALL_DISABLE_POLICY SystemCallDisablePolicy;
        PROCESS_MITIGATION_EXTENSION_POINT_DISABLE_POLICY ExtensionPointDisablePolicy;
        PROCESS_MITIGATION_DYNAMIC_CODE_POLICY DynamicCodePolicy;
        PROCESS_MITIGATION_CONTROL_FLOW_GUARD_POLICY ControlFlowGuardPolicy;
        PROCESS_MITIGATION_BINARY_SIGNATURE_POLICY SignaturePolicy;
        PROCESS_MITIGATION_FONT_DISABLE_POLICY FontDisablePolicy;
        PROCESS_MITIGATION_IMAGE_LOAD_POLICY ImageLoadPolicy;
        PROCESS_MITIGATION_SYSTEM_CALL_FILTER_POLICY SystemCallFilterPolicy;
        PROCESS_MITIGATION_PAYLOAD_RESTRICTION_POLICY PayloadRestrictionPolicy;
        PROCESS_MITIGATION_CHILD_PROCESS_POLICY ChildProcessPolicy;
        PROCESS_MITIGATION_SIDE_CHANNEL_ISOLATION_POLICY SideChannelIsolationPolicy;
        PROCESS_MITIGATION_USER_SHADOW_STACK_POLICY UserShadowStackPolicy;
        PROCESS_MITIGATION_REDIRECTION_TRUST_POLICY RedirectionTrustPolicy;
        PROCESS_MITIGATION_USER_POINTER_AUTH_POLICY UserPointerAuthPolicy;
        PROCESS_MITIGATION_SEHOP_POLICY SEHOPPolicy;
        PROCESS_MITIGATION_ACTIVATION_CONTEXT_TRUST_POLICY2 ActivationContextTrustPolicy;
        PROCESS_MITIGATION_NTLM_AUTHENTICATION_BLOCK_POLICY NTLMAuthenticationBlockPolicy;
    };
} PROCESS_MITIGATION_POLICY_INFORMATION, *PPROCESS_MITIGATION_POLICY_INFORMATION;

// private
typedef struct _DYNAMIC_FUNCTION_TABLE DYNAMIC_FUNCTION_TABLE, *PDYNAMIC_FUNCTION_TABLE;

/**
 * The PROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION structure is used to manage dynamic function tables for a process.
 */
typedef struct _PROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION
{
    PDYNAMIC_FUNCTION_TABLE DynamicFunctionTable; // Pointer to the dynamic function table.
    BOOLEAN Remove; // Indicates whether to remove (TRUE) or add (FALSE) the dynamic function table.
} PROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION, *PPROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION;

/**
 * The PROCESS_KEEPALIVE_COUNT_INFORMATION structure contains information about the wake and no-wake counts for a process.
 */
typedef struct _PROCESS_KEEPALIVE_COUNT_INFORMATION
{
    ULONG WakeCount;    // The number of times the process has been awakened.
    ULONG NoWakeCount;  // The number of times the process was not awakened when expected.
} PROCESS_KEEPALIVE_COUNT_INFORMATION, *PPROCESS_KEEPALIVE_COUNT_INFORMATION;

/**
 * The PROCESS_REVOKE_FILE_HANDLES_INFORMATION structure revokes handles to the specified device from a process.
 */
typedef struct _PROCESS_REVOKE_FILE_HANDLES_INFORMATION
{
    UNICODE_STRING TargetDevicePath;
} PROCESS_REVOKE_FILE_HANDLES_INFORMATION, *PPROCESS_REVOKE_FILE_HANDLES_INFORMATION;

// rev
#define PROCESS_WORKING_SET_CONTROL_VERSION 3

/**
 * The PROCESS_WORKING_SET_OPERATION enumeration defines the operation to perform on a process's working set.
 */
typedef enum _PROCESS_WORKING_SET_OPERATION
{
    ProcessWorkingSetSwap,              // Swap the working set of a process. // Flags: 0 or 1. // (requires SeDebugPrivilege)
    ProcessWorkingSetEmpty,             // Empty the working set of a process according to PROCESS_WORKING_SET_CONTROL.Flags.
    ProcessWorkingSetOperationMax
} PROCESS_WORKING_SET_OPERATION;

/**
 * The PROCESS_WORKING_SET_FLAG_EMPTY_PRIVATE_PAGES flag selects the private-page emptying path. It must be
 * paired with PROCESS_WORKING_SET_FLAG_EMPTY_SHARED_PAGES.
 */
#define PROCESS_WORKING_SET_FLAG_EMPTY_PRIVATE_PAGES 0x01
/**
 * The PROCESS_WORKING_SET_FLAG_EMPTY_SHARED_PAGES flag is required together with PROCESS_WORKING_SET_FLAG_EMPTY_PRIVATE_PAGES
 * for the private-page emptying path.
 */
#define PROCESS_WORKING_SET_FLAG_EMPTY_SHARED_PAGES  0x02
/**
 * The PROCESS_WORKING_SET_FLAG_EMPTY_PAGES flag is only used with ProcessWorkingSetEmpty when the private-page path is not selected.
 */
#define PROCESS_WORKING_SET_FLAG_EMPTY_PAGES         0x04
/**
 * The PROCESS_WORKING_SET_FLAG_COMPRESS flag enables store compression during ProcessWorkingSetEmpty.
 */
#define PROCESS_WORKING_SET_FLAG_COMPRESS            0x08
/**
 * The PROCESS_WORKING_SET_FLAG_STORE flag is only valid together with PROCESS_WORKING_SET_FLAG_COMPRESS.
 */
#define PROCESS_WORKING_SET_FLAG_STORE               0x10

/**
 * The PROCESS_WORKING_SET_CONTROL structure is used to control the working set of a process.
 */
typedef struct _PROCESS_WORKING_SET_CONTROL
{
    ULONG Version; // PROCESS_WORKING_SET_CONTROL_VERSION
    PROCESS_WORKING_SET_OPERATION Operation; // < ProcessWorkingSetOperationMax 
    union
    {
        ULONG Flags; // For ProcessWorkingSetSwap: 0 or 1. For ProcessWorkingSetEmpty: only bits 0..5 are accepted.
        struct
        {
            ULONG EmptyPrivatePages : 1; // PROCESS_WORKING_SET_FLAG_EMPTY_PRIVATE_PAGES
            ULONG EmptySharedPages : 1;  // PROCESS_WORKING_SET_FLAG_EMPTY_SHARED_PAGES
            ULONG EmptyPages : 1;        // PROCESS_WORKING_SET_FLAG_EMPTY_PAGES
            ULONG Compress : 1;          // PROCESS_WORKING_SET_FLAG_COMPRESS
            ULONG Store : 1;            // PROCESS_WORKING_SET_FLAG_STORE
            ULONG Spare : 27;
        };
    };
} PROCESS_WORKING_SET_CONTROL, *PPROCESS_WORKING_SET_CONTROL;

/**
 * The PS_PROTECTED_TYPE enumeration defines the types of protection that can be applied to a process.
 */
typedef enum _PS_PROTECTED_TYPE
{
    PsProtectedTypeNone,            // No protection.
    PsProtectedTypeProtectedLight,  // Light protection.
    PsProtectedTypeProtected,       // Full protection.
    PsProtectedTypeMax
} PS_PROTECTED_TYPE;

/**
 * The PS_PROTECTED_SIGNER enumeration defines the types of signers that can be associated with a protected process.
 */
typedef enum _PS_PROTECTED_SIGNER
{
    PsProtectedSignerNone,          // No signer.
    PsProtectedSignerAuthenticode,  // Authenticode signer.
    PsProtectedSignerCodeGen,       // Code generation signer.
    PsProtectedSignerAntimalware,   // Antimalware signer.
    PsProtectedSignerLsa,           // Local Security Authority signer.
    PsProtectedSignerWindows,       // Windows signer.
    PsProtectedSignerWinTcb,        // Windows Trusted Computing Base signer.
    PsProtectedSignerWinSystem,     // Windows system signer.
    PsProtectedSignerApp,           // Application signer.
    PsProtectedSignerMax
} PS_PROTECTED_SIGNER;

#define PS_PROTECTED_SIGNER_MASK 0xFF
#define PS_PROTECTED_AUDIT_MASK 0x08
#define PS_PROTECTED_TYPE_MASK 0x07

// ProtectionLevel.Level = PsProtectedValue(PsProtectedSignerCodeGen, FALSE, PsProtectedTypeProtectedLight)
#define PsProtectedValue(PsSigner, PsAudit, PsType) ( \
    (((PsSigner) & PS_PROTECTED_SIGNER_MASK) << 4) | \
    (((PsAudit) & PS_PROTECTED_AUDIT_MASK) << 3) | \
    (((PsType) & PS_PROTECTED_TYPE_MASK)) \
    )

// InitializePsProtection(&ProtectionLevel, PsProtectedSignerCodeGen, FALSE, PsProtectedTypeProtectedLight)
#define InitializePsProtection(PsProtectionLevel, PsSigner, PsAudit, PsType) { \
    (PsProtectionLevel)->Signer = (PsSigner); \
    (PsProtectionLevel)->Audit = (PsAudit); \
    (PsProtectionLevel)->Type = (PsType); \
    }

/**
 * The PS_PROTECTION structure is used to define the protection level of a process.
 */
typedef struct _PS_PROTECTION
{
    union
    {
        UCHAR Level;
        struct
        {
            UCHAR Type : 3;
            UCHAR Audit : 1;
            UCHAR Signer : 4;
        };
    };
} PS_PROTECTION, *PPS_PROTECTION;

/**
 * The PROCESS_MEMORY_EXHAUSTION_TYPE enumeration defines the different memory exhaustion types.
 *
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ne-processthreadsapi-process_memory_exhaustion_type
 */
//typedef enum _PROCESS_MEMORY_EXHAUSTION_TYPE
//{
//    // Anytime memory management fails an allocation due to an inability to commit memory,
//    // it will cause the process to trigger a Windows Error Reporting report and then terminate immediately with STATUS_COMMITMENT_LIMIT.
//    // The failure cannot be caught and handled by the app.
//    PMETypeFailFastOnCommitFailure,
//    PMETypeMax
//} PROCESS_MEMORY_EXHAUSTION_TYPE, *PPROCESS_MEMORY_EXHAUSTION_TYPE;

/**
 * The PROCESS_MEMORY_EXHAUSTION_INFO structure allows applications to configure
 * termination if an allocation fails to commit memory.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-process_memory_exhaustion_info
 */
//typedef struct _PROCESS_MEMORY_EXHAUSTION_INFO
//{
//    USHORT Version; // Version should be set to PME_CURRENT_VERSION.
//    USHORT Reserved; // Reserved
//    PROCESS_MEMORY_EXHAUSTION_TYPE Type; // Type of failure.
//    ULONG_PTR Value; // Used to turn the feature on or off.
//} PROCESS_MEMORY_EXHAUSTION_INFO, *PPROCESS_MEMORY_EXHAUSTION_INFO;

// rev PROCESS_FAULT_INFORMATION->FaultFlags
#define PROCESS_FAULT_FLAG_MARK_CRASHED 0x00000001 // sets Flags3.Crashed (bit 2) via atomic OR
#define PROCESS_FAULT_FLAG_SET_STATE_CRASHED 0x00000002 // sets HangCount to 0x7
#define PROCESS_FAULT_FLAG_ESCALATE_SEVERITY 0x00000004 // sets GhostCount to 0x7 (mask 0x38)
#define PROCESS_FAULT_FLAG_SET_TERMINAL_BIT 0x00000008 // sets PrefilterException (bit 6)

/**
 * The PROCESS_FAULT_INFORMATION structure contains information about process faults.
 */
typedef struct _PROCESS_FAULT_INFORMATION
{
    union
    {
        ULONG FaultFlags;
        struct
        {
            ULONG MarkCrashed : 1;         // PROCESS_FAULT_FLAG_MARK_CRASHED (0x00000001)
            ULONG SetStateCrashed : 1;     // PROCESS_FAULT_FLAG_SET_STATE_CRASHED (0x00000002)
            ULONG EscalateSeverity : 1;    // PROCESS_FAULT_FLAG_ESCALATE_SEVERITY (0x00000004)
            ULONG SetTerminalBit : 1;      // PROCESS_FAULT_FLAG_SET_TERMINAL_BIT (0x00000008)
            ULONG Reserved : 28;
        };
    };
    ULONG AdditionalInfo; // Reserved for future use.
} PROCESS_FAULT_INFORMATION, *PPROCESS_FAULT_INFORMATION;

/**
 * The PROCESS_TELEMETRY_ID_INFORMATION structure contains telemetry information about a process.
 */
_Struct_size_bytes_(HeaderSize)
typedef struct _PROCESS_TELEMETRY_ID_INFORMATION
{
    ULONG HeaderSize;                       // The size of the structure, in bytes.
    ULONG ProcessId;                        // The ID of the process.
    ULONG64 ProcessStartKey;                // The start key of the process.
    ULONG64 CreateTime;                     // The creation time of the process.
    ULONG64 CreateInterruptTime;            // The interrupt time at creation.
    ULONG64 CreateUnbiasedInterruptTime;    // The unbiased interrupt time at creation.
    ULONG64 ProcessSequenceNumber;          // The monotonic sequence number of the process.
    ULONG64 SessionCreateTime;              // The session creation time.
    ULONG SessionId;                        // The ID of the session.
    ULONG BootId;                           // The boot ID.
    ULONG ImageChecksum;                    // The checksum of the process image.
    ULONG ImageTimeDateStamp;               // The timestamp of the process image.
    ULONG UserSidOffset;                    // The offset to the user SID.
    ULONG ImagePathOffset;                  // The offset to the image path.
    ULONG PackageNameOffset;                // The offset to the package name.
    ULONG RelativeAppNameOffset;            // The offset to the relative application name.
    ULONG CommandLineOffset;                // The offset to the command line.
} PROCESS_TELEMETRY_ID_INFORMATION, *PPROCESS_TELEMETRY_ID_INFORMATION;

// rev
#ifndef PROCESS_COMMIT_RELEASE_CURRENT_VERSION
#define PROCESS_COMMIT_RELEASE_CURRENT_VERSION 3
#endif

/**
 * The PROCESS_COMMIT_RELEASE_INFORMATION structure contains information about the commit and release of memory for a process.
 *
 * NtQueryInformationProcess(ProcessCommitReleaseInformation) calls MmQueryCommitReleaseState and fills:
 * Eligible from the process commit-release state, CommitDebt, CommittedMemResetSize, and RepurposedMemResetSize.
 *
 * NtSetInformationProcess(ProcessCommitReleaseInformation) interprets the low three flag bits exactly as the current names
 * suggest: Eligible, ReleaseRepurposedMemResetCommit, and ForceReleaseMemResetCommit.
 */
typedef struct _PROCESS_COMMIT_RELEASE_INFORMATION
{
    ULONG Version; // Query/set currently require version 3.
    union
    {
        ULONG Flags;
        struct
        {
            ULONG Eligible : 1; // Query: commit-release eligibility. Set: enables or disables eligibility.
            ULONG ReleaseRepurposedMemResetCommit : 1; // Set: releases commit for MEM_RESET pages when Eligible is also set.
            ULONG ForceReleaseMemResetCommit : 1; // Set: forces MEM_RESET commit release when Eligible is also set.
            ULONG Spare : 29;
        };
    };
    SIZE_T CommitDebt; // Query only.
    SIZE_T CommittedMemResetSize; // Query only.
    SIZE_T RepurposedMemResetSize; // Query only.
} PROCESS_COMMIT_RELEASE_INFORMATION, *PPROCESS_COMMIT_RELEASE_INFORMATION;

/**
 * The PROCESS_JOB_MEMORY_INFO structure represents app memory usage at a single point in time.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-app_memory_information
 */
typedef struct _PROCESS_JOB_MEMORY_INFO
{
    ULONG64 SharedCommitUsage;        // The current shared commit usage, in bytes.
    ULONG64 PrivateCommitUsage;       // The current private commit usage, in bytes.
    ULONG64 PeakPrivateCommitUsage;   // The peak private commit usage, in bytes.
    ULONG64 PrivateCommitLimit;       // The private commit limit, in bytes.
    ULONG64 TotalCommitLimit;         // The total commit limit, in bytes.
} PROCESS_JOB_MEMORY_INFO, *PPROCESS_JOB_MEMORY_INFO;

// rev
typedef struct _PROCESS_IUM_CHALLENGE_RESPONSE
{
    BYTE Buffer[0x1000]; // Challenge response buffer.
} PROCESS_IUM_CHALLENGE_RESPONSE, *PPROCESS_IUM_CHALLENGE_RESPONSE;

/**
 * The PROCESS_CHILD_PROCESS_INFORMATION structure contains information about child process policies.
 */
typedef struct _PROCESS_CHILD_PROCESS_INFORMATION
{
    BOOLEAN ProhibitChildProcesses;         // Child processes are prohibited.
    BOOLEAN AlwaysAllowSecureChildProcess;  // Secure child processes are always allowed.
    BOOLEAN AuditProhibitChildProcesses;    // Child processes are audited.
} PROCESS_CHILD_PROCESS_INFORMATION, *PPROCESS_CHILD_PROCESS_INFORMATION;

/**
 * Defines the current version of the power throttling structure.
 */
#define POWER_THROTTLING_PROCESS_CURRENT_VERSION 1
/**
 * Limits the CPU execution speed of the process to reduce power consumption.
 */
#define POWER_THROTTLING_PROCESS_EXECUTION_SPEED 0x1
/**
 * The POWER_THROTTLING_PROCESS_DELAYTIMERS flag delays the expiration of waits and timers for the process.
 * When this flag is set, the process's wait and timer expiration events may be postponed,
 * which can help reduce power consumption by allowing the system to remain in low-power states longer.
 */
#define POWER_THROTTLING_PROCESS_DELAYTIMERS 0x2
/**
 * The POWER_THROTTLING_PROCESS_IGNORE_TIMER_RESOLUTION flag controls whether calls made by the
 * process to adjust the system timer resolution (such as timeBeginPeriod or NtSetTimerResolution)
 * are honored. When this flag is enabled, such requests are ignored.
 *
 * This behavior is part of Windows power-throttling mechanism introduced in Windows 11 and is
 * enabled by default for all processes. Changes to the system timer resolution can alter the
 * behavior of system timers, wait timeouts, and sleep durations, often causing unintended
 * side effects in applications. Higher-precision timer resolutions also negatively impact
 * battery life and overall system performance.
 *
 * \note Enabled by default since Windows 11. This may cause performance issues for legacy
 *       applications and games that rely on modifying the system tick resolution.
 */
#define POWER_THROTTLING_PROCESS_IGNORE_TIMER_RESOLUTION 0x4 // since WIN11
/**
 * Valid flags for power throttling process control and state masks.
 */
#define POWER_THROTTLING_PROCESS_VALID_FLAGS \
    ((POWER_THROTTLING_PROCESS_EXECUTION_SPEED | POWER_THROTTLING_PROCESS_DELAYTIMERS | POWER_THROTTLING_PROCESS_IGNORE_TIMER_RESOLUTION))

/**
 * The POWER_THROTTLING_PROCESS_STATE structure is used to manage the power throttling state of a process.
 */
typedef struct _POWER_THROTTLING_PROCESS_STATE
{
    ULONG Version;       // The version of the structure.
    ULONG ControlMask;   // A mask that specifies the control settings for power throttling.
    ULONG StateMask;     // A mask that specifies the current state of power throttling.
} POWER_THROTTLING_PROCESS_STATE, *PPOWER_THROTTLING_PROCESS_STATE;

// private
#ifndef PROCESS_POWER_THROTTLING_CURRENT_VERSION
#define PROCESS_POWER_THROTTLING_CURRENT_VERSION 1
#endif
#ifndef PROCESS_POWER_THROTTLING_EXECUTION_SPEED
#define PROCESS_POWER_THROTTLING_EXECUTION_SPEED 0x1
#endif
#ifndef PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION
#define PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION 0x4
#endif
#ifndef PROCESS_POWER_THROTTLING_VALID_FLAGS
#define PROCESS_POWER_THROTTLING_VALID_FLAGS \
    ((PROCESS_POWER_THROTTLING_EXECUTION_SPEED | PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION))
#endif

// private
//typedef struct _PROCESS_POWER_THROTTLING_STATE
//{
//    ULONG Version;
//    ULONG ControlMask;
//    ULONG StateMask;
//} PROCESS_POWER_THROTTLING_STATE, *PPROCESS_POWER_THROTTLING_STATE;

// private
typedef enum _PROCESS_ACTIVITY_THROTTLE_POLICY_OP
{
    ProcessActivityThrottlePolicyDisable = 0,
    ProcessActivityThrottlePolicyEnable = 1,
    ProcessActivityThrottlePolicyDefault = 2,
    MaxProcessActivityThrottlePolicy
} PROCESS_ACTIVITY_THROTTLE_POLICY_OP;

// PROCESS_ACTIVITY_THROTTLE_POLICY PolicyFlags
#define PROCESS_ACTIVITY_THROTTLE_EXECUTIONSPEED 0x1
#define PROCESS_ACTIVITY_THROTTLE_DELAYTIMERS 0x2
#define PROCESS_ACTIVITY_THROTTLE_ALL \
    ((PROCESS_ACTIVITY_THROTTLE_EXECUTIONSPEED | PROCESS_ACTIVITY_THROTTLE_DELAYTIMERS))

/**
 * The PROCESS_ACTIVITY_THROTTLE_POLICY structure is used to manage the activity throttle of a process.
 */
typedef struct _PROCESS_ACTIVITY_THROTTLE_POLICY
{
    PROCESS_ACTIVITY_THROTTLE_POLICY_OP Operation;
    ULONG PolicyFlags;
} PROCESS_ACTIVITY_THROTTLE_POLICY, *PPROCESS_ACTIVITY_THROTTLE_POLICY;

// rev (tyranid)
#define WIN32K_SYSCALL_FILTER_STATE_ENABLE 0x1
#define WIN32K_SYSCALL_FILTER_STATE_AUDIT 0x2

/**
 * The WIN32K_SYSCALL_FILTER structure is used to specify filtering options for Win32k system calls.
 */
typedef struct _WIN32K_SYSCALL_FILTER
{
    ULONG FilterState; // The state of the Win32k syscall filter (e.g., enable, audit).
    ULONG FilterSet;   // The set of Win32k syscalls to be filtered.
} WIN32K_SYSCALL_FILTER, *PWIN32K_SYSCALL_FILTER;

// private
typedef struct _JOBOBJECT_WAKE_FILTER
{
    ULONG HighEdgeFilter;
    ULONG LowEdgeFilter;
} JOBOBJECT_WAKE_FILTER, *PJOBOBJECT_WAKE_FILTER;

// private
typedef enum _PS_WAKE_REASON
{
    PsWakeReasonUser = 0,
    PsWakeReasonExecutionRequired = 1,
    PsWakeReasonKernel = 2,
    PsWakeReasonInstrumentation = 3,
    PsWakeReasonPreserveProcess = 4,
    PsWakeReasonActivityReference = 5,
    PsWakeReasonWorkOnBehalf = 6,
    PsMaxWakeReasons = 7,
} PS_WAKE_REASON, *PPS_WAKE_REASON;

typedef struct _PROCESS_WAKE_INFORMATION
{
    ULONG64 NotificationChannel;
    ULONG WakeCounters[PsMaxWakeReasons];
    JOBOBJECT_WAKE_FILTER WakeFilter;
} PROCESS_WAKE_INFORMATION, *PPROCESS_WAKE_INFORMATION;

// rev
// PROCESS_ENERGY_TRACKING_STATE flags; also used by energy-tracker process-entry StateFlags.
// Names for bits 0x1 through 0x8 follow the duration fields updated by the kernel.
#define PROCESS_ENERGY_STATE_FOREGROUND         0x00000001UL
#define PROCESS_ENERGY_STATE_DESKTOP_VISIBLE    0x00000002UL
#define PROCESS_ENERGY_STATE_PSM_FOREGROUND     0x00000004UL
#define PROCESS_ENERGY_STATE_PSM_BACKGROUND     0x00000008UL

// Accepted by PoSetProcessEnergyTrackingState; semantic meaning not established.
// This is not the PSM foreground bit.
#define PROCESS_ENERGY_STATE_USER_SETTABLE_MASK 0x00000010UL

/**
 * The PROCESS_ENERGY_TRACKING_STATE structure queries or updates process energy-tracking state.
 *
 * Query returns the current bits in StateDesiredValue and the state sequence in StateSequence.
 * Bits 0x1 and 0x2 track foreground and desktop visibility. Bits 0x4 and 0x8 control
 * PSMForegroundDuration and PSMBackgroundDuration, respectively. Query is not restricted to 0x10.
 * For set operations, StateSequence must be zero, StateUpdateMask may contain only
 * PROCESS_ENERGY_STATE_USER_SETTABLE_MASK (0x10), and StateDesiredValue must be a subset of StateUpdateMask.
 * The accepted set mask does not establish a duration-bucket meaning for bit 0x10.
 */
typedef struct _PROCESS_ENERGY_TRACKING_STATE
{
    ULONG StateUpdateMask;
    ULONG StateDesiredValue;
    ULONG StateSequence;
    ULONG UpdateTag : 1;
    WCHAR Tag[64];
} PROCESS_ENERGY_TRACKING_STATE, *PPROCESS_ENERGY_TRACKING_STATE;

/**
 * The MANAGE_WRITES_TO_EXECUTABLE_MEMORY structure controls write permissions to executable memory
 * for processes and threads, and provides a signal for kernel write events.
 */
typedef struct _MANAGE_WRITES_TO_EXECUTABLE_MEMORY
{
    ULONG Version : 8;                         // The version of the structure.
    ULONG ProcessEnableWriteExceptions : 1;    // Enables write exceptions for the process.
    ULONG ThreadAllowWrites : 1;               // Allows the thread to write to executable memory.
    ULONG Spare : 22;                          // Reserved for future use.
    HANDLE KernelWriteToExecutableSignal;      // Pointer to kernel signal for write-to-executable events (19H1+).
} MANAGE_WRITES_TO_EXECUTABLE_MEMORY, *PMANAGE_WRITES_TO_EXECUTABLE_MEMORY;

#define POWER_THROTTLING_THREAD_CURRENT_VERSION 1
#define POWER_THROTTLING_THREAD_EXECUTION_SPEED 0x1
#define POWER_THROTTLING_THREAD_VALID_FLAGS (POWER_THROTTLING_THREAD_EXECUTION_SPEED)

/**
 * The POWER_THROTTLING_THREAD_STATE structure contains the throttling policies of a thread subject to power management.
 * \remarks https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-_power_throttling_thread_state
 */
typedef struct _POWER_THROTTLING_THREAD_STATE
{
    ULONG Version;          // The version of this structure. Set to THREAD_POWER_THROTTLING_CURRENT_VERSION.
    ULONG ControlMask;      // Flags that enable the caller to take control of the power throttling mechanism.
    ULONG StateMask;        // Flags that manage the power throttling mechanism on/off state.
} POWER_THROTTLING_THREAD_STATE, *PPOWER_THROTTLING_THREAD_STATE;

#define PROCESS_READWRITEVM_LOGGING_ENABLE_READVM 1
#define PROCESS_READWRITEVM_LOGGING_ENABLE_WRITEVM 2
#define PROCESS_READWRITEVM_LOGGING_ENABLE_READVM_V 1UL
#define PROCESS_READWRITEVM_LOGGING_ENABLE_WRITEVM_V 2UL

/**
 * The PROCESS_READWRITEVM_LOGGING_INFORMATION structure provides flags to enable logging
 * of read and write operations to a process's virtual memory.
 */
typedef struct _PROCESS_READWRITEVM_LOGGING_INFORMATION
{
    union
    {
        UCHAR Flags;
        struct
        {
            UCHAR EnableReadVmLogging : 1;  // Enable logging of read operations to virtual memory.
            UCHAR EnableWriteVmLogging : 1; // Enable logging of write operations to virtual memory.
            UCHAR Unused : 6;
        };
    };
} PROCESS_READWRITEVM_LOGGING_INFORMATION, *PPROCESS_READWRITEVM_LOGGING_INFORMATION;

/**
 * The PROCESS_DEBUG_AUTH_INFORMATION structure contains the debug authorization token.
 *
 * CI treats this as a tagged byte value.
 * The low 3 bits are a type tag; the upper 5 bits are an opaque selector/ID.
 *
 * Usage flow:
 * 1) A debug-auth token is generated via the "CiTool.exe --device-id" command for signing.
 * 2) The signed token is added to the CI policy store using "CiTool.exe --add-token"
 * 3) CI validates the token and updates policy data (\System32\CodeIntegrity\CiPolicies\Active).
 * 4) NtSetInformationProcess(ProcessDebugAuthInformation) activates the debug authorization token.
 * 5) CI caches the authorization by process handle, this tagged byte references the policy.
 * 6) NtOpenProcess(PsProtectedSignerAntimalware) == STATUS_SUCCESS
 *
 * Notes:
 * - This structure carries only the tagged byte selector for the type of PPL bypass.
 * - This call does not configure the token or policy string/signature.
 */
typedef struct _PROCESS_DEBUG_AUTH_INFORMATION
{
    union
    {
        UCHAR Value;
        struct
        {
            UCHAR TypeTag : 3;
            UCHAR Selector : 5;
        };
    };
} PROCESS_DEBUG_AUTH_INFORMATION, *PPROCESS_DEBUG_AUTH_INFORMATION;

/**
 * The PROCESS_UPTIME_INFORMATION structure contains information about the uptime of a process and diagnostic information.
 */
typedef struct _PROCESS_UPTIME_INFORMATION
{
    ULONGLONG QueryInterruptTime;      // The interrupt time when the query was made.
    ULONGLONG QueryUnbiasedTime;       // The unbiased time when the query was made.
    ULONGLONG EndInterruptTime;        // The interrupt time when the process ended.
    ULONGLONG TimeSinceCreation;       // The total time elapsed since the process was created.
    ULONGLONG Uptime;                  // The total uptime of the process.
    ULONGLONG SuspendedTime;           // The total time the process was in a suspended state.
    struct
    {
        ULONG HangCount : 4;           // The number of times the process was detected as hanging.
        ULONG GhostCount : 4;          // The number of times the process was detected as a ghost process.
        ULONG Crashed : 1;             // Indicates whether the process has crashed (1 if true, 0 otherwise).
        ULONG Terminated : 1;          // Indicates whether the process has been terminated (1 if true, 0 otherwise).
    };
} PROCESS_UPTIME_INFORMATION, *PPROCESS_UPTIME_INFORMATION;

/**
 * The PROCESS_SYSTEM_RESOURCE_MANAGEMENT union is used to specify system resource management flags for a process.
 */
typedef struct _PROCESS_SYSTEM_RESOURCE_MANAGEMENT
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG Foreground : 1; // Indicates if the process is a foreground process (1 = foreground, 0 = background).
            ULONG Reserved : 31;
        };
    };
} PROCESS_SYSTEM_RESOURCE_MANAGEMENT, *PPROCESS_SYSTEM_RESOURCE_MANAGEMENT;

/**
 * The PROCESS_SECURITY_DOMAIN_INFORMATION structure contains the security domain identifier for a process.
 *
 * This structure is used to query or set the security domain of a process, which can be used for isolation
 * and security boundary purposes in Windows. The SecurityDomain field is a 64-bit value that uniquely
 * identifies the security domain associated with the process.
 */
typedef struct _PROCESS_SECURITY_DOMAIN_INFORMATION
{
    ULONGLONG SecurityDomain; // The unique identifier of the process's security domain.
} PROCESS_SECURITY_DOMAIN_INFORMATION, *PPROCESS_SECURITY_DOMAIN_INFORMATION;

/**
 * The PROCESS_COMBINE_SECURITY_DOMAINS_INFORMATION structure combines the security domain of a process.
 *
 * This structure contains information required to combine the security domains
 * of a specified process. It is typically used in system-level or security-related
 * operations where process security contexts need to be merged or managed.
 */
typedef struct _PROCESS_COMBINE_SECURITY_DOMAINS_INFORMATION
{
    HANDLE ProcessHandle; // The Handle to the process whose security domains are to be combined.
} PROCESS_COMBINE_SECURITY_DOMAINS_INFORMATION, *PPROCESS_COMBINE_SECURITY_DOMAINS_INFORMATION;

/**
 * The PROCESS_LOGGING_INFORMATION structure provides flags to enable or disable logging
 * for specific process and thread events, such as virtual memory access, suspend/resume,
 * execution protection, and impersonation.
 */
typedef struct _PROCESS_LOGGING_INFORMATION
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG EnableReadVmLogging : 1;                  // Enables logging of read operations to process virtual memory.
            ULONG EnableWriteVmLogging : 1;                 // Enables logging of write operations to process virtual memory.
            ULONG EnableProcessSuspendResumeLogging : 1;    // Enables logging of process suspend and resume events.
            ULONG EnableThreadSuspendResumeLogging : 1;     // Enables logging of thread suspend and resume events.
            ULONG EnableLocalExecProtectVmLogging : 1;      // Enables logging of local execution protection for virtual memory.
            ULONG EnableRemoteExecProtectVmLogging : 1;     // Enables logging of remote execution protection for virtual memory.
            ULONG EnableImpersonationLogging : 1;           // Enables logging of impersonation events.
            ULONG Reserved : 25;
        };
    };
} PROCESS_LOGGING_INFORMATION, *PPROCESS_LOGGING_INFORMATION;

/**
 * This value changes the seconds field during a positive leap second adjustment by the system.
 * If enabled, then the seconds field returns any positive leap second (For example: 23:59:59 -> 23:59:60 -> 00:00:00).
 * If not enabled, then the 59th second preceding a positive leap second will be shown for 2 seconds with the milliseconds
 * value ticking twice as slow. (For example: 23:59:59 -> 23:59:59.500 -> 00:00:00, which takes 2 seconds in wall clock time).
 * Note: Leap second adjustments are disabled by default for each process, this flag also does not persist if the process is restarted.
 */
#define PROCESS_LEAP_SECOND_FLAG_ENABLE_SIXTY_SECOND 0x1
#define PROCESS_LEAP_SECOND_VALID_FLAGS (PROCESS_LEAP_SECOND_FLAG_ENABLE_SIXTY_SECOND)

/**
 * The PROCESS_LEAP_SECOND_INFORMATION structure contains information about leap second adjustments for a process.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/ns-processthreadsapi-process_leap_second_info
 */
typedef struct _PROCESS_LEAP_SECOND_INFORMATION
{
    ULONG Flags;
    ULONG Reserved;
} PROCESS_LEAP_SECOND_INFORMATION, *PPROCESS_LEAP_SECOND_INFORMATION;

typedef struct _PROCESS_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION
{
    ULONGLONG ReserveSize;
    ULONGLONG CommitSize;
    ULONG PreferredNode;
    ULONG Reserved;
    PVOID Ssp;
} PROCESS_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION, *PPROCESS_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION;

typedef struct _PROCESS_FREE_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION
{
    PVOID Ssp;
} PROCESS_FREE_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION, *PPROCESS_FREE_FIBER_SHADOW_STACK_ALLOCATION_INFORMATION;

/**
 * The PROCESS_SYSCALL_PROVIDER_INFORMATION structure contains information about a system call provider
 * and level for system call filtering or instrumentation.
 */
typedef struct _PROCESS_SYSCALL_PROVIDER_INFORMATION
{
    GUID ProviderId; // The unique identifier of the system call provider.
    UCHAR Level;     // The level or mode of the provider.
} PROCESS_SYSCALL_PROVIDER_INFORMATION, *PPROCESS_SYSCALL_PROVIDER_INFORMATION;

/**
 * Contains dynamic enforced address ranges used by various features related to user-mode Hardware-enforced Stack Protection (HSP).
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-process_dynamic_enforced_address_range
 */
//typedef struct _PROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGE
//{
//    ULONG_PTR BaseAddress;
//    SIZE_T Size;
//    ULONG Flags;
//} PROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGE, *PPROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGE;
//
//typedef struct _PROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGES_INFORMATION
//{
//    USHORT NumberOfRanges;
//    USHORT Reserved;
//    ULONG Reserved2;
//    PPROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGE Ranges;
//} PROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGES_INFORMATION, *PPROCESS_DYNAMIC_ENFORCED_ADDRESS_RANGES_INFORMATION;

/**
 * The PROCESS_MEMBERSHIP_INFORMATION structure contains the Silo identifier of the process.
 * \remarks https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/ns-ntddk-process_membership_information
 */
typedef struct _PROCESS_MEMBERSHIP_INFORMATION
{
    ULONG ServerSiloId;
} PROCESS_MEMBERSHIP_INFORMATION, *PPROCESS_MEMBERSHIP_INFORMATION;

#if !defined(NTDDI_WIN11_GE) || (NTDDI_VERSION < NTDDI_WIN11_GE)
/**
 * The PROCESS_NETWORK_COUNTERS structure contains network usage statistics for a process.
 */
typedef struct _PROCESS_NETWORK_COUNTERS
{
    ULONG64 BytesIn; // The total number of bytes received by the process.
    ULONG64 BytesOut; // The total number of bytes sent by the process.
} PROCESS_NETWORK_COUNTERS, *PPROCESS_NETWORK_COUNTERS;
#endif

// rev
#define PROCESS_ASSIGN_CPU_PARTITIONS_REPLACE 0x00000001

/**
 * Variable-length input for ProcessAssignCpuPartitions.
 *
 * Flags may contain only PROCESS_ASSIGN_CPU_PARTITIONS_REPLACE, which removes
 * existing CPU-partition assignments before adding the supplied partitions.
 * CpuPartitionCount must be in the range 1 through 2048.
 * On x64, the buffer has an 8-byte header followed by CpuPartitionCount handles;
 * its length must be a multiple of 8 and at least 16 bytes.
 */
typedef struct _PROCESS_ASSIGN_CPU_PARTITIONS_INFORMATION
{
    ULONG Flags; // PROCESS_ASSIGN_CPU_PARTITIONS_*
    ULONG CpuPartitionCount;
    _Field_size_(CpuPartitionCount) HANDLE CpuPartitionHandles[ANYSIZE_ARRAY];
} PROCESS_ASSIGN_CPU_PARTITIONS_INFORMATION, *PPROCESS_ASSIGN_CPU_PARTITIONS_INFORMATION;

// rev
/**
 * Output buffer returned by NtSetInformationProcess for ProcessSchedulerSharedData.
 */
typedef struct _PROCESS_SCHEDULER_SHARED_DATA_SLOT_INFORMATION
{
    HANDLE SchedulerSharedDataHandle;
} PROCESS_SCHEDULER_SHARED_DATA_SLOT_INFORMATION, *PPROCESS_SCHEDULER_SHARED_DATA_SLOT_INFORMATION;

/**
 * The PROCESS_TEB_VALUE_INFORMATION structure contains information from the Thread Environment Block (TEB) for a specific thread.
 */
typedef struct _PROCESS_TEB_VALUE_INFORMATION
{
    ULONG ThreadId; // The identifier of the thread whose TEB is being queried or modified.
    ULONG TebOffset; // The offset within the TEB where the value is located.
    ULONG_PTR Value; // The value at the specified offset in the TEB.
} PROCESS_TEB_VALUE_INFORMATION, *PPROCESS_TEB_VALUE_INFORMATION;

// rev
typedef struct _PROCESS_AVAILABLE_CPUS_INFORMATION
{
    ULONG64 ObservedSequenceNumber;
    ULONG64 SequenceNumber;
    ULONG AvailableCpusCount;
    PKAFFINITY_EX Affinity;
} PROCESS_AVAILABLE_CPUS_INFORMATION, *PPROCESS_AVAILABLE_CPUS_INFORMATION;

/**
 * The NtQueryPortInformationProcess function queries legacy process exception-port availability.
 *
 * \return LOGICAL Legacy availability result. See the build-specific constant-return behavior below.
 * \remarks The NtQueryPortInformationProcess function is a constant LOGICAL TRUE (1) stub. It does not inspect the
 * calling process exception port on recent builds; a nonzero result is therefore not proof of an installed
 * exception handler or debugger.
 */
_Kernel_entry_
NTSYSCALLAPI
LOGICAL
NTAPI
NtQueryPortInformationProcess(
    VOID
    );

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Thread information structures
//

/**
 * The THREAD_BASIC_INFORMATION structure contains basic information about the thread.
 */
typedef struct _THREAD_BASIC_INFORMATION
{
    NTSTATUS ExitStatus;        // The exit status of the thread or STATUS_PENDING when the thread has not terminated. (GetExitCodeThread)
    PTEB TebBaseAddress;        // The base address of the memory region containing the TEB structure. (NtCurrentTeb)
    CLIENT_ID ClientId;         // The process and thread identifier of the thread.
    KAFFINITY AffinityMask;     // The affinity mask of the thread. (deprecated) (SetThreadAffinityMask)
    KPRIORITY Priority;         // The current priority of the thread. (GetThreadPriority)
    KPRIORITY BasePriority;     // The current base priority of the thread determined by the thread priority and process priority class.
} THREAD_BASIC_INFORMATION, *PTHREAD_BASIC_INFORMATION;

/**
 * The THREAD_LAST_SYSCALL_INFORMATION structure contains information about the last system call made by a thread.
 */
typedef struct _THREAD_LAST_SYSCALL_INFORMATION
{
    PVOID FirstArgument;        // Pointer to the first argument of the last system call.
    USHORT SystemCallNumber;    // The system call number of the last system call made by the thread.
    ULONG64 WaitTime;           // The time spent waiting for the system call to complete, in 100-ns units.
} THREAD_LAST_SYSCALL_INFORMATION, *PTHREAD_LAST_SYSCALL_INFORMATION;

/**
 * The THREAD_CYCLE_TIME_INFORMATION structure contains information about the cycle time of a thread.
 */
typedef struct _THREAD_CYCLE_TIME_INFORMATION
{
    ULONG64 AccumulatedCycles;        // The total number of cycles accumulated by the thread.
    ULONG64 CurrentCycleCount;        // The current cycle count of the thread.
} THREAD_CYCLE_TIME_INFORMATION, *PTHREAD_CYCLE_TIME_INFORMATION;

// rev
/**
 * Extended input for ThreadIoPriority. The legacy IO_PRIORITY_HINT input is 4 bytes;
 * this input is 8 bytes. IoPriority accepts values 0 through 3. IoPriorityHigh (3)
 * requires SeIncreaseBasePriorityPrivilege. BoostThread equal to TRUE (1) also
 * boosts the thread when its current I/O priority is lower than the requested value.
 */
typedef struct _THREAD_IO_PRIORITY_INFORMATION
{
    ULONG IoPriority; // IO_PRIORITY_HINT
    BOOLEAN BoostThread;
} THREAD_IO_PRIORITY_INFORMATION, *PTHREAD_IO_PRIORITY_INFORMATION;

// rev: RtlAbPostRelease / ReleaseAllUserModeAutoBoostLockHandles
/**
 * Input for ThreadUpdateLockOwnership, reconstructed from the Windows 11 24H2 AMD64 implementation.
 * The input is 16 bytes. The low 32 bits of LockEntryIndex identify the user-mode
 * AutoBoost entry to release. Reserved must be zero. The target must be the current
 * thread and the handle must grant THREAD_SET_INFORMATION.
 */
typedef struct _THREAD_LOCK_OWNERSHIP
{
    union
    {
        ULONG64 LockEntryIndex;
        ULONG SrwLock[1]; // Legacy alias for the low 32 bits of LockEntryIndex.
    };
    ULONG Reserved;
} THREAD_LOCK_OWNERSHIP, *PTHREAD_LOCK_OWNERSHIP;

// rev: NtSetInformationThread accepts Assign (0) and Free (1) on Windows 11 24H2.
// Query (2) is not supported as a set action; NtQueryInformationThread returns PVOID.
typedef enum _THREAD_SCHEDULER_SHARED_DATA_SLOT_ACTION
{
    SchedulerSharedSlotAssign,
    SchedulerSharedSlotFree,
    SchedulerSharedSlotQuery
} THREAD_SCHEDULER_SHARED_DATA_SLOT_ACTION;

typedef struct _THREAD_SCHEDULER_SHARED_DATA_SLOT_INFORMATION
{
    THREAD_SCHEDULER_SHARED_DATA_SLOT_ACTION Action;
    PVOID SchedulerSharedDataHandle;
    PVOID Slot;
} THREAD_SCHEDULER_SHARED_DATA_SLOT_INFORMATION, *PTHREAD_SCHEDULER_SHARED_DATA_SLOT_INFORMATION;

typedef struct _THREAD_TEB_INFORMATION
{
    _Inout_bytecount_(BytesToRead) PVOID TebInformation; // Buffer to write data into.
    _In_ ULONG TebOffset;                                // Offset in TEB to begin reading from.
    _In_ ULONG BytesToRead;                              // Number of bytes to read.
} THREAD_TEB_INFORMATION, *PTHREAD_TEB_INFORMATION;

/**
 * The COUNTER_READING structure is used to store individual counter data from a hardware counter.
 *
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-hardware_counter_data
 */
typedef struct _COUNTER_READING
{
    HARDWARE_COUNTER_TYPE Type;     // Specifies the type of hardware counter data collected.
    ULONG Index;                    // An identifier for the specific counter.
    ULONG64 Start;                  // The initial value of the counter when measurement started.
    ULONG64 Total;                  // The accumulated value of the counter over the measurement period.
} COUNTER_READING, *PCOUNTER_READING;

#ifndef THREAD_PERFORMANCE_DATA_VERSION
#define THREAD_PERFORMANCE_DATA_VERSION 1
#endif

/**
 * The THREAD_PERFORMANCE_DATA structure aggregates various performance metrics for a thread.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-performance_data
 */
_Struct_size_bytes_(Size)
typedef struct _THREAD_PERFORMANCE_DATA
{
    USHORT Size;                                    // The size of the structure.
    USHORT Version;                                 // The version of the structure. Must be set to \ref THREAD_PERFORMANCE_DATA_VERSION.
    PROCESSOR_NUMBER ProcessorNumber;               // The processor number that identifies where the thread is running.
    ULONG ContextSwitches;                          // The number of context switches that occurred from the time profiling was enabled.
    ULONG HwCountersCount;                          // The number of array elements in the HwCounters array that contain hardware counter data.
    ULONG64 UpdateCount;                            // The number of times that the read operation read the data to ensure a consistent snapshot of the data.
    ULONG64 WaitReasonBitMap;                       // A bitmask of \ref KWAIT_REASON that identifies the reasons for the context switches that occurred since the last time the data was read.
    ULONG64 HardwareCounters;                       // A bitmask of hardware counters used to collect counter data.
    COUNTER_READING CycleTime;                      // The cycle time of the thread (excludes the time spent interrupted) from the time profiling was enabled.
    COUNTER_READING HwCounters[MAX_HW_COUNTERS];    // The \ref COUNTER_READING structure that contains hardware counter data.
} THREAD_PERFORMANCE_DATA, *PTHREAD_PERFORMANCE_DATA;

#ifndef THREAD_PROFILING_FLAG_DISPATCH
#define THREAD_PROFILING_FLAG_DISPATCH 0x00000001
#endif

#ifndef THREAD_PROFILING_FLAG_HARDWARE_COUNTERS
#define THREAD_PROFILING_FLAG_HARDWARE_COUNTERS 0x00000002
#endif

/**
 * The THREAD_PROFILING_INFORMATION structure contains profiling information and references to performance data.
 *
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-readthreadprofilingdata
 */
typedef struct _THREAD_PROFILING_INFORMATION
{
    // To receive hardware performance counter data, set this parameter to a bitmask that identifies the hardware counters to collect.
    // You can specify up to 16 performance counters. Each bit relates directly to the zero-based hardware counter index for the hardware
    // performance counters that you configured. Set to zero if you are not collecting hardware counter data.
    // If you set a bit for a hardware counter that has not been configured, the counter value that is read for that counter is zero.
    ULONG64 HardwareCounters;
    // To receive thread profiling data such as context switch count, set this parameter to \ref THREAD_PROFILING_FLAG_DISPATCH.
    ULONG Flags;
    // Enable or disable thread profiling on the specified thread.
    ULONG Enable;
    // The PERFORMANCE_DATA structure that contains thread profiling and hardware counter data.
    PTHREAD_PERFORMANCE_DATA PerformanceData;
} THREAD_PROFILING_INFORMATION, *PTHREAD_PROFILING_INFORMATION;

typedef struct _RTL_UMS_CONTEXT
{
    SINGLE_LIST_ENTRY Link;
    CONTEXT Context;
    PVOID Teb;
    PVOID UserContext;
    union
    {
        struct
        {
            volatile ULONG ScheduledThread : 1;
            volatile ULONG Suspended : 1;
            volatile ULONG VolatileContext : 1;
            volatile ULONG Terminated : 1;
            volatile ULONG DebugActive : 1;
            volatile ULONG RunningOnSelfThread : 1;
            volatile ULONG DenyRunningOnSelfThread : 1;
        };
        volatile LONG Flags;
    };
    union
    {
        struct
        {
            volatile ULONG64 KernelUpdateLock : 2;
            volatile ULONG64 PrimaryClientID : 62;
        };
        volatile ULONG64 ContextLock;
    };
    struct _RTL_UMS_CONTEXT* PrimaryUmsContext;
    ULONG SwitchCount;
    ULONG KernelYieldCount;
    ULONG MixedYieldCount;
    ULONG YieldCount;
} RTL_UMS_CONTEXT, *PRTL_UMS_CONTEXT;

typedef enum _THREAD_UMS_INFORMATION_COMMAND
{
    UmsInformationCommandInvalid,
    UmsInformationCommandAttach,
    UmsInformationCommandDetach,
    UmsInformationCommandQuery
} THREAD_UMS_INFORMATION_COMMAND;

typedef struct _RTL_UMS_COMPLETION_LIST
{
    PSINGLE_LIST_ENTRY ThreadListHead;
    PVOID CompletionEvent;
    ULONG CompletionFlags;
    SINGLE_LIST_ENTRY InternalListHead;
} RTL_UMS_COMPLETION_LIST, *PRTL_UMS_COMPLETION_LIST;

typedef struct _THREAD_UMS_INFORMATION
{
    THREAD_UMS_INFORMATION_COMMAND Command;
    union
    {
        PRTL_UMS_COMPLETION_LIST CompletionList;
        ULONG Flags;
        struct
        {
            ULONG IsUmsSchedulerThread : 1;
            ULONG IsUmsWorkerThread : 1;
            ULONG SpareBits : 30;
        };
    };
    PRTL_UMS_CONTEXT UmsContext;
} THREAD_UMS_INFORMATION, *PTHREAD_UMS_INFORMATION;

/**
 * The THREAD_NAME_INFORMATION structure assigns a description to a thread.
 * \remarks The handle must have THREAD_SET_LIMITED_INFORMATION access.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreaddescription
 */
typedef struct _THREAD_NAME_INFORMATION
{
    UNICODE_STRING ThreadName;
} THREAD_NAME_INFORMATION, *PTHREAD_NAME_INFORMATION;

typedef struct _ALPC_WORK_ON_BEHALF_TICKET
{
    ULONG ThreadId;
    ULONG ThreadCreationTimeLow;
} ALPC_WORK_ON_BEHALF_TICKET, *PALPC_WORK_ON_BEHALF_TICKET;

typedef struct _RTL_WORK_ON_BEHALF_TICKET_EX
{
    ALPC_WORK_ON_BEHALF_TICKET Ticket;
    union
    {
        ULONG Flags;
        struct
        {
            ULONG CurrentThread : 1;
            ULONG Reserved1 : 31;
        };
    };
    ULONG Reserved2;
} RTL_WORK_ON_BEHALF_TICKET_EX, *PRTL_WORK_ON_BEHALF_TICKET_EX;

// private
/**
 * Identifies the information queried by NtManageWobTicket.
 */
typedef enum _WOB_INFORMATION_CLASS
{
    WobInfoClassQueryQos, // q: WOB_INFORMATION_QOS_LEVEL
    WobInfoClassQueryCpuPriority, // q: WOB_INFORMATION_PRIORITY
    WobInfoClassMax
} WOB_INFORMATION_CLASS, *PWOB_INFORMATION_CLASS;

// private
/**
 * An opaque work-on-behalf ticket. The value has the layout of ALPC_WORK_ON_BEHALF_TICKET.
 */
typedef struct _PS_WOB_TICKET
{
    ULONG64 Value;
} PS_WOB_TICKET, *PPS_WOB_TICKET;

// private
typedef enum _PS_QOS_LEVEL
{
    PsQosLevelHigh,
    PsQosLevelMedium,
    PsQosLevelLow,
    PsQosLevelMedia,
    PsQosLevelDeadline,
    PsQosLevelEco,
    PsQosLevelUtility,
    PsQosLevelMax
} PS_QOS_LEVEL, *PPS_QOS_LEVEL;

#define WOB_INFORMATION_QOS_LEVEL_VERSION 1 // rev

// private
/**
 * The scheduling QoS of the thread that a work-on-behalf ticket identifies.
 */
typedef struct _WOB_INFORMATION_QOS_LEVEL
{
    _In_ ULONG Version; // WOB_INFORMATION_QOS_LEVEL_VERSION
    _Out_ PS_QOS_LEVEL QosLevel;
    _In_ PS_WOB_TICKET Ticket;
} WOB_INFORMATION_QOS_LEVEL, *PWOB_INFORMATION_QOS_LEVEL;

// private
/**
 * The priority of the thread that a work-on-behalf ticket identifies.
 */
typedef struct _WOB_INFORMATION_PRIORITY
{
    _In_ PS_WOB_TICKET Ticket;
    _Out_ KPRIORITY Priority;
} WOB_INFORMATION_PRIORITY, *PWOB_INFORMATION_PRIORITY;

#if (PHNT_VERSION >= PHNT_WINDOWS_11_26H1)
// rev
/**
 * Queries the thread that a work-on-behalf ticket identifies.
 *
 * \param WobInformationClass The type of information to query.
 * \param WobInformation A buffer that supplies the ticket and receives the information.
 * \param WobInformationLength The size of the buffer, at least 16 bytes.
 * \param ReturnLength Optional pointer that receives the size of the information.
 * \return NTSTATUS Successful or errant status.
 * \remarks Later 24H2 servicing builds also have this service.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtManageWobTicket(
    _In_ WOB_INFORMATION_CLASS WobInformationClass,
    _Inout_updates_bytes_(WobInformationLength) PVOID WobInformation,
    _In_ ULONG WobInformationLength,
    _Out_opt_ PULONG ReturnLength
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_11_26H1)

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * The SUBSYSTEM_INFORMATION_TYPE enumeration specifies the subsystem type of a process or thread.
 *
 * - SubsystemInformationTypeWin32: An ordinary process or thread. This is the default when no other type applies.
 * - SubsystemInformationTypeWSL: A Pico process (WSL 1). The kernel returns the type registered by the Pico provider.
 *   WSL 2 runs in a virtual machine, so its Linux processes are not visible here.
 * - SubsystemInformationTypeNtBasic: A basic process, created with PsAttributeBasicProcess. The kernel uses
 *   basicprocess\\bpdll.dll as its runtime DLL and checks for this type first.
 * - SubSystemInformationTypeTrustedApp: A trusted app. Trusted apps are a secure process type, marked by the
 *   TrustedApp flag beside SecureProcess in the kernel process flags.
 * \remarks NtQueryInformationProcess and NtQueryInformationThread do not return SubSystemInformationTypeTrustedApp on build 29728.
 */
typedef enum _SUBSYSTEM_INFORMATION_TYPE
{
    SubsystemInformationTypeWin32,
    SubsystemInformationTypeWSL,
    SubsystemInformationTypeNtBasic, // since 27H2
    SubSystemInformationTypeTrustedApp, // since 27H2
    MaxSubsystemInformationType
} SUBSYSTEM_INFORMATION_TYPE;
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

typedef enum _THREAD_WORKLOAD_CLASS
{
    ThreadWorkloadClassDefault,
    ThreadWorkloadClassGraphics,
    MaxThreadWorkloadClass
} THREAD_WORKLOAD_CLASS;

#if defined(_ARM64_)

#define CONTEXT_ARM   0x00200000L

#define CONTEXT_ARM_CONTROL (CONTEXT_ARM | 0x1L)
#define CONTEXT_ARM_INTEGER (CONTEXT_ARM | 0x2L)
#define CONTEXT_ARM_FLOATING_POINT  (CONTEXT_ARM | 0x4L)
#define CONTEXT_ARM_DEBUG_REGISTERS (CONTEXT_ARM | 0x8L)
#define CONTEXT_ARM_FULL (CONTEXT_ARM_CONTROL | CONTEXT_ARM_INTEGER | CONTEXT_ARM_FLOATING_POINT)
#define CONTEXT_ARM_ALL (CONTEXT_ARM_CONTROL | CONTEXT_ARM_INTEGER | CONTEXT_ARM_FLOATING_POINT | CONTEXT_ARM_DEBUG_REGISTERS)

#define ARM_MAX_BREAKPOINTS     8
#define ARM_MAX_WATCHPOINTS     1

typedef struct _ARM_NT_NEON128 {
    ULONGLONG Low;
    LONGLONG High;
} ARM_NT_NEON128, *PARM_NT_NEON128;

typedef struct DECLSPEC_ALIGN(8) DECLSPEC_NOINITALL _ARM_NT_CONTEXT {

    //
    // Control flags.
    //

    ULONG ContextFlags;

    //
    // Integer registers
    //

    ULONG R0;
    ULONG R1;
    ULONG R2;
    ULONG R3;
    ULONG R4;
    ULONG R5;
    ULONG R6;
    ULONG R7;
    ULONG R8;
    ULONG R9;
    ULONG R10;
    ULONG R11;
    ULONG R12;

    //
    // Control Registers
    //

    ULONG Sp;
    ULONG Lr;
    ULONG Pc;
    ULONG Cpsr;

    //
    // Floating Point/NEON Registers
    //

    ULONG Fpscr;
    ULONG Padding;
    union {
        ARM_NT_NEON128 Q[16];
        ULONGLONG D[32];
        ULONG S[32];
    } DUMMYUNIONNAME;

    //
    // Debug registers
    //

    ULONG Bvr[ARM_MAX_BREAKPOINTS];
    ULONG Bcr[ARM_MAX_BREAKPOINTS];
    ULONG Wvr[ARM_MAX_WATCHPOINTS];
    ULONG Wcr[ARM_MAX_WATCHPOINTS];

    ULONG Padding2[2];

} ARM_NT_CONTEXT, *PARM_NT_CONTEXT;

#endif // _ARM64_

// private
typedef struct _THREAD_INDEX_INFORMATION
{
    ULONG Index;
    ULONG Sequence;
} THREAD_INDEX_INFORMATION, *PTHREAD_INDEX_INFORMATION;

// rev
/**
 * The THREAD_SUSPEND_COUNT_INFORMATION structure contains the suspend count of a thread.
 *
 * \remarks The structure and member names are inferred.
 */
typedef struct _THREAD_SUSPEND_COUNT_INFORMATION
{
    ULONG SuspendCount;
} THREAD_SUSPEND_COUNT_INFORMATION, *PTHREAD_SUSPEND_COUNT_INFORMATION;

// rev
/**
 * The THREAD_CONTAINER_ID_INFORMATION structure contains the effective container identifier of the current thread.
 *
 * \remarks The structure and member names are inferred. The thread handle must be NtCurrentThread.
 */
typedef struct _THREAD_CONTAINER_ID_INFORMATION
{
    GUID ContainerId;
} THREAD_CONTAINER_ID_INFORMATION, *PTHREAD_CONTAINER_ID_INFORMATION;

// rev
/**
 * The THREAD_DYNAMIC_CODE_POLICY_INFORMATION structure contains the dynamic code policy opt-out state of a thread.
 *
 * \remarks The structure name is inferred. When setting the policy, the thread handle must be NtCurrentThread and the
 * value must be 0 or 1. A value of 1 requires a process created with the dynamic code policy that allows thread opt-out.
 */
typedef struct _THREAD_DYNAMIC_CODE_POLICY_INFORMATION
{
    ULONG DisableDynamicCodeOptOut;
} THREAD_DYNAMIC_CODE_POLICY_INFORMATION, *PTHREAD_DYNAMIC_CODE_POLICY_INFORMATION;

// rev
/**
 * The THREAD_DBGK_WER_REPORT_ACTIVE_INFORMATION structure specifies whether a user-mode error report is active for a thread.
 *
 * \remarks The structure name is inferred. Any nonzero value sets the thread flag and zero clears it.
 */
typedef struct _THREAD_DBGK_WER_REPORT_ACTIVE_INFORMATION
{
    ULONG DbgWerUserReportActive;
} THREAD_DBGK_WER_REPORT_ACTIVE_INFORMATION, *PTHREAD_DBGK_WER_REPORT_ACTIVE_INFORMATION;

// rev
/**
 * The THREAD_HARDWARE_FEEDBACK_CLASS_INFORMATION structure contains the hardware feedback class of a thread.
 *
 * \remarks The structure and member names are inferred. Setting the class requires a value less than the workload class
 * count and overrides the class reported by the hardware. Queries and sets return STATUS_NOT_SUPPORTED when the
 * ThreadWorkloadClassIndex_TestApi feature is disabled.
 */
typedef struct _THREAD_HARDWARE_FEEDBACK_CLASS_INFORMATION
{
    ULONG HardwareFeedbackClass;
} THREAD_HARDWARE_FEEDBACK_CLASS_INFORMATION, *PTHREAD_HARDWARE_FEEDBACK_CLASS_INFORMATION;

//
// Processes
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)

/**
 * Creates a new process.
 *
 * \param ProcessHandle A pointer to a handle that receives the process object handle.
 * \param DesiredAccess The access rights desired for the process object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new process.
 * \param ParentProcess A handle to the parent process.
 * \param InheritObjectTable If TRUE, the new process inherits the object table of the parent process.
 * \param SectionHandle Optional. A handle to a section object to be used for the new process.
 * \param DebugPort Optional. A handle to a debug port to be used for the new process.
 * \param TokenHandle Optional. A handle to an access token to be used for the new process.
 * \return NTSTATUS Successful or errant status.
 * \remarks Legacy process-object creation does not also return an initial thread. The wrapper translates
 * InheritObjectTable into creation flag 0x4 and forwards to NtCreateProcessEx. A NULL ParentProcess is
 * rejected with STATUS_INVALID_PARAMETER. Use NtCreateUserProcess for the combined process/initial-thread
 * contract; creating a process object alone does not establish loader initialization.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateProcess(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ParentProcess,
    _In_ BOOLEAN InheritObjectTable,
    _In_opt_ HANDLE SectionHandle,
    _In_opt_ HANDLE DebugPort,
    _In_opt_ HANDLE TokenHandle
    );

typedef enum _PROCESS_CREATE_FLAGS_EX
{
    PROCESS_CREATE_FLAGS_NONE                             = 0x00000000,
    PROCESS_CREATE_FLAGS_BREAKAWAY                        = 0x00000001, // NtCreateProcessEx & NtCreateUserProcess
    PROCESS_CREATE_FLAGS_NO_DEBUG_INHERIT                 = 0x00000002, // NtCreateProcessEx & NtCreateUserProcess
    PROCESS_CREATE_FLAGS_INHERIT_HANDLES                  = 0x00000004, // NtCreateProcessEx & NtCreateUserProcess

    // NtCreateProcessEx only (kernel-mode or elevated)
    PROCESS_CREATE_FLAGS_OVERRIDE_ADDRESS_SPACE           = 0x00000008,
    PROCESS_CREATE_FLAGS_LARGE_PAGES                      = 0x00000010,  // Requires SeLockMemoryPrivilege
    PROCESS_CREATE_FLAGS_LARGE_PAGE_SYSTEM_DLL            = 0x00000020,  // Requires SeLockMemoryPrivilege

    // Protected/Session
    PROCESS_CREATE_FLAGS_PROTECTED_PROCESS                = 0x00000040,  // NtCreateUserProcess only
    PROCESS_CREATE_FLAGS_CREATE_SESSION                   = 0x00000080,  // Requires SeLoadDriverPrivilege

    // Inheritance & Suspension
    PROCESS_CREATE_FLAGS_INHERIT_FROM_PARENT              = 0x00000100,
    PROCESS_CREATE_FLAGS_CREATE_SUSPENDED                 = 0x00000200,
    PROCESS_CREATE_FLAGS_FORCE_BREAKAWAY                  = 0x00000400,  // Requires SeTcbPrivilege

    // Minimal/Clone
    PROCESS_CREATE_FLAGS_MINIMAL_PROCESS                  = 0x00000800,  // NtCreateProcessEx only
    PROCESS_CREATE_FLAGS_RELEASE_SECTION                  = 0x00001000,
    PROCESS_CREATE_FLAGS_CLONE_MINIMAL                    = 0x00002000,  // NtCreateProcessEx only
    PROCESS_CREATE_FLAGS_CLONE_MINIMAL_REDUCED_COMMIT     = 0x00004000,  // NtCreateProcessEx only

    // Auxiliary/Store
    PROCESS_CREATE_FLAGS_AUXILIARY_PROCESS                = 0x00008000,  // Requires SeTcbPrivilege
    PROCESS_CREATE_FLAGS_CREATE_STORE                     = 0x00020000,  // AppContainer
    PROCESS_CREATE_FLAGS_USE_PROTECTED_ENVIRONMENT        = 0x00040000,  // AppContainer

    // Modern additions (Win10/11)
    PROCESS_CREATE_FLAGS_IMAGE_EXPANSION_MITIGATION_DISABLE= 0x00080000,
    PROCESS_CREATE_FLAGS_PARTITION_CREATE_SLAB_IDENTITY   = 0x00400000,  // Requires SeLockMemoryPrivilege
} PROCESS_CREATE_FLAGS_EX;

// begin_rev
#define PROCESS_CREATE_FLAGS_NONE 0x00000000
#define PROCESS_CREATE_FLAGS_BREAKAWAY 0x00000001                               // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_NO_DEBUG_INHERIT 0x00000002                        // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_INHERIT_HANDLES 0x00000004                         // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_OVERRIDE_ADDRESS_SPACE 0x00000008                  // NtCreateProcessEx only
#define PROCESS_CREATE_FLAGS_LARGE_PAGES 0x00000010                             // NtCreateProcessEx only (requires SeLockMemoryPrivilege)
#define PROCESS_CREATE_FLAGS_LARGE_PAGE_SYSTEM_DLL 0x00000020                   // NtCreateProcessEx only (requires SeLockMemoryPrivilege)
#define PROCESS_CREATE_FLAGS_PROTECTED_PROCESS 0x00000040                       // NtCreateUserProcess only
#define PROCESS_CREATE_FLAGS_CREATE_SESSION 0x00000080                          // NtCreateProcessEx & NtCreateUserProcess (requires SeLoadDriverPrivilege)
#define PROCESS_CREATE_FLAGS_INHERIT_FROM_PARENT 0x00000100                     // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_CREATE_SUSPENDED 0x00000200                        // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_FORCE_BREAKAWAY 0x00000400                         // NtCreateProcessEx & NtCreateUserProcess (requires SeTcbPrivilege)
#define PROCESS_CREATE_FLAGS_MINIMAL_PROCESS 0x00000800                         // NtCreateProcessEx only
#define PROCESS_CREATE_FLAGS_RELEASE_SECTION 0x00001000                         // NtCreateProcessEx & NtCreateUserProcess
#define PROCESS_CREATE_FLAGS_CLONE_MINIMAL 0x00002000                           // NtCreateProcessEx only
#define PROCESS_CREATE_FLAGS_CLONE_MINIMAL_REDUCED_COMMIT 0x00004000
#define PROCESS_CREATE_FLAGS_AUXILIARY_PROCESS 0x00008000                       // NtCreateProcessEx & NtCreateUserProcess (requires SeTcbPrivilege)
#define PROCESS_CREATE_FLAGS_CREATE_STORE 0x00020000                            // NtCreateProcessEx & NtCreateUserProcess // AppContainer
#define PROCESS_CREATE_FLAGS_USE_PROTECTED_ENVIRONMENT 0x00040000               // NtCreateProcessEx & NtCreateUserProcess // AppContainer
#define PROCESS_CREATE_FLAGS_IMAGE_EXPANSION_MITIGATION_DISABLE 0x00080000
#define PROCESS_CREATE_FLAGS_PARTITION_CREATE_SLAB_IDENTITY 0x00400000          // NtCreateProcessEx & NtCreateUserProcess (requires SeLockMemoryPrivilege)
// end_rev

/**
 * Creates a new process with extended options.
 *
 * \param ProcessHandle A pointer to a handle that receives the process object handle.
 * \param DesiredAccess The access rights desired for the process object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new process.
 * \param ParentProcess A handle to the parent process.
 * \param Flags Flags that control the creation of the process. These flags are defined as PROCESS_CREATE_FLAGS_*.
 * \param SectionHandle Optional. A handle to a section object to be used for the new process.
 * \param DebugPort Optional. A handle to a debug port to be used for the new process.
 * \param TokenHandle Optional. A handle to an access token to be used for the new process.
 * \param Reserved Reserved for future use. Must be zero.
 * \return NTSTATUS Successful or errant status.
 * \remarks The wrapper requires a non-NULL ParentProcess and forwards the creation arguments to
 * PspCreateProcess. Its abbreviated inferred helper signature does not remove the section, debug, token or
 * final scalar arguments from this ABI. A successful output is an owned process handle, not a ready-to-run
 * thread; close it with NtClose.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateProcessEx(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ParentProcess,
    _In_ ULONG Flags, // PROCESS_CREATE_FLAGS_*
    _In_opt_ HANDLE SectionHandle,
    _In_opt_ HANDLE DebugPort,
    _In_opt_ HANDLE TokenHandle,
    _Reserved_ ULONG Reserved // JobMemberLevel
    );

/**
 * Opens an existing process object.
 *
 * \param ProcessHandle A pointer to a handle that receives the process object handle.
 * \param DesiredAccess The access rights desired for the process object.
 * \param ObjectAttributes A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new process.
 * \param ClientId Optional. A pointer to a CLIENT_ID structure that specifies the client ID of the process to be opened.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/nf-ntddk-ntopenprocess
 * \remarks Opens an existing process through PsOpenProcess, with access and protection checks rather than creating one.
 * CLIENT_ID identifiers are not handles. Initialize ObjectAttributes even when selecting a process by
 * ClientId, and close the returned handle with NtClose. WoW64 captures the 32-bit CLIENT_ID and object
 * attributes into native temporaries.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenProcess(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PCLIENT_ID ClientId
    );

// private
/**
 * Identifies the payload of a PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER record.
 */
typedef enum _PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE
{
    PsOpenProcessThreadAllowedTypes = 0, // in: ULong64, mask of allowed process types (PS_OPEN_PROCESS_THREAD_ALLOWED_TYPES)
    PsOpenProcessThreadOpenedType = 1, // out: ULong64, type of the opened process (PS_OPEN_PROCESS_THREAD_OPENED_TYPE)
    PsOpenProcessThreadExtendedParameterMax
} PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE, *PPS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE;

// rev
/**
 * The PS_OPEN_PROCESS_THREAD_ALLOWED_TYPES enumeration is the mask of PsOpenProcessThreadAllowedTypes. Names are inferred.
 */
typedef _Enum_is_bitflag_ enum _PS_OPEN_PROCESS_THREAD_ALLOWED_TYPES
{
    PS_OPEN_PROCESS_THREAD_ALLOW_ORDINARY = 0x00000001, // Ordinary processes (default)
    PS_OPEN_PROCESS_THREAD_ALLOW_BASIC    = 0x00000002 // Basic processes
} PS_OPEN_PROCESS_THREAD_ALLOWED_TYPES;
DEFINE_ENUM_FLAG_OPERATORS(PS_OPEN_PROCESS_THREAD_ALLOWED_TYPES);

// rev
/**
 * The PS_OPEN_PROCESS_THREAD_OPENED_TYPE enumeration is the value of PsOpenProcessThreadOpenedType. Names are inferred.
 */
typedef enum _PS_OPEN_PROCESS_THREAD_OPENED_TYPE
{
    PsOpenProcessThreadOpenedOrdinary = 0,
    PsOpenProcessThreadOpenedBasic = 1
} PS_OPEN_PROCESS_THREAD_OPENED_TYPE;

#define PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE_BITS 8

// private
/**
 * Extended parameter record for NtOpenProcessEx and NtOpenThreadEx.
 * \remarks The record is 16 bytes. Build 29728 validates PsOpenProcessThreadAllowedTypes but does not otherwise use it.
 */
typedef struct DECLSPEC_ALIGN(8) _PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER
{
    struct
    {
        ULONG64 Type : PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE_BITS;
        ULONG64 Reserved : 64 - PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER_TYPE_BITS;
    };

    union
    {
        ULONG64 ULong64;
        PVOID Pointer;
        SIZE_T Size;
        HANDLE Handle;
        ULONG ULong;
        BOOLEAN Boolean;
    };
} PS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER, *PPS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER;

#if (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)
// rev
/**
 * Opens an existing process object, with extended parameters.
 *
 * \param ProcessHandle A pointer to a handle that receives the process object handle.
 * \param DesiredAccess The access rights desired for the process object.
 * \param ObjectAttributes A pointer to an OBJECT_ATTRIBUTES structure. ObjectName must be NULL.
 * \param ClientId A pointer to a CLIENT_ID structure that identifies the process to be opened.
 * \param ExtendedParameters Optional array of extended parameters. Each type can appear once.
 * \param ExtendedParameterCount The number of elements in ExtendedParameters.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenProcessEx(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PCLIENT_ID ClientId,
    _Inout_updates_opt_(ExtendedParameterCount) PPS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER ExtendedParameters,
    _In_ SIZE_T ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)

/**
 * Terminates the specified process.
 *
 * \param ProcessHandle Optional. A handle to the process to be terminated. If this parameter is NULL, the calling process is terminated.
 * \param ExitStatus The exit status to be used by the process and the process's termination status.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntddk/nf-ntddk-zwterminateprocess
 * \remarks Requests termination using PROCESS_TERMINATE access (0x1); a successful request is not a substitute for
 * waiting on a SYNCHRONIZE-capable process handle when completion matters. NULL is a special current-process
 * path, not an innocuous invalid-handle probe. Do not use this routine as ordinary handle cleanup; NtClose
 * releases the handle without requesting termination.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtTerminateProcess(
    _In_opt_ HANDLE ProcessHandle,
    _In_ NTSTATUS ExitStatus
    );

/**
 * Suspends the specified process.
 *
 * \param ProcessHandle A handle to the process to be suspended.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use NtCreateProcessStateChange instead.
 * \remarks Requires PROCESS_SUSPEND_RESUME (0x800) and applies process suspension through PsSuspendProcess. This is not
 * an atomic snapshot of all process state and can stop a thread while it owns a lock. Balance suspension with
 * NtResumeProcess; never suspend the process responsible for issuing the matching resume.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSuspendProcess(
    _In_ HANDLE ProcessHandle
    );

/**
 * Resumes the specified process.
 *
 * \param ProcessHandle A handle to the process to be resumed.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use NtCreateProcessStateChange instead.
 * \remarks Requires PROCESS_SUSPEND_RESUME (0x800) and uses PsMultiResumeProcess. Resuming does not prove every thread
 * is runnable: individual suspension counts, process freezing and ordinary waits are separate state. The WoW64
 * suspend path uses RtlWow64SuspendProcess, whereas this resume wrapper forwards directly.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtResumeProcess(
    _In_ HANDLE ProcessHandle
    );

/**
 * The NtQueryInformationProcess routine retrieves information about the specified process.
 *
 * \param ProcessHandle A handle to the process.
 * \param ProcessInformationClass The type of process information to be retrieved.
 * \param ProcessInformation A pointer to a buffer that receives the process information.
 * \param ProcessInformationLength The size of the buffer pointed to by the ProcessInformation parameter.
 * \param ReturnLength An optional pointer to a variable that receives the size of the data returned.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueryInformationProcess(
    _In_ HANDLE ProcessHandle,
    _In_ PROCESSINFOCLASS ProcessInformationClass,
    _Out_writes_bytes_(ProcessInformationLength) PVOID ProcessInformation,
    _In_ ULONG ProcessInformationLength,
    _Out_opt_ PULONG ReturnLength
    );

// rev
/**
 * The NtWow64QueryInformationProcess64 routine retrieves information about the specified process.
 *
 * \param ProcessHandle A handle to the process.
 * \param ProcessInformationClass The type of process information to be retrieved.
 * \param ProcessInformation A pointer to a buffer that receives the process information.
 * \param ProcessInformationLength The size of the buffer pointed to by the ProcessInformation parameter.
 * \param ReturnLength An optional pointer to a variable that receives the size of the data returned.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
NtWow64QueryInformationProcess64(
    _In_ HANDLE ProcessHandle,
    _In_ PROCESSINFOCLASS ProcessInformationClass,
    _Out_writes_bytes_(ProcessInformationLength) PVOID ProcessInformation,
    _In_ ULONG ProcessInformationLength,
    _Out_opt_ PULONG ReturnLength
    );

/**
 * The NtSetInformationProcess routine sets information for the specified process.
 *
 * \param ProcessHandle A handle to the process.
 * \param ProcessInformationClass The type of process information to be set.
 * \param ProcessInformation A pointer to a buffer that contains the process information.
 * \param ProcessInformationLength The size of the buffer pointed to by the ProcessInformation parameter.
 * \return NTSTATUS Successful or errant status.
 * \remarks The class determines the input contract and effects. ProcessPriorityBoost takes exactly 4 bytes :
 * nonzero disables dynamic priority boosting, rather than enabling it. Other Infoclass have separate
 * security, mitigation, accounting, and lifecycle requirements.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetInformationProcess(
    _In_ HANDLE ProcessHandle,
    _In_ PROCESSINFOCLASS ProcessInformationClass,
    _In_reads_bytes_(ProcessInformationLength) PVOID ProcessInformation,
    _In_ ULONG ProcessInformationLength
    );

/**
 * The PROCESS_GET_NEXT_FLAGS_PREVIOUS_PROCESS flag retrieves the previous process in the system.
 *
 * When calling NtGetNextProcess, this flag can be specified in the Flags parameter to indicate
 * that the function should return the previous process in the system enumeration order,
 * rather than the next process. This can be useful for iterating through processes in reverse order.
 */
#ifndef PROCESS_GET_NEXT_FLAGS_PREVIOUS_PROCESS
#define PROCESS_GET_NEXT_FLAGS_PREVIOUS_PROCESS 0x00000001
#endif

/**
 * Retrieves a handle to the next process in the system.
 *
 * \param ProcessHandle An optional handle to a process. If this parameter is NULL, the function retrieves the first process in the system.
 * \param DesiredAccess The access rights desired for the new process handle.
 * \param HandleAttributes The attributes for the new process handle.
 * \param Flags Flags that modify the behavior of the function. This can be a combination of the following flags:
 * - \ref PROCESS_GET_NEXT_FLAGS_PREVIOUS_PROCESS (0x00000001): Retrieve the previous process in the system.
 * \param NewProcessHandle A pointer to a variable that receives the handle to the next process.
 * \return NTSTATUS Successful or errant status.
 * \remarks Enumerates accessible process objects by returning a new owned handle. NULL ProcessHandle starts
 * enumeration; it does not select the current process. The only flag bit 0x1 is accepted (reverse traversal),
 * and unsupported bits return STATUS_INVALID_PARAMETER after the output is cleared. Close each returned handle;
 * keep the cursor handle alive while obtaining the next result. Access-denied candidates can be skipped, 
 * so this is not an exhaustive process census.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtGetNextProcess(
    _In_opt_ HANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG HandleAttributes,
    _In_ ULONG Flags,
    _Out_ PHANDLE NewProcessHandle
    );

/**
 * Retrieves a handle to the next thread in the system.
 *
 * \param ProcessHandle A handle to the process for enumeration of threads.
 * \param ThreadHandle An optional handle to a thread. If this parameter is NULL, the function retrieves the first thread in the process.
 * \param DesiredAccess The access rights desired for the new thread handle.
 * \param HandleAttributes The attributes for the new thread handle.
 * \param Flags Flags that modify the behavior of the function. Unused and should be zero.
 * \param NewThreadHandle A pointer to a variable that receives the handle to the next thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Enumerates threads belonging to ProcessHandle, which requires PROCESS_QUERY_INFORMATION (0x400).
 * A non-NULL ThreadHandle is a cursor and must belong to that process. Flags must be 0. Each
 * successful output is a separately owned handle with DesiredAccess; closing it is independent of closing the
 * cursor and process handles.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtGetNextThread(
    _In_ HANDLE ProcessHandle,
    _In_opt_ HANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG HandleAttributes,
    _In_opt_ _Reserved_ ULONG Flags,
    _Out_ PHANDLE NewThreadHandle
    );

#endif // PHNT_MODE != PHNT_MODE_KERNEL

#define STATECHANGE_SET_ATTRIBUTES 0x0001

typedef enum _PROCESS_STATE_CHANGE_TYPE
{
    ProcessStateChangeSuspend,
    ProcessStateChangeResume,
    ProcessStateChangeMax,
} PROCESS_STATE_CHANGE_TYPE, *PPROCESS_STATE_CHANGE_TYPE;

#if (PHNT_VERSION >= PHNT_WINDOWS_11)
/**
 * Creates a state change handle for changing the suspension state of a process.
 *
 * \param ProcessStateChangeHandle A pointer to a variable that receives the handle.
 * \param DesiredAccess The access rights desired for the handle.
 * \param ObjectAttributes Optional attributes for the handle.
 * \param ProcessHandle A handle to the process.
 * \param Reserved Reserved for future use.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates a state-change object bound to one process; creation itself does not suspend it. The process handle
 * requires PROCESS_SET_INFORMATION (0x200), while transitions separately require PROCESS_SUSPEND_RESUME
 * (0x800). Reserved must be 0. Close the returned state-change handle with NtClose; destruction balances
 * outstanding freezes recorded by that object.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateProcessStateChange(
    _Out_ PHANDLE ProcessStateChangeHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ProcessHandle,
    _In_opt_ _Reserved_ ULONG Reserved
    );

/**
 * Changes the suspension state of a process.
 *
 * \param ProcessStateChangeHandle A handle to the process state change object.
 * \param ProcessHandle A handle to the process.
 * \param StateChangeType The type of state change.
 * \param ExtendedInformation Optional extended information.
 * \param ExtendedInformationLength The length of the extended information.
 * \param Reserved Reserved for future use.
 * \return NTSTATUS Successful or errant status.
 * \remarks The state-change object and ProcessHandle must refer to the same process. State-change access is 0x1;
 * suspend/resume transitions require PROCESS_SUSPEND_RESUME (0x800). The Infoclass are 0 (suspend) and 1 (resume),
 * ExtendedInformation must be NULL, its length 0, and Reserved 0. Resume without an outstanding freeze owned 
 * by this state object returns STATUS_INVALID_PARAMETER.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtChangeProcessState(
    _In_ HANDLE ProcessStateChangeHandle,
    _In_ HANDLE ProcessHandle,
    _In_ PROCESS_STATE_CHANGE_TYPE StateChangeType,
    _In_opt_ _Reserved_ PVOID ExtendedInformation,
    _In_opt_ _Reserved_ SIZE_T ExtendedInformationLength,
    _In_opt_ _Reserved_ ULONG Reserved
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_11

#if (PHNT_VERSION >= PHNT_WINDOWS_11)
/**
 * Creates a state change handle for changing the suspension state of a thread.
 *
 * \param ThreadStateChangeHandle A pointer to a variable that receives the handle.
 * \param DesiredAccess The access rights desired for the handle.
 * \param ObjectAttributes Optional attributes for the handle.
 * \param ThreadHandle A handle to the thread.
 * \param Reserved Reserved for future use.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates an owned state-change object bound to one thread; it does not suspend the thread on creation. The
 * thread handle requires THREAD_SET_INFORMATION (0x20) here, distinct from THREAD_SUSPEND_RESUME (0x2)
 * required for transitions. Reserved must be 0. Destruction resumes outstanding suspensions tracked by this
 * object, not unrelated ordinary suspend counts.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateThreadStateChange(
    _Out_ PHANDLE ThreadStateChangeHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ThreadHandle,
    _In_opt_ _Reserved_ ULONG Reserved
    );

typedef enum _THREAD_STATE_CHANGE_TYPE
{
    ThreadStateChangeSuspend,
    ThreadStateChangeResume,
    ThreadStateChangeMax,
} THREAD_STATE_CHANGE_TYPE, *PTHREAD_STATE_CHANGE_TYPE;

// private
/**
 * Identifies the payload of a SUSPEND_THREAD_EXTENDED_PARAMETER record.
 */
typedef enum _SUSPEND_THREAD_EXTENDED_PARAMETER_TYPE
{
    SuspendThreadExtendedParameterInvalidType = 0,
    SuspendThreadExtendedParameterTimeout = 1, // Long64, LARGE_INTEGER timeout stored inline
    SuspendThreadExtendedParameterMax
} SUSPEND_THREAD_EXTENDED_PARAMETER_TYPE, *PSUSPEND_THREAD_EXTENDED_PARAMETER_TYPE;

#define SUSPEND_THREAD_EXTENDED_PARAMETER_TYPE_BITS 8

// private
/**
 * Extended parameter record for suspending a thread with NtChangeThreadState.
 * \remarks The record is 16 bytes. Reserved must be zero and each type can appear once.
 */
typedef struct DECLSPEC_ALIGN(8) _SUSPEND_THREAD_EXTENDED_PARAMETER
{
    struct
    {
        ULONG64 Type : SUSPEND_THREAD_EXTENDED_PARAMETER_TYPE_BITS;
        ULONG64 Reserved : 64 - SUSPEND_THREAD_EXTENDED_PARAMETER_TYPE_BITS;
    };

    union
    {
        LONG64 Long64;
        ULONG64 ULong64;
        PVOID Pointer;
        SIZE_T Size;
        HANDLE Handle;
        ULONG ULong;
    };
} SUSPEND_THREAD_EXTENDED_PARAMETER, *PSUSPEND_THREAD_EXTENDED_PARAMETER;

/**
 * Changes the suspension state of a thread.
 *
 * \param ThreadStateChangeHandle A handle to the thread state change object.
 * \param ThreadHandle A handle to the thread.
 * \param StateChangeType The type of state change.
 * \param ExtendedInformation Optional array of SUSPEND_THREAD_EXTENDED_PARAMETER records.
 * \param ExtendedInformationLength The length of the array, in bytes. Must be a multiple of 16.
 * \param Flags Suspension flags. A timeout record requires bit 0x1. Use zero for the basic contract; nonzero support is feature-dependent.
 * \return NTSTATUS Successful or errant status.
 * \remarks The state object must match ThreadHandle and grant access 0x1; ordinary transitions require
 * THREAD_SUSPEND_RESUME (0x2). Resume without a suspension tracked by this object returns
 * STATUS_INVALID_PARAMETER. Flags is consumed, not reserved: the feature-gated suspend path accepts bit 0x1 and 
 * parses 16-byte extended records, while other paths require zero. Use NULL/0/0 for the established basic contract; 
 * feature availability and extended-record semantics require separate validation.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtChangeThreadState(
    _In_ HANDLE ThreadStateChangeHandle,
    _In_ HANDLE ThreadHandle,
    _In_ THREAD_STATE_CHANGE_TYPE StateChangeType,
    _In_reads_bytes_opt_(ExtendedInformationLength) PSUSPEND_THREAD_EXTENDED_PARAMETER ExtendedInformation,
    _In_opt_ SIZE_T ExtendedInformationLength,
    _In_ ULONG Flags
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_11

//
// Threads
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)
/**
 * Creates a new thread in the specified process.
 *
 * \param ThreadHandle A pointer to a handle that receives the thread object handle.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \param ProcessHandle A handle to the process in which the thread is to be created.
 * \param ClientId A pointer to a CLIENT_ID structure that receives the client ID of the new thread.
 * \param ThreadContext A pointer to a CONTEXT structure that specifies the initial context of the new thread.
 * \param InitialTeb A pointer to an INITIAL_TEB structure that specifies the initial stack limits of the new thread.
 * \param CreateSuspended If TRUE, the thread is created in a suspended state.
 * \return NTSTATUS Successful or errant status.
 * \remarks Legacy creation consumes a caller-prepared architecture-specific CONTEXT and INITIAL_TEB rather than a
 * start-routine argument. The native user path checks 16-byte CONTEXT alignment and captures stack state
 * before PspCreateThread. WoW64 uses Wow64NtCreateThread and its own context conversion. Do not substitute the
 * NtCreateThreadEx parameter model or assume a context captured from a running thread is a valid initial stack/context pair.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateThread(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ProcessHandle,
    _Out_ PCLIENT_ID ClientId,
    _In_ PCONTEXT ThreadContext,
    _In_ PINITIAL_TEB InitialTeb,
    _In_ BOOLEAN CreateSuspended
    );

/**
 * Opens an existing thread object.
 *
 * \param ThreadHandle A pointer to a handle that receives the thread object handle.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \param ClientId Optional. A pointer to a CLIENT_ID structure that specifies the client ID of the thread to be opened.
 * \return NTSTATUS Successful or errant status.
 * \remarks Opens an existing thread through PsOpenThread; DesiredAccess controls later operations. A CLIENT_ID names
 * process/thread identifiers, not an already-open handle. The returned handle is caller-owned and must be
 * closed with NtClose. Selecting an ID does not bypass thread security or protected-object checks.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenThread(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PCLIENT_ID ClientId
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)
// rev
/**
 * Opens an existing thread object, with extended parameters.
 *
 * \param ThreadHandle A pointer to a handle that receives the thread object handle.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes A pointer to an OBJECT_ATTRIBUTES structure. ObjectName must be NULL.
 * \param ClientId A pointer to a CLIENT_ID structure that identifies the thread to be opened.
 * \param ExtendedParameters Optional array of extended parameters. Each type can appear once.
 * \param ExtendedParameterCount The number of elements in ExtendedParameters.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenThreadEx(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_opt_ PCLIENT_ID ClientId,
    _Inout_updates_opt_(ExtendedParameterCount) PPS_OPEN_PROCESS_THREAD_EXTENDED_PARAMETER ExtendedParameters,
    _In_ SIZE_T ExtendedParameterCount
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)

/**
 * Terminates the specified thread.
 *
 * \param ThreadHandle Optional. A handle to the thread to be terminated. If this parameter is NULL, the calling thread is terminated.
 * \param ExitStatus The exit status to be used by the thread and the thread's termination status.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires THREAD_TERMINATE (0x1) for an ordinary thread handle. NULL and NtCurrentThread() have special
 * current-thread behavior and must not be used for harmless negative testing. Termination does not run normal
 * application cleanup; wait for the thread object when teardown completion matters, then close the handle.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtTerminateThread(
    _In_opt_ HANDLE ThreadHandle,
    _In_ NTSTATUS ExitStatus
    );

/**
 * Suspends the specified thread.
 *
 * \param ThreadHandle A handle to the thread to be suspended.
 * \param PreviousSuspendCount Optional. A pointer to a variable that receives the thread's previous suspend count.
 * \return NTSTATUS Successful or errant status.
 * \remarks Increments suspension through PsSuspendThread, using THREAD_SUSPEND_RESUME (0x2). PreviousSuspendCount is an
 * optional 4-byte output reporting the count before this operation. Balance the count with resume calls; do
 * not assume a successful call is a safe application-level pause point or that one resume removes multiple suspensions.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSuspendThread(
    _In_ HANDLE ThreadHandle,
    _Out_opt_ PULONG PreviousSuspendCount
    );

/**
 * Resumes the specified thread.
 *
 * \param ThreadHandle A handle to the thread to be resumed.
 * \param PreviousSuspendCount Optional. A pointer to a variable that receives the thread's previous suspend count.
 * \return NTSTATUS Successful or errant status.
 * \remarks The handle check requests THREAD_RESUME (0x1000), not the 0x2 mask used by NtSuspendThread and NtAlertResumeThread. 
 * PreviousSuspendCount reports the pre-resume count through an optional 4-byte output. A successful call does not imply 
 * that the thread is runnable if another suspension or wait remains.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtResumeThread(
    _In_ HANDLE ThreadHandle,
    _Out_opt_ PULONG PreviousSuspendCount
    );

/**
 * Retrieves the number of the current processor.
 *
 * \return ULONG The number of the current processor.
 * \sa https://learn.microsoft.com/en-us/windows/win32/procthread/ntgetcurrentprocessornumber
 * \remarks Returns a processor number, not NTSTATUS. The implementation applies the thread primary-group
 * affinity and masks the result to 5 bits for supported 32-bit processes. The answer can become stale
 * immediately after migration; use the Ex output when the processor group is needed, and do not equate two unsynchronized queries.
 */
_Kernel_entry_
NTSYSCALLAPI
ULONG
NTAPI
NtGetCurrentProcessorNumber(
    VOID
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10)
/**
 * Retrieves the current processor group and number.
 *
 * \param ProcessorNumber A required pointer to a PROCESSOR_NUMBER structure that receives the processor number.
 * \return NTSTATUS Successful or errant status; the processor identity is returned through ProcessorNumber.
 * \remarks Unlike KeGetCurrentProcessorNumberEx, this system service returns NTSTATUS and requires ProcessorNumber. It
 * probes/writes 4 bytes with 1-byte alignment and returns STATUS_SUCCESS after writing Group, Number and a zero final byte; 
 * NULL returns STATUS_ACCESS_VIOLATION. The WoW64 wrapper additionally masks Number with 0x1F.
 * The return value is not a processor index.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtGetCurrentProcessorNumberEx(
    _Out_ PPROCESSOR_NUMBER ProcessorNumber
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_10

/**
 * Retrieves the context of the specified thread.
 *
 * \param ThreadHandle A handle to the thread.
 * \param ThreadContext A pointer to a CONTEXT structure that receives the thread context.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires THREAD_GET_CONTEXT (0x8); ContextFlags selects the register groups. The context representation and
 * alignment depend on the architecture, with a distinct Wow64NtGetContextThread path for 32-bit callers. A
 * live running thread context is not a stable snapshot; synchronize or suspend an owned target before inspecting execution state.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtGetContextThread(
    _In_ HANDLE ThreadHandle,
    _Inout_ PCONTEXT ThreadContext
    );

/**
 * Sets the context of the specified thread.
 *
 * \param ThreadHandle A handle to the thread.
 * \param ThreadContext A pointer to a CONTEXT structure that specifies the thread context.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires THREAD_SET_CONTEXT (0x10) and applies architecture/security validation before changing registers.
 * WoW64 uses Wow64NtSetContextThread rather than copying a native CONTEXT. ContextFlags determines which state
 * is replaced; supplying the wrong architecture or changing an instruction/stack pointer is not equivalent to
 * updating descriptive thread metadata.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetContextThread(
    _In_ HANDLE ThreadHandle,
    _In_ PCONTEXT ThreadContext
    );

/**
 * Retrieves information about the specified thread.
 *
 * \param ThreadHandle A handle to the thread.
 * \param ThreadInformationClass The type of thread information to be retrieved.
 * \param ThreadInformation A pointer to a buffer that receives the thread information.
 * \param ThreadInformationLength The size of the buffer pointed to by the ThreadInformation parameter.
 * \param ReturnLength An optional pointer to a variable that receives the size of the data returned.
 * \return NTSTATUS Successful or errant status.
 * \remarks ThreadBasicInformation requires exactly 48 bytes natively and 28 bytes under WoW64. ThreadPriorityBoost
 * takes a 4-byte output whose nonzero value means boosting is disabled. ThreadNameInformation returns a
 * counted UNICODE_STRING and inline bytes; check ReturnLength and the returned pointer/length against actual
 * capacity rather than assuming a NUL terminator.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueryInformationThread(
    _In_ HANDLE ThreadHandle,
    _In_ THREADINFOCLASS ThreadInformationClass,
    _Out_writes_bytes_(ThreadInformationLength) PVOID ThreadInformation,
    _In_ ULONG ThreadInformationLength,
    _Out_opt_ PULONG ReturnLength
    );

/**
 * Sets information for the specified thread.
 *
 * \param ThreadHandle A handle to the thread.
 * \param ThreadInformationClass The type of thread information to be set.
 * \param ThreadInformation A pointer to a buffer that contains the thread information.
 * \param ThreadInformationLength The size of the buffer pointed to by the ThreadInformation parameter.
 * \return NTSTATUS Successful or errant status.
 * \remarks Each selector has independent size/access and effect. ThreadPriorityBoost uses exactly 4 bytes, with nonzero
 * disabling dynamic boosts. ThreadNameInformation captures a counted Unicode name; it is not a pointer to a
 * raw NUL-terminated string. Security, context, TLS and lifecycle Infoclass must not be inferred from the name/boost cases.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetInformationThread(
    _In_ HANDLE ThreadHandle,
    _In_ THREADINFOCLASS ThreadInformationClass,
    _In_reads_bytes_(ThreadInformationLength) PVOID ThreadInformation,
    _In_ ULONG ThreadInformationLength
    );

/**
 * The NtAlertThread routine alerts the specified thread.
 *
 * \param[in] ThreadHandle A handle to the thread to be alerted.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires THREAD_ALERT (0x4) and sets the target alert state for the caller mode. This is distinct from
 * suspension, APC queueing and the alert-by-thread-ID mechanism. Success does not guarantee that the target
 * has executed a user APC or has left every wait.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAlertThread(
    _In_ HANDLE ThreadHandle
    );

/**
 * The NtAlertResumeThread routine resumes a specified thread that was previously suspended and alerts the thread.
 *
 * \param[in] ThreadHandle A handle to the thread to be resumed and alerted.
 * \param[out, optional] PreviousSuspendCount An optional pointer to a variable that receives the thread's previous suspend count.
 * \return NTSTATUS Successful or errant status.
 * \remarks Combines a user alert with a resume and requires THREAD_SUSPEND_RESUME (0x2), not the 0x1000-only handle
 * sufficient for NtResumeThread. PreviousSuspendCount is an optional 4-byte output. An
 * alert/resume request does not itself prove that an APC callback ran.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAlertResumeThread(
    _In_ HANDLE ThreadHandle,
    _Out_opt_ PULONG PreviousSuspendCount
    );

/**
 * The NtTestAlert routine indicates whether the current thread has an alert pending
 * and executes asynchronous procedure calls (APCs) queued to the current thread.
 *
 * \return NTSTATUS Successful or errant status.
 * \remarks Tests/consumes the calling thread alert state and provides an opportunity for its pending user APC delivery.
 * The service returns STATUS_ALERTED (0x101) when KeTestAlertThread reports an alert, otherwise
 * STATUS_SUCCESS. It does not dispatch another thread APC merely because some unrelated process calls this service.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtTestAlert(
    VOID
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// rev
/**
 * The NtAlertThreadByThreadId routine sends an alert to the specified thread.
 *
 * \param ThreadId The thread ID of the thread to be alerted.
 * \return NTSTATUS Successful or errant status.
 * \remarks Uses a thread identifier, not a thread handle, and forwards to NtAlertThreadByThreadIdEx with a NULL lock.
 * This wakes the alert-by-ID waiting mechanism; it is not equivalent to NtAlertThread or arbitrary user-APC
 * execution. Identifier reuse and target lifetime must be considered when coordinating a wake.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAlertThreadByThreadId(
    _In_ HANDLE ThreadId
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_8

#if (PHNT_VERSION >= PHNT_WINDOWS_11_24H2)
/**
 * The NtAlertThreadByThreadIdEx routine sends an alert to the specified thread by its thread ID, with an optional lock.
 *
 * \param ThreadId The thread ID of the thread to be alerted.
 * \param Lock An optional pointer to an SRW lock to be used during the alert.
 * \return NTSTATUS Successful or errant status.
 * \remarks Extends the alert-by-ID operation with an optional lock argument passed into the wake implementation. It is
 * not a thread-handle access-mask API or a general-purpose APC dispatcher. WoW64 has both native forwarding
 * and an event-emulation path; lock handoff details are separate from the NULL-lock wake contract.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAlertThreadByThreadIdEx(
    _In_ HANDLE ThreadId,
    _In_opt_ PRTL_SRWLOCK Lock
    );

/**
 * Identifies the interpretation of a PS_ALERT_THREAD_EXTENDED_PARAMETER record.
 *
 * The current kernel implementation for NtAlertMultipleThreadByThreadId accepts only
 * PsAlertMultipleExtendedParameterAutoBoostContext (0). Other values are rejected with STATUS_INVALID_PARAMETER.
 */
typedef enum _PS_ALERT_THREAD_EXTENDED_PARAMETER_TYPE
{
    /**
     * AutoBoost context token passed into the kernel's AutoBoost (Ab) bookkeeping.
     *
     * The payload (ULong64/Pointer/etc.) is forwarded to internal routines and may be used to
     * associate the wakeup with a particular synchronization/ownership handoff context.
     */
    PsAlertMultipleExtendedParameterAutoBoostContext = 0,
    /**
     * Sentinel / upper bound (not a usable type).
     */
    PsAlertMultipleExtendedParameterMax = 1,
} PS_ALERT_THREAD_EXTENDED_PARAMETER_TYPE, *PPS_ALERT_THREAD_EXTENDED_PARAMETER_TYPE;

/**
 * Extended parameter record for NtAlertMultipleThreadByThreadId.
 *
 * In the analyzed NtAlertMultipleThreadByThreadId implementation:
 * - Type must be 0 (PsAlertMultipleExtendedParameterAutoBoostContext).
 * - The union payload at offset +0x8 is forwarded as an opaque 64-bit context value.
 */
typedef struct _PS_ALERT_THREAD_EXTENDED_PARAMETER
{
    /**
     * Parameter type (8-bit)
     */
    ULONGLONG Type : 8;
    /**
     * Reserved bits; should be zero.
     */
    ULONGLONG Reserved : 56;
    /**
     * Payload value whose meaning depends on Type.
     *
     * For Type == PsAlertMultipleExtendedParameterAutoBoostContext, this is treated as an
     * opaque "AutoBoostContext" token. It may be pointer-like and may use low-bit tagging.
     */
    union
    {
        ULONGLONG ULong64;
        PVOID Pointer;
        SIZE_T Size;
        HANDLE Handle;
        ULONG ULong;
        UCHAR Boolean;
    };
} PS_ALERT_THREAD_EXTENDED_PARAMETER, *PPS_ALERT_THREAD_EXTENDED_PARAMETER;

/**
 * The NtAlertMultipleThreadByThreadId routine alerts each target thread specified by thread ID.
 * Target threads must belong to the caller's current process (cross-process targets fail STATUS_ACCESS_DENIED).
 *
 * \param MultipleThreadId A pointer to an array of thread IDs to be alerted.
 * \param Count The number of thread IDs in the array.
 * \param ExtendedParameters An optional pointer to one or more extended parameters of type PS_ALERT_THREAD_EXTENDED_PARAMETER.
 * \param ExtendedParameterCount Specifies the number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \remarks STATUS_ACCESS_DENIED may be returned when the thread belongs to another process.
 * \note
 * - Only PS_ALERT_THREAD_EXTENDED_PARAMETER.Type == 0 is currently accepted.
 * - If multiple extended parameters are provided, the implementation consumes them in order and
 *   the *last* parameter's payload is the one forwarded to the internal alert logic.
 * \remarks The native entry captures pointer-sized thread IDs and verifies all referenced targets belong to the current
 * process before issuing the batch alert. Up to 64 references fit in its local array; larger counts allocate
 * temporary storage. WoW64 first widens its 4-byte IDs to 8-byte entries. Avoid unbounded counts:
 * conversion/allocation can occur before native target validation.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAlertMultipleThreadByThreadId(
    _In_ PHANDLE MultipleThreadId,
    _In_ ULONG Count,
    _Inout_updates_opt_(ExtendedParameterCount) PPS_ALERT_THREAD_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_11_24H2

#if (PHNT_VERSION >= PHNT_WINDOWS_8)
// rev
/**
 * The NtWaitForAlertByThreadId routine blocks the calling thread until another thread calls NtAlertThreadByThreadId
 * with a matching address, or until the timeout expires.
 *
 * \param Address A unique address used to identify this wait operation. Other threads call
 *                NtAlertThreadByThreadId with this same address to wake the waiting thread.
 *                Can be NULL to wait on the thread ID itself.
 * \param Timeout Optional timeout value. If NULL, waits indefinitely. If present, specifies
 *                the absolute or relative time to wait before returning STATUS_TIMEOUT.
 * \return STATUS_SUCCESS if alerted successfully.
 * \return STATUS_TIMEOUT if the timeout expired before being alerted.
 * \return STATUS_ALERTED if woken by NtAlertThreadByThreadId.
 * \remarks Waits on the calling thread alert-by-ID state. Address is passed as wait-associated metadata, not a HANDLE
 * identifying a different target thread. A zero timeout permits a nonblocking check: STATUS_TIMEOUT when no
 * alert is pending, STATUS_ALERTED (0x101) when an alert is consumed. NULL Timeout can wait indefinitely; pair
 * waits with a lifetime-safe wake protocol.
 * \remarks Negative relative timeouts use unbiased interrupt time.
 * Positive absolute deadlines use NT system time.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtWaitForAlertByThreadId(
    _In_opt_ PVOID Address,
    _In_opt_ PLARGE_INTEGER Timeout
    );
#endif // PHNT_VERSION >= PHNT_WINDOWS_8

/**
 * The NtImpersonateThread routine impersonates a client thread.
 *
 * \param ServerThreadHandle A handle to the server thread.
 * \param ClientThreadHandle A handle to the client thread.
 * \param SecurityQos A pointer to a SECURITY_QUALITY_OF_SERVICE structure that specifies the impersonation level and context tracking mode.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates client security from ClientThreadHandle with THREAD_DIRECT_IMPERSONATION (0x200), then applies it to
 * ServerThreadHandle with THREAD_IMPERSONATE (0x100). SECURITY_QUALITY_OF_SERVICE controls the requested
 * impersonation properties. This changes security context; it does not merely copy thread metadata. Token
 * policy and impersonation restrictions remain applicable after handle access checks.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtImpersonateThread(
    _In_ HANDLE ServerThreadHandle,
    _In_ HANDLE ClientThreadHandle,
    _In_ PSECURITY_QUALITY_OF_SERVICE SecurityQos
    );

/**
 * Registers a thread termination port.
 *
 * \param PortHandle A handle to the port to be registered.
 * \return NTSTATUS Successful or errant status.
 * \remarks Registers an LPC port for notification when the calling thread terminates; it does not terminate the thread
 * or create the port. The entry references LpcPortObjectType with access 0x1 and retains a
 * registration in the current thread. Port message delivery/rundown is a separate lifecycle contract; an
 * arbitrary event or completion port is not interchangeable.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtRegisterThreadTerminatePort(
    _In_ HANDLE PortHandle
    );

/**
 * Sets LDT (Local Descriptor Table) entries.
 *
 * \param Selector0 The first selector.
 * \param Entry0Low The low part of the first entry.
 * \param Entry0Hi The high part of the first entry.
 * \param Selector1 The second selector.
 * \param Entry1Low The low part of the second entry.
 * \param Entry1Hi The high part of the second entry.
 * \return NTSTATUS Successful or errant status.
 * \remarks NtSetLdtEntries resolves to a STATUS_NOT_IMPLEMENTED (0xC0000002) stub.
 * The WoW64 wrapper still forwards the request; export availability does not establish a usable LDT update facility.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetLdtEntries(
    _In_ ULONG Selector0,
    _In_ ULONG Entry0Low,
    _In_ ULONG Entry0Hi,
    _In_ ULONG Selector1,
    _In_ ULONG Entry1Low,
    _In_ ULONG Entry1Hi
    );

/**
 * Dispatches the Asynchronous Procedure Call (APC) from the NtQueueApc* functions to the specified routine.
 *
 * \param ApcRoutine A pointer to the APC routine to be executed.
 * \param Parameter Optional. A pointer to a parameter to be passed to the APC routine.
 * \param ActxContext Optional. A handle to an activation context.
 */
NTSYSAPI
VOID
NTAPI
RtlDispatchAPC(
    _In_ PAPCFUNC ApcRoutine,
    _In_opt_ PVOID Parameter,
    _In_opt_ HANDLE ActxContext
    );

/**
 * A pointer to a function that serves as an APC routine.
 *
 * \param ApcArgument1 Optional. A pointer to the first argument to be passed to the APC routine.
 * \param ApcArgument2 Optional. A pointer to the second argument to be passed to the APC routine.
 * \param ApcArgument3 Optional. A pointer to the third argument to be passed to the APC routine.
 */
typedef _Function_class_(PS_APC_ROUTINE)
VOID NTAPI PS_APC_ROUTINE(
    _In_opt_ PVOID ApcArgument1,
    _In_opt_ PVOID ApcArgument2,
    _In_opt_ PVOID ApcArgument3
    );
typedef PS_APC_ROUTINE* PPS_APC_ROUTINE;

/**
 * Encodes an APC routine pointer for use in a WOW64 environment.
 *
 * \param ApcRoutine The APC routine pointer to be encoded.
 * \return PVOID The encoded APC routine pointer.
 */
#define Wow64EncodeApcRoutine(ApcRoutine) \
    ((PVOID)((0 - ((LONG_PTR)(ApcRoutine))) << 2))

/**
 * Decodes an APC routine pointer that was encoded for use in a WOW64 environment.
 *
 * \param ApcRoutine The encoded APC routine pointer to be decoded.
 * \return PVOID The decoded APC routine pointer.
 */
#define Wow64DecodeApcRoutine(ApcRoutine) \
    ((PVOID)(0 - (((LONG_PTR)(ApcRoutine)) >> 2)))

/**
 * Queues an APC (Asynchronous Procedure Call) to a thread.
 *
 * \param ThreadHandle Handle to the thread to which the APC is to be queued.
 * \param ApcRoutine A pointer to the RtlDispatchAPC function or custom APC routine to be executed.
 * \param ApcArgument1 Optional first argument to be passed to the APC routine.
 * \param ApcArgument2 Optional second argument to be passed to the APC routine.
 * \param ApcArgument3 Optional third argument to be passed to the APC routine.
 * \return NTSTATUS Successful or errant status.
 * \remarks Queues a normal user APC with three arguments and THREAD_SET_CONTEXT (0x10) access. Delivery occurs in the
 * target thread, normally at an alertable wait or its own NtTestAlert opportunity. The WoW64 thunk encodes the
 * 32-bit routine for native dispatch. Queue success means accepted, not executed; keep callback code and
 * referenced argument data alive until delivery or target rundown.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueueApcThread(
    _In_ HANDLE ThreadHandle,
    _In_ PPS_APC_ROUTINE ApcRoutine, // RtlDispatchAPC
    _In_opt_ PVOID ApcArgument1,
    _In_opt_ PVOID ApcArgument2,
    _In_opt_ PVOID ApcArgument3
    );

/**
 * A special handle value used to queue a user APC (Asynchronous Procedure Call).
 */
#define QUEUE_USER_APC_SPECIAL_USER_APC ((HANDLE)0x1)

/**
 * Queues an APC (Asynchronous Procedure Call) to a thread.
 *
 * \param ThreadHandle Handle to the thread to which the APC is to be queued.
 * \param ReserveHandle Optional handle to a reserve object. This can be QUEUE_USER_APC_SPECIAL_USER_APC or a handle returned by NtAllocateReserveObject.
 * \param ApcRoutine A pointer to the RtlDispatchAPC function or custom APC routine to be executed.
 * \param ApcArgument1 Optional first argument to be passed to the APC routine.
 * \param ApcArgument2 Optional second argument to be passed to the APC routine.
 * \param ApcArgument3 Optional third argument to be passed to the APC routine.
 * \return NTSTATUS Successful or errant status.
 * \remarks NULL ReserveHandle selects ordinary allocation; an APC memory reserve is distinct from an I/O-completion
 * reserve. Native ReserveHandle value 1 selects special-user-APC handling, but the matching WoW64 thunk
 * rejects that value with STATUS_INVALID_HANDLE. A normal reserve can be in use while its APC is queued; this
 * is not a way to reuse arbitrary object handles.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueueApcThreadEx(
    _In_ HANDLE ThreadHandle,
    _In_opt_ HANDLE ReserveHandle, // NtAllocateReserveObject // QUEUE_USER_APC_SPECIAL_USER_APC
    _In_ PPS_APC_ROUTINE ApcRoutine, // RtlDispatchAPC
    _In_opt_ PVOID ApcArgument1,
    _In_opt_ PVOID ApcArgument2,
    _In_opt_ PVOID ApcArgument3
    );

/**
 * The APC_CALLBACK_DATA_CONTEXT structure is used to pass information to the APC callback routine.
 */
typedef struct _APC_CALLBACK_DATA_CONTEXT
{
    ULONG_PTR Parameter;
    PCONTEXT ContextRecord;
    ULONG_PTR Reserved0;
    ULONG_PTR Reserved1;
} APC_CALLBACK_DATA_CONTEXT, *PAPC_CALLBACK_DATA_CONTEXT;

#define QUEUE_USER_APC_FLAGS_NONE 0x00000000
#define QUEUE_USER_APC_FLAGS_SPECIAL_USER_APC 0x00000001
#define QUEUE_USER_APC_FLAGS_CALLBACK_DATA_CONTEXT 0x00010000 // APC_CALLBACK_DATA_CONTEXT

#if (PHNT_VERSION >= PHNT_WINDOWS_11)
/**
 * Queues an Asynchronous Procedure Call (APC) to a specified thread.
 *
 * \param ThreadHandle A handle to the thread to which the APC is to be queued.
 * \param ReserveHandle An optional handle to a reserve object. This can be obtained using NtAllocateReserveObject.
 * \param ApcFlags Flags that control the behavior of the APC. These flags are defined in QUEUE_USER_APC_FLAGS.
 * \param ApcRoutine A pointer to the RtlDispatchAPC function or custom APC routine to be executed.
 * \param ApcArgument1 An optional argument to be passed to the APC routine.
 * \param ApcArgument2 An optional argument to be passed to the APC routine.
 * \param ApcArgument3 An optional argument to be passed to the APC routine.
 * \return NTSTATUS Successful or errant status.
 * \remarks The native flag mask accepts only 0x1 and 0x10000, and special-user-APC bit 0x1 cannot be combined
 * with a non-NULL reserve. The matching WoW64 thunk rejects bit 0x1 with STATUS_NOT_SUPPORTED before native
 * dispatch. Special APC delivery is not a guarantee of immediate execution at the call site. Normal queue
 * success must still be distinguished from eventual callback delivery.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueueApcThreadEx2(
    _In_ HANDLE ThreadHandle,
    _In_opt_ HANDLE ReserveHandle, // NtAllocateReserveObject
    _In_ ULONG ApcFlags, // QUEUE_USER_APC_FLAGS
    _In_ PPS_APC_ROUTINE ApcRoutine, // RtlDispatchAPC
    _In_opt_ PVOID ApcArgument1,
    _In_opt_ PVOID ApcArgument2,
    _In_opt_ PVOID ApcArgument3
    );

#endif // PHNT_VERSION >= PHNT_WINDOWS_11

#endif // PHNT_MODE != PHNT_MODE_KERNEL

//
// User processes and threads
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)

// Attributes (Win32 CreateProcess)

// PROC_THREAD_ATTRIBUTE_NUM (dmex)
#define ProcThreadAttributeParentProcess 0                      // in HANDLE
#define ProcThreadAttributeExtendedFlags 1                      // in ULONG (EXTENDED_PROCESS_CREATION_FLAG_*)
#define ProcThreadAttributeHandleList 2                         // in HANDLE[]
#define ProcThreadAttributeGroupAffinity 3                      // in GROUP_AFFINITY // since WIN7
#define ProcThreadAttributePreferredNode 4                      // in USHORT
#define ProcThreadAttributeIdealProcessor 5                     // in PROCESSOR_NUMBER
#define ProcThreadAttributeUmsThread 6                          // in UMS_CREATE_THREAD_ATTRIBUTES
#define ProcThreadAttributeMitigationPolicy 7                   // in ULONG, ULONG64, or ULONG64[2]
#define ProcThreadAttributePackageFullName 8                    // in WCHAR[] // since WIN8
#define ProcThreadAttributeSecurityCapabilities 9               // in SECURITY_CAPABILITIES
#define ProcThreadAttributeConsoleReference 10                  // in BaseGetConsoleReference (kernelbase.dll)
#define ProcThreadAttributeProtectionLevel 11                   // in ULONG (PROTECTION_LEVEL_*) // since WINBLUE
#define ProcThreadAttributeOsMaxVersionTested 12                // in MAXVERSIONTESTED_INFO // since THRESHOLD // (from exe.manifest)
#define ProcThreadAttributeJobList 13                           // in HANDLE[]
#define ProcThreadAttributeChildProcessPolicy 14                // in ULONG (PROCESS_CREATION_CHILD_PROCESS_*) // since THRESHOLD2
#define ProcThreadAttributeAllApplicationPackagesPolicy 15      // in ULONG (PROCESS_CREATION_ALL_APPLICATION_PACKAGES_*) // since REDSTONE
#define ProcThreadAttributeWin32kFilter 16                      // in WIN32K_SYSCALL_FILTER
#define ProcThreadAttributeSafeOpenPromptOriginClaim 17         // in SE_SAFE_OPEN_PROMPT_RESULTS
#define ProcThreadAttributeDesktopAppPolicy 18                  // in ULONG (PROCESS_CREATION_DESKTOP_APP_*) // since RS2
#define ProcThreadAttributeBnoIsolation 19                      // in PROC_THREAD_BNOISOLATION_ATTRIBUTE
#define ProcThreadAttributePseudoConsole 22                     // in HANDLE (HPCON) // since RS5
#define ProcThreadAttributeIsolationManifest 23                 // in ISOLATION_MANIFEST_PROPERTIES // rev (diversenok) // since 19H2+
#define ProcThreadAttributeMitigationAuditPolicy 24             // in ULONG, ULONG64, or ULONG64[2] // since 21H1
#define ProcThreadAttributeMachineType 25                       // in USHORT // since 21H2
#define ProcThreadAttributeComponentFilter 26                   // in ULONG (bit 0 only)
#define ProcThreadAttributeEnableOptionalXStateFeatures 27      // in ULONG64 // since WIN11
#define ProcThreadAttributeCreateStore 28                       // in ULONG // rev (diversenok)
#define ProcThreadAttributeTrustedApp 29
#define ProcThreadAttributeSveVectorLength 30
#define ProcThreadAttributeSmeVectorLength 31                   // since 25H2
#define ProcThreadAttributeIsolationConfiguration 36            // in SECURITY_ISOLATION_CONFIGURATION // since 24H2

#ifndef PROC_THREAD_ATTRIBUTE_EXTENDED_FLAGS
#define PROC_THREAD_ATTRIBUTE_EXTENDED_FLAGS \
    ProcThreadAttributeValue(ProcThreadAttributeExtendedFlags, FALSE, TRUE, TRUE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_PACKAGE_FULL_NAME
#define PROC_THREAD_ATTRIBUTE_PACKAGE_FULL_NAME \
    ProcThreadAttributeValue(ProcThreadAttributePackageFullName, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_CONSOLE_REFERENCE
#define PROC_THREAD_ATTRIBUTE_CONSOLE_REFERENCE \
    ProcThreadAttributeValue(ProcThreadAttributeConsoleReference, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_OSMAXVERSIONTESTED
#define PROC_THREAD_ATTRIBUTE_OSMAXVERSIONTESTED \
    ProcThreadAttributeValue(ProcThreadAttributeOsMaxVersionTested, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_SAFE_OPEN_PROMPT_ORIGIN_CLAIM
#define PROC_THREAD_ATTRIBUTE_SAFE_OPEN_PROMPT_ORIGIN_CLAIM \
    ProcThreadAttributeValue(ProcThreadAttributeSafeOpenPromptOriginClaim, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_BNO_ISOLATION
#define PROC_THREAD_ATTRIBUTE_BNO_ISOLATION \
    ProcThreadAttributeValue(ProcThreadAttributeBnoIsolation, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_ISOLATION_MANIFEST
#define PROC_THREAD_ATTRIBUTE_ISOLATION_MANIFEST \
    ProcThreadAttributeValue(ProcThreadAttributeIsolationManifest, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_CREATE_STORE
#define PROC_THREAD_ATTRIBUTE_CREATE_STORE \
    ProcThreadAttributeValue(ProcThreadAttributeCreateStore, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_TRUSTED_APP
#define PROC_THREAD_ATTRIBUTE_TRUSTED_APP \
    ProcThreadAttributeValue(ProcThreadAttributeTrustedApp, FALSE, TRUE, FALSE)
#endif
#ifndef PROC_THREAD_ATTRIBUTE_ISOLATION_CONFIGURATION
#define PROC_THREAD_ATTRIBUTE_ISOLATION_CONFIGURATION \
    ProcThreadAttributeValue(ProcThreadAttributeIsolationConfiguration, FALSE, TRUE, FALSE)
#endif

// private
typedef struct _PROC_THREAD_ATTRIBUTE
{
    ULONG_PTR Attribute;
    SIZE_T Size;
    ULONG_PTR Value;
} PROC_THREAD_ATTRIBUTE, *PPROC_THREAD_ATTRIBUTE;

/**
 * The PROC_THREAD_ATTRIBUTE_LIST structure contains the list of attributes for process and thread creation.
 */
typedef struct _PROC_THREAD_ATTRIBUTE_LIST
{
    ULONG PresentFlags;             // A bitmask of flags that indicate the attributes for process and thread creation.
    ULONG AttributeCount;           // The number of attributes in the list.
    ULONG LastAttribute;            // The index of the last attribute in the list.
    ULONG SpareUlong0;              // Reserved for future use.
    PPROC_THREAD_ATTRIBUTE ExtendedFlagsAttribute; // A pointer to the extended flags attribute.
    _Field_size_(AttributeCount) PROC_THREAD_ATTRIBUTE Attributes[1]; // An array of attributes.
} PROC_THREAD_ATTRIBUTE_LIST, *PPROC_THREAD_ATTRIBUTE_LIST;

// private
#define EXTENDED_PROCESS_CREATION_FLAG_ELEVATION_HANDLED 0x00000001
#define EXTENDED_PROCESS_CREATION_FLAG_FORCELUA 0x00000002
#define EXTENDED_PROCESS_CREATION_FLAG_FORCE_BREAKAWAY 0x00000004 // requires SeTcbPrivilege // since WINBLUE

#define PROTECTION_LEVEL_WINTCB_LIGHT       0x00000000
#define PROTECTION_LEVEL_WINDOWS            0x00000001
#define PROTECTION_LEVEL_WINDOWS_LIGHT      0x00000002
#define PROTECTION_LEVEL_ANTIMALWARE_LIGHT  0x00000003
#define PROTECTION_LEVEL_LSA_LIGHT          0x00000004
#define PROTECTION_LEVEL_WINTCB             0x00000005
#define PROTECTION_LEVEL_CODEGEN_LIGHT      0x00000006
#define PROTECTION_LEVEL_AUTHENTICODE       0x00000007
#define PROTECTION_LEVEL_PPL_APP            0x00000008

#define PROTECTION_LEVEL_SAME               0xFFFFFFFF
#define PROTECTION_LEVEL_NONE               0xFFFFFFFE

// private
typedef enum _SE_SAFE_OPEN_PROMPT_EXPERIENCE_RESULTS
{
    SeSafeOpenExperienceNone = 0x00,
    SeSafeOpenExperienceCalled = 0x01,
    SeSafeOpenExperienceAppRepCalled = 0x02,
    SeSafeOpenExperiencePromptDisplayed = 0x04,
    SeSafeOpenExperienceUAC = 0x08,
    SeSafeOpenExperienceUninstaller = 0x10,
    SeSafeOpenExperienceIgnoreUnknownOrBad = 0x20,
    SeSafeOpenExperienceDefenderTrustedInstaller = 0x40,
    SeSafeOpenExperienceMOTWPresent = 0x80,
    SeSafeOpenExperienceElevatedNoPropagation = 0x100
} SE_SAFE_OPEN_PROMPT_EXPERIENCE_RESULTS;

// private
typedef struct _SE_SAFE_OPEN_PROMPT_RESULTS
{
    SE_SAFE_OPEN_PROMPT_EXPERIENCE_RESULTS Results;
    WCHAR Path[MAX_PATH];
} SE_SAFE_OPEN_PROMPT_RESULTS, *PSE_SAFE_OPEN_PROMPT_RESULTS;

typedef struct _PROC_THREAD_BNOISOLATION_ATTRIBUTE
{
    BOOL IsolationEnabled;
    WCHAR IsolationPrefix[0x88];
} PROC_THREAD_BNOISOLATION_ATTRIBUTE, *PPROC_THREAD_BNOISOLATION_ATTRIBUTE;

// private
typedef struct _ISOLATION_MANIFEST_PROPERTIES
{
    UNICODE_STRING InstancePath;
    UNICODE_STRING FriendlyName;
    UNICODE_STRING Description;
    ULONG_PTR Level;
} ISOLATION_MANIFEST_PROPERTIES, *PISOLATION_MANIFEST_PROPERTIES;

//
// Attributes (Native)
//

// private
typedef enum _PS_ATTRIBUTE_NUM
{
    PsAttributeParentProcess,                   // in HANDLE
    PsAttributeDebugObject,                     // in HANDLE
    PsAttributeToken,                           // in HANDLE
    PsAttributeClientId,                        // out PCLIENT_ID
    PsAttributeTebAddress,                      // out PTEB*
    PsAttributeImageName,                       // in PWSTR
    PsAttributeImageInfo,                       // out PSECTION_IMAGE_INFORMATION
    PsAttributeMemoryReserve,                   // in PPS_MEMORY_RESERVE
    PsAttributePriorityClass,                   // in UCHAR
    PsAttributeErrorMode,                       // in ULONG
    PsAttributeStdHandleInfo,                   // in PPS_STD_HANDLE_INFO // 10
    PsAttributeHandleList,                      // in HANDLE[]
    PsAttributeGroupAffinity,                   // in PGROUP_AFFINITY
    PsAttributePreferredNode,                   // in PUSHORT
    PsAttributeIdealProcessor,                  // in PPROCESSOR_NUMBER
    PsAttributeUmsThread,                       // in PUMS_CREATE_THREAD_ATTRIBUTES
    PsAttributeMitigationOptions,               // in PPS_MITIGATION_OPTIONS_MAP (PROCESS_CREATION_MITIGATION_POLICY_*) // since WIN8
    PsAttributeProtectionLevel,                 // in PS_PROTECTION // since WINBLUE
    PsAttributeSecureProcess,                   // in PPS_TRUSTLET_CREATE_ATTRIBUTES // since THRESHOLD
    PsAttributeJobList,                         // in HANDLE[]
    PsAttributeChildProcessPolicy,              // in PULONG (PROCESS_CREATION_CHILD_PROCESS_*) // since THRESHOLD2 // 20
    PsAttributeAllApplicationPackagesPolicy,    // in PULONG (PROCESS_CREATION_ALL_APPLICATION_PACKAGES_*) // since REDSTONE
    PsAttributeWin32kFilter,                    // in PWIN32K_SYSCALL_FILTER
    PsAttributeSafeOpenPromptOriginClaim,       // in SE_SAFE_OPEN_PROMPT_RESULTS
    PsAttributeBnoIsolation,                    // in PPS_BNO_ISOLATION_PARAMETERS // since REDSTONE2
    PsAttributeDesktopAppPolicy,                // in PULONG (PROCESS_CREATION_DESKTOP_APP_*)
    PsAttributeChpe,                            // in BOOLEAN // since REDSTONE3
    PsAttributeMitigationAuditOptions,          // in PPS_MITIGATION_AUDIT_OPTIONS_MAP (PROCESS_CREATION_MITIGATION_AUDIT_POLICY_*) // since 21H1
    PsAttributeMachineType,                     // in USHORT // since 21H2
    PsAttributeComponentFilter,                 // in COMPONENT_FILTER
    PsAttributeEnableOptionalXStateFeatures,    // in ULONG64 // since WIN11 // 30
    PsAttributeSupportedMachines,               // in ULONG (bits 0..2 only) // since 24H2
    PsAttributeSveVectorLength,                 // in PPS_PROCESS_CREATION_SVE_VECTOR_LENGTH (4 bytes; full attribute 0x60020)
#if (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)
    // Containment and isolation were renumbered: 0x20024 is isolation on 24H2 and containment on 27H2.
    PsAttributeSmeVectorLength = 33,            // in PPS_PROCESS_CREATION_SME_VECTOR_LENGTH (8 bytes; full attribute 0x20021) // since 27H2
    PsAttributeHeapFeatures,                    // in PPROCESS_CREATION_HEAP_FEATURES (8 bytes; full attribute 0xA0022)
    PsAttributeBasicProcess,                    // variable-size input (16-byte header, 24-byte entries); full attribute 0xA0023; // since 27H2
    PsAttributeContainmentConfiguration,        // in PSE_CONTAINMENT_CONFIGURATION (32 bytes; full attribute 0x20024)
    PsAttributeIsolationConfiguration,          // in PSE_ISOLATION_CONFIGURATION (16 bytes; full attribute 0x20025)
    PsAttributePrimaryGroup,                    // in PUSHORT (processor group number; full attribute 0x30026) // since 27H2
    PsAttributeMax = 39
#else
    PsAttributeReserved0 = 33,
    PsAttributeHeapFeatures,                    // in PPROCESS_CREATION_HEAP_FEATURES (8 bytes; full attribute 0xA0022)
    PsAttributeContainmentConfiguration,        // in PSE_CONTAINMENT_CONFIGURATION (32 bytes; full attribute 0x20023)
    PsAttributeIsolationConfiguration,          // in PSE_ISOLATION_CONFIGURATION (16 bytes; full attribute 0x20024)
    PsAttributeMax = 37
#endif
} PS_ATTRIBUTE_NUM;

// private
#define PS_ATTRIBUTE_NUMBER_MASK 0x0000ffff
#define PS_ATTRIBUTE_THREAD 0x00010000 // may be used with thread creation
#define PS_ATTRIBUTE_INPUT 0x00020000 // input only
#define PS_ATTRIBUTE_ADDITIVE 0x00040000 // "accumulated" e.g. bitmasks, counters, etc.
#define PS_ATTRIBUTE_USER_COPY 0x00080000 // rev // registered by PspRegisterUserCopyAttribute

// begin_rev

#define PsAttributeValue(Number, Thread, Input, Additive) \
    (((Number) & PS_ATTRIBUTE_NUMBER_MASK) | \
    ((Thread) ? PS_ATTRIBUTE_THREAD : 0) | \
    ((Input) ? PS_ATTRIBUTE_INPUT : 0) | \
    ((Additive) ? PS_ATTRIBUTE_ADDITIVE : 0))

#define PS_ATTRIBUTE_PARENT_PROCESS \
    PsAttributeValue(PsAttributeParentProcess, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_DEBUG_OBJECT \
    PsAttributeValue(PsAttributeDebugObject, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_TOKEN \
    PsAttributeValue(PsAttributeToken, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_CLIENT_ID \
    PsAttributeValue(PsAttributeClientId, TRUE, FALSE, FALSE)
#define PS_ATTRIBUTE_TEB_ADDRESS \
    PsAttributeValue(PsAttributeTebAddress, TRUE, FALSE, FALSE)
#define PS_ATTRIBUTE_IMAGE_NAME \
    PsAttributeValue(PsAttributeImageName, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_IMAGE_INFO \
    PsAttributeValue(PsAttributeImageInfo, FALSE, FALSE, FALSE)
#define PS_ATTRIBUTE_MEMORY_RESERVE \
    PsAttributeValue(PsAttributeMemoryReserve, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_PRIORITY_CLASS \
    PsAttributeValue(PsAttributePriorityClass, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_ERROR_MODE \
    PsAttributeValue(PsAttributeErrorMode, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_STD_HANDLE_INFO \
    PsAttributeValue(PsAttributeStdHandleInfo, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_HANDLE_LIST \
    PsAttributeValue(PsAttributeHandleList, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_GROUP_AFFINITY \
    PsAttributeValue(PsAttributeGroupAffinity, TRUE, TRUE, FALSE)
#define PS_ATTRIBUTE_PREFERRED_NODE \
    PsAttributeValue(PsAttributePreferredNode, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_IDEAL_PROCESSOR \
    PsAttributeValue(PsAttributeIdealProcessor, TRUE, TRUE, FALSE)
#define PS_ATTRIBUTE_UMS_THREAD \
    PsAttributeValue(PsAttributeUmsThread, TRUE, TRUE, FALSE)
#define PS_ATTRIBUTE_MITIGATION_OPTIONS \
    PsAttributeValue(PsAttributeMitigationOptions, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_PROTECTION_LEVEL \
    PsAttributeValue(PsAttributeProtectionLevel, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_SECURE_PROCESS \
    PsAttributeValue(PsAttributeSecureProcess, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_JOB_LIST \
    PsAttributeValue(PsAttributeJobList, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_CHILD_PROCESS_POLICY \
    PsAttributeValue(PsAttributeChildProcessPolicy, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_ALL_APPLICATION_PACKAGES_POLICY \
    PsAttributeValue(PsAttributeAllApplicationPackagesPolicy, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_WIN32K_FILTER \
    PsAttributeValue(PsAttributeWin32kFilter, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_SAFE_OPEN_PROMPT_ORIGIN_CLAIM \
    PsAttributeValue(PsAttributeSafeOpenPromptOriginClaim, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_BNO_ISOLATION \
    PsAttributeValue(PsAttributeBnoIsolation, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_DESKTOP_APP_POLICY \
    PsAttributeValue(PsAttributeDesktopAppPolicy, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_CHPE \
    PsAttributeValue(PsAttributeChpe, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_MITIGATION_AUDIT_OPTIONS \
    PsAttributeValue(PsAttributeMitigationAuditOptions, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_MACHINE_TYPE \
    PsAttributeValue(PsAttributeMachineType, FALSE, TRUE, TRUE)
#define PS_ATTRIBUTE_COMPONENT_FILTER \
    PsAttributeValue(PsAttributeComponentFilter, FALSE, TRUE, FALSE) // ULONG (bit 0 only)
#define PS_ATTRIBUTE_ENABLE_OPTIONAL_XSTATE_FEATURES \
    PsAttributeValue(PsAttributeEnableOptionalXStateFeatures, TRUE, TRUE, FALSE)
#define PS_ATTRIBUTE_SUPPORTED_MACHINES \
    PsAttributeValue(PsAttributeSupportedMachines, FALSE, TRUE, TRUE) // ULONG, low 3 bits only
#define PS_ATTRIBUTE_SVE_VECTOR_LENGTH \
    PsAttributeValue(PsAttributeSveVectorLength, FALSE, TRUE, TRUE) // PspGetFullAttribute: 0x60020
#define PS_ATTRIBUTE_HEAP_FEATURES \
    (PsAttributeValue(PsAttributeHeapFeatures, FALSE, TRUE, FALSE) | PS_ATTRIBUTE_USER_COPY)
#define PS_ATTRIBUTE_CONTAINMENT_CONFIGURATION \
    PsAttributeValue(PsAttributeContainmentConfiguration, FALSE, TRUE, FALSE) // 0x20023 on 24H2, 0x20024 on 27H2
#define PS_ATTRIBUTE_ISOLATION_CONFIGURATION \
    PsAttributeValue(PsAttributeIsolationConfiguration, FALSE, TRUE, FALSE) // 0x20024 on 24H2, 0x20025 on 27H2
#if (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)
#define PS_ATTRIBUTE_SME_VECTOR_LENGTH \
    PsAttributeValue(PsAttributeSmeVectorLength, FALSE, TRUE, FALSE)
#define PS_ATTRIBUTE_BASIC_PROCESS \
    (PsAttributeValue(PsAttributeBasicProcess, FALSE, TRUE, FALSE) | PS_ATTRIBUTE_USER_COPY)
#define PS_ATTRIBUTE_PRIMARY_GROUP \
    PsAttributeValue(PsAttributePrimaryGroup, TRUE, TRUE, FALSE)
#endif

// end_rev

// begin_private

typedef struct _PS_ATTRIBUTE
{
    ULONG_PTR Attribute;
    SIZE_T Size;
    union
    {
        ULONG_PTR Value;
        PVOID ValuePtr;
    };
    PSIZE_T ReturnLength;
} PS_ATTRIBUTE, *PPS_ATTRIBUTE;

_Struct_size_bytes_(TotalLength)
typedef struct _PS_ATTRIBUTE_LIST
{
    SIZE_T TotalLength;
    PS_ATTRIBUTE Attributes[1];
} PS_ATTRIBUTE_LIST, *PPS_ATTRIBUTE_LIST;

typedef struct _PS_MEMORY_RESERVE
{
    PVOID ReserveAddress;
    SIZE_T ReserveSize;
} PS_MEMORY_RESERVE, *PPS_MEMORY_RESERVE;

typedef enum _PS_STD_HANDLE_STATE
{
    PsNeverDuplicate,
    PsRequestDuplicate, // duplicate standard handles specified by PseudoHandleMask, and only if StdHandleSubsystemType matches the image subsystem
    PsAlwaysDuplicate, // always duplicate standard handles
    PsMaxStdHandleStates
} PS_STD_HANDLE_STATE;

// begin_rev
#define PS_STD_INPUT_HANDLE 0x1
#define PS_STD_OUTPUT_HANDLE 0x2
#define PS_STD_ERROR_HANDLE 0x4
// end_rev

typedef struct _PS_STD_HANDLE_INFO
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG StdHandleState : 2; // PS_STD_HANDLE_STATE
            ULONG PseudoHandleMask : 3; // PS_STD_*
        };
    };
    ULONG StdHandleSubsystemType;
} PS_STD_HANDLE_INFO, *PPS_STD_HANDLE_INFO;

/**
 * Access flags embedded in a trustlet creation attribute's high byte.
 * The kernel places Trustlet/Ntos/WriteHandle/ReadHandle in bits 0/1/2/3 of this byte.
 * IsTrustletCreateAttributeWellFormed rejects the high four bits; they must remain zero.
 */
typedef union _PS_TRUSTLET_ATTRIBUTE_ACCESSRIGHTS
{
    UCHAR AccessRights;
    struct
    {
        UCHAR Trustlet : 1;
        UCHAR Ntos : 1;
        UCHAR WriteHandle : 1;
        UCHAR ReadHandle : 1;
        UCHAR Reserved : 4; // Validated as zero, not additional access rights.
    } DUMMYSTRUCTNAME;
} PS_TRUSTLET_ATTRIBUTE_ACCESSRIGHTS, *PPS_TRUSTLET_ATTRIBUTE_ACCESSRIGHTS;

typedef union _PS_TRUSTLET_ATTRIBUTE_TYPE
{
    ULONG AttributeType;
    struct
    {
        UCHAR Version;
        UCHAR DataCount;
        UCHAR SemanticType;
        PS_TRUSTLET_ATTRIBUTE_ACCESSRIGHTS AccessRights;
    } DUMMYSTRUCTNAME;
} PS_TRUSTLET_ATTRIBUTE_TYPE, *PPS_TRUSTLET_ATTRIBUTE_TYPE;

typedef struct _PS_TRUSTLET_ATTRIBUTE_HEADER
{
    PS_TRUSTLET_ATTRIBUTE_TYPE AttributeType;
    ULONG InstanceNumber : 8;
    ULONG Reserved : 24;
} PS_TRUSTLET_ATTRIBUTE_HEADER, *PPS_TRUSTLET_ATTRIBUTE_HEADER;

typedef struct _PS_TRUSTLET_ATTRIBUTE_DATA
{
    PS_TRUSTLET_ATTRIBUTE_HEADER Header;
    ULONGLONG Data[1];
} PS_TRUSTLET_ATTRIBUTE_DATA, *PPS_TRUSTLET_ATTRIBUTE_DATA;

typedef struct _PS_TRUSTLET_CREATE_ATTRIBUTES
{
    ULONGLONG TrustletIdentity;
    PS_TRUSTLET_ATTRIBUTE_DATA Attributes[1];
} PS_TRUSTLET_CREATE_ATTRIBUTES, *PPS_TRUSTLET_CREATE_ATTRIBUTES;

// private
typedef struct _PS_BNO_ISOLATION_PARAMETERS
{
    UNICODE_STRING IsolationPrefix;
    ULONG HandleCount;
    PVOID *Handles;
    BOOLEAN IsolationEnabled;
} PS_BNO_ISOLATION_PARAMETERS, *PPS_BNO_ISOLATION_PARAMETERS;

// private
/**
 * Packs the existing ARM64 SVE process-creation attribute into one ULONG.
 * VectorLength and FlagsReserved are consecutive fields, not independent
 * union alternatives. ARM64 runtime acceptance is architecture-dependent.
 */
typedef union _PS_PROCESS_CREATION_SVE_VECTOR_LENGTH
{
    ULONG Value;
    struct
    {
        ULONG VectorLength : 24;
        ULONG FlagsReserved : 8;
    } DUMMYSTRUCTNAME;
} PS_PROCESS_CREATION_SVE_VECTOR_LENGTH, *PPS_PROCESS_CREATION_SVE_VECTOR_LENGTH;

// private
/**
 * The PS_PROCESS_CREATION_SME_VECTOR_LENGTH structure specifies the ARM64 SME vector length for a new process.
 */
typedef struct _PS_PROCESS_CREATION_SME_VECTOR_LENGTH
{
    union
    {
        ULONG Data;
        struct
        {
            ULONG VectorLength : 24;
            ULONG FlagsReserved : 8;
        } DUMMYSTRUCTNAME;
    } DUMMYUNIONNAME;
    ULONG Reserved;
} PS_PROCESS_CREATION_SME_VECTOR_LENGTH, *PPS_PROCESS_CREATION_SME_VECTOR_LENGTH;

// private
/**
 * The PROCESS_CREATION_HEAP_FEATURES_ENABLEMENT enumeration defines the states of a heap feature for a new process.
 */
typedef enum _PROCESS_CREATION_HEAP_FEATURES_ENABLEMENT
{
    ProcessCreationHeapFeatureDefault,
    ProcessCreationHeapFeatureEnable,
    ProcessCreationHeapFeatureMax
} PROCESS_CREATION_HEAP_FEATURES_ENABLEMENT, *PPROCESS_CREATION_HEAP_FEATURES_ENABLEMENT;

// private
/**
 * The PROCESS_CREATION_HEAP_FEATURES structure specifies the heap features for a new process.
 */
typedef struct _PROCESS_CREATION_HEAP_FEATURES
{
    ULONG64 SegmentHeap : 2; // PROCESS_CREATION_HEAP_FEATURES_ENABLEMENT
    ULONG64 Reserved : 62;
} PROCESS_CREATION_HEAP_FEATURES, *PPROCESS_CREATION_HEAP_FEATURES;

// private
/**
 * The PROCESS_CREATION_BASIC_PROCESS_MODULE structure describes a module mapped into a new basic process.
 */
typedef struct _PROCESS_CREATION_BASIC_PROCESS_MODULE
{
    HANDLE ImageSectionHandle;
    PCWSTR BaseDllName;
} PROCESS_CREATION_BASIC_PROCESS_MODULE, *PPROCESS_CREATION_BASIC_PROCESS_MODULE;

// private
/**
 * The PROCESS_CREATION_BASIC_PROCESS structure specifies the parameters for a new basic process.
 * \remarks This is the Win32 layout. PsAttributeBasicProcess takes a 16-byte header followed by 24-byte entries.
 */
typedef struct _PROCESS_CREATION_BASIC_PROCESS
{
    ULONG BasicProcessVersion;
    ULONG Flags;
    ULONG ModuleCount;
    _Field_size_(ModuleCount) PPROCESS_CREATION_BASIC_PROCESS_MODULE Modules;
} PROCESS_CREATION_BASIC_PROCESS, *PPROCESS_CREATION_BASIC_PROCESS;

// private
/**
 * The SE_CONTAINMENT_CONFIGURATION structure specifies the containment configuration for a new process.
 */
typedef struct _SE_CONTAINMENT_CONFIGURATION
{
    ULONG Version;
    struct _SECURITY_CONTAINMENT_CONFIGURATION *Configuration;
    _Field_size_(AppContainerHandleCount) PHANDLE AppContainerHandleList;
    ULONG AppContainerHandleCount;
} SE_CONTAINMENT_CONFIGURATION, *PSE_CONTAINMENT_CONFIGURATION;

// private
/**
 * The SE_ISOLATION_CONFIGURATION structure specifies the isolation configuration for a new process.
 */
typedef struct _SE_ISOLATION_CONFIGURATION
{
    ULONG Version;
    struct _SECURITY_ISOLATION_CONFIGURATION *Configuration;
} SE_ISOLATION_CONFIGURATION, *PSE_ISOLATION_CONFIGURATION;

// private
/**
 * The SE_ISOLATION_POLICY_OPTION enumeration defines the indices into the process isolation policy options map.
 * \remarks Each option is a two-bit value in SE_ISOLATION_POLICY_OPTIONS_MAP.
 */
typedef enum _SE_ISOLATION_POLICY_OPTION
{
    SE_ISOLATION_POLICY_OPTION_PROTECTION_ENABLED,
    SE_ISOLATION_POLICY_OPTION_BLOCK_DEBUGGING,
    SE_ISOLATION_POLICY_OPTION_NEVER_INHERIT_FROM_PARENT,
    SE_ISOLATION_POLICY_OPTION_ALLOW_INHERIT_FROM_ANY_IDENTITY,
    SE_ISOLATION_POLICY_OPTION_SHARE_INSTANCE_WITH_CHILDREN,
    SE_ISOLATION_POLICY_OPTION_REQUIRE_SIGNING,
    SE_ISOLATION_POLICY_OPTION_REQUIRE_SIGNED_LIBRARIES,
    SE_ISOLATION_POLICY_OPTION_BLOCK_UI_ACCESS,
    SE_ISOLATION_POLICY_OPTION_BLOCK_EXTERNAL_HOOK,
    SE_ISOLATION_POLICY_OPTION_BLOCK_HANDLE_ACCESS,
    SE_ISOLATION_POLICY_OPTION_BLOCK_WINDOW_MESSAGES,
    SE_ISOLATION_POLICY_OPTION_BLOCK_SYNTHETIC_INPUT,
    SE_ISOLATION_POLICY_OPTION_MAX
} SE_ISOLATION_POLICY_OPTION, *PSE_ISOLATION_POLICY_OPTION;

// private
/**
 * The SE_ISOLATION_POLICY_OPTIONS_MAP structure contains the process isolation policy options.
 *
 * This is the administrative override for the tamper protection policy of a process. The kernel reads it from the
 * AntiTamperOptions value of the Image File Execution Options key and merges it with the application manifest policy and
 * the SECURITY_ISOLATION_CONFIGURATION specified by PsAttributeIsolationConfiguration.
 *
 * Each SE_ISOLATION_POLICY_OPTION is a two-bit value: (Map[0] >> (Option * 2)) & 3
 * 0 - Not configured.
 * 1 - The option is enabled.
 * 2 - The option is disabled.
 * 3 - Invalid.
 *
 * \remarks The entire map is ignored unless SE_ISOLATION_POLICY_OPTION_PROTECTION_ENABLED is 1, when any option is 3, or
 * when any bits are set at or above SE_ISOLATION_POLICY_OPTION_MAX. Verified on 27H2 (29728).
 */
typedef struct _SE_ISOLATION_POLICY_OPTIONS_MAP
{
    ULONG64 Map[1];
} SE_ISOLATION_POLICY_OPTIONS_MAP, *PSE_ISOLATION_POLICY_OPTIONS_MAP;

// private
/**
 * Indices into the process mitigation option map, not PROCESS_MITIGATION_POLICY Infoclass.
 * Values 34-39 retain their kernel-defined indices. Preserving
 * the retired XFG slot prevents CET, redirection, core-sharing and FSCTL options
 * from addressing the wrong policy bits.
 */
typedef enum _PS_MITIGATION_OPTION
{
    PS_MITIGATION_OPTION_NX,
    PS_MITIGATION_OPTION_SEHOP,
    PS_MITIGATION_OPTION_FORCE_RELOCATE_IMAGES,
    PS_MITIGATION_OPTION_HEAP_TERMINATE,
    PS_MITIGATION_OPTION_BOTTOM_UP_ASLR,
    PS_MITIGATION_OPTION_HIGH_ENTROPY_ASLR,
    PS_MITIGATION_OPTION_STRICT_HANDLE_CHECKS,
    PS_MITIGATION_OPTION_WIN32K_SYSTEM_CALL_DISABLE,
    PS_MITIGATION_OPTION_EXTENSION_POINT_DISABLE,
    PS_MITIGATION_OPTION_PROHIBIT_DYNAMIC_CODE,
    PS_MITIGATION_OPTION_CONTROL_FLOW_GUARD,
    PS_MITIGATION_OPTION_BLOCK_NON_MICROSOFT_BINARIES,
    PS_MITIGATION_OPTION_FONT_DISABLE,
    PS_MITIGATION_OPTION_IMAGE_LOAD_NO_REMOTE,
    PS_MITIGATION_OPTION_IMAGE_LOAD_NO_LOW_LABEL,
    PS_MITIGATION_OPTION_IMAGE_LOAD_PREFER_SYSTEM32,
    PS_MITIGATION_OPTION_RETURN_FLOW_GUARD,
    PS_MITIGATION_OPTION_LOADER_INTEGRITY_CONTINUITY,
    PS_MITIGATION_OPTION_STRICT_CONTROL_FLOW_GUARD,
    PS_MITIGATION_OPTION_RESTRICT_SET_THREAD_CONTEXT,
    PS_MITIGATION_OPTION_ROP_STACKPIVOT, // since REDSTONE3
    PS_MITIGATION_OPTION_ROP_CALLER_CHECK,
    PS_MITIGATION_OPTION_ROP_SIMEXEC,
    PS_MITIGATION_OPTION_EXPORT_ADDRESS_FILTER,
    PS_MITIGATION_OPTION_EXPORT_ADDRESS_FILTER_PLUS,
    PS_MITIGATION_OPTION_RESTRICT_CHILD_PROCESS_CREATION,
    PS_MITIGATION_OPTION_IMPORT_ADDRESS_FILTER,
    PS_MITIGATION_OPTION_MODULE_TAMPERING_PROTECTION,
    PS_MITIGATION_OPTION_RESTRICT_INDIRECT_BRANCH_PREDICTION,
    PS_MITIGATION_OPTION_SPECULATIVE_STORE_BYPASS_DISABLE, // since REDSTONE5
    PS_MITIGATION_OPTION_ALLOW_DOWNGRADE_DYNAMIC_CODE_POLICY,
    PS_MITIGATION_OPTION_CET_USER_SHADOW_STACKS,
    PS_MITIGATION_OPTION_USER_CET_SET_CONTEXT_IP_VALIDATION, // since 21H1
    PS_MITIGATION_OPTION_BLOCK_NON_CET_BINARIES,
    PS_MITIGATION_OPTION_RESERVED_WAS_XFG = 34, // Retired slot; do not renumber later options.
    PS_MITIGATION_OPTION_POINTER_AUTH_USER_IP = 35,
    PS_MITIGATION_OPTION_CET_DYNAMIC_APIS_OUT_OF_PROC_ONLY = 36,
    PS_MITIGATION_OPTION_REDIRECTION_TRUST, // since 22H1
    PS_MITIGATION_OPTION_RESTRICT_CORE_SHARING,
    PS_MITIGATION_OPTION_FSCTL_SYSTEM_CALL_DISABLE, // since 24H2
    PS_MITIGATION_OPTION_NTLM_AUTHENTICATION_BLOCK, // since 27H2
} PS_MITIGATION_OPTION;

// windows-internals-book:"Chapter 5"
typedef enum _PS_CREATE_STATE
{
    PsCreateInitialState,
    PsCreateFailOnFileOpen,
    PsCreateFailOnSectionCreate,
    PsCreateFailExeFormat,
    PsCreateFailMachineMismatch,
    PsCreateFailExeName, // Debugger specified
    PsCreateSuccess,
    PsCreateMaximumStates
} PS_CREATE_STATE;

_Struct_size_bytes_(Size)
typedef struct _PS_CREATE_INFO
{
    SIZE_T Size;
    PS_CREATE_STATE State;
    union
    {
        // PsCreateInitialState
        struct
        {
            union
            {
                ULONG InitFlags;
                struct
                {
                    UCHAR WriteOutputOnExit : 1;
                    UCHAR DetectManifest : 1;
                    UCHAR IFEOSkipDebugger : 1;
                    UCHAR IFEODoNotPropagateKeyState : 1;
                    UCHAR SpareBits1 : 4;
                    UCHAR SpareBits2 : 8;
                    USHORT ProhibitedImageCharacteristics : 16;
                };
            };
            ACCESS_MASK AdditionalFileAccess;
        } InitState;

        // PsCreateFailOnSectionCreate
        struct
        {
            HANDLE FileHandle;
        } FailSection;

        // PsCreateFailExeFormat
        struct
        {
            USHORT DllCharacteristics;
        } ExeFormat;

        // PsCreateFailExeName
        struct
        {
            HANDLE IFEOKey;
        } ExeName;

        // PsCreateSuccess
        struct
        {
            union
            {
                ULONG OutputFlags;
                struct
                {
                    UCHAR ProtectedProcess : 1;
                    UCHAR AddressSpaceOverride : 1;
                    UCHAR DevOverrideEnabled : 1; // from Image File Execution Options
                    UCHAR ManifestDetected : 1;
                    UCHAR ProtectedProcessLight : 1;
                    UCHAR TamperProtectedProcess : 1;
                    UCHAR SpareBits1 : 2;
                    UCHAR SpareBits2 : 8;
                    USHORT SpareBits3 : 16;
                };
            };
            HANDLE FileHandle;
            HANDLE SectionHandle;
            ULONGLONG UserProcessParametersNative;
            ULONG UserProcessParametersWow64;
            ULONG CurrentParameterFlags;
            ULONGLONG PebAddressNative;
            ULONG PebAddressWow64;
            ULONGLONG ManifestAddress;
            ULONG ManifestSize;
        } SuccessState;
    };
} PS_CREATE_INFO, *PPS_CREATE_INFO;

// end_private

/**
 * Creates a new process and primary thread.
 *
 * \param ProcessHandle A pointer to a handle that receives the process object handle.
 * \param ThreadHandle A pointer to a handle that receives the thread object handle.
 * \param ProcessDesiredAccess The access rights desired for the process object.
 * \param ThreadDesiredAccess The access rights desired for the thread object.
 * \param ProcessObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new process.
 * \param ThreadObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \param ProcessFlags Flags that control the creation of the process. These flags are defined as PROCESS_CREATE_FLAGS_*.
 * \param ThreadFlags Flags that control the creation of the thread. These flags are defined as THREAD_CREATE_FLAGS_*.
 * \param ProcessParameters Optional. A pointer to a RTL_USER_PROCESS_PARAMETERS structure that specifies the parameters for the new process.
 * \param CreateInfo A pointer to a PS_CREATE_INFO structure that specifies additional information for the process creation.
 * \param AttributeList Optional. A pointer to a list of attributes for the process and thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates a process and initial thread together, with separate desired access masks and owned output handles.
 * ProcessParameters, PS_CREATE_INFO and PS_ATTRIBUTE_LIST have different roles; CreateInfo is an input/output
 * state record, not just a size. The native thread-creation flag prefilter accepts only bit 0x1 here, unlike
 * NtCreateThreadEx. WoW64 converts pointer-bearing creation records and attributes; do not forward a 32-bit
 * layout as an x64 structure.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateUserProcess(
    _Out_ PHANDLE ProcessHandle,
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK ProcessDesiredAccess,
    _In_ ACCESS_MASK ThreadDesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ProcessObjectAttributes,
    _In_opt_ PCOBJECT_ATTRIBUTES ThreadObjectAttributes,
    _In_ ULONG ProcessFlags, // PROCESS_CREATE_FLAGS_*
    _In_ ULONG ThreadFlags, // THREAD_CREATE_FLAGS_*
    _In_opt_ PRTL_USER_PROCESS_PARAMETERS ProcessParameters,
    _Inout_ PPS_CREATE_INFO CreateInfo,
    _In_opt_ PPS_ATTRIBUTE_LIST AttributeList
    );

// begin_rev
#define THREAD_CREATE_FLAGS_NONE 0x00000000
#define THREAD_CREATE_FLAGS_CREATE_SUSPENDED 0x00000001 // NtCreateUserProcess & NtCreateThreadEx
#define THREAD_CREATE_FLAGS_SKIP_THREAD_ATTACH 0x00000002 // NtCreateThreadEx only
#define THREAD_CREATE_FLAGS_HIDE_FROM_DEBUGGER 0x00000004 // NtCreateThreadEx only
#define THREAD_CREATE_FLAGS_LOADER_WORKER 0x00000010 // NtCreateThreadEx only // since THRESHOLD
#define THREAD_CREATE_FLAGS_SKIP_LOADER_INIT 0x00000020 // NtCreateThreadEx only // since REDSTONE2
#define THREAD_CREATE_FLAGS_BYPASS_PROCESS_FREEZE 0x00000040 // NtCreateThreadEx only // since 19H1
// end_rev

/**
 * A pointer to a user-defined function that serves as the starting routine for a new thread.
 *
 * \param ThreadParameter A pointer to a variable that is passed to the thread.
 * \return NTSTATUS Successful or errant status.
 */
typedef _Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS NTAPI USER_THREAD_START_ROUTINE(
    _In_ PVOID ThreadParameter
    );
typedef USER_THREAD_START_ROUTINE* PUSER_THREAD_START_ROUTINE;

/**
 * Creates a new thread in the specified process.
 *
 * \param ThreadHandle A pointer to a handle that receives the thread object handle.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \param ProcessHandle A handle to the process in which the thread is to be created.
 * \param StartRoutine A pointer to the application-defined function to be executed by the thread.
 * \param Argument Optional. A pointer to a variable that is passed to the thread.
 * \param CreateFlags Flags that control the creation of the thread. These flags are defined as THREAD_CREATE_FLAGS_*.
 * \param ZeroBits The number of zero bits in the starting address of the thread's stack.
 * \param StackSize The initial size of the thread's stack, in bytes.
 * \param MaximumStackSize The maximum size of the thread's stack, in bytes.
 * \param AttributeList Optional. A pointer to a list of attributes for the thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates a thread at StartRoutine with Argument, allocating its initial stack rather than consuming
 * INITIAL_TEB. Requires PROCESS_CREATE_THREAD (0x2) on the target process.
 * THREAD_CREATE_FLAGS_CREATE_SUSPENDED keeps the new thread from executing until resumed. Stack sizes are byte
 * quantities; zero requests defaults. Keep the callback valid for the thread lifetime and close the owned
 * thread handle after the required completion synchronization.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateThreadEx(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ HANDLE ProcessHandle,
    _In_ PUSER_THREAD_START_ROUTINE StartRoutine,
    _In_opt_ PVOID Argument,
    _In_ ULONG CreateFlags, // THREAD_CREATE_FLAGS_*
    _In_ SIZE_T ZeroBits,
    _In_ SIZE_T StackSize,
    _In_ SIZE_T MaximumStackSize,
    _In_opt_ PPS_ATTRIBUTE_LIST AttributeList
    );

#endif // PHNT_MODE != PHNT_MODE_KERNEL

//
// Job objects
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)

// JOBOBJECTINFOCLASS
// Note: We don't use an enum since it conflicts with the Windows SDK.
#define JOBOBJECTINFOCLASS ULONG
#define JobObjectBasicAccountingInformation 1                       // q: JOBOBJECT_BASIC_ACCOUNTING_INFORMATION
#define JobObjectBasicLimitInformation 2                            // qs: JOBOBJECT_BASIC_LIMIT_INFORMATION
#define JobObjectBasicProcessIdList 3                               // q: JOBOBJECT_BASIC_PROCESS_ID_LIST
#define JobObjectBasicUIRestrictions 4                              // qs: JOBOBJECT_BASIC_UI_RESTRICTIONS
#define JobObjectSecurityLimitInformation 5                         // qs: JOBOBJECT_SECURITY_LIMIT_INFORMATION
#define JobObjectEndOfJobTimeInformation 6                          // qs: JOBOBJECT_END_OF_JOB_TIME_INFORMATION
#define JobObjectAssociateCompletionPortInformation 7               // s: JOBOBJECT_ASSOCIATE_COMPLETION_PORT
#define JobObjectBasicAndIoAccountingInformation 8                  // q: JOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION
#define JobObjectExtendedLimitInformation 9                         // qs: JOBOBJECT_EXTENDED_LIMIT_INFORMATION[V2]
#define JobObjectJobSetInformation 10                               // q: JOBOBJECT_JOBSET_INFORMATION
#define JobObjectGroupInformation 11                                // q: USHORT
#define JobObjectNotificationLimitInformation 12                    // q: JOBOBJECT_NOTIFICATION_LIMIT_INFORMATION
#define JobObjectLimitViolationInformation 13                       // q: JOBOBJECT_LIMIT_VIOLATION_INFORMATION
#define JobObjectGroupInformationEx 14                              // qs: GROUP_AFFINITY (ARRAY)
#define JobObjectCpuRateControlInformation 15                       // qs: JOBOBJECT_CPU_RATE_CONTROL_INFORMATION
#define JobObjectCompletionFilter 16                                // qs: ULONG
#define JobObjectCompletionCounter 17                               // qs: ULONG64
#define JobObjectFreezeInformation 18                               // qs: JOBOBJECT_FREEZE_INFORMATION
#define JobObjectExtendedAccountingInformation 19                   // qs: JOBOBJECT_EXTENDED_ACCOUNTING_INFORMATION
#define JobObjectWakeInformation 20                                 // qs: JOBOBJECT_WAKE_INFORMATION
#define JobObjectBackgroundInformation 21                           // qs: BOOLEAN
#define JobObjectSchedulingRankBiasInformation 22                   // s: JOBOBJECT_SCHEDULING_RANK_BIAS_INFORMATION
#define JobObjectTimerVirtualizationInformation 23                  // s: JOBOBJECT_TIMER_VIRTUALIZATION_INFORMATION
#define JobObjectCycleTimeNotification 24                           // s: JOBOBJECT_CYCLE_TIME_NOTIFICATION
#define JobObjectClearEvent 25                                      // s: HANDLE
#define JobObjectInterferenceInformation 26                         // q: JOBOBJECT_INTERFERENCE_INFORMATION
#define JobObjectClearPeakJobMemoryUsed 27                          // s: NULL
#define JobObjectMemoryUsageInformation 28                          // q: JOBOBJECT_MEMORY_USAGE_INFORMATION // JOBOBJECT_MEMORY_USAGE_INFORMATION_V2
#define JobObjectSharedCommit 29                                    // q: JOBOBJECT_SHARED_COMMIT
#define JobObjectContainerId 30                                     // q: JOBOBJECT_CONTAINER_IDENTIFIER_V2
#define JobObjectIoRateControlInformation 31                        // qs: JOBOBJECT_IO_RATE_CONTROL_INFORMATION_NATIVE, JOBOBJECT_IO_RATE_CONTROL_INFORMATION_NATIVE_V2, JOBOBJECT_IO_RATE_CONTROL_INFORMATION_NATIVE_V3
#define JobObjectNetRateControlInformation 32                       // qs: JOBOBJECT_NET_RATE_CONTROL_INFORMATION
#define JobObjectNotificationLimitInformation2 33                   // qs: JOBOBJECT_NOTIFICATION_LIMIT_INFORMATION_2
#define JobObjectLimitViolationInformation2 34                      // qs: JOBOBJECT_LIMIT_VIOLATION_INFORMATION_2
#define JobObjectCreateSilo 35                                      // s: NULL
#define JobObjectSiloBasicInformation 36                            // q: SILOOBJECT_BASIC_INFORMATION
#define JobObjectSiloRootDirectory 37                               // q: SILOOBJECT_ROOT_DIRECTORY
#define JobObjectServerSiloBasicInformation 38                      // q: SERVERSILO_BASIC_INFORMATION
#define JobObjectServerSiloUserSharedData 39                        // q: SILO_USER_SHARED_DATA // NtQueryInformationJobObject(NULL, 39, Buffer, sizeof(SILO_USER_SHARED_DATA), 0);
#define JobObjectServerSiloInitialize 40                            // qs: SERVERSILO_INIT_INFORMATION
#define JobObjectServerSiloRunningState 41                          // s: ULONG
#define JobObjectIoAttribution 42                                   // q: JOBOBJECT_IO_ATTRIBUTION_INFORMATION
#define JobObjectMemoryPartitionInformation 43                      // s: JOBOBJECT_MEMORY_PARTITION_INFORMATION // q: BOOLEAN (TRUE if a partition is assigned)
#define JobObjectContainerTelemetryId 44                            // qs: GUID // NtSetInformationJobObject(_In_ PGUID, 44, _In_ PGUID, sizeof(GUID)); // daxexec
#define JobObjectSiloSystemRoot 45                                  // s: UNICODE_STRING
#define JobObjectEnergyTrackingState 46                             // qs: JOBOBJECT_ENERGY_TRACKING_STATE (8 bytes)
#define JobObjectThreadImpersonationInformation 47                  // qs: BOOLEAN
#define JobObjectIoPriorityLimit 48                                 // qs: JOBOBJECT_IO_PRIORITY_LIMIT
#define JobObjectPagePriorityLimit 49                               // qs: JOBOBJECT_PAGE_PRIORITY_LIMIT
#define JobObjectServerSiloDiagnosticInformation 50                 // q: SERVERSILO_DIAGNOSTIC_INFORMATION // since 24H2
#define JobObjectNetworkAccountingInformation 51                    // q: JOBOBJECT_NETWORK_ACCOUNTING_INFORMATION
#define JobObjectCpuPartition 52                                    // qs: JOBOBJECT_CPU_PARTITION_INFORMATION // since 25H2
#define JobObjectPowerThrottlingInformation 53                      // s: JOBOBJECT_POWER_THROTTLING_INFORMATION // since 27H2
#define MaxJobObjectInfoClass 54

// rev // extended limit v2
#define JOB_OBJECT_LIMIT_SILO_READY 0x00400000

/**
 * The JOBOBJECT_EXTENDED_LIMIT_INFORMATION_V2 structure contains basic and extended limit information for a job object.
 *
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_extended_limit_information
 */
typedef struct _JOBOBJECT_EXTENDED_LIMIT_INFORMATION_V2
{
    JOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimitInformation;
    IO_COUNTERS IoInfo;
    SIZE_T ProcessMemoryLimit;
    SIZE_T JobMemoryLimit;
    SIZE_T PeakProcessMemoryUsed;
    SIZE_T PeakJobMemoryUsed;
    SIZE_T JobTotalMemoryLimit;
} JOBOBJECT_EXTENDED_LIMIT_INFORMATION_V2, *PJOBOBJECT_EXTENDED_LIMIT_INFORMATION_V2;

// private
typedef struct _JOBOBJECT_SCHEDULING_RANK_BIAS_INFORMATION
{
    BOOLEAN SchedulingRankBias;
} JOBOBJECT_SCHEDULING_RANK_BIAS_INFORMATION, *PJOBOBJECT_SCHEDULING_RANK_BIAS_INFORMATION;

// private
typedef struct _JOBOBJECT_TIMER_VIRTUALIZATION_INFORMATION
{
    BOOLEAN TimerVirtualizationEnabled;
} JOBOBJECT_TIMER_VIRTUALIZATION_INFORMATION, *PJOBOBJECT_TIMER_VIRTUALIZATION_INFORMATION;

// private
typedef struct _JOBOBJECT_CYCLE_TIME_NOTIFICATION
{
    ULONG64 CycleTime;
} JOBOBJECT_CYCLE_TIME_NOTIFICATION, *PJOBOBJECT_CYCLE_TIME_NOTIFICATION;

// private
typedef struct _JOBOBJECT_SHARED_COMMIT
{
    ULONG64 SharedCommit;
} JOBOBJECT_SHARED_COMMIT, *PJOBOBJECT_SHARED_COMMIT;

// private
typedef struct _JOBOBJECT_MEMORY_PARTITION_INFORMATION
{
    ULONG_PTR PartitionId;
} JOBOBJECT_MEMORY_PARTITION_INFORMATION, *PJOBOBJECT_MEMORY_PARTITION_INFORMATION;

// private
typedef struct _JOBOBJECT_CPU_PARTITION_INFORMATION
{
    ULONG_PTR PartitionId;
} JOBOBJECT_CPU_PARTITION_INFORMATION, *PJOBOBJECT_CPU_PARTITION_INFORMATION;

// rev
#define JOBOBJECT_POWER_THROTTLING_INFORMATION_VERSION 1
#define JOBOBJECT_POWER_THROTTLING_EXECUTION_SPEED 0x1

// rev
/**
 * The JOBOBJECT_POWER_THROTTLING_INFORMATION structure specifies the power throttling policy for a job object.
 *
 * \remarks StateMask and OverrideMask must be subsets of ControlMask. The kernel stores the three masks as
 * JOBOBJECT_POWER_THROTTLING_STATE. The structure and constant names are inferred.
 */
typedef struct _JOBOBJECT_POWER_THROTTLING_INFORMATION
{
    ULONG Version; // JOBOBJECT_POWER_THROTTLING_INFORMATION_VERSION
    ULONG ControlMask; // JOBOBJECT_POWER_THROTTLING_*
    ULONG StateMask;
    ULONG OverrideMask;
} JOBOBJECT_POWER_THROTTLING_INFORMATION, *PJOBOBJECT_POWER_THROTTLING_INFORMATION;

// private
typedef struct _JOBOBJECT_EXTENDED_ACCOUNTING_INFORMATION
{
    JOBOBJECT_BASIC_ACCOUNTING_INFORMATION BasicInfo;
    IO_COUNTERS IoInfo;
    PROCESS_DISK_COUNTERS DiskIoInfo;
    ULONG64 ContextSwitches;
    LARGE_INTEGER TotalCycleTime;
    ULONG64 ReadyTime;
    PROCESS_ENERGY_VALUES EnergyValues;
} JOBOBJECT_EXTENDED_ACCOUNTING_INFORMATION, *PJOBOBJECT_EXTENDED_ACCOUNTING_INFORMATION;

// private
typedef struct _JOBOBJECT_WAKE_INFORMATION
{
    HANDLE NotificationChannel;
    ULONG64 WakeCounters[PsMaxWakeReasons];
} JOBOBJECT_WAKE_INFORMATION, *PJOBOBJECT_WAKE_INFORMATION;

// private
typedef struct _JOBOBJECT_WAKE_INFORMATION_V1
{
    HANDLE NotificationChannel;
    ULONG64 WakeCounters[4];
} JOBOBJECT_WAKE_INFORMATION_V1, *PJOBOBJECT_WAKE_INFORMATION_V1;

// private
typedef struct _JOBOBJECT_INTERFERENCE_INFORMATION
{
    ULONG64 Count;
} JOBOBJECT_INTERFERENCE_INFORMATION, *PJOBOBJECT_INTERFERENCE_INFORMATION;

// private
typedef struct _JOBOBJECT_FREEZE_INFORMATION
{
    union
    {
        ULONG Flags;
        struct
        {
            ULONG FreezeOperation : 1;
            ULONG FilterOperation : 1;
            ULONG SwapOperation : 1;
            ULONG SkipGraphicsOptimizations : 1;
            ULONG Reserved : 28;
        };
    };
    BOOLEAN Freeze;
    BOOLEAN Swap;
    UCHAR Reserved0[2];
    JOBOBJECT_WAKE_FILTER WakeFilter;
} JOBOBJECT_FREEZE_INFORMATION, *PJOBOBJECT_FREEZE_INFORMATION;

// private
typedef struct _JOBOBJECT_CONTAINER_IDENTIFIER_V2
{
    GUID ContainerId;
    GUID ContainerTelemetryId;
    ULONG JobId;
} JOBOBJECT_CONTAINER_IDENTIFIER_V2, *PJOBOBJECT_CONTAINER_IDENTIFIER_V2;

// private
typedef struct _JOBOBJECT_MEMORY_USAGE_INFORMATION
{
    ULONG64 JobMemory;
    ULONG64 PeakJobMemoryUsed;
} JOBOBJECT_MEMORY_USAGE_INFORMATION, *PJOBOBJECT_MEMORY_USAGE_INFORMATION;

// private
typedef struct _JOBOBJECT_MEMORY_USAGE_INFORMATION_V2
{
    JOBOBJECT_MEMORY_USAGE_INFORMATION BasicInfo;
    ULONG64 JobSharedMemory;
    ULONG64 Reserved[2];
} JOBOBJECT_MEMORY_USAGE_INFORMATION_V2, *PJOBOBJECT_MEMORY_USAGE_INFORMATION_V2;

// private
typedef struct _SILO_USER_SHARED_DATA
{
    ULONG ServiceSessionId;
    ULONG ActiveConsoleId;
    LONGLONG ConsoleSessionForegroundProcessId;
    NT_PRODUCT_TYPE NtProductType;
    ULONG SuiteMask;
    ULONG SharedUserSessionId; // since RS2
    BOOLEAN IsMultiSessionSku;
    BOOLEAN IsStateSeparationEnabled;
    WCHAR NtSystemRoot[260];
    USHORT UserModeGlobalLogger[16];
    ULONG TimeZoneId; // since 21H2
    LONG TimeZoneBiasStamp;
    KSYSTEM_TIME TimeZoneBias;
    LARGE_INTEGER TimeZoneBiasEffectiveStart;
    LARGE_INTEGER TimeZoneBiasEffectiveEnd;
} SILO_USER_SHARED_DATA, *PSILO_USER_SHARED_DATA;

// rev
#define SILO_OBJECT_ROOT_DIRECTORY_SHADOW_ROOT 0x00000001
#define SILO_OBJECT_ROOT_DIRECTORY_INITIALIZE 0x00000002
#define SILO_OBJECT_ROOT_DIRECTORY_SHADOW_DOS_DEVICES 0x00000004

// private
typedef struct _SILOOBJECT_ROOT_DIRECTORY
{
    union
    {
        ULONG ControlFlags; // SILO_OBJECT_ROOT_DIRECTORY_*
        UNICODE_STRING Path;
    };
} SILOOBJECT_ROOT_DIRECTORY, *PSILOOBJECT_ROOT_DIRECTORY;

// private
typedef struct _SERVERSILO_INIT_INFORMATION
{
    HANDLE DeleteEvent;
    ULONG ContainerBuildNumber; // previously BOOLEAN IsDownlevelContainer
} SERVERSILO_INIT_INFORMATION, *PSERVERSILO_INIT_INFORMATION;

// private
/**
 * Queries or updates energy tracking for a job hierarchy (JobObjectEnergyTrackingState, 46).
 * The value is exactly 8 bytes: UpdateMask in the low ULONG and DesiredState in
 * the high ULONG. PspSetEnergyTrackingStateJobTree accepts only UpdateMask bits
 * 0x4 and 0x8, requires DesiredState to be a subset of UpdateMask, and checks
 * administrative access.
 */
typedef union _JOBOBJECT_ENERGY_TRACKING_STATE
{
    ULONG64 Value;
    struct
    {
        ULONG UpdateMask;
        ULONG DesiredState;
    } DUMMYSTRUCTNAME;
} JOBOBJECT_ENERGY_TRACKING_STATE, *PJOBOBJECT_ENERGY_TRACKING_STATE;

// private
typedef _Enum_is_bitflag_ enum _JOBOBJECT_IO_PRIORITY_LIMIT_FLAGS
{
    JOBOBJECT_IO_PRIORITY_LIMIT_ENABLE = 0x1,
    JOBOBJECT_IO_PRIORITY_LIMIT_VALID_FLAGS = 0x1,
} JOBOBJECT_IO_PRIORITY_LIMIT_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(JOBOBJECT_IO_PRIORITY_LIMIT_FLAGS);

// private
typedef struct _JOBOBJECT_IO_PRIORITY_LIMIT
{
    JOBOBJECT_IO_PRIORITY_LIMIT_FLAGS Flags;
    ULONG Priority;
} JOBOBJECT_IO_PRIORITY_LIMIT, *PJOBOBJECT_IO_PRIORITY_LIMIT;

// private
typedef _Enum_is_bitflag_ enum _JOBOBJECT_PAGE_PRIORITY_LIMIT_FLAGS
{
    JOBOBJECT_PAGE_PRIORITY_LIMIT_ENABLE = 0x1,
    JOBOBJECT_PAGE_PRIORITY_LIMIT_VALID_FLAGS = 0x1,
} JOBOBJECT_PAGE_PRIORITY_LIMIT_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(JOBOBJECT_PAGE_PRIORITY_LIMIT_FLAGS);

// private
typedef struct _JOBOBJECT_PAGE_PRIORITY_LIMIT
{
    JOBOBJECT_PAGE_PRIORITY_LIMIT_FLAGS Flags;
    ULONG Priority;
} JOBOBJECT_PAGE_PRIORITY_LIMIT, *PJOBOBJECT_PAGE_PRIORITY_LIMIT;

#if !defined(NTDDI_WIN11_GE) || (NTDDI_VERSION < NTDDI_WIN11_GE)
// private
typedef struct _SERVERSILO_DIAGNOSTIC_INFORMATION
{
    NTSTATUS ExitStatus;
    WCHAR CriticalProcessName[15];
} SERVERSILO_DIAGNOSTIC_INFORMATION, *PSERVERSILO_DIAGNOSTIC_INFORMATION;

// private
typedef struct _JOBOBJECT_NETWORK_ACCOUNTING_INFORMATION
{
    ULONG64 DataBytesIn;
    ULONG64 DataBytesOut;
} JOBOBJECT_NETWORK_ACCOUNTING_INFORMATION, *PJOBOBJECT_NETWORK_ACCOUNTING_INFORMATION;
#endif // !defined(NTDDI_WIN11_GE) || (NTDDI_VERSION < NTDDI_WIN11_GE)

/**
 * Creates or opens a job object.
 *
 * \param JobHandle A handle to the job object.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Creates a job for grouping process accounting and limits; a fresh job has no assigned processes.
 * ObjectAttributes may be NULL for an unnamed job. The returned handle grants requested access and is
 * caller-owned. Ordinary handle closure and JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE have different process-lifetime consequences.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateJobObject(
    _Out_ PHANDLE JobHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes
    );

/**
 * Opens an existing job object.
 *
 * \param JobHandle A handle to the job object.
 * \param DesiredAccess The access rights desired for the thread object.
 * \param ObjectAttributes Optional. A pointer to an OBJECT_ATTRIBUTES structure that specifies the attributes of the new thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Opens an existing named job with DesiredAccess through object-manager access checks and current-silo lookup.
 * It does not create a missing job or automatically grant all job rights. Close the returned handle with
 * NtClose; a query-only handle cannot set limits or terminate member processes.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtOpenJobObject(
    _Out_ PHANDLE JobHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCOBJECT_ATTRIBUTES ObjectAttributes
    );

/**
 * Assigns a process to an existing job object.
 *
 * \param JobHandle A handle to the job object to which the process will be associated. The handle must have the JOB_OBJECT_ASSIGN_PROCESS access right.
 * \param ProcessHandle A handle to the process to associate with the job object. The handle must have the PROCESS_SET_QUOTA and PROCESS_TERMINATE access rights.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires JOB_OBJECT_ASSIGN_PROCESS (0x1) on the job and PROCESS_SET_QUOTA | PROCESS_TERMINATE (0x101) on an
 * ordinary process handle. Assignment affects process lifetime/accounting and can be constrained by nesting
 * and existing job state. Closing a handle is not a general mechanism for removing an assigned process from its job.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAssignProcessToJobObject(
    _In_ HANDLE JobHandle,
    _In_ HANDLE ProcessHandle
    );

/**
 * Terminates all processes associated with the job object. If the job is nested, all processes currently associated with the job and all child jobs in the hierarchy are terminated.
 *
 * \param JobHandle A handle to the job whose processes will be terminated. The handle must have the JOB_OBJECT_TERMINATE access right.
 * \param ExitStatus The exit status to be used by all processes and threads in the job object.
 * \return NTSTATUS Successful or errant status.
 * \remarks Requires JOB_OBJECT_TERMINATE (0x8) and requests termination of member processes with ExitStatus. This is
 * not the same as closing a job handle. To verify completion for a particular process, wait on an owned
 * SYNCHRONIZE-capable process handle and inspect its exit status; do not infer completion solely from submission success.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtTerminateJobObject(
    _In_ HANDLE JobHandle,
    _In_ NTSTATUS ExitStatus
    );

/**
 * Checks if a process is associated with a job object.
 *
 * \param ProcessHandle A handle to the process to be checked.
 * \param JobHandle An optional handle to the job object. If this parameter is NULL, the function checks if the process is associated with any job object.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function can be used to determine if a process is running within a job object, which can be useful for
 * managing process resources and constraints.
 * \remarks Returns STATUS_PROCESS_IN_JOB (0x124) or STATUS_PROCESS_NOT_IN_JOB (0x123), both successful NTSTATUS values.
 * NT_SUCCESS alone cannot distinguish membership. A non-NULL job handle requires JOB_OBJECT_QUERY (0x4); NULL
 * asks about association with any job. Explicit job membership also accounts for the parent-job chain.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtIsProcessInJob(
    _In_ HANDLE ProcessHandle,
    _In_opt_ HANDLE JobHandle
    );

/**
 * Retrieves information about a job object.
 *
 * \param JobHandle An optional handle to the job object. If this parameter is NULL, the function retrieves information about the job object associated with the calling process.
 * \param JobObjectInformationClass The type of job object information to be retrieved.
 * \param JobObjectInformation A pointer to a buffer that receives the job object information.
 * \param JobObjectInformationLength The size of the buffer pointed to by the JobObjectInformation parameter.
 * \param ReturnLength An optional pointer to a variable that receives the size of the data returned.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function can be used to query various types of information about a job object, such as accounting
 * information, limit information, and process ID list.
 * \remarks The information class controls size, alignment and native/WoW64 conversion.
 * JobObjectBasicAccountingInformation is a 48-byte record; JobObjectExtendedLimitInformation contains
 * pointer-sized members and therefore differs by architecture. NULL JobHandle has current-job semantics for
 * supported classes, not the same behavior as an invalid non-NULL handle. Use a query-capable handle and bound
 * variable process-ID lists by returned capacity/counts.
 * \remarks The JobObjectIoAttribution path snapshots disk
 * I/O accounting using KeQueryUnbiasedInterruptTimePrecise. This is internal
 * accounting for that information class.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtQueryInformationJobObject(
    _In_opt_ HANDLE JobHandle,
    _In_ JOBOBJECTINFOCLASS JobObjectInformationClass,
    _Out_writes_bytes_(JobObjectInformationLength) PVOID JobObjectInformation,
    _In_ ULONG JobObjectInformationLength,
    _Out_opt_ PULONG ReturnLength
    );

/**
 * Sets information for a job object.
 *
 * \param JobHandle A handle to the job object.
 * \param JobObjectInformationClass The type of job object information to be set.
 * \param JobObjectInformation A pointer to a buffer that contains the job object information.
 * \param JobObjectInformationLength The size of the buffer pointed to by the JobObjectInformation parameter.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function can be used to set various types of information for a job object, such as limit information,
 * UI restrictions, and security limit information.
 * \remarks Changes limits or associations on the selected job, not on an arbitrary single process. Ordinary limit
 * updates require JOB_OBJECT_SET_ATTRIBUTES (0x2); class-specific rights and constraints can add requirements.
 * JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE makes closing the last job handle terminate associated processes, so
 * setting it is a lifecycle decision. Native and WoW64 pointer-bearing limit records are not layout-identical.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtSetInformationJobObject(
    _In_ HANDLE JobHandle,
    _In_ JOBOBJECTINFOCLASS JobObjectInformationClass,
    _In_reads_bytes_(JobObjectInformationLength) PVOID JobObjectInformation,
    _In_ ULONG JobObjectInformationLength
    );

/**
 * Creates a set of job objects.
 *
 * \param NumJob The number of job objects in the set.
 * \param UserJobSet A pointer to an array of JOB_SET_ARRAY structures that specify the job objects in the set.
 * \param Flags Reserved for future use. Must be zero.
 * \return NTSTATUS Successful or errant status.
 * \remarks This function can be used to create a set of job objects, which can be useful for managing groups of related processes.
 * \remarks This legacy service can resolve to a shared STATUS_NOT_SUPPORTED (0xC00000BB) stub. WoW64 nevertheless
 * converts a supplied JOB_SET_ARRAY before forwarding; do not use large counts merely to test
 * unsupported-service behavior. This legacy job-set call is not how modern nested-job assignment is established.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtCreateJobSet(
    _In_ ULONG NumJob,
    _In_reads_(NumJob) PJOB_SET_ARRAY UserJobSet,
    _In_ ULONG Flags
    );

#if (PHNT_VERSION >= PHNT_WINDOWS_10)
/**
 * The NtRevertContainerImpersonation routine reverts container impersonation on the current thread.
 *
 * \return NTSTATUS Successful or errant status.
 * \remarks Reverts current-thread container/work-on-behalf impersonation through PspRevertContainerImpersonation, not
 * the ordinary thread token impersonation API. Absence of the associated container state
 * returns STATUS_UNSUCCESSFUL. Do not treat it as a universal replacement for clearing ThreadImpersonationToken.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtRevertContainerImpersonation(
    VOID
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10)

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

//
// Reserve objects
//

#if (PHNT_MODE != PHNT_MODE_KERNEL)

// private
typedef enum _MEMORY_RESERVE_TYPE
{
    MemoryReserveUserApc, // 0: user APC reserve.
    MemoryReserveIoCompletion, // 1: reusable packet reserve for NtSetIoCompletionEx, not a wait-completion packet.
    MemoryReserveTypeMax
} MEMORY_RESERVE_TYPE;

/**
 * Allocates a typed reserve that can back a user APC or a reusable completion packet.
 * MemoryReserveIoCompletion is used with NtSetIoCompletionEx, not with the
 * NtAssociateWaitCompletionPacket family.
 *
 * \param[out] MemoryReserveHandle Receives a caller-owned handle; close with NtClose.
 * The inserted handle requests access 0x000F0003.
 * \param[in, optional] ObjectAttributes Optional name and object attributes. NULL
 * creates an unnamed reserve.
 * \param[in] Type MemoryReserveUserApc (0) or MemoryReserveIoCompletion (1).
 * Other Infoclass return STATUS_INVALID_PARAMETER.
 * \return NTSTATUS describing allocation, not an APC or completion's eventual status.
 * \remarks A completion reserve can be in use for only one outstanding packet.
 * Removing that packet releases the in-use state for reuse. It is not a raw buffer
 * returned to user mode, and the APC and completion reserve types are not interchangeable.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtAllocateReserveObject(
    _Out_ PHANDLE MemoryReserveHandle,
    _In_opt_ PCOBJECT_ATTRIBUTES ObjectAttributes,
    _In_ MEMORY_RESERVE_TYPE Type
    );

//
// Process snapshotting
//

// Capture/creation flags.
typedef _Enum_is_bitflag_ enum _PSSNT_CAPTURE_FLAGS
{
    PSSNT_CAPTURE_NONE                                = 0x00000000,
    PSSNT_CAPTURE_VA_CLONE                            = 0x00000001,
    PSSNT_CAPTURE_RESERVED_00000002                   = 0x00000002,
    PSSNT_CAPTURE_HANDLES                             = 0x00000004,
    PSSNT_CAPTURE_HANDLE_NAME_INFORMATION             = 0x00000008,
    PSSNT_CAPTURE_HANDLE_BASIC_INFORMATION            = 0x00000010,
    PSSNT_CAPTURE_HANDLE_TYPE_SPECIFIC_INFORMATION    = 0x00000020,
    PSSNT_CAPTURE_HANDLE_TRACE                        = 0x00000040,
    PSSNT_CAPTURE_THREADS                             = 0x00000080,
    PSSNT_CAPTURE_THREAD_CONTEXT                      = 0x00000100,
    PSSNT_CAPTURE_THREAD_CONTEXT_EXTENDED             = 0x00000200,
    PSSNT_CAPTURE_RESERVED_00000400                   = 0x00000400,
    PSSNT_CAPTURE_VA_SPACE                            = 0x00000800,
    PSSNT_CAPTURE_VA_SPACE_SECTION_INFORMATION        = 0x00001000,
    PSSNT_CAPTURE_IPT_TRACE                           = 0x00002000,
    PSSNT_CAPTURE_RESERVED_00004000                   = 0x00004000,

    PSSNT_CREATE_BREAKAWAY_OPTIONAL                   = 0x04000000,
    PSSNT_CREATE_BREAKAWAY                            = 0x08000000,
    PSSNT_CREATE_FORCE_BREAKAWAY                      = 0x10000000,
    PSSNT_CREATE_USE_VM_ALLOCATIONS                   = 0x20000000,
    PSSNT_CREATE_MEASURE_PERFORMANCE                  = 0x40000000,
    PSSNT_CREATE_RELEASE_SECTION                      = 0x80000000
} PSSNT_CAPTURE_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(PSSNT_CAPTURE_FLAGS);

typedef _Enum_is_bitflag_ enum _PSSNT_DUPLICATE_FLAGS
{
    PSSNT_DUPLICATE_NONE         = 0x00,
    PSSNT_DUPLICATE_CLOSE_SOURCE = 0x01
} PSSNT_DUPLICATE_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(PSSNT_DUPLICATE_FLAGS);

typedef enum _PSSNT_QUERY_INFORMATION_CLASS
{
    PSSNT_QUERY_PROCESS_INFORMATION = 0, // PSS_PROCESS_INFORMATION
    PSSNT_QUERY_VA_CLONE_INFORMATION = 1, // PSS_VA_CLONE_INFORMATION
    PSSNT_QUERY_AUXILIARY_PAGES_INFORMATION = 2, // PSS_AUXILIARY_PAGES_INFORMATION
    PSSNT_QUERY_VA_SPACE_INFORMATION = 3, // PSS_VA_SPACE_INFORMATION
    PSSNT_QUERY_HANDLE_INFORMATION = 4, // PSS_HANDLE_INFORMATION
    PSSNT_QUERY_THREAD_INFORMATION = 5, // PSS_THREAD_INFORMATION
    PSSNT_QUERY_HANDLE_TRACE_INFORMATION = 6, // PSS_HANDLE_TRACE_INFORMATION
    PSSNT_QUERY_PERFORMANCE_COUNTERS = 7 // PSS_PERFORMANCE_COUNTERS
} PSSNT_QUERY_INFORMATION_CLASS;

#define PSSNT_SIGNATURE_PSSD 'PSSD' // 0x50535344

#if (PHNT_VERSION >= PHNT_WINDOWS_8_1)
// rev
/**
 * The PssNtCaptureSnapshot routine captures a snapshot of the specified process.
 *
 * \param SnapshotHandle Pointer to a variable that receives the snapshot handle.
 * \param ProcessHandle Handle to the process.
 * \param CaptureFlags Flags indicating what to capture.
 * \param ThreadContextFlags Optional flags for capturing thread context.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtCaptureSnapshot(
    _Out_ PHANDLE SnapshotHandle,
    _In_ HANDLE ProcessHandle,
    _In_ PSSNT_CAPTURE_FLAGS CaptureFlags,
    _In_opt_ ULONG ThreadContextFlags
    );

// rev
/**
 * The PssNtDuplicateSnapshot routine duplicates a process snapshot from one process to another.
 *
 * \param SourceProcessHandle Handle to the source process.
 * \param SnapshotHandle Handle to the snapshot to duplicate.
 * \param TargetProcessHandle Handle to the target process.
 * \param TargetSnapshotHandle Pointer to a variable that receives the duplicated snapshot handle.
 * \param Flags Optional flags for duplication.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtDuplicateSnapshot(
    _In_ HANDLE SourceProcessHandle,
    _In_ HANDLE SnapshotHandle,
    _In_ HANDLE TargetProcessHandle,
    _Out_ PHANDLE TargetSnapshotHandle,
    _In_opt_ PSSNT_DUPLICATE_FLAGS Flags
    );

// rev
/**
 * The PssNtFreeSnapshot routine frees a snapshot.
 *
 * \param SnapshotHandle Handle to the snapshot to free.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtFreeSnapshot(
    _In_ HANDLE SnapshotHandle
    );

// rev
/**
 * The PssNtFreeRemoteSnapshot routine frees a remote process snapshot.
 *
 * \param ProcessHandle A handle to the process that contains the snapshot. The handle must have PROCESS_VM_READ, PROCESS_VM_OPERATION, and PROCESS_DUP_HANDLE rights.
 * \param SnapshotHandle Handle to the snapshot to free.
 * \return NTSTATUS Successful or errant status.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtFreeRemoteSnapshot(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE SnapshotHandle
    );

// rev
/**
 * The PssNtQuerySnapshot routine retrieves information from a native snapshot after PssNtValidateDescriptor.
 * The inspected client requires an exact class-specific BufferLength and returns STATUS_INFO_LENGTH_MISMATCH
 * for a different size. Embedded handles and pointers are not newly allocated ownership transfers. NULL snapshot
 * rejection occurs before output access; that limited path does not validate successful snapshot queries.
 *
 * \param SnapshotHandle Handle to the snapshot to query.
 * \param InformationClass Type of information to retrieve.
 * \param Buffer Receives the requested information.
 * \param BufferLength Size of Buffer in bytes.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtQuerySnapshot(
    _In_ HANDLE SnapshotHandle,
    _In_ PSSNT_QUERY_INFORMATION_CLASS InformationClass,
    _Out_writes_bytes_(BufferLength) PVOID Buffer,
    _In_ ULONG BufferLength
    );

// rev
/**
 * Native PSS walk state: 16 bytes on x64, 8 bytes on x86; distinct from HPSSWALK.
 * Zero-initialize before use. MappedBase owns a section view; Position is an
 * entry index or byte offset according to the walk class. Release the view
 * through PssNtFreeWalkMarker before discarding or changing the walk.
 */
typedef struct _PSSNT_WALK_MARKER
{
    PVOID MappedBase;
    ULONG_PTR Position;
} PSSNT_WALK_MARKER, *PPSSNT_WALK_MARKER;

typedef struct _PSSNT_WALK_MARKER_INFO
{
    ULONG Signature; // Win32: 0x4D575350 // 'PSSM'
    HANDLE SectionHandle;
} PSSNT_WALK_MARKER_INFO, *PPSSNT_WALK_MARKER_INFO;

// rev
/**
 * The PssNtWalkSnapshot routine walks native snapshot records using a caller-owned two-word marker, not a Win32
 * HPSSWALK handle. Zero-initialize the marker and release its view with PssNtFreeWalkMarker. Position is an index
 * for auxiliary pages and a byte offset for variable-length streams. NULL Buffer requests availability without
 * advancing a record; the marker can still acquire a mapping, and STATUS_MORE_ENTRIES indicates an available record. Exact
 * output sizes for classes 0/1/2/3 are 80/80/72/144 bytes on x64 and 48/52/48/112 bytes on x86 in the
 * inspected build. Reuse a marker only with its original snapshot and class. Returned pointers can refer into the marker mapping.
 *
 * \param SnapshotHandle Handle to the snapshot to walk.
 * \param InformationClass Type of records to walk.
 * \param WalkMarker Caller-owned walk state, initialized to zero before the first call.
 * \param Buffer Receives a record, or NULL to check availability without advancing.
 * \param BufferLength Size of Buffer in bytes.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtWalkSnapshot(
    _In_ HANDLE SnapshotHandle,
    _In_ ULONG InformationClass,
    _Inout_ PPSSNT_WALK_MARKER WalkMarker,
    _Out_writes_bytes_opt_(BufferLength) PVOID Buffer,
    _In_ ULONG BufferLength
    );

// rev
/**
 * The PssNtFreeWalkMarker routine unmaps the view held by a native PSS walk marker and clears both pointer-sized
 * fields. The caller-owned marker itself is not freed. A non-NULL pointer to the full record is required even when
 * MappedBase is NULL.
 * There is no meaningful return value: the empty path leaves the return register unspecified, and the Win32
 * caller ignores it. The inspected implementation clears the record even if an attempted unmap fails. Never
 * supply arbitrary addresses or a single HANDLE slot.
 *
 * \param WalkMarker Caller-owned marker whose mapped view is released and fields are cleared.
 */
NTSYSAPI
VOID
NTAPI
PssNtFreeWalkMarker(
    _Inout_ PPSSNT_WALK_MARKER WalkMarker
    );

// rev
/**
 * The PssNtValidateDescriptor routine checks the signature at the start of a native snapshot descriptor. NULL
 * returns STATUS_INVALID_HANDLE. A readable descriptor with a wrong signature raises an exception; an unreadable
 * pointer may fault.
 * ExceptionAddress supplies the diagnostic exception address. This is not a safe arbitrary-handle probe. A
 * matching signature alone does not validate the rest of a snapshot.
 *
 * \param SnapshotHandle Handle to the snapshot descriptor to validate.
 * \param ExceptionAddress Optional diagnostic exception address.
 */
NTSYSAPI
NTSTATUS
NTAPI
PssNtValidateDescriptor(
    _In_ HANDLE SnapshotHandle,
    _In_opt_ PVOID ExceptionAddress //  _ReturnAddress()
    );

#endif // (PHNT_VERSION >= PHNT_WINDOWS_8_1)

// rev
/**
 * Flags indicating the types of bulk information to query.
 */
#define MEMORY_BULK_INFORMATION_FLAG_BASIC 0x00000001
#define MEMORY_BULK_INFORMATION_FLAG_RESERVED 0x00000002
#define MEMORY_BULK_INFORMATION_FLAG_VALID_MASK 0x00000003

// rev
/**
 * The NTPSS_MEMORY_BULK_INFORMATION structure is used to query basic memory information in bulk for a process.
 */
typedef struct _NTPSS_MEMORY_BULK_INFORMATION
{
    ULONG QueryFlags;
    ULONG NumberOfEntries;
    PVOID NextValidAddress;
} NTPSS_MEMORY_BULK_INFORMATION, *PNTPSS_MEMORY_BULK_INFORMATION;

#if (PHNT_VERSION >= PHNT_WINDOWS_10_20H1)
// rev
/**
 * Captures virtual address space bulk information for a process.
 *
 * \param ProcessHandle Handle to the process.
 * \param BaseAddress Optional base address to start the capture.
 * \param BulkInformation Pointer to the memory bulk information structure.
 * \param BulkInformationLength Length of the memory bulk information structure.
 * \param ReturnLength Optional pointer to a variable that receives the length of the captured information.
 * \return NTSTATUS Successful or errant status.
 */
_Kernel_entry_
NTSYSCALLAPI
NTSTATUS
NTAPI
NtPssCaptureVaSpaceBulk(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ PNTPSS_MEMORY_BULK_INFORMATION BulkInformation,
    _In_ SIZE_T BulkInformationLength,
    _Out_opt_ PSIZE_T ReturnLength
    );
#endif // (PHNT_VERSION >= PHNT_WINDOWS_10_20H1)

#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#endif // _NTPSAPI_H
