/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2009-2016
 *     dmex    2017-2026
 *
 */

#ifndef _PH_PHNATIVE_H
#define _PH_PHNATIVE_H

EXTERN_C_START

/** The PID of the interrupt process. */
#define INTERRUPTS_PROCESS_ID ((HANDLE)(LONG_PTR)-3)
/** The PID of the dpc process. */
#define DPCS_PROCESS_ID ((HANDLE)(LONG_PTR)-2)
/** The PID of the current process. */
#define CURRENT_PROCESS_ID ((HANDLE)(LONG_PTR)-1)
/** The PID of the idle process. */
#define SYSTEM_IDLE_PROCESS_ID ((HANDLE)0)
/** The PID of the system process. */
#define SYSTEM_PROCESS_ID ((HANDLE)4)

/** The name of the system idle process. */
#define SYSTEM_IDLE_PROCESS_NAME ((UNICODE_STRING)RTL_CONSTANT_STRING(L"System Idle Process"))

#define PhNtPathSeparatorString ((PH_STRINGREF)PH_STRINGREF_INIT(L"\\")) // OBJ_NAME_PATH_SEPARATOR // RtlNtPathSeperatorString
#define PhNtDosDevicesPrefix ((PH_STRINGREF)PH_STRINGREF_INIT(L"\\??\\")) // RtlDosDevicesPrefix
#define PhNtDevicePathPrefix ((PH_STRINGREF)PH_STRINGREF_INIT(L"\\Device\\"))
#define PhWin32ExtendedPathPrefix ((PH_STRINGREF)PH_STRINGREF_INIT(L"\\\\?\\")) // extended-length paths, disable path normalization

/**
 * Checks if a handle is NULL or invalid.
 *
 * \param Handle The handle to check.
 * \return TRUE if the handle is NULL or INVALID_HANDLE_VALUE, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
PhIsNullOrInvalidHandle(
    _In_ HANDLE Handle
    )
{
    return (((ULONG_PTR)Handle + 1) & 0xFFFFFFFFFFFFFFFEuLL) == 0;
}

//
// General object-related function types
//

typedef _Function_class_(PH_OPEN_OBJECT)
NTSTATUS NTAPI PH_OPEN_OBJECT(
    _Out_ PHANDLE Handle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PVOID Context
    );
typedef PH_OPEN_OBJECT* PPH_OPEN_OBJECT;

typedef _Function_class_(PH_CLOSE_OBJECT)
NTSTATUS NTAPI PH_CLOSE_OBJECT(
    _In_opt_ HANDLE Handle,
    _In_ BOOLEAN Release,
    _In_opt_ PVOID Context
    );
typedef PH_CLOSE_OBJECT* PPH_CLOSE_OBJECT;

typedef _Function_class_(PH_GET_OBJECT_SECURITY)
NTSTATUS NTAPI PH_GET_OBJECT_SECURITY(
    _Out_ PSECURITY_DESCRIPTOR *SecurityDescriptor,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_opt_ PVOID Context
    );
typedef PH_GET_OBJECT_SECURITY* PPH_GET_OBJECT_SECURITY;

typedef _Function_class_(PH_SET_OBJECT_SECURITY)
NTSTATUS NTAPI PH_SET_OBJECT_SECURITY(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_opt_ PVOID Context
    );
typedef PH_SET_OBJECT_SECURITY* PPH_SET_OBJECT_SECURITY;

typedef struct _PH_TOKEN_ATTRIBUTES
{
    HANDLE TokenHandle;
    struct
    {
        ULONG Elevated : 1;
        ULONG ElevationType : 2;
        ULONG TamperProtected : 1;
        ULONG SpareBits : 28;
    };
    ULONG Spare;
    PSID TokenSid;
} PH_TOKEN_ATTRIBUTES, *PPH_TOKEN_ATTRIBUTES;

typedef enum _MANDATORY_LEVEL_RID
{
    MandatoryUntrustedRID = SECURITY_MANDATORY_UNTRUSTED_RID,
    MandatoryLowRID = SECURITY_MANDATORY_LOW_RID,
    MandatoryMediumRID = SECURITY_MANDATORY_MEDIUM_RID,
    MandatoryMediumPlusRID = SECURITY_MANDATORY_MEDIUM_PLUS_RID,
    MandatoryHighRID = SECURITY_MANDATORY_HIGH_RID,
    MandatorySystemRID = SECURITY_MANDATORY_SYSTEM_RID,
    MandatorySecureProcessRID = SECURITY_MANDATORY_PROTECTED_PROCESS_RID
} MANDATORY_LEVEL_RID, *PMANDATORY_LEVEL_RID;

PHLIBAPI
PH_TOKEN_ATTRIBUTES
NTAPI
PhGetOwnTokenAttributes(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenProcess(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HANDLE ProcessId
    );

/**
 * Opens a process handle with the best available query access.
 *
 * The function tries the following access combinations in order:
 *   1. PROCESS_QUERY_INFORMATION | DesiredAccess
 *   2. PROCESS_QUERY_LIMITED_INFORMATION | DesiredAccess
 *   3. PROCESS_QUERY_LIMITED_INFORMATION
 *
 * The first successful attempt is returned to the caller. If all attempts
 * fail, the final NTSTATUS code is returned.
 *
 * \param ProcessHandle Receives the resulting process handle on success.
 * \param DesiredAccess Additional access rights the caller wishes to request.
 * \param ProcessId The process identifier of the target process.
 * \return NTSTATUS Successful or errant status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhOpenProcessWithQueryAccess(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HANDLE ProcessId
    )
{
    NTSTATUS status;

    status = PhOpenProcess(
        ProcessHandle,
        PROCESS_QUERY_INFORMATION | DesiredAccess,
        ProcessId
        );

    if (!NT_SUCCESS(status))
    {
        status = PhOpenProcess(
            ProcessHandle,
            PROCESS_QUERY_LIMITED_INFORMATION | DesiredAccess,
            ProcessId
            );

        if (!NT_SUCCESS(status))
        {
            status = PhOpenProcess(
                ProcessHandle,
                PROCESS_QUERY_LIMITED_INFORMATION,
                ProcessId
                );
        }
    }

    return status;
}

PHLIBAPI
NTSTATUS
NTAPI
PhOpenProcessClientId(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCLIENT_ID ClientId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenProcessPublic(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HANDLE ProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenThread(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HANDLE ThreadId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenThreadClientId(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PCLIENT_ID ClientId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenThreadPublic(
    _Out_ PHANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HANDLE ThreadId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenThreadProcess(
    _In_ HANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _Out_ PHANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadBasicInformation(
    _In_ HANDLE ThreadHandle,
    _Out_ PTHREAD_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadBasePriority(
    _In_ HANDLE ThreadHandle,
    _Out_ PKPRIORITY Increment
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadTeb(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG_PTR TebBaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadTeb32(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG_PTR TebBaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadStartAddress(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG_PTR StartAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIoPriority(
    _In_ HANDLE ThreadHandle,
    _Out_ IO_PRIORITY_HINT* IoPriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadPagePriority(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG PagePriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadPriorityBoost(
    _In_ HANDLE ThreadHandle,
    _Out_ PBOOLEAN PriorityBoostDisabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadPerformanceCounter(
    _In_ HANDLE ThreadHandle,
    _Out_ PLARGE_INTEGER PerformanceCounter
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadCycleTime(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG64 CycleTime
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIdealProcessor(
    _In_ HANDLE ThreadHandle,
    _Out_ PPROCESSOR_NUMBER ProcessorNumber
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadSuspendCount(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG SuspendCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadWow64Context(
    _In_ HANDLE ThreadHandle,
    _Out_ PWOW64_CONTEXT Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadXStateFeatures(
    _In_ HANDLE ThreadHandle,
    _Out_ PULONG64 FeatureMask
    );

// IA32_U_CET MSR bits.
#define PH_CET_U_SH_STK_EN 0x1
#define PH_CET_U_WR_SHSTK_EN 0x2
#define PH_CET_U_ENDBR_EN 0x4
#define PH_CET_U_LEG_IW_EN 0x8
#define PH_CET_U_NO_TRACK_EN 0x10
#define PH_CET_U_SUPPRESS_DIS 0x20
#define PH_CET_U_SUPPRESS 0x400
#define PH_CET_U_TRACKER 0x800
#define PH_CET_U_LEG_BITMAP_BASE_MASK 0xFFFFFFFFFFFFF000ULL

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadCetUserState(
    _In_ HANDLE ThreadHandle,
    _Out_ PXSAVE_CET_U_FORMAT CetUserState
    );

#if defined(_ARM64_)
PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadArm32Context(
    _In_ HANDLE ThreadHandle,
    _Out_ PARM_NT_CONTEXT Context
    );
#endif

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadBreakOnTermination(
    _In_ HANDLE ThreadHandle,
    _Out_ PBOOLEAN BreakOnTermination
);

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadBreakOnTermination(
    _In_ HANDLE ThreadHandle,
    _In_ BOOLEAN BreakOnTermination
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadContainerId(
    _In_ HANDLE ThreadHandle,
    _In_ PGUID ContainerId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIsIoPending(
    _In_ HANDLE ThreadHandle,
    _Out_ PBOOLEAN IsIoPending
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadTimes(
    _In_ HANDLE ThreadHandle,
    _Out_ PKERNEL_USER_TIMES Times
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIsTerminated(
    _In_ HANDLE ThreadHandle,
    _Out_ PBOOLEAN IsTerminated
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIsTerminated2(
    _In_ HANDLE ThreadHandle,
    _Out_ PBOOLEAN IsTerminated
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadGroupAffinity(
    _In_ HANDLE ThreadHandle,
    _Out_ PGROUP_AFFINITY GroupAffinity
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIndexInformation(
    _In_ HANDLE ThreadHandle,
    _Out_ PTHREAD_INDEX_INFORMATION ThreadIndex
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenProcessToken(
    _In_ HANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _Out_ PHANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenProcessTokenPublic(
    _In_ HANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _Out_ PHANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenThreadToken(
    _In_ HANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ BOOLEAN OpenAsSelf,
    _Out_ PHANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetObjectSecurity(
    _In_ HANDLE Handle,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _Out_ PSECURITY_DESCRIPTOR *SecurityDescriptor
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetObjectSecurity(
    _In_ HANDLE Handle,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor
    );

#define AUDIT_ALARM_ACE_TYPE_MASK ( \
    (1 << SYSTEM_AUDIT_ACE_TYPE) | \
    (1 << SYSTEM_ALARM_ACE_TYPE) | \
    (1 << SYSTEM_AUDIT_OBJECT_ACE_TYPE) | \
    (1 << SYSTEM_ALARM_OBJECT_ACE_TYPE) | \
    (1 << SYSTEM_AUDIT_CALLBACK_ACE_TYPE) | \
    (1 << SYSTEM_ALARM_CALLBACK_ACE_TYPE) | \
    (1 << SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE) | \
    (1 << SYSTEM_ALARM_CALLBACK_OBJECT_ACE_TYPE))

#define MANDATORY_LABEL_ACE_TYPE_MASK (1 << SYSTEM_MANDATORY_LABEL_ACE_TYPE)
#define RESOURCE_ATTRIBUTE_ACE_TYPE_MASK (1 << SYSTEM_RESOURCE_ATTRIBUTE_ACE_TYPE)
#define SCOPED_POLICY_ACE_TYPE_MASK (1 << SYSTEM_SCOPED_POLICY_ID_ACE_TYPE)
#define PROCESS_TRUST_ACE_TYPE_MASK (1 << SYSTEM_PROCESS_TRUST_LABEL_ACE_TYPE)
#define ACCESS_FILTER_ACE_TYPE_MASK (1 << SYSTEM_ACCESS_FILTER_ACE_TYPE)
#define MANDATORY_ACCESS_ACE_TYPE_MASK ( \
    (1 << SYSTEM_MANDATORY_APP_ACCESS_ALLOWED_ACE_TYPE) | \
    (1 << SYSTEM_MANDATORY_ACCESS_ALLOWED_ACE_TYPE))

PHLIBAPI
NTSTATUS
NTAPI
PhMergeSystemAcls(
    _In_opt_ PACL LowerSacl,
    _In_opt_ PACL HigherSacl,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _Outptr_result_maybenull_ PACL* MergedSacl
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMergeSecurityDescriptors(
    _In_ PSECURITY_DESCRIPTOR LowerSecurityDescriptor,
    _In_ PSECURITY_DESCRIPTOR HigherSecurityDescriptor,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _Outptr_ PSECURITY_DESCRIPTOR* MergedSecurityDescriptor
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTerminateProcess(
    _In_ HANDLE ProcessHandle,
    _In_ NTSTATUS ExitStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTerminateProcessCloseHandles(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSuspendProcess(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhResumeProcess(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTerminateThread(
    _In_ HANDLE ThreadHandle,
    _In_ NTSTATUS ExitStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSuspendThread(
    _In_ HANDLE ThreadHandle,
    _Out_opt_ PULONG PreviousSuspendCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhResumeThread(
    _In_ HANDLE ThreadHandle,
    _Out_opt_ PULONG PreviousSuspendCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessBasicInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessExtendedBasicInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_EXTENDED_BASIC_INFORMATION ExtendedBasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessTimes(
    _In_ HANDLE ProcessHandle,
    _Out_ PKERNEL_USER_TIMES Times
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessSessionId(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG SessionId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsWow64(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsWow64Process
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessSubsystemType(
    _In_ HANDLE ProcessHandle,
    _Out_ SUBSYSTEM_INFORMATION_TYPE* SubsystemType
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPeb32(
    _In_ HANDLE ProcessHandle,
    _Out_ PVOID* Peb32
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPeb(
    _In_ HANDLE ProcessHandle,
    _Out_ PVOID* PebBaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessDebugObject(
    _In_ HANDLE ProcessHandle,
    _Out_ PHANDLE DebugObjectHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessEnergyValues(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_EXTENDED_ENERGY_VALUES EnergyValues
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessErrorMode(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG ErrorMode
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessErrorMode(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG ErrorMode
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessExecuteFlags(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG ExecuteFlags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIoPriority(
    _In_ HANDLE ProcessHandle,
    _Out_ IO_PRIORITY_HINT *IoPriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIoCounters(
    _In_ HANDLE ProcessHandle,
    _Out_ PIO_COUNTERS IoCounters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIoCountersEx(
    _In_ HANDLE ProcessHandle,
    _Out_ PVM_COUNTERS_EX VmCounters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIoCountersEx2(
    _In_ HANDLE ProcessHandle,
    _Out_ PVM_COUNTERS_EX2 VmCounters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPagePriority(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG PagePriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPriorityBoost(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN PriorityBoostDisabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessCycleTime(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG64 CycleTime
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessUptime(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_UPTIME_INFORMATION Uptime
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessConsoleHostProcessId(
    _In_ HANDLE ProcessHandle,
    _Out_ PHANDLE ConsoleHostProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessConsoleHostProcess(
    _In_ HANDLE ProcessHandle,
    _Out_ PHANDLE ConsoleHostProcessId,
    _Out_opt_ PBOOLEAN ConsoleApplication
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessProtection(
    _In_ HANDLE ProcessHandle,
    _Out_ PPS_PROTECTION Protection
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessAffinityMask(
    _In_ HANDLE ProcessHandle,
    _Out_ PKAFFINITY AffinityMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessGroupInformation(
    _In_ HANDLE ProcessHandle,
    _Inout_ PUSHORT GroupCount,
    _Out_ PUSHORT GroupArray
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessGroupAffinity(
    _In_ HANDLE ProcessHandle,
    _Out_ PGROUP_AFFINITY GroupAffinity
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsCFGuardEnabled(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsControlFlowGuardEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsXFGuardEnabled(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsXFGuardEnabled,
    _Out_ PBOOLEAN IsXFGuardAuditEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessHandleCount(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_HANDLE_INFORMATION HandleInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessBreakOnTermination(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN BreakOnTermination
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessBreakOnTermination(
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN BreakOnTermination
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessAppMemoryInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_JOB_MEMORY_INFO JobMemoryInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMitigationPolicy(
    _In_ HANDLE ProcessHandle,
    _In_ PROCESS_MITIGATION_POLICY Policy,
    _Out_ PPROCESS_MITIGATION_POLICY_INFORMATION MitigationPolicy
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessNetworkIoCounters(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_NETWORK_COUNTERS NetworkIoCounters
    );

typedef struct _PH_PROCESS_RUNTIME_LIBRARY
{
    PH_STRINGREF NtdllFileName;
    PH_STRINGREF Kernel32FileName;
    PH_STRINGREF User32FileName;
} PH_PROCESS_RUNTIME_LIBRARY, *PPH_PROCESS_RUNTIME_LIBRARY;

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessRuntimeLibrary(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_PROCESS_RUNTIME_LIBRARY* RuntimeLibrary,
    _Out_opt_ PBOOLEAN IsWow64Process
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessImageFileName(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_STRING *FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessImageFileNameWin32(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_STRING *FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessImageFileNameById(
    _In_ HANDLE ProcessId,
    _Out_opt_ PPH_STRING *FullFileName,
    _Out_opt_ PPH_STRING *FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessImageFileNameByProcessId(
    _In_opt_ HANDLE ProcessId,
    _Out_ PPH_STRING* FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsBeingDebugged(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsBeingDebugged
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsTerminating(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsTerminated
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsTerminated(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsTerminated
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessDeviceMap(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG DeviceMap
    );

/** Specifies a PEB string. */
typedef enum _PH_PEB_OFFSET
{
    PhpoNone,
    PhpoCurrentDirectory,
    PhpoDllPath,
    PhpoImagePathName,
    PhpoCommandLine,
    PhpoWindowTitle,
    PhpoDesktopInfo,
    PhpoShellInfo,
    PhpoRuntimeData,
    PhpoTypeMask = 0xffff,

    PhpoWow64 = 0x10000
} PH_PEB_OFFSET;

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPebString(
    _In_ HANDLE ProcessHandle,
    _In_ PH_PEB_OFFSET Offset,
    _Out_ PPH_STRING *String
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessCommandLine(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_STRING *CommandLine
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessCommandLineStringRef(
    _Out_ PPH_STRINGREF CommandLine
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessCurrentDirectory(
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN IsWow64Process,
    _Out_ PPH_STRING* CurrentDirectory
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessDesktopInfo(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_STRING *DesktopInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessWindowTitle(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG WindowFlags,
    _Out_ PPH_STRING *WindowTitle
    );

#define PH_PROCESS_DEP_ENABLED 0x1
#define PH_PROCESS_DEP_ATL_THUNK_EMULATION_DISABLED 0x2
#define PH_PROCESS_DEP_PERMANENT 0x4
#define PH_PROCESS_DEP_EXECUTE_ENABLED 0x8
#define PH_PROCESS_DEP_IMAGE_ENABLED 0x10
#define PH_PROCESS_DEP_DISABLE_EXCEPTION_CHAIN 0x20

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessDepStatus(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG DepStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessEnvironment(
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN IsWow64Process,
    _Out_ PVOID *Environment,
    _Out_ PULONG EnvironmentLength
    );

typedef struct _PH_ENVIRONMENT_VARIABLE
{
    PH_STRINGREF Name;
    PH_STRINGREF Value;
} PH_ENVIRONMENT_VARIABLE, *PPH_ENVIRONMENT_VARIABLE;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessEnvironmentVariables(
    _In_ PVOID Environment,
    _In_ ULONG EnvironmentLength,
    _Inout_ PULONG EnumerationKey,
    _Out_ PPH_ENVIRONMENT_VARIABLE Variable
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryEnvironmentVariableStringRef(
    _In_opt_ PVOID Environment,
    _In_ PCPH_STRINGREF Name,
    _Inout_opt_ PPH_STRINGREF Value
    );

/**
 * Queries an environment variable and returns its value in a buffer.
 *
 * \param Environment A pointer to the environment block.
 * \param Name The name of the environment variable.
 * \param Buffer A buffer to receive the value.
 * \param BufferLength The size of the buffer in characters.
 * \param ReturnLength A pointer to a variable that receives the length of the value.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhQueryEnvironmentVariableToBufferZ(
    _In_opt_ PVOID Environment,
    _In_ PCWSTR Name,
    _Out_writes_opt_(BufferLength) PWSTR Buffer,
    _In_opt_ SIZE_T BufferLength,
    _Out_ PSIZE_T ReturnLength
    )
{
    NTSTATUS status;
    PH_STRINGREF name;

    PhInitializeStringRef(&name, Name);

    status = RtlQueryEnvironmentVariable(
        Environment,
        name.Buffer,
        name.Length / sizeof(WCHAR),
        Buffer,
        BufferLength,
        ReturnLength
        );

    return status;
}

PHLIBAPI
NTSTATUS
NTAPI
PhQueryEnvironmentVariable(
    _In_opt_ PVOID Environment,
    _In_ PCPH_STRINGREF Name,
    _Out_opt_ PPH_STRING* Value
    );

/**
 * Queries an environment variable and returns its value as a string object.
 *
 * \param Environment A pointer to the environment block.
 * \param Name The name of the environment variable.
 * \param Value A pointer to a variable that receives the string object.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhQueryEnvironmentVariableZ(
    _In_opt_ PVOID Environment,
    _In_ PCWSTR Name,
    _Out_opt_ PPH_STRING* Value
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, Name);

    return PhQueryEnvironmentVariable(Environment, &name, Value);
}

PHLIBAPI
NTSTATUS
NTAPI
PhSetEnvironmentVariable(
    _In_opt_ PVOID Environment,
    _In_ PCPH_STRINGREF Name,
    _In_opt_ PCPH_STRINGREF Value
    );

/**
 * Sets an environment variable.
 *
 * \param Environment A pointer to the environment block.
 * \param Name The name of the environment variable.
 * \param Value The value to set. If NULL, the variable is deleted.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetEnvironmentVariableZ(
    _In_opt_ PVOID Environment,
    _In_ PCWSTR Name,
    _In_opt_ PCWSTR Value
    )
{
    if (Value)
    {
        PH_STRINGREF name;
        PH_STRINGREF value;

        PhInitializeStringRef(&name, Name);
        PhInitializeStringRef(&value, Value);

        return PhSetEnvironmentVariable(Environment, &name, &value);
    }
    else
    {
        PH_STRINGREF name;

        PhInitializeStringRef(&name, Name);

        return PhSetEnvironmentVariable(Environment, &name, NULL);
    }
}

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMemoryBasicInformation(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _Out_ PMEMORY_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMappedFileName(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _Out_ PPH_STRING *FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMappedImageInformation(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _Out_ PMEMORY_IMAGE_INFORMATION ImageInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMappedImageBaseFromAddress(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID Address,
    _Out_ PVOID* ImageBase,
    _Out_opt_ PSIZE_T ImageSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessWorkingSetInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PMEMORY_WORKING_SET_INFORMATION *WorkingSetInformation
    );

typedef struct _PH_PROCESS_WS_COUNTERS
{
    SIZE_T NumberOfPages;
    SIZE_T NumberOfPrivatePages;
    SIZE_T NumberOfSharedPages;
    SIZE_T NumberOfShareablePages;
} PH_PROCESS_WS_COUNTERS, *PPH_PROCESS_WS_COUNTERS;

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessWsCounters(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_PROCESS_WS_COUNTERS WsCounters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadDllProcess(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_STRINGREF FileName,
    _In_opt_ ULONG Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhLoadDllProcessApcThread(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_STRINGREF FileName,
    _In_opt_ ULONG Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadDllProcess(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_opt_ ULONG Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessUnloadedDlls(
    _In_ HANDLE ProcessId,
    _Out_ PVOID *EventTrace,
    _Out_ ULONG *EventTraceSize,
    _Out_ ULONG *EventTraceCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTraceControl(
    _In_ ETWTRACECONTROLCODE TraceInformationClass,
    _In_reads_bytes_opt_(InputBufferLength) PVOID InputBuffer,
    _In_ ULONG InputBufferLength,
    _Out_writes_bytes_opt_(OutputBufferLength) PVOID OutputBuffer,
    _In_ ULONG OutputBufferLength,
    _Out_ PULONG ReturnLength
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTraceControlVariableSize(
    _In_ ETWTRACECONTROLCODE TraceInformationClass,
    _In_reads_bytes_opt_(InputBufferLength) PVOID InputBuffer,
    _In_ ULONG InputBufferLength,
    _Out_writes_bytes_opt_(*OutputBufferLength) PVOID* OutputBuffer,
    _Out_opt_ PULONG OutputBufferLength
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetEnvironmentVariableRemote(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_STRINGREF Name,
    _In_opt_ PPH_STRINGREF Value,
    _In_opt_ PLARGE_INTEGER Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetWindowClientId(
    _In_ HWND WindowHandle,
    _Out_ PCLIENT_ID ClientId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDestroyWindowRemote(
    _In_ HANDLE ProcessHandle,
    _In_ HWND WindowHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhInvokeWindowProcedureRemote(
    _In_ HWND WindowHandle,
    _In_ PPS_APC_ROUTINE ApcRoutine,
    _In_opt_ PVOID ApcArgument1,
    _In_opt_ PVOID ApcArgument2,
    _In_opt_ PVOID ApcArgument3
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetHandleInformationRemote(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE RemoteHandle,
    _In_ ULONG Mask,
    _In_ ULONG Flags,
    _In_opt_ PLARGE_INTEGER Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateJobObject(
    _Out_ PHANDLE JobObject,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateConfiguredJobObject(
    _Out_ PHANDLE JobHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenJobObject(
    _Out_ PHANDLE JobHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetJobProcessIdList(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_PROCESS_ID_LIST *ProcessIdList
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetJobBasicAndIoAccounting(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION BasicAndIoAccounting
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetJobBasicLimits(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimits
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetJobExtendedLimits(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_EXTENDED_LIMIT_INFORMATION ExtendedLimits
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetJobBasicUiRestrictions(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_UI_RESTRICTIONS BasicUiRestrictions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetJobFreeze(
    _In_ HANDLE JobHandle,
    _In_ BOOLEAN Freeze
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetJobKillOnClose(
    _In_ HANDLE JobHandle,
    _In_ BOOLEAN KillOnClose
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFrozenJobForProcess(
    _Out_ PHANDLE JobHandle,
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryTokenVariableSize(
    _In_ HANDLE TokenHandle,
    _In_ TOKEN_INFORMATION_CLASS TokenInformationClass,
    _Out_ PVOID *Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenType(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_TYPE Type
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenSessionId(
    _In_ HANDLE TokenHandle,
    _Out_ PULONG SessionId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenElevationType(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_ELEVATION_TYPE ElevationType
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenElevation(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN TokenIsElevated
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenStatistics(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_STATISTICS Statistics
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenSource(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_SOURCE Source
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenLinkedToken(
    _In_ HANDLE TokenHandle,
    _Out_ PHANDLE LinkedTokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsRestricted(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsRestricted
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsVirtualizationAllowed(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsVirtualizationAllowed
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsVirtualizationEnabled(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsVirtualizationEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenUIAccess(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsUIAccessEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenUIAccess(
    _In_ HANDLE TokenHandle,
    _In_ BOOLEAN IsUIAccessEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsSandBoxInert(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsSandBoxInert
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenMandatoryPolicy(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_MANDATORY_POLICY MandatoryPolicy
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenOrigin(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_ORIGIN Origin
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsAppContainer(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsAppContainer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsTamperProtected(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsTamperProtected
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenAppContainerNumber(
    _In_ HANDLE TokenHandle,
    _Out_ PULONG AppContainerNumber
    );

// rev from SE_TOKEN_USER (dmex)
typedef struct _PH_TOKEN_USER
{
    union
    {
        TOKEN_USER TokenUser;
        SID_AND_ATTRIBUTES User;
    };
    union
    {
        SID Sid;
        BYTE Buffer[SECURITY_MAX_SID_SIZE];
    };
} PH_TOKEN_USER, *PPH_TOKEN_USER;

static_assert(sizeof(PH_TOKEN_USER) >= TOKEN_USER_MAX_SIZE, "sizeof(PH_TOKEN_USER) >= TOKEN_USER_MAX_SIZE");

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenUser(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_USER User
    );

typedef struct _PH_TOKEN_OWNER
{
    union
    {
        TOKEN_OWNER TokenOwner;
        SID_AND_ATTRIBUTES Owner;
    };
    union
    {
        SID Sid;
        BYTE Buffer[SECURITY_MAX_SID_SIZE];
    };
} PH_TOKEN_OWNER, *PPH_TOKEN_OWNER;

static_assert(sizeof(PH_TOKEN_OWNER) >= TOKEN_OWNER_MAX_SIZE, "sizeof(PH_TOKEN_OWNER) >= TOKEN_OWNER_MAX_SIZE");

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenOwner(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_OWNER Owner
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenPrimaryGroup(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_PRIMARY_GROUP *PrimaryGroup
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenDefaultDacl(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_DEFAULT_DACL* DefaultDacl
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenGroups(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_GROUPS *Groups
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenRestrictedSids(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_GROUPS* RestrictedSids
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenPrivileges(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_PRIVILEGES *Privileges
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenTrustLevel(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_PROCESS_TRUST_LEVEL *TrustLevel
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsAppSilo(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsAppSilo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenLearningMode(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN LearningMode
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsSystemManagedAdmin(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsSystemManagedAdmin
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenTamperProtection(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN HasTamperProtection
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenEntitlements(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_GROUPS* Entitlements
    );

typedef struct _PH_TOKEN_APPCONTAINER
{
    union
    {
        TOKEN_APPCONTAINER_INFORMATION TokenAppContainer;
        SID_AND_ATTRIBUTES AppContainer;
    };
    union
    {
        SID Sid;
        BYTE Buffer[SECURITY_MAX_SID_SIZE];
    };
} PH_TOKEN_APPCONTAINER, *PPH_TOKEN_APPCONTAINER;

static_assert(sizeof(PH_TOKEN_APPCONTAINER) >= TOKEN_APPCONTAINER_SID_MAX_SIZE, "sizeof(PH_TOKEN_APPCONTAINER) >= TOKEN_APPCONTAINER_SID_MAX_SIZE");

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenAppContainerSid(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_APPCONTAINER AppContainerSid
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenAppIdentitySid(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_APPCONTAINER AppIdentitySid
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenAppInstanceSid(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_APPCONTAINER AppInstanceSid
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenAppSuiteSid(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_TOKEN_APPCONTAINER AppSuiteSid
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenSecurityAttributes(
    _In_ HANDLE TokenHandle,
    _Out_ PTOKEN_SECURITY_ATTRIBUTES_INFORMATION* SecurityAttributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenSecurityAttribute(
    _In_ HANDLE TokenHandle,
    _In_ PCPH_STRINGREF AttributeName,
    _Out_ PTOKEN_SECURITY_ATTRIBUTES_INFORMATION* SecurityAttributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDoesTokenSecurityAttributeExist(
    _In_ HANDLE TokenHandle,
    _In_ PCPH_STRINGREF AttributeName,
    _Out_ PBOOLEAN SecurityAttributeExists
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGetTokenIsFullTrustPackage(
    _In_ HANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIsLessPrivilegedAppContainer(
    _In_ HANDLE TokenHandle,
    _Out_ PBOOLEAN IsLessPrivilegedAppContainer
    );

PHLIBAPI
ULONG64
NTAPI
PhGetTokenSecurityAttributeValueUlong64(
    _In_ HANDLE TokenHandle,
    _In_ PCPH_STRINGREF Name,
    _In_ ULONG ValueIndex
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenPackageFullName(
    _In_ HANDLE TokenHandle,
    _Out_ PPH_STRING* PackageFullName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsStronglyNamed(
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN IsStronglyNamed
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGetProcessIsFullTrustPackage(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetProcessPackageFullName(
    _In_ HANDLE ProcessHandle
    );

// rev from RtlValidAcl (dmex)
/**
 * Validates an ACL.
 *
 * \param Acl The ACL to validate.
 * \return TRUE if the ACL is valid, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhValidAcl(
    _In_opt_ PACL Acl
    )
{
    PUCHAR current;
    PUCHAR end;
    ULONG i;

    if (!Acl || Acl->AclRevision < MIN_ACL_REVISION || Acl->AclRevision > MAX_ACL_REVISION)
        return FALSE;
    if (Acl->AclSize < sizeof(ACL))
        return FALSE;

    current = (PUCHAR)(Acl + 1);
    end = (PUCHAR)Acl + Acl->AclSize;

    for (i = 0; i < Acl->AceCount; i++)
    {
        PACE_HEADER ace;

        if ((SIZE_T)(end - current) < sizeof(ACE_HEADER))
            return FALSE;

        ace = (PACE_HEADER)current;

        if (ace->AceSize < sizeof(ACE_HEADER) ||
            !IS_ALIGNED(ace->AceSize, sizeof(ULONG)) ||
            ace->AceSize > (SIZE_T)(end - current))
        {
            return FALSE;
        }

        switch (ace->AceType)
        {
        case ACCESS_ALLOWED_ACE_TYPE:
        case ACCESS_DENIED_ACE_TYPE:
        case SYSTEM_AUDIT_ACE_TYPE:
        case SYSTEM_ALARM_ACE_TYPE:
        case ACCESS_ALLOWED_CALLBACK_ACE_TYPE:
        case ACCESS_DENIED_CALLBACK_ACE_TYPE:
        case SYSTEM_AUDIT_CALLBACK_ACE_TYPE:
        case SYSTEM_ALARM_CALLBACK_ACE_TYPE:
        case SYSTEM_MANDATORY_LABEL_ACE_TYPE:
        case SYSTEM_RESOURCE_ATTRIBUTE_ACE_TYPE:
        case SYSTEM_SCOPED_POLICY_ID_ACE_TYPE:
        case SYSTEM_PROCESS_TRUST_LABEL_ACE_TYPE:
        case SYSTEM_ACCESS_FILTER_ACE_TYPE:
            {
                ULONG sidOffset = FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart);
                PSID sid;

                if (ace->AceSize < sidOffset + FIELD_OFFSET(SID, SubAuthority))
                    return FALSE;

                sid = (PSID)(current + sidOffset);

                if (((PISID)sid)->Revision != SID_REVISION ||
                    ((PISID)sid)->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES ||
                    FIELD_OFFSET(SID, SubAuthority) + sizeof(ULONG) * ((PISID)sid)->SubAuthorityCount > ace->AceSize - sidOffset)
                {
                    return FALSE;
                }
            }
            break;
        case ACCESS_ALLOWED_OBJECT_ACE_TYPE:
        case ACCESS_DENIED_OBJECT_ACE_TYPE:
        case SYSTEM_AUDIT_OBJECT_ACE_TYPE:
        case SYSTEM_ALARM_OBJECT_ACE_TYPE:
        case ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE:
        case ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE:
        case SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE:
        case SYSTEM_ALARM_CALLBACK_OBJECT_ACE_TYPE:
            {
                PACCESS_ALLOWED_OBJECT_ACE objectAce = (PACCESS_ALLOWED_OBJECT_ACE)ace;
                ULONG sidOffset = FIELD_OFFSET(ACCESS_ALLOWED_OBJECT_ACE, ObjectType);
                PSID sid;

                if (Acl->AclRevision < ACL_REVISION_DS ||
                    ace->AceSize < FIELD_OFFSET(ACCESS_ALLOWED_OBJECT_ACE, ObjectType) ||
                    FlagOn(objectAce->Flags, ~(ACE_OBJECT_TYPE_PRESENT | ACE_INHERITED_OBJECT_TYPE_PRESENT)))
                {
                    return FALSE;
                }

                if (FlagOn(objectAce->Flags, ACE_OBJECT_TYPE_PRESENT))
                    sidOffset += sizeof(GUID);
                if (FlagOn(objectAce->Flags, ACE_INHERITED_OBJECT_TYPE_PRESENT))
                    sidOffset += sizeof(GUID);

                if (ace->AceSize < sidOffset + FIELD_OFFSET(SID, SubAuthority))
                    return FALSE;

                sid = (PSID)(current + sidOffset);

                if (((PISID)sid)->Revision != SID_REVISION ||
                    ((PISID)sid)->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES ||
                    FIELD_OFFSET(SID, SubAuthority) + sizeof(ULONG) * ((PISID)sid)->SubAuthorityCount > ace->AceSize - sidOffset)
                {
                    return FALSE;
                }
            }
            break;
        default:
            return FALSE;
        }

        current += ace->AceSize;
    }

    return TRUE;
}

// rev from RtlInitializeSid (dmex)
/**
 * Initializes a Security Identifier (SID).
 *
 * \param Sid A pointer to the SID to initialize.
 * \param IdentifierAuthority The identifier authority to set.
 * \param SubAuthorityCount The number of sub-authorities to set.
 * \return TRUE if the SID was successfully initialized, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhInitializeSid(
    _Out_ PSID Sid,
    _In_ PSID_IDENTIFIER_AUTHORITY IdentifierAuthority,
    _In_ UCHAR SubAuthorityCount
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return NT_SUCCESS(RtlInitializeSid(Sid, IdentifierAuthority, SubAuthorityCount));
#else
    ((PISID)Sid)->Revision = SID_REVISION;
    ((PISID)Sid)->IdentifierAuthority = *IdentifierAuthority;
    ((PISID)Sid)->SubAuthorityCount = SubAuthorityCount;

    for (UCHAR i = 0; i < SubAuthorityCount; i++)
    {
        ((PISID)Sid)->SubAuthority[i] = 0;
    }

    return TRUE;
#endif
}

// rev from RtlLengthSid (dmex)
/**
 * Gets the length of a SID.
 *
 * \param Sid The SID to measure.
 * \return The length of the SID in bytes.
 */
FORCEINLINE
ULONG
NTAPI
PhLengthSid(
    _In_ PCSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlLengthSid((PSID)Sid);
#else
    //return UFIELD_OFFSET(SID, SubAuthority) + (((PISID)Sid)->SubAuthorityCount * sizeof(ULONG));
    return UFIELD_OFFSET(SID, SubAuthority[((PISID)Sid)->SubAuthorityCount]);
#endif
}

// rev from RtlLengthRequiredSid (dmex)
/**
 * Gets the length required to store a SID with a given number of sub-authorities.
 *
 * \param SubAuthorityCount The number of sub-authorities.
 * \return The required length in bytes.
 */
FORCEINLINE
ULONG
NTAPI
PhLengthRequiredSid(
    _In_ ULONG SubAuthorityCount
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlLengthRequiredSid(SubAuthorityCount);
#else
    return UFIELD_OFFSET(SID, SubAuthority[SubAuthorityCount]);
#endif
}

// rev from RtlEqualSid (dmex)
/**
 * Compares two SIDs for equality.
 *
 * \param Sid1 The first SID.
 * \param Sid2 The second SID.
 * \return TRUE if the SIDs are equal, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhEqualSid(
    _In_ PCSID Sid1,
    _In_ PCSID Sid2
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlEqualSid((PSID)Sid1, (PSID)Sid2);
#else
    if (!(Sid1 && Sid2))
        return FALSE;

    if (!(
        ((PISID)Sid1)->Revision == ((PISID)Sid2)->Revision &&
        ((PISID)Sid1)->SubAuthorityCount == ((PISID)Sid2)->SubAuthorityCount
        ))
    {
        return FALSE;
    }

    ULONG length1 = PhLengthSid(Sid1);
    ULONG length2 = PhLengthSid(Sid2);

    if (length1 != length2)
        return FALSE;

    return (BOOLEAN)RtlEqualMemory(Sid1, Sid2, length1);
#endif
}

// rev from RtlValidSid (dmex)
/**
 * Validates a SID.
 *
 * \param Sid The SID to validate.
 * \return TRUE if the SID is valid, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhValidSid(
    _In_ PCSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlValidSid((PSID)Sid);
#else
    if (
        ((PISID)Sid) &&
        ((PISID)Sid)->Revision == SID_REVISION &&
        ((PISID)Sid)->SubAuthorityCount <= SID_MAX_SUB_AUTHORITIES
        )
    {
        return TRUE;
    }

    return FALSE;
#endif
}

#ifndef SECURITY_ANTI_TAMPER_AUTHORITY
#define SECURITY_ANTI_TAMPER_AUTHORITY { 0, 0, 0, 0, 0, 20 }
#endif

// rev from RtlIsValidAntiTamperSid (dmex)
/**
 * Validates if the specified SID is a well-formed Anti-Tamper SID.
 *
 * \param Sid A pointer to the SID to validate.
 * \return TRUE if the SID is a valid Anti-Tamper SID, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhIsValidAntiTamperSid(
    _In_ PCSID Sid
    )
{
    PISID isid = (PISID)Sid;
    SID_IDENTIFIER_AUTHORITY antiTamperAuthority = SECURITY_ANTI_TAMPER_AUTHORITY;

    if (isid->SubAuthorityCount < 3 || isid->SubAuthorityCount > 8)
        return FALSE;

    if (RtlCompareMemory(
        &isid->IdentifierAuthority,
        &antiTamperAuthority,
        sizeof(SID_IDENTIFIER_AUTHORITY)
        ) != sizeof(SID_IDENTIFIER_AUTHORITY))
    {
        return FALSE;
    }

    if (isid->SubAuthority[0] < 1 || isid->SubAuthority[0] > 5)
        return FALSE;

    return TRUE;
}

typedef enum _PH_APP_SID_TYPE
{
    PhAppSidTypeNone, // not an app SID
    PhAppSidTypeIdentityPackage, // S-1-20-1-..., hash of the package claims (including WIN://SYSAPPID)
    PhAppSidTypeIdentityImage, // S-1-20-2-..., hash of the image and its file ID
    PhAppSidTypeInstance, // S-1-20-3-x-y, boot-wide counter
    PhAppSidTypeSuite, // S-1-20-5-..., hash of the package claims shared by the suite
} PH_APP_SID_TYPE;

// rev from RtlIsValidAntiTamperAppSid, SepAppIdentityFromHash, SepAllocateInstanceSid and SepAppSuiteFromHash
/**
 * Determines what an anti-tamper app SID identifies, and what an identity was derived from.
 *
 * \param Sid The SID.
 * \return The type of the app SID, or PhAppSidTypeNone if the SID is not an app SID.
 */
FORCEINLINE
PH_APP_SID_TYPE
NTAPI
PhGetAppSidType(
    _In_ PCSID Sid
    )
{
    if (!PhIsValidAntiTamperSid(Sid))
        return PhAppSidTypeNone;

    switch (((PISID)Sid)->SubAuthority[0])
    {
    case 1:
        return PhAppSidTypeIdentityPackage;
    case 2:
        return PhAppSidTypeIdentityImage;
    case 3:
        return PhAppSidTypeInstance;
    case 5:
        return PhAppSidTypeSuite;
    }

    return PhAppSidTypeNone;
}

// rev from RtlSubAuthoritySid (dmex)
/**
 * Gets a pointer to a sub-authority of a SID.
 *
 * \param Sid The SID.
 * \param SubAuthority The index of the sub-authority.
 * \return A pointer to the sub-authority.
 */
FORCEINLINE
PULONG
NTAPI
PhSubAuthoritySid(
    _In_ PCSID Sid,
    _In_ ULONG SubAuthority
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSubAuthoritySid((PSID)Sid, SubAuthority);
#else
    return &((PISID)Sid)->SubAuthority[SubAuthority];
#endif
}

// rev from RtlSubAuthorityCountSid (dmex)
/**
 * Gets the number of sub-authorities in a SID.
 *
 * \param Sid The SID.
 * \return A pointer to the sub-authority count.
 */
FORCEINLINE
PUCHAR
NTAPI
PhSubAuthorityCountSid(
    _In_ PCSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSubAuthorityCountSid((PSID)Sid);
#else
    return &((PISID)Sid)->SubAuthorityCount;
#endif
}

// rev from RtlIdentifierAuthoritySid (dmex)
/**
 * Gets the identifier authority of a SID.
 *
 * \param Sid The SID.
 * \return A pointer to the identifier authority.
 */
FORCEINLINE
PSID_IDENTIFIER_AUTHORITY
NTAPI
PhIdentifierAuthoritySid(
    _In_ PCSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlIdentifierAuthoritySid((PSID)Sid);
#else
    return &((PISID)Sid)->IdentifierAuthority;
#endif
}

/**
 * Compares two identifier authorities for equality.
 *
 * \param IdentifierAuthoritySid1 The first identifier authority.
 * \param IdentifierAuthoritySid2 The second identifier authority.
 * \return TRUE if the identifier authorities are equal, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhEqualIdentifierAuthoritySid(
    _In_ PSID_IDENTIFIER_AUTHORITY IdentifierAuthoritySid1,
    _In_ PSID_IDENTIFIER_AUTHORITY IdentifierAuthoritySid2
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlEqualMemory(RtlIdentifierAuthoritySid(IdentifierAuthoritySid1), RtlIdentifierAuthoritySid(IdentifierAuthoritySid2), sizeof(SID_IDENTIFIER_AUTHORITY));
#else
    return (BOOLEAN)RtlEqualMemory(IdentifierAuthoritySid1, IdentifierAuthoritySid2, sizeof(SID_IDENTIFIER_AUTHORITY));
#endif
}

// rev from RtlCreateSecurityDescriptor (dmex)
/**
 * Creates a new security descriptor.
 *
 * \param SecurityDescriptor A pointer to a buffer that receives the new security descriptor.
 * \param Revision The revision level of the security descriptor.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhCreateSecurityDescriptor(
    _Out_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ ULONG Revision
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlCreateSecurityDescriptor(SecurityDescriptor, Revision);
#else
    if (Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    memset(SecurityDescriptor, 0, sizeof(SECURITY_DESCRIPTOR));
    ((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Revision = (BYTE)Revision;
    return STATUS_SUCCESS;
#endif
}

FORCEINLINE
ULONG
NTAPI
PhSidLengthAligned(
    _In_ PCSID Sid
    )
{
    return (ULONG)ALIGN_UP_BY((ULONG)(ULONG_C(8) + ULONG_C(4) * Sid->SubAuthorityCount), 4);
}

FORCEINLINE
ULONG
NTAPI
PhAclLengthAligned(
    _In_ PACL Acl
    )
{
    return (ULONG)ALIGN_UP_BY((ULONG)Acl->AclSize, 4);
}

FORCEINLINE
ULONG
NTAPI
PhLengthSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlLengthSecurityDescriptor(SecurityDescriptor);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    PCSID owner = NULL;
    PCSID group = NULL;
    ULONG length;

    if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        length = sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    else
        length = sizeof(SECURITY_DESCRIPTOR);

    // Owner

    if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

        if (securityDescriptorRelative->Owner)
        {
            owner = (PCSID)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Owner);
        }
    }
    else
    {
        owner = (PCSID)securityDescriptor->Owner;
    }

    if (owner)
    {
        length += PhSidLengthAligned(owner);
    }

    // Group

    if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

        if (securityDescriptorRelative->Group)
        {
            group = (PCSID)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Group);
        }
    }
    else
    {
        group = (PCSID)securityDescriptor->Group;
    }

    if (group)
    {
        length += PhSidLengthAligned(group);
    }

    // Dacl

    if (FlagOn(securityDescriptor->Control, SE_DACL_PRESENT))
    {
        PACL dacl = NULL;

        if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

            if (securityDescriptorRelative->Dacl)
            {
                dacl = (PACL)PTR_ADD_OFFSET(securityDescriptor, securityDescriptorRelative->Dacl);
            }
        }
        else
        {
            dacl = securityDescriptor->Dacl;
        }

        if (dacl)
        {
            length += PhAclLengthAligned(dacl);
        }
    }

    // Sacl

    if (FlagOn(securityDescriptor->Control, SE_SACL_PRESENT))
    {
        PACL sacl = NULL;

        if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

            if (securityDescriptorRelative->Sacl)
            {
                sacl = (PACL)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Sacl);
            }
        }
        else
        {
            sacl = securityDescriptor->Sacl;
        }

        if (sacl)
        {
            length += PhAclLengthAligned(sacl);
        }
    }

#ifdef DEBUG
    assert(RtlLengthSecurityDescriptor(SecurityDescriptor) == length);
#endif

    return length;
#endif
}

FORCEINLINE
BOOLEAN
NTAPI
PhValidSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlValidSecurityDescriptor(SecurityDescriptor);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;
    PCSID owner;
    PCSID group;
    PACL dacl;
    PACL sacl;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return FALSE;

    //
    // Owner
    //

    if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        owner = securityDescriptorRelative->Owner ? (PCSID)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Owner) : NULL;
    }
    else
    {
        owner = (PCSID)securityDescriptor->Owner;
    }

    if (owner && !PhValidSid(owner))
    {
        return FALSE;
    }

    //
    // Group
    //

    if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        group = securityDescriptorRelative->Group ? (PCSID)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Group) : NULL;
    }
    else
    {
        group = (PCSID)securityDescriptor->Group;
    }

    if (group && !PhValidSid(group))
    {
        return FALSE;
    }

    //
    // Dacl
    //

    if (FlagOn(securityDescriptor->Control, SE_DACL_PRESENT))
    {
        if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            dacl = securityDescriptorRelative->Dacl ? (PACL)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Dacl) : NULL;
        }
        else
        {
            dacl = securityDescriptor->Dacl;
        }

        if (dacl && !PhValidAcl(dacl))
        {
            return FALSE;
        }
    }

    //
    // Sacl
    //

    if (FlagOn(securityDescriptor->Control, SE_SACL_PRESENT))
    {
        if (FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            sacl = securityDescriptorRelative->Sacl ? (PACL)RTL_PTR_ADD(securityDescriptor, securityDescriptorRelative->Sacl) : NULL;
        }
        else
        {
            sacl = securityDescriptor->Sacl;
        }

        if (sacl && !PhValidAcl(sacl))
        {
            return FALSE;
        }
    }

    return TRUE;
#endif
}

FORCEINLINE
NTSTATUS
NTAPI
PhMakeSelfRelativeSD(
    _In_ PSECURITY_DESCRIPTOR AbsoluteSecurityDescriptor,
    _Out_writes_bytes_to_opt_(*BufferLength, *BufferLength) PSECURITY_DESCRIPTOR SelfRelativeSecurityDescriptor,
    _Inout_ PULONG BufferLength
    )
{
    PISECURITY_DESCRIPTOR AbsoluteSd;
    PISECURITY_DESCRIPTOR_RELATIVE RelativeSd;
    SECURITY_DESCRIPTOR_CONTROL Control;
    PUCHAR Current;
    ULONG RequiredLength;

    PSID Owner;
    PSID Group;
    PACL Sacl;
    PACL Dacl;

    ULONG OwnerLength;
    ULONG GroupLength;
    ULONG SaclLength;
    ULONG DaclLength;

    AbsoluteSd = (PISECURITY_DESCRIPTOR)AbsoluteSecurityDescriptor;
    RelativeSd = (PISECURITY_DESCRIPTOR_RELATIVE)SelfRelativeSecurityDescriptor;

    Control = AbsoluteSd->Control;

    //
    // Owner
    //

    if (Control & SE_SELF_RELATIVE)
    {
        if (AbsoluteSd->Owner != 0)
            Owner = (PSID)PTR_ADD_OFFSET(AbsoluteSd, AbsoluteSd->Owner);
        else
            Owner = NULL;
    }
    else
    {
        Owner = AbsoluteSd->Owner;
    }

    if (Owner)
        OwnerLength = ALIGN_UP_BY(PhLengthSid((PCSID)Owner), sizeof(ULONG));
    else
        OwnerLength = 0;

    //
    // SACL
    //

    if (Control & SE_SACL_PRESENT)
    {
        if (Control & SE_SELF_RELATIVE)
        {
            if (AbsoluteSd->Sacl != 0)
                Sacl = (PACL)PTR_ADD_OFFSET(AbsoluteSd, AbsoluteSd->Sacl);
            else
                Sacl = NULL;
        }
        else
        {
            Sacl = AbsoluteSd->Sacl;
        }

        if (Sacl)
            SaclLength = ALIGN_UP_BY(Sacl->AclSize, sizeof(ULONG));
        else
            SaclLength = 0;
    }
    else
    {
        Sacl = NULL;
        SaclLength = 0;
    }

    //
    // Group
    //

    if (Control & SE_SELF_RELATIVE)
    {
        if (AbsoluteSd->Group != 0)
            Group = (PSID)PTR_ADD_OFFSET(AbsoluteSd, AbsoluteSd->Group);
        else
            Group = NULL;
    }
    else
    {
        Group = AbsoluteSd->Group;
    }

    if (Group)
        GroupLength = ALIGN_UP_BY(PhLengthSid((PCSID)Group), sizeof(ULONG));
    else
        GroupLength = 0;

    //
    // DACL
    //

    if (Control & SE_DACL_PRESENT)
    {
        if (Control & SE_SELF_RELATIVE)
        {
            if (AbsoluteSd->Dacl != 0)
                Dacl = (PACL)PTR_ADD_OFFSET(AbsoluteSd, AbsoluteSd->Dacl);
            else
                Dacl = NULL;
        }
        else
        {
            Dacl = AbsoluteSd->Dacl;
        }

        if (Dacl)
            DaclLength = ALIGN_UP_BY(Dacl->AclSize, sizeof(ULONG));
        else
            DaclLength = 0;
    }
    else
    {
        Dacl = NULL;
        DaclLength = 0;
    }

    RequiredLength =
        sizeof(SECURITY_DESCRIPTOR_RELATIVE) +
        DaclLength +
        SaclLength +
        OwnerLength +
        GroupLength;

    if (RequiredLength > *BufferLength)
    {
        *BufferLength = RequiredLength;
        return STATUS_BUFFER_TOO_SMALL;
    }

    if (!SelfRelativeSecurityDescriptor)
        return STATUS_INVALID_PARAMETER;

    RtlZeroMemory(RelativeSd, RequiredLength);
    RelativeSd->Revision = AbsoluteSd->Revision;
    RelativeSd->Sbz1 = AbsoluteSd->Sbz1;
    RelativeSd->Control = Control | SE_SELF_RELATIVE;

    Current = (PUCHAR)(RelativeSd + 1);

    //
    // The native implementation copies in this order:
    //
    //   DACL
    //   SACL
    //   Owner
    //   Group
    //
    // This order is not required by the self-relative format, but it is what
    // this implementation emits.
    //

    if (DaclLength)
    {
        RtlMoveMemory(Current, Dacl, DaclLength);
        RelativeSd->Dacl = FIELD_OFFSET(SECURITY_DESCRIPTOR_RELATIVE, Dacl) + sizeof(ULONG); // actually 20
        RelativeSd->Dacl = (ULONG_PTR)PtrToUlong(PTR_SUB_OFFSET(Current, RelativeSd));
        Current += DaclLength;
    }

    if (SaclLength)
    {
        RtlMoveMemory(Current, Sacl, SaclLength);
        RelativeSd->Sacl = PtrToUlong(PTR_SUB_OFFSET(Current, RelativeSd));
        Current += SaclLength;
    }

    if (OwnerLength)
    {
        RtlMoveMemory(Current, Owner, OwnerLength);
        RelativeSd->Owner = PtrToUlong(PTR_SUB_OFFSET(Current, RelativeSd));
        Current += OwnerLength;
    }

    if (GroupLength)
    {
        RtlMoveMemory(Current, Group, GroupLength);
        RelativeSd->Group = PtrToUlong(PTR_SUB_OFFSET(Current, RelativeSd));
    }

    return STATUS_SUCCESS;
}

FORCEINLINE
NTSTATUS
NTAPI
PhAbsoluteToSelfRelativeSD(
    _In_ PSECURITY_DESCRIPTOR AbsoluteSecurityDescriptor,
    _Out_writes_bytes_to_opt_(*BufferLength, *BufferLength) PSECURITY_DESCRIPTOR SelfRelativeSecurityDescriptor,
    _Inout_ PULONG BufferLength
    )
{
    return PhMakeSelfRelativeSD(
        AbsoluteSecurityDescriptor,
        SelfRelativeSecurityDescriptor,
        BufferLength
        );
}

FORCEINLINE
NTSTATUS
NTAPI
PhSelfRelativeToAbsoluteSD2(
    _Inout_ PSECURITY_DESCRIPTOR SelfRelativeSecurityDescriptor,
    _Inout_ PULONG BufferSize
    )
{
    PISECURITY_DESCRIPTOR_RELATIVE relativeSd;
    PISECURITY_DESCRIPTOR absoluteSd;
    ULONG ownerOffset;
    ULONG groupOffset;
    ULONG saclOffset;
    ULONG daclOffset;
    ULONG relativeLength;
    ULONG requiredLength;
    ULONG adjustment;

    relativeSd = (PISECURITY_DESCRIPTOR_RELATIVE)SelfRelativeSecurityDescriptor;

    if (!FlagOn(relativeSd->Control, SE_SELF_RELATIVE))
        return STATUS_BAD_DESCRIPTOR_FORMAT;

    relativeLength = PhLengthSecurityDescriptor(SelfRelativeSecurityDescriptor);
    adjustment = sizeof(SECURITY_DESCRIPTOR) - sizeof(SECURITY_DESCRIPTOR_RELATIVE);
    requiredLength = relativeLength + adjustment;

    if (*BufferSize < requiredLength)
    {
        *BufferSize = requiredLength;
        return STATUS_BUFFER_TOO_SMALL;
    }

    ownerOffset = relativeSd->Owner;
    groupOffset = relativeSd->Group;
    saclOffset = relativeSd->Sacl;
    daclOffset = relativeSd->Dacl;

    if (adjustment)
    {
        RtlMoveMemory(
            (PUCHAR)SelfRelativeSecurityDescriptor + sizeof(SECURITY_DESCRIPTOR),
            (PUCHAR)SelfRelativeSecurityDescriptor + sizeof(SECURITY_DESCRIPTOR_RELATIVE),
            relativeLength - sizeof(SECURITY_DESCRIPTOR_RELATIVE)
            );
    }

    absoluteSd = (PISECURITY_DESCRIPTOR)SelfRelativeSecurityDescriptor;
    absoluteSd->Control &= ~SE_SELF_RELATIVE;
    absoluteSd->Owner = ownerOffset ? (PSID)PTR_ADD_OFFSET(absoluteSd, ownerOffset + adjustment) : NULL;
    absoluteSd->Group = groupOffset ? (PSID)PTR_ADD_OFFSET(absoluteSd, groupOffset + adjustment) : NULL;
    absoluteSd->Sacl = saclOffset ? (PACL)PTR_ADD_OFFSET(absoluteSd, saclOffset + adjustment) : NULL;
    absoluteSd->Dacl = daclOffset ? (PACL)PTR_ADD_OFFSET(absoluteSd, daclOffset + adjustment) : NULL;

    return STATUS_SUCCESS;
}

PHLIBAPI
NTSTATUS
NTAPI
PhConvertSidToStringRef(
    _Inout_ PPH_STRINGREF StringRef,
    _In_ PSID Sid,
    _In_ BOOLEAN AllocateDestinationString
    );

FORCEINLINE
BOOLEAN
PhValidateRelativeSidAtOffset(
    _In_ PVOID Base,
    _In_ ULONG Length,
    _In_ ULONG Offset
    )
{
    PISID sid;
    ULONG remaining;
    ULONG minimumLength;

    if (Offset >= Length || Offset < sizeof(SECURITY_DESCRIPTOR_RELATIVE))
        return FALSE;

    remaining = Length - Offset;

    if (remaining < sizeof(SID) || !IS_ALIGNED(Offset, sizeof(ULONG)))
        return FALSE;

    sid = (PISID)RTL_PTR_ADD(Base, Offset);

    if (sid->Revision != SID_REVISION || sid->SubAuthorityCount > SID_MAX_SUB_AUTHORITIES)
        return FALSE;

    minimumLength = FIELD_OFFSET(SID, SubAuthority) + RTL_FIELD_SIZE(SID, SubAuthority) * sid->SubAuthorityCount;

    if (remaining < minimumLength)
        return FALSE;

    return TRUE;
}

FORCEINLINE
BOOLEAN
PhValidateRelativeAclAtOffset(
    _In_ PVOID Base,
    _In_ ULONG Length,
    _In_ ULONG Offset
    )
{
    PACL acl;
    ULONG remaining;

    if (Offset >= Length || Offset < sizeof(SECURITY_DESCRIPTOR_RELATIVE))
        return FALSE;

    remaining = Length - Offset;

    if (remaining < sizeof(ACL) || !IS_ALIGNED(Offset, sizeof(ULONG)))
        return FALSE;

    acl = (PACL)RTL_PTR_ADD(Base, Offset);

    if (remaining < acl->AclSize)
        return FALSE;

    return PhValidAcl(acl);
}

FORCEINLINE
BOOLEAN
NTAPI
PhValidRelativeSecurityDescriptor(
    _In_reads_bytes_(SecurityDescriptorLength) PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ ULONG SecurityDescriptorLength,
    _In_ SECURITY_INFORMATION RequiredInformation
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlValidRelativeSecurityDescriptor(SecurityDescriptor, SecurityDescriptorLength, RequiredInformation);
#else
    PISECURITY_DESCRIPTOR_RELATIVE securityDescriptor = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

    if (SecurityDescriptorLength < sizeof(SECURITY_DESCRIPTOR_RELATIVE))
        return FALSE;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return FALSE;

    if (!FlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        return FALSE;

    //
    // Owner
    //

    if (securityDescriptor->Owner)
    {
        if (!PhValidateRelativeSidAtOffset(SecurityDescriptor, SecurityDescriptorLength, securityDescriptor->Owner))
            return FALSE;
    }
    else if (FlagOn(RequiredInformation, OWNER_SECURITY_INFORMATION))
    {
        return FALSE;
    }

    //
    // Group
    //

    if (securityDescriptor->Group)
    {
        if (!PhValidateRelativeSidAtOffset(SecurityDescriptor, SecurityDescriptorLength, securityDescriptor->Group))
            return FALSE;
    }
    else if (FlagOn(RequiredInformation, GROUP_SECURITY_INFORMATION))
    {
        return FALSE;
    }

    //
    // Dacl
    //

    if (FlagOn(securityDescriptor->Control, SE_DACL_PRESENT) && securityDescriptor->Dacl)
    {
        if (!PhValidateRelativeAclAtOffset(SecurityDescriptor, SecurityDescriptorLength, securityDescriptor->Dacl))
            return FALSE;
    }

    //
    // Sacl
    //

    if (FlagOn(securityDescriptor->Control, SE_SACL_PRESENT) || securityDescriptor->Sacl)
    {
        if (!PhValidateRelativeAclAtOffset(SecurityDescriptor, SecurityDescriptorLength, securityDescriptor->Sacl))
            return FALSE;
    }

    return TRUE;
#endif
}

/**
 * Gets the required ACL revision for a given ACE type.
 *
 * \param AceType The ACE type.
 * \return The required ACL revision.
 */
FORCEINLINE
UCHAR
NTAPI
PhRequiredAclRevision(
    _In_ UCHAR AceType
    )
{
    switch (AceType)
    {
    case ACCESS_ALLOWED_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_OBJECT_ACE_TYPE:
    case SYSTEM_AUDIT_OBJECT_ACE_TYPE:
    case SYSTEM_ALARM_OBJECT_ACE_TYPE:
    case ACCESS_ALLOWED_CALLBACK_OBJECT_ACE_TYPE:
    case ACCESS_DENIED_CALLBACK_OBJECT_ACE_TYPE:
    case SYSTEM_AUDIT_CALLBACK_OBJECT_ACE_TYPE:
    case SYSTEM_ALARM_CALLBACK_OBJECT_ACE_TYPE:
        return ACL_REVISION4;

    case ACCESS_ALLOWED_COMPOUND_ACE_TYPE:
        return ACL_REVISION3;

    default:
        return MIN_ACL_REVISION;
    }
}

/**
 * Ensures that an ACL revision is at least the required revision for a given ACE type.
 *
 * \param AclRevision A pointer to the ACL revision.
 * \param AceType The ACE type.
 */
FORCEINLINE
VOID
NTAPI
PhEnsureAclRevision(
    _Inout_ PULONG_PTR AclRevision,
    _In_ UCHAR AceType
    )
{
    UCHAR requiredRevision = PhRequiredAclRevision(AceType);

    if (requiredRevision > *AclRevision)
    {
        *AclRevision = requiredRevision;
    }
}

/**
 * Gets a pointer to the first ACE in an ACL.
 *
 * \param Acl The ACL.
 * \return A pointer to the first ACE.
 */
FORCEINLINE
PVOID
NTAPI
PhFirstAce(
    _In_ PACL Acl
    )
{
    return RTL_PTR_ADD(Acl, sizeof(ACL));
}

/**
 * Gets a pointer to the next ACE in an ACL.
 *
 * \param Ace The current ACE.
 * \return A pointer to the next ACE, or NULL if the ACE size is invalid.
 */
FORCEINLINE
PVOID
NTAPI
PhNextAce(
    _In_ PACL Ace
    )
{
    PACE_HEADER ace = (PACE_HEADER)Ace;

    if (ace->AceSize < sizeof(ACE_HEADER) || (ace->AceSize & 3U) != 0) // enforce alignment
        return NULL;

    return RTL_PTR_ADD(Ace, ace->AceSize);
}

/**
 * Gets a pointer to the first free byte in an ACL.
 *
 * \param Acl The ACL.
 * \param FirstFree A pointer to a variable that receives the pointer to the first free byte.
 * \return TRUE if successful, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhFirstFreeAce(
    _In_ PACL Acl,
    _Out_ PVOID* FirstFree
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlFirstFreeAce(Acl, FirstFree);
#else
    if (!PhValidAcl(Acl))
    {
        *FirstFree = NULL;
        return FALSE;
    }

    ULONG_PTR current = (ULONG_PTR)PhFirstAce(Acl);
    const ULONG_PTR last = (ULONG_PTR)RTL_PTR_ADD(Acl, Acl->AclSize);

    for (USHORT i = 0; i < Acl->AceCount; i++)
    {
        if (current >= last)
            goto InvalidAcl;

        //ULONG_PTR headerEnd = (ULONG_PTR)RTL_PTR_ADD(current, sizeof(ACE_HEADER));
        //if (headerEnd > last)
        //    goto InvalidAcl;

        ULONG_PTR next = (ULONG_PTR)PhNextAce((PACL)current);

        if (next > last)
            goto InvalidAcl;

        current = next;
    }

    *FirstFree = (PVOID)current;
    return TRUE;

InvalidAcl:
    *FirstFree = NULL;
    return FALSE;
#endif
}

/**
 * Gets a pointer to an ACE in an ACL.
 *
 * \param Acl The ACL.
 * \param AceIndex The index of the ACE.
 * \param Ace A pointer to a variable that receives the pointer to the ACE.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetAce(
    _In_ PACL Acl,
    _In_ ULONG AceIndex,
    _Out_ PVOID* Ace
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetAce(Acl, AceIndex, Ace);
#else
    PUCHAR current;
    PUCHAR lastace;

    if (Acl->AclRevision < MIN_ACL_REVISION ||
        Acl->AclRevision > MAX_ACL_REVISION ||
        AceIndex >= Acl->AceCount)
    {
        return STATUS_INVALID_ACL;
    }

    current = (PUCHAR)PhFirstAce(Acl);
    lastace = (PUCHAR)RTL_PTR_ADD(Acl, Acl->AclSize);

    for (ULONG i = 0; i < AceIndex; i++)
    {
        if ((ULONG_PTR)current >= (ULONG_PTR)lastace)
            return STATUS_INVALID_ACL;

        current = (PUCHAR)PhNextAce((PACL)current);

        if (!current)
            return STATUS_INVALID_ACL;
    }

    if ((ULONG_PTR)current >= (ULONG_PTR)lastace)
        return STATUS_INVALID_ACL;

    *Ace = current;
    return STATUS_SUCCESS;
#endif
}

/**
 * Adds one or more Access Control Entries (ACEs) to an Access Control List (ACL).
 *
 * \param Acl A pointer to an ACL structure.
 * \param AceRevision The revision level of the ACEs being added.
 * \param StartingAceIndex The zero-based index at which to add the new ACEs.
 * \param AceList A pointer to a buffer containing the list of ACEs to be added.
 * \param AceListLength The size of the ACE list in bytes.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhAddAce(
    _Inout_ PACL Acl,
    _In_ ULONG AceRevision,
    _In_ ULONG StartingAceIndex,
    _In_reads_bytes_(AceListLength) PVOID AceList,
    _In_ ULONG AceListLength
    )
{
    PVOID firstFreeAce;
    PVOID insertionPoint;
    ULONG currentAceCount;
    ULONG_PTR targetAclRevision;
    ULONG_PTR sourceAceAddress;
    ULONG_PTR sourceAceEndAddress;
    ULONG_PTR aclEndAddress;
    USHORT incomingAceCount;
    SIZE_T trailingAceBytes;

    if (!PhValidAcl(Acl))
        return STATUS_INVALID_ACL;
    if (AceListLength == 0)
        return STATUS_SUCCESS;

    if (!PhFirstFreeAce(Acl, &firstFreeAce) || !firstFreeAce)
        return STATUS_INVALID_ACL;

    currentAceCount = Acl->AceCount;

    // Determine target ACL revision
    targetAclRevision = (ULONG_PTR)Acl->AclRevision;

    if ((ULONG_PTR)AceRevision > targetAclRevision)
        targetAclRevision = (ULONG_PTR)AceRevision;

    // Validate incoming ACE list
    sourceAceAddress = (ULONG_PTR)AceList;
    sourceAceEndAddress = sourceAceAddress + AceListLength;
    incomingAceCount = 0;

    while (sourceAceAddress < sourceAceEndAddress)
    {
        PACE_HEADER aceHeader;
        USHORT aceSize;
        UCHAR aceType;

        if (sourceAceAddress + sizeof(ACE_HEADER) > sourceAceEndAddress)
            return STATUS_INVALID_PARAMETER;

        aceHeader = (PACE_HEADER)sourceAceAddress;
        aceType = aceHeader->AceType;
        aceSize = aceHeader->AceSize;

        if (aceType > SYSTEM_ALARM_ACE_TYPE)
        {
            if (aceType <= ACCESS_ALLOWED_COMPOUND_ACE_TYPE)
            {
                if (AceRevision < ACL_REVISION3)
                    return STATUS_INVALID_PARAMETER;
            }
            else if (aceType <= SYSTEM_ALARM_OBJECT_ACE_TYPE)
            {
                if (AceRevision < ACL_REVISION4)
                    return STATUS_INVALID_PARAMETER;
            }
            else if (aceSize == 0)
            {
                return STATUS_INVALID_PARAMETER;
            }
        }

        if (aceSize == 0 || sourceAceAddress + aceSize > sourceAceEndAddress)
            return STATUS_INVALID_PARAMETER;

        sourceAceAddress += aceSize;
        incomingAceCount++;
    }

    if (sourceAceAddress != sourceAceEndAddress)
        return STATUS_INVALID_PARAMETER;

    // Check for USHORT overflow on AceCount
    if (currentAceCount + incomingAceCount > MAXUSHORT)
        return STATUS_INVALID_PARAMETER;

    // Determine insertion point
    insertionPoint = firstFreeAce;

    if (StartingAceIndex != 0 && StartingAceIndex < currentAceCount)
    {
        NTSTATUS status = PhGetAce(Acl, StartingAceIndex, &insertionPoint);

        if (!NT_SUCCESS(status))
            return status;
    }

    // Capacity check
    aclEndAddress = (ULONG_PTR)Acl + Acl->AclSize;

    // Overflow-safe check: Is (firstFreeAce + AceListLength) > aclEndAddress?
    if (AceListLength > (SIZE_T)((ULONG_PTR)aclEndAddress - (ULONG_PTR)firstFreeAce))
        return STATUS_BUFFER_TOO_SMALL;

    // Shift and Copy
    trailingAceBytes = (SIZE_T)((ULONG_PTR)firstFreeAce - (ULONG_PTR)insertionPoint);

    if (trailingAceBytes > 0)
    {
        RtlMoveMemory(PTR_ADD_OFFSET(insertionPoint, AceListLength), insertionPoint, trailingAceBytes);
    }

    RtlCopyMemory(insertionPoint, AceList, AceListLength);

    // Finalize
    Acl->AceCount = (USHORT)(currentAceCount + incomingAceCount);
    Acl->AclRevision = (UCHAR)targetAclRevision;

    return STATUS_SUCCESS;
}

/**
 * Creates an ACL.
 *
 * \param Acl A pointer to a buffer that receives the new ACL.
 * \param Length The size of the ACL buffer.
 * \param Revision The revision level of the ACL.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhCreateAcl(
    _Out_ PACL Acl,
    _In_ ULONG Length,
    _In_ ULONG Revision
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlCreateAcl(Acl, Length, Revision);
#else
    if (Length < sizeof(ACL))
        return STATUS_BUFFER_TOO_SMALL;
    if (Length > 0xFFFC)
        return STATUS_INVALID_PARAMETER;
    if (Revision < MIN_ACL_REVISION || Revision > MAX_ACL_REVISION)
        return STATUS_REVISION_MISMATCH;

    memset(Acl, 0, Length);
    Acl->AclRevision = (BYTE)Revision;
    Acl->AclSize = (USHORT)(Length & ~0x0003);
    return STATUS_SUCCESS;
#endif
}

/**
 * Gets the DACL from a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param DaclPresent Receives TRUE if a DACL is present, FALSE otherwise.
 * \param Dacl Receives a pointer to the DACL.
 * \param DaclDefaulted Receives TRUE if the DACL was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetDaclSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Out_ PBOOLEAN DaclPresent,
    _Outptr_result_maybenull_ PACL* Dacl,
    _Out_ PBOOLEAN DaclDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetDaclSecurityDescriptor(SecurityDescriptor, DaclPresent, Dacl, DaclDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    BOOLEAN present = FALSE;
    BOOLEAN defaulted = FALSE;
    PACL dacl = NULL;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    if (present = BooleanFlagOn(securityDescriptor->Control, SE_DACL_PRESENT))
    {
        defaulted = BooleanFlagOn(securityDescriptor->Control, SE_DACL_DEFAULTED);

        if (BooleanFlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

            if (securityDescriptorRelative->Dacl)
            {
                dacl = (PACL)RTL_PTR_ADD(SecurityDescriptor, securityDescriptorRelative->Dacl);
            }
        }
        else
        {
            dacl = securityDescriptor->Dacl;
        }
    }

    *Dacl = dacl;
    *DaclDefaulted = defaulted;
    *DaclPresent = present;

    return STATUS_SUCCESS;
#endif
}

/**
 * Sets the DACL of a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param DaclPresent TRUE if a DACL is present, FALSE otherwise.
 * \param Dacl A pointer to the DACL.
 * \param DaclDefaulted TRUE if the DACL was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetDaclSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ BOOLEAN DaclPresent,
    _In_opt_ PACL Dacl,
    _In_opt_ BOOLEAN DaclDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSetDaclSecurityDescriptor(SecurityDescriptor, DaclPresent, Dacl, DaclDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    SECURITY_DESCRIPTOR_CONTROL control;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;
    control = securityDescriptor->Control;

    if (FlagOn(control, SE_SELF_RELATIVE))
        return STATUS_INVALID_SECURITY_DESCR;

    if (DaclPresent)
    {
        control |= SE_DACL_PRESENT;
        securityDescriptor->Dacl = NULL;

        if (Dacl)
            securityDescriptor->Dacl = Dacl;

        control &= ~SE_DACL_DEFAULTED;

        if (DaclDefaulted)
            control |= SE_DACL_DEFAULTED;
    }
    else
    {
        control &= ~SE_DACL_PRESENT;
    }

    securityDescriptor->Control = control;
    return STATUS_SUCCESS;
#endif
}

/**
 * Gets the DACL from a security descriptor, ensuring it is not NULL.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param DaclPresent Receives TRUE if a DACL is present, FALSE otherwise.
 * \param DaclDefaulted Receives TRUE if the DACL was defaulted, FALSE otherwise.
 * \param Dacl Receives a pointer to the DACL.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetDaclSecurityDescriptorNotNull(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Out_ PBOOLEAN DaclPresent,
    _Out_ PBOOLEAN DaclDefaulted,
    _Outptr_result_maybenull_ PACL* Dacl
    )
{
    NTSTATUS status;
    BOOLEAN present = FALSE;
    BOOLEAN defaulted = FALSE;
    PACL dacl = NULL;

    status = PhGetDaclSecurityDescriptor(
        SecurityDescriptor,
        &present,
        &dacl,
        &defaulted
        );

    if (NT_SUCCESS(status))
    {
        if (dacl)
        {
            *DaclPresent = present;
            *DaclDefaulted = defaulted;
            *Dacl = dacl;
        }
        else
        {
            status = STATUS_INVALID_SECURITY_DESCR;
        }
    }

    return status;
}

/**
 * Gets the SACL from a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param SaclPresent Receives TRUE if a SACL is present, FALSE otherwise.
 * \param Sacl Receives a pointer to the SACL.
 * \param SaclDefaulted Receives TRUE if the SACL was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetSaclSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Out_ PBOOLEAN SaclPresent,
    _Outptr_result_maybenull_ PACL* Sacl,
    _Out_ PBOOLEAN SaclDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetSaclSecurityDescriptor(SecurityDescriptor, SaclPresent, Sacl, SaclDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    BOOLEAN present = FALSE;
    BOOLEAN defaulted = FALSE;
    PACL sacl = NULL;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    if (present = BooleanFlagOn(securityDescriptor->Control, SE_SACL_PRESENT))
    {
        defaulted = BooleanFlagOn(securityDescriptor->Control, SE_SACL_DEFAULTED);

        if (BooleanFlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
        {
            PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

            if (securityDescriptorRelative->Sacl)
            {
                sacl = (PACL)RTL_PTR_ADD(SecurityDescriptor, securityDescriptorRelative->Sacl);
            }
        }
        else
        {
            sacl = securityDescriptor->Sacl;
        }
    }

    *Sacl = sacl;
    *SaclDefaulted = defaulted;
    *SaclPresent = present;

    return STATUS_SUCCESS;
#endif
}

/**
 * Sets the SACL of a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param SaclPresent TRUE if a SACL is present, FALSE otherwise.
 * \param Sacl A pointer to the SACL.
 * \param SaclDefaulted TRUE if the SACL was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetSaclSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ BOOLEAN SaclPresent,
    _In_opt_ PACL Sacl,
    _In_opt_ BOOLEAN SaclDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSetSaclSecurityDescriptor(SecurityDescriptor, SaclPresent, Sacl, SaclDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    SECURITY_DESCRIPTOR_CONTROL control;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;
    control = securityDescriptor->Control;

    if (FlagOn(control, SE_SELF_RELATIVE))
        return STATUS_INVALID_SECURITY_DESCR;

    if (SaclPresent)
    {
        control |= SE_SACL_PRESENT;
        securityDescriptor->Sacl = NULL;

        if (Sacl)
            securityDescriptor->Sacl = Sacl;

        control &= ~SE_SACL_DEFAULTED;

        if (SaclDefaulted)
            control |= SE_SACL_DEFAULTED;
    }
    else
    {
        control &= ~SE_SACL_PRESENT;
    }

    securityDescriptor->Control = control;
    return STATUS_SUCCESS;
#endif
}

/**
 * Gets the owner from a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param Owner Receives a pointer to the owner SID.
 * \param OwnerDefaulted Receives TRUE if the owner was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetOwnerSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Outptr_result_maybenull_ PSID* Owner,
    _Out_ PBOOLEAN OwnerDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetOwnerSecurityDescriptor(SecurityDescriptor, Owner, OwnerDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    BOOLEAN present = FALSE;
    BOOLEAN defaulted = FALSE;
    PSID owner = NULL;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    defaulted = BooleanFlagOn(securityDescriptor->Control, SE_OWNER_DEFAULTED);

    if (BooleanFlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

        if (securityDescriptorRelative->Owner)
        {
            owner = RTL_PTR_ADD(SecurityDescriptor, securityDescriptorRelative->Owner);
        }
    }
    else
    {
        owner = securityDescriptor->Owner;
    }

    *OwnerDefaulted = defaulted;
    *Owner = owner;
    return STATUS_SUCCESS;
#endif
}

/**
 * Sets the owner of a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param Owner A pointer to the owner SID.
 * \param OwnerDefaulted TRUE if the owner was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetOwnerSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_opt_ PSID Owner,
    _In_opt_ BOOLEAN OwnerDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSetOwnerSecurityDescriptor(SecurityDescriptor, Owner, OwnerDefaulted);
#else
    if (((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    if (FlagOn(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_SELF_RELATIVE))
    {
        return STATUS_INVALID_SECURITY_DESCR;
    }
    else
    {
        if (OwnerDefaulted)
            SetFlag(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_OWNER_DEFAULTED);
        else
            ClearFlag(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_OWNER_DEFAULTED);

        ((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Owner = Owner;

        return STATUS_SUCCESS;
    }
#endif
}

/**
 * Gets the group from a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param Group Receives a pointer to the group SID.
 * \param GroupDefaulted Receives TRUE if the group was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetGroupSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Outptr_result_maybenull_ PSID* Group,
    _Out_ PBOOLEAN GroupDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetGroupSecurityDescriptor(SecurityDescriptor, Group, GroupDefaulted);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;
    BOOLEAN present = FALSE;
    BOOLEAN defaulted = FALSE;
    PSID group = NULL;

    if (securityDescriptor->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    defaulted = BooleanFlagOn(securityDescriptor->Control, SE_GROUP_DEFAULTED);

    if (BooleanFlagOn(securityDescriptor->Control, SE_SELF_RELATIVE))
    {
        PISECURITY_DESCRIPTOR_RELATIVE securityDescriptorRelative = (PISECURITY_DESCRIPTOR_RELATIVE)SecurityDescriptor;

        if (securityDescriptorRelative->Group)
        {
            group = RTL_PTR_ADD(SecurityDescriptor, securityDescriptorRelative->Group);
        }
    }
    else
    {
        group = securityDescriptor->Group;
    }

    *GroupDefaulted = defaulted;
    *Group = group;
    return STATUS_SUCCESS;
#endif
}

/**
 * Sets the group of a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param Group A pointer to the group SID.
 * \param GroupDefaulted TRUE if the group was defaulted, FALSE otherwise.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetGroupSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_opt_ PSID Group,
    _In_opt_ BOOLEAN GroupDefaulted
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSetGroupSecurityDescriptor(SecurityDescriptor, Group, GroupDefaulted);
#else
    if (((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    if (FlagOn(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_SELF_RELATIVE))
    {
        return STATUS_INVALID_SECURITY_DESCR;
    }
    else
    {
        if (GroupDefaulted)
            SetFlag(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_GROUP_DEFAULTED);
        else
            ClearFlag(((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control, SE_GROUP_DEFAULTED);

        ((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Group = Group;

        return STATUS_SUCCESS;
    }
#endif
}

/**
 * Gets the control and revision information from a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param Control Receives the control information.
 * \param Revision Receives the revision level.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhGetControlSecurityDescriptor(
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _Out_ PSECURITY_DESCRIPTOR_CONTROL Control,
    _Out_ PULONG Revision
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetControlSecurityDescriptor(SecurityDescriptor, Control, Revision);
#else
    *Revision = ((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Revision;

    if (((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Revision != SECURITY_DESCRIPTOR_REVISION)
        return STATUS_UNKNOWN_REVISION;

    *Control = ((PISECURITY_DESCRIPTOR)SecurityDescriptor)->Control;
    return STATUS_SUCCESS;
#endif
}

/**
 * Sets the control bits of a security descriptor.
 *
 * \param SecurityDescriptor The security descriptor.
 * \param ControlBitsOfInterest The control bits to be set or cleared.
 * \param ControlBitsToSet The control bits to set.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetControlSecurityDescriptor(
    _Inout_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ SECURITY_DESCRIPTOR_CONTROL ControlBitsOfInterest,
    _In_ SECURITY_DESCRIPTOR_CONTROL ControlBitsToSet
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlSetControlSecurityDescriptor(SecurityDescriptor, ControlBitsOfInterest, ControlBitsToSet);
#else
    PISECURITY_DESCRIPTOR securityDescriptor = (PISECURITY_DESCRIPTOR)SecurityDescriptor;

    if (
        ((~ControlBitsOfInterest) & ControlBitsToSet) != 0 ||
        (ControlBitsOfInterest & (SE_OWNER_DEFAULTED | SE_GROUP_DEFAULTED | SE_DACL_PRESENT |
            SE_DACL_DEFAULTED | SE_SACL_PRESENT | SE_SACL_DEFAULTED | SE_RM_CONTROL_VALID | SE_SELF_RELATIVE)) != 0
        )
    {
        return STATUS_INVALID_PARAMETER;
    }

    securityDescriptor->Control = (SECURITY_DESCRIPTOR_CONTROL)(ControlBitsToSet | (securityDescriptor->Control & ~ControlBitsOfInterest));
    return STATUS_SUCCESS;
#endif
}

/**
 * Adds an access-allowed ACE with flags to an ACL.
 *
 * \param Acl The ACL.
 * \param AceRevision The revision level.
 * \param AceFlags The ACE flags.
 * \param AccessMask The access mask.
 * \param Sid The SID.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhAddAccessAllowedAceEx(
    _In_ PACL Acl,
    _In_ ULONG AceRevision,
    _In_ UCHAR AceFlags,
    _In_ ACCESS_MASK AccessMask,
    _In_ PCSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlAddAccessAllowedAceEx(Acl, AceRevision, AceFlags, AccessMask, (PSID)Sid);
#else
    PVOID offset;
    ULONG targetAclRevision;
    ULONG sidLength;
    ULONG aceSize;

    if (!PhValidSid(Sid))
        return STATUS_INVALID_SID;
    if (AceRevision > MAX_ACL_REVISION || Acl->AclRevision > MAX_ACL_REVISION)
        return STATUS_REVISION_MISMATCH;
    if ((AceFlags & ~0x3Fu) != 0)
        return STATUS_INVALID_PARAMETER;
    if (!PhValidAcl(Acl))
        return STATUS_INVALID_ACL;

    targetAclRevision = Acl->AclRevision;

    if (AceRevision > targetAclRevision)
        targetAclRevision = AceRevision;

    if (!PhFirstFreeAce(Acl, &offset))
        return STATUS_INVALID_ACL;

    sidLength = PhLengthSid(Sid);
    aceSize = UFIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + sidLength;

    if (aceSize > USHRT_MAX)
        return STATUS_INVALID_BUFFER_SIZE;
    if ((ULONG_PTR)RTL_PTR_ADD(offset, aceSize) > (ULONG_PTR)RTL_PTR_ADD(Acl, Acl->AclSize))
        return STATUS_ALLOTTED_SPACE_EXCEEDED;

    PACCESS_ALLOWED_ACE ace = (PACCESS_ALLOWED_ACE)offset;
    PACE_HEADER header = &ace->Header;
    header->AceType = ACCESS_ALLOWED_ACE_TYPE;
    header->AceFlags = AceFlags;
    header->AceSize = (USHORT)aceSize;
    ace->Mask = AccessMask;
    RtlCopyMemory(&ace->SidStart, Sid, sidLength);
    Acl->AceCount++;
    Acl->AclRevision = (UCHAR)targetAclRevision;
    return STATUS_SUCCESS;
#endif
}

/**
 * Adds an access-allowed ACE to an ACL.
 *
 * \param Acl The ACL.
 * \param AceRevision The revision level.
 * \param AccessMask The access mask.
 * \param Sid The SID.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhAddAccessAllowedAce(
    _In_ PACL Acl,
    _In_ ULONG AceRevision,
    _In_ ACCESS_MASK AccessMask,
    _In_ CONST SID* Sid
    )
{
    return PhAddAccessAllowedAceEx(Acl, AceRevision, 0, AccessMask, Sid);
}

/**
 * Acquires the PEB lock.
 *
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhAcquirePebLock(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlAcquirePebLock();
#else
    return RtlEnterCriticalSection(NtCurrentPeb()->FastPebLock);
#endif
}

/**
 * Releases the PEB lock.
 *
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhReleasePebLock(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlReleasePebLock();
#else
    return RtlLeaveCriticalSection(NtCurrentPeb()->FastPebLock);
#endif
}

/**
 * Acquires the loader lock.
 *
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhAcquireLoaderLock(
    VOID
    )
{
    return RtlEnterCriticalSection(NtCurrentPeb()->LoaderLock);
}

/**
 * Releases the loader lock.
 *
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhReleaseLoaderLock(
    VOID
    )
{
    return RtlLeaveCriticalSection(NtCurrentPeb()->LoaderLock);
}

/**
 * Gets the primary group of the current thread.
 *
 * \return The primary group RID.
 */
FORCEINLINE
USHORT
NTAPI
PhGetCurrentThreadPrimaryGroup(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetCurrentThreadPrimaryGroup();
#else
    return NtCurrentTeb()->PrimaryGroupAffinity.Group;
#endif
}

/**
 * Gets the session ID of the current service session.
 *
 * \return The session ID.
 */
FORCEINLINE
ULONG
NTAPI
PhGetCurrentServiceSessionId(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetCurrentServiceSessionId();
#else
    if (NtCurrentPeb()->SharedData && NtCurrentPeb()->SharedData->ServiceSessionId)
        return NtCurrentPeb()->SharedData->ServiceSessionId;
    else
        return 0;
#endif
}

/**
 * Gets the active console session ID.
 *
 * \return The active console session ID.
 */
FORCEINLINE
ULONG
NTAPI
PhGetActiveConsoleId(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetActiveConsoleId();
#else
    if (NtCurrentPeb()->SharedData && NtCurrentPeb()->SharedData->ServiceSessionId)
        return NtCurrentPeb()->SharedData->ActiveConsoleId;
    else
        return USER_SHARED_DATA->ActiveConsoleId;
#endif
}

/**
 * Gets the process ID of the foreground process in the console session.
 *
 * \return The process ID.
 */
FORCEINLINE
LONGLONG
NTAPI
PhGetConsoleSessionForegroundProcessId(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetConsoleSessionForegroundProcessId();
#else
    if (NtCurrentPeb()->SharedData && NtCurrentPeb()->SharedData->ServiceSessionId)
        return NtCurrentPeb()->SharedData->ConsoleSessionForegroundProcessId;
    else
        return USER_SHARED_DATA->ConsoleSessionForegroundProcessId;
#endif
}

/**
 * Gets the NT system root path.
 *
 * \return The NT system root path.
 */
FORCEINLINE
PWSTR
NTAPI
PhRtlGetNtSystemRoot(
    VOID
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlGetNtSystemRoot();
#else
    if (NtCurrentPeb()->SharedData && NtCurrentPeb()->SharedData->ServiceSessionId) // RtlGetCurrentServiceSessionId
        return NtCurrentPeb()->SharedData->NtSystemRoot;
    else
        return USER_SHARED_DATA->NtSystemRoot;
#endif
}

/**
 * Checks if long paths are enabled.
 *
 * \return TRUE if long paths are enabled, FALSE otherwise.
 */
FORCEINLINE
BOOLEAN
NTAPI
PhAreLongPathsEnabled(
    VOID
    )
{
//#if defined(PHNT_NATIVE_INLINE)
//    return RtlAreLongPathsEnabled();
//#else
    return NtCurrentPeb()->IsLongPathAwareProcess;
//#endif
}

/**
 * Frees a Unicode string.
 *
 * \param UnicodeString The Unicode string to free.
 */
FORCEINLINE
VOID
NTAPI
PhFreeUnicodeString(
    _Inout_ _At_(UnicodeString->Buffer, _Frees_ptr_opt_) PUNICODE_STRING UnicodeString
    )
{
#if defined(PHNT_NATIVE_INLINE)
    RtlFreeUnicodeString(UnicodeString);
#else
    if (UnicodeString->Buffer)
    {
        RtlFreeHeap(RtlProcessHeap(), 0, UnicodeString->Buffer);
        memset(UnicodeString, 0, sizeof(UNICODE_STRING));
    }
#endif
}

/**
 * Frees an ANSI string.
 *
 * \param AnsiString The ANSI string to free.
 */
FORCEINLINE
VOID
NTAPI
PhFreeAnsiString(
    _Inout_ _At_(AnsiString->Buffer, _Frees_ptr_opt_) PANSI_STRING AnsiString
    )
{
#if defined(PHNT_NATIVE_INLINE)
    RtlFreeAnsiString(AnsiString);
#else
    if (AnsiString->Buffer)
    {
        RtlFreeHeap(RtlProcessHeap(), 0, AnsiString->Buffer);
        memset(AnsiString, 0, sizeof(ANSI_STRING));
    }
#endif
}

/**
 * Frees a UTF-8 string.
 *
 * \param Utf8String The UTF-8 string to free.
 */
FORCEINLINE
VOID
NTAPI
PhFreeUTF8String(
    _Inout_ _At_(Utf8String->Buffer, _Frees_ptr_opt_) PUTF8_STRING Utf8String
    )
{
#if defined(PHNT_NATIVE_INLINE)
    RtlFreeUTF8String(Utf8String);
#else
    if (Utf8String->Buffer)
    {
        RtlFreeHeap(RtlProcessHeap(), 0, Utf8String->Buffer);
        memset(Utf8String, 0, sizeof(UTF8_STRING));
    }
#endif
}

/**
 * Frees a SID.
 *
 * \param Sid The SID to free.
 * \return NULL.
 */
FORCEINLINE
PVOID
NTAPI
PhFreeSid(
    _In_ _Post_invalid_ PSID Sid
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlFreeSid(Sid);
#else
    RtlFreeHeap(RtlProcessHeap(), 0, Sid);
    return NULL;
#endif
}

//FORCEINLINE
//VOID
//NTAPI
//PhDeleteBoundaryDescriptor(
//    _In_ _Post_invalid_ POBJECT_BOUNDARY_DESCRIPTOR BoundaryDescriptor
//    )
//{
//#if defined(PHNT_NATIVE_INLINE)
//    RtlDeleteBoundaryDescriptor(BoundaryDescriptor);
//#else
//    RtlFreeHeap(RtlProcessHeap(), 0, BoundaryDescriptor);
//#endif
//}

//#define RtlDeleteSecurityObject(ObjectDescriptor) RtlFreeHeap(RtlProcessHeap(), 0, *(ObjectDescriptor))
//FORCEINLINE
//NTSTATUS
//RtlDeleteSecurityObject(
//    _Inout_ PSECURITY_DESCRIPTOR *ObjectDescriptor
//    )
//{
//    RtlFreeHeap(RtlProcessHeap(), 0, *ObjectDescriptor);
//    return STATUS_SUCCESS;
//}

/**
 * Destroys an environment block.
 *
 * \param Environment The environment block to destroy.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhDestroyEnvironment(
    _In_ _Post_invalid_ PVOID Environment
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlDestroyEnvironment(Environment);
#else
    RtlFreeHeap(RtlProcessHeap(), 0, Environment);
    return STATUS_SUCCESS;
#endif
}

/**
 * Destroys process parameters.
 *
 * \param ProcessParameters The process parameters to destroy.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhDestroyProcessParameters(
    _In_ _Post_invalid_ PRTL_USER_PROCESS_PARAMETERS ProcessParameters
    )
{
#if defined(PHNT_NATIVE_INLINE)
    return RtlDestroyProcessParameters(ProcessParameters);
#else
    RtlFreeHeap(RtlProcessHeap(), 0, ProcessParameters);
    return STATUS_SUCCESS;
#endif
}

#define RtlAcquirePebLock PhAcquirePebLock
#define RtlReleasePebLock PhReleasePebLock
#define RtlGetCurrentThreadPrimaryGroup PhGetCurrentThreadPrimaryGroup
#define RtlGetCurrentServiceSessionId PhGetCurrentServiceSessionId
#define RtlGetActiveConsoleId PhGetActiveConsoleId
#define RtlGetConsoleSessionForegroundProcessId PhGetConsoleSessionForegroundProcessId
#define RtlGetNtSystemRoot PhRtlGetNtSystemRoot
#define RtlAreLongPathsEnabled PhAreLongPathsEnabled
//#define RtlFreeUnicodeString(UnicodeString) { if ((UnicodeString)->Buffer) RtlFreeHeap(RtlProcessHeap(), 0, (UnicodeString)->Buffer); memset(UnicodeString, 0, sizeof(UNICODE_STRING)); }
#define RtlFreeUnicodeString PhFreeUnicodeString
//#define RtlFreeAnsiString(UnicodeString) {if ((AnsiString)->Buffer) RtlFreeHeap(RtlProcessHeap(), 0, (AnsiString)->Buffer); memset(AnsiString, 0, sizeof(ANSI_STRING));}
#define RtlFreeAnsiString PhFreeAnsiString
//#define RtlFreeUTF8String(Utf8String) {if ((Utf8String)->Buffer) RtlFreeHeap(RtlProcessHeap(), 0, (Utf8String)->Buffer); memset(Utf8String, 0, sizeof(UTF8_STRING));}
#define RtlFreeUTF8String PhFreeUTF8String
//#define RtlFreeSid(Sid) RtlFreeHeap(RtlProcessHeap(), 0, (Sid))
#define RtlFreeSid PhFreeSid
//#define RtlDeleteBoundaryDescriptor(BoundaryDescriptor) RtlFreeHeap(RtlProcessHeap(), 0, (BoundaryDescriptor))
//#define RtlDeleteBoundaryDescriptor PhDeleteBoundaryDescriptor
//#define RtlDestroyEnvironment(Environment) RtlFreeHeap(RtlProcessHeap(), 0, (Environment))
#define RtlDestroyEnvironment PhDestroyEnvironment
//#define RtlDestroyProcessParameters(ProcessParameters) RtlFreeHeap(RtlProcessHeap(), 0, (ProcessParameters))
#define RtlDestroyProcessParameters PhDestroyProcessParameters

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenNamedObjectPath(
    _In_ HANDLE TokenHandle,
    _In_opt_ PSID Sid,
    _Out_ PPH_STRING* ObjectPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetAppContainerNamedObjectPath(
    _In_ HANDLE TokenHandle,
    _In_opt_ PSID AppContainerSid,
    _In_ BOOLEAN RelativePath,
    _Out_ PPH_STRING* ObjectPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenSessionId(
    _In_ HANDLE TokenHandle,
    _In_ ULONG SessionId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenPrivilege(
    _In_ HANDLE TokenHandle,
    _In_opt_ PCWSTR PrivilegeName,
    _In_opt_ PLUID PrivilegeLuid,
    _In_ ULONG Attributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenPrivilege2(
    _In_ HANDLE TokenHandle,
    _In_ LONG Privilege,
    _In_ ULONG Attributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhAdjustPrivilege(
    _In_opt_ PCWSTR PrivilegeName,
    _In_opt_ LONG Privilege,
    _In_ BOOLEAN Enable
    );

typedef struct _PH_THREAD_PRIVILEGE_STATE
{
    LONG Privilege;
    BOOLEAN Impersonated;
    BOOLEAN WasEnabled;
} PH_THREAD_PRIVILEGE_STATE, *PPH_THREAD_PRIVILEGE_STATE;

PHLIBAPI
NTSTATUS
NTAPI
PhAcquireCurrentThreadPrivilege(
    _In_ LONG Privilege,
    _Out_ PPH_THREAD_PRIVILEGE_STATE State
    );

PHLIBAPI
VOID
NTAPI
PhReleaseCurrentThreadPrivilege(
    _In_ PPH_THREAD_PRIVILEGE_STATE State
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenGroups(
    _In_ HANDLE TokenHandle,
    _In_opt_ PCWSTR GroupName,
    _In_opt_ PSID GroupSid,
    _In_ ULONG Attributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetTokenIsVirtualizationEnabled(
    _In_ HANDLE TokenHandle,
    _In_ BOOLEAN IsVirtualizationEnabled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIntegrityLevelRID(
    _In_ HANDLE TokenHandle,
    _Out_opt_ PMANDATORY_LEVEL_RID IntegrityLevelRID,
    _Out_opt_ PWSTR *IntegrityString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIntegrityLevel(
    _In_ HANDLE TokenHandle,
    _Out_opt_ PMANDATORY_LEVEL IntegrityLevel,
    _Out_opt_ PWSTR *IntegrityString
    );

typedef union _PH_INTEGRITY_LEVEL
{
    USHORT Level;
    struct
    {
        //
        // Lower bits describe amendments to the MANDATOR_LEVEL which are a
        // combination of additional features closely related to integrity on
        // the system.
        //
        USHORT Plus : 1;
        USHORT AppContainer : 1;
        USHORT Spare : 10;

        USHORT Mandatory : 4; // MANDATORY_LEVEL
    };
} PH_INTEGRITY_LEVEL, *PPH_INTEGRITY_LEVEL;

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenIntegrityLevelEx(
    _In_ HANDLE TokenHandle,
    _Out_opt_ PPH_INTEGRITY_LEVEL IntegrityLevel,
    _Out_opt_ PCPH_STRINGREF* IntegrityString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMandatoryPolicy(
    _In_ HANDLE ProcessHandle,
    _Out_ PACCESS_MASK Mask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessMandatoryPolicy(
    _In_ HANDLE ProcessHandle,
    _In_ ACCESS_MASK Mask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTokenProcessTrustLevelRID(
    _In_ HANDLE TokenHandle,
    _Out_opt_ PULONG ProtectionType,
    _Out_opt_ PULONG ProtectionLevel,
    _Out_opt_ PPH_STRING* TrustLevelString,
    _Out_opt_ PPH_STRING* TrustLevelSidString
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileBasicInformation(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_BASIC_INFORMATION BasicInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileBasicInformation(
    _In_ HANDLE FileHandle,
    _In_ PFILE_BASIC_INFORMATION BasicInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileFullAttributesInformation(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_NETWORK_OPEN_INFORMATION FileInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileStandardInformation(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_STANDARD_INFORMATION StandardInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileCompletionNotificationMode(
    _In_ HANDLE FileHandle,
    _In_ ULONG Flags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileSize(
    _In_ HANDLE FileHandle,
    _Out_ PLARGE_INTEGER Size
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileSize(
    _In_ HANDLE FileHandle,
    _In_ PLARGE_INTEGER Size
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFilePosition(
    _In_ HANDLE FileHandle,
    _Out_ PLARGE_INTEGER Position
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFilePosition(
    _In_ HANDLE FileHandle,
    _In_opt_ PLARGE_INTEGER Position
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileAllocationSize(
    _In_ HANDLE FileHandle,
    _Out_ PLARGE_INTEGER AllocationSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileAllocationSize(
    _In_ HANDLE FileHandle,
    _In_ PLARGE_INTEGER AllocationSize
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileIndexNumber(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_INTERNAL_INFORMATION IndexNumber
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileIsRemoteDevice(
    _In_ HANDLE FileHandle,
    _Out_ PBOOLEAN FileIsRemoteDevice
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileDelete(
    _In_ HANDLE FileHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileRename(
    _In_ HANDLE FileHandle,
    _In_opt_ HANDLE RootDirectory,
    _In_ BOOLEAN ReplaceIfExists,
    _In_ PCPH_STRINGREF NewFileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileIoPriorityHint(
    _In_ HANDLE FileHandle,
    _Out_ IO_PRIORITY_HINT* IoPriorityHint
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileIoPriorityHint(
    _In_ HANDLE FileHandle,
    _In_ IO_PRIORITY_HINT IoPriorityHint
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFlushBuffersFile(
    _In_ HANDLE FileHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileHandleName(
    _In_ HANDLE FileHandle,
    _Out_ PPH_STRING *FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileNetworkPhysicalName(
    _In_ HANDLE FileHandle,
    _Out_ PPH_STRING* FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileAllInformation(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_ALL_INFORMATION *FileInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileId(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_ID_INFORMATION FileId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIdsUsingFile(
    _In_ HANDLE FileHandle,
    _Out_ PFILE_PROCESS_IDS_USING_FILE_INFORMATION *ProcessIdsUsingFile
    );

typedef USN *PUSN;

PHLIBAPI
NTSTATUS
NTAPI
PhGetFileUsn(
    _In_ HANDLE FileHandle,
    _Out_ PUSN Usn
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileBypassIO(
    _In_ HANDLE FileHandle,
    _In_ BOOLEAN Enable
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTransactionManagerBasicInformation(
    _In_ HANDLE TransactionManagerHandle,
    _Out_ PTRANSACTIONMANAGER_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTransactionManagerLogFileName(
    _In_ HANDLE TransactionManagerHandle,
    _Out_ PPH_STRING *LogFileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTransactionBasicInformation(
    _In_ HANDLE TransactionHandle,
    _Out_ PTRANSACTION_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetTransactionPropertiesInformation(
    _In_ HANDLE TransactionHandle,
    _Out_opt_ PLARGE_INTEGER Timeout,
    _Out_opt_ TRANSACTION_OUTCOME *Outcome,
    _Out_opt_ PPH_STRING *Description
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetResourceManagerBasicInformation(
    _In_ HANDLE ResourceManagerHandle,
    _Out_opt_ PGUID Guid,
    _Out_opt_ PPH_STRING *Description
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetEnlistmentBasicInformation(
    _In_ HANDLE EnlistmentHandle,
    _Out_ PENLISTMENT_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenDriverByBaseAddress(
    _Out_ PHANDLE DriverHandle,
    _In_ PVOID BaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenDriver(
    _Out_ PHANDLE DriverHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDriverName(
    _In_ HANDLE DriverHandle,
    _Out_ PPH_STRING *Name
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDriverImageFileName(
    _In_ HANDLE DriverHandle,
    _Out_ PPH_STRING *Name
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDriverServiceKeyName(
    _In_ HANDLE DriverHandle,
    _Out_ PPH_STRING *ServiceKeyName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnloadDriver(
    _In_opt_ PVOID BaseAddress,
    _In_opt_ PCPH_STRINGREF Name,
    _In_ PCPH_STRINGREF FileName
    );

typedef _Function_class_(PH_ENUM_PROCESS_MODULES_LIMITED_CALLBACK)
NTSTATUS NTAPI PH_ENUM_PROCESS_MODULES_LIMITED_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID VirtualAddress,
    _In_ PVOID ImageBase,
    _In_ SIZE_T ImageSize,
    _In_ PPH_STRING FileName,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_MODULES_LIMITED_CALLBACK* PPH_ENUM_PROCESS_MODULES_LIMITED_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModulesLimited(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_PROCESS_MODULES_LIMITED_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_PROCESS_MODULES_RUNDOWN_CALLBACK)
NTSTATUS NTAPI PH_ENUM_PROCESS_MODULES_RUNDOWN_CALLBACK(
    _In_ PVOID ImageBase,
    _In_ SIZE_T ImageSize,
    _In_ PPH_STRING FileName,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_MODULES_RUNDOWN_CALLBACK* PPH_ENUM_PROCESS_MODULES_RUNDOWN_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModulesRundown(
    _In_opt_ HANDLE ProcessId,
    _In_ PPH_ENUM_PROCESS_MODULES_RUNDOWN_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

/**
 * A callback function passed to PhEnumProcessModules() and called for each process module.
 *
 * \param Module A structure providing information about the module.
 * \param Context A user-defined value passed to PhEnumProcessModules().
 *
 * \return TRUE to continue the enumeration, FALSE to stop.
 */
typedef _Function_class_(PH_ENUM_PROCESS_MODULES_CALLBACK)
BOOLEAN NTAPI PH_ENUM_PROCESS_MODULES_CALLBACK(
    _In_ PLDR_DATA_TABLE_ENTRY Module,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_MODULES_CALLBACK* PPH_ENUM_PROCESS_MODULES_CALLBACK;

#define PH_ENUM_PROCESS_MODULES_DONT_RESOLVE_WOW64_FS 0x1
#define PH_ENUM_PROCESS_MODULES_TRY_MAPPED_FILE_NAME 0x2
#define PH_ENUM_PROCESS_MODULES_LIMIT 0x800

typedef struct _PH_ENUM_PROCESS_MODULES_PARAMETERS
{
    PPH_ENUM_PROCESS_MODULES_CALLBACK Callback;
    PVOID Context;
    ULONG Flags;
} PH_ENUM_PROCESS_MODULES_PARAMETERS, *PPH_ENUM_PROCESS_MODULES_PARAMETERS;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModules(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_PROCESS_MODULES_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModulesEx(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_PROCESS_MODULES_PARAMETERS Parameters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessModuleLoadCount(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ ULONG LoadCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModules32(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_PROCESS_MODULES_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessModules32Ex(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_PROCESS_MODULES_PARAMETERS Parameters
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessModuleLoadCount32(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ ULONG LoadCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessQuotaLimits(
    _In_ HANDLE ProcessHandle,
    _Out_ PQUOTA_LIMITS QuotaLimits
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessQuotaLimits(
    _In_ HANDLE ProcessHandle,
    _In_ QUOTA_LIMITS QuotaLimits
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessEmptyWorkingSet(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessWorkingSetEmpty(
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessEmptyPageWorkingSet(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T Size
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPriorityClass(
    _In_ HANDLE ProcessHandle,
    _Out_ PUCHAR PriorityClass
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessPriorityClass(
    _In_ HANDLE ProcessHandle,
    _In_ UCHAR PriorityClass
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessIoPriority(
    _In_ HANDLE ProcessHandle,
    _In_ IO_PRIORITY_HINT IoPriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessPagePriority(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG PagePriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessPriorityBoost(
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN DisablePriorityBoost
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessAffinityMask(
    _In_ HANDLE ProcessHandle,
    _In_ KAFFINITY AffinityMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessActivityModerationState(
    _In_ PCPH_STRINGREF ModerationIdentifier,
    _Out_ PSYSTEM_ACTIVITY_MODERATION_APP_SETTINGS ModerationSettings
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessActivityModerationState(
    _In_ PCPH_STRINGREF ModerationIdentifier,
    _In_ SYSTEM_ACTIVITY_MODERATION_APP_TYPE ModerationType,
    _In_ SYSTEM_ACTIVITY_MODERATION_STATE ModerationState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessGroupAffinity(
    _In_ HANDLE ProcessHandle,
    _In_ GROUP_AFFINITY GroupAffinity
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessPowerThrottlingState(
    _In_ HANDLE ProcessHandle,
    _Out_ PPOWER_THROTTLING_PROCESS_STATE PowerThrottlingState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetProcessPowerThrottlingState(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG ControlMask,
    _In_ ULONG StateMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenSection(
    _Out_ PHANDLE SectionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF SectionName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateSection(
    _Out_ PHANDLE SectionHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PLARGE_INTEGER MaximumSize,
    _In_ ULONG SectionPageProtection,
    _In_ ULONG AllocationAttributes,
    _In_opt_ HANDLE FileHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMapViewOfSection(
    _In_ HANDLE SectionHandle,
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*ViewSize) _Writable_bytes_(*ViewSize) _Post_readable_byte_size_(*ViewSize)) PVOID *BaseAddress,
    _In_ SIZE_T CommitSize,
    _In_opt_ PLARGE_INTEGER SectionOffset,
    _Inout_ PSIZE_T ViewSize,
    _In_ SECTION_INHERIT InheritDisposition,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection
    );

PHLIBAPI
NTSTATUS
NTAPI
PhUnmapViewOfSection(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumKernelModules(
    _Out_ PRTL_PROCESS_MODULES *Modules
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumKernelModulesEx(
    _Out_ PRTL_PROCESS_MODULE_INFORMATION_EX *Modules
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetKernelFileName(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetKernelFileNameEx(
    _Out_opt_ PPH_STRING* FileName,
    _Out_ PVOID* ImageBase,
    _Out_ ULONG* ImageSize
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetSecureKernelFileName(
    VOID
    );

/**
 * Gets a pointer to the first process information structure in a buffer returned by
 * PhEnumProcesses().
 *
 * \param Processes A pointer to a buffer returned by PhEnumProcesses().
 */
#define PH_FIRST_PROCESS(Processes) ((PSYSTEM_PROCESS_INFORMATION)(Processes))

/**
 * Gets a pointer to the process information structure after a given structure.
 *
 * \param Process A pointer to a process information structure.
 * \return A pointer to the next process information structure, or NULL if there are no more.
 */
#define PH_NEXT_PROCESS(Process) ( \
    ((PSYSTEM_PROCESS_INFORMATION)(Process))->NextEntryOffset ? \
    (PSYSTEM_PROCESS_INFORMATION)PTR_ADD_OFFSET((Process), \
    ((PSYSTEM_PROCESS_INFORMATION)(Process))->NextEntryOffset) : \
    NULL \
    )

#define PH_PROCESS_EXTENSION(Process) \
    ((PSYSTEM_PROCESS_INFORMATION_EXTENSION)PTR_ADD_OFFSET((Process), \
    UFIELD_OFFSET(SYSTEM_PROCESS_INFORMATION, Threads) + \
    sizeof(SYSTEM_THREAD_INFORMATION) * \
    ((PSYSTEM_PROCESS_INFORMATION)(Process))->NumberOfThreads))

#define PH_EXTENDED_PROCESS_EXTENSION(Process) \
    ((PSYSTEM_PROCESS_INFORMATION_EXTENSION)PTR_ADD_OFFSET((Process), \
    UFIELD_OFFSET(SYSTEM_PROCESS_INFORMATION, Threads) + \
    sizeof(SYSTEM_EXTENDED_THREAD_INFORMATION) * \
    ((PSYSTEM_PROCESS_INFORMATION)(Process))->NumberOfThreads))

// rev from PsGetProcessStartKey (dmex)
#define PH_PROCESS_EXTENSION_STARTKEY(SequenceNumber) \
    ((SequenceNumber) | (((ULONGLONG)USER_SHARED_DATA->BootId) << 0x30)) // SYSTEM_PROCESS_INFORMATION_EXTENSION->ProcessSequenceNumber

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcesses(
    _Out_ PVOID *Processes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessesEx(
    _Out_ PVOID *Processes,
    _In_ SYSTEM_INFORMATION_CLASS SystemInformationClass
    );

/**
 * Gets a pointer to the first basic process information structure in a buffer returned by
 * PhEnumBasicProcessInformation().
 * \param Processes A pointer to a buffer returned by PhEnumBasicProcessInformation().
 */
#define PH_FIRST_BASIC_PROCESS(Processes) ((PSYSTEM_BASICPROCESS_INFORMATION)(Processes))

/**
 * Gets a pointer to the basic process information structure after a given structure.
 * \param Process A pointer to a basic process information structure.
 * \return A pointer to the next basic process information structure, or NULL if there are no more.
 */
#define PH_NEXT_BASIC_PROCESS(Process) ( \
    ((PSYSTEM_BASICPROCESS_INFORMATION)(Process))->NextEntryOffset ? \
    (PSYSTEM_BASICPROCESS_INFORMATION)PTR_ADD_OFFSET((Process), \
    ((PSYSTEM_BASICPROCESS_INFORMATION)(Process))->NextEntryOffset) : \
    NULL \
    )

PHLIBAPI
NTSTATUS
NTAPI
PhEnumBasicProcessInformation(
    _Inout_ PVOID *Buffer,
    _Inout_ PULONG BufferSize
    );

typedef _Function_class_(PH_ENUM_PROCESS_THREADS)
NTSTATUS NTAPI PH_ENUM_PROCESS_THREADS(
    _In_ ULONG NumberOfThreads,
    _In_ PSYSTEM_THREAD_INFORMATION Threads,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_THREADS* PPH_ENUM_PROCESS_THREADS;

NTSTATUS PhEnumProcessThreads(
    _In_ HANDLE ProcessId,
    _In_ PPH_ENUM_PROCESS_THREADS Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_NEXT_PROCESS)
NTSTATUS NTAPI PH_ENUM_NEXT_PROCESS(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_NEXT_PROCESS* PPH_ENUM_NEXT_PROCESS;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumNextProcess(
    _In_opt_ HANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PPH_ENUM_NEXT_PROCESS Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_NEXT_THREAD)
NTSTATUS NTAPI PH_ENUM_NEXT_THREAD(
    _In_ HANDLE ThreadHandle,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_NEXT_THREAD* PPH_ENUM_NEXT_THREAD;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumNextThread(
    _In_ HANDLE ProcessHandle,
    _In_opt_ HANDLE ThreadHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ PPH_ENUM_NEXT_THREAD Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessesForSession(
    _Out_ PVOID *Processes,
    _In_ ULONG SessionId
    );

PHLIBAPI
PSYSTEM_PROCESS_INFORMATION
NTAPI
PhFindProcessInformation(
    _In_ PVOID Processes,
    _In_ HANDLE ProcessId
    );

PHLIBAPI
PSYSTEM_PROCESS_INFORMATION
NTAPI
PhFindProcessInformationByImageName(
    _In_ PVOID Processes,
    _In_ PCPH_STRINGREF ImageName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumHandles(
    _Out_ PSYSTEM_HANDLE_INFORMATION *Handles
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumHandlesEx(
    _Out_ PSYSTEM_HANDLE_INFORMATION_EX *Handles
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessHandles(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_HANDLE_SNAPSHOT_INFORMATION *Handles
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumHandlesGeneric(
    _In_ HANDLE ProcessId,
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN EnableHandleSnapshot,
    _Out_ PSYSTEM_HANDLE_INFORMATION_EX* Handles
    );

#define PH_FIRST_PAGEFILE(Pagefiles) ( \
    /* The size of a pagefile can never be 0. A TotalSize of 0
     * is used to indicate that there are no pagefiles.
     */ ((PSYSTEM_PAGEFILE_INFORMATION)(Pagefiles))->TotalSize ? \
    (PSYSTEM_PAGEFILE_INFORMATION)(Pagefiles) : \
    NULL \
    )
#define PH_NEXT_PAGEFILE(Pagefile) ( \
    ((PSYSTEM_PAGEFILE_INFORMATION)(Pagefile))->NextEntryOffset ? \
    (PSYSTEM_PAGEFILE_INFORMATION)PTR_ADD_OFFSET((Pagefile), \
    ((PSYSTEM_PAGEFILE_INFORMATION)(Pagefile))->NextEntryOffset) : \
    NULL \
    )

#define PH_FIRST_PAGEFILE_EX(Pagefiles) ( \
    ((PSYSTEM_PAGEFILE_INFORMATION_EX)(Pagefiles))->TotalSize ? \
    (PSYSTEM_PAGEFILE_INFORMATION_EX)(Pagefiles) : \
    NULL \
    )
#define PH_NEXT_PAGEFILE_EX(Pagefile) ( \
    ((PSYSTEM_PAGEFILE_INFORMATION_EX)(Pagefile))->NextEntryOffset ? \
    (PSYSTEM_PAGEFILE_INFORMATION_EX)PTR_ADD_OFFSET((Pagefile), \
    ((PSYSTEM_PAGEFILE_INFORMATION_EX)(Pagefile))->NextEntryOffset) : \
    NULL \
    )

PHLIBAPI
NTSTATUS
NTAPI
PhEnumPagefiles(
    _Out_ PVOID *Pagefiles
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumPagefilesEx(
    _Out_ PVOID *Pagefiles
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumPoolTagInformation(
    _Out_ PVOID* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumBigPoolInformation(
    _Out_ PVOID* Buffer
    );

_Must_inspect_result_
PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsContainer(
    _In_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle,
    _Out_opt_ PBOOLEAN IsContainer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsDotNet(
    _In_ HANDLE ProcessId,
    _Out_ PBOOLEAN IsDotNet
    );

#define PH_CLR_USE_SECTION_CHECK 0x1
#define PH_CLR_NO_WOW64_CHECK 0x2
#define PH_CLR_KNOWN_IS_WOW64 0x4

#define PH_CLR_VERSION_1_0 0x1
#define PH_CLR_VERSION_1_1 0x2
#define PH_CLR_VERSION_2_0 0x4
#define PH_CLR_VERSION_4_ABOVE 0x8
#define PH_CLR_CORE_3_0_ABOVE 0x10
#define PH_CLR_VERSION_MASK 0x1f

#define PH_CLR_MSCORLIB_PRESENT 0x10000
#define PH_CLR_CORELIB_PRESENT 0x20000
#define PH_CLR_PROCESS_IS_WOW64 0x100000

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessIsDotNetEx(
    _In_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle,
    _In_ ULONG InFlags,
    _Out_opt_ PBOOLEAN IsDotNet,
    _Out_opt_ PULONG Flags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenDirectoryObject(
    _Out_ PHANDLE DirectoryHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateDirectoryObject(
    _Out_ PHANDLE DirectoryHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreatePrivateNamespace(
    _Out_ PHANDLE NamespaceHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName,
    _In_opt_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ POBJECT_BOUNDARY_DESCRIPTOR BoundaryDescriptor
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenPrivateNamespace(
    _Out_ PHANDLE NamespaceHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName,
    _In_ POBJECT_BOUNDARY_DESCRIPTOR BoundaryDescriptor
    );

PHLIBAPI
POBJECT_BOUNDARY_DESCRIPTOR
NTAPI
PhCreateBoundaryDescriptor(
    _In_ PCPH_STRINGREF Name,
    _In_ ULONG Flags
    );

PHLIBAPI
VOID
NTAPI
PhDeleteBoundaryDescriptor(
    _In_ _Post_invalid_ POBJECT_BOUNDARY_DESCRIPTOR BoundaryDescriptor
    );

typedef _Function_class_(OBJECT_BOUNDARY_ENUM_PROCEDURE)
BOOLEAN NTAPI OBJECT_BOUNDARY_ENUM_PROCEDURE(
    _In_ POBJECT_BOUNDARY_ENTRY Entry,
    _In_opt_ PVOID Context
    );
typedef OBJECT_BOUNDARY_ENUM_PROCEDURE* POBJECT_BOUNDARY_ENUM_PROCEDURE;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumerateBoundaryDescriptorEntries(
    _In_ POBJECT_BOUNDARY_DESCRIPTOR BoundaryDescriptor,
    _In_opt_ POBJECT_BOUNDARY_ENUM_PROCEDURE Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhAddSIDToBoundaryDescriptor(
    _Inout_ POBJECT_BOUNDARY_DESCRIPTOR* BoundaryDescriptor,
    _In_ PCSID RequiredSid
    );

PHLIBAPI
NTSTATUS
NTAPI
PhAddIntegrityLabelToBoundaryDescriptor(
    _Inout_ POBJECT_BOUNDARY_DESCRIPTOR* BoundaryDescriptor,
    _In_ PCSID IntegrityLabel
    );

/**
 * A callback function passed to PhEnumDirectoryObjects() and called for each directory object.
 *
 * \param RootDirectory The handle to the current object directory.
 * \param Name The name of the object.
 * \param TypeName The name of the object's type.
 * \param Context A user-defined value passed to PhEnumDirectoryObjects().
 * \return TRUE to continue the enumeration, FALSE to stop.
 */
typedef _Function_class_(PH_ENUM_DIRECTORY_OBJECTS)
NTSTATUS NTAPI PH_ENUM_DIRECTORY_OBJECTS(
    _In_ HANDLE RootDirectory,
    _In_ PPH_STRINGREF Name,
    _In_ PPH_STRINGREF TypeName,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_DIRECTORY_OBJECTS* PPH_ENUM_DIRECTORY_OBJECTS;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumDirectoryObjects(
    _In_ HANDLE DirectoryHandle,
    _In_ PPH_ENUM_DIRECTORY_OBJECTS Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_DIRECTORY_FILE)
BOOLEAN NTAPI PH_ENUM_DIRECTORY_FILE(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_DIRECTORY_FILE* PPH_ENUM_DIRECTORY_FILE;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumDirectoryFile(
    _In_ HANDLE FileHandle,
    _In_opt_ PCPH_STRINGREF SearchPattern,
    _In_ PPH_ENUM_DIRECTORY_FILE Callback,
    _In_opt_ PVOID Context
    );

/**
 * Enumerates files in a directory.
 *
 * \param FileHandle A handle to the directory.
 * \param SearchPattern An optional search pattern.
 * \param Callback A callback function called for each file.
 * \param Context A user-defined value passed to the callback.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhEnumDirectoryFileZ(
    _In_ HANDLE FileHandle,
    _In_ PCWSTR SearchPattern,
    _In_ PPH_ENUM_DIRECTORY_FILE Callback,
    _In_opt_ PVOID Context
    )
{
    PH_STRINGREF searchPattern;

    PhInitializeStringRef(&searchPattern, SearchPattern);

    return PhEnumDirectoryFile(
        FileHandle,
        &searchPattern,
        Callback,
        Context
        );
}

PHLIBAPI
NTSTATUS
NTAPI
PhEnumDirectoryFileEx(
    _In_ HANDLE FileHandle,
    _In_ FILE_INFORMATION_CLASS FileInformationClass,
    _In_ BOOLEAN ReturnSingleEntry,
    _In_opt_ PCPH_STRINGREF SearchPattern,
    _In_ PPH_ENUM_DIRECTORY_FILE Callback,
    _In_opt_ PVOID Context
    );

/**
 * Enumerates files in a directory with extended options.
 *
 * \param FileHandle A handle to the directory.
 * \param FileInformationClass The type of information to return.
 * \param ReturnSingleEntry Whether to return only a single entry.
 * \param SearchPattern An optional search pattern.
 * \param Callback A callback function called for each file.
 * \param Context A user-defined value passed to the callback.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhEnumDirectoryFileExZ(
    _In_ HANDLE FileHandle,
    _In_ FILE_INFORMATION_CLASS FileInformationClass,
    _In_ BOOLEAN ReturnSingleEntry,
    _In_ PCWSTR SearchPattern,
    _In_ PPH_ENUM_DIRECTORY_FILE Callback,
    _In_opt_ PVOID Context
    )
{
    PH_STRINGREF searchPattern;

    PhInitializeStringRef(&searchPattern, SearchPattern);

    return PhEnumDirectoryFileEx(
        FileHandle,
        FileInformationClass,
        ReturnSingleEntry,
        &searchPattern,
        Callback,
        Context
        );
}

typedef _Function_class_(PH_ENUM_REPARSE_POINT)
NTSTATUS NTAPI PH_ENUM_REPARSE_POINT(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_ SIZE_T InformationLength,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_REPARSE_POINT* PPH_ENUM_REPARSE_POINT;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumReparsePointInformation(
    _In_ HANDLE FileHandle,
    _In_ PPH_ENUM_REPARSE_POINT Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_OBJECT_ID)
NTSTATUS NTAPI PH_ENUM_OBJECT_ID(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_ SIZE_T InformationLength,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_OBJECT_ID* PPH_ENUM_OBJECT_ID;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumObjectIdInformation(
    _In_ HANDLE FileHandle,
    _In_ PPH_ENUM_OBJECT_ID Callback,
    _In_opt_ PVOID Context
    );

#define PH_FIRST_FILE_EA(Information) \
    ((PFILE_FULL_EA_INFORMATION)(Information))
#define PH_NEXT_FILE_EA(Information) \
    (((PFILE_FULL_EA_INFORMATION)(Information))->NextEntryOffset ? \
    (PTR_ADD_OFFSET((Information), ((PFILE_FULL_EA_INFORMATION)(Information))->NextEntryOffset)) : \
    NULL \
    )

typedef _Function_class_(PH_ENUM_FILE_EA)
NTSTATUS NTAPI PH_ENUM_FILE_EA(
    _In_ HANDLE RootDirectory,
    _In_ PFILE_FULL_EA_INFORMATION Information,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_FILE_EA* PPH_ENUM_FILE_EA;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumFileExtendedAttributes(
    _In_ HANDLE FileHandle,
    _In_ PPH_ENUM_FILE_EA Callback,
    _In_opt_ PVOID Context
    );

#define PH_FIRST_STREAM(Streams) ((PFILE_STREAM_INFORMATION)(Streams))
#define PH_NEXT_STREAM(Stream) ( \
    ((PFILE_STREAM_INFORMATION)(Stream))->NextEntryOffset ? \
    (PFILE_STREAM_INFORMATION)(PTR_ADD_OFFSET((Stream), \
    ((PFILE_STREAM_INFORMATION)(Stream))->NextEntryOffset)) : \
    NULL \
    )

PHLIBAPI
NTSTATUS
NTAPI
PhSetFileExtendedAttributes(
    _In_ HANDLE FileHandle,
    _In_ PPH_BYTESREF Name,
    _In_opt_ PPH_BYTESREF Value
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumFileStreams(
    _In_ HANDLE FileHandle,
    _Out_ PVOID *Streams
    );

#define PH_FIRST_LINK(Links) ((PFILE_LINK_ENTRY_INFORMATION)(Links))
#define PH_NEXT_LINK(Links) ( \
    ((PFILE_LINK_ENTRY_INFORMATION)(Links))->NextEntryOffset ? \
    (PFILE_LINK_ENTRY_INFORMATION)(PTR_ADD_OFFSET((Links), \
    ((PFILE_LINK_ENTRY_INFORMATION)(Links))->NextEntryOffset)) : \
    NULL \
    )

typedef _Function_class_(PH_ENUM_FILE_HARDLINKS)
BOOLEAN NTAPI PH_ENUM_FILE_HARDLINKS(
    _In_ PFILE_LINK_ENTRY_INFORMATION Information,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_FILE_HARDLINKS* PPH_ENUM_FILE_HARDLINKS;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumFileHardLinks(
    _In_ HANDLE FileHandle,
    _Out_ PVOID *HardLinks
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQuerySymbolicLinkObject(
    _Out_ PPH_STRING* LinkTarget,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName
    );

/**
 * Queries the target of a symbolic link object.
 *
 * \param LinkTarget Receives the target path.
 * \param RootDirectory An optional root directory handle.
 * \param ObjectName The name of the symbolic link object.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhQuerySymbolicLinkObjectZ(
    _Out_ PPH_STRING* LinkTarget,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCWSTR ObjectName
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, ObjectName);

    return PhQuerySymbolicLinkObject(LinkTarget, RootDirectory, &name);
}

PHLIBAPI
VOID
NTAPI
PhUpdateMupDevicePrefixes(
    VOID
    );

PHLIBAPI
VOID
NTAPI
PhUpdateDosDevicePrefixes(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFlushVolumeCache(
    VOID
    );

PHLIBAPI
PPH_STRING
NTAPI
PhResolveDevicePrefix(
    _In_ PCPH_STRINGREF Name
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetFileName(
    _In_ PPH_STRING FileName
    );

// "X:\"
#define PATH_IS_WIN32_DRIVE_PREFIX(s) ( \
    (s)->Length >= (3 * sizeof(WCHAR)) && \
    (((s)->Buffer[0] >= L'A' && \
      (s)->Buffer[0] <= L'Z') || \
     ((s)->Buffer[0] >= L'a' && \
      (s)->Buffer[0] <= L'z')) && \
    (s)->Buffer[1] == L':' && \
    (s)->Buffer[2] == OBJ_NAME_PATH_SEPARATOR)

// "\??\" or "\\?\" or "\\.\"
#define PATH_IS_WIN32_DOSDEVICES_PREFIX(s) ( \
    (s)->Length >= (4 * sizeof(WCHAR)) && \
    (s)->Buffer[0] == '\\' && \
    ((s)->Buffer[1] == '?' || (s)->Buffer[1] == '\\') && \
    (s)->Buffer[2] == '?' || (s)->Buffer[2] == '.'&& \
    (s)->Buffer[3] == '\\')

// "." or ".."
#define PATH_IS_WIN32_RELATIVE_PREFIX(s) ( \
    (s)->Length == (1 * sizeof(WCHAR)) && (s)->Buffer[0] == L'.' || \
    (s)->Length == (2 * sizeof(WCHAR)) && (s)->Buffer[0] == L'.' && (s)->Buffer[1] == L'.')

PHLIBAPI
PPH_STRING
NTAPI
PhDosPathNameToNtPathName(
    _In_ PCPH_STRINGREF Name
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDosLongPathNameToNtPathNameWithStatus(
    _In_ PCWSTR DosFileName,
    _Out_ PUNICODE_STRING NtFileName,
    _Out_opt_ PWSTR* FilePart,
    _Out_opt_ PRTL_RELATIVE_NAME_U RelativeName
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetNtPathRootPrefix(
    _In_ PCPH_STRINGREF Name
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetExistingPathPrefix(
    _In_ PCPH_STRINGREF Name
    );

PHLIBAPI
PPH_STRING
NTAPI
PhGetExistingPathPrefixWin32(
    _In_ PCPH_STRINGREF Name
    );

typedef enum _PH_MODULE_TYPE
{
    PH_MODULE_TYPE_UNKNOWN = 0,
    PH_MODULE_TYPE_MODULE = 1,
    PH_MODULE_TYPE_MAPPED_FILE = 2,
    PH_MODULE_TYPE_WOW64_MODULE = 3,
    PH_MODULE_TYPE_KERNEL_MODULE = 4,
    PH_MODULE_TYPE_MAPPED_IMAGE = 5,
    PH_MODULE_TYPE_ENCLAVE_MODULE = 6
} PH_MODULE_TYPE;

typedef struct _PH_MODULE_INFO
{
    ULONG Type;
    ULONG Flags;
    ULONG Size;
    ULONG EnclaveType;

    PVOID BaseAddress;
    PVOID ParentBaseAddress;
    PVOID OriginalBaseAddress;
    PVOID EntryPoint;

    PPH_STRING Name;
    PPH_STRING FileName;

    USHORT LoadOrderIndex; // -1 if N/A
    USHORT LoadCount; // -1 if N/A
    USHORT LoadReason; // -1 if N/A
    USHORT Reserved;
    LARGE_INTEGER LoadTime; // 0 if N/A

    PVOID EnclaveBaseAddress;
    SIZE_T EnclaveSize;
} PH_MODULE_INFO, *PPH_MODULE_INFO;

/**
 * A callback function passed to PhEnumGenericModules() and called for each process module.
 *
 * \param Module A structure providing information about the module.
 * \param Context A user-defined value passed to PhEnumGenericModules().
 * \return TRUE to continue the enumeration, FALSE to stop.
 */
typedef _Function_class_(PH_ENUM_GENERIC_MODULES_CALLBACK)
BOOLEAN NTAPI PH_ENUM_GENERIC_MODULES_CALLBACK(
    _In_ PPH_MODULE_INFO Module,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_GENERIC_MODULES_CALLBACK* PPH_ENUM_GENERIC_MODULES_CALLBACK;

#define PH_ENUM_GENERIC_MAPPED_FILES 0x1
#define PH_ENUM_GENERIC_MAPPED_IMAGES 0x2
#define PH_ENUM_GENERIC_LIMITED_MODULES 0x8 // Enumerate image regions via virtual memory pages instead of the loader.

PHLIBAPI
NTSTATUS
NTAPI
PhEnumGenericModules(
    _In_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle,
    _In_ ULONG Flags,
    _In_ PPH_ENUM_GENERIC_MODULES_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

#define PH_KEY_PREDEFINE(Number) ((HANDLE)(LONG_PTR)(-3 - (Number) * 2))
#define PH_KEY_IS_PREDEFINED(Predefine) (((LONG_PTR)(Predefine) < 0) && ((LONG_PTR)(Predefine) & 0x1))
#define PH_KEY_PREDEFINE_TO_NUMBER(Predefine) (ULONG)(((-(LONG_PTR)(Predefine) - 3) >> 1))

#define PH_KEY_LOCAL_MACHINE PH_KEY_PREDEFINE(0) // \Registry\Machine
#define PH_KEY_USERS PH_KEY_PREDEFINE(1) // \Registry\User
#define PH_KEY_CLASSES_ROOT PH_KEY_PREDEFINE(2) // \Registry\Machine\Software\Classes
#define PH_KEY_CURRENT_USER PH_KEY_PREDEFINE(3) // \Registry\User\<SID>
#define PH_KEY_CURRENT_USER_NUMBER 3
#define PH_KEY_MAXIMUM_PREDEFINE 4

PHLIBAPI
NTSTATUS
NTAPI
PhCreateKey(
    _Out_ PHANDLE KeyHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName,
    _In_ ULONG Attributes,
    _In_ ULONG CreateOptions,
    _Out_opt_ PULONG Disposition
    );

/**
 * Creates or opens a registry key.
 *
 * \param KeyHandle Receives the key handle.
 * \param DesiredAccess The desired access rights.
 * \param RootDirectory An optional root directory handle.
 * \param ObjectName The name of the key.
 * \param Attributes Object attributes.
 * \param CreateOptions Options for creating the key.
 * \param Disposition Receives the disposition (created or opened).
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhCreateKeyZ(
    _Out_ PHANDLE KeyHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCWSTR ObjectName,
    _In_ ULONG Attributes,
    _In_ ULONG CreateOptions,
    _Out_opt_ PULONG Disposition
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, ObjectName);

    return PhCreateKey(KeyHandle, DesiredAccess, RootDirectory, &name, Attributes, CreateOptions, Disposition);
}

PHLIBAPI
NTSTATUS
NTAPI
PhOpenKey(
    _Out_ PHANDLE KeyHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName,
    _In_ ULONG Attributes
    );

/**
 * Opens a registry key.
 *
 * \param KeyHandle Receives the key handle.
 * \param DesiredAccess The desired access rights.
 * \param RootDirectory An optional root directory handle.
 * \param ObjectName The name of the key.
 * \param Attributes Object attributes.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhOpenKeyZ(
    _Out_ PHANDLE KeyHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCWSTR ObjectName,
    _In_ ULONG Attributes
    )
{
    PH_STRINGREF name;

    PhInitializeStringRef(&name, ObjectName);

    return PhOpenKey(KeyHandle, DesiredAccess, RootDirectory, &name, Attributes);
}

PHLIBAPI
NTSTATUS
NTAPI
PhLoadAppKey(
    _Out_ PHANDLE KeyHandle,
    _In_ PCPH_STRINGREF FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ ULONG Flags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryKey(
    _In_ HANDLE KeyHandle,
    _In_ KEY_INFORMATION_CLASS KeyInformationClass,
    _Out_ PVOID *Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryKeyInformation(
    _In_ HANDLE KeyHandle,
    _Out_opt_ PKEY_FULL_INFORMATION Information
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryKeyLastWriteTime(
    _In_ HANDLE KeyHandle,
    _Out_ PLARGE_INTEGER LastWriteTime
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryValueKey(
    _In_ HANDLE KeyHandle,
    _In_opt_ PCPH_STRINGREF ValueName,
    _In_ KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
    _Out_ PVOID *Buffer
    );

/**
 * Queries a registry value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to query.
 * \param KeyValueInformationClass The type of information to return.
 * \param Buffer Receives a pointer to the value information.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhQueryValueKeyZ(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ KEY_VALUE_INFORMATION_CLASS KeyValueInformationClass,
    _Out_ PVOID* Buffer
    )
{
    PH_STRINGREF valueName;

    PhInitializeStringRef(&valueName, ValueName);

    return PhQueryValueKey(
        KeyHandle,
        &valueName,
        KeyValueInformationClass,
        Buffer
        );
}

PHLIBAPI
NTSTATUS
NTAPI
PhSetValueKey(
    _In_ HANDLE KeyHandle,
    _In_opt_ PCPH_STRINGREF ValueName,
    _In_ ULONG ValueType,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    );

/**
 * Sets a registry value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to set.
 * \param ValueType The type of the value.
 * \param Buffer The value data.
 * \param BufferLength The length of the value data.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetValueKeyZ(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ ULONG ValueType,
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength
    )
{
    PH_STRINGREF valueName;

    PhInitializeStringRef(&valueName, ValueName);

    return PhSetValueKey(
        KeyHandle,
        &valueName,
        ValueType,
        Buffer,
        BufferLength
        );
}

/**
 * Sets a registry string value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to set.
 * \param String The string data to set.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetValueKeyStringZ(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ PCPH_STRINGREF String
    )
{
    PH_STRINGREF valueName;

    if (String->Length > ULONG_MAX)
    {
        return STATUS_INTEGER_OVERFLOW;
    }

    PhInitializeStringRef(&valueName, ValueName);

    return PhSetValueKey(
        KeyHandle,
        &valueName,
        REG_SZ,
        String->Buffer,
        (ULONG)String->Length + sizeof(UNICODE_NULL)
        );
}

/**
 * Sets a registry string value from a null-terminated string.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to set.
 * \param String The null-terminated string data to set.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetValueKeyString2Z(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ PCWSTR String
    )
{
    PH_STRINGREF valueName;
    PH_STRINGREF valueString;

    PhInitializeStringRef(&valueName, ValueName);
    PhInitializeStringRef(&valueString, String);

    return PhSetValueKey(
        KeyHandle,
        &valueName,
        REG_SZ,
        valueString.Buffer,
        (ULONG)valueString.Length + sizeof(UNICODE_NULL)
        );
}

/**
 * Sets a registry expandable string value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to set.
 * \param String The expandable string data to set.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetExpandKeyString(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ PCWSTR String
    )
{
    PH_STRINGREF valueName;
    PH_STRINGREF valueString;

    PhInitializeStringRef(&valueName, ValueName);
    PhInitializeStringRef(&valueString, String);

    return PhSetValueKey(
        KeyHandle,
        &valueName,
        REG_EXPAND_SZ,
        valueString.Buffer,
        (ULONG)valueString.Length + sizeof(UNICODE_NULL)
        );
}

/**
 * Sets a registry ULONG value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to set.
 * \param Value The ULONG value to set.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhSetValueKeyUlong(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName,
    _In_ ULONG Value
    )
{
    PH_STRINGREF valueName;

    PhInitializeStringRef(&valueName, ValueName);

    return PhSetValueKey(
        KeyHandle,
        &valueName,
        REG_DWORD,
        &Value,
        sizeof(ULONG)
        );
}

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteValueKey(
    _In_ HANDLE KeyHandle,
    _In_opt_ PCPH_STRINGREF ValueName
    );

/**
 * Deletes a registry value.
 *
 * \param KeyHandle A handle to the registry key.
 * \param ValueName The name of the value to delete.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhDeleteValueKeyZ(
    _In_ HANDLE KeyHandle,
    _In_ PCWSTR ValueName
    )
{
    PH_STRINGREF valueName;

    PhInitializeStringRef(&valueName, ValueName);

    return PhDeleteValueKey(KeyHandle, &valueName);
}

typedef _Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI PH_ENUM_KEY_CALLBACK(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_KEY_CALLBACK* PPH_ENUM_KEY_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumerateKey(
    _In_ HANDLE KeyHandle,
    _In_ KEY_INFORMATION_CLASS InformationClass,
    _In_ PPH_ENUM_KEY_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumerateValueKey(
    _In_ HANDLE KeyHandle,
    _In_ KEY_VALUE_INFORMATION_CLASS InformationClass,
    _In_ PPH_ENUM_KEY_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumerateValueKeyEx(
    _In_ HANDLE KeyHandle,
    _In_ ULONG Index,
    _In_ KEY_VALUE_INFORMATION_CLASS InformationClass,
    _Out_ PVOID* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFileWin32(
    _Out_ PHANDLE FileHandle,
    _In_ PCWSTR FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG FileAttributes,
    _In_ ULONG ShareAccess,
    _In_ ULONG CreateDisposition,
    _In_ ULONG CreateOptions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFileWin32Ex(
    _Out_ PHANDLE FileHandle,
    _In_ PCWSTR FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PLARGE_INTEGER AllocationSize,
    _In_ ULONG FileAttributes,
    _In_ ULONG ShareAccess,
    _In_ ULONG CreateDisposition,
    _In_ ULONG CreateOptions,
    _Out_opt_ PULONG CreateStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFileWin32ExAlt(
    _Out_ PHANDLE FileHandle,
    _In_ PCWSTR FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG FileAttributes,
    _In_ ULONG ShareAccess,
    _In_ ULONG CreateDisposition,
    _In_ ULONG CreateOptions,
    _In_ ULONG CreateFlags,
    _In_opt_ PLARGE_INTEGER AllocationSize,
    _Out_opt_ PULONG CreateStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFile(
    _Out_ PHANDLE FileHandle,
    _In_ PCPH_STRINGREF FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG FileAttributes,
    _In_ ULONG ShareAccess,
    _In_ ULONG CreateDisposition,
    _In_ ULONG CreateOptions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateFileEx(
    _Out_ PHANDLE FileHandle,
    _In_ PCPH_STRINGREF FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PLARGE_INTEGER AllocationSize,
    _In_ ULONG FileAttributes,
    _In_ ULONG ShareAccess,
    _In_ ULONG CreateDisposition,
    _In_ ULONG CreateOptions,
    _Out_opt_ PULONG CreateStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenFileWin32(
    _Out_ PHANDLE FileHandle,
    _In_ PCWSTR FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG ShareAccess,
    _In_ ULONG OpenOptions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenFileWin32Ex(
    _Out_ PHANDLE FileHandle,
    _In_ PCWSTR FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG ShareAccess,
    _In_ ULONG OpenOptions,
    _Out_opt_ PULONG OpenStatus
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenFile(
    _Out_ PHANDLE FileHandle,
    _In_ PCPH_STRINGREF FileName,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ ULONG ShareAccess,
    _In_ ULONG OpenOptions,
    _Out_opt_ PULONG OpenStatus
    );

typedef struct _PH_FILE_ID_DESCRIPTOR
{
    FILE_ID_TYPE Type;
    union
    {
        LARGE_INTEGER FileId;
        GUID ObjectId;
        FILE_ID_128 ExtendedFileId;
    };
} PH_FILE_ID_DESCRIPTOR, *PPH_FILE_ID_DESCRIPTOR;

PHLIBAPI
NTSTATUS
NTAPI
PhOpenFileById(
    _Out_ PHANDLE FileHandle,
    _In_ HANDLE VolumeHandle,
    _In_ PPH_FILE_ID_DESCRIPTOR FileId,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG ShareAccess,
    _In_ ULONG OpenOptions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhReOpenFile(
    _Out_ PHANDLE FileHandle,
    _In_ HANDLE OriginalFileHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG ShareAccess,
    _In_ ULONG OpenOptions
    );

PHLIBAPI
NTSTATUS
NTAPI
PhReadFile(
    _In_ HANDLE FileHandle,
    _Out_writes_bytes_(NumberOfBytesToRead) PVOID Buffer,
    _In_ ULONG NumberOfBytesToRead,
    _In_opt_ PLARGE_INTEGER ByteOffset,
    _Out_opt_ PULONG NumberOfBytesRead
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWriteFile(
    _In_ HANDLE FileHandle,
    _In_reads_bytes_(NumberOfBytesToWrite) PVOID Buffer,
    _In_ ULONG NumberOfBytesToWrite,
    _In_opt_ PLARGE_INTEGER ByteOffset,
    _Out_opt_ PULONG NumberOfBytesWritten
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryFullAttributesFileWin32(
    _In_ PCWSTR FileName,
    _Out_ PFILE_NETWORK_OPEN_INFORMATION FileInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryFullAttributesFile(
    _In_ PCPH_STRINGREF FileName,
    _Out_ PFILE_NETWORK_OPEN_INFORMATION FileInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryAttributesFileWin32(
    _In_ PCWSTR FileName,
    _Out_ PFILE_BASIC_INFORMATION FileInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryAttributesFile(
    _In_ PCPH_STRINGREF FileName,
    _Out_ PFILE_BASIC_INFORMATION FileInformation
    );

PHLIBAPI
BOOLEAN
NTAPI
PhDoesFileExistWin32(
    _In_ PCWSTR FileName
    );

PHLIBAPI
BOOLEAN
NTAPI
PhDoesFileExist(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
BOOLEAN
NTAPI
PhDoesDirectoryExistWin32(
    _In_ PCWSTR FileName
    );

PHLIBAPI
BOOLEAN
NTAPI
PhDoesDirectoryExist(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
RTL_PATH_TYPE
NTAPI
PhDetermineDosPathNameType(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteFileWin32(
    _In_ PCWSTR FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteFile(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCopyFileWin32(
    _In_ PCWSTR OldFileName,
    _In_ PCWSTR NewFileName,
    _In_ BOOLEAN FailIfExists
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCopyFileChunkWin32(
    _In_ PCWSTR OldFileName,
    _In_ PCWSTR NewFileName,
    _In_ BOOLEAN FailIfExists
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMoveFile(
    _In_ PCPH_STRINGREF OldFileName,
    _In_ PCPH_STRINGREF NewFileName,
    _In_ BOOLEAN FailIfExists
    );

PHLIBAPI
NTSTATUS
NTAPI
PhMoveFileWin32(
    _In_ PCWSTR OldFileName,
    _In_ PCWSTR NewFileName,
    _In_ BOOLEAN FailIfExists
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateDirectoryWin32(
    _In_ PCPH_STRINGREF DirectoryPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateDirectory(
    _In_ PCPH_STRINGREF DirectoryPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateDirectoryFullPathWin32(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateDirectoryFullPath(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteDirectory(
    _In_ PCPH_STRINGREF DirectoryPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteDirectoryWin32(
    _In_ PCPH_STRINGREF DirectoryPath
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeleteDirectoryFullPath(
    _In_ PCPH_STRINGREF FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreatePipe(
    _Out_ PHANDLE PipeReadHandle,
    _Out_ PHANDLE PipeWriteHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreatePipeEx(
    _Out_ PHANDLE PipeReadHandle,
    _Out_ PHANDLE PipeWriteHandle,
    _In_opt_ PSECURITY_ATTRIBUTES PipeReadAttributes,
    _In_opt_ PSECURITY_ATTRIBUTES PipeWriteAttributes
    );

typedef enum _PH_NAMED_PIPE_PREFIX_TYPE
{
    PhNamedPipePrefixAdministrators,
    PhNamedPipePrefixLocalService,
    PhNamedPipePrefixNetworkService
} PH_NAMED_PIPE_PREFIX_TYPE;

PHLIBAPI
NTSTATUS
NTAPI
PhOpenNamedPipeProtectedPrefix(
    _Out_ PHANDLE DirectoryHandle,
    _In_ PH_NAMED_PIPE_PREFIX_TYPE PrefixType,
    _In_ ACCESS_MASK DesiredAccess
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateNamedPipe(
    _Out_ PHANDLE PipeHandle,
    _In_ PCPH_STRINGREF PipeName
    );

/**
 * Creates a named pipe.
 *
 * \param PipeHandle Receives the pipe handle.
 * \param PipeName The name of the pipe.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhCreateNamedPipeZ(
    _Out_ PHANDLE PipeHandle,
    _In_ PCWSTR PipeName
    )
{
    PH_STRINGREF pipeName;

    PhInitializeStringRef(&pipeName, PipeName);

    return PhCreateNamedPipe(PipeHandle, &pipeName);
}

PHLIBAPI
NTSTATUS
NTAPI
PhCreateNamedPipeEx(
    _Out_ PHANDLE PipeHandle,
    _In_ PCPH_STRINGREF PipeName,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ ULONG CreateDisposition,
    _In_ ULONG PipeType,
    _In_ ULONG MaximumInstances
    );

PHLIBAPI
NTSTATUS
NTAPI
PhConnectPipe(
    _Out_ PHANDLE PipeHandle,
    _In_ PCPH_STRINGREF PipeName
    );

/**
 * Connects to a named pipe.
 *
 * \param PipeHandle Receives the pipe handle.
 * \param PipeName The name of the pipe.
 * \return NTSTATUS Successful or error status.
 */
FORCEINLINE
NTSTATUS
NTAPI
PhConnectPipeZ(
    _Out_ PHANDLE PipeHandle,
    _In_ PCWSTR PipeName
    )
{
    PH_STRINGREF pipeName;

    PhInitializeStringRef(&pipeName, PipeName);

    return PhConnectPipe(PipeHandle, &pipeName);
}

PHLIBAPI
NTSTATUS
NTAPI
PhListenNamedPipe(
    _In_ HANDLE PipeHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDisconnectNamedPipe(
    _In_ HANDLE PipeHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhPeekNamedPipe(
    _In_ HANDLE PipeHandle,
    _Out_writes_bytes_opt_(Length) PVOID Buffer,
    _In_ ULONG Length,
    _Out_opt_ PULONG NumberOfBytesRead,
    _Out_opt_ PULONG NumberOfBytesAvailable,
    _Out_opt_ PULONG NumberOfBytesLeftInMessage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhTransceiveNamedPipe(
    _In_ HANDLE PipeHandle,
    _In_reads_bytes_(InputBufferLength) PVOID InputBuffer,
    _In_ ULONG InputBufferLength,
    _Out_writes_bytes_(OutputBufferLength) PVOID OutputBuffer,
    _In_ ULONG OutputBufferLength,
    _Out_opt_ PULONG NumberOfBytesRead
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWaitForNamedPipe(
    _In_ PCWSTR PipeName,
    _In_opt_ ULONG Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhImpersonateClientOfNamedPipe(
    _In_ HANDLE PipeHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDisableImpersonateNamedPipe(
    _In_ HANDLE PipeHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetNamedPipeClientComputerName(
    _In_ HANDLE PipeHandle,
    _In_ ULONG ClientComputerNameLength,
    _Out_ PVOID ClientComputerName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetNamedPipeClientProcessId(
    _In_ HANDLE PipeHandle,
    _Out_ PHANDLE ClientProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetNamedPipeServerProcessId(
    _In_ HANDLE PipeHandle,
    _Out_ PHANDLE ServerProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumDirectoryNamedPipe(
    _In_opt_ PCPH_STRINGREF SearchPattern,
    _In_ PPH_ENUM_DIRECTORY_FILE Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDefaultNpAcl(
    _Out_ PACL* DefaultNpAc
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetContextThread(
    _In_ HANDLE ThreadHandle,
    _Inout_ PCONTEXT ThreadContext
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadName(
    _In_ HANDLE ThreadHandle,
    _Out_ PPH_STRING *ThreadName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadName(
    _In_ HANDLE ThreadHandle,
    _In_ PCWSTR ThreadName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadAffinityMask(
    _In_ HANDLE ThreadHandle,
    _Out_ PKAFFINITY AffinityMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadAffinityMask(
    _In_ HANDLE ThreadHandle,
    _In_ KAFFINITY AffinityMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadBasePriorityClientId(
    _In_ PCLIENT_ID ClientId,
    _In_ KPRIORITY Increment
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadBasePriority(
    _In_ HANDLE ThreadHandle,
    _In_ KPRIORITY Increment
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadIoPriority(
    _In_ HANDLE ThreadHandle,
    _In_ IO_PRIORITY_HINT IoPriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadPagePriority(
    _In_ HANDLE ThreadHandle,
    _In_ ULONG PagePriority
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadPriorityBoost(
    _In_ HANDLE ThreadHandle,
    _In_ BOOLEAN DisablePriorityBoost
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadPowerThrottlingState(
    _In_ HANDLE ThreadHandle,
    _Out_ PPOWER_THROTTLING_THREAD_STATE PowerThrottlingState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadIdealProcessor(
    _In_ HANDLE ThreadHandle,
    _In_ PPROCESSOR_NUMBER ProcessorNumber,
    _Out_opt_ PPROCESSOR_NUMBER PreviousIdealProcessor
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetThreadGroupAffinity(
    _In_ HANDLE ThreadHandle,
    _In_ GROUP_AFFINITY GroupAffinity
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadLastSystemCall(
    _In_ HANDLE ThreadHandle,
    _Out_ PTHREAD_LAST_SYSCALL_INFORMATION LastSystemCall
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateImpersonationToken(
    _In_ HANDLE ThreadHandle,
    _Out_ PHANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhImpersonateToken(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE TokenHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhRevertImpersonationToken(
    _In_ HANDLE ThreadHandle
    );

typedef struct _PH_PROCESS_DEBUG_HEAP_ENTRY
{
    ULONG Flags;
    ULONG Signature;
    UCHAR HeapFrontEndType;
    ULONG NumberOfEntries;
    PVOID BaseAddress;
    SIZE_T BytesAllocated;
    SIZE_T BytesCommitted;
} PH_PROCESS_DEBUG_HEAP_ENTRY, *PPH_PROCESS_DEBUG_HEAP_ENTRY;

typedef struct _PH_PROCESS_DEBUG_HEAP_ENTRY32
{
    ULONG Flags;
    ULONG Signature;
    UCHAR HeapFrontEndType;
    ULONG NumberOfEntries;
    ULONG BaseAddress;
    ULONG BytesAllocated;
    ULONG BytesCommitted;
} PH_PROCESS_DEBUG_HEAP_ENTRY32, *PPH_PROCESS_DEBUG_HEAP_ENTRY32;

typedef struct _PH_PROCESS_DEBUG_HEAP_INFORMATION
{
    ULONG NumberOfHeaps;
    PVOID DefaultHeap;
    PH_PROCESS_DEBUG_HEAP_ENTRY Heaps[1];
} PH_PROCESS_DEBUG_HEAP_INFORMATION, *PPH_PROCESS_DEBUG_HEAP_INFORMATION;

typedef struct _PH_PROCESS_DEBUG_HEAP_INFORMATION32
{
    ULONG NumberOfHeaps;
    ULONG DefaultHeap;
    PH_PROCESS_DEBUG_HEAP_ENTRY32 Heaps[1];
} PH_PROCESS_DEBUG_HEAP_INFORMATION32, *PPH_PROCESS_DEBUG_HEAP_INFORMATION32;

PHLIBAPI
NTSTATUS
NTAPI
PhQueryProcessHeapInformation(
    _In_ HANDLE ProcessId,
    _Out_ PPH_PROCESS_DEBUG_HEAP_INFORMATION* HeapInformation
    );

typedef _Function_class_(PH_ENUM_PROCESS_LOCKS)
NTSTATUS NTAPI PH_ENUM_PROCESS_LOCKS(
    _In_ ULONG NumberOfLocks,
    _In_ PRTL_PROCESS_LOCK_INFORMATION Locks,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_LOCKS* PPH_ENUM_PROCESS_LOCKS;

PHLIBAPI
NTSTATUS
NTAPI
PhQueryProcessLockInformation(
    _In_ HANDLE ProcessId,
    _In_ PPH_ENUM_PROCESS_LOCKS Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhQueryVolumeInformationFile(
    _In_opt_ HANDLE ProcessHandle,
    _In_ HANDLE FileHandle,
    _In_ FS_INFORMATION_CLASS FsInformationClass,
    _Out_writes_bytes_(FsInformationLength) PVOID FsInformation,
    _In_ ULONG FsInformationLength,
    _Out_ PIO_STATUS_BLOCK IoStatusBlock
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMachineTypeAttributes(
    _In_ USHORT Machine,
    _Out_ MACHINE_ATTRIBUTES* Attributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessArchitecture(
    _In_ HANDLE ProcessHandle,
    _Out_ PUSHORT ProcessArchitecture
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessImageBaseAddress(
    _In_ HANDLE ProcessHandle,
    _Out_ PVOID* ImageBaseAddress
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessCodePage(
    _In_ HANDLE ProcessHandle,
    _Out_ PUSHORT ProcessCodePage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessConsoleCodePage(
    _In_ HANDLE ProcessHandle,
    _In_ BOOLEAN ConsoleOutputCP,
    _Out_ PUSHORT ConsoleCodePage
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessSecurityDomain(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONGLONG SecurityDomain
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessServerSilo(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG ServerSilo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessSequenceNumber(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONGLONG SequenceNumber
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessStartKey(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONGLONG ProcessStartKey
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessSystemDllInitBlock(
    _In_ HANDLE ProcessHandle,
    _Out_ PPS_SYSTEM_DLL_INIT_BLOCK SystemDllInitBlock
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessTelemetryIdInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_TELEMETRY_ID_INFORMATION* TelemetryInformation,
    _Out_opt_ PULONG TelemetryInformationLength
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessTlsBitMapCounters(
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG TlsBitMapCount,
    _Out_ PULONG TlsExpansionBitMapCount
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadLastStatusValue(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PNTSTATUS LastStatusValue
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessMTAUsage(
    _In_ HANDLE ProcessHandle,
    _Out_opt_ PULONG MTAInits,
    _Out_opt_ PULONG MTAIncInits
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadApartmentFlags(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG ApartmentState,
    _Out_opt_ PULONG ComInits
    );

typedef enum _PH_APARTMENT_TYPE
{
    PH_APARTMENT_TYPE_INVALID = 0,
    PH_APARTMENT_TYPE_MAIN_STA,
    PH_APARTMENT_TYPE_STA,
    PH_APARTMENT_TYPE_APPLICATION_STA,
    PH_APARTMENT_TYPE_MTA,
    PH_APARTMENT_TYPE_IMPLICIT_MTA
} PH_APARTMENT_TYPE;

typedef struct _PH_APARTMENT_INFO
{
    PH_APARTMENT_TYPE Type;
    BOOLEAN InNeutral;
    ULONG ComInits;
    ULONG Flags;
} PH_APARTMENT_INFO, *PPH_APARTMENT_INFO;

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadApartment(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_APARTMENT_INFO ApartmentInfo
    );

typedef struct _PH_COM_CALLSTATE
{
    ULONG ClientPID;
    ULONG ServerPID;
    ULONG ServerTID;
    GUID ServerGuid;
} PH_COM_CALLSTATE, *PPH_COM_CALLSTATE;

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadApartmentCallState(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_COM_CALLSTATE ApartmentCallState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadRpcState(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN HasRpcState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadCriticalSectionOwnerThread(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessId,
    _Out_ PULONG ThreadId
    );

typedef enum _PH_THREAD_SOCKET_STATE
{
    PH_THREAD_SOCKET_STATE_NONE,
    PH_THREAD_SOCKET_STATE_SHARED,
    PH_THREAD_SOCKET_STATE_DISCONNECTED,
    PH_THREAD_SOCKET_STATE_NOT_TCPIP
} PH_THREAD_SOCKET_STATE, *PPH_THREAD_SOCKET_STATE;

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadSocketState(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_THREAD_SOCKET_STATE ThreadSocketState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadStackLimits(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG_PTR LowPart,
    _Out_ PULONG_PTR HighPart
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadStackSize(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PULONG_PTR StackUsage,
    _Out_ PULONG_PTR StackLimit
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetThreadIsFiber(
    _In_ HANDLE ThreadHandle,
    _In_ HANDLE ProcessHandle,
    _Out_ PBOOLEAN ThreadIsFiber
    );

PHLIBAPI
BOOLEAN
NTAPI
PhSwitchToThread(
    VOID
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsFirmwareSupported(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetFirmwareEnvironmentVariable(
    _In_ PCPH_STRINGREF VariableName,
    _In_ PCPH_STRINGREF VendorGuid,
    _Out_writes_bytes_opt_(*ValueLength) PVOID* ValueBuffer,
    _Out_opt_ PULONG ValueLength,
    _Out_opt_ PULONG ValueAttributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetFirmwareEnvironmentVariable(
    _In_ PCPH_STRINGREF VariableName,
    _In_ PCPH_STRINGREF VendorGuid,
    _In_reads_bytes_opt_(ValueLength) PVOID ValueBuffer,
    _In_ ULONG ValueLength,
    _In_ ULONG Attributes
    );

#define PH_FIRST_FIRMWARE_VALUE(Variables) ((PVARIABLE_NAME_AND_VALUE)(Variables))
#define PH_NEXT_FIRMWARE_VALUE(Variables) ( \
    ((PVARIABLE_NAME_AND_VALUE)(Variables))->NextEntryOffset ? \
    (PVARIABLE_NAME_AND_VALUE)(PTR_ADD_OFFSET((Variables), \
    ((PVARIABLE_NAME_AND_VALUE)(Variables))->NextEntryOffset)) : \
    NULL \
    )

PHLIBAPI
NTSTATUS
NTAPI
PhEnumFirmwareEnvironmentValues(
    _In_ SYSTEM_ENVIRONMENT_INFORMATION_CLASS InformationClass,
    _Out_ PVOID* Variables
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetSystemEnvironmentBootToFirmware(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateExecutionRequiredRequest(
    _In_ HANDLE ProcessHandle,
    _Out_ PHANDLE PowerRequestHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDestroyExecutionRequiredRequest(
    _In_opt_ _Post_ptr_invalid_ HANDLE PowerRequestHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFreezeProcess(
    _Out_ PHANDLE ProcessStateChangeHandle,
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFreezeProcessById(
    _Out_ PHANDLE ProcessStateChangeHandle,
    _In_ HANDLE ProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhThawProcess(
    _In_ HANDLE ProcessStateChangeHandle,
    _In_ HANDLE ProcessHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhThawProcessById(
    _In_ HANDLE ProcessStateChangeHandle,
    _In_ HANDLE ProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFreezeThread(
    _Out_ PHANDLE ThreadStateChangeHandle,
    _In_ HANDLE ThreadHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFreezeThreadById(
    _Out_ PHANDLE ThreadStateChangeHandle,
    _In_ HANDLE ThreadId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhThawThread(
    _In_ HANDLE ThreadStateChangeHandle,
    _In_ HANDLE ThreadHandle
    );

PHLIBAPI
NTSTATUS
NTAPI
PhThawThreadById(
    _In_ HANDLE ThreadStateChangeHandle,
    _In_ HANDLE ThreadId
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsProcessExecutionRequired(
    _In_ HANDLE ProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhProcessExecutionRequiredEnable(
    _In_ HANDLE ProcessId
    );

PHLIBAPI
NTSTATUS
NTAPI
PhProcessExecutionRequiredDisable(
    _In_ HANDLE ProcessId
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsKnownDllFileName(
    _In_ PPH_STRING FileName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemProcessorPerformanceDistribution(
    _Out_ PSYSTEM_PROCESSOR_PERFORMANCE_DISTRIBUTION* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemProcessorPerformanceDistributionEx(
    _In_ USHORT ProcessorGroup,
    _Out_ PSYSTEM_PROCESSOR_PERFORMANCE_DISTRIBUTION* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemProcessorPerformanceInformationEx(
    _Out_ PSYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemProcessorIdleInformation(
    _Out_ PSYSTEM_PROCESSOR_IDLE_INFORMATION* Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemProcessorCycleStatsInformation(
    _Out_ PSYSTEM_PROCESSOR_CYCLE_STATS_INFORMATION* Buffer
    );

/**
 * The performance state distribution delta for a single processor over one sampling interval.
 */
typedef struct _PH_PROCESSOR_PERFORMANCE_DELTA
{
    // The number of performance states reported by the processor.
    ULONG StateCount;
    // The sum of the hit count deltas across every performance state. This is the unhalted reference
    // time of the processor, in SYSTEM_PROCESSOR_HITCOUNT_UNIT_NUMERATOR /
    // SYSTEM_PROCESSOR_HITCOUNT_UNIT_DENOMINATOR of a 100-nanosecond interval.
    ULONGLONG TotalHitCount;
    // The hit count delta of the PercentFrequency == 0 state.
    ULONGLONG UnhaltedHitCount;
    // FALSE when the distribution has no PercentFrequency == 0 state. Such a table is a legacy
    // performance state table reporting occurrence counts rather than time accumulators, so
    // TotalHitCount is not a duration and processor utility cannot be derived from it.
    BOOLEAN UnhaltedHitCountValid;
    // The average performance of the processor while executing instructions, as a percentage of its
    // nominal performance. May exceed 100.
    FLOAT PercentPerformance;
} PH_PROCESSOR_PERFORMANCE_DELTA, *PPH_PROCESSOR_PERFORMANCE_DELTA;

/**
 * A raw per-processor sample used to compute the "Processor Information" statistics.
 */
typedef struct _PH_PROCESSOR_STATISTICS_SAMPLE
{
    // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX.IdleTime
    ULONG64 IdleTime;
    // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX.KernelTime, which includes IdleTime.
    ULONG64 KernelTime;
    // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX.UserTime
    ULONG64 UserTime;
    // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX.InterruptTime
    ULONG64 InterruptTime;
    // SYSTEM_PROCESSOR_PERFORMANCE_INFORMATION_EX.AvailableTime, the low priority thread time.
    ULONG64 AvailableTime;
    // The sum of the C1, C2 and C3 transition counts from SYSTEM_PROCESSOR_IDLE_INFORMATION.
    ULONG64 IdleBreakEvents;
} PH_PROCESSOR_STATISTICS_SAMPLE, *PPH_PROCESSOR_STATISTICS_SAMPLE;

/**
 * The computed "Processor Information" statistics for a single processor.
 */
typedef struct _PH_PROCESSOR_STATISTICS
{
    FLOAT ProcessorTime;
    FLOAT PrivilegedTime;
    FLOAT UserTime;
    FLOAT InterruptTime;
    FLOAT PriorityTime;
    // May exceed 100 on processors capable of running above their nominal frequency.
    FLOAT ProcessorPerformance;
    FLOAT ProcessorUtility;
    // An approximation, see PhCalculateProcessorStatistics().
    FLOAT PrivilegedUtility;
    // In MHz.
    FLOAT ActualFrequency;
    FLOAT IdleBreakEventsPerSecond;
    // FALSE when utility fell back to the clock tick busy fraction, which underestimates it.
    BOOLEAN UtilityFromDistribution;
} PH_PROCESSOR_STATISTICS, *PPH_PROCESSOR_STATISTICS;

_Success_(return)
PHLIBAPI
BOOLEAN
NTAPI
PhCalculateProcessorPerformanceDistributionDelta(
    _In_ PSYSTEM_PROCESSOR_PERFORMANCE_DISTRIBUTION Current,
    _In_ PSYSTEM_PROCESSOR_PERFORMANCE_DISTRIBUTION Previous,
    _In_ ULONG ProcessorIndex,
    _Out_ PPH_PROCESSOR_PERFORMANCE_DELTA Delta
    );

_Success_(return)
PHLIBAPI
BOOLEAN
NTAPI
PhCalculateProcessorStatistics(
    _In_ PPH_PROCESSOR_STATISTICS_SAMPLE Current,
    _In_ PPH_PROCESSOR_STATISTICS_SAMPLE Previous,
    _In_ ULONG64 ElapsedTime,
    _In_opt_ PPH_PROCESSOR_PERFORMANCE_DELTA PerformanceDelta,
    _In_ ULONG NominalFrequency,
    _Out_ PPH_PROCESSOR_STATISTICS Statistics
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemLogicalProcessorInformation(
    _In_ LOGICAL_PROCESSOR_RELATIONSHIP RelationshipType,
    _Out_ PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX* Buffer,
    _Out_ PULONG BufferLength
    );

typedef struct _PH_LOGICAL_PROCESSOR_INFORMATION
{
    ULONG ProcessorCoreCount;
    ULONG ProcessorNumaCount;
    ULONG ProcessorLogicalCount;
    ULONG ProcessorPackageCount;
} PH_LOGICAL_PROCESSOR_INFORMATION, *PPH_LOGICAL_PROCESSOR_INFORMATION;

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemLogicalProcessorRelationInformation(
    _Out_ PPH_LOGICAL_PROCESSOR_INFORMATION LogicalProcessorInformation
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsProcessorFeaturePresent(
    _In_ ULONG ProcessorFeature
    );

PHLIBAPI
VOID
NTAPI
PhGetCurrentProcessorNumber(
    _Out_ PPROCESSOR_NUMBER ProcessorNumber
    );

PHLIBAPI
USHORT
NTAPI
PhGetActiveProcessorCount(
    _In_ USHORT ProcessorGroup
    );

typedef struct _PH_PROCESSOR_NUMBER
{
    USHORT Group;
    USHORT Number;
} PH_PROCESSOR_NUMBER, *PPH_PROCESSOR_NUMBER;

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessorNumberFromIndex(
    _In_ ULONG ProcessorIndex,
    _Out_ PPH_PROCESSOR_NUMBER ProcessorNumber
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessorGroupActiveAffinityMask(
    _In_ USHORT ProcessorGroup,
    _Out_ PKAFFINITY ActiveProcessorMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessorSystemAffinityMask(
    _Out_ PKAFFINITY ActiveProcessorsAffinityMask
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetNumaHighestNodeNumber(
    _Out_ PUSHORT NodeNumber
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGetNumaProcessorNode(
    _In_ PPH_PROCESSOR_NUMBER ProcessorNumber,
    _Out_ PUSHORT NodeNumber
    );

PHLIBAPI
NTSTATUS
NTAPI
PhPrefetchVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_ SIZE_T NumberOfEntries,
    _In_ PMEMORY_RANGE_ENTRY VirtualAddresses
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetVirtualMemoryPagePriority(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG PagePriority,
    _In_ PVOID VirtualAddress,
    _In_ SIZE_T NumberOfBytes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGuardGrantSuppressedCallAccess(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID VirtualAddress
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGetTargetRvaFlag(
    _In_ PVOID Address,
    _Out_ PUCHAR Flag
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGuardIsSuppressedAddress(
    _In_ PVOID Address
    );

PHLIBAPI
BOOLEAN
NTAPI
PhGuardIsValidStackPointer(
    _In_ ULONG64 StackPointer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessorNominalFrequency(
    _In_ PPH_PROCESSOR_NUMBER ProcessorNumber,
    _Out_ PULONG NominalFrequency
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemHypervisorSharedPageInformation(
    _Out_ PSYSTEM_HYPERVISOR_USER_SHARED_DATA* HypervisorSharedUserVa
    );

typedef struct _PH_SYSTEM_STORE_COMPRESSION_INFORMATION
{
    ULONG CompressionPid;
    ULONG WorkingSetSize;
    SIZE_T TotalDataCompressed;
    SIZE_T TotalCompressedSize;
    SIZE_T TotalUniqueDataCompressed;
} PH_SYSTEM_STORE_COMPRESSION_INFORMATION, *PPH_SYSTEM_STORE_COMPRESSION_INFORMATION;

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemCompressionStoreInformation(
    _Out_ PPH_SYSTEM_STORE_COMPRESSION_INFORMATION SystemCompressionStoreInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetSystemFileCacheSize(
    _Out_ PSYSTEM_FILECACHE_INFORMATION CacheInfo
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetSystemFileCacheSize(
    _In_ SIZE_T MinimumFileCacheSize,
    _In_ SIZE_T MaximumFileCacheSize,
    _In_ ULONG Flags
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateMutant(
    _Out_ PHANDLE MutantHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName,
    _In_ BOOLEAN InitialOwner
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenMutant(
    _Out_ PHANDLE MutantHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName
    );

PHLIBAPI
NTSTATUS
NTAPI
PhOpenMutantEx(
    _Out_ PHANDLE MutantHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName,
    _In_ ULONG Attributes
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMutantBasicInformation(
    _In_ HANDLE MutantHandle,
    _Out_ PMUTANT_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetMutantOwnerInformation(
    _In_ HANDLE MutantHandle,
    _Out_ PMUTANT_OWNER_INFORMATION OwnerInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateEvent(
    _Out_ PHANDLE EventHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ EVENT_TYPE EventType,
    _In_ BOOLEAN InitialState
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetEventBasicInformation(
    _In_ HANDLE EventHandle,
    _Out_ PEVENT_BASIC_INFORMATION BasicInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhDeviceIoControlFile(
    _In_ HANDLE DeviceHandle,
    _In_ ULONG IoControlCode,
    _In_reads_bytes_opt_(InputBufferLength) PVOID InputBuffer,
    _In_ ULONG InputBufferLength,
    _Out_writes_bytes_to_opt_(OutputBufferLength, *ReturnLength) PVOID OutputBuffer,
    _In_ ULONG OutputBufferLength,
    _Out_opt_ PULONG ReturnLength
    );

typedef _Function_class_(PH_ENUM_MEMORY_CALLBACK)
NTSTATUS NTAPI PH_ENUM_MEMORY_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PMEMORY_BASIC_INFORMATION BasicInformation,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_MEMORY_CALLBACK *PPH_ENUM_MEMORY_CALLBACK;

typedef _Function_class_(PH_ENUM_MEMORY_BULK_CALLBACK)
NTSTATUS NTAPI PH_ENUM_MEMORY_BULK_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PMEMORY_BASIC_INFORMATION BasicInfo,
    _In_ SIZE_T Count,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_MEMORY_BULK_CALLBACK *PPH_ENUM_MEMORY_BULK_CALLBACK;

typedef _Function_class_(PH_ENUM_MEMORY_PAGE_CALLBACK)
NTSTATUS NTAPI PH_ENUM_MEMORY_PAGE_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG_PTR NumberOfEntries,
    _In_ PMEMORY_WORKING_SET_BLOCK Blocks,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_MEMORY_PAGE_CALLBACK *PPH_ENUM_MEMORY_PAGE_CALLBACK;

typedef _Function_class_(PH_ENUM_MEMORY_ATTRIBUTE_CALLBACK)
NTSTATUS NTAPI PH_ENUM_MEMORY_ATTRIBUTE_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T SizeOfImage,
    _In_ ULONG_PTR NumberOfEntries,
    _In_ PMEMORY_WORKING_SET_EX_INFORMATION Blocks,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_MEMORY_ATTRIBUTE_CALLBACK *PPH_ENUM_MEMORY_ATTRIBUTE_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_MEMORY_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumVirtualMemoryBulk(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ BOOLEAN BulkQuery,
    _In_ PPH_ENUM_MEMORY_BULK_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumVirtualMemoryPages(
    _In_ HANDLE ProcessHandle,
    _In_ PPH_ENUM_MEMORY_PAGE_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhEnumVirtualMemoryAttributes(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T Size,
    _In_ PPH_ENUM_MEMORY_ATTRIBUTE_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetKernelDebuggerInformation(
    _Out_opt_ PBOOLEAN KernelDebuggerEnabled,
    _Out_opt_ PBOOLEAN KernelDebuggerPresent
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsDebuggerPresent(
    VOID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetDeviceType(
    _In_opt_ HANDLE ProcessHandle,
    _In_ HANDLE FileHandle,
    _Out_ DEVICE_TYPE* DeviceType
    );

PHLIBAPI
BOOLEAN
NTAPI
PhIsAppExecutionAliasTarget(
    _In_ PPH_STRING FileName
    );

typedef _Function_class_(PH_ENUM_PROCESS_ENCLAVES_CALLBACK)
BOOLEAN NTAPI PH_ENUM_PROCESS_ENCLAVES_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID EnclaveAddress,
    _In_ PLDR_SOFTWARE_ENCLAVE Enclave,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_ENCLAVES_CALLBACK* PPH_ENUM_PROCESS_ENCLAVES_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessEnclaves(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID LdrEnclaveList,
    _In_ PPH_ENUM_PROCESS_ENCLAVES_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

typedef _Function_class_(PH_ENUM_PROCESS_ENCLAVE_MODULES_CALLBACK)
BOOLEAN NTAPI PH_ENUM_PROCESS_ENCLAVE_MODULES_CALLBACK(
    _In_ HANDLE ProcessHandle,
    _In_ PLDR_SOFTWARE_ENCLAVE Enclave,
    _In_ PVOID EntryAddress,
    _In_ PLDR_DATA_TABLE_ENTRY Entry,
    _In_opt_ PVOID Context
    );
typedef PH_ENUM_PROCESS_ENCLAVE_MODULES_CALLBACK* PPH_ENUM_PROCESS_ENCLAVE_MODULES_CALLBACK;

PHLIBAPI
NTSTATUS
NTAPI
PhEnumProcessEnclaveModules(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID EnclaveAddress,
    _In_ PLDR_SOFTWARE_ENCLAVE Enclave,
    _In_ PPH_ENUM_PROCESS_ENCLAVE_MODULES_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

PHLIBAPI
NTSTATUS
NTAPI
PhGetProcessLdrTableEntryNames(
    _In_ HANDLE ProcessHandle,
    _In_ PLDR_DATA_TABLE_ENTRY Entry,
    _Out_ PPH_STRING* Name,
    _Out_ PPH_STRING* FileName
    );

#ifdef _M_ARM64
PHLIBAPI
VOID
NTAPI
PhEcContextToNativeContext(
    _Out_ PCONTEXT Context,
    _In_ PARM64EC_NT_CONTEXT EcContext
    );

PHLIBAPI
VOID
NTAPI
PhNativeContextToEcContext(
    _When_(InitializeEc, _Out_) _When_(!InitializeEc, _Inout_) PARM64EC_NT_CONTEXT EcContext,
    _In_ PCONTEXT Context,
    _In_ BOOLEAN InitializeEc
    );

PHLIBAPI
NTSTATUS
NTAPI
PhIsEcCode(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID CodePointer,
    _Out_ PBOOLEAN IsEcCode
    );
#endif

typedef enum _PH_MOTW_ZONE_ID
{
    PhMotwZoneIdLocalComputer,
    PhMotwZoneIdLocalIntranet,
    PhMotwZoneIdTrustedSites,
    PhMotwZoneIdInternet,
    PhMotwZoneIdRestrictedSites,
    PhMotwZoneIdUnknown,
} PH_MOTW_ZONE_ID, *PPH_MOTW_ZONE_ID;

PHLIBAPI
NTSTATUS
PhGetFileMotw(
    _In_ PCPH_STRINGREF FileName,
    _Out_opt_ PPH_MOTW_ZONE_ID ZoneId,
    _Out_opt_ PPH_STRING* ReferrerUrl,
    _Out_opt_ PPH_STRING* HostUrl
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCreateHighResolutionTimer(
    _Out_ PHANDLE TimerHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ TIMER_TYPE TimerType
    );

PHLIBAPI
NTSTATUS
NTAPI
PhSetHighResolutionTimer(
    _In_ HANDLE TimerHandle,
    _In_ PLARGE_INTEGER DueTime,
    _In_opt_ PLARGE_INTEGER Period
    );

#define PH_WINDOW_TIMER_DEFAULT 0xF

PHLIBAPI
ULONG_PTR
NTAPI
PhSetTimer(
    _In_ HWND WindowHandle,
    _In_ ULONG_PTR TimerID,
    _In_ ULONG Elapse,
    _In_opt_ TIMERPROC TimerProcedure
    );

PHLIBAPI
BOOL
NTAPI
PhKillTimer(
    _In_ HWND WindowHandle,
    _In_ ULONG_PTR TimerID
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFlushProcessHeapsRemote(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PLARGE_INTEGER Timeout
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFilterLoadUnload(
    _In_ PCPH_STRINGREF ServiceName,
    _In_ BOOLEAN LoadDriver
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFilterSendMessage(
    _In_ HANDLE Port,
    _In_reads_bytes_(InBufferSize) PVOID InBuffer,
    _In_ ULONG InBufferSize,
    _Out_writes_bytes_to_opt_(OutputBufferSize, *BytesReturned) PVOID OutputBuffer,
    _In_ ULONG OutputBufferSize,
    _Out_ PULONG BytesReturned
    );

typedef struct _FILTER_MESSAGE_HEADER
{
    //
    //  OUT
    //
    //  Total buffer length in bytes, including the FILTER_REPLY_HEADER, of
    //  the expected reply.  If no reply is expected, 0 is returned.
    //

    ULONG ReplyLength;

    //
    //  OUT
    //
    //  Unique Id for this message.  This will be set when the kernel message
    //  satisfies this FilterGetMessage or FilterInstanceGetMessage request.
    //  If replying to this message, this is the MessageId that should be used.
    //

    ULONGLONG MessageId;

    //
    //  General filter-specific buffer data follows...
    //

} FILTER_MESSAGE_HEADER, *PFILTER_MESSAGE_HEADER;

typedef struct _FILTER_REPLY_HEADER
{
    //
    //  IN.
    //
    //  Status of this reply. This status will be returned back to the filter
    //  driver who is waiting for a reply.
    //

    NTSTATUS Status;

    //
    //  IN
    //
    //  Unique Id for this message.  This id was returned in the
    //  FILTER_MESSAGE_HEADER from the kernel message to which we are replying.
    //

    ULONGLONG MessageId;

    //
    //  General filter-specific buffer data follows...
    //

} FILTER_REPLY_HEADER, *PFILTER_REPLY_HEADER;

PHLIBAPI
NTSTATUS
NTAPI
PhFilterGetMessage(
    _In_ HANDLE Port,
    _Out_writes_bytes_(MessageBufferSize) PFILTER_MESSAGE_HEADER MessageBuffer,
    _In_ ULONG MessageBufferSize,
    _Inout_ LPOVERLAPPED Overlapped
    );

PHLIBAPI
NTSTATUS
NTAPI
PhFilterReplyMessage(
    _In_ HANDLE Port,
    _In_reads_bytes_(ReplyBufferSize) PFILTER_REPLY_HEADER ReplyBuffer,
    _In_ ULONG ReplyBufferSize
    );

// Filter connect options: Windows 8 and above
#define FLT_PORT_FLAG_SYNC_HANDLE 0x00000001

PHLIBAPI
NTSTATUS
NTAPI
PhFilterConnectCommunicationPort(
    _In_ PCPH_STRINGREF PortName,
    _In_ ULONG Options,
    _In_reads_bytes_opt_(SizeOfContext) PVOID ConnectionContext,
    _In_ USHORT SizeOfContext,
    _In_opt_ PSECURITY_ATTRIBUTES SecurityAttributes,
    _Outptr_ PHANDLE Port
    );

//
// iocpwait
//

PHLIBAPI
NTSTATUS
NTAPI
PhCreateWaitCompletionPacket(
    _Out_ PHANDLE WaitCompletionPacketHandle,
    _In_ ACCESS_MASK DesiredAccess
    );

PHLIBAPI
NTSTATUS
NTAPI
PhAssociateWaitCompletionPacket(
    _In_ HANDLE WaitCompletionPacketHandle,
    _In_ HANDLE IoCompletionHandle,
    _In_ HANDLE TargetObjectHandle,
    _In_opt_ PVOID KeyContext,
    _In_opt_ PVOID ApcContext,
    _In_ NTSTATUS IoStatus,
    _In_ ULONG_PTR IoStatusInformation,
    _Out_opt_ PBOOLEAN AlreadySignaled
    );

PHLIBAPI
NTSTATUS
NTAPI
PhCancelWaitCompletionPacket(
    _In_ HANDLE WaitCompletionPacketHandle,
    _In_ BOOLEAN RemoveSignaledPacket
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWaitForManyObjects(
    _In_ ULONG ObjectCount,
    _In_reads_(ObjectCount) PHANDLE Handles,
    _In_ BOOLEAN WaitForAll,
    _In_ BOOLEAN Alertable,
    _In_opt_ PLARGE_INTEGER Timeout,
    _Out_opt_ PULONG SignaledIndex
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWaitForIoCompletionAndTermination(
    _In_ HANDLE IoCompletionHandle,
    _In_ HANDLE TerminationHandle,
    _In_ BOOLEAN Alertable,
    _In_opt_ PLARGE_INTEGER Timeout,
    _Out_opt_ PVOID* KeyContext,
    _Out_opt_ PVOID* ApcContext,
    _Out_opt_ PIO_STATUS_BLOCK IoStatusBlock,
    _Out_opt_ PBOOLEAN Terminated
    );

//
// winsta
//

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationShadow(
    _In_ PCWSTR TargetServerName,
    _In_ ULONG TargetSessionId,
    _In_ UCHAR HotKeyVk,
    _In_ USHORT HotkeyModifiers
    );

typedef struct _WINSTATIONINFORMATION WINSTATIONINFORMATION;
typedef WINSTATIONINFORMATION *PWINSTATIONINFORMATION;

PHLIBAPI
NTSTATUS
NTAPI
PhGetWindowStationSessionInformation(
    _In_ ULONG SessionId,
    _Out_ PWINSTATIONINFORMATION SessionInformation
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationSendMessage(
    _In_ ULONG SessionId,
    _In_ PCWSTR Title,
    _In_ ULONG TitleLength,
    _In_ PCWSTR Message,
    _In_ ULONG MessageLength,
    _In_ ULONG Style,
    _In_ ULONG Timeout,
    _Out_ PULONG Response,
    _In_ BOOLEAN DoNotWait
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationConnect(
    _In_ ULONG SessionId,
    _In_ ULONG TargetSessionId,
    _In_opt_ PCWSTR Password,
    _In_ BOOLEAN Wait
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationDisconnect(
    _In_ ULONG SessionId,
    _In_ BOOLEAN Wait
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationReset(
    _In_ ULONG SessionId,
    _In_ BOOLEAN Wait
    );

PHLIBAPI
VOID
NTAPI
PhWinStationFreeMemory(
    _In_ PVOID Buffer
    );

PHLIBAPI
NTSTATUS
NTAPI
PhWinStationQueryUserToken(
    _In_ ULONG SessionId,
    _Out_ PHANDLE UserToken
    );

EXTERN_C_END

#endif
