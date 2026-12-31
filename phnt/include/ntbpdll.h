/*
 * Basic process runtime (bpdll.dll) support functions
 *
 * This file is part of System Informer.
 */

#ifndef _NTBPDLL_H
#define _NTBPDLL_H

// Basic processes use bpdll.dll in place of ntdll.dll and can only call the 29 system services
// in KiBasicServiceTable. Include this header after phnt.h and link with an import library for bpdll.dll.
// Do not call the NtBp* routines from other processes: the service numbers overlap with the ntdll.dll numbers.
//
// The prototypes were recovered from bpdll.dll, ben.dll and ntoskrnl.exe 10.0.29728.1002 (x64).
// Parameter names follow the Nt* service that the kernel forwards to.
//
// bpdll.dll also exports the routines below. They are declared by the other phnt headers and the Windows SDK
// (_errno by errno.h).
//
//   DbgBreakPoint, DbgPrint, DbgUiRemoteBreakin, LdrAddRefDll, LdrDisableThreadCalloutsForDll,
//   LdrGetDllFullName, LdrGetDllHandle, LdrGetProcedureAddress, LdrInitializeThunk, LdrLoadDll,
//   LdrSystemDllInitBlock, LdrUnloadDll, NtAllocateVirtualMemory, NtFreeVirtualMemory, NtMapViewOfSection,
//   NtProtectVirtualMemory, NtQueryVirtualMemory, NtTerminateProcess, NtUnmapViewOfSectionEx,
//   RtlAcquireReleaseSRWLockExclusive, RtlAcquireSRWLockExclusive, RtlAcquireSRWLockShared,
//   RtlAddGrowableFunctionTable, RtlAddVectoredContinueHandler, RtlAddVectoredExceptionHandler,
//   RtlAllocateHeap, RtlBarrier, RtlCaptureContext, RtlCaptureStackBackTrace, RtlCopyMemory, RtlCreateHeap,
//   RtlCreateUserThread, RtlDecodePointer, RtlDelayExecution, RtlDeleteBarrier, RtlDeleteCriticalSection,
//   RtlDeleteFunctionTable, RtlDeleteGrowableFunctionTable, RtlDestroyHeap, RtlDispatchException,
//   RtlEncodePointer, RtlEnterCriticalSection, RtlExitUserProcess, RtlExitUserThread, RtlFailFast, RtlFlsAlloc,
//   RtlFlsFree, RtlFlsGetValue, RtlFlsSetValue, RtlFreeHeap, RtlGetCurrentProcessorNumber,
//   RtlGetCurrentProcessorNumberEx, RtlGetEnabledExtendedFeatures, RtlGetExtendedFeaturesMask,
//   RtlGetLastWin32Error, RtlGetSystemTimePrecise, RtlGrowFunctionTable, RtlInitBarrier, RtlInitString,
//   RtlInitUnicodeString, RtlInitUnicodeStringEx, RtlInitializeConditionVariable, RtlInitializeCriticalSection,
//   RtlInitializeCriticalSectionAndSpinCount, RtlInitializeCriticalSectionEx, RtlInitializeExtendedContext,
//   RtlInitializeSListHead, RtlInitializeSRWLock, RtlInstallFunctionTableCallback, RtlInterlockedFlushSList,
//   RtlInterlockedPopEntrySList, RtlInterlockedPushEntrySList, RtlInterlockedPushListSList,
//   RtlInterlockedPushListSListEx, RtlIsProcessorFeaturePresent, RtlLeaveCriticalSection,
//   RtlLocateExtendedFeature, RtlLookupFunctionEntry, RtlMoveMemory, RtlNormalizeProcessParams,
//   RtlNtStatusToDosError, RtlNtStatusToDosErrorNoTeb, RtlPcToFileHeader, RtlQueryDepthSList,
//   RtlQueryEnvironmentVariable, RtlQueryHeapInformation, RtlQueryPerformanceCounter,
//   RtlQueryPerformanceFrequency, RtlRaiseException, RtlRaiseExceptionForReturnAddressHijack, RtlRaiseStatus,
//   RtlRandom, RtlRandomEx, RtlRbInsertNodeEx, RtlRbRemoveNode, RtlReAllocateHeap, RtlReleaseSRWLockExclusive,
//   RtlReleaseSRWLockShared, RtlRemoveVectoredContinueHandler, RtlRemoveVectoredExceptionHandler,
//   RtlRunOnceBeginInitialize, RtlRunOnceComplete, RtlRunOnceExecuteOnce, RtlRunOnceInitialize,
//   RtlSetCriticalSectionSpinCount, RtlSetEnvironmentVariable, RtlSetHeapInformation, RtlSetLastWin32Error,
//   RtlSetLastWin32ErrorAndNtStatusFromNtStatus, RtlSetUnhandledExceptionFilter, RtlSizeHeap,
//   RtlSleepConditionVariableCS, RtlSleepConditionVariableSRW, RtlTimeFieldsToTime, RtlTimeToTimeFields,
//   RtlTlsAlloc, RtlTlsFree, RtlTlsSetValue, RtlTryAcquireSRWLockExclusive, RtlTryAcquireSRWLockShared,
//   RtlTryEnterCriticalSection, RtlUnhandledExceptionFilter, RtlUnwind, RtlUnwindEx, RtlUpdateClonedSRWLock,
//   RtlUserFiberStart, RtlUserThreadStart, RtlVirtualUnwind, RtlWaitOnAddress, RtlWakeAddressAll,
//   RtlWakeAddressSingle, RtlWakeAllConditionVariable, RtlWakeConditionVariable,
//   _errno
//
// These exports are entry points and data used by the kernel, or internal helpers. They are not declared here.
//
//   ExpInterlockedPopEntrySListEnd, ExpInterlockedPopEntrySListFault, ExpInterlockedPopEntrySListResume,
//   KiRaiseUserExceptionDispatcher, KiUserApcDispatcher, KiUserExceptionDispatcher,
//   KiUserInvertedFunctionTable, RtlpExecuteHandlerForException

#if (PHNT_MODE != PHNT_MODE_KERNEL)
#if (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)

EXTERN_C_START

//
// Virtual memory
//

// rev
/**
 * Reserves, commits, or both, a region of pages in the virtual address space of a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress A pointer to the base address of the region.
 * \param RegionSize A pointer to the size of the region, in bytes.
 * \param AllocationType The type of allocation.
 * \param PageProtection The memory protection for the region.
 * \param ExtendedParameters An optional array of extended parameters.
 * \param ExtendedParameterCount The number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x00. The kernel uses the implementation of NtAllocateVirtualMemoryEx.
 * AllocationType accepts MEM_COMMIT, MEM_RESERVE, MEM_REPLACE_PLACEHOLDER, MEM_RESERVE_PLACEHOLDER, MEM_RESET, MEM_TOP_DOWN and MEM_RESET_UNDO.
 * Any other bit returns STATUS_INVALID_PARAMETER_4. MemExtendedParameterPartitionHandle and MemExtendedParameterImageMachine are rejected.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpAllocateVirtualMemoryEx(
    _In_ HANDLE ProcessHandle,
    _Inout_ _At_(*BaseAddress, _Readable_bytes_(*RegionSize) _Writable_bytes_(*RegionSize) _Post_readable_byte_size_(*RegionSize)) PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG AllocationType,
    _In_ ULONG PageProtection,
    _Inout_updates_opt_(ExtendedParameterCount) PMEM_EXTENDED_PARAMETER ExtendedParameters,
    _In_ ULONG ExtendedParameterCount
    );

// rev
/**
 * Releases, decommits, or both, a region of pages in the virtual address space of a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress A pointer to the base address of the region.
 * \param RegionSize A pointer to the size of the region, in bytes.
 * \param FreeType The type of free operation.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x01. The kernel uses the implementation of NtFreeVirtualMemory.
 * FreeType accepts MEM_DECOMMIT, MEM_RELEASE, MEM_COALESCE_PLACEHOLDERS and MEM_PRESERVE_PLACEHOLDER. Any other bit returns STATUS_INVALID_PARAMETER_4.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpFreeVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ __drv_freesMem(Mem) PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG FreeType
    );

// rev
/**
 * Maps a view of a section into the virtual address space of a process.
 *
 * \param SectionHandle A handle to the section object.
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress A pointer to the base address of the view.
 * \param SectionOffset An optional pointer to the offset from the beginning of the section.
 * \param ViewSize A pointer to the size of the view, in bytes.
 * \param AllocationType The type of allocation.
 * \param PageProtection The memory protection for the view.
 * \param ExtendedParameters An optional array of extended parameters.
 * \param ExtendedParameterCount The number of elements in the ExtendedParameters array.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x02. The kernel uses the implementation of NtMapViewOfSectionEx.
 * AllocationType accepts the bits in 0x00D42000: MEM_RESERVE, MEM_RESERVE_PLACEHOLDER, MEM_TOP_DOWN, MEM_MAP_NO_CHANGE and MEM_DIFFERENT_IMAGE_BASE_OK.
 * Any other bit returns STATUS_INVALID_PARAMETER_6.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpMapViewOfSectionEx(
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

// rev
/**
 * Unmaps a view of a section from the virtual address space of a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress The base address of the view.
 * \param Flags The flags for the unmap operation.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x03. The kernel uses the implementation of NtUnmapViewOfSectionEx.
 * Flags outside 0x3 return STATUS_INVALID_PARAMETER_3.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpUnmapViewOfSectionEx(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ ULONG Flags
    );

// rev
/**
 * Changes the protection on a region of pages in the virtual address space of a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress A pointer to the base address of the region.
 * \param RegionSize A pointer to the size of the region, in bytes.
 * \param NewProtection The new memory protection.
 * \param OldProtection A pointer that receives the previous protection of the first page.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x04. The kernel uses the implementation of NtProtectVirtualMemory.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpProtectVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Inout_ PVOID *BaseAddress,
    _Inout_ PSIZE_T RegionSize,
    _In_ ULONG NewProtection,
    _Out_ PULONG OldProtection
    );

// rev
/**
 * Queries information about the virtual address space of a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress The base address of the region.
 * \param MemoryInformationClass The type of information to query.
 * \param MemoryInformation A buffer that receives the information.
 * \param MemoryInformationLength The size of the buffer, in bytes.
 * \param ReturnLength An optional pointer that receives the size of the information.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x05. The kernel uses the implementation of NtQueryVirtualMemory.
 * Only these classes are supported: MemoryBasicInformation, MemoryMappedFilenameInformation, MemoryRegionInformation,
 * MemoryWorkingSetExInformation, MemoryImageInformation, MemoryRegionInformationEx and MemoryImageExtensionInformation.
 * Any other class returns STATUS_INVALID_PARAMETER_3.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpQueryVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ MEMORY_INFORMATION_CLASS MemoryInformationClass,
    _Out_writes_bytes_(MemoryInformationLength) PVOID MemoryInformation,
    _In_ SIZE_T MemoryInformationLength,
    _Out_opt_ PSIZE_T ReturnLength
    );

// rev
/**
 * Flushes the instruction cache for a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress An optional base address of the region.
 * \param RegionSize The size of the region, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x1A. The kernel uses the implementation of NtFlushInstructionCache.
 * The x64 kernel service returns STATUS_SUCCESS without using its arguments.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpFlushInstructionCache(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_ SIZE_T RegionSize
    );

//
// Processes and threads
//

// rev
/**
 * Terminates a process.
 *
 * \param ProcessHandle An optional handle to the process.
 * \param ExitStatus The exit status of the process.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x06. The kernel uses the implementation of NtTerminateProcess.
 * bpdll.dll also exports this routine as NtTerminateProcess.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpTerminateProcess(
    _In_opt_ HANDLE ProcessHandle,
    _In_ NTSTATUS ExitStatus
    );

// rev
/**
 * Terminates a thread.
 *
 * \param ThreadHandle An optional handle to the thread.
 * \param ExitStatus The exit status of the thread.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x07. The kernel uses the implementation of NtTerminateThread.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpTerminateThread(
    _In_opt_ HANDLE ThreadHandle,
    _In_ NTSTATUS ExitStatus
    );

// rev
/**
 * Creates a thread in a process.
 *
 * \param ThreadHandle A pointer that receives the thread handle.
 * \param DesiredAccess The access rights for the thread handle.
 * \param ObjectAttributes The optional object attributes of the thread.
 * \param ProcessHandle A handle to the process.
 * \param StartRoutine The start address of the thread.
 * \param Argument An optional argument passed to the start routine.
 * \param CreateFlags The flags that control the creation of the thread.
 * \param ZeroBits The number of high-order address bits that must be zero in the stack base.
 * \param StackSize The initial committed size of the stack, in bytes.
 * \param MaximumStackSize The reserved size of the stack, in bytes.
 * \param AttributeList An optional list of thread attributes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x08. The kernel uses the implementation of NtCreateThreadEx.
 * CreateFlags outside 0x77 return STATUS_INVALID_PARAMETER_7.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpCreateThreadEx(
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

// rev
/**
 * Adds or removes a dynamic function table for a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param Information The dynamic function table operation.
 * \param InformationLength The size of the information, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x09. The kernel uses the implementation of NtSetInformationProcess with ProcessDynamicFunctionTableInformation.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpManageProcessDynamicFunctionTable(
    _In_ HANDLE ProcessHandle,
    _In_reads_bytes_(InformationLength) PPROCESS_DYNAMIC_FUNCTION_TABLE_INFORMATION Information,
    _In_ ULONG InformationLength
    );

// rev
/**
 * Replaces TLS data for the threads of the current process.
 *
 * \param Information The TLS operation.
 * \param InformationLength The size of the information, in bytes.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x1C. The kernel uses the implementation of NtSetInformationProcess with ProcessTlsInformation.
 * There is no process handle parameter. The service always uses the current process.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpManageProcessTlsInformation(
    _Inout_updates_bytes_(InformationLength) PPROCESS_TLS_INFORMATION Information,
    _In_ ULONG InformationLength
    );

// rev
/**
 * Zeroes a TLS slot in every thread of the current process.
 *
 * \param TlsIndex The index of the TLS slot.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0A.
 * RtlTlsFree uses this service.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpZeroTlsCellThread(
    _In_ ULONG TlsIndex
    );

// rev
/**
 * Retrieves the current processor group and number.
 *
 * \param ProcessorNumber A pointer that receives the processor group and number.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0B. The kernel uses the implementation of NtGetCurrentProcessorNumberEx.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpGetCurrentProcessorNumberEx(
    _Out_ PPROCESSOR_NUMBER ProcessorNumber
    );

// rev
/**
 * Tests whether the current thread has an alert pending and delivers queued user APCs.
 *
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x13. The kernel uses the implementation of NtTestAlert.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpTestAlert(
    VOID
    );

// rev
/**
 * Continues execution from a processor context.
 *
 * \param ContextRecord A pointer to the processor context.
 * \param ContinueArgument A pointer to a KCONTINUE_ARGUMENT structure or a BOOLEAN value.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x14. The kernel uses the implementation of NtContinueEx.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpContinueEx(
    _In_ PCONTEXT ContextRecord,
    _In_ PVOID ContinueArgument // PKCONTINUE_ARGUMENT and BOOLEAN are valid
    );

// rev
/**
 * Raises an exception.
 *
 * \param ExceptionRecord A pointer to the exception record.
 * \param ContextRecord A pointer to the processor context at the time of the exception.
 * \param FirstChance TRUE for a first-chance exception, FALSE for a second-chance exception.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x15. The kernel uses the implementation of NtRaiseException.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpRaiseException(
    _In_ PEXCEPTION_RECORD ExceptionRecord,
    _In_ PCONTEXT ContextRecord,
    _In_ BOOLEAN FirstChance
    );

//
// Synchronization
//

// rev
/**
 * Sends an alert to a thread by its thread ID.
 *
 * \param ThreadId The thread ID.
 * \param Lock An optional pointer to an SRW lock.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0D. The kernel uses the implementation of NtAlertThreadByThreadIdEx.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpAlertThreadByThreadIdEx(
    _In_ HANDLE ThreadId,
    _In_opt_ PRTL_SRWLOCK Lock
    );

// rev
/**
 * Waits for the current thread to be alerted by its thread ID.
 *
 * \param Address An optional address associated with the wait.
 * \param Timeout An optional absolute or relative timeout.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0E. The kernel uses the implementation of NtWaitForAlertByThreadId.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpWaitForAlertByThreadId(
    _In_opt_ PVOID Address,
    _In_opt_ PLARGE_INTEGER Timeout
    );

// rev
/**
 * Sets an event object to the nonsignaled state.
 *
 * \param EventHandle A handle to the event object.
 * \param PreviousState An optional pointer that receives the previous state of the event.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0F. The kernel uses the implementation of NtResetEvent.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpResetEvent(
    _In_ HANDLE EventHandle,
    _Out_opt_ PLONG PreviousState
    );

// rev
/**
 * Sets an event object to the signaled state.
 *
 * \param EventHandle A handle to the event object.
 * \param PreviousState An optional pointer that receives the previous state of the event.
 * \param LockAddress An optional user-mode lock address.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x10. The kernel uses the implementation of NtSetEventEx.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpSetEventEx(
    _In_ HANDLE EventHandle,
    _Out_opt_ PLONG PreviousState,
    _In_opt_ PVOID LockAddress
    );

// rev
/**
 * Waits for an object to be signaled.
 *
 * \param Handle A handle to the object.
 * \param Alertable Whether the wait is alertable.
 * \param Timeout An optional absolute or relative timeout.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x11. The kernel uses the implementation of NtWaitForSingleObject.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpWaitForSingleObject(
    _In_ HANDLE Handle,
    _In_ BOOLEAN Alertable,
    _In_opt_ PLARGE_INTEGER Timeout
    );

// rev
/**
 * Waits for any or all of the specified objects to be signaled.
 *
 * \param Count The number of handles.
 * \param Handles The array of object handles.
 * \param WaitType Whether to wait for any or all of the objects.
 * \param Alertable Whether the wait is alertable.
 * \param Timeout An optional absolute or relative timeout.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x12. The kernel uses the implementation of NtWaitForMultipleObjects.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpWaitForMultipleObjects(
    _In_ ULONG Count,
    _In_reads_(Count) HANDLE Handles[],
    _In_ WAIT_TYPE WaitType,
    _In_ BOOLEAN Alertable,
    _In_opt_ PLARGE_INTEGER Timeout
    );

// rev
/**
 * Delays the execution of the current thread.
 *
 * \param Alertable Whether the delay is alertable.
 * \param DelayInterval The absolute or relative time to wait.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x19. The kernel uses the implementation of NtDelayExecution.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpDelayExecution(
    _In_ BOOLEAN Alertable,
    _In_ PLARGE_INTEGER DelayInterval
    );

//
// Files, handles and time
//

// rev
/**
 * Closes a handle.
 *
 * \param Handle The handle to close.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x16. The kernel uses the implementation of NtClose.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpClose(
    _In_ _Post_ptr_invalid_ HANDLE Handle
    );

// rev
/**
 * Reads data from an open file.
 *
 * \param FileHandle A handle to the file object.
 * \param Event An optional event that is signaled when the operation completes.
 * \param ApcRoutine An optional APC routine to call when the operation completes.
 * \param ApcContext An optional context passed to the APC routine.
 * \param IoStatusBlock A pointer that receives the final completion status and the number of bytes transferred.
 * \param Buffer A buffer that receives the data.
 * \param Length The size of the buffer, in bytes.
 * \param ByteOffset An optional byte offset in the file at which the operation begins.
 * \param Key This parameter should be NULL.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x17. The kernel uses the implementation of NtReadFile.
 * Basic processes have no service that opens files. The handle must come from another process.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpReadFile(
    _In_ HANDLE FileHandle,
    _In_opt_ HANDLE Event,
    _In_opt_ PIO_APC_ROUTINE ApcRoutine,
    _In_opt_ PVOID ApcContext,
    _Out_ PIO_STATUS_BLOCK IoStatusBlock,
    _Out_writes_bytes_(Length) PVOID Buffer,
    _In_ ULONG Length,
    _In_opt_ PLARGE_INTEGER ByteOffset,
    _In_opt_ PULONG Key
    );

// rev
/**
 * Writes data to an open file.
 *
 * \param FileHandle A handle to the file object.
 * \param Event An optional event that is signaled when the operation completes.
 * \param ApcRoutine An optional APC routine to call when the operation completes.
 * \param ApcContext An optional context passed to the APC routine.
 * \param IoStatusBlock A pointer that receives the final completion status and the number of bytes transferred.
 * \param Buffer A buffer that contains the data.
 * \param Length The size of the buffer, in bytes.
 * \param ByteOffset An optional byte offset in the file at which the operation begins.
 * \param Key This parameter should be NULL.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x18. The kernel uses the implementation of NtWriteFile.
 * Basic processes have no service that opens files. The handle must come from another process.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpWriteFile(
    _In_ HANDLE FileHandle,
    _In_opt_ HANDLE Event,
    _In_opt_ PIO_APC_ROUTINE ApcRoutine,
    _In_opt_ PVOID ApcContext,
    _Out_ PIO_STATUS_BLOCK IoStatusBlock,
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ ULONG Length,
    _In_opt_ PLARGE_INTEGER ByteOffset,
    _In_opt_ PULONG Key
    );

// rev
/**
 * Sends a flush request for a file to the file system.
 *
 * \param FileHandle A handle to the file object.
 * \param IoStatusBlock A pointer that receives the final completion status.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x1B. The kernel uses the implementation of NtFlushBuffersFile.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpFlushBuffersFile(
    _In_ HANDLE FileHandle,
    _Out_ PIO_STATUS_BLOCK IoStatusBlock
    );

// rev
/**
 * Retrieves the performance counter and its frequency.
 *
 * \param PerformanceCounter A pointer that receives the performance counter.
 * \param PerformanceFrequency An optional pointer that receives the frequency, in ticks per second.
 * \return NTSTATUS Successful or errant status.
 * \remarks Basic service 0x0C. The kernel uses the implementation of NtQueryPerformanceCounter.
 */
_Kernel_entry_
NTSYSAPI
NTSTATUS
NTAPI
NtBpQueryPerformanceCounter(
    _Out_ PLARGE_INTEGER PerformanceCounter,
    _Out_opt_ PLARGE_INTEGER PerformanceFrequency
    );

EXTERN_C_END

#endif // (PHNT_VERSION >= PHNT_WINDOWS_11_27H2)
#endif // (PHNT_MODE != PHNT_MODE_KERNEL)

#endif // _NTBPDLL_H
