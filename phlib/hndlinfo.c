/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2015
 *     dmex    2017-2026
 *
 */

#include <ph.h>
#include <apiimport.h>
#include <hndlinfo.h>
#include <json.h>
#include <kphuser.h>
#include <lsasup.h>

#include <phafd.h>
// devpkey.h has no include guard; some SDKs already include it via netioapi.h -> ntddndis.h
#ifndef DEVPKEY_H_INCLUDED
#include <devpkey.h>
#endif
#include <devquery.h>

#define PH_QUERY_HACK_MAX_THREADS 20

typedef struct _PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT
{
    SLIST_ENTRY ListEntry;

    PUSER_THREAD_START_ROUTINE Routine;
    PVOID Context;

    HANDLE StartEventHandle;
    HANDLE CompletedEventHandle;
    HANDLE ThreadHandle;
} PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT, *PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT;

typedef enum _PHP_QUERY_OBJECT_WORK
{
    NtQueryObjectWork,
    NtQuerySecurityObjectWork,
    NtSetSecurityObjectWork,
    NtQueryFileInformationWork,
    KphQueryFileInformationWork,
    PhAfdQuerySocketAddressInfoWork,
    PhAfdQuerySimpleInfoWork,
    PhAfdQueryOptionWork,
    PhAfdQueryTcpInfoWork,
    PhAfdQueryTdiHandleWork
} PHP_QUERY_OBJECT_WORK;

typedef struct _PHP_QUERY_OBJECT_COMMON_CONTEXT
{
    PHP_QUERY_OBJECT_WORK Work;
    NTSTATUS Status;

    union
    {
        struct
        {
            HANDLE Handle;
            OBJECT_INFORMATION_CLASS ObjectInformationClass;
            PVOID ObjectInformation;
            ULONG ObjectInformationLength;
            PULONG ReturnLength;
        } NtQueryObject;
        struct
        {
            HANDLE Handle;
            SECURITY_INFORMATION SecurityInformation;
            PSECURITY_DESCRIPTOR SecurityDescriptor;
            ULONG Length;
            PULONG LengthNeeded;
        } NtQuerySecurityObject;
        struct
        {
            HANDLE Handle;
            SECURITY_INFORMATION SecurityInformation;
            PSECURITY_DESCRIPTOR SecurityDescriptor;
        } NtSetSecurityObject;
        struct
        {
            HANDLE Handle;
            FILE_INFORMATION_CLASS FileInformationClass;
            PVOID FileInformation;
            ULONG FileInformationLength;
            PULONG ReturnLength;
        } NtQueryFileInformation;
        struct
        {
            HANDLE ProcessHandle;
            HANDLE Handle;
            FILE_INFORMATION_CLASS FileInformationClass;
            PVOID FileInformation;
            ULONG FileInformationLength;
            PULONG ReturnLength;
        } KphQueryFileInformation;

        struct
        {
            HANDLE Handle;
            PPH_AFD_SOCKET_ADDRESS_INFORMATION AddressInfo;
        } PhAfdQuerySocketAddressInfo;

        struct
        {
            HANDLE Handle;
            ULONG InformationType;
            PAFD_INFORMATION Information;
        } PhAfdQuerySimpleInfo;

        struct
        {
            HANDLE Handle;
            ULONG Level;
            ULONG OptionName;
            PULONG OptionValue;
        } PhAfdQueryOption;

        struct
        {
            HANDLE Handle;
            PTCP_INFO_v2 TcpInfo;
            PULONG TcpInfoVersion;
        } PhAfdQueryTcpInfo;

        struct
        {
            HANDLE Handle;
            ULONG QueryMode;
            PHANDLE TdiHandle;
        } PhAfdQueryTdiHandle;

    } u;
} PHP_QUERY_OBJECT_COMMON_CONTEXT, *PPHP_QUERY_OBJECT_COMMON_CONTEXT;

PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT PhpAcquireCallWithTimeoutThread(
    _In_opt_ PLARGE_INTEGER Timeout
    );

VOID PhpReleaseCallWithTimeoutThread(
    _Inout_ PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT ThreadContext
    );

NTSTATUS PhpCallWithTimeout(
    _Inout_ PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT ThreadContext,
    _In_ PUSER_THREAD_START_ROUTINE Routine,
    _In_opt_ PVOID Context,
    _In_ PLARGE_INTEGER Timeout
    );

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhpCallWithTimeoutThreadStart(
    _In_ PVOID Parameter
    );

BOOLEAN PhEnableProcessHandlePnPDeviceNameSupport = FALSE;

static PPH_STRING PhObjectTypeNames[MAX_OBJECT_TYPE_NUMBER] = { 0 };
static PPH_GET_CLIENT_ID_NAME PhHandleGetClientIdName = PhStdGetClientIdName;
static PH_HANDLE_OBJECT_TYPE PhHandleObjectTypeTable[MAX_OBJECT_TYPE_NUMBER] = { 0 };

static SLIST_HEADER PhpCallWithTimeoutThreadListHead;
static PH_WAKE_EVENT PhpCallWithTimeoutThreadReleaseEvent = PH_WAKE_EVENT_INIT;

static struct
{
    PH_HANDLE_OBJECT_TYPE TypeEnum;
    PCPH_STRINGREF TypeName;
} PhHandleObjectTypeNameTable[] =
{
    { PhHandleObjectTypeAlpcPort, SREF(L"ALPC Port") },
    { PhHandleObjectTypeDevice, SREF(L"Device") },
    { PhHandleObjectTypeEtwRegistration, SREF(L"EtwRegistration") },
    { PhHandleObjectTypeFile, SREF(L"File") },
    { PhHandleObjectTypeJob, SREF(L"Job") },
    { PhHandleObjectTypeKey, SREF(L"Key") },
    { PhHandleObjectTypeProcess, SREF(L"Process") },
    { PhHandleObjectTypeSection, SREF(L"Section") },
    { PhHandleObjectTypeThread, SREF(L"Thread") },
    { PhHandleObjectTypeToken, SREF(L"Token") },
    { PhHandleObjectTypeTmEn, SREF(L"TmEn") },
    { PhHandleObjectTypeTmRm, SREF(L"TmRm") },
    { PhHandleObjectTypeTmTm, SREF(L"TmTm") },
    { PhHandleObjectTypeTmTx, SREF(L"TmTx") },
};

/**
 * Sets the callback function used to resolve client ID names.
 *
 * \param GetClientIdName The new client ID resolution callback function.
 * \return PPH_GET_CLIENT_ID_NAME The previous callback function.
 */
PPH_GET_CLIENT_ID_NAME PhSetHandleClientIdFunction(
    _In_ PPH_GET_CLIENT_ID_NAME GetClientIdName
    )
{
    return _InterlockedExchangePointer(
        (PVOID *)&PhHandleGetClientIdName,
        GetClientIdName
        );
}

/**
 * Queries basic information for an object handle in a target process.
 *
 * \param ProcessHandle An optional handle to the process owning the object handle.
 * \param Handle The object handle to query.
 * \param BasicInformation Receives the object basic information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetObjectBasicInformation(
    _In_opt_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _Out_ POBJECT_BASIC_INFORMATION BasicInformation
    )
{
    NTSTATUS status;

    if (KsiLevel() >= KphLevelMed && ProcessHandle)
    {
        status = KphQueryInformationObject(
            ProcessHandle,
            Handle,
            KphObjectBasicInformation,
            BasicInformation,
            sizeof(OBJECT_BASIC_INFORMATION),
            NULL
            );

        if (NT_SUCCESS(status))
        {
            if (WindowsVersion < WINDOWS_8)
            {
                // The object was referenced in KSystemInformer, so we need to subtract 1 from the
                // pointer count.
                BasicInformation->PointerCount -= 1;
            }
        }
    }
    else
    {
        ULONG returnLength;

        status = NtQueryObject(
            Handle,
            ObjectBasicInformation,
            BasicInformation,
            sizeof(OBJECT_BASIC_INFORMATION),
            &returnLength
            );

        if (NT_SUCCESS(status))
        {
            if (WindowsVersion >= WINDOWS_8)
            {
                // The object was referenced in NtQueryObject and a handle was opened to the object.
                // We need to subtract 1 from the handle count.
                BasicInformation->HandleCount -= 1;
            }
            else
            {
                // The object was referenced in NtQueryObject and a handle was opened to the object. We
                // need to subtract 1 from the pointer count, then subtract 1 from both counts.
                BasicInformation->HandleCount -= 1;
                BasicInformation->PointerCount -= 2;
            }
        }
    }

    return status;
}

/**
 * Queries the type name for an object handle.
 *
 * \param ProcessHandle An optional handle to the process owning the object handle.
 * \param Handle The object handle to query.
 * \param ObjectTypeNumber The object type number, or UCHAR_MAX if unknown.
 * \param TypeName Receives a string containing the object type name.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetObjectTypeName(
    _In_opt_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ ULONG ObjectTypeNumber,
    _Out_ PPH_STRING *TypeName
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    PPH_STRING typeName = NULL;

    // Enumerate the available object types and pre-cache the object type name. (dmex)
    if (WindowsVersion >= WINDOWS_8_1)
    {
        static PH_INITONCE initOnce = PH_INITONCE_INIT;

        if (PhBeginInitOnce(&initOnce))
        {
            POBJECT_TYPES_INFORMATION objectTypes;
            POBJECT_TYPE_INFORMATION objectType;

            if (NT_SUCCESS(PhEnumObjectTypes(&objectTypes)))
            {
                objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

                for (ULONG i = 0; i < objectTypes->NumberOfTypes; i++)
                {
                    PhMoveReference(
                        &PhObjectTypeNames[objectType->TypeIndex],
                        PhCreateStringFromUnicodeString(&objectType->TypeName)
                        );

                    objectType = PH_NEXT_OBJECT_TYPE(objectType);
                }

                PhFree(objectTypes);
            }

            PhEndInitOnce(&initOnce);
        }
    }

    // If the cache contains the object type name, use it. Otherwise, query the type name. (dmex)

    if (ObjectTypeNumber != ULONG_MAX && ObjectTypeNumber < MAX_OBJECT_TYPE_NUMBER)
        typeName = ReadPointerAcquire(&PhObjectTypeNames[ObjectTypeNumber]);

    if (typeName)
    {
        PhReferenceObject(typeName);
    }
    else
    {
        POBJECT_TYPE_INFORMATION buffer;
        ULONG returnLength = 0;
        PPH_STRING oldTypeName;
        KPH_LEVEL level;

        level = KsiLevel();

        // Get the needed buffer size.
        if (level >= KphLevelMed)
        {
            status = KphQueryInformationObject(
                ProcessHandle,
                Handle,
                KphObjectTypeInformation,
                NULL,
                0,
                &returnLength
                );
        }
        else
        {
            status = NtQueryObject(
                Handle,
                ObjectTypeInformation,
                NULL,
                0,
                &returnLength
                );
        }

        if (returnLength == 0)
            return STATUS_UNSUCCESSFUL;

        buffer = PhAllocateSafe(returnLength);
        if (!buffer) return STATUS_NO_MEMORY;

        if (level >= KphLevelMed)
        {
            status = KphQueryInformationObject(
                ProcessHandle,
                Handle,
                KphObjectTypeInformation,
                buffer,
                returnLength,
                &returnLength
                );
        }
        else
        {
            status = NtQueryObject(
                Handle,
                ObjectTypeInformation,
                buffer,
                returnLength,
                &returnLength
                );
        }

        if (!NT_SUCCESS(status))
        {
            PhFree(buffer);
            return status;
        }

        // Create a copy of the type name.
        typeName = PhCreateStringFromUnicodeString(&buffer->TypeName);

        if (ObjectTypeNumber != ULONG_MAX && ObjectTypeNumber < MAX_OBJECT_TYPE_NUMBER)
        {
            // Try to store the type name in the cache.
            oldTypeName = _InterlockedCompareExchangePointer(
                &PhObjectTypeNames[ObjectTypeNumber],
                typeName,
                NULL
                );

            // Add a reference if we stored the type name successfully.
            if (!oldTypeName)
            {
                PhReferenceObject(typeName);
            }
        }

        PhFree(buffer);
    }

    // At this point typeName should contain a type name with one additional reference.

    *TypeName = typeName;

    return status;
}

/**
 * Ensures the internal object type name mapping table is initialized.
 */
VOID PhEnsureHandleObjectTypeTable(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;

    if (PhBeginInitOnce(&initOnce))
    {
        POBJECT_TYPES_INFORMATION objectTypes;
        POBJECT_TYPE_INFORMATION objectType;
        ULONG i;

        if (NT_SUCCESS(PhEnumObjectTypes(&objectTypes)))
        {
            objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

            for (i = 0; i < objectTypes->NumberOfTypes; i++)
            {
                PH_STRINGREF typeNameSr;
                ULONG index;
                ULONG j;

                PhUnicodeStringToStringRef(&objectType->TypeName, &typeNameSr);

                index = (WindowsVersion >= WINDOWS_8_1) ? objectType->TypeIndex : i + 2;

                if (index < MAX_OBJECT_TYPE_NUMBER)
                {
                    for (j = 0; j < RTL_NUMBER_OF(PhHandleObjectTypeNameTable); j++)
                    {
                        if (PhEqualStringRef(&typeNameSr, PhHandleObjectTypeNameTable[j].TypeName, TRUE))
                        {
                            PhHandleObjectTypeTable[index] = PhHandleObjectTypeNameTable[j].TypeEnum;
                            break;
                        }
                    }
                }

                objectType = PH_NEXT_OBJECT_TYPE(objectType);
            }

            PhFree(objectTypes);
        }

        PhEndInitOnce(&initOnce);
    }
}

/**
 * Translates an object type index into an enumerated handle object type.
 *
 * \param TypeIndex The system object type index.
 * \return PH_HANDLE_OBJECT_TYPE The corresponding handle object type enumeration value.
 */
PH_HANDLE_OBJECT_TYPE PhGetHandleObjectType(
    _In_ ULONG TypeIndex
    )
{
    PhEnsureHandleObjectTypeTable();

    if (TypeIndex < MAX_OBJECT_TYPE_NUMBER)
    {
        return PhHandleObjectTypeTable[TypeIndex];
    }

    return PhHandleObjectTypeUnknown;
}

/**
 * Checks if an object type index matches the specified handle object type.
 *
 * \param TypeIndex The system object type index.
 * \param Type The handle object type to compare against.
 * \return BOOLEAN TRUE if the type index matches the handle object type, FALSE otherwise.
 */
BOOLEAN PhIsObjectTypeIndex(
    _In_ ULONG TypeIndex,
    _In_ PH_HANDLE_OBJECT_TYPE Type
    )
{
    return PhGetHandleObjectType(TypeIndex) == Type;
}

/**
 * Retrieves the cached type name for an object type index.
 *
 * \param ObjectTypeNumber The object type index.
 * \return PPH_STRING A string containing the object type name, or NULL if not found.
 */
PPH_STRING PhGetObjectTypeNameEx(
    _In_ ULONG ObjectTypeNumber
    )
{
    PPH_STRING typeName = NULL;

    if (WindowsVersion >= WINDOWS_8_1)
    {
        static PH_INITONCE initOnce = PH_INITONCE_INIT;

        if (PhBeginInitOnce(&initOnce))
        {
            POBJECT_TYPES_INFORMATION objectTypes;
            POBJECT_TYPE_INFORMATION objectType;

            if (NT_SUCCESS(PhEnumObjectTypes(&objectTypes)))
            {
                objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

                for (ULONG i = 0; i < objectTypes->NumberOfTypes; i++)
                {
                    PhMoveReference(
                        &PhObjectTypeNames[objectType->TypeIndex],
                        PhCreateStringFromUnicodeString(&objectType->TypeName)
                        );

                    objectType = PH_NEXT_OBJECT_TYPE(objectType);
                }

                PhFree(objectTypes);
            }

            PhEndInitOnce(&initOnce);
        }
    }

    // If the cache contains the object type name, use it. (dmex)

    if (ObjectTypeNumber != ULONG_MAX && ObjectTypeNumber < MAX_OBJECT_TYPE_NUMBER)
        typeName = ReadPointerAcquire(&PhObjectTypeNames[ObjectTypeNumber]);

    if (typeName)
        PhReferenceObject(typeName);

    return typeName;
}

/**
 * Queries the name of an object handle, optionally with a timeout.
 *
 * \param ProcessHandle A handle to the process owning the object handle.
 * \param Handle The object handle to query.
 * \param WithTimeout TRUE to enforce a query timeout, FALSE to query synchronously.
 * \param ObjectName Receives a string containing the object name.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetObjectName(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ BOOLEAN WithTimeout,
    _Out_ PPH_STRING *ObjectName
    )
{
    NTSTATUS status;
    POBJECT_NAME_INFORMATION buffer;
    ULONG bufferSize;
    ULONG attempts = 8;

    bufferSize = sizeof(OBJECT_NAME_INFORMATION) + (MAXIMUM_FILENAME_LENGTH * sizeof(WCHAR));
    buffer = PhAllocateSafe(bufferSize);
    if (!buffer) return STATUS_NO_MEMORY;

    // A loop is needed because the I/O subsystem likes to give us the wrong return lengths... (wj32)
    do
    {
        if (KsiLevel() >= KphLevelMed)
        {
            status = KphQueryInformationObject(
                ProcessHandle,
                Handle,
                KphObjectNameInformation,
                buffer,
                bufferSize,
                &bufferSize
                );
        }
        else
        {
            if (WithTimeout)
            {
                status = PhCallNtQueryObjectWithTimeout(
                    Handle,
                    ObjectNameInformation,
                    buffer,
                    bufferSize,
                    &bufferSize
                    );
            }
            else
            {
                status = NtQueryObject(
                    Handle,
                    ObjectNameInformation,
                    buffer,
                    bufferSize,
                    &bufferSize
                    );
            }
        }

        if (status == STATUS_BUFFER_OVERFLOW || status == STATUS_INFO_LENGTH_MISMATCH ||
            status == STATUS_BUFFER_TOO_SMALL)
        {
            PhFree(buffer);
            buffer = PhAllocateSafe(bufferSize);
            if (!buffer) return STATUS_NO_MEMORY;
        }
        else
        {
            break;
        }
    } while (--attempts);

    if (NT_SUCCESS(status))
    {
        if (RtlIsNullOrEmptyUnicodeString(&buffer->Name))
        {
            status = STATUS_OBJECT_NAME_INVALID;
        }
        else
        {
            *ObjectName = PhCreateStringFromUnicodeString(&buffer->Name);
        }
    }

    PhFree(buffer);

    return status;
}

/**
 * Queries the name of an object handle in the current process.
 *
 * \param Handle The object handle to query.
 * \param ObjectName Receives a string containing the object name.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhQueryObjectName(
    _In_ HANDLE Handle,
    _Out_ PPH_STRING *ObjectName
    )
{
    if (Handle == NULL || Handle == NtCurrentProcess() || Handle == NtCurrentThread())
        return STATUS_INVALID_HANDLE;

    return PhGetObjectName(NtCurrentProcess(), Handle, FALSE, ObjectName);
}

/**
 * Queries basic information for an object handle in the current process.
 *
 * \param Handle The object handle to query.
 * \param BasicInformation Receives the object basic information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhQueryObjectBasicInformation(
    _In_ HANDLE Handle,
    _Out_ POBJECT_BASIC_INFORMATION BasicInformation
    )
{
    if (Handle == NULL || Handle == NtCurrentProcess() || Handle == NtCurrentThread())
        return STATUS_INVALID_HANDLE;

    return PhGetObjectBasicInformation(NtCurrentProcess(), Handle, BasicInformation);
}

/**
 * Closes a handle used during query operations.
 *
 * \param Handle The handle to close.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhQueryCloseHandle(
    _In_ _Post_ptr_invalid_ HANDLE Handle
    )
{
    NTSTATUS status;
    OBJECT_HANDLE_FLAG_INFORMATION objectInfo = { 0 };

    status = NtQueryObject(
        Handle,
        ObjectHandleFlagInformation,
        &objectInfo,
        sizeof(objectInfo),
        NULL
        );

    if (NT_SUCCESS(status) && objectInfo.ProtectFromClose)
    {
        objectInfo.ProtectFromClose = FALSE;
        NtSetInformationObject(
            Handle,
            ObjectHandleFlagInformation,
            &objectInfo,
            sizeof(objectInfo)
            );
    }

    status = NtClose(Handle);
    return status;
}

/**
 * Compares two object handles to determine if they refer to the same underlying kernel object.
 *
 * \param FirstObjectHandle A handle to the first object.
 * \param SecondObjectHandle A handle to the second object.
 * \return NTSTATUS STATUS_SUCCESS if the objects are identical, STATUS_NOT_SAME_OBJECT if different, or an error status.
 */
NTSTATUS PhCompareObjects(
    _In_ HANDLE FirstObjectHandle,
    _In_ HANDLE SecondObjectHandle
    )
{
    NTSTATUS status;

    if (NtCompareObjects_Import())
    {
        status = NtCompareObjects_Import()(
            FirstObjectHandle,
            SecondObjectHandle
            );
    }
    else
    {
        status = STATUS_NOT_SUPPORTED;
    }

    return status;
}

/**
 * Queries the name and GUID of an ETW registration object handle.
 *
 * \param ProcessHandle A handle to the process owning the ETW handle.
 * \param Handle The ETW registration object handle.
 * \param ObjectName Receives a string containing the formatted ETW object name.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetEtwObjectName(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _Out_ PPH_STRING *ObjectName
    )
{
    NTSTATUS status;
    KPH_ETWREG_BASIC_INFORMATION basicInfo;

    if (KsiLevel() >= KphLevelMed)
    {
        status = KphQueryInformationObject(
            ProcessHandle,
            Handle,
            KphObjectEtwRegBasicInformation,
            &basicInfo,
            sizeof(KPH_ETWREG_BASIC_INFORMATION),
            NULL
            );
    }
    else
    {
        status = STATUS_UNSUCCESSFUL;
    }

    if (NT_SUCCESS(status))
    {
        *ObjectName = PhFormatGuid(&basicInfo.Guid);
    }

    return status;
}

typedef struct _PH_ETW_TRACEGUID_ENTRY
{
    PPH_STRING Name;
    PGUID Guid;
} PH_ETW_TRACEGUID_ENTRY, *PPH_ETW_TRACEGUID_ENTRY;

/**
 * Populates an array cache with system ETW trace registration GUIDs.
 *
 * \param EtwTraceGuidArrayList A pointer to the array structure to receive trace GUID items.
 */
VOID PhInitializeEtwTraceGuidCache(
    _Inout_ PPH_ARRAY EtwTraceGuidArrayList
    )
{
    PPH_BYTES guidListString = NULL;
    PPH_STRING guidListFileName;
    PVOID jsonObject;
    ULONG arrayLength;

    if (guidListFileName = PhGetApplicationDirectoryFileNameZ(L"Resources\\EtwGuids.txt", TRUE))
    {
        PhFileReadAllText(&guidListString, &guidListFileName->sr, TRUE);
        PhDereferenceObject(guidListFileName);
    }

    if (!guidListString)
        return;

    PhInitializeArray(EtwTraceGuidArrayList, sizeof(PH_ETW_TRACEGUID_ENTRY), 2000);

    if (!NT_SUCCESS(PhCreateJsonParserEx(&jsonObject, guidListString, FALSE)))
        return;

    if (!(arrayLength = PhGetJsonArrayLength(jsonObject)))
    {
        PhFreeJsonObject(jsonObject);
        return;
    }

    for (ULONG i = 0; i < arrayLength; i++)
    {
        PVOID jsonArrayObject;
        PPH_STRING guidString;
        PPH_STRING guidName;
        GUID guid;
        PH_ETW_TRACEGUID_ENTRY result;

        if (!(jsonArrayObject = PhGetJsonArrayIndexObject(jsonObject, i)))
            continue;

        guidString = PhGetJsonValueAsString(jsonArrayObject, "guid");
        guidName = PhGetJsonValueAsString(jsonArrayObject, "name");
        //guidGroup = PhGetJsonValueAsString(jsonArrayObject, "group");

        if (!NT_SUCCESS(PhStringToGuid(&guidString->sr, &guid)))
        {
            PhDereferenceObject(guidName);
            PhDereferenceObject(guidString);
            continue;
        }

        result.Name = guidName;
        result.Guid = PhAllocateCopy(&guid, sizeof(GUID));

        PhAddItemArray(EtwTraceGuidArrayList, &result);

        PhDereferenceObject(guidString);
    }

    PhFreeJsonObject(jsonObject);
    PhDereferenceObject(guidListString);
}

/**
 * Looks up the friendly provider name for an ETW trace GUID.
 *
 * \param Guid A pointer to the ETW GUID.
 * \return PPH_STRING A string containing the provider name, or NULL if not found.
 */
PPH_STRING PhGetEtwTraceGuidName(
    _In_ PGUID Guid
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PH_ARRAY etwTraceGuidArrayList;
    PPH_ETW_TRACEGUID_ENTRY entry;
    SIZE_T i;

    if (WindowsVersion < WINDOWS_8)
        return NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PhInitializeEtwTraceGuidCache(&etwTraceGuidArrayList);
        PhEndInitOnce(&initOnce);
    }

    for (i = 0; i < etwTraceGuidArrayList.Count; i++)
    {
        entry = PhItemArray(&etwTraceGuidArrayList, i);

        if (IsEqualGUID(entry->Guid, Guid))
        {
            return PhReferenceObject(entry->Name);
        }
    }

    return NULL;
}

/**
 * Looks up the publisher name for an ETW event provider GUID from the registry.
 *
 * \param Guid A pointer to the provider GUID.
 * \return PPH_STRING A string containing the publisher name, or NULL if not found.
 */
PPH_STRING PhGetEtwPublisherName(
    _In_ PGUID Guid
    )
{
    static CONST PH_STRINGREF publishersKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\WINEVT\\Publishers\\");
    PPH_STRING guidString;
    PPH_STRING keyName;
    HANDLE keyHandle;
    PPH_STRING publisherName = NULL;

    guidString = PhFormatGuid(Guid);

    // We should perform a lookup on the GUID to get the publisher name. (wj32)

    keyName = PhConcatStringRef2(&publishersKeyName, &guidString->sr);

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
        &keyName->sr,
        0
        )))
    {
        publisherName = PhQueryRegistryString(keyHandle, NULL);

        if (publisherName && publisherName->Length == 0)
        {
            PhDereferenceObject(publisherName);
            publisherName = NULL;
        }

        PhQueryCloseHandle(keyHandle);
    }

    PhDereferenceObject(keyName);

    if (publisherName)
    {
        PhDereferenceObject(guidString);
        return publisherName;
    }
    else
    {
        if (publisherName = PhGetEtwTraceGuidName(Guid))
        {
            PhDereferenceObject(guidString);
            return publisherName;
        }

        return guidString;
    }
}

/**
 * Resolves the Plug-and-Play (PnP) friendly device name for a device object path.
 *
 * \param ObjectName A pointer to the device object path string.
 * \return PPH_STRING A string containing the friendly device description, or NULL if not found.
 */
PPH_STRING PhGetPnPDeviceName(
    _In_ PPH_STRING ObjectName
    )
{
    PPH_STRING objectPnPDeviceName = NULL;
    ULONG deviceCount = 0;
    PDEV_OBJECT deviceObjects = NULL;
    DEVPROPCOMPKEY deviceProperties[2];
    DEVPROP_FILTER_EXPRESSION deviceFilter[1];
    DEVPROPERTY deviceFilterProperty;
    DEVPROPCOMPKEY deviceFilterCompoundProp;

    memset(deviceProperties, 0, sizeof(deviceProperties));
    deviceProperties[0].Key = DEVPKEY_NAME;
    deviceProperties[0].Store = DEVPROP_STORE_SYSTEM;
    deviceProperties[1].Key = DEVPKEY_Device_BusReportedDeviceDesc;
    deviceProperties[1].Store = DEVPROP_STORE_SYSTEM;

    memset(&deviceFilterCompoundProp, 0, sizeof(deviceFilterCompoundProp));
    deviceFilterCompoundProp.Key = DEVPKEY_Device_PDOName;
    deviceFilterCompoundProp.Store = DEVPROP_STORE_SYSTEM;
    deviceFilterCompoundProp.LocaleName = NULL;

    memset(&deviceFilterProperty, 0, sizeof(deviceFilterProperty));
    deviceFilterProperty.CompKey = deviceFilterCompoundProp;
    deviceFilterProperty.Type = DEVPROP_TYPE_STRING;
    deviceFilterProperty.BufferSize = (ULONG)ObjectName->Length + sizeof(UNICODE_NULL);
    deviceFilterProperty.Buffer = ObjectName->Buffer;

    memset(deviceFilter, 0, sizeof(deviceFilter));
    deviceFilter[0].Operator = DEVPROP_OPERATOR_EQUALS_IGNORE_CASE;
    deviceFilter[0].Property = deviceFilterProperty;

    if (HR_SUCCESS(PhDevGetObjects(
        DevObjectTypeDevice,
        DevQueryFlagNone,
        RTL_NUMBER_OF(deviceProperties),
        deviceProperties,
        RTL_NUMBER_OF(deviceFilter),
        deviceFilter,
        &deviceCount,
        &deviceObjects
        )))
    {
        // Note: We can get a success with 0 results.
        if (deviceCount > 0)
        {
            DEV_OBJECT device = deviceObjects[0];
            PPH_STRING deviceName = NULL;
            PPH_STRING deviceDesc = NULL;
            PH_STRINGREF displayName;
            PH_STRINGREF displayDesc;
            PH_STRINGREF firstPart;
            PH_STRINGREF secondPart;

            displayName.Length = device.pProperties[0].BufferSize;
            displayName.Buffer = device.pProperties[0].Buffer;
            displayDesc.Length = device.pProperties[1].BufferSize;
            displayDesc.Buffer = device.pProperties[1].Buffer;

            if (PhSplitStringRefAtLastChar(&displayName, L';', &firstPart, &secondPart))
                deviceName = PhCreateString2(&secondPart);
            else
                deviceName = PhCreateString2(&displayName);

            if (PhSplitStringRefAtLastChar(&displayDesc, L';', &firstPart, &secondPart))
                deviceDesc = PhCreateString2(&secondPart);
            else
                deviceDesc = PhCreateString2(&displayDesc);

            if (deviceName->Length >= sizeof(UNICODE_NULL) && deviceName->Buffer[deviceName->Length / sizeof(WCHAR) - 1] == UNICODE_NULL)
                deviceName->Length -= sizeof(UNICODE_NULL); // PhTrimToNullTerminatorString(deviceName);
            if (deviceDesc->Length >= sizeof(UNICODE_NULL) && deviceDesc->Buffer[deviceDesc->Length / sizeof(WCHAR) - 1] == UNICODE_NULL)
                deviceDesc->Length -= sizeof(UNICODE_NULL); // PhTrimToNullTerminatorString(deviceDesc);

            if (!PhIsNullOrEmptyString(deviceDesc))
            {
                PH_FORMAT format[4];

                PhInitFormatSR(&format[0], deviceDesc->sr);
                PhInitFormatS(&format[1], L" (PDO: ");
                PhInitFormatSR(&format[2], ObjectName->sr);
                PhInitFormatC(&format[3], ')');

                PhSetReference(&objectPnPDeviceName, PhFormat(format, RTL_NUMBER_OF(format), 0));
            }
            else if (!PhIsNullOrEmptyString(deviceName))
            {
                PH_FORMAT format[4];

                PhInitFormatSR(&format[0], deviceName->sr);
                PhInitFormatS(&format[1], L" (PDO: ");
                PhInitFormatSR(&format[2], ObjectName->sr);
                PhInitFormatC(&format[3], ')');

                PhSetReference(&objectPnPDeviceName, PhFormat(format, RTL_NUMBER_OF(format), 0));
            }

            if (deviceDesc)
                PhDereferenceObject(deviceDesc);
            if (deviceName)
                PhDereferenceObject(deviceName);
        }

        PhDevFreeObjects(deviceCount, deviceObjects);
    }

    return objectPnPDeviceName;
}

/**
 * Formats a native registry object name into a standard Win32 registry path.
 *
 * \param Name A pointer to the native registry key name string.
 * \return PPH_STRING A string containing the formatted registry path.
 */
PPH_STRING PhFormatNativeKeyName(
    _In_ PPH_STRING Name
    )
{
    static CONST PH_STRINGREF hklmPrefix = PH_STRINGREF_INIT(L"\\Registry\\Machine");
    static CONST PH_STRINGREF hkcrPrefix = PH_STRINGREF_INIT(L"\\Registry\\Machine\\Software\\Classes");
    static CONST PH_STRINGREF hkuPrefix = PH_STRINGREF_INIT(L"\\Registry\\User");
    static PPH_STRING hkcuPrefix;
    static PPH_STRING hkcucrPrefix;

    static CONST PH_STRINGREF hklmString = PH_STRINGREF_INIT(L"HKLM");
    static CONST PH_STRINGREF hkcrString = PH_STRINGREF_INIT(L"HKCR");
    static CONST PH_STRINGREF hkuString = PH_STRINGREF_INIT(L"HKU");
    static CONST PH_STRINGREF hkcuString = PH_STRINGREF_INIT(L"HKCU");
    static CONST PH_STRINGREF hkcucrString = PH_STRINGREF_INIT(L"HKCU\\Software\\Classes");

    static PH_INITONCE initOnce = PH_INITONCE_INIT;

    PPH_STRING newName;
    PH_STRINGREF name;

    if (PhBeginInitOnce(&initOnce))
    {
        PH_TOKEN_USER tokenUser;
        PPH_STRING stringSid = NULL;

        if (NT_SUCCESS(PhGetTokenUser(PhGetOwnTokenAttributes().TokenHandle, &tokenUser)))
        {
            stringSid = PhSidToStringSid(tokenUser.User.Sid);
        }

        if (stringSid)
        {
            static CONST PH_STRINGREF registryUserPrefix = PH_STRINGREF_INIT(L"\\Registry\\User\\");
            static CONST PH_STRINGREF classesString = PH_STRINGREF_INIT(L"_Classes");

            hkcuPrefix = PhConcatStringRef2(&registryUserPrefix, &stringSid->sr);
            hkcucrPrefix = PhConcatStringRef2(&hkcuPrefix->sr, &classesString);

            PhDereferenceObject(stringSid);
        }
        else
        {
            hkcuPrefix = PhCreateString(L"..."); // some random string that won't ever get matched
            hkcucrPrefix = PhCreateString(L"...");
        }

        PhEndInitOnce(&initOnce);
    }

    name = Name->sr;

    if (PhStartsWithStringRef(&name, &hkcrPrefix, TRUE))
    {
        PhSkipStringRef(&name, hkcrPrefix.Length);
        newName = PhConcatStringRef2(&hkcrString, &name);
    }
    else if (PhStartsWithStringRef(&name, &hklmPrefix, TRUE))
    {
        PhSkipStringRef(&name, hklmPrefix.Length);
        newName = PhConcatStringRef2(&hklmString, &name);
    }
    else if (PhStartsWithStringRef(&name, &hkcucrPrefix->sr, TRUE))
    {
        PhSkipStringRef(&name, hkcucrPrefix->Length);
        newName = PhConcatStringRef2(&hkcucrString, &name);
    }
    else if (PhStartsWithStringRef(&name, &hkcuPrefix->sr, TRUE))
    {
        PhSkipStringRef(&name, hkcuPrefix->Length);
        newName = PhConcatStringRef2(&hkcuString, &name);
    }
    else if (PhStartsWithStringRef(&name, &hkuPrefix, TRUE))
    {
        PhSkipStringRef(&name, hkuPrefix.Length);
        newName = PhConcatStringRef2(&hkuString, &name);
    }
    else
    {
        PhSetReference(&newName, Name);
    }

    return newName;
}

/**
 * Queries the mapped file name backing a section object.
 *
 * \param SectionHandle A handle to the section object.
 * \param FileName Receives a string containing the file name.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetSectionFileName(
    _In_ HANDLE SectionHandle,
    _Out_ PPH_STRING *FileName
    )
{
    NTSTATUS status;
    SIZE_T viewSize;
    PVOID viewBase;
    ULONG allocationType;
    SECTION_BASIC_INFORMATION basicInfo;

    viewSize = 1; // Rounded up to a page. PAGE_SIZE fails for sections smaller than a page.
    viewBase = NULL;
    allocationType = 0;

    // MEM_MAPPED maps image sections without generating image load notifications,
    // but fails with STATUS_INVALID_PARAMETER for data sections.
    if (
        WindowsVersion >= WINDOWS_10_RS3 &&
        NT_SUCCESS(PhGetSectionBasicInformation(SectionHandle, &basicInfo)) &&
        FlagOn(basicInfo.AllocationAttributes, SEC_IMAGE)
        )
    {
        allocationType = MEM_MAPPED;
    }

    status = PhMapViewOfSection(
        SectionHandle,
        NtCurrentProcess(),
        &viewBase,
        0,
        NULL,
        &viewSize,
        ViewUnmap,
        allocationType,
        PAGE_READONLY
        );

    if (!NT_SUCCESS(status))
        return status;

    status = PhGetProcessMappedFileName(NtCurrentProcess(), viewBase, FileName);
    PhUnmapViewOfSection(NtCurrentProcess(), viewBase);

    return status;
}

/**
 * Standard callback that formats a client ID into a process/thread name string.
 *
 * \param ClientId A pointer to the client ID structure.
 * \return PPH_STRING A string containing the formatted client name.
 */
_Callback_ PPH_STRING PhStdGetClientIdName(
    _In_ PCLIENT_ID ClientId
    )
{
    return PhStdGetClientIdNameEx(ClientId, NULL);
}

/**
 * Formats a client ID into a name string with an optional pre-resolved process name.
 *
 * \param ClientId A pointer to the client ID structure.
 * \param ProcessName An optional string containing the process name.
 * \return PPH_STRING A string containing the formatted client name.
 */
PPH_STRING PhStdGetClientIdNameEx(
    _In_ PCLIENT_ID ClientId,
    _In_opt_ PPH_STRING ProcessName
    )
{
    PPH_STRING result;
    PPH_STRING processName = NULL;
    PPH_STRING threadName = NULL;
    PH_STRINGREF processNameStringRef;
    PH_STRINGREF threadNameStringRef;
    BOOLEAN processIsTerminated = FALSE;
    BOOLEAN threadIsTerminated = FALSE;

    PhInitializeStringRef(&processNameStringRef, L"unknown process");
    PhInitializeStringRef(&threadNameStringRef, L"unnamed thread");

    if (PhIsNullOrEmptyString(ProcessName))
    {
        if (ClientId->UniqueProcess == SYSTEM_PROCESS_ID)
        {
            if (processName = PhGetKernelFileName())
            {
                PhMoveReference(&processName, PhGetBaseName(processName));
                processNameStringRef.Length = processName->Length;
                processNameStringRef.Buffer = processName->Buffer;
            }
        }
        else
        {
            // Determine the name of the process ourselves (diversenok)
            if (ClientId->UniqueProcess && NT_SUCCESS(PhGetProcessImageFileNameById(
                ClientId->UniqueProcess,
                NULL,
                &processName
                )))
            {
                processNameStringRef.Length = processName->Length;
                processNameStringRef.Buffer = processName->Buffer;
            }
        }
    }
    else
    {
        processNameStringRef.Length = ProcessName->Length;
        processNameStringRef.Buffer = ProcessName->Buffer;
    }

    if (ClientId->UniqueProcess)
    {
        HANDLE processHandle;

        if (NT_SUCCESS(PhOpenProcessClientId(
            &processHandle,
            SYNCHRONIZE, // PROCESS_QUERY_LIMITED_INFORMATION
            ClientId
            )))
        {
            // Check if the process is alive
            PhGetProcessIsTerminated(processHandle, &processIsTerminated);

            // Use the name of the process if available
            //if (PhIsNullOrEmptyString(ProcessName) && NT_SUCCESS(PhGetProcessImageFileName(processHandle, &processName)))
            //{
            //    processNameStringRef.Length = processName->Length;
            //    processNameStringRef.Buffer = processName->Buffer;
            //}

            NtClose(processHandle);
        }
    }

    if (ClientId->UniqueThread)
    {
        HANDLE threadHandle;

        if (NT_SUCCESS(PhOpenThreadClientId(
            &threadHandle,
            THREAD_QUERY_LIMITED_INFORMATION,
            ClientId
            )))
        {
            // Check if the thread is alive
            PhGetThreadIsTerminated(threadHandle, &threadIsTerminated);

            // Use the name of the thread if available
            if (NT_SUCCESS(PhGetThreadName(threadHandle, &threadName)))
            {
                threadNameStringRef.Length = threadName->Length;
                threadNameStringRef.Buffer = threadName->Buffer;
            }

            NtClose(threadHandle);
        }
    }

    // Combine everything

    if (ClientId->UniqueThread)
    {
        PH_FORMAT format[10];

        // L"%s%.*s (%lu): %s%.*s (%lu)"
        PhInitFormatS(&format[0], processIsTerminated ? L"Terminated " : L"");
        PhInitFormatSR(&format[1], processNameStringRef);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(ClientId->UniqueProcess));
        PhInitFormatS(&format[4], L"): ");
        PhInitFormatS(&format[5], threadIsTerminated ? L"Terminated " : L"");
        PhInitFormatSR(&format[6], threadNameStringRef);
        PhInitFormatS(&format[7], L" (");
        PhInitFormatU(&format[8], HandleToUlong(ClientId->UniqueThread));
        PhInitFormatC(&format[9], L')');

        result = PhFormat(format, RTL_NUMBER_OF(format), 0);
    }
    else
    {
        PH_FORMAT format[5];

        // L"%s%.*s (%lu)"
        PhInitFormatS(&format[0], processIsTerminated ? L"Terminated " : L"");
        PhInitFormatSR(&format[1], processNameStringRef);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(ClientId->UniqueProcess));
        PhInitFormatC(&format[4], L')');

        result = PhFormat(format, RTL_NUMBER_OF(format), 0);
    }

    //result = PhFormatString(
    //    ClientId->UniqueThread ? L"%s%.*s (%lu): %s%.*s (%lu)" : L"%s%.*s (%lu)",
    //    processIsTerminated ? L"Terminated " : L"",
    //    processNameStringRef.Length / sizeof(WCHAR),
    //    processNameStringRef.Buffer,
    //    HandleToUlong(ClientId->UniqueProcess),
    //    threadIsTerminated ? L"terminated " : L"",
    //    threadNameStringRef.Length / sizeof(WCHAR),
    //    threadNameStringRef.Buffer,
    //    HandleToUlong(ClientId->UniqueThread)
    //    );

    PhClearReference(&processName);
    PhClearReference(&threadName);

    return result;
}

/**
 * Formats an object name into a descriptive, user-friendly display name based on its type.
 *
 * \param ProcessHandle A handle to the process owning the object.
 * \param Handle The object handle.
 * \param ObjectTypeNumber The object type number.
 * \param ObjectName The raw object name string.
 * \param TypeName The object type name string.
 * \param BestObjectName Receives the formatted display name string.
 * \param ResolvedObjectName Receives an optional resolved canonical name string.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpGetBestObjectName(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ ULONG ObjectTypeNumber,
    _In_ PPH_STRING ObjectName,
    _In_ PPH_STRING TypeName,
    _Out_ PPH_STRING *BestObjectName,
    _Out_ PPH_STRING *ResolvedObjectName
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    PPH_STRING bestObjectName = NULL;

    PhSetReference(ResolvedObjectName, ObjectName);

    switch (PhGetHandleObjectType(ObjectTypeNumber))
    {
    case PhHandleObjectTypeEtwRegistration:
        {
            if (KsiLevel() >= KphLevelMed)
            {
                KPH_ETWREG_BASIC_INFORMATION basicInfo;

                status = KphQueryInformationObject(
                    ProcessHandle,
                    Handle,
                    KphObjectEtwRegBasicInformation,
                    &basicInfo,
                    sizeof(KPH_ETWREG_BASIC_INFORMATION),
                    NULL
                    );

                if (NT_SUCCESS(status))
                {
                    bestObjectName = PhGetEtwPublisherName(&basicInfo.Guid);
                }
            }
        }
        break;
    case PhHandleObjectTypeFile:
        {
            // Use the socket address for AFD handles
            if (PhAfdIsSocketObjectName(ObjectName))
            {
                HANDLE dupHandle;

                status = NtDuplicateObject(
                    ProcessHandle,
                    Handle,
                    NtCurrentProcess(),
                    &dupHandle,
                    0,
                    0,
                    DUPLICATE_SAME_ACCESS | DUPLICATE_SAME_ATTRIBUTES
                    );

                if (NT_SUCCESS(status))
                {
                    PH_AFD_SOCKET_ADDRESS_INFORMATION addressInfo;

                    // Issue the queries on a worker thread since they can hang indefinitely on
                    // unresponsive socket handles (e.g. some duplicated AFD handles), then format
                    // the name here. (jxy-s)
                    if (NT_SUCCESS(PhCallPhAfdQuerySocketAddressInfoWithTimeout(dupHandle, &addressInfo)))
                        bestObjectName = PhAfdFormatSocketBestName(&addressInfo);

                    PhQueryCloseHandle(dupHandle);
                }
            }

            if (PhIsNullOrEmptyString(bestObjectName))
            {
                // Convert the file name to a DOS file name.
                bestObjectName = PhResolveDevicePrefix(&ObjectName->sr);

                if (PhIsNullOrEmptyString(bestObjectName))
                {
                    if (PhEnableProcessHandlePnPDeviceNameSupport)
                    {
                        if (PhStartsWithString2(ObjectName, L"\\Device\\", TRUE))
                        {
                            // The device might be a PDO... Query the PnP manager for the friendly name of the device. (dmex)
                            bestObjectName = PhGetPnPDeviceName(ObjectName);
                        }
                    }

                    if (PhIsNullOrEmptyString(bestObjectName))
                    {
                        // The file doesn't have a DOS filename and doesn't have a PnP friendly name.
                        PhSetReference(&bestObjectName, ObjectName);
                    }
                }
            }

            if (PhIsNullOrEmptyString(bestObjectName) && (KsiLevel() >= KphLevelMed))
            {
                HANDLE fileObjectDriver;
                PPH_STRING driverName;

                status = KphQueryInformationObject(
                    ProcessHandle,
                    Handle,
                    KphObjectFileObjectDriver,
                    &fileObjectDriver,
                    sizeof(HANDLE),
                    NULL
                    );

                if (NT_SUCCESS(status) && fileObjectDriver)
                {
                    if (NT_SUCCESS(PhGetDriverName(fileObjectDriver, &driverName)))
                    {
                        static CONST PH_STRINGREF prefix = PH_STRINGREF_INIT(L"Unnamed file: ");

                        PhMoveReference(&bestObjectName, PhConcatStringRef2(&prefix, &driverName->sr));
                        PhDereferenceObject(driverName);
                    }

                    PhQueryCloseHandle(fileObjectDriver);
                }
            }
        }
        break;
    case PhHandleObjectTypeJob:
        {
            PPH_GET_CLIENT_ID_NAME handleGetClientIdName = ReadPointerAcquire((PVOID const volatile*)&PhHandleGetClientIdName);
            HANDLE dupHandle;
            PJOBOBJECT_BASIC_PROCESS_ID_LIST processIdList;

            // Skip when we already have a valid job object name. (dmex)
            if (!PhIsNullOrEmptyString(ObjectName))
                goto CleanupExit;

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                JOB_OBJECT_QUERY,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            if (handleGetClientIdName && NT_SUCCESS(PhGetJobProcessIdList(dupHandle, &processIdList)))
            {
                PH_STRING_BUILDER sb;
                ULONG i;
                CLIENT_ID clientId;
                PPH_STRING name;

                PhInitializeStringBuilder(&sb, 40);
                clientId.UniqueThread = NULL;

                for (i = 0; i < processIdList->NumberOfProcessIdsInList; i++)
                {
                    clientId.UniqueProcess = (HANDLE)processIdList->ProcessIdList[i];
                    name = handleGetClientIdName(&clientId);

                    if (name)
                    {
                        PhAppendStringBuilder(&sb, &name->sr);
                        PhAppendStringBuilder2(&sb, L"; ");
                        PhDereferenceObject(name);
                    }
                }

                PhFree(processIdList);

                if (sb.String->Length != 0)
                    PhRemoveEndStringBuilder(&sb, 2);

                if (sb.String->Length == 0)
                    PhAppendStringBuilder2(&sb, L"(No processes)");

                bestObjectName = PhFinalStringBuilderString(&sb);
            }

            PhQueryCloseHandle(dupHandle);
        }
        break;
    case PhHandleObjectTypeKey:
        {
            bestObjectName = PhFormatNativeKeyName(ObjectName);
        }
        break;
    case PhHandleObjectTypeProcess:
        {
            PPH_GET_CLIENT_ID_NAME handleGetClientIdName = ReadPointerAcquire((PVOID const volatile*)&PhHandleGetClientIdName);
            CLIENT_ID clientId;

            clientId.UniqueThread = NULL;

            if (KsiLevel() >= KphLevelMed)
            {
                PROCESS_BASIC_INFORMATION basicInfo;

                status = KphQueryInformationObject(
                    ProcessHandle,
                    Handle,
                    KphObjectProcessBasicInformation,
                    &basicInfo,
                    sizeof(PROCESS_BASIC_INFORMATION),
                    NULL
                    );

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                clientId.UniqueProcess = basicInfo.UniqueProcessId;
            }
            else
            {
                HANDLE dupHandle;
                PROCESS_BASIC_INFORMATION basicInfo;

                status = NtDuplicateObject(
                    ProcessHandle,
                    Handle,
                    NtCurrentProcess(),
                    &dupHandle,
                    PROCESS_QUERY_LIMITED_INFORMATION,
                    0,
                    DUPLICATE_SAME_ATTRIBUTES
                    );

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                status = PhGetProcessBasicInformation(dupHandle, &basicInfo);
                PhQueryCloseHandle(dupHandle);

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                clientId.UniqueProcess = basicInfo.UniqueProcessId;
            }

            if (handleGetClientIdName)
                bestObjectName = handleGetClientIdName(&clientId);
        }
        break;
    case PhHandleObjectTypeSection:
        {
            HANDLE dupHandle = NULL;
            PPH_STRING fileName = NULL;

            if (!PhIsNullOrEmptyString(ObjectName))
                goto CleanupExit;

            if (KsiLevel() >= KphLevelMed)
            {
                ULONG returnLength;
                ULONG bufferSize;
                PUNICODE_STRING buffer;

                bufferSize = 0x100;
                buffer = PhAllocate(bufferSize);
                status = KphQueryInformationObject(
                    ProcessHandle,
                    Handle,
                    KphObjectSectionFileName,
                    buffer,
                    bufferSize,
                    &returnLength
                    );

                if (status == STATUS_BUFFER_OVERFLOW && returnLength > 0)
                {
                    PhFree(buffer);
                    bufferSize = returnLength;
                    buffer = PhAllocate(bufferSize);

                    status = KphQueryInformationObject(
                        ProcessHandle,
                        Handle,
                        KphObjectSectionFileName,
                        buffer,
                        bufferSize,
                        &returnLength
                        );
                }

                if (NT_SUCCESS(status))
                    fileName = PhCreateStringFromUnicodeString(buffer);

                PhFree(buffer);
            }
            else
            {
                status = NtDuplicateObject(
                    ProcessHandle,
                    Handle,
                    NtCurrentProcess(),
                    &dupHandle,
                    SECTION_QUERY | SECTION_MAP_READ,
                    0,
                    DUPLICATE_SAME_ATTRIBUTES
                    );

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                status = PhGetSectionFileName(dupHandle, &fileName);
            }

            if (NT_SUCCESS(status))
            {
                bestObjectName = PhResolveDevicePrefix(&fileName->sr);
                PhDereferenceObject(fileName);
            }
            else
            {
                SECTION_BASIC_INFORMATION basicInfo = { NULL };

                if (KsiLevel() >= KphLevelMed)
                {
                    status = KphQueryInformationObject(
                        ProcessHandle,
                        Handle,
                        KphObjectSectionBasicInformation,
                        &basicInfo,
                        sizeof(basicInfo),
                        NULL
                        );
                }
                else if (dupHandle)
                {
                    status = PhGetSectionBasicInformation(dupHandle, &basicInfo);
                }

                if (NT_SUCCESS(status))
                {
                    PH_FORMAT format[4];

                    PhInitFormatS(&format[0], PhGetSectionTypeString(basicInfo.AllocationAttributes));
                    PhInitFormatS(&format[1], L" (");
                    PhInitFormatSize(&format[2], basicInfo.MaximumSize.QuadPart);
                    PhInitFormatC(&format[3], ')');
                    bestObjectName = PhFormat(format, RTL_NUMBER_OF(format), 0);
                }
            }

            if (dupHandle)
                PhQueryCloseHandle(dupHandle);
        }
        break;
    case PhHandleObjectTypeThread:
        {
            PPH_GET_CLIENT_ID_NAME handleGetClientIdName = ReadPointerAcquire((PVOID const volatile*)&PhHandleGetClientIdName);
            CLIENT_ID clientId;

            if (KsiLevel() >= KphLevelMed)
            {
                THREAD_BASIC_INFORMATION basicInfo;

                status = KphQueryInformationObject(
                    ProcessHandle,
                    Handle,
                    KphObjectThreadBasicInformation,
                    &basicInfo,
                    sizeof(THREAD_BASIC_INFORMATION),
                    NULL
                    );

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                clientId = basicInfo.ClientId;
            }
            else
            {
                HANDLE dupHandle;
                THREAD_BASIC_INFORMATION basicInfo;

                status = NtDuplicateObject(
                    ProcessHandle,
                    Handle,
                    NtCurrentProcess(),
                    &dupHandle,
                    THREAD_QUERY_LIMITED_INFORMATION,
                    0,
                    DUPLICATE_SAME_ATTRIBUTES
                    );

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                status = PhGetThreadBasicInformation(dupHandle, &basicInfo);
                PhQueryCloseHandle(dupHandle);

                if (!NT_SUCCESS(status))
                    goto CleanupExit;

                clientId = basicInfo.ClientId;
            }

            if (handleGetClientIdName)
                bestObjectName = handleGetClientIdName(&clientId);
        }
        break;
    case PhHandleObjectTypeTmEn:
        {
            HANDLE dupHandle;
            ENLISTMENT_BASIC_INFORMATION basicInfo;

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                ENLISTMENT_QUERY_INFORMATION,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = PhGetEnlistmentBasicInformation(dupHandle, &basicInfo);
            PhQueryCloseHandle(dupHandle);

            if (NT_SUCCESS(status))
            {
                bestObjectName = PhFormatGuid(&basicInfo.EnlistmentId);
            }
        }
        break;
    case PhHandleObjectTypeTmRm:
        {
            HANDLE dupHandle;
            GUID guid;
            PPH_STRING description;

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                RESOURCEMANAGER_QUERY_INFORMATION,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = PhGetResourceManagerBasicInformation(
                dupHandle,
                &guid,
                &description
                );
            PhQueryCloseHandle(dupHandle);

            if (NT_SUCCESS(status))
            {
                if (!PhIsNullOrEmptyString(description))
                {
                    bestObjectName = description;
                }
                else
                {
                    bestObjectName = PhFormatGuid(&guid);

                    if (description)
                        PhDereferenceObject(description);
                }
            }
        }
        break;
    case PhHandleObjectTypeTmTm:
        {
            HANDLE dupHandle;
            PPH_STRING logFileName = NULL;
            TRANSACTIONMANAGER_BASIC_INFORMATION basicInfo;

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                TRANSACTIONMANAGER_QUERY_INFORMATION,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = PhGetTransactionManagerLogFileName(
                dupHandle,
                &logFileName
                );

            if (NT_SUCCESS(status) && !PhIsNullOrEmptyString(logFileName))
            {
                bestObjectName = PhGetFileName(logFileName);
                PhDereferenceObject(logFileName);
            }
            else
            {
                if (logFileName)
                    PhDereferenceObject(logFileName);

                status = PhGetTransactionManagerBasicInformation(
                    dupHandle,
                    &basicInfo
                    );

                if (NT_SUCCESS(status))
                {
                    bestObjectName = PhFormatGuid(&basicInfo.TmIdentity);
                }
            }

            PhQueryCloseHandle(dupHandle);
        }
        break;
    case PhHandleObjectTypeTmTx:
        {
            HANDLE dupHandle;
            PPH_STRING description = NULL;
            TRANSACTION_BASIC_INFORMATION basicInfo;

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                TRANSACTION_QUERY_INFORMATION,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = PhGetTransactionPropertiesInformation(
                dupHandle,
                NULL,
                NULL,
                &description
                );

            if (NT_SUCCESS(status) && !PhIsNullOrEmptyString(description))
            {
                bestObjectName = description;
            }
            else
            {
                if (description)
                    PhDereferenceObject(description);

                status = PhGetTransactionBasicInformation(
                    dupHandle,
                    &basicInfo
                    );

                if (NT_SUCCESS(status))
                {
                    bestObjectName = PhFormatGuid(&basicInfo.TransactionId);
                }
            }

            PhQueryCloseHandle(dupHandle);
        }
        break;
    case PhHandleObjectTypeToken:
        {
            HANDLE dupHandle;
            PH_TOKEN_USER tokenUser = { 0 };
            TOKEN_STATISTICS statistics = { 0 };

            status = NtDuplicateObject(
                ProcessHandle,
                Handle,
                NtCurrentProcess(),
                &dupHandle,
                TOKEN_QUERY,
                0,
                DUPLICATE_SAME_ATTRIBUTES
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = PhGetTokenUser(dupHandle, &tokenUser);
            PhGetTokenStatistics(dupHandle, &statistics);

            if (NT_SUCCESS(status))
            {
                PPH_STRING fullName;

                fullName = PhGetSidFullName(tokenUser.User.Sid, TRUE, NULL);

                if (fullName)
                {
                    PH_FORMAT format[4];

                    PhInitFormatSR(&format[0], fullName->sr);
                    PhInitFormatS(&format[1], L": 0x");
                    PhInitFormatX(&format[2], statistics.AuthenticationId.LowPart);
                    PhInitFormatS(&format[3], statistics.TokenType == TokenPrimary ? L" (Primary)" : L" (Impersonation)");

                    bestObjectName = PhFormat(format, RTL_NUMBER_OF(format), fullName->Length + 8 + 16 + 16);
                    PhDereferenceObject(fullName);
                }
            }

            PhQueryCloseHandle(dupHandle);
        }
        break;
    case PhHandleObjectTypeAlpcPort:
        {
            PROCESS_BASIC_INFORMATION processInfo;
            KPH_ALPC_COMMUNICATION_INFORMATION commsInfo;
            PKPH_ALPC_COMMUNICATION_NAMES_INFORMATION namesInfo;
            USHORT formatCount = 0;
            PH_FORMAT format[5];
            PPH_STRING name = NULL;
            CLIENT_ID clientId;

            if (KsiLevel() < KphLevelMed)
                goto CleanupExit;

            status = PhGetProcessBasicInformation(ProcessHandle, &processInfo);
            if (!NT_SUCCESS(status))
                goto CleanupExit;

            status = KphAlpcQueryInformation(
                ProcessHandle,
                Handle,
                KphAlpcCommunicationInformation,
                &commsInfo,
                sizeof(commsInfo),
                NULL
                );
            if (!NT_SUCCESS(status))
                goto CleanupExit;

            if (!NT_SUCCESS(KphAlpcQueryCommunicationsNamesInfo(ProcessHandle, Handle, &namesInfo)))
            {
                namesInfo = NULL;
            }

            if (commsInfo.ClientCommunicationPort.OwnerProcessId == processInfo.UniqueProcessId)
            {
                PhInitFormatS(&format[formatCount++], L"Client: ");
                if (commsInfo.ServerCommunicationPort.OwnerProcessId)
                {
                    PhInitFormatS(&format[formatCount++], L"Connection to ");
                    clientId.UniqueProcess = commsInfo.ServerCommunicationPort.OwnerProcessId;
                    clientId.UniqueThread = 0;
                    name = PhStdGetClientIdName(&clientId);
                }
                else if (commsInfo.ClientCommunicationPort.ConnectionRefused)
                {
                    PhInitFormatS(&format[formatCount++], L"Refused ");
                }
                else if (commsInfo.ClientCommunicationPort.Closed)
                {
                    PhInitFormatS(&format[formatCount++], L"Closed ");
                }
                else if (commsInfo.ClientCommunicationPort.Disconnected)
                {
                    PhInitFormatS(&format[formatCount++], L"Disconnected ");
                }
                else if (commsInfo.ClientCommunicationPort.ConnectionPending)
                {
                    PhInitFormatS(&format[formatCount++], L"Pending ");
                }
            }
            else if (commsInfo.ServerCommunicationPort.OwnerProcessId == processInfo.UniqueProcessId)
            {
                PhInitFormatS(&format[formatCount++], L"Server: ");
                if (commsInfo.ClientCommunicationPort.OwnerProcessId)
                {
                    PhInitFormatS(&format[formatCount++], L" Connection from ");
                    clientId.UniqueProcess = commsInfo.ClientCommunicationPort.OwnerProcessId;
                    clientId.UniqueThread = 0;
                    name = PhStdGetClientIdName(&clientId);
                }
                else if (commsInfo.ClientCommunicationPort.ConnectionRefused)
                {
                    PhInitFormatS(&format[formatCount++], L"Refused ");
                }
                else if (commsInfo.ServerCommunicationPort.Closed)
                {
                    PhInitFormatS(&format[formatCount++], L"Closed ");
                }
                else if (commsInfo.ServerCommunicationPort.Disconnected)
                {
                    PhInitFormatS(&format[formatCount++], L"Disconnected ");
                }
                else if (commsInfo.ServerCommunicationPort.ConnectionPending)
                {
                    PhInitFormatS(&format[formatCount++], L"Pending ");
                }
            }
            else if (commsInfo.ConnectionPort.OwnerProcessId == processInfo.UniqueProcessId)
            {
                PhInitFormatS(&format[formatCount++], L"Connection: ");
            }

            if (name)
            {
                PhInitFormatSR(&format[formatCount++], name->sr);

                if (namesInfo && namesInfo->ConnectionPort.Length > 0)
                {
                    PhInitFormatS(&format[formatCount++], L" on ");
                }
            }

            if (namesInfo && namesInfo->ConnectionPort.Length > 0)
            {
                PhInitFormatUCS(&format[formatCount++], &namesInfo->ConnectionPort);

                if (PhIsNullOrEmptyString(*ResolvedObjectName))
                    PhMoveReference(ResolvedObjectName, PhCreateStringFromUnicodeString(&namesInfo->ConnectionPort));
            }

            if (formatCount > 0)
                bestObjectName = PhFormat(format, formatCount, 0);

            if (name)
                PhDereferenceObject(name);

            if (namesInfo)
                PhFree(namesInfo);
        }
        break;
    }

CleanupExit:

    if (PhIsNullOrEmptyString(bestObjectName))
    {
        PhSetReference(&bestObjectName, ObjectName);
    }

    *BestObjectName = bestObjectName;

    return status;
}

/**
 * Gets information for a handle.
 *
 * \param ProcessHandle A handle to the process in which the handle resides.
 * \param Handle The handle value.
 * \param ObjectTypeNumber The object type number of the handle. You can specify -1 for this
 * parameter if the object type number is not known.
 * \param BasicInformation A variable which receives basic information about the object.
 * \param TypeName A variable which receives the object type name.
 * \param ObjectName A variable which receives the object name.
 * \param BestObjectName A variable which receives the formatted object name.
 *
 * \retval STATUS_INVALID_HANDLE The handle specified in \c ProcessHandle or \c Handle is invalid.
 * \retval STATUS_INVALID_PARAMETER_3 The value specified in \c ObjectTypeNumber is invalid.
 */
NTSTATUS PhGetHandleInformation(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ ULONG ObjectTypeNumber,
    _Out_opt_ POBJECT_BASIC_INFORMATION BasicInformation,
    _Out_opt_ PPH_STRING *TypeName,
    _Out_opt_ PPH_STRING *ObjectName,
    _Out_opt_ PPH_STRING *BestObjectName
    )
{
    NTSTATUS status;
    NTSTATUS subStatus;

    status = PhGetHandleInformationEx(
        ProcessHandle,
        Handle,
        ObjectTypeNumber,
        0,
        &subStatus,
        BasicInformation,
        TypeName,
        ObjectName,
        BestObjectName,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    // Fail if any component failed, for compatibility reasons.
    if (!NT_SUCCESS(subStatus))
    {
        if (TypeName)
            PhClearReference(TypeName);
        if (ObjectName)
            PhClearReference(ObjectName);
        if (BestObjectName)
            PhClearReference(BestObjectName);

        return subStatus;
    }

    return status;
}

/**
 * Gets information for a handle.
 *
 * \param ProcessHandle A handle to the process in which the handle resides.
 * \param Handle The handle value.
 * \param ObjectTypeNumber The object type number of the handle. You can specify -1 for this
 * parameter if the object type number is not known.
 * \param Flags Reserved.
 * \param SubStatus A variable which receives the NTSTATUS value of the last component that fails.
 * If all operations succeed, the value will be STATUS_SUCCESS. If the function returns an error
 * status, this variable is not set.
 * \param BasicInformation A variable which receives basic information about the object.
 * \param TypeName A variable which receives the object type name.
 * \param ObjectName A variable which receives the object name.
 * \param BestObjectName A variable which receives the formatted object name.
 * \param ExtraInformation Reserved.
 *
 * \retval STATUS_INVALID_HANDLE The handle specified in \c ProcessHandle or \c Handle is invalid.
 * \retval STATUS_INVALID_PARAMETER_3 The value specified in \c ObjectTypeNumber is invalid.
 *
 * \remarks If \a BasicInformation or \a TypeName are specified, the function will fail if either
 * cannot be queried. \a ObjectName, \a BestObjectName and \a ExtraInformation will be NULL if they
 * cannot be queried.
 */
NTSTATUS PhGetHandleInformationEx(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ ULONG ObjectTypeNumber,
    _Reserved_ ULONG Flags,
    _Out_opt_ PNTSTATUS SubStatus,
    _Out_opt_ POBJECT_BASIC_INFORMATION BasicInformation,
    _Out_opt_ PPH_STRING *TypeName,
    _Out_opt_ PPH_STRING *ObjectName,
    _Out_opt_ PPH_STRING *BestObjectName,
    _Reserved_ PVOID *ExtraInformation
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    NTSTATUS subStatus = STATUS_SUCCESS;
    HANDLE objectHandle = NULL;
    PPH_STRING typeName = NULL;
    PPH_STRING objectName = NULL;
    PPH_STRING bestObjectName = NULL;
    PPH_STRING resolvedObjectName = NULL;
    BOOLEAN ksienabled;

    if (ProcessHandle == NULL || Handle == NULL || Handle == NtCurrentProcess() || Handle == NtCurrentThread())
        return STATUS_INVALID_HANDLE;
    if (ObjectTypeNumber != ULONG_MAX && ObjectTypeNumber >= MAX_OBJECT_TYPE_NUMBER)
        return STATUS_INVALID_PARAMETER_3;

    ksienabled = (KsiLevel() >= KphLevelMed);

    if (ProcessHandle == NtCurrentProcess() || ksienabled)
    {
        objectHandle = Handle;
    }
    else
    {
        status = NtDuplicateObject(
            ProcessHandle,
            Handle,
            NtCurrentProcess(),
            &objectHandle,
            0,
            0,
            DUPLICATE_SAME_ACCESS | DUPLICATE_SAME_ATTRIBUTES
            );

        if (!NT_SUCCESS(status))
            return status;
    }

    // Get basic information.

    if (BasicInformation)
    {
        status = PhGetObjectBasicInformation(
            ProcessHandle,
            objectHandle,
            BasicInformation
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;
    }

    // Exit early if we don't need to get any other information.

    if (!TypeName && !ObjectName && !BestObjectName)
        goto CleanupExit;

    // Get the type name.

    status = PhGetObjectTypeName(
        ProcessHandle,
        objectHandle,
        ObjectTypeNumber,
        &typeName
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    // Exit early if we don't need to get the object name.

    if (!ObjectName && !BestObjectName)
        goto CleanupExit;

    // Get the object name.
    // If we're dealing with a file handle we must take special precautions so we don't hang.

    if (PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeFile) && !ksienabled)
    {
        status = PhGetObjectName(
            ProcessHandle,
            objectHandle,
            TRUE,
            &objectName
            );
    }
    else if (PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeEtwRegistration))
    {
        status = PhGetEtwObjectName(
            ProcessHandle,
            Handle,
            &objectName
            );
    }
    else
    {
        // Query the object normally.

        status = PhGetObjectName(
            ProcessHandle,
            objectHandle,
            FALSE,
            &objectName
            );
    }

    if (!NT_SUCCESS(status))
    {
        if (
            (ksienabled && PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeFile)) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeEtwRegistration) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeProcess) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeThread) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeToken) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeAlpcPort) ||
            PhIsObjectTypeIndex(ObjectTypeNumber, PhHandleObjectTypeSection)
            )
        {
            // PhpGetBestObjectName can provide us with a name.
            objectName = PhReferenceEmptyString();
            status = STATUS_SUCCESS;
        }
        else
        {
            subStatus = status;
            status = STATUS_SUCCESS;
            goto CleanupExit;
        }
    }

    // Exit early if we don't need to get the best object name.
    if (!BestObjectName)
        goto CleanupExit;

    status = PhpGetBestObjectName(
        ProcessHandle,
        Handle,
        ObjectTypeNumber,
        objectName,
        typeName,
        &bestObjectName,
        &resolvedObjectName
        );

    if (!NT_SUCCESS(status))
    {
        subStatus = status;
        status = STATUS_SUCCESS;
        goto CleanupExit;
    }

    PhMoveReference(&objectName, resolvedObjectName);

CleanupExit:

    if (NT_SUCCESS(status))
    {
        if (SubStatus)
            *SubStatus = subStatus;
        if (TypeName)
            PhSetReference(TypeName, typeName);
        if (ObjectName)
            PhSetReference(ObjectName, objectName);
        if (BestObjectName)
            PhSetReference(BestObjectName, bestObjectName);
    }

    if (!ksienabled && objectHandle && ProcessHandle != NtCurrentProcess())
    {
        PhQueryCloseHandle(objectHandle);
    }

    PhClearReference(&typeName);
    PhClearReference(&objectName);
    PhClearReference(&bestObjectName);

    return status;
}

/**
 * Enumerates all registered kernel object types in the system.
 *
 * \param ObjectTypes Receives an allocated buffer containing the object types information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumObjectTypes(
    _Out_ POBJECT_TYPES_INFORMATION *ObjectTypes
    )
{
    NTSTATUS status;
    PVOID buffer;
    ULONG bufferSize;
    ULONG returnLength;

    bufferSize = 0x1000;
    buffer = PhAllocate(bufferSize);

    while ((status = NtQueryObject(
        NULL,
        ObjectTypesInformation,
        buffer,
        bufferSize,
        &returnLength
        )) == STATUS_INFO_LENGTH_MISMATCH)
    {
        PhFree(buffer);
        bufferSize *= 2;

        // Fail if we're resizing the buffer to something very large.
        if (bufferSize > PH_LARGE_BUFFER_SIZE)
            return STATUS_INSUFFICIENT_RESOURCES;

        buffer = PhAllocate(bufferSize);
    }

    if (!NT_SUCCESS(status))
    {
        PhFree(buffer);
        return status;
    }

    *ObjectTypes = (POBJECT_TYPES_INFORMATION)buffer;

    return status;
}

/**
 * Retrieves the generic access rights mapping for a specific object type.
 *
 * \param TypeName The name of the object type.
 * \param GenericMapping Receives the generic access rights mapping structure.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhGetObjectTypeMask(
    _In_ PPH_STRINGREF TypeName,
    _Out_ PGENERIC_MAPPING GenericMapping
    )
{
    NTSTATUS status = STATUS_NOT_FOUND;
    POBJECT_TYPES_INFORMATION objectTypes;
    POBJECT_TYPE_INFORMATION objectType;

    if (NT_SUCCESS(PhEnumObjectTypes(&objectTypes)))
    {
        objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

        for (ULONG i = 0; i < objectTypes->NumberOfTypes; i++)
        {
            PH_STRINGREF typeName;

            PhUnicodeStringToStringRef(&objectType->TypeName, &typeName);

            if (PhEqualStringRef(&typeName, TypeName, TRUE))
            {
                *GenericMapping = objectType->GenericMapping;
                status = STATUS_SUCCESS;
                break;
            }

            objectType = PH_NEXT_OBJECT_TYPE(objectType);
        }

        PhFree(objectTypes);
    }

    return status;
}

/**
 * Retrieves the system object type index corresponding to an object type name.
 *
 * \param TypeName The name of the object type.
 * \return ULONG The object type index, or UCHAR_MAX if not found.
 */
ULONG PhGetObjectTypeNumber(
    _In_ PPH_STRINGREF TypeName
    )
{
    POBJECT_TYPES_INFORMATION objectTypes;
    POBJECT_TYPE_INFORMATION objectType;
    ULONG objectIndex = ULONG_MAX;
    ULONG i;

    if (NT_SUCCESS(PhEnumObjectTypes(&objectTypes)))
    {
        objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

        for (i = 0; i < objectTypes->NumberOfTypes; i++)
        {
            PH_STRINGREF typeNameSr;

            PhUnicodeStringToStringRef(&objectType->TypeName, &typeNameSr);

            if (PhEqualStringRef(&typeNameSr, TypeName, TRUE))
            {
                if (WindowsVersion >= WINDOWS_8_1)
                {
                    objectIndex = objectType->TypeIndex;
                    break;
                }
                else
                {
                    objectIndex = i + 2;
                    break;
                }
            }

            objectType = PH_NEXT_OBJECT_TYPE(objectType);
        }

        PhFree(objectTypes);
    }

    return objectIndex;
}

/**
 * Retrieves the object type name associated with an object type index.
 *
 * \param TypeIndex The system object type index.
 * \return PPH_STRING A string containing the object type name, or NULL if not found.
 */
PPH_STRING PhGetObjectTypeIndexName(
    _In_ ULONG TypeIndex
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static POBJECT_TYPES_INFORMATION objectTypes = NULL;
    POBJECT_TYPE_INFORMATION objectType;
    PPH_STRING objectTypeName = NULL;
    ULONG i;

    if (PhBeginInitOnce(&initOnce))
    {
        PhEnumObjectTypes(&objectTypes);
        PhEndInitOnce(&initOnce);
    }

    if (objectTypes)
    {
        objectType = PH_FIRST_OBJECT_TYPE(objectTypes);

        for (i = 0; i < objectTypes->NumberOfTypes; i++)
        {
            if (WindowsVersion >= WINDOWS_8_1)
            {
                if (TypeIndex == objectType->TypeIndex)
                {
                    objectTypeName = PhCreateStringFromUnicodeString(&objectType->TypeName);
                    break;
                }
            }
            else
            {
                if (TypeIndex == (i + 2))
                {
                    objectTypeName = PhCreateStringFromUnicodeString(&objectType->TypeName);
                    break;
                }
            }

            objectType = PH_NEXT_OBJECT_TYPE(objectType);
        }
    }

    return objectTypeName;
}

/**
 * Acquires an idle worker thread context for executing timeout-protected calls.
 *
 * \param Timeout An optional timeout interval for acquiring a worker thread.
 * \return PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT A pointer to the acquired thread context, or NULL on timeout/failure.
 */
PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT PhpAcquireCallWithTimeoutThread(
    _In_opt_ PLARGE_INTEGER Timeout
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT threadContext;
    PSLIST_ENTRY listEntry;
    PH_QUEUED_WAIT_BLOCK waitBlock;
    LARGE_INTEGER timeout;

    if (PhBeginInitOnce(&initOnce))
    {
        ULONG i;

        PhInitializeSListHead(&PhpCallWithTimeoutThreadListHead);

        for (i = 0; i < PH_QUERY_HACK_MAX_THREADS; i++)
        {
            threadContext = PhAllocate(sizeof(PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT));
            memset(threadContext, 0, sizeof(PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT));
            RtlInterlockedPushEntrySList(&PhpCallWithTimeoutThreadListHead, &threadContext->ListEntry);
        }

        PhEndInitOnce(&initOnce);
    }

    // Convert a relative timeout to an absolute one so that retrying the wait, after another
    // thread steals the released entry or a spurious wakeup, only waits for the remaining
    // time. (jxy-s)
    if (Timeout && Timeout->QuadPart < 0)
    {
        PhQuerySystemTime(&timeout);
        timeout.QuadPart -= Timeout->QuadPart;
        Timeout = &timeout;
    }

    while (TRUE)
    {
        if (listEntry = RtlInterlockedPopEntrySList(&PhpCallWithTimeoutThreadListHead))
            break;

        if (!Timeout || Timeout->QuadPart != 0)
        {
            PhQueueWakeEvent(&PhpCallWithTimeoutThreadReleaseEvent, &waitBlock);

            if (listEntry = RtlInterlockedPopEntrySList(&PhpCallWithTimeoutThreadListHead))
            {
                // A new entry has just become available; cancel the wait.
                PhSetWakeEvent(&PhpCallWithTimeoutThreadReleaseEvent, &waitBlock);
                break;
            }

            if (PhWaitForWakeEvent(&PhpCallWithTimeoutThreadReleaseEvent, &waitBlock, FALSE, Timeout) == STATUS_TIMEOUT)
            {
                // The deadline passed; make one last attempt in case an entry was released
                // after the wait timed out.
                listEntry = RtlInterlockedPopEntrySList(&PhpCallWithTimeoutThreadListHead);
                break;
            }
        }
        else
        {
            return NULL;
        }
    }

    if (!listEntry)
        return NULL;

    return CONTAINING_RECORD(listEntry, PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT, ListEntry);
}

/**
 * Releases a timeout worker thread context back to the idle pool.
 *
 * \param ThreadContext A pointer to the thread context to release.
 */
VOID PhpReleaseCallWithTimeoutThread(
    _Inout_ PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT ThreadContext
    )
{
    RtlInterlockedPushEntrySList(&PhpCallWithTimeoutThreadListHead, &ThreadContext->ListEntry);
    PhSetWakeEvent(&PhpCallWithTimeoutThreadReleaseEvent, NULL);
}

/**
 * Dispatches a routine to a worker thread and waits for completion with a timeout.
 *
 * \param ThreadContext A pointer to the worker thread context.
 * \param Routine The routine to execute on the worker thread.
 * \param Context An optional parameter passed to the routine.
 * \param Timeout The maximum duration to wait for routine execution.
 * \return NTSTATUS STATUS_SUCCESS if the routine completed, STATUS_TIMEOUT if timed out, or an error status.
 */
NTSTATUS PhpCallWithTimeout(
    _Inout_ PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT ThreadContext,
    _In_ PUSER_THREAD_START_ROUTINE Routine,
    _In_opt_ PVOID Context,
    _In_ PLARGE_INTEGER Timeout
    )
{
    NTSTATUS status;

    // Create objects if necessary.

    if (!ThreadContext->StartEventHandle)
    {
        if (!NT_SUCCESS(status = PhCreateEvent(&ThreadContext->StartEventHandle, EVENT_ALL_ACCESS, SynchronizationEvent, FALSE)))
            return status;
    }

    if (!ThreadContext->CompletedEventHandle)
    {
        if (!NT_SUCCESS(status = PhCreateEvent(&ThreadContext->CompletedEventHandle, EVENT_ALL_ACCESS, SynchronizationEvent, FALSE)))
            return status;
    }

    // Create a query thread if we don't have one.
    if (!ThreadContext->ThreadHandle)
    {
        CLIENT_ID clientId;

        NtClearEvent(ThreadContext->StartEventHandle);
        NtClearEvent(ThreadContext->CompletedEventHandle);

        if (!NT_SUCCESS(status = PhCreateUserThread(
            NtCurrentProcess(),
            NULL,
            THREAD_ALL_ACCESS,
            0,
            0,
            UInt32x32To64(32, 1024),
            0,
            PhpCallWithTimeoutThreadStart,
            ThreadContext,
            &ThreadContext->ThreadHandle,
            &clientId
            )))
        {
            return status;
        }

        // Wait for the thread to initialize.
        NtWaitForSingleObject(ThreadContext->CompletedEventHandle, FALSE, NULL);
    }

    ThreadContext->Routine = Routine;
    ThreadContext->Context = Context;

    NtSetEvent(ThreadContext->StartEventHandle, NULL);
    status = NtWaitForSingleObject(ThreadContext->CompletedEventHandle, FALSE, Timeout);

    ThreadContext->Routine = NULL;
    MemoryBarrier();
    ThreadContext->Context = NULL;

    if (status != STATUS_WAIT_0)
    {
        // The operation timed out, or there was an error. Kill the thread. On Vista and above, the
        // thread stack is freed automatically.
        NtTerminateThread(ThreadContext->ThreadHandle, STATUS_UNSUCCESSFUL);
        NtWaitForSingleObject(ThreadContext->ThreadHandle, FALSE, NULL);
        NtClose(ThreadContext->ThreadHandle);
        ThreadContext->ThreadHandle = NULL;

        if (status == STATUS_TIMEOUT)
            status = STATUS_IO_TIMEOUT;
        else
            status = STATUS_UNSUCCESSFUL;
    }

    return status;
}

/**
 * Worker thread entry point for executing timeout-protected function calls.
 *
 * \param Parameter A pointer to the PHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT structure.
 * \return NTSTATUS Thread exit status.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhpCallWithTimeoutThreadStart(
    _In_ PVOID Parameter
    )
{
    PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT threadContext = Parameter;

    NtSetEvent(threadContext->CompletedEventHandle, NULL);

    while (TRUE)
    {
        if (NtWaitForSingleObject(threadContext->StartEventHandle, FALSE, NULL) != STATUS_WAIT_0)
            continue;

        if (threadContext->Routine)
            threadContext->Routine(threadContext->Context);

        NtSetEvent(threadContext->CompletedEventHandle, NULL);
    }

    return STATUS_SUCCESS;
}

/**
 * Executes a callback routine on a separate worker thread with a timeout limit.
 *
 * \param Routine The routine to execute.
 * \param Context An optional parameter passed to the routine.
 * \param AcquireTimeout An optional timeout for acquiring a worker thread.
 * \param CallTimeout The maximum duration to wait for routine execution.
 * \return NTSTATUS Successful, timeout, or errant status.
 */
NTSTATUS PhCallWithTimeout(
    _In_ PUSER_THREAD_START_ROUTINE Routine,
    _In_opt_ PVOID Context,
    _In_opt_ PLARGE_INTEGER AcquireTimeout,
    _In_ PLARGE_INTEGER CallTimeout
    )
{
    NTSTATUS status;
    PPHP_CALL_WITH_TIMEOUT_THREAD_CONTEXT threadContext;

    if (threadContext = PhpAcquireCallWithTimeoutThread(AcquireTimeout))
    {
        status = PhpCallWithTimeout(threadContext, Routine, Context, CallTimeout);
        PhpReleaseCallWithTimeoutThread(threadContext);
    }
    else
    {
        status = STATUS_IO_TIMEOUT;
    }

    return status;
}

/**
 * Worker routine that performs various kernel object query calls.
 *
 * \param Parameter A pointer to the PHP_QUERY_OBJECT_COMMON_CONTEXT structure.
 * \return NTSTATUS Successful or errant status.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhpCommonQueryObjectRoutine(
    _In_ PVOID Parameter
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context = Parameter;
    IO_STATUS_BLOCK isb = { 0 };

    switch (context->Work)
    {
    case NtQueryObjectWork:
        context->Status = NtQueryObject(
            context->u.NtQueryObject.Handle,
            context->u.NtQueryObject.ObjectInformationClass,
            context->u.NtQueryObject.ObjectInformation,
            context->u.NtQueryObject.ObjectInformationLength,
            context->u.NtQueryObject.ReturnLength
            );
        break;
    case NtQuerySecurityObjectWork:
        context->Status = NtQuerySecurityObject(
            context->u.NtQuerySecurityObject.Handle,
            context->u.NtQuerySecurityObject.SecurityInformation,
            context->u.NtQuerySecurityObject.SecurityDescriptor,
            context->u.NtQuerySecurityObject.Length,
            context->u.NtQuerySecurityObject.LengthNeeded
            );
        break;
    case NtSetSecurityObjectWork:
        context->Status = NtSetSecurityObject(
            context->u.NtSetSecurityObject.Handle,
            context->u.NtSetSecurityObject.SecurityInformation,
            context->u.NtSetSecurityObject.SecurityDescriptor
            );
        break;
    case NtQueryFileInformationWork:
        {
            context->Status = NtQueryInformationFile(
                context->u.NtQueryFileInformation.Handle,
                &isb,
                context->u.NtQueryFileInformation.FileInformation,
                context->u.NtQueryFileInformation.FileInformationLength,
                context->u.NtQueryFileInformation.FileInformationClass
                );

            if (context->u.NtQueryFileInformation.ReturnLength)
                *context->u.NtQueryFileInformation.ReturnLength = (ULONG)isb.Information;
        }
        break;
    case KphQueryFileInformationWork:
        {
            context->Status = KphQueryInformationFile(
                context->u.KphQueryFileInformation.ProcessHandle,
                context->u.KphQueryFileInformation.Handle,
                context->u.KphQueryFileInformation.FileInformationClass,
                context->u.KphQueryFileInformation.FileInformation,
                context->u.KphQueryFileInformation.FileInformationLength,
                &isb
                );

            if (context->u.KphQueryFileInformation.ReturnLength)
                *context->u.KphQueryFileInformation.ReturnLength = (ULONG)isb.Information;
        }
        break;
    case PhAfdQuerySocketAddressInfoWork:
        context->Status = PhAfdQuerySocketAddressInfo(
            context->u.PhAfdQuerySocketAddressInfo.Handle,
            context->u.PhAfdQuerySocketAddressInfo.AddressInfo
            );
        break;
    case PhAfdQuerySimpleInfoWork:
        context->Status = PhAfdQuerySimpleInfo(
            context->u.PhAfdQuerySimpleInfo.Handle,
            context->u.PhAfdQuerySimpleInfo.InformationType,
            context->u.PhAfdQuerySimpleInfo.Information
            );
        break;
    case PhAfdQueryOptionWork:
        context->Status = PhAfdQueryOption(
            context->u.PhAfdQueryOption.Handle,
            context->u.PhAfdQueryOption.Level,
            context->u.PhAfdQueryOption.OptionName,
            context->u.PhAfdQueryOption.OptionValue
            );
        break;
    case PhAfdQueryTcpInfoWork:
        context->Status = PhAfdQueryTcpInfo(
            context->u.PhAfdQueryTcpInfo.Handle,
            context->u.PhAfdQueryTcpInfo.TcpInfo,
            context->u.PhAfdQueryTcpInfo.TcpInfoVersion
            );
        break;
    case PhAfdQueryTdiHandleWork:
        context->Status = PhAfdQueryTdiHandle(
            context->u.PhAfdQueryTdiHandle.Handle,
            context->u.PhAfdQueryTdiHandle.QueryMode,
            context->u.PhAfdQueryTdiHandle.TdiHandle
            );
        break;
    default:
        context->Status = STATUS_INVALID_PARAMETER;
        break;
    }

    return STATUS_SUCCESS;
}

/**
 * Executes a common kernel object query routine protected by a timeout.
 *
 * \param Context A pointer to the query object context.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhpCommonQueryObjectWithTimeout(
    _In_ PPHP_QUERY_OBJECT_COMMON_CONTEXT Context
    )
{
    NTSTATUS status;
    LARGE_INTEGER timeout;

    timeout.QuadPart = -(LONGLONG)UInt32x32To64(1, PH_TIMEOUT_SEC);
    status = PhCallWithTimeout(PhpCommonQueryObjectRoutine, Context, NULL, &timeout);

    if (NT_SUCCESS(status))
        status = Context->Status;

    PhFree(Context);

    return status;
}

/**
 * Calls NtQueryObject protected by a timeout to prevent deadlocks.
 *
 * \param Handle The object handle to query.
 * \param ObjectInformationClass The class of information to query.
 * \param ObjectInformation Buffer to receive the queried information.
 * \param ObjectInformationLength Size of the output buffer in bytes.
 * \param ReturnLength Optional receives the required buffer size.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallNtQueryObjectWithTimeout(
    _In_ HANDLE Handle,
    _In_ OBJECT_INFORMATION_CLASS ObjectInformationClass,
    _Out_writes_bytes_opt_(ObjectInformationLength) PVOID ObjectInformation,
    _In_ ULONG ObjectInformationLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = NtQueryObjectWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.NtQueryObject.Handle = Handle;
    context->u.NtQueryObject.ObjectInformationClass = ObjectInformationClass;
    context->u.NtQueryObject.ObjectInformation = ObjectInformation;
    context->u.NtQueryObject.ObjectInformationLength = ObjectInformationLength;
    context->u.NtQueryObject.ReturnLength = ReturnLength;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Calls NtQuerySecurityObject protected by a timeout.
 *
 * \param Handle The object handle to query.
 * \param SecurityInformation Security information flags to query.
 * \param SecurityDescriptor Buffer to receive the security descriptor.
 * \param Length Size of the security descriptor buffer in bytes.
 * \param LengthNeeded Receives the required buffer length.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallNtQuerySecurityObjectWithTimeout(
    _In_ HANDLE Handle,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _Out_writes_bytes_opt_(Length) PSECURITY_DESCRIPTOR SecurityDescriptor,
    _In_ ULONG Length,
    _Out_ PULONG LengthNeeded
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = NtQuerySecurityObjectWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.NtQuerySecurityObject.Handle = Handle;
    context->u.NtQuerySecurityObject.SecurityInformation = SecurityInformation;
    context->u.NtQuerySecurityObject.SecurityDescriptor = SecurityDescriptor;
    context->u.NtQuerySecurityObject.Length = Length;
    context->u.NtQuerySecurityObject.LengthNeeded = LengthNeeded;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Calls NtSetSecurityObject protected by a timeout.
 *
 * \param Handle The object handle to modify.
 * \param SecurityInformation Security information flags to set.
 * \param SecurityDescriptor Pointer to the new security descriptor.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallNtSetSecurityObjectWithTimeout(
    _In_ HANDLE Handle,
    _In_ SECURITY_INFORMATION SecurityInformation,
    _In_ PSECURITY_DESCRIPTOR SecurityDescriptor
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = NtSetSecurityObjectWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.NtSetSecurityObject.Handle = Handle;
    context->u.NtSetSecurityObject.SecurityInformation = SecurityInformation;
    context->u.NtSetSecurityObject.SecurityDescriptor = SecurityDescriptor;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Calls NtQueryInformationFile protected by a timeout to prevent hanging on named pipes or blocked files.
 *
 * \param Handle The file or device handle to query.
 * \param FileInformationClass The class of file information to query.
 * \param FileInformation Buffer to receive the queried file information.
 * \param FileInformationLength Size of the output buffer in bytes.
 * \param ReturnLength Optional receives the required buffer size.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallNtQueryFileInformationWithTimeout(
    _In_ HANDLE Handle,
    _In_ FILE_INFORMATION_CLASS FileInformationClass,
    _Out_writes_bytes_opt_(FileInformationLength) PVOID FileInformation,
    _In_ ULONG FileInformationLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = NtQueryFileInformationWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.NtQueryFileInformation.Handle = Handle;
    context->u.NtQueryFileInformation.FileInformationClass = FileInformationClass;
    context->u.NtQueryFileInformation.FileInformation = FileInformation;
    context->u.NtQueryFileInformation.FileInformationLength = FileInformationLength;
    context->u.NtQueryFileInformation.ReturnLength = ReturnLength;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Calls driver file query information protected by a timeout.
 *
 * \param ProcessHandle A handle to the process owning the file handle.
 * \param Handle The file handle to query.
 * \param FileInformationClass The class of file information to query.
 * \param FileInformation Buffer to receive the file information.
 * \param FileInformationLength Size of the output buffer in bytes.
 * \param ReturnLength Optional receives the required buffer size.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallKphQueryFileInformationWithTimeout(
    _In_ HANDLE ProcessHandle,
    _In_ HANDLE Handle,
    _In_ FILE_INFORMATION_CLASS FileInformationClass,
    _Out_writes_bytes_opt_(FileInformationLength) PVOID FileInformation,
    _In_ ULONG FileInformationLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = KphQueryFileInformationWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.KphQueryFileInformation.ProcessHandle = ProcessHandle;
    context->u.KphQueryFileInformation.Handle = Handle;
    context->u.KphQueryFileInformation.FileInformationClass = FileInformationClass;
    context->u.KphQueryFileInformation.FileInformation = FileInformation;
    context->u.KphQueryFileInformation.FileInformationLength = FileInformationLength;
    context->u.KphQueryFileInformation.ReturnLength = ReturnLength;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Queries socket local and remote address information with a timeout.
 *
 * \param Handle The socket endpoint handle.
 * \param AddressInfo Receives the socket address information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallPhAfdQuerySocketAddressInfoWithTimeout(
    _In_ HANDLE Handle,
    _Out_ PPH_AFD_SOCKET_ADDRESS_INFORMATION AddressInfo
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = PhAfdQuerySocketAddressInfoWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.PhAfdQuerySocketAddressInfo.Handle = Handle;
    context->u.PhAfdQuerySocketAddressInfo.AddressInfo = AddressInfo;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Queries AFD socket simple information with a timeout.
 *
 * \param Handle The socket endpoint handle.
 * \param InformationType The AFD information type to query.
 * \param Information Receives the queried AFD information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallPhAfdQuerySimpleInfoWithTimeout(
    _In_ HANDLE Handle,
    _In_ ULONG InformationType,
    _Out_ PAFD_INFORMATION Information
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = PhAfdQuerySimpleInfoWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.PhAfdQuerySimpleInfo.Handle = Handle;
    context->u.PhAfdQuerySimpleInfo.InformationType = InformationType;
    context->u.PhAfdQuerySimpleInfo.Information = Information;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Queries an AFD socket option value with a timeout.
 *
 * \param Handle The socket endpoint handle.
 * \param Level The socket option level.
 * \param OptionName The socket option identifier.
 * \param OptionValue Receives the option value.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallPhAfdQueryOptionWithTimeout(
    _In_ HANDLE Handle,
    _In_ ULONG Level,
    _In_ ULONG OptionName,
    _Out_ PULONG OptionValue
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = PhAfdQueryOptionWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.PhAfdQueryOption.Handle = Handle;
    context->u.PhAfdQueryOption.Level = Level;
    context->u.PhAfdQueryOption.OptionName = OptionName;
    context->u.PhAfdQueryOption.OptionValue = OptionValue;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Queries TCP connection information from an AFD socket handle with a timeout.
 *
 * \param Handle The socket endpoint handle.
 * \param TcpInfo Receives the TCP connection information.
 * \param TcpInfoVersion Receives the TCP information structure version.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallPhAfdQueryTcpInfoWithTimeout(
    _In_ HANDLE Handle,
    _Out_ PTCP_INFO_v2 TcpInfo,
    _Out_ PULONG TcpInfoVersion
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = PhAfdQueryTcpInfoWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.PhAfdQueryTcpInfo.Handle = Handle;
    context->u.PhAfdQueryTcpInfo.TcpInfo = TcpInfo;
    context->u.PhAfdQueryTcpInfo.TcpInfoVersion = TcpInfoVersion;

    return PhpCommonQueryObjectWithTimeout(context);
}

/**
 * Queries the underlying TDI device handle for an AFD socket with a timeout.
 *
 * \param Handle The socket endpoint handle.
 * \param QueryMode The TDI query mode.
 * \param TdiHandle Receives the queried TDI device handle.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCallPhAfdQueryTdiHandleWithTimeout(
    _In_ HANDLE Handle,
    _In_ ULONG QueryMode,
    _Out_ PHANDLE TdiHandle
    )
{
    PPHP_QUERY_OBJECT_COMMON_CONTEXT context;

    context = PhAllocate(sizeof(PHP_QUERY_OBJECT_COMMON_CONTEXT));
    context->Work = PhAfdQueryTdiHandleWork;
    context->Status = STATUS_UNSUCCESSFUL;
    context->u.PhAfdQueryTdiHandle.Handle = Handle;
    context->u.PhAfdQueryTdiHandle.QueryMode = QueryMode;
    context->u.PhAfdQueryTdiHandle.TdiHandle = TdiHandle;

    return PhpCommonQueryObjectWithTimeout(context);
}
