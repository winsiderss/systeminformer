/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2013
 *     dmex    2018-2026
 *
 */

/*
 * The run-as mechanism has three stages:
 * 1. The user enters the information into the dialog box. Here it is decided whether the run-as
 *    service is needed. If it is not, PhCreateProcessAsUser is called directly. Otherwise,
 *    PhExecuteRunAsCommand2 is called for stage 2.
 * 2. PhExecuteRunAsCommand2 creates a random service name and tries to create the service and
 *    execute it (using PhExecuteRunAsCommand). If the process has insufficient permissions, an
 *    elevated instance of phsvc is started and PhSvcCallExecuteRunAsCommand is called.
 * 3. The service is started, and sets up an instance of phsvc with the same random service name as
 *    its port name. Either the original or elevated Process Hacker instance then calls
 *    PhSvcCallInvokeRunAsService to complete the operation.
 */

/*
 *
 * ProcessHacker.exe (user, limited privileges)
 *   *                       | ^
 *   |                       | | phsvc API (LPC)
 *   |                       | |
 *   |                       v |
 *   ProcessHacker.exe (user, full privileges)
 *         | ^                    | ^
 *         | | SCM API (RPC)      | |
 *         | |                    | |
 *         v |                    | | phsvc API (LPC)
 * services.exe                   | |
 *   *                            | |
 *   |                            | |
 *   |                            | |
 *   |                            v |
 *   ProcessHacker.exe (NT AUTHORITY\SYSTEM)
 *     *
 *     |
 *     |
 *     |
 *     program.exe
 */

#include <phapp.h>

#include <shlwapi.h>
#include <winsta.h>

#include <apiimport.h>
#include <appresolver.h>
#include <actions.h>
#include <lsasup.h>
#include <mapldr.h>
#include <phconsole.h>
#include <phsvc.h>
#include <phsvccl.h>
#include <phsettings.h>
#include <procprv.h>
#include <settings.h>
#include <svcsup.h>
#include <mainwnd.h>

typedef struct _RUNAS_DIALOG_CONTEXT
{
    HWND WindowHandle;
    HWND ProgramComboBoxWindowHandle;
    HWND UserComboBoxWindowHandle;
    HWND TypeComboBoxWindowHandle;
    HWND PasswordEditWindowHandle;
    HWND SessionEditWindowHandle;
    HWND DesktopEditWindowHandle;
    HANDLE ProcessId;
    PPH_STRING CurrentWinStaName;
} RUNAS_DIALOG_CONTEXT, *PRUNAS_DIALOG_CONTEXT;

typedef struct _PH_RUNAS_SESSION_ITEM
{
    ULONG SessionId;
    PPH_STRING SessionName;
} PH_RUNAS_SESSION_ITEM, *PPH_RUNAS_SESSION_ITEM;

typedef struct _PH_RUNAS_DESKTOP_ITEM
{
    PPH_STRING DesktopName;
} PH_RUNAS_DESKTOP_ITEM, *PPH_RUNAS_DESKTOP_ITEM;

INT_PTR CALLBACK PhpRunAsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PhpRunFileWndProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PhRunAsPackageWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

NTSTATUS PhRunAsUpdateDesktop(
    _In_ PSID UserSid,
    _In_opt_ PCWSTR DesktopName
    );

NTSTATUS PhRunAsUpdateWindowStation(
    _In_opt_ PSID UserSid,
    _In_opt_ PSID LogonSid,
    _In_opt_ PCWSTR DesktopName
    );

static NTSTATUS (NTAPI* PhpLsaEnumerateLogonSessions)(
    _Out_ PULONG LogonSessionCount,
    _Out_ PLUID* LogonSessionList
    );
static NTSTATUS (NTAPI* PhpLsaFreeReturnBuffer)(
    _In_ PVOID Buffer
    );

BOOLEAN PhpRunAsEnumerateLogonSessions(
    _Out_ PLUID* SessionList,
    _Out_ PULONG SessionCount
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    NTSTATUS status;

    *SessionList = NULL;
    *SessionCount = 0;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress = PhLoadLibrary(L"secur32.dll");

        if (baseAddress)
        {
            PhpLsaEnumerateLogonSessions = PhGetDllBaseProcedureAddress(baseAddress, "LsaEnumerateLogonSessions", 0);
            PhpLsaFreeReturnBuffer = PhGetDllBaseProcedureAddress(baseAddress, "LsaFreeReturnBuffer", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!PhpLsaEnumerateLogonSessions || !PhpLsaFreeReturnBuffer)
        return FALSE;

    status = PhpLsaEnumerateLogonSessions(SessionCount, SessionList);
    if (!NT_SUCCESS(status) || !*SessionList)
    {
        if (*SessionList)
            PhpLsaFreeReturnBuffer(*SessionList);
        *SessionList = NULL;
        *SessionCount = 0;
        return FALSE;
    }

    return TRUE;
}

BOOLEAN PhpRunAsIsInactiveLogonSid(
    _In_ PSID Sid,
    _In_reads_(SessionCount) PLUID SessionList,
    _In_ ULONG SessionCount
    )
{
    ULONG i;

    if (!SessionList || !PhValidSid(Sid) ||
        *PhSubAuthorityCountSid(Sid) != SECURITY_LOGON_IDS_RID_COUNT ||
        !PhEqualIdentifierAuthoritySid(PhIdentifierAuthoritySid(Sid), &(SID_IDENTIFIER_AUTHORITY)SECURITY_NT_AUTHORITY) ||
        *PhSubAuthoritySid(Sid, 0) != SECURITY_LOGON_IDS_RID)
    {
        return FALSE;
    }

    for (i = 0; i < SessionCount; i++)
    {
        if ((ULONG)SessionList[i].HighPart == *PhSubAuthoritySid(Sid, 1) &&
            SessionList[i].LowPart == *PhSubAuthoritySid(Sid, 2))
        {
            return FALSE;
        }
    }

    return TRUE;
}

//NTSTATUS PhSetDesktopWinStaAccess(
//    _In_ HWND WindowHandle
//    );

BOOLEAN PhRunAsExecuteCommandPrompt(
    _In_ HWND WindowHandle
    );

BOOLEAN PhSplitUserName(
    _In_ PCPH_STRINGREF UserName,
    _Out_opt_ PPH_STRING* DomainPart,
    _Out_opt_ PPH_STRING* UserPart
    );

static CONST PH_KEY_VALUE_PAIR PhpLogonTypePairs[] =
{
    SIP(L"Batch", LOGON32_LOGON_BATCH),
    SIP(L"Interactive", LOGON32_LOGON_INTERACTIVE),
    SIP(L"Network", LOGON32_LOGON_NETWORK),
    SIP(L"New credentials", LOGON32_LOGON_NEW_CREDENTIALS),
    SIP(L"Service", LOGON32_LOGON_SERVICE)
};

static WCHAR RunAsOldServiceName[32] = L"";
static PH_QUEUED_LOCK RunAsOldServiceLock = PH_QUEUED_LOCK_INIT;
static PH_QUEUED_LOCK RunAsDesktopLock = PH_QUEUED_LOCK_INIT;
static PPH_STRING RunAsServiceName;
static SERVICE_STATUS_HANDLE RunAsServiceStatusHandle;
static PHSVC_STOP RunAsServiceStop;

/**
 * Shows the Run As dialog for starting a process as another user.
 *
 * \param ParentWindowHandle Handle to the parent window.
 * \param ProcessId Optional process ID to use for context.
 */
VOID PhShowRunAsDialog(
    _In_ HWND ParentWindowHandle,
    _In_opt_ HANDLE ProcessId
    )
{
    PhDialogBox(
        NtCurrentImageBase(),
        MAKEINTRESOURCE(IDD_RUNAS),
        PhCsForceNoParent ? NULL : ParentWindowHandle,
        PhpRunAsDlgProc,
        ProcessId
        );
}

/**
 * Shows the Run File dialog for starting a new process.
 *
 * \param ParentWindowHandle Handle to the parent window.
 * \return TRUE if a process was started, FALSE otherwise.
 */
BOOLEAN PhShowRunFileDialog(
    _In_ HWND ParentWindowHandle
    )
{
    // Note: Task Manager launches the command prompt instead of RunFileDlg
    // when holding CTRL and selecting the 'Run New Task' menu. (dmex)
    // Todo: The CTRL key is required for the menu hotkey. (GH #1859)
    //if (PhGetKeyState(VK_CONTROL))
    //{
    //    if (PhRunAsExecuteCommandPrompt(ParentWindowHandle))
    //        return TRUE;
    //}

    if (PhDialogBox(
        NtCurrentImageBase(),
        MAKEINTRESOURCE(IDD_RUNFILEDLG),
        ParentWindowHandle,
        PhpRunFileWndProc,
        NULL
        ) == IDOK)
    {
        return TRUE;
    }

    return FALSE;

    // Removed from guisup.c (dmex)
    //BOOL (WINAPI *RunFileDlg_I)(
    //    _In_ HWND hwndOwner,
    //    _In_opt_ HICON hIcon,
    //    _In_opt_ LPCWSTR lpszDirectory,
    //    _In_opt_ LPCWSTR lpszTitle,
    //    _In_opt_ LPCWSTR lpszDescription,
    //    _In_ ULONG uFlags
    //    );
    //PVOID shell32Handle;
    //
    //if (shell32Handle = PhLoadLibrary(L"shell32.dll"))
    //{
    //    if (RunFileDlg_I = PhGetDllBaseProcedureAddress(shell32Handle, NULL, 61))
    //    {
    //        result = !!RunFileDlg_I(
    //            WindowHandle,
    //            WindowIcon,
    //            WorkingDirectory,
    //            WindowTitle,
    //            WindowDescription,
    //            Flags
    //            );
    //    }
    //
    //    PhFreeLibrary(shell32Handle);
    //}
}

/**
 * Shows the Run As Package dialog for starting a packaged app as another user.
 *
 * \param ParentWindowHandle Handle to the parent window.
 */
VOID PhShowRunAsPackageDialog(
    _In_ HWND ParentWindowHandle
    )
{
    PhDialogBox(
        NtCurrentImageBase(),
        MAKEINTRESOURCE(IDD_RUNPACKAGE),
        NULL,
        PhRunAsPackageWndProc,
        PhCsForceNoParent ? NULL : ParentWindowHandle
        );
}

/**
 * Determines if the specified user name is a service account (SYSTEM, LOCAL SERVICE, NETWORK SERVICE).
 *
 * \param UserName The user name to check.
 * \return TRUE if the user is a service account, FALSE otherwise.
 */
BOOLEAN IsServiceAccount(
    _In_ PPH_STRING UserName
    )
{
    BOOLEAN serviceAccount = FALSE;
    PPH_STRING localSystemSidName;
    PPH_STRING localServiceSidName;
    PPH_STRING localNetworkSidName;

    localSystemSidName = PhGetSidFullName((PSID)&PhSeLocalSystemSid, TRUE, NULL);
    localServiceSidName = PhGetSidFullName((PSID)&PhSeLocalServiceSid, TRUE, NULL);
    localNetworkSidName = PhGetSidFullName((PSID)&PhSeNetworkServiceSid, TRUE, NULL);

    if (
        PhEqualString(localSystemSidName, UserName, TRUE) ||
        PhEqualString(localServiceSidName, UserName, TRUE) ||
        PhEqualString(localNetworkSidName, UserName, TRUE)
        )
    {
        serviceAccount = TRUE;
    }

    PhDereferenceObject(localNetworkSidName);
    PhDereferenceObject(localServiceSidName);
    PhDereferenceObject(localSystemSidName);

    return serviceAccount;
}

/**
 * Determines if the specified user name matches the current user.
 *
 * \param UserName The user name to check.
 * \return TRUE if the user is the current user, FALSE otherwise.
 */
BOOLEAN IsCurrentUserAccount(
    _In_ PPH_STRING UserName
    )
{
    PPH_STRING userName;

    if (userName = PhGetTokenUserString(PhGetOwnTokenAttributes().TokenHandle, TRUE))
    {
        if (PhEndsWithString(userName, UserName, TRUE))
        {
            PhDereferenceObject(userName);
            return TRUE;
        }

        PhDereferenceObject(userName);
    }

    return FALSE;
}

/**
 * Gets the current desktop information as a string.
 *
 * \return A string containing the current window station and desktop name.
 */
PPH_STRING PhpGetCurrentDesktopInfo(
    VOID
    )
{
    PPH_STRING desktopInfo = NULL;
    PPH_STRING winstationName = NULL;
    PPH_STRING desktopName = NULL;

    winstationName = PhGetCurrentWindowStationName();
    desktopName = PhGetCurrentThreadDesktopName();

    if (winstationName && desktopName)
    {
        desktopInfo = PhConcatStringRef3(&winstationName->sr, &PhNtPathSeparatorString, &desktopName->sr);
    }

    if (PhIsNullOrEmptyString(desktopInfo))
    {
        PhMoveReference(&desktopInfo, PhCreateStringFromUnicodeString(&NtCurrentPeb()->ProcessParameters->DesktopInfo));
    }

    if (winstationName)
        PhDereferenceObject(winstationName);
    if (desktopName)
        PhDereferenceObject(desktopName);

    return desktopInfo;
}

/**
 * Callback to add recent programs to a combo box.
 *
 * \param Command The command string.
 * \param Context The combo box handle.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_ENUM_MRULIST_CALLBACK)
static BOOLEAN PhpEnumerateRecentProgramsToComboBox(
    _In_ PPH_STRINGREF Command,
    _In_ PVOID Context
    )
{
    ComboBox_AddString(Context, PhGetStringRefZ(Command));
    return TRUE;
}

/**
 * Callback to add account names to a combo box.
 *
 * \param AccountName The account name string.
 * \param Context The combo box handle.
 * \return STATUS_SUCCESS.
 */
_Function_class_(PH_ENUM_ACCOUNT_CALLBACK)
static NTSTATUS PhpEnumerateAccountsToComboBox(
    _In_ PPH_STRINGREF AccountName,
    _In_ PVOID Context
    )
{
    ComboBox_AddString(Context, PhGetStringRefZ(AccountName));
    return STATUS_SUCCESS;
}

/**
 * Adds recent programs to the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpAddProgramsToComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    PhDeleteComboBoxStrings(ComboBoxHandle, TRUE);

    PhEnumerateRecentList(PhpEnumerateRecentProgramsToComboBox, ComboBoxHandle);
}

/**
 * Adds user accounts to the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpAddAccountsToComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    PhDeleteComboBoxStrings(ComboBoxHandle, TRUE);

    ComboBox_AddString(ComboBoxHandle, PH_AUTO_T(PH_STRING, PhGetSidFullName((PSID)&PhSeLocalSystemSid, TRUE, NULL))->Buffer);
    ComboBox_AddString(ComboBoxHandle, PH_AUTO_T(PH_STRING, PhGetSidFullName((PSID)&PhSeLocalServiceSid, TRUE, NULL))->Buffer);
    ComboBox_AddString(ComboBoxHandle, PH_AUTO_T(PH_STRING, PhGetSidFullName((PSID)&PhSeNetworkServiceSid, TRUE, NULL))->Buffer);

    PhEnumerateAccounts(PhpEnumerateAccountsToComboBox, ComboBoxHandle);
}

/**
 * Frees all session items in the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpFreeSessionsComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    PPH_RUNAS_SESSION_ITEM entry;
    INT total;
    INT i;

    if ((total = ComboBox_GetCount(ComboBoxHandle)) == CB_ERR)
        return;

    for (i = 0; i < total; i++)
    {
        entry = (PPH_RUNAS_SESSION_ITEM)ComboBox_GetItemData(ComboBoxHandle, i);

        if (entry->SessionName)
            PhDereferenceObject(entry->SessionName);

        PhFree(entry);
    }

    ComboBox_ResetContent(ComboBoxHandle);
}

/**
 * Adds available sessions to the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpAddSessionsToComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    PSESSIONIDW sessions;
    ULONG numberOfSessions;
    ULONG i;

    PhpFreeSessionsComboBox(ComboBoxHandle);

    if (WinStationEnumerateW(WINSTATION_CURRENT_SERVER, &sessions, &numberOfSessions))
    {
        for (i = 0; i < numberOfSessions; i++)
        {
            PPH_STRING menuString;
            WINSTATIONINFORMATION winStationInfo;

            if (!NT_SUCCESS(PhGetWindowStationSessionInformation(sessions[i].SessionId, &winStationInfo)))
            {
                winStationInfo.Domain[0] = UNICODE_NULL;
                winStationInfo.UserName[0] = UNICODE_NULL;
            }

            if (
                winStationInfo.UserName[0] != UNICODE_NULL &&
                sessions[i].WinStationName[0] != UNICODE_NULL
                )
            {
                SIZE_T formatLength;
                PH_FORMAT format[8];
                WCHAR formatBuffer[0x80];

                // %lu: %s (%s\\%s)
                PhInitFormatU(&format[0], sessions[i].SessionId);
                PhInitFormatS(&format[1], L": ");
                PhInitFormatS(&format[2], sessions[i].WinStationName);
                PhInitFormatS(&format[3], L" (");
                PhInitFormatS(&format[4], winStationInfo.Domain);
                PhInitFormatC(&format[5], L'\\');
                PhInitFormatS(&format[6], winStationInfo.UserName);
                PhInitFormatC(&format[7], L')');

                if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), &formatLength))
                {
                    PH_STRINGREF text;

                    text.Length = formatLength - sizeof(UNICODE_NULL);
                    text.Buffer = formatBuffer;

                    menuString = PhCreateString2(&text);
                }
                else
                {
                    //menuString = PhFormatString(L"%lu: %s (%s\\%s)",
                    //    sessions[i].SessionId,
                    //    sessions[i].WinStationName,
                    //    winStationInfo.Domain,
                    //    winStationInfo.UserName
                    //    );

                    menuString = PhFormat(format, RTL_NUMBER_OF(format), 0);
                }
            }
            else if (winStationInfo.UserName[0] != UNICODE_NULL)
            {
                menuString = PhFormatString(L"%lu: %s\\%s",
                    sessions[i].SessionId,
                    winStationInfo.Domain,
                    winStationInfo.UserName
                    );
            }
            else if (sessions[i].WinStationName[0] != UNICODE_NULL)
            {
                SIZE_T formatLength;
                PH_FORMAT format[3];
                WCHAR formatBuffer[0x80];

                // %lu: %s
                PhInitFormatU(&format[0], sessions[i].SessionId);
                PhInitFormatS(&format[1], L": ");
                PhInitFormatS(&format[2], sessions[i].WinStationName);

                if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), &formatLength))
                {
                    PH_STRINGREF text;

                    text.Length = formatLength - sizeof(UNICODE_NULL);
                    text.Buffer = formatBuffer;

                    menuString = PhCreateString2(&text);
                }
                else
                {
                    //menuString = PhFormatString(L"%lu: %s",
                    //    sessions[i].SessionId,
                    //    sessions[i].WinStationName
                    //    );

                    menuString = PhFormat(format, RTL_NUMBER_OF(format), 0);
                }
            }
            else
            {
                menuString = PhFormatUInt64(sessions[i].SessionId, FALSE);
            }

            {
                PPH_RUNAS_SESSION_ITEM entry;
                INT itemIndex;

                entry = PhAllocate(sizeof(PH_RUNAS_SESSION_ITEM));
                entry->SessionId = sessions[i].SessionId;
                entry->SessionName = menuString;

                if ((itemIndex = ComboBox_AddString(ComboBoxHandle, menuString->Buffer)) != CB_ERR)
                {
                    ComboBox_SetItemData(ComboBoxHandle, itemIndex, entry);
                }
                else
                {
                    PhDereferenceObject(menuString);
                    PhFree(entry);
                }
            }
        }

        WinStationFreeMemory(sessions);
    }
}

typedef struct _RUNAS_DIALOG_DESKTOP_CALLBACK
{
    PPH_LIST DesktopList;
    PPH_STRING WinStaName;
} RUNAS_DIALOG_DESKTOP_CALLBACK, *PRUNAS_DIALOG_DESKTOP_CALLBACK;

/**
 * Callback for EnumDesktops to add desktop names to a list.
 *
 * \param DesktopName The desktop name.
 * \param Context Pointer to RUNAS_DIALOG_DESKTOP_CALLBACK.
 * \return TRUE to continue enumeration.
 */
static BOOL CALLBACK EnumDesktopsCallback(
    _In_ PWSTR DesktopName,
    _In_ LPARAM Context
    )
{
    PRUNAS_DIALOG_DESKTOP_CALLBACK context = (PRUNAS_DIALOG_DESKTOP_CALLBACK)Context;

    PhAddItemList(context->DesktopList, PhConcatStrings(
        3,
        PhGetString(context->WinStaName),
        L"\\",
        DesktopName
        ));

    return TRUE;
}

/**
 * Frees all desktop items in the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpFreeDesktopsComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    PPH_RUNAS_DESKTOP_ITEM entry;
    INT total;
    INT i;

    if ((total = ComboBox_GetCount(ComboBoxHandle)) == CB_ERR)
        return;

    for (i = 0; i < total; i++)
    {
        entry = (PPH_RUNAS_DESKTOP_ITEM)ComboBox_GetItemData(ComboBoxHandle, i);

        if (entry->DesktopName)
            PhDereferenceObject(entry->DesktopName);

        PhFree(entry);
    }

    ComboBox_ResetContent(ComboBoxHandle);
}

/**
 * Adds available desktops to the specified combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
static VOID PhpAddDesktopsToComboBox(
    _In_ HWND ComboBoxHandle
    )
{
    ULONG i;
    RUNAS_DIALOG_DESKTOP_CALLBACK callback;

    PhpFreeDesktopsComboBox(ComboBoxHandle);

    callback.DesktopList = PhCreateList(10);
    callback.WinStaName = PhGetCurrentWindowStationName();

    EnumDesktops(GetProcessWindowStation(), EnumDesktopsCallback, (LPARAM)&callback);

    for (i = 0; i < callback.DesktopList->Count; i++)
    {
        INT itemIndex = ComboBox_AddString(
            ComboBoxHandle,
            PhGetString(callback.DesktopList->Items[i])
            );

        if (itemIndex != CB_ERR)
        {
            PPH_RUNAS_DESKTOP_ITEM entry;

            entry = PhAllocate(sizeof(PH_RUNAS_DESKTOP_ITEM));
            entry->DesktopName = callback.DesktopList->Items[i];

            ComboBox_SetItemData(ComboBoxHandle, itemIndex, entry);
        }
        else
        {
            PhDereferenceObject(callback.DesktopList->Items[i]);
        }
    }

    PhClearReference(&callback.DesktopList);
    PhClearReference(&callback.WinStaName);
}

/**
 * Sets the default program entry in the combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
VOID SetDefaultProgramEntry(
    _In_ HWND ComboBoxHandle
    )
{
    //Edit_SetText(ComboBoxHandle, PhaGetStringSetting(SETTING_RUN_AS_PROGRAM)->Buffer);
    ComboBox_SetCurSel(ComboBoxHandle, 0);
}

/**
 * Sets the default user entry in the combo box.
 *
 * \param Context The run-as dialog context.
 * \param WindowHandle The window handle.
 * \param ComboBoxHandle The combo box handle.
 */
VOID SetDefaultUserEntry(
    _In_ PRUNAS_DIALOG_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HWND ComboBoxHandle
    )
{
    if (!Context->ProcessId)
    {
        PPH_STRING runAsUserName = PhaGetStringSetting(SETTING_RUN_AS_USER_NAME);
        INT runAsUserNameIndex = CB_ERR;

        // Fire the user name changed event so we can fix the logon type.
        if (!PhIsNullOrEmptyString(runAsUserName))
        {
            runAsUserNameIndex = ComboBox_FindString(
                ComboBoxHandle,
                0,
                PhGetString(runAsUserName)
                );
        }

        if (runAsUserNameIndex != CB_ERR)
            ComboBox_SetCurSel(ComboBoxHandle, runAsUserNameIndex);
        else
            ComboBox_SetCurSel(ComboBoxHandle, 0);

        SendMessage(WindowHandle, WM_COMMAND, MAKEWPARAM(IDC_USERNAME, CBN_EDITCHANGE), 0);
    }
    else
    {
        PPH_PROCESS_ITEM processItem;
        HANDLE tokenHandle;
        PPH_STRING userName;

        if (processItem = PhReferenceProcessItem(Context->ProcessId))
        {
            if (processItem->QueryHandle && NT_SUCCESS(PhOpenProcessToken(
                processItem->QueryHandle,
                TOKEN_QUERY,
                &tokenHandle
                )))
            {
                if (userName = PhGetTokenUserString(tokenHandle, TRUE))
                {
                    PhSetWindowText(ComboBoxHandle, userName->Buffer);
                    PhDereferenceObject(userName);
                }

                NtClose(tokenHandle);
            }

            PhDereferenceObject(processItem);
        }

        EnableWindow(Context->UserComboBoxWindowHandle, FALSE);
        EnableWindow(Context->PasswordEditWindowHandle, FALSE);
        EnableWindow(Context->TypeComboBoxWindowHandle, FALSE);
    }
}

/**
 * Sets the default session entry in the combo box.
 *
 * \param ComboBoxHandle The combo box handle.
 */
VOID SetDefaultSessionEntry(
    _In_ HWND ComboBoxHandle
    )
{
    INT sessionCount;
    ULONG currentSessionId = 0;

    if (!NT_SUCCESS(PhGetProcessSessionId(NtCurrentProcess(), &currentSessionId)))
        return;

    if ((sessionCount = ComboBox_GetCount(ComboBoxHandle)) == CB_ERR)
        return;

    for (INT i = 0; i < sessionCount; i++)
    {
        PPH_RUNAS_SESSION_ITEM entry = (PPH_RUNAS_SESSION_ITEM)ComboBox_GetItemData(ComboBoxHandle, i);

        if (entry && entry->SessionId == currentSessionId)
        {
            ComboBox_SetCurSel(ComboBoxHandle, i);
            break;
        }
    }
}

/**
 * Sets the default desktop entry in the combo box.
 *
 * \param Context The run-as dialog context.
 * \param ComboBoxHandle The combo box handle.
 */
VOID SetDefaultDesktopEntry(
    _In_ PRUNAS_DIALOG_CONTEXT Context,
    _In_ HWND ComboBoxHandle
    )
{
    INT sessionCount;
    PPH_STRING desktopName;

    if (!(desktopName = PhpGetCurrentDesktopInfo()))
        return;

    if ((sessionCount = ComboBox_GetCount(ComboBoxHandle)) == CB_ERR)
    {
        PhClearReference(&desktopName);
        return;
    }

    for (INT i = 0; i < sessionCount; i++)
    {
        PPH_RUNAS_DESKTOP_ITEM entry = (PPH_RUNAS_DESKTOP_ITEM)ComboBox_GetItemData(ComboBoxHandle, i);

        if (PhEqualStringRef(&entry->DesktopName->sr, &desktopName->sr, TRUE))
        {
            ComboBox_SetCurSel(ComboBoxHandle, i);
            break;
        }
    }

    PhClearReference(&desktopName);
}

/**
 * Gets the logon ID for the current session.
 *
 * \return The logon ID, or 0 if not available.
 */
ULONG PhRunAsGetLogonId(
    VOID
    )
{
    TOKEN_STATISTICS statistics;

    if (NT_SUCCESS(PhGetTokenStatistics(
        PhGetOwnTokenAttributes().TokenHandle,
        &statistics
        )))
    {
        return statistics.AuthenticationId.LowPart;
    }

    return 0;
}

/**
 * Retrieves the user and logon SIDs for a process.
 *
 * \param ProcessHandle Handle to the process.
 * \param UserSid Receives the user SID.
 * \param LogonSid Receives the logon SID.
 * \return TRUE if both SIDs were found, FALSE otherwise.
 */
_Success_(return)
BOOLEAN PhRunAsGetLogonSid(
    _In_ HANDLE ProcessHandle,
    _Out_ PSID* UserSid,
    _Out_ PSID* LogonSid
    )
{
    PSID userSid = NULL;
    PSID groupSid = NULL;
    HANDLE tokenHandle;
    ULONG sessionId;

    // Use WinStationInformation as a fallback for process types whose tokens may
    // not be accessible. When the token is accessible, TokenUser below is authoritative.
    if (NT_SUCCESS(PhGetProcessSessionId(ProcessHandle, &sessionId)))
    {
        WINSTATIONINFORMATION winStationInfo;

        if (NT_SUCCESS(PhGetWindowStationSessionInformation(sessionId, &winStationInfo)))
        {
            PPH_STRING fullUserName;

            if (winStationInfo.Domain[0] != UNICODE_NULL)
            {
                fullUserName = PhFormatString(L"%s\\%s", winStationInfo.Domain, winStationInfo.UserName);
            }
            else
            {
                fullUserName = PhCreateString(winStationInfo.UserName);
            }

            if (fullUserName)
            {
                PhLookupName(&fullUserName->sr, &userSid, NULL, NULL);
                PhDereferenceObject(fullUserName);
            }
        }
    }

    // Open the process token to obtain the authoritative UserSid and the LogonSid.
    if (NT_SUCCESS(PhOpenProcessToken(
        ProcessHandle,
        TOKEN_QUERY,
        &tokenHandle
        )))
    {
        PTOKEN_GROUPS tokenGroups = NULL;
        PH_TOKEN_USER tokenUser;

        if (NT_SUCCESS(PhGetTokenUser(tokenHandle, &tokenUser)))
        {
            if (userSid)
                PhFree(userSid);

            userSid = PhAllocateCopy(tokenUser.User.Sid, PhLengthSid(tokenUser.User.Sid));
        }

        if (NT_SUCCESS(PhGetTokenGroups(
            tokenHandle,
            &tokenGroups
            )))
        {
            for (ULONG i = 0; i < tokenGroups->GroupCount; i++)
            {
                PSID_AND_ATTRIBUTES group = &tokenGroups->Groups[i];

                if (FlagOn(group->Attributes, SE_GROUP_LOGON_ID))
                {
                    groupSid = PhAllocateCopy(group->Sid, PhLengthSid(group->Sid));
                    break;
                }
            }

            PhFree(tokenGroups);
        }

        NtClose(tokenHandle);
    }

    if (userSid && groupSid)
    {
        *UserSid = userSid;
        *LogonSid = groupSid;
        return TRUE;
    }

    if (userSid)
        PhFree(userSid);
    if (groupSid)
        PhFree(groupSid);
    return FALSE;
}

/**
 * Checks whether the command resolves to an execution alias.
 *
 * \param Command The command string.
 * \return STATUS_NOT_IMPLEMENTED for an alias, or STATUS_NOT_FOUND otherwise.
 */
NTSTATUS PhRunAsExecutionAlias(
    _In_ PPH_STRING Command
    )
{
    NTSTATUS status = STATUS_NOT_FOUND;
    PPH_STRING fullFileName = NULL;
    PPH_STRING commandString = NULL;
    PH_STRINGREF fileName;
    PH_STRINGREF arguments;

    if (!(commandString = PhExpandEnvironmentStrings(&Command->sr)))
        commandString = PhCreateString2(&Command->sr);

    PhParseCommandLineFuzzy(&commandString->sr, &fileName, &arguments, &fullFileName);

    if (PhIsNullOrEmptyString(fullFileName))
    {
        PhMoveReference(&fullFileName, PhCreateString2(&fileName));
    }

    if (!PhIsNullOrEmptyString(fullFileName))
    {
        // CreateProcess ignores PROC_THREAD_ATTRIBUTE_PARENT_PROCESS for execution aliases.
        // Reject them until they can be launched with the intended process token.

        if (PhIsAppExecutionAliasTarget(fullFileName))
        {
            status = STATUS_NOT_IMPLEMENTED;
        }
    }

    PhClearReference(&fullFileName);
    PhClearReference(&commandString);

    return status;
}

/**
 * Executes a command as a child of the specified parent process.
 *
 * \param WindowHandle The window handle for UI context.
 * \param CommandLine The command line to execute.
 * \param ProcessId The parent process ID.
 * \param CreateSuspendedProcess Whether to create the process suspended.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhRunAsExecuteParentCommand(
    _In_ HWND WindowHandle,
    _In_ PCWSTR CommandLine,
    _In_ HANDLE ProcessId,
    _In_ BOOLEAN CreateSuspendedProcess
    )
{
    NTSTATUS status;
    HANDLE processHandle = NULL;
    HANDLE newProcessHandle = NULL;
    STARTUPINFOEX startupInfo = { 0 };
    PPROC_THREAD_ATTRIBUTE_LIST attributeList = NULL;
    PSECURITY_DESCRIPTOR processSecurityDescriptor = NULL;
    PSECURITY_DESCRIPTOR tokenSecurityDescriptor = NULL;
    PVOID environment = NULL;
    HANDLE tokenHandle;
    ULONG flags = 0;

    status = PhOpenProcess(
        &processHandle,
        PROCESS_CREATE_PROCESS | PROCESS_QUERY_LIMITED_INFORMATION | (PhGetOwnTokenAttributes().Elevated ? READ_CONTROL : 0),
        ProcessId
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhInitializeProcThreadAttributeList(&attributeList, 1);

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = PhUpdateProcThreadAttribute(
        attributeList,
        PROC_THREAD_ATTRIBUTE_PARENT_PROCESS,
        &processHandle,
        sizeof(HANDLE)
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    if (PhGetOwnTokenAttributes().Elevated)
    {
        PhGetObjectSecurity(
            processHandle,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
            &processSecurityDescriptor
            );
    }

    if (NT_SUCCESS(PhOpenProcessToken(
        processHandle,
        TOKEN_QUERY | (PhGetOwnTokenAttributes().Elevated ? READ_CONTROL : 0),
        &tokenHandle
        )))
    {
        if (PhGetOwnTokenAttributes().Elevated)
        {
            PhGetObjectSecurity(
                tokenHandle,
                OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                &tokenSecurityDescriptor
                );
        }

        if (NT_SUCCESS(PhCreateEnvironmentBlock(&environment, tokenHandle, FALSE)))
        {
            flags |= PH_CREATE_PROCESS_UNICODE_ENVIRONMENT;
        }

        NtClose(tokenHandle);
    }

    memset(&startupInfo, 0, sizeof(STARTUPINFOEX));
    startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);
    startupInfo.StartupInfo.dwFlags = STARTF_USESHOWWINDOW;
    startupInfo.StartupInfo.wShowWindow = SW_SHOWNORMAL;
    startupInfo.lpAttributeList = attributeList;

    status = PhCreateProcessWin32Ex(
        NULL,
        CommandLine,
        environment,
        NULL,
        &startupInfo,
        PH_CREATE_PROCESS_SUSPENDED | PH_CREATE_PROCESS_NEW_CONSOLE | PH_CREATE_PROCESS_EXTENDED_STARTUPINFO | PH_CREATE_PROCESS_DEFAULT_ERROR_MODE | flags,
        NULL,
        NULL,
        &newProcessHandle,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PROCESS_BASIC_INFORMATION basicInfo;
        PSID userSid, logonSid;

        if (PhRunAsGetLogonSid(newProcessHandle, &userSid, &logonSid))
        {
            PhRunAsUpdateDesktop(logonSid, NULL);
            PhRunAsUpdateWindowStation(NULL, logonSid, NULL);

            PhFree(userSid);
            PhFree(logonSid);
        }

        if (PhGetOwnTokenAttributes().Elevated)
        {
            // Note: This is needed to workaround a severe bug with PROC_THREAD_ATTRIBUTE_PARENT_PROCESS
            // where the process and token security descriptors are created without an ACE for the current user,
            // owned by the wrong user and with a High-IL when the process token is Medium-IL
            // preventing the new process from accessing user/system resources above Low-IL. (dmex)

            if (processSecurityDescriptor)
            {
                PhSetObjectSecurity(
                    newProcessHandle,
                    OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                    processSecurityDescriptor
                    );
            }

            if (tokenSecurityDescriptor && NT_SUCCESS(PhOpenProcessToken(
                newProcessHandle,
                WRITE_DAC | WRITE_OWNER,
                &tokenHandle
                )))
            {
                PhSetObjectSecurity(
                    tokenHandle,
                    OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                    tokenSecurityDescriptor
                    );
                NtClose(tokenHandle);
            }
        }

        if (!CreateSuspendedProcess)
        {
            if (NT_SUCCESS(PhGetProcessBasicInformation(newProcessHandle, &basicInfo)))
            {
                AllowSetForegroundWindow(HandleToUlong(basicInfo.UniqueProcessId));
            }

            PhConsoleSetForeground(newProcessHandle, TRUE);

            PhResumeProcess(newProcessHandle);
        }
    }

CleanupExit:
    if (newProcessHandle)
    {
        NtClose(newProcessHandle);
    }

    if (environment)
    {
        PhDestroyEnvironmentBlock(environment);
    }

    if (tokenSecurityDescriptor)
    {
        PhFree(tokenSecurityDescriptor);
    }

    if (processSecurityDescriptor)
    {
        PhFree(processSecurityDescriptor);
    }

    if (attributeList)
    {
        PhDeleteProcThreadAttributeList(attributeList);
    }

    if (processHandle)
    {
        NtClose(processHandle);
    }

    return status;
}

/**
 * Executes the run-as command using the provided dialog context and process ID.
 *
 * \param Context The run-as dialog context.
 * \param ProcessId The process ID to use for context.
 */
VOID PhRunAsExecuteCommmand(
    _In_ PRUNAS_DIALOG_CONTEXT Context,
    _In_ HANDLE ProcessId
    )
{
    NTSTATUS status;
    BOOLEAN useLinkedToken;
    BOOLEAN createSuspended;
    BOOLEAN createUIAccess;
    BOOLEAN noProfile;
    ULONG currentSessionId = ULONG_MAX;
    ULONG logonType = ULONG_MAX;
    ULONG sessionId = ULONG_MAX;
    PPH_STRING program = NULL;
    PPH_STRING username = NULL;
    PPH_STRING password = NULL;
    PPH_STRING logonTypeString;
    PPH_STRING desktopName = NULL;
    INT selectionIndex = CB_ERR;

    program = PH_AUTO(PhGetWindowText(Context->ProgramComboBoxWindowHandle));
    username = PH_AUTO(PhGetWindowText(Context->UserComboBoxWindowHandle));
    logonTypeString = PH_AUTO(PhGetWindowText(Context->TypeComboBoxWindowHandle));
    useLinkedToken = Button_GetCheck(GetDlgItem(Context->WindowHandle, IDC_TOGGLEELEVATION)) == BST_CHECKED;
    createSuspended = Button_GetCheck(GetDlgItem(Context->WindowHandle, IDC_TOGGLESUSPENDED)) == BST_CHECKED;
    createUIAccess = Button_GetCheck(GetDlgItem(Context->WindowHandle, IDC_TOGGLEUIACCESS)) == BST_CHECKED;
    noProfile = Button_GetCheck(GetDlgItem(Context->WindowHandle, IDC_TOGGLENOPROFILE)) == BST_CHECKED;

    if (PhIsNullOrEmptyString(program))
        return;

    if ((selectionIndex = ComboBox_GetCurSel(Context->SessionEditWindowHandle)) != CB_ERR)
    {
        PPH_RUNAS_SESSION_ITEM sessionEntry;

        if (sessionEntry = (PPH_RUNAS_SESSION_ITEM)ComboBox_GetItemData(Context->SessionEditWindowHandle, selectionIndex))
        {
            sessionId = sessionEntry->SessionId;
        }
    }

    if ((selectionIndex = ComboBox_GetCurSel(Context->DesktopEditWindowHandle)) != CB_ERR)
    {
        PPH_RUNAS_DESKTOP_ITEM desktopEntry;

        if (desktopEntry = (PPH_RUNAS_DESKTOP_ITEM)ComboBox_GetItemData(Context->DesktopEditWindowHandle, selectionIndex))
        {
            desktopName = desktopEntry->DesktopName;
        }
    }

    if (selectionIndex == CB_ERR)
        return;
    if (sessionId == ULONG_MAX)
        return;

    // Fix up the user name if it doesn't have a domain.
    if (PhFindCharInString(username, 0, L'\\') == SIZE_MAX)
    {
        PSID sid;
        PPH_STRING newUserName;

        if (NT_SUCCESS(PhLookupName(&username->sr, &sid, NULL, NULL)))
        {
            if (newUserName = PH_AUTO(PhGetSidFullName(sid, TRUE, NULL)))
                username = newUserName;

            PhFree(sid);
        }
    }

    //if (IsCurrentUserAccount(username))
    //{
    //    status = PhCreateProcessWin32(
    //        NULL,
    //        program->Buffer,
    //        NULL,
    //        NULL,
    //        0,
    //        NULL,
    //        NULL,
    //        NULL
    //        );
    //}

    if (!PhFindIntegerSiKeyValuePairs(
        PhpLogonTypePairs,
        sizeof(PhpLogonTypePairs),
        logonTypeString->Buffer,
        &logonType
        ))
    {
        PhShowStatus(Context->WindowHandle, L"Unable to start the program.", STATUS_INVALID_PARAMETER, 0);
        return;
    }

    if (!IsServiceAccount(username))
    {
        password = PhGetWindowText(Context->PasswordEditWindowHandle);
        PhSetWindowText(Context->PasswordEditWindowHandle, L"");
    }

    PhGetProcessSessionId(NtCurrentProcess(), &currentSessionId);

    if (
        logonType == LOGON32_LOGON_INTERACTIVE &&
        !IsServiceAccount(username) &&
        !ProcessId &&
        sessionId == currentSessionId &&
        !useLinkedToken &&
        !createUIAccess &&
        !noProfile &&
        // The program would be our child and inherit our anti-tamper
        // protection, the service is not protected and starts it instead.
        !PhGetOwnTokenAttributes().TamperProtected
        )
    {
        // We are eligible to load the user profile.
        // This must be done here, not in the service, because
        // we need to be in the target session.

        PH_CREATE_PROCESS_AS_USER_INFO createInfo;
        PPH_STRING domainPart = NULL;
        PPH_STRING userPart = NULL;
        HANDLE newProcessHandle;

        PhSplitUserName(&username->sr, &domainPart, &userPart);

        memset(&createInfo, 0, sizeof(PH_CREATE_PROCESS_AS_USER_INFO));
        createInfo.CommandLine = PhGetString(program);
        createInfo.UserName = PhGetString(userPart);
        createInfo.DomainName = PhGetString(domainPart);
        createInfo.Password = PhGetStringOrEmpty(password);
        createInfo.LogonId = PhRunAsGetLogonId();

        // Whenever we can, try not to set the desktop name; it breaks a lot of things.
        if (!PhIsNullOrEmptyString(desktopName) && !PhEqualString2(desktopName, L"WinSta0\\Default", TRUE))
            createInfo.DesktopName = PhGetString(desktopName);

        status = PhCreateProcessAsUser(
            &createInfo,
            PH_CREATE_PROCESS_DEFAULT_ERROR_MODE | PH_CREATE_PROCESS_SUSPENDED |
            PH_CREATE_PROCESS_AS_USER_WITH_PROFILE | PH_CREATE_PROCESS_AS_USER_SET_LOGON_ID,
            NULL,
            NULL,
            &newProcessHandle,
            NULL
            );

        if (NT_SUCCESS(status))
        {
            PROCESS_BASIC_INFORMATION basicInfo;
            PSID userSid, logonSid;

            if (PhRunAsGetLogonSid(newProcessHandle, &userSid, &logonSid))
            {
                PhRunAsUpdateDesktop(logonSid, PhGetString(desktopName));
                PhRunAsUpdateWindowStation(NULL, logonSid, PhGetString(desktopName));

                PhFree(userSid);
                PhFree(logonSid);
            }

            if (!createSuspended)
            {
                if (NT_SUCCESS(PhGetProcessBasicInformation(newProcessHandle, &basicInfo)))
                {
                    AllowSetForegroundWindow(HandleToUlong(basicInfo.UniqueProcessId));
                }

                PhConsoleSetForeground(newProcessHandle, TRUE);

                PhResumeProcess(newProcessHandle);
            }

            NtClose(newProcessHandle);
        }

        PhClearReference(&domainPart);
        PhClearReference(&userPart);
    }
    else
    {
        if (ProcessId)
        {
            status = PhRunAsExecutionAlias(program);

            if (status == STATUS_NOT_FOUND)
            {
                status = PhRunAsExecuteParentCommand(
                    Context->WindowHandle,
                    PhGetString(program),
                    ProcessId,
                    createSuspended
                    );
            }
        }
        else
        {
            status = PhExecuteRunAsCommand3(
                Context->WindowHandle,
                PhGetString(program),
                PhGetString(username),
                PhGetStringOrEmpty(password),
                logonType,
                ProcessId,
                sessionId,
                PhGetString(desktopName),
                useLinkedToken,
                createSuspended,
                createUIAccess,
                noProfile
                );
        }
    }

    if (password)
    {
        RtlSecureZeroMemory(password->Buffer, password->Length);
        PhDereferenceObject(password);
    }

    if (!NT_SUCCESS(status))
    {
        if (status != STATUS_CANCELLED)
        {
            if (status == STATUS_NOT_IMPLEMENTED)
            {
                PhShowError2(
                    Context->WindowHandle,
                    L"Unable to start the program.",
                    L"%s",
                    L"Unable to start the execution alias with a process token."
                    );
            }
            else
            {
                PhShowStatus(
                    Context->WindowHandle,
                    L"Unable to start the program.",
                    status,
                    0
                    );
            }
        }
    }
    else if (status != STATUS_TIMEOUT)
    {
        PhRecentListAddCommand(&program->sr);
        //PhSetStringSetting2(SETTING_RUN_AS_PROGRAM, &program->sr);
        PhSetStringSetting2(SETTING_RUN_AS_USER_NAME, &username->sr);
        EndDialog(Context->WindowHandle, IDOK);
    }
}

/**
 * RunAs dialog procedure.
 *
 * \param hwndDlg A handle to the dialog box.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return Dialog procedure return value.
 */
INT_PTR CALLBACK PhpRunAsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PRUNAS_DIALOG_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(RUNAS_DIALOG_CONTEXT));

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
            context->WindowHandle = hwndDlg;
            context->ProgramComboBoxWindowHandle = GetDlgItem(hwndDlg, IDC_PROGRAMCOMBO);
            context->SessionEditWindowHandle = GetDlgItem(hwndDlg, IDC_SESSIONCOMBO);
            context->DesktopEditWindowHandle = GetDlgItem(hwndDlg, IDC_DESKTOPCOMBO);
            context->TypeComboBoxWindowHandle = GetDlgItem(hwndDlg, IDC_TYPE);
            context->UserComboBoxWindowHandle = GetDlgItem(hwndDlg, IDC_USERNAME);
            context->PasswordEditWindowHandle = GetDlgItem(hwndDlg, IDC_PASSWORD);
            context->ProcessId = (HANDLE)lParam;

            PhSetApplicationWindowIcon(hwndDlg);

            if (PhValidWindowPlacementFromSetting(SETTING_RUN_AS_WINDOW_POSITION))
                PhLoadWindowPlacementFromSetting(SETTING_RUN_AS_WINDOW_POSITION, NULL, hwndDlg);
            else
                PhCenterWindow(hwndDlg, GetParent(hwndDlg));

            if (PhGetIntegerSetting(SETTING_RUN_AS_ENABLE_AUTO_COMPLETE))
            {
                COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

                if (SendMessage(context->ProgramComboBoxWindowHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)&info))
                {
                    if (SHAutoComplete_Import())
                        SHAutoComplete_Import()(info.hwndItem, SHACF_DEFAULT);
                }
            }

            ComboBox_AddString(context->TypeComboBoxWindowHandle, L"Batch");
            ComboBox_AddString(context->TypeComboBoxWindowHandle, L"Interactive");
            ComboBox_AddString(context->TypeComboBoxWindowHandle, L"Network");
            ComboBox_AddString(context->TypeComboBoxWindowHandle, L"New credentials");
            ComboBox_AddString(context->TypeComboBoxWindowHandle, L"Service");
            PhSelectComboBoxString(context->TypeComboBoxWindowHandle, L"Interactive", FALSE);

            PhpAddProgramsToComboBox(context->ProgramComboBoxWindowHandle);
            PhpAddAccountsToComboBox(context->UserComboBoxWindowHandle);
            PhpAddSessionsToComboBox(context->SessionEditWindowHandle);
            PhpAddDesktopsToComboBox(context->DesktopEditWindowHandle);

            SetDefaultProgramEntry(context->ProgramComboBoxWindowHandle);
            SetDefaultUserEntry(context, hwndDlg, context->UserComboBoxWindowHandle);
            SetDefaultSessionEntry(context->SessionEditWindowHandle);
            SetDefaultDesktopEntry(context, context->DesktopEditWindowHandle);

            PhSetDialogFocus(hwndDlg, context->ProgramComboBoxWindowHandle);
            Edit_SetSel(context->ProgramComboBoxWindowHandle, -1, -1);

            //if (!PhGetOwnTokenAttributes().Elevated)
            //    Button_SetElevationRequiredState(GetDlgItem(hwndDlg, IDOK), TRUE);

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            PhSaveWindowPlacementToSetting(SETTING_RUN_AS_WINDOW_POSITION, NULL, hwndDlg);

            PhpFreeDesktopsComboBox(context->DesktopEditWindowHandle);
            PhpFreeSessionsComboBox(context->SessionEditWindowHandle);
            PhDeleteComboBoxStrings(context->UserComboBoxWindowHandle, FALSE);
            PhDeleteComboBoxStrings(context->ProgramComboBoxWindowHandle, FALSE);

            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
            PhFree(context);
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_CMD(wParam, lParam))
            {
            case CBN_DROPDOWN:
                {
                    if (GET_WM_COMMAND_HWND(wParam, lParam) == context->UserComboBoxWindowHandle)
                    {
                        //PhpAddAccountsToComboBox(context->UserComboBoxWindowHandle);
                    }

                    if (GET_WM_COMMAND_HWND(wParam, lParam) == context->SessionEditWindowHandle)
                    {
                        PhpAddSessionsToComboBox(context->SessionEditWindowHandle);
                        SetDefaultSessionEntry(context->SessionEditWindowHandle);
                    }

                    if (GET_WM_COMMAND_HWND(wParam, lParam) == context->DesktopEditWindowHandle)
                    {
                        PhpAddDesktopsToComboBox(context->DesktopEditWindowHandle);
                        SetDefaultDesktopEntry(context, context->DesktopEditWindowHandle);
                    }
                }
                break;
            }

            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDCANCEL:
                EndDialog(hwndDlg, IDCANCEL);
                break;
            case IDOK:
                PhRunAsExecuteCommmand(context, context->ProcessId);
                break;
            case IDC_BROWSE:
                {
                    static PH_FILETYPE_FILTER filters[] =
                    {
                        { L"Programs (*.exe;*.pif;*.com;*.bat)", L"*.exe;*.pif;*.com;*.bat" },
                        { L"All files (*.*)", L"*.*" }
                    };
                    PVOID fileDialog;

                    fileDialog = PhCreateOpenFileDialog();
                    PhSetFileDialogFilter(fileDialog, filters, sizeof(filters) / sizeof(PH_FILETYPE_FILTER));
                    PhSetFileDialogFileName(fileDialog, PH_AUTO_T(PH_STRING, PhGetWindowText(context->ProgramComboBoxWindowHandle))->Buffer);

                    if (PhShowFileDialog(hwndDlg, fileDialog))
                    {
                        PPH_STRING fileName;

                        fileName = PhGetFileDialogFileName(fileDialog);
                        PhSetWindowText(context->ProgramComboBoxWindowHandle, fileName->Buffer);
                        PhDereferenceObject(fileName);
                    }

                    PhFreeFileDialog(fileDialog);
                }
                break;
            case IDC_USERNAME:
                {
                    PPH_STRING username = NULL;

                    if (!context->ProcessId && GET_WM_COMMAND_CMD(wParam, lParam) == CBN_SELCHANGE)
                    {
                        username = PH_AUTO(PhGetComboBoxString(context->UserComboBoxWindowHandle, INT_ERROR));
                    }
                    else if (!context->ProcessId && (
                        GET_WM_COMMAND_CMD(wParam, lParam) == CBN_EDITCHANGE ||
                        GET_WM_COMMAND_CMD(wParam, lParam) == CBN_CLOSEUP
                        ))
                    {
                        username = PH_AUTO(PhGetWindowText(context->UserComboBoxWindowHandle));
                    }

                    if (username)
                    {
                        if (IsServiceAccount(username))
                        {
                            EnableWindow(context->PasswordEditWindowHandle, FALSE);
                            PhSelectComboBoxString(context->TypeComboBoxWindowHandle, L"Service", FALSE);
                        }
                        else
                        {
                            EnableWindow(context->PasswordEditWindowHandle, TRUE);
                            PhSelectComboBoxString(context->TypeComboBoxWindowHandle, L"Interactive", FALSE);
                        }
                    }
                }
                break;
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

static NTSTATUS PhpRunAsUpdateDesktop(
    _In_ PSID UserSid,
    _In_ PCWSTR DesktopName
    )
{
    NTSTATUS status;
    HDESK desktopHandle;
    PLUID activeLogonSessions = NULL;
    ULONG activeLogonSessionCount = 0;

    PhpRunAsEnumerateLogonSessions(&activeLogonSessions, &activeLogonSessionCount);

    if (desktopHandle = OpenDesktop(
        DesktopName,
        0,
        FALSE,
        READ_CONTROL | WRITE_DAC | DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS
        ))
    {
        ULONG i;
        SECURITY_DESCRIPTOR newSecurityDescriptor;
        PSECURITY_DESCRIPTOR currentSecurityDescriptor = NULL;
        BOOLEAN currentDaclPresent;
        BOOLEAN currentDaclDefaulted;
        PACL currentDacl;
        PACE_HEADER currentAce;
        ULONG newDaclLength;
        PACL newDacl;
        ULONG headerSize;
        ULONG aceSize;

        status = PhGetObjectSecurity(
            desktopHandle,
            DACL_SECURITY_INFORMATION,
            &currentSecurityDescriptor
            );

        if (NT_SUCCESS(status))
        {
            if (!NT_SUCCESS(PhGetDaclSecurityDescriptor(
                currentSecurityDescriptor,
                &currentDaclPresent,
                &currentDacl,
                &currentDaclDefaulted
                )))
            {
                currentDaclPresent = FALSE;
            }

            headerSize = sizeof(ACL);
            aceSize = FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + PhLengthSid(UserSid);

            if (!NT_SUCCESS(status = RtlULongAdd(headerSize, aceSize, &newDaclLength)))
                goto CleanupExit;

            if (currentDaclPresent && currentDacl)
            {
                ULONG existingAclBodySize;

                if (!NT_SUCCESS(status = RtlULongSub(currentDacl->AclSize, sizeof(ACL), &existingAclBodySize)))
                    goto CleanupExit;
                if (!NT_SUCCESS(status = RtlULongAdd(newDaclLength, existingAclBodySize, &newDaclLength)))
                    goto CleanupExit;
            }

            newDacl = PhAllocateStack(newDaclLength);

            if (!newDacl)
            {
                status = STATUS_NO_MEMORY;
                goto CleanupExit;
            }

            RtlZeroMemory(newDacl, newDaclLength);

            if (!NT_SUCCESS(status = PhCreateAcl(newDacl, newDaclLength, ACL_REVISION)))
                goto CleanupExit;

            // Add the existing DACL entries.

            if (currentDaclPresent && currentDacl)
            {
                for (i = 0; i < currentDacl->AceCount; i++)
                {
                    if (NT_SUCCESS(PhGetAce(currentDacl, i, &currentAce)))
                    {
                        if (currentAce->AceType == ACCESS_ALLOWED_ACE_TYPE)
                        {
                            PSID aceSid = (PSID)&((PACCESS_ALLOWED_ACE)currentAce)->SidStart;

                            if (PhpRunAsIsInactiveLogonSid(aceSid, activeLogonSessions, activeLogonSessionCount))
                                continue;

                            if (PhEqualSid(aceSid, UserSid))
                            {
                                if (((PACCESS_ALLOWED_ACE)currentAce)->Mask == DESKTOP_ALL_ACCESS)
                                    continue;
                            }
                        }

                        status = PhAddAce(
                            newDacl,
                            ACL_REVISION,
                            ULONG_MAX,
                            currentAce,
                            currentAce->AceSize
                            );

                        if (!NT_SUCCESS(status))
                            break;
                    }
                }
            }

            // Allow access for the user.

            if (NT_SUCCESS(status))
            {
                status = PhAddAccessAllowedAce(newDacl, ACL_REVISION, DESKTOP_ALL_ACCESS, UserSid);
            }

            // Set the security descriptor of the new token.

            if (NT_SUCCESS(status))
            {
                status = PhCreateSecurityDescriptor(&newSecurityDescriptor, SECURITY_DESCRIPTOR_REVISION);
            }

            if (NT_SUCCESS(status))
            {
                status = PhSetDaclSecurityDescriptor(&newSecurityDescriptor, TRUE, newDacl, FALSE);
            }

            if (NT_SUCCESS(status))
            {
                assert(PhValidSecurityDescriptor(&newSecurityDescriptor));

                status = PhSetObjectSecurity(desktopHandle, DACL_SECURITY_INFORMATION, &newSecurityDescriptor);
            }

            PhFreeStack(newDacl);
        }

    CleanupExit:
        if (currentSecurityDescriptor)
            PhFree(currentSecurityDescriptor);
        CloseDesktop(desktopHandle);
    }
    else
    {
        status = PhGetLastWin32ErrorAsNtStatus();
    }

    if (activeLogonSessions)
        PhpLsaFreeReturnBuffer(activeLogonSessions);

    return status;
}

static NTSTATUS PhpRunAsUpdateWindowStation(
    _In_opt_ PSID UserSid,
    _In_opt_ PSID LogonSid,
    _In_ PCWSTR WindowStationName
    )
{
    NTSTATUS status;
    HWINSTA wsHandle;
    PLUID activeLogonSessions = NULL;
    ULONG activeLogonSessionCount = 0;

    PhpRunAsEnumerateLogonSessions(&activeLogonSessions, &activeLogonSessionCount);

    if (wsHandle = OpenWindowStation(
        WindowStationName,
        FALSE,
        READ_CONTROL | WRITE_DAC
        ))
    {
        ULONG i;
        BOOLEAN currentDaclPresent;
        BOOLEAN currentDaclDefaulted;
        PACL currentDacl;
        PACE_HEADER currentAce;
        ULONG newDaclLength;
        PACL newDacl = NULL;
        SECURITY_DESCRIPTOR newSecurityDescriptor;
        PSECURITY_DESCRIPTOR currentSecurityDescriptor = NULL;

        status = PhGetObjectSecurity(
            wsHandle,
            DACL_SECURITY_INFORMATION,
            &currentSecurityDescriptor
            );

        if (NT_SUCCESS(status))
        {
            if (!NT_SUCCESS(PhGetDaclSecurityDescriptor(
                currentSecurityDescriptor,
                &currentDaclPresent,
                &currentDacl,
                &currentDaclDefaulted
                )))
            {
                currentDaclPresent = FALSE;
            }

            // UserSid contributes 1 ACE; LogonSid contributes 2 ACEs (inherit + direct).
            newDaclLength = sizeof(ACL) +
                (UserSid ? (FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + PhLengthSid(UserSid)) : 0) +
                (LogonSid ? 2 * (FIELD_OFFSET(ACCESS_ALLOWED_ACE, SidStart) + PhLengthSid(LogonSid)) : 0);

            if (currentDaclPresent && currentDacl)
                newDaclLength += currentDacl->AclSize - sizeof(ACL);

            newDacl = PhAllocate(newDaclLength);

            if (!newDacl)
            {
                status = STATUS_NO_MEMORY;
                goto CleanupExit;
            }

            status = PhCreateAcl(newDacl, newDaclLength, ACL_REVISION);

            if (!NT_SUCCESS(status))
                goto CleanupExit;

            // Add the existing DACL entries.

            if (currentDaclPresent && currentDacl)
            {
                for (i = 0; i < currentDacl->AceCount; i++)
                {
                    if (NT_SUCCESS(PhGetAce(currentDacl, i, &currentAce)))
                    {
                        if (currentAce->AceType == ACCESS_ALLOWED_ACE_TYPE)
                        {
                            PSID aceSid = (PSID)&((PACCESS_ALLOWED_ACE)currentAce)->SidStart;

                            if (PhpRunAsIsInactiveLogonSid(aceSid, activeLogonSessions, activeLogonSessionCount))
                                continue;

                            if (UserSid && PhEqualSid(aceSid, UserSid))
                            {
                                if (((PACCESS_ALLOWED_ACE)currentAce)->Mask == (WINSTA_ACCESSCLIPBOARD | WINSTA_ACCESSGLOBALATOMS))
                                    continue;
                            }

                            if (LogonSid && PhEqualSid(aceSid, LogonSid))
                            {
                                if (((PACCESS_ALLOWED_ACE)currentAce)->Mask == WINSTA_ALL_ACCESS ||
                                    ((PACCESS_ALLOWED_ACE)currentAce)->Mask == GENERIC_ALL)
                                    continue;
                            }
                        }

                        status = PhAddAce(
                            newDacl,
                            ACL_REVISION,
                            ULONG_MAX,
                            currentAce,
                            currentAce->AceSize
                            );

                        if (!NT_SUCCESS(status))
                            break;
                    }
                }
            }

            if (NT_SUCCESS(status))
            {
                if (UserSid)
                {
                    PhAddAccessAllowedAce(
                        newDacl,
                        ACL_REVISION,
                        WINSTA_ACCESSCLIPBOARD | WINSTA_ACCESSGLOBALATOMS,
                        UserSid
                        );

                    //PhAddAccessAllowedAce(
                    //    newDacl,
                    //    ACL_REVISION,
                    //    WINSTA_ENUMDESKTOPS | WINSTA_READATTRIBUTES | WINSTA_ACCESSGLOBALATOMS |
                    //    WINSTA_EXITWINDOWS | WINSTA_ENUMERATE | WINSTA_READSCREEN | READ_CONTROL,
                    //    UserSid
                    //    );
                }

                if (LogonSid)
                {
                    PhAddAccessAllowedAceEx(
                        newDacl,
                        ACL_REVISION,
                        OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE | INHERIT_ONLY_ACE,
                        GENERIC_ALL,
                        LogonSid
                        );
                    PhAddAccessAllowedAceEx(
                        newDacl,
                        ACL_REVISION,
                        NO_PROPAGATE_INHERIT_ACE,
                        WINSTA_ALL_ACCESS,
                        LogonSid
                        );
                }

                // Set the security descriptor of the new token.

                status = PhCreateSecurityDescriptor(&newSecurityDescriptor, SECURITY_DESCRIPTOR_REVISION);
            }

            if (NT_SUCCESS(status))
            {
                status = PhSetDaclSecurityDescriptor(&newSecurityDescriptor, TRUE, newDacl, FALSE);
            }

            if (NT_SUCCESS(status))
            {
                assert(PhValidSecurityDescriptor(&newSecurityDescriptor));

                status = PhSetObjectSecurity(wsHandle, DACL_SECURITY_INFORMATION, &newSecurityDescriptor);
            }
        }

    CleanupExit:
        if (newDacl)
            PhFree(newDacl);
        if (currentSecurityDescriptor)
            PhFree(currentSecurityDescriptor);
        CloseWindowStation(wsHandle);
    }
    else
    {
        status = PhGetLastWin32ErrorAsNtStatus();
    }

    if (activeLogonSessions)
        PhpLsaFreeReturnBuffer(activeLogonSessions);

    return status;
}

/**
 * Splits a run-as desktop name into window station and desktop components.
 *
 * \param DesktopName The desktop name, or NULL for the current desktop.
 * \param WindowStationName Receives the window station name.
 * \param DesktopNamePart Receives the desktop name.
 * \return TRUE if both components were obtained, otherwise FALSE.
 */
static BOOLEAN PhpGetRunAsDesktopNames(
    _In_opt_ PCWSTR DesktopName,
    _Out_ PPH_STRING* WindowStationName,
    _Out_ PPH_STRING* DesktopNamePart
    )
{
    PPH_STRING desktopInfo = NULL;
    PH_STRINGREF desktopInfoRef;
    PH_STRINGREF windowStationName;
    PH_STRINGREF desktopNamePart;

    *WindowStationName = NULL;
    *DesktopNamePart = NULL;

    if (DesktopName && DesktopName[0] != UNICODE_NULL)
    {
        PhInitializeStringRefLongHint(&desktopInfoRef, DesktopName);
    }
    else
    {
        if (!(desktopInfo = PhpGetCurrentDesktopInfo()))
            return FALSE;

        desktopInfoRef = desktopInfo->sr;
    }

    if (
        PhSplitStringRefAtChar(&desktopInfoRef, OBJ_NAME_PATH_SEPARATOR, &windowStationName, &desktopNamePart) &&
        windowStationName.Length != 0 &&
        desktopNamePart.Length != 0
        )
    {
        *WindowStationName = PhCreateString2(&windowStationName);
        *DesktopNamePart = PhCreateString2(&desktopNamePart);
    }

    PhClearReference(&desktopInfo);

    return *WindowStationName && *DesktopNamePart;
}

/**
 * Grants a user access to the specified desktop.
 *
 * \param UserSid The user SID to grant access.
 * \param DesktopName The window station and desktop name, or NULL for the current desktop.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhRunAsUpdateDesktop(
    _In_ PSID UserSid,
    _In_opt_ PCWSTR DesktopName
    )
{
    NTSTATUS status;
    PPH_STRING windowStationName = NULL;
    PPH_STRING desktopNamePart = NULL;
    HWINSTA originalWindowStationHandle;
    HWINSTA windowStationHandle = NULL;
    BOOLEAN windowStationChanged = FALSE;

    if (!PhpGetRunAsDesktopNames(DesktopName, &windowStationName, &desktopNamePart))
    {
        status = STATUS_INVALID_PARAMETER;
        goto CleanupExit;
    }

    PhAcquireQueuedLockExclusive(&RunAsDesktopLock);

    originalWindowStationHandle = GetProcessWindowStation();

    if (!originalWindowStationHandle)
    {
        status = PhGetLastWin32ErrorAsNtStatus();
        goto RestoreExit;
    }

    windowStationHandle = OpenWindowStation(
        windowStationName->Buffer,
        FALSE,
        WINSTA_ENUMDESKTOPS | WINSTA_READATTRIBUTES
        );

    if (!windowStationHandle)
    {
        status = PhGetLastWin32ErrorAsNtStatus();
        goto RestoreExit;
    }

    if (!SetProcessWindowStation(windowStationHandle))
    {
        status = PhGetLastWin32ErrorAsNtStatus();
        goto RestoreExit;
    }

    windowStationChanged = TRUE;
    status = PhpRunAsUpdateDesktop(UserSid, desktopNamePart->Buffer);

RestoreExit:
    if (windowStationChanged && !SetProcessWindowStation(originalWindowStationHandle))
        status = PhGetLastWin32ErrorAsNtStatus();

    if (windowStationHandle)
        CloseWindowStation(windowStationHandle);

    PhReleaseQueuedLockExclusive(&RunAsDesktopLock);

CleanupExit:
    PhClearReference(&desktopNamePart);
    PhClearReference(&windowStationName);

    return status;
}

/**
 * Grants user and logon SIDs access to the specified window station.
 *
 * \param UserSid The optional user SID.
 * \param LogonSid The optional logon SID.
 * \param DesktopName The window station and desktop name, or NULL for the current desktop.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhRunAsUpdateWindowStation(
    _In_opt_ PSID UserSid,
    _In_opt_ PSID LogonSid,
    _In_opt_ PCWSTR DesktopName
    )
{
    NTSTATUS status;
    PPH_STRING windowStationName = NULL;
    PPH_STRING desktopNamePart = NULL;

    if (PhpGetRunAsDesktopNames(DesktopName, &windowStationName, &desktopNamePart))
    {
        status = PhpRunAsUpdateWindowStation(UserSid, LogonSid, windowStationName->Buffer);
    }
    else
    {
        status = STATUS_INVALID_PARAMETER;
    }

    PhClearReference(&desktopNamePart);
    PhClearReference(&windowStationName);

    return status;
}

/**
 * Sets the access control lists of the current window station
 * and desktop to allow all access.
 */
//NTSTATUS PhSetDesktopWinStaAccess(
//    _In_ HWND WindowHandle
//    )
//{
//    HWINSTA wsHandle;
//    HDESK desktopHandle;
//    ULONG allocationLength;
//    PSID allAppPackagesSid = PhSeAnyPackageSid();
//    UCHAR securityDescriptorBuffer[SECURITY_DESCRIPTOR_MIN_LENGTH + 0x50];
//    PSECURITY_DESCRIPTOR securityDescriptor;
//    PACL dacl;
//
//    if (!PhStartupParameters.RunAsServiceMode && WindowHandle && PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
//    {
//        if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS_RUNAS) && PhShowMessageOneTime(
//            WindowHandle,
//            TD_YES_BUTTON | TD_NO_BUTTON,
//            TD_WARNING_ICON,
//            L"WARNING: This will grant Everyone access to the current window station and desktop.",
//            L"Are you sure you want to continue?"
//            ) == IDNO)
//        {
//            PhSetIntegerSetting(SETTING_ENABLE_WARNINGS_RUNAS, 0);
//            return STATUS_ACCESS_DENIED;
//        }
//    }
//
//    // TODO: Set security on the correct window station and desktop.
//
//    // We create a DACL that allows everyone to access everything.
//
//    allocationLength = SECURITY_DESCRIPTOR_MIN_LENGTH +
//        (ULONG)sizeof(ACL) +
//        (ULONG)sizeof(ACCESS_ALLOWED_ACE) +
//        PhLengthSid(&PhSeEveryoneSid) +
//        (ULONG)sizeof(ACCESS_ALLOWED_ACE) +
//        PhLengthSid(allAppPackagesSid);
//
//    securityDescriptor = (PSECURITY_DESCRIPTOR)securityDescriptorBuffer;
//    dacl = PTR_ADD_OFFSET(securityDescriptor, SECURITY_DESCRIPTOR_MIN_LENGTH);
//
//    PhCreateSecurityDescriptor(securityDescriptor, SECURITY_DESCRIPTOR_REVISION);
//    PhCreateAcl(dacl, allocationLength - SECURITY_DESCRIPTOR_MIN_LENGTH, ACL_REVISION);
//    PhAddAccessAllowedAce(dacl, ACL_REVISION, GENERIC_ALL, &PhSeEveryoneSid);
//
//    if (WindowsVersion >= WINDOWS_8)
//    {
//        PhAddAccessAllowedAce(dacl, ACL_REVISION, GENERIC_ALL, allAppPackagesSid);
//    }
//
//    PhSetDaclSecurityDescriptor(securityDescriptor, TRUE, dacl, FALSE);
//
//    if (wsHandle = OpenWindowStation(
//        L"WinSta0",
//        FALSE,
//        WRITE_DAC
//        ))
//    {
//        PhSetObjectSecurity(wsHandle, DACL_SECURITY_INFORMATION, securityDescriptor);
//        CloseWindowStation(wsHandle);
//    }
//    else
//    {
//        return PhGetLastWin32ErrorAsNtStatus();
//    }
//
//    if (desktopHandle = OpenDesktop(
//        L"Default",
//        0,
//        FALSE,
//        WRITE_DAC | DESKTOP_READOBJECTS | DESKTOP_WRITEOBJECTS
//        ))
//    {
//        PhSetObjectSecurity(desktopHandle, DACL_SECURITY_INFORMATION, securityDescriptor);
//        CloseDesktop(desktopHandle);
//    }
//    else
//    {
//        return PhGetLastWin32ErrorAsNtStatus();
//    }
//
//#ifdef DEBUG
//    assert(RtlValidSecurityDescriptor(securityDescriptor));
//    assert(allocationLength < sizeof(securityDescriptorBuffer));
//    assert(PhLengthSecurityDescriptor(securityDescriptor) < sizeof(securityDescriptorBuffer));
//#endif
//
//    return STATUS_SUCCESS;
//}

PPH_STRING PhFormatRunAsCommand(
    _In_ PPH_RUNAS_SERVICE_PARAMETERS Parameters
    )
{
    PPH_STRING command;
    PPH_STRING fileName;
    PH_FORMAT format[5];

    if (!(fileName = PhGetApplicationFileNameWin32()))
        return NULL;

    // L"\"%s\" -ras \"%s\""
    PhInitFormatS(&format[0], L"\"");
    PhInitFormatSR(&format[1], fileName->sr);
    PhInitFormatS(&format[2], L"\" -ras \"");
    PhInitFormatS(&format[3], Parameters->ServiceName);
    PhInitFormatS(&format[4], L"\"");

    command = PhFormat(format, RTL_NUMBER_OF(format), 0);

    PhDereferenceObject(fileName);
    return command;
}

/**
 * Executes the run-as service.
 *
 * \param Parameters The run-as parameters.
 * \remarks This function requires administrator-level access.
 */
NTSTATUS PhExecuteRunAsCommand(
    _In_ PPH_RUNAS_SERVICE_PARAMETERS Parameters
    )
{
    NTSTATUS status;
    PPH_STRING commandLine;
    SC_HANDLE serviceHandle;
    PPH_STRING portName;
    UNICODE_STRING portNameUs;
    ULONG attempts;

    if (!(commandLine = PhFormatRunAsCommand(Parameters)))
        return STATUS_UNSUCCESSFUL;

    status = PhCreateService(
        &serviceHandle,
        Parameters->ServiceName,
        Parameters->ServiceName,
        SERVICE_ALL_ACCESS,
        SERVICE_WIN32_OWN_PROCESS,
        SERVICE_DEMAND_START,
        SERVICE_ERROR_IGNORE,
        PhGetString(commandLine),
        L"LocalSystem",
        L""
        );

    PhDereferenceObject(commandLine);

    if (!NT_SUCCESS(status))
        return status;

    PhStartService(serviceHandle, 0, NULL);
    PhDeleteService(serviceHandle);

    portName = PhConcatStrings2(L"\\BaseNamedObjects\\", Parameters->ServiceName);
    PhStringRefToUnicodeString(&portName->sr, &portNameUs);
    attempts = 50;

    // Try to connect several times because the server may take
    // a while to initialize.
    do
    {
        status = PhSvcConnectToServer(&portNameUs, 0);

        if (NT_SUCCESS(status))
            break;

        PhDelayExecution(100);

    } while (--attempts != 0);

    PhDereferenceObject(portName);

    if (NT_SUCCESS(status))
    {
        status = PhSvcCallInvokeRunAsService(Parameters);
        PhSvcDisconnectFromServer();
    }

    PhCloseServiceHandle(serviceHandle);

    return status;
}

/**
 * Starts a program as another user.
 *
 * \param WindowHandle A handle to the parent window.
 * \param CommandLine The command line of the program to start.
 * \param UserName The user to start the program as. The username should be specified as: domain\\name.
 *        This parameter can be NULL if \a ProcessIdWithToken is specified.
 * \param Password The password for the specified user. If there is no password, specify an empty string.
 *        This parameter can be NULL if \a ProcessIdWithToken is specified.
 * \param LogonType The logon type for the specified user. This
 *        parameter can be 0 if \a ProcessIdWithToken is specified.
 * \param ProcessIdWithToken The ID of a process from which to duplicate the token.
 * \param SessionId The ID of the session to run the program under.
 * \param DesktopName The window station and desktop to run the program under.
 * \param UseLinkedToken Uses the linked token if possible.
 * \retval STATUS_CANCELLED The user cancelled the operation.
 * \remarks This function will cause another instance of System Informer to be executed if the current security context
 * does not have sufficient system access. This is done through a UAC elevation prompt.
 */
NTSTATUS PhExecuteRunAsCommand2(
    _In_ HWND WindowHandle,
    _In_ PCWSTR CommandLine,
    _In_opt_ PCWSTR UserName,
    _In_opt_ PCWSTR Password,
    _In_opt_ ULONG LogonType,
    _In_opt_ HANDLE ProcessIdWithToken,
    _In_opt_ ULONG SessionId,
    _In_opt_ PCWSTR DesktopName,
    _In_ BOOLEAN UseLinkedToken
    )
{
    return PhExecuteRunAsCommand3(
        WindowHandle,
        CommandLine,
        UserName,
        Password,
        LogonType,
        ProcessIdWithToken,
        SessionId,
        DesktopName,
        UseLinkedToken,
        FALSE,
        FALSE,
        FALSE
        );
}

NTSTATUS PhExecuteRunAsCommand3(
    _In_ HWND WindowHandle,
    _In_ PCWSTR CommandLine,
    _In_opt_ PCWSTR UserName,
    _In_opt_ PCWSTR Password,
    _In_opt_ ULONG LogonType,
    _In_opt_ HANDLE ProcessIdWithToken,
    _In_opt_ ULONG SessionId,
    _In_opt_ PCWSTR DesktopName,
    _In_ BOOLEAN UseLinkedToken,
    _In_ BOOLEAN CreateSuspendedProcess,
    _In_ BOOLEAN CreateUIAccessProcess,
    _In_ BOOLEAN NoProfile
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    PH_RUNAS_SERVICE_PARAMETERS parameters;
    WCHAR serviceName[32];
    PPH_STRING portName;
    UNICODE_STRING portNameUs;

    memset(&parameters, 0, sizeof(PH_RUNAS_SERVICE_PARAMETERS));
    parameters.ProcessId = HandleToUlong(ProcessIdWithToken);
    parameters.UserName = UserName;
    parameters.Password = Password;
    parameters.LogonType = LogonType;
    parameters.SessionId = SessionId;
    parameters.CommandLine = CommandLine;
    parameters.DesktopName = DesktopName;
    parameters.UseLinkedToken = UseLinkedToken;
    parameters.CreateSuspendedProcess = CreateSuspendedProcess;
    parameters.WindowHandle = WindowHandle;
    parameters.CreateUIAccessProcess = CreateUIAccessProcess;
    parameters.NoProfile = NoProfile;

    // Try to use an existing instance of the service if possible.
    if (RunAsOldServiceName[0] != UNICODE_NULL)
    {
        PhAcquireQueuedLockExclusive(&RunAsOldServiceLock);

        portName = PhConcatStrings2(L"\\BaseNamedObjects\\", RunAsOldServiceName);

        if (!PhStringRefToUnicodeString(&portName->sr, &portNameUs))
        {
            PhDereferenceObject(portName);
            PhReleaseQueuedLockExclusive(&RunAsOldServiceLock);
            return STATUS_NAME_TOO_LONG;
        }

        status = PhSvcConnectToServer(&portNameUs, 0);

        if (NT_SUCCESS(status))
        {
            parameters.ServiceName = RunAsOldServiceName;
            status = PhSvcCallInvokeRunAsService(&parameters);
            PhSvcDisconnectFromServer();

            PhDereferenceObject(portName);
            PhReleaseQueuedLockExclusive(&RunAsOldServiceLock);
            return status;
        }

        PhDereferenceObject(portName);
        PhReleaseQueuedLockExclusive(&RunAsOldServiceLock);
    }

    // An existing instance was not available. Proceed normally.

    memset(serviceName, 0, sizeof(serviceName));
    memcpy(serviceName, L"SystemInformer", 14 * sizeof(WCHAR));
    PhGenerateRandomAlphaString(&serviceName[14], ARRAYSIZE(serviceName) - 14);
    PhAcquireQueuedLockExclusive(&RunAsOldServiceLock);
    memcpy(RunAsOldServiceName, serviceName, sizeof(serviceName) - sizeof(UNICODE_NULL));
    PhReleaseQueuedLockExclusive(&RunAsOldServiceLock);

    parameters.ServiceName = serviceName;

    if (PhGetOwnTokenAttributes().Elevated)
    {
        status = PhExecuteRunAsCommand(&parameters);
    }
    else
    {
        if (PhUiConnectToPhSvc(WindowHandle, FALSE))
        {
            status = PhSvcCallExecuteRunAsCommand(&parameters);
            PhUiDisconnectFromPhSvc();
        }
        else
        {
            status = STATUS_CANCELLED;
        }
    }

    return status;
}

/**
 * Splits a user name into domain and user parts.
 *
 * \param UserName The user name to split.
 * \param DomainPart Receives the domain part (optional).
 * \param UserPart Receives the user part (optional).
 */
BOOLEAN PhSplitUserName(
    _In_ PCPH_STRINGREF UserName,
    _Out_opt_ PPH_STRING *DomainPart,
    _Out_opt_ PPH_STRING *UserPart
    )
{
    PH_STRINGREF domainPart;
    PH_STRINGREF userPart;

    if (PhSplitStringRefAtChar(UserName, OBJ_NAME_PATH_SEPARATOR, &domainPart, &userPart))
    {
        if (DomainPart)
            *DomainPart = PhCreateString2(&domainPart);
        if (UserPart)
            *UserPart = PhCreateString2(&userPart);
    }
    else
    {
        if (DomainPart)
            *DomainPart = NULL;
        if (UserPart)
            *UserPart = PhCreateString2(UserName);
    }

    return TRUE;
}

/**
 * Sets the status of the Run As service.
 *
 * \param State The service state to set.
 */
static VOID SetRunAsServiceStatus(
    _In_ ULONG State
    )
{
    SERVICE_STATUS status;

    memset(&status, 0, sizeof(SERVICE_STATUS));
    status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    status.dwCurrentState = State;
    status.dwControlsAccepted = SERVICE_ACCEPT_STOP;

    SetServiceStatus(RunAsServiceStatusHandle, &status);
}

/**
 * Service control handler for the Run As service.
 *
 * \param dwControl The control code.
 * \param dwEventType The event type.
 * \param lpEventData Event data.
 * \param lpContext Context pointer.
 * \return NO_ERROR or ERROR_CALL_NOT_IMPLEMENTED.
 */
static ULONG WINAPI RunAsServiceHandlerEx(
    _In_ ULONG dwControl,
    _In_ ULONG dwEventType,
    _In_ PVOID lpEventData,
    _In_ PVOID lpContext
    )
{
    switch (dwControl)
    {
    case SERVICE_CONTROL_STOP:
        {
            PhSvcStop(&RunAsServiceStop);
        }
        return NO_ERROR;
    case SERVICE_CONTROL_INTERROGATE:
        return NO_ERROR;
    }

    return ERROR_CALL_NOT_IMPLEMENTED;
}

/**
 * Main entry point for the Run As service.
 *
 * \param dwArgc Argument count.
 * \param lpszArgv Argument vector.
 */
static VOID WINAPI RunAsServiceMain(
    _In_ ULONG dwArgc,
    _In_ PWSTR *lpszArgv
    )
{
    NTSTATUS status;
    PPH_STRING portName;

    memset(&RunAsServiceStop, 0, sizeof(RunAsServiceStop));

    memset(&RunAsServiceStop, 0, sizeof(RunAsServiceStop));
    RunAsServiceStatusHandle = RegisterServiceCtrlHandlerEx(
        RunAsServiceName->Buffer,
        RunAsServiceHandlerEx,
        NULL
        );

    SetRunAsServiceStatus(SERVICE_RUNNING);

    portName = PhConcatStrings2(
        L"\\BaseNamedObjects\\",
        RunAsServiceName->Buffer
        );

    status = PhSvcMain(portName, &RunAsServiceStop);

    SetRunAsServiceStatus(SERVICE_STOPPED);
}

/**
 * Starts the Run As service with the specified service name.
 *
 * \param ServiceName The name of the service to start.
 * \return NTSTATUS status code.
 */
NTSTATUS PhRunAsServiceStart(
    _In_ PPH_STRING ServiceName
    )
{
    const SERVICE_TABLE_ENTRY serviceDispatchTable[] =
    {
        { PhGetString(ServiceName), RunAsServiceMain },
        { NULL, NULL }
    };
    HANDLE tokenHandle;

    // Enable some required privileges.

    if (NT_SUCCESS(PhOpenProcessToken(
        NtCurrentProcess(),
        TOKEN_ADJUST_PRIVILEGES,
        &tokenHandle
        )))
    {
        const LUID_AND_ATTRIBUTES privileges[] =
        {
            { RtlConvertUlongToLuid(SE_ASSIGNPRIMARYTOKEN_PRIVILEGE), SE_PRIVILEGE_ENABLED },
            { RtlConvertUlongToLuid(SE_INCREASE_QUOTA_PRIVILEGE), SE_PRIVILEGE_ENABLED },
            { RtlConvertUlongToLuid(SE_BACKUP_PRIVILEGE), SE_PRIVILEGE_ENABLED },
            { RtlConvertUlongToLuid(SE_RESTORE_PRIVILEGE), SE_PRIVILEGE_ENABLED },
            { RtlConvertUlongToLuid(SE_IMPERSONATE_PRIVILEGE), SE_PRIVILEGE_ENABLED },
        };
        UCHAR privilegesBuffer[FIELD_OFFSET(TOKEN_PRIVILEGES, Privileges) + sizeof(privileges)];
        PTOKEN_PRIVILEGES tokenPrivileges;

        tokenPrivileges = (PTOKEN_PRIVILEGES)privilegesBuffer;
        tokenPrivileges->PrivilegeCount = RTL_NUMBER_OF(privileges);
        memcpy(tokenPrivileges->Privileges, privileges, sizeof(privileges));

        NtAdjustPrivilegesToken(
            tokenHandle,
            FALSE,
            tokenPrivileges,
            0,
            NULL,
            NULL
            );

        NtClose(tokenHandle);
    }

    RunAsServiceName = ServiceName;

    StartServiceCtrlDispatcher(serviceDispatchTable);

    return STATUS_SUCCESS;
}

/**
 * Invokes the Run As service to create a process as another user.
 *
 * \param Parameters The run-as service parameters.
 * \return NTSTATUS status code.
 */
NTSTATUS PhInvokeRunAsService(
    _In_ PPH_RUNAS_SERVICE_PARAMETERS Parameters
    )
{
    NTSTATUS status;
    PPH_STRING domainName;
    PPH_STRING userName;
    PH_CREATE_PROCESS_AS_USER_INFO createInfo;
    HANDLE newProcessHandle = NULL;
    ULONG flags;

    //status = PhSetDesktopWinStaAccess(Parameters->WindowHandle);

    //if (!NT_SUCCESS(status))
    //    return status;

    if (Parameters->UserName)
    {
        PH_STRINGREF userNameSr;

        PhInitializeStringRefLongHint(&userNameSr, Parameters->UserName);

        PhSplitUserName(&userNameSr, &domainName, &userName);
    }
    else
    {
        domainName = NULL;
        userName = NULL;
    }

    memset(&createInfo, 0, sizeof(PH_CREATE_PROCESS_AS_USER_INFO));
    createInfo.ApplicationName = Parameters->FileName;
    createInfo.CommandLine = Parameters->CommandLine;
    createInfo.CurrentDirectory = Parameters->CurrentDirectory;
    createInfo.DomainName = PhGetString(domainName);
    createInfo.UserName = PhGetString(userName);
    createInfo.Password = Parameters->Password;
    createInfo.LogonType = Parameters->LogonType;
    createInfo.SessionId = Parameters->SessionId;
    createInfo.DesktopName = Parameters->DesktopName;

    flags = PH_CREATE_PROCESS_AS_USER_SET_SESSION_ID | PH_CREATE_PROCESS_DEFAULT_ERROR_MODE;

    if (Parameters->ProcessId)
    {
        createInfo.ProcessIdWithToken = UlongToHandle(Parameters->ProcessId);
        flags |= PH_CREATE_PROCESS_AS_USER_USE_PROCESS_TOKEN;
    }

    if (Parameters->UserName)
    {
        createInfo.LogonId = PhRunAsGetLogonId();
        flags |= PH_CREATE_PROCESS_AS_USER_SET_LOGON_ID;
    }

    if (Parameters->UseLinkedToken)
        flags |= PH_CREATE_PROCESS_AS_USER_USE_LINKED_TOKEN;
    //if (Parameters->CreateSuspendedProcess)
    //    flags |= PH_CREATE_PROCESS_SUSPENDED;
    if (Parameters->CreateUIAccessProcess)
        flags |= PH_CREATE_PROCESS_AS_USER_SET_UIACCESS;
    if (!Parameters->NoProfile)
        flags |= PH_CREATE_PROCESS_AS_USER_WITH_PROFILE;

    status = PhCreateProcessAsUser(
        &createInfo,
        flags | PH_CREATE_PROCESS_SUSPENDED,
        NULL,
        NULL,
        &newProcessHandle,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PROCESS_BASIC_INFORMATION basicInfo;
        PSID userSid, logonSid;

        if (PhRunAsGetLogonSid(newProcessHandle, &userSid, &logonSid))
        {
            PhRunAsUpdateDesktop(
                logonSid,
                Parameters->DesktopName && Parameters->DesktopName[0] != UNICODE_NULL ?
                    Parameters->DesktopName : L"WinSta0\\Default"
                );
            PhRunAsUpdateWindowStation(
                NULL,
                logonSid,
                Parameters->DesktopName && Parameters->DesktopName[0] != UNICODE_NULL ?
                    Parameters->DesktopName : L"WinSta0\\Default"
                );

            PhFree(userSid);
            PhFree(logonSid);
        }

        if (!Parameters->CreateSuspendedProcess)
        {
            if (NT_SUCCESS(PhGetProcessBasicInformation(newProcessHandle, &basicInfo)))
            {
                AllowSetForegroundWindow(HandleToUlong(basicInfo.UniqueProcessId));
            }

            PhConsoleSetForeground(newProcessHandle, TRUE);

            PhResumeProcess(newProcessHandle);
        }
    }

    if (newProcessHandle) NtClose(newProcessHandle);
    if (domainName) PhDereferenceObject(domainName);
    if (userName) PhDereferenceObject(userName);

    return status;
}

typedef struct _PHP_RUNFILEDLG
{
    HWND WindowHandle;
    HWND ComboBoxHandle;
    HWND RunAsCheckboxHandle;
    HWND RunAsInstallerCheckboxHandle;
    HIMAGELIST ImageListHandle;
    BOOLEAN RunAsInstallerCheckboxDisabled;
    LONG WindowDpi;
    PH_LAYOUT_MANAGER LayoutManager;
    RECT MinimumSize; // .right is the minimum window width, .bottom is the pinned window height
} PHP_RUNFILEDLG, *PPHP_RUNFILEDLG;

BOOLEAN PhRunAsExecuteCommandPrompt(
    _In_ HWND WindowHandle
    )
{
    NTSTATUS status;
    BOOLEAN elevated;
    PPH_STRING commandFileName;
    PPH_STRING commandDirectory;

    elevated = !!PhGetOwnTokenAttributes().Elevated;
    commandFileName = PhGetSystemDirectoryWin32Z(L"\\cmd.exe");
    commandDirectory = PhGetHomeDrivePath(elevated);

    status = PhShellExecuteEx(
        WindowHandle,
        PhGetString(commandFileName),
        NULL,
        PhGetString(commandDirectory),
        SW_SHOW,
        PH_SHELL_EXECUTE_DEFAULT,
        0,
        NULL
        );

    PhClearReference(&commandDirectory);
    PhClearReference(&commandFileName);

    return NT_SUCCESS(status);
}

NTSTATUS PhRunAsShellExecute(
    _In_ HWND WindowHandle,
    _In_ PWSTR FileName,
    _In_opt_ PWSTR Parameters,
    _In_ BOOLEAN Elevated
    )
{
    NTSTATUS status;
    PPH_STRING parentDirectory;

    parentDirectory = PhGetHomeDrivePath(Elevated);

    if (PhGetOwnTokenAttributes().TamperProtected)
    {
        HRESULT hr;
        PCWSTR operation = NULL;

        status = STATUS_NOT_SUPPORTED;

        if (!Elevated || PhGetOwnTokenAttributes().Elevated)
        {
            status = PhShellExecuteBreakaway(
                FileName,
                Parameters,
                PhGetString(parentDirectory)
                );
        }

        // Documents, folders, URLs and elevation requests only go through the
        // shell, and a shell call from this process makes it the parent.
        if (status == STATUS_NOT_SUPPORTED)
        {
            if (Elevated)
                operation = L"runas";

            hr = PhShellExecuteFromShellProcess(
                FileName,
                Parameters,
                PhGetString(parentDirectory),
                operation,
                SW_SHOW
                );

            status = PhNtStatusFromHResult(hr);
        }
    }
    else
    {
        status = PhShellExecuteEx(
            WindowHandle,
            FileName,
            Parameters,
            PhGetString(parentDirectory),
            SW_SHOW,
            Elevated ? PH_SHELL_EXECUTE_ADMIN : PH_SHELL_EXECUTE_DEFAULT,
            0,
            NULL
            );
    }

    PhClearReference(&parentDirectory);

    return status;
}

/**
 * Runs a file as the interactive user.
 *
 * \param Context The Run File dialog context.
 * \param Command The command string to execute.
 * \return TRUE if successful, FALSE otherwise.
 */
BOOLEAN PhpRunFileAsInteractiveUser(
    _In_ PPHP_RUNFILEDLG Context,
    _In_ PPH_STRING Command
    )
{
    BOOLEAN success = FALSE;
    PPH_STRING executeString = NULL;
    PPH_STRING fileName = NULL;
    PPH_STRING resolvedFileName = NULL;
    PPH_STRING quotedFileName = NULL;
    PH_STRINGREF fileNameRef;
    PH_STRINGREF argumentsRef;

    PhParseCommandLineFuzzy(&Command->sr, &fileNameRef, &argumentsRef, &resolvedFileName);
    if (resolvedFileName)
        fileName = PhReferenceObject(resolvedFileName);
    else if (fileNameRef.Length)
        fileName = PhCreateString2(&fileNameRef);

    if (fileName && !PhDoesFileExistWin32(PhGetString(fileName)))
    {
        PPH_STRING filePathString;

        // The user typed a name without a path so attempt to locate the executable.
        if (filePathString = PhSearchFilePath(PhGetString(fileName), L".exe"))
            PhMoveReference(&fileName, filePathString);
        else
            PhClearReference(&fileName);
    }

    if (fileName)
    {
        static CONST PH_STRINGREF space = PH_STRINGREF_INIT(L" ");

        quotedFileName = PhQuoteCommandLine(&fileName->sr, TRUE);

        if (argumentsRef.Length)
        {
            executeString = PhConcatStringRef3(&quotedFileName->sr, &space, &argumentsRef);
        }
        else
        {
            executeString = PhReferenceObject(quotedFileName);
        }
    }

    if (!PhIsNullOrEmptyString(executeString))
    {
        PPH_STRING parentDirectory = PhGetHomeDrivePath(FALSE);

        if (PhCreateProcessAsInteractiveUser(PhGetString(executeString), PhGetString(parentDirectory)) == S_OK)
        {
            success = TRUE;
        }

        PhClearReference(&parentDirectory);
    }

    PhClearReference(&executeString);
    PhClearReference(&quotedFileName);
    PhClearReference(&resolvedFileName);
    PhClearReference(&fileName);

    return success;
}

/**
 * Runs a program from the Run File dialog.
 *
 * \param Context The Run File dialog context.
 * \param Command The command string to execute.
 * \return NTSTATUS status code.
 */
NTSTATUS PhpRunFileProgram(
    _In_ PPHP_RUNFILEDLG Context,
    _In_ PPH_STRING Command
    )
{
    NTSTATUS status;
    PPH_STRING commandString = NULL;
    PPH_STRING fullFileName = NULL;
    PPH_STRING argumentsString = NULL;
    PH_STRINGREF fileName;
    PH_STRINGREF arguments;
    FILE_BASIC_INFORMATION basicInfo;
    BOOLEAN isDirectory = FALSE;

    if (PhIsNullOrEmptyString(Command))
        return STATUS_UNSUCCESSFUL;

    if (!(commandString = PhExpandEnvironmentStrings(&Command->sr)))
        commandString = PhCreateString2(&Command->sr);

    PhParseCommandLineFuzzy(&commandString->sr, &fileName, &arguments, &fullFileName);

    if (PhIsNullOrEmptyString(fullFileName))
        PhMoveReference(&fullFileName, PhCreateString2(&fileName));

    if (PhIsNullOrEmptyString(fullFileName))
    {
        if (fullFileName)
            PhDereferenceObject(fullFileName);

        PhDereferenceObject(commandString);
        return STATUS_UNSUCCESSFUL;
    }

    if (arguments.Length)
    {
        argumentsString = PhCreateString2(&arguments);
    }

    if (NT_SUCCESS(PhQueryAttributesFileWin32(PhGetString(fullFileName), &basicInfo)))
    {
        isDirectory = !!FlagOn(basicInfo.FileAttributes, FILE_ATTRIBUTE_DIRECTORY);
    }

    if (isDirectory || !PhDoesFileExistWin32(PhGetString(fullFileName)))
    {
        status = PhRunAsShellExecute(
            Context->WindowHandle,
            PhGetString(commandString),
            NULL,
            FALSE
            );
    }
    else if (Button_GetCheck(Context->RunAsCheckboxHandle) == BST_CHECKED ||
        // The Windows run dialog executes programs with elevation when
        // holding the ctrl + shift keys and selecting the OK button. (dmex)
        (!!(GetKeyState(VK_CONTROL) < 0 && !!(GetKeyState(VK_SHIFT) < 0))))
    {
        status = PhRunAsShellExecute(
            Context->WindowHandle,
            PhGetString(fullFileName),
            PhGetString(argumentsString),
            TRUE
            );
    }
    else
    {
        status = PhRunAsShellExecute(
            Context->WindowHandle,
            PhGetString(fullFileName),
            PhGetString(argumentsString),
            FALSE
            );

        if (status == STATUS_ELEVATION_REQUIRED)
        {
            status = PhRunAsShellExecute(
                Context->WindowHandle,
                PhGetString(fullFileName),
                PhGetString(argumentsString),
                TRUE
                );
        }
    }

    if (fullFileName) PhDereferenceObject(fullFileName);
    if (argumentsString) PhDereferenceObject(argumentsString);
    if (commandString) PhDereferenceObject(commandString);

    return status;
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS RunAsCreateProcessThread(
    _In_ PVOID Parameter
    )
{
    PPH_STRING command = Parameter;
    NTSTATUS status;
    PPROC_THREAD_ATTRIBUTE_LIST attributeList = NULL;
    SERVICE_STATUS_PROCESS serviceStatus = { 0 };
    SC_HANDLE serviceHandle = NULL;
    HANDLE processHandle = NULL;
    HANDLE newProcessHandle;
    STARTUPINFOEX startupInfo;
    PPH_STRING commandLine = NULL;
    PPH_STRING fullFileName = NULL;
    PPH_STRING quotedFileName = NULL;
    PH_STRINGREF fileName;
    PH_STRINGREF arguments;

    PhParseCommandLineFuzzy(&command->sr, &fileName, &arguments, &fullFileName);
    if (!fullFileName && fileName.Length)
        fullFileName = PhCreateString2(&fileName);
    if (!fullFileName || !PhDoesFileExistWin32(fullFileName->Buffer))
    {
        status = STATUS_OBJECT_NAME_NOT_FOUND;
        goto CleanupExit;
    }

    quotedFileName = PhQuoteCommandLine(&fullFileName->sr, TRUE);
    if (arguments.Length)
    {
        static CONST PH_STRINGREF space = PH_STRINGREF_INIT(L" ");
        commandLine = PhConcatStringRef3(&quotedFileName->sr, &space, &arguments);
    }
    else
    {
        commandLine = PhReferenceObject(quotedFileName);
    }

    if (!NT_SUCCESS(status = PhOpenService(&serviceHandle, SERVICE_QUERY_STATUS | SERVICE_START, L"TrustedInstaller")))
        goto CleanupExit;

    if (!NT_SUCCESS(status = PhQueryServiceStatus(serviceHandle, &serviceStatus)))
        goto CleanupExit;

    if (serviceStatus.dwCurrentState == SERVICE_RUNNING)
    {
        status = STATUS_SUCCESS;
    }
    else
    {
        ULONG attempts = 10;

        PhStartService(serviceHandle, 0, NULL);

        do
        {
            status = PhQueryServiceStatus(serviceHandle, &serviceStatus);

            if (NT_SUCCESS(status))
            {
                if (serviceStatus.dwCurrentState == SERVICE_RUNNING)
                {
                    status = STATUS_SUCCESS;
                    break;
                }
            }

            PhDelayExecution(1000);

        } while (--attempts != 0);

        if (NT_SUCCESS(status) && serviceStatus.dwCurrentState != SERVICE_RUNNING)
            status = STATUS_UNSUCCESSFUL;
    }

    if (!NT_SUCCESS(status))
    {
        status = STATUS_SERVICES_FAILED_AUTOSTART;
        goto CleanupExit;
    }

    if (!NT_SUCCESS(status = PhOpenProcess(&processHandle, PROCESS_CREATE_PROCESS, UlongToHandle(serviceStatus.dwProcessId))))
        goto CleanupExit;

    if (!NT_SUCCESS(status = PhInitializeProcThreadAttributeList(&attributeList, 1)))
        goto CleanupExit;

    status = PhUpdateProcThreadAttribute(
        attributeList,
        PROC_THREAD_ATTRIBUTE_PARENT_PROCESS,
        &processHandle,
        sizeof(HANDLE)
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    memset(&startupInfo, 0, sizeof(STARTUPINFOEX));
    startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);
    startupInfo.StartupInfo.dwFlags = STARTF_USESHOWWINDOW;
    startupInfo.StartupInfo.wShowWindow = SW_SHOWNORMAL;
    startupInfo.lpAttributeList = attributeList;

    status = PhCreateProcessWin32Ex(
        PhGetString(fullFileName),
        PhGetString(commandLine),
        NULL,
        NULL,
        &startupInfo,
        PH_CREATE_PROCESS_NEW_CONSOLE | PH_CREATE_PROCESS_EXTENDED_STARTUPINFO | PH_CREATE_PROCESS_DEFAULT_ERROR_MODE,
        NULL,
        NULL,
        &newProcessHandle,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PROCESS_BASIC_INFORMATION basicInfo;

        if (NT_SUCCESS(PhGetProcessBasicInformation(newProcessHandle, &basicInfo)))
        {
            AllowSetForegroundWindow(HandleToUlong(basicInfo.UniqueProcessId));
        }

        PhConsoleSetForeground(newProcessHandle, TRUE);
        NtClose(newProcessHandle);
    }

CleanupExit:

    PhClearReference(&quotedFileName);
    PhClearReference(&fullFileName);

    if (processHandle)
        NtClose(processHandle);

    if (serviceHandle)
        PhCloseServiceHandle(serviceHandle);

    if (attributeList)
    {
        PhDeleteProcThreadAttributeList(attributeList);
    }

    if (commandLine)
    {
        PhDereferenceObject(commandLine);
    }

    if (command)
    {
        PhDereferenceObject(command);
    }

    return status;
}

/**
 * Sets the image list for the Run File dialog.
 *
 * \param Context The Run File dialog context.
 */
static VOID PhpRunFileSetImageList(
    _Inout_ PPHP_RUNFILEDLG Context
    )
{
    if (Context->ImageListHandle)
    {
        PhImageListDestroy(Context->ImageListHandle);
        Context->ImageListHandle = NULL;
    }

    Context->ImageListHandle = PhImageListCreate(
        PhGetSystemMetrics(SM_CXSMICON, Context->WindowDpi),
        PhGetSystemMetrics(SM_CYSMICON, Context->WindowDpi),
        ILC_MASK | ILC_COLOR32,
        1, 1
        );

    if (Context->ImageListHandle)
    {
        HBITMAP shieldBitmap;

        if (shieldBitmap = PhGetShieldBitmap(Context->WindowDpi, PhGetSystemMetrics(SM_CXSMICON, Context->WindowDpi), PhGetSystemMetrics(SM_CYSMICON, Context->WindowDpi)))
        {
            PhImageListAddBitmap(Context->ImageListHandle, shieldBitmap, NULL);
            DeleteBitmap(shieldBitmap);
        }
    }
}

/**
 * Dialog procedure for the Run File dialog.
 *
 * \param hwndDlg Handle to the dialog window.
 * \param uMsg The message.
 * \param wParam Message parameter.
 * \param lParam Message parameter.
 * \return INT_PTR result.
 */
/**
 * Recalculates the minimum width and the pinned height of the run file dialog.
 *
 * \param Context The run file dialog context.
 *
 * \remarks The dialog is resizable in width only, so the height is pinned to the height of the
 * dialog template at the current DPI. The values are window extents, for WM_GETMINMAXINFO.
 */
static VOID PhpRunFileUpdateMinimumSize(
    _Inout_ PPHP_RUNFILEDLG Context
    )
{
    RECT rect;
    RECT windowRect;
    RECT clientRect;

    rect.left = 0;
    rect.top = 0;
    rect.right = 235; // IDD_RUNFILEDLG template width
    rect.bottom = 105; // IDD_RUNFILEDLG template height
    MapDialogRect(Context->WindowHandle, &rect);

    // MapDialogRect returns client extents, so add the non-client extents. (dmex)

    if (PhGetWindowRect(Context->WindowHandle, &windowRect) &&
        PhGetClientRect(Context->WindowHandle, &clientRect))
    {
        rect.right += (windowRect.right - windowRect.left) - (clientRect.right - clientRect.left);
        rect.bottom += (windowRect.bottom - windowRect.top) - (clientRect.bottom - clientRect.top);
    }

    Context->MinimumSize = rect;
    Context->MinimumSize.left = 0;
    Context->MinimumSize.top = 0;
}

INT_PTR CALLBACK PhpRunFileWndProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_RUNFILEDLG context = NULL;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PHP_RUNFILEDLG));
        PhSetDialogContext(hwndDlg, context);
    }
    else
    {
        context = PhGetDialogContext(hwndDlg);
    }

    if (!context)
        return FALSE;

    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            context->WindowHandle = hwndDlg;
            context->ComboBoxHandle = GetDlgItem(hwndDlg, IDC_PROGRAMCOMBO);
            context->RunAsCheckboxHandle = GetDlgItem(hwndDlg, IDC_TOGGLEELEVATION);
            context->RunAsInstallerCheckboxHandle = GetDlgItem(hwndDlg, IDC_TRUSTEDINSTALLER);
            context->WindowDpi = PhGetWindowDpi(hwndDlg);

            PhSetApplicationWindowIconEx(hwndDlg, context->WindowDpi);
            PhSetStaticWindowIcon(GetDlgItem(hwndDlg, IDC_FILEICON), context->WindowDpi);

            PhpAddProgramsToComboBox(context->ComboBoxHandle);
            ComboBox_SetCurSel(context->ComboBoxHandle, 0);

            if (PhGetIntegerSetting(SETTING_RUN_AS_ENABLE_AUTO_COMPLETE))
            {
                COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

                if (SendMessage(context->ComboBoxHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)& info))
                {
                    if (SHAutoComplete_Import() && info.hwndItem)
                        SHAutoComplete_Import()(info.hwndItem, SHACF_DEFAULT);
                }
            }

            Button_SetCheck(context->RunAsCheckboxHandle, PhGetIntegerSetting(SETTING_RUN_FILE_DLG_STATE) ? TRUE : FALSE);

            if (!PhGetOwnTokenAttributes().Elevated)
            {
                Button_Enable(context->RunAsInstallerCheckboxHandle, FALSE);
                context->RunAsInstallerCheckboxDisabled = TRUE;

                PhpRunFileSetImageList(context);
            }

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            // The statics and the custom drawn checkboxes don't repaint themselves when they're
            // resized, so force the invalidate. (dmex)
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_MESSAGE), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT | PH_LAYOUT_FORCE_INVALIDATE);
            PhAddLayoutItem(&context->LayoutManager, context->ComboBoxHandle, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->RunAsCheckboxHandle, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT | PH_LAYOUT_FORCE_INVALIDATE);
            PhAddLayoutItem(&context->LayoutManager, context->RunAsInstallerCheckboxHandle, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT | PH_LAYOUT_FORCE_INVALIDATE);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDOK), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDCANCEL), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_BROWSE), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);

            PhpRunFileUpdateMinimumSize(context);

            // The dialog is resizable in width only, so restore the width and discard the
            // persisted height. SetWindowPos ignores the WM_GETMINMAXINFO track sizes, so the
            // height has to be pinned here. (dmex)

            if (PhLoadWindowPlacementFromSetting(NULL, SETTING_RUN_FILE_DLG_SIZE, hwndDlg))
            {
                RECT windowRect;

                if (PhGetWindowRect(hwndDlg, &windowRect))
                {
                    LONG width = windowRect.right - windowRect.left;

                    if (width < context->MinimumSize.right)
                        width = context->MinimumSize.right;

                    SetWindowPos(
                        hwndDlg,
                        NULL,
                        0,
                        0,
                        width,
                        context->MinimumSize.bottom,
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
                        );
                }

                PhCenterWindow(hwndDlg, GetParent(hwndDlg));
            }

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            PhRemoveDialogContext(hwndDlg);

            PhSetIntegerSetting(SETTING_RUN_FILE_DLG_STATE, Button_GetCheck(context->RunAsCheckboxHandle) == BST_CHECKED);
            PhSaveWindowPlacementToSetting(NULL, SETTING_RUN_FILE_DLG_SIZE, hwndDlg);

            PhDeleteLayoutManager(&context->LayoutManager);

            PhImageListDestroy(context->ImageListHandle);

            PhDestroyWindowIcon(hwndDlg);
            PhDeleteStaticWindowIcon(GetDlgItem(hwndDlg, IDC_FILEICON));

            PhFree(context);
        }
        break;
    case WM_DPICHANGED:
        {
            context->WindowDpi = PhGetWindowDpi(hwndDlg);

            PhSetApplicationWindowIconEx(hwndDlg, context->WindowDpi);
            PhSetStaticWindowIcon(GetDlgItem(hwndDlg, IDC_FILEICON), context->WindowDpi);

            PhpRunFileSetImageList(context);

            PhLayoutManagerUpdate(&context->LayoutManager, context->WindowDpi);
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_GETMINMAXINFO:
        {
            PMINMAXINFO minMaxInfo = (PMINMAXINFO)lParam;

            // Recalculate here so the constraints stay correct after a DPI change. (dmex)
            PhpRunFileUpdateMinimumSize(context);

            minMaxInfo->ptMinTrackSize.x = context->MinimumSize.right;

            // Equal minimum and maximum track heights pin the height, making the top, bottom
            // and corner sizing borders inert. (dmex)
            minMaxInfo->ptMinTrackSize.y = context->MinimumSize.bottom;
            minMaxInfo->ptMaxTrackSize.y = context->MinimumSize.bottom;
        }
        break;
    case WM_CTLCOLORSTATIC:
        {
            HDC hdc = (HDC)wParam;

            if (PhEnableThemeSupport)
                break;

            SetBkMode(hdc, TRANSPARENT);

            return (INT_PTR)PhGetStockBrush(WHITE_BRUSH);
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDCANCEL:
                EndDialog(hwndDlg, IDCANCEL);
                break;
            case IDOK:
                {
                    NTSTATUS status;
                    PPH_STRING commandString;

                    if (commandString = PhGetWindowText(context->ComboBoxHandle))
                    {
                        if (Button_GetCheck(context->RunAsInstallerCheckboxHandle) == BST_CHECKED)
                        {
                            PhReferenceObject(commandString);
                            status = PhCreateThread2(RunAsCreateProcessThread, commandString);
                            if (!NT_SUCCESS(status))
                                PhDereferenceObject(commandString);
                        }
                        else
                        {
                            status = PhpRunFileProgram(context, commandString);
                        }

                        if (NT_SUCCESS(status))
                        {
                            PhRecentListAddCommand(&commandString->sr);

                            EndDialog(hwndDlg, IDOK);
                        }
                        else
                        {
                            if (!(NT_NTWIN32(status) && WIN32_FROM_NTSTATUS(status) == ERROR_CANCELLED))
                            {
                                PhShowStatus(hwndDlg, L"Unable to execute the command.", status, 0);
                            }
                        }

                        PhDereferenceObject(commandString);
                    }
                }
                break;
            case IDC_BROWSE:
                {
                    PH_FILETYPE_FILTER filters[] =
                    {
                        { L"Executable files (*.exe;*.pif;*.com;*.bat;*.cmd)", L"*.exe;*.pif;*.com;*.bat;*.cmd" },
                        { L"All files (*.*)", L"*.*" }
                    };
                    PVOID fileDialog = PhCreateOpenFileDialog();

                    PhSetFileDialogFilter(fileDialog, filters, RTL_NUMBER_OF(filters));

                    if (PhShowFileDialog(hwndDlg, fileDialog))
                    {
                        PPH_STRING fileName;

                        if (fileName = PhGetFileDialogFileName(fileDialog))
                        {
                            ComboBox_SetText(context->ComboBoxHandle, PhGetString(fileName));
                            PhDereferenceObject(fileName);
                        }
                    }

                    PhFreeFileDialog(fileDialog);
                }
                break;
            case IDC_TRUSTEDINSTALLER:
                {
                    EnableWindow(context->RunAsCheckboxHandle, Button_GetCheck(context->RunAsInstallerCheckboxHandle) == BST_UNCHECKED);
                }
                break;
            }
        }
        break;
    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT clientRect;
            RECT clipRect;

            if (!PhGetClientRect(hwndDlg, &clientRect))
                break;

            if (GetClipBox(hdc, &clipRect) <= NULLREGION)
            {
                SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, TRUE);
                return TRUE;
            }

            SetBkMode(hdc, TRANSPARENT);

            clientRect.bottom -= PhScaleToDisplay(60, context->WindowDpi);
            PhFillRectClipped(hdc, &clientRect, &clipRect, PhEnableThemeSupport ? PhThemeWindowBackgroundBrush : (HBRUSH)(COLOR_WINDOW + 1));

            clientRect.top = clientRect.bottom;
            clientRect.bottom = clientRect.top + PhScaleToDisplay(60, context->WindowDpi);
            PhFillRectClipped(hdc, &clientRect, &clipRect, PhEnableThemeSupport ? PhThemeWindowBackgroundBrush : (HBRUSH)(COLOR_3DFACE + 1));

            SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, TRUE);
        }
        return TRUE;
    case WM_NOTIFY:
        {
            LPNMHDR data = (LPNMHDR)lParam;

            if (data->hwndFrom != context->RunAsInstallerCheckboxHandle || !context->RunAsInstallerCheckboxDisabled)
                break;

            switch (data->code)
            {
            case NM_CUSTOMDRAW:
                {
                    LPNMCUSTOMDRAW customDraw = (LPNMCUSTOMDRAW)lParam;
                    WCHAR className[MAX_PATH];

                    if (!NT_SUCCESS(PhGetClassName(customDraw->hdr.hwndFrom, className, RTL_NUMBER_OF(className), NULL)))
                        className[0] = UNICODE_NULL;

                    if (PhEqualStringZ(className, L"Button", FALSE))
                    {
                        ULONG buttonStyle = PhGetWindowStyle(customDraw->hdr.hwndFrom);

                        if ((buttonStyle & BS_TYPEMASK) == BS_CHECKBOX || (buttonStyle & BS_TYPEMASK) == BS_AUTOCHECKBOX)
                        {
                            switch (customDraw->dwDrawStage)
                            {
                            case CDDS_PREPAINT:
                                {
                                    PPH_STRING buttonText;
                                    LONG width;

                                    SetTextColor(customDraw->hdc, RGB(0, 0, 0));
                                    SetDCBrushColor(customDraw->hdc, RGB(0xff, 0xff, 0xff));
                                    FillRect(customDraw->hdc, &customDraw->rc, PhGetStockBrush(DC_BRUSH));

                                    if (buttonText = PhGetWindowText(customDraw->hdr.hwndFrom))
                                    {
                                        width = PhGetSystemMetrics(SM_CXSMICON, context->WindowDpi);

                                        customDraw->rc.left += width;
                                        DrawText(
                                            customDraw->hdc,
                                            buttonText->Buffer,
                                            (UINT)buttonText->Length / sizeof(WCHAR),
                                            &customDraw->rc,
                                            DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_HIDEPREFIX
                                            );
                                        customDraw->rc.left -= width;

                                        PhDereferenceObject(buttonText);
                                    }

                                    PhImageListDrawIcon(
                                        context->ImageListHandle,
                                        0,
                                        customDraw->hdc,
                                        customDraw->rc.left,
                                        customDraw->rc.top + 1, // offset
                                        ILD_TRANSPARENT,
                                        FALSE
                                        );

                                    SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, CDRF_SKIPDEFAULT);
                                    return TRUE;
                                }
                                break;
                            }

                            SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, CDRF_DODEFAULT);
                            return TRUE;
                        }
                    }
                }
                break;
            }
        }
        break;
    }

    return FALSE;
}
