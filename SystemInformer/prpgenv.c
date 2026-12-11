/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2009-2016
 *     dmex    2018-2026
 *
 */

#include <phapp.h>
#include <cpysave.h>
#include <emenu.h>
#include <settings.h>

#include <apiimport.h>
#include <phsettings.h>
#include <procprp.h>
#include <procprpp.h>
#include <procprv.h>
#include <wslsup.h>

typedef enum _ENVIRONMENT_TREE_MENU_ITEM
{
    ENVIRONMENT_TREE_MENU_ITEM_HIDE_PROCESS_TYPE = 1,
    ENVIRONMENT_TREE_MENU_ITEM_HIDE_USER_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIDE_SYSTEM_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIDE_CMD_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_PROCESS_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_USER_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_SYSTEM_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_CMD_TYPE,
    ENVIRONMENT_TREE_MENU_ITEM_NEW_ENVIRONMENT_VARIABLE,
    ENVIRONMENT_TREE_MENU_ITEM_MAXIMUM
} ENVIRONMENT_TREE_MENU_ITEM;

typedef enum _ENVIRONMENT_TREE_COLUMN_ITEM
{
    ENVIRONMENT_COLUMN_ITEM_NAME,
    ENVIRONMENT_COLUMN_ITEM_VALUE,
    ENVIRONMENT_COLUMN_ITEM_MAXIMUM
} ENVIRONMENT_TREE_COLUMN_ITEM;

typedef enum _PROCESS_ENVIRONMENT_TREENODE_TYPE
{
    PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP = 0x1,
    PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS = 0x2,
    PROCESS_ENVIRONMENT_TREENODE_TYPE_USER = 0x4,
    PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM = 0x8
} PROCESS_ENVIRONMENT_TREENODE_TYPE;

typedef struct _PHP_PROCESS_ENVIRONMENT_TREENODE
{
    PH_TREENEW_NODE Node;
    PH_STRINGREF TextCache[ENVIRONMENT_COLUMN_ITEM_MAXIMUM];

    struct _PHP_PROCESS_ENVIRONMENT_TREENODE* Parent;
    PPH_LIST Children;
    BOOLEAN HasChildren;

    ULONG Id;
    PROCESS_ENVIRONMENT_TREENODE_TYPE Type;
    PPH_STRING NameText;
    PPH_STRING ValueText;
    union
    {
        BOOLEAN Flags;
        struct
        {
            BOOLEAN IsCmdVariable : 1;
            BOOLEAN Spare : 7;
        };
    };
} PHP_PROCESS_ENVIRONMENT_TREENODE, *PPHP_PROCESS_ENVIRONMENT_TREENODE;

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpAddEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_opt_ PPHP_PROCESS_ENVIRONMENT_TREENODE ParentNode,
    _In_ PROCESS_ENVIRONMENT_TREENODE_TYPE Type,
    _In_ PPH_STRING Name,
    _In_opt_ PPH_STRING Value
    );

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpFindEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_STRING Name
    );

VOID PhpClearEnvironmentTree(
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    );

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpGetSelectedEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    );

_Success_(return)
BOOLEAN PhpGetSelectedEnvironmentNodes(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _Out_ PPHP_PROCESS_ENVIRONMENT_TREENODE * *Nodes,
    _Out_ PULONG NumberOfNodes
    );

BOOLEAN PhpHasSelectedEnvironmentGroupNode(
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE* Nodes,
    _In_ ULONG NumberOfNodes
    );

#define ID_ENV_EDIT 50001
#define ID_ENV_DELETE 50002
#define ID_ENV_COPY 50003

typedef struct _EDIT_ENV_DIALOG_CONTEXT
{
    PPH_PROCESS_ITEM ProcessItem;
    PWSTR Name;
    PWSTR Value;
    BOOLEAN Refresh;
    PH_LAYOUT_MANAGER LayoutManager;
    RECT MinimumSize;
} EDIT_ENV_DIALOG_CONTEXT, *PEDIT_ENV_DIALOG_CONTEXT;

INT_PTR PhpShowEditEnvDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ PWSTR Name,
    _In_opt_ PWSTR Value,
    _Out_opt_ PBOOLEAN Refresh
    );

INT_PTR CALLBACK PhpEditEnvDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

VOID PhpClearEnvironmentItems(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    SIZE_T i;
    PPH_ENVIRONMENT_ITEM item;

    for (i = 0; i < Context->Items.Count; i++)
    {
        item = PhItemArray(&Context->Items, i);

        if (item->Name)
            PhDereferenceObject(item->Name);
        if (item->Value)
            PhDereferenceObject(item->Value);
    }

    PhClearArray(&Context->Items);
}

VOID PhpSetEnvironmentListStatusMessage(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ NTSTATUS Status
    )
{
    if (Context->ProcessItem->State & PH_PROCESS_ITEM_REMOVED || Status == STATUS_PARTIAL_COPY)
    {
        PhMoveReference(&Context->StatusMessage, PhCreateString(L"There are no environment variables to display."));
        TreeNew_SetEmptyText(Context->TreeNewHandle, &Context->StatusMessage->sr, 0);
    }
    else
    {
        PPH_STRING statusMessage;

        statusMessage = PhGetStatusMessage(Status, 0);
        PhMoveReference(&Context->StatusMessage, PhConcatStrings2(
            L"Unable to query environment information:\n",
            PhGetStringOrDefault(statusMessage, L"Unknown error.")
            ));
        TreeNew_SetEmptyText(Context->TreeNewHandle, &Context->StatusMessage->sr, 0);
        //TreeNew_NodesStructured(Context->TreeNewHandle);
        PhClearReference(&statusMessage);
    }
}

_Function_class_(PH_ENUM_KEY_CALLBACK)
BOOLEAN NTAPI PhEnumEnvironmentKeyValueCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    if (Context && Information->Type == REG_SZ)
    {
        PH_ENVIRONMENT_ITEM entry;

        entry.Name = PhCreateStringEx(Information->Name, Information->NameLength);
        entry.Value = PhCreateStringEx(PTR_ADD_OFFSET(Information, Information->DataOffset), Information->DataLength);

        PhAddItemArray(&Context->Items, &entry);
    }

    return TRUE;
}

VOID PhpRefreshEnvironmentList(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    NTSTATUS status;
    PVOID environment;
    ULONG environmentLength;
    ULONG enumerationKey;
    PH_ENVIRONMENT_VARIABLE variable;
    PPH_ENVIRONMENT_ITEM item;
    PPHP_PROCESS_ENVIRONMENT_TREENODE processRootNode;
    PPHP_PROCESS_ENVIRONMENT_TREENODE userRootNode;
    PPHP_PROCESS_ENVIRONMENT_TREENODE systemRootNode;
    PVOID systemDefaultEnvironment = NULL;
    PVOID userDefaultEnvironment = NULL;
    SIZE_T i;

    PhpClearEnvironmentTree(Context);
    processRootNode = PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS, PhaCreateString(L"Process"), NULL);
    userRootNode = PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_USER, PhaCreateString(L"User"), NULL);
    systemRootNode = PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM, PhaCreateString(L"System"), NULL);

    if (ProcessItem->ProcessId == SYSTEM_PROCESS_ID)
    {
        static CONST PH_STRINGREF environmentKeyName = PH_STRINGREF_INIT(L"System\\CurrentControlSet\\Control\\Session Manager\\Environment");
        HANDLE keyHandle;

        if (NT_SUCCESS(PhCreateEnvironmentBlock(&systemDefaultEnvironment, NULL, FALSE)))
        {
            PWSTR variableName = systemDefaultEnvironment;
            ULONG environmentBlockLength;

            // Advance by each string's own length (plus its terminator), not the running
            // total, and include the terminators in the block length. (dmex)
            while (*variableName)
            {
                variableName += PhCountStringZ(variableName) + 1;
            }

            environmentBlockLength = (ULONG)((ULONG_PTR)variableName - (ULONG_PTR)systemDefaultEnvironment) + sizeof(UNICODE_NULL);

            enumerationKey = 0;

            while (NT_SUCCESS(PhEnumProcessEnvironmentVariables(
                systemDefaultEnvironment,
                environmentBlockLength,
                &enumerationKey,
                &variable
                )))
            {
                PH_ENVIRONMENT_ITEM entry;

                entry.Name = PhCreateString2(&variable.Name);
                entry.Value = PhCreateString2(&variable.Value);

                PhAddItemArray(&Context->Items, &entry);
            }
        }
        else
        {
            systemDefaultEnvironment = NULL;
        }

        status = PhOpenKey(
            &keyHandle,
            KEY_READ,
            PH_KEY_LOCAL_MACHINE,
            &environmentKeyName,
            0
            );

        if (NT_SUCCESS(status))
        {
            status = PhEnumerateValueKey(
                keyHandle,
                KeyValueFullInformation,
                PhEnumEnvironmentKeyValueCallback,
                Context
                );
            NtClose(keyHandle);
        }

        if (!NT_SUCCESS(status))
        {
            PhpSetEnvironmentListStatusMessage(Context, status);
            TreeNew_NodesStructured(Context->TreeNewHandle);
            goto CleanupExit;
        }

    }
    else
    {
        HANDLE processHandle = NULL;

        if (PH_IS_REAL_PROCESS_ID(ProcessItem->ProcessId))
        {
            status = PhOpenProcess(
                &processHandle,
                PROCESS_QUERY_INFORMATION | PROCESS_VM_READ,
                ProcessItem->ProcessId
                );
        }
        else
        {
            status = STATUS_INVALID_CID;
        }

        if (!NT_SUCCESS(status))
        {
            PhpSetEnvironmentListStatusMessage(Context, status);
            TreeNew_NodesStructured(Context->TreeNewHandle);
            return;
        }

        if (NT_SUCCESS(status))
        {
            HANDLE tokenHandle;

            PhCreateEnvironmentBlock(&systemDefaultEnvironment, NULL, FALSE);

            if (NT_SUCCESS(PhOpenProcessToken(
                processHandle,
                TOKEN_QUERY | TOKEN_DUPLICATE,
                &tokenHandle
                )))
            {
                PhCreateEnvironmentBlock(&userDefaultEnvironment, tokenHandle, FALSE);
                NtClose(tokenHandle);
            }

            status = PhGetProcessEnvironment(
                processHandle,
                !!ProcessItem->IsWow64Process,
                &environment,
                &environmentLength
                );

            if (NT_SUCCESS(status))
            {
                enumerationKey = 0;

                while (NT_SUCCESS(PhEnumProcessEnvironmentVariables(
                    environment,
                    environmentLength,
                    &enumerationKey,
                    &variable
                    )))
                {
                    PH_ENVIRONMENT_ITEM entry;

                    entry.Name = PhCreateString2(&variable.Name);
                    entry.Value = PhCreateString2(&variable.Value);

                    PhAddItemArray(&Context->Items, &entry);
                }

                PhFreePage(environment);
            }
            else
            {
                PhpSetEnvironmentListStatusMessage(Context, status);
            }

            NtClose(processHandle);
        }
    }

    for (i = 0; i < Context->Items.Count; i++)
    {
        PPHP_PROCESS_ENVIRONMENT_TREENODE node;
        PPHP_PROCESS_ENVIRONMENT_TREENODE parentNode;
        PROCESS_ENVIRONMENT_TREENODE_TYPE nodeType;
        PPH_STRING variableValue;

        item = PhItemArray(&Context->Items, i);

        if (!item->Name)
            continue;

        if (systemDefaultEnvironment && PhQueryEnvironmentVariable(
            systemDefaultEnvironment,
            &item->Name->sr,
            NULL
            ) == STATUS_BUFFER_TOO_SMALL)
        {
            nodeType = PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM;
            parentNode = systemRootNode;

            if (NT_SUCCESS(PhQueryEnvironmentVariable(
                systemDefaultEnvironment,
                &item->Name->sr,
                &variableValue
                )))
            {
                if (!PhEqualString(variableValue, item->Value, FALSE))
                {
                    nodeType = PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS;
                    parentNode = processRootNode;
                }

                PhDereferenceObject(variableValue);
            }
        }
        else if (userDefaultEnvironment && PhQueryEnvironmentVariable(
            userDefaultEnvironment,
            &item->Name->sr,
            NULL
            ) == STATUS_BUFFER_TOO_SMALL)
        {
            nodeType = PROCESS_ENVIRONMENT_TREENODE_TYPE_USER;
            parentNode = userRootNode;

            if (NT_SUCCESS(PhQueryEnvironmentVariable(
                userDefaultEnvironment,
                &item->Name->sr,
                &variableValue
                )))
            {
                if (!PhEqualString(variableValue, item->Value, FALSE))
                {
                    nodeType = PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS;
                    parentNode = processRootNode;
                }

                PhDereferenceObject(variableValue);
            }
        }
        else
        {
            nodeType = PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS;
            parentNode = processRootNode;
        }

        node = PhpAddEnvironmentNode(
            Context,
            parentNode,
            nodeType,
            item->Name,
            item->Value
            );

        if (item->Name && item->Name->Buffer[0] == L'=') // HACK (dmex)
        {
            node->IsCmdVariable = TRUE;
        }
    }

    TreeNew_NodesStructured(Context->TreeNewHandle);

CleanupExit:
    if (systemDefaultEnvironment)
        PhDestroyEnvironmentBlock(systemDefaultEnvironment);
    if (userDefaultEnvironment)
        PhDestroyEnvironmentBlock(userDefaultEnvironment);
}

VOID PhpRefreshWslEnvironmentList(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    PPH_STRING environment;
    ULONG enumerationKey;
    PH_ENVIRONMENT_VARIABLE variable;
    PPH_ENVIRONMENT_ITEM item;
    PPHP_PROCESS_ENVIRONMENT_TREENODE processRootNode;
    SIZE_T i;

    PhpClearEnvironmentTree(Context);
    processRootNode = PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS, PhaCreateString(L"Process"), NULL);
    PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_USER, PhaCreateString(L"User"), NULL);
    PhpAddEnvironmentNode(Context, NULL, PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP | PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM, PhaCreateString(L"System"), NULL);

    if (!ProcessItem->LxssProcessId)
    {
        PhpSetEnvironmentListStatusMessage(Context, STATUS_IMAGE_SUBSYSTEM_NOT_PRESENT);
        TreeNew_NodesStructured(Context->TreeNewHandle);
        return;
    }

    if (PhIsNullOrEmptyString(ProcessItem->FileName))
    {
        PhpSetEnvironmentListStatusMessage(Context, STATUS_OBJECT_NAME_INVALID);
        TreeNew_NodesStructured(Context->TreeNewHandle);
        return;
    }

    if (!NT_SUCCESS(PhWslQueryDistroProcessEnvironment(
        &ProcessItem->FileName->sr,
        ProcessItem->LxssProcessId,
        &environment
        )))
    {
        PhpSetEnvironmentListStatusMessage(Context, STATUS_PARTIAL_COPY);
        TreeNew_NodesStructured(Context->TreeNewHandle);
        return;
    }

    enumerationKey = 0;

    while (NT_SUCCESS(PhEnumProcessEnvironmentVariables(
        PhGetString(environment),
        (ULONG)environment->Length,
        &enumerationKey,
        &variable
        )))
    {
        PH_ENVIRONMENT_ITEM entry;

        entry.Name = PhCreateString2(&variable.Name);
        entry.Value = PhCreateString2(&variable.Value);

        PhAddItemArray(&Context->Items, &entry);
    }

    for (i = 0; i < Context->Items.Count; i++)
    {
        item = PhItemArray(&Context->Items, i);

        if (!item->Name)
            continue;

        PhpAddEnvironmentNode(
            Context,
            processRootNode,
            PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS,
            item->Name,
            item->Value
            );
    }

    PhApplyTreeNewFilters(&Context->TreeFilterSupport);

    PhClearReference(&environment);
}

NTSTATUS PhpEditDlgSetEnvironment(
    _Inout_ PEDIT_ENV_DIALOG_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ PPH_STRING Name,
    _In_ PPH_STRING Value
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HANDLE processHandle = NULL;
    LARGE_INTEGER timeout;

    // Windows 8 requires ALL_ACCESS for PLM execution requests. (dmex)
    if (WindowsVersion >= WINDOWS_8 && WindowsVersion <= WINDOWS_8_1)
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_ALL_ACCESS,
            ProcessItem->ProcessId
            );
    }

    // Windows 10 and above require SET_LIMITED for PLM execution requests. (dmex)
    if (!NT_SUCCESS(status))
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_LIMITED_INFORMATION |
            PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
            PROCESS_VM_READ | PROCESS_VM_WRITE,
            ProcessItem->ProcessId
            );
    }

    if (NT_SUCCESS(status))
    {
        timeout.QuadPart = -(LONGLONG)UInt32x32To64(10, PH_TIMEOUT_SEC);

        // Delete the old environment variable if necessary.
        if (!PhEqualStringZ(Context->Name, L"", FALSE) &&
            !PhEqualString2(Name, Context->Name, FALSE))
        {
            PH_STRINGREF nameSr;

            PhInitializeStringRefLongHint(&nameSr, Context->Name);
            PhSetEnvironmentVariableRemote(
                processHandle,
                &nameSr,
                NULL,
                &timeout
                );
        }

        status = PhSetEnvironmentVariableRemote(
            processHandle,
            &Name->sr,
            &Value->sr,
            &timeout
            );

        NtClose(processHandle);
    }

    return status;
}

NTSTATUS PhpEditDeleteEnvironment(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ PPH_STRING Name
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HANDLE processHandle = NULL;
    LARGE_INTEGER timeout;

    // Windows 8 requires ALL_ACCESS for PLM execution requests. (dmex)
    if (WindowsVersion >= WINDOWS_8 && WindowsVersion <= WINDOWS_8_1)
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_ALL_ACCESS,
            ProcessItem->ProcessId
            );
    }

    // Windows 10 and above require SET_LIMITED for PLM execution requests. (dmex)
    if (!NT_SUCCESS(status))
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_LIMITED_INFORMATION |
            PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
            PROCESS_VM_READ | PROCESS_VM_WRITE,
            ProcessItem->ProcessId
            );
    }

    if (NT_SUCCESS(status))
    {
        timeout.QuadPart = -(LONGLONG)UInt32x32To64(10, PH_TIMEOUT_SEC);
        status = PhSetEnvironmentVariableRemote(
            processHandle,
            &Name->sr,
            NULL,
            &timeout
            );

        NtClose(processHandle);
    }

    return status;
}

ULONG_PTR CALLBACK PhpEditEnvSubclassProc(
    _In_ HWND WindowHandle,
    _In_ ULONG WindowMessage,
    _In_ ULONG_PTR wParam,
    _In_ ULONG_PTR lParam
    )
{
    WNDPROC oldWndProc;

    if (!(oldWndProc = PhGetWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT)))
        return FALSE;

    switch (WindowMessage)
    {
    case WM_DESTROY:
        {
            PhSetWindowProcedure(WindowHandle, oldWndProc);
            PhRemoveWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT);
        }
        break;
    case WM_GETDLGCODE:
        {
            if (wParam != VK_ESCAPE)
            {
                if (wParam == VK_RETURN)
                {
                    return DLGC_WANTMESSAGE;
                }

                return DLGC_WANTALLKEYS;
            }
        }
        break;
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
}

INT_PTR CALLBACK PhpEditEnvDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PEDIT_ENV_DIALOG_CONTEXT context = NULL;

    if (uMsg == WM_INITDIALOG)
    {
        context = (PEDIT_ENV_DIALOG_CONTEXT)lParam;
        PhSetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT, context);
    }
    else
    {
        context = PhGetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
    }

    if (!context)
        return FALSE;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            HWND windowhandle;

            windowhandle = GetDlgItem(hwndDlg, IDC_ENV_VALUE);

            PhSetApplicationWindowIcon(hwndDlg);

            PhCenterWindow(hwndDlg, GetParent(hwndDlg));

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_ENV_NAME), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, windowhandle, NULL, PH_ANCHOR_ALL);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDOK), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDCANCEL), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhLayoutManagerLayout(&context->LayoutManager);

            context->MinimumSize.left = 0;
            context->MinimumSize.top = 0;
            context->MinimumSize.right = 200;
            context->MinimumSize.bottom = 140;
            MapDialogRect(hwndDlg, &context->MinimumSize);

            PhSetDialogItemText(hwndDlg, IDC_ENV_NAME, context->Name);
            PhSetDialogItemText(hwndDlg, IDC_ENV_VALUE, context->Value ? context->Value : L"");

            PhSetWindowContext(windowhandle, PH_WINDOW_CONTEXT_DEFAULT, PhGetWindowProcedure(windowhandle));
            PhSetWindowProcedure(windowhandle, (WNDPROC)PhpEditEnvSubclassProc);

            PhSetDialogFocus(hwndDlg, GetDlgItem(hwndDlg, IDCANCEL));

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            PhDeleteLayoutManager(&context->LayoutManager);

            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDCANCEL:
                {
                    EndDialog(hwndDlg, IDCANCEL);
                }
                break;
            case IDOK:
                {
                    NTSTATUS status = STATUS_UNSUCCESSFUL;
                    PPH_STRING name;
                    PPH_STRING value;

                    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) && !PhShowConfirmMessage(
                        hwndDlg,
                        L"edit",
                        L"the selected environment variable",
                        L"Some programs may restrict access or ban your account when editing the environment variable(s) of the process.",
                        FALSE
                        ))
                    {
                        break;
                    }

                    name = PH_AUTO(PhGetWindowText(GetDlgItem(hwndDlg, IDC_ENV_NAME)));
                    value = PH_AUTO(PhGetWindowText(GetDlgItem(hwndDlg, IDC_ENV_VALUE)));

                    if (!PhIsNullOrEmptyString(name))
                    {
                        if (!PhEqualString2(name, context->Name, FALSE) ||
                            !context->Value || !PhEqualString2(value, context->Value, FALSE))
                        {
                            status = PhpEditDlgSetEnvironment(
                                context,
                                context->ProcessItem,
                                name,
                                value
                                );

                            if (!NT_SUCCESS(status))
                            {
                                PhShowStatus(hwndDlg, L"Unable to set the environment variable.", status, 0);
                                break;
                            }
                            else if (status == STATUS_TIMEOUT)
                            {
                                PhShowStatus(hwndDlg, L"Unable to set the environment variable.", 0, WAIT_TIMEOUT);
                                break;
                            }

                            context->Refresh = TRUE;
                        }

                        EndDialog(hwndDlg, IDOK);
                    }
                }
                break;
            case IDC_ENV_NAME:
                {
                    if (GET_WM_COMMAND_CMD(wParam, lParam) == EN_CHANGE)
                    {
                        EnableWindow(GetDlgItem(hwndDlg, IDOK), PhGetWindowTextLength(GetDlgItem(hwndDlg, IDC_ENV_NAME)) > 0);
                    }
                }
                break;
            }
        }
        break;
    case WM_DPICHANGED:
        {
            PhLayoutManagerUpdate(&context->LayoutManager, LOWORD(wParam));
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_SIZING:
        {
            PhResizingMinimumSize((PRECT)lParam, wParam, context->MinimumSize.right, context->MinimumSize.bottom);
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

INT_PTR PhpShowEditEnvDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ PWSTR Name,
    _In_opt_ PWSTR Value,
    _Out_opt_ PBOOLEAN Refresh
    )
{
    INT_PTR result;
    EDIT_ENV_DIALOG_CONTEXT context;

    memset(&context, 0, sizeof(EDIT_ENV_DIALOG_CONTEXT));
    context.ProcessItem = ProcessItem;
    context.Name = Name;
    context.Value = Value;

    result = PhDialogBox(
        PhInstanceHandle,
        MAKEINTRESOURCE(IDD_ENVEDIT),
        ParentWindowHandle,
        PhpEditEnvDlgProc,
        &context
        );

    if (Refresh)
        *Refresh = context.Refresh;

    return result;
}

BOOLEAN PhpIsMultiEntryEnvironmentVariable(
    _In_ PPH_STRING Name,
    _In_opt_ PPH_STRING Value
    )
{
    if (
        PhEqualString2(Name, L"Path", FALSE) ||
        PhEqualString2(Name, L"PATHEXT", FALSE) ||
        PhEqualString2(Name, L"LIBPATH", FALSE)
        )
    {
        return TRUE;
    }

    if (Value && PhFindCharInString(Value, 0, L';') != SIZE_MAX)
        return TRUE;

    return FALSE;
}

BOOLEAN PhpEditEnvironmentNode(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE Node,
    _Out_ PBOOLEAN Refresh
    )
{
    BOOLEAN refresh = FALSE;

    *Refresh = FALSE;

    if (!Node || Node->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP)
        return FALSE;

    if (Node->ValueText && PhpIsMultiEntryEnvironmentVariable(Node->NameText, Node->ValueText))
    {
        PPH_STRING newValue;

        if (PhShowEnvironmentVariableSplitDialog(
            Context->WindowHandle,
            Node->NameText,
            Node->ValueText,
            FALSE,
            &newValue
            ))
        {
            NTSTATUS status = STATUS_SUCCESS;

            if (!PhEqualString(newValue, Node->ValueText, FALSE))
            {
                EDIT_ENV_DIALOG_CONTEXT editContext;

                if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) && !PhShowConfirmMessage(
                    Context->WindowHandle,
                    L"edit",
                    L"the selected environment variable",
                    L"Some programs may restrict access or ban your account when editing the environment variable(s) of the process.",
                    FALSE
                    ))
                {
                    PhDereferenceObject(newValue);
                    return TRUE;
                }

                memset(&editContext, 0, sizeof(EDIT_ENV_DIALOG_CONTEXT));
                editContext.ProcessItem = Context->ProcessItem;
                editContext.Name = Node->NameText->Buffer;
                editContext.Value = Node->ValueText->Buffer;

                status = PhpEditDlgSetEnvironment(
                    &editContext,
                    Context->ProcessItem,
                    Node->NameText,
                    newValue
                    );

                if (status == STATUS_TIMEOUT)
                {
                    PhShowStatus(Context->WindowHandle, L"Unable to set the environment variable.", 0, WAIT_TIMEOUT);
                }
                else if (!NT_SUCCESS(status))
                {
                    PhShowStatus(Context->WindowHandle, L"Unable to set the environment variable.", status, 0);
                }
                else
                {
                    refresh = TRUE;
                }
            }

            PhDereferenceObject(newValue);
        }
    }
    else
    {
        PhpShowEditEnvDialog(
            Context->WindowHandle,
            Context->ProcessItem,
            Node->NameText->Buffer,
            Node->ValueText ? Node->ValueText->Buffer : NULL,
            &refresh
            );
    }

    *Refresh = refresh;

    return TRUE;
}

VOID PhpShowEnvironmentNodeContextMenu(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_TREENEW_CONTEXT_MENU ContextMenuEvent
    )
{
    PPHP_PROCESS_ENVIRONMENT_TREENODE* nodes;
    ULONG numberOfNodes;
    PPH_EMENU menu;
    PPH_EMENU_ITEM selectedItem;

    if (!PhpGetSelectedEnvironmentNodes(Context, &nodes, &numberOfNodes))
        return;
    if (numberOfNodes == 0)
    {
        PhFree(nodes);
        return;
    }

    menu = PhCreateEMenu();
    if (!PhpHasSelectedEnvironmentGroupNode(nodes, numberOfNodes))
    {
        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_ENV_EDIT, L"Edit", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_ENV_DELETE, L"Delete", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    }
    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, ID_ENV_COPY, L"&Copy", NULL, NULL), ULONG_MAX);
    PhInsertCopyCellEMenuItem(menu, ID_ENV_COPY, Context->TreeNewHandle, ContextMenuEvent->Column);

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
            SendMessage(Context->WindowHandle, WM_COMMAND, selectedItem->Id, 0);
        }
    }

    PhDestroyEMenu(menu);
    PhFree(nodes);
}

VOID PhLoadSettingsEnvironmentList(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;
    ULONG flags;

    settings = PhGetStringSetting(SETTING_ENVIRONMENT_TREE_LIST_COLUMNS);
    sortSettings = PhGetStringSetting(SETTING_ENVIRONMENT_TREE_LIST_SORT);
    flags = PhGetIntegerSetting(SETTING_ENVIRONMENT_TREE_LIST_FLAGS);
    Context->Flags = flags;

    PhCmLoadSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &settings->sr, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSaveSettingsEnvironmentList(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhCmSaveSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &sortSettings);

    PhSetIntegerSetting(SETTING_ENVIRONMENT_TREE_LIST_FLAGS, Context->Flags);
    PhSetStringSetting2(SETTING_ENVIRONMENT_TREE_LIST_COLUMNS, &settings->sr);
    PhSetStringSetting2(SETTING_ENVIRONMENT_TREE_LIST_SORT, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSetOptionsEnvironmentList(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ ULONG Options
    )
{
    switch (Options)
    {
    case ENVIRONMENT_TREE_MENU_ITEM_HIDE_PROCESS_TYPE:
        Context->HideProcessEnvironment = !Context->HideProcessEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIDE_USER_TYPE:
        Context->HideUserEnvironment = !Context->HideUserEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIDE_SYSTEM_TYPE:
        Context->HideSystemEnvironment = !Context->HideSystemEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIDE_CMD_TYPE:
        Context->HideCmdTypeEnvironment = !Context->HideCmdTypeEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_PROCESS_TYPE:
        Context->HighlightProcessEnvironment = !Context->HighlightProcessEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_USER_TYPE:
        Context->HighlightUserEnvironment = !Context->HighlightUserEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_SYSTEM_TYPE:
        Context->HighlightSystemEnvironment = !Context->HighlightSystemEnvironment;
        break;
    case ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_CMD_TYPE:
        Context->HighlightCmdEnvironment = !Context->HighlightCmdEnvironment;
        break;
    }
}

_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN PhpEnvironmentNodeHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPHP_PROCESS_ENVIRONMENT_TREENODE node1 = *(PPHP_PROCESS_ENVIRONMENT_TREENODE *)Entry1;
    PPHP_PROCESS_ENVIRONMENT_TREENODE node2 = *(PPHP_PROCESS_ENVIRONMENT_TREENODE *)Entry2;

    return PhEqualStringRef(&node1->NameText->sr, &node2->NameText->sr, TRUE);
}

_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG PhpEnvironmentNodeHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    return PhHashStringRefEx(&(*(PPHP_PROCESS_ENVIRONMENT_TREENODE*)Entry)->NameText->sr, TRUE, PH_STRING_HASH_X65599);
}

VOID PhpDestroyEnvironmentNode(
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE Node
    )
{
    if (Node->NameText)
        PhDereferenceObject(Node->NameText);
    if (Node->ValueText)
        PhDereferenceObject(Node->ValueText);
    if (Node->Children)
        PhDereferenceObject(Node->Children);

    PhFree(Node);
}

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpAddEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_opt_ PPHP_PROCESS_ENVIRONMENT_TREENODE ParentNode,
    _In_ PROCESS_ENVIRONMENT_TREENODE_TYPE Type,
    _In_ PPH_STRING Name,
    _In_opt_ PPH_STRING Value
    )
{
    PPHP_PROCESS_ENVIRONMENT_TREENODE node;

    node = PhAllocateZero(sizeof(PHP_PROCESS_ENVIRONMENT_TREENODE));
    PhInitializeTreeNewNode(&node->Node);

    memset(node->TextCache, 0, sizeof(PH_STRINGREF) * ENVIRONMENT_COLUMN_ITEM_MAXIMUM);
    node->Node.TextCache = node->TextCache;
    node->Node.TextCacheSize = ENVIRONMENT_COLUMN_ITEM_MAXIMUM;
    node->Children = PhCreateList(1);

    node->Type = Type;
    PhSetReference(&node->NameText, Name);
    if (Value) PhSetReference(&node->ValueText, Value);

    PhAddEntryHashtable(Context->NodeHashtable, &node);
    PhAddItemList(Context->NodeList, node);

    //if (Context->TreeFilterSupport.FilterList)
    //   node->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->TreeFilterSupport, &node->Node);

    if (ParentNode)
    {
        node->HasChildren = FALSE;

        // This is a child node.
        node->Parent = ParentNode;
        PhAddItemList(ParentNode->Children, node);
    }
    else
    {
        node->HasChildren = TRUE;
        node->Node.Expanded = TRUE;

        // This is a root node.
        PhAddItemList(Context->NodeRootList, node);
    }

    //TreeNew_NodesStructured(Context->TreeNewHandle);

    return node;
}

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpFindEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPH_STRING Name
    )
{
    PHP_PROCESS_ENVIRONMENT_TREENODE lookupEnvironmentNode;
    PPHP_PROCESS_ENVIRONMENT_TREENODE lookupEnvironmentNodePtr = &lookupEnvironmentNode;
    PPHP_PROCESS_ENVIRONMENT_TREENODE *environmentNode;

    lookupEnvironmentNode.NameText = Name;

    environmentNode = (PPHP_PROCESS_ENVIRONMENT_TREENODE*)PhFindEntryHashtable(
        Context->NodeHashtable,
        &lookupEnvironmentNodePtr
        );

    if (environmentNode)
        return *environmentNode;
    else
        return NULL;
}

VOID PhpRemoveEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE Node
    )
{
    ULONG index = 0;

    // Remove from hashtable/list and cleanup.
    PhRemoveEntryHashtable(Context->NodeHashtable, &Node);

    if ((index = PhFindItemList(Context->NodeList, Node)) != ULONG_MAX)
    {
        PhRemoveItemList(Context->NodeList, index);
    }

    PhpDestroyEnvironmentNode(Node);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhpUpdateEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE Node
    )
{
    memset(Node->TextCache, 0, sizeof(PH_STRINGREF) * ENVIRONMENT_COLUMN_ITEM_MAXIMUM);

    PhInvalidateTreeNewNode(&Node->Node, TN_CACHE_COLOR);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhpExpandAllEnvironmentNodes(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _In_ BOOLEAN Expand
    )
{
    ULONG i;
    BOOLEAN needsRestructure = FALSE;

    for (i = 0; i < Context->NodeList->Count; i++)
    {
        PPH_MODULE_NODE node = Context->NodeList->Items[i];

        if (node->Node.Expanded != Expand)
        {
            node->Node.Expanded = Expand;
            needsRestructure = TRUE;
        }
    }

    if (needsRestructure)
        TreeNew_NodesStructured(Context->TreeNewHandle);
}

#define SORT_FUNCTION(Column) PhpEnvironmentTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PhpEnvironmentTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPH_ENVIRONMENT_CONTEXT context = (PPH_ENVIRONMENT_CONTEXT)_context; \
    PPHP_PROCESS_ENVIRONMENT_TREENODE node1 = *(PPHP_PROCESS_ENVIRONMENT_TREENODE*)_elem1; \
    PPHP_PROCESS_ENVIRONMENT_TREENODE node2 = *(PPHP_PROCESS_ENVIRONMENT_TREENODE*)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
         sortResult = uintptrcmp((ULONG_PTR)node1->Node.Index, (ULONG_PTR)node2->Node.Index); \
    \
    return PhModifySort(sortResult, context->TreeNewSortOrder); \
}

_Function_class_(PH_CM_POST_SORT_FUNCTION)
LONG PhpEnvironmentTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    )
{
    if (Result == 0)
        Result = uintcmp(((PPHP_PROCESS_ENVIRONMENT_TREENODE)Node1)->Node.Index, ((PPHP_PROCESS_ENVIRONMENT_TREENODE)Node2)->Node.Index);

    return PhModifySort(Result, SortOrder);
}

BEGIN_SORT_FUNCTION(Name)
{
    sortResult = PhCompareStringWithNullSortOrder(node1->NameText, node2->NameText, context->TreeNewSortOrder, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Value)
{
    sortResult = PhCompareStringWithNullSortOrder(node1->ValueText, node2->ValueText, context->TreeNewSortOrder, FALSE);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PhpEnvironmentTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPH_ENVIRONMENT_CONTEXT context = Context;
    PPHP_PROCESS_ENVIRONMENT_TREENODE node;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            node = (PPHP_PROCESS_ENVIRONMENT_TREENODE)getChildren->Node;

            if (context->TreeNewSortOrder == NoSortOrder)
            {
                if (!node)
                {
                    getChildren->Children = (PPH_TREENEW_NODE *)context->NodeRootList->Items;
                    getChildren->NumberOfChildren = context->NodeRootList->Count;
                }
                else
                {
                    getChildren->Children = (PPH_TREENEW_NODE *)node->Children->Items;
                    getChildren->NumberOfChildren = node->Children->Count;
                }
            }
            else
            {
                if (!node)
                {
                    static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
                    {
                        SORT_FUNCTION(Name),
                        SORT_FUNCTION(Value)
                    };
                    _CoreCrtSecureSearchSortCompareFunction sortFunction;

                    static_assert(RTL_NUMBER_OF(sortFunctions) == ENVIRONMENT_COLUMN_ITEM_MAXIMUM, "SortFunctions must equal maximum.");

                    if (context->TreeNewSortColumn < ENVIRONMENT_COLUMN_ITEM_MAXIMUM)
                        sortFunction = sortFunctions[context->TreeNewSortColumn];
                    else
                        sortFunction = NULL;

                    if (sortFunction)
                    {
                        qsort_s(context->NodeList->Items, context->NodeList->Count, sizeof(PVOID), sortFunction, context);
                    }

                    getChildren->Children = (PPH_TREENEW_NODE *)context->NodeList->Items;
                    getChildren->NumberOfChildren = context->NodeList->Count;
                }
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;
            node = (PPHP_PROCESS_ENVIRONMENT_TREENODE)isLeaf->Node;

            if (context->TreeNewSortOrder == NoSortOrder)
                isLeaf->IsLeaf = !node->HasChildren;
            else
                isLeaf->IsLeaf = TRUE;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = (PPH_TREENEW_GET_CELL_TEXT)Parameter1;
            node = (PPHP_PROCESS_ENVIRONMENT_TREENODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case ENVIRONMENT_COLUMN_ITEM_NAME:
                getCellText->Text = PhGetStringRef(node->NameText);
                break;
            case ENVIRONMENT_COLUMN_ITEM_VALUE:
                getCellText->Text = PhGetStringRef(node->ValueText);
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
            node = (PPHP_PROCESS_ENVIRONMENT_TREENODE)getNodeColor->Node;

            //if (node->HasChildren)
            //{
            //    NOTHING;
            //}
            //else
            {
                if (context->HighlightCmdEnvironment && node->IsCmdVariable)
                    getNodeColor->BackColor = PhCsColorEnvironmentCmd;
                else if (context->HighlightProcessEnvironment && node->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS)
                    getNodeColor->BackColor = PhCsColorEnvironmentProcess;
                else if (context->HighlightUserEnvironment && node->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_USER)
                    getNodeColor->BackColor = PhCsColorEnvironmentUser;
                else if (context->HighlightSystemEnvironment && node->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM)
                    getNodeColor->BackColor = PhCsColorEnvironmentSystem;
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

            if (!contextMenuEvent)
                break;

            PhpShowEnvironmentNodeContextMenu(context, contextMenuEvent);
        }
        return TRUE;
    case TreeNewKeyDown:
        {
            PPH_TREENEW_KEY_EVENT keyEvent = Parameter1;

            switch (keyEvent->VirtualKey)
            {
            case 'C':
                if (PhGetKeyState(VK_CONTROL))
                    SendMessage(context->WindowHandle, WM_COMMAND, ID_ENV_COPY, 0);
                break;
            case VK_DELETE:
                SendMessage(context->WindowHandle, WM_COMMAND, ID_ENV_DELETE, 0);
                break;
            case VK_RETURN:
                SendMessage(context->WindowHandle, WM_COMMAND, ID_ENV_EDIT, 0);
                break;
            }
        }
        return TRUE;
    case TreeNewHeaderRightClick:
        {
            PH_TN_COLUMN_MENU_DATA data;

            data.TreeNewHandle = WindowHandle;
            data.MouseEvent = Parameter1;
            data.DefaultSortColumn = 0;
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
    case TreeNewLeftDoubleClick:
        {
            SendMessage(context->WindowHandle, WM_COMMAND, ID_SHOWCONTEXTMENU, 0); // HACK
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

VOID PhpClearEnvironmentTree(
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    ULONG i;

    for (i = 0; i < Context->NodeList->Count; i++)
        PhpDestroyEnvironmentNode(Context->NodeList->Items[i]);

    PhClearHashtable(Context->NodeHashtable);
    PhClearList(Context->NodeList);
    PhClearList(Context->NodeRootList);

    PhpClearEnvironmentItems(Context);
    //TreeNew_NodesStructured(Context->TreeNewHandle);
}

PPHP_PROCESS_ENVIRONMENT_TREENODE PhpGetSelectedEnvironmentNode(
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    PPHP_PROCESS_ENVIRONMENT_TREENODE environmentNode = NULL;
    ULONG i;

    for (i = 0; i < Context->NodeList->Count; i++)
    {
        environmentNode = Context->NodeList->Items[i];

        if (environmentNode->Node.Selected)
            return environmentNode;
    }

    return NULL;
}

_Success_(return)
BOOLEAN PhpGetSelectedEnvironmentNodes(
    _In_ PPH_ENVIRONMENT_CONTEXT Context,
    _Out_ PPHP_PROCESS_ENVIRONMENT_TREENODE **Nodes,
    _Out_ PULONG NumberOfNodes
    )
{
    PPH_LIST list = PhCreateList(2);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPHP_PROCESS_ENVIRONMENT_TREENODE node = (PPHP_PROCESS_ENVIRONMENT_TREENODE)Context->NodeList->Items[i];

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

BOOLEAN PhpHasSelectedEnvironmentGroupNode(
    _In_ PPHP_PROCESS_ENVIRONMENT_TREENODE* Nodes,
    _In_ ULONG NumberOfNodes
    )
{
    for (ULONG i = 0; i < NumberOfNodes; i++)
    {
        if (Nodes[i]->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP)
            return TRUE;
    }

    return FALSE;
}

VOID PhpInitializeEnvironmentTree(
    _Inout_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    Context->NodeList = PhCreateList(100);
    Context->NodeRootList = PhCreateList(30);
    Context->NodeHashtable = PhCreateHashtable(
        sizeof(PPHP_PROCESS_ENVIRONMENT_TREENODE),
        PhpEnvironmentNodeHashtableEqualFunction,
        PhpEnvironmentNodeHashtableHashFunction,
        100
        );

    PhSetControlTheme(Context->TreeNewHandle, L"explorer");
    TreeNew_SetRedraw(Context->TreeNewHandle, FALSE);
    TreeNew_SetCallback(Context->TreeNewHandle, PhpEnvironmentTreeNewCallback, Context);
    // Default columns
    PhAddTreeNewColumn(Context->TreeNewHandle, ENVIRONMENT_COLUMN_ITEM_NAME, TRUE, L"Name", 250, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, ENVIRONMENT_COLUMN_ITEM_VALUE, TRUE, L"Value", 250, PH_ALIGN_LEFT, 1, 0);
    // Customizable columns
    // ...
    // Search filters
    PhCmInitializeManager(&Context->Cm, Context->TreeNewHandle, PHMOTLC_MAXIMUM, PhpEnvironmentTreeNewPostSortFunction);
    PhInitializeTreeNewFilterSupport(&Context->TreeFilterSupport, Context->TreeNewHandle, Context->NodeList);

    TreeNew_SetTriState(Context->TreeNewHandle, TRUE);
    TreeNew_SetRedraw(Context->TreeNewHandle, TRUE);
}

VOID PhpDeleteEnvironmentTree(
    _In_ PPH_ENVIRONMENT_CONTEXT Context
    )
{
    PhDeleteTreeNewFilterSupport(&Context->TreeFilterSupport);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PhpDestroyEnvironmentNode(Context->NodeList->Items[i]);
    }

    PhDereferenceObject(Context->NodeHashtable);
    PhDereferenceObject(Context->NodeList);
    PhDereferenceObject(Context->NodeRootList);
}

_Function_class_(PH_TN_FILTER_FUNCTION)
BOOLEAN PhpProcessEnvironmentTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPH_ENVIRONMENT_CONTEXT context = Context;
    PPHP_PROCESS_ENVIRONMENT_TREENODE environmentNode = (PPHP_PROCESS_ENVIRONMENT_TREENODE)Node;
    BOOLEAN matched = FALSE;

    if (!environmentNode->Parent && environmentNode->Children && environmentNode->Children->Count == 0)
        return FALSE;
    if (context->TreeNewSortOrder != NoSortOrder && environmentNode->HasChildren)
        return FALSE;

    if (context->HideProcessEnvironment && environmentNode->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_PROCESS)
        return FALSE;
    if (context->HideUserEnvironment && environmentNode->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_USER)
        return FALSE;
    if (context->HideSystemEnvironment && environmentNode->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_SYSTEM)
        return FALSE;
    if (context->HideCmdTypeEnvironment && environmentNode->IsCmdVariable)
        return FALSE;

    if (!context->SearchMatchHandle)
        return TRUE;

    if (!PhIsNullOrEmptyString(environmentNode->NameText))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &environmentNode->NameText->sr))
            matched = TRUE;
    }

    if (!matched && !PhIsNullOrEmptyString(environmentNode->ValueText))
    {
        if (PhSearchControlMatch(context->SearchMatchHandle, &environmentNode->ValueText->sr))
            matched = TRUE;
    }

    return PhSearchControlMatchResult(context->SearchMatchHandle, matched);
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
static VOID NTAPI PhpProcessEnvironmentSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPH_ENVIRONMENT_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatchHandle;

    // Expand any hidden nodes to make search results visible.
    PhpExpandAllEnvironmentNodes(context, TRUE);

    PhApplyTreeNewFilters(&context->TreeFilterSupport);
}

INT_PTR CALLBACK PhpProcessEnvironmentDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PPH_ENVIRONMENT_CONTEXT context;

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
            context = propPageContext->Context = PhAllocateZero(sizeof(PH_ENVIRONMENT_CONTEXT));
            context->WindowHandle = hwndDlg;
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_LIST);
            context->SearchWindowHandle = GetDlgItem(hwndDlg, IDC_SEARCH);
            context->ProcessItem = processItem;

            PhCreateSearchControl2(
                hwndDlg,
                context->SearchWindowHandle,
                L"Search Environment (Ctrl+K)",
                SETTING_SEARCH_ENVIRONMENT_REGEX,
                SETTING_SEARCH_ENVIRONMENT_CASE_SENSITIVE,
                PhpProcessEnvironmentSearchControlCallback,
                context
                );

            Edit_SetSel(context->SearchWindowHandle, 0, -1);
            PhpInitializeEnvironmentTree(context);

            if (PhTreeWindowFont)
            {
                context->TreeNewFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg));
                SetWindowFont(context->TreeNewHandle, context->TreeNewFont, FALSE);
            }

            PhInitializeArray(&context->Items, sizeof(PH_ENVIRONMENT_ITEM), 100);
            context->TreeFilterEntry = PhAddTreeNewFilter(&context->TreeFilterSupport, PhpProcessEnvironmentTreeFilterCallback, context);

            PhMoveReference(&context->StatusMessage, PhCreateString(L"There are no environment variables to display."));
            TreeNew_SetEmptyText(context->TreeNewHandle, &context->StatusMessage->sr, 0);
            PhLoadSettingsEnvironmentList(context);

            if (processItem->IsSubsystemProcess)
            {
                PhpRefreshWslEnvironmentList(context, processItem);
            }
            else
            {
                PhpRefreshEnvironmentList(context, processItem);
            }

            PhApplyTreeNewFilters(&context->TreeFilterSupport);

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);

            PhSetDialogFocus(hwndDlg, context->TreeNewHandle);
        }
        break;
    case WM_DESTROY:
        {
            PhRemoveTreeNewFilter(&context->TreeFilterSupport, context->TreeFilterEntry);

            PhSaveSettingsEnvironmentList(context);
            PhpDeleteEnvironmentTree(context);

            PhpClearEnvironmentItems(context);
            PhDeleteArray(&context->Items);
            PhClearReference(&context->StatusMessage);

            if (context->TreeNewFont)
                DeleteFont(context->TreeNewFont);

            PhFree(context);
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
    case WM_DPICHANGED_AFTERPARENT:
        {
            if (PhTreeWindowFont)
            {
                HFONT treeNewFont;

                if (treeNewFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg)))
                    PhSwapReferenceFont(&context->TreeNewFont, context->TreeNewHandle, treeNewFont, TRUE);
            }
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDC_OPTIONS:
                {
                    RECT rect;
                    PPH_EMENU menu;
                    PPH_EMENU_ITEM processMenuItem;
                    PPH_EMENU_ITEM userMenuItem;
                    PPH_EMENU_ITEM systemMenuItem;
                    PPH_EMENU_ITEM cmdMenuItem;
                    PPH_EMENU_ITEM highlightProcessMenuItem;
                    PPH_EMENU_ITEM highlightUserMenuItem;
                    PPH_EMENU_ITEM highlightSystemMenuItem;
                    PPH_EMENU_ITEM highlightCmdMenuItem;
                    PPH_EMENU_ITEM newProcessMenuItem;
                    PPH_EMENU_ITEM selectedItem;

                    if (!PhGetWindowRect(GetDlgItem(hwndDlg, IDC_OPTIONS), &rect))
                        break;

                    processMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIDE_PROCESS_TYPE, L"Hide process", NULL, NULL);
                    userMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIDE_USER_TYPE, L"Hide user", NULL, NULL);
                    systemMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIDE_SYSTEM_TYPE, L"Hide system", NULL, NULL);
                    cmdMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIDE_CMD_TYPE, L"Hide cmd", NULL, NULL);
                    highlightProcessMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_PROCESS_TYPE, L"Highlight process", NULL, NULL);
                    highlightUserMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_USER_TYPE, L"Highlight user", NULL, NULL);
                    highlightSystemMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_SYSTEM_TYPE, L"Highlight system", NULL, NULL);
                    highlightCmdMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_HIGHLIGHT_CMD_TYPE, L"Highlight cmd", NULL, NULL);
                    newProcessMenuItem = PhCreateEMenuItem(0, ENVIRONMENT_TREE_MENU_ITEM_NEW_ENVIRONMENT_VARIABLE, L"New variable...", NULL, NULL);

                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, processMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, userMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, systemMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, cmdMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightProcessMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightUserMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightSystemMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightCmdMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
                    PhInsertEMenuItem(menu, newProcessMenuItem, ULONG_MAX);

                    if (context->HideProcessEnvironment)
                        processMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideUserEnvironment)
                        userMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideSystemEnvironment)
                        systemMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideCmdTypeEnvironment)
                        cmdMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightProcessEnvironment)
                        highlightProcessMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightUserEnvironment)
                        highlightUserMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightSystemEnvironment)
                        highlightSystemMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightCmdEnvironment)
                        highlightCmdMenuItem->Flags |= PH_EMENU_CHECKED;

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
                        if (selectedItem->Id == ENVIRONMENT_TREE_MENU_ITEM_NEW_ENVIRONMENT_VARIABLE)
                        {
                            BOOLEAN refresh;

                            if (PhpShowEditEnvDialog(hwndDlg, processItem, L"", NULL, &refresh) == IDOK && refresh)
                            {
                                if (processItem->IsSubsystemProcess)
                                {
                                    PhpRefreshWslEnvironmentList(context, processItem);
                                }
                                else
                                {
                                    PhpRefreshEnvironmentList(context, processItem);
                                }
                            }
                        }
                        else
                        {
                            PhSetOptionsEnvironmentList(context, selectedItem->Id);
                            PhSaveSettingsEnvironmentList(context);
                            PhApplyTreeNewFilters(&context->TreeFilterSupport);
                        }
                    }

                    PhDestroyEMenu(menu);
                }
                break;
            case IDC_REFRESH:
                {
                    if (processItem->IsSubsystemProcess)
                    {
                        PhpRefreshWslEnvironmentList(context, processItem);
                    }
                    else
                    {
                        PhpRefreshEnvironmentList(context, processItem);
                    }
                }
                break;
            case ID_SHOWCONTEXTMENU:
                {
                    PPHP_PROCESS_ENVIRONMENT_TREENODE item = PhpGetSelectedEnvironmentNode(context);
                    BOOLEAN refresh;

                    if (!PhpEditEnvironmentNode(context, item, &refresh))
                        break;

                    if (refresh)
                    {
                        if (processItem->IsSubsystemProcess)
                        {
                            PhpRefreshWslEnvironmentList(context, processItem);
                        }
                        else
                        {
                            PhpRefreshEnvironmentList(context, processItem);
                        }
                    }
                }
                break;
            case ID_ENV_EDIT:
                {
                    PPHP_PROCESS_ENVIRONMENT_TREENODE item = PhpGetSelectedEnvironmentNode(context);
                    BOOLEAN refresh;

                    if (!PhpEditEnvironmentNode(context, item, &refresh))
                        break;

                    if (refresh)
                    {
                        if (processItem->IsSubsystemProcess)
                        {
                            PhpRefreshWslEnvironmentList(context, processItem);
                        }
                        else
                        {
                            PhpRefreshEnvironmentList(context, processItem);
                        }
                    }
                }
                break;
            case ID_ENV_DELETE:
                {
                    PPHP_PROCESS_ENVIRONMENT_TREENODE item = PhpGetSelectedEnvironmentNode(context);
                    NTSTATUS status = STATUS_UNSUCCESSFUL;

                    if (!item || item->Type & PROCESS_ENVIRONMENT_TREENODE_TYPE_GROUP)
                        break;

                    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) && !PhShowConfirmMessage(
                        context->WindowHandle,
                        L"delete",
                        L"the selected environment variable",
                        L"Some programs may restrict access or ban your account when editing the environment variable(s) of the process.",
                        FALSE
                        ))
                    {
                        break;
                    }

                    status = PhpEditDeleteEnvironment(
                        context,
                        context->ProcessItem,
                        item->NameText
                        );

                    if (processItem->IsSubsystemProcess)
                    {
                        PhpRefreshWslEnvironmentList(context, processItem);
                    }
                    else
                    {
                        PhpRefreshEnvironmentList(context, processItem);
                    }

                    if (status == STATUS_TIMEOUT)
                    {
                        PhShowStatus(hwndDlg, L"Unable to delete the environment variable.", 0, WAIT_TIMEOUT);
                    }
                    else if (!NT_SUCCESS(status))
                    {
                        PhShowStatus(hwndDlg, L"Unable to delete the environment variable.", status, 0);
                    }
                }
                break;
            case ID_ENV_COPY:
                {
                    PPH_STRING text;

                    text = PhGetTreeNewText(context->TreeNewHandle, 0);
                    PhSetClipboardString(context->TreeNewHandle, &text->sr);
                    PhDereferenceObject(text);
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
