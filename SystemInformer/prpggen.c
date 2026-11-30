/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2009-2016
 *     dmex    2016-2026
 *
 */

#include <phapp.h>
#include <procprp.h>
#include <procprpp.h>
#include <phconsole.h>
#include <guisup.h>

#include <appresolver.h>
#include <emenu.h>
#include <mapimg.h>
#include <secedit.h>
#include <verify.h>

#include <actions.h>
#include <mainwnd.h>
#include <phsettings.h>
#include <procmtgn.h>
#include <procprv.h>
#include <settings.h>

static CONST PH_KEY_VALUE_PAIR PhProtectedTypeStrings[] =
{
    SIP(L"None", PsProtectedTypeNone),
    SIP(L"Light", PsProtectedTypeProtectedLight),
    SIP(L"Full", PsProtectedTypeProtected),
};

static CONST PH_KEY_VALUE_PAIR PhProtectedSignerStrings[] =
{
    SIP(L" ", PsProtectedSignerNone),
    SIP(L" (Authenticode)", PsProtectedSignerAuthenticode),
    SIP(L" (CodeGen)", PsProtectedSignerCodeGen),
    SIP(L" (Antimalware)", PsProtectedSignerAntimalware),
    SIP(L" (Lsa)", PsProtectedSignerLsa),
    SIP(L" (Windows)", PsProtectedSignerWindows),
    SIP(L" (WinTcb)", PsProtectedSignerWinTcb),
    SIP(L" (WinSystem)", PsProtectedSignerWinSystem),
    SIP(L" (StoreApp)", PsProtectedSignerApp),
};

PPH_STRING PhGetProcessItemProtectionText(
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    if (ProcessItem->Protection.Level != UCHAR_MAX)
    {
        if (WindowsVersion >= WINDOWS_8_1)
        {
            PWSTR type = L"Unknown";
            PWSTR signer = L"";

            PhFindStringSiKeyValuePairs(PhProtectedTypeStrings, sizeof(PhProtectedTypeStrings), ProcessItem->Protection.Type, &type);
            PhFindStringSiKeyValuePairs(PhProtectedSignerStrings, sizeof(PhProtectedSignerStrings), ProcessItem->Protection.Signer, &signer);

            // Isolated User Mode (IUM) (dmex)
            if (ProcessItem->Protection.Type == PsProtectedTypeNone && ProcessItem->IsSecureProcess)
                return PhConcatStrings2(L"Secure (IUM)", signer);

            return PhConcatStrings2(type, signer);
        }
        else
        {
            if (ProcessItem->IsSecureProcess)
                return PhCreateString(L"Secure (IUM)");

            if (ProcessItem->IsProtectedProcess)
                return PhCreateString(L"Yes");

            return PhCreateString(L"None");
        }
    }

    return PhCreateString(L"N/A");
}

PPH_STRING PhGetProcessItemImageTypeText(
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    USHORT architecture = IMAGE_FILE_MACHINE_UNKNOWN;
    ULONG chpeVersion = 0;
    PWSTR arch = L"";
    PWSTR bits = L"";

    if (ProcessItem->FileName)
    {
        PH_MAPPED_IMAGE mappedImage;

#ifdef _ARM64_
        if (NT_SUCCESS(PhLoadMappedImageEx(&ProcessItem->FileName->sr, NULL, &mappedImage)))
        {
            __try
            {
                architecture = mappedImage.NtHeaders->FileHeader.Machine;
                if (architecture == IMAGE_FILE_MACHINE_AMD64 || architecture == IMAGE_FILE_MACHINE_ARM64)
                    chpeVersion = PhGetMappedImageCHPEVersion(&mappedImage);
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                architecture = IMAGE_FILE_MACHINE_UNKNOWN;
                chpeVersion = 0;
            }

            PhUnloadMappedImage(&mappedImage);
        }
#else
        if (NT_SUCCESS(PhLoadMappedImageHeaderPageSize(&ProcessItem->FileName->sr, NULL, &mappedImage)))
        {
            __try
            {
                architecture = mappedImage.NtHeaders->FileHeader.Machine;
            }
            __except (EXCEPTION_EXECUTE_HANDLER)
            {
                architecture = IMAGE_FILE_MACHINE_UNKNOWN;
            }

            PhUnloadMappedImage(&mappedImage);
        }
#endif
    }

    switch (architecture)
    {
    case IMAGE_FILE_MACHINE_I386:
        arch = L"i386 ";
        break;
    case IMAGE_FILE_MACHINE_AMD64:
        arch = chpeVersion ? L"AMD64 (ARM64X) " : L"AMD64 ";
        break;
    case IMAGE_FILE_MACHINE_ARMNT:
        arch = L"ARM ";
        break;
    case IMAGE_FILE_MACHINE_ARM64:
        arch = chpeVersion ? L"ARM64 (ARM64X) " : L"ARM64 ";
        break;
    default:
        arch = L"N/A ";
    }

#if _WIN64
    bits = ProcessItem->IsWow64Process ? L"(32-bit)" : L"(64-bit)";
#else
    bits = L"(32-bit)";
#endif

    return PhConcatStrings2(arch, bits);
}

_Function_class_(PH_OPEN_OBJECT)
NTSTATUS PhpProcessGeneralOpenProcess(
    _Out_ PHANDLE Handle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PVOID Context
    )
{
    if (Context)
        return PhOpenProcess(Handle, DesiredAccess, (HANDLE)Context);
    return STATUS_UNSUCCESSFUL;
}

_Function_class_(PH_CLOSE_OBJECT)
NTSTATUS PhpProcessGeneralCloseHandle(
    _In_opt_ HANDLE Handle,
    _In_opt_ BOOLEAN Release,
    _In_opt_ PVOID Context
    )
{
    if (Handle)
        NtClose(Handle);
    return STATUS_SUCCESS;
}

FORCEINLINE PWSTR PhpGetStringOrNa(
    _In_opt_ _Maybenull_ PPH_STRING String
    )
{
    if (String)
        return String->Buffer;
    else
        return L"N/A";
}

VOID PhpUpdateProcessMitigationPolicies(
    _In_ HWND hwndDlg,
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    NTSTATUS status;
    PH_PROCESS_MITIGATION_POLICY_ALL_INFORMATION information;

    PhSetDialogItemText(hwndDlg, IDC_MITIGATION, L"N/A");

    if (ProcessItem->QueryHandle)
    {
        if (NT_SUCCESS(status = PhGetProcessMitigationPolicyAllInformation(ProcessItem->QueryHandle, &information)))
        {
            PH_STRING_BUILDER sb;
            PROCESS_MITIGATION_POLICY policy;
            PPH_STRING shortDescription;

            PhInitializeStringBuilder(&sb, 100);

            for (policy = 0; policy < MaxProcessMitigationPolicy; policy++)
            {
                if (information.Pointers[policy] && PhDescribeProcessMitigationPolicy(
                    policy,
                    information.Pointers[policy],
                    &shortDescription,
                    NULL
                    ))
                {
                    PhAppendStringBuilder(&sb, &shortDescription->sr);
                    PhAppendStringBuilder2(&sb, L"; ");
                    PhDereferenceObject(shortDescription);
                }
            }

            // HACK: Show System process CET mitigation (dmex)
            if (ProcessItem->ProcessId == SYSTEM_PROCESS_ID)
            {
                SYSTEM_SHADOW_STACK_INFORMATION shadowStackInformation;

                if (NT_SUCCESS(PhGetSystemShadowStackInformation(&shadowStackInformation)))
                {
                    PROCESS_MITIGATION_USER_SHADOW_STACK_POLICY policyData;

                    memset(&policyData, 0, sizeof(PROCESS_MITIGATION_USER_SHADOW_STACK_POLICY));
                    policyData.EnableUserShadowStack = shadowStackInformation.KernelCetEnabled;
                    policyData.EnableUserShadowStackStrictMode = shadowStackInformation.KernelCetEnabled;
                    policyData.AuditUserShadowStack = shadowStackInformation.KernelCetAuditModeEnabled;

                    if (PhDescribeProcessMitigationPolicy(
                        ProcessUserShadowStackPolicy,
                        &policyData,
                        &shortDescription,
                        NULL
                        ))
                    {
                        PhAppendStringBuilder(&sb, &shortDescription->sr);
                        PhAppendStringBuilder2(&sb, L"; ");
                        PhDereferenceObject(shortDescription);
                    }
                }
            }

            if (sb.String->Length != 0)
            {
                PhRemoveEndStringBuilder(&sb, 2);
                PhSetDialogItemText(hwndDlg, IDC_MITIGATION, PhFinalStringBuilderString(&sb)->Buffer);
            }
            else
            {
                PhSetDialogItemText(hwndDlg, IDC_MITIGATION, L"None");
            }

            PhDeleteStringBuilder(&sb);
        }
    }
    else
    {
        status = STATUS_INVALID_HANDLE;
    }

    if (!NT_SUCCESS(status))
        EnableWindow(GetDlgItem(hwndDlg, IDC_VIEWMITIGATION), FALSE);
}

typedef struct _PH_PROCGENERAL_CONTEXT
{
    HWND WindowHandle;
    HWND StartedLabelHandle;
    PPH_STRING StartedText;
    PPH_STRING CurrentDirectory;
    BOOLEAN Enabled;
    HICON ProgramIcon;
} PH_PROCGENERAL_CONTEXT, *PPH_PROCGENERAL_CONTEXT;

static VOID PhSetStartedText(
    _Inout_ PPH_PROCGENERAL_CONTEXT Context,
    _In_ PCWSTR Text
    )
{
    if (Context->StartedText && PhEqualStringZ(Context->StartedText->Buffer, Text, FALSE))
        return;

    if (PhSetWindowText(Context->StartedLabelHandle, Text))
        PhMoveReference(&Context->StartedText, PhCreateString(Text));
}

static VOID PhSetCurrentDirectoryText(
    _In_ HWND hwndDlg,
    _Inout_ PPH_PROCGENERAL_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem
    )
{
    NTSTATUS status;
    HANDLE processHandle;
    PPH_STRING currentDirectory = NULL;

    status = PhOpenProcess(
        &processHandle,
        PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ,
        ProcessItem->ProcessId
        );

    if (NT_SUCCESS(status))
    {
        // Tell the function to get the WOW64 current directory, because that's the one that actually gets updated for 32-bit. (wj32)

        status = PhGetProcessCurrentDirectory(
            processHandle,
            !!ProcessItem->IsWow64Process,
            &currentDirectory
            );

        NtClose(processHandle);
    }

    if (!NT_SUCCESS(status))
    {
        currentDirectory = PhGetNtMessage(status);
        PhMoveReference(&currentDirectory, PhFormatString(L"0x%x: %s",
            status,
            PhGetStringOrDefault(currentDirectory, L"N/A")
            ));
    }

    if (Context->CurrentDirectory && PhEqualString(Context->CurrentDirectory, currentDirectory, FALSE))
    {
        PhDereferenceObject(currentDirectory);
        return;
    }

    PhSetDialogItemText(hwndDlg, IDC_CURDIR, PhGetString(currentDirectory));

    PhMoveReference(&Context->CurrentDirectory, currentDirectory);
}

VOID PphProcessGeneralDlgUpdateIcons(
    _In_ HWND hwndDlg
    )
{
    HICON folder;
    HICON magnifier;
    LONG dpiValue;

    dpiValue = PhGetWindowDpi(hwndDlg);

    folder = PH_LOAD_SHARED_ICON_SMALL(PhInstanceHandle, MAKEINTRESOURCE(IDI_FOLDER), dpiValue);
    magnifier = PH_LOAD_SHARED_ICON_SMALL(PhInstanceHandle, MAKEINTRESOURCE(IDI_MAGNIFIER), dpiValue);

    SET_BUTTON_ICON(IDC_INSPECT, magnifier);
    SET_BUTTON_ICON(IDC_OPENFILENAME, folder);
    SET_BUTTON_ICON(IDC_INSPECT2, magnifier);
    SET_BUTTON_ICON(IDC_OPENFILENAME2, folder);
    SET_BUTTON_ICON(IDC_VIEWCOMMANDLINE, magnifier);
    SET_BUTTON_ICON(IDC_VIEWPARENTPROCESS, magnifier);
    SET_BUTTON_ICON(IDC_VIEWPARENTCONSOLE, magnifier);
}

VOID PphProcessGeneralDlgUpdateProcessIcon(
    _In_ HWND hwndDlg,
    _In_ PPH_PROCGENERAL_CONTEXT Context,
    _In_ PPH_PROCESS_ITEM ProcessItem,
    _In_ LONG DpiValue
    )
{
    HWND iconHandle;
    HICON oldIcon;
    HICON newIcon;
    HICON smallIcon;

    iconHandle = GetDlgItem(hwndDlg, IDC_FILEICON);
    newIcon = NULL;
    smallIcon = NULL;

    SetWindowPos(
        iconHandle,
        NULL,
        0,
        0,
        PhGetSystemMetrics(SM_CXICON, DpiValue),
        PhGetSystemMetrics(SM_CYICON, DpiValue),
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
        );

    if (PhEnablePackageIconSupport && ProcessItem->FileName && ProcessItem->PackageFullName)
    {
        PhAppResolverGetPackageIcon(
            ProcessItem->ProcessId,
            ProcessItem->PackageFullName,
            &newIcon,
            &smallIcon,
            DpiValue
            );
    }

    if (!newIcon && ProcessItem->FileName)
    {
        PhExtractIconEx(
            &ProcessItem->FileName->sr,
            TRUE,
            0,
            PhGetSystemMetrics(SM_CXICON, DpiValue),
            PhGetSystemMetrics(SM_CYICON, DpiValue),
            PhGetSystemMetrics(SM_CXSMICON, DpiValue),
            PhGetSystemMetrics(SM_CYSMICON, DpiValue),
            &newIcon,
            &smallIcon
            );
    }

    if (!newIcon)
        newIcon = PhGetImageListIcon(ProcessItem->LargeIconIndex, TRUE);

    if (smallIcon)
        DestroyIcon(smallIcon);

    if (newIcon)
    {
        oldIcon = Static_SetIcon(iconHandle, newIcon);

        if (oldIcon)
            DestroyIcon(oldIcon);

        if (Context->ProgramIcon && Context->ProgramIcon != oldIcon)
            DestroyIcon(Context->ProgramIcon);

        Context->ProgramIcon = newIcon;
    }
}

INT_PTR CALLBACK PhpProcessGeneralDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LPPROPSHEETPAGE propSheetPage;
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PPH_PROCGENERAL_CONTEXT context;

    if (PhPropPageDlgProcHeader(hwndDlg, uMsg, lParam, &propSheetPage, &propPageContext, &processItem))
    {
        context = (PPH_PROCGENERAL_CONTEXT)propPageContext->Context;
    }
    else
    {
        return FALSE;
    }

    switch (uMsg)
    {
    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT clipRect;

            SetBkMode(hdc, TRANSPARENT);

            if (GetClipBox(hdc, &clipRect) <= NULLREGION)
                return TRUE;

            FillRect(hdc, &clipRect, PhThemeWindowBackgroundBrush ? PhThemeWindowBackgroundBrush : GetSysColorBrush(COLOR_BTNFACE));

            return TRUE;
        }
    case WM_INITDIALOG:
        {
            PPH_PROCESS_ITEM parentProcess;
            CLIENT_ID clientId;
            PPH_STRING fileNameWin32 = NULL;

            context = propPageContext->Context = PhAllocateZero(sizeof(PH_PROCGENERAL_CONTEXT));
            context->WindowHandle = hwndDlg;
            context->StartedLabelHandle = GetDlgItem(hwndDlg, IDC_STARTED);
            context->Enabled = TRUE;

            if (PhEnableThemeSupport)
                PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);

            PphProcessGeneralDlgUpdateIcons(hwndDlg);

            HWND fileGroupHandle = GetDlgItem(hwndDlg, IDC_FILE);
            PhSetWindowStyle(fileGroupHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
            SetWindowPos(fileGroupHandle, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            PhInitializeThemeWindowGroupBoxEx(fileGroupHandle);

            HWND processGroupHandle = GetDlgItem(hwndDlg, IDC_PROCESS);
            PhSetWindowStyle(processGroupHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
            SetWindowPos(processGroupHandle, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            PhInitializeThemeWindowGroupBoxEx(processGroupHandle);

            if (!PhEnableThemeSupport)
            {
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_FILENAME));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_FILENAMEWIN32));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_CMDLINE));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_CURDIR));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_STARTED));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_PARENTCONSOLE));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_PARENTPROCESS));
                PhInitializeWindowThemeEditControl(GetDlgItem(hwndDlg, IDC_MITIGATION));
            }

            // File

            PphProcessGeneralDlgUpdateProcessIcon(hwndDlg, context, processItem, PhGetWindowDpi(hwndDlg));

            if (PH_IS_REAL_PROCESS_ID(processItem->ProcessId))
            {
                PhSetDialogItemText(hwndDlg, IDC_NAME, PhpGetStringOrNa(processItem->VersionInfo.FileDescription));
            }
            else
            {
                PhSetDialogItemText(hwndDlg, IDC_NAME, PhpGetStringOrNa(processItem->ProcessName));
            }

            if (processItem->QueryHandle)
            {
                PhGetProcessImageFileNameWin32(processItem->QueryHandle, &fileNameWin32);
            }

            if (PhIsNullOrEmptyString(fileNameWin32) && processItem->FileName)
            {
                PhMoveReference(&fileNameWin32, PhGetFileName(processItem->FileName));
            }

            PhSetDialogItemText(hwndDlg, IDC_VERSION, PhpGetStringOrNa(processItem->VersionInfo.FileVersion));
            PhSetDialogItemText(hwndDlg, IDC_FILENAME, PhpGetStringOrNa(fileNameWin32));
            PhSetDialogItemText(hwndDlg, IDC_FILENAMEWIN32, PhpGetStringOrNa(processItem->FileName));
            PhClearReference(&fileNameWin32);

            // Inspect

            {
                PPH_STRING inspectExecutables;

                if (PhIsNullOrEmptyString(processItem->FileName) || !PhDoesFileExist(&processItem->FileName->sr))
                {
                    EnableWindow(GetDlgItem(hwndDlg, IDC_OPENFILENAME), FALSE);
                    EnableWindow(GetDlgItem(hwndDlg, IDC_OPENFILENAME2), FALSE);
                    EnableWindow(GetDlgItem(hwndDlg, IDC_INSPECT), FALSE);
                    EnableWindow(GetDlgItem(hwndDlg, IDC_INSPECT2), FALSE);
                }

                inspectExecutables = PhaGetStringSetting(SETTING_PROGRAM_INSPECT_EXECUTABLES);

                if (PhIsNullOrEmptyString(inspectExecutables))
                {
                    EnableWindow(GetDlgItem(hwndDlg, IDC_INSPECT), FALSE);
                    EnableWindow(GetDlgItem(hwndDlg, IDC_INSPECT2), FALSE);
                }
            }

            // Verify

            if (processItem->VerifyResult == VrTrusted)
            {
                if (processItem->VerifySignerName)
                {
                    PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME_LINK,
                        PhaFormatString(L"<a>(Verified) %s</a>", processItem->VerifySignerName->Buffer)->Buffer);
                    ShowWindow(GetDlgItem(hwndDlg, IDC_COMPANYNAME), SW_HIDE);
                    ShowWindow(GetDlgItem(hwndDlg, IDC_COMPANYNAME_LINK), SW_SHOW);
                    PhUpdateWindow(GetDlgItem(hwndDlg, IDC_COMPANYNAME_LINK));
                }
                else
                {
                    PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME,
                        PhaConcatStrings2(
                        L"(Verified) ",
                        PhGetStringOrEmpty(processItem->VersionInfo.CompanyName)
                        )->Buffer);
                }
            }
            else if (processItem->VerifyResult != VrUnknown)
            {
                PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME,
                    PhaConcatStrings2(
                    L"(UNVERIFIED) ",
                    PhGetStringOrEmpty(processItem->VersionInfo.CompanyName)
                    )->Buffer);
            }
            else
            {
                PhSetDialogItemText(hwndDlg, IDC_COMPANYNAME,
                    PhpGetStringOrNa(processItem->VersionInfo.CompanyName));
            }

            // Command Line

            PhSetDialogItemText(hwndDlg, IDC_CMDLINE, PhpGetStringOrNa(processItem->CommandLine));

            if (!processItem->CommandLine)
                EnableWindow(GetDlgItem(hwndDlg, IDC_VIEWCOMMANDLINE), FALSE);

            // Current Directory

            PhSetCurrentDirectoryText(hwndDlg, context, processItem);

            // Started

            if (processItem->CreateTime.QuadPart != 0)
            {
                LARGE_INTEGER startTime;
                LARGE_INTEGER currentTime;
                SYSTEMTIME startTimeFields;
                PPH_STRING startTimeRelativeString;
                PPH_STRING startTimeString;

                PhQuerySystemTime(&currentTime);

                if (processItem->CreateTime.QuadPart < currentTime.QuadPart)
                {
                    startTime = processItem->CreateTime;
                    startTimeRelativeString = PH_AUTO(PhFormatTimeSpanRelative(currentTime.QuadPart - startTime.QuadPart));

                    PhLargeIntegerToLocalSystemTime(&startTimeFields, &startTime);
                    startTimeString = PhaFormatDateTime(&startTimeFields);

                    PhSetStartedText(context, PhaFormatString(
                        L"%s ago (%s)",
                        startTimeRelativeString->Buffer,
                        startTimeString->Buffer
                        )->Buffer);
                }
                else
                {
                    PhSetStartedText(context, L"N/A");
                }
            }
            else
            {
                PhSetStartedText(context, L"N/A");
            }

            // Parent

            if (parentProcess = PhReferenceProcessItemForParent(processItem))
            {
                clientId.UniqueProcess = parentProcess->ProcessId;
                clientId.UniqueThread = NULL;

                PhSetDialogItemText(hwndDlg, IDC_PARENTPROCESS,
                    PH_AUTO_T(PH_STRING, PhGetClientIdNameEx(&clientId, parentProcess->ProcessName))->Buffer);

                PhDereferenceObject(parentProcess);
            }
            else
            {
                if (processItem->ProcessId == SYSTEM_IDLE_PROCESS_ID)
                {
                    PhSetDialogItemText(hwndDlg, IDC_PARENTPROCESS, L"N/A");
                }
                else
                {
                    PhSetDialogItemText(hwndDlg, IDC_PARENTPROCESS, PhaFormatString(
                        L"Non-existent process (%lu)", HandleToUlong(processItem->ParentProcessId))->Buffer);
                }

                EnableWindow(GetDlgItem(hwndDlg, IDC_VIEWPARENTPROCESS), FALSE);
            }

            // Parent console

            //if (NT_SUCCESS(PhGetProcessConsoleHostProcessId(processItem->QueryHandle, &consoleParentProcessId)))
            //{
            //    ProcessItem->ParentProcessId = consoleParentProcessId;
            //    PhPrintUInt32(ProcessItem->ParentProcessIdString, HandleToUlong(consoleParentProcessId));
            //}

            if (parentProcess = PhReferenceProcessItem((HANDLE)((ULONG_PTR)processItem->ConsoleHostProcessId & ~3)))
            {
                if (parentProcess->ProcessId == SYSTEM_IDLE_PROCESS_ID)
                {
                    PhSetDialogItemText(hwndDlg, IDC_PARENTCONSOLE, L"N/A");
                    EnableWindow(GetDlgItem(hwndDlg, IDC_VIEWPARENTCONSOLE), FALSE);
                }
                else
                {
                    clientId.UniqueProcess = parentProcess->ProcessId;
                    clientId.UniqueThread = NULL;

                    PhSetDialogItemText(
                        hwndDlg,
                        IDC_PARENTCONSOLE,
                        PH_AUTO_T(PH_STRING, PhGetClientIdNameEx(&clientId, parentProcess->ProcessName))->Buffer
                        );
                }

                PhDereferenceObject(parentProcess);
            }
            else
            {
                PhSetDialogItemText(hwndDlg, IDC_PARENTCONSOLE, L"N/A");
                EnableWindow(GetDlgItem(hwndDlg, IDC_VIEWPARENTCONSOLE), FALSE);
            }

            // Mitigation policies

            PhpUpdateProcessMitigationPolicies(hwndDlg, processItem);

            // Protection

            PPH_STRING string = PhGetProcessProtectionString(
                processItem->Protection,
                (BOOLEAN)processItem->IsSecureProcess,
                (BOOLEAN)processItem->IsTamperProtected
                );
            PhSetDialogItemText(hwndDlg, IDC_PROTECTION, PhpGetStringOrNa(string));
            PhClearReference(&string);

            // Image type

            PhSetDialogItemText(hwndDlg, IDC_PROCESSTYPETEXT, PH_AUTO_T(PH_STRING, PhGetProcessItemImageTypeText(processItem))->Buffer);
            PhSetTimer(hwndDlg, PH_WINDOW_TIMER_DEFAULT, 1000, NULL);

            // Focus

            PhSetDialogFocus(hwndDlg, GetDlgItem(hwndDlg, IDC_PERMISSIONS));
        }
        break;
    case WM_DESTROY:
        {
            PhKillTimer(hwndDlg, PH_WINDOW_TIMER_DEFAULT);

            if (context->ProgramIcon)
            {
                DestroyIcon(context->ProgramIcon);
            }
        }
        break;
    case WM_NCDESTROY:
        {
            PhClearReference(&context->StartedText);
            PhClearReference(&context->CurrentDirectory);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            PphProcessGeneralDlgUpdateIcons(hwndDlg);
            PphProcessGeneralDlgUpdateProcessIcon(hwndDlg, context, processItem, LOWORD(wParam));
        }
        break;
    case WM_SHOWWINDOW:
        {
            PPH_LAYOUT_ITEM dialogItem;

            if (dialogItem = PhBeginPropPageLayout(hwndDlg, propPageContext))
            {
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_FILE), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_NAME), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_COMPANYNAME), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_COMPANYNAME_LINK), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_VERSION), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_FILENAME), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_INSPECT), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_OPENFILENAME), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_FILENAMEWIN32), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_INSPECT2), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_OPENFILENAME2), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_CMDLINE), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_VIEWCOMMANDLINE), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_CURDIR), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, context->StartedLabelHandle, dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_PARENTCONSOLE), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_PARENTPROCESS), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_VIEWPARENTPROCESS), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_VIEWPARENTCONSOLE), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_MITIGATION), dialogItem, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_VIEWMITIGATION), dialogItem, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_INTEGRITY), dialogItem, PH_ANCHOR_RIGHT | PH_ANCHOR_TOP);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_TERMINATE), dialogItem, PH_ANCHOR_RIGHT | PH_ANCHOR_TOP);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_PERMISSIONS), dialogItem, PH_ANCHOR_RIGHT | PH_ANCHOR_TOP);
                PhAddPropPageLayoutItem(hwndDlg, GetDlgItem(hwndDlg, IDC_PROCESS), dialogItem, PH_ANCHOR_ALL);
                PhEndPropPageLayout(hwndDlg, propPageContext);
            }
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDC_INSPECT:
            case IDC_INSPECT2:
                {
                    if (processItem->FileName)
                    {
                        if (
                            !PhIsNullOrEmptyString(processItem->FileName) &&
                            PhDoesFileExist(&processItem->FileName->sr)
                            )
                        {
                            PhShellExecuteUserString(
                                hwndDlg,
                                SETTING_PROGRAM_INSPECT_EXECUTABLES,
                                PhGetString(processItem->FileName),
                                FALSE,
                                L"Make sure the PE Viewer executable file is present."
                                );
                        }
                        else
                        {
                            PhShowStatus(hwndDlg, L"Unable to locate the file.", STATUS_NOT_FOUND, 0);
                        }
                    }
                }
                break;
            case IDC_OPENFILENAME:
            case IDC_OPENFILENAME2:
                {
                    if (processItem->FileName)
                    {
                        if (
                            !PhIsNullOrEmptyString(processItem->FileName) &&
                            PhDoesFileExist(&processItem->FileName->sr)
                            )
                        {
                            PhShellExecuteUserString(
                                hwndDlg,
                                SETTING_FILE_BROWSE_EXECUTABLE,
                                PhGetString(processItem->FileName),
                                FALSE,
                                L"Make sure the Explorer executable file is present."
                                );
                        }
                        else
                        {
                            PhShowStatus(hwndDlg, L"Unable to locate the file.", STATUS_NOT_FOUND, 0);
                        }
                    }
                }
                break;
            case IDC_VIEWCOMMANDLINE:
                {
                    if (processItem->CommandLine)
                    {
                        PPH_STRING commandLineString;
                        PPH_LIST commandLineList;

                        if (commandLineList = PhCommandLineToList(PhGetString(processItem->CommandLine)))
                        {
                            PH_STRING_BUILDER sb;

                            PhInitializeStringBuilder(&sb, 260);

                            for (ULONG i = 0; i < commandLineList->Count; i++)
                            {
                                PhAppendFormatStringBuilder(&sb, L"[%d] %s\r\n\r\n", i, PhGetString(commandLineList->Items[i]));
                            }

                            PhAppendFormatStringBuilder(&sb, L"[FULL] %s\r\n", PhGetString(processItem->CommandLine));

                            commandLineString = PhFinalStringBuilderString(&sb);

                            PhDereferenceObjects(commandLineList->Items, commandLineList->Count);
                            PhDereferenceObject(commandLineList);
                        }
                        else
                        {
                            commandLineString = PhReferenceObject(processItem->CommandLine);
                        }

                        PhShowInformationDialog(hwndDlg, PhGetString(commandLineString), 0);

                        PhDereferenceObject(commandLineString);
                    }
                }
                break;
            case IDC_VIEWPARENTPROCESS:
                {
                    PPH_PROCESS_ITEM parentProcessItem;

                    if (parentProcessItem = PhReferenceProcessItem(processItem->ParentProcessId))
                    {
                        SystemInformer_ShowProcessProperties(parentProcessItem);
                        PhDereferenceObject(parentProcessItem);
                    }
                    else
                    {
                        PhShowStatus(hwndDlg, L"The process does not exist.", STATUS_NOT_FOUND, 0);
                    }
                }
                break;
            case IDC_VIEWPARENTCONSOLE:
                {
                    PPH_PROCESS_ITEM parentProcessItem;
                    HANDLE consoleHostProcessId = (HANDLE)((ULONG_PTR)processItem->ConsoleHostProcessId & ~3);

                    if (parentProcessItem = PhReferenceProcessItem(consoleHostProcessId))
                    {
                        SystemInformer_ShowProcessProperties(parentProcessItem);
                        PhDereferenceObject(parentProcessItem);
                    }
                    else
                    {
                        PhShowStatus(hwndDlg, L"The process does not exist.", STATUS_NOT_FOUND, 0);
                    }
                }
                break;
            case IDC_VIEWMITIGATION:
                {
                    PhShowProcessMitigationPolicyDialog(hwndDlg, processItem->ProcessId);
                }
                break;
            case IDC_TERMINATE:
                {
                    PhUiTerminateProcesses(
                        hwndDlg,
                        &processItem,
                        1
                        );
                }
                break;
            case IDC_PERMISSIONS:
                {
                    PhEditSecurity(
                        PhCsForceNoParent ? NULL : hwndDlg,
                        PhGetStringOrEmpty(processItem->ProcessName),
                        L"Process",
                        PhpProcessGeneralOpenProcess,
                        PhpProcessGeneralCloseHandle,
                        processItem->ProcessId
                        );
                }
                break;
            case IDC_INTEGRITY:
                {
                    NTSTATUS status;
                    HANDLE processHandle = NULL;
                    ACCESS_MASK mandatoryPolicy = 0;
                    PPH_EMENU_ITEM selectedItem;
                    PPH_EMENU menu;
                    RECT rect;

                    if (!PhGetWindowRect(GetDlgItem(hwndDlg, IDC_INTEGRITY), &rect))
                        break;

                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 1, L"No-Write-Up", NULL, NULL), ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 2, L"No-Read-Up", NULL, NULL), ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 3, L"No-Execute-Up", NULL, NULL), ULONG_MAX);

                    status = PhOpenProcess(
                        &processHandle,
                        READ_CONTROL | WRITE_OWNER,
                        processItem->ProcessId
                        );

                    if (!NT_SUCCESS(status))
                    {
                        status = PhOpenProcess(
                            &processHandle,
                            READ_CONTROL,
                            processItem->ProcessId
                            );
                    }

                    if (NT_SUCCESS(status))
                    {
                        status = PhGetProcessMandatoryPolicy(processHandle, &mandatoryPolicy);

                        if (NT_SUCCESS(status))
                        {
                            if (FlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_WRITE_UP))
                            {
                                PhSetFlagsEMenuItem(menu, 1, PH_EMENU_CHECKED, PH_EMENU_CHECKED);
                            }

                            if (FlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_READ_UP))
                            {
                                PhSetFlagsEMenuItem(menu, 2, PH_EMENU_CHECKED, PH_EMENU_CHECKED);
                            }

                            if (FlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP))
                            {
                                PhSetFlagsEMenuItem(menu, 3, PH_EMENU_CHECKED, PH_EMENU_CHECKED);
                            }
                        }
                    }

                    if (!NT_SUCCESS(status))
                    {
                        for (ULONG i = 0; i < menu->Items->Count; i++)
                        {
                            PhSetDisabledEMenuItem(menu->Items->Items[i]);
                        }
                    }

                    selectedItem = PhShowEMenu(
                        menu,
                        hwndDlg,
                        PH_EMENU_SHOW_LEFTRIGHT,
                        PH_ALIGN_LEFT | PH_ALIGN_TOP,
                        rect.left,
                        rect.bottom
                        );

                    if (selectedItem && selectedItem->Id != ULONG_MAX)
                    {
                        if (PhShowConfirmMessage(
                            hwndDlg,
                            L"update",
                            L"the integrity label",
                            L"Altering the integrity label for a process may produce undesirable results, instability or data corruption.",
                            FALSE
                            ))
                        {
                            switch (selectedItem->Id)
                            {
                            case 1:
                                {
                                    if (BooleanFlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_WRITE_UP))
                                        ClearFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_WRITE_UP);
                                    else
                                        SetFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_WRITE_UP);

                                    status = PhSetProcessMandatoryPolicy(processHandle, mandatoryPolicy);
                                }
                                break;
                            case 2:
                                {
                                    if (BooleanFlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_READ_UP))
                                        ClearFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_READ_UP);
                                    else
                                        SetFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_READ_UP);

                                    status = PhSetProcessMandatoryPolicy(processHandle, mandatoryPolicy);
                                }
                                break;
                            case 3:
                                {
                                    if (BooleanFlagOn(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP))
                                        ClearFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP);
                                    else
                                        SetFlag(mandatoryPolicy, SYSTEM_MANDATORY_LABEL_NO_EXECUTE_UP);

                                    status = PhSetProcessMandatoryPolicy(processHandle, mandatoryPolicy);
                                }
                                break;
                            }
                        }

                        if (!NT_SUCCESS(status))
                        {
                            PhShowStatus(hwndDlg, L"Unable to set the integrity label", status, 0);
                        }
                    }

                    if (processHandle)
                    {
                        NtClose(processHandle);
                    }

                    PhDestroyEMenu(menu);
                }
                break;
            }
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case PSN_SETACTIVE:
                context->Enabled = TRUE;
                break;
            case PSN_KILLACTIVE:
                context->Enabled = FALSE;
                break;
            case NM_CLICK:
                {
                    switch (header->idFrom)
                    {
                    case IDC_COMPANYNAME_LINK:
                        {
                            if (processItem->FileName)
                            {
                                NTSTATUS status;
                                HANDLE fileHandle;

                                status = PhCreateFile(
                                    &fileHandle,
                                    &processItem->FileName->sr,
                                    FILE_READ_DATA | FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                                    FILE_ATTRIBUTE_NORMAL,
                                    FILE_SHARE_READ | FILE_SHARE_DELETE,
                                    FILE_OPEN,
                                    FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                                    );

                                if (NT_SUCCESS(status))
                                {
                                    PH_VERIFY_FILE_INFO info;

                                    memset(&info, 0, sizeof(PH_VERIFY_FILE_INFO));
                                    info.FileHandle = fileHandle;
                                    info.Flags = PH_VERIFY_VIEW_PROPERTIES;
                                    info.hWnd = hwndDlg;
                                    PhVerifyFileWithAdditionalCatalog(
                                        &info,
                                        processItem->PackageFullName,
                                        NULL
                                        );

                                    NtClose(fileHandle);
                                }
                                else
                                {
                                    PhShowStatus(hwndDlg, L"Unable to perform the operation.", status, 0);
                                }
                            }
                        }
                        break;
                    }
                }
                break;
            }
        }
        break;
    case WM_TIMER:
        {
            switch (wParam)
            {
            case PH_WINDOW_TIMER_DEFAULT:
                {
                    if (context->Enabled)
                        PhSetCurrentDirectoryText(hwndDlg, context, processItem);

                    if (!(context->Enabled && GetFocus() != context->StartedLabelHandle))
                        break;

                    if (processItem->CreateTime.QuadPart != 0)
                    {
                        LARGE_INTEGER startTime;
                        LARGE_INTEGER currentTime;
                        SYSTEMTIME startTimeFields;
                        PPH_STRING startTimeRelativeString;
                        PPH_STRING startTimeString;

                        PhQuerySystemTime(&currentTime);

                        if (processItem->CreateTime.QuadPart < currentTime.QuadPart)
                        {
                            startTime = processItem->CreateTime;
                            startTimeRelativeString = PH_AUTO(PhFormatTimeSpanRelative(currentTime.QuadPart - startTime.QuadPart));
                            PhLargeIntegerToLocalSystemTime(&startTimeFields, &startTime);
                            startTimeString = PhaFormatDateTime(&startTimeFields);

                            PhSetStartedText(context, PhaFormatString(
                                L"%s ago (%s)",
                                PhGetString(startTimeRelativeString),
                                PhGetString(startTimeString)
                                )->Buffer);
                        }
                        else
                        {
                            PhSetStartedText(context, L"\u221E");
                        }
                    }
                    else
                    {
                        PhSetStartedText(context, L"N/A");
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
