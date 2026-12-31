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

#include <ph.h>
#include <apiimport.h>

 /**
  * Create a new job object in the object namespace.
  *
  * \param JobObject Receives the handle to the created job object on success.
  * \param DesiredAccess Desired access mask for the returned handle (e.g., JOB_OBJECT_ALL_ACCESS).
  * \param RootDirectory Optional handle to an object directory; if non-NULL the object is created relative to this directory.
  * \param ObjectName Pointer to a constant string reference that names the object. If NULL or empty, an unnamed job is created.
  * \return NTSTATUS Successful or errant status.
  */
NTSTATUS PhCreateJobObject(
    _Out_ PHANDLE JobObject,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_opt_ PCPH_STRINGREF ObjectName
    )
{
    NTSTATUS status;
    UNICODE_STRING objectName;
    OBJECT_ATTRIBUTES objectAttributes;

    if (ObjectName)
    {
        if (!PhStringRefToUnicodeString(ObjectName, &objectName))
            return STATUS_NAME_TOO_LONG;
    }
    else
    {
        RtlInitEmptyUnicodeString(&objectName, NULL, 0);
    }

    InitializeObjectAttributes(
        &objectAttributes,
        &objectName,
        OBJ_CASE_INSENSITIVE,
        RootDirectory,
        NULL
        );

    status = NtCreateJobObject(
        JobObject,
        DesiredAccess,
        &objectAttributes
        );

    return status;
}

/*
 * Opens a job object.
 *
 * \param JobHandle A variable which receives a handle to the job object.
 * \param DesiredAccess The desired access to the job object.
 * \param RootDirectory A handle to the object directory of the job.
 * \param ObjectName The name of the job object.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhOpenJobObject(
    _Out_ PHANDLE JobHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ HANDLE RootDirectory,
    _In_ PCPH_STRINGREF ObjectName
    )
{
    NTSTATUS status;
    UNICODE_STRING objectName;
    OBJECT_ATTRIBUTES objectAttributes;

    if (!PhStringRefToUnicodeString(ObjectName, &objectName))
        return STATUS_NAME_TOO_LONG;

    InitializeObjectAttributes(
        &objectAttributes,
        &objectName,
        OBJ_CASE_INSENSITIVE,
        RootDirectory,
        NULL
        );

    status = NtOpenJobObject(
        JobHandle,
        DesiredAccess,
        &objectAttributes
        );

    return status;
}

/**
 * Retrieves the list of process IDs associated with a specified job object.
 *
 * \param JobHandle A handle to the job object whose process ID list is to be retrieved.
 * \param ProcessIdList A pointer to a JOBOBJECT_BASIC_PROCESS_ID_LIST structure containing the list of process IDs.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetJobProcessIdList(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_PROCESS_ID_LIST *ProcessIdList
    )
{
    NTSTATUS status;
    PVOID buffer;
    ULONG bufferSize = 0x100;

    do
    {
        buffer = PhAllocate(bufferSize);

        status = NtQueryInformationJobObject(
            JobHandle,
            JobObjectBasicProcessIdList,
            buffer,
            bufferSize,
            &bufferSize
            );

        if (NT_SUCCESS(status))
        {
            *ProcessIdList = (PJOBOBJECT_BASIC_PROCESS_ID_LIST)buffer;
        }
        else
        {
            PhFree(buffer);
        }

    } while (status == STATUS_BUFFER_OVERFLOW);

    return status;
}

/**
 * Query basic and I/O accounting information for a job object.
 *
 * \param JobHandle Handle to the job object to query.
 * \param BasicAndIoAccounting Pointer to a JOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION structure that receives the data.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetJobBasicAndIoAccounting(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION BasicAndIoAccounting
    )
{
    return NtQueryInformationJobObject(
        JobHandle,
        JobObjectBasicAndIoAccountingInformation,
        BasicAndIoAccounting,
        sizeof(JOBOBJECT_BASIC_AND_IO_ACCOUNTING_INFORMATION),
        NULL
        );
}

/**
 * Query the basic limit information for a job object.
 *
 * \param JobHandle Handle to the job object to query.
 * \param BasicLimits Pointer to a JOBOBJECT_BASIC_LIMIT_INFORMATION structure that receives the data.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetJobBasicLimits(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimits
    )
{
    return NtQueryInformationJobObject(
        JobHandle,
        JobObjectBasicLimitInformation,
        BasicLimits,
        sizeof(JOBOBJECT_BASIC_LIMIT_INFORMATION),
        NULL
        );
}

/**
 * Query extended limit information for a job object.
 *
 * \param JobHandle Handle to the job object to query.
 * \param ExtendedLimits Pointer to a JOBOBJECT_EXTENDED_LIMIT_INFORMATION structure that receives the data.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetJobExtendedLimits(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_EXTENDED_LIMIT_INFORMATION ExtendedLimits
    )
{
    return NtQueryInformationJobObject(
        JobHandle,
        JobObjectExtendedLimitInformation,
        ExtendedLimits,
        sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION),
        NULL
        );
}

/**
 * Query UI restrictions imposed by a job object.
 *
 * \param JobHandle Handle to the job object to query.
 * \param BasicUiRestrictions Pointer to a JOBOBJECT_BASIC_UI_RESTRICTIONS structure that receives the data.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetJobBasicUiRestrictions(
    _In_ HANDLE JobHandle,
    _Out_ PJOBOBJECT_BASIC_UI_RESTRICTIONS BasicUiRestrictions
    )
{
    return NtQueryInformationJobObject(
        JobHandle,
        JobObjectBasicUIRestrictions,
        BasicUiRestrictions,
        sizeof(JOBOBJECT_BASIC_UI_RESTRICTIONS),
        NULL
        );
}

/**
 * Creates a job object pre-configured for hosting System Informer's own child processes.
 *
 * Sets JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE so all processes in the job terminate when
 * the last handle to the job is closed, JOB_OBJECT_UILIMIT_INJECTION to prevent DLL
 * injection from outside the job, and JOB_OBJECT_POST_AT_END_OF_JOB as the end-of-job
 * time action.
 *
 * \param JobHandle Receives the handle to the created job object on success.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateConfiguredJobObject(
    _Out_ PHANDLE JobHandle
    )
{
    NTSTATUS status;
    HANDLE jobHandle;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION extendedLimits;
    JOBOBJECT_BASIC_UI_RESTRICTIONS uiRestrictions;
    JOBOBJECT_END_OF_JOB_TIME_INFORMATION endOfJobInfo;

    status = PhCreateJobObject(&jobHandle, JOB_OBJECT_ALL_ACCESS, NULL, NULL);

    if (!NT_SUCCESS(status))
        return status;

    memset(&extendedLimits, 0, sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION));
    extendedLimits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

    status = NtSetInformationJobObject(
        jobHandle,
        JobObjectExtendedLimitInformation,
        &extendedLimits,
        sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION)
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    memset(&uiRestrictions, 0, sizeof(JOBOBJECT_BASIC_UI_RESTRICTIONS));
    uiRestrictions.UIRestrictionsClass = JOB_OBJECT_UILIMIT_INJECTION;

    status = NtSetInformationJobObject(
        jobHandle,
        JobObjectBasicUIRestrictions,
        &uiRestrictions,
        sizeof(JOBOBJECT_BASIC_UI_RESTRICTIONS)
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    memset(&endOfJobInfo, 0, sizeof(JOBOBJECT_END_OF_JOB_TIME_INFORMATION));
    endOfJobInfo.EndOfJobTimeAction = JOB_OBJECT_POST_AT_END_OF_JOB;

    status = NtSetInformationJobObject(
        jobHandle,
        JobObjectEndOfJobTimeInformation,
        &endOfJobInfo,
        sizeof(JOBOBJECT_END_OF_JOB_TIME_INFORMATION)
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    *JobHandle = jobHandle;
    return STATUS_SUCCESS;

CleanupExit:
    NtClose(jobHandle);
    return status;
}

/**
 * Freezes or thaws all processes in a job (deep freeze).
 *
 * \details A job freeze uses a freeze count separate from the thread suspend
 * count, so ResumeThread/NtResumeProcess on a member process do not undo it.
 * Threads created in a frozen job start frozen.
 *
 * \param JobHandle Job handle with JOB_OBJECT_SET_ATTRIBUTES access.
 * \param Freeze TRUE to freeze, FALSE to thaw.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhSetJobFreeze(
    _In_ HANDLE JobHandle,
    _In_ BOOLEAN Freeze
    )
{
    JOBOBJECT_FREEZE_INFORMATION freezeInfo;

    memset(&freezeInfo, 0, sizeof(JOBOBJECT_FREEZE_INFORMATION));
    freezeInfo.FreezeOperation = TRUE;
    freezeInfo.Freeze = Freeze;

    return NtSetInformationJobObject(
        JobHandle,
        JobObjectFreezeInformation,
        &freezeInfo,
        sizeof(JOBOBJECT_FREEZE_INFORMATION)
        );
}

/**
 * Sets the limits of a job used to hold a single pending process.
 *
 * \details Breakaway is always allowed (silently) so the job only ever holds
 * the single pending process and later CREATE_BREAKAWAY_FROM_JOB calls by the
 * allowed program keep working.
 *
 * \param JobHandle Job handle with JOB_OBJECT_SET_ATTRIBUTES access.
 * \param KillOnClose TRUE while the process is held (closing the last job
 * handle, including on a crash, terminates it), FALSE before thawing a
 * process that is allowed to run.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhSetJobKillOnClose(
    _In_ HANDLE JobHandle,
    _In_ BOOLEAN KillOnClose
    )
{
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION extendedLimits;

    memset(&extendedLimits, 0, sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION));
    extendedLimits.BasicLimitInformation.LimitFlags =
        JOB_OBJECT_LIMIT_BREAKAWAY_OK |
        JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK;

    if (KillOnClose)
        SetFlag(extendedLimits.BasicLimitInformation.LimitFlags, JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE);

    return NtSetInformationJobObject(
        JobHandle,
        JobObjectExtendedLimitInformation,
        &extendedLimits,
        sizeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION)
        );
}

/**
 * Creates a private job, deep-freezes it and assigns the process to it.
 *
 * \details Intended for a process whose initial thread has not started yet
 * (for example from the process-create informer message). The job is frozen
 * before the assignment so there is no window where the process is in the job
 * but runnable. JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE is set, so if the returned
 * handle is closed without first calling PhSetJobKillOnClose(FALSE), the
 * process is terminated.
 *
 * To allow the process: PhSetJobKillOnClose(FALSE), PhSetJobFreeze(FALSE),
 * then close the handle. To deny it: NtTerminateJobObject, then close the
 * handle. The process remains a member of the job for its lifetime.
 *
 * \param JobHandle Receives the job handle.
 * \param ProcessHandle Handle with PROCESS_SET_QUOTA | PROCESS_TERMINATE access.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateFrozenJobForProcess(
    _Out_ PHANDLE JobHandle,
    _In_ HANDLE ProcessHandle
    )
{
    NTSTATUS status;
    HANDLE jobHandle;

    *JobHandle = NULL;

    status = PhCreateJobObject(
        &jobHandle,
        JOB_OBJECT_ASSIGN_PROCESS | JOB_OBJECT_SET_ATTRIBUTES |
        JOB_OBJECT_TERMINATE | JOB_OBJECT_QUERY,
        NULL,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhSetJobKillOnClose(jobHandle, TRUE);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhSetJobFreeze(jobHandle, TRUE);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = NtAssignProcessToJobObject(jobHandle, ProcessHandle);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    *JobHandle = jobHandle;
    return STATUS_SUCCESS;

CleanupExit:
    NtClose(jobHandle);
    return status;
}
