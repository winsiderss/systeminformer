/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s   2026
 *
 */

#include "agenttools.h"

#define AT_FIND_DEFAULT_SECONDS 20
#define AT_FIND_MAXIMUM_SECONDS 60

typedef struct _AT_FIND_HANDLES_CONTEXT
{
    AT_ROWS Rows;
    PPH_STRING NameContains;
    PPH_STRING TypeName;
    HANDLE ProcessId;
    BOOLEAN HaveProcessId;
    ULONG64 Deadline;
    ULONG Scanned;
    ULONG Named;
    BOOLEAN TimedOut;
} AT_FIND_HANDLES_CONTEXT, *PAT_FIND_HANDLES_CONTEXT;

VOID AtpAddFoundHandle(
    _In_ PAT_FIND_HANDLES_CONTEXT Context,
    _In_ PSYSTEM_HANDLE_TABLE_ENTRY_INFO_EX Entry,
    _In_ PPH_STRING TypeName,
    _In_opt_ PPH_STRING ObjectName,
    _In_opt_ PPH_STRING BestName
    )
{
    PVOID row;
    PPH_PROCESS_ITEM processItem;

    row = PhCreateJsonObject();
    PhAddJsonObjectUInt64(row, "pid", HandleToUlong(Entry->UniqueProcessId));

    // The sequence number goes with the pid so a row can be handed straight to close_handle and
    // be refused if the process has since exited and the pid was reused.
    if (processItem = PhReferenceProcessItem(Entry->UniqueProcessId))
    {
        PhAddJsonObjectUInt64(row, "process_sequence_number", processItem->ProcessSequenceNumber);
        AtJsonAddString(row, "process_name", processItem->ProcessName);
        PhDereferenceObject(processItem);
    }
    else
    {
        AtJsonAddNull(row, "process_sequence_number");
        AtJsonAddNull(row, "process_name");
    }

    AtJsonAddPointer(row, "handle", Entry->HandleValue);
    AtJsonAddString(row, "type", TypeName);
    AtJsonAddString(row, "object_name", ObjectName);
    AtJsonAddString(row, "best_name", BestName);
    AtJsonAddPointer(row, "object_address", Entry->Object);
    AtJsonAddHex(row, "granted_access", Entry->GrantedAccess);

    AtAddRow(&Context->Rows, row);
}

VOID AtpFindHandles(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    AT_FIND_HANDLES_CONTEXT context;
    PSYSTEM_HANDLE_INFORMATION_EX handles;
    PPH_HASHTABLE processHandles;
    PPH_KEY_VALUE_PAIR pair;
    PVOID structured;
    ULONG64 processId;
    ULONG64 seconds = AT_FIND_DEFAULT_SECONDS;
    NTSTATUS status;
    ULONG i;

    RtlZeroMemory(&context, sizeof(AT_FIND_HANDLES_CONTEXT));
    context.NameContains = AtGetArgumentString(Call->Arguments, "name_contains");
    context.TypeName = AtGetArgumentString(Call->Arguments, "type_name");
    context.HaveProcessId = AtGetArgumentUInt64(Call->Arguments, "pid", &processId);

    if (context.HaveProcessId)
        context.ProcessId = UlongToHandle((ULONG)processId);

    // A scan with nothing to match would name every handle on the machine and answer a question
    // nobody asked.
    if (!context.NameContains && !context.TypeName && !context.HaveProcessId)
    {
        AtSetToolError(
            Result,
            "invalid_arguments",
            STATUS_INVALID_PARAMETER,
            L"Give at least one of name_contains, type_name or pid; this searches every handle on the machine."
            );
        PhClearReference(&context.NameContains);
        PhClearReference(&context.TypeName);
        return;
    }

    if (AtGetArgumentUInt64(Call->Arguments, "max_seconds", &seconds))
        seconds = min(max(seconds, 1), AT_FIND_MAXIMUM_SECONDS);

    if (!NT_SUCCESS(status = PhEnumHandlesEx(&handles)))
    {
        AtSetToolStatusError(Result, status, L"Enumerating the handles");
        PhClearReference(&context.NameContains);
        PhClearReference(&context.TypeName);
        return;
    }

    context.Deadline = PhQueryWaitTime() + seconds * PH_TICKS_PER_SEC;

    AtInitializeRows(&context.Rows, Call->Arguments);
    processHandles = PhCreateSimpleHashtable(16);

    for (i = 0; i < handles->NumberOfHandles; i++)
    {
        PSYSTEM_HANDLE_TABLE_ENTRY_INFO_EX entry = &handles->Handles[i];
        HANDLE processHandle;
        PVOID *cached;
        PPH_STRING typeName = NULL;
        PPH_STRING objectName = NULL;
        PPH_STRING bestName = NULL;

        if (PhQueryWaitTime() > context.Deadline)
        {
            context.TimedOut = TRUE;
            break;
        }

        if (context.HaveProcessId && entry->UniqueProcessId != context.ProcessId)
            continue;

        // The type comes from the index alone, with no process opened and no object queried, so
        // a type filter costs nothing and removes almost everything.
        if (context.TypeName)
        {
            PPH_STRING indexName = PhGetObjectTypeIndexName(entry->ObjectTypeIndex);

            if (!indexName)
                continue;

            if (!PhEqualString(indexName, context.TypeName, TRUE))
            {
                PhDereferenceObject(indexName);
                continue;
            }

            PhDereferenceObject(indexName);
        }

        context.Scanned++;

        // The entry, not the value: a cached NULL is the answer that a process could not be
        // opened, and PhFindItemSimpleHashtable2 reports that the same way it reports an entry
        // that was never made, which would retry every unopenable process once per handle.
        if (cached = PhFindItemSimpleHashtable(processHandles, entry->UniqueProcessId))
        {
            processHandle = *cached;
        }
        else
        {
            HANDLE opened = NULL;

            // Duplicating the handle names most objects; a process that will not open is dropped below.
            if (!NT_SUCCESS(PhOpenProcess(&opened, PROCESS_DUP_HANDLE | PROCESS_QUERY_INFORMATION, entry->UniqueProcessId)))
                PhOpenProcess(&opened, PROCESS_QUERY_INFORMATION, entry->UniqueProcessId);

            // Cached either way: a process that cannot be opened must not be retried for every
            // one of its handles.
            PhAddItemSimpleHashtable(processHandles, entry->UniqueProcessId, opened);
            processHandle = opened;
        }

        if (!processHandle)
            continue;

        // File handles can block a name query forever; PhGetHandleInformationEx already asks for
        // those through a thread it can abandon, which is why this can run on the server thread.
        if (NT_SUCCESS(PhGetHandleInformationEx(
            processHandle,
            entry->HandleValue,
            entry->ObjectTypeIndex,
            0,
            NULL,
            NULL,
            &typeName,
            &objectName,
            &bestName,
            NULL
            )))
        {
            context.Named++;

            if (!context.NameContains ||
                AtContainsString(objectName, context.NameContains) ||
                AtContainsString(bestName, context.NameContains))
            {
                AtpAddFoundHandle(&context, entry, typeName, objectName, bestName);
            }
        }

        PhClearReference(&typeName);
        PhClearReference(&objectName);
        PhClearReference(&bestName);
    }

    {
        ULONG enumerationKey = 0;

        while (PhEnumHashtable(processHandles, &pair, &enumerationKey))
        {
            if (pair->Value)
                NtClose(pair->Value);
        }
    }

    PhDereferenceObject(processHandles);
    PhFree(handles);

    structured = PhCreateJsonObject();
    AtAddRows(structured, "handles", &context.Rows);
    PhAddJsonObjectUInt64(structured, "scanned", context.Scanned);
    PhAddJsonObjectUInt64(structured, "named", context.Named);
    // A scan that ran out of time has looked at some of the machine, not all of it, and an empty
    // answer from it means nothing.
    PhAddJsonObjectBoolean(structured, "timed_out", context.TimedOut);
    AtAddSnapshot(structured);

    Result->StructuredContent = structured;

    AtDeleteRows(&context.Rows);
    PhClearReference(&context.NameContains);
    PhClearReference(&context.TypeName);
}

typedef struct _AT_FIND_MODULES_CONTEXT
{
    AT_ROWS Rows;
    PPH_STRING NameContains;
    BOOLEAN UnsignedOnly;
    BOOLEAN Verify;
    BOOLEAN IncludeMappedFiles;
    PPH_HASHTABLE VerifyCache;
    HANDLE ProcessId;
    PPH_STRING ProcessName;
    ULONG64 ProcessSequenceNumber;
    ULONG64 Deadline;
    ULONG Scanned;
    ULONG Verified;
    ULONG Unreadable;
    BOOLEAN TimedOut;
} AT_FIND_MODULES_CONTEXT, *PAT_FIND_MODULES_CONTEXT;

typedef struct _AT_VERIFY_ENTRY
{
    PPH_STRING FileName;
    VERIFY_RESULT Result;
    PPH_STRING Signer;
} AT_VERIFY_ENTRY, *PAT_VERIFY_ENTRY;

static BOOLEAN NTAPI AtpVerifyCacheCompare(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    return PhEqualString(((PAT_VERIFY_ENTRY)Entry1)->FileName, ((PAT_VERIFY_ENTRY)Entry2)->FileName, TRUE);
}

static ULONG NTAPI AtpVerifyCacheHash(
    _In_ PVOID Entry
    )
{
    return PhHashStringRefEx(&((PAT_VERIFY_ENTRY)Entry)->FileName->sr, TRUE, PH_STRING_HASH_X65599);
}

BOOLEAN AtpVerifyModuleCached(
    _In_ PAT_FIND_MODULES_CONTEXT Context,
    _In_ PPH_STRING NativeFileName,
    _Out_ PVERIFY_RESULT VerifyResult,
    _Out_ PPH_STRING* Signer
    )
{
    AT_VERIFY_ENTRY lookup;
    PAT_VERIFY_ENTRY found;
    AT_VERIFY_ENTRY entry;
    PPH_STRING win32FileName;

    *VerifyResult = VrUnknown;
    *Signer = NULL;

    lookup.FileName = NativeFileName;

    if (found = PhFindEntryHashtable(Context->VerifyCache, &lookup))
    {
        *VerifyResult = found->Result;
        PhSetReference(Signer, found->Signer);
        return TRUE;
    }

    // PhVerifyFile takes a Win32 path; the module list carries native ones, and the mismatch is
    // silent - everything reads as unverified.
    if (!(win32FileName = PhGetFileName(NativeFileName)))
        return FALSE;

    RtlZeroMemory(&entry, sizeof(AT_VERIFY_ENTRY));
    entry.FileName = PhReferenceObject(NativeFileName);
    entry.Result = PhVerifyFile(win32FileName->Buffer, &entry.Signer);
    PhDereferenceObject(win32FileName);

    Context->Verified++;
    PhAddEntryHashtable(Context->VerifyCache, &entry);

    *VerifyResult = entry.Result;
    PhSetReference(Signer, entry.Signer);

    return TRUE;
}

_Function_class_(PH_ENUM_GENERIC_MODULES_CALLBACK)
BOOLEAN NTAPI AtpFindModulesCallback(
    _In_ PPH_MODULE_INFO Module,
    _In_opt_ PVOID Context
    )
{
    PAT_FIND_MODULES_CONTEXT context = Context;
    PVOID row;
    VERIFY_RESULT verifyResult = VrUnknown;
    PPH_STRING signer = NULL;
    BOOLEAN verified = FALSE;

    if (!context)
        return FALSE;

    context->Scanned++;

    if (context->NameContains &&
        !AtContainsString(Module->Name, context->NameContains) &&
        !AtContainsFileName(Module->FileName, context->NameContains))
    {
        return TRUE;
    }

    if (context->Verify && Module->FileName)
        verified = AtpVerifyModuleCached(context, Module->FileName, &verifyResult, &signer);

    if (context->UnsignedOnly && (!verified || verifyResult == VrTrusted))
    {
        PhClearReference(&signer);
        return TRUE;
    }

    row = PhCreateJsonObject();
    PhAddJsonObjectUInt64(row, "pid", HandleToUlong(context->ProcessId));
    PhAddJsonObjectUInt64(row, "process_sequence_number", context->ProcessSequenceNumber);
    AtJsonAddString(row, "process_name", context->ProcessName);
    AtJsonAddString(row, "name", Module->Name);
    AtJsonAddWin32FileName(row, "file_path", Module->FileName);
    AtJsonAddStringZ(row, "type", AtModuleTypeString(Module->Type));
    AtJsonAddPointer(row, "base_address", Module->BaseAddress);
    PhAddJsonObjectUInt64(row, "size", Module->Size);

    if (context->Verify)
    {
        AtJsonAddStringZ(row, "signature", verified ? AtVerifyResultString(verifyResult) : NULL);
        AtJsonAddString(row, "signer", signer);
    }
    else
    {
        AtJsonAddNull(row, "signature");
        AtJsonAddNull(row, "signer");
    }

    AtAddRow(&context->Rows, row);
    PhClearReference(&signer);

    return TRUE;
}

VOID AtpFindModules(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    AT_FIND_MODULES_CONTEXT context;
    PPH_PROCESS_ITEM* processItems;
    ULONG numberOfProcessItems;
    PVOID structured;
    ULONG64 processId;
    ULONG64 seconds = AT_FIND_DEFAULT_SECONDS;
    BOOLEAN haveProcessId;
    ULONG i;

    RtlZeroMemory(&context, sizeof(AT_FIND_MODULES_CONTEXT));
    context.NameContains = AtGetArgumentString(Call->Arguments, "name_contains");
    context.UnsignedOnly = AtJsonGetObjectBoolean(Call->Arguments, "unsigned_only");
    context.Verify = context.UnsignedOnly || AtJsonGetObjectBoolean(Call->Arguments, "verify_signatures");
    context.IncludeMappedFiles = AtJsonGetObjectBoolean(Call->Arguments, "include_mapped_files");
    haveProcessId = AtGetArgumentUInt64(Call->Arguments, "pid", &processId);

    if (!context.NameContains && !context.UnsignedOnly && !haveProcessId)
    {
        AtSetToolError(
            Result,
            "invalid_arguments",
            STATUS_INVALID_PARAMETER,
            L"Give at least one of name_contains, unsigned_only or pid; this walks the modules of every process."
            );
        PhClearReference(&context.NameContains);
        return;
    }

    if (AtGetArgumentUInt64(Call->Arguments, "max_seconds", &seconds))
        seconds = min(max(seconds, 1), AT_FIND_MAXIMUM_SECONDS);

    context.Deadline = PhQueryWaitTime() + seconds * PH_TICKS_PER_SEC;
    context.VerifyCache = PhCreateHashtable(sizeof(AT_VERIFY_ENTRY), AtpVerifyCacheCompare, AtpVerifyCacheHash, 64);

    AtInitializeRows(&context.Rows, Call->Arguments);
    PhEnumProcessItems(&processItems, &numberOfProcessItems);

    for (i = 0; i < numberOfProcessItems; i++)
    {
        PPH_PROCESS_ITEM processItem = processItems[i];

        if (PhQueryWaitTime() > context.Deadline)
        {
            context.TimedOut = TRUE;
            break;
        }

        if (haveProcessId && processItem->ProcessId != UlongToHandle((ULONG)processId))
            continue;

        if (!PH_IS_REAL_PROCESS_ID(processItem->ProcessId))
            continue;

        context.ProcessId = processItem->ProcessId;
        context.ProcessName = processItem->ProcessName;
        context.ProcessSequenceNumber = processItem->ProcessSequenceNumber;

        // Mapped images as well as loaded modules. Mapped data files are left out unless asked for:
        // they are not code, so every one is trivially unsigned.
        // A process whose modules cannot be read is counted, not skipped silently: this tool is
        // asked whether a module is loaded anywhere, and "nowhere" has to mean everywhere was looked.
        if (!NT_SUCCESS(PhEnumGenericModules(
            processItem->ProcessId,
            NULL,
            context.IncludeMappedFiles ? (PH_ENUM_GENERIC_MAPPED_FILES | PH_ENUM_GENERIC_MAPPED_IMAGES) : PH_ENUM_GENERIC_MAPPED_IMAGES,
            AtpFindModulesCallback,
            &context
            )))
        {
            context.Unreadable++;
        }
    }

    PhDereferenceObjects(processItems, numberOfProcessItems);
    PhFree(processItems);

    {
        PH_HASHTABLE_ENUM_CONTEXT enumContext;
        PAT_VERIFY_ENTRY entry;

        PhBeginEnumHashtable(context.VerifyCache, &enumContext);

        while (entry = PhNextEnumHashtable(&enumContext))
        {
            PhClearReference(&entry->FileName);
            PhClearReference(&entry->Signer);
        }

        PhDereferenceObject(context.VerifyCache);
    }

    structured = PhCreateJsonObject();
    AtAddRows(structured, "modules", &context.Rows);
    PhAddJsonObjectUInt64(structured, "scanned", context.Scanned);
    PhAddJsonObjectUInt64(structured, "files_verified", context.Verified);
    PhAddJsonObjectUInt64(structured, "unreadable_count", context.Unreadable);
    PhAddJsonObjectBoolean(structured, "timed_out", context.TimedOut);
    AtAddSnapshot(structured);

    Result->StructuredContent = structured;

    AtDeleteRows(&context.Rows);
    PhClearReference(&context.NameContains);
}

typedef struct _AT_FILE_MAPPED_CONTEXT
{
    PVOID Array;
    PPH_STRING Win32FileName;
    PPH_STRING BaseName;
    PPH_PROCESS_ITEM ProcessItem;
    ULONG Count;
    ULONG Unreadable;
} AT_FILE_MAPPED_CONTEXT, *PAT_FILE_MAPPED_CONTEXT;

_Function_class_(PH_ENUM_GENERIC_MODULES_CALLBACK)
BOOLEAN NTAPI AtpFileMappedCallback(
    _In_ PPH_MODULE_INFO Module,
    _In_opt_ PVOID Context
    )
{
    PAT_FILE_MAPPED_CONTEXT context = Context;
    PVOID entry;

    if (!context)
        return FALSE;

    // Skip, not stop: returning FALSE ends the walk for the whole process, and a module with no
    // file name is common enough that it would end most of them at the first entry.
    if (!Module->FileName)
        return TRUE;

    // Base names first; only a match pays for converting the module path to Win32 form.
    {
        PPH_STRING baseName = PhGetBaseName(Module->FileName);
        BOOLEAN sameName;

        if (!baseName)
            return TRUE;

        sameName = PhEqualString(baseName, context->BaseName, TRUE);
        PhDereferenceObject(baseName);

        if (!sameName)
            return TRUE;
    }

    {
        PPH_STRING win32FileName = PhGetFileName(Module->FileName);
        BOOLEAN samePath;

        if (!win32FileName)
            return TRUE;

        samePath = PhEqualString(win32FileName, context->Win32FileName, TRUE);
        PhDereferenceObject(win32FileName);

        if (!samePath)
            return TRUE;
    }

    entry = PhCreateJsonObject();
    PhAddJsonObjectUInt64(entry, "pid", HandleToUlong(context->ProcessItem->ProcessId));
    PhAddJsonObjectUInt64(entry, "process_sequence_number", context->ProcessItem->ProcessSequenceNumber);
    AtJsonAddString(entry, "process_name", context->ProcessItem->ProcessName);
    AtJsonAddStringZ(entry, "type", AtModuleTypeString(Module->Type));
    AtJsonAddPointer(entry, "base_address", Module->BaseAddress);

    PhAddJsonArrayObject(context->Array, entry);
    context->Count++;

    return TRUE;
}

VOID AtpAddFileHandleUsers(
    _In_ PVOID Object,
    _In_ HANDLE FileHandle,
    _Out_ PBOOLEAN Supported
    )
{
    PFILE_PROCESS_IDS_USING_FILE_INFORMATION processIds;
    PVOID array;
    ULONG i;

    *Supported = FALSE;

    if (!NT_SUCCESS(PhGetProcessIdsUsingFile(FileHandle, &processIds)))
    {
        // Not every filesystem answers this. Saying nobody has the file open would be a different
        // claim from saying nobody could be asked.
        AtJsonAddNull(Object, "handle_users");
        return;
    }

    *Supported = TRUE;
    array = PhCreateJsonArray();

    for (i = 0; i < processIds->NumberOfProcessIdsInList; i++)
    {
        HANDLE processId = (HANDLE)processIds->ProcessIdList[i];
        PPH_PROCESS_ITEM processItem;
        PVOID entry;

        entry = PhCreateJsonObject();
        PhAddJsonObjectUInt64(entry, "pid", HandleToUlong(processId));

        if (processItem = PhReferenceProcessItem(processId))
        {
            PhAddJsonObjectUInt64(entry, "process_sequence_number", processItem->ProcessSequenceNumber);
            AtJsonAddString(entry, "process_name", processItem->ProcessName);
            PhDereferenceObject(processItem);
        }
        else
        {
            AtJsonAddNull(entry, "process_sequence_number");
            AtJsonAddNull(entry, "process_name");
        }

        PhAddJsonArrayObject(array, entry);
    }

    PhAddJsonObjectValue(Object, "handle_users", array);
    PhFree(processIds);
}

VOID AtpGetFileUsers(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    PPH_STRING path;
    PPH_STRING nativeFileName = NULL;
    HANDLE fileHandle;
    NTSTATUS status;
    PVOID structured;
    BOOLEAN supported = FALSE;

    if (!(path = AtGetArgumentString(Call->Arguments, "path")))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER, L"path is required.");
        return;
    }

    if (!AtCheckDriveAbsolutePath(path, Result))
    {
        PhClearReference(&path);
        return;
    }

    // Opened for attributes only and shared every way, so asking does not itself put the file in
    // use.
    status = PhCreateFileWin32(
        &fileHandle,
        path->Buffer,
        FILE_READ_ATTRIBUTES | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        FILE_OPEN,
        FILE_SYNCHRONOUS_IO_NONALERT
        );

    if (!NT_SUCCESS(status))
    {
        AtSetToolStatusError(Result, status, L"Opening the file");
        PhDereferenceObject(path);
        return;
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);

    AtpAddFileHandleUsers(structured, fileHandle, &supported);
    PhAddJsonObjectBoolean(structured, "handle_users_supported", supported);

    // The name the module list carries is the native one, and it comes from the handle rather
    // than from the argument so that a Win32 path, a relative path and a native path all match.
    PhGetFileHandleName(fileHandle, &nativeFileName);
    NtClose(fileHandle);

    if (!nativeFileName)
        nativeFileName = PhReferenceObject(path);

    if (AtJsonGetObjectBoolean(Call->Arguments, "skip_mapped"))
    {
        AtJsonAddNull(structured, "mapped_users");
        AtJsonAddNull(structured, "mapped_users_unreadable");
    }
    else
    {
        AT_FILE_MAPPED_CONTEXT context;
        PPH_PROCESS_ITEM* processItems;
        ULONG numberOfProcessItems;
        ULONG i;

        RtlZeroMemory(&context, sizeof(AT_FILE_MAPPED_CONTEXT));
        context.Array = PhCreateJsonArray();
        context.Win32FileName = PhGetFileName(nativeFileName);
        context.BaseName = PhGetBaseName(nativeFileName);

        if (!context.Win32FileName || !context.BaseName)
        {
            PhClearReference(&context.Win32FileName);
            PhClearReference(&context.BaseName);
            AtJsonAddNull(structured, "mapped_users");
            AtJsonAddNull(structured, "mapped_users_unreadable");
            PhFreeJsonObject(context.Array);
            goto FinishExit;
        }

        PhEnumProcessItems(&processItems, &numberOfProcessItems);

        for (i = 0; i < numberOfProcessItems; i++)
        {
            if (!PH_IS_REAL_PROCESS_ID(processItems[i]->ProcessId))
                continue;

            context.ProcessItem = processItems[i];

            if (!NT_SUCCESS(PhEnumGenericModules(
                processItems[i]->ProcessId,
                NULL,
                PH_ENUM_GENERIC_MAPPED_FILES | PH_ENUM_GENERIC_MAPPED_IMAGES,
                AtpFileMappedCallback,
                &context
                )))
            {
                context.Unreadable++;
            }
        }

        PhDereferenceObjects(processItems, numberOfProcessItems);
        PhFree(processItems);

        PhAddJsonObjectValue(structured, "mapped_users", context.Array);
        PhAddJsonObjectUInt64(structured, "mapped_users_unreadable", context.Unreadable);
        PhClearReference(&context.Win32FileName);
        PhClearReference(&context.BaseName);
    }

FinishExit:

    AtJsonAddString(structured, "native_path", nativeFileName);
    AtAddSnapshot(structured);

    Result->StructuredContent = structured;

    PhClearReference(&nativeFileName);
    PhDereferenceObject(path);
}

#define AT_OBJECT_MAX_DEPTH 8

typedef struct _AT_OBJECT_DIRECTORY_CONTEXT
{
    AT_ROWS Rows;
    PPH_STRING TypeName;
    PPH_STRING NameContains;
    ULONG MaximumDepth;
    ULONG Depth;
    PPH_STRING Path;
    ULONG64 Deadline;
    BOOLEAN TimedOut;
    BOOLEAN ResolveLinks;
} AT_OBJECT_DIRECTORY_CONTEXT, *PAT_OBJECT_DIRECTORY_CONTEXT;

NTSTATUS AtpEnumObjectDirectory(
    _In_ PAT_OBJECT_DIRECTORY_CONTEXT Context,
    _In_ PPH_STRING Path
    );

_Function_class_(PH_ENUM_DIRECTORY_OBJECTS)
NTSTATUS NTAPI AtpObjectDirectoryCallback(
    _In_ HANDLE RootDirectory,
    _In_ PPH_STRINGREF Name,
    _In_ PPH_STRINGREF TypeName,
    _In_opt_ PVOID Context
    )
{
    PAT_OBJECT_DIRECTORY_CONTEXT context = Context;
    PPH_STRING childPath;
    BOOLEAN isDirectory;
    PVOID row;

    if (!context)
        return STATUS_NO_MORE_ENTRIES;

    // STATUS_NO_MORE_ENTRIES is the only status PhEnumDirectoryObjects stops on; anything else and
    // it keeps calling back over the rest of the directory.
    if (PhQueryWaitTime() > context->Deadline)
    {
        context->TimedOut = TRUE;
        return STATUS_NO_MORE_ENTRIES;
    }

    isDirectory = PhEqualStringRef2(TypeName, L"Directory", TRUE);

    // The parent path already ends in a separator only when it is the root.
    if (PhEqualString2(context->Path, L"\\", FALSE))
        childPath = PhConcatStringRef2(&context->Path->sr, Name);
    else
    {
        static CONST PH_STRINGREF separator = PH_STRINGREF_INIT(L"\\");

        childPath = PhConcatStringRef3(&context->Path->sr, &separator, Name);
    }

    if ((!context->TypeName || PhEqualStringRef(TypeName, &context->TypeName->sr, TRUE)) &&
        (!context->NameContains || AtContainsString(childPath, context->NameContains)))
    {
        row = PhCreateJsonObject();
        AtJsonAddStringRef(row, "name", Name);
        AtJsonAddString(row, "path", childPath);
        AtJsonAddStringRef(row, "type", TypeName);
        PhAddJsonObjectUInt64(row, "depth", context->Depth);

        // A symbolic link is only interesting for what it points at; \GLOBAL?? is mostly links.
        if (context->ResolveLinks && PhEqualStringRef2(TypeName, L"SymbolicLink", TRUE))
        {
            PPH_STRING target = NULL;

            if (NT_SUCCESS(PhQuerySymbolicLinkObject(&target, RootDirectory, Name)))
            {
                AtJsonAddString(row, "target", target);
                PhClearReference(&target);
            }
            else
            {
                AtJsonAddNull(row, "target");
            }
        }
        else
        {
            AtJsonAddNull(row, "target");
        }

        AtAddRow(&context->Rows, row);
    }

    if (isDirectory && context->Depth + 1 < context->MaximumDepth)
    {
        PPH_STRING parentPath = context->Path;

        context->Depth++;
        context->Path = childPath;

        AtpEnumObjectDirectory(context, childPath);

        context->Path = parentPath;
        context->Depth--;
    }

    PhDereferenceObject(childPath);

    return STATUS_SUCCESS;
}

NTSTATUS AtpEnumObjectDirectory(
    _In_ PAT_OBJECT_DIRECTORY_CONTEXT Context,
    _In_ PPH_STRING Path
    )
{
    NTSTATUS status;
    HANDLE directoryHandle;

    status = PhOpenDirectoryObject(&directoryHandle, DIRECTORY_QUERY, NULL, &Path->sr);

    if (!NT_SUCCESS(status))
        return status;

    status = PhEnumDirectoryObjects(directoryHandle, AtpObjectDirectoryCallback, Context);

    NtClose(directoryHandle);

    return status;
}

VOID AtpListObjectDirectory(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    AT_OBJECT_DIRECTORY_CONTEXT context;
    PPH_STRING path;
    PVOID structured;
    PVOID resolveMember;
    ULONG64 depth = 1;
    ULONG64 seconds = AT_FIND_DEFAULT_SECONDS;
    NTSTATUS status;

    RtlZeroMemory(&context, sizeof(AT_OBJECT_DIRECTORY_CONTEXT));

    if (!(path = AtGetArgumentString(Call->Arguments, "path")))
        path = PhCreateString(L"\\");

    context.TypeName = AtGetArgumentString(Call->Arguments, "type_name");
    context.NameContains = AtGetArgumentString(Call->Arguments, "name_contains");
    context.MaximumDepth = 1;
    context.ResolveLinks = TRUE;

    if (resolveMember = AtJsonGetObjectMember(Call->Arguments, "resolve_links", PH_JSON_OBJECT_TYPE_BOOLEAN))
        context.ResolveLinks = AtJsonGetObjectBoolean(Call->Arguments, "resolve_links");

    if (AtGetArgumentUInt64(Call->Arguments, "depth", &depth))
        context.MaximumDepth = (ULONG)min(max(depth, 1), AT_OBJECT_MAX_DEPTH);

    if (AtGetArgumentUInt64(Call->Arguments, "max_seconds", &seconds))
        seconds = min(max(seconds, 1), AT_FIND_MAXIMUM_SECONDS);

    context.Deadline = PhQueryWaitTime() + seconds * PH_TICKS_PER_SEC;
    context.Path = path;

    AtInitializeRows(&context.Rows, Call->Arguments);

    status = AtpEnumObjectDirectory(&context, path);

    if (!NT_SUCCESS(status) && status != STATUS_TIMEOUT && context.Rows.Rows->Count == 0)
    {
        AtSetToolStatusError(Result, status, L"Opening the object directory");
        AtDeleteRows(&context.Rows);
        PhClearReference(&context.TypeName);
        PhClearReference(&context.NameContains);
        PhDereferenceObject(path);
        return;
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);
    AtAddRows(structured, "objects", &context.Rows);
    PhAddJsonObjectBoolean(structured, "timed_out", context.TimedOut);
    AtAddSnapshot(structured);

    Result->StructuredContent = structured;

    AtDeleteRows(&context.Rows);
    PhClearReference(&context.TypeName);
    PhClearReference(&context.NameContains);
    PhDereferenceObject(path);
}

typedef enum _AT_OBJECT_KIND
{
    AtObjectKindOther,
    AtObjectKindDirectory,
    AtObjectKindSymbolicLink,
    AtObjectKindMutant,
    AtObjectKindEvent,
    AtObjectKindSemaphore,
    AtObjectKindTimer,
    AtObjectKindSection,
    AtObjectKindJob,
    AtObjectKindKeyedEvent,
    AtObjectKindIoCompletion,
    AtObjectKindDriver
} AT_OBJECT_KIND;

typedef struct _AT_OBJECT_LOOKUP_CONTEXT
{
    PH_STRINGREF Name;
    PPH_STRING TypeName;
} AT_OBJECT_LOOKUP_CONTEXT, *PAT_OBJECT_LOOKUP_CONTEXT;

AT_OBJECT_KIND AtpObjectKindFromTypeName(
    _In_opt_ PPH_STRING TypeName
    )
{
    if (PhIsNullOrEmptyString(TypeName))
        return AtObjectKindOther;

    if (PhEqualString2(TypeName, L"Directory", TRUE))
        return AtObjectKindDirectory;
    if (PhEqualString2(TypeName, L"SymbolicLink", TRUE))
        return AtObjectKindSymbolicLink;
    if (PhEqualString2(TypeName, L"Mutant", TRUE))
        return AtObjectKindMutant;
    if (PhEqualString2(TypeName, L"Event", TRUE))
        return AtObjectKindEvent;
    if (PhEqualString2(TypeName, L"Semaphore", TRUE))
        return AtObjectKindSemaphore;
    if (PhEqualString2(TypeName, L"Timer", TRUE) || PhEqualString2(TypeName, L"IRTimer", TRUE))
        return AtObjectKindTimer;
    if (PhEqualString2(TypeName, L"Section", TRUE))
        return AtObjectKindSection;
    if (PhEqualString2(TypeName, L"Job", TRUE))
        return AtObjectKindJob;
    if (PhEqualString2(TypeName, L"KeyedEvent", TRUE))
        return AtObjectKindKeyedEvent;
    if (PhEqualString2(TypeName, L"IoCompletion", TRUE))
        return AtObjectKindIoCompletion;
    if (PhEqualString2(TypeName, L"Driver", TRUE))
        return AtObjectKindDriver;

    return AtObjectKindOther;
}

ACCESS_MASK AtpObjectQueryAccess(
    _In_ AT_OBJECT_KIND Kind
    )
{
    switch (Kind)
    {
    case AtObjectKindDirectory:
        return DIRECTORY_QUERY;
    case AtObjectKindSymbolicLink:
        return SYMBOLIC_LINK_QUERY;
    case AtObjectKindMutant:
        return MUTANT_QUERY_STATE;
    case AtObjectKindEvent:
        return EVENT_QUERY_STATE;
    case AtObjectKindSemaphore:
        return SEMAPHORE_QUERY_STATE;
    case AtObjectKindTimer:
        return TIMER_QUERY_STATE;
    case AtObjectKindSection:
        return SECTION_QUERY;
    case AtObjectKindJob:
        return JOB_OBJECT_QUERY;
    case AtObjectKindIoCompletion:
        return IO_COMPLETION_QUERY_STATE;
    }

    return 0;
}

NTSTATUS AtpOpenNamespaceObject(
    _Out_ PHANDLE Handle,
    _In_ AT_OBJECT_KIND Kind,
    _In_ PPH_STRING Path,
    _In_ ACCESS_MASK DesiredAccess
    )
{
    NTSTATUS status;
    UNICODE_STRING objectName;
    OBJECT_ATTRIBUTES objectAttributes;

    *Handle = NULL;

    if (Kind == AtObjectKindDriver)
        return PhOpenDriver(Handle, DesiredAccess, NULL, &Path->sr);

    if (!PhStringRefToUnicodeString(&Path->sr, &objectName))
        return STATUS_NAME_TOO_LONG;

    InitializeObjectAttributes(&objectAttributes, &objectName, OBJ_CASE_INSENSITIVE, NULL, NULL);

    switch (Kind)
    {
    case AtObjectKindDirectory:
        status = NtOpenDirectoryObject(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindSymbolicLink:
        status = NtOpenSymbolicLinkObject(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindMutant:
        status = NtOpenMutant(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindEvent:
        status = NtOpenEvent(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindSemaphore:
        status = NtOpenSemaphore(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindTimer:
        status = NtOpenTimer(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindSection:
        status = NtOpenSection(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindJob:
        status = NtOpenJobObject(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindKeyedEvent:
        status = NtOpenKeyedEvent(Handle, DesiredAccess, &objectAttributes);
        break;
    case AtObjectKindIoCompletion:
        status = NtOpenIoCompletion(Handle, DesiredAccess, &objectAttributes);
        break;
    default:
        status = STATUS_NOT_SUPPORTED;
        break;
    }

    return status;
}

_Function_class_(PH_ENUM_DIRECTORY_OBJECTS)
NTSTATUS NTAPI AtpObjectLookupCallback(
    _In_ HANDLE RootDirectory,
    _In_ PPH_STRINGREF Name,
    _In_ PPH_STRINGREF TypeName,
    _In_opt_ PVOID Context
    )
{
    PAT_OBJECT_LOOKUP_CONTEXT context = Context;

    if (!context)
        return STATUS_NO_MORE_ENTRIES;

    if (!PhEqualStringRef(Name, &context->Name, TRUE))
        return STATUS_SUCCESS;

    context->TypeName = PhCreateString2(TypeName);

    return STATUS_NO_MORE_ENTRIES;
}

PPH_STRING AtpLookupObjectTypeName(
    _In_ PPH_STRING Path,
    _Out_ PNTSTATUS DirectoryStatus
    )
{
    AT_OBJECT_LOOKUP_CONTEXT context;
    PH_STRINGREF directoryPart;
    PH_STRINGREF namePart;
    PPH_STRING directoryName;
    HANDLE directoryHandle;

    *DirectoryStatus = STATUS_SUCCESS;

    if (PhEqualString2(Path, L"\\", FALSE))
        return PhCreateString(L"Directory");

    if (!PhSplitStringRefAtLastChar(&Path->sr, OBJ_NAME_PATH_SEPARATOR, &directoryPart, &namePart))
    {
        *DirectoryStatus = STATUS_OBJECT_PATH_INVALID;
        return NULL;
    }

    RtlZeroMemory(&context, sizeof(AT_OBJECT_LOOKUP_CONTEXT));
    context.Name = namePart;

    directoryName = directoryPart.Length != 0 ? PhCreateString2(&directoryPart) : PhCreateString(L"\\");

    *DirectoryStatus = PhOpenDirectoryObject(&directoryHandle, DIRECTORY_QUERY, NULL, &directoryName->sr);

    if (NT_SUCCESS(*DirectoryStatus))
    {
        PhEnumDirectoryObjects(directoryHandle, AtpObjectLookupCallback, &context);
        NtClose(directoryHandle);
    }

    PhDereferenceObject(directoryName);

    return context.TypeName;
}

VOID AtpAddMutantDetails(
    _In_ PVOID Structured,
    _In_ HANDLE Handle
    )
{
    MUTANT_BASIC_INFORMATION basicInfo;
    MUTANT_OWNER_INFORMATION ownerInfo;
    PVOID details;

    if (!NT_SUCCESS(NtQueryMutant(Handle, MutantBasicInformation, &basicInfo, sizeof(basicInfo), NULL)))
        return;

    details = PhCreateJsonObject();
    PhAddJsonObjectInt64(details, "count", basicInfo.CurrentCount);
    PhAddJsonObjectBoolean(details, "owned_by_caller", !!basicInfo.OwnedByCaller);
    PhAddJsonObjectBoolean(details, "abandoned", !!basicInfo.AbandonedState);

    // The owner is the interesting half: a held mutex names the thread that is holding up everyone
    // else waiting on it. It is only reported while the mutex is actually owned.
    if (NT_SUCCESS(NtQueryMutant(Handle, MutantOwnerInformation, &ownerInfo, sizeof(ownerInfo), NULL)) &&
        ownerInfo.ClientId.UniqueProcess)
    {
        PVOID owner = PhCreateJsonObject();
        PPH_PROCESS_ITEM processItem;

        if (processItem = PhReferenceProcessItem(ownerInfo.ClientId.UniqueProcess))
        {
            AtFillProcessIdentity(owner, processItem);
            PhDereferenceObject(processItem);
        }
        else
        {
            PhAddJsonObjectUInt64(owner, "pid", HandleToUlong(ownerInfo.ClientId.UniqueProcess));
        }

        PhAddJsonObjectUInt64(owner, "tid", HandleToUlong(ownerInfo.ClientId.UniqueThread));
        PhAddJsonObjectValue(details, "owner", owner);
    }
    else
    {
        AtJsonAddNull(details, "owner");
    }

    PhAddJsonObjectValue(Structured, "mutant", details);
}

VOID AtpAddSectionDetails(
    _In_ PVOID Structured,
    _In_ HANDLE Handle
    )
{
    SECTION_BASIC_INFORMATION basicInfo;
    SECTION_IMAGE_INFORMATION imageInfo;
    BOOLEAN haveImage;

    if (!NT_SUCCESS(NtQuerySection(Handle, SectionBasicInformation, &basicInfo, sizeof(basicInfo), NULL)))
        return;

    haveImage = FlagOn(basicInfo.AllocationAttributes, SEC_IMAGE) &&
        NT_SUCCESS(NtQuerySection(Handle, SectionImageInformation, &imageInfo, sizeof(imageInfo), NULL));

    // Naming the backing file needs SECTION_MAP_READ; this scan opens SECTION_QUERY alone.
    AtAddSectionInfo(Structured, &basicInfo, haveImage ? &imageInfo : NULL, NULL);
}

VOID AtpAddJobDetails(
    _In_ PVOID Structured,
    _In_ HANDLE Handle
    )
{
    PJOBOBJECT_BASIC_PROCESS_ID_LIST processIdList;
    PVOID details;
    PVOID array;
    ULONG i;

    if (!NT_SUCCESS(PhGetJobProcessIdList(Handle, &processIdList)))
        return;

    details = PhCreateJsonObject();
    PhAddJsonObjectUInt64(details, "assigned_process_count", processIdList->NumberOfAssignedProcesses);

    array = PhCreateJsonArray();

    for (i = 0; i < processIdList->NumberOfProcessIdsInList; i++)
    {
        PVOID row = PhCreateJsonObject();
        HANDLE processId = (HANDLE)processIdList->ProcessIdList[i];
        PPH_PROCESS_ITEM processItem;

        if (processItem = PhReferenceProcessItem(processId))
        {
            AtFillProcessIdentity(row, processItem);
            PhDereferenceObject(processItem);
        }
        else
        {
            PhAddJsonObjectUInt64(row, "pid", HandleToUlong(processId));
        }

        PhAddJsonArrayObject(array, row);
    }

    PhAddJsonObjectValue(details, "processes", array);
    PhAddJsonObjectValue(Structured, "job", details);
    PhFree(processIdList);
}

#define AT_DRVO_UNLOAD_INVOKED 0x00000001
#define AT_DRVO_LEGACY_DRIVER 0x00000002
#define AT_DRVO_BUILTIN_DRIVER 0x00000004
#define AT_DRVO_REINIT_REGISTERED 0x00000008
#define AT_DRVO_INITIALIZED 0x00000010
#define AT_DRVO_BOOTREINIT_REGISTERED 0x00000020
#define AT_DRVO_LEGACY_RESOURCES 0x00000040

VOID AtpAddDriverBasicInformation(
    _In_ PVOID Details,
    _In_ HANDLE Handle
    )
{
    static CONST ULONG driverFlags[] =
    {
        AT_DRVO_UNLOAD_INVOKED, AT_DRVO_LEGACY_DRIVER, AT_DRVO_BUILTIN_DRIVER,
        AT_DRVO_REINIT_REGISTERED, AT_DRVO_INITIALIZED, AT_DRVO_BOOTREINIT_REGISTERED,
        AT_DRVO_LEGACY_RESOURCES
    };
    static CONST PWSTR driverNames[] =
    {
        L"unload_invoked", L"legacy_driver", L"builtin_driver",
        L"reinit_registered", L"initialized", L"bootreinit_registered",
        L"legacy_resources"
    };
    KPH_DRIVER_BASIC_INFORMATION basicInfo;

    RtlZeroMemory(&basicInfo, sizeof(basicInfo));

    if (NT_SUCCESS(KphQueryInformationDriver(
        Handle,
        KphDriverBasicInformation,
        &basicInfo,
        sizeof(basicInfo),
        NULL
        )))
    {
        AtJsonAddPointer(Details, "start_address", basicInfo.DriverStart);
        PhAddJsonObjectUInt64(Details, "size", basicInfo.DriverSize);
        AtJsonAddHex(Details, "flags", basicInfo.Flags);
        AtJsonAddFlagStrings(Details, "flag_names", basicInfo.Flags,
            driverFlags, driverNames, RTL_NUMBER_OF(driverFlags));
    }
    else
    {
        AtJsonAddNull(Details, "start_address");
        AtJsonAddNull(Details, "size");
        AtJsonAddNull(Details, "flags");
        AtJsonAddNull(Details, "flag_names");
    }
}

/**
 * Answers whether two driver handles name the same driver object, which is how a device with
 * nothing attached beneath it is told from one sitting on a stack.
 */
BOOLEAN AtpSameDriverObject(
    _In_ HANDLE FirstHandle,
    _In_ HANDLE SecondHandle
    )
{
    PPH_STRING first;
    PPH_STRING second;
    BOOLEAN same = FALSE;

    if (!NT_SUCCESS(PhGetDriverName(FirstHandle, &first)))
        return FALSE;

    if (NT_SUCCESS(PhGetDriverName(SecondHandle, &second)))
    {
        same = PhEqualString(first, second, TRUE);
        PhDereferenceObject(second);
    }

    PhDereferenceObject(first);

    return same;
}

PVOID AtpCreateDriverDetails(
    _In_ HANDLE Handle
    )
{
    PVOID details;
    PPH_STRING string;

    details = PhCreateJsonObject();

    if (NT_SUCCESS(PhGetDriverName(Handle, &string)))
    {
        AtJsonAddString(details, "name", string);
        PhDereferenceObject(string);
    }
    else
    {
        AtJsonAddNull(details, "name");
    }

    if (NT_SUCCESS(PhGetDriverImageFileName(Handle, &string)))
    {
        AtJsonAddString(details, "image_file_name", string);
        AtJsonAddWin32FileName(details, "image_path", string);
        PhDereferenceObject(string);
    }
    else
    {
        AtJsonAddNull(details, "image_file_name");
        AtJsonAddNull(details, "image_path");
    }

    if (NT_SUCCESS(PhGetDriverServiceKeyName(Handle, &string)))
    {
        AtJsonAddString(details, "service_key_name", string);
        PhDereferenceObject(string);
    }
    else
    {
        AtJsonAddNull(details, "service_key_name");
    }

    AtpAddDriverBasicInformation(details, Handle);

    return details;
}

VOID AtpAddDriverDetails(
    _In_ PVOID Structured,
    _In_ HANDLE Handle
    )
{
    PhAddJsonObjectValue(Structured, "driver", AtpCreateDriverDetails(Handle));
}

VOID AtpAddDeviceDriver(
    _In_ PVOID Structured,
    _In_ PCSTR Key,
    _In_opt_ HANDLE Handle
    )
{
    if (Handle)
        PhAddJsonObjectValue(Structured, Key, AtpCreateDriverDetails(Handle));
    else
        AtJsonAddNull(Structured, Key);
}


VOID AtpAddObjectDetails(
    _In_ PVOID Structured,
    _In_ AT_OBJECT_KIND Kind,
    _In_ HANDLE Handle
    )
{
    switch (Kind)
    {
    case AtObjectKindMutant:
        AtpAddMutantDetails(Structured, Handle);
        break;
    case AtObjectKindEvent:
        {
            EVENT_BASIC_INFORMATION basicInfo;

            if (NT_SUCCESS(NtQueryEvent(Handle, EventBasicInformation, &basicInfo, sizeof(basicInfo), NULL)))
            {
                PVOID details = PhCreateJsonObject();

                AtJsonAddStringZ(details, "event_type",
                    basicInfo.EventType == NotificationEvent ? L"notification" : L"synchronization");
                PhAddJsonObjectBoolean(details, "signaled", !!basicInfo.EventState);
                PhAddJsonObjectValue(Structured, "event", details);
            }
        }
        break;
    case AtObjectKindSemaphore:
        {
            SEMAPHORE_BASIC_INFORMATION basicInfo;

            if (NT_SUCCESS(NtQuerySemaphore(Handle, SemaphoreBasicInformation, &basicInfo, sizeof(basicInfo), NULL)))
            {
                PVOID details = PhCreateJsonObject();

                PhAddJsonObjectInt64(details, "count", basicInfo.CurrentCount);
                PhAddJsonObjectInt64(details, "maximum_count", basicInfo.MaximumCount);
                PhAddJsonObjectValue(Structured, "semaphore", details);
            }
        }
        break;
    case AtObjectKindTimer:
        {
            TIMER_BASIC_INFORMATION basicInfo;

            if (NT_SUCCESS(NtQueryTimer(Handle, TimerBasicInformation, &basicInfo, sizeof(basicInfo), NULL)))
            {
                PVOID details = PhCreateJsonObject();

                PhAddJsonObjectBoolean(details, "signaled", !!basicInfo.TimerState);

                // What is left is a positive interval, not the negative one a relative time is set
                // with: a timer set an hour out answers 36000000000 here. It means nothing once the
                // timer has signalled.
                if (!basicInfo.TimerState && basicInfo.RemainingTime.QuadPart > 0)
                    AtJsonAddDuration(details, "remaining", (ULONG64)basicInfo.RemainingTime.QuadPart);
                else
                    AtJsonAddNull(details, "remaining");

                PhAddJsonObjectValue(Structured, "timer", details);
            }
        }
        break;
    case AtObjectKindSection:
        AtpAddSectionDetails(Structured, Handle);
        break;
    case AtObjectKindJob:
        AtpAddJobDetails(Structured, Handle);
        break;
    case AtObjectKindDriver:
        AtpAddDriverDetails(Structured, Handle);
        break;
    }
}

VOID AtpGetObjectInfo(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    static CONST ULONG attributeFlags[] =
    {
        OBJ_INHERIT, OBJ_PERMANENT, OBJ_EXCLUSIVE, OBJ_CASE_INSENSITIVE,
        OBJ_OPENIF, OBJ_OPENLINK, OBJ_KERNEL_HANDLE, OBJ_FORCE_ACCESS_CHECK
    };
    static CONST PWSTR attributeNames[] =
    {
        L"inherit", L"permanent", L"exclusive", L"case_insensitive",
        L"open_if", L"open_link", L"kernel_handle", L"force_access_check"
    };
    NTSTATUS status;
    NTSTATUS directoryStatus = STATUS_SUCCESS;
    PPH_STRING path;
    PPH_STRING typeName;
    PPH_STRING target = NULL;
    AT_OBJECT_KIND kind;
    ACCESS_MASK queryAccess;
    HANDLE objectHandle = NULL;
    PVOID structured;

    if (!(path = AtGetArgumentString(Call->Arguments, "path")))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER, L"path is required");
        return;
    }

    if (!(typeName = AtGetArgumentString(Call->Arguments, "type_name")))
        typeName = AtpLookupObjectTypeName(path, &directoryStatus);

    kind = AtpObjectKindFromTypeName(typeName);
    queryAccess = AtpObjectQueryAccess(kind);

    // READ_CONTROL is what the security descriptor needs and the type access is what the state needs;
    // ask for both, then for each alone, so one being refused does not cost the other.
    status = AtpOpenNamespaceObject(&objectHandle, kind, path, queryAccess | READ_CONTROL);

    if (!NT_SUCCESS(status) && queryAccess)
        status = AtpOpenNamespaceObject(&objectHandle, kind, path, queryAccess);

    if (!NT_SUCCESS(status))
        status = AtpOpenNamespaceObject(&objectHandle, kind, path, READ_CONTROL);

    if (kind == AtObjectKindSymbolicLink)
        PhQuerySymbolicLinkObject(&target, NULL, &path->sr);

    // Either the parent directory could not be listed - \Driver needs elevation - or the name is
    // not there. Different answers.
    if (!objectHandle && !target && PhIsNullOrEmptyString(typeName))
    {
        if (!NT_SUCCESS(directoryStatus))
            AtSetToolStatusError(Result, directoryStatus, L"Listing the parent directory");
        else
            AtSetToolStatusError(Result, STATUS_OBJECT_NAME_NOT_FOUND, L"Finding the object");
        PhClearReference(&typeName);
        PhDereferenceObject(path);
        return;
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);
    AtJsonAddString(structured, "type", typeName);
    PhAddJsonObjectBoolean(structured, "opened", !!objectHandle);

    if (objectHandle)
    {
        OBJECT_BASIC_INFORMATION basicInfo;
        PPH_STRING sddl;
        PPH_STRING queriedTypeName;

        AtJsonAddNull(structured, "open_error");

        if (NT_SUCCESS(PhGetHandleInformation(
            NtCurrentProcess(),
            objectHandle,
            ULONG_MAX,
            &basicInfo,
            &queriedTypeName,
            NULL,
            NULL
            )))
        {
            // The type the object itself reports, rather than the one the directory listing gave.
            if (!PhIsNullOrEmptyString(queriedTypeName))
                AtJsonAddString(structured, "type", queriedTypeName);

            PhClearReference(&queriedTypeName);

            // Without the driver this call's own handle is subtracted; with it the count is raw.
            PhAddJsonObjectUInt64(structured, "handle_count", basicInfo.HandleCount);
            PhAddJsonObjectUInt64(structured, "pointer_count", basicInfo.PointerCount);
            PhAddJsonObjectUInt64(structured, "paged_pool_charge", basicInfo.PagedPoolCharge);
            PhAddJsonObjectUInt64(structured, "non_paged_pool_charge", basicInfo.NonPagedPoolCharge);
            AtJsonAddHex(structured, "granted_access", basicInfo.GrantedAccess);
            AtJsonAddFlagStrings(structured, "attributes", basicInfo.Attributes,
                attributeFlags, (CONST PWSTR*)attributeNames, RTL_NUMBER_OF(attributeFlags));
        }

        if (NT_SUCCESS(PhGetObjectSecurityDescriptorAsString(objectHandle, &sddl)))
        {
            AtJsonAddString(structured, "security_descriptor", sddl);
            PhDereferenceObject(sddl);
        }
        else
        {
            AtJsonAddNull(structured, "security_descriptor");
        }

        AtpAddObjectDetails(structured, kind, objectHandle);
        NtClose(objectHandle);
    }
    else
    {
        if (kind == AtObjectKindOther)
        {
            AtJsonAddStringZ(structured, "open_error", L"objects of this type are not opened by this tool");
        }
        else
        {
            PPH_STRING message;

            message = PhGetStatusMessage(status, 0);
            AtJsonAddString(structured, "open_error", message);
            PhClearReference(&message);
        }

        AtJsonAddNull(structured, "security_descriptor");
    }

    if (kind == AtObjectKindSymbolicLink)
    {
        AtJsonAddString(structured, "target", target);
        PhClearReference(&target);
    }

    AtAddSnapshot(structured);
    Result->StructuredContent = structured;

    PhClearReference(&typeName);
    PhDereferenceObject(path);
}

VOID AtpGetDriverObject(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    static CONST PH_STRINGREF driverPrefix = PH_STRINGREF_INIT(L"\\Driver\\");
    static CONST PH_STRINGREF devicePrefix = PH_STRINGREF_INIT(L"\\Device\\");
    NTSTATUS status;
    NTSTATUS driverStatus = STATUS_UNSUCCESSFUL;
    NTSTATUS baseDriverStatus = STATUS_UNSUCCESSFUL;
    PPH_STRING path;
    PVOID structured;
    HANDLE driverHandle = NULL;
    HANDLE deviceHandle = NULL;
    HANDLE baseDeviceHandle = NULL;
    HANDLE baseDriverHandle = NULL;
    BOOLEAN isDevice;

    if (!(path = AtGetArgumentString(Call->Arguments, "path")))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER,
            L"path is required: a driver object such as \\Driver\\disk, or a device object such as \\Device\\HarddiskVolume3.");
        return;
    }

    // The argument is judged before the environment: a path naming neither kind is wrong whether or
    // not the driver is there.
    isDevice = PhStartsWithStringRef(&path->sr, &devicePrefix, TRUE);

    if (!isDevice && !PhStartsWithStringRef(&path->sr, &driverPrefix, TRUE))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER,
            L"path must name an object under \\Driver or \\Device.");
        PhDereferenceObject(path);
        return;
    }

    // Everything here comes from the driver reaching into the object; there is no user-mode route
    // to a driver object at all, and PhOpenDriver itself refuses below maximum access.
    if (KsiLevel() != KphLevelMax)
    {
        AtSetToolError(
            Result,
            "failed",
            STATUS_NOT_SUPPORTED,
            L"Driver and device objects are read through the System Informer driver at maximum "
            L"access, which is not available to this instance (access level: %s).",
            AtKphLevelString(KsiLevel())
            );
        AtSetToolHint(Result, AT_HINT_NEEDS_DRIVER);
        PhDereferenceObject(path);
        return;
    }

    if (isDevice)
    {
        UNICODE_STRING objectName;
        OBJECT_ATTRIBUTES objectAttributes;

        if (!PhStringRefToUnicodeString(&path->sr, &objectName))
        {
            AtSetToolError(Result, "invalid_arguments", STATUS_NAME_TOO_LONG, L"The path is too long.");
            PhDereferenceObject(path);
            return;
        }

        InitializeObjectAttributes(&objectAttributes, &objectName, OBJ_CASE_INSENSITIVE, NULL, NULL);

        status = KphOpenDevice(&deviceHandle, READ_CONTROL, &objectAttributes);

        if (NT_SUCCESS(status))
        {
            // The device's own driver is the top of the stack; the base device is what the stack
            // was built on, and its driver is the one actually doing the work under any filters.
            driverStatus = KphOpenDeviceDriver(deviceHandle, READ_CONTROL, &driverHandle);

            if (NT_SUCCESS(KphOpenDeviceBaseDevice(deviceHandle, READ_CONTROL, &baseDeviceHandle)))
                baseDriverStatus = KphOpenDeviceDriver(baseDeviceHandle, READ_CONTROL, &baseDriverHandle);
        }
    }
    else
    {
        // READ_CONTROL, as the device branch asks for: an open with no access at all is refused by
        // the object manager, so a zero mask here means no driver name ever resolves.
        status = PhOpenDriver(&driverHandle, READ_CONTROL, NULL, &path->sr);
    }

    if (!NT_SUCCESS(status))
    {
        AtSetToolStatusError(Result, status, isDevice ? L"Opening the device object" : L"Opening the driver object");
        PhDereferenceObject(path);
        return;
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);
    PhAddJsonObject(structured, "kind", isDevice ? "device" : "driver");
    AtJsonAddStringZ(structured, "ksi_level", AtKphLevelString(KsiLevel()));

    AtpAddDeviceDriver(structured, "driver", driverHandle);

    if (isDevice)
    {
        // Every device object belongs to a driver, so a null driver here is the open having been
        // refused rather than an absence, and only the status can say which.
        PhAddJsonObjectBoolean(structured, "driver_readable", NT_SUCCESS(driverStatus));
        AtpAddDeviceDriver(structured, "base_driver", baseDriverHandle);
        PhAddJsonObjectBoolean(structured, "base_driver_readable", NT_SUCCESS(baseDriverStatus));

        // IoGetDeviceAttachmentBaseRef answers the device itself when nothing is attached beneath
        // it, so opening the base device proves nothing; a stack shows as a different driver at the
        // bottom of it. Null when either end could not be read to compare.
        if (NT_SUCCESS(driverStatus) && NT_SUCCESS(baseDriverStatus))
            PhAddJsonObjectBoolean(structured, "has_device_stack",
                !AtpSameDriverObject(driverHandle, baseDriverHandle));
        else
            AtJsonAddNull(structured, "has_device_stack");
    }
    else
    {
        // The driver object was opened by name, and the open was checked above.
        PhAddJsonObjectBoolean(structured, "driver_readable", TRUE);
        AtJsonAddNull(structured, "base_driver");
        AtJsonAddNull(structured, "base_driver_readable");
        AtJsonAddNull(structured, "has_device_stack");
    }

    AtAddSnapshot(structured);
    Result->StructuredContent = structured;

    if (baseDriverHandle)
        NtClose(baseDriverHandle);
    if (baseDeviceHandle)
        NtClose(baseDeviceHandle);
    if (driverHandle)
        NtClose(driverHandle);
    if (deviceHandle)
        NtClose(deviceHandle);

    PhDereferenceObject(path);
}

#define AT_FIND_FILES_DEFAULT_SECONDS 10
#define AT_FIND_MAX_DATA_LENGTH 1024

// The page the caller asked for, plus one row so truncated can say more follow. A search walks
// until this many rows are found rather than to the end of the tree, which may take minutes.
ULONG AtpFindRowsWanted(
    _In_ PAT_ROWS Rows
    )
{
    ULONG64 wanted = (ULONG64)Rows->Offset + Rows->Limit + 1;

    return (ULONG)min(wanted, MAXULONG);
}

ULONG64 AtpFindDeadline(
    _In_ PAT_TOOL_CALL Call
    )
{
    ULONG64 seconds = AT_FIND_FILES_DEFAULT_SECONDS;

    if (AtGetArgumentUInt64(Call->Arguments, "max_seconds", &seconds))
        seconds = min(max(seconds, 1), AT_FIND_MAXIMUM_SECONDS);

    return PhQueryWaitTime() + seconds * PH_TICKS_PER_SEC;
}

VOID AtpFindFreeQueue(
    _In_ PPH_LIST Queue,
    _In_ ULONG Next
    )
{
    for (ULONG i = Next; i < Queue->Count; i++)
        PhDereferenceObject(Queue->Items[i]);

    PhDereferenceObject(Queue);
}

typedef struct _AT_FIND_FILES_CONTEXT
{
    AT_ROWS Rows;
    PPH_STRING Name;
    PPH_STRING Directory;   // the directory being listed, without a trailing separator
    PPH_LIST Queue;         // PPH_STRING directories still to list
    BOOLEAN IncludeDirectories;
    ULONG Wanted;
    ULONG64 Deadline;
    BOOLEAN TimedOut;
} AT_FIND_FILES_CONTEXT, *PAT_FIND_FILES_CONTEXT;

_Function_class_(PH_ENUM_DIRECTORY_FILE)
BOOLEAN NTAPI AtpFindFilesCallback(
    _In_ HANDLE RootDirectory,
    _In_ PFILE_DIRECTORY_INFORMATION Information,
    _In_opt_ PVOID Context
    )
{
    PAT_FIND_FILES_CONTEXT context = Context;
    PH_STRINGREF name;
    PPH_STRING nameString;
    PPH_STRING fullPath;
    BOOLEAN isDirectory;

    if (!context)
        return FALSE;

    name.Buffer = Information->FileName;
    name.Length = Information->FileNameLength;

    if (PhEqualStringRef2(&name, L".", FALSE) || PhEqualStringRef2(&name, L"..", FALSE))
        return TRUE;

    isDirectory = !!(Information->FileAttributes & FILE_ATTRIBUTE_DIRECTORY);
    nameString = PhCreateString2(&name);
    fullPath = PhConcatStringRef3(&context->Directory->sr, &PhNtPathSeparatorString, &name);

    if ((!isDirectory || context->IncludeDirectories) && PhMatchWildcards(context->Name->Buffer, nameString->Buffer, TRUE))
    {
        PVOID row = PhCreateJsonObject();

        AtJsonAddString(row, "path", fullPath);
        PhAddJsonObjectBoolean(row, "is_directory", isDirectory);
        PhAddJsonObjectUInt64(row, "size", Information->EndOfFile.QuadPart);
        AtJsonAddTime(row, "last_write_time", &Information->LastWriteTime);
        AtAddRow(&context->Rows, row);
    }

    // Junctions and symbolic links lead back into the tree being walked, or out of it, or round
    // in a loop; the directory they point at is searched where it actually is.
    if (isDirectory && !(Information->FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        PhAddItemList(context->Queue, PhReferenceObject(fullPath));

    PhDereferenceObject(fullPath);
    PhDereferenceObject(nameString);

    return context->Rows.TotalCount < context->Wanted;
}

VOID AtpFindFiles(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    AT_FIND_FILES_CONTEXT context;
    PPH_STRING path;
    PVOID structured;
    ULONG next = 0;
    ULONG searched = 0;
    ULONG denied = 0;

    memset(&context, 0, sizeof(AT_FIND_FILES_CONTEXT));

    if (!(context.Name = AtGetArgumentString(Call->Arguments, "name")) || PhIsNullOrEmptyString(context.Name) ||
        PhFindCharInString(context.Name, 0, OBJ_NAME_PATH_SEPARATOR) != SIZE_MAX ||
        PhFindCharInString(context.Name, 0, OBJ_NAME_ALTPATH_SEPARATOR) != SIZE_MAX)
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER,
            L"name is required: a file name such as ntdll.dll or *.sys, without a directory; put the directory in path.");
        PhClearReference(&context.Name);
        return;
    }

    if (path = AtGetArgumentString(Call->Arguments, "path"))
    {
        if (!AtCheckDriveAbsolutePath(path, Result))
        {
            PhDereferenceObject(path);
            PhDereferenceObject(context.Name);
            return;
        }
    }
    else
    {
        PH_STRINGREF systemRoot;

        // The drive Windows is on, which is where a bare name almost always lives.
        PhGetSystemRoot(&systemRoot);
        path = PhCreateStringEx(systemRoot.Buffer, min(systemRoot.Length, 3 * sizeof(WCHAR)));
    }

    context.IncludeDirectories = AtJsonGetObjectBoolean(Call->Arguments, "include_directories");
    context.Deadline = AtpFindDeadline(Call);
    context.Queue = PhCreateList(256);
    AtInitializeRows(&context.Rows, Call->Arguments);
    context.Wanted = AtpFindRowsWanted(&context.Rows);

    {
        PPH_STRING root = PhReferenceObject(path);

        // Joined to names with a separator, so a root's own trailing one would double up.
        if (root->Length >= sizeof(WCHAR) && root->Buffer[root->Length / sizeof(WCHAR) - 1] == OBJ_NAME_PATH_SEPARATOR)
            PhMoveReference(&root, PhSubstring(root, 0, root->Length / sizeof(WCHAR) - 1));

        PhAddItemList(context.Queue, root);
    }

    while (next < context.Queue->Count && context.Rows.TotalCount < context.Wanted)
    {
        PPH_STRING directory = context.Queue->Items[next++];
        PPH_STRING openPath;
        HANDLE directoryHandle;
        NTSTATUS status;

        if (PhQueryWaitTime() > context.Deadline)
        {
            context.TimedOut = TRUE;
            next--;
            break;
        }

        // A drive root is opened with its separator; C: alone is the drive's current directory.
        if (directory->Length == 2 * sizeof(WCHAR) && directory->Buffer[1] == L':')
            openPath = PhConcatStringRef2(&directory->sr, &PhNtPathSeparatorString);
        else
            openPath = PhReferenceObject(directory);

        status = PhCreateFileWin32(
            &directoryHandle,
            PhGetString(openPath),
            FILE_LIST_DIRECTORY | SYNCHRONIZE,
            FILE_ATTRIBUTE_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT
            );
        PhDereferenceObject(openPath);

        if (NT_SUCCESS(status))
        {
            context.Directory = directory;
            PhEnumDirectoryFile(directoryHandle, NULL, AtpFindFilesCallback, &context);
            context.Directory = NULL;
            NtClose(directoryHandle);
            searched++;
        }
        else
        {
            denied++;
        }

        PhDereferenceObject(directory);
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);
    AtAddRows(structured, "files", &context.Rows);
    PhAddJsonObjectUInt64(structured, "directories_searched", searched);
    PhAddJsonObjectUInt64(structured, "denied_count", denied);
    PhAddJsonObjectBoolean(structured, "timed_out", context.TimedOut);
    PhAddJsonObjectBoolean(structured, "complete", next >= context.Queue->Count);

    Result->StructuredContent = structured;

    AtDeleteRows(&context.Rows);
    AtpFindFreeQueue(context.Queue, next);
    PhDereferenceObject(context.Name);
    PhDereferenceObject(path);
}

typedef struct _AT_FIND_REGISTRY_CONTEXT
{
    AT_ROWS Rows;
    PPH_STRING NameContains;
    PPH_STRING DataContains;
    PPH_STRING KeyPath;     // the key being searched, in the caller's form
    PPH_STRING RelativeKey; // the same key relative to the search root, or empty for the root
    PPH_LIST Queue;         // PPH_STRING keys still to search, relative to the root
    LARGE_INTEGER LastWriteTime;
    ULONG Wanted;
} AT_FIND_REGISTRY_CONTEXT, *PAT_FIND_REGISTRY_CONTEXT;

PPH_STRING AtpFindJoinKey(
    _In_ PPH_STRING Parent,
    _In_ PCPH_STRINGREF Name
    )
{
    if (!Parent->Length)
        return PhCreateString2((PPH_STRINGREF)Name);

    return PhConcatStringRef3(&Parent->sr, &PhNtPathSeparatorString, Name);
}

VOID AtpFindRegistryAddMatch(
    _In_ PAT_FIND_REGISTRY_CONTEXT Context,
    _In_ PPH_STRING Key,
    _In_ PCSTR Matched,
    _In_opt_ PPH_STRING ValueName,
    _In_ ULONG Type,
    _In_opt_ PPH_STRING Data,
    _In_opt_ PLARGE_INTEGER LastWriteTime
    )
{
    PVOID row = PhCreateJsonObject();

    AtJsonAddString(row, "key", Key);
    PhAddJsonObject(row, "matched", Matched);
    AtJsonAddString(row, "value_name", ValueName);

    if (strcmp(Matched, "key_name"))
        AtJsonAddStringZ(row, "type", AtpRegistryTypeString(Type));
    else
        AtJsonAddNull(row, "type");

    if (Data && Data->Length > AT_FIND_MAX_DATA_LENGTH * sizeof(WCHAR))
    {
        PPH_STRING cut = PhSubstring(Data, 0, AT_FIND_MAX_DATA_LENGTH);
        AtJsonAddString(row, "data", cut);
        PhDereferenceObject(cut);
    }
    else
    {
        AtJsonAddString(row, "data", Data);
    }

    if (LastWriteTime)
        AtJsonAddTime(row, "last_write_time", LastWriteTime);
    else
        AtJsonAddNull(row, "last_write_time");

    AtAddRow(&Context->Rows, row);
}

_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI AtpFindRegistrySubkeyCallback(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_opt_ PVOID Context
    )
{
    PAT_FIND_REGISTRY_CONTEXT context = Context;
    PKEY_BASIC_INFORMATION information = Information;
    PH_STRINGREF name;

    if (!context)
        return FALSE;

    name.Buffer = information->Name;
    name.Length = information->NameLength;

    if (context->NameContains && PhFindStringInStringRef(&name, &context->NameContains->sr, TRUE) != SIZE_MAX)
    {
        PPH_STRING key = AtpFindJoinKey(context->KeyPath, &name);
        AtpFindRegistryAddMatch(context, key, "key_name", NULL, REG_NONE, NULL, &information->LastWriteTime);
        PhDereferenceObject(key);
    }

    PhAddItemList(context->Queue, AtpFindJoinKey(context->RelativeKey, &name));

    return context->Rows.TotalCount < context->Wanted;
}

_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI AtpFindRegistryValueCallback(
    _In_ HANDLE RootDirectory,
    _In_ PVOID Information,
    _In_opt_ PVOID Context
    )
{
    PAT_FIND_REGISTRY_CONTEXT context = Context;
    PKEY_VALUE_FULL_INFORMATION information = Information;
    PPH_STRING name;

    if (!context)
        return FALSE;

    name = information->NameLength ? PhCreateStringEx(information->Name, information->NameLength) : NULL;

    if (context->NameContains && name && PhFindStringInStringRef(&name->sr, &context->NameContains->sr, TRUE) != SIZE_MAX)
    {
        AtpFindRegistryAddMatch(context, context->KeyPath, "value_name", name, information->Type, NULL, &context->LastWriteTime);
    }
    else if (context->DataContains &&
        (information->Type == REG_SZ || information->Type == REG_EXPAND_SZ || information->Type == REG_MULTI_SZ))
    {
        PVOID data = PTR_ADD_OFFSET(information, information->DataOffset);
        PPH_STRING string = AtpRegistryString(data, information->DataLength);
        PH_STRINGREF remaining = string->sr;
        PH_STRINGREF part;

        // A multi string is one value holding several; the row names the one that matched.
        while (remaining.Length)
        {
            if (information->Type == REG_MULTI_SZ)
            {
                PhSplitStringRefAtChar(&remaining, UNICODE_NULL, &part, &remaining);
            }
            else
            {
                part = remaining;
                remaining.Length = 0;
            }

            if (part.Length && PhFindStringInStringRef(&part, &context->DataContains->sr, TRUE) != SIZE_MAX)
            {
                PPH_STRING matched = PhCreateString2(&part);
                AtpFindRegistryAddMatch(context, context->KeyPath, "value_data", name, information->Type, matched, &context->LastWriteTime);
                PhDereferenceObject(matched);
                break;
            }
        }

        PhDereferenceObject(string);
    }

    PhClearReference(&name);

    return context->Rows.TotalCount < context->Wanted;
}

VOID AtpFindRegistryKeys(
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    AT_FIND_REGISTRY_CONTEXT context;
    PPH_STRING path;
    PPH_STRING rootSubKey = NULL;
    HANDLE rootDirectory = NULL;
    PCWSTR nativeRoot = NULL;
    PVOID structured;
    ULONG64 deadline;
    ULONG next = 0;
    ULONG searched = 0;
    ULONG denied = 0;
    BOOLEAN timedOut = FALSE;

    if (!(path = AtGetArgumentString(Call->Arguments, "path")))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER, L"path is required.");
        return;
    }

    memset(&context, 0, sizeof(AT_FIND_REGISTRY_CONTEXT));
    context.NameContains = AtGetArgumentString(Call->Arguments, "name_contains");
    context.DataContains = AtGetArgumentString(Call->Arguments, "data_contains");

    if (PhIsNullOrEmptyString(context.NameContains) && PhIsNullOrEmptyString(context.DataContains))
    {
        AtSetToolError(Result, "invalid_arguments", STATUS_INVALID_PARAMETER,
            L"Give name_contains, data_contains or both; this walks every key under path.");
        PhClearReference(&context.NameContains);
        PhClearReference(&context.DataContains);
        PhDereferenceObject(path);
        return;
    }

    if (PhIsNullOrEmptyString(context.NameContains))
        PhClearReference(&context.NameContains);
    if (PhIsNullOrEmptyString(context.DataContains))
        PhClearReference(&context.DataContains);

    // Keys are named in the caller's form, so rows go straight back into read_registry_key.
    if (path->Length >= sizeof(WCHAR) && path->Buffer[path->Length / sizeof(WCHAR) - 1] == OBJ_NAME_PATH_SEPARATOR)
        PhMoveReference(&path, PhSubstring(path, 0, path->Length / sizeof(WCHAR) - 1));

    AtParseRegistryPath(path, &rootDirectory, &rootSubKey, &nativeRoot);

    deadline = AtpFindDeadline(Call);
    context.Queue = PhCreateList(256);
    AtInitializeRows(&context.Rows, Call->Arguments);
    context.Wanted = AtpFindRowsWanted(&context.Rows);
    PhAddItemList(context.Queue, PhReferenceEmptyString());

    while (next < context.Queue->Count && context.Rows.TotalCount < context.Wanted)
    {
        PPH_STRING relative = context.Queue->Items[next++];
        PPH_STRING subKey;
        HANDLE keyHandle;
        NTSTATUS status;

        if (PhQueryWaitTime() > deadline)
        {
            timedOut = TRUE;
            next--;
            break;
        }

        if (!relative->Length)
            subKey = PhReferenceObject(rootSubKey);
        else if (!rootSubKey->Length)
            subKey = PhReferenceObject(relative);
        else
            subKey = PhConcatStringRef3(&rootSubKey->sr, &PhNtPathSeparatorString, &relative->sr);

        status = PhOpenKey(&keyHandle, KEY_READ, rootDirectory, &subKey->sr, 0);
        PhDereferenceObject(subKey);

        if (NT_SUCCESS(status))
        {
            if (relative->Length)
                context.KeyPath = PhConcatStringRef3(&path->sr, &PhNtPathSeparatorString, &relative->sr);
            else
                context.KeyPath = PhReferenceObject(path);

            context.RelativeKey = relative;

            if (!NT_SUCCESS(PhQueryKeyLastWriteTime(keyHandle, &context.LastWriteTime)))
                context.LastWriteTime.QuadPart = 0;

            PhEnumerateValueKey(keyHandle, KeyValueFullInformation, AtpFindRegistryValueCallback, &context);

            if (context.Rows.TotalCount < context.Wanted)
                PhEnumerateKey(keyHandle, KeyBasicInformation, AtpFindRegistrySubkeyCallback, &context);

            context.RelativeKey = NULL;
            PhClearReference(&context.KeyPath);
            NtClose(keyHandle);
            searched++;
        }
        else
        {
            denied++;
        }

        PhDereferenceObject(relative);
    }

    structured = PhCreateJsonObject();
    AtJsonAddString(structured, "path", path);
    AtAddRows(structured, "matches", &context.Rows);
    PhAddJsonObjectUInt64(structured, "keys_searched", searched);
    PhAddJsonObjectUInt64(structured, "denied_count", denied);
    PhAddJsonObjectBoolean(structured, "timed_out", timedOut);
    PhAddJsonObjectBoolean(structured, "complete", next >= context.Queue->Count);

    Result->StructuredContent = structured;

    AtDeleteRows(&context.Rows);
    AtpFindFreeQueue(context.Queue, next);
    PhClearReference(&context.NameContains);
    PhClearReference(&context.DataContains);
    PhDereferenceObject(rootSubKey);
    PhDereferenceObject(path);
}

VOID AtFindInvokeTool(
    _In_ PCAT_TOOL Tool,
    _In_ PAT_TOOL_CALL Call,
    _Inout_ PAT_TARGET Target,
    _Inout_ PAT_TOOL_RESULT Result
    )
{
    UNREFERENCED_PARAMETER(Target);

    switch (Tool->Action)
    {
    case AtActionGetDriverObject:
        AtpGetDriverObject(Call, Result);
        break;
    case AtActionFindHandles:
        AtpFindHandles(Call, Result);
        break;
    case AtActionFindModules:
        AtpFindModules(Call, Result);
        break;
    case AtActionFindFiles:
        AtpFindFiles(Call, Result);
        break;
    case AtActionFindRegistryKeys:
        AtpFindRegistryKeys(Call, Result);
        break;
    case AtActionGetFileUsers:
        AtpGetFileUsers(Call, Result);
        break;
    case AtActionListObjectDirectory:
        AtpListObjectDirectory(Call, Result);
        break;
    case AtActionGetObjectInfo:
        AtpGetObjectInfo(Call, Result);
        break;
    default:
        AtSetToolError(Result, "failed", STATUS_NOT_IMPLEMENTED, L"This tool is not implemented.");
        break;
    }
}
