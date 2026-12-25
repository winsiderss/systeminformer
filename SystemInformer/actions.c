/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2017-2026
 *
 */

/*
 * These are a set of consistent functions which will perform actions on objects such as processes,
 * threads and services, while displaying any necessary prompts and error messages. Automatic
 * elevation can also easily be added if necessary.
 */

#include <phapp.h>
#include <phplug.h>
#include <actions.h>

#include <kphuser.h>
#include <ksisup.h>
#include <mapldr.h>
#include <secwmi.h>
#include <settings.h>
#include <phsettings.h>
#include <svcsup.h>

#include <apiimport.h>
#include <appresolver.h>
#include <bcd.h>
#include <emenu.h>
#include <hndlprv.h>
#include <memprv.h>
#include <modprv.h>
#include <netprv.h>
#include <phconsole.h>
#include <phnative.h>
#include <phsvccl.h>
#include <procprv.h>
#include <srvprv.h>
#include <thrdprv.h>

#include <winsta.h>

static volatile LONG PhSvcReferenceCount = 0;
static PH_PHSVC_MODE PhSvcCurrentMode;
static PH_QUEUED_LOCK PhSvcStartLock = PH_QUEUED_LOCK_INIT;

/**
 * Callback used by elevation Task Dialogs to mark the primary action button
 * as requiring elevation when the dialog is constructed.
 *
 * \param WindowHandle The handle to the task dialog window.
 * \param Notification The Task Dialog notification code (e.g. TDN_DIALOG_CONSTRUCTED).
 * \param wParam Notification-specific word parameter.
 * \param lParam Notification-specific long parameter.
 * \param Context Callback context (passed through lpCallbackData).
 * \return HRESULT S_OK.
 */
HRESULT CALLBACK PhpElevateActionCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT Notification,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    switch (Notification)
    {
    case TDN_DIALOG_CONSTRUCTED:
        SendMessage(WindowHandle, TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE, IDYES, TRUE);
        break;
    }

    return S_OK;
}

/**
 * Display a Task Dialog asking the user to continue with an elevated action.
 *
 * \param WindowHandle Parent window for the dialog.
 * \param Message Main instruction text describing the operation requiring elevation.
 * \param Context Optional callback context passed to the dialog callback.
 * \param Button Receives the ID of the button pressed by the user when the dialog returns.
 * \return BOOLEAN TRUE if the dialog was shown and a button value was returned, FALSE otherwise.
 */
_Success_(return)
BOOLEAN PhpShowElevatePrompt(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Message,
    _In_opt_ PVOID Context,
    _Out_ PLONG Button
    )
{
    TASKDIALOGCONFIG config;
    CONST TASKDIALOG_BUTTON buttons[1] =
    {
        { IDYES, L"Continue"}
    };
    LONG button;

    // Currently the error dialog box is similar to the one displayed
    // when you try to label a drive in Windows Explorer. It's much better
    // than the clunky dialog in PH 1.x.

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.hwndParent = WindowHandle;
    config.hInstance = NtCurrentImageBase();
    config.dwFlags = IsWindowVisible(WindowHandle) ? TDF_POSITION_RELATIVE_TO_WINDOW : 0;
    config.pszWindowTitle = PhApplicationName;
    config.pszMainIcon = TD_ERROR_ICON;
    config.pszMainInstruction = PhaConcatStrings2(Message, L".")->Buffer;
    config.pszContent = L"You will need to provide administrator permission. "
        L"Click Continue to complete this operation.";
    config.dwCommonButtons = TDCBF_CANCEL_BUTTON;

    config.cButtons = 1;
    config.pButtons = buttons;
    config.nDefaultButton = IDYES;

    config.pfCallback = PhpElevateActionCallbackProc;
    config.lpCallbackData = (LONG_PTR)Context;

    if (PhShowTaskDialog(
        &config,
        &button,
        NULL,
        NULL
        ))
    {
        *Button = button;
        return TRUE;
    }
    else
    {
        return FALSE;
    }
}

/**
 * Shows an error, prompts for elevation, and executes a command.
 *
 * \param WindowHandle The window to display user interface components on.
 * \param Connected A variable which receives TRUE if the elevated
 * action succeeded or FALSE if the action failed.
 * \return TRUE if the user was prompted for elevation, otherwise
 * FALSE, in which case you need to show your own error message.
 */
_Success_(return)
BOOLEAN PhpElevationLevelAndConnectToPhSvc(
    _In_ HWND WindowHandle,
    _Out_ PBOOLEAN Connected
    )
{
    PH_ACTION_ELEVATION_LEVEL elevationLevel;

    *Connected = FALSE;

    if (PhGetOwnTokenAttributes().Elevated)
        return FALSE;

    elevationLevel = PhGetIntegerSetting(SETTING_ELEVATION_LEVEL);

    if (elevationLevel == NeverElevateAction)
        return FALSE;

    // Try to connect now so we can avoid prompting the user.
    if (PhUiConnectToPhSvc(WindowHandle, TRUE))
    {
        *Connected = TRUE;
        return TRUE;
    }

    if (
        elevationLevel == PromptElevateAction ||
        elevationLevel == AlwaysElevateAction
        )
    {
        *Connected = PhUiConnectToPhSvc(WindowHandle, FALSE);
        return TRUE;
    }

    return FALSE;
}

/**
 * Shows an error, prompts for elevation, and connects to phsvc.
 *
 * \param WindowHandle The window to display user interface components on.
 * \param Message A message describing the operation that failed.
 * \param Status A NTSTATUS value.
 * \param Connected A variable which receives TRUE if the user
 * elevated the action and phsvc was started, or FALSE if the user
 * cancelled elevation. If the value is TRUE, you need to
 * perform any necessary phsvc calls and use PhUiDisconnectFromPhSvc()
 * to disconnect from phsvc.
 * \param Cancelled A variable which receives TRUE if the user cancelled
 * the action and phsvc was started.
 *
 * \return TRUE if the user was prompted for elevation, otherwise
 * FALSE, in which case you need to show your own error message.
 */
BOOLEAN PhpShowErrorAndConnectToPhSvc(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Message,
    _In_ NTSTATUS Status,
    _Out_ PBOOLEAN Connected,
    _Out_ PBOOLEAN Cancelled
    )
{
    PH_ACTION_ELEVATION_LEVEL elevationLevel;
    LONG button = IDNO;

    *Connected = FALSE;
    *Cancelled = FALSE;

    if (!(Status == STATUS_ACCESS_DENIED || Status == STATUS_PRIVILEGE_NOT_HELD))
        return FALSE;

    if (PhGetOwnTokenAttributes().Elevated)
        return FALSE;

    elevationLevel = PhGetIntegerSetting(SETTING_ELEVATION_LEVEL);

    if (elevationLevel == NeverElevateAction)
        return FALSE;

    // Try to connect now so we can avoid prompting the user.
    if (PhUiConnectToPhSvc(WindowHandle, TRUE))
    {
        *Connected = TRUE;
        return TRUE;
    }

    if (elevationLevel == PromptElevateAction)
    {
        if (!PhpShowElevatePrompt(WindowHandle, Message, NULL, &button))
            return FALSE;
    }

    if (elevationLevel == AlwaysElevateAction || button == IDYES)
    {
        *Connected = PhUiConnectToPhSvc(WindowHandle, FALSE);
        return TRUE;
    }

    if (button == IDCANCEL)
    {
        *Cancelled = TRUE;
    }

    return FALSE;
}

/**
 * Connects to phsvc.
 *
 * \param WindowHandle The window to display user interface components on.
 * \param ConnectOnly TRUE to only try to connect to phsvc, otherwise
 * FALSE to try to elevate and start phsvc if the initial connection
 * attempt failed.
 */
BOOLEAN PhUiConnectToPhSvc(
    _In_opt_ HWND WindowHandle,
    _In_ BOOLEAN ConnectOnly
    )
{
    return PhUiConnectToPhSvcEx(WindowHandle, ElevatedPhSvcMode, ConnectOnly);
}

/**
 * Get the LPC/ALPC port name for the phsvc instance corresponding to the requested mode.
 *
 * \param Mode The phsvc mode for which the port name is required.
 * \param PortName Receives the UNICODE_STRING for the port name.
 * \note Raises STATUS_INVALID_PARAMETER for unknown modes.
 */
VOID PhpGetPhSvcPortName(
    _In_ PH_PHSVC_MODE Mode,
    _Out_ PUNICODE_STRING PortName
    )
{
    switch (Mode)
    {
    case ElevatedPhSvcMode:
        if (!PhIsExecutingInWow64())
            RtlInitUnicodeString(PortName, PHSVC_PORT_NAME);
        else
            RtlInitUnicodeString(PortName, PHSVC_WOW64_PORT_NAME);
        break;
    case Wow64PhSvcMode:
        RtlInitUnicodeString(PortName, PHSVC_WOW64_PORT_NAME);
        break;
    default:
        PhRaiseStatus(STATUS_INVALID_PARAMETER);
        break;
    }
}

/**
 * Attempt to start the phsvc helper process for the specified mode.
 *
 * \param WindowHandle Optional parent window for elevation UI created by ShellExecute.
 * \param Mode The phsvc mode to start (ElevatedPhSvcMode or Wow64PhSvcMode).
 * \return BOOLEAN TRUE on success (an attempt to start phsvc was made and succeeded), FALSE otherwise.
 */
NTSTATUS PhpStartPhSvcProcess(
    _In_opt_ HWND WindowHandle,
    _In_ PH_PHSVC_MODE Mode
    )
{
    switch (Mode)
    {
    case ElevatedPhSvcMode:
        {
            NTSTATUS status;

            status = PhShellProcessHacker(
                WindowHandle,
                L"-phsvc",
                SW_HIDE,
                PH_SHELL_EXECUTE_ADMIN,
                0,
                0,
                NULL
                );

            if (NT_SUCCESS(status))
                return status;
        }
        break;
    case Wow64PhSvcMode:
        {
            static CONST PH_STRINGREF relativeFileNames[] =
            {
                PH_STRINGREF_INIT(L"\\x86\\"),
#ifdef DEBUG
                PH_STRINGREF_INIT(L"\\..\\Debug32\\"),
                PH_STRINGREF_INIT(L"\\..\\Release32\\")
#endif
            };
            ULONG i;
            NTSTATUS status;
            PPH_STRING applicationDirectory;
            PPH_STRING applicationFileName;

            if (!(applicationDirectory = PhGetApplicationDirectoryWin32()))
                return STATUS_INSUFFICIENT_RESOURCES;
            if (!(applicationFileName = PhGetApplicationFileNameWin32()))
                return STATUS_INSUFFICIENT_RESOURCES;

            PhMoveReference(&applicationFileName, PhGetBaseName(applicationFileName));

            for (i = 0; i < RTL_NUMBER_OF(relativeFileNames); i++)
            {
                PPH_STRING fileName;
                PPH_STRING fileFullPath;

                fileName = PhConcatStringRef3(
                    &applicationDirectory->sr,
                    &relativeFileNames[i],
                    &applicationFileName->sr
                    );

                if (NT_SUCCESS(PhGetFullPath(PhGetString(fileName), &fileFullPath, NULL)))
                {
                    PhMoveReference(&fileName, fileFullPath);
                }

                if (PhDoesFileExistWin32(PhGetString(fileName)))
                {
                    status = PhShellProcessHackerEx(
                        WindowHandle,
                        PhGetString(fileName),
                        L"-phsvc",
                        SW_HIDE,
                        PH_SHELL_EXECUTE_DEFAULT,
                        0,
                        0,
                        NULL
                        );

                    if (NT_SUCCESS(status))
                    {
                        PhDereferenceObject(fileName);
                        PhDereferenceObject(applicationFileName);
                        PhDereferenceObject(applicationDirectory);
                        return status;
                    }
                }

                PhDereferenceObject(fileName);
            }

            PhDereferenceObject(applicationFileName);
            PhDereferenceObject(applicationDirectory);
        }
        break;
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Connects to phsvc.
 *
 * \param WindowHandle The window to display user interface components on.
 * \param Mode The type of phsvc instance to connect to.
 * \param ConnectOnly TRUE to only try to connect to phsvc, otherwise
 * FALSE to try to elevate and start phsvc if the initial connection
 * attempt failed.
 */
BOOLEAN PhUiConnectToPhSvcEx(
    _In_opt_ HWND WindowHandle,
    _In_ PH_PHSVC_MODE Mode,
    _In_ BOOLEAN ConnectOnly
    )
{
    NTSTATUS status;
    BOOLEAN started;
    UNICODE_STRING portName;

    if (_InterlockedIncrementNoZero(&PhSvcReferenceCount))
    {
        if (PhSvcCurrentMode == Mode)
        {
            started = TRUE;
        }
        else
        {
            _InterlockedDecrement(&PhSvcReferenceCount);
            started = FALSE;
        }
    }
    else
    {
        PhAcquireQueuedLockExclusive(&PhSvcStartLock);

        if (_InterlockedCompareExchange(&PhSvcReferenceCount, 0, 0) == 0)
        {
            started = FALSE;
            PhpGetPhSvcPortName(Mode, &portName);

            // Try to connect first, then start the server if we failed.
            status = PhSvcConnectToServer(&portName, 0);

            if (NT_SUCCESS(status))
            {
                started = TRUE;
                PhSvcCurrentMode = Mode;
                _InterlockedIncrement(&PhSvcReferenceCount);
            }
            else if (!ConnectOnly)
            {
                // Prompt for elevation, and then try to connect to the server.

                status = PhpStartPhSvcProcess(WindowHandle, Mode);

                if (NT_SUCCESS(status))
                {
                    ULONG attempts = 10;

                    started = TRUE;

                    // Try to connect several times because the server may take
                    // a while to initialize.
                    do
                    {
                        status = PhSvcConnectToServer(&portName, 0);

                        if (NT_SUCCESS(status))
                            break;

                        PhDelayExecution(1000);

                    } while (--attempts != 0);

                    // Increment the reference count even if we failed.
                    // We don't want to prompt the user again.

                    PhSvcCurrentMode = Mode;
                    _InterlockedIncrement(&PhSvcReferenceCount);
                }
            }
        }
        else
        {
            if (PhSvcCurrentMode == Mode)
            {
                started = TRUE;
                _InterlockedIncrement(&PhSvcReferenceCount);
            }
            else
            {
                started = FALSE;
            }
        }

        PhReleaseQueuedLockExclusive(&PhSvcStartLock);
    }

    return started;
}

/**
 * Disconnects from phsvc.
 */
VOID PhUiDisconnectFromPhSvc(
    VOID
    )
{
    PhAcquireQueuedLockExclusive(&PhSvcStartLock);

    if (_InterlockedDecrement(&PhSvcReferenceCount) == 0)
    {
        PhSvcDisconnectFromServer();
    }

    PhReleaseQueuedLockExclusive(&PhSvcStartLock);
}

/**
 * Locks the current workstation.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \return BOOLEAN TRUE on success, FALSE on failure (and an error UI is shown).
 */
BOOLEAN PhUiLockComputer(
    _In_ HWND WindowHandle
    )
{
    if (LockWorkStation())
        return TRUE;
    else
        PhShowStatus(WindowHandle, L"Unable to lock the computer.", 0, PhGetLastError());

    return FALSE;
}

/**
 * Log the current user off.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \return BOOLEAN TRUE on success, FALSE on failure (and an error UI is shown).
 */
BOOLEAN PhUiLogoffComputer(
    _In_ HWND WindowHandle
    )
{
    if (ExitWindowsEx(EWX_LOGOFF, 0))
        return TRUE;
    else
        PhShowStatus(WindowHandle, L"Unable to log off the computer.", 0, PhGetLastError());

    return FALSE;
}

/**
 * Put the system into sleep (standby) state.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \return BOOLEAN TRUE on success, FALSE on failure (and an error UI is shown).
 */
BOOLEAN PhUiSleepComputer(
    _In_ HWND WindowHandle
    )
{
    NTSTATUS status;

    if (NT_SUCCESS(status = NtInitiatePowerAction(
        PowerActionSleep,
        PowerSystemSleeping1,
        0,
        FALSE
        )))
        return TRUE;
    else
        PhShowStatus(WindowHandle, L"Unable to sleep the computer.", status, 0);

    return FALSE;
}

/**
 * Put the system into hibernate state.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \return BOOLEAN TRUE on success, FALSE on failure (and an error UI is shown).
 */
BOOLEAN PhUiHibernateComputer(
    _In_ HWND WindowHandle
    )
{
    NTSTATUS status;

    if (NT_SUCCESS(status = NtInitiatePowerAction(
        PowerActionHibernate,
        PowerSystemSleeping1,
        0,
        FALSE
        )))
        return TRUE;
    else
        PhShowStatus(WindowHandle, L"Unable to hibernate the computer.", status, 0);

    return FALSE;
}

/**
 * Restart the computer using the specified power action type.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Action The type of restart to perform (PH_POWERACTION_TYPE_*).
 * \param Flags Additional flags passed to PhInitiateShutdown for Win32 restart.
 * \return BOOLEAN TRUE if the restart action was initiated, FALSE otherwise.
 */
BOOLEAN PhUiRestartComputer(
    _In_ HWND WindowHandle,
    _In_ PH_POWERACTION_TYPE Action,
    _In_ ULONG Flags
    )
{
    switch (Action)
    {
    case PH_POWERACTION_TYPE_WIN32:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                ULONG status = PhInitiateShutdown(PH_SHUTDOWN_RESTART | Flags);

                if (status == ERROR_SUCCESS)
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to restart the computer.", 0, status);

                //if (ExitWindowsEx(EWX_REBOOT | EWX_BOOTOPTIONS, 0))
                //    return TRUE;
                //else
                //    PhShowStatus(WindowHandle, L"Unable to restart the computer.", 0, GetLastError());
            }
        }
        break;
    case PH_POWERACTION_TYPE_NATIVE:
        {
            PPH_STRING messageText;

            messageText = PhaFormatString(
                L"This option %s %s in a disorderly manner and may cause file corruption or system instability.",
                L"performs a hard",
                L"restart");

            // Ignore the EnableWarnings preference and always show the warning prompt. (dmex)
            if (PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer",
                messageText->Buffer,
                TRUE
                ))
            {
                NTSTATUS status;

                status = NtShutdownSystem(ShutdownReboot);

                if (NT_SUCCESS(status))
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to restart the computer.", status, 0);
            }
        }
        break;
    case PH_POWERACTION_TYPE_CRITICAL:
        {
            PPH_STRING messageText;

            messageText = PhaFormatString(
                L"This option %s %s in an disorderly manner and may cause corrupted files or instability in the system.",
                L"forces a critical",
                L"restart");

            // Ignore the EnableWarnings preference and always show the warning prompt. (dmex)
            if (PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer",
                messageText->Buffer,
                TRUE
                ))
            {
                NTSTATUS status;

                status = NtSetSystemPowerState(
                    PowerActionShutdownReset,
                    PowerSystemShutdown,
                    POWER_ACTION_CRITICAL
                    );
                //status = NtInitiatePowerAction(
                //    PowerActionShutdownReset,
                //    PowerSystemShutdown,
                //    POWER_ACTION_CRITICAL,
                //    FALSE
                //    );

                if (NT_SUCCESS(status))
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to restart the computer.", status, 0);
            }
        }
        break;
    case PH_POWERACTION_TYPE_ADVANCEDBOOT:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                NTSTATUS status;

                status = PhBcdSetAdvancedOptionsOneTime(
                    TRUE
                    );

                if (NT_SUCCESS(status))
                {
                    status = PhInitiateShutdown(PH_SHUTDOWN_RESTART);

                    if (status == ERROR_SUCCESS)
                        return TRUE;

                    PhShowStatus(WindowHandle, L"Unable to configure the advanced boot options.", 0, status);
                }
                else
                {
                    PhShowStatus(WindowHandle, L"Unable to configure the advanced boot options.", status, 0);
                }
            }
        }
        break;
    case PH_POWERACTION_TYPE_FIRMWAREBOOT:
        {
            if (!PhGetOwnTokenAttributes().Elevated)
            {
                PhShowMessage2(
                    WindowHandle,
                    TD_OK_BUTTON,
                    TD_ERROR_ICON,
                    L"Unable to restart to firmware options.",
                    L"Make sure System Informer is running with administrative privileges."
                    );
                break;
            }

            if (!NT_SUCCESS(PhAdjustPrivilege(NULL, SE_SYSTEM_ENVIRONMENT_PRIVILEGE, TRUE)))
            {
                PhShowMessage2(
                    WindowHandle,
                    TD_OK_BUTTON,
                    TD_ERROR_ICON,
                    L"Unable to restart to firmware options.",
                    L"Make sure System Informer is running with administrative privileges."
                    );
                break;
            }

            if (!PhIsFirmwareSupported())
            {
                PhShowMessage2(
                    WindowHandle,
                    TD_OK_BUTTON,
                    TD_ERROR_ICON,
                    L"Unable to restart to firmware options.",
                    L"This machine does not have UEFI support."
                    );
                break;
            }

            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                NTSTATUS status;

                status = PhSetSystemEnvironmentBootToFirmware();

                if (NT_SUCCESS(status))
                {
                    status = PhInitiateShutdown(PH_SHUTDOWN_RESTART);

                    if (status == ERROR_SUCCESS)
                        return TRUE;

                    PhShowStatus(WindowHandle, L"Unable to restart the computer.", 0, status);
                }
                else
                {
                    PhShowStatus(WindowHandle, L"Unable to restart the computer.", status, 0);
                }
            }
        }
        break;
    case PH_POWERACTION_TYPE_UPDATE:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"update and restart",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                ULONG status = PhInitiateShutdown(PH_SHUTDOWN_RESTART | PH_SHUTDOWN_INSTALL_UPDATES);

                if (status == ERROR_SUCCESS)
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to restart the computer.", 0, status);
            }
        }
        break;
    case PH_POWERACTION_TYPE_WDOSCAN:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"restart",
                L"the computer for Windows Defender Offline Scan",
                NULL,
                FALSE
                ))
            {
                HRESULT status = PhRestartDefenderOfflineScan();

                if (status == S_OK)
                    return TRUE;

                if (HRESULT_FACILITY(status) == FACILITY_WIN32 && HRESULT_SEVERITY(status) == SEVERITY_ERROR)
                {
                    PhShowStatus(WindowHandle, L"Unable to restart the computer.", 0, HRESULT_CODE(status));
                }
                else
                {
                    PhShowStatus(WindowHandle, L"Unable to restart the computer.", STATUS_UNSUCCESSFUL, 0);
                }
            }
        }
        break;
    }

    return FALSE;
}

/**
 * Shutdown the computer using the specified power action type.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Action The type of shutdown to perform (PH_POWERACTION_TYPE_*).
 * \param Flags Additional flags passed to PhInitiateShutdown for Win32 shutdown.
 * \return BOOLEAN TRUE if the shutdown action was initiated, FALSE otherwise.
 */
BOOLEAN PhUiShutdownComputer(
    _In_ HWND WindowHandle,
    _In_ PH_POWERACTION_TYPE Action,
    _In_ ULONG Flags
    )
{
    switch (Action)
    {
    case PH_POWERACTION_TYPE_WIN32:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"shut down",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                ULONG status = PhInitiateShutdown(PH_SHUTDOWN_POWEROFF | Flags);

                if (status == ERROR_SUCCESS)
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to shut down the computer.", 0, status);

                //if (ExitWindowsEx(EWX_POWEROFF | EWX_HYBRID_SHUTDOWN, 0))
                //    return TRUE;
                //else if (ExitWindowsEx(EWX_SHUTDOWN | EWX_HYBRID_SHUTDOWN, 0))
                //    return TRUE;
                //else
                //    PhShowStatus(WindowHandle, L"Unable to shut down the computer.", 0, GetLastError());
            }
        }
        break;
    case PH_POWERACTION_TYPE_NATIVE:
        {
            PPH_STRING messageText;

            messageText = PhaFormatString(
                L"This option %s %s in an disorderly manner and may cause corrupted files or instability in the system.",
                L"performs a hard",
                L"shut down");

            // Ignore the EnableWarnings preference and always show the warning prompt. (dmex)
            if (PhShowConfirmMessage(
                WindowHandle,
                L"shut down",
                L"the computer",
                messageText->Buffer,
                TRUE
                ))
            {
                NTSTATUS status;

                status = NtShutdownSystem(ShutdownPowerOff);

                if (NT_SUCCESS(status))
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to shut down the computer.", status, 0);
            }
        }
        break;
    case PH_POWERACTION_TYPE_CRITICAL:
        {
            PPH_STRING messageText;

            messageText = PhaFormatString(
                L"This option %s %s in an disorderly manner and may cause corrupted files or instability in the system.",
                L"forces a critical",
                L"shut down");

            // Ignore the EnableWarnings preference and always show the warning prompt. (dmex)
            if (PhShowConfirmMessage(
                WindowHandle,
                L"shut down",
                L"the computer",
                messageText->Buffer,
                TRUE
                ))
            {
                NTSTATUS status;

                status = NtSetSystemPowerState(
                    PowerActionShutdownOff,
                    PowerSystemShutdown,
                    POWER_ACTION_CRITICAL
                    );
                //status = NtInitiatePowerAction(
                //    PowerActionShutdownReset,
                //    PowerSystemShutdown,
                //    POWER_ACTION_CRITICAL,
                //    FALSE
                //    );

                if (NT_SUCCESS(status))
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to shut down the computer.", status, 0);
            }
        }
        break;
    case PH_POWERACTION_TYPE_UPDATE:
        {
            if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"update and shutdown",
                L"the computer",
                NULL,
                FALSE
                ))
            {
                ULONG status = PhInitiateShutdown(PH_SHUTDOWN_POWEROFF | PH_SHUTDOWN_INSTALL_UPDATES);

                if (status == ERROR_SUCCESS)
                    return TRUE;

                PhShowStatus(WindowHandle, L"Unable to shut down the computer.", 0, status);
            }
        }
        break;
    }

    return FALSE;
}

/**
 * Build a dynamic menu listing boot applications (one-time boot entries).
 *
 * \param DelayLoadMenu If TRUE, the function will create a placeholder menu item
 * and delay enumerating boot applications until the menu is opened.
 * \return PVOID A menu item object (owner-managed); may be disabled if the caller lacks privileges.
 */
PVOID PhUiCreateComputerBootDeviceMenu(
    _In_ BOOLEAN DelayLoadMenu
    )
{
    PPH_EMENU_ITEM menuItem;
    PPH_LIST bootApplicationList;

    menuItem = PhCreateEMenuItem(PH_EMENU_DISABLED, ID_COMPUTER_RESTARTBOOTDEVICE, L"Restart to boot application", NULL, NULL);

    if (!PhGetOwnTokenAttributes().Elevated)
        return menuItem;

    if (!DelayLoadMenu)
    {
        BOOLEAN bootEnumerateAllObjects = !!PhGetIntegerSetting(SETTING_ENABLE_BOOT_OBJECTS_ENUMERATE);

        if (bootApplicationList = PhBcdQueryBootApplicationList(bootEnumerateAllObjects))
        {
            for (ULONG i = 0; i < bootApplicationList->Count; i++)
            {
                PPH_BCD_OBJECT_LIST entry = bootApplicationList->Items[i];
                PPH_EMENU_ITEM menuItemNew;

                menuItemNew = PhCreateEMenuItem(
                    PH_EMENU_TEXT_OWNED,
                    ID_COMPUTER_RESTARTBOOTDEVICE,
                    PhAllocateCopy(entry->ObjectName->Buffer, entry->ObjectName->Length + sizeof(UNICODE_NULL)),
                    NULL,
                    UlongToPtr(i)
                    );

                PhInsertEMenuItem(menuItem, menuItemNew, ULONG_MAX);
            }

            if (bootApplicationList->Count)
                PhSetEnabledEMenuItem(menuItem, TRUE);

            PhBcdDestroyBootApplicationList(bootApplicationList);
        }
    }

    return menuItem;
}

/**
 * Build a dynamic menu listing firmware boot applications (UEFI).
 *
 * \param DelayLoadMenu If TRUE, the function will create a placeholder menu item
 * and delay enumerating firmware applications until the menu is opened.
 * \return PVOID A menu item object (owner-managed); may be disabled if the caller lacks privileges.
 */
PVOID PhUiCreateComputerFirmwareDeviceMenu(
    _In_ BOOLEAN DelayLoadMenu
    )
{
    PPH_EMENU_ITEM menuItem;
    PPH_LIST firmwareApplicationList;

    menuItem = PhCreateEMenuItem(PH_EMENU_DISABLED, ID_COMPUTER_RESTARTFWDEVICE, L"Restart to firmware application", NULL, NULL);

    if (!PhGetOwnTokenAttributes().Elevated)
        return menuItem;

    if (!DelayLoadMenu)
    {
        if (firmwareApplicationList = PhBcdQueryFirmwareBootApplicationList())
        {
            for (ULONG i = 0; i < firmwareApplicationList->Count; i++)
            {
                PPH_BCD_OBJECT_LIST entry = firmwareApplicationList->Items[i];
                PPH_EMENU_ITEM menuItemNew;

                menuItemNew = PhCreateEMenuItem(
                    PH_EMENU_TEXT_OWNED,
                    ID_COMPUTER_RESTARTFWDEVICE,
                    PhAllocateCopy(entry->ObjectName->Buffer, entry->ObjectName->Length + sizeof(UNICODE_NULL)),
                    NULL,
                    UlongToPtr(i)
                    );

                PhInsertEMenuItem(menuItem, menuItemNew, ULONG_MAX);
            }

            if (firmwareApplicationList->Count)
                PhSetEnabledEMenuItem(menuItem, TRUE);

            PhBcdDestroyBootApplicationList(firmwareApplicationList);
        }
    }

    return menuItem;
}

/**
 * Handle selection of a boot application menu entry by configuring a one-time boot entry
 * and initiating a restart if the operation succeeded.
 *
 * \param WindowHandle Parent window for confirmation and error dialogs.
 * \param MenuIndex Index of the selected boot application as returned from the created menu.
 */
VOID PhUiHandleComputerBootApplicationMenu(
    _In_ HWND WindowHandle,
    _In_ ULONG MenuIndex
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    BOOLEAN bootEnumerateAllObjects;
    BOOLEAN bootUpdateFwBootObjects;
    PPH_LIST bootApplicationList;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) && !PhShowConfirmMessage(
        WindowHandle,
        L"restart",
        L"the computer",
        NULL,
        FALSE
        ))
    {
        return;
    }

    bootEnumerateAllObjects = !!PhGetIntegerSetting(SETTING_ENABLE_BOOT_OBJECTS_ENUMERATE);
    bootUpdateFwBootObjects = !!PhGetIntegerSetting(SETTING_ENABLE_UPDATE_DEFAULT_FIRMWARE_BOOT_ENTRY);

    if (bootApplicationList = PhBcdQueryBootApplicationList(bootEnumerateAllObjects))
    {
        if (MenuIndex < bootApplicationList->Count)
        {
            PPH_BCD_OBJECT_LIST entry = bootApplicationList->Items[MenuIndex];

            status = PhBcdSetBootApplicationOneTime(&entry->ObjectGuid, bootUpdateFwBootObjects);
        }

        PhBcdDestroyBootApplicationList(bootApplicationList);
    }

    if (NT_SUCCESS(status))
    {
        status = PhInitiateShutdown(PH_SHUTDOWN_RESTART);

        if (status != ERROR_SUCCESS)
        {
            PhShowStatus(WindowHandle, L"Unable to configure the boot application.", 0, status);
        }
    }
    else
    {
        PhShowStatus(WindowHandle, L"Unable to configure the boot application.", status, 0);
    }
}

/**
 * Handle selection of a firmware boot application menu entry by configuring a one-time firmware boot
 * entry and initiating a restart if the operation succeeded.
 *
 * \param WindowHandle Parent window for confirmation and error dialogs.
 * \param MenuIndex Index of the selected firmware application as returned from the created menu.
 */
VOID PhUiHandleComputerFirmwareApplicationMenu(
    _In_ HWND WindowHandle,
    _In_ ULONG MenuIndex
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    PPH_LIST firmwareApplicationList;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) && !PhShowConfirmMessage(
        WindowHandle,
        L"restart",
        L"the computer",
        NULL,
        FALSE
        ))
    {
        return;
    }

    if (firmwareApplicationList = PhBcdQueryFirmwareBootApplicationList())
    {
        if (MenuIndex < firmwareApplicationList->Count)
        {
            PPH_BCD_OBJECT_LIST entry = firmwareApplicationList->Items[MenuIndex];

            status = PhBcdSetFirmwareBootApplicationOneTime(&entry->ObjectGuid);
        }

        PhBcdDestroyBootApplicationList(firmwareApplicationList);
    }

    if (NT_SUCCESS(status))
    {
        status = PhInitiateShutdown(PH_SHUTDOWN_RESTART);

        if (status != ERROR_SUCCESS)
        {
            PhShowStatus(WindowHandle, L"Unable to configure the boot application.", 0, status);
        }
    }
    else
    {
        PhShowStatus(WindowHandle, L"Unable to configure the boot application.", status, 0);
    }
}

typedef struct _PHP_USERSMENU_ENTRY
{
    ULONG SessionId;
    PPH_STRING UserName;
} PHP_USERSMENU_ENTRY, *PPHP_USERSMENU_ENTRY;

/**
 * Comparison callback used to sort user session menu entries.
 *
 * \param Context Unused callback context.
 * \param elem1 Pointer to the first element to compare.
 * \param elem2 Pointer to the second element to compare.
 * \return int <0 if elem1 < elem2, 0 if equal, >0 if elem1 > elem2.
 */
static int __cdecl PhpUsersMainMenuNameCompare(
    _In_ void* Context,
    _In_ void const* elem1,
    _In_ void const* elem2
    )
{
    PPHP_USERSMENU_ENTRY item1 = *(PPHP_USERSMENU_ENTRY*)elem1;
    PPHP_USERSMENU_ENTRY item2 = *(PPHP_USERSMENU_ENTRY*)elem2;

    return PhCompareString(item1->UserName, item2->UserName, TRUE);
}

/**
 * Populate the provided users menu item with entries for each active WinStation session.
 *
 * \param UsersMenuItem Menu object to populate with per-session submenus.
 */
VOID PhUiCreateSessionMenu(
    _In_ PVOID UsersMenuItem
    )
{
    PPH_LIST userSessionList;
    PSESSIONIDW sessions;
    ULONG numberOfSessions;
    ULONG i;

    userSessionList = PhCreateList(1);

    if (WinStationEnumerateW(WINSTATION_CURRENT_SERVER, &sessions, &numberOfSessions))
    {
        for (i = 0; i < numberOfSessions; i++)
        {
            WINSTATIONINFORMATION winStationInfo;
            SIZE_T formatLength;
            PH_FORMAT format[5];
            PH_STRINGREF menuTextSr;
            WCHAR formatBuffer[0x100];

            if (!NT_SUCCESS(PhGetWindowStationSessionInformation(sessions[i].SessionId, &winStationInfo)))
            {
                winStationInfo.Domain[0] = UNICODE_NULL;
                winStationInfo.UserName[0] = UNICODE_NULL;
            }

            if (winStationInfo.Domain[0] == UNICODE_NULL || winStationInfo.UserName[0] == UNICODE_NULL)
            {
                // Probably the Services or RDP-Tcp session.
                continue;
            }

            PhInitFormatU(&format[0], sessions[i].SessionId);
            PhInitFormatS(&format[1], L": ");
            PhInitFormatS(&format[2], winStationInfo.Domain);
            PhInitFormatC(&format[3], OBJ_NAME_PATH_SEPARATOR);
            PhInitFormatS(&format[4], winStationInfo.UserName);

            if (!PhFormatToBuffer(
                format,
                RTL_NUMBER_OF(format),
                formatBuffer,
                sizeof(formatBuffer),
                &formatLength
                ))
            {
                continue;
            }

            menuTextSr.Length = formatLength - sizeof(UNICODE_NULL);
            menuTextSr.Buffer = formatBuffer;

            {
                PPHP_USERSMENU_ENTRY entry;

                entry = PhCreateAlloc(sizeof(PHP_USERSMENU_ENTRY));
                entry->SessionId = sessions[i].SessionId;
                entry->UserName = PhCreateString2(&menuTextSr);

                PhAddItemList(userSessionList, entry);
            }
        }

        WinStationFreeMemory(sessions);
    }

    // Sort the users. (dmex)
    qsort_s(userSessionList->Items, userSessionList->Count, sizeof(PVOID), PhpUsersMainMenuNameCompare, NULL);

    // Update the users menu. (dmex)
    for (i = 0; i < userSessionList->Count; i++)
    {
        PPHP_USERSMENU_ENTRY entry;
        PPH_STRING escapedMenuText;
        PPH_EMENU_ITEM userMenu;

        entry = userSessionList->Items[i];
        escapedMenuText = PhEscapeStringForMenuPrefix(&entry->UserName->sr);
        userMenu = PhCreateEMenuItem(
            PH_EMENU_TEXT_OWNED,
            0,
            PhAllocateCopy(escapedMenuText->Buffer, escapedMenuText->Length + sizeof(UNICODE_NULL)),
            NULL,
            UlongToPtr(entry->SessionId)
            );
        PhDereferenceObject(escapedMenuText);
        PhDereferenceObject(entry->UserName);

        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_CONNECT, L"&Connect", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_DISCONNECT, L"&Disconnect", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_LOGOFF, L"&Logoff", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_REMOTECONTROL, L"Rem&ote control", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_SENDMESSAGE, L"Send &message...", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuSeparator(), ULONG_MAX);
        PhInsertEMenuItem(userMenu, PhCreateEMenuItem(0, ID_USER_PROPERTIES, L"P&roperties", NULL, NULL), ULONG_MAX);
        PhInsertEMenuItem(UsersMenuItem, userMenu, ULONG_MAX);
    }

    PhDereferenceObjects(userSessionList->Items, userSessionList->Count);
    PhDereferenceObject(userSessionList);
}

/**
 * Connect the current console to a remote/non-current WinStation session. Prompts for a password
 * if an initial attempt without credentials fails.
 *
 * \param WindowHandle Parent window for password prompts and error UI.
 * \param SessionId The WinStation session id to connect to.
 * \return BOOLEAN TRUE on success, FALSE on failure or user cancel.
 */
BOOLEAN PhUiConnectSession(
    _In_ HWND WindowHandle,
    _In_ ULONG SessionId
    )
{
    BOOLEAN success = FALSE;
    PPH_STRING selectedChoice = NULL;
    PPH_STRING oldSelectedChoice = NULL;

    // Try once with no password.
    if (WinStationConnectW(WINSTATION_CURRENT_SERVER, SessionId, LOGONID_CURRENT, L"", TRUE))
        return TRUE;

    while (PhaChoiceDialog(
        WindowHandle,
        L"Connect to session",
        L"Password:",
        NULL,
        0,
        NULL,
        PH_CHOICE_DIALOG_PASSWORD,
        &selectedChoice,
        NULL,
        NULL
        ))
    {
        if (oldSelectedChoice)
        {
            RtlSecureZeroMemory(oldSelectedChoice->Buffer, oldSelectedChoice->Length);
            PhDereferenceObject(oldSelectedChoice);
        }

        oldSelectedChoice = selectedChoice;

        if (WinStationConnectW(WINSTATION_CURRENT_SERVER, SessionId, LOGONID_CURRENT, selectedChoice->Buffer, TRUE))
        {
            success = TRUE;
            break;
        }
        else
        {
            if (!PhShowContinueStatus(WindowHandle, L"Unable to connect to the session", 0, GetLastError()))
                break;
        }
    }

    if (oldSelectedChoice)
    {
        RtlSecureZeroMemory(oldSelectedChoice->Buffer, oldSelectedChoice->Length);
        PhDereferenceObject(oldSelectedChoice);
    }

    return success;
}

/**
 * Disconnect a WinStation session.
 *
 * \param WindowHandle Parent window for error reporting.
 * \param SessionId The WinStation session id to disconnect.
 * \return BOOLEAN TRUE on success, FALSE on failure (and an error UI is shown).
 */
BOOLEAN PhUiDisconnectSession(
    _In_ HWND WindowHandle,
    _In_ ULONG SessionId
    )
{
    if (WinStationDisconnect(WINSTATION_CURRENT_SERVER, SessionId, FALSE))
        return TRUE;
    else
        PhShowStatus(WindowHandle, L"Unable to disconnect the session", 0, GetLastError());

    return FALSE;
}

/**
 * Log off a specific WinStation session after optional confirmation.
 *
 * \param WindowHandle Parent window for confirmation and error UI.
 * \param SessionId The WinStation session id to log off.
 * \return BOOLEAN TRUE on success, FALSE on failure or if the user cancelled.
 */
BOOLEAN PhUiLogoffSession(
    _In_ HWND WindowHandle,
    _In_ ULONG SessionId
    )
{
    if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
        WindowHandle,
        L"logoff",
        L"the user",
        NULL,
        FALSE
        ))
    {
        if (WinStationReset(WINSTATION_CURRENT_SERVER, SessionId, FALSE))
            return TRUE;
        else
            PhShowStatus(WindowHandle, L"Unable to logoff the session", 0, GetLastError());
    }

    return FALSE;
}

/**
 * Determines if a process is a system process.
 *
 * \param ProcessId The PID of the process to check.
 */
BOOLEAN PhIsDangerousProcess(
    _In_ HANDLE ProcessId
    )
{
    static CONST ULONG DangerousProcesses[] =
    {
        0x6ccbdb46, // csrss.exe
        0x5920bffe, // dwm.exe
        0x8880527b, // logonui.exe
        0x9fd9b2be, // lsass.exe
        0xb1c6af0a, // lsm.exe
        0xaafce8c2, // services.exe
        0xfe38787e, // smss.exe
        0x9d662730, // wininit.exe
        0x2aa5caab, // winlogon.exe
    };
    PPH_STRING fileName;
    ULONG hash;

    if (ProcessId == SYSTEM_PROCESS_ID)
        return TRUE;

    if (!NT_SUCCESS(PhGetProcessImageFileNameByProcessId(ProcessId, &fileName)))
        return FALSE;

    PhMoveReference(&fileName, PhGetBaseName(fileName));
    hash = PhHashStringRefEx(&fileName->sr, TRUE, PH_STRING_HASH_X65599);
    PhDereferenceObject(fileName);

    for (ULONG i = 0; i < RTL_NUMBER_OF(DangerousProcesses); i++)
    {
        if (hash == DangerousProcesses[i])
            return TRUE;
    }

    if (PhPluginsEnabled)
    {
        PH_PLUGIN_IS_DANGEROUS_PROCESS processInfo;

        processInfo.ProcessId = ProcessId;
        processInfo.DangerousProcess = FALSE;

        PhInvokeCallback(PhGetGeneralCallback(GeneralCallbackDangerousProcess), &processInfo);

        if (processInfo.DangerousProcess)
            return TRUE;
    }

    return FALSE;
}

#if defined(PH_TS_IS_SYSTEM_PROCESS)
typedef struct _PH_IS_SYSTEM_PROCESS_CONTEXT
{
    PPH_STRING BaseName;
    BOOLEAN Found;
} PH_IS_SYSTEM_PROCESS_CONTEXT, *PPH_IS_SYSTEM_PROCESS_CONTEXT;

/**
 * Callback function for enumerating registry values to determine if a process is a system process.
 *
 * \param RootDirectory A handle to the root directory of the registry key.
 * \param Information A pointer to the registry value information.
 * \param Context A pointer to the system process context.
 * \return BOOLEAN TRUE to continue enumeration, FALSE to stop.
 */
_Function_class_(PH_ENUM_KEY_CALLBACK)
static BOOLEAN NTAPI PhIsSystemProcessCallback(
    _In_ HANDLE RootDirectory,
    _In_ PKEY_VALUE_FULL_INFORMATION Information,
    _In_ PPH_IS_SYSTEM_PROCESS_CONTEXT Context
    )
{
    if (Information->Type == REG_DWORD)
    {
        PH_STRINGREF string;

        string.Buffer = PTR_ADD_OFFSET(Information, Information->DataOffset);
        string.Length = Information->DataLength;

        if (PhEqualStringRef(&string, &Context->BaseName->sr, TRUE))
        {
            Context->Found = TRUE;
            return FALSE;
        }
    }

    return TRUE;
}

/**
 * Determines if a process is a system process.
 *
 * \param ProcessId The PID of the process to check.
 */
BOOLEAN PhIsTerminalServerSystemProcess(
    _In_ HANDLE ProcessId
    )
{
    static CONST PH_STRINGREF keyName = PH_STRINGREF_INIT(L"System\\CurrentControlSet\\Control\\Terminal Server\\SysProcs");
    PPH_STRING fileName;
    HANDLE keyHandle;

    if (ProcessId == SYSTEM_PROCESS_ID)
        return TRUE;

    if (!NT_SUCCESS(PhGetProcessImageFileNameByProcessId(ProcessId, &fileName)))
        return FALSE;

    PhMoveReference(&fileName, PhGetBaseName(fileName));

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
        &keyName,
        0
        )))
    {
        PH_IS_SYSTEM_PROCESS_CONTEXT context;

        RtlZeroMemory(&context, sizeof(PH_IS_SYSTEM_PROCESS_CONTEXT));
        context.BaseName = fileName;
        context.Found = FALSE;

        PhEnumerateValueKey(
            keyHandle,
            KeyValueFullInformation,
            PhIsSystemProcessCallback,
            &context
            );

        NtClose(keyHandle);

        if (context.Found)
        {
            PhDereferenceObject(fileName);
            return TRUE;
        }
    }

    PhDereferenceObject(fileName);
    return FALSE;
}
#endif

/**
 * Checks if the user wants to proceed with an operation.
 *
 * \param WindowHandle A handle to the parent window.
 * \param Verb A verb describing the action.
 * \param Message A message containing additional information
 * about the action.
 * \param WarnOnlyIfDangerous TRUE to skip the confirmation
 * dialog if none of the processes are system processes,
 * FALSE to always show the confirmation dialog.
 * \param Processes An array of pointers to process items.
 * \param NumberOfProcesses The number of process items.
 * \return TRUE if the user wants to proceed with the operation,
 * otherwise FALSE.
 */
static BOOLEAN PhpShowContinueMessageProcesses(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_opt_ PCWSTR Message,
    _In_ BOOLEAN WarnOnlyIfDangerous,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    PWSTR object;
    ULONG i;
    BOOLEAN critical = FALSE;
    BOOLEAN dangerous = FALSE;
    BOOLEAN cont = FALSE;

    if (NumberOfProcesses == 0)
        return FALSE;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        BOOLEAN breakOnTermination = FALSE;

        if (PhIsDangerousProcess(Processes[i]->ProcessId))
        {
            critical = TRUE;
            dangerous = TRUE;
            break;
        }

        if (Processes[i]->QueryHandle)
        {
            PhGetProcessBreakOnTermination(Processes[i]->QueryHandle, &breakOnTermination);
        }

        if (breakOnTermination)
        {
            critical = TRUE;
            dangerous = TRUE;
            break;
        }
    }

    if (WarnOnlyIfDangerous && !dangerous)
        return TRUE;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        if (NumberOfProcesses == 1)
        {
            object = Processes[0]->ProcessName->Buffer;
        }
        else if (NumberOfProcesses == 2)
        {
            object = PhaConcatStrings(
                3,
                Processes[0]->ProcessName->Buffer,
                L" and ",
                Processes[1]->ProcessName->Buffer
                )->Buffer;
        }
        else
        {
            object = L"the selected processes";
        }

        if (!dangerous)
        {
            cont = PhShowConfirmMessage(
                WindowHandle,
                Verb,
                object,
                Message,
                FALSE
                );
        }
        else if (!critical)
        {
            cont = PhShowConfirmMessage(
                WindowHandle,
                Verb,
                object,
                PhaConcatStrings(
                3,
                L"You are about to ",
                Verb,
                L" one or more system processes."
                )->Buffer,
                TRUE
                );
        }
        else
        {
            PPH_STRING message;

            if (PhEqualStringZ(Verb, L"terminate", FALSE))
            {
                message = PhaConcatStrings(
                    3,
                    L"You are about to ",
                    Verb,
                    L" one or more critical processes. This will shut down the operating system immediately."
                    );
            }
            else
            {
                message = PhaConcatStrings(
                    3,
                    L"You are about to ",
                    Verb,
                    L" one or more critical processes."
                    );
            }

            cont = PhShowConfirmMessage(
                WindowHandle,
                Verb,
                object,
                message->Buffer,
                TRUE
                );
        }
    }
    else
    {
        cont = TRUE;
    }

    return cont;
}

/**
 * Shows an error message to the user and checks
 * if the user wants to continue.
 *
 * \param WindowHandle A handle to the parent window.
 * \param Verb A verb describing the action which
 * resulted in an error.
 * \param Process The process item which the action
 * was performed on.
 * \param Status A NT status value representing the
 * error.
 * \param Win32Result A Win32 error code representing
 * the error.
 *
 * \return TRUE if the user wants to continue, otherwise
 * FALSE. The result is typically only useful when
 * executing an action on multiple processes.
 */
static BOOLEAN PhpShowErrorProcess(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ NTSTATUS Status,
    _In_opt_ ULONG Win32Result
    )
{
    if (!PH_IS_FAKE_PROCESS_ID(Process->ProcessId))
    {
        return PhShowContinueStatus(
            WindowHandle,
            PhaFormatString(
            L"Unable to %s %s (PID %lu)",
            Verb,
            Process->ProcessName->Buffer,
            HandleToUlong(Process->ProcessId)
            )->Buffer,
            Status,
            Win32Result
            );
    }
    else
    {
        return PhShowContinueStatus(
            WindowHandle,
            PhaFormatString(
            L"Unable to %s %s",
            Verb,
            Process->ProcessName->Buffer
            )->Buffer,
            Status,
            Win32Result
            );
    }
}

BOOLEAN PhUiTerminateProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (!PhpShowContinueMessageProcesses(
        WindowHandle,
        L"terminate",
        L"Terminating a process will cause unsaved data to be lost.",
        FALSE,
        Processes,
        NumberOfProcesses
        ))
        return FALSE;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        // Note: The current process is a special case (see GH#1770) (dmex)
        if (Processes[i]->ProcessId == NtCurrentProcessId())
        {
            RtlExitUserProcess(STATUS_SUCCESS);
        }

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_TERMINATE,
            Processes[i]->ProcessId
            )))
        {
            // An exit status of 1 is used here for compatibility reasons:
            // 1. Both Task Manager and Process Explorer use 1.
            // 2. winlogon tries to restart explorer.exe if the exit status is not 1.

            status = PhTerminateProcess(processHandle, 1);

            if (status == STATUS_SUCCESS || status == STATUS_PROCESS_IS_TERMINATING)
                PhTerminateProcess(processHandle, DBG_TERMINATE_PROCESS); // debug terminate (dmex)

            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to terminate ", Processes[i]->ProcessName->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlProcess(Processes[i]->ProcessId, PhSvcControlProcessTerminate, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorProcess(WindowHandle, L"terminate", Processes[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorProcess(WindowHandle, L"terminate", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

VOID PhShowProcessProgressDialog(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_ PCWSTR Message,
    _In_ BOOLEAN Warning,
    _In_ PPH_PROCESS_ITEM* Processes,
    _In_ ULONG NumberOfProcesses,
    _In_ PUSER_THREAD_START_ROUTINE ActionCallback,
    _In_ PHSVC_API_CONTROLPROCESS_COMMAND ActionCommand
    );

/**
 * Adds a process and its descendants to a list.
 *
 * \param Process The root process item.
 * \param Processes A process snapshot from PhEnumProcesses.
 * \param List A list which receives referenced process items.
 */
static VOID PhpAddProcessTreeItems(
    _In_ PPH_PROCESS_ITEM Process,
    _In_ PVOID Processes,
    _Inout_ PPH_LIST List
    )
{
    PSYSTEM_PROCESS_INFORMATION process;
    PPH_PROCESS_ITEM processItem;

    PhReferenceObject(Process);
    PhAddItemList(List, Process);

    process = PH_FIRST_PROCESS(Processes);

    do
    {
        if (process->UniqueProcessId != Process->ProcessId &&
            process->InheritedFromUniqueProcessId == Process->ProcessId)
        {
            if (processItem = PhReferenceProcessItem(process->UniqueProcessId))
            {
                BOOLEAN descendant;

                if (WindowsVersion >= WINDOWS_10_RS3)
                {
                    // Check the sequence number to make sure it is a descendant.
                    descendant = processItem->ProcessSequenceNumber >= Process->ProcessSequenceNumber;
                }
                else
                {
                    // Check the creation time to make sure it is a descendant.
                    descendant = processItem->CreateTime.QuadPart >= Process->CreateTime.QuadPart;
                }

                if (descendant)
                {
                    PhpAddProcessTreeItems(processItem, Processes, List);
                }

                PhDereferenceObject(processItem);
            }
        }
    } while (process = PH_NEXT_PROCESS(process));
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS NTAPI PhpProcessTerminateActionCallback(
    _In_ PVOID Item
    )
{
    PPH_PROCESS_ITEM processItem = Item;
    NTSTATUS status;
    HANDLE processHandle;

    // Terminating ourselves would tear down this dialog, so report it instead. (dmex)
    if (processItem->ProcessId == NtCurrentProcessId())
        return STATUS_NOT_SUPPORTED;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_TERMINATE,
        processItem->ProcessId
        )))
    {
        // An exit status of 1 is used here for compatibility reasons:
        // 1. Both Task Manager and Process Explorer use 1.
        // 2. winlogon tries to restart explorer.exe if the exit status is not 1.

        status = PhTerminateProcess(processHandle, 1);

        if (status == STATUS_SUCCESS || status == STATUS_PROCESS_IS_TERMINATING)
            PhTerminateProcess(processHandle, DBG_TERMINATE_PROCESS); // debug terminate (dmex)

        NtClose(processHandle);
    }

    return status;
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS NTAPI PhpProcessSuspendActionCallback(
    _In_ PVOID Item
    )
{
    PPH_PROCESS_ITEM processItem = Item;
    NTSTATUS status;
    HANDLE processHandle;

    // Suspending ourselves would deadlock this dialog, so report it instead. (dmex)
    if (processItem->ProcessId == NtCurrentProcessId())
        return STATUS_NOT_SUPPORTED;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SUSPEND_RESUME,
        processItem->ProcessId
        )))
    {
        status = NtSuspendProcess(processHandle);
        NtClose(processHandle);
    }

    return status;
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS NTAPI PhpProcessResumeActionCallback(
    _In_ PVOID Item
    )
{
    PPH_PROCESS_ITEM processItem = Item;
    NTSTATUS status;
    HANDLE processHandle;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SUSPEND_RESUME,
        processItem->ProcessId
        )))
    {
        status = NtResumeProcess(processHandle);
        NtClose(processHandle);
    }

    return status;
}

/**
 * Runs a tree action on a process and its descendants using the progress dialog.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The root process item.
 * \param Verb The action verb.
 * \param Message The action message.
 * \param ActionCallback Callback function for the action.
 * \param ActionCommand Action command code.
 */
static VOID PhpShowProcessTreeProgressDialog(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ PCWSTR Verb,
    _In_ PCWSTR Message,
    _In_ PUSER_THREAD_START_ROUTINE ActionCallback,
    _In_ PHSVC_API_CONTROLPROCESS_COMMAND ActionCommand
    )
{
    NTSTATUS status;
    PVOID processes;
    PPH_LIST processList;

    if (!NT_SUCCESS(status = PhEnumProcesses(&processes)))
    {
        PhShowStatus(WindowHandle, L"Unable to enumerate processes", status, 0);
        return;
    }

    processList = PhCreateList(8);
    PhpAddProcessTreeItems(Process, processes, processList);
    PhFree(processes);

    PhShowProcessProgressDialog(
        WindowHandle,
        Verb,
        Message,
        FALSE,
        (PPH_PROCESS_ITEM*)processList->Items,
        processList->Count,
        ActionCallback,
        ActionCommand
        );

    // The dialog references the items it needs. (dmex)
    PhDereferenceObjects(processList->Items, processList->Count);
    PhDereferenceObject(processList);
}

BOOLEAN PhpUiTerminateTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ PVOID Processes,
    _Inout_ PBOOLEAN Success
    )
{
    NTSTATUS status;
    PSYSTEM_PROCESS_INFORMATION process;
    HANDLE processHandle;
    PPH_PROCESS_ITEM processItem;

    // Note:
    // FALSE should be written to Success if any part of the operation failed.
    // The return value of this function indicates whether to continue with
    // the operation (FALSE if user cancelled).

    // Terminate the process.

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_TERMINATE,
        Process->ProcessId
        )))
    {
        status = PhTerminateProcess(processHandle, 1);

        if (status == STATUS_SUCCESS || status == STATUS_PROCESS_IS_TERMINATING)
            PhTerminateProcess(processHandle, DBG_TERMINATE_PROCESS); // debug terminate (dmex)

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        *Success = FALSE;

        if (!PhpShowErrorProcess(WindowHandle, L"terminate", Process, status, 0))
            return FALSE;
    }

    // Terminate the process' children.

    process = PH_FIRST_PROCESS(Processes);

    do
    {
        if (process->UniqueProcessId != Process->ProcessId &&
            process->InheritedFromUniqueProcessId == Process->ProcessId)
        {
            if (processItem = PhReferenceProcessItem(process->UniqueProcessId))
            {
                if (WindowsVersion >= WINDOWS_10_RS3)
                {
                    // Check the sequence number to make sure it is a descendant.
                    if (processItem->ProcessSequenceNumber >= Process->ProcessSequenceNumber)
                    {
                        if (!PhpUiTerminateTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }
                else
                {
                    // Check the creation time to make sure it is a descendant.
                    if (processItem->CreateTime.QuadPart >= Process->CreateTime.QuadPart)
                    {
                        if (!PhpUiTerminateTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }

                PhDereferenceObject(processItem);
            }
        }
    } while (process = PH_NEXT_PROCESS(process));

    return TRUE;
}

BOOLEAN PhUiTerminateTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    BOOLEAN success = TRUE;
    BOOLEAN cont = FALSE;
    PVOID processes;

    if (PhGetIntegerSetting(SETTING_ENABLE_PROCESS_PROGRESS_DIALOG))
    {
        PhpShowProcessTreeProgressDialog(
            WindowHandle,
            Process,
            L"terminate",
            L"Terminating a process tree will cause the process and its descendants to be terminated.",
            PhpProcessTerminateActionCallback,
            PhSvcControlProcessTerminate
            );

        return FALSE;
    }

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        cont = PhShowConfirmMessage(
            WindowHandle,
            L"terminate",
            PhaConcatStrings2(Process->ProcessName->Buffer, L" and its descendants")->Buffer,
            L"Terminating a process tree will cause the process and its descendants to be terminated.",
            FALSE
            );
    }
    else
    {
        cont = TRUE;
    }

    if (!cont)
        return FALSE;

    if (!NT_SUCCESS(status = PhEnumProcesses(&processes)))
    {
        PhShowStatus(WindowHandle, L"Unable to enumerate processes", status, 0);
        return FALSE;
    }

    PhpUiTerminateTreeProcess(WindowHandle, Process, processes, &success);
    PhFree(processes);

    return success;
}

/**
 * Suspends one or more processes.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Processes An array of pointers to process items.
 * \param NumberOfProcesses The number of process items.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiSuspendProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (!PhpShowContinueMessageProcesses(
        WindowHandle,
        L"suspend",
        NULL,
        TRUE,
        Processes,
        NumberOfProcesses
        ))
        return FALSE;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SUSPEND_RESUME,
            Processes[i]->ProcessId
            )))
        {
            status = NtSuspendProcess(processHandle);
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to suspend ", Processes[i]->ProcessName->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlProcess(Processes[i]->ProcessId, PhSvcControlProcessSuspend, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorProcess(WindowHandle, L"suspend", Processes[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorProcess(WindowHandle, L"suspend", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Internal function to suspend a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to suspend.
 * \param Processes A pointer to a list of all processes.
 * \param Success A pointer to a boolean that receives the success status.
 * \return BOOLEAN TRUE if the operation should continue, otherwise FALSE.
 */
BOOLEAN PhpUiSuspendTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ PVOID Processes,
    _Inout_ PBOOLEAN Success
    )
{
    NTSTATUS status;
    PSYSTEM_PROCESS_INFORMATION process;
    HANDLE processHandle;
    PPH_PROCESS_ITEM processItem;

    // Note:
    // FALSE should be written to Success if any part of the operation failed.
    // The return value of this function indicates whether to continue with
    // the operation (FALSE if user cancelled).

    // Suspend the process.

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SUSPEND_RESUME,
        Process->ProcessId
        )))
    {
        status = NtSuspendProcess(processHandle);
        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        *Success = FALSE;

        if (!PhpShowErrorProcess(WindowHandle, L"suspend", Process, status, 0))
            return FALSE;
    }

    // Suspend the process' children.

    process = PH_FIRST_PROCESS(Processes);

    do
    {
        if (process->UniqueProcessId != Process->ProcessId &&
            process->InheritedFromUniqueProcessId == Process->ProcessId)
        {
            if (processItem = PhReferenceProcessItem(process->UniqueProcessId))
            {
                if (WindowsVersion >= WINDOWS_10_RS3)
                {
                    // Check the sequence number to make sure it is a descendant.
                    if (processItem->ProcessSequenceNumber >= Process->ProcessSequenceNumber)
                    {
                        if (!PhpUiSuspendTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }
                else
                {
                    // Check the creation time to make sure it is a descendant.
                    if (processItem->CreateTime.QuadPart >= Process->CreateTime.QuadPart)
                    {
                        if (!PhpUiSuspendTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }

                PhDereferenceObject(processItem);
            }
        }
    } while (process = PH_NEXT_PROCESS(process));

    return TRUE;
}

/**
 * Suspends a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to suspend.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiSuspendTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    BOOLEAN result;
    PVOID processes;

    if (PhGetIntegerSetting(SETTING_ENABLE_PROCESS_PROGRESS_DIALOG))
    {
        PhpShowProcessTreeProgressDialog(
            WindowHandle,
            Process,
            L"suspend",
            L"Suspending a process tree will cause the process and its descendants to be suspended.",
            PhpProcessSuspendActionCallback,
            PhSvcControlProcessSuspend
            );

        return FALSE;
    }

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        result = PhShowConfirmMessage(
            WindowHandle,
            L"suspend",
            PhaConcatStrings2(Process->ProcessName->Buffer, L" and its descendants")->Buffer,
            L"Suspending a process tree will cause the process and its descendants to be suspended.",
            FALSE
            );
    }
    else
    {
        result = TRUE;
    }

    if (!result)
        return FALSE;

    if (!NT_SUCCESS(status = PhEnumProcesses(&processes)))
    {
        PhShowStatus(WindowHandle, L"Unable to enumerate processes", status, 0);
        return FALSE;
    }

    PhpUiSuspendTreeProcess(WindowHandle, Process, processes, &result);
    PhFree(processes);

    return result;
}

/**
 * Resumes one or more processes.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Processes An array of pointers to process items.
 * \param NumberOfProcesses The number of process items.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiResumeProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (!PhpShowContinueMessageProcesses(
        WindowHandle,
        L"resume",
        NULL,
        TRUE,
        Processes,
        NumberOfProcesses
        ))
        return FALSE;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SUSPEND_RESUME,
            Processes[i]->ProcessId
            )))
        {
            status = NtResumeProcess(processHandle);
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to resume ", Processes[i]->ProcessName->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlProcess(Processes[i]->ProcessId, PhSvcControlProcessResume, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorProcess(WindowHandle, L"resume", Processes[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorProcess(WindowHandle, L"resume", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Internal function to resume a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to resume.
 * \param Processes A pointer to a list of all processes.
 * \param Success A pointer to a boolean that receives the success status.
 * \return BOOLEAN TRUE if the operation should continue, otherwise FALSE.
 */
BOOLEAN PhpUiResumeTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ PVOID Processes,
    _Inout_ PBOOLEAN Success
    )
{
    NTSTATUS status;
    PSYSTEM_PROCESS_INFORMATION process;
    HANDLE processHandle;
    PPH_PROCESS_ITEM processItem;

    // Note:
    // FALSE should be written to Success if any part of the operation failed.
    // The return value of this function indicates whether to continue with
    // the operation (FALSE if user cancelled).

    // Resume the process.

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SUSPEND_RESUME,
        Process->ProcessId
        )))
    {
        status = NtResumeProcess(processHandle);
        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        *Success = FALSE;

        if (!PhpShowErrorProcess(WindowHandle, L"resume", Process, status, 0))
            return FALSE;
    }

    // Resume the process' children.

    process = PH_FIRST_PROCESS(Processes);

    do
    {
        if (process->UniqueProcessId != Process->ProcessId &&
            process->InheritedFromUniqueProcessId == Process->ProcessId)
        {
            if (processItem = PhReferenceProcessItem(process->UniqueProcessId))
            {
                if (WindowsVersion >= WINDOWS_10_RS3)
                {
                    // Check the sequence number to make sure it is a descendant.
                    if (processItem->ProcessSequenceNumber >= Process->ProcessSequenceNumber)
                    {
                        if (!PhpUiResumeTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }
                else
                {
                    // Check the creation time to make sure it is a descendant.
                    if (processItem->CreateTime.QuadPart >= Process->CreateTime.QuadPart)
                    {
                        if (!PhpUiResumeTreeProcess(WindowHandle, processItem, Processes, Success))
                        {
                            PhDereferenceObject(processItem);
                            return FALSE;
                        }
                    }
                }

                PhDereferenceObject(processItem);
            }
        }
    } while (process = PH_NEXT_PROCESS(process));

    return TRUE;
}

/**
 * Resumes a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to resume.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiResumeTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    BOOLEAN result;
    PVOID processes;

    if (PhGetIntegerSetting(SETTING_ENABLE_PROCESS_PROGRESS_DIALOG))
    {
        PhpShowProcessTreeProgressDialog(
            WindowHandle,
            Process,
            L"resume",
            L"Resuming a process tree will cause the process and its descendants to be resumed.",
            PhpProcessResumeActionCallback,
            PhSvcControlProcessResume
            );

        return FALSE;
    }

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        result = PhShowConfirmMessage(
            WindowHandle,
            L"resume",
            PhConcatStringRefZ(&Process->ProcessName->sr, L" and its descendants")->Buffer,
            L"Resuming a process tree will cause the process and its descendants to be resumed.",
            FALSE
            );
    }
    else
    {
        result = TRUE;
    }

    if (!result)
        return FALSE;

    if (!NT_SUCCESS(status = PhEnumProcesses(&processes)))
    {
        PhShowStatus(WindowHandle, L"Unable to enumerate processes", status, 0);
        return FALSE;
    }

    PhpUiResumeTreeProcess(WindowHandle, Process, processes, &result);
    PhFree(processes);

    return result;
}

/**
 * Freezes a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to freeze.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiFreezeTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    BOOLEAN result = FALSE;
    HANDLE freezeHandle;

    if (ReadPointerAcquire(&Process->FreezeHandle))
        return FALSE;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        result = PhShowConfirmMessage(
            WindowHandle,
            L"freeze",
            Process->ProcessName->Buffer,
            L"Freezing does not persist after exiting System Informer.",
            FALSE
            );
    }
    else
    {
        result = TRUE;
    }

    if (!result)
        return FALSE;

    status = PhFreezeProcessById(
        &freezeHandle,
        Process->ProcessId
        );

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"freeze", Process, status, 0);
        return FALSE;
    }

    if (freezeHandle = InterlockedExchangePointer(&Process->FreezeHandle, freezeHandle))
    {
        NtClose(freezeHandle);
    }

    return TRUE;
}

/**
 * Thaws a process and its descendants.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to thaw.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiThawTreeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    HANDLE freezeHandle;

    if (!ReadPointerAcquire(&Process->FreezeHandle))
        return FALSE;

    status = PhThawProcessById(
        Process->FreezeHandle,
        Process->ProcessId
        );

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"thaw", Process, status, 0);
        return FALSE;
    }

    if (freezeHandle = InterlockedExchangePointer(&Process->FreezeHandle, NULL))
    {
        NtClose(freezeHandle);
    }

    return TRUE;
}

/**
 * Restarts a process.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Process The process item to restart.
 * \return BOOLEAN TRUE if the operation succeeded, otherwise FALSE.
 */
BOOLEAN PhUiRestartProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    BOOLEAN result = FALSE;
    BOOLEAN elevated = !!PhGetOwnTokenAttributes().Elevated;
    BOOLEAN tokenIsStronglyNamed = FALSE;
    BOOLEAN tokenIsUIAccessEnabled = FALSE;
    BOOLEAN tokenRevertImpersonation = FALSE;
    HANDLE processHandle = NULL;
    HANDLE newProcessHandle = NULL;
    HANDLE tokenHandle = NULL;
    PPH_STRING fileNameWin32 = NULL;
    PPH_STRING commandLine = NULL;
    PPH_STRING currentDirectory = NULL;
    STARTUPINFOEX startupInfo = { 0 };
    PSECURITY_DESCRIPTOR processSecurityDescriptor = NULL;
    PSECURITY_DESCRIPTOR tokenSecurityDescriptor = NULL;
    PPROC_THREAD_ATTRIBUTE_LIST attributeList = NULL;
    BOOLEAN environmentAllocated = FALSE;
    PVOID environmentBuffer = NULL;
    ULONG environmentLength;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        result = PhShowConfirmMessage(
            WindowHandle,
            L"restart",
            Process->ProcessName->Buffer,
            L"The process will be restarted with the same command line, "
            L"working directory and privileges.",
            FALSE
            );
    }
    else
    {
        result = TRUE;
    }

    if (!result)
        return FALSE;

    // Fail when restarting the current process otherwise
    // we get terminated before creating the new process. (dmex)
    if (Process->ProcessId == NtCurrentProcessId())
        return FALSE;

    // Special handling for the current shell process. (dmex)
    {
        CLIENT_ID shellClientId;

        if (NT_SUCCESS(PhGetWindowClientId(PhGetShellWindow(), &shellClientId)))
        {
            if (Process->ProcessId == shellClientId.UniqueProcess)
            {
                if (NT_SUCCESS(PhOpenProcess(
                    &processHandle,
                    PROCESS_TERMINATE,
                    Process->ProcessId
                    )))
                {
                    status = PhTerminateProcess(
                        processHandle,
                        STATUS_SUCCESS
                        );

                    NtClose(processHandle);
                    processHandle = NULL;

                    if (NT_SUCCESS(status))
                        goto CleanupExit;
                }
            }
        }
    }

    fileNameWin32 = Process->FileName ? PhGetFileName(Process->FileName) : NULL;

    if (PhIsNullOrEmptyString(fileNameWin32) || !PhDoesFileExistWin32(PhGetString(fileNameWin32)))
    {
        status = STATUS_NO_SUCH_FILE;
        goto CleanupExit;
    }

    // Open the process and get the command line and current directory.

    if (!NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
        Process->ProcessId
        )))
        goto CleanupExit;

    if (!NT_SUCCESS(status = PhGetProcessCurrentDirectory(
        processHandle,
        !!Process->IsWow64Process,
        &currentDirectory
        )))
        goto CleanupExit;

    if (!NT_SUCCESS(status = PhGetProcessCommandLine(
        processHandle,
        &commandLine
        )))
        goto CleanupExit;

    if (!NT_SUCCESS(status = PhGetProcessEnvironment(
        processHandle,
        !!Process->IsWow64Process,
        &environmentBuffer,
        &environmentLength
        )))
        environmentBuffer = NULL;

    NtClose(processHandle);
    processHandle = NULL;

    // Start the process.
    //
    // Use the existing process as the parent, and restarting the process will inherit most of the process configuration from itself (dmex)

    status = PhOpenProcess(
        &processHandle,
        PROCESS_CREATE_PROCESS | PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE | (elevated ? READ_CONTROL : 0),
        Process->ProcessId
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

    status = PhOpenProcessToken(
        processHandle,
        TOKEN_ASSIGN_PRIMARY | TOKEN_DUPLICATE | TOKEN_IMPERSONATE | TOKEN_QUERY | (elevated ? READ_CONTROL : 0),
        &tokenHandle
        );

    if (NT_SUCCESS(status))
    {
        status = PhGetTokenUIAccess(tokenHandle, &tokenIsUIAccessEnabled);

        if (!NT_SUCCESS(status))
            goto CleanupExit;
    }
    else
    {
        status = PhOpenProcessToken(
            processHandle,
            TOKEN_QUERY | (elevated ? READ_CONTROL : 0),
            &tokenHandle
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;
    }

    if (elevated)
    {
        PhGetObjectSecurity(
            processHandle,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
            &processSecurityDescriptor
            );
        PhGetObjectSecurity(
            tokenHandle,
            OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
            &tokenSecurityDescriptor
            );
    }

    if (!environmentBuffer)
    {
        if (NT_SUCCESS(PhCreateEnvironmentBlock(&environmentBuffer, tokenHandle, FALSE)))
        {
            environmentAllocated = TRUE;
        }
    }

    if (NT_SUCCESS(PhGetProcessIsStronglyNamed(processHandle, &tokenIsStronglyNamed)) && tokenIsStronglyNamed)
    {
        tokenRevertImpersonation = NT_SUCCESS(PhImpersonateToken(NtCurrentThread(), tokenHandle));
    }

    RtlZeroMemory(&startupInfo, sizeof(STARTUPINFOEX));
    startupInfo.StartupInfo.cb = sizeof(STARTUPINFOEX);
    startupInfo.StartupInfo.dwFlags = STARTF_USESHOWWINDOW;
    startupInfo.StartupInfo.wShowWindow = SW_SHOWNORMAL;
    startupInfo.lpAttributeList = attributeList;

    status = PhCreateProcessWin32Ex(
        PhGetString(fileNameWin32),
        PhGetString(commandLine),
        environmentBuffer,
        PhGetString(currentDirectory),
        &startupInfo,
        PH_CREATE_PROCESS_SUSPENDED | PH_CREATE_PROCESS_NEW_CONSOLE | PH_CREATE_PROCESS_EXTENDED_STARTUPINFO |
        PH_CREATE_PROCESS_DEFAULT_ERROR_MODE | PH_CREATE_PROCESS_UNICODE_ENVIRONMENT,
        tokenHandle,
        NULL,
        &newProcessHandle,
        NULL
        );

    if (!NT_SUCCESS(status)) // Try without the token (dmex)
    {
        status = PhCreateProcessWin32Ex(
            PhGetString(fileNameWin32),
            PhGetString(commandLine),
            environmentBuffer,
            PhGetString(currentDirectory),
            &startupInfo,
            PH_CREATE_PROCESS_SUSPENDED | PH_CREATE_PROCESS_NEW_CONSOLE | PH_CREATE_PROCESS_EXTENDED_STARTUPINFO |
            PH_CREATE_PROCESS_DEFAULT_ERROR_MODE | PH_CREATE_PROCESS_UNICODE_ENVIRONMENT,
            NULL,
            NULL,
            &newProcessHandle,
            NULL
            );
    }

    if (!NT_SUCCESS(status) && tokenIsUIAccessEnabled) // Try UIAccess (dmex)
    {
        status = PhShellExecuteEx(
            WindowHandle,
            PhGetString(fileNameWin32),
            PhGetString(commandLine),
            PhGetString(currentDirectory),
            SW_SHOW,
            PH_SHELL_EXECUTE_DEFAULT,
            0,
            &newProcessHandle
            );
    }

    if (tokenRevertImpersonation)
    {
        PhRevertImpersonationToken(NtCurrentThread());
    }

    if (NT_SUCCESS(status))
    {
        // See runas.c for a description of the Windows issue with PROC_THREAD_ATTRIBUTE_PARENT_PROCESS
        // requiring the reset of the security descriptor. (dmex)

        if (elevated && !tokenIsUIAccessEnabled) // Skip processes with UIAccess (dmex)
        {
            HANDLE tokenWriteHandle = NULL;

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
                &tokenWriteHandle
                )))
            {
                PhSetObjectSecurity(
                    tokenWriteHandle,
                    OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | LABEL_SECURITY_INFORMATION,
                    tokenSecurityDescriptor
                    );
                NtClose(tokenWriteHandle);
            }
        }

        // Terminate the existing process.

        PhTerminateProcess(processHandle, STATUS_SUCCESS);

        // Update the console foreground.

        PhConsoleSetForeground(newProcessHandle, TRUE);

        // Resume the new process.

        NtResumeProcess(newProcessHandle);
    }

CleanupExit:

    if (tokenHandle)
    {
        NtClose(tokenHandle);
    }

    if (newProcessHandle)
    {
        NtClose(newProcessHandle);
    }

    if (processHandle)
    {
        NtClose(processHandle);
    }

    if (attributeList)
    {
        PhDeleteProcThreadAttributeList(attributeList);
    }

    if (environmentBuffer && environmentAllocated)
    {
        PhDestroyEnvironmentBlock(environmentBuffer);
    }
    else if (environmentBuffer)
    {
        PhFreePage(environmentBuffer);
    }

    if (tokenSecurityDescriptor)
    {
        PhFree(tokenSecurityDescriptor);
    }

    if (processSecurityDescriptor)
    {
        PhFree(processSecurityDescriptor);
    }

    if (currentDirectory)
    {
        PhDereferenceObject(currentDirectory);
    }

    if (commandLine)
    {
        PhDereferenceObject(commandLine);
    }

    if (fileNameWin32)
    {
        PhDereferenceObject(fileNameWin32);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"restart", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Finds the path to a debugger.
 *
 * \param DebuggerName The name of the debugger.
 * \return PPH_STRING The path to the debugger, or NULL if not found.
 */
static PPH_STRING PhFindDebuggerPath(
    _In_ PCWSTR DebuggerName
    )
{
    static PH_STRINGREF windowsKitsKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows Kits\\Installed Roots");
    PPH_STRING debuggerPath = NULL;
    HANDLE keyHandle;
    PPH_STRING kitsRoot;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
        &windowsKitsKeyName,
        0
        )))
    {
        if (kitsRoot = PhQueryRegistryStringZ(keyHandle, L"KitsRoot10"))
        {
            PPH_STRING testPath;

#ifdef _WIN64
            testPath = PhConcatStringRefZ(&kitsRoot->sr, L"Debuggers\\x64\\");
#else
            testPath = PhConcatStringRefZ(&kitsRoot->sr, L"Debuggers\\x86\\");
#endif
            PhMoveReference(&testPath, PhConcatStringRefZ(&testPath->sr, DebuggerName));

            if (PhDoesFileExistWin32(PhGetString(testPath)))
            {
                debuggerPath = testPath;
            }
            else
            {
                PhDereferenceObject(testPath);
            }

            PhDereferenceObject(kitsRoot);
        }

        NtClose(keyHandle);
    }

    if (PhIsNullOrEmptyString(debuggerPath))
    {
        PPH_STRING suffix = PhFormatString(L"\\%s", DebuggerName);
        PPH_STRING systemPath = PhGetSystemDirectoryWin32(&suffix->sr);

        if (systemPath && PhDoesFileExistWin32(PhGetString(systemPath)))
            debuggerPath = systemPath;
        else
            PhClearReference(&systemPath);

        PhDereferenceObject(suffix);
    }

    if (!debuggerPath && PhEqualStringZ(DebuggerName, L"windbgx.exe", TRUE))
    {
        PPH_STRING aliasPath = PhGetKnownFolderPath(&FOLDERID_LocalAppData, SREF(L"\\Microsoft\\WindowsApps\\windbgx.exe"));

        if (aliasPath)
        {
            HANDLE aliasHandle;

            if (NT_SUCCESS(PhCreateFileWin32(
                &aliasHandle,
                aliasPath->Buffer,
                FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_REPARSE_POINT
                )))
            {
                IO_STATUS_BLOCK ioStatusBlock;
                FILE_ATTRIBUTE_TAG_INFORMATION tagInformation;

                if (NT_SUCCESS(NtQueryInformationFile(
                    aliasHandle,
                    &ioStatusBlock,
                    &tagInformation,
                    sizeof(tagInformation),
                    FileAttributeTagInformation
                    )) && tagInformation.ReparseTag == IO_REPARSE_TAG_APPEXECLINK)
                {
                    debuggerPath = PhReferenceObject(aliasPath);
                }

                NtClose(aliasHandle);
            }

            PhDereferenceObject(aliasPath);
        }
    }

    return debuggerPath;
}

//static PPH_STRING PhFindVisualStudioDebugger(
//    _In_ PCPH_STRINGREF VersionRange
//    )
//{
//    static const PH_STRINGREF vswhere = PH_STRINGREF_INIT(L"%ProgramFiles(x86)%\\Microsoft Visual Studio\\Installer\\vswhere.exe");
//    static const PH_STRINGREF trimSet = PH_STRINGREF_INIT(L"\r\n");
//    static const PH_STRINGREF args01 = PH_STRINGREF_INIT(L" -prerelease -version ");
//    static const PH_STRINGREF args02 = PH_STRINGREF_INIT(L" -property installationPath ");
//    NTSTATUS status;
//    PPH_STRING expandedfileName = NULL;
//    PPH_STRING expandedCommand = NULL;
//    PPH_STRING devenvPath = NULL;
//    PPH_STRING output = NULL;
//
//    if (!(expandedfileName = PhExpandEnvironmentStrings(&vswhere)))
//        return NULL;
//
//    if (!PhDoesFileExistWin32(PhGetString(expandedfileName)))
//    {
//        PhDereferenceObject(expandedfileName);
//        return NULL;
//    }
//
//    // vswhere.exe -prerelease -version %s -property installationPath
//    expandedCommand = PhConcatStringRef3(
//        &args01,
//        VersionRange,
//        &args02
//        );
//
//    status = PhCreateProcessRedirection(
//        &expandedfileName->sr,
//        &expandedCommand->sr,
//        NULL,
//        &output
//        );
//
//    if (!NT_SUCCESS(status) || PhIsNullOrEmptyString(output))
//        goto CleanupExit;
//
//    PhTrimStringRef(
//        &output->sr,
//        &trimSet,
//        PH_TRIM_END_ONLY
//        );
//
//    devenvPath = PhConcatStringRefZ(&output->sr, L"\\Common7\\IDE\\devenv.exe");
//
//    if (PhDoesFileExistWin32(devenvPath->Buffer))
//    {
//        PhClearReference(&output);
//        PhClearReference(&expandedCommand);
//        PhClearReference(&expandedfileName);
//
//        return devenvPath;
//    }
//
//CleanupExit:
//    PhClearReference(&output);
//    PhClearReference(&devenvPath);
//    PhClearReference(&expandedCommand);
//    PhClearReference(&expandedfileName);
//    return NULL;
//}

/**
 * Opens Advanced options for the packaged process.
 *
 * \param WindowHandle The parent window for launch errors.
 * \param Process The packaged process whose app settings should be opened.
 * \return TRUE if Windows accepted the activation request; otherwise FALSE.
 */
BOOLEAN PhUiOpenPackageAppSettings(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    HRESULT result;

    if (WindowsVersion < WINDOWS_10_RS4 || !Process->IsPackagedProcess)
        return FALSE;

    result = PhShellOpenPackageAppSettings(Process->ProcessId);

    if (HR_FAILED(result))
    {
        PhShowStatusHR(WindowHandle, L"Unable to open the app settings", result, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Launch a system debugger attached to the specified process.
 *
 * \param WindowHandle: The parent HWND for dialogs (Task Dialogs, errors, etc.).
 * \param Process A pointer to a `PPH_PROCESS_ITEM` describing the target process.
 * \return BOOLEAN: TRUE on success (debugger launched), FALSE on cancel or failure.
 */
BOOLEAN PhUiDebugProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    static CONST PH_STRINGREF aeDebugKeyName = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AeDebug");
#ifdef _WIN64
    static CONST PH_STRINGREF aeDebugWow64KeyName = PH_STRINGREF_INIT(L"Software\\Wow6432Node\\Microsoft\\Windows NT\\CurrentVersion\\AeDebug");
#endif
    NTSTATUS status;
    PPH_STRING commandLine = NULL;
    PPH_STRING debuggerCommand = NULL;
    PH_STRING_BUILDER commandLineBuilder;
    HANDLE keyHandle;
    PPH_STRING debugger;
    PH_STRINGREF commandPart;
    PH_STRINGREF dummy;
    LONG debuggerChoice = 0;
    PPH_STRING registryDebuggerPath = NULL;

    //if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    //{
    //    result = PhShowConfirmMessage(
    //        WindowHandle,
    //        L"debug",
    //        Process->ProcessName->Buffer,
    //        L"Debugging a process may result in loss of data.",
    //        FALSE
    //        );
    //}
    //else
    //{
    //    result = TRUE;
    //}
    //
    //if (!result)
    //    return FALSE;

    status = PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
#ifdef _WIN64
        Process->IsWow64Process ? &aeDebugWow64KeyName : &aeDebugKeyName,
#else
        &aeDebugKeyName,
#endif
        0
        );

    if (NT_SUCCESS(status))
    {
        if (debugger = PhQueryRegistryStringZ(keyHandle, L"Debugger"))
        {
            if (PhParseCommandLineFuzzy(&debugger->sr, &commandPart, &dummy, NULL))
            {
                registryDebuggerPath = PhCreateString2(&commandPart);
            }

            PhDereferenceObject(debugger);
        }

        NtClose(keyHandle);
    }

    // Check for available debuggers and show selection dialog
    {
        PPH_STRING windbgPath = NULL;
        PPH_STRING windbgPreviewPath = NULL;
        //PPH_STRING vs2026Path = NULL;
        //PPH_STRING vs2022Path = NULL;
        PPH_STRING cdbPath = NULL;
        PPH_STRING ntsdPath = NULL;
        PPH_STRING windbgButtonText = NULL;
        PPH_STRING windbgPreviewButtonText = NULL;
        PPH_STRING cdbButtonText = NULL;
        PPH_STRING ntsdButtonText = NULL;
        TASKDIALOGCONFIG config;
        TASKDIALOG_BUTTON buttons[11];
        ULONG buttonCount = 0;
        PPH_STRING registryButtonText = NULL;

        if (windbgPath = PhFindDebuggerPath(L"windbg.exe"))
        {
            windbgButtonText = PhFormatString(L"\U0001FA9F WinDbg\n%s", windbgPath->Buffer);
            buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 101, windbgButtonText->Buffer };
        }
        if (windbgPreviewPath = PhFindDebuggerPath(L"windbgx.exe"))
        {
            windbgPreviewButtonText = PhFormatString(L"\U0001FA9F WinDbg (Preview)\n%s", windbgPreviewPath->Buffer);
            buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 102, windbgPreviewButtonText->Buffer };
        }
        //if (vs2026Path = PhFindVisualStudioDebugger(SREF(L"[18.0,19.0)")))
        //    buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 107, L"\U0001F4D8 Visual Studio 2026\nFull-featured IDE with integrated debugging." };
        //if (vs2022Path = PhFindVisualStudioDebugger(SREF(L"[16.0,17.0)")))
        //    buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 108, L"\U0001F4D8 Visual Studio 2022\nFull-featured IDE with integrated debugging." };
        if (cdbPath = PhFindDebuggerPath(L"cdb.exe"))
        {
            cdbButtonText = PhFormatString(L"\U0001F4FA CDB\n%s", cdbPath->Buffer);
            buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 103, cdbButtonText->Buffer };
        }
        if (ntsdPath = PhFindDebuggerPath(L"ntsd.exe"))
        {
            ntsdButtonText = PhFormatString(L"\U0001F4FA NTSD\n%s", ntsdPath->Buffer);
            buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 105, ntsdButtonText->Buffer };
        }

        // Always add registry debugger option
        if (registryDebuggerPath)
        {
            registryButtonText = PhFormatString(
                L"\U00002699 (System Default)\n%s",
                registryDebuggerPath->Buffer
                );
            buttons[buttonCount++] = (TASKDIALOG_BUTTON){ 106, registryButtonText->Buffer };
        }

        RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
        config.cbSize = sizeof(TASKDIALOGCONFIG);
        config.hwndParent = WindowHandle;
        config.dwFlags = TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS | TDF_POSITION_RELATIVE_TO_WINDOW | TDF_CAN_BE_MINIMIZED;
        config.hMainIcon = PhGetApplicationIcon(FALSE, PhGetWindowDpi(WindowHandle));
        config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
        config.pszWindowTitle = PhApplicationName;
        config.pszMainInstruction = L"Select a system debugger to use for this process:";
        config.pszContent = L"You can choose from the installed debugging tools below.";
        config.cButtons = buttonCount;
        config.pButtons = buttons;

        if (PhShowTaskDialog(&config, &debuggerChoice, NULL, NULL) && debuggerChoice != 0)
        {
            switch (debuggerChoice)
            {
            case 101:
                debuggerCommand = windbgPath;
                windbgPath = NULL;
                break;
            case 102:
                debuggerCommand = windbgPreviewPath;
                windbgPreviewPath = NULL;
                break;
            case 103:
                debuggerCommand = cdbPath;
                cdbPath = NULL;
                break;
            case 105:
                debuggerCommand = ntsdPath;
                ntsdPath = NULL;
                break;
            case 106:
                debuggerCommand = registryDebuggerPath;
                registryDebuggerPath = NULL;
                break;
            //case 107:
            //    debuggerCommand = vs2026Path;
            //    vs2026Path = NULL;
            //    break;
            //case 108:
            //    debuggerCommand = vs2022Path;
            //    vs2022Path = NULL;
            //    break;
            }
        }

        PhClearReference(&windbgPath);
        PhClearReference(&windbgPreviewPath);
        //PhClearReference(&vs2026Path);
        //PhClearReference(&vs2022Path);
        PhClearReference(&cdbPath);
        PhClearReference(&ntsdPath);
        PhClearReference(&windbgButtonText);
        PhClearReference(&windbgPreviewButtonText);
        PhClearReference(&cdbButtonText);
        PhClearReference(&ntsdButtonText);
        PhClearReference(&registryButtonText);
    }

    PhClearReference(&registryDebuggerPath);

    if (!debuggerCommand || debuggerChoice == 0)
    {
        // User cancelled
        return FALSE;
    }

    PhInitializeStringBuilder(&commandLineBuilder, debuggerCommand->Length + 30);
    PhAppendCharStringBuilder(&commandLineBuilder, L'"');
    PhAppendStringBuilder(&commandLineBuilder, &debuggerCommand->sr);
    PhAppendCharStringBuilder(&commandLineBuilder, L'"');

    switch (debuggerChoice)
    {
    case 101:
    case 102:
    case 103:
    case 105:
    case 106:
        PhAppendFormatStringBuilder(&commandLineBuilder, L" -p %lu", HandleToUlong(Process->ProcessId));
        break;
    case 107:
    case 108:
        PhAppendFormatStringBuilder(&commandLineBuilder, L" /JITDebug /JITDebugParam %lx", HandleToUlong(Process->ProcessId));
        break;
    }

    commandLine = PhFinalStringBuilderString(&commandLineBuilder);

    status = PhCreateProcessWin32(
        NULL,
        PhGetString(commandLine),
        NULL,
        NULL,
        0,
        NULL,
        NULL,
        NULL
        );

    PhDeleteStringBuilder(&commandLineBuilder);
    PhDereferenceObject(debuggerCommand);

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"debug", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Reduce the working set of a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \return BOOLEAN TRUE if the operation succeeded for all processes, FALSE if one or more failed.
 */
BOOLEAN PhUiReduceWorkingSetProcesses(
    _In_ HWND WindowHandle,
    _In_ CONST PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    ULONG i;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        status = PhOpenProcess(
            &processHandle,
            PROCESS_SET_QUOTA,
            Processes[i]->ProcessId
            );

        if ((status == STATUS_ACCESS_DENIED) && (KsiLevel() == KphLevelMax))
        {
            status = PhOpenProcess(
                &processHandle,
                PROCESS_QUERY_LIMITED_INFORMATION, // HACK for KphProcessEmptyWorkingSet (dmex)
                Processes[i]->ProcessId
                );
        }

        if (NT_SUCCESS(status))
        {
            status = PhSetProcessEmptyWorkingSet(processHandle);
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorProcess(WindowHandle, L"reduce the working set of", Processes[i], status, 0))
                break;
        }
    }

    return success;
}

/**
 * Empty the working set of a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \return BOOLEAN TRUE if the operation succeeded for all processes, FALSE if one or more failed.
 */
BOOLEAN PhUiSetEmptyWorkingSetProcesses(
    _In_ HWND WindowHandle,
    _In_ CONST PPH_PROCESS_ITEM* Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    ULONG i;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        status = PhOpenProcess(
            &processHandle,
            PROCESS_VM_OPERATION,
            Processes[i]->ProcessId
            );

        if (NT_SUCCESS(status))
        {
            status = PhSetProcessWorkingSetEmpty(processHandle);
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorProcess(WindowHandle, L"empty the working set of", Processes[i], status, 0))
                break;
        }
    }

    return success;
}

/**
 * Configure activity moderation (Eco/foreground throttling) for a process.
 *
 * \param WindowHandle Parent window for dialogs.
 * \param Process The process item to configure.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetActivityModeration(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    static CONST TASKDIALOG_BUTTON TaskDialogRadioButtonArray[] =
    {
        { SystemActivityModerationStateSystemManaged, L"System managed" },
        { SystemActivityModerationStateUserManagedAllowThrottling, L"Allow activity moderation throttling" },
        { SystemActivityModerationStateUserManagedDisableThrottling, L"Disable activity moderation throttling" },
    };
    static CONST TASKDIALOG_BUTTON TaskDialogButtonArray[] =
    {
        { IDYES, L"Save" },
        { IDCANCEL, L"Cancel" },
    };
    NTSTATUS status;
    SYSTEM_ACTIVITY_MODERATION_APP_SETTINGS activityModerationInfo = { 0 };
    TASKDIALOGCONFIG config;
    ULONG buttonId;
    ULONG moderationState;
    LARGE_INTEGER startTime;
    LARGE_INTEGER currentTime;
    SYSTEMTIME startTimeFields;
    PPH_STRING startTimeRelativeString = NULL;
    PPH_STRING startTimeString = NULL;

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.dwFlags = TDF_USE_HICON_MAIN | TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED | TDF_POSITION_RELATIVE_TO_WINDOW;
    config.hMainIcon = PhGetApplicationIcon(FALSE, PhGetWindowDpi(WindowHandle));
    config.pszWindowTitle = PhApplicationName;
    config.pszMainInstruction = L"Select the process activity moderation throttling state.";
    config.nDefaultButton = IDCANCEL;
    config.pRadioButtons = TaskDialogRadioButtonArray;
    config.cRadioButtons = RTL_NUMBER_OF(TaskDialogRadioButtonArray);
    config.pButtons = TaskDialogButtonArray;
    config.cButtons = RTL_NUMBER_OF(TaskDialogButtonArray);
    config.hwndParent = WindowHandle;
    config.cxWidth = 220;

    if (PhIsNullOrEmptyString(Process->FileName))
        return TRUE;

    status = PhGetProcessActivityModerationState(
        &Process->FileName->sr,
        &activityModerationInfo
        );

    if (NT_SUCCESS(status))
    {
        config.nDefaultRadioButton = activityModerationInfo.ModerationState;

        PhQuerySystemTime(&currentTime);

        if (activityModerationInfo.LastUpdatedTime.QuadPart < currentTime.QuadPart)
        {
            startTime = activityModerationInfo.LastUpdatedTime;
            startTimeRelativeString = PH_AUTO(PhFormatTimeSpanRelative(currentTime.QuadPart - startTime.QuadPart));

            PhLargeIntegerToLocalSystemTime(&startTimeFields, &startTime);
            startTimeString = PhaFormatDateTime(&startTimeFields);
        }
    }
    else
    {
        config.nDefaultRadioButton = SystemActivityModerationStateSystemManaged;
    }

    config.pszContent = PhaFormatString(
        L"System-managed activity moderation settings are automatically removed by Windows when the executable is deleted or was last executed more than 7 days ago.\r\n\r\n"
        L"Image: %s\r\nUpdated: %s",
        PH_AUTO_T(PH_STRING, PhGetBaseName(Process->FileName))->Buffer,
        (startTimeRelativeString && startTimeString) ? PhaFormatString(L"%s ago (%s)", PhGetString(startTimeRelativeString), PhGetString(startTimeString))->Buffer : L"N/A"
        )->Buffer;

    if (PhShowTaskDialog(
        &config,
        &buttonId,
        &moderationState,
        NULL
        ) && buttonId == IDYES)
    {
        if (Process->IsPackagedProcess)
        {
            status = PhSetProcessActivityModerationState(
                &Process->FileName->sr,
                SystemActivityModerationAppTypePackaged,
                moderationState
                );
        }
        else
        {
            status = PhSetProcessActivityModerationState(
                &Process->FileName->sr,
                SystemActivityModerationAppTypeClassic,
                moderationState
                );
        }
    }
    else
    {
        status = STATUS_SUCCESS;
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set background activity moderation for", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Enable or disable token virtualization for the specified process.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Process The process item to operate on.
 * \param Enable TRUE to enable virtualization, FALSE to disable.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetVirtualizationProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ BOOLEAN Enable
    )
{
    NTSTATUS status;
    BOOLEAN cont = FALSE;
    HANDLE tokenHandle;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        cont = PhShowConfirmMessage(
            WindowHandle,
            L"set",
            L"virtualization for the process",
            L"Enabling or disabling virtualization for a process may "
            L"alter its functionality and produce undesirable effects.",
            FALSE
            );
    }
    else
    {
        cont = TRUE;
    }

    if (!cont)
        return FALSE;

    if (Process->QueryHandle)
    {
        if (NT_SUCCESS(status = PhOpenProcessToken(
            Process->QueryHandle,
            TOKEN_WRITE,
            &tokenHandle
            )))
        {
            status = PhSetTokenIsVirtualizationEnabled(tokenHandle, Enable);
            NtClose(tokenHandle);
        }
    }
    else
    {
        status = STATUS_INVALID_HANDLE;
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set virtualization for", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Toggle break-on-termination (critical process) for a process.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Process The process item to operate on.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetCriticalProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    HANDLE processHandle;
    BOOLEAN breakOnTermination;

    status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_INFORMATION | PROCESS_SET_INFORMATION,
        Process->ProcessId
        );

    if (NT_SUCCESS(status))
    {
        status = PhGetProcessBreakOnTermination(
            processHandle,
            &breakOnTermination
            );

        if (NT_SUCCESS(status))
        {
            if (!breakOnTermination && (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"enable",
                L"critical status on the process",
                L"If the process ends, the operating system will shut down immediately.",
                TRUE
                )))
            {
                status = PhSetProcessBreakOnTermination(processHandle, TRUE);
            }
            else if (breakOnTermination && (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                WindowHandle,
                L"disable",
                L"critical status on the process",
                NULL,
                FALSE
                )))
            {
                status = PhSetProcessBreakOnTermination(processHandle, FALSE);
            }
        }

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set critical status for", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Enable or disable Eco mode for a process (power throttling).
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Process The process item to operate on.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetEcoModeProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    HANDLE processHandle;
    POWER_THROTTLING_PROCESS_STATE powerThrottlingState;

    status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_INFORMATION,
        Process->ProcessId
        );

    if (NT_SUCCESS(status))
    {
        status = PhGetProcessPowerThrottlingState(
            processHandle,
            &powerThrottlingState
            );

        if (NT_SUCCESS(status))
        {
            if (!(
                FlagOn(powerThrottlingState.ControlMask, POWER_THROTTLING_PROCESS_EXECUTION_SPEED) &&
                FlagOn(powerThrottlingState.StateMask, POWER_THROTTLING_PROCESS_EXECUTION_SPEED)
                ))
            {
                if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                    WindowHandle,
                    L"enable",
                    L"Eco mode for this process",
                    L"Eco mode will lower process priority and improve power efficiency but may cause instability in some processes.",
                    FALSE
                    ))
                {
                    // Taskmgr sets the process priority to idle before enabling 'Eco mode'. (dmex)
                    PhSetProcessPriorityClass(processHandle, PROCESS_PRIORITY_CLASS_IDLE);

                    //
                    // Turn PROCESS_EXECUTION_SPEED throttling on.
                    //
                    status = PhSetProcessPowerThrottlingState(
                        processHandle,
                        POWER_THROTTLING_PROCESS_EXECUTION_SPEED,
                        POWER_THROTTLING_PROCESS_EXECUTION_SPEED
                        );
                }
            }
            else
            {
                //if (!PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) || PhShowConfirmMessage(
                //    WindowHandle,
                //    L"disable",
                //    L"Eco mode for this process",
                //    L"Eco mode will lower process priority and improve power efficiency but may cause instability in some processes.",
                //    FALSE
                //    ))
                {
                    // Taskmgr does not properly restore the original priority after it has exited
                    // and you later decide to disable 'Eco mode', so we'll restore normal priority
                    // which isn't quite correct but still way better than what taskmgr does. (dmex)
                    PhSetProcessPriorityClass(processHandle, PROCESS_PRIORITY_CLASS_NORMAL);

                    //
                    // Let system manage all power throttling.
                    //
                    status = PhSetProcessPowerThrottlingState(processHandle, 0, 0);
                }
            }
        }

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set Eco mode for", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Toggle the "execution required" state for a process (prevent PLM suspension/termination).
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Process The process item to operate on.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetExecutionRequiredProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        if (!PhShowConfirmMessage(
            WindowHandle,
            L"change the execution required state",
            PhaConcatStrings2(L"of ", Process->ProcessName->Buffer)->Buffer,
            L"The process continues to run instead of being suspended or terminated by process lifetime management (PLM).",
            FALSE
            ))
        {
            return FALSE;
        }
    }

    if (PhIsProcessExecutionRequired(Process->ProcessId))
    {
        status = PhProcessExecutionRequiredDisable(Process->ProcessId);
    }
    else
    {
        status = PhProcessExecutionRequiredEnable(Process->ProcessId);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"create execution required state for", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Detach the debugger from a process.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Process The process item to operate on.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiDetachFromDebuggerProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    NTSTATUS status;
    HANDLE processHandle;
    HANDLE debugObjectHandle;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_INFORMATION | PROCESS_SUSPEND_RESUME,
        Process->ProcessId
        )))
    {
        if (NT_SUCCESS(status = PhGetProcessDebugObject(
            processHandle,
            &debugObjectHandle
            )))
        {
            // Disable kill-on-close.
            if (NT_SUCCESS(status = PhSetDebugKillProcessOnExit(
                debugObjectHandle,
                FALSE
                )))
            {
                status = NtRemoveProcessDebug(processHandle, debugObjectHandle);
            }

            NtClose(debugObjectHandle);
        }

        NtClose(processHandle);
    }

    if (status == STATUS_PORT_NOT_SET)
    {
        PhShowInformation2(WindowHandle, L"Unable to detach the debugger.", L"%s", L"The process is not being debugged.");
        return FALSE;
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"detach debugger from", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Load a DLL into the target process.
 *
 * \param WindowHandle Parent window for dialogs.
 * \param Process The process item to load the DLL into.
 * \return BOOLEAN TRUE on success, FALSE on failure or cancel.
 */
BOOLEAN PhUiLoadDllProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process
    )
{
    static PH_FILETYPE_FILTER filters[] =
    {
        { L"DLL files (*.dll)", L"*.dll" },
        { L"All files (*.*)", L"*.*" }
    };

    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HANDLE processHandle = NULL;
    PVOID fileDialog;
    PPH_STRING fileName;

    fileDialog = PhCreateOpenFileDialog();
    PhSetFileDialogOptions(fileDialog, PH_FILEDIALOG_DONTADDTORECENT);
    PhSetFileDialogFilter(fileDialog, filters, RTL_NUMBER_OF(filters));

    if (!PhShowFileDialog(WindowHandle, fileDialog))
    {
        PhFreeFileDialog(fileDialog);
        return FALSE;
    }

    fileName = PH_AUTO(PhGetFileDialogFileName(fileDialog));
    PhFreeFileDialog(fileDialog);

    // Windows 8 requires ALL_ACCESS for PLM execution requests. (dmex)
    if (WindowsVersion >= WINDOWS_8 && WindowsVersion <= WINDOWS_8_1)
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_ALL_ACCESS,
            Process->ProcessId
            );
    }

    // Windows 10 and above require SET_LIMITED for PLM execution requests. (dmex)
    if (!NT_SUCCESS(status))
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_LIMITED_INFORMATION |
            PROCESS_QUERY_INFORMATION | PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
            PROCESS_VM_READ | PROCESS_VM_WRITE | SYNCHRONIZE,
            Process->ProcessId
            );
    }

    if (NT_SUCCESS(status))
    {
        status = PhLoadDllProcess(
            processHandle,
            &fileName->sr,
            5000
            );

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"load the DLL into", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Set I/O priority for a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \param IoPriority The IO priority hint to set.
 * \return BOOLEAN TRUE if the operation succeeded for all processes, FALSE otherwise.
 */
BOOLEAN PhUiSetIoPriorityProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses,
    _In_ IO_PRIORITY_HINT IoPriority
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SET_INFORMATION,
            Processes[i]->ProcessId
            )))
        {
            if (Processes[i]->ProcessId != SYSTEM_PROCESS_ID)
            {
                status = PhSetProcessIoPriority(processHandle, IoPriority);
            }
            else
            {
                // See comment in PhUiSetPriorityClassProcesses.
                status = STATUS_UNSUCCESSFUL;
            }

            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            // The operation may have failed due to the lack of SeIncreaseBasePriorityPrivilege.
            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to set the I/O priority of ", Processes[i]->ProcessName->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlProcess(Processes[i]->ProcessId, PhSvcControlProcessIoPriority, IoPriority)))
                        success = TRUE;
                    else
                        PhpShowErrorProcess(WindowHandle, L"set the I/O priority of", Processes[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorProcess(WindowHandle, L"set the I/O priority of", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Set page priority for a process.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Process The process item to operate on.
 * \param PagePriority Page priority value to set.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetPagePriorityProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ ULONG PagePriority
    )
{
    NTSTATUS status;
    HANDLE processHandle;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SET_INFORMATION,
        Process->ProcessId
        )))
    {
        if (Process->ProcessId != SYSTEM_PROCESS_ID)
        {
            status = PhSetProcessPagePriority(processHandle, PagePriority);
        }
        else
        {
            // See comment in PhUiSetPriorityClassProcesses.
            status = STATUS_UNSUCCESSFUL;
        }

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set the page priority of", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Set the priority class for a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \param PriorityClass Priority class value to set.
 * \return BOOLEAN TRUE if the operation succeeded for all processes, FALSE otherwise.
 */
BOOLEAN PhUiSetPriorityClassProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses,
    _In_ ULONG PriorityClass
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SET_INFORMATION,
            Processes[i]->ProcessId
            )))
        {
            if (Processes[i]->ProcessId != SYSTEM_PROCESS_ID)
            {
                status = PhSetProcessPriorityClass(processHandle, (UCHAR)PriorityClass);
            }
            else
            {
                // Changing the priority of System can lead to a BSOD on some versions of Windows,
                // so disallow this.
                status = STATUS_UNSUCCESSFUL;
            }

            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            // The operation may have failed due to the lack of SeIncreaseBasePriorityPrivilege.
            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to set the priority class of ", Processes[i]->ProcessName->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlProcess(Processes[i]->ProcessId, PhSvcControlProcessPriority, PriorityClass)))
                        success = TRUE;
                    else
                        PhpShowErrorProcess(WindowHandle, L"set the priority class of", Processes[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorProcess(WindowHandle, L"set the priority class of", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Set or clear priority boost for a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \param PriorityBoost TRUE to enable boost, FALSE to disable.
 * \return BOOLEAN TRUE if the operation succeeded for all processes, FALSE otherwise.
 */
BOOLEAN PhUiSetBoostPriorityProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM* Processes,
    _In_ ULONG NumberOfProcesses,
    _In_ BOOLEAN PriorityBoost
    )
{
    BOOLEAN success = TRUE;
    ULONG i;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SET_INFORMATION,
            Processes[i]->ProcessId
            )))
        {
            status = PhSetProcessPriorityBoost(processHandle, PriorityBoost);
            NtClose(processHandle);

            if (!NT_SUCCESS(status))
            {
                success = FALSE;

                if (!PhpShowErrorProcess(WindowHandle, L"change boost priority of", Processes[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Set or clear priority boost for a single process.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Process The process item to operate on.
 * \param PriorityBoost TRUE to enable boost, FALSE to disable.
 * \return BOOLEAN TRUE on success, FALSE on failure.
 */
BOOLEAN PhUiSetBoostPriorityProcess(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM Process,
    _In_ BOOLEAN PriorityBoost
    )
{
    NTSTATUS status;
    HANDLE processHandle;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_SET_INFORMATION,
        Process->ProcessId
        )))
    {
        status = PhSetProcessPriorityBoost(processHandle, PriorityBoost);
        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorProcess(WindowHandle, L"set the boost priority of", Process, status, 0);
        return FALSE;
    }

    return TRUE;
}

#pragma region Action Progress Dialog

/**
 * Appends the display name of an action item to a string builder.
 *
 * \param StringBuilder The string builder receiving the name.
 * \param Item The action item.
 */
typedef _Function_class_(PH_UI_ACTION_FORMAT_NAME)
VOID NTAPI PH_UI_ACTION_FORMAT_NAME(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PVOID Item
    );
typedef PH_UI_ACTION_FORMAT_NAME* PPH_UI_ACTION_FORMAT_NAME;

/**
 * Performs an action on a single item through phsvc (elevated).
 *
 * \param Item The action item.
 * \param Command The action command code.
 * \return NTSTATUS.
 */
typedef _Function_class_(PH_UI_ACTION_ELEVATED_CALLBACK)
NTSTATUS NTAPI PH_UI_ACTION_ELEVATED_CALLBACK(
    _In_ PVOID Item,
    _In_ ULONG Command
    );
typedef PH_UI_ACTION_ELEVATED_CALLBACK* PPH_UI_ACTION_ELEVATED_CALLBACK;

/**
 * Describes the item-type specific behavior of the action progress dialog.
 */
typedef struct _PH_UI_ACTION_PROGRESS_VTABLE
{
    PPH_UI_ACTION_ELEVATED_CALLBACK ElevatedActionCallback;
    PPH_UI_ACTION_FORMAT_NAME FormatNameCallback;

    PCWSTR ObjectSingular; // "the selected service"
    PCWSTR ObjectPlural;   // "the selected services"
    PCWSTR ObjectCollection; // "services"
} PH_UI_ACTION_PROGRESS_VTABLE, *PPH_UI_ACTION_PROGRESS_VTABLE;

typedef struct _PH_UI_ACTION_PROGRESS_DIALOG
{
    HWND WindowHandle;
    HWND ParentWindowHandle;

    PCWSTR Verb;
    PCWSTR Message;

    PPH_STRING StatusMessage;
    PPH_STRING StatusContent;

    PPH_LIST ItemList;
    PPH_LIST ResultList;

    volatile LONG RequireElevation;
    union
    {
        BOOLEAN Flags;
        struct
        {
            BOOLEAN Warning : 1;
            BOOLEAN NoConfirmation : 1;
            BOOLEAN Spare : 6;
        };
    };

    WNDPROC OldWndProc;
    CONST PH_UI_ACTION_PROGRESS_VTABLE* Vtable;
    PUSER_THREAD_START_ROUTINE ActionCallback;
    ULONG ActionCommand;
} PH_UI_ACTION_PROGRESS_DIALOG, *PPH_UI_ACTION_PROGRESS_DIALOG;

typedef struct _PH_UI_ACTION_ITEM
{
    NTSTATUS Status;
    PVOID Item;
} PH_UI_ACTION_ITEM, *PPH_UI_ACTION_ITEM;

#define WM_PHSVC_ERROR (WM_APP + 1)
#define WM_PHSVC_EXIT (WM_APP + 2)

VOID PhShowActionProgressDialogStatusPage(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    );
#pragma endregion

/**
 * Internal function to initialize text for the service progress dialog.
 *
 * \param Context A pointer to the service progress dialog context.
 * \param Verb A pointer to a string that receives the lowercase verb.
 * \param VerbCaps A pointer to a string that receives the capitalized verb.
 * \param Action A pointer to a string that receives the action text.
 * \param Object A pointer to a string that receives the object text.
 */
VOID PhpShowActionProgressInitializeText(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context,
    _Out_ PPH_STRING* Verb,
    _Out_ PPH_STRING* VerbCaps,
    _Out_ PPH_STRING* Action,
    _Out_ PCWSTR* Object
    )
{
    if (Context->ItemList->Count == 1)
        *Object = Context->Vtable->ObjectSingular;
    else
        *Object = Context->Vtable->ObjectPlural;

    // Make sure the verb is all lowercase.
    *Verb = PhaLowerString(PhaCreateString(Context->Verb));

    // "terminate" -> "Terminate"
    *VerbCaps = PhaDuplicateString(*Verb);
    if (!PhIsNullOrEmptyString(*VerbCaps)) (*VerbCaps)->Buffer[0] = PhUpcaseUnicodeChar((*VerbCaps)->Buffer[0]);

    // "terminate", "the process" -> "terminate the process"
    *Action = PhaConcatStrings(3, (*Verb)->Buffer, L" ", *Object);
}

/**
 * Callback function for the service error task dialog.
 *
 * \param WindowHandle A handle to the task dialog window.
 * \param WindowMessage The window message.
 * \param wParam The word parameter.
 * \param lParam The long parameter.
 * \param Context The callback context.
 * \return HRESULT S_OK.
 */
HRESULT CALLBACK PhpUiActionErrorDialogCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context = (PPH_UI_ACTION_PROGRESS_DIALOG)Context;

    switch (WindowMessage)
    {
    case TDN_NAVIGATED:
        {
            if (InterlockedCompareExchange(&context->RequireElevation, FALSE, FALSE))
            {
                SendMessage(WindowHandle, TDM_SET_BUTTON_ELEVATION_REQUIRED_STATE, IDYES, TRUE);
            }
        }
        break;
    case TDN_BUTTON_CLICKED:
        {
            ULONG buttonId = (ULONG)wParam;

            if (buttonId == IDYES || buttonId == IDRETRY)
            {
                PhShowActionProgressDialogStatusPage(context);
                return S_FALSE;
            }
        }
        break;
    }

    return S_OK;
}

/**
 * Navigates the service progress dialog to the error page.
 *
 * \param Context A pointer to the service progress dialog context.
 * \param MainInstruction The main instruction text.
 * \param MainContent The main content text.
 */
VOID PhUiNavigateActionErrorDialogPage(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context,
    _In_ PPH_STRING MainInstruction,
    _In_opt_ PPH_STRING MainContent
    )
{
    static CONST TASKDIALOG_BUTTON buttons[2] =
    {
        { IDRETRY, L"Retry" },
        { IDNO, L"Close" }
    };
    static CONST TASKDIALOG_BUTTON buttonsElevation[2] =
    {
        { IDYES, L"Continue" },
        { IDNO, L"Cancel" },
    };
    TASKDIALOGCONFIG config;

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    config.pszWindowTitle = PhApplicationName;
    config.pszMainIcon = TD_ERROR_ICON;
    config.lpCallbackData = (LONG_PTR)Context;
    config.pfCallback = PhpUiActionErrorDialogCallbackProc;
    config.pszMainInstruction = PhGetString(MainInstruction);
    if (MainContent) config.pszContent = PhGetString(MainContent);
    config.cxWidth = 200;

    if (InterlockedCompareExchange(&Context->RequireElevation, FALSE, FALSE))
    {
        config.cButtons = RTL_NUMBER_OF(buttonsElevation);
        config.pButtons = buttonsElevation;
        config.nDefaultButton = IDYES;
    }
    else
    {
        config.cButtons = RTL_NUMBER_OF(buttons);
        config.pButtons = buttons;
        config.nDefaultButton = IDNO;
    }

    PhTaskDialogNavigatePage(Context->WindowHandle, &config);
}

/**
 * Navigates the service progress dialog to the complete state.
 *
 * \param Context A pointer to the service progress dialog context.
 */
VOID PhUiNavigateActionCompleteDialogPage(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    PostMessage(Context->WindowHandle, WM_PHSVC_EXIT, 0, 0);
}

/**
 * Navigates the service progress dialog to the error page from a background thread.
 *
 * \param Context A pointer to the service progress dialog context.
 */
VOID PhUiNavigateActionErrorDialogPageFromThread(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    PostMessage(Context->WindowHandle, WM_PHSVC_ERROR, 0, 0);
}

static PPH_UI_ACTION_ITEM PhpFindActionProgressResult(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context,
    _In_ PVOID Item
    )
{
    if (!Context->ResultList)
        return NULL;

    for (ULONG i = 0; i < Context->ResultList->Count; i++)
    {
        PPH_UI_ACTION_ITEM result = Context->ResultList->Items[i];

        if (result->Item == Item)
            return result;
    }

    return NULL;
}

static PPH_UI_ACTION_ITEM PhpAddActionProgressResult(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context,
    _In_ PVOID Item,
    _In_ NTSTATUS Status
    )
{
    PPH_UI_ACTION_ITEM result;

    result = PhAllocateZero(sizeof(PH_UI_ACTION_ITEM));
    result->Item = Item;
    result->Status = Status;

    PhAddItemList(Context->ResultList, result);

    return result;
}

static BOOLEAN PhpIsActionProgressAccessDenied(
    _In_ NTSTATUS Status
    )
{
    return Status == STATUS_ACCESS_DENIED || Status == STATUS_PRIVILEGE_NOT_HELD;
}

static VOID PhpAppendActionProgressResultText(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context,
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PPH_UI_ACTION_ITEM Result
    )
{
    Context->Vtable->FormatNameCallback(StringBuilder, Result->Item);

    PhAppendStringBuilder2(StringBuilder, L": ");

    if (NT_SUCCESS(Result->Status))
    {
        PhAppendStringBuilder2(StringBuilder, L"Completed");
    }
    else
    {
        PPH_STRING statusMessage;

        PhAppendFormatStringBuilder(StringBuilder, L"(0x%lx) ", Result->Status);

        statusMessage = PhGetStatusMessage(Result->Status, 0);

        if (!PhIsNullOrEmptyString(statusMessage))
        {
            PhAppendStringBuilder(StringBuilder, &statusMessage->sr);
            PhDereferenceObject(statusMessage);
        }
    }
}

/**
 * Callback function for pending action operations.
 *
 * \param Context A pointer to the action progress dialog context.
 * \return NTSTATUS.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhpUiActionPendingStartCallback(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    BOOLEAN hasFailures = FALSE;
    BOOLEAN retryWithElevation;

    if (!Context->ResultList)
        Context->ResultList = PhCreateList(Context->ItemList->Count);

    retryWithElevation = !!InterlockedCompareExchange(&Context->RequireElevation, FALSE, FALSE);

    if (retryWithElevation)
    {
        BOOLEAN connected;

        if (PhpElevationLevelAndConnectToPhSvc(Context->WindowHandle, &connected) && connected)
        {
            for (ULONG i = 0; i < Context->ItemList->Count; i++)
            {
                PVOID item = Context->ItemList->Items[i];
                PPH_UI_ACTION_ITEM result;
                NTSTATUS status;

                result = PhpFindActionProgressResult(Context, item);

                if (result && !PhpIsActionProgressAccessDenied(result->Status))
                    continue;

                status = Context->Vtable->ElevatedActionCallback(
                    item,
                    Context->ActionCommand
                    );

                if (result)
                {
                    result->Status = status;
                }
                else
                {
                    PhpAddActionProgressResult(Context, item, status);
                }
            }

            PhUiDisconnectFromPhSvc();
        }
        else
        {
            PhUiNavigateActionCompleteDialogPage(Context);
            goto CleanupExit;
        }
    }
    else
    {
        for (ULONG i = 0; i < Context->ItemList->Count; i++)
        {
            PVOID item = Context->ItemList->Items[i];
            PPH_UI_ACTION_ITEM result;
            NTSTATUS status;

            result = PhpFindActionProgressResult(Context, item);

            if (result && NT_SUCCESS(result->Status))
                continue;

            status = Context->ActionCallback(item);

            if (result)
            {
                result->Status = status;
            }
            else
            {
                PhpAddActionProgressResult(Context, item, status);
            }
        }
    }

    InterlockedExchange(&Context->RequireElevation, FALSE);

    for (ULONG i = 0; i < Context->ResultList->Count; i++)
    {
        PPH_UI_ACTION_ITEM result = Context->ResultList->Items[i];

        if (!NT_SUCCESS(result->Status))
        {
            hasFailures = TRUE;

            if (!retryWithElevation && !PhGetOwnTokenAttributes().Elevated && PhpIsActionProgressAccessDenied(result->Status))
            {
                InterlockedExchange(&Context->RequireElevation, TRUE);
            }
        }
    }

    if (hasFailures)
    {
        PH_STRING_BUILDER stringBuilder;

        PhInitializeStringBuilder(&stringBuilder, 0x50);

        for (ULONG i = 0; i < Context->ResultList->Count; i++)
        {
            PhpAppendActionProgressResultText(
                Context,
                &stringBuilder,
                Context->ResultList->Items[i]
                );
            PhAppendStringBuilder2(&stringBuilder, L"\r\n");
        }

        if (stringBuilder.String->Length != 0)
        {
            PhRemoveEndStringBuilder(&stringBuilder, 2);
        }

        if (InterlockedCompareExchange(&Context->RequireElevation, FALSE, FALSE))
        {
            PhAppendStringBuilder2(&stringBuilder, L"\r\n\r\n");
            PhAppendStringBuilder2(&stringBuilder, L"You will need to provide administrator permission. "
                L"Click Continue to complete this operation.");
        }

        {
            PPH_STRING message;
            PPH_STRING content;

            message = PhFormatString(L"Unable to %s one or more %s:", Context->Verb, Context->Vtable->ObjectCollection);
            content = PhFinalStringBuilderString(&stringBuilder);

            {
                PPH_STRING oldMessage = InterlockedExchangePointer(&Context->StatusMessage, message);
                PPH_STRING oldContent = InterlockedExchangePointer(&Context->StatusContent, content);

                PhClearReference(&oldMessage);
                PhClearReference(&oldContent);
            }

            PhUiNavigateActionErrorDialogPageFromThread(Context);
        }
    }
    else
    {
        PhUiNavigateActionCompleteDialogPage(Context);
    }

CleanupExit:
    PhDereferenceObject(Context);

    return STATUS_SUCCESS;
}

/**
 * Callback function for the service progress task dialog.
 *
 * \param WindowHandle A handle to the task dialog window.
 * \param WindowMessage The window message.
 * \param wParam The word parameter.
 * \param lParam The long parameter.
 * \param Context The callback context.
 * \return HRESULT.
 */
HRESULT CALLBACK PhpUiActionProgressDialogCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context = (PPH_UI_ACTION_PROGRESS_DIALOG)Context;

    switch (WindowMessage)
    {
    case TDN_NAVIGATED:
        {
            SendMessage(WindowHandle, TDM_SET_MARQUEE_PROGRESS_BAR, TRUE, 0);
            SendMessage(WindowHandle, TDM_SET_PROGRESS_BAR_MARQUEE, TRUE, 1);

            PhReferenceObject(context);
            PhCreateThread2(PhpUiActionPendingStartCallback, context);
        }
        break;
    case TDN_BUTTON_CLICKED:
        {
            ULONG buttonId = (ULONG)wParam;

            if (buttonId != IDCANCEL)
            {
                return S_FALSE;
            }
        }
        break;
    }

    return S_OK;
}

/**
 * Shows the status page of the service progress dialog.
 *
 * \param Context A pointer to the service progress dialog context.
 */
VOID PhShowActionProgressDialogStatusPage(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    TASKDIALOGCONFIG config;
    PPH_STRING verb;
    PPH_STRING verbCaps;
    PPH_STRING action;
    PCWSTR object;

    PhpShowActionProgressInitializeText(Context, &verb, &verbCaps, &action, &object);

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_SHOW_MARQUEE_PROGRESS_BAR | TDF_CAN_BE_MINIMIZED;
    config.pszWindowTitle = PhApplicationName;
    config.pszMainIcon = TD_INFORMATION_ICON;
    config.dwCommonButtons = TDCBF_CANCEL_BUTTON;
    config.lpCallbackData = (LONG_PTR)Context;
    config.pfCallback = PhpUiActionProgressDialogCallbackProc;
    config.pszMainInstruction = PhaConcatStrings(5, L"Attempting to ", PhGetString(verb), L" ", object, L"...")->Buffer;
    config.cxWidth = 200;

    PhTaskDialogNavigatePage(Context->WindowHandle, &config);
}

/**
 * Callback function for the service confirmation task dialog.
 *
 * \param WindowHandle A handle to the task dialog window.
 * \param WindowMessage The window message.
 * \param wParam The word parameter.
 * \param lParam The long parameter.
 * \param Context The callback context.
 * \return HRESULT.
 */
HRESULT CALLBACK PhpUiActionConfirmDialogCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context = (PPH_UI_ACTION_PROGRESS_DIALOG)Context;

    switch (WindowMessage)
    {
    case TDN_BUTTON_CLICKED:
        {
            ULONG buttonId = (ULONG)wParam;

            if (buttonId == IDYES)
            {
                PhShowActionProgressDialogStatusPage(context);
                return S_FALSE;
            }
        }
        break;
    }

    return S_OK;
}

/**
 * Shows the confirmation message of the service progress dialog.
 *
 * \param Context A pointer to the service progress dialog context.
 */
VOID PhShowActionProgressDialogConfirmMessage(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    TASKDIALOGCONFIG config;
    TASKDIALOG_BUTTON buttons[2];
    PPH_STRING verb;
    PPH_STRING verbCaps;
    PPH_STRING action;
    PCWSTR object;

    PhpShowActionProgressInitializeText(Context, &verb, &verbCaps, &action, &object);

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    config.pszWindowTitle = PhApplicationName;
    config.lpCallbackData = (LONG_PTR)Context;
    config.pfCallback = PhpUiActionConfirmDialogCallbackProc;
    config.pszMainIcon = Context->Warning ? TD_WARNING_ICON : TD_INFORMATION_ICON;
    config.pszMainInstruction = PhaConcatStrings(3, L"Do you want to ", action->Buffer, L"?")->Buffer;
    if (Context->Message) config.pszContent = PhaConcatStrings2(Context->Message, L" Are you sure you want to continue?")->Buffer;

    buttons[0].nButtonID = IDYES;
    buttons[0].pszButtonText = verbCaps->Buffer;
    buttons[1].nButtonID = IDNO;
    buttons[1].pszButtonText = L"Cancel";

    config.cButtons = 2;
    config.pButtons = buttons;
    config.nDefaultButton = IDYES;
    config.cxWidth = 200;

    PhTaskDialogNavigatePage(Context->WindowHandle, &config);
}

/**
 * Window procedure for the service progress task dialog.
 *
 * \param WindowHandle A handle to the task dialog window.
 * \param WindowMessage The window message.
 * \param wParam The word parameter.
 * \param lParam The long parameter.
 * \return LRESULT.
 */
static LRESULT CALLBACK PhpUiActionProgressDialogWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context;
    WNDPROC oldWndProc;

    context = PhGetWindowContext(WindowHandle, MAXCHAR);

    if (!context)
        goto DefaultWndProc;

    oldWndProc = context->OldWndProc;

    switch (WindowMessage)
    {
    case WM_DESTROY:
        {
            PhSetWindowProcedure(WindowHandle, oldWndProc);
            PhRemoveWindowContext(WindowHandle, MAXCHAR);
        }
        break;
    case WM_DPICHANGED:
        {
            PhSetApplicationWindowIconEx(WindowHandle, HIWORD(wParam));
        }
        break;
    case WM_PHSVC_ERROR:
        {
            PPH_STRING message;
            PPH_STRING content;

            message = InterlockedExchangePointer(&context->StatusMessage, NULL);
            content = InterlockedExchangePointer(&context->StatusContent, NULL);

            PhUiNavigateActionErrorDialogPage(
                context,
                message,
                content
                );

            PhClearReference(&message);
            PhClearReference(&content);
        }
        goto DefaultWndProc;
    case WM_PHSVC_EXIT:
        {
            CallWindowProc(oldWndProc, WindowHandle, TDM_CLICK_BUTTON, IDCANCEL, 0);
        }
        goto DefaultWndProc;
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

DefaultWndProc:
    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Callback function for initializing the service progress task dialog.
 *
 * \param WindowHandle A handle to the task dialog window.
 * \param WindowMessage The window message.
 * \param wParam The word parameter.
 * \param lParam The long parameter.
 * \param Context The callback context.
 * \return HRESULT.
 */
HRESULT CALLBACK PhpUiActionInitializeDialogCallbackProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context = (PPH_UI_ACTION_PROGRESS_DIALOG)Context;

    switch (WindowMessage)
    {
    case TDN_DIALOG_CONSTRUCTED:
        {
            context->WindowHandle = WindowHandle;

            PhSetApplicationWindowIconEx(WindowHandle, PhGetWindowDpi(WindowHandle));

            PhCenterWindow(WindowHandle, context->ParentWindowHandle);

            PhRegisterWindowCallback(WindowHandle, PH_PLUGIN_WINDOW_EVENT_TYPE_TOPMOST, NULL);

            context->OldWndProc = PhGetWindowProcedure(WindowHandle);
            PhSetWindowContext(WindowHandle, MAXCHAR, context);
            PhSetWindowProcedure(WindowHandle, PhpUiActionProgressDialogWndProc);

            if (
                PhGetIntegerSetting(SETTING_ENABLE_WARNINGS) &&
                !context->NoConfirmation
                )
            {
                PhShowActionProgressDialogConfirmMessage(context);
            }
            else
            {
                PhShowActionProgressDialogStatusPage(context);
            }

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
        }
        break;
    }

    return S_OK;
}

/**
 * Thread function for showing the service progress dialog.
 *
 * \param Context A pointer to the service progress dialog context.
 * \return NTSTATUS.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PhShowActionProgressDialogThread(
    _In_ PPH_UI_ACTION_PROGRESS_DIALOG Context
    )
{
    PH_AUTO_POOL autoPool;
    TASKDIALOGCONFIG config;

    PhInitializeAutoPool(&autoPool);

    RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
    config.cbSize = sizeof(TASKDIALOGCONFIG);
    config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_CAN_BE_MINIMIZED;
    config.pfCallback = PhpUiActionInitializeDialogCallbackProc;
    config.lpCallbackData = (LONG_PTR)Context;
    config.pszContent = L"Initializing...";
    config.cxWidth = 200;

    PhShowTaskDialog(&config, NULL, NULL, NULL);

    PhDeleteAutoPool(&autoPool);
    PhDereferenceObject(Context);

    return STATUS_SUCCESS;
}

/**
 * Delete procedure for the service progress dialog context.
 *
 * \param Object A pointer to the service progress dialog context.
 * \param Flags Unused.
 */
_Function_class_(PH_TYPE_DELETE_PROCEDURE)
static VOID PhActionProgressContextDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context = Object;

    PhClearReference(&context->StatusMessage);
    PhClearReference(&context->StatusContent);

    if (context->ResultList)
    {
        for (ULONG i = 0; i < context->ResultList->Count; i++)
        {
            PhFree(context->ResultList->Items[i]);
        }

        PhDereferenceObject(context->ResultList);
    }

    PhDereferenceObjects(context->ItemList->Items, context->ItemList->Count);
    PhDereferenceObject(context->ItemList);
}

/**
 * Creates a service progress dialog context.
 *
 * \return PPH_UI_ACTION_PROGRESS_DIALOG The created context.
 */
PPH_UI_ACTION_PROGRESS_DIALOG PhCreateActionProgressContext(
    VOID
    )
{
    static PPH_OBJECT_TYPE PhActionProgressObjectType = NULL;
    static PH_INITONCE PhActionProgressTypeInitOnce = PH_INITONCE_INIT;
    PPH_UI_ACTION_PROGRESS_DIALOG context;

    if (PhBeginInitOnce(&PhActionProgressTypeInitOnce))
    {
        PhActionProgressObjectType = PhCreateObjectType(L"ActionProgressObjectType", 0, PhActionProgressContextDeleteProcedure);
        PhEndInitOnce(&PhActionProgressTypeInitOnce);
    }

    context = PhCreateObject(sizeof(PH_UI_ACTION_PROGRESS_DIALOG), PhActionProgressObjectType);
    RtlZeroMemory(context, sizeof(PH_UI_ACTION_PROGRESS_DIALOG));

    return context;
}

/**
 * Shows the service progress dialog.
 *
 * \param WindowHandle Parent window handle.
 * \param Verb Action verb.
 * \param Message Action message.
 * \param Warning TRUE to show a warning icon.
 * \param Services Array of service items.
 * \param NumberOfServices Number of service items.
 * \param ActionCallback Callback function for the action.
 * \param ActionCommand Action command code.
 */
_Function_class_(PPH_UI_ACTION_FORMAT_NAME)
static VOID NTAPI PhpServiceActionFormatName(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PVOID Item
    )
{
    PPH_SERVICE_ITEM serviceItem = Item;

    if (!PhIsNullOrEmptyString(serviceItem->Name))
        PhAppendStringBuilder(StringBuilder, &serviceItem->Name->sr);
}

_Function_class_(PPH_UI_ACTION_ELEVATED_CALLBACK)
static NTSTATUS NTAPI PhpServiceActionElevatedCallback(
    _In_ PVOID Item,
    _In_ ULONG Command
    )
{
    PPH_SERVICE_ITEM serviceItem = Item;

    return PhSvcCallControlService(
        PhGetString(serviceItem->Name),
        (PHSVC_API_CONTROLSERVICE_COMMAND)Command
        );
}

static CONST PH_UI_ACTION_PROGRESS_VTABLE PhServiceActionVtable =
{
    PhpServiceActionElevatedCallback,
    PhpServiceActionFormatName,
    L"the selected service",
    L"the selected services",
    L"services"
};

VOID PhShowServiceProgressDialog(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_ PCWSTR Message,
    _In_ BOOLEAN Warning,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices,
    _In_ PUSER_THREAD_START_ROUTINE ActionCallback,
    _In_ PHSVC_API_CONTROLSERVICE_COMMAND ActionCommand
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context;

    if (NumberOfServices == 0)
        return;

    PhReferenceObjects(Services, NumberOfServices);

    context = PhCreateActionProgressContext();
    context->ParentWindowHandle = WindowHandle;
    context->Verb = Verb;
    context->Message = Message;
    context->Warning = Warning;
    context->Vtable = &PhServiceActionVtable;
    context->ActionCallback = ActionCallback;
    context->ActionCommand = ActionCommand;
    context->NoConfirmation = ActionCommand == PhSvcControlServiceStart;
    context->ItemList = PhCreateList(NumberOfServices);
    PhAddItemsList(context->ItemList, Services, NumberOfServices);

    PhCreateThread2(PhShowActionProgressDialogThread, context);
}

_Function_class_(PPH_UI_ACTION_FORMAT_NAME)
static VOID NTAPI PhpProcessActionFormatName(
    _Inout_ PPH_STRING_BUILDER StringBuilder,
    _In_ PVOID Item
    )
{
    PPH_PROCESS_ITEM processItem = Item;

    if (PH_IS_FAKE_PROCESS_ID(processItem->ProcessId))
    {
        if (!PhIsNullOrEmptyString(processItem->ProcessName))
            PhAppendStringBuilder(StringBuilder, &processItem->ProcessName->sr);
    }
    else
    {
        PhAppendFormatStringBuilder(
            StringBuilder,
            L"%s (PID %lu)",
            PhGetStringOrDefault(processItem->ProcessName, L"Unknown process"),
            HandleToUlong(processItem->ProcessId)
            );
    }
}

_Function_class_(PPH_UI_ACTION_ELEVATED_CALLBACK)
static NTSTATUS NTAPI PhpProcessActionElevatedCallback(
    _In_ PVOID Item,
    _In_ ULONG Command
    )
{
    PPH_PROCESS_ITEM processItem = Item;

    return PhSvcCallControlProcess(
        processItem->ProcessId,
        (PHSVC_API_CONTROLPROCESS_COMMAND)Command,
        0
        );
}

static CONST PH_UI_ACTION_PROGRESS_VTABLE PhProcessActionVtable =
{
    PhpProcessActionElevatedCallback,
    PhpProcessActionFormatName,
    L"the selected process",
    L"the selected processes",
    L"processes"
};

/**
 * Shows the process progress dialog.
 *
 * \param WindowHandle Parent window handle.
 * \param Verb Action verb.
 * \param Message Action message.
 * \param Warning TRUE to show a warning icon.
 * \param Processes Array of process items.
 * \param NumberOfProcesses Number of process items.
 * \param ActionCallback Callback function for the action.
 * \param ActionCommand Action command code.
 */
VOID PhShowProcessProgressDialog(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_ PCWSTR Message,
    _In_ BOOLEAN Warning,
    _In_ PPH_PROCESS_ITEM* Processes,
    _In_ ULONG NumberOfProcesses,
    _In_ PUSER_THREAD_START_ROUTINE ActionCallback,
    _In_ PHSVC_API_CONTROLPROCESS_COMMAND ActionCommand
    )
{
    PPH_UI_ACTION_PROGRESS_DIALOG context;

    if (NumberOfProcesses == 0)
        return;

    PhReferenceObjects(Processes, NumberOfProcesses);

    context = PhCreateActionProgressContext();
    context->ParentWindowHandle = WindowHandle;
    context->Verb = Verb;
    context->Message = Message;
    context->Warning = Warning;
    context->Vtable = &PhProcessActionVtable;
    context->ActionCallback = ActionCallback;
    context->ActionCommand = ActionCommand;
    context->ItemList = PhCreateList(NumberOfProcesses);
    PhAddItemsList(context->ItemList, Processes, NumberOfProcesses);

    PhCreateThread2(PhShowActionProgressDialogThread, context);
}

/**
 * Shows a confirmation message for service actions.
 *
 * \param WindowHandle Parent window handle.
 * \param Verb Action verb.
 * \param Message Action message.
 * \param Warning TRUE to show a warning icon.
 * \param Services Array of service items.
 * \param NumberOfServices Number of service items.
 * \return BOOLEAN TRUE if the user wants to continue.
 */
static BOOLEAN PhpShowContinueMessageServices(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_ PCWSTR Message,
    _In_ BOOLEAN Warning,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    if (NumberOfServices == 0)
        return FALSE;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        PCWSTR object;

        if (NumberOfServices == 1)
        {
            object = L"the selected service";
        }
        else
        {
            object = L"the selected services";
        }

        return PhShowConfirmMessage(
            WindowHandle,
            Verb,
            object,
            Message,
            Warning
            );
    }
    else
    {
        return TRUE;
    }
}

/**
 * Shows an error message for service actions.
 *
 * \param WindowHandle Parent window handle.
 * \param Verb Action verb.
 * \param Service Service item.
 * \param Status NT status code.
 * \param Win32Result Win32 error code.
 * \return BOOLEAN TRUE if the user wants to continue.
 */
static BOOLEAN PhpShowErrorService(
    _In_ HWND WindowHandle,
    _In_ PWSTR Verb,
    _In_ PPH_SERVICE_ITEM Service,
    _In_ NTSTATUS Status,
    _In_opt_ ULONG Win32Result
    )
{
    return PhShowContinueStatus(
        WindowHandle,
        PhaFormatString(
        L"Unable to %s %s.",
        Verb,
        Service->Name->Buffer
        )->Buffer,
        Status,
        Win32Result
        );
}

/**
 * Callback function for starting a service.
 *
 * \param ServiceItem A pointer to the service item to start.
 * \return NTSTATUS of the operation.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PhUiServiceStartCallback(
    _In_ PPH_SERVICE_ITEM ServiceItem
    )
{
    NTSTATUS status;
    SC_HANDLE serviceHandle;

    status = PhOpenService(
        &serviceHandle,
        SERVICE_START,
        PhGetString(ServiceItem->Name)
        );

    if (NT_SUCCESS(status))
    {
        status = PhStartService(serviceHandle, 0, NULL);

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

BOOLEAN PhUiStartServices(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN allSucceeded = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (PhGetIntegerSetting(SETTING_ENABLE_SERVICE_PROGRESS_DIALOG))
    {
        PhShowServiceProgressDialog(
            WindowHandle,
            L"start",
            L"Starting a service might prevent the system from functioning properly.",
            FALSE,
            Services,
            NumberOfServices,
            PhUiServiceStartCallback,
            PhSvcControlServiceStart
            );
        return FALSE;
    }

    if (!PhpShowContinueMessageServices(
        WindowHandle,
        L"start",
        L"Starting a service might prevent the system from functioning properly.",
        FALSE,
        Services,
        NumberOfServices
        ))
        return FALSE;

    for (i = 0; i < NumberOfServices; i++)
    {
        NTSTATUS status;
        SC_HANDLE serviceHandle;

        success = FALSE;
        status = PhOpenService(&serviceHandle, SERVICE_START, PhGetString(Services[i]->Name));

        if (NT_SUCCESS(status))
        {
            status = PhStartService(serviceHandle, 0, NULL);

            if (NT_SUCCESS(status))
                success = TRUE;

            PhCloseServiceHandle(serviceHandle);
        }

        if (!success)
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to start ", PhGetString(Services[i]->Name))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Services[i]->Name), PhSvcControlServiceStart)))
                        success = TRUE;
                    else
                        PhpShowErrorService(WindowHandle, L"start", Services[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorService(WindowHandle, L"start", Services[i], status, 0))
                    break;
            }
        }

        allSucceeded &= success;
    }

    return allSucceeded && success;

    //BOOLEAN result = TRUE;
    //ULONG i;
    //
    //for (i = 0; i < NumberOfServices; i++)
    //{
    //    SC_HANDLE serviceHandle;
    //    BOOLEAN success = FALSE;
    //
    //    serviceHandle = PhOpenService(PhGetString(Services[i]->Name), SERVICE_START);
    //
    //    if (serviceHandle)
    //    {
    //        if (StartService(serviceHandle, 0, NULL))
    //            success = TRUE;
    //
    //        PhCloseServiceHandle(serviceHandle);
    //    }
    //
    //    if (!success)
    //    {
    //        NTSTATUS status;
    //
    //        status = PhGetLastWin32ErrorAsNtStatus();
    //        result = FALSE;
    //
    //        PhpShowErrorService(WindowHandle, L"start", Services[i], status, 0);
    //    }
    //}
    //
    //return result;
}

BOOLEAN PhUiStartService(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM Service
    )
{
    SC_HANDLE serviceHandle;
    NTSTATUS status;
    BOOLEAN success = FALSE;

    status = PhOpenService(&serviceHandle, SERVICE_START, PhGetString(Service->Name));

    if (NT_SUCCESS(status))
    {
        status = PhStartService(serviceHandle, 0, NULL);

        if (NT_SUCCESS(status))
            success = TRUE;

        PhCloseServiceHandle(serviceHandle);
    }

    if (!success)
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaConcatStrings2(L"Unable to start ", PhGetString(Service->Name))->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Service->Name), PhSvcControlServiceStart)))
                    success = TRUE;
                else
                    PhpShowErrorService(WindowHandle, L"start", Service, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            if (!cancelled)
            {
                PhpShowErrorService(WindowHandle, L"start", Service, status, 0);
            }
        }
    }

    return success;
}

_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PhUiServiceContinueCallback(
    _In_ PPH_SERVICE_ITEM ServiceItem
    )
{
    NTSTATUS status;
    SC_HANDLE serviceHandle;

    status = PhOpenService(
        &serviceHandle,
        SERVICE_PAUSE_CONTINUE,
        PhGetString(ServiceItem->Name)
        );

    if (NT_SUCCESS(status))
    {
        status = PhContinueService(serviceHandle);

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

BOOLEAN PhUiContinueServices(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN allSucceeded = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (PhGetIntegerSetting(SETTING_ENABLE_SERVICE_PROGRESS_DIALOG))
    {
        PhShowServiceProgressDialog(
            WindowHandle,
            L"continue",
            L"Continuing a service might prevent the system from functioning properly.",
            FALSE,
            Services,
            NumberOfServices,
            PhUiServiceContinueCallback,
            PhSvcControlServiceContinue
            );
        return FALSE;
    }

    if (!PhpShowContinueMessageServices(
        WindowHandle,
        L"continue",
        L"Continuing a service might prevent the system from functioning properly.",
        FALSE,
        Services,
        NumberOfServices
        ))
        return FALSE;

    for (i = 0; i < NumberOfServices; i++)
    {
        NTSTATUS status;
        SC_HANDLE serviceHandle;

        success = FALSE;
        status = PhOpenService(&serviceHandle, SERVICE_PAUSE_CONTINUE, PhGetString(Services[i]->Name));

        if (NT_SUCCESS(status))
        {
            status = PhContinueService(serviceHandle);

            if (NT_SUCCESS(status))
                success = TRUE;

            PhCloseServiceHandle(serviceHandle);
        }

        if (!success)
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to continue ", PhGetString(Services[i]->Name))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Services[i]->Name), PhSvcControlServiceContinue)))
                        success = TRUE;
                    else
                        PhpShowErrorService(WindowHandle, L"continue", Services[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorService(WindowHandle, L"continue", Services[i], status, 0))
                    break;
            }
        }

        allSucceeded &= success;
    }

    return allSucceeded && success;

    //BOOLEAN result = TRUE;
    //ULONG i;
    //
    //for (i = 0; i < NumberOfServices; i++)
    //{
    //    SC_HANDLE serviceHandle;
    //    BOOLEAN success = FALSE;
    //
    //    serviceHandle = PhOpenService(PhGetString(Services[i]->Name), SERVICE_PAUSE_CONTINUE);
    //
    //    if (serviceHandle)
    //    {
    //        SERVICE_STATUS serviceStatus;
    //
    //        if (ControlService(serviceHandle, SERVICE_CONTROL_CONTINUE, &serviceStatus))
    //            success = TRUE;
    //
    //        PhCloseServiceHandle(serviceHandle);
    //    }
    //
    //    if (!success)
    //    {
    //        NTSTATUS status;
    //
    //        status = PhGetLastWin32ErrorAsNtStatus();
    //        result = FALSE;
    //
    //        PhpShowErrorService(WindowHandle, L"continue", Services[i], status, 0);
    //    }
    //}
    //
    //return result;
}

/**
 * Continues a single paused service.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Service A pointer to the service item to continue.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiContinueService(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM Service
    )
{
    SC_HANDLE serviceHandle;
    NTSTATUS status;
    BOOLEAN success = FALSE;

    status = PhOpenService(&serviceHandle, SERVICE_PAUSE_CONTINUE, PhGetString(Service->Name));

    if (NT_SUCCESS(status))
    {
        status = PhContinueService(serviceHandle);

        if (NT_SUCCESS(status))
            success = TRUE;

        PhCloseServiceHandle(serviceHandle);
    }

    if (!success)
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaConcatStrings2(L"Unable to continue ", PhGetString(Service->Name))->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Service->Name), PhSvcControlServiceContinue)))
                    success = TRUE;
                else
                    PhpShowErrorService(WindowHandle, L"continue", Service, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            if (!cancelled)
            {
                PhpShowErrorService(WindowHandle, L"continue", Service, status, 0);
            }
        }
    }

    return success;
}

/**
 * Callback function for pausing a service.
 *
 * \param ServiceItem A pointer to the service item to pause.
 * \return NTSTATUS of the operation.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PhUiServicePauseCallback(
    _In_ PPH_SERVICE_ITEM ServiceItem
    )
{
    NTSTATUS status;
    SC_HANDLE serviceHandle;

    status = PhOpenService(
        &serviceHandle,
        SERVICE_PAUSE_CONTINUE,
        PhGetString(ServiceItem->Name)
        );

    if (NT_SUCCESS(status))
    {
        status = PhPauseService(serviceHandle);

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

/**
 * Pauses one or more services.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Services An array of pointers to service items to pause.
 * \param NumberOfServices The number of service items in the array.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiPauseServices(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN allSucceeded = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (PhGetIntegerSetting(SETTING_ENABLE_SERVICE_PROGRESS_DIALOG))
    {
        PhShowServiceProgressDialog(
            WindowHandle,
            L"pause",
            L"Pausing a service might prevent the system from functioning properly.",
            FALSE,
            Services,
            NumberOfServices,
            PhUiServicePauseCallback,
            PhSvcControlServicePause
            );
        return FALSE;
    }

    if (!PhpShowContinueMessageServices(
        WindowHandle,
        L"pause",
        L"Pausing a service might prevent the system from functioning properly.",
        FALSE,
        Services,
        NumberOfServices
        ))
        return FALSE;

    for (i = 0; i < NumberOfServices; i++)
    {
        NTSTATUS status;
        SC_HANDLE serviceHandle;

        success = FALSE;
        status = PhOpenService(&serviceHandle, SERVICE_PAUSE_CONTINUE, PhGetString(Services[i]->Name));

        if (NT_SUCCESS(status))
        {
            status = PhPauseService(serviceHandle);

            if (NT_SUCCESS(status))
                success = TRUE;

            PhCloseServiceHandle(serviceHandle);
        }

        if (!success)
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to pause ", PhGetString(Services[i]->Name))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Services[i]->Name), PhSvcControlServicePause)))
                        success = TRUE;
                    else
                        PhpShowErrorService(WindowHandle, L"pause", Services[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorService(WindowHandle, L"pause", Services[i], status, 0))
                    break;
            }
        }

        allSucceeded &= success;
    }

    return allSucceeded && success;

    //BOOLEAN result = TRUE;
    //ULONG i;
    //
    //for (i = 0; i < NumberOfServices; i++)
    //{
    //    SC_HANDLE serviceHandle;
    //    BOOLEAN success = FALSE;
    //
    //    serviceHandle = PhOpenService(PhGetString(Services[i]->Name), SERVICE_PAUSE_CONTINUE);
    //
    //    if (serviceHandle)
    //    {
    //        SERVICE_STATUS serviceStatus;
    //
    //        if (ControlService(serviceHandle, SERVICE_CONTROL_PAUSE, &serviceStatus))
    //            success = TRUE;
    //
    //        PhCloseServiceHandle(serviceHandle);
    //    }
    //
    //    if (!success)
    //    {
    //        NTSTATUS status;
    //
    //        status = PhGetLastWin32ErrorAsNtStatus();
    //        result = FALSE;
    //
    //        PhpShowErrorService(WindowHandle, L"pause", Services[i], status, 0);
    //    }
    //}
    //
    //return result;
}

/**
 * Pauses a single service.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Service A pointer to the service item to pause.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiPauseService(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM Service
    )
{
    SC_HANDLE serviceHandle;
    NTSTATUS status;
    BOOLEAN success = FALSE;

    status = PhOpenService(&serviceHandle, SERVICE_PAUSE_CONTINUE, PhGetString(Service->Name));

    if (NT_SUCCESS(status))
    {
        status = PhPauseService(serviceHandle);

        if (NT_SUCCESS(status))
            success = TRUE;

        PhCloseServiceHandle(serviceHandle);
    }

    if (!success)
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaConcatStrings2(L"Unable to pause ", Service->Name->Buffer)->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Service->Name), PhSvcControlServicePause)))
                    success = TRUE;
                else
                    PhpShowErrorService(WindowHandle, L"pause", Service, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            if (!cancelled)
            {
                PhpShowErrorService(WindowHandle, L"pause", Service, status, 0);
            }
        }
    }

    return success;
}

/**
 * Callback function for stopping a service.
 *
 * \param ServiceItem A pointer to the service item to stop.
 * \return NTSTATUS of the operation.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PhUiServiceStopCallback(
    _In_ PPH_SERVICE_ITEM ServiceItem
    )
{
    NTSTATUS status;
    SC_HANDLE serviceHandle;

    status = PhOpenService(
        &serviceHandle,
        SERVICE_STOP,
        PhGetString(ServiceItem->Name)
        );

    if (NT_SUCCESS(status))
    {
        status = PhStopService(serviceHandle);

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

/**
 * Stops one or more services.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Services An array of pointers to service items to stop.
 * \param NumberOfServices The number of service items in the array.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiStopServices(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN allSucceeded = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (PhGetIntegerSetting(SETTING_ENABLE_SERVICE_PROGRESS_DIALOG))
    {
        PhShowServiceProgressDialog(
            WindowHandle,
            L"stop",
            L"Stopping a service might prevent the system from functioning properly.",
            FALSE,
            Services,
            NumberOfServices,
            PhUiServiceStopCallback,
            PhSvcControlServiceStop
            );
        return FALSE;
    }

    if (!PhpShowContinueMessageServices(
        WindowHandle,
        L"stop",
        L"Stopping a service might prevent the system from functioning properly.",
        FALSE,
        Services,
        NumberOfServices
        ))
        return FALSE;

    for (i = 0; i < NumberOfServices; i++)
    {
        NTSTATUS status;
        SC_HANDLE serviceHandle;

        success = FALSE;
        status = PhOpenService(&serviceHandle, SERVICE_STOP, PhGetString(Services[i]->Name));

        if (NT_SUCCESS(status))
        {
            status = PhStopService(serviceHandle);

            if (NT_SUCCESS(status))
                success = TRUE;

            PhCloseServiceHandle(serviceHandle);
        }

        if (!success)
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to stop ", PhGetString(Services[i]->Name))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Services[i]->Name), PhSvcControlServiceStop)))
                        success = TRUE;
                    else
                        PhpShowErrorService(WindowHandle, L"stop", Services[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorService(WindowHandle, L"stop", Services[i], status, 0))
                    break;
            }
        }

        allSucceeded &= success;
    }

    return allSucceeded && success;

    //BOOLEAN result = TRUE;
    //ULONG i;
    //
    //for (i = 0; i < NumberOfServices; i++)
    //{
    //    SC_HANDLE serviceHandle;
    //    BOOLEAN success = FALSE;
    //
    //    serviceHandle = PhOpenService(PhGetString(Services[i]->Name), SERVICE_STOP);
    //
    //    if (serviceHandle)
    //    {
    //        SERVICE_STATUS serviceStatus;
    //
    //        if (ControlService(serviceHandle, SERVICE_CONTROL_STOP, &serviceStatus))
    //            success = TRUE;
    //
    //        PhCloseServiceHandle(serviceHandle);
    //    }
    //
    //    if (!success)
    //    {
    //        NTSTATUS status;
    //
    //        status = PhGetLastWin32ErrorAsNtStatus();
    //        result = FALSE;
    //
    //        PhpShowErrorService(WindowHandle, L"stop", Services[i], status, 0);
    //    }
    //}
    //
    //return result;
}

/**
 * Stops a single service.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Service A pointer to the service item to stop.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiStopService(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM Service
    )
{
    SC_HANDLE serviceHandle;
    NTSTATUS status;
    BOOLEAN success = FALSE;

    status = PhOpenService(&serviceHandle, SERVICE_STOP, PhGetString(Service->Name));

    if (NT_SUCCESS(status))
    {
        status = PhStopService(serviceHandle);

        if (NT_SUCCESS(status))
            success = TRUE;

        PhCloseServiceHandle(serviceHandle);
    }

    if (!success)
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaConcatStrings2(L"Unable to stop ", PhGetString(Service->Name))->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Service->Name), PhSvcControlServiceStop)))
                    success = TRUE;
                else
                    PhpShowErrorService(WindowHandle, L"stop", Service, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            if (!cancelled)
            {
                PhpShowErrorService(WindowHandle, L"stop", Service, status, 0);
            }
        }
    }

    return success;
}

/**
 * Deletes a single service.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Service A pointer to the service item to delete.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiDeleteService(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM Service
    )
{
    SC_HANDLE serviceHandle;
    NTSTATUS status;
    BOOLEAN success = FALSE;

    // Warnings cannot be disabled for service deletion.
    if (!PhShowConfirmMessage(
        WindowHandle,
        L"delete",
        Service->Name->Buffer,
        L"Deleting a service can prevent the system from starting "
        L"or functioning properly.",
        TRUE
        ))
        return FALSE;

    status = PhOpenService(&serviceHandle, DELETE, PhGetString(Service->Name));

    if (NT_SUCCESS(status))
    {
        status = PhDeleteService(serviceHandle);

        if (NT_SUCCESS(status))
            success = TRUE;

        PhCloseServiceHandle(serviceHandle);
    }

    if (!success)
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaConcatStrings2(L"Unable to delete ", PhGetString(Service->Name))->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Service->Name), PhSvcControlServiceDelete)))
                    success = TRUE;
                else
                    PhpShowErrorService(WindowHandle, L"delete", Service, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            if (!cancelled)
            {
                PhpShowErrorService(WindowHandle, L"delete", Service, status, 0);
            }
        }
    }

    return success;
}

/**
 * Callback function for restarting a service.
 *
 * \param ServiceItem A pointer to the service item to restart.
 * \return NTSTATUS of the operation.
 */
_Function_class_(USER_THREAD_START_ROUTINE)
static NTSTATUS PhUiServiceRestartCallback(
    _In_ PPH_SERVICE_ITEM ServiceItem
)
{
    NTSTATUS status;
    SC_HANDLE serviceHandle;

    status = PhOpenService(
        &serviceHandle,
        SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP,
        PhGetString(ServiceItem->Name)
        );

    if (NT_SUCCESS(status))
    {
        status = PhStopService(serviceHandle);

        if (NT_SUCCESS(status))
        {
            status = PhWaitForServiceStatus(
                serviceHandle,
                SERVICE_STOPPED,
                60 * 1000
                );

            if (status == STATUS_SUCCESS)
            {
                status = PhStartService(serviceHandle, 0, NULL);

                if (NT_SUCCESS(status))
                {
                    status = PhWaitForServiceStatus(
                        serviceHandle,
                        SERVICE_RUNNING,
                        60 * 1000
                        );
                }
            }
        }

        PhCloseServiceHandle(serviceHandle);
    }

    return status;
}

/**
 * Restarts one or more services.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Services An array of pointers to service items to restart.
 * \param NumberOfServices The number of service items in the array.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiRestartServices(
    _In_ HWND WindowHandle,
    _In_ PPH_SERVICE_ITEM* Services,
    _In_ ULONG NumberOfServices
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (PhGetIntegerSetting(SETTING_ENABLE_SERVICE_PROGRESS_DIALOG))
    {
        PhShowServiceProgressDialog(
            WindowHandle,
            L"restart",
            L"Restarting a service might prevent the system from functioning properly.",
            FALSE,
            Services,
            NumberOfServices,
            PhUiServiceRestartCallback,
            PhSvcControlServiceRestart
            );
        return FALSE;
    }

    if (!PhpShowContinueMessageServices(
        WindowHandle,
        L"restart",
        L"Restarting a service might prevent the system from functioning properly.",
        FALSE,
        Services,
        NumberOfServices
        ))
        return FALSE;

    for (i = 0; i < NumberOfServices; i++)
    {
        NTSTATUS status;
        SC_HANDLE serviceHandle;

        success = FALSE;
        status = PhOpenService(
            &serviceHandle,
            SERVICE_QUERY_STATUS | SERVICE_START | SERVICE_STOP,
            PhGetString(Services[i]->Name)
            );

        if (NT_SUCCESS(status))
        {
            status = PhStopService(serviceHandle);

            if (NT_SUCCESS(status))
            {
                status = PhWaitForServiceStatus(
                    serviceHandle,
                    SERVICE_STOPPED,
                    60 * 1000
                    );

                if (status == STATUS_SUCCESS)
                {
                    status = PhStartService(serviceHandle, 0, NULL);

                    if (NT_SUCCESS(status))
                    {
                        status = PhWaitForServiceStatus(
                            serviceHandle,
                            SERVICE_RUNNING,
                            60 * 1000
                            );

                        if (status == STATUS_SUCCESS)
                        {
                            success = TRUE;
                        }
                    }
                }
            }

            PhCloseServiceHandle(serviceHandle);
        }

        if (!success)
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to restart ", PhGetString(Services[i]->Name))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlService(PhGetString(Services[i]->Name), PhSvcControlServiceRestart)))
                        success = TRUE;
                    else
                        PhpShowErrorService(WindowHandle, L"restart", Services[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorService(WindowHandle, L"restart", Services[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

/**
 * Closes one or more network connections.
 *
 * \param WindowHandle A handle to the parent window for any dialogs.
 * \param Connections An array of pointers to network items to close.
 * \param NumberOfConnections The number of network items in the array.
 * \return BOOLEAN TRUE if the operation was successful, FALSE otherwise.
 */
BOOLEAN PhUiCloseConnections(
    _In_ HWND WindowHandle,
    _In_ PPH_NETWORK_ITEM *Connections,
    _In_ ULONG NumberOfConnections
    )
{
    static ULONG (WINAPI* SetTcpEntry_I)(_In_ PMIB_TCPROW pTcpRow) = NULL;
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG result;
    ULONG i;
    MIB_TCPROW tcpRow;

    if (!SetTcpEntry_I)
    {
        SetTcpEntry_I = PhGetDllProcedureAddressZ(L"iphlpapi.dll", "SetTcpEntry", 0);
    }

    if (!SetTcpEntry_I)
    {
        PhShowStatus(WindowHandle, L"Unable to close the TCP connection", STATUS_NOT_SUPPORTED, 0);
        return FALSE;
    }

    for (i = 0; i < NumberOfConnections; i++)
    {
        if (Connections[i]->State != MIB_TCP_STATE_ESTAB)
            continue;

        result = PhSetTcpEntry(Connections[i]);

        if (NT_SUCCESS(result))
            continue;

        if (Connections[i]->ProtocolType != PH_NETWORK_PROTOCOL_TCP4)
            continue;

        tcpRow.dwState = MIB_TCP_STATE_DELETE_TCB;
        tcpRow.dwLocalAddr = Connections[i]->LocalEndpoint.Address.InAddr.s_addr;
        tcpRow.dwLocalPort = _byteswap_ushort((USHORT)Connections[i]->LocalEndpoint.Port);
        tcpRow.dwRemoteAddr = Connections[i]->RemoteEndpoint.Address.InAddr.s_addr;
        tcpRow.dwRemotePort = _byteswap_ushort((USHORT)Connections[i]->RemoteEndpoint.Port);

        if ((result = SetTcpEntry_I(&tcpRow)) != NO_ERROR)
        {
            NTSTATUS status;
            BOOLEAN connected;

            success = FALSE;

            // SetTcpEntry returns ERROR_MR_MID_NOT_FOUND for access denied errors for some reason.
            if (result == ERROR_MR_MID_NOT_FOUND)
                result = ERROR_ACCESS_DENIED;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                L"Unable to close the TCP connection",
                PhDosErrorToNtStatus(result),
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallSetTcpEntry(&tcpRow)))
                        success = TRUE;
                    else
                        PhShowStatus(WindowHandle, L"Unable to close the TCP connection", status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (PhShowMessage2(
                    WindowHandle,
                    TD_OK_BUTTON,
                    TD_ERROR_ICON,
                    L"Unable to close the TCP connection.",
                    L"Make sure System Informer is running with administrative privileges."
                    ) != IDOK)
                    break;
            }
        }
    }

    return success;
}

static BOOLEAN PhpShowContinueMessageThreads(
    _In_ HWND WindowHandle,
    _In_ PWSTR Verb,
    _In_ PWSTR Message,
    _In_ BOOLEAN Warning,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    PWSTR object;
    BOOLEAN cont = FALSE;

    if (NumberOfThreads == 0)
        return FALSE;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        if (NumberOfThreads == 1)
        {
            object = L"the selected thread";
        }
        else
        {
            object = L"the selected threads";
        }

        cont = PhShowConfirmMessage(
            WindowHandle,
            Verb,
            object,
            Message,
            Warning
            );
    }
    else
    {
        cont = TRUE;
    }

    return cont;
}

static BOOLEAN PhpShowErrorThread(
    _In_ HWND WindowHandle,
    _In_ PWSTR Verb,
    _In_ PPH_THREAD_ITEM Thread,
    _In_ NTSTATUS Status,
    _In_opt_ ULONG Win32Result
    )
{
    return PhShowContinueStatus(
        WindowHandle,
        PhaFormatString(
        L"Unable to %s thread %lu",
        Verb,
        HandleToUlong(Thread->ThreadId)
        )->Buffer,
        Status,
        Win32Result
        );
}

/**
 * Terminates a list of threads.
 *
 * \param WindowHandle Parent window used for confirmation and error UI.
 * \param Threads An array of thread items to terminate.
 * \param NumberOfThreads The number of threads in the array.
 * \return BOOLEAN TRUE if all threads were terminated successfully, FALSE otherwise.
 */
BOOLEAN PhUiTerminateThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    if (!PhpShowContinueMessageThreads(
        WindowHandle,
        L"terminate",
        L"Terminating a thread may cause the process to stop working.",
        FALSE,
        Threads,
        NumberOfThreads
        ))
        return FALSE;

    for (i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE threadHandle;

        if (NT_SUCCESS(status = PhOpenThread(
            &threadHandle,
            THREAD_TERMINATE,
            Threads[i]->ThreadId
            )))
        {
            status = PhTerminateThread(threadHandle, STATUS_SUCCESS);

            if (status == STATUS_SUCCESS || status == STATUS_THREAD_IS_TERMINATING)
                PhTerminateThread(threadHandle, DBG_TERMINATE_THREAD); // debug terminate (dmex)

            NtClose(threadHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaFormatString(L"Unable to terminate thread %lu", HandleToUlong(Threads[i]->ThreadId))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlThread(Threads[i]->ThreadId, PhSvcControlThreadTerminate, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorThread(WindowHandle, L"terminate", Threads[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorThread(WindowHandle, L"terminate", Threads[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

BOOLEAN PhUiSuspendThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    for (i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE threadHandle;

        if (NT_SUCCESS(status = PhOpenThread(
            &threadHandle,
            THREAD_SUSPEND_RESUME,
            Threads[i]->ThreadId
            )))
        {
            status = NtSuspendThread(threadHandle, NULL);
            NtClose(threadHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaFormatString(L"Unable to suspend thread %lu", HandleToUlong(Threads[i]->ThreadId))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlThread(Threads[i]->ThreadId, PhSvcControlThreadSuspend, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorThread(WindowHandle, L"suspend", Threads[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorThread(WindowHandle, L"suspend", Threads[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

BOOLEAN PhUiResumeThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    BOOLEAN success = TRUE;
    BOOLEAN cancelled = FALSE;
    ULONG i;

    for (i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE threadHandle;

        if (NT_SUCCESS(status = PhOpenThread(
            &threadHandle,
            THREAD_SUSPEND_RESUME,
            Threads[i]->ThreadId
            )))
        {
            status = NtResumeThread(threadHandle, NULL);
            NtClose(threadHandle);
        }

        if (!NT_SUCCESS(status))
        {
            BOOLEAN connected;

            success = FALSE;

            if (!cancelled && PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaFormatString(L"Unable to resume thread %lu", HandleToUlong(Threads[i]->ThreadId))->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallControlThread(Threads[i]->ThreadId, PhSvcControlThreadResume, 0)))
                        success = TRUE;
                    else
                        PhpShowErrorThread(WindowHandle, L"resume", Threads[i], status, 0);

                    PhUiDisconnectFromPhSvc();
                }
                else
                {
                    cancelled = TRUE;
                }
            }
            else
            {
                if (cancelled)
                    break;

                if (!PhpShowErrorThread(WindowHandle, L"resume", Threads[i], status, 0))
                    break;
            }
        }
    }

    return success;
}

BOOLEAN PhUiFreezeThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    BOOLEAN success = TRUE;

    for (ULONG i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE freezeHandle;

        if (ReadPointerAcquire(&Threads[i]->FreezeHandle))
            continue;

        status = PhFreezeThreadById(
            &freezeHandle,
            Threads[i]->ThreadId
            );

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorThread(WindowHandle, L"freeze", Threads[i], status, 0))
                break;
        }
        else if (freezeHandle = InterlockedExchangePointer(&Threads[i]->FreezeHandle, freezeHandle))
        {
            NtClose(freezeHandle);
        }
    }

    return success;
}

BOOLEAN PhUiThawThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads
    )
{
    BOOLEAN success = TRUE;

    for (ULONG i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE freezeHandle;

        if (!(freezeHandle = ReadPointerAcquire(&Threads[i]->FreezeHandle)))
            continue;

        status = PhThawThreadById(
            freezeHandle,
            Threads[i]->ThreadId
            );

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorThread(WindowHandle, L"thaw", Threads[i], status, 0))
                break;
        }
        else if (freezeHandle = InterlockedExchangePointer(&Threads[i]->FreezeHandle, NULL))
        {
            NtClose(freezeHandle);
        }
    }

    return success;
}

BOOLEAN PhUiSetBoostPriorityThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads,
    _In_ BOOLEAN PriorityBoost
    )
{
    BOOLEAN success = TRUE;
    ULONG i;

    for (i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE threadHandle;

        status = PhOpenThread(
            &threadHandle,
            THREAD_SET_LIMITED_INFORMATION,
            Threads[i]->ThreadId
            );

        if (NT_SUCCESS(status))
        {
            status = PhSetThreadPriorityBoost(threadHandle, PriorityBoost);
            NtClose(threadHandle);
        }

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorThread(WindowHandle, L"change boost priority of", Threads[i], status, 0))
                break;
        }
    }

    return success;
}

BOOLEAN PhUiSetBoostPriorityThread(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM Thread,
    _In_ BOOLEAN PriorityBoost
    )
{
    NTSTATUS status;
    HANDLE threadHandle;

    if (NT_SUCCESS(status = PhOpenThread(
        &threadHandle,
        THREAD_SET_LIMITED_INFORMATION,
        Thread->ThreadId
        )))
    {
        status = PhSetThreadPriorityBoost(threadHandle, PriorityBoost);
        NtClose(threadHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorThread(WindowHandle, L"set the boost priority of", Thread, status, 0);
        return FALSE;
    }

    return TRUE;
}

BOOLEAN PhUiSetPriorityThreads(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM *Threads,
    _In_ ULONG NumberOfThreads,
    _In_ LONG Increment
    )
{
    BOOLEAN success = TRUE;
    ULONG i;

    // Special saturation values
    if (Increment == THREAD_PRIORITY_TIME_CRITICAL)
        Increment = THREAD_BASE_PRIORITY_LOWRT + 1;
    else if (Increment == THREAD_PRIORITY_IDLE)
        Increment = THREAD_BASE_PRIORITY_IDLE - 1;

    for (i = 0; i < NumberOfThreads; i++)
    {
        NTSTATUS status;
        HANDLE threadHandle;

        status = PhOpenThread(
            &threadHandle,
            THREAD_SET_LIMITED_INFORMATION,
            Threads[i]->ThreadId
            );

        if (NT_SUCCESS(status))
        {
            status = PhSetThreadBasePriority(threadHandle, Increment);
            NtClose(threadHandle);
        }

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorThread(WindowHandle, L"change priority of", Threads[i], status, 0))
                break;
        }
    }

    return success;
}

BOOLEAN PhUiSetPriorityThread(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM Thread,
    _In_ LONG Increment
    )
{
    NTSTATUS status;
    HANDLE threadHandle;

    if (NT_SUCCESS(status = PhOpenThread(
        &threadHandle,
        THREAD_SET_LIMITED_INFORMATION,
        Thread->ThreadId
        )))
    {
        status = PhSetThreadBasePriority(threadHandle, Increment);
        NtClose(threadHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorThread(WindowHandle, L"set the priority of", Thread, status, 0);
        return FALSE;
    }

    return TRUE;
}

BOOLEAN PhUiSetIoPriorityThread(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM Thread,
    _In_ IO_PRIORITY_HINT IoPriority
    )
{
    NTSTATUS status;
    BOOLEAN success = TRUE;
    HANDLE threadHandle;

    if (NT_SUCCESS(status = PhOpenThread(
        &threadHandle,
        THREAD_SET_INFORMATION,
        Thread->ThreadId
        )))
    {
        status = PhSetThreadIoPriority(threadHandle, IoPriority);
        NtClose(threadHandle);
    }

    if (!NT_SUCCESS(status))
    {
        BOOLEAN connected;
        BOOLEAN cancelled;

        success = FALSE;

        // The operation may have failed due to the lack of SeIncreaseBasePriorityPrivilege.
        if (PhpShowErrorAndConnectToPhSvc(
            WindowHandle,
            PhaFormatString(L"Unable to set the I/O priority of thread %lu", HandleToUlong(Thread->ThreadId))->Buffer,
            status,
            &connected,
            &cancelled
            ))
        {
            if (connected)
            {
                if (NT_SUCCESS(status = PhSvcCallControlThread(Thread->ThreadId, PhSvcControlThreadIoPriority, IoPriority)))
                    success = TRUE;
                else
                    PhpShowErrorThread(WindowHandle, L"set the I/O priority of", Thread, status, 0);

                PhUiDisconnectFromPhSvc();
            }
        }
        else
        {
            PhpShowErrorThread(WindowHandle, L"set the I/O priority of", Thread, status, 0);
        }
    }

    return success;
}

BOOLEAN PhUiSetPagePriorityThread(
    _In_ HWND WindowHandle,
    _In_ PPH_THREAD_ITEM Thread,
    _In_ ULONG PagePriority
    )
{
    NTSTATUS status;
    HANDLE threadHandle;

    if (NT_SUCCESS(status = PhOpenThread(
        &threadHandle,
        THREAD_SET_INFORMATION,
        Thread->ThreadId
        )))
    {
        status = PhSetThreadPagePriority(threadHandle, PagePriority);

        NtClose(threadHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorThread(WindowHandle, L"set the page priority of", Thread, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Unloads a module, driver, or unmaps a section view from a process.
 *
 * \param WindowHandle Parent window used for dialogs.
 * \param ProcessId The process ID to operate on.
 * \param Module A pointer to the module item to unload/unmap.
 * \return BOOLEAN TRUE if the operation succeeded, FALSE otherwise.
 */
BOOLEAN PhUiUnloadModule(
    _In_ HWND WindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_MODULE_ITEM Module
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HANDLE processHandle = NULL;
    BOOLEAN cont = FALSE;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        PWSTR verb;
        PWSTR message;

        switch (Module->Type)
        {
        case PH_MODULE_TYPE_MODULE:
        case PH_MODULE_TYPE_WOW64_MODULE:
            verb = L"unload";
            message = L"Unloading a module may cause the process to crash.";

            if (WindowsVersion >= WINDOWS_8)
                message = L"Unloading a module may cause the process to crash. NOTE: This feature may not work correctly on your version of Windows and some programs may restrict access or ban your account.";

            break;
        case PH_MODULE_TYPE_KERNEL_MODULE:
            verb = L"unload";
            message = L"Unloading a driver may cause system instability.";
            break;
        case PH_MODULE_TYPE_MAPPED_FILE:
        case PH_MODULE_TYPE_MAPPED_IMAGE:
            verb = L"unmap";
            message = L"Unmapping a section view may cause the process to crash.";
            break;
        default:
            return FALSE;
        }

        cont = PhShowConfirmMessage(
            WindowHandle,
            verb,
            Module->Name->Buffer,
            message,
            TRUE
            );
    }
    else
    {
        cont = TRUE;
    }

    if (!cont)
        return FALSE;

    switch (Module->Type)
    {
    case PH_MODULE_TYPE_MODULE:
    case PH_MODULE_TYPE_WOW64_MODULE:
        {
            if (WindowsVersion < WINDOWS_8)
            {
                // Windows 7 requires QUERY_INFORMATION for MemoryMappedFileName. (dmex)

                status = PhOpenProcess(
                    &processHandle,
                    PROCESS_QUERY_INFORMATION | PROCESS_SET_LIMITED_INFORMATION |
                    PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                    PROCESS_VM_READ | PROCESS_VM_WRITE,
                    ProcessId
                    );
            }
            else if (WindowsVersion < WINDOWS_10)
            {
                // Windows 8 requires ALL_ACCESS for PLM execution requests. (dmex)

                status = PhOpenProcess(
                    &processHandle,
                    PROCESS_ALL_ACCESS,
                    ProcessId
                    );
            }

            if (!NT_SUCCESS(status))
            {
                // Windows 10 and above require SET_LIMITED for PLM execution requests. (dmex)

                status = PhOpenProcess(
                    &processHandle,
                    PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_SET_LIMITED_INFORMATION |
                    PROCESS_CREATE_THREAD | PROCESS_VM_OPERATION |
                    PROCESS_VM_READ | PROCESS_VM_WRITE,
                    ProcessId
                    );
            }

            if (NT_SUCCESS(status))
            {
                status = PhUnloadDllProcess(
                    processHandle,
                    Module->BaseAddress,
                    5000
                    );

                NtClose(processHandle);
            }

            if (status == STATUS_DLL_NOT_FOUND)
            {
                PhShowStatus(WindowHandle, L"Unable to unload the module", 0, ERROR_MOD_NOT_FOUND);
                return FALSE;
            }

            if (!NT_SUCCESS(status))
            {
                PhShowStatus(
                    WindowHandle,
                    PhaConcatStrings2(L"Unable to unload ", Module->Name->Buffer)->Buffer,
                    status,
                    0
                    );
                return FALSE;
            }
        }
        break;

    case PH_MODULE_TYPE_KERNEL_MODULE:
        status = PhUnloadDriver(Module->BaseAddress, &Module->Name->sr, &Module->FileName->sr);

        if (!NT_SUCCESS(status))
        {
            BOOLEAN success = FALSE;
            BOOLEAN connected;
            BOOLEAN cancelled;

            if (PhpShowErrorAndConnectToPhSvc(
                WindowHandle,
                PhaConcatStrings2(L"Unable to unload ", Module->Name->Buffer)->Buffer,
                status,
                &connected,
                &cancelled
                ))
            {
                if (connected)
                {
                    if (NT_SUCCESS(status = PhSvcCallUnloadDriver(Module->BaseAddress, Module->Name->Buffer, Module->FileName->Buffer)))
                        success = TRUE;
                    else
                        PhShowStatus(WindowHandle, PhaConcatStrings2(L"Unable to unload ", Module->Name->Buffer)->Buffer, status, 0);

                    PhUiDisconnectFromPhSvc();
                }
            }
            else
            {
                if (cancelled)
                    return FALSE;

                PhShowStatus(
                    WindowHandle,
                    PhaConcatStrings(
                    3,
                    L"Unable to unload ",
                    Module->Name->Buffer,
                    L". Make sure System Informer is running with "
                    L"administrative privileges."
                    )->Buffer,
                    status,
                    0
                    );
                return FALSE;
            }

            return success;
        }

        break;

    case PH_MODULE_TYPE_MAPPED_FILE:
    case PH_MODULE_TYPE_MAPPED_IMAGE:
        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_VM_OPERATION,
            ProcessId
            )))
        {
            status = PhUnmapViewOfSection(processHandle, Module->BaseAddress);
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            PhShowStatus(
                WindowHandle,
                PhaFormatString(L"Unable to unmap the section view at 0x%p", Module->BaseAddress)->Buffer,
                status,
                0
                );
            return FALSE;
        }

        break;

    default:
        return FALSE;
    }

    return TRUE;
}

BOOLEAN PhUiFreeMemory(
    _In_ HWND WindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_MEMORY_ITEM MemoryItem,
    _In_ BOOLEAN Free
    )
{
    NTSTATUS status;
    BOOLEAN cont = FALSE;
    HANDLE processHandle;

    if (PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        PWSTR verb;
        PWSTR message;

        if (!(MemoryItem->Type & (MEM_MAPPED | MEM_IMAGE)))
        {
            if (Free)
            {
                verb = L"free";
                message = L"Freeing memory regions may cause the process to crash.\r\n\r\nSome programs may also restrict access or ban your account when freeing the memory of the process.";
            }
            else
            {
                verb = L"decommit";
                message = L"Decommitting memory regions may cause the process to crash.\r\n\r\nSome programs may also restrict access or ban your account when decommitting the memory of the process.";
            }
        }
        else
        {
            verb = L"unmap";
            message = L"Unmapping a section view may cause the process to crash.\r\n\r\nSome programs may also restrict access or ban your account when unmapping the memory of the process.";
        }

        cont = PhShowConfirmMessage(
            WindowHandle,
            verb,
            L"the memory region",
            message,
            TRUE
            );
    }
    else
    {
        cont = TRUE;
    }

    if (!cont)
        return FALSE;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_VM_OPERATION,
        ProcessId
        )))
    {
        PVOID baseAddress;
        SIZE_T regionSize;

        baseAddress = MemoryItem->BaseAddress;

        if (!(MemoryItem->Type & (MEM_MAPPED | MEM_IMAGE)))
        {
            // The size needs to be 0 if we're freeing.
            if (Free)
                regionSize = 0;
            else
                regionSize = MemoryItem->RegionSize;

            status = NtFreeVirtualMemory(
                processHandle,
                &baseAddress,
                &regionSize,
                Free ? MEM_RELEASE : MEM_DECOMMIT
                );
        }
        else
        {
            status = PhUnmapViewOfSection(processHandle, baseAddress);
        }

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PWSTR message;

        if (!(MemoryItem->Type & (MEM_MAPPED | MEM_IMAGE)))
        {
            if (Free)
                message = L"Unable to free the memory region";
            else
                message = L"Unable to decommit the memory region";
        }
        else
        {
            message = L"Unable to unmap the section view";
        }

        PhShowStatus(
            WindowHandle,
            message,
            status,
            0
            );
        return FALSE;
    }

    return TRUE;
}

BOOLEAN PhUiEmptyProcessMemoryWorkingSet(
    _In_ HWND WindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_MEMORY_ITEM MemoryItem
    )
{
    NTSTATUS status;
    HANDLE processHandle;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_VM_OPERATION,
        ProcessId
        )))
    {
        status = PhSetProcessEmptyPageWorkingSet(
            processHandle,
            MemoryItem->BaseAddress,
            MemoryItem->RegionSize
            );

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        PhShowStatus(WindowHandle, L"Unable to empty the region working set.", status, 0);
        return FALSE;
    }

    return TRUE;
}

static BOOLEAN PhpShowErrorHandle(
    _In_ HWND WindowHandle,
    _In_ PCWSTR Verb,
    _In_opt_ PCWSTR Verb2,
    _In_ PPH_HANDLE_ITEM Handle,
    _In_ NTSTATUS Status,
    _In_opt_ ULONG Win32Result
    )
{
    WCHAR value[PH_PTR_STR_LEN_1];

    PhPrintPointer(value, (PVOID)Handle->Handle);

    if (!PhIsNullOrEmptyString(Handle->BestObjectName))
    {
        return PhShowContinueStatus(
            WindowHandle,
            PhaFormatString(
            L"Unable to %s handle \"%s\" (%s)%s",
            Verb,
            Handle->BestObjectName->Buffer,
            value,
            Verb2
            )->Buffer,
            Status,
            Win32Result
            );
    }
    else
    {
        return PhShowContinueStatus(
            WindowHandle,
            PhaFormatString(
            L"Unable to %s handle %s%s",
            Verb,
            value,
            Verb2
            )->Buffer,
            Status,
            Win32Result
            );
    }
}

BOOLEAN PhUiCloseHandles(
    _In_ HWND WindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_HANDLE_ITEM *Handles,
    _In_ ULONG NumberOfHandles,
    _In_ BOOLEAN Warn
    )
{
    NTSTATUS status;
    BOOLEAN result = FALSE;
    BOOLEAN success = TRUE;
    HANDLE processHandle;

    if (NumberOfHandles == 0)
        return FALSE;

    if (Warn && PhGetIntegerSetting(SETTING_ENABLE_WARNINGS))
    {
        result = PhShowConfirmMessage(
            WindowHandle,
            L"close",
            NumberOfHandles == 1 ? L"the selected handle" : L"the selected handles",
            L"Closing handles may cause system instability and data corruption.",
            FALSE
            );
    }
    else
    {
        result = TRUE;
    }

    if (!result)
        return FALSE;

    if (NT_SUCCESS(status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_INFORMATION | PROCESS_DUP_HANDLE,
        ProcessId
        )))
    {
        BOOLEAN critical = FALSE;
        BOOLEAN strict = FALSE;

        if (WindowsVersion >= WINDOWS_10)
        {
            BOOLEAN breakOnTermination;
            PROCESS_MITIGATION_POLICY_INFORMATION policyInfo;

            if (NT_SUCCESS(PhGetProcessBreakOnTermination(
                processHandle,
                &breakOnTermination
                )))
            {
                if (breakOnTermination)
                {
                    critical = TRUE;
                }
            }

            if (NT_SUCCESS(PhGetProcessMitigationPolicy(
                processHandle,
                ProcessStrictHandleCheckPolicy,
                &policyInfo
                )))
            {
                if (policyInfo.StrictHandleCheckPolicy.Flags != 0)
                {
                    strict = TRUE;
                }
            }
        }

        if (critical && strict)
        {
            result = PhShowConfirmMessage(
                WindowHandle,
                L"close",
                L"critical process handle(s)",
                L"You are about to close one or more handles for a critical process with strict handle checks enabled. This will shut down the operating system immediately.\r\n\r\n",
                TRUE
                );
        }

        if (!result)
        {
            NtClose(processHandle);
            return FALSE;
        }

        for (ULONG i = 0; i < NumberOfHandles; i++)
        {
            if (FlagOn(Handles[i]->Attributes, OBJ_PROTECT_CLOSE))
            {
                success = FALSE;
                if (!PhpShowErrorHandle(
                    WindowHandle,
                    L"close",
                    NULL,
                    Handles[i],
                    STATUS_HANDLE_NOT_CLOSABLE,
                    0
                    ))
                {
                    break;
                }

                continue;
            }

            status = NtDuplicateObject(
                processHandle,
                Handles[i]->Handle,
                NULL,
                NULL,
                0,
                0,
                DUPLICATE_CLOSE_SOURCE
                );

            if (!NT_SUCCESS(status))
            {
                success = FALSE;

                if (!PhpShowErrorHandle(
                    WindowHandle,
                    L"close",
                    NULL,
                    Handles[i],
                    status,
                    0
                    ))
                    break;
            }
        }

        NtClose(processHandle);
    }
    else
    {
        PhShowStatus(WindowHandle, L"Unable to open the process", status, 0);
        return FALSE;
    }

    return success;
}

BOOLEAN PhUiSetAttributesHandle(
    _In_ HWND WindowHandle,
    _In_ HANDLE ProcessId,
    _In_ PPH_HANDLE_ITEM Handle,
    _In_ ULONG Attributes
    )
{
    NTSTATUS status;
    HANDLE processHandle;

    if (KsiLevel() < KphLevelMax)
    {
        status = PhOpenProcess(
            &processHandle,
            PROCESS_ALL_ACCESS,
            ProcessId
            );

        if (NT_SUCCESS(status))
        {
            ULONG mask = HANDLE_FLAG_INHERIT | HANDLE_FLAG_PROTECT_FROM_CLOSE;
            ULONG flags = 0;

            if (FlagOn(Attributes, OBJ_INHERIT))
            {
                SetFlag(flags, HANDLE_FLAG_INHERIT);
            }

            if (FlagOn(Attributes, OBJ_PROTECT_CLOSE))
            {
                SetFlag(flags, HANDLE_FLAG_PROTECT_FROM_CLOSE);
            }

            status = PhSetHandleInformationRemote(
                processHandle,
                Handle->Handle,
                mask,
                flags,
                NULL
                );
        }
        else
        {
            PhShowStatus(WindowHandle, L"Setting handle attributes requires a connection to the kernel driver.", status, 0);
            return FALSE;
        }

        NtClose(processHandle);
    }
    else
    {
        if (NT_SUCCESS(status = PhOpenProcess(
            &processHandle,
            PROCESS_SET_INFORMATION,
            ProcessId
            )))
        {
            OBJECT_HANDLE_FLAG_INFORMATION handleFlagInfo;

            handleFlagInfo.Inherit = !!(Attributes & OBJ_INHERIT);
            handleFlagInfo.ProtectFromClose = !!(Attributes & OBJ_PROTECT_CLOSE);

            status = KphSetInformationObject(
                processHandle,
                Handle->Handle,
                KphObjectHandleFlagInformation,
                &handleFlagInfo,
                sizeof(OBJECT_HANDLE_FLAG_INFORMATION)
                );

            NtClose(processHandle);
        }
    }

    if (!NT_SUCCESS(status))
    {
        PhpShowErrorHandle(WindowHandle, L"set attributes of", NULL, Handle, status, 0);
        return FALSE;
    }

    return TRUE;
}

/**
 * Flush process heap(s) remotely for a list of processes.
 *
 * \param WindowHandle Parent window used for error reporting.
 * \param Processes Array of process items to operate on.
 * \param NumberOfProcesses Number of processes in the array.
 * \return BOOLEAN TRUE if all flush operations succeeded, FALSE if any failed.
 */
BOOLEAN PhUiFlushHeapProcesses(
    _In_ HWND WindowHandle,
    _In_ PPH_PROCESS_ITEM *Processes,
    _In_ ULONG NumberOfProcesses
    )
{
    BOOLEAN success = TRUE;
    ULONG i;
    LARGE_INTEGER timeout;

    for (i = 0; i < NumberOfProcesses; i++)
    {
        NTSTATUS status;
        HANDLE processHandle;

        status = PhOpenProcess(
            &processHandle,
            PROCESS_CREATE_THREAD | PROCESS_QUERY_LIMITED_INFORMATION |
            PROCESS_SET_LIMITED_INFORMATION | PROCESS_VM_READ,
            Processes[i]->ProcessId
            );

        if (NT_SUCCESS(status))
        {
            status = PhFlushProcessHeapsRemote(processHandle, PhTimeoutFromMilliseconds(&timeout, 4000));
            NtClose(processHandle);
        }

        if (!NT_SUCCESS(status))
        {
            success = FALSE;

            if (!PhpShowErrorProcess(WindowHandle, L"flush the process heap(s) of", Processes[i], status, 0))
                break;
        }
    }

    return success;
}
