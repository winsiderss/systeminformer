/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2017-2026
 *
 */

#include <phapp.h>
#include <cpysave.h>
#include <emenu.h>
#include <secwmi.h>
#include <settings.h>
#include <mapldr.h>

#include <phsettings.h>
#include <procprp.h>
#include <procprpp.h>
#include <procprv.h>

#include <mi.h>
#include <wbemidl.h>

typedef struct _PH_PROCESS_WMI_CONTEXT
{
    HWND WindowHandle;
    HWND TreeNewHandle;
    HWND SearchWindowHandle;
    HFONT TreeNewFont;

    PPH_PROCESS_ITEM ProcessItem;
    PPH_STRING DefaultNamespace;
    ULONG_PTR  SearchMatchHandle;
    PPH_STRING StatusMessage;

    union
    {
        ULONG Flags;
        struct
        {
            ULONG HideDefaultNamespace : 1;
            ULONG HighlightDefaultNamespace : 1;
            ULONG Spare : 30;
        };
    };

    PPH_LIST NodeList;
    PPH_HASHTABLE NodeHashtable;
    PPH_TN_FILTER_ENTRY TreeFilterEntry;
    ULONG TreeNewSortColumn;
    PH_TN_FILTER_SUPPORT TreeFilterSupport;
    PH_SORT_ORDER TreeNewSortOrder;
    PH_CM_MANAGER Cm;
} PH_PROCESS_WMI_CONTEXT, *PPH_PROCESS_WMI_CONTEXT;

typedef struct _PH_WMI_ENTRY
{
    //PPH_STRING InstancePath;
    PPH_STRING RelativePath;
    PPH_STRING ProviderName;
    PPH_STRING ProviderNamespace;
    PPH_STRING FileName;
    PPH_STRING UserName;
} PH_WMI_ENTRY, *PPH_WMI_ENTRY;

typedef enum _PROCESS_WMI_TREE_MENU_ITEM
{
    PROCESS_WMI_TREE_MENU_ITEM_HIDE_DEFAULT_NAMESPACE = 1,
    PROCESS_WMI_TREE_MENU_ITEM_HIGHLIGHT_DEFAULT_NAMESPACE,
    PROCESS_WMI_TREE_MENU_ITEM_MAXIMUM
} WMI_TREE_MENU_ITEM;

typedef enum _PROCESS_WMI_TREE_COLUMN_ITEM
{
    PROCESS_WMI_COLUMN_ITEM_PROVIDER,
    PROCESS_WMI_COLUMN_ITEM_NAMESPACE,
    PROCESS_WMI_COLUMN_ITEM_FILENAME,
    PROCESS_WMI_COLUMN_ITEM_USER,
    PROCESS_WMI_COLUMN_ITEM_MAXIMUM
} WMI_TREE_COLUMN_ITEM;

typedef struct _PHP_PROCESS_WMI_TREENODE
{
    PH_TREENEW_NODE Node;

    ULONG Id;
    PPH_WMI_ENTRY Provider;

    PH_STRINGREF TextCache[PROCESS_WMI_COLUMN_ITEM_MAXIMUM];
} PHP_PROCESS_WMI_TREENODE, *PPHP_PROCESS_WMI_TREENODE;

PPHP_PROCESS_WMI_TREENODE PhpAddWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPH_WMI_ENTRY Entry
    );

VOID PhpClearWmiProviderTree(
    _In_ PPH_PROCESS_WMI_CONTEXT Context
    );

PPHP_PROCESS_WMI_TREENODE PhpGetSelectedWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context
    );

_Success_(return)
BOOLEAN PhpGetSelectedWmiProviderNodes(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _Out_ PPHP_PROCESS_WMI_TREENODE * *Nodes,
    _Out_ PULONG NumberOfNodes
    );

PVOID PhGetWmiUtilsDllBase(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID imageBaseAddress = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PPH_STRING fileName;

        if (fileName = PhGetSystemDirectoryWin32Z(L"\\wbem\\wmiutils.dll"))
        {
            imageBaseAddress = PhLoadLibrary(PhGetString(fileName));
            PhDereferenceObject(fileName);
        }

        {
            typedef void (WINAPI* _SetOaNoCache)(void);
            _SetOaNoCache SetOaNoCache_I;

            if (SetOaNoCache_I = PhGetModuleProcAddress(L"oleaut32.dll", "SetOaNoCache"))
            {
                SetOaNoCache_I();
            }
        }

        PhEndInitOnce(&initOnce);
    }

    return imageBaseAddress;
}

#if !defined(PHLIB_WBEM_DEPRECATED)
typedef MI_Result (MI_MAIN_CALL* _MI_Application_Initialize_I)(
    MI_Uint32 Flags,
    _In_opt_z_ const MI_Char* ApplicationId,
    _Outptr_opt_result_maybenull_ MI_Instance** ExtendedError,
    _Out_ MI_Application* Application
    );

static _MI_Application_Initialize_I MI_Application_Initialize_I = NULL;

static
HRESULT
PhpMiResultToHresult(
    _In_ MI_Result Result
    )
{
    NTSTATUS status;

    status = PhMiResultToNtStatus(Result);

    if (NT_SUCCESS(status))
        return S_OK;

    return HRESULT_FROM_WIN32(PhNtStatusToDosError(status));
}

static
PVOID
PhpInitializeManagementInfrastructureApi(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID imageBaseAddress = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        imageBaseAddress = PhLoadLibrary(L"mi.dll");
        PhEndInitOnce(&initOnce);
    }

    return imageBaseAddress;
}

static
HRESULT
PhpInitializeMiApplication(
    _Out_ MI_Application* Application
    )
{
    PVOID imageBaseAddress;
    MI_Result miResult;

    if (!MI_Application_Initialize_I)
    {
        if (imageBaseAddress = PhpInitializeManagementInfrastructureApi())
            MI_Application_Initialize_I = PhGetDllBaseProcedureAddress(imageBaseAddress, "MI_Application_InitializeV1", 0);
    }

    if (!MI_Application_Initialize_I)
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);

    miResult = MI_Application_Initialize_I(
        0,
        NULL,
        NULL,
        Application
        );

    return PhpMiResultToHresult(miResult);
}

static
HRESULT
PhpCreateMiSession(
    _Out_ MI_Application* Application,
    _Out_ MI_Session* Session
    )
{
    HRESULT status = S_OK;
    MI_Result miResult;

    memset(Application, 0, sizeof(MI_Application));
    memset(Session, 0, sizeof(MI_Session));

    //*Application = MI_APPLICATION_NULL;
    //*Session = MI_SESSION_NULL;

    status = PhpInitializeMiApplication(Application);

    if (HR_FAILED(status))
        return status;

    miResult = MI_Application_NewSession(
        Application,
        NULL,
        NULL,
        NULL,
        NULL,
        NULL,
        Session
        );

    if (miResult != MI_RESULT_OK)
    {
        MI_Application_Close(Application);
        //*Application = MI_APPLICATION_NULL;
        memset(Application, 0, sizeof(MI_Application));
        return PhpMiResultToHresult(miResult);
    }

    return S_OK;
}

static
HRESULT
PhpCreateMiOperationOptions(
    _In_ MI_Application* Application,
    _In_ LONG Timeout,
    _Out_ MI_OperationOptions* Options,
    _Out_ PBOOLEAN Created
    )
{
    MI_Result miResult;

    *Created = FALSE;
    //*Options = MI_OPERATIONOPTIONS_NULL;
    memset(Options, 0, sizeof(MI_OperationOptions));

    if (Timeout < 0)
        return S_OK;

    miResult = MI_Application_NewOperationOptions(
        Application,
        FALSE,
        Options
        );

    if (miResult != MI_RESULT_OK)
        return PhpMiResultToHresult(miResult);

    {
        MI_Interval interval = { 0 };
        ULONGLONG microseconds = (ULONGLONG)(ULONG)Timeout * 1000ULL;

        interval.days = (MI_Uint32)(microseconds / (24ULL * 60 * 60 * 1000 * 1000));
        microseconds %= (24ULL * 60 * 60 * 1000 * 1000);
        interval.hours = (MI_Uint32)(microseconds / (60ULL * 60 * 1000 * 1000));
        microseconds %= (60ULL * 60 * 1000 * 1000);
        interval.minutes = (MI_Uint32)(microseconds / (60ULL * 1000 * 1000));
        microseconds %= (60ULL * 1000 * 1000);
        interval.seconds = (MI_Uint32)(microseconds / (1000ULL * 1000));
        interval.microseconds = (MI_Uint32)(microseconds % (1000ULL * 1000));

        miResult = MI_OperationOptions_SetTimeout(
            Options,
            &interval
            );

        if (miResult != MI_RESULT_OK)
        {
            MI_OperationOptions_Delete(Options);
            //*Options = MI_OPERATIONOPTIONS_NULL;
            return PhpMiResultToHresult(miResult);
        }
    }

    *Created = TRUE;
    return S_OK;
}

/**
 * Cancels an operation and consumes any remaining results. MI_Operation_Close blocks
 * until the final result of a synchronous operation has been read.
 */
static
VOID
PhpCancelMiOperation(
    _Inout_ MI_Operation* Operation,
    _In_ MI_Boolean MoreResults
    )
{
    const MI_Instance* instance;
    const MI_Instance* completionDetails;
    const MI_Char* errorMessage;
    MI_Result operationResult;

    if (!MoreResults || !Operation->ft)
        return;

    MI_Operation_Cancel(Operation, MI_REASON_NONE);

    while (MoreResults && MI_Operation_GetInstance(
        Operation,
        &instance,
        &MoreResults,
        &operationResult,
        &errorMessage,
        &completionDetails
        ) == MI_RESULT_OK)
    {
        NOTHING;
    }
}

/**
 * Escapes a value for use inside a single-quoted WQL string literal (backslash is the escape character).
 */
static
PPH_STRING
PhpEscapeWqlString(
    _In_opt_ PPH_STRING String
    )
{
    PH_STRING_BUILDER stringBuilder;

    if (PhIsNullOrEmptyString(String))
        return PhReferenceEmptyString();

    PhInitializeStringBuilder(&stringBuilder, String->Length / sizeof(WCHAR) + 8);

    for (SIZE_T i = 0; i < String->Length / sizeof(WCHAR); i++)
    {
        WCHAR c = String->Buffer[i];

        if (c == L'\\' || c == L'\'')
            PhAppendCharStringBuilder(&stringBuilder, L'\\');

        PhAppendCharStringBuilder(&stringBuilder, c);
    }

    return PhFinalStringBuilderString(&stringBuilder);
}
#endif

#if defined(PHLIB_WBEM_DEPRECATED)
HRESULT PhpWmiProviderExecMethod(
    _In_ PPH_STRINGREF Method,
    _In_ PWSTR ProcessIdString,
    _In_ PPH_WMI_ENTRY Entry
    )
{
    static CONST PH_STRINGREF wbemResource = PH_STRINGREF_INIT(L"Root\\CIMV2");
    static CONST PH_STRINGREF wbemLanguage = PH_STRINGREF_INIT(L"WQL");
    HRESULT status;
    PPH_STRING querySelectString = NULL;
    BSTR wbemResourceString = NULL;
    BSTR wbemLanguageString = NULL;
    BSTR wbemQueryString = NULL;
    IWbemLocator* wbemLocator = NULL;
    IWbemServices* wbemServices = NULL;
    IEnumWbemClassObject* wbemEnumerator = NULL;
    IWbemClassObject* wbemClassObject;

    status = PhGetWbemLocatorClass(
        &wbemLocator
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    wbemResourceString = PhStringRefToBSTR(&wbemResource);
    status = IWbemLocator_ConnectServer(
        wbemLocator,
        wbemResourceString,
        NULL,
        NULL,
        NULL,
        WBEM_FLAG_CONNECT_USE_MAX_WAIT,
        NULL,
        NULL,
        &wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = PhCoSetProxyBlanket(
        (IUnknown*)wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    querySelectString = PhFormatString(
        L"%s %s %s %s %s %s = %s",
        L"SELECT",
        L"Namespace,Provider,User,__RELPATH",
        L"FROM",
        L"Msft_Providers",
        L"WHERE",
        L"HostProcessIdentifier",
        ProcessIdString
        );

    wbemLanguageString = PhStringRefToBSTR(&wbemLanguage);
    wbemQueryString = PhStringRefToBSTR(&querySelectString->sr);

    if (HR_FAILED(status = IWbemServices_ExecQuery(
        wbemServices,
        wbemLanguageString,
        wbemQueryString,
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        NULL,
        &wbemEnumerator
        )))
    {
        goto CleanupExit;
    }

    while (TRUE)
    {
        PPH_STRING namespacePath = NULL;
        PPH_STRING providerName = NULL;
        PPH_STRING userName = NULL;
        PPH_STRING relativePath = NULL;
        ULONG count = 0;

        IEnumWbemClassObject_Next(wbemEnumerator, WBEM_INFINITE, 1, &wbemClassObject, &count);

        if (count == 0)
            break;

        namespacePath = PhGetWbemClassObjectString(wbemClassObject, L"Namespace");
        providerName = PhGetWbemClassObjectString(wbemClassObject, L"Provider");
        userName = PhGetWbemClassObjectString(wbemClassObject, L"User");
        relativePath = PhGetWbemClassObjectString(wbemClassObject, L"__RELPATH");

        if (namespacePath && providerName && userName && relativePath)
        {
            if (
                PhEqualString(Entry->ProviderNamespace, namespacePath, FALSE) &&
                PhEqualString(Entry->ProviderName, providerName, FALSE) &&
                PhEqualString(Entry->UserName, userName, FALSE)
                )
            {
                BSTR wbemPathString = PhStringRefToBSTR(&relativePath->sr);
                BSTR wbemMethodString = PhStringRefToBSTR(Method);

                status = IWbemServices_ExecMethod(
                    wbemServices,
                    wbemPathString,
                    wbemMethodString,
                    0,
                    NULL,
                    wbemClassObject,
                    NULL,
                    NULL
                    );

                SysFreeString(wbemMethodString);
                SysFreeString(wbemPathString);
            }
        }

        if (relativePath)
            PhDereferenceObject(relativePath);
        if (userName)
            PhDereferenceObject(userName);
        if (providerName)
            PhDereferenceObject(providerName);
        if (namespacePath)
            PhDereferenceObject(namespacePath);

        IWbemClassObject_Release(wbemClassObject);
    }

CleanupExit:
    if (wbemQueryString)
        SysFreeString(wbemQueryString);
    if (wbemLanguageString)
        SysFreeString(wbemLanguageString);
    if (wbemResourceString)
        SysFreeString(wbemResourceString);
    if (querySelectString)
        PhDereferenceObject(querySelectString);
    if (wbemEnumerator)
        IEnumWbemClassObject_Release(wbemEnumerator);
    if (wbemServices)
        IWbemServices_Release(wbemServices);
    if (wbemLocator)
        IWbemLocator_Release(wbemLocator);

    return status;
}
#else
HRESULT PhpWmiProviderExecMethod(
    _In_ PPH_STRINGREF Method,
    _In_ PWSTR ProcessIdString,
    _In_ PPH_WMI_ENTRY Entry
    )
{
    HRESULT status = S_OK;
    MI_Application application = MI_APPLICATION_NULL;
    MI_Session session = MI_SESSION_NULL;
    MI_Operation operation = MI_OPERATION_NULL;
    PPH_STRING queryString = NULL;
    const MI_Instance* instance = NULL;
    const MI_Instance* completionDetails = NULL;
    const MI_Char* errorMessage = NULL;
    MI_Boolean moreResults = FALSE;
    MI_Result miResult;
    MI_Result operationResult = MI_RESULT_OK;
    ULONG matchCount = 0;
    PPH_STRING namespaceString;
    PPH_STRING providerString;
    PPH_STRING userString;

    status = PhpCreateMiSession(
        &application,
        &session
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    namespaceString = PhpEscapeWqlString(Entry->ProviderNamespace);
    providerString = PhpEscapeWqlString(Entry->ProviderName);
    userString = PhpEscapeWqlString(Entry->UserName);
    queryString = PhFormatString(
        L"SELECT %s FROM Msft_Providers WHERE HostProcessIdentifier = %s AND Namespace = '%s' AND Provider = '%s' AND User = '%s'",
        L"Namespace,Provider,User,__RELPATH",
        ProcessIdString,
        PhGetString(namespaceString),
        PhGetString(providerString),
        PhGetString(userString)
        );
    PhDereferenceObject(userString);
    PhDereferenceObject(providerString);
    PhDereferenceObject(namespaceString);

    MI_Session_QueryInstances(
        &session,
        0,
        NULL,
        L"root\\CIMV2",
        L"WQL",
        PhGetString(queryString),
        NULL,
        &operation
        );

    for (;;)
    {
        miResult = MI_Operation_GetInstance(
            &operation,
            &instance,
            &moreResults,
            &operationResult,
            &errorMessage,
            &completionDetails
            );

        if (miResult != MI_RESULT_OK)
        {
            status = PhpMiResultToHresult(miResult);
            break;
        }

        if (!instance)
            break;

        matchCount++;

        if (matchCount > 1)
        {
            status = HRESULT_FROM_WIN32(ERROR_DUP_NAME);
            break;
        }

        {
            MI_Operation methodOperation = MI_OPERATION_NULL;
            const MI_Instance* methodInstance = NULL;
            const MI_Instance* methodCompletionDetails = NULL;
            const MI_Char* methodErrorMessage = NULL;
            MI_Boolean methodMoreResults = FALSE;
            MI_Result methodOperationResult = MI_RESULT_OK;

            MI_Session_Invoke(
                &session,
                0,
                NULL,
                L"root\\CIMV2",
                L"Msft_Providers",
                Method->Buffer,
                instance,
                NULL,
                NULL,
                &methodOperation
                );

            for (;;)
            {
                MI_Value value;
                MI_Type type;

                miResult = MI_Operation_GetInstance(
                    &methodOperation,
                    &methodInstance,
                    &methodMoreResults,
                    &methodOperationResult,
                    &methodErrorMessage,
                    &methodCompletionDetails
                    );

                if (miResult != MI_RESULT_OK)
                {
                    status = PhpMiResultToHresult(miResult);
                    break;
                }

                if (!methodInstance)
                    break;

                if (MI_Instance_GetElement(
                    methodInstance,
                    L"ReturnValue",
                    &value,
                    &type,
                    NULL,
                    NULL
                    ) == MI_RESULT_OK &&
                    type == MI_UINT32 &&
                    value.uint32 != ERROR_SUCCESS)
                {
                    status = HRESULT_FROM_WIN32(value.uint32);
                }

                if (HR_FAILED(status) || !methodMoreResults)
                    break;
            }

            if (HR_SUCCESS(status) && methodOperationResult != MI_RESULT_OK)
            {
                status = PhpMiResultToHresult(methodOperationResult);
            }

            if (miResult == MI_RESULT_OK)
                PhpCancelMiOperation(&methodOperation, methodMoreResults);
            MI_Operation_Close(&methodOperation);
        }

        if (HR_FAILED(status) || !moreResults)
            break;
    }

    if (miResult == MI_RESULT_OK)
        PhpCancelMiOperation(&operation, moreResults);

    if (HR_SUCCESS(status))
    {
        if (matchCount == 0)
            status = HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
        else if (operationResult != MI_RESULT_OK)
            status = PhpMiResultToHresult(operationResult);
    }

CleanupExit:
    if (queryString)
        PhDereferenceObject(queryString);

    MI_Operation_Close(&operation);

    if (session.ft)
        MI_Session_Close(&session, NULL, NULL);
    if (application.ft)
        MI_Application_Close(&application);

    return status;
}
#endif

#if defined(PHLIB_WBEM_DEPRECATED)
HRESULT PhpQueryWmiProviderFileName(
    _In_ PPH_STRING ProviderNameSpace,
    _In_ PPH_STRING ProviderName,
    _Out_ PPH_STRING *FileName
    )
{
    static CONST PH_STRINGREF wbemLanguage = PH_STRINGREF_INIT(L"WQL");
    HRESULT status;
    PPH_STRING fileName = NULL;
    PPH_STRING clsidString = NULL;
    PPH_STRING querySelectString = NULL;
    BSTR wbemResourceString = NULL;
    BSTR wbemLanguageString = NULL;
    BSTR wbemQueryString = NULL;
    IWbemLocator* wbemLocator = NULL;
    IWbemServices* wbemServices = NULL;
    IEnumWbemClassObject* wbemEnumerator = NULL;
    IWbemClassObject *wbemClassObject = NULL;
    ULONG count = 0;

    status = PhGetWbemLocatorClass(
        &wbemLocator
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    wbemResourceString = PhStringRefToBSTR(&ProviderNameSpace->sr);
    status = IWbemLocator_ConnectServer(
        wbemLocator,
        wbemResourceString,
        NULL,
        NULL,
        NULL,
        WBEM_FLAG_CONNECT_USE_MAX_WAIT,
        NULL,
        NULL,
        &wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = PhCoSetProxyBlanket(
        (IUnknown*)wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    querySelectString = PhFormatString(
        L"%s %s %s %s %s %s = '%s'",
        L"SELECT",
        L"clsid",
        L"FROM",
        L"__Win32Provider",
        L"WHERE",
        L"Name",
        PhGetString(ProviderName)
        );

    wbemLanguageString = PhStringRefToBSTR(&wbemLanguage);
    wbemQueryString = PhStringRefToBSTR(&querySelectString->sr);

    if (HR_FAILED(status = IWbemServices_ExecQuery(
        wbemServices,
        wbemLanguageString,
        wbemQueryString,
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        NULL,
        &wbemEnumerator
        )))
    {
        goto CleanupExit;
    }

    if (HR_SUCCESS(status = IEnumWbemClassObject_Next(
        wbemEnumerator,
        WBEM_INFINITE,
        1,
        &wbemClassObject,
        &count
        )))
    {
        clsidString = PhGetWbemClassObjectString(wbemClassObject, L"CLSID");
        IWbemClassObject_Release(wbemClassObject);
    }

    // Lookup the GUID in the registry to determine the name and file name.

    if (clsidString)
    {
        HANDLE keyHandle;
        PPH_STRING keyPath;

        keyPath = PhConcatStrings(
            4,
            L"CLSID\\",
            PhGetString(clsidString),
            L"\\",
            L"InprocServer32"
            );

        if (HR_SUCCESS(status = HRESULT_FROM_NT(PhOpenKey(
            &keyHandle,
            KEY_QUERY_VALUE,
            PH_KEY_CLASSES_ROOT,
            &keyPath->sr,
            0
            ))))
        {
            if (fileName = PhQueryRegistryString(keyHandle, NULL))
            {
                PPH_STRING expandedString;

                if (expandedString = PhExpandEnvironmentStrings(&fileName->sr))
                {
                    PhMoveReference(&fileName, expandedString);
                }
            }

            NtClose(keyHandle);
        }

        PhDereferenceObject(keyPath);
    }

CleanupExit:
    if (wbemQueryString)
        SysFreeString(wbemQueryString);
    if (wbemLanguageString)
        SysFreeString(wbemLanguageString);
    if (wbemResourceString)
        SysFreeString(wbemResourceString);
    if (clsidString)
        PhDereferenceObject(clsidString);
    if (querySelectString)
        PhDereferenceObject(querySelectString);
    if (wbemEnumerator)
        IEnumWbemClassObject_Release(wbemEnumerator);
    if (wbemServices)
        IWbemServices_Release(wbemServices);
    if (wbemLocator)
        IWbemLocator_Release(wbemLocator);

    if (HR_SUCCESS(status))
    {
        *FileName = fileName;
    }

    return status;
}
#else
HRESULT PhpQueryWmiProviderFileName(
    _In_ PPH_STRING ProviderNameSpace,
    _In_ PPH_STRING ProviderName,
    _Out_ PPH_STRING *FileName
    )
{
    HRESULT status = S_OK;
    PPH_STRING fileName = NULL;
    PPH_STRING clsidString = NULL;
    PPH_STRING queryString = NULL;
    MI_Application application = MI_APPLICATION_NULL;
    MI_Session session = MI_SESSION_NULL;
    MI_Operation operation = MI_OPERATION_NULL;
    const MI_Instance* instance = NULL;
    const MI_Instance* completionDetails = NULL;
    const MI_Char* errorMessage = NULL;
    MI_Boolean moreResults = FALSE;
    MI_Result miResult;
    MI_Result operationResult = MI_RESULT_OK;

    status = PhpCreateMiSession(
        &application,
        &session
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    {
        PPH_STRING providerString = PhpEscapeWqlString(ProviderName);

        queryString = PhFormatString(
            L"%s %s %s %s %s %s = '%s'",
            L"SELECT",
            L"clsid",
            L"FROM",
            L"__Win32Provider",
            L"WHERE",
            L"Name",
            PhGetString(providerString)
            );

        PhDereferenceObject(providerString);
    }

    MI_Session_QueryInstances(
        &session,
        0,
        NULL,
        PhGetString(ProviderNameSpace),
        L"WQL",
        PhGetString(queryString),
        NULL,
        &operation
        );

    miResult = MI_Operation_GetInstance(
        &operation,
        &instance,
        &moreResults,
        &operationResult,
        &errorMessage,
        &completionDetails
        );

    if (miResult != MI_RESULT_OK)
    {
        status = PhpMiResultToHresult(miResult);
        goto CleanupExit;
    }

    if (instance)
    {
        clsidString = PhGetMiClassObjectString(instance, L"CLSID");
    }

    if (!moreResults && operationResult != MI_RESULT_OK)
    {
        status = PhpMiResultToHresult(operationResult);
        goto CleanupExit;
    }

    PhpCancelMiOperation(&operation, moreResults);

    if (clsidString)
    {
        HANDLE keyHandle;
        PPH_STRING keyPath;

        keyPath = PhConcatStrings(
            4,
            L"CLSID\\",
            PhGetString(clsidString),
            L"\\",
            L"InprocServer32"
            );

        if (HR_SUCCESS(status = HRESULT_FROM_NT(PhOpenKey(
            &keyHandle,
            KEY_QUERY_VALUE,
            PH_KEY_CLASSES_ROOT,
            &keyPath->sr,
            0
            ))))
        {
            if (fileName = PhQueryRegistryString(keyHandle, NULL))
            {
                PPH_STRING expandedString;

                if (expandedString = PhExpandEnvironmentStrings(&fileName->sr))
                {
                    PhMoveReference(&fileName, expandedString);
                }
            }

            NtClose(keyHandle);
        }

        PhDereferenceObject(keyPath);
    }

CleanupExit:
    if (queryString)
        PhDereferenceObject(queryString);
    if (clsidString)
        PhDereferenceObject(clsidString);

    MI_Operation_Close(&operation);

    if (session.ft)
        MI_Session_Close(&session, NULL, NULL);
    if (application.ft)
        MI_Application_Close(&application);

    if (HR_SUCCESS(status))
    {
        *FileName = fileName;
    }

    return status;
}
#endif

#if defined(PHLIB_WBEM_DEPRECATED)
HRESULT PhpQueryWmiProviderHostProcess(
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ LONG Timeout,
    _Out_ PPH_LIST* ProviderList
    )
{
    static CONST PH_STRINGREF wbemResource = PH_STRINGREF_INIT(L"Root\\CIMV2");
    static CONST PH_STRINGREF wbemLanguage = PH_STRINGREF_INIT(L"WQL");
    HRESULT status;
    PPH_LIST providerList = NULL;
    PPH_STRING querySelectString = NULL;
    BSTR wbemResourceString = NULL;
    BSTR wbemLanguageString = NULL;
    BSTR wbemQueryString = NULL;
    IWbemLocator* wbemLocator = NULL;
    IWbemServices* wbemServices = NULL;
    IEnumWbemClassObject* wbemEnumerator = NULL;
    IWbemClassObject *wbemClassObject;

    status = PhGetWbemLocatorClass(
        &wbemLocator
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    wbemResourceString = PhStringRefToBSTR(&wbemResource);
    status = IWbemLocator_ConnectServer(
        wbemLocator,
        wbemResourceString,
        NULL,
        NULL,
        NULL,
        WBEM_FLAG_CONNECT_USE_MAX_WAIT,
        NULL,
        NULL,
        &wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = PhCoSetProxyBlanket(
        (IUnknown*)wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    querySelectString = PhFormatString(
        L"%s %s %s %s %s %s = %s",
        L"SELECT",
        L"Namespace,Provider,User,__RELPATH",
        L"FROM",
        L"Msft_Providers",
        L"WHERE",
        L"HostProcessIdentifier",
        ProcessItem->ProcessIdString
        );

    wbemLanguageString = PhStringRefToBSTR(&wbemLanguage);
    wbemQueryString = PhStringRefToBSTR(&querySelectString->sr);

    if (HR_FAILED(status = IWbemServices_ExecQuery(
        wbemServices,
        wbemLanguageString,
        wbemQueryString,
        WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY,
        NULL,
        &wbemEnumerator
        )))
    {
        goto CleanupExit;
    }

    providerList = PhCreateList(1);

    while (TRUE)
    {
        ULONG count = 0;
        PPH_WMI_ENTRY entry;

        IEnumWbemClassObject_Next(wbemEnumerator, Timeout, 1, &wbemClassObject, &count);

        if (count == 0)
            break;

        entry = PhAllocateZero(sizeof(PH_WMI_ENTRY));
        entry->ProviderNamespace = PhGetWbemClassObjectString(wbemClassObject, L"Namespace");
        entry->ProviderName = PhGetWbemClassObjectString(wbemClassObject, L"Provider");
        entry->UserName = PhGetWbemClassObjectString(wbemClassObject, L"User");
        //entry->InstancePath = PhGetWbemClassObjectString(wbemClassObject, L"__PATH");
        entry->RelativePath = PhGetWbemClassObjectString(wbemClassObject, L"__RELPATH");
        IWbemClassObject_Release(wbemClassObject);

        if (entry->ProviderNamespace && entry->ProviderName)
        {
            PPH_STRING fileName = NULL;

            if (HR_SUCCESS(PhpQueryWmiProviderFileName(entry->ProviderNamespace, entry->ProviderName, &fileName)))
            {
                entry->FileName = fileName;
            }
        }

        PhAddItemList(providerList, entry);
    }

CleanupExit:
    if (wbemQueryString)
        SysFreeString(wbemQueryString);
    if (wbemLanguageString)
        SysFreeString(wbemLanguageString);
    if (wbemResourceString)
        SysFreeString(wbemResourceString);
    if (querySelectString)
        PhDereferenceObject(querySelectString);
    if (wbemEnumerator)
        IEnumWbemClassObject_Release(wbemEnumerator);
    if (wbemServices)
        IWbemServices_Release(wbemServices);
    if (wbemLocator)
        IWbemLocator_Release(wbemLocator);

    if (HR_SUCCESS(status))
    {
        *ProviderList = providerList;
    }

    return status;
}
#else
HRESULT PhpQueryWmiProviderHostProcess(
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ LONG Timeout,
    _Out_ PPH_LIST* ProviderList
    )
{
    HRESULT status = S_OK;
    PPH_LIST providerList = NULL;
    PPH_STRING queryString = NULL;
    MI_Application application = MI_APPLICATION_NULL;
    MI_Session session = MI_SESSION_NULL;
    MI_Operation operation = MI_OPERATION_NULL;
    MI_OperationOptions options = MI_OPERATIONOPTIONS_NULL;
    BOOLEAN optionsCreated = FALSE;
    const MI_Instance* instance = NULL;
    const MI_Instance* completionDetails = NULL;
    const MI_Char* errorMessage = NULL;
    MI_Boolean moreResults = FALSE;
    MI_Result miResult;
    MI_Result operationResult = MI_RESULT_OK;

    status = PhpCreateMiSession(
        &application,
        &session
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = PhpCreateMiOperationOptions(
        &application,
        Timeout,
        &options,
        &optionsCreated
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    queryString = PhFormatString(
        L"%s %s %s %s %s %s = %s",
        L"SELECT",
        L"Namespace,Provider,User",
        L"FROM",
        L"Msft_Providers",
        L"WHERE",
        L"HostProcessIdentifier",
        ProcessItem->ProcessIdString
        );

    MI_Session_QueryInstances(
        &session,
        0,
        optionsCreated ? &options : NULL,
        L"root\\CIMV2",
        L"WQL",
        PhGetString(queryString),
        NULL,
        &operation
        );

    providerList = PhCreateList(1);

    for (;;)
    {
        PPH_WMI_ENTRY entry;

        miResult = MI_Operation_GetInstance(
            &operation,
            &instance,
            &moreResults,
            &operationResult,
            &errorMessage,
            &completionDetails
            );

        if (miResult != MI_RESULT_OK)
        {
            status = PhpMiResultToHresult(miResult);
            break;
        }

        if (!instance)
            break;

        entry = PhAllocateZero(sizeof(PH_WMI_ENTRY));
        entry->ProviderNamespace = PhGetMiClassObjectString(instance, L"Namespace");
        entry->ProviderName = PhGetMiClassObjectString(instance, L"Provider");
        entry->UserName = PhGetMiClassObjectString(instance, L"User");

        if (entry->ProviderNamespace && entry->ProviderName)
        {
            PPH_STRING fileName = NULL;

            if (HR_SUCCESS(PhpQueryWmiProviderFileName(entry->ProviderNamespace, entry->ProviderName, &fileName)))
            {
                entry->FileName = fileName;
            }
        }

        PhAddItemList(providerList, entry);

        if (!moreResults)
            break;
    }

    if (HR_SUCCESS(status) && operationResult != MI_RESULT_OK)
        status = PhpMiResultToHresult(operationResult);

CleanupExit:
    if (queryString)
        PhDereferenceObject(queryString);

    MI_Operation_Close(&operation);

    if (optionsCreated)
        MI_OperationOptions_Delete(&options);
    if (session.ft)
        MI_Session_Close(&session, NULL, NULL);
    if (application.ft)
        MI_Application_Close(&application);

    if (HR_SUCCESS(status))
    {
        *ProviderList = providerList;
    }

    return status;
}
#endif

#if defined(PHLIB_WBEM_DEPRECATED)
PPH_STRING PhpQueryWmiProviderStatistics(
    _In_ PPH_WMI_ENTRY Entry,
    _In_ PWSTR ProcessIdString
    )
{
    static CONST PH_STRINGREF wbemResource = PH_STRINGREF_INIT(L"Root\\CIMV2");
    HRESULT status;
    PPH_STRING wbemProviderString = NULL;
    BSTR wbemResourceString = NULL;
    IWbemLocator* wbemLocator = NULL;
    IWbemServices* wbemServices = NULL;
    IEnumWbemClassObject* wbemEnumerator = NULL;
    IWbemClassObject *wbemClassObject;

    status = PhGetWbemLocatorClass(
        &wbemLocator
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    wbemResourceString = PhStringRefToBSTR(&wbemResource);
    status = IWbemLocator_ConnectServer(
        wbemLocator,
        wbemResourceString,
        NULL,
        NULL,
        NULL,
        WBEM_FLAG_CONNECT_USE_MAX_WAIT,
        NULL,
        NULL,
        &wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = PhCoSetProxyBlanket(
        (IUnknown*)wbemServices
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = IWbemServices_GetObject(
        wbemServices,
        PhGetString(Entry->RelativePath),
        WBEM_FLAG_RETURN_WBEM_COMPLETE,
        NULL,
        &wbemClassObject,
        NULL
        );

    if (HR_SUCCESS(status))
    {
        PPH_STRING string;
        PH_STRING_BUILDER stringBuilder;

        PhInitializeStringBuilder(&stringBuilder, 0x100);
        PhAppendFormatStringBuilder(&stringBuilder, L"Statistics for %s: \r\n\r\n", PhGetString(Entry->ProviderName));

        // Note: Strings optimized for string pooling (dmex)
        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_AccessCheck"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_AccessCheck", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CancelQuery"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CancelQuery", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CreateClassEnumAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CreateClassEnumAsync", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CreateInstanceEnumAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CreateInstanceEnumAsync", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CreateRefreshableEnum"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CreateRefreshableEnum", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CreateRefreshableObject"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CreateRefreshableObject", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_CreateRefresher"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_CreateRefresher", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_DeleteClassAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_DeleteClassAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_DeleteInstanceAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_DeleteInstanceAsync", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_ExecMethodAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_ExecMethodAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_ExecQueryAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_ExecQueryAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_FindConsumer"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_FindConsumer", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_GetObjectAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_GetObjectAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_GetObjects"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_GetObjects", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_GetProperty"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_GetProperty", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_NewQuery"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_NewQuery", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_ProvideEvents"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_ProvideEvents", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_PutClassAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_PutClassAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_PutInstanceAsync"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_PutInstanceAsync", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_PutProperty"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_PutProperty", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_QueryInstances"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_QueryInstances", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_SetRegistrationObject"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_SetRegistrationObject", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_StopRefreshing"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_StopRefreshing", L" \t\t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        if (string = PhGetWbemClassObjectString(wbemClassObject, L"ProviderOperation_ValidateSubscription"))
        {
            PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", L"ProviderOperation_ValidateSubscription", L" \t");
            PhAppendStringBuilder(&stringBuilder, &string->sr);
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
            PhDereferenceObject(string);
        }

        IWbemClassObject_Release(wbemClassObject);

        wbemProviderString = PhFinalStringBuilderString(&stringBuilder);
    }

CleanupExit:
    if (wbemResourceString)
        SysFreeString(wbemResourceString);
    if (wbemEnumerator)
        IEnumWbemClassObject_Release(wbemEnumerator);
    if (wbemServices)
        IWbemServices_Release(wbemServices);
    if (wbemLocator)
        IWbemLocator_Release(wbemLocator);

    return wbemProviderString;
}
#else
PPH_STRING PhpQueryWmiProviderStatistics(
    _In_ PPH_WMI_ENTRY Entry,
    _In_ PWSTR ProcessIdString
    )
{
    static const struct
    {
        PCWSTR Name;
        PCWSTR Padding;
    } providerStatisticNames[] =
    {
        { L"ProviderOperation_AccessCheck", L" \t\t" },
        { L"ProviderOperation_CancelQuery", L" \t\t" },
        { L"ProviderOperation_CreateClassEnumAsync", L" \t" },
        { L"ProviderOperation_CreateInstanceEnumAsync", L" \t" },
        { L"ProviderOperation_CreateRefreshableEnum", L" \t" },
        { L"ProviderOperation_CreateRefreshableObject", L" \t" },
        { L"ProviderOperation_CreateRefresher", L" \t\t" },
        { L"ProviderOperation_DeleteClassAsync", L" \t\t" },
        { L"ProviderOperation_DeleteInstanceAsync", L" \t" },
        { L"ProviderOperation_ExecMethodAsync", L" \t\t" },
        { L"ProviderOperation_ExecQueryAsync", L" \t\t" },
        { L"ProviderOperation_FindConsumer", L" \t\t" },
        { L"ProviderOperation_GetObjectAsync", L" \t\t" },
        { L"ProviderOperation_GetObjects", L" \t\t" },
        { L"ProviderOperation_GetProperty", L" \t\t" },
        { L"ProviderOperation_NewQuery", L" \t\t" },
        { L"ProviderOperation_ProvideEvents", L" \t\t" },
        { L"ProviderOperation_PutClassAsync", L" \t\t" },
        { L"ProviderOperation_PutInstanceAsync", L" \t\t" },
        { L"ProviderOperation_PutProperty", L" \t\t" },
        { L"ProviderOperation_QueryInstances", L" \t\t" },
        { L"ProviderOperation_SetRegistrationObject", L" \t" },
        { L"ProviderOperation_StopRefreshing", L" \t\t" },
        { L"ProviderOperation_ValidateSubscription", L" \t" }
    };

    PPH_STRING providerString = NULL;
    PPH_STRING queryString = NULL;
    MI_Application application = MI_APPLICATION_NULL;
    MI_Session session = MI_SESSION_NULL;
    MI_Operation operation = MI_OPERATION_NULL;
    const MI_Instance* instance = NULL;
    const MI_Instance* completionDetails = NULL;
    const MI_Char* errorMessage = NULL;
    MI_Boolean moreResults = FALSE;
    MI_Result miResult;
    MI_Result operationResult = MI_RESULT_OK;
    ULONG matchCount = 0;

    if (HR_FAILED(PhpCreateMiSession(&application, &session)))
        goto CleanupExit;

    {
        PPH_STRING namespaceString = PhpEscapeWqlString(Entry->ProviderNamespace);
        PPH_STRING providerNameString = PhpEscapeWqlString(Entry->ProviderName);
        PPH_STRING userString = PhpEscapeWqlString(Entry->UserName);

        queryString = PhFormatString(
            L"SELECT %s FROM Msft_Providers WHERE HostProcessIdentifier = %s AND Namespace = '%s' AND Provider = '%s' AND User = '%s'",
            L"*",
            ProcessIdString,
            PhGetString(namespaceString),
            PhGetString(providerNameString),
            PhGetString(userString)
            );

        PhDereferenceObject(userString);
        PhDereferenceObject(providerNameString);
        PhDereferenceObject(namespaceString);
    }

    MI_Session_QueryInstances(
        &session,
        0,
        NULL,
        L"root\\CIMV2",
        L"WQL",
        PhGetString(queryString),
        NULL,
        &operation
        );

    for (;;)
    {
        miResult = MI_Operation_GetInstance(
            &operation,
            &instance,
            &moreResults,
            &operationResult,
            &errorMessage,
            &completionDetails
            );

        if (miResult != MI_RESULT_OK)
            break;

        if (!instance)
            break;

        matchCount++;

        if (matchCount > 1)
        {
            if (providerString)
            {
                PhDereferenceObject(providerString);
                providerString = NULL;
            }

            break;
        }

        {
            PH_STRING_BUILDER stringBuilder;

            PhInitializeStringBuilder(&stringBuilder, 0x100);
            PhAppendFormatStringBuilder(&stringBuilder, L"Statistics for %s: \r\n\r\n", PhGetString(Entry->ProviderName));

            for (ULONG i = 0; i < RTL_NUMBER_OF(providerStatisticNames); i++)
            {
                PPH_STRING string;

                if (string = PhGetMiClassObjectString(instance, providerStatisticNames[i].Name))
                {
                    PhAppendFormatStringBuilder(&stringBuilder, L"%s:%s", providerStatisticNames[i].Name, providerStatisticNames[i].Padding);
                    PhAppendStringBuilder(&stringBuilder, &string->sr);
                    PhAppendStringBuilder2(&stringBuilder, L"\r\n");
                    PhDereferenceObject(string);
                }
            }

            providerString = PhFinalStringBuilderString(&stringBuilder);
        }

        if (!moreResults)
            break;
    }

    if (matchCount != 1 || miResult != MI_RESULT_OK || operationResult != MI_RESULT_OK)
    {
        PhClearReference(&providerString);
    }

    if (miResult == MI_RESULT_OK)
        PhpCancelMiOperation(&operation, moreResults);

CleanupExit:
    //if (instance)
    //    MI_Instance_Delete((MI_Instance*)instance);
    if (queryString)
        PhDereferenceObject(queryString);

    MI_Operation_Close(&operation);

    if (session.ft)
        MI_Session_Close(&session, NULL, NULL);
    if (application.ft)
        MI_Application_Close(&application);

    return providerString;
}
#endif

PPH_STRING PhpQueryWmiDefaultNamespace(
    VOID
    )
{
    static CONST PH_STRINGREF wbemKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Wbem\\Scripting");
    PPH_STRING defaultNameSpace = NULL;
    HANDLE keyHandle;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_QUERY_VALUE,
        PH_KEY_LOCAL_MACHINE,
        &wbemKeyName,
        0
        )))
    {
        defaultNameSpace = PhQueryRegistryStringZ(keyHandle, L"Default Namespace");
        NtClose(keyHandle);
    }

    return defaultNameSpace;
}

VOID PhQueryWmiHostProcessString(
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _Inout_ PPH_STRING_BUILDER Providers
    )
{
    PPH_LIST providerList;

    // Note: We use a timeout value of 1 to avoid deadlocks when
    // the wmiprvse.exe process is suspended. Fixes GH#713 (dmex)

    if (HR_SUCCESS(PhpQueryWmiProviderHostProcess(ProcessItem, 1, &providerList)))
    {
        for (ULONG i = 0; i < providerList->Count; i++)
        {
            PPH_WMI_ENTRY entry = providerList->Items[i];

            PhAppendFormatStringBuilder(
                Providers,
                L"    %s (%s)\n",
                PhGetStringOrEmpty(entry->ProviderName),
                PhGetStringOrEmpty(entry->FileName)
                );

            //if (entry->InstancePath)
            //    PhDereferenceObject(entry->InstancePath);
            if (entry->RelativePath)
                PhDereferenceObject(entry->RelativePath);
            if (entry->ProviderName)
                PhDereferenceObject(entry->ProviderName);
            if (entry->ProviderNamespace)
                PhDereferenceObject(entry->ProviderNamespace);
            if (entry->FileName)
                PhDereferenceObject(entry->FileName);
            if (entry->UserName)
                PhDereferenceObject(entry->UserName);

            PhFree(entry);
        }

        PhDereferenceObject(providerList);
    }
}

VOID PhpSetWmiProviderListStatusMessage(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ HRESULT Status
    )
{
    PPH_STRING statusMessage;

    statusMessage = PhGetStatusMessage(0, HRESULT_CODE(Status));
    PhMoveReference(&Context->StatusMessage, PhConcatStrings2(
        L"Unable to query provider information:\n",
        PhGetStringOrDefault(statusMessage, L"Unknown error.")
        ));
    TreeNew_SetEmptyText(Context->TreeNewHandle, &Context->StatusMessage->sr, 0);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
    PhClearReference(&statusMessage);
}

VOID PhpRefreshWmiProvidersList(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    HRESULT status;
    PPH_LIST providerList;

    PhpClearWmiProviderTree(Context);

    // Note: We should use a timeout value of 1 to avoid deadlocks when the
    // wmiprvse.exe process is suspended but infinite guarantees a result. (dmex)

    status = PhpQueryWmiProviderHostProcess(
        ProcessItem,
        WBEM_INFINITE,
        &providerList
        );

    if (HR_SUCCESS(status))
    {
        for (ULONG i = 0; i < providerList->Count; i++)
        {
            PhpAddWmiProviderNode(Context, providerList->Items[i]);
        }

        PhDereferenceObject(providerList);
    }
    else
    {
        PhpSetWmiProviderListStatusMessage(Context, status);
    }

    PhApplyTreeNewFilters(&Context->TreeFilterSupport);
}

VOID PhpShowWmiProviderStatus(
    _In_opt_ HWND hWnd,
    _In_opt_ PWSTR Message,
    _In_ HRESULT Win32Result
    )
{
    PPH_STRING statusMessage;

    statusMessage = PhGetMessage(
        PhGetWmiUtilsDllBase(),
        0xb,
        PhGetUserDefaultLangID(),
        Win32Result
        );

    if (PhIsNullOrEmptyString(statusMessage))
    {
        PhMoveReference(&statusMessage, PhGetStatusMessage(0, HRESULT_CODE(Win32Result)));
    }

    if (statusMessage)
    {
        if (Message)
        {
            PhShowError2(hWnd, Message, L"%s", PhGetString(statusMessage));
        }
        else
        {
            PhShowError2(hWnd, L"Unable to perform the operation.", L"%s", PhGetString(statusMessage));
        }

        PhDereferenceObject(statusMessage);
    }
    else
    {
        if (Message)
        {
            PhShowError2(hWnd, Message, L"%s", L"Unknown error.");
        }
        else
        {
            PhShowStatus(hWnd, L"Unable to perform the operation.", STATUS_UNSUCCESSFUL, 0);
        }
    }
}

VOID PhpShowWmiProviderNodeContextMenu(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPH_TREENEW_CONTEXT_MENU ContextMenuEvent
    )
{
    PPHP_PROCESS_WMI_TREENODE* nodes;
    ULONG numberOfNodes;
    PPH_EMENU menu;
    PPH_EMENU_ITEM selectedItem;

    if (!PhpGetSelectedWmiProviderNodes(Context, &nodes, &numberOfNodes))
        return;
    if (numberOfNodes == 0)
    {
        PhFree(nodes);
        return;
    }

    menu = PhCreateEMenu();

    if (PhGetIntegerSetting(SETTING_WMI_PROVIDER_ENABLE_HIDDEN_MENU))
    {
        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 1, L"&Suspend", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 2, L"Res&ume", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 3, L"Un&load", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    }

    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 4, L"&Inspect", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 5, L"S&tatistics", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 6, L"Open &file location", NULL, NULL), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, IDC_COPY, L"&Copy", NULL, NULL), ULONG_MAX);
    PhInsertCopyCellEMenuItem(menu, IDC_COPY, Context->TreeNewHandle, ContextMenuEvent->Column);

    selectedItem = PhShowEMenu(
        menu,
        Context->WindowHandle,
        PH_EMENU_SHOW_LEFTRIGHT,
        PH_ALIGN_LEFT | PH_ALIGN_TOP,
        ContextMenuEvent->Location.x,
        ContextMenuEvent->Location.y
        );

    if (selectedItem && selectedItem->Id != ULONG_MAX)
    {
        if (!PhHandleCopyCellEMenuItem(selectedItem))
        {
            switch (selectedItem->Id)
            {
            case 1:
                {
                    HRESULT status;

                    status = PhpWmiProviderExecMethod(&(PH_STRINGREF)PH_STRINGREF_INIT(L"Suspend"), Context->ProcessItem->ProcessIdString, nodes[0]->Provider);

                    if (HR_FAILED(status))
                    {
                        PhpShowWmiProviderStatus(Context->WindowHandle, L"Unable to perform the operation.", status);
                    }
                }
                break;
            case 2:
                {
                    HRESULT status;

                    status = PhpWmiProviderExecMethod(&(PH_STRINGREF)PH_STRINGREF_INIT(L"Resume"), Context->ProcessItem->ProcessIdString, nodes[0]->Provider);

                    if (HR_FAILED(status))
                    {
                        PhpShowWmiProviderStatus(Context->WindowHandle, L"Unable to perform the operation.", status);
                    }
                }
                break;
            case 3:
                {
                    HRESULT status;

                    status = PhpWmiProviderExecMethod(&(PH_STRINGREF)PH_STRINGREF_INIT(L"Unload"), Context->ProcessItem->ProcessIdString, nodes[0]->Provider);

                    if (HR_FAILED(status))
                    {
                        PhpShowWmiProviderStatus(Context->WindowHandle, L"Unable to perform the operation.", status);
                    }
                }
                break;
            case 4:
                {
                    if (!PhIsNullOrEmptyString(nodes[0]->Provider->FileName) && PhDoesFileExistWin32(PhGetString(nodes[0]->Provider->FileName)))
                    {
                        PhShellExecuteUserString(
                            Context->WindowHandle,
                            SETTING_PROGRAM_INSPECT_EXECUTABLES,
                            PhGetString(nodes[0]->Provider->FileName),
                            FALSE,
                            L"Make sure the PE Viewer executable file is present."
                            );
                    }
                }
                break;
            case 5:
                {
                    PPH_STRING string;

                    if (string = PhpQueryWmiProviderStatistics(nodes[0]->Provider, Context->ProcessItem->ProcessIdString))
                    {
                        PhShowInformationDialog(Context->WindowHandle, PhGetString(string), 0);
                        PhDereferenceObject(string);
                    }
                }
                break;
            case 6:
                {
                    if (!PhIsNullOrEmptyString(nodes[0]->Provider->FileName) && PhDoesFileExistWin32(PhGetString(nodes[0]->Provider->FileName)))
                    {
                        PhShellExecuteUserString(
                            Context->WindowHandle,
                            SETTING_FILE_BROWSE_EXECUTABLE,
                            PhGetString(nodes[0]->Provider->FileName),
                            FALSE,
                            L"Make sure the Explorer executable file is present."
                            );
                    }
                }
                break;
            case IDC_COPY:
                {
                    PPH_STRING text;

                    text = PhGetTreeNewText(Context->TreeNewHandle, 0);
                    PhSetClipboardString(Context->TreeNewHandle, &text->sr);
                    PhDereferenceObject(text);
                }
                break;
            }
        }
    }

    PhDestroyEMenu(menu);
    PhFree(nodes);
}

VOID PhLoadSettingsWmiProviderList(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;
    ULONG flags;

    settings = PhGetStringSetting(SETTING_WMI_PROVIDER_TREE_LIST_COLUMNS);
    sortSettings = PhGetStringSetting(SETTING_WMI_PROVIDER_TREE_LIST_SORT);
    flags = PhGetIntegerSetting(SETTING_WMI_PROVIDER_TREE_LIST_FLAGS);
    Context->Flags = flags;

    PhCmLoadSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &settings->sr, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSaveSettingsWmiProviderList(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhCmSaveSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &sortSettings);

    PhSetIntegerSetting(SETTING_WMI_PROVIDER_TREE_LIST_FLAGS, Context->Flags);
    PhSetStringSetting2(SETTING_WMI_PROVIDER_TREE_LIST_COLUMNS, &settings->sr);
    PhSetStringSetting2(SETTING_WMI_PROVIDER_TREE_LIST_SORT, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSetOptionsWmiProviderList(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ ULONG Options
    )
{
    switch (Options)
    {
    case PROCESS_WMI_TREE_MENU_ITEM_HIDE_DEFAULT_NAMESPACE:
        Context->HideDefaultNamespace = !Context->HideDefaultNamespace;
        break;
    case PROCESS_WMI_TREE_MENU_ITEM_HIGHLIGHT_DEFAULT_NAMESPACE:
        Context->HighlightDefaultNamespace = !Context->HighlightDefaultNamespace;
        break;
    }
}

_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN PhpWmiProviderNodeHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPHP_PROCESS_WMI_TREENODE node1 = *(PPHP_PROCESS_WMI_TREENODE*)Entry1;
    PPHP_PROCESS_WMI_TREENODE node2 = *(PPHP_PROCESS_WMI_TREENODE*)Entry2;

    if (!node1 || !node2)
        return FALSE;

    if (node1->Provider && node2->Provider)
    {
        if (node1->Provider->RelativePath && node2->Provider->RelativePath)
            return PhEqualStringRef(&node1->Provider->RelativePath->sr, &node2->Provider->RelativePath->sr, TRUE);

        return
            PhCompareStringWithNull(node1->Provider->ProviderNamespace, node2->Provider->ProviderNamespace, TRUE) == 0 &&
            PhCompareStringWithNull(node1->Provider->ProviderName, node2->Provider->ProviderName, TRUE) == 0 &&
            PhCompareStringWithNull(node1->Provider->UserName, node2->Provider->UserName, TRUE) == 0 &&
            PhCompareStringWithNull(node1->Provider->FileName, node2->Provider->FileName, TRUE) == 0;
    }

    return FALSE;
}

_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG PhpWmiProviderNodeHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    ULONG hash = 0;
    PPHP_PROCESS_WMI_TREENODE node = *(PPHP_PROCESS_WMI_TREENODE*)Entry;

    if (!node || !node->Provider)
        return 0;

    if (node->Provider->RelativePath)
        return PhHashStringRefEx(&node->Provider->RelativePath->sr, TRUE, PH_STRING_HASH_X65599);

    if (node->Provider->ProviderNamespace)
        hash = PhHashStringRefEx(&node->Provider->ProviderNamespace->sr, TRUE, PH_STRING_HASH_X65599);

    hash = (hash * 16777619UL) ^ (node->Provider->ProviderName ?
        PhHashStringRefEx(&node->Provider->ProviderName->sr, TRUE, PH_STRING_HASH_X65599) : 0);

    hash = (hash * 16777619UL) ^ (node->Provider->UserName ?
        PhHashStringRefEx(&node->Provider->UserName->sr, TRUE, PH_STRING_HASH_X65599) : 0);

    hash = (hash * 16777619UL) ^ (node->Provider->FileName ?
        PhHashStringRefEx(&node->Provider->FileName->sr, TRUE, PH_STRING_HASH_X65599) : 0);

    return hash;
}

VOID PhpDestroyWmiProviderNode(
    _In_ PPHP_PROCESS_WMI_TREENODE Node
    )
{
    if (Node->Provider)
    {
        if (Node->Provider->RelativePath)
            PhDereferenceObject(Node->Provider->RelativePath);
        if (Node->Provider->ProviderName)
            PhDereferenceObject(Node->Provider->ProviderName);
        if (Node->Provider->ProviderNamespace)
            PhDereferenceObject(Node->Provider->ProviderNamespace);
        if (Node->Provider->FileName)
            PhDereferenceObject(Node->Provider->FileName);
        if (Node->Provider->UserName)
            PhDereferenceObject(Node->Provider->UserName);

        PhFree(Node->Provider);
    }

    PhFree(Node);
}

PPHP_PROCESS_WMI_TREENODE PhpAddWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPH_WMI_ENTRY Entry
    )
{
    PPHP_PROCESS_WMI_TREENODE node;

    node = PhAllocateZero(sizeof(PHP_PROCESS_WMI_TREENODE));
    PhInitializeTreeNewNode(&node->Node);

    memset(node->TextCache, 0, sizeof(PH_STRINGREF) * PROCESS_WMI_COLUMN_ITEM_MAXIMUM);
    node->Node.TextCache = node->TextCache;
    node->Node.TextCacheSize = PROCESS_WMI_COLUMN_ITEM_MAXIMUM;
    node->Provider = Entry;

    PhAddEntryHashtable(Context->NodeHashtable, &node);
    PhAddItemList(Context->NodeList, node);

    if (Context->TreeFilterSupport.FilterList)
        node->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->TreeFilterSupport, &node->Node);

    return node;
}

VOID PhpRemoveWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPHP_PROCESS_WMI_TREENODE Node
    )
{
    ULONG index = 0;

    PhRemoveEntryHashtable(Context->NodeHashtable, &Node);

    if ((index = PhFindItemList(Context->NodeList, Node)) != ULONG_MAX)
    {
        PhRemoveItemList(Context->NodeList, index);
    }

    PhpDestroyWmiProviderNode(Node);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhpUpdateWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ PPHP_PROCESS_WMI_TREENODE Node
    )
{
    memset(Node->TextCache, 0, sizeof(PH_STRINGREF) * PROCESS_WMI_COLUMN_ITEM_MAXIMUM);

    PhInvalidateTreeNewNode(&Node->Node, TN_CACHE_COLOR);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhpExpandAllWmiProviderNodes(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _In_ BOOLEAN Expand
    )
{
    ULONG i;
    BOOLEAN needsRestructure = FALSE;

    for (i = 0; i < Context->NodeList->Count; i++)
    {
        PPHP_PROCESS_WMI_TREENODE node = Context->NodeList->Items[i];

        if (node->Node.Expanded != Expand)
        {
            node->Node.Expanded = Expand;
            needsRestructure = TRUE;
        }
    }

    if (needsRestructure)
        TreeNew_NodesStructured(Context->TreeNewHandle);
}

#define SORT_FUNCTION(Column) PhpWmiProviderTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PhpWmiProviderTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPHP_PROCESS_WMI_TREENODE node1 = *(PPHP_PROCESS_WMI_TREENODE*)_elem1; \
    PPHP_PROCESS_WMI_TREENODE node2 = *(PPHP_PROCESS_WMI_TREENODE*)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
         sortResult = uintptrcmp((ULONG_PTR)node1->Node.Index, (ULONG_PTR)node2->Node.Index); \
    \
    return PhModifySort(sortResult, ((PPH_PROCESS_WMI_CONTEXT)_context)->TreeNewSortOrder); \
}

_Function_class_(PH_CM_POST_SORT_FUNCTION)
LONG PhpWmiProviderTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    )
{
    if (Result == 0)
        Result = uintptrcmp((ULONG_PTR)((PPHP_PROCESS_WMI_TREENODE)Node1)->Node.Index, (ULONG_PTR)((PPHP_PROCESS_WMI_TREENODE)Node2)->Node.Index);

    return PhModifySort(Result, SortOrder);
}

BEGIN_SORT_FUNCTION(ProviderName)
{
    sortResult = PhCompareStringWithNull(node1->Provider->ProviderName, node2->Provider->ProviderName, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(ProviderNamespace)
{
    sortResult = PhCompareStringWithNull(node1->Provider->ProviderNamespace, node2->Provider->ProviderNamespace, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(FileName)
{
    sortResult = PhCompareStringWithNull(node1->Provider->FileName, node2->Provider->FileName, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(UserName)
{
    sortResult = PhCompareStringWithNull(node1->Provider->UserName, node2->Provider->UserName, FALSE);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PhpWmiProviderTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPH_PROCESS_WMI_CONTEXT context = Context;
    PPHP_PROCESS_WMI_TREENODE node;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            node = (PPHP_PROCESS_WMI_TREENODE)getChildren->Node;

            if (!getChildren->Node)
            {
                static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
                {
                    SORT_FUNCTION(ProviderName),
                    SORT_FUNCTION(ProviderNamespace),
                    SORT_FUNCTION(FileName),
                    SORT_FUNCTION(UserName),
                };
                _CoreCrtSecureSearchSortCompareFunction sortFunction;

                static_assert(RTL_NUMBER_OF(sortFunctions) == PROCESS_WMI_COLUMN_ITEM_MAXIMUM, "SortFunctions must equal maximum.");

                if (context->TreeNewSortColumn < PROCESS_WMI_COLUMN_ITEM_MAXIMUM)
                    sortFunction = sortFunctions[context->TreeNewSortColumn];
                else
                    sortFunction = NULL;

                if (sortFunction)
                {
                    qsort_s(context->NodeList->Items, context->NodeList->Count, sizeof(PVOID), sortFunction, context);
                }

                getChildren->Children = (PPH_TREENEW_NODE*)context->NodeList->Items;
                getChildren->NumberOfChildren = context->NodeList->Count;
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;
            node = (PPHP_PROCESS_WMI_TREENODE)isLeaf->Node;

            isLeaf->IsLeaf = TRUE;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = (PPH_TREENEW_GET_CELL_TEXT)Parameter1;
            node = (PPHP_PROCESS_WMI_TREENODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case PROCESS_WMI_COLUMN_ITEM_PROVIDER:
                getCellText->Text = PhGetStringRef(node->Provider->ProviderName);
                break;
            case PROCESS_WMI_COLUMN_ITEM_NAMESPACE:
                getCellText->Text = PhGetStringRef(node->Provider->ProviderNamespace);
                break;
            case PROCESS_WMI_COLUMN_ITEM_FILENAME:
                getCellText->Text = PhGetStringRef(node->Provider->FileName);
                break;
            case PROCESS_WMI_COLUMN_ITEM_USER:
                getCellText->Text = PhGetStringRef(node->Provider->UserName);
                break;
            default:
                return FALSE;
            }

            getCellText->Flags = TN_CACHE;
        }
        return TRUE;
    case TreeNewGetNodeColor:
        {
            PPH_TREENEW_GET_NODE_COLOR getNodeColor = (PPH_TREENEW_GET_NODE_COLOR)Parameter1;
            node = (PPHP_PROCESS_WMI_TREENODE)getNodeColor->Node;

            if (
                context->HighlightDefaultNamespace &&
                context->DefaultNamespace &&
                node->Provider->ProviderNamespace &&
                PhEqualString(context->DefaultNamespace, node->Provider->ProviderNamespace, TRUE)
                )
            {
                getNodeColor->BackColor = PhCsColorWmiDefaultNamespace;
            }

            getNodeColor->Flags = TN_AUTO_FORECOLOR;
        }
        return TRUE;
    case TreeNewSortChanged:
        {
            PPH_TREENEW_SORT_CHANGED_EVENT sorting = Parameter1;

            context->TreeNewSortColumn = sorting->SortColumn;
            context->TreeNewSortOrder = sorting->SortOrder;

            // HACK
            if (context->TreeFilterSupport.FilterList)
                PhApplyTreeNewFilters(&context->TreeFilterSupport);
            else
                TreeNew_NodesStructured(WindowHandle);
        }
        return TRUE;
    case TreeNewContextMenu:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenuEvent = Parameter1;

            SendMessage(context->WindowHandle, WM_COMMAND, ID_SHOWCONTEXTMENU, (LPARAM)contextMenuEvent);
        }
        return TRUE;
    case TreeNewKeyDown:
        {
            PPH_TREENEW_KEY_EVENT keyEvent = Parameter1;

            switch (keyEvent->VirtualKey)
            {
            case 'C':
                if (PhGetKeyState(VK_CONTROL))
                    SendMessage(context->WindowHandle, WM_COMMAND, IDC_COPY, 0);
                break;
            }
        }
        return TRUE;
    case TreeNewHeaderRightClick:
        {
            PH_TN_COLUMN_MENU_DATA data;

            data.TreeNewHandle = WindowHandle;
            data.MouseEvent = Parameter1;
            data.DefaultSortColumn = PROCESS_WMI_COLUMN_ITEM_PROVIDER;
            data.DefaultSortOrder = NoSortOrder;
            PhInitializeTreeNewColumnMenuEx(&data, PH_TN_COLUMN_MENU_SHOW_RESET_SORT);

            data.Selection = PhShowEMenu(
                data.Menu,
                WindowHandle,
                PH_EMENU_SHOW_LEFTRIGHT,
                PH_ALIGN_LEFT | PH_ALIGN_TOP,
                data.MouseEvent->ScreenLocation.x,
                data.MouseEvent->ScreenLocation.y
                );

            PhHandleTreeNewColumnMenu(&data);
            PhDeleteTreeNewColumnMenu(&data);
        }
        return TRUE;
    case TreeNewGetDialogCode:
        {
            PULONG code = Parameter2;

            if (PtrToUlong(Parameter1) == VK_RETURN)
            {
                *code = DLGC_WANTMESSAGE;
                return TRUE;
            }
        }
        return FALSE;
    }

    return FALSE;
}

VOID PhpClearWmiProviderTree(
    _In_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
        PhpDestroyWmiProviderNode(Context->NodeList->Items[i]);

    PhClearHashtable(Context->NodeHashtable);
    PhClearList(Context->NodeList);

    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

PPHP_PROCESS_WMI_TREENODE PhpGetSelectedWmiProviderNode(
    _In_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    PPHP_PROCESS_WMI_TREENODE node = NULL;

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        node = Context->NodeList->Items[i];

        if (node->Node.Selected)
            return node;
    }

    return NULL;
}

_Success_(return)
BOOLEAN PhpGetSelectedWmiProviderNodes(
    _In_ PPH_PROCESS_WMI_CONTEXT Context,
    _Out_ PPHP_PROCESS_WMI_TREENODE **Nodes,
    _Out_ PULONG NumberOfNodes
    )
{
    PPH_LIST list = PhCreateList(2);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPHP_PROCESS_WMI_TREENODE node = (PPHP_PROCESS_WMI_TREENODE)Context->NodeList->Items[i];

        if (node->Node.Selected)
        {
            PhAddItemList(list, node);
        }
    }

    if (list->Count)
    {
        *Nodes = PhAllocateCopy(list->Items, sizeof(PVOID) * list->Count);
        *NumberOfNodes = list->Count;

        PhDereferenceObject(list);
        return TRUE;
    }

    PhDereferenceObject(list);
    return FALSE;
}

VOID PhpInitializeWmiProviderTree(
    _Inout_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    LONG dpiValue;

    dpiValue = PhGetWindowDpi(Context->WindowHandle);

    Context->NodeList = PhCreateList(10);
    Context->NodeHashtable = PhCreateHashtable(
        sizeof(PPHP_PROCESS_WMI_TREENODE),
        PhpWmiProviderNodeHashtableEqualFunction,
        PhpWmiProviderNodeHashtableHashFunction,
        10
        );

    PhSetControlTheme(Context->TreeNewHandle, L"explorer");
    TreeNew_SetCallback(Context->TreeNewHandle, PhpWmiProviderTreeNewCallback, Context);
    TreeNew_SetRedraw(Context->TreeNewHandle, FALSE);

    // Default columns
    PhAddTreeNewColumn(Context->TreeNewHandle, PROCESS_WMI_COLUMN_ITEM_PROVIDER, TRUE, L"Provider", 140, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PROCESS_WMI_COLUMN_ITEM_NAMESPACE, TRUE, L"Namespace", 180, PH_ALIGN_LEFT, 1, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PROCESS_WMI_COLUMN_ITEM_FILENAME, TRUE, L"File name", 260, PH_ALIGN_LEFT, 2, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PROCESS_WMI_COLUMN_ITEM_USER, TRUE, L"User", 80, PH_ALIGN_LEFT, 3, 0);

    PhCmInitializeManager(&Context->Cm, Context->TreeNewHandle, PHMOTLC_MAXIMUM, PhpWmiProviderTreeNewPostSortFunction);
    PhInitializeTreeNewFilterSupport(&Context->TreeFilterSupport, Context->TreeNewHandle, Context->NodeList);

    TreeNew_SetTriState(Context->TreeNewHandle, TRUE);
    TreeNew_SetSort(Context->TreeNewHandle, PROCESS_WMI_COLUMN_ITEM_PROVIDER, NoSortOrder);
    {
        ULONG treelistCustomRowSize = PhGetIntegerSetting(SETTING_TREE_LIST_CUSTOM_ROW_SIZE);

        if (treelistCustomRowSize && treelistCustomRowSize < 15)
            treelistCustomRowSize = 15;

        TreeNew_SetRowHeight(Context->TreeNewHandle, treelistCustomRowSize);
    }
    TreeNew_SetRedraw(Context->TreeNewHandle, TRUE);
}

VOID PhpDeleteWmiProviderTree(
    _In_ PPH_PROCESS_WMI_CONTEXT Context
    )
{
    PhDeleteTreeNewFilterSupport(&Context->TreeFilterSupport);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PhpDestroyWmiProviderNode(Context->NodeList->Items[i]);
    }

    PhDereferenceObject(Context->NodeHashtable);
    PhDereferenceObject(Context->NodeList);
}

static BOOLEAN PhpProcessWmiProviderTreeSearchMatch(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPH_PROCESS_WMI_CONTEXT context = Context;
    PPHP_PROCESS_WMI_TREENODE node = (PPHP_PROCESS_WMI_TREENODE)Node;

    if (!PhIsNullOrEmptyString(node->Provider->ProviderName))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &node->Provider->ProviderName->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->Provider->ProviderNamespace))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &node->Provider->ProviderNamespace->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->Provider->FileName))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &node->Provider->FileName->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->Provider->UserName))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &node->Provider->UserName->sr))
            return TRUE;
    }

    return FALSE;
}

_Function_class_(PH_TN_FILTER_FUNCTION)
BOOLEAN PhpProcessWmiProviderTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    )
{
    PPH_PROCESS_WMI_CONTEXT context = Context;
    PPHP_PROCESS_WMI_TREENODE node = (PPHP_PROCESS_WMI_TREENODE)Node;

    if (!context)
        return FALSE;

    if (
        context->HideDefaultNamespace &&
        context->DefaultNamespace &&
        node->Provider->ProviderNamespace &&
        PhEqualString(context->DefaultNamespace, node->Provider->ProviderNamespace, TRUE)
        )
    {
        return FALSE;
    }

    if (!context->SearchMatchHandle)
        return TRUE;

    return PhSearchControlMatchResult(context->SearchMatchHandle, PhpProcessWmiProviderTreeSearchMatch(Node, Context));
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
VOID NTAPI PhpProcessWmiProvidersSearchControlCallback(
    _In_ ULONG_PTR MatcHandle,
    _In_opt_ PVOID Context
    )
{
    PPH_PROCESS_WMI_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatcHandle;

    // Expand any hidden nodes to make search results visible.
    PhpExpandAllWmiProviderNodes(context, TRUE);

    PhApplyTreeNewFilters(&context->TreeFilterSupport);
}

INT_PTR CALLBACK PhpProcessWmiProvidersDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PPH_PROCESS_WMI_CONTEXT context;

    if (PhPropPageDlgProcHeader(hwndDlg, uMsg, lParam, NULL, &propPageContext, &processItem))
    {
        context = propPageContext->Context;
    }
    else
    {
        return FALSE;
    }

    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            context = propPageContext->Context = PhAllocateZero(sizeof(PH_PROCESS_WMI_CONTEXT));
            context->WindowHandle = hwndDlg;
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_LIST);
            context->SearchWindowHandle = GetDlgItem(hwndDlg, IDC_SEARCH);
            context->ProcessItem = processItem;
            context->DefaultNamespace = PhpQueryWmiDefaultNamespace();

            PhCreateSearchControl2(
                hwndDlg,
                context->SearchWindowHandle,
                L"Search WMI Providers (Ctrl+K)",
                SETTING_SEARCH_WMI_PROVIDERS_REGEX,
                SETTING_SEARCH_WMI_PROVIDERS_CASE_SENSITIVE,
                PhpProcessWmiProvidersSearchControlCallback,
                context
                );
            Edit_SetSel(context->SearchWindowHandle, 0, -1);
            PhpInitializeWmiProviderTree(context);

            if (PhTreeWindowFont)
            {
                context->TreeNewFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg));
                SetWindowFont(context->TreeNewHandle, context->TreeNewFont, FALSE);
            }

            context->TreeFilterEntry = PhAddTreeNewFilter(&context->TreeFilterSupport, PhpProcessWmiProviderTreeFilterCallback, context);

            PhMoveReference(&context->StatusMessage, PhCreateString(L"There are no providers to display."));
            TreeNew_SetEmptyText(context->TreeNewHandle, &context->StatusMessage->sr, 0);
            PhLoadSettingsWmiProviderList(context);

            PhpRefreshWmiProvidersList(context, processItem);

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);

            PhSetDialogFocus(hwndDlg, context->TreeNewHandle);
        }
        break;
    case WM_DESTROY:
        {
            PhRemoveTreeNewFilter(&context->TreeFilterSupport, context->TreeFilterEntry);

            PhSaveSettingsWmiProviderList(context);
            PhpDeleteWmiProviderTree(context);

            if (context->StatusMessage)
                PhDereferenceObject(context->StatusMessage);
            if (context->DefaultNamespace)
                PhDereferenceObject(context->DefaultNamespace);

            if (context->TreeNewFont)
                DeleteFont(context->TreeNewFont);

            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            if (PhTreeWindowFont)
            {
                HFONT treeNewFont;

                if (treeNewFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg)))
                    PhSwapReferenceFont(&context->TreeNewFont, context->TreeNewHandle, treeNewFont, TRUE);
            }

            {
                ULONG treelistCustomRowSize = PhGetIntegerSetting(SETTING_TREE_LIST_CUSTOM_ROW_SIZE);

                if (treelistCustomRowSize && treelistCustomRowSize < 15)
                    treelistCustomRowSize = 15;

                TreeNew_SetRowHeight(context->TreeNewHandle, treelistCustomRowSize);
            }
        }
        break;
    case WM_SHOWWINDOW:
        {
            PPH_LAYOUT_ITEM dialogItem;

            if (dialogItem = PhBeginPropPageLayout(hwndDlg, propPageContext))
            {
                PhAddPropPageLayoutItem(hwndDlg, context->SearchWindowHandle, dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, context->TreeNewHandle, dialogItem, PH_ANCHOR_ALL);
                PhEndPropPageLayout(hwndDlg, propPageContext);
            }
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case ID_SHOWCONTEXTMENU:
                {
                    PhpShowWmiProviderNodeContextMenu(context, (PPH_TREENEW_CONTEXT_MENU)lParam);
                }
                break;
            case IDC_REFRESH:
                {
                    PhpRefreshWmiProvidersList(context, processItem);
                }
                break;
            case IDC_OPTIONS:
                {
                    RECT rect;
                    PPH_EMENU menu;
                    PPH_EMENU_ITEM namespaceMenuItem;
                    PPH_EMENU_ITEM highlightNamespaceMenuItem;
                    PPH_EMENU_ITEM selectedItem;

                    if (!PhGetWindowRect(GetDlgItem(hwndDlg, IDC_OPTIONS), &rect))
                        break;

                    namespaceMenuItem = PhCreateEMenuItem(0, PROCESS_WMI_TREE_MENU_ITEM_HIDE_DEFAULT_NAMESPACE, L"Hide default namespace", NULL, NULL);
                    highlightNamespaceMenuItem = PhCreateEMenuItem(0, PROCESS_WMI_TREE_MENU_ITEM_HIGHLIGHT_DEFAULT_NAMESPACE, L"Highlight default namespace", NULL, NULL);

                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, namespaceMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightNamespaceMenuItem, ULONG_MAX);

                    if (context->HideDefaultNamespace)
                        namespaceMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightDefaultNamespace)
                        highlightNamespaceMenuItem->Flags |= PH_EMENU_CHECKED;

                    selectedItem = PhShowEMenu(
                        menu,
                        hwndDlg,
                        PH_EMENU_SHOW_LEFTRIGHT,
                        PH_ALIGN_LEFT | PH_ALIGN_TOP,
                        rect.left,
                        rect.bottom
                        );

                    if (selectedItem && selectedItem->Id)
                    {
                        PhSetOptionsWmiProviderList(context, selectedItem->Id);
                        PhSaveSettingsWmiProviderList(context);
                        PhApplyTreeNewFilters(&context->TreeFilterSupport);
                    }

                    PhDestroyEMenu(menu);
                }
                break;
            }
        }
        break;
    case WM_KEYDOWN:
        {
            if (LOWORD(wParam) == 'K')
            {
                if (PhGetKeyState(VK_CONTROL))
                {
                    SetFocus(context->SearchWindowHandle);
                    return TRUE;
                }
            }
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(hwndDlg, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}
