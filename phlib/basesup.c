/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2019-2026
 *
 */

/*
 * This file contains basic low-level code as well as general algorithms and data structures.
 *
 * Memory allocation. PhAllocate is a wrapper around RtlAllocateHeap, and always allocates from the
 * phlib heap. PhAllocatePage is a wrapper around NtAllocateVirtualMemory and allocates pages.
 *
 * Null-terminated strings. The Ph*StringZ functions manipulate null-terminated strings. The copying
 * functions provide a simple way to copy strings which may not be null-terminated, but have a
 * specified limit.
 *
 * String. The design of the string object was chosen for maximum compatibility. As such each string
 * buffer must be null-terminated, and each object contains an embedded PH_STRINGREF structure. Note
 * that efficient sub-string creation (no copying, only references the parent string object) could
 * not be implemented due to the mandatory null-termination. String objects must be regarded as
 * immutable (for thread-safety reasons) unless the object has just been created and no references
 * have been shared.
 *
 * String builder. This is a set of functions which allow for efficient modification of strings. For
 * performance reasons, these functions modify string objects directly, even though they are
 * normally immutable.
 *
 * List. A simple PVOID list that resizes itself when needed.
 *
 * Pointer list. Similar to the normal list object, but uses a free list in order to support
 * constant time insertion and deletion. In order for the free list to work, normal entries have
 * their lowest bit clear while free entries have their lowest bit set, with the index of the next
 * free entry in the upper bits.
 *
 * Hashtable. A hashtable with power-of-two bucket sizes and with all entries stored in a single
 * array. This improves locality but may be inefficient when resizing the hashtable. It is a good
 * idea to store pointers to objects as entries, as opposed to the objects themselves.
 *
 * Simple hashtable. A wrapper around the normal hashtable, with PVOID keys and PVOID values.
 *
 * Free list. A thread-safe memory allocation method where freed blocks are stored in a S-list, and
 * allocations are made from this list whenever possible.
 *
 * Callback. A thread-safe notification mechanism where clients can register callback functions
 * which are then invoked by other code.
 */

#include <phbase.h>
#include <phintrnl.h>
#include <phintrin.h>
#include <phnative.h>
#include <phnativeinl.h>
#include <circbuf.h>
#include <mapldr.h>
#include <thirdparty.h>
#include <ntintsafe.h>

#include <trace.h>

#ifndef PH_NATIVE_THREAD_CREATE
#define PH_NATIVE_THREAD_CREATE 1
#endif

#ifndef PHNT_NATIVE_TIME
#define PHNT_NATIVE_TIME 1
#endif

typedef struct _PHP_BASE_THREAD_CONTEXT
{
    PUSER_THREAD_START_ROUTINE StartAddress;
    PVOID Parameter;
} PHP_BASE_THREAD_CONTEXT, *PPHP_BASE_THREAD_CONTEXT;

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI PhpListDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    );

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI PhpPointerListDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    );

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI PhpHashtableDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    );

// Types

PPH_OBJECT_TYPE PhStringType = NULL;
PPH_OBJECT_TYPE PhBytesType = NULL;
PPH_OBJECT_TYPE PhListType = NULL;
PPH_OBJECT_TYPE PhPointerListType = NULL;
PPH_OBJECT_TYPE PhHashtableType = NULL;

// Misc.

PPH_STRING PhSharedEmptyString = NULL;

// Threads

static PH_FREE_LIST PhpBaseThreadContextFreeList;
#ifdef DEBUG
ULONG PhDbgThreadDbgTlsIndex;
RTL_STATIC_LIST_HEAD(PhDbgThreadListHead);
PH_QUEUED_LOCK PhDbgThreadListLock = PH_QUEUED_LOCK_INIT;
#endif

// Data

static CONST ULONG PhpPrimeNumbers[] =
{
    0x3, 0x7, 0xb, 0x11, 0x17, 0x1d, 0x25, 0x2f, 0x3b, 0x47, 0x59, 0x6b, 0x83,
    0xa3, 0xc5, 0xef, 0x125, 0x161, 0x1af, 0x209, 0x277, 0x2f9, 0x397, 0x44f,
    0x52f, 0x63d, 0x78b, 0x91d, 0xaf1, 0xd2b, 0xfd1, 0x12fd, 0x16cf, 0x1b65,
    0x20e3, 0x2777, 0x2f6f, 0x38ff, 0x446f, 0x521f, 0x628d, 0x7655, 0x8e01,
    0xaa6b, 0xcc89, 0xf583, 0x126a7, 0x1619b, 0x1a857, 0x1fd3b, 0x26315, 0x2dd67,
    0x3701b, 0x42023, 0x4f361, 0x5f0ed, 0x72125, 0x88e31, 0xa443b, 0xc51eb,
    0xec8c1, 0x11bdbf, 0x154a3f, 0x198c4f, 0x1ea867, 0x24ca19, 0x2c25c1, 0x34fa1b,
    0x3f928f, 0x4c4987, 0x5b8b6f, 0x6dda89
};

/**
 * Initializes the base support module.
 */
NTSTATUS PhBaseInitialization(
    VOID
    )
{
    PH_OBJECT_TYPE_PARAMETERS parameters;

    PhStringType = PhCreateObjectType(L"String", 0, NULL);
    PhBytesType = PhCreateObjectType(L"Bytes", 0, NULL);

    memset(&parameters, 0, sizeof(PH_OBJECT_TYPE_PARAMETERS));
    parameters.FreeListSize = sizeof(PH_LIST);
    parameters.FreeListCount = 128;

    PhListType = PhCreateObjectTypeEx(L"List", PH_OBJECT_TYPE_USE_FREE_LIST, PhpListDeleteProcedure, &parameters);
    PhPointerListType = PhCreateObjectType(L"PointerList", 0, PhpPointerListDeleteProcedure);

    memset(&parameters, 0, sizeof(PH_OBJECT_TYPE_PARAMETERS));
    parameters.FreeListSize = sizeof(PH_HASHTABLE);
    parameters.FreeListCount = 64;

    PhHashtableType = PhCreateObjectTypeEx(L"Hashtable", PH_OBJECT_TYPE_USE_FREE_LIST, PhpHashtableDeleteProcedure, &parameters);

    PhInitializeFreeList(&PhpBaseThreadContextFreeList, sizeof(PHP_BASE_THREAD_CONTEXT), 16);

#ifdef DEBUG
    PhDbgThreadDbgTlsIndex = PhTlsAlloc();

    if (PhDbgThreadDbgTlsIndex == TLS_OUT_OF_INDEXES)
        return STATUS_NO_MEMORY;
#endif

    return STATUS_SUCCESS;
}

/**
 * Entry point for a base thread in the system.
 *
 * This function serves as the start routine for a user thread. It initializes COM for the thread,
 * sets up debugging information (in debug builds), and invokes the user-supplied thread function.
 * After the user function returns, it performs necessary cleanup, including COM uninitialization
 * and removal of debugging information.
 * \param Parameter Pointer to a PHP_BASE_THREAD_CONTEXT structure containing the user-supplied
 *        thread start address and parameter.
 * \return NTSTATUS Status code returned by the user-supplied thread function.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhpBaseThreadStart(
    _In_ PVOID Parameter
    )
{
    NTSTATUS status;
    HRESULT result;
    PHP_BASE_THREAD_CONTEXT context;
#ifdef DEBUG
    PHP_BASE_THREAD_DBG dbg;
#endif

    context = *(PPHP_BASE_THREAD_CONTEXT)Parameter;
    PhFreeToFreeList(&PhpBaseThreadContextFreeList, Parameter);

#ifdef DEBUG
    memset(&dbg, 0, sizeof(PHP_BASE_THREAD_DBG));
    dbg.ClientId = NtCurrentTeb()->ClientId;
    dbg.StartAddress = context.StartAddress;
    dbg.Parameter = context.Parameter;
    dbg.CurrentAutoPool = NULL;

    PhAcquireQueuedLockExclusive(&PhDbgThreadListLock);
    InsertTailListNoFence(&PhDbgThreadListHead, &dbg.ListEntry);
    PhReleaseQueuedLockExclusive(&PhDbgThreadListLock);
    PhTlsSetValue(PhDbgThreadDbgTlsIndex, &dbg);
#endif

    // Initialization code

    result = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);

    // Call the user-supplied function.

    status = context.StartAddress(context.Parameter);

    // De-initialization code

    if (result == S_OK || result == S_FALSE)
        CoUninitialize();

#ifdef DEBUG
    PhAcquireQueuedLockExclusive(&PhDbgThreadListLock);
    RemoveEntryListNoFence(&dbg.ListEntry);
    PhReleaseQueuedLockExclusive(&PhDbgThreadListLock);
#endif

    return status;
}

/**
 * Creates a thread.
 *
 * \param ProcessHandle A handle to the process in which the thread is to be created.
 * \param ThreadSecurityDescriptor A pointer to a security descriptor for the new thread and
 * \a determines whether child processes can inherit the thread handle.
 * \param DesiredAccess The desired access to the thread.
 * \param CreateFlags The flags that control the creation of the thread.
 * \param ZeroBits The number of high-order address bits that must be zero.
 * \a If this parameter is zero, the new thread uses the default for the executable.
 * \param StackSize The initial size of the stack, in bytes. The system rounds this value to the nearest page.
 * \a If this parameter is zero, the new thread uses the default size for the executable.
 * \param MaximumStackSize The maximum size of the stack, in bytes. The system rounds this value to the nearest page.
 * \a If this parameter is zero, the new thread uses the default maximum for the executable.
 * \param StartRoutine A pointer to the starting address of the thread.
 * \param Argument A pointer to a variable to be passed to the StartRoutine.
 * \param ThreadHandle A pointer to a variable that receives a handle to the new thread.
 * \param ClientId A pointer to a variable that receives the thread identifier.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateUserThread(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PSECURITY_DESCRIPTOR ThreadSecurityDescriptor,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ ULONG CreateFlags,
    _In_opt_ SIZE_T ZeroBits,
    _In_opt_ SIZE_T StackSize,
    _In_opt_ SIZE_T MaximumStackSize,
    _In_ PUSER_THREAD_START_ROUTINE StartRoutine,
    _In_opt_ PVOID Argument,
    _Out_opt_ PHANDLE ThreadHandle,
    _Out_opt_ PCLIENT_ID ClientId
    )
{
#if defined(PH_NATIVE_THREAD_CREATE)
    NTSTATUS status;
    HANDLE threadHandle;
    OBJECT_ATTRIBUTES objectAttributes;
    UCHAR buffer[FIELD_OFFSET(PS_ATTRIBUTE_LIST, Attributes) + sizeof(PS_ATTRIBUTE[1])] = { 0 };
    PPS_ATTRIBUTE_LIST attributeList = (PPS_ATTRIBUTE_LIST)buffer;
    CLIENT_ID clientId = { NULL, NULL };

    InitializeObjectAttributes(&objectAttributes, NULL, 0, NULL, ThreadSecurityDescriptor);
    attributeList->TotalLength = sizeof(buffer);
    attributeList->Attributes[0].Attribute = PS_ATTRIBUTE_CLIENT_ID;
    attributeList->Attributes[0].Size = sizeof(CLIENT_ID);
    attributeList->Attributes[0].ValuePtr = &clientId;
    attributeList->Attributes[0].ReturnLength = NULL;

    status = NtCreateThreadEx(
        &threadHandle,
        DesiredAccess,
        &objectAttributes,
        ProcessHandle,
        StartRoutine,
        Argument,
        CreateFlags,
        ZeroBits,
        StackSize,
        MaximumStackSize,
        attributeList
        );

    if (NT_SUCCESS(status))
    {
        if (ThreadHandle)
        {
            *ThreadHandle = threadHandle;
        }
        else if (threadHandle)
        {
            NtClose(threadHandle);
        }

        if (ClientId)
        {
            *ClientId = clientId;
        }
    }

    return status;
#else
    return RtlCreateUserThread(
        ProcessHandle,
        ThreadSecurityDescriptor,
        BooleanFlagOn(CreateFlags, THREAD_CREATE_FLAGS_CREATE_SUSPENDED),
        (ULONG)ZeroBits,
        MaximumStackSize,
        StackSize,
        StartRoutine,
        Argument,
        ThreadHandle,
        ClientId
        );
#endif
}

/**
 * Creates a thread.
 *
 * \param StackSize The initial stack size of the thread.
 * \param StartAddress The function to execute in the thread.
 * \param Parameter A user-defined value to pass to the function.
 * \return HANDLE A handle to the new thread.
 */
HANDLE PhCreateThread(
    _In_opt_ SIZE_T StackSize,
    _In_ PUSER_THREAD_START_ROUTINE StartAddress,
    _In_opt_ PVOID Parameter
    )
{
    NTSTATUS status;
    HANDLE threadHandle;
    PPHP_BASE_THREAD_CONTEXT context;

    context = PhAllocateFromFreeList(&PhpBaseThreadContextFreeList);
    context->StartAddress = StartAddress;
    context->Parameter = Parameter;

    status = PhCreateUserThread(
        NtCurrentProcess(),
        NULL,
        THREAD_ALL_ACCESS,
        0,
        0,
        0,
        StackSize,
        PhpBaseThreadStart,
        context,
        &threadHandle,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreated);
        return threadHandle;
    }
    else
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreateFailed);
        PhFreeToFreeList(&PhpBaseThreadContextFreeList, context);
        return NULL;
    }
}

/**
 * Creates a new thread in the current process.
 *
 * \param ThreadHandle Pointer to a variable that receives the handle of the newly created thread.
 * \param StartAddress Pointer to the function to be executed by the thread.
 * \param Parameter Optional parameter to be passed to the thread function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateThreadEx(
    _Out_ PHANDLE ThreadHandle,
    _In_ PUSER_THREAD_START_ROUTINE StartAddress,
    _In_opt_ PVOID Parameter
    )
{
    NTSTATUS status;
    HANDLE threadHandle;
    PPHP_BASE_THREAD_CONTEXT context;

    context = PhAllocateFromFreeList(&PhpBaseThreadContextFreeList);
    context->StartAddress = StartAddress;
    context->Parameter = Parameter;

    status = PhCreateUserThread(
        NtCurrentProcess(),
        NULL,
        THREAD_ALL_ACCESS,
        0,
        0,
        0,
        0,
        PhpBaseThreadStart,
        context,
        &threadHandle,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreated);
        *ThreadHandle = threadHandle;
    }
    else
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreateFailed);
        PhFreeToFreeList(&PhpBaseThreadContextFreeList, context);
    }

    return status;
}

/**
 * Creates a new thread and begins execution at the specified start address.
 *
 * \param StartAddress Pointer to the function to be executed by the new thread.
 * \param Parameter Optional parameter to be passed to the thread function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateThread2(
    _In_ PUSER_THREAD_START_ROUTINE StartAddress,
    _In_opt_ PVOID Parameter
    )
{
    NTSTATUS status;
    PPHP_BASE_THREAD_CONTEXT context;

    context = PhAllocateFromFreeList(&PhpBaseThreadContextFreeList);
    context->StartAddress = StartAddress;
    context->Parameter = Parameter;

    status = PhCreateUserThread(
        NtCurrentProcess(),
        NULL,
        THREAD_ALL_ACCESS,
        0,
        0,
        0,
        0,
        PhpBaseThreadStart,
        context,
        NULL,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreated);
    }
    else
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreateFailed);
        PhFreeToFreeList(&PhpBaseThreadContextFreeList, context);
    }

    return status;
}

/**
 * Callback function that starts a queued base thread.
 *
 * This function is called by the thread pool when a work item is dequeued.
 * It retrieves the thread context, frees the context structure, and invokes
 * the user-supplied start address with the provided parameter.
 * \param Instance Pointer to the thread pool callback instance.
 * \param Context Pointer to a PHP_BASE_THREAD_CONTEXT structure, which will be freed.
 */
_Function_class_(TP_CALLBACK_ROUTINE)
VOID PhpBaseThreadQueueStart(
    _Inout_ PTP_CALLBACK_INSTANCE Instance,
    _In_ _Frees_ptr_ PVOID Context
    )
{
    PHP_BASE_THREAD_CONTEXT context;

    context = *(PPHP_BASE_THREAD_CONTEXT)Context;
    PhFreeToFreeList(&PhpBaseThreadContextFreeList, Context);

    context.StartAddress(context.Parameter);
}

/**
 * Queues a callback to be executed by a thread pool thread.
 *
 * This function allocates a thread context, initializes a callback environment,
 * and posts the work item to a thread pool. If the operation succeeds, a statistic
 * for created threads is incremented; otherwise, a failure statistic is incremented
 * and the context is freed.
 * \param StartRoutine Pointer to the user-defined thread start routine to execute.
 * \param Parameter Optional parameter to pass to the start routine.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhQueueUserWorkItem(
    _In_ PUSER_THREAD_START_ROUTINE StartRoutine,
    _In_opt_ PVOID Parameter
    )
{
    NTSTATUS status;
    PPHP_BASE_THREAD_CONTEXT context;
    TP_CALLBACK_ENVIRON environment;

    context = PhAllocateFromFreeList(&PhpBaseThreadContextFreeList);
    context->StartAddress = StartRoutine;
    context->Parameter = Parameter;

    TpInitializeCallbackEnviron(&environment);
    TpSetCallbackLongFunction(&environment);
    TpSetCallbackPriority(&environment, TP_CALLBACK_PRIORITY_HIGH);

    status = TpSimpleTryPost(PhpBaseThreadQueueStart, context, &environment);

    if (NT_SUCCESS(status))
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreated);
    }
    else
    {
        PHLIB_INC_STATISTIC(BaseThreadsCreateFailed);
        PhFreeToFreeList(&PhpBaseThreadContextFreeList, context);
    }

    return status;
}

/**
 * Measures the Time Stamp Counter (TSC) frequency by calibrating against
 * the high-resolution performance counter (QPC).
 *
 * \return The estimated TSC frequency in Hz (ticks per second).
 * \remarks This function pins the calling thread to CPU 0 during measurement
 * to avoid TSC skew across cores. The measurement takes approximately 100ms.
 */
DOUBLE PhReadTimeStampFrequency(
    VOID
    )
{
    LARGE_INTEGER performanceFrequency;
    LARGE_INTEGER startTime;
    LARGE_INTEGER endTime;
    ULONG_PTR affinityMask = 0;
    ULONG64 yieldCount = 0;
    ULONG64 startTsc;
    ULONG64 endTsc;
    ULONG64 calibrationIntervalTicks;

    // Get QPC frequency for time conversion.

    if (!PhQueryPerformanceFrequency(&performanceFrequency) || PhLargeIntegerLessOrEqualToZero(performanceFrequency))
        return 0.0;

    // Calculate the 100ms wait interval in QPC ticks, rounded to the nearest tick.

    if (!PhMultiplyDivide128((ULONG64)performanceFrequency.QuadPart, 100, 1000, 500, &calibrationIntervalTicks) ||
        calibrationIntervalTicks == 0)
        return 0.0;

    // Warm up CPU caches and branch predictors.

    for (volatile ULONG i = 0; i < 1000000; ++i) {}

    // Pin thread to CPU 0 for consistent TSC readings across the measurement.
    // Only pin when the original mask was retrieved so it can be restored afterwards.

    if (NT_SUCCESS(PhGetThreadAffinityMask(NtCurrentThread(), &affinityMask)))
    {
        PhSetThreadAffinityMask(NtCurrentThread(), 1);
    }
    else
    {
        affinityMask = 0;
    }

    // Capture start timestamps with speculation barriers for ordering.

    PhQueryPerformanceCounter(&startTime);
    SpeculationFence();
    startTsc = ReadTimeStampCounter();
    SpeculationFence();

    // Busy-wait for calibration interval.

    do
    {
        YieldProcessor();
        yieldCount++;

        PhQueryPerformanceCounter(&endTime);
    } while ((endTime.QuadPart - startTime.QuadPart) < (LONGLONG)calibrationIntervalTicks);

    // Capture end TSC with speculation barriers.

    SpeculationFence();
    endTsc = ReadTimeStampCounter();
    SpeculationFence();

    // Restore original thread affinity.

    if (affinityMask)
    {
        PhSetThreadAffinityMask(NtCurrentThread(), affinityMask);
    }

    const ULONG64 elapsedTscTicks = endTsc - startTsc;
    const DOUBLE elapsedSeconds = (DOUBLE)(endTime.QuadPart - startTime.QuadPart) / performanceFrequency.QuadPart;

    // Sanity-check the measurement: cycles per yield must be a finite, positive value.
    // A zero yield count would mean the busy-wait never ran, invalidating the result.
    // The comparison is evaluated in all builds so the value is not an unused local.

    const DOUBLE cyclesPerYield = yieldCount ? (DOUBLE)elapsedTscTicks / (DOUBLE)yieldCount : 0.0;

    if (!(cyclesPerYield > 0.0))
    {
        NT_ASSERT(FALSE);
    }

    // Calculate TSC frequency: tsc_delta / elapsed_seconds.

    const DOUBLE tscFrequency = (DOUBLE)elapsedTscTicks / elapsedSeconds;

    return tscFrequency;
}

/**
 * Reads the time stamp counter.
 *
 * On x86/x64 this uses the `__rdtscp` instruction, which waits for all prior
 * instructions to complete, followed by a speculation fence so later instructions
 * cannot begin before the counter is read. Processors without RDTSCP use rdtsc
 * preceded by the fence the kernel selects for the QPC bypass (lfence otherwise).
 * Other architectures use ReadTimeStampCounter bracketed by memory barriers.
 * \return The current value of the time stamp counter.
 */
ULONG64 PhReadTimeStampCounter(
    VOID
    )
{
    ULONG64 value;

#if (defined(_M_X64) || defined(_M_IX86)) && !defined(_M_ARM64EC)
    if (USER_SHARED_DATA->ProcessorFeatures[PF_RDTSCP_INSTRUCTION_AVAILABLE])
    {
        unsigned int processorIndex;

        value = __rdtscp(&processorIndex);
    }
    else
    {
        UCHAR qpcBypassEnabled = ReadUCharNoFence((volatile UCHAR *)&USER_SHARED_DATA->QpcBypassEnabled);

        // Order rdtsc after prior instructions using the same fence the kernel selects
        // for the QPC bypass (mfence on processors where lfence is not dispatch-serializing).
        // The flags are clear when the bypass is disabled, so default to lfence.
        if (FlagOn(qpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_LFENCE))
            _mm_lfence();
        else if (FlagOn(qpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_MFENCE))
            _mm_mfence();
        else
            _mm_lfence();

        value = __rdtsc();
    }

    // Prevent later instructions from executing before the counter is read.
    SpeculationFence();

    return value;
#else
    MemoryBarrier();
    value = ReadTimeStampCounter();
    MemoryBarrier();

    return value;
#endif
}

// rev from QueryPerformanceCounter (dmex)
/**
 * Retrieves the current value of the performance counter, which is a high resolution (<1us) time stamp that can be used for time-interval measurements.
 *
 * \param PerformanceCounter A pointer to a variable that receives the current performance-counter value, in counts.
 * \return Successful or errant status.
 * \remarks On systems that run Windows XP or later, the function will always succeed and will thus never return zero.
 */
BOOLEAN PhQueryPerformanceCounter(
    _Out_ PLARGE_INTEGER PerformanceCounter
    )
{
#if defined(PH_WIN32_PERFCOUNTER)
    return !!QueryPerformanceCounter(PerformanceCounter);
#elif defined(PH_NATIVE_PERFCOUNTER)
    return NT_SUCCESS(NtQueryPerformanceCounter(PerformanceCounter, NULL));
#else
    return !!RtlQueryPerformanceCounter(PerformanceCounter);
#endif
}

// rev from QueryPerformanceFrequency (dmex)
/**
 * Retrieves the frequency of the performance counter.
 * The frequency of the performance counter is fixed at system boot and is consistent across all processors.
 * Therefore, the frequency need only be queried upon application initialization, and the result can be cached.
 *
 * \param PerformanceFrequency A pointer to a variable that receives the current performance-counter frequency, in counts per second.
 * \return Successful or errant status.
 * \remarks On systems that run Windows XP or later, the function will always succeed and will thus never return zero.
 */
BOOLEAN PhQueryPerformanceFrequency(
    _Out_ PLARGE_INTEGER PerformanceFrequency
    )
{
#if defined(PH_WIN32_PERFCOUNTER)
    return !!QueryPerformanceFrequency(PerformanceFrequency);
#elif defined(PH_NATIVE_PERFCOUNTER)
    LARGE_INTEGER performanceCounter;
    return NT_SUCCESS(NtQueryPerformanceCounter(&performanceCounter, PerformanceFrequency));
#else
    return !!RtlQueryPerformanceFrequency(PerformanceFrequency);
#endif
}

/**
 * Gets the current interrupt-time count.
 */
VOID PhQueryInterruptTime(
    _Out_ PLARGE_INTEGER InterruptTime
    )
{
#if defined(PHNT_NATIVE_TIME)

    LARGE_INTEGER interruptTime;

    // ARM64 builds default to /volatile:iso, where volatile loads have no ordering guarantee
    // and the CPU can reorder them. Without acquire semantics it could read High2Time or LowPart
    // before High1Time, and a torn value could pass the check because a stale High1Time would
    // still match High2Time. The window is rare, but it exists. The kernel writes High2Time,
    // LowPart, then High1Time, so read High1Time, LowPart, then High2Time with acquire ordering. (dmex)

    while (TRUE)
    {
        interruptTime.HighPart = ReadAcquire(&USER_SHARED_DATA->InterruptTime.High1Time);
        interruptTime.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->InterruptTime.LowPart);

        if (interruptTime.HighPart == ReadNoFence(&USER_SHARED_DATA->InterruptTime.High2Time))
            break;

        YieldProcessor();
    }

    InterruptTime->QuadPart = interruptTime.QuadPart;

#elif defined(PHNT_SYSTEM_TIME)

    ULONGLONG interruptTime;

    QueryInterruptTime(&interruptTime);

    InterruptTime->QuadPart = interruptTime;

#else

    LARGE_INTEGER interruptTime;

    do
    {
        interruptTime.HighPart = ReadAcquire(&USER_SHARED_DATA->InterruptTime.High1Time);
        interruptTime.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->InterruptTime.LowPart);
    } while (interruptTime.HighPart != ReadNoFence(&USER_SHARED_DATA->InterruptTime.High2Time));

    InterruptTime->QuadPart = interruptTime.QuadPart;

#endif
}

/**
 * Gets the current unbiased interrupt-time count, which excludes time the system
 * spent in suspend or connected-standby states.
 *
 * \remarks Waits on Windows 8 and above (NtDelayExecution, NtWaitForSingleObject and
 * the Win32 equivalents) do not count suspended time. Deadlines that govern such
 * waits must be computed in this domain, otherwise they expire spuriously the
 * moment the machine resumes (including adjustments by users or the Windows time service).
 * \sa PhQueryWaitTime
 */
VOID PhQueryUnbiasedInterruptTime(
    _Out_ PLARGE_INTEGER UnbiasedInterruptTime
    )
{
#if defined(PHNT_SYSTEM_TIME)

    ULONGLONG unbiasedInterruptTime;

    QueryUnbiasedInterruptTime(&unbiasedInterruptTime);

    UnbiasedInterruptTime->QuadPart = unbiasedInterruptTime;

#else

    LARGE_INTEGER interruptTime;
    ULONGLONG interruptTimeBias;

    // ARM64 builds default to /volatile:iso, where volatile loads have no ordering guarantee
    // and the CPU can reorder them. Without acquire semantics it could read High2Time or LowPart
    // before High1Time, and a torn value could pass the check because a stale High1Time would
    // still match High2Time. The window is rare, but it exists. The kernel writes High2Time,
    // LowPart, then High1Time, so read High1Time, LowPart, then High2Time with acquire ordering. (dmex)

    while (TRUE)
    {
        interruptTime.HighPart = ReadAcquire(&USER_SHARED_DATA->InterruptTime.High1Time);
        interruptTime.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->InterruptTime.LowPart);
        interruptTimeBias = ReadULong64Acquire(&USER_SHARED_DATA->InterruptTimeBias);

        if (interruptTime.HighPart == ReadNoFence(&USER_SHARED_DATA->InterruptTime.High2Time))
            break;

        YieldProcessor();
    }

    UnbiasedInterruptTime->QuadPart = interruptTime.QuadPart - (LONG64)interruptTimeBias;
#endif
}

/**
 * Reads the tick count used for deadlines governing a wait.
 *
 * \return The elapsed time, in 100-nanosecond units, in the same time
 * domain as the wait that it bounds. Scale millisecond bounds into this
 * domain with UInt32x32To64(Milliseconds, PH_TIMEOUT_MS).
 *
 * \remarks There are three distinct time domains, and they are not
 * interchangeable:
 *
 * - Biased time (PhQueryInterruptTime): boot-relative time that includes
 * time spent suspended.
 * - Unbiased time (QueryUnbiasedInterruptTime): time that the system
 * has spent in the working state.
 * - Wall-clock uptime (PhGetSystemUptime).
 *
 * This returns the native 100-nanosecond tick domain rather than
 * milliseconds. The underlying counters already report ticks, so a
 * millisecond-returning wrapper would have to divide by PH_TICKS_PER_MS on
 * every read, discarding the sub-millisecond remainder and leaving each
 * converted read up to one millisecond away from the true value. Returning
 * ticks avoids that conversion altogether: callers compare at the full
 * resolution the counter provides, and rounding occurs only where
 * milliseconds are actually required, in the argument handed to a wait
 * routine.
 *
 * Windows 7 and earlier (Biased Domain): Wait APIs (like NtWaitForSingleObject with relative timeouts)
 * evaluate deadlines against the standard interrupt time, which continues to tick while the system is suspended or sleeping.
 * Thus, PhQueryInterruptTime() (which tracks the biased domain) provides the correct baseline to prevent premature expiration upon resume.
 *
 * Windows 8 and later (Unbiased Domain): To support Connected Standby (Modern Standby), the kernel was updated and relative wait evaluations
 * are paused during sleep states. Wait timeouts now operate strictly in the unbiased domain. If a thread waits for 10 seconds and the machine
 * sleeps for 8, the thread still has 2 seconds remaining upon wake.
 * Thus, PhQueryUnbiasedInterruptTime() (which tracks the unbiased domain) provides the correct baseline to prevent premature expiration upon resume.
 *
 * Exported (rather than inline) so that plugins, which cannot read WindowsVersion, share the same wait domain.
 *
 * Define PHNT_TICKWAIT to use NtGetTickCount64() on Windows 7 and earlier. It tracks the same biased
 * domain but only advances once per clock tick (~15.6 ms by default).
 */
ULONG64 PhQueryWaitTime(
    VOID
    )
{
    LARGE_INTEGER interruptTime;

    if (WindowsVersion < WINDOWS_8)
    {
#if defined(PHNT_TICKWAIT)
        return NtGetTickCount64() * PH_TICKS_PER_MS;
#else
        PhQueryInterruptTime(&interruptTime);
#endif
    }
    else
    {
        PhQueryUnbiasedInterruptTime(&interruptTime);
    }

    return (ULONG64)interruptTime.QuadPart;
}

#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(_M_ARM64)
#define PH_ARM64_QPC_COUNTER_MIDPOINT_BIT 0x100000000ULL

/**
 * Gets the current performance counter using the user-mode QPC bypass.
 */
ULONGLONG PhQueryPerformanceCounterPrecise(
    _In_ UCHAR QpcBypassEnabled,
    _In_ ULONGLONG QpcBias
    )
{
    if (!FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_ENABLED))
    {
        LARGE_INTEGER performanceCounter;

        NtQueryPerformanceCounter(&performanceCounter, NULL);
        return performanceCounter.QuadPart;
    }

    if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_HV_PAGE))
    {
        ULONGLONG currentQpc;
        PSYSTEM_HYPERVISOR_USER_SHARED_DATA hypervisorData;
        ULONG hypervisorTimeUpdateLock;
        ULONGLONG timeStampCounter;

        if (!NT_SUCCESS(PhGetSystemHypervisorSharedPageInformation(&hypervisorData)))
        {
            LARGE_INTEGER performanceCounter = { 0 };

            NtQueryPerformanceCounter(&performanceCounter, NULL);

            return performanceCounter.QuadPart;
        }

        while (TRUE)
        {
            hypervisorTimeUpdateLock = hypervisorData->TimeUpdateLock;

            if (hypervisorTimeUpdateLock == 0)
            {
                LARGE_INTEGER performanceCounter;

                NtQueryPerformanceCounter(&performanceCounter, NULL);
                return performanceCounter.QuadPart;
            }

#if defined(_M_ARM64)
            _InstructionSynchronizationBarrier();
            timeStampCounter = _ReadStatusReg(ARM64_CNTVCT_EL0);

            if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_A73_ERRATA))
            {
                ULONGLONG secondTimeStampCounter;

                _InstructionSynchronizationBarrier();
                secondTimeStampCounter = _ReadStatusReg(ARM64_CNTVCT_EL0);

                if (!FlagOn(timeStampCounter ^ secondTimeStampCounter, PH_ARM64_QPC_COUNTER_MIDPOINT_BIT))
                {
                    timeStampCounter = secondTimeStampCounter;
                }
            }
#else
            if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_RDTSCP))
            {
                unsigned int processorIndex;

                timeStampCounter = __rdtscp(&processorIndex);
            }
            else
            {
                if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_LFENCE))
                    _mm_lfence();
                else if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_MFENCE))
                    _mm_mfence();

                timeStampCounter = __rdtsc();
            }
#endif

#if defined(_M_ARM64)
            currentQpc = QpcBias + *(volatile ULONGLONG*)&hypervisorData->QpcBias +
                UnsignedMultiplyHigh(timeStampCounter, *(volatile ULONGLONG*)&hypervisorData->QpcMultiplier) * (
                    *(volatile ULONGLONG*)&hypervisorData->QpcMultiplierFactor + 1);
#else
            currentQpc = QpcBias + *(volatile ULONGLONG*)&hypervisorData->QpcBias +
                UnsignedMultiplyHigh(timeStampCounter, *(volatile ULONGLONG*)&hypervisorData->QpcMultiplier);
#endif

            if (hypervisorData->TimeUpdateLock == hypervisorTimeUpdateLock)
                return currentQpc;
        }
    }
    else
    {
        ULONGLONG timeStampCounter;

#if defined(_M_ARM64)
        _InstructionSynchronizationBarrier();
        timeStampCounter = _ReadStatusReg(ARM64_CNTVCT_EL0);

        if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_A73_ERRATA))
        {
            ULONGLONG secondTimeStampCounter;

            _InstructionSynchronizationBarrier();
            secondTimeStampCounter = _ReadStatusReg(ARM64_CNTVCT_EL0);

            if (!FlagOn(timeStampCounter ^ secondTimeStampCounter, PH_ARM64_QPC_COUNTER_MIDPOINT_BIT))
            {
                timeStampCounter = secondTimeStampCounter;
            }
        }
#else
        if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_RDTSCP))
        {
            unsigned int processorIndex;

            timeStampCounter = __rdtscp(&processorIndex);
        }
        else
        {
            if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_LFENCE))
                _mm_lfence();
            else if (FlagOn(QpcBypassEnabled, SHARED_GLOBAL_FLAGS_QPC_BYPASS_USE_MFENCE))
                _mm_mfence();

            timeStampCounter = __rdtsc();
        }
#endif

        return QpcBias + timeStampCounter;
    }
}
#endif

/**
 * Retrieves the current value of the performance counter.
 *
 * \param PerformanceCounter A variable which receives the current
 * performance-counter value, in counts.
 * \return TRUE.
 */
static LOGICAL PhpQueryPerformanceCounter(
    _Out_ PLARGE_INTEGER PerformanceCounter
    )
{
#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(_M_ARM64)
    PKUSER_SHARED_DATA sharedData;
    ULONGLONG qpcBias;
    UCHAR qpcBypassEnabled;

    sharedData = USER_SHARED_DATA;
    qpcBypassEnabled = sharedData->QpcBypassEnabled;
    qpcBias = 0;

    if (qpcBypassEnabled & SHARED_GLOBAL_FLAGS_QPC_BYPASS_ENABLED)
    {
        qpcBias = *(volatile ULONGLONG*)&sharedData->QpcBias;
    }

    PerformanceCounter->QuadPart = PhQueryPerformanceCounterPrecise(
        qpcBypassEnabled,
        qpcBias
        );

    return TRUE;
#else
    return RtlQueryPerformanceCounter(PerformanceCounter);
#endif
}

/**
 * Gets the current system time with the highest available precision.
 */
static ULONGLONG PhpGetSystemTimePrecise(
    VOID
    )
{
#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(_M_ARM64)
    PKUSER_SHARED_DATA sharedData;
    ULONGLONG timeUpdateLock;
    ULONGLONG baselineQpc;
    ULONGLONG qpcSystemTimeIncrement;
    ULONGLONG systemTime;
    ULONGLONG currentQpc;
    ULONGLONG qpcDelta;
    UCHAR qpcBypassEnabled;
    UCHAR qpcSystemTimeIncrementShift;

    sharedData = USER_SHARED_DATA;

    while (TRUE)
    {
        timeUpdateLock = ReadULong64Acquire(&sharedData->TimeUpdateLock);

        while (timeUpdateLock & 1)
        {
            YieldProcessor();
            timeUpdateLock = ReadULong64Acquire(&sharedData->TimeUpdateLock);
        }

        // TimeUpdateLock is a sequence lock. Acquire loads keep the snapshot reads
        // ahead of the TimeUpdateLock re-check on ARM64 (/volatile:iso) and compile
        // to plain loads on x64.
        qpcBypassEnabled = ReadUCharAcquire((volatile UCHAR *)&sharedData->QpcBypassEnabled);
        baselineQpc = ReadULong64Acquire(&sharedData->BaselineSystemTimeQpc);
        qpcSystemTimeIncrement = ReadULong64Acquire(&sharedData->QpcSystemTimeIncrement);
        qpcSystemTimeIncrementShift = ReadUCharAcquire(&sharedData->QpcSystemTimeIncrementShift);
        systemTime = ReadULong64Acquire((volatile ULONGLONG *)&sharedData->SystemTime);
        currentQpc = PhQueryPerformanceCounterPrecise(
            qpcBypassEnabled,
            ReadULong64Acquire(&sharedData->QpcBias)
            );

        if (ReadULong64NoFence(&sharedData->TimeUpdateLock) == timeUpdateLock)
            break;

        YieldProcessor();
    }

    if (currentQpc <= baselineQpc)
        return systemTime;

    qpcDelta = currentQpc - baselineQpc - 1;

    if (qpcSystemTimeIncrementShift)
        qpcDelta <<= qpcSystemTimeIncrementShift;

    return systemTime + UnsignedMultiplyHigh(qpcDelta, qpcSystemTimeIncrement);
#else
    return RtlGetSystemTimePrecise();
#endif
}

/**
 * Gets the current interrupt time with the highest available precision.
 *
 * \param PerformanceCounter A variable which receives the performance counter
 * value correlated with the returned interrupt time.
 */
static ULONGLONG PhpGetInterruptTimePrecise(
    _Out_ PLARGE_INTEGER PerformanceCounter
    )
{
#if (defined(_M_X64) && !defined(_M_ARM64EC)) || defined(_M_ARM64)
    PKUSER_SHARED_DATA sharedData;
    ULONGLONG timeUpdateLock;
    ULONGLONG baselineQpc;
    ULONGLONG interruptTime;
    ULONGLONG currentQpc;
    ULONGLONG qpcDelta;
    UCHAR qpcBypassEnabled;
    UCHAR qpcInterruptTimeIncrementShift;
    ULONGLONG qpcInterruptTimeIncrement;

    sharedData = USER_SHARED_DATA;

    while (TRUE)
    {
        timeUpdateLock = ReadULong64Acquire(&sharedData->TimeUpdateLock);

        while (timeUpdateLock & 1)
        {
            YieldProcessor();
            timeUpdateLock = ReadULong64Acquire(&sharedData->TimeUpdateLock);
        }

        // TimeUpdateLock is a sequence lock. Acquire loads keep the snapshot reads
        // ahead of the TimeUpdateLock re-check on ARM64 (/volatile:iso) and compile
        // to plain loads on x64.
        qpcBypassEnabled = ReadUCharAcquire((volatile UCHAR *)&sharedData->QpcBypassEnabled);
        baselineQpc = ReadULong64Acquire(&sharedData->BaselineInterruptTimeQpc);
        qpcInterruptTimeIncrement = ReadULong64Acquire(&sharedData->QpcInterruptTimeIncrement);
        qpcInterruptTimeIncrementShift = ReadUCharAcquire(&sharedData->QpcInterruptTimeIncrementShift);
        interruptTime = ReadULong64Acquire((volatile ULONGLONG *)&sharedData->InterruptTime);
        currentQpc = PhQueryPerformanceCounterPrecise(
            qpcBypassEnabled,
            ReadULong64Acquire(&sharedData->QpcBias)
            );

        if (ReadULong64NoFence(&sharedData->TimeUpdateLock) == timeUpdateLock)
            break;

        YieldProcessor();
    }

    PerformanceCounter->QuadPart = currentQpc;

    if (currentQpc <= baselineQpc)
        return interruptTime;

    qpcDelta = currentQpc - baselineQpc - 1;

    if (qpcInterruptTimeIncrementShift)
        qpcDelta <<= qpcInterruptTimeIncrementShift;

    return interruptTime + UnsignedMultiplyHigh(qpcDelta, qpcInterruptTimeIncrement);
#else
    return RtlGetInterruptTimePrecise((PULARGE_INTEGER)PerformanceCounter);
#endif
}

/**
 * Gets the current system time (UTC).
 *
 * \remarks Use this function instead of NtQuerySystemTime() because no system calls are involved.
 */
VOID PhQuerySystemTime(
    _Out_ PLARGE_INTEGER SystemTime
    )
{
#if defined(PHNT_NATIVE_TIME)

    LARGE_INTEGER systemTime;

    // ARM64 builds default to /volatile:iso, where volatile loads have no ordering guarantee
    // and the CPU can reorder them. Without acquire semantics it could read High2Time or LowPart
    // before High1Time, and a torn value could pass the check because a stale High1Time would
    // still match High2Time. The window is rare, but it exists. The kernel writes High2Time,
    // LowPart, then High1Time, so read High1Time, LowPart, then High2Time with acquire ordering.

    while (TRUE)
    {
        systemTime.HighPart = ReadAcquire(&USER_SHARED_DATA->SystemTime.High1Time);
        systemTime.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->SystemTime.LowPart);

        if (systemTime.HighPart == ReadNoFence(&USER_SHARED_DATA->SystemTime.High2Time))
            break;

        YieldProcessor();
    }

    SystemTime->QuadPart = systemTime.QuadPart;

#elif defined(PHNT_SYSTRM_TIME)

    SYSTEMTIME systemTime;
    FILETIME fileTime;

    GetSystemTime(&systemTime);
    SystemTimeToFileTime(&systemTime, &fileTime);

    SystemTime->LowPart = fileTime.dwLowDateTime;
    SystemTime->HighPart = fileTime.dwHighDateTime;

#else

    LARGE_INTEGER systemTime;

    // ARM64 builds default to /volatile:iso, where volatile loads have no ordering guarantee
    // and the CPU can reorder them. Without acquire semantics it could read High2Time or LowPart
    // before High1Time, and a torn value could pass the check because a stale High1Time would
    // still match High2Time. The window is rare, but it exists. The kernel writes High2Time,
    // LowPart, then High1Time, so read High1Time, LowPart, then High2Time with acquire ordering.

    do
    {
        systemTime.HighPart = ReadAcquire(&USER_SHARED_DATA->SystemTime.High1Time);
        systemTime.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->SystemTime.LowPart);
    } while (systemTime.HighPart != ReadNoFence(&USER_SHARED_DATA->SystemTime.High2Time));

    SystemTime->QuadPart = systemTime.QuadPart;

#endif
}

/**
 * Gets the offset of the current time zone from UTC.
 *
 * \remarks Use this function instead of GetTimeZoneInformation() because no system calls are involved.
 */
NTSTATUS PhQueryTimeZoneBias(
    _Out_ PLARGE_INTEGER TimeZoneBias
    )
{
#if defined(PHNT_NATIVE_TIME)

    LARGE_INTEGER timeZoneBias;

    // ARM64 builds default to /volatile:iso, where volatile loads have no ordering guarantee
    // and the CPU can reorder them. Without acquire semantics it could read High2Time or LowPart
    // before High1Time, and a torn value could pass the check because a stale High1Time would
    // still match High2Time. The window is rare, but it exists. The kernel writes High2Time,
    // LowPart, then High1Time, so read High1Time, LowPart, then High2Time with acquire ordering. (dmex)

    while (TRUE)
    {
        timeZoneBias.HighPart = ReadAcquire(&USER_SHARED_DATA->TimeZoneBias.High1Time);
        timeZoneBias.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->TimeZoneBias.LowPart);

        if (timeZoneBias.HighPart == ReadNoFence(&USER_SHARED_DATA->TimeZoneBias.High2Time))
            break;

        YieldProcessor();
    }

    TimeZoneBias->QuadPart = timeZoneBias.QuadPart;

    return STATUS_SUCCESS;
#elif defined(PHNT_SYSTEM_TIME)
    NTSTATUS status;
    SYSTEM_TIMEOFDAY_INFORMATION timeOfDayInfo = { 0 };

    status = NtQuerySystemInformation(
        SystemTimeOfDayInformation,
        &timeOfDayInfo,
        sizeof(SYSTEM_TIMEOFDAY_INFORMATION),
        NULL
        );

    if (NT_SUCCESS(status))
    {
        TimeZoneBias->QuadPart = timeOfDayInfo.TimeZoneBias.QuadPart;
    }

    return status;
#else

    LARGE_INTEGER timeZoneBias;

    do
    {
        timeZoneBias.HighPart = ReadAcquire(&USER_SHARED_DATA->TimeZoneBias.High1Time);
        timeZoneBias.LowPart = (ULONG)ReadAcquire((volatile LONG*)&USER_SHARED_DATA->TimeZoneBias.LowPart);
    } while (timeZoneBias.HighPart != ReadNoFence(&USER_SHARED_DATA->TimeZoneBias.High2Time));

    TimeZoneBias->QuadPart = timeZoneBias.QuadPart;

    return STATUS_SUCCESS;
#endif
}

/**
 * Converts system time to local time.
 *
 * \param SystemTime A UTC time value.
 * \param LocalTime A variable which receives the local time value. This may be the same variable as
 * \a SystemTime.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use this function instead of RtlSystemTimeToLocalTime() because no system calls are
 * involved.
 */
NTSTATUS PhSystemTimeToLocalTime(
    _In_ PLARGE_INTEGER SystemTime,
    _Out_ PLARGE_INTEGER LocalTime
    )
{
#if defined(PHNT_NATIVE_TIME)
    NTSTATUS status;
    LARGE_INTEGER timeZoneBias;

    status = PhQueryTimeZoneBias(&timeZoneBias);

    if (NT_SUCCESS(status))
    {
        LocalTime->QuadPart = SystemTime->QuadPart - timeZoneBias.QuadPart;
    }

    return status;
#else
    return RtlSystemTimeToLocalTime(SystemTime, LocalTime);
#endif
}

/**
 * Converts local time to system time.
 *
 * \param LocalTime A local time value.
 * \param SystemTime A variable which receives the UTC time value. This may be the same variable as
 * \a LocalTime.
 * \return NTSTATUS Successful or errant status.
 * \remarks Use this function instead of RtlLocalTimeToSystemTime() because no system calls are
 * involved.
 */
NTSTATUS PhLocalTimeToSystemTime(
    _In_ PLARGE_INTEGER LocalTime,
    _Out_ PLARGE_INTEGER SystemTime
    )
{
#if defined(PHNT_NATIVE_TIME)
    NTSTATUS status;
    LARGE_INTEGER timeZoneBias;

    status = PhQueryTimeZoneBias(&timeZoneBias);

    if (NT_SUCCESS(status))
    {
        SystemTime->QuadPart = LocalTime->QuadPart + timeZoneBias.QuadPart;
    }

    return status;
#else
    return RtlLocalTimeToSystemTime(LocalTime, SystemTime);
#endif
}

/**
 * Converts a system time value to the number of seconds elapsed since January 1, 1980 (the DOS epoch).
 *
 * \param Time Pointer to a LARGE_INTEGER representing the system time (in 100-nanosecond intervals since January 1, 1601 UTC).
 * \param ElapsedSeconds Pointer to a ULONG that receives the number of seconds since January 1, 1980.
 * \return TRUE if the conversion was successful and the result fits in a ULONG; FALSE otherwise.
 */
BOOLEAN PhTimeToSecondsSince1980(
    _In_ PLARGE_INTEGER Time,
    _Out_ PULONG ElapsedSeconds
    )
{
#if defined(PHNT_NATIVE_TIME)
    LARGE_INTEGER time;

    time.QuadPart = Time->QuadPart - (SecondsToStartOf1980 * PH_TICKS_PER_SEC);
    time.QuadPart /= PH_TICKS_PER_SEC;

    if (time.HighPart)
    {
        *ElapsedSeconds = 0;
        return FALSE;
    }

    *ElapsedSeconds = time.LowPart;
    return TRUE;
#else
    return RtlTimeToSecondsSince1980(Time, ElapsedSeconds);
#endif
}

/**
 * Converts a system time value to the number of seconds elapsed since January 1, 1970 (the Unix epoch).
 *
 * \param Time Pointer to a LARGE_INTEGER representing the system time (in 100-nanosecond intervals since January 1, 1601 UTC).
 * \param ElapsedSeconds Pointer to a ULONG that receives the number of seconds since January 1, 1970.
 * \return TRUE if the conversion was successful and the result fits in a ULONG; FALSE otherwise.
 */
BOOLEAN PhTimeToSecondsSince1970(
    _In_ PLARGE_INTEGER Time,
    _Out_ PULONG ElapsedSeconds
    )
{
#if defined(PHNT_NATIVE_TIME)
    LARGE_INTEGER time;

    time.QuadPart = Time->QuadPart - (SecondsToStartOf1970 * PH_TICKS_PER_SEC);
    time.QuadPart /= PH_TICKS_PER_SEC;

    if (time.HighPart)
    {
        *ElapsedSeconds = 0;
        return FALSE;
    }

    *ElapsedSeconds = time.LowPart;
    return TRUE;
#else
    return RtlTimeToSecondsSince1970(Time, ElapsedSeconds);
#endif
}

/**
 * Converts the number of seconds elapsed since 1980 to a system time value.
 *
 * \param ElapsedSeconds The number of seconds since January 1, 1980.
 * \param Time Pointer to a LARGE_INTEGER that receives the converted time value.
 */
VOID PhSecondsSince1980ToTime(
    _In_ ULONG ElapsedSeconds,
    _Out_ PLARGE_INTEGER Time
    )
{
#if defined(PHNT_NATIVE_TIME)
    Time->QuadPart = PH_TICKS_PER_SEC * (SecondsToStartOf1980 + ElapsedSeconds);
#else
    RtlSecondsSince1980ToTime(ElapsedSeconds, Time);
#endif
}

/**
 * Converts the number of seconds elapsed since January 1, 1970 (the Unix epoch)
 * to a Windows FILETIME-compatible 64-bit time value.
 *
 * \param ElapsedSeconds The number of seconds since January 1, 1970.
 * \param Time Pointer to a LARGE_INTEGER that receives the converted time value.
 */
VOID PhSecondsSince1970ToTime(
    _In_ ULONG ElapsedSeconds,
    _Out_ PLARGE_INTEGER Time
    )
{
#if defined(PHNT_NATIVE_TIME)
    Time->QuadPart = PH_TICKS_PER_SEC * (SecondsToStartOf1970 + ElapsedSeconds);
#else
    RtlSecondsSince1970ToTime(ElapsedSeconds, Time);
#endif
}

/**
 * Allocates a block of memory.
 *
 * \param Size The number of bytes to allocate.
 * \return A pointer to the allocated block of memory.
 * \remarks If the function fails to allocate the block of memory, it raises an exception. The block
 * is guaranteed to be aligned at MEMORY_ALLOCATION_ALIGNMENT bytes.
 */
_Use_decl_annotations_
PVOID PhAllocate(
    _In_ SIZE_T Size
    )
{
    assert(Size > 0 && Size < PH_LARGE_BUFFER_SIZE);
#if defined(DEBUG)
    return malloc(Size);
#else
    return RtlAllocateHeap(PhHeapHandle, HEAP_GENERATE_EXCEPTIONS, Size);
#endif
}

/**
 * Allocates a block of memory.
 *
 * \param Size The number of bytes to allocate.
 * \return A pointer to the allocated block of memory,
 * or NULL if the block could not be allocated.
 */
_Use_decl_annotations_
PVOID PhAllocateSafe(
    _In_ SIZE_T Size
    )
{
    assert(Size > 0 && Size < PH_LARGE_BUFFER_SIZE);
#if defined(DEBUG)
    return malloc(Size);
#else
    return RtlAllocateHeap(PhHeapHandle, 0, Size);
#endif
}

/**
 * Allocates a block of memory.
 *
 * \param Size The number of bytes to allocate.
 * \param Flags Flags controlling the allocation.
 * \return A pointer to the allocated block of memory,
 * or NULL if the block could not be allocated.
 */
_Use_decl_annotations_
PVOID PhAllocateExSafe(
    _In_ SIZE_T Size,
    _In_ ULONG Flags
    )
{
    assert(Size > 0 && Size < PH_LARGE_BUFFER_SIZE);
#if defined(DEBUG)
    return FlagOn(Flags, HEAP_ZERO_MEMORY) ? calloc(1, Size) : malloc(Size);
#else
    return RtlAllocateHeap(PhHeapHandle, Flags, Size);
#endif
}

/**
 * Allocates a zero-initialized block of memory.
 *
 * \param Size The number of bytes to allocate.
 * \param Buffer A variable which receives a pointer to the allocated block of memory.
 * \return STATUS_SUCCESS, or STATUS_NO_MEMORY if the block could not be allocated.
 */
_Use_decl_annotations_
NTSTATUS PhAllocateHeap(
    _In_ SIZE_T Size,
    _Outptr_result_bytebuffer_(Size) PVOID* Buffer
    )
{
    PVOID buffer;

    if (buffer = PhAllocateExSafe(Size, HEAP_ZERO_MEMORY))
    {
        *Buffer = buffer;
        return STATUS_SUCCESS;
    }

    return STATUS_NO_MEMORY;
}

/**
 * Frees a block of memory allocated with PhAllocate().
 *
 * \param Memory A pointer to a block of memory.
 */
_Use_decl_annotations_
VOID PhFree(
    _In_opt_ _Frees_ptr_opt_ _Post_invalid_ PVOID Memory
    )
{
#if defined(DEBUG)
    free(Memory);
#else
    RtlFreeHeap(PhHeapHandle, 0, Memory);
#endif
}

/**
 * Re-allocates a block of memory originally allocated with PhAllocate().
 *
 * \param Memory A pointer to a block of memory.
 * \param Size The new size of the memory block, in bytes.
 * \return A pointer to the new block of memory. The existing contents of the memory block are
 * copied to the new block.
 * \remarks If the function fails to allocate the block of memory, it raises an exception.
 */
_Use_decl_annotations_
PVOID PhReAllocate(
    _In_opt_ _Frees_ptr_opt_ PVOID Memory,
    _In_ SIZE_T Size
    )
{
    assert(Size > 0);
#if defined(DEBUG)
    return realloc(Memory, Size);
#else
    if (Size == 0)
    {
        if (Memory)
            PhFree(Memory);
        return NULL;
    }
    if (Memory)
    {
        return RtlReAllocateHeap(PhHeapHandle, HEAP_GENERATE_EXCEPTIONS, Memory, Size);
    }

    return RtlAllocateHeap(PhHeapHandle, HEAP_GENERATE_EXCEPTIONS, Size);
#endif
}

/**
 * Re-allocates a block of memory originally allocated with PhAllocate().
 *
 * \param Memory A pointer to a block of memory.
 * \param Size The new size of the memory block, in bytes.
 * \return A pointer to the new block of memory, or NULL if the block could not be allocated. The
 * existing contents of the memory block are copied to the new block.
 */
_Use_decl_annotations_
PVOID PhReAllocateSafe(
    _In_opt_ _Frees_ptr_opt_ PVOID Memory,
    _In_ SIZE_T Size
    )
{
    assert(Size > 0 && Size < PH_LARGE_BUFFER_SIZE);
#if defined(DEBUG)
    return realloc(Memory, Size);
#else
    if (Size == 0)
    {
        if (Memory)
            PhFree(Memory);
        return NULL;
    }
    if (Memory)
    {
        return RtlReAllocateHeap(PhHeapHandle, 0, Memory, Size);
    }

    return RtlAllocateHeap(PhHeapHandle, 0, Size);
#endif
}

/**
 * Re-allocates a block of memory.
 *
 * \param Memory A pointer to a block of memory.
 * \param Size The new size of the memory block, in bytes.
 * \param Flags Flags controlling the allocation. If HEAP_ZERO_MEMORY is specified, any
 * additional memory beyond the size of the original block is zeroed.
 * \return A pointer to the new block of memory, or NULL if the block could not be allocated. The
 * existing contents of the memory block are copied to the new block.
 */
_Use_decl_annotations_
PVOID PhReAllocateExSafe(
    _In_opt_ _Frees_ptr_opt_ PVOID Memory,
    _In_ SIZE_T Size,
    _In_ ULONG Flags
    )
{
    assert(Size > 0 && Size < PH_LARGE_BUFFER_SIZE);
#if defined(DEBUG)
    if (FlagOn(Flags, HEAP_ZERO_MEMORY))
    {
        SIZE_T oldSize;
        PVOID buffer;

        if (!Memory)
            return calloc(1, Size);

        oldSize = _msize(Memory);

        if (buffer = realloc(Memory, Size))
        {
            if (Size > oldSize)
                memset(PTR_ADD_OFFSET(buffer, oldSize), 0, Size - oldSize);
        }

        return buffer;
    }

    return realloc(Memory, Size);
#else
    if (Size == 0)
    {
        if (Memory)
            PhFree(Memory);
        return NULL;
    }
    if (Memory)
    {
        return RtlReAllocateHeap(PhHeapHandle, Flags, Memory, Size);
    }

    return RtlAllocateHeap(PhHeapHandle, Flags, Size);
#endif
}

/**
 * Retrieves the size of a block of memory allocated by PhAllocate().
 *
 * \param Memory A pointer to the block of memory.
 * \return The size of the block of memory, in bytes.
 */
_Use_decl_annotations_
SIZE_T PhSizeHeap(
    _In_ PVOID Memory
    )
{
#if defined(DEBUG)
    return _msize(Memory);
#else
    return RtlSizeHeap(PhHeapHandle, 0, Memory);
#endif
}

/**
 * Allocates pages of memory.
 *
 * \param Size The number of bytes to allocate. The number of pages allocated will be large enough
 * to contain \a Size bytes.
 * \param NewSize The number of bytes actually allocated. This is \a Size rounded up to the next
 * multiple of PAGE_SIZE.
 * \return A pointer to the allocated block of memory, or NULL if the block could not be allocated.
 */
_Use_decl_annotations_
PVOID PhAllocatePage(
    _In_ SIZE_T Size,
    _Out_opt_ PSIZE_T NewSize
    )
{
    PVOID baseAddress;
    SIZE_T regionSize;

    baseAddress = NULL;
    regionSize = Size;

    if (NT_SUCCESS(NtAllocateVirtualMemory(
        NtCurrentProcess(),
        &baseAddress,
        0,
        &regionSize,
        MEM_COMMIT,
        PAGE_READWRITE
        )))
    {
        if (NewSize)
            *NewSize = regionSize;

        return baseAddress;
    }
    else
    {
        return NULL;
    }
}

/**
 * Frees pages of memory allocated with PhAllocatePage().
 *
 * \param Memory A pointer to a block of memory.
 */
VOID PhFreePage(
    _In_opt_ _Frees_ptr_opt_ _Post_invalid_ PVOID Memory
    )
{
    PhFreeVirtualMemory(NtCurrentProcess(), Memory, MEM_RELEASE);
}

/**
 * Allocates pages of memory.
 *
 * \param Size The number of bytes to allocate. The number of pages allocated will be large enough to contain \a Size bytes.
 * \param Alignment The alignment value, which must be an integer power of 2.
 * \return A pointer to the allocated block of memory, or NULL if the block could not be allocated.
 */
_Use_decl_annotations_
PVOID PhAllocatePageAligned(
    _In_ SIZE_T Size,
    _In_ SIZE_T Alignment
    )
{
    return _aligned_malloc(Size, Alignment);

    //NTSTATUS status;
    //PVOID baseAddress = NULL;
    //MEM_EXTENDED_PARAMETER extended[1];
    //MEM_ADDRESS_REQUIREMENTS requirements;
    //
    //memset(&requirements, 0, sizeof(MEM_ADDRESS_REQUIREMENTS));
    ////requirements.HighestEndingAddress = (PVOID)(ULONG_PTR)0x7fffffff; // Below 2GB
    //requirements.Alignment = Alignment;
    //
    //memset(extended, 0, sizeof(extended));
    //extended[0].Type = MemExtendedParameterAddressRequirements;
    //extended[0].Pointer = &requirements;
    //
    //status = NtAllocateVirtualMemoryEx(
    //    NtCurrentProcess(),
    //    &baseAddress,
    //    &Size,
    //    MEM_RESERVE | MEM_COMMIT,
    //    PAGE_READWRITE,
    //    extended,
    //    RTL_NUMBER_OF(extended)
    //    );
    //
    //if (NT_SUCCESS(status))
    //{
    //    if (NewSize)
    //        *NewSize = Size;
    //    if (BaseAddress)
    //        *BaseAddress = baseAddress;
    //}
    //
    //return status;
}

/**
 * Frees pages of memory allocated with PhAllocatePageAligned().
 *
 * \param Memory A pointer to a block of memory.
 */
VOID PhFreePageAligned(
    _In_opt_ _Frees_ptr_opt_ _Post_invalid_ PVOID Memory
    )
{
    _aligned_free(Memory);
}

/**
 * Reserves, commits, or both, a region of pages within the user-mode virtual address space of a specified process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress The pointer that specifies a desired starting address for the region of pages that you want to allocate.
 * If you are reserving memory, the function rounds this address down to the nearest multiple of the allocation granularity.
 * If you are committing memory that is already reserved, the function rounds this address down to the nearest page boundary.
 * \param AllocationSize The size of the region of memory to allocate, in bytes. If BaseAddress is NULL, the function rounds Size up to the next page boundary.
 * \param AllocationType The type of memory allocation.
 * \param Protection The type of memory protection.
 * \return Successful or errant status.
 */
NTSTATUS PhAllocateVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _Outptr_result_bytebuffer_(AllocationSize) PVOID* BaseAddress,
    _In_ SIZE_T AllocationSize,
    _In_ ULONG AllocationType,
    _In_ ULONG Protection
    )
{
    NTSTATUS status;
    PVOID baseAddress = NULL;
    SIZE_T allocationSize = AllocationSize;

    status = NtAllocateVirtualMemory(
        ProcessHandle,
        &baseAddress,
        0,
        &allocationSize,
        AllocationType,
        Protection
        );

    if (NT_SUCCESS(status))
    {
        *BaseAddress = baseAddress;
    }

    return status;
}

/**
 * Releases, decommits, or both releases and decommits, a region of pages within the virtual address space of a specified process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress The pointer that specifies a desired starting address for the region of pages that you want to free.
 * \param FreeType A bitmask containing flags that describe the type of free operation.
 * \return Successful or errant status.
 */
NTSTATUS PhFreeVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ ULONG FreeType
    )
{
    NTSTATUS status;
    PVOID regionAddress = BaseAddress;
    SIZE_T regionSize = 0;

    status = NtFreeVirtualMemory(
        ProcessHandle,
        &regionAddress,
        &regionSize,
        FreeType
        );

    //if (status == STATUS_INVALID_PAGE_PROTECTION)
    //{
    //    if (RtlFlushSecureMemoryCache(regionAddress, regionSize))
    //    {
    //        status = NtFreeVirtualMemory(
    //            ProcessHandle,
    //            &regionAddress,
    //            &regionSize,
    //            FreeType
    //            );
    //    }
    //}

    return status;
}

/**
 * Changes the protection of a region of virtual memory in a process.
 *
 * \param ProcessHandle A handle to the process.
 * \param BaseAddress The base address of the region.
 * \param RegionSize The size of the region, in bytes.
 * \param NewProtection The new page protection.
 * \param OldProtection A variable which receives the previous page protection.
 * \return Successful or errant status.
 */
NTSTATUS PhProtectVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_ PVOID BaseAddress,
    _In_ SIZE_T RegionSize,
    _In_ ULONG NewProtection,
    _Out_opt_ PULONG OldProtection
    )
{
    NTSTATUS status;
    PVOID regionAddress = BaseAddress;
    SIZE_T regionSize = RegionSize;
    ULONG oldProtection = 0;

    status = NtProtectVirtualMemory(
        ProcessHandle,
        &regionAddress,
        &regionSize,
        NewProtection,
        &oldProtection
        );

    if (OldProtection)
    {
        *OldProtection = oldProtection;
    }

    //if (status == STATUS_INVALID_PAGE_PROTECTION)
    //{
    //    if (RtlFlushSecureMemoryCache(regionAddress, regionSize))
    //    {
    //        status = NtProtectVirtualMemory(
    //            ProcessHandle,
    //            &regionAddress,
    //            &regionSize,
    //            NewProtection,
    //            &oldProtection
    //            );
    //
    //        if (NT_SUCCESS(status) && OldProtection)
    //        {
    //            *OldProtection = oldProtection;
    //            return STATUS_SUCCESS;
    //        }
    //    }
    //}

    return status;
}

/**
 * Reads virtual memory from a specified process.
 *
 * \param ProcessHandle Handle to the process from which the memory is to be read.
 * \param BaseAddress Optional pointer to the base address in the specified process from which to read.
 * \param Buffer Pointer to a buffer that receives the contents from the address space of the specified process.
 * \param BufferSize Size of the buffer, in bytes.
 * \param NumberOfBytesRead Optional pointer to a variable that receives the number of bytes read into the buffer.
 * \return Successful or errant status.
 */
NTSTATUS PhReadVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _Out_writes_bytes_(BufferSize) PVOID Buffer,
    _In_ SIZE_T BufferSize,
    _Out_opt_ PSIZE_T NumberOfBytesRead
    )
{
    NTSTATUS status;
    SIZE_T numberOfBytesRead;

    if (ProcessHandle == NtCurrentProcess())
    {
        RtlMoveMemory(Buffer, BaseAddress, BufferSize);
        if (NumberOfBytesRead)
            *NumberOfBytesRead = BufferSize;
        return STATUS_SUCCESS;
    }

    numberOfBytesRead = 0;
    status = NtReadVirtualMemory(
        ProcessHandle,
        BaseAddress,
        Buffer,
        BufferSize,
        &numberOfBytesRead
        );

    if (NT_SUCCESS(status))
    {
        assert(BufferSize == numberOfBytesRead);
    }

    if (NumberOfBytesRead)
    {
        *NumberOfBytesRead = numberOfBytesRead;
    }

    return status;
}

/**
 * Writes virtual memory to the specified process.
 *
 * \param ProcessHandle Handle to the process from which the memory is to be written.
 * \param BaseAddress Optional pointer to the base address in the specified process from which to write.
 * \param Buffer Pointer to a buffer that receives the contents from the address space of the specified process.
 * \param NumberOfBytesToWrite The number of bytes to be written to the specified process.
 * \param NumberOfBytesWritten A pointer to a variable that receives the number of bytes transferred into the specified buffer.
 * \return Successful or errant status.
 */
NTSTATUS PhWriteVirtualMemory(
    _In_ HANDLE ProcessHandle,
    _In_opt_ PVOID BaseAddress,
    _In_reads_bytes_(NumberOfBytesToWrite) PVOID Buffer,
    _In_ SIZE_T NumberOfBytesToWrite,
    _Out_opt_ PSIZE_T NumberOfBytesWritten
    )
{
    NTSTATUS status;
    SIZE_T numberOfBytesWritten;

    numberOfBytesWritten = 0;
    status = NtWriteVirtualMemory(
        ProcessHandle,
        BaseAddress,
        Buffer,
        NumberOfBytesToWrite,
        &numberOfBytesWritten
        );

    if (NT_SUCCESS(status))
    {
        assert(NumberOfBytesToWrite == numberOfBytesWritten);
    }

    if (NumberOfBytesWritten)
    {
        *NumberOfBytesWritten = numberOfBytesWritten;
    }

    return status;
}

/**
 * Creates an array object.
 *
 * \param Array An array object.
 * \param ItemSize The size of each item, in bytes.
 * \param InitialCapacity The number of elements to allocate storage for, initially.
 */
VOID PhInitializeArray(
    _Out_ PPH_ARRAY Array,
    _In_ SIZE_T ItemSize,
    _In_ SIZE_T InitialCapacity
    )
{
    SIZE_T size;

    // Initial capacity of 0 is not allowed.
    if (InitialCapacity == 0)
        InitialCapacity = 1;

    if (!NT_SUCCESS(RtlSIZETMult(InitialCapacity, ItemSize, &size)))
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

    Array->Count = 0;
    Array->AllocatedCount = InitialCapacity;
    Array->ItemSize = ItemSize;
    Array->Items = PhAllocate(size);
}

/**
 * Frees resources used by an array object.
 *
 * \param Array An array object.
 */
VOID PhDeleteArray(
    _Inout_ PPH_ARRAY Array
    )
{
    PhFree(Array->Items);
}

/**
 * Resizes an array.
 *
 * \param Array An array object.
 * \param NewCapacity The new required number of elements for which storage has been reserved. This
 * must not be smaller than the current number of items in the array.
 */
VOID PhResizeArray(
    _Inout_ PPH_ARRAY Array,
    _In_ SIZE_T NewCapacity
    )
{
    SIZE_T size;

    if (Array->Count > NewCapacity)
        PhRaiseStatus(STATUS_INVALID_PARAMETER_2);

    if (!NT_SUCCESS(RtlSIZETMult(NewCapacity, Array->ItemSize, &size)))
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

    Array->AllocatedCount = NewCapacity;
    Array->Items = PhReAllocate(Array->Items, size);
}

/**
 * Adds an item to an array.
 *
 * \param Array An array object.
 * \param Item The item to add.
 */
VOID PhAddItemArray(
    _Inout_ PPH_ARRAY Array,
    _In_ PVOID Item
    )
{
    // See if we need to resize the list.
    if (Array->Count == Array->AllocatedCount)
    {
        Array->AllocatedCount *= 2;
        Array->Items = PhReAllocate(Array->Items, Array->AllocatedCount * Array->ItemSize);
    }

    memcpy(PhItemArray(Array, Array->Count), Item, Array->ItemSize);
    Array->Count++;
}

/**
 * Adds items to an array.
 *
 * \param Array An array object.
 * \param Items An array containing the items to add.
 * \param Count The number of items to add.
 */
VOID PhAddItemsArray(
    _Inout_ PPH_ARRAY Array,
    _In_ PVOID Items,
    _In_ SIZE_T Count
    )
{
    SIZE_T requiredCount;

    if (!NT_SUCCESS(RtlSizeTAdd(Array->Count, Count, &requiredCount)))
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

    // See if we need to resize the list.
    if (Array->AllocatedCount < requiredCount)
    {
        Array->AllocatedCount *= 2;

        if (Array->AllocatedCount < Array->Count + Count)
            Array->AllocatedCount = Array->Count + Count;

        Array->Items = PhReAllocate(Array->Items, Array->AllocatedCount * Array->ItemSize);
    }

    memcpy(
        PhItemArray(Array, Array->Count),
        Items,
        Count * Array->ItemSize
        );
    Array->Count += Count;
}

/**
 * Clears an array.
 *
 * \param Array An array object.
 */
VOID PhClearArray(
    _Inout_ PPH_ARRAY Array
    )
{
    Array->Count = 0;
}

/**
 * Removes an item from an array.
 *
 * \param Array An array object.
 * \param Index The index of the item.
 */
VOID PhRemoveItemArray(
    _Inout_ PPH_ARRAY Array,
    _In_ SIZE_T Index
    )
{
    PhRemoveItemsArray(Array, Index, 1);
}

/**
 * Removes items from an array.
 *
 * \param Array An array object.
 * \param StartIndex The index at which to begin removing items.
 * \param Count The number of items to remove.
 */
VOID PhRemoveItemsArray(
    _Inout_ PPH_ARRAY Array,
    _In_ SIZE_T StartIndex,
    _In_ SIZE_T Count
    )
{
    // Shift the items after the items forward.
    memmove(
        PhItemArray(Array, StartIndex),
        PhItemArray(Array, StartIndex + Count),
        (Array->Count - StartIndex - Count) * Array->ItemSize
        );
    Array->Count -= Count;
}

/**
 * Creates a list object.
 *
 * \param InitialCapacity The number of elements to allocate storage for, initially.
 */
PPH_LIST PhCreateList(
    _In_ ULONG InitialCapacity
    )
{
    PPH_LIST list;
    SIZE_T size;

    list = PhCreateObject(sizeof(PH_LIST), PhListType);

    // Initial capacity of 0 is not allowed.
    if (InitialCapacity == 0)
        InitialCapacity = 1;

    if (!NT_SUCCESS(RtlSIZETMult(InitialCapacity, sizeof(PVOID), &size)))
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

    list->Count = 0;
    list->AllocatedCount = InitialCapacity;
    list->Items = PhAllocate(size);

    return list;
}

/**
 * Frees the storage of a list object when the object is deleted.
 *
 * \param Object The list object.
 * \param Flags Object deletion flags.
 */
_Use_decl_annotations_
VOID PhpListDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_LIST list = (PPH_LIST)Object;

    PhFree(list->Items);
}

/**
 * Resizes a list.
 *
 * \param List A list object.
 * \param NewCapacity The new required number of elements for which storage has been reserved. This
 * must not be smaller than the current number of items in the list.
 */
VOID PhResizeList(
    _Inout_ PPH_LIST List,
    _In_ ULONG NewCapacity
    )
{
    if (List->Count > NewCapacity)
        PhRaiseStatus(STATUS_INVALID_PARAMETER_2);

    List->AllocatedCount = NewCapacity;
    List->Items = PhReAllocate(List->Items, List->AllocatedCount * sizeof(PVOID));
}

/**
 * Adds an item to a list.
 *
 * \param List A list object.
 * \param Item The item to add.
 */
VOID PhAddItemList(
    _Inout_ PPH_LIST List,
    _In_ PVOID Item
    )
{
    // See if we need to resize the list.
    if (List->Count == List->AllocatedCount)
    {
        List->AllocatedCount *= 2;
        List->Items = PhReAllocate(List->Items, List->AllocatedCount * sizeof(PVOID));
    }

    List->Items[List->Count++] = Item;
}

/**
 * Adds items to a list.
 *
 * \param List A list object.
 * \param Items An array containing the items to add.
 * \param Count The number of items to add.
 */
VOID PhAddItemsList(
    _Inout_ PPH_LIST List,
    _In_ PVOID *Items,
    _In_ ULONG Count
    )
{
    // See if we need to resize the list.
    if (List->AllocatedCount < List->Count + Count)
    {
        List->AllocatedCount *= 2;

        if (List->AllocatedCount < List->Count + Count)
            List->AllocatedCount = List->Count + Count;

        List->Items = PhReAllocate(List->Items, List->AllocatedCount * sizeof(PVOID));
    }

    memcpy(
        &List->Items[List->Count],
        Items,
        Count * sizeof(PVOID)
        );
    List->Count += Count;
}

/**
 * Clears a list.
 *
 * \param List A list object.
 */
VOID PhClearList(
    _Inout_ PPH_LIST List
    )
{
    List->Count = 0;
}

/**
 * Locates an item in a list.
 *
 * \param List A list object.
 * \param Item The item to search for.
 *
 * \return The index of the item. If the
 * item was not found, -1 is returned.
 */
_Use_decl_annotations_
ULONG PhFindItemList(
    _In_ PPH_LIST List,
    _In_ PVOID Item
    )
{
    for (ULONG i = 0; i < List->Count; i++)
    {
        if (List->Items[i] == Item)
            return i;
    }

    return ULONG_MAX;
}

/**
 * Inserts an item into a list.
 *
 * \param List A list object.
 * \param Index The index at which to insert the item.
 * \param Item The item to add.
 */
VOID PhInsertItemList(
    _Inout_ PPH_LIST List,
    _In_ ULONG Index,
    _In_ PVOID Item
    )
{
    PhInsertItemsList(List, Index, &Item, 1);
}

/**
 * Inserts items into a list.
 *
 * \param List A list object.
 * \param Index The index at which to insert the items.
 * \param Items An array containing the items to add.
 * \param Count The number of items to add.
 */
VOID PhInsertItemsList(
    _Inout_ PPH_LIST List,
    _In_ ULONG Index,
    _In_ PVOID *Items,
    _In_ ULONG Count
    )
{
    // See if we need to resize the list.
    if (List->AllocatedCount < List->Count + Count)
    {
        List->AllocatedCount *= 2;

        if (List->AllocatedCount < List->Count + Count)
            List->AllocatedCount = List->Count + Count;

        List->Items = PhReAllocate(List->Items, List->AllocatedCount * sizeof(PVOID));
    }

    if (Index < List->Count)
    {
        // Shift the existing items backward.
        memmove(
            &List->Items[Index + Count],
            &List->Items[Index],
            (List->Count - Index) * sizeof(PVOID)
            );
    }

    // Copy the new items into the list.
    memcpy(
        &List->Items[Index],
        Items,
        Count * sizeof(PVOID)
        );

    List->Count += Count;
}

/**
 * Removes an item from a list.
 *
 * \param List A list object.
 * \param Index The index of the item.
 */
VOID PhRemoveItemList(
    _Inout_ PPH_LIST List,
    _In_ ULONG Index
    )
{
    PhRemoveItemsList(List, Index, 1);
}

/**
 * Removes items from a list.
 *
 * \param List A list object.
 * \param StartIndex The index at which to begin removing items.
 * \param Count The number of items to remove.
 */
VOID PhRemoveItemsList(
    _Inout_ PPH_LIST List,
    _In_ ULONG StartIndex,
    _In_ ULONG Count
    )
{
    // Shift the items after the items forward.
    memmove(
        &List->Items[StartIndex],
        &List->Items[StartIndex + Count],
        (List->Count - StartIndex - Count) * sizeof(PVOID)
        );
    List->Count -= Count;
}

/**
 * Creates a pointer list object.
 *
 * \param InitialCapacity The number of elements to allocate storage for initially.
 */
PPH_POINTER_LIST PhCreatePointerList(
    _In_ ULONG InitialCapacity
    )
{
    PPH_POINTER_LIST pointerList;
    SIZE_T size;

    pointerList = PhCreateObject(sizeof(PH_POINTER_LIST), PhPointerListType);

    // Initial capacity of 0 is not allowed.
    if (InitialCapacity == 0)
        InitialCapacity = 1;

    if (!NT_SUCCESS(RtlSIZETMult(InitialCapacity, sizeof(PVOID), &size)))
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

    pointerList->Count = 0;
    pointerList->AllocatedCount = InitialCapacity;
    pointerList->FreeEntry = ULONG_MAX;
    pointerList->NextEntry = 0;
    pointerList->Items = PhAllocate(size);

    return pointerList;
}

/**
 * Frees the storage of a pointer list object when the object is deleted.
 *
 * \param Object The pointer list object.
 * \param Flags Object deletion flags.
 */
_Use_decl_annotations_
VOID NTAPI PhpPointerListDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_POINTER_LIST pointerList = (PPH_POINTER_LIST)Object;

    PhFree(pointerList->Items);
}

/**
 * Decodes an index stored in a free entry.
 */
FORCEINLINE ULONG PhpDecodePointerListIndex(
    _In_ PVOID Index
    )
{
    // At least with Microsoft's compiler, shift right on a signed value preserves the sign. This is
    // important because we want decode(encode(-1)) = ((-1 << 1) | 1) >> 1 = -1.
    return (ULONG)((LONG_PTR)Index >> 1);
}

/**
 * Encodes an index for storage in a free entry.
 */
FORCEINLINE PVOID PhpEncodePointerListIndex(
    _In_ ULONG Index
    )
{
    return (PVOID)(((ULONG_PTR)Index << 1) | 0x1);
}

/**
 * Converts a pointer list index to a handle.
 *
 * \param Index The index.
 * \return The handle. Handles are offset by one so that NULL indicates an invalid index.
 */
FORCEINLINE HANDLE PhpPointerListIndexToHandle(
    _In_ ULONG Index
    )
{
    // Add one to allow NULL handles to indicate failure/an invalid index.
    return UlongToHandle(Index + 1);
}

/**
 * Converts a pointer list handle to an index.
 *
 * \param Handle The handle.
 * \return The index.
 */
FORCEINLINE ULONG PhpPointerListHandleToIndex(
    _In_ HANDLE Handle
    )
{
    return HandleToUlong(Handle) - 1;
}

/**
 * Adds a pointer to a pointer list.
 *
 * \param PointerList A pointer list object.
 * \param Pointer The pointer to add. The pointer must be at least 2 byte aligned.
 * \return A handle to the pointer, valid until the pointer is removed from the pointer list.
 */
HANDLE PhAddItemPointerList(
    _Inout_ PPH_POINTER_LIST PointerList,
    _In_ PVOID Pointer
    )
{
    ULONG index;

    assert(PH_IS_LIST_POINTER_VALID(Pointer));

    // Use a free entry if possible.
    if (PointerList->FreeEntry != ULONG_MAX)
    {
        PVOID oldPointer;

        index = PointerList->FreeEntry;
        oldPointer = PointerList->Items[index];
        PointerList->Items[index] = Pointer;
        PointerList->FreeEntry = PhpDecodePointerListIndex(oldPointer);
    }
    else
    {
        // Use the next entry.
        if (PointerList->NextEntry == PointerList->AllocatedCount)
        {
            PointerList->AllocatedCount *= 2;
            PointerList->Items = PhReAllocate(PointerList->Items, PointerList->AllocatedCount * sizeof(PVOID));
        }

        index = PointerList->NextEntry++;
        PointerList->Items[index] = Pointer;
    }

    PointerList->Count++;

    return PhpPointerListIndexToHandle(index);
}

/**
 * Enumerates the next pointer in a pointer list.
 *
 * \param PointerList A pointer to the pointer list to enumerate.
 * \param EnumerationKey A pointer to a variable that maintains the enumeration state.
 * This should be initialized to zero before the first call.
 * \param Pointer Receives the next pointer in the list.
 * \param PointerHandle Receives the handle associated with the pointer, if any.
 * \return TRUE if a pointer was successfully enumerated; FALSE if there are no more pointers.
 */
_Use_decl_annotations_
BOOLEAN PhEnumPointerListEx(
    _In_ PPH_POINTER_LIST PointerList,
    _Inout_ PULONG EnumerationKey,
    _Out_ PVOID *Pointer,
    _Out_ PHANDLE PointerHandle
    )
{
    ULONG index;

    while ((index = *EnumerationKey) < PointerList->NextEntry)
    {
        PVOID pointer = PointerList->Items[index];

        (*EnumerationKey)++;

        if (PH_IS_LIST_POINTER_VALID(pointer))
        {
            *Pointer = pointer;
            *PointerHandle = PhpPointerListIndexToHandle(index);

            return TRUE;
        }
    }

    return FALSE;
}

/**
 * Locates a pointer in a pointer list.
 *
 * \param PointerList A pointer list object.
 * \param Pointer The pointer to find. The pointer must be at least 2 byte aligned.
 * \return A handle to the pointer, valid until the pointer is removed from the pointer list. If the
 * pointer is not contained in the pointer list, NULL is returned.
 */
HANDLE PhFindItemPointerList(
    _In_ PPH_POINTER_LIST PointerList,
    _In_ PVOID Pointer
    )
{
    ULONG i;

    assert(PH_IS_LIST_POINTER_VALID(Pointer));

    for (i = 0; i < PointerList->NextEntry; i++)
    {
        if (PointerList->Items[i] == Pointer)
            return PhpPointerListIndexToHandle(i);
    }

    return NULL;
}

/**
 * Retrieves a pointer from a pointer list using its handle.
 *
 * \param PointerList A pointer list object.
 * \param PointerHandle A handle to the pointer.
 * \return The pointer, or NULL if the handle is invalid or the pointer was removed.
 */
PVOID PhGetItemPointerList(
    _In_ PPH_POINTER_LIST PointerList,
    _In_ HANDLE PointerHandle
    )
{
    ULONG index;
    PVOID pointer;

    if (!PointerHandle)
        return NULL;

    index = PhpPointerListHandleToIndex(PointerHandle);

    if (index >= PointerList->NextEntry)
        return NULL;

    pointer = PointerList->Items[index];

    if (PH_IS_LIST_POINTER_VALID(pointer))
        return pointer;

    return NULL;
}

/**
 * Removes a pointer from a pointer list.
 *
 * \param PointerList A pointer list object.
 * \param PointerHandle A handle to the pointer to remove.
 * \remarks No checking is performed on the pointer handle. Make sure the handle is valid before
 * calling the function.
 */
VOID PhRemoveItemPointerList(
    _Inout_ PPH_POINTER_LIST PointerList,
    _In_ HANDLE PointerHandle
    )
{
    ULONG index;

    assert(PointerHandle);

    index = PhpPointerListHandleToIndex(PointerHandle);

    PointerList->Items[index] = PhpEncodePointerListIndex(PointerList->FreeEntry);
    PointerList->FreeEntry = index;

    PointerList->Count--;
}

/**
 * Normalizes a hash code for use by a hashtable.
 *
 * \param Hash The hash code.
 * \return The normalized hash code.
 */
FORCEINLINE ULONG PhpValidateHash(
    _In_ ULONG Hash
    )
{
    // No point in using a full hash when we're going to AND with size minus one anyway.
#if defined(PH_HASHTABLE_FULL_HASH) && !defined(PH_HASHTABLE_POWER_OF_TWO_SIZE)
    if (Hash != ULONG_MAX)
        return Hash;
    else
        return 0;
#else
    return Hash & MAXLONG;
#endif
}

/**
 * Computes the bucket index for a hash code.
 *
 * \param Hashtable A hashtable object.
 * \param Hash The hash code.
 * \return The bucket index.
 */
FORCEINLINE ULONG PhpIndexFromHash(
    _In_ PPH_HASHTABLE Hashtable,
    _In_ ULONG Hash
    )
{
#ifdef PH_HASHTABLE_POWER_OF_TWO_SIZE
    return Hash & (Hashtable->AllocatedBuckets - 1);
#else
    return Hash % Hashtable->AllocatedBuckets;
#endif
}

/**
 * Computes the number of hashtable buckets for the specified capacity.
 *
 * \param Capacity The requested capacity.
 * \return The number of buckets.
 */
FORCEINLINE ULONG PhpGetNumberOfBuckets(
    _In_ ULONG Capacity
    )
{
#ifdef PH_HASHTABLE_POWER_OF_TWO_SIZE
    return PhRoundUpToPowerOfTwo(Capacity);
#else
    return PhGetPrimeNumber(Capacity);
#endif
}

/**
 * Creates a hashtable object.
 *
 * \param EntrySize The size of each hashtable entry, in bytes.
 * \param EqualFunction A comparison function that is executed to compare two hashtable entries.
 * \param HashFunction A hash function that is executed to generate a hash code for a hashtable entry.
 * \param InitialCapacity The number of entries to allocate storage for initially.
 */
PPH_HASHTABLE PhCreateHashtable(
    _In_ ULONG EntrySize,
    _In_ PPH_HASHTABLE_EQUAL_FUNCTION EqualFunction,
    _In_ PPH_HASHTABLE_HASH_FUNCTION HashFunction,
    _In_ ULONG InitialCapacity
    )
{
    PPH_HASHTABLE hashtable;
    SIZE_T bucketsSize;
    SIZE_T entriesSize;

    hashtable = PhCreateObject(sizeof(PH_HASHTABLE), PhHashtableType);

    // Initial capacity of 0 is not allowed.
    if (InitialCapacity == 0)
        InitialCapacity = 1;

    hashtable->EntrySize = EntrySize;
    hashtable->EqualFunction = EqualFunction;
    hashtable->HashFunction = HashFunction;

    // Allocate the buckets.
    hashtable->AllocatedBuckets = PhpGetNumberOfBuckets(InitialCapacity);

    if (hashtable->AllocatedBuckets < InitialCapacity ||
        !NT_SUCCESS(RtlSIZETMult(sizeof(ULONG), hashtable->AllocatedBuckets, &bucketsSize)) ||
        !NT_SUCCESS(RtlSIZETMult(PH_HASHTABLE_ENTRY_SIZE(EntrySize), hashtable->AllocatedBuckets, &entriesSize)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    hashtable->Buckets = PhAllocate(bucketsSize);
    // Set all bucket values to -1.
    memset(hashtable->Buckets, 0xff, bucketsSize);

    // Allocate the entries.
    hashtable->AllocatedEntries = hashtable->AllocatedBuckets;
    hashtable->Entries = PhAllocate(entriesSize);

    hashtable->Count = 0;
    hashtable->FreeEntry = ULONG_MAX;
    hashtable->NextEntry = 0;

    return hashtable;
}

/**
 * Frees the storage of a hashtable object when the object is deleted.
 *
 * \param Object The hashtable object.
 * \param Flags Object deletion flags.
 */
_Use_decl_annotations_
VOID PhpHashtableDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_HASHTABLE hashtable = (PPH_HASHTABLE)Object;

    PhFree(hashtable->Buckets);
    PhFree(hashtable->Entries);
}

/**
 * Resizes a hashtable and rehashes its entries.
 *
 * \param Hashtable A hashtable object.
 * \param NewCapacity The new capacity of the hashtable.
 */
VOID PhpResizeHashtable(
    _Inout_ PPH_HASHTABLE Hashtable,
    _In_ ULONG NewCapacity
    )
{
    PPH_HASHTABLE_ENTRY entry;
    SIZE_T bucketsSize;
    SIZE_T entriesSize;
    ULONG i;

    // Re-allocate the buckets. Note that we don't need to keep the contents.
    Hashtable->AllocatedBuckets = PhpGetNumberOfBuckets(NewCapacity);

    if (Hashtable->AllocatedBuckets < NewCapacity ||
        !NT_SUCCESS(RtlSIZETMult(sizeof(ULONG), Hashtable->AllocatedBuckets, &bucketsSize)) ||
        !NT_SUCCESS(RtlSIZETMult(PH_HASHTABLE_ENTRY_SIZE(Hashtable->EntrySize), Hashtable->AllocatedBuckets, &entriesSize)))
    {
        PhRaiseStatus(STATUS_INTEGER_OVERFLOW);
    }

    PhFree(Hashtable->Buckets);
    Hashtable->Buckets = PhAllocate(bucketsSize);
    // Set all bucket values to -1.
    memset(Hashtable->Buckets, 0xff, bucketsSize);

    // Re-allocate the entries.
    Hashtable->AllocatedEntries = Hashtable->AllocatedBuckets;
    Hashtable->Entries = PhReAllocate(
        Hashtable->Entries,
        entriesSize
        );

    // Re-distribute the entries among the buckets.

    // PH_HASHTABLE_GET_ENTRY is quite slow (it involves a multiply), so we use a pointer here.
    entry = Hashtable->Entries;

    for (i = 0; i < Hashtable->NextEntry; i++)
    {
        if (i + 4 < Hashtable->NextEntry)
        {
            PPH_HASHTABLE_ENTRY lookahead = PTR_ADD_OFFSET(entry, 4 * PH_HASHTABLE_ENTRY_SIZE(Hashtable->EntrySize));

            if (lookahead->HashCode != ULONG_MAX)
                PreFetchCacheLine(PF_TEMPORAL_LEVEL_1, &Hashtable->Buckets[PhpIndexFromHash(Hashtable, lookahead->HashCode)]);
        }

        if (entry->HashCode != ULONG_MAX)
        {
            ULONG index = PhpIndexFromHash(Hashtable, entry->HashCode);

            entry->Next = Hashtable->Buckets[index];
            Hashtable->Buckets[index] = i;
        }

        entry = PTR_ADD_OFFSET(entry, PH_HASHTABLE_ENTRY_SIZE(Hashtable->EntrySize));
    }
}

/**
 * Adds an entry to a hashtable.
 *
 * \param Hashtable A hashtable object.
 * \param Entry The entry to add.
 * \param CheckForDuplicate TRUE to check for an existing equal entry, otherwise FALSE.
 * \param Added A variable which receives TRUE if the entry was added, or FALSE if an equal
 * entry already exists.
 * \return A pointer to the entry as stored in the hashtable, or the existing entry if a duplicate was found.
 */
FORCEINLINE PVOID PhpAddEntryHashtable(
    _Inout_ PPH_HASHTABLE Hashtable,
    _In_ PVOID Entry,
    _In_ BOOLEAN CheckForDuplicate,
    _Out_opt_ PBOOLEAN Added
    )
{
    ULONG hashCode; // hash code of the new entry
    ULONG index; // bucket index of the new entry
    ULONG freeEntry; // index of new entry in entry array
    PPH_HASHTABLE_ENTRY entry; // pointer to new entry in entry array

    hashCode = PhpValidateHash(Hashtable->HashFunction(Entry));
    index = PhpIndexFromHash(Hashtable, hashCode);

    if (CheckForDuplicate)
    {
        ULONG i;

        for (i = Hashtable->Buckets[index]; i != ULONG_MAX; i = entry->Next)
        {
            entry = PH_HASHTABLE_GET_ENTRY(Hashtable, i);

            if (entry->Next != ULONG_MAX)
                PreFetchCacheLine(PF_TEMPORAL_LEVEL_1, PH_HASHTABLE_GET_ENTRY(Hashtable, entry->Next));

            if (entry->HashCode == hashCode && Hashtable->EqualFunction(&entry->Body, Entry))
            {
                if (Added)
                    *Added = FALSE;

                return &entry->Body;
            }
        }
    }

    // Use a free entry if possible.
    if (Hashtable->FreeEntry != ULONG_MAX)
    {
        freeEntry = Hashtable->FreeEntry;
        entry = PH_HASHTABLE_GET_ENTRY(Hashtable, freeEntry);
        Hashtable->FreeEntry = entry->Next;
    }
    else
    {
        // Use the next entry in the entry array.

        if (Hashtable->NextEntry == Hashtable->AllocatedEntries)
        {
            // Resize the hashtable.
            ULONG capacity;

            if (!NT_SUCCESS(RtlULongMult(Hashtable->AllocatedBuckets, 2, &capacity)))
                PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

            PhpResizeHashtable(Hashtable, capacity);
            index = PhpIndexFromHash(Hashtable, hashCode);
        }

        freeEntry = Hashtable->NextEntry++;
        entry = PH_HASHTABLE_GET_ENTRY(Hashtable, freeEntry);
    }

    // Initialize the entry.
    entry->HashCode = hashCode;
    entry->Next = Hashtable->Buckets[index];
    Hashtable->Buckets[index] = freeEntry;
    // Copy the user-supplied data to the entry.
    memcpy(&entry->Body, Entry, Hashtable->EntrySize);

    Hashtable->Count++;

    if (Added)
        *Added = TRUE;

    return &entry->Body;
}

/**
 * Adds an entry to a hashtable.
 *
 * \param Hashtable A hashtable object.
 * \param Entry The entry to add.
 * \return A pointer to the entry as stored in the hashtable. This pointer is valid until the
 * hashtable is modified. If the hashtable already contained an equal entry, NULL is returned.
 * \remarks Entries are only guaranteed to be 8 byte aligned, even on 64-bit systems.
 */
PVOID PhAddEntryHashtable(
    _Inout_ PPH_HASHTABLE Hashtable,
    _In_ PVOID Entry
    )
{
    PVOID entry;
    BOOLEAN added;

    entry = PhpAddEntryHashtable(Hashtable, Entry, TRUE, &added);

    if (added)
        return entry;
    else
        return NULL;
}

/**
 * Adds an entry to a hashtable or returns an existing one.
 *
 * \param Hashtable A hashtable object.
 * \param Entry The entry to add.
 * \param Added A variable which receives TRUE if a new entry was created, and FALSE if an existing
 * entry was returned.
 * \return A pointer to the entry as stored in the hashtable. This pointer is valid until the
 * hashtable is modified. If the hashtable already contained an equal entry, the existing entry is
 * returned. Check the value of \a Added to determine whether the returned entry is new or existing.
 * \remarks Entries are only guaranteed to be 8 byte aligned, even on 64-bit systems.
 */
PVOID PhAddEntryHashtableEx(
    _Inout_ PPH_HASHTABLE Hashtable,
    _In_ PVOID Entry,
    _Out_opt_ PBOOLEAN Added
    )
{
    return PhpAddEntryHashtable(Hashtable, Entry, TRUE, Added);
}

/**
 * Clears a hashtable.
 *
 * \param Hashtable A hashtable object.
 */
VOID PhClearHashtable(
    _Inout_ PPH_HASHTABLE Hashtable
    )
{
    if (Hashtable->Count > 0)
    {
        memset(Hashtable->Buckets, 0xff, sizeof(ULONG) * Hashtable->AllocatedBuckets);
        Hashtable->Count = 0;
        Hashtable->FreeEntry = ULONG_MAX;
        Hashtable->NextEntry = 0;
    }
}

/**
 * Enumerates the entries in a hashtable.
 *
 * \param Hashtable A hashtable object.
 * \param Entry A variable which receives a pointer to the hashtable entry. The pointer is valid
 * until the hashtable is modified.
 * \param EnumerationKey A variable which is initialized to 0 before first calling this function.
 * \return TRUE if an entry pointer was stored in \a Entry, FALSE if there are no more entries.
 * \remarks Do not modify the hashtable while the hashtable is being enumerated (between calls to
 * this function). Otherwise, the function may behave unexpectedly. You may reset the
 * \a EnumerationKey variable to 0 if you wish to restart the enumeration.
 */
_Use_decl_annotations_
BOOLEAN PhEnumHashtable(
    _In_ PPH_HASHTABLE Hashtable,
    _Out_ PVOID *Entry,
    _Inout_ PULONG EnumerationKey
    )
{
    while (*EnumerationKey < Hashtable->NextEntry)
    {
        PPH_HASHTABLE_ENTRY entry = PH_HASHTABLE_GET_ENTRY(Hashtable, *EnumerationKey);

        (*EnumerationKey)++;

        if (entry->HashCode != ULONG_MAX)
        {
            *Entry = &entry->Body;
            return TRUE;
        }
    }

    return FALSE;
}

/**
 * Locates an entry in a hashtable.
 *
 * \param Hashtable A hashtable object.
 * \param Entry An entry representing the entry to find.
 * \return A pointer to the entry as stored in the hashtable. This pointer is valid until the
 * hashtable is modified. If the entry could not be found, NULL is returned.
 * \remarks The entry specified in \a Entry can be a partial entry that is filled in enough so that
 * the comparison and hash functions can work with them.
 */
PVOID PhFindEntryHashtable(
    _In_ PPH_HASHTABLE Hashtable,
    _In_ PVOID Entry
    )
{
    ULONG hashCode;
    ULONG index;
    ULONG i;
    PPH_HASHTABLE_ENTRY entry;

    hashCode = PhpValidateHash(Hashtable->HashFunction(Entry));
    index = PhpIndexFromHash(Hashtable, hashCode);

    for (i = Hashtable->Buckets[index]; i != ULONG_MAX; i = entry->Next)
    {
        entry = PH_HASHTABLE_GET_ENTRY(Hashtable, i);

        if (entry->Next != ULONG_MAX)
            PreFetchCacheLine(PF_TEMPORAL_LEVEL_1, PH_HASHTABLE_GET_ENTRY(Hashtable, entry->Next));

        if (entry->HashCode == hashCode && Hashtable->EqualFunction(&entry->Body, Entry))
        {
            return &entry->Body;
        }
    }

    return NULL;
}

/**
 * Removes an entry from a hashtable.
 *
 * \param Hashtable A hashtable object.
 * \param Entry The entry to remove.
 * \return TRUE if the entry was removed, FALSE if the entry could not be found.
 * \remarks The entry specified in \a Entry can be an actual entry pointer returned by
 * PhFindEntryHashtable, or a partial entry.
 */
BOOLEAN PhRemoveEntryHashtable(
    _Inout_ PPH_HASHTABLE Hashtable,
    _In_ PVOID Entry
    )
{
    ULONG hashCode;
    ULONG index;
    ULONG i;
    ULONG previousIndex;
    PPH_HASHTABLE_ENTRY entry;

    hashCode = PhpValidateHash(Hashtable->HashFunction(Entry));
    index = PhpIndexFromHash(Hashtable, hashCode);
    previousIndex = ULONG_MAX;

    for (i = Hashtable->Buckets[index]; i != ULONG_MAX; i = entry->Next)
    {
        entry = PH_HASHTABLE_GET_ENTRY(Hashtable, i);

        if (entry->Next != ULONG_MAX)
            PreFetchCacheLine(PF_TEMPORAL_LEVEL_1, PH_HASHTABLE_GET_ENTRY(Hashtable, entry->Next));

        if (entry->HashCode == hashCode && Hashtable->EqualFunction(&entry->Body, Entry))
        {
            // Unlink the entry from the bucket.
            if (previousIndex == ULONG_MAX)
            {
                Hashtable->Buckets[index] = entry->Next;
            }
            else
            {
                PH_HASHTABLE_GET_ENTRY(Hashtable, previousIndex)->Next = entry->Next;
            }

            entry->HashCode = ULONG_MAX; // indicates the entry is not being used
            entry->Next = Hashtable->FreeEntry;
            Hashtable->FreeEntry = i;

            Hashtable->Count--;

            return TRUE;
        }

        previousIndex = i;
    }

    return FALSE;
}

/**
 * Generates a 32-bit FNV-1a hash code for a sequence of bytes.
 *
 * \param Bytes A pointer to a byte array.
 * \param Length The number of bytes to hash.
 * \return 32-bit hash code type.
 * \remarks This routine conforms to RFC 9923.
 * \sa https://github.com/lcn2/fnv/blob/master/hash_32a.c
 */
ULONG PhHashBytes(
    _In_reads_(Length) PUCHAR Bytes,
    _In_ SIZE_T Length
    )
{
    ULONG hash = FNV1_32_INIT;

    if (Length == 0)
        return hash;

    // FNV-1a algorithm: https://github.com/lcn2/fnv/blob/master/hash_32a.c

    while (Length-- != 0)
    {
        hash ^= *Bytes++;
        hash *= FNV_32_PRIME;
    }

    return hash;
}

/**
 * Compares two simple hashtable entries by key.
 *
 * \param Entry1 The first entry.
 * \param Entry2 The second entry.
 * \return TRUE if the keys are equal, otherwise FALSE.
 */
_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN NTAPI PhpSimpleHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPH_KEY_VALUE_PAIR entry1 = Entry1;
    PPH_KEY_VALUE_PAIR entry2 = Entry2;

    return entry1->Key == entry2->Key;
}

/**
 * Computes the hash code of a simple hashtable entry from its key.
 *
 * \param Entry The entry.
 * \return The hash code.
 */
_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG NTAPI PhpSimpleHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    PPH_KEY_VALUE_PAIR entry = Entry;

    return PhHashIntPtr((ULONG_PTR)entry->Key);
}

/**
 * Creates a simple hash table with the specified initial capacity.
 *
 * \param InitialCapacity The initial number of buckets to allocate for the hash table.
 * \return A pointer to the newly created hash table (PPH_HASHTABLE), or NULL if allocation fails.
 */
PPH_HASHTABLE PhCreateSimpleHashtable(
    _In_ ULONG InitialCapacity
    )
{
    return PhCreateHashtable(
        sizeof(PH_KEY_VALUE_PAIR),
        PhpSimpleHashtableEqualFunction,
        PhpSimpleHashtableHashFunction,
        InitialCapacity
        );
}

/**
 * Adds an item to a simple hashtable.
 *
 * \param SimpleHashtable Pointer to the hashtable to which the item will be added.
 * \param Key Optional pointer to the key for the item.
 * \param Value Optional pointer to the value to associate with the key.
 * \return Returns a pointer to the added item, or NULL if the operation fails.
 */
PVOID PhAddItemSimpleHashtable(
    _Inout_ PPH_HASHTABLE SimpleHashtable,
    _In_opt_ PVOID Key,
    _In_opt_ PVOID Value
    )
{
    PH_KEY_VALUE_PAIR entry;

    entry.Key = Key;
    entry.Value = Value;

    if (PhAddEntryHashtable(SimpleHashtable, &entry))
        return Value;
    else
        return NULL;
}

/**
 * Finds an item in a simple hashtable by its key.
 *
 * \param SimpleHashtable A pointer to the hashtable to search.
 * \param Key An optional pointer to the key to search for. If NULL, the function may behave differently depending on implementation.
 * \return A pointer to the found item, or NULL if the key is not present in the hashtable.
 */
PVOID *PhFindItemSimpleHashtable(
    _In_ PPH_HASHTABLE SimpleHashtable,
    _In_opt_ PVOID Key
    )
{
    PH_KEY_VALUE_PAIR lookupEntry;
    PPH_KEY_VALUE_PAIR entry;

    lookupEntry.Key = Key;
    entry = PhFindEntryHashtable(SimpleHashtable, &lookupEntry);

    if (entry)
        return &entry->Value;
    else
        return NULL;
}

/**
 * Removes an item from a simple hashtable.
 *
 * \param SimpleHashtable Pointer to the hashtable from which the item will be removed.
 * \param Key Optional pointer to the key of the item to remove. If NULL, no item is removed.
 * \return TRUE if the item was successfully removed; FALSE otherwise.
 */
BOOLEAN PhRemoveItemSimpleHashtable(
    _Inout_ PPH_HASHTABLE SimpleHashtable,
    _In_opt_ PVOID Key
    )
{
    PH_KEY_VALUE_PAIR lookupEntry;

    lookupEntry.Key = Key;

    return PhRemoveEntryHashtable(SimpleHashtable, &lookupEntry);
}

/**
 * Initializes a free list object.
 *
 * \param FreeList A pointer to the free list object.
 * \param Size The number of bytes in each allocation.
 * \param MaximumCount The number of unused allocations to store.
 */
VOID PhInitializeFreeList(
    _Out_ PPH_FREE_LIST FreeList,
    _In_ SIZE_T Size,
    _In_ ULONG MaximumCount
    )
{
    PhInitializeSListHead(&FreeList->ListHead);
    FreeList->Count = 0;
    FreeList->MaximumCount = MaximumCount;
    FreeList->Size = Size;
}

/**
 * Frees resources used by a free list object.
 *
 * \param FreeList A pointer to the free list object.
 */
VOID PhDeleteFreeList(
    _Inout_ PPH_FREE_LIST FreeList
    )
{
    PPH_FREE_LIST_ENTRY entry;
    PSLIST_ENTRY listEntry;

    listEntry = RtlInterlockedFlushSList(&FreeList->ListHead);

    while (listEntry)
    {
        entry = CONTAINING_RECORD(listEntry, PH_FREE_LIST_ENTRY, ListEntry);
        listEntry = listEntry->Next;
        PhFree(entry);
    }
}

/**
 * Allocates a block of memory from a free list.
 *
 * \param FreeList A pointer to a free list object.
 *
 * \return A pointer to the allocated block of memory. The memory must be freed using
 * PhFreeToFreeList(). The block is guaranteed to be aligned at MEMORY_ALLOCATION_ALIGNMENT bytes.
 */
PVOID PhAllocateFromFreeList(
    _Inout_ PPH_FREE_LIST FreeList
    )
{
    PPH_FREE_LIST_ENTRY entry;
    PSLIST_ENTRY listEntry;

    listEntry = RtlInterlockedPopEntrySList(&FreeList->ListHead);

    if (listEntry)
    {
        _InterlockedDecrement((PLONG)&FreeList->Count);
        entry = CONTAINING_RECORD(listEntry, PH_FREE_LIST_ENTRY, ListEntry);
    }
    else
    {
        SIZE_T allocationSize;

        if (!NT_SUCCESS(RtlSizeTAdd(UFIELD_OFFSET(PH_FREE_LIST_ENTRY, Body), FreeList->Size, &allocationSize)))
            PhRaiseStatus(STATUS_INTEGER_OVERFLOW);

        entry = PhAllocate(allocationSize);
    }

    return &entry->Body;
}

/**
 * Frees a block of memory to a free list.
 *
 * \param FreeList A pointer to a free list object.
 * \param Memory A pointer to a block of memory.
 */
VOID PhFreeToFreeList(
    _Inout_ PPH_FREE_LIST FreeList,
    _In_ _Post_invalid_ PVOID Memory
    )
{
    PPH_FREE_LIST_ENTRY entry;

    entry = CONTAINING_RECORD(Memory, PH_FREE_LIST_ENTRY, Body);

    // We don't enforce Count <= MaximumCount (that would require locking),
    // but we do check it.
    if (FreeList->Count < FreeList->MaximumCount)
    {
        RtlInterlockedPushEntrySList(&FreeList->ListHead, &entry->ListEntry);
        _InterlockedIncrement((PLONG)&FreeList->Count);
    }
    else
    {
        PhFree(entry);
    }
}

/**
 * Initializes a callback object.
 *
 * \param Callback A pointer to a callback object.
 */
VOID PhInitializeCallback(
    _Out_ PPH_CALLBACK Callback
    )
{
    InitializeListHead(&Callback->ListHead);
    PhInitializeQueuedLock(&Callback->ListLock);
    PhInitializeCondition(&Callback->BusyCondition);
}

/**
 * Frees resources used by a callback object.
 *
 * \param Callback A pointer to a callback object.
 */
VOID PhDeleteCallback(
    _Inout_ PPH_CALLBACK Callback
    )
{
    PhAcquireQueuedLockExclusive(&Callback->ListLock);

    // Assert that all callbacks have been unregistered
    assert(IsListEmpty(&Callback->ListHead));

    PhReleaseQueuedLockExclusive(&Callback->ListLock);
}

/**
 * Registers a callback function to be notified.
 *
 * \param Callback A pointer to a callback object.
 * \param Function The callback function.
 * \param Context A user-defined value to pass to the callback function.
 * \param Registration A variable which receives registration information for the callback. Do not
 * modify the contents of this structure and do not free the storage for this structure until you
 * have unregistered the callback.
 */
VOID PhRegisterCallback(
    _Inout_ PPH_CALLBACK Callback,
    _In_ PPH_CALLBACK_FUNCTION Function,
    _In_opt_ PVOID Context,
    _Out_ PPH_CALLBACK_REGISTRATION Registration
    )
{
    PhRegisterCallbackEx(
        Callback,
        Function,
        Context,
        0,
        Registration
        );
}

/**
 * Registers a callback function to be notified.
 *
 * \param Callback A pointer to a callback object.
 * \param Function The callback function.
 * \param Context A user-defined value to pass to the callback function.
 * \param Flags A combination of flags controlling the callback. Set this parameter to 0.
 * \param Registration A variable which receives registration information for the callback. Do not
 * modify the contents of this structure and do not free the storage for this structure until you
 * have unregistered the callback.
 */
VOID PhRegisterCallbackEx(
    _Inout_ PPH_CALLBACK Callback,
    _In_ PPH_CALLBACK_FUNCTION Function,
    _In_opt_ PVOID Context,
    _In_ USHORT Flags,
    _Out_ PPH_CALLBACK_REGISTRATION Registration
    )
{
    Registration->Function = Function;
    Registration->Context = Context;
    Registration->Busy = 0;
    Registration->Unregistering = FALSE;
    Registration->Flags = Flags;

    PhAcquireQueuedLockExclusive(&Callback->ListLock);
    InsertTailListNoFence(&Callback->ListHead, &Registration->ListEntry);
    PhReleaseQueuedLockExclusive(&Callback->ListLock);
}

/**
 * Unregisters a callback function.
 *
 * \param Callback A pointer to a callback object.
 * \param Registration The structure returned by PhRegisterCallback().
 *
 * \remarks It is guaranteed that the callback function will not be in execution once this function
 * returns. Attempting to unregister a callback function from within the same function will result
 * in a deadlock.
 */
VOID PhUnregisterCallback(
    _Inout_ PPH_CALLBACK Callback,
    _Inout_ PPH_CALLBACK_REGISTRATION Registration
    )
{
    Registration->Unregistering = TRUE;

    PhAcquireQueuedLockExclusive(&Callback->ListLock);

    // Wait for the callback to be unbusy.
    while (Registration->Busy)
        PhWaitForCondition(&Callback->BusyCondition, &Callback->ListLock, NULL);

    RemoveEntryListNoFence(&Registration->ListEntry);

    PhReleaseQueuedLockExclusive(&Callback->ListLock);
}

/**
 * Notifies all registered callback functions.
 *
 * \param Callback A pointer to a callback object.
 * \param Parameter A value to pass to all callback functions.
 */
VOID PhInvokeCallback(
    _In_ PPH_CALLBACK Callback,
    _In_opt_ PVOID Parameter
    )
{
    PLIST_ENTRY listEntry;

    PhTraceFuncEnter("Invoke callback %p", Callback);

    PhAcquireQueuedLockShared(&Callback->ListLock);

    for (listEntry = Callback->ListHead.Flink; listEntry != &Callback->ListHead; listEntry = listEntry->Flink)
    {
        PPH_CALLBACK_REGISTRATION registration;
        LONG busy;

        registration = CONTAINING_RECORD(listEntry, PH_CALLBACK_REGISTRATION, ListEntry);

        // Don't bother executing the callback function if it is being unregistered.
        if (registration->Unregistering)
            continue;

        _InterlockedIncrement(&registration->Busy);

        // Execute the callback function.

        PhReleaseQueuedLockShared(&Callback->ListLock);
        registration->Function(
            Parameter,
            registration->Context
            );
        PhAcquireQueuedLockShared(&Callback->ListLock);

        busy = _InterlockedDecrement(&registration->Busy);

        if (registration->Unregistering && busy == 0)
        {
            // Someone started unregistering while the callback function was executing, and we must
            // wake them.
            PhPulseAllCondition(&Callback->BusyCondition);
        }
    }

    PhReleaseQueuedLockShared(&Callback->ListLock);

    PhTraceFuncExit("Invoke callback %p", Callback);
}

/**
 * Retrieves a prime number bigger than or equal to the specified number.
 */
ULONG PhGetPrimeNumber(
    _In_ ULONG Minimum
    )
{
    ULONG i, j;

    for (i = 0; i < sizeof(PhpPrimeNumbers) / sizeof(ULONG); i++)
    {
        if (PhpPrimeNumbers[i] >= Minimum)
            return PhpPrimeNumbers[i];
    }

    for (i = Minimum | 1; i < MAXLONG; i += 2)
    {
        ULONG sqrtI = (ULONG)sqrt(i);

        for (j = 3; j <= sqrtI; j += 2)
        {
            if (i % j == 0)
            {
                // Not a prime.
                goto NextPrime;
            }
        }

        // Success.
        return i;
NextPrime:
        NOTHING;
    }

    return Minimum;
}

/**
 * Rounds up a number to the next power of two.
 */
ULONG PhRoundUpToPowerOfTwo(
    _In_ ULONG Number
    )
{
    if (Number <= 1)
        return Number;

    if (Number > 0x80000000UL)
        return 0;

#ifdef _ARM64_
    return 1UL << (32 - _CountLeadingZeros(Number - 1));
#else
    ULONG index;
    _BitScanReverse(&index, Number - 1);
    return 1UL << (index + 1);
#endif
}

/**
 * Performs exponentiation.
 */
ULONG PhExponentiate(
    _In_ ULONG Base,
    _In_ ULONG Exponent
    )
{
    ULONG result = 1;

    while (Exponent)
    {
        if (Exponent & 1)
            result *= Base;

        Exponent >>= 1;
        Base *= Base;
    }

    return result;
}

/**
 * Performs 64-bit exponentiation.
 */
ULONG64 PhExponentiate64(
    _In_ ULONG64 Base,
    _In_ ULONG Exponent
    )
{
    ULONG64 result = 1;

    while (Exponent)
    {
        if (Exponent & 1)
            result *= Base;

        Exponent >>= 1;
        Base *= Base;
    }

    return result;
}

/**
 * Formats a time span, specified in ticks, into a human-readable string.
 *
 * \param Destination A pointer to a buffer that receives the formatted time span string.
 * \param Ticks The time span to format, in ticks.
 * \param Mode Optional formatting mode. If specified, determines the output format.
 */
VOID PhPrintTimeSpan(
    _Out_writes_(PH_TIMESPAN_STR_LEN_1) PWSTR Destination,
    _In_ ULONG64 Ticks,
    _In_opt_ ULONG Mode
    )
{
    PhPrintTimeSpanToBuffer(
        Ticks,
        Mode,
        Destination,
        PH_TIMESPAN_STR_LEN_1 * sizeof(WCHAR),
        NULL
        );
}

/**
 * Converts a time span specified in ticks to a human-readable string and writes it to the provided buffer.
 *
 * \param Ticks The time span to print, in ticks (typically 100-nanosecond intervals).
 * \param Mode mode specifying the formatting style. Can be NULL for default formatting.
 * \param Buffer Pointer to the buffer that receives the formatted time span string.
 * \param BufferLength Size of the buffer, in bytes.
 * \param ReturnLength Optional pointer that receives the number of characters written to the buffer (excluding the null terminator).
 * \return TRUE if the time span was successfully formatted and written to the buffer; FALSE otherwise.
 */
BOOLEAN PhPrintTimeSpanToBuffer(
    _In_ ULONG64 Ticks,
    _In_opt_ ULONG Mode,
    _Out_writes_bytes_(BufferLength) PWSTR Buffer,
    _In_ SIZE_T BufferLength,
    _Out_opt_ PSIZE_T ReturnLength
    )
{
    switch (Mode)
    {
    case PH_TIMESPAN_HMSM:
        {
            PH_FORMAT format[7];

            // %02I64u:%02I64u:%02I64u.%03I64u
            PhInitFormatI64UWithWidth(&format[0], PH_TICKS_PARTIAL_HOURS(Ticks), 2);
            PhInitFormatC(&format[1], L':');
            PhInitFormatI64UWithWidth(&format[2], PH_TICKS_PARTIAL_MIN(Ticks), 2);
            PhInitFormatC(&format[3], L':');
            PhInitFormatI64UWithWidth(&format[4], PH_TICKS_PARTIAL_SEC(Ticks), 2);
            PhInitFormatC(&format[5], L'.');
            PhInitFormatI64UWithWidth(&format[6], PH_TICKS_PARTIAL_MS(Ticks), 3);

            return PhFormatToBuffer(format, RTL_NUMBER_OF(format), Buffer, BufferLength, ReturnLength);
        }
        break;
    case PH_TIMESPAN_DHMS:
        {
            PH_FORMAT format[7];

            // %llu:%02I64u:%02I64u:%02I64u
            PhInitFormatI64U(&format[0], PH_TICKS_PARTIAL_DAYS(Ticks));
            PhInitFormatC(&format[1], L':');
            PhInitFormatI64UWithWidth(&format[2], PH_TICKS_PARTIAL_HOURS(Ticks), 2);
            PhInitFormatC(&format[3], L':');
            PhInitFormatI64UWithWidth(&format[4], PH_TICKS_PARTIAL_MIN(Ticks), 2);
            PhInitFormatC(&format[5], L':');
            PhInitFormatI64UWithWidth(&format[6], PH_TICKS_PARTIAL_SEC(Ticks), 2);

            return PhFormatToBuffer(format, RTL_NUMBER_OF(format), Buffer, BufferLength, ReturnLength);
        }
        break;
    case PH_TIMESPAN_DHMSM:
        {
            PH_FORMAT format[9];

            // %llu:%02I64u:%02I64u:%02I64u
            PhInitFormatI64U(&format[0], PH_TICKS_PARTIAL_DAYS(Ticks));
            PhInitFormatC(&format[1], L':');
            PhInitFormatI64UWithWidth(&format[2], PH_TICKS_PARTIAL_HOURS(Ticks), 2);
            PhInitFormatC(&format[3], L':');
            PhInitFormatI64UWithWidth(&format[4], PH_TICKS_PARTIAL_MIN(Ticks), 2);
            PhInitFormatC(&format[5], L':');
            PhInitFormatI64UWithWidth(&format[6], PH_TICKS_PARTIAL_SEC(Ticks), 2);
            PhInitFormatC(&format[7], L':');
            PhInitFormatI64UWithWidth(&format[8], PH_TICKS_PARTIAL_MS(Ticks), 3);

            return PhFormatToBuffer(format, RTL_NUMBER_OF(format), Buffer, BufferLength, ReturnLength);
        }
        break;
    default:
        {
            PH_FORMAT format[5];

            // %02I64u:%02I64u:%02I64u
            PhInitFormatI64UWithWidth(&format[0], PH_TICKS_PARTIAL_HOURS(Ticks), 2);
            PhInitFormatC(&format[1], L':');
            PhInitFormatI64UWithWidth(&format[2], PH_TICKS_PARTIAL_MIN(Ticks), 2);
            PhInitFormatC(&format[3], L'.');
            PhInitFormatI64UWithWidth(&format[4], PH_TICKS_PARTIAL_SEC(Ticks), 2);

            return PhFormatToBuffer(format, RTL_NUMBER_OF(format), Buffer, BufferLength, ReturnLength);
        }
        break;
    }

    return FALSE;
}

ULONG
NTAPI
PhDetectCpuIdFeaturesSlow(
    _Inout_ volatile LONG* FeaturesCache
    )
{
    ULONG detected;
    LONG previous;
#ifndef _ARM64_
    int regs[4];
    ULONG maxLeaf;
#endif

    detected = PH_CPUID_FEATURE_INITIALIZED;

#ifndef _ARM64_
    __cpuid(regs, 0);
    maxLeaf = (ULONG)regs[0];

    if (maxLeaf >= 1)
    {
        __cpuid(regs, 1);

        if (regs[2] & (1 << 1))
            detected |= PH_CPUID_FEATURE_PCLMUL;
        if (regs[2] & (1 << 12))
            detected |= PH_CPUID_FEATURE_FMA;
        if (regs[2] & (1 << 30))
            detected |= PH_CPUID_FEATURE_RDRAND;
    }

    if (maxLeaf >= 7)
    {
        __cpuidex(regs, 7, 0);

        if (regs[1] & (1 << 3))
            detected |= PH_CPUID_FEATURE_BMI1;
        if (regs[1] & (1 << 8))
            detected |= PH_CPUID_FEATURE_BMI2;
        if (regs[1] & (1 << 18))
            detected |= PH_CPUID_FEATURE_RDSEED;
        if (regs[1] & (1 << 28))
            detected |= PH_CPUID_FEATURE_AVX512CD;
        if (regs[2] & (1 << 1))
            detected |= PH_CPUID_FEATURE_AVX512VBMI;
        if (regs[2] & (1 << 10))
            detected |= PH_CPUID_FEATURE_VPCLMUL;
        if (regs[2] & (1 << 14))
            detected |= PH_CPUID_FEATURE_AVX512VPOPCNTDQ;
    }

    __cpuid(regs, (int)0x80000000U);

    if ((ULONG)regs[0] >= 0x80000001U)
    {
        __cpuid(regs, (int)0x80000001U);

        if (regs[2] & (1 << 5))
            detected |= PH_CPUID_FEATURE_LZCNT;
    }
#endif

    previous = InterlockedCompareExchange(FeaturesCache, (LONG)detected, 0);
    return (previous == 0) ? detected : (ULONG)previous;
}

/**
 * Calculates the entropy, mean, and variance of a given buffer.
 *
 * \param Buffer Pointer to the buffer containing data to analyze.
 * \param BufferLength Length of the buffer in bytes.
 * \param Entropy Optional pointer to a FLOAT to receive the calculated entropy.
 * \param Mean Optional pointer to a FLOAT to receive the calculated mean.
 * \param Variance Optional pointer to a FLOAT to receive the calculated variance.
 * \return TRUE if the calculation was successful, FALSE otherwise.
 */
BOOLEAN PhCalculateEntropy(
    _In_ PBYTE Buffer,
    _In_ ULONG64 BufferLength,
    _Out_opt_ PFLOAT Entropy,
    _Out_opt_ PFLOAT Mean,
    _Out_opt_ PFLOAT Variance
    )
{
    FLOAT bufferEntropy = 0.f;
    FLOAT bufferMeanValue = 0.f;
    FLOAT bufferVarianceValue = 0.f;
    ULONG64 bufferOffset = 0;
    ULONG64 bufferSumValue = 0;
    ULONG64 counts[UCHAR_MAX + 1];
    ULONG64 partialCounts[3][UCHAR_MAX + 1];

    // Guard against division by zero: an empty buffer has no distribution, so
    // entropy/mean/variance are all zero. Without this the entropy and mean
    // computations below would divide by (FLOAT)BufferLength == 0 and yield NaN.
    if (BufferLength == 0)
    {
        if (Entropy)
            *Entropy = 0.f;
        if (Mean)
            *Mean = 0.f;
        if (Variance)
            *Variance = 0.f;

        return TRUE;
    }

    memset(counts, 0, sizeof(counts));

    // Independent histograms avoid serial updates to the same counter for
    // repeated bytes. Small buffers keep the single-histogram path.
    if (BufferLength >= 1024)
    {
        ULONG i = 0;

        memset(partialCounts, 0, sizeof(partialCounts));

        while (BufferLength - bufferOffset >= 4)
        {
            counts[Buffer[bufferOffset]]++;
            partialCounts[0][Buffer[bufferOffset + 1]]++;
            partialCounts[1][Buffer[bufferOffset + 2]]++;
            partialCounts[2][Buffer[bufferOffset + 3]]++;
            bufferOffset += 4;
        }

#ifndef _ARM64_
        if (PhHasAVX)
        {
            for (; i < RTL_NUMBER_OF(counts); i += 4)
            {
                __m256i sum = _mm256_add_epi64(
                    _mm256_loadu_si256((__m256i const*)&counts[i]),
                    _mm256_loadu_si256((__m256i const*)&partialCounts[0][i])
                    );

                sum = _mm256_add_epi64(sum, _mm256_loadu_si256((__m256i const*)&partialCounts[1][i]));
                sum = _mm256_add_epi64(sum, _mm256_loadu_si256((__m256i const*)&partialCounts[2][i]));
                _mm256_storeu_si256((__m256i*)&counts[i], sum);
            }

            PhZeroUpper();
        }
#endif

        for (; i < RTL_NUMBER_OF(counts); i++)
            counts[i] += partialCounts[0][i] + partialCounts[1][i] + partialCounts[2][i];
    }

    while (bufferOffset < BufferLength)
    {
        BYTE value = *(PBYTE)PTR_ADD_OFFSET(Buffer, bufferOffset++);

        counts[value]++;
    }

    // Calculate entropy
    for (ULONG i = 0; i < RTL_NUMBER_OF(counts); i++)
    {
        FLOAT value = (FLOAT)counts[i] / (FLOAT)BufferLength;

        if (value > 0.f)
            bufferEntropy -= value * log2f(value);
    }

    // Derive the sum from the 256 bins instead of adding every input byte.
    for (ULONG i = 0; i < RTL_NUMBER_OF(counts); i++)
        bufferSumValue += counts[i] * i;

    bufferMeanValue = (FLOAT)bufferSumValue / (FLOAT)BufferLength;

    // Calculate variance
    if (BufferLength > 0)
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(counts); i++)
        {
            FLOAT diff = (FLOAT)i - bufferMeanValue;
            bufferVarianceValue += counts[i] * diff * diff;
        }
        bufferVarianceValue /= (FLOAT)BufferLength;
    }

    if (Entropy)
        *Entropy = bufferEntropy;
    if (Mean)
        *Mean = bufferMeanValue;
    if (Variance)
        *Variance = bufferVarianceValue;

    return TRUE;
}

/**
 * Formats entropy, mean, and variance values into a string representation with specified precision.
 *
 * \param Entropy The entropy value to format.
 * \param EntropyPrecision The number of decimal places for the entropy value.
 * \param Mean (Optional) The mean value to format.
 * \param MeanPrecision (Optional) The number of decimal places for the mean value.
 * \param Variance (Optional) The variance value to format.
 * \param VariancePrecision (Optional) The number of decimal places for the variance value.
 * \return A pointer to a PPH_STRING containing the formatted string.
 */
PPH_STRING PhFormatEntropy(
    _In_ FLOAT Entropy,
    _In_ USHORT EntropyPrecision,
    _In_opt_ FLOAT Mean,
    _In_opt_ USHORT MeanPrecision,
    _In_opt_ FLOAT Variance,
    _In_opt_ USHORT VariancePrecision
    )
{
    if (Mean && Variance)
    {
        PH_FORMAT format[6];

        // %s S (%s X)
        format[0].Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format[0].u.Single = Entropy;
        format[0].Precision = EntropyPrecision;
        PhInitFormatS(&format[1], L" S (");
        format[2].Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format[2].u.Single = Mean;
        format[2].Precision = MeanPrecision;
        PhInitFormatS(&format[3], L" M) (");
        format[4].Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format[4].u.Single = Variance;
        format[4].Precision = VariancePrecision;
        PhInitFormatS(&format[5], L" X)");

        return PhFormat(format, ARRAYSIZE(format), 0);
    }
    else if (Variance)
    {
        PH_FORMAT format[4];

        // %s S (%s X)
        format[0].Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format[0].u.Single = Entropy;
        format[0].Precision = EntropyPrecision;
        PhInitFormatS(&format[1], L" S (");
        format[2].Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format[2].u.Single = Variance;
        format[2].Precision = VariancePrecision;
        PhInitFormatS(&format[3], L" X)");

        return PhFormat(format, ARRAYSIZE(format), 0);
    }
    else
    {
        PH_FORMAT format;

        format.Type = SingleFormatType | FormatUsePrecision | FormatCropZeros;
        format.u.Single = Entropy;
        format.Precision = EntropyPrecision;

        return PhFormat(&format, 1, 0);
    }
}

/**
 * Fills a memory block with a ULONG pattern.
 *
 * \param Memory The memory block. The block must be 4 byte aligned.
 * \param Value The ULONG pattern.
 * \param Count The number of elements.
 */
VOID PhFillMemoryUlongOriginal(
    _Inout_updates_(Count) PULONG Memory,
    _In_ ULONG Value,
    _In_ SIZE_T Count
    )
{
    PH_INT128 pattern;
    SIZE_T count;

    if (!PhHasIntrinsics)
    {
        if (Count != 0)
        {
            do
            {
                *Memory++ = Value;
            } while (--Count != 0);
        }

        return;
    }

    if ((ULONG_PTR)Memory & 0xf)
    {
        switch ((ULONG_PTR)Memory & 0xf)
        {
        case 0x4:
            if (Count >= 1)
            {
                *Memory++ = Value;
                Count--;
            }
            __fallthrough;
        case 0x8:
            if (Count >= 1)
            {
                *Memory++ = Value;
                Count--;
            }
            __fallthrough;
        case 0xc:
            if (Count >= 1)
            {
                *Memory++ = Value;
                Count--;
            }
            break;
        }
    }

    pattern = PhSetINT128by32(Value);
    count = Count / 4;

    if (count != 0)
    {
        do
        {
            PhStoreINT128((PLONG)Memory, pattern);
            Memory += 4;
        } while (--count != 0);
    }

    switch (Count & 0x3)
    {
    case 0x3:
        *Memory++ = Value;
        __fallthrough;
    case 0x2:
        *Memory++ = Value;
        __fallthrough;
    case 0x1:
        *Memory++ = Value;
        break;
    }
}

/**
 * Fills a memory block with a ULONG pattern.
 *
 * \param Memory The memory block. The block must be 4 byte aligned.
 * \param Value The ULONG pattern.
 * \param Count The number of elements.
 */
VOID PhFillMemoryUlong(
    _Inout_updates_(Count) PULONG Memory,
    _In_ ULONG Value,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#if defined(_WIN64) && !defined(_ARM64_)
    // 512-bit stores are only worth the frequency licence on large buffers, so
    // anything smaller falls through to the AVX2 tier below.
    if (PhHasAVX512 && Count >= 64)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count != 0)
        {
            PULONG end;
            __m512i pattern;

            end = Memory + count;
            pattern = _mm512_set1_epi32((int)Value);

            while (Memory != end)
            {
                _mm512_storeu_si512((void*)Memory, pattern);
                Memory += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count != 0)
        {
            PULONG end;
            __m256i pattern;

            end = Memory + count;
            pattern = _mm256_set1_epi32(Value);

            while (Memory != end)
            {
                _mm256_storeu_si256((__m256i*)Memory, pattern);
                Memory += 8;
            }

            PhZeroUpper();

            Count &= 0x7;
        }
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            PULONG end;
            PH_INT128 pattern;

            end = Memory + count;
            pattern = PhSetINT128by32(Value);

            while (Memory != end)
            {
                PhStoreINT128U((PLONG)Memory, pattern);
                Memory += 4;
            }

            Count &= 0x3;
        }
    }

    while (Count-- != 0)
    {
        *Memory++ = Value;
    }
}

/**
 * Divides an array of numbers by a number.
 *
 * \param A The destination array, divided by \a B.
 * \param B The number.
 * \param Count The number of elements.
 */
VOID PhDivideSinglesBySingleOriginal(
    _Inout_updates_(Count) PFLOAT A,
    _In_ FLOAT B,
    _In_ SIZE_T Count
    )
{
    PFLOAT endA;
    PH_FLOAT128 b;

    if (!PhHasIntrinsics)
    {
        while (Count--)
            *A++ /= B;

        return;
    }

    if ((ULONG_PTR)A & 0xf)
    {
        switch ((ULONG_PTR)A & 0xf)
        {
        case 0x4:
            if (Count >= 1)
            {
                *A++ /= B;
                Count--;
            }
            __fallthrough;
        case 0x8:
            if (Count >= 1)
            {
                *A++ /= B;
                Count--;
            }
            __fallthrough;
        case 0xc:
            if (Count >= 1)
            {
                *A++ /= B;
                Count--;
            }
            else
            {
                return; // essential; A may not be aligned properly
            }
            break;
        }
    }

    endA = (PFLOAT)((ULONG_PTR)(A + Count) & ~0xf);
    b = PhSetFLOAT128by32(B);

    while (A != endA)
    {
        PH_FLOAT128 a;

        a = PhLoadFLOAT128(A);
        a = PhDivideFLOAT128(a, b);
        PhStoreFLOAT128(A, a);

        A += 4;
    }

    switch (Count & 0x3)
    {
    case 0x3:
        *A++ /= B;
        __fallthrough;
    case 0x2:
        *A++ /= B;
        __fallthrough;
    case 0x1:
        *A++ /= B;
        break;
    }
}

/**
 * Divides an array of numbers by a number.
 *
 * \param A The destination array, divided by \a B.
 * \param B The number.
 * \param Count The number of elements.
 */
VOID PhDivideSinglesBySingle(
    _Inout_updates_(Count) PFLOAT A,
    _In_ FLOAT B,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;
    if (B == 1.0f || B == 0.0f)
        return;

    // Note: This uses reciprocal multiply since it's faster than per-element divides
    // and preserves IEEE-754 behavior for +/-0, +/-INF, and NaN (0/0 -> NaN, x/0 -> +/-INF). (dmex)
    const FLOAT invB = 1.0f / B;

#if defined(_WIN64) && !defined(_ARM64_)
    if (PhHasAVX512 && Count >= 128)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count != 0)
        {
            PFLOAT end;
            __m512 b;

            end = A + count;
            b = _mm512_set1_ps(invB);

            while (A != end)
            {
                __m512 a = _mm512_loadu_ps(A);
                _mm512_storeu_ps(A, _mm512_mul_ps(a, b));
                A += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count != 0)
        {
            PFLOAT end;
            __m256 a;
            __m256 b;

            end = A + count;
            b = _mm256_set1_ps(invB); // _mm256_broadcast_ss(&B);

            while (A != end)
            {
                a = _mm256_loadu_ps(A);
                a = _mm256_mul_ps(a, b); // _mm256_div_ps(a, b);
                _mm256_storeu_ps(A, a);

                A += 8;
            }

            PhZeroUpper();

            Count &= 0x7;
        }
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            PFLOAT end;
            PH_FLOAT128 a;
            PH_FLOAT128 b;

            end = A + count;
            b = PhSetFLOAT128by32(invB); // PhSetFLOAT128by32(B);

            while (A != end)
            {
                a = PhLoadFLOAT128U(A);
                a = PhMultiplyFLOAT128(a, b); // PhDivideFLOAT128(a, b);
                PhStoreFLOAT128U(A, a);

                A += 4;
            }

            Count &= 0x3;
        }
    }

    while (Count--)
    {
        *A++ *= invB;
    }
}

/**
 * Adds one array of integers to another.
 *
 * \param A The destination array to which the source
 * array is added. The array must be 16 byte aligned.
 * \param B The source array. The array must be 16
 * byte aligned.
 * \param Count The number of elements.
 */
VOID PhAddMemoryUlongOriginal(
    _Inout_ PULONG A,
    _In_ PULONG B,
    _In_ ULONG Count
    )
{
#ifndef _ARM64_
    if (PhHasIntrinsics)
    {
        while (Count >= 4)
        {
            __m128i a;
            __m128i b;

            a = _mm_load_si128((__m128i*)A);
            b = _mm_load_si128((__m128i*)B);
            a = _mm_add_epi32(a, b);
            _mm_store_si128((__m128i*)A, a);

            A += 4;
            B += 4;
            Count -= 4;
        }

        switch (Count & 0x3)
        {
        case 0x3:
            *A++ += *B++;
            __fallthrough;
        case 0x2:
            *A++ += *B++;
            __fallthrough;
        case 0x1:
            *A++ += *B++;
            break;
        }
    }
    else
#endif
    {
        while (Count--)
            *A++ += *B++;
    }
}

/**
 * Adds one array of integers to another.
 *
 * \param A The destination array to which the source array is added.
 * \param B The source array.
 * \param Count The number of elements.
 *
 * \remarks For best performance both arrays should be 16-byte aligned (or
 * 32-byte aligned to engage the AVX2 path); unaligned input falls back to the
 * scalar tail.
 */
VOID PhAddMemoryUlong(
    _Inout_ PULONG A,
    _In_ PULONG B,
    _In_ ULONG Count
    )
{
#if defined(_WIN64) && !defined(_ARM64_)
    if (PhHasAVX512 && Count >= 128)
    {
        while (Count >= 16)
        {
            __m512i a = _mm512_loadu_si512((void const*)A);
            __m512i b = _mm512_loadu_si512((void const*)B);
            _mm512_storeu_si512((void*)A, _mm512_add_epi32(a, b));
            A += 16;
            B += 16;
            Count -= 16;
        }

        PhZeroUpper();
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        while (Count >= 8)
        {
            __m256i a = _mm256_loadu_si256((__m256i const*)A);
            __m256i b = _mm256_loadu_si256((__m256i const*)B);
            _mm256_storeu_si256((__m256i*)A, _mm256_add_epi32(a, b));
            A += 8;
            B += 8;
            Count -= 8;
        }

        PhZeroUpper();
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        while (Count >= 4)
        {
            PH_INT128 a = PhLoadINT128U((PLONG)A);
            PH_INT128 b = PhLoadINT128U((PLONG)B);
            PhStoreINT128U((PLONG)A, PhAddINT128by32(a, b));
            A += 4;
            B += 4;
            Count -= 4;
        }
    }

    while (Count--)
        *A++ += *B++;
}

#ifndef _ARM64_
/**
 * Returns the maximum value of an array of floats (AVX2).
 *
 * \param A The array.
 * \param Count The number of array elements, a non-zero multiple of 8.
 * \return The maximum of any single element, or zero if every element is negative.
 * \remarks Kept out of line so MSVC cannot hoist VEX encoded instructions
 * (such as the zero register) into the caller ahead of the PhHasAVX check.
 */
DECLSPEC_NOINLINE
FLOAT PhpMaxMemorySinglesAvx2(
    _In_reads_(Count) PFLOAT A,
    _In_ SIZE_T Count
    )
{
    FLOAT maximum;
    PFLOAT end;
    __m256 a;
    __m256 c;
    __m128 hi;
    __m128 lo;
    __m128 d;

    end = A + Count;
    c = _mm256_setzero_ps();

    while (A != end)
    {
        a = _mm256_loadu_ps(A);
        c = _mm256_max_ps(c, a);

        A += 8;
    }

    c = _mm256_max_ps(c, _mm256_permute_ps(c, _MM_SHUFFLE(2, 3, 0, 1)));  // swap neighbors
    c = _mm256_max_ps(c, _mm256_permute_ps(c, _MM_SHUFFLE(1, 0, 3, 2)));  // swap pairs

    lo = _mm256_castps256_ps128(c);
    hi = _mm256_extractf128_ps(c, 1);
    d = _mm_max_ps(lo, hi);

    d = _mm_max_ps(d, _mm_shuffle_ps(d, d, _MM_SHUFFLE(2, 3, 0, 1)));
    d = _mm_max_ps(d, _mm_shuffle_ps(d, d, _MM_SHUFFLE(1, 0, 3, 2)));
    maximum = _mm_cvtss_f32(d);

    PhZeroUpper();

    return maximum;
}
#endif

/**
 * Returns the maximum value of an array of floats.
 *
 * \param A The array.
 * \param Count The total number of array elements.
 * \return The maximum of any single element.
 */
FLOAT PhMaxMemorySingles(
    _In_ PFLOAT A,
    _In_ SIZE_T Count
    )
{
    FLOAT maximum = 0.0f;

    if (Count == 0)
        return maximum;

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        maximum = PhpMaxMemorySinglesAvx2(A, count);

        A += count;
        Count &= 0x7;
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            FLOAT value;
            PFLOAT end;
            PH_FLOAT128 a;
            PH_FLOAT128 c;

            end = A + count;
            c = PhZeroFLOAT128();

            while (A != end)
            {
                a = PhLoadFLOAT128U(A);
                c = PhMaxFLOAT128(c, a);

                A += 4;
            }

            // Compare adjacent pairs (swap elements within pairs)
            c = PhMaxFLOAT128(c, PhShuffleFLOAT128_2301(c, c));
            // Compare results (swap pairs themselves)
            c = PhMaxFLOAT128(c, PhShuffleFLOAT128_1032(c, c));
            PhStoreFLOAT128LowSingle(&value, c);

            if (maximum < value)
                maximum = value;

            Count &= 0x3;
        }
    }

    while (Count--)
    {
        FLOAT value = *A++;

        if (maximum < value)
            maximum = value;
    }

    return maximum;
}

#ifndef _ARM64_
/**
 * Adds one array of floats to another and returns the maximum (AVX2).
 *
 * \param A The first array.
 * \param B The second array.
 * \param Count The number of array elements, a non-zero multiple of 8.
 * \return The maximum of any single element, or zero if every element is negative.
 * \remarks Kept out of line so MSVC cannot hoist VEX encoded instructions
 * (such as the zero register) into the caller ahead of the PhHasAVX check.
 */
DECLSPEC_NOINLINE
FLOAT PhpAddPlusMaxMemorySinglesAvx2(
    _In_reads_(Count) PFLOAT A,
    _In_reads_(Count) PFLOAT B,
    _In_ SIZE_T Count
    )
{
    FLOAT maximum;
    PFLOAT end;
    __m256 a;
    __m256 b;
    __m256 c;
    __m128 lo;
    __m128 hi;
    __m128 d;

    end = A + Count;
    c = _mm256_setzero_ps();

    while (A != end)
    {
        a = _mm256_loadu_ps(A);
        b = _mm256_loadu_ps(B);
        a = _mm256_add_ps(b, a);
        c = _mm256_max_ps(c, a);

        A += 8;
        B += 8;
    }

    c = _mm256_max_ps(c, _mm256_permute_ps(c, _MM_SHUFFLE(2, 3, 0, 1)));
    c = _mm256_max_ps(c, _mm256_permute_ps(c, _MM_SHUFFLE(1, 0, 3, 2)));

    lo = _mm256_castps256_ps128(c);
    hi = _mm256_extractf128_ps(c, 1);
    d = _mm_max_ps(lo, hi);

    d = _mm_max_ps(d, _mm_shuffle_ps(d, d, _MM_SHUFFLE(2, 3, 0, 1)));
    d = _mm_max_ps(d, _mm_shuffle_ps(d, d, _MM_SHUFFLE(1, 0, 3, 2)));
    maximum = _mm_cvtss_f32(d);

    PhZeroUpper();

    return maximum;
}
#endif

/**
 * Adds one array of floats to another and returns the maximum.
 *
 * \param A The first array.
 * \param B The second array.
 * \param Count The total number of array elements.
 * \return The maximum of any single element.
 */
FLOAT PhAddPlusMaxMemorySingles(
    _Inout_updates_(Count) PFLOAT A,
    _Inout_updates_(Count) PFLOAT B,
    _In_ SIZE_T Count
    )
{
    FLOAT maximum = 0.0f;

    if (Count == 0)
        return maximum;

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        maximum = PhpAddPlusMaxMemorySinglesAvx2(A, B, count);

        A += count;
        B += count;
        Count &= 0x7;
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            FLOAT value;
            PFLOAT end;
            PH_FLOAT128 a;
            PH_FLOAT128 b;
            PH_FLOAT128 c;

            end = A + count;
            c = PhZeroFLOAT128();

            while (A != end)
            {
                a = PhLoadFLOAT128U(A);
                b = PhLoadFLOAT128U(B);
                a = PhAddFLOAT128(b, a);
                c = PhMaxFLOAT128(c, a);

                A += 4;
                B += 4;
            }

            c = PhMaxFLOAT128(c, PhShuffleFLOAT128_2301(c, c));  // swap neighbors
            c = PhMaxFLOAT128(c, PhShuffleFLOAT128_1032(c, c));  // swap pairs
            PhStoreFLOAT128LowSingle(&value, c);

            if (maximum < value)
                maximum = value;

            Count &= 0x3;
        }
    }

    while (Count--)
    {
        FLOAT value = *A++ + *B++;

        if (maximum < value)
            maximum = value;
    }

    return maximum;
}

/**
 * Adds two float arrays element-wise, storing the result in the first array.
 *
 * \param A The destination array; each element receives A[i] + B[i].
 * \param B The array to add to \a A.
 * \param Count The number of elements.
 */
VOID PhAddMemorySingles(
    _Inout_updates_(Count) PFLOAT A,
    _In_reads_(Count) PFLOAT B,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#if defined(_WIN64) && !defined(_ARM64_)
    if (PhHasAVX512 && Count >= 128)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count != 0)
        {
            PFLOAT end = A + count;

            while (A != end)
            {
                _mm512_storeu_ps(A, _mm512_add_ps(_mm512_loadu_ps(A), _mm512_loadu_ps(B)));

                A += 16;
                B += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count != 0)
        {
            PFLOAT end = A + count;

            while (A != end)
            {
                _mm256_storeu_ps(A, _mm256_add_ps(_mm256_loadu_ps(A), _mm256_loadu_ps(B)));

                A += 8;
                B += 8;
            }

            PhZeroUpper();
            Count &= 0x7;
        }
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            PFLOAT end = A + count;

            while (A != end)
            {
                PhStoreFLOAT128U(A, PhAddFLOAT128(PhLoadFLOAT128U(A), PhLoadFLOAT128U(B)));

                A += 4;
                B += 4;
            }

            Count &= 0x3;
        }
    }

    while (Count--)
        *A++ += *B++;
}

/**
 * Sums an array of floats with double precision.
 *
 * \param A The array.
 * \param Count The total number of array elements.
 * \return The sum of all elements.
 */
DECLSPEC_NOINLINE
DOUBLE PhSumMemorySingles(
    _In_reads_(Count) const FLOAT* A,
    _In_ SIZE_T Count
    )
{
    DOUBLE sum = 0.0;
    SIZE_T i = 0;

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        __m256d acc0 = _mm256_setzero_pd();
        __m256d acc1 = _mm256_setzero_pd();

        for (; i + 8 <= Count; i += 8)
        {
            acc0 = _mm256_add_pd(acc0, _mm256_cvtps_pd(_mm_loadu_ps(&A[i])));
            acc1 = _mm256_add_pd(acc1, _mm256_cvtps_pd(_mm_loadu_ps(&A[i + 4])));
        }

        acc0 = _mm256_add_pd(acc0, acc1);
        __m128d lo = _mm256_castpd256_pd128(acc0);
        __m128d hi = _mm256_extractf128_pd(acc0, 1);
        __m128d s = _mm_add_pd(lo, hi);
        s = _mm_add_sd(s, _mm_unpackhi_pd(s, s));
        sum = _mm_cvtsd_f64(s);
        PhZeroUpper();
    }
    else if (PhHasIntrinsics && Count >= 4)
    {
        __m128d acc0 = _mm_setzero_pd();
        __m128d acc1 = _mm_setzero_pd();

        for (; i + 4 <= Count; i += 4)
        {
            __m128 f = _mm_loadu_ps(&A[i]);
            acc0 = _mm_add_pd(acc0, _mm_cvtps_pd(f));
            acc1 = _mm_add_pd(acc1, _mm_cvtps_pd(_mm_movehl_ps(f, f)));
        }

        acc0 = _mm_add_pd(acc0, acc1);
        acc0 = _mm_add_sd(acc0, _mm_unpackhi_pd(acc0, acc0));
        sum = _mm_cvtsd_f64(acc0);
    }
#else
    if (Count >= 4)
    {
        float64x2_t acc0 = vdupq_n_f64(0.0);
        float64x2_t acc1 = vdupq_n_f64(0.0);

        for (; i + 4 <= Count; i += 4)
        {
            float32x4_t f = vld1q_f32(&A[i]);
            acc0 = vaddq_f64(acc0, vcvt_f64_f32(vget_low_f32(f)));
            acc1 = vaddq_f64(acc1, vcvt_f64_f32(vget_high_f32(f)));
        }

        sum = vaddvq_f64(vaddq_f64(acc0, acc1));
    }
#endif

    for (; i < Count; i++)
        sum += (DOUBLE)A[i];

    return sum;
}

/**
 * Converts an array of integers to floats.
 *
 * \param From The source integers.
 * \param To The destination floats.
 * \param Count The number of elements.
 */
VOID PhConvertCopyMemoryUlong(
    _Inout_updates_(Count) PULONG From,
    _Inout_updates_(Count) PFLOAT To,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#if defined(_WIN64) && !defined(_ARM64_)
    // AVX-512 converts unsigned lanes natively (_mm512_cvtepu32_ps), where the
    // AVX2 tier below has to emulate it. Gated on a large count so that short
    // buffers avoid the 512-bit frequency licence.
    if (PhHasAVX512 && Count >= 64)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count != 0)
        {
            PULONG end;

            end = From + count;

            while (From != end)
            {
                _mm512_storeu_ps(To, _mm512_cvtepu32_ps(_mm512_loadu_si512((void const*)From)));

                From += 16;
                To += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count != 0)
        {
            PULONG end;
            __m256i a;
            __m256 b;

            end = From + count;

            while (From != end)
            {
                a = _mm256_loadu_si256((__m256i const*)From);
                b = _mm256_cvtf_epu32(a); // _mm256_cvtepi32_ps
                _mm256_storeu_ps(To, b);

                From += 8;
                To += 8;
            }

            PhZeroUpper();

            Count &= 0x7;
        }
    }
#endif

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            PULONG end;
            PH_INT128 a;
            PH_FLOAT128 b;

            end = From + count;

            while (From != end)
            {
                a = PhLoadINT128U((PLONG)From);
                b = PhConvertUINT128ToFLOAT128(a);
                PhStoreFLOAT128U(To, b);

                From += 4;
                To += 4;
            }

            Count &= 0x3;
        }
    }

    while (Count--)
    {
        *To++ = (FLOAT)*From++;
    }
}

/**
 * Converts an array of 64-bit unsigned integers to floats.
 *
 * \param From The source 64-bit integers.
 * \param To The destination floats.
 * \param Count The number of elements.
 */
VOID PhConvertCopyMemoryUlong64(
    _Inout_updates_(Count) PULONG64 From,
    _Inout_updates_(Count) PFLOAT To,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#ifdef _ARM64_
    if (Count >= 4)
    {
        SIZE_T count = Count & ~(SIZE_T)0x3;
        PULONG64 end = From + count;

        while (From != end)
        {
            uint64x2_t v0 = vld1q_u64(From);
            uint64x2_t v1 = vld1q_u64(From + 2);
            float32x2_t f0 = vcvt_f32_f64(vcvtq_f64_u64(v0));
            float32x4_t result = vcvt_high_f32_f64(f0, vcvtq_f64_u64(v1));

            vst1q_f32(To, result);
            From += 4;
            To += 4;
        }

        Count &= 0x3;
    }
#else
#ifdef _WIN64
    // Direct uint64 -> float single-rounding conversion (AVX-512DQ).
    if (PhHasAVX512 && Count >= 16)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count)
        {
            PULONG64 end = From + count;

            while (From != end)
            {
                __m512i v0 = _mm512_loadu_si512((void const*)From);
                __m512i v1 = _mm512_loadu_si512((void const*)(From + 8));
                __m256 f0 = _mm512_cvtepu64_ps(v0);
                __m256 f1 = _mm512_cvtepu64_ps(v1);

                _mm256_storeu_ps(To, f0);
                _mm256_storeu_ps(To + 8, f1);

                From += 16;
                To += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count)
        {
            PULONG64 end = From + count;
            // Constant for reconstructing float from high/low 32-bit parts.
            const __m256 ps2p32 = _mm256_set1_ps(4294967296.0f); // 2^32
            const __m256 ps2p31 = _mm256_set1_ps(2147483648.0f); // 2^31
            // Mask to de-interleave low and high 32-bit words from 64-bit lanes.
            const __m256i deinterleave_mask = _mm256_setr_epi32(0, 2, 4, 6, 1, 3, 5, 7);
            // Mask to clear the sign bit for correct unsigned conversion.
            const __m256i mask31 = _mm256_set1_epi32(0x7FFFFFFF);

            while (From != end)
            {
                // Load 8 uint64_t values into two 256-bit registers.
                __m256i v0 = _mm256_loadu_si256((__m256i const*)From);       // u0, u1, u2, u3
                __m256i v1 = _mm256_loadu_si256((__m256i const*)(From + 4)); // u4, u5, u6, u7

                // Within each register, shuffle to group low 32-bit parts and high 32-bit parts.
                __m256i shuf0 = _mm256_permutevar8x32_epi32(v0, deinterleave_mask);
                __m256i shuf1 = _mm256_permutevar8x32_epi32(v1, deinterleave_mask);

                // Combine the parts from both registers into all-low and all-high vectors.
                __m256i all_los = _mm256_permute2x128_si256(shuf0, shuf1, 0x20);
                __m256i all_his = _mm256_permute2x128_si256(shuf0, shuf1, 0x31);

                // Convert uint32 -> float by correcting signed conversion.
                __m256 los_ps = _mm256_add_ps(
                    _mm256_cvtepi32_ps(_mm256_and_si256(all_los, mask31)),
                    _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srli_epi32(all_los, 31)), ps2p31)
                    );
                __m256 his_ps = _mm256_add_ps(
                    _mm256_cvtepi32_ps(_mm256_and_si256(all_his, mask31)),
                    _mm256_mul_ps(_mm256_cvtepi32_ps(_mm256_srli_epi32(all_his, 31)), ps2p31)
                    );

                __m256 val = PhHasFMA
                    ? _mm256_fmadd_ps(his_ps, ps2p32, los_ps)
                    : _mm256_add_ps(_mm256_mul_ps(his_ps, ps2p32), los_ps);

                _mm256_storeu_ps(To, val);

                From += 8;
                To += 8;
            }

            PhZeroUpper();

            Count &= 0x7;
        }
    }

    if (PhHasIntrinsics && Count >= 4)
    {
        SIZE_T count = Count & ~0x3;  // Process 4 at a time

        if (count)
        {
            PULONG64 end = From + count;
            const __m128d scale = _mm_set1_pd(4294967296.0);
            const __m128d scale31 = _mm_set1_pd(2147483648.0);
            const __m128i mask31 = _mm_set1_epi32(0x7FFFFFFF);

            while (From != end)
            {
                __m128i v0 = _mm_loadu_si128((__m128i const*)From);
                __m128i v1 = _mm_loadu_si128((__m128i const*)(From + 2));

                __m128i v0_lo = _mm_shuffle_epi32(v0, _MM_SHUFFLE(2, 0, 2, 0));
                __m128i v0_hi = _mm_shuffle_epi32(v0, _MM_SHUFFLE(3, 1, 3, 1));
                __m128i v1_lo = _mm_shuffle_epi32(v1, _MM_SHUFFLE(2, 0, 2, 0));
                __m128i v1_hi = _mm_shuffle_epi32(v1, _MM_SHUFFLE(3, 1, 3, 1));

                __m128d d0_lo = _mm_add_pd(
                    _mm_cvtepi32_pd(_mm_and_si128(v0_lo, mask31)),
                    _mm_mul_pd(_mm_cvtepi32_pd(_mm_srli_epi32(v0_lo, 31)), scale31)
                    );
                __m128d d0_hi = _mm_add_pd(
                    _mm_cvtepi32_pd(_mm_and_si128(v0_hi, mask31)),
                    _mm_mul_pd(_mm_cvtepi32_pd(_mm_srli_epi32(v0_hi, 31)), scale31)
                    );
                __m128d d1_lo = _mm_add_pd(
                    _mm_cvtepi32_pd(_mm_and_si128(v1_lo, mask31)),
                    _mm_mul_pd(_mm_cvtepi32_pd(_mm_srli_epi32(v1_lo, 31)), scale31)
                    );
                __m128d d1_hi = _mm_add_pd(
                    _mm_cvtepi32_pd(_mm_and_si128(v1_hi, mask31)),
                    _mm_mul_pd(_mm_cvtepi32_pd(_mm_srli_epi32(v1_hi, 31)), scale31)
                    );

                __m128d d0 = _mm_add_pd(d0_lo, _mm_mul_pd(d0_hi, scale));
                __m128d d1 = _mm_add_pd(d1_lo, _mm_mul_pd(d1_hi, scale));

                __m128 f0 = _mm_cvtpd_ps(d0);
                __m128 f1 = _mm_cvtpd_ps(d1);

                _mm_storeu_ps(To, _mm_movelh_ps(f0, f1));

                From += 4;
                To += 4;
            }

            Count &= 0x3;
        }
    }
#endif

    while (Count--)
    {
        *To++ = (FLOAT)*From++;
    }
}

/**
 * Converts an array of SIZE_T values to floating-point values.
 *
 * \param From The source array.
 * \param To The destination array.
 * \param Count The number of elements to convert.
 */
VOID PhConvertCopyMemorySizeT(
    _Inout_updates_(Count) PSIZE_T From,
    _Inout_updates_(Count) PFLOAT To,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#if defined(_WIN64)
    PhConvertCopyMemoryUlong64((PULONG64)From, To, Count);
#else
    PhConvertCopyMemoryUlong((PULONG)From, To, Count);
#endif
}

/**
 * Converts an array of floats to integers.
 *
 * \param From The source floats.
 * \param To The destination integers.
 * \param Count The number of elements.
 */
VOID PhConvertCopyMemorySingles(
    _Inout_updates_(Count) PFLOAT From,
    _Inout_updates_(Count) PULONG To,
    _In_ SIZE_T Count
    )
{
    if (Count == 0)
        return;

#if defined(_WIN64) && !defined(_ARM64_)
    // Gated on a large count so that short buffers avoid the 512-bit frequency
    // licence and fall through to the AVX2 tier below.
    if (PhHasAVX512 && Count >= 64)
    {
        SIZE_T count = Count & ~(SIZE_T)0xf;

        if (count != 0)
        {
            PFLOAT end;

            end = From + count;

            while (From != end)
            {
                // Truncate toward zero to match scalar (ULONG) C cast semantics.
                _mm512_storeu_si512((void*)To, _mm512_cvttps_epu32(_mm512_loadu_ps(From)));

                From += 16;
                To += 16;
            }

            PhZeroUpper();
            Count &= 0xf;
        }
    }
#endif

#ifndef _ARM64_
    if (PhHasAVX && Count >= 8)
    {
        SIZE_T count = Count & ~0x7;

        if (count != 0)
        {
            PFLOAT end;
            __m256 a;
            __m256i b;

            end = From + count;

            while (From != end)
            {
                a = _mm256_loadu_ps(From);
                // Truncate toward zero to match scalar (C cast) semantics.
                b = _mm256_cvttps_epi32(a);
                _mm256_storeu_si256((__m256i*)To, b);

                From += 8;
                To += 8;
            }

            PhZeroUpper();

            Count &= 0x7;
        }
    }
#endif

    if (
#ifdef _ARM64_
        PhHasIntrinsics &&
#else
        PhHasAVX512 &&
#endif
        Count >= 4
        )
    {
        SIZE_T count = Count & ~0x3;

        if (count != 0)
        {
            PFLOAT end;
            PH_FLOAT128 a;
            PH_INT128 b;

            end = From + count;

            while (From != end)
            {
                a = PhLoadFLOAT128U(From);
                b = PhConvertFLOAT128ToUINT128Truncate(a); // truncate like the scalar (ULONG) cast
                PhStoreINT128U((PLONG)To, b);

                From += 4;
                To += 4;
            }

            Count &= 0x3;
        }
    }

    while (Count--)
    {
        *To++ = (ULONG)*From++;
    }
}

/**
 * Sums the values in a floating-point circular buffer using double precision.
 *
 * \param Buffer The circular buffer to sum.
 * \return The sum of the stored values, or zero if the buffer is empty.
 */
DOUBLE PhSumCircularBufferFloat(
    _In_ PPH_CIRCULAR_BUFFER_FLOAT Buffer
    )
{
    ULONG tailSize;
    DOUBLE sum;

    if (Buffer->Count == 0)
        return 0.0;

    tailSize = min(Buffer->Count, Buffer->Size - Buffer->Index);
    sum = PhSumMemorySingles(&Buffer->Data[Buffer->Index], tailSize);

    if (Buffer->Count > tailSize)
        sum += PhSumMemorySingles(Buffer->Data, Buffer->Count - tailSize);

    return sum;
}

// based on PhCopyCircularBuffer (FLOAT) (\phlib\circbuf_i.h) (dmex)
/**
 * Copies and converts the contents of a ULONG circular buffer to an array of floating-point values.
 *
 * \param Buffer A circular buffer.
 * \param Destination The destination array.
 * \param Count The number of elements to copy. The count is limited to the number of elements in the buffer.
 */
VOID PhCopyConvertCircularBufferULONG(
    _Inout_ PPH_CIRCULAR_BUFFER_ULONG Buffer,
    _Out_writes_(Count) FLOAT* Destination,
    _In_ ULONG Count
    )
{
    ULONG tailSize;
    ULONG headSize;

    tailSize = (ULONG)(Buffer->Size - Buffer->Index);
    headSize = Buffer->Count - tailSize;

    if (Count > Buffer->Count)
        Count = Buffer->Count;

    if (tailSize >= Count)
    {
        // Convert and copy only a part of the tail.
        PhConvertCopyMemoryUlong(&Buffer->Data[Buffer->Index], Destination, Count);
    }
    else
    {
        // Convert and copy the tail, then only part of the head.
        PhConvertCopyMemoryUlong(&Buffer->Data[Buffer->Index], Destination, tailSize);
        PhConvertCopyMemoryUlong(Buffer->Data, &Destination[tailSize], (Count - tailSize));
    }
}

/**
 * Copies and converts the contents of a ULONG64 circular buffer to an array of floating-point values.
 *
 * \param Buffer A circular buffer.
 * \param Destination The destination array.
 * \param Count The number of elements to copy. The count is limited to the number of elements in the buffer.
 */
VOID PhCopyConvertCircularBufferULONG64(
    _Inout_ PPH_CIRCULAR_BUFFER_ULONG64 Buffer,
    _Out_writes_(Count) FLOAT* Destination,
    _In_ ULONG Count
    )
{
    ULONG tailSize;
    ULONG headSize;

    tailSize = (ULONG)(Buffer->Size - Buffer->Index);
    headSize = Buffer->Count - tailSize;

    if (Count > Buffer->Count)
        Count = Buffer->Count;

    if (tailSize >= Count)
    {
        // Convert and copy only a part of the tail.
        PhConvertCopyMemoryUlong64(&Buffer->Data[Buffer->Index], Destination, Count);
    }
    else
    {
        // Convert and copy the tail, then only part of the head.
        PhConvertCopyMemoryUlong64(&Buffer->Data[Buffer->Index], Destination, tailSize);
        PhConvertCopyMemoryUlong64(Buffer->Data, &Destination[tailSize], (Count - tailSize));
    }
}

/**
 * Copies and converts the contents of a SIZE_T circular buffer to an array of floating-point values.
 *
 * \param Buffer A circular buffer.
 * \param Destination The destination array.
 * \param Count The number of elements to copy. The count is limited to the number of elements in the buffer.
 */
VOID PhCopyConvertCircularBufferSizeT(
    _Inout_ PPH_CIRCULAR_BUFFER_SIZE_T Buffer,
    _Out_writes_(Count) FLOAT* Destination,
    _In_ ULONG Count
    )
{
    ULONG tailSize;
    ULONG headSize;

    tailSize = (ULONG)(Buffer->Size - Buffer->Index);
    headSize = Buffer->Count - tailSize;

    if (Count > Buffer->Count)
        Count = Buffer->Count;

    if (tailSize >= Count)
    {
        PhConvertCopyMemorySizeT(&Buffer->Data[Buffer->Index], Destination, Count);
    }
    else
    {
        PhConvertCopyMemorySizeT(&Buffer->Data[Buffer->Index], Destination, tailSize);
        PhConvertCopyMemorySizeT(Buffer->Data, &Destination[tailSize], (Count - tailSize));
    }
}

/**
 * Counts the number of set bits (1s) in the given 32-bit unsigned integer value.
 *
 * \param Value The 32-bit unsigned integer whose bits are to be counted.
 * \return The number of bits set to 1 in the input value.
 */
ULONG PhCountBits(
    _In_ ULONG Value
    )
{
    if (PhHasPopulationCount)
    {
        return PhPopulationCount32(Value);
    }
    else
    {
        #undef T
        #define T ULONG
        ULONG count;

        // http://graphics.stanford.edu/~seander/bithacks.html#CountBitsSetParallel
        Value = Value - ((Value >> 1) & (T)~(T)0 / 3);
        Value = (Value & (T)~(T)0 / 15 * 3) + ((Value >> 2) & (T)~(T)0 / 15 * 3);
        Value = (Value + (Value >> 4)) & (T)~(T)0 / 255 * 15;
        count = (T)(Value * ((T)~(T)0 / 255)) >> (sizeof(T) - 1) * CHAR_BIT;

        return count;

        //ULONG count = 0;
        //
        //while (Value)
        //{
        //    count++;
        //    Value &= Value - 1;
        //}
        //
        //return count;
    }
}

/**
 * Counts the number of set bits (1s) in the specified ULONG_PTR value.
 *
 * \param Value The ULONG_PTR value whose bits are to be counted.
 * \return The number of bits set to 1 in the input value.
 */
ULONG PhCountBitsUlongPtr(
    _In_ ULONG_PTR Value
    )
{
#if defined(PH_NATIVE_COUNTBITS)
    return RtlNumberOfSetBitsUlongPtr(Value);
#else
#ifdef _WIN64
    if (PhHasPopulationCount)
    {
        return (ULONG)PhPopulationCount64(Value);
    }
    else
#endif
    {
        #undef T
        #define T ULONG
        ULONG count;

        // http://graphics.stanford.edu/~seander/bithacks.html#CountBitsSetParallel
        Value = Value - ((Value >> 1) & (T)~(T)0 / 3);
        Value = (Value & (T)~(T)0 / 15 * 3) + ((Value >> 2) & (T)~(T)0 / 15 * 3);
        Value = (Value + (Value >> 4)) & (T)~(T)0 / 255 * 15;
        count = (T)(Value * ((T)~(T)0 / 255)) >> (sizeof(T) - 1) * CHAR_BIT;

        return count;

        //ULONG count = 0;
        //
        //while (Value)
        //{
        //    count++;
        //    Value &= Value - 1;
        //}
        //
        //return count;
    }
#endif
}

/**
 * Counts the number of set bits in a 64-bit value.
 *
 * \param Value The value.
 * \return The number of set bits.
 */
ULONG PhCountBitsUlong64(
    _In_ ULONG64 Value
    )
{
#if defined(PH_NATIVE_COUNTBITS)
    return RtlNumberOfSetBitsUlong64(Value);
#else
#ifdef _WIN64
    if (PhHasPopulationCount)
    {
        return (ULONG)PhPopulationCount64(Value);
    }
    else
#endif
    {
        #undef T
        #define T ULONG64
        ULONG64 count;

        // SWAR (parallel bit count)
        // http://graphics.stanford.edu/~seander/bithacks.html#CountBitsSetParallel
        Value = Value - ((Value >> 1) & (T)~(T)0 / 3);
        Value = (Value & (T)~(T)0 / 15 * 3) + ((Value >> 2) & (T)~(T)0 / 15 * 3);
        Value = (Value + (Value >> 4)) & (T)~(T)0 / 255 * 15;
        count = (Value * ((T)~(T)0 / 255)) >> ((sizeof(T) - 1) * CHAR_BIT);

        return (ULONG)count;

        // Alternative (slower):
        //
        // ULONG count = 0;
        // while (Value)
        // {
        //     count++;
        //     Value &= Value - 1;
        // }
        // return count;
    }
#endif
}

/**
 * Determines whether a range of bits in a bitmap are all set.
 *
 * \param BitMapHeader The bitmap.
 * \param StartingIndex The index of the first bit.
 * \param Length The number of bits.
 * \return TRUE if all bits in the range are set, otherwise FALSE.
 */
BOOLEAN PhAreBitsSet(
    _In_ PRTL_BITMAP BitMapHeader,
    _In_ ULONG StartingIndex,
    _In_ ULONG Length
    )
{
    ULONG wordIndex;
    ULONG bitOffset;
    ULONG remaining;

    if (!Length || StartingIndex >= BitMapHeader->SizeOfBitMap ||
        Length > BitMapHeader->SizeOfBitMap - StartingIndex)
    {
        return FALSE;
    }

    wordIndex = StartingIndex >> 5;
    bitOffset = StartingIndex & 31;
    remaining = Length;

    if (bitOffset != 0)
    {
        ULONG bitsInWord = min(32 - bitOffset, remaining);
        ULONG mask = (bitsInWord == 32) ? ULONG_MAX : (((1UL << bitsInWord) - 1) << bitOffset);

        if ((BitMapHeader->Buffer[wordIndex] & mask) != mask)
            return FALSE;

        wordIndex++;
        remaining -= bitsInWord;
    }

    while (remaining >= 32)
    {
        if (BitMapHeader->Buffer[wordIndex] != ULONG_MAX)
            return FALSE;

        wordIndex++;
        remaining -= 32;
    }

    if (remaining != 0)
    {
        ULONG mask = (1UL << remaining) - 1;

        if ((BitMapHeader->Buffer[wordIndex] & mask) != mask)
            return FALSE;
    }

    return TRUE;
}

/**
 * Clears a range of bits in a bitmap.
 *
 * \param BitMapHeader The bitmap.
 * \param StartingIndex The index of the first bit.
 * \param NumberToClear The number of bits to clear.
 */
VOID PhClearBits(
    _Inout_ PRTL_BITMAP BitMapHeader,
    _In_ ULONG StartingIndex,
    _In_ ULONG NumberToClear
    )
{
    ULONG wordIndex;
    ULONG bitOffset;
    ULONG remaining;

    if (!NumberToClear)
        return;

    wordIndex = StartingIndex >> 5;
    bitOffset = StartingIndex & 31;
    remaining = NumberToClear;

    if (bitOffset != 0)
    {
        ULONG bitsInWord = min(32 - bitOffset, remaining);
        ULONG mask = (bitsInWord == 32) ? ULONG_MAX : (((1UL << bitsInWord) - 1) << bitOffset);

        BitMapHeader->Buffer[wordIndex] &= ~mask;
        wordIndex++;
        remaining -= bitsInWord;
    }

    if (remaining >= 32)
    {
        ULONG fullWords = remaining >> 5;

        memset(&BitMapHeader->Buffer[wordIndex], 0, (SIZE_T)fullWords * sizeof(ULONG));
        wordIndex += fullWords;
        remaining &= 31;
    }

    if (remaining != 0)
    {
        BitMapHeader->Buffer[wordIndex] &= ~((1UL << remaining) - 1);
    }
}

/**
 * Sets a range of bits in a bitmap.
 *
 * \param BitMapHeader The bitmap.
 * \param StartingIndex The index of the first bit.
 * \param NumberToSet The number of bits to set.
 */
VOID PhSetBits(
    _Inout_ PRTL_BITMAP BitMapHeader,
    _In_ ULONG StartingIndex,
    _In_ ULONG NumberToSet
    )
{
    ULONG wordIndex;
    ULONG bitOffset;
    ULONG remaining;

    if (!NumberToSet)
        return;

    wordIndex = StartingIndex >> 5;
    bitOffset = StartingIndex & 31;
    remaining = NumberToSet;

    if (bitOffset != 0)
    {
        ULONG bitsInWord = min(32 - bitOffset, remaining);
        ULONG mask = (bitsInWord == 32) ? ULONG_MAX : (((1UL << bitsInWord) - 1) << bitOffset);

        BitMapHeader->Buffer[wordIndex] |= mask;
        wordIndex++;
        remaining -= bitsInWord;
    }

    if (remaining >= 32)
    {
        ULONG fullWords = remaining >> 5;

        memset(&BitMapHeader->Buffer[wordIndex], 0xff, (SIZE_T)fullWords * sizeof(ULONG));
        wordIndex += fullWords;
        remaining &= 31;
    }

    if (remaining != 0)
    {
        BitMapHeader->Buffer[wordIndex] |= (1UL << remaining) - 1;
    }
}

/**
 * Counts the number of set bits in a bitmap.
 *
 * \param BitMapHeader The bitmap.
 * \return The number of set bits.
 */
#if defined(_WIN64) && !defined(_ARM64_)
DECLSPEC_NOINLINE
ULONG PhNumberOfSetBitsAvx512(
    _In_reads_(FullWords) PULONG Buffer,
    _In_ ULONG FullWords,
    _Out_ PULONG ConsumedWords
    )
{
    ULONG index = 0;
    ULONG count = 0;

    if (PhHasAVX512VPOPCNTDQ)
    {
        __m512i acc = _mm512_setzero_si512();
        __m256i sum256;
        __m128i sum128;

        for (; index + 16 <= FullWords; index += 16)
        {
            __m512i v = _mm512_loadu_si512((void const*)&Buffer[index]);
            acc = _mm512_add_epi64(acc, _mm512_popcnt_epi64(v));
        }

        sum256 = _mm256_add_epi64(_mm512_castsi512_si256(acc), _mm512_extracti64x4_epi64(acc, 1));
        sum128 = _mm_add_epi64(_mm256_castsi256_si128(sum256), _mm256_extracti128_si256(sum256, 1));
        count = (ULONG)((ULONG64)_mm_cvtsi128_si64(sum128) + (ULONG64)_mm_extract_epi64(sum128, 1));
        PhZeroUpper();
    }

    *ConsumedWords = index;
    return count;
}
#endif

ULONG PhNumberOfSetBits(
    _In_ PRTL_BITMAP BitMapHeader
    )
{
    ULONG index = 0;
    ULONG count = 0;
    ULONG fullWords = BitMapHeader->SizeOfBitMap >> 5;
    ULONG trailingBits = BitMapHeader->SizeOfBitMap & 31;
    PULONG buffer = BitMapHeader->Buffer;

#if defined(_WIN64) && !defined(_ARM64_)
    if (fullWords >= 32)
    {
        count = PhNumberOfSetBitsAvx512(buffer, fullWords, &index);
    }
#endif

#ifdef _WIN64
    if (PhHasPopulationCount)
    {
        for (; index + 2 <= fullWords; index += 2)
        {
            ULONG64 word64;

            memcpy(&word64, &buffer[index], sizeof(ULONG64));
#ifdef _ARM64_
            count += PhCountBitsUlong64(word64);
#else
            count += (ULONG)__popcnt64(word64);
#endif
        }

        if (index < fullWords)
        {
#ifdef _ARM64_
            count += PhCountBits(buffer[index]);
#else
            count += __popcnt(buffer[index]);
#endif
        }

        if (trailingBits)
        {
#ifdef _ARM64_
            count += PhCountBits(buffer[fullWords] & ((1UL << trailingBits) - 1));
#else
            count += __popcnt(buffer[fullWords] & ((1UL << trailingBits) - 1));
#endif
        }

        return count;
    }

    for (; index + 2 <= fullWords; index += 2)
    {
        ULONG64 word64;

        memcpy(&word64, &buffer[index], sizeof(ULONG64));
        count += PhCountBitsUlong64(word64);
    }
#endif

    for (; index < fullWords; index++)
        count += PhCountBits(buffer[index]);

    if (trailingBits)
        count += PhCountBits(buffer[fullWords] & ((1UL << trailingBits) - 1));

    return count;
}

/**
 * Finds a range of clear bits in a bitmap and sets them.
 *
 * \param BitMapHeader The bitmap.
 * \param NumberToFind The number of contiguous clear bits to find.
 * \param HintIndex The index at which to begin searching.
 * \return The index of the first bit in the range, or ULONG_MAX if no range was found.
 */
ULONG PhFindClearBitsAndSet(
    _Inout_ PRTL_BITMAP BitMapHeader,
    _In_ ULONG NumberToFind,
    _In_ ULONG HintIndex
    )
{
    ULONG pass;
    ULONG start;
    ULONG limit;

    if (NumberToFind > BitMapHeader->SizeOfBitMap)
        return ULONG_MAX;

    if (HintIndex >= BitMapHeader->SizeOfBitMap ||
        NumberToFind > BitMapHeader->SizeOfBitMap - HintIndex)
    {
        HintIndex = 0;
    }

    if (!NumberToFind)
        return HintIndex & ~7UL;

    for (pass = 0; pass != 2; pass++)
    {
        start = pass == 0 ? HintIndex : 0;
        if (pass == 0)
        {
            limit = BitMapHeader->SizeOfBitMap;
        }
        else if (NumberToFind - 1 > BitMapHeader->SizeOfBitMap - HintIndex)
        {
            limit = BitMapHeader->SizeOfBitMap;
        }
        else
        {
            limit = HintIndex + NumberToFind - 1;
        }

        if (NumberToFind == 1)
        {
            while (start < limit)
            {
                ULONG wordIndex = start >> 5;
                ULONG bitOffset = start & 31;
                ULONG clearMask = ~BitMapHeader->Buffer[wordIndex];
                ULONG bit;

                clearMask &= (ULONG_MAX << bitOffset);

                if (limit - (wordIndex << 5) < 32)
                {
                    ULONG validBits = limit - (wordIndex << 5);
                    clearMask &= (1UL << validBits) - 1;
                }

                if (_BitScanForward(&bit, clearMask))
                {
                    ULONG found = (wordIndex << 5) + bit;

                    BitMapHeader->Buffer[wordIndex] |= 1UL << bit;
                    return found;
                }

                start = (wordIndex + 1) << 5;
            }

            if (!HintIndex)
                break;

            continue;
        }

        while (start <= limit && NumberToFind <= limit - start)
        {
            ULONG index;
            ULONG wordIndex = start >> 5;
            ULONG bitOffset = start & 31;

            // Fast-skip fully set words and leading set bits using _BitScanForward.
            if (BitMapHeader->Buffer[wordIndex] == ULONG_MAX)
            {
                start = (wordIndex + 1) << 5;
                continue;
            }

            if (FlagOn(BitMapHeader->Buffer[wordIndex], 1UL << bitOffset))
            {
                ULONG clearMask = (~BitMapHeader->Buffer[wordIndex]) & (ULONG_MAX << bitOffset);
                ULONG bit;

                if (_BitScanForward(&bit, clearMask))
                    start = (wordIndex << 5) + bit;
                else
                    start = (wordIndex + 1) << 5;

                continue;
            }

            for (index = 0; index < NumberToFind; index++)
            {
                if (FlagOn(BitMapHeader->Buffer[(start + index) >> 5], 1UL << ((start + index) & 31)))
                    break;
            }

            if (index == NumberToFind)
            {
                PhSetBits(BitMapHeader, start, NumberToFind);
                return start;
            }

            start += index + 1;
        }

        if (!HintIndex)
            break;
    }

    return ULONG_MAX;
}

#pragma region Thread Local Storage (TLS)

/**
 * Allocates a new TLS (Thread Local Storage) index.
 *
 * \return Returns the allocated TLS index as an ULONG value.
 */
ULONG PhTlsAlloc(
    VOID
    )
{
    if (WindowsVersion < WINDOWS_NEW)
    {
        PTEB currentTeb;
        PPEB currentPeb;
        ULONG i;

        currentTeb = NtCurrentTeb();
        currentPeb = currentTeb->ProcessEnvironmentBlock;
        RtlAcquirePebLock();

        for (
            i = RtlFindClearBitsAndSet(currentPeb->TlsBitmap, 1, 0);
            ;
            i = RtlFindClearBitsAndSet(currentPeb->TlsBitmap, 1, 0)
            )
        {
            if (i != ULONG_MAX)
            {
                RtlReleasePebLock();
                currentTeb->TlsSlots[i] = NULL;
                return i;
            }

            if (currentTeb->TlsExpansionSlots)
                break;

            RtlReleasePebLock();
            currentTeb->TlsExpansionSlots = (PVOID*)RtlAllocateHeap(RtlProcessHeap(), HEAP_ZERO_MEMORY, TLS_EXPANSION_SLOTS * sizeof(PVOID));
            if (!currentTeb->TlsExpansionSlots) goto CleanupExit;
            RtlAcquirePebLock();
        }

        i = RtlFindClearBitsAndSet(currentPeb->TlsExpansionBitmap, 1, 0);
        RtlReleasePebLock();

        if (i != ULONG_MAX)
        {
            currentTeb->TlsExpansionSlots[i] = NULL;
            return i + TLS_MINIMUM_AVAILABLE;
        }
    }

CleanupExit:
    //RtlSetLastWin32ErrorAndNtStatusFromNtStatus(STATUS_NO_MEMORY);
    //return ULONG_MAX;
    return TlsAlloc();
}

/**
 * Frees a thread-local storage (TLS) slot previously allocated.
 *
 * \param Index The index of the TLS slot to be freed.
 * \return Returns an NTSTATUS code indicating success or failure of the operation.
 */
NTSTATUS PhTlsFree(
    _In_ ULONG Index
    )
{
    NTSTATUS status;

    if (WindowsVersion < WINDOWS_NEW)
    {
        PTEB currentTeb;
        PPEB currentPeb;
        PRTL_BITMAP bitmap;
        ULONG i;

        currentTeb = NtCurrentTeb();
        currentPeb = currentTeb->ProcessEnvironmentBlock;

        if (Index >= TLS_MINIMUM_AVAILABLE)
        {
            i = Index - TLS_MINIMUM_AVAILABLE;

            if (i >= TLS_EXPANSION_SLOTS)
            {
                return STATUS_INVALID_PARAMETER;
            }

            bitmap = currentPeb->TlsExpansionBitmap;
            Index = i;
        }
        else
        {
            bitmap = currentPeb->TlsBitmap;
        }

        RtlAcquirePebLock();

        if (RtlAreBitsSet(bitmap, Index, 1))
        {
            status = NtSetInformationThread(
                NtCurrentThread(),
                ThreadZeroTlsCell,
                &Index,
                sizeof(ULONG)
                );

            if (NT_SUCCESS(status))
            {
                RtlClearBits(bitmap, Index, 1);
            }
            else
            {
                status = STATUS_INVALID_PARAMETER;
            }
        }
        else
        {
            status = STATUS_INVALID_PARAMETER;
        }

        RtlReleasePebLock();

        return status;
    }
    else
    {
        if (TlsFree(Index))
            status = STATUS_SUCCESS;
        else
            status = PhGetLastWin32ErrorAsNtStatus();

        return status;
    }
}

/**
 * Retrieves the value stored in the thread-local storage (TLS) slot specified by the given index.
 *
 * \param Index The index of the TLS slot to retrieve the value from.
 * \return A pointer to the value stored in the specified TLS slot, or NULL if no value is set.
 */
PVOID PhTlsGetValue(
    _In_ ULONG Index
    )
{
    if (WindowsVersion < WINDOWS_NEW && Index < TLS_MINIMUM_AVAILABLE)
    {
#ifndef PHNT_TEB_INTRINSICS
        return NtCurrentTeb()->TlsSlots[Index];
#else
        return NtReadCurrentTebPVOID(UFIELD_OFFSET(TEB, TlsSlots) + Index * (ULONG)sizeof(PVOID));
#endif
    }

    return TlsGetValue(Index);
}

/**
 * Retrieves the value stored in the thread-local storage (TLS) slot specified by the given index.
 *
 * \param Index The index of the TLS slot to retrieve the value from.
 * \param Value A pointer to a variable that receives the value stored in the specified TLS slot.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhTlsGetValueEx(
    _In_ ULONG Index,
    _Out_ PVOID* Value
    )
{
    if (WindowsVersion < WINDOWS_NEW && Index < TLS_MINIMUM_AVAILABLE)
    {
#ifndef PHNT_TEB_INTRINSICS
        *Value = NtCurrentTeb()->TlsSlots[Index];
#else
        *Value = NtReadCurrentTebPVOID(UFIELD_OFFSET(TEB, TlsSlots) + Index * (ULONG)sizeof(PVOID));
#endif
        return STATUS_SUCCESS;
    }

    *Value = TlsGetValue(Index);
    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Sets the value for a thread-local storage (TLS) slot identified by the specified index.
 *
 * \param Index The index of the TLS slot to set the value for.
 * \param Value The value to set for the TLS slot. Can be NULL.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhTlsSetValue(
    _In_ ULONG Index,
    _In_opt_ PVOID Value
    )
{
    if (WindowsVersion < WINDOWS_NEW && Index < TLS_MINIMUM_AVAILABLE)
    {
        NtCurrentTeb()->TlsSlots[Index] = Value;
        return STATUS_SUCCESS;
    }

    if (TlsSetValue(Index, Value))
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

#pragma endregion

/**
 * Retrieves the last error code generated by the system or the current thread.
 *
 * \return The last error code as an unsigned long value.
 */
_Use_decl_annotations_
ULONG PhGetLastError(
    VOID
    )
{
    if (WindowsVersion < WINDOWS_NEW)
        return NtReadCurrentTebUlong(FIELD_OFFSET(TEB, LastErrorValue)); // NtCurrentTeb()->LastErrorValue
    return GetLastError();
}

/**
 * Sets the last error value for the current thread.
 *
 * \param ErrorValue The error code to set as the last error.
 */
VOID PhSetLastError(
    _In_ ULONG ErrorValue
    )
{
    if (WindowsVersion < WINDOWS_NEW)
        NtCurrentTeb()->LastErrorValue = ErrorValue;
    else
        SetLastError(ErrorValue);
}
