/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2021-2023
 *
 */

#include <phapp.h>
#include <mapldr.h>

// CRT delayload support
// The msvc delayload helper resolves imports using the CRT loader and
// reports failures through its own hooks. This helper resolves imports
// with the phlib loader and raises the NTSTATUS on failure. (dmex)
//
// Plugins forward their __delayLoadHelper2 to PhDelayLoadResolve with
// their own image base (see plugins/include/delayhlp.c). (dmex)

#ifndef PH_NATIVE_DELAYLOAD
static PH_QUEUED_LOCK PhDelayLoadImportLock = PH_QUEUED_LOCK_INIT;

_Must_inspect_result_
static NTSTATUS PhDelayLoadWriteImport(
    _In_ PVOID ImportDirectorySectionAddress,
    _In_ SIZE_T ImportDirectorySectionSize,
    _In_ PIMAGE_THUNK_DATA ThunkAddress,
    _In_ PVOID ProcedureAddress
    )
{
    NTSTATUS status;
    ULONG oldProtection;

    PhAcquireQueuedLockExclusive(&PhDelayLoadImportLock);

    status = PhProtectVirtualMemory(
        NtCurrentProcess(),
        ImportDirectorySectionAddress,
        ImportDirectorySectionSize,
        PAGE_READWRITE,
        &oldProtection
        );

    if (NT_SUCCESS(status))
    {
        InterlockedExchangePointer((PVOID*)ThunkAddress, ProcedureAddress);

        PhProtectVirtualMemory(
            NtCurrentProcess(),
            ImportDirectorySectionAddress,
            ImportDirectorySectionSize,
            oldProtection,
            &oldProtection
            );
    }

    PhReleaseQueuedLockExclusive(&PhDelayLoadImportLock);

    return status;
}
#endif

PVOID NTAPI PhDelayLoadResolve(
    _In_ PVOID ImageBase,
    _In_ PIMAGE_DELAYLOAD_DESCRIPTOR DelayloadDescriptor,
    _In_ PIMAGE_THUNK_DATA ThunkAddress
    )
{
#if !defined(PH_NATIVE_DELAYLOAD)
    BOOLEAN importNeedsFree = FALSE;
    PCSTR importDllName;
    PVOID procedureAddress;
    PVOID moduleHandle;
    PVOID* importHandle;
    NTSTATUS status;
    PIMAGE_THUNK_DATA importEntry;
    PIMAGE_THUNK_DATA importTable;
    PIMAGE_THUNK_DATA importNameTable;
    PIMAGE_NT_HEADERS imageNtHeaders;
    SIZE_T importDirectorySectionSize;
    PVOID importDirectorySectionAddress;

    importDllName = PTR_ADD_OFFSET(ImageBase, DelayloadDescriptor->DllNameRVA);
    importHandle = PTR_ADD_OFFSET(ImageBase, DelayloadDescriptor->ModuleHandleRVA);
    importTable = PTR_ADD_OFFSET(ImageBase, DelayloadDescriptor->ImportAddressTableRVA);
    importNameTable = PTR_ADD_OFFSET(ImageBase, DelayloadDescriptor->ImportNameTableRVA);

    if (!(moduleHandle = InterlockedCompareExchangePointer(importHandle, NULL, NULL)))
    {
        WCHAR importDllNameBuffer[DOS_MAX_PATH_LENGTH] = L"";

        PhZeroExtendToUtf16Buffer(importDllName, strlen(importDllName), importDllNameBuffer);

        if (!(moduleHandle = PhLoadLibrary(importDllNameBuffer)))
        {
            PhRaiseStatus(STATUS_DLL_NOT_FOUND);
        }

        importNeedsFree = TRUE;
    }

    importEntry = PTR_ADD_OFFSET(importNameTable, PTR_SUB_OFFSET(ThunkAddress, importTable));

    if (IMAGE_SNAP_BY_ORDINAL(importEntry->u1.Ordinal))
    {
        USHORT procedureOrdinal = IMAGE_ORDINAL(importEntry->u1.Ordinal);
        procedureAddress = PhGetDllBaseProcedureAddress(moduleHandle, NULL, procedureOrdinal);
    }
    else
    {
        PIMAGE_IMPORT_BY_NAME importByName = PTR_ADD_OFFSET(ImageBase, importEntry->u1.AddressOfData);
        procedureAddress = PhGetDllBaseProcedureAddressWithHint(moduleHandle, importByName->Name, importByName->Hint);
    }

    if (!procedureAddress)
    {
        status = STATUS_ENTRYPOINT_NOT_FOUND;
        goto FailureExit;
    }

    status = PhGetLoaderEntryImageNtHeaders(
        ImageBase,
        &imageNtHeaders
        );
    if (!NT_SUCCESS(status))
    {
        goto FailureExit;
    }

    status = PhGetLoaderEntryImageVaToSection(
        ImageBase,
        imageNtHeaders,
        importTable,
        &importDirectorySectionAddress,
        &importDirectorySectionSize
        );
    if (!NT_SUCCESS(status))
    {
        goto FailureExit;
    }

    status = PhDelayLoadWriteImport(
        importDirectorySectionAddress,
        importDirectorySectionSize,
        ThunkAddress,
        procedureAddress
        );
    if (!NT_SUCCESS(status))
    {
        goto FailureExit;
    }

    if ((InterlockedExchangePointer(importHandle, moduleHandle) == moduleHandle) && importNeedsFree)
    {
        PhFreeLibrary(moduleHandle); // already updated the cache (dmex)
    }

    return procedureAddress;

FailureExit:
    if (importNeedsFree)
        PhFreeLibrary(moduleHandle);

    PhRaiseStatus(status);
    return NULL;
#else
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID (WINAPI* DelayLoadFailureHook)(
        _In_ PCSTR DllName,
        _In_ PCSTR ProcName
        ) = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        DelayLoadFailureHook = PhGetModuleProcAddress(L"kernel32.dll", "DelayLoadFailureHook"); // kernelbase.dll
        PhEndInitOnce(&initOnce);
    }

    return LdrResolveDelayLoadedAPI(
        ImageBase,
        DelayloadDescriptor,
        NULL,
        DelayLoadFailureHook,
        ThunkAddress,
        0
        );
#endif
}

PVOID WINAPI __delayLoadHelper2(
    _In_ PIMAGE_DELAYLOAD_DESCRIPTOR DelayloadDescriptor,
    _In_ PIMAGE_THUNK_DATA ThunkAddress
    )
{
    return PhDelayLoadResolve(NtCurrentImageBase(), DelayloadDescriptor, ThunkAddress);
}
