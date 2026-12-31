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

typedef struct _AT_CONSENT_REQUEST
{
    LONG RefCount;
    LONG Abandoned;
    PH_EVENT CompletedEvent;
    HWND DialogHandle;
    LONG Shown;
    ULONG64 ShownTick;
    ULONG64 SubmitTick;
    BOOLEAN Raised;

    PAT_CONNECTION Connection;
    BOOLEAN ConnectionRequest;

    PCAT_ACTION_INFO Action;
    HICON MainIcon;
    PPH_STRING Instruction;
    PPH_STRING Content;
    PPH_STRING Footer;
    PPH_STRING FooterUpdate;
    ULONG FooterSeconds;
    BOOLEAN OfferPolicies;
    BOOLEAN OfferDelegate;
    BOOLEAN OfferHoldAnswer;
    PCWSTR AcceptText;
    PCWSTR DeclineText;
    HWND ComboHandle;

    BOOLEAN Allowed;
    AT_SESSION_POLICY Policy;
    BOOLEAN HoldRequested;
    BOOLEAN AnsweredByHold;
    BOOLEAN TimedOut;
    BOOLEAN Failed;
} AT_CONSENT_REQUEST, *PAT_CONSENT_REQUEST;

static PH_WORK_QUEUE AtpConsentWorkQueue;

typedef enum _AT_CONNECT_ANSWER
{
    AtConnectAnswerAsk,
    AtConnectAnswerAllow,
    AtConnectAnswerDeny,
} AT_CONNECT_ANSWER;

typedef struct _AT_HELD_CONNECT_ANSWER
{
    ULONG LauncherProcessId;
    LARGE_INTEGER LauncherStartTime;
    AT_CONNECT_ANSWER Answer;
} AT_HELD_CONNECT_ANSWER, *PAT_HELD_CONNECT_ANSWER;

static PH_QUEUED_LOCK AtpConnectAnswerLock = PH_QUEUED_LOCK_INIT;
static PH_ARRAY AtpConnectAnswers = { 0 };

VOID AtConsentInitialize(
    VOID
    )
{
    PhInitializeWorkQueue(&AtpConsentWorkQueue, 0, 1, 1000);
}

VOID AtConsentUninitialize(
    VOID
    )
{
    PhDeleteWorkQueue(&AtpConsentWorkQueue);

    if (AtpConnectAnswers.Items)
        PhDeleteArray(&AtpConnectAnswers);
}

VOID AtpCreateSessionPolicyControls(
    _In_ HWND DialogHandle,
    _In_ PAT_CONSENT_REQUEST Request
    );

VOID AtpCenterWindowOnUserMonitor(
    _In_ HWND WindowHandle
    )
{
    HWND foregroundWindow;
    HMONITOR monitor = NULL;
    MONITORINFO monitorInfo;
    RECT rect;
    PH_RECTANGLE rectangle;
    PH_RECTANGLE bounds;

    if (foregroundWindow = GetForegroundWindow())
        monitor = MonitorFromWindow(foregroundWindow, MONITOR_DEFAULTTONULL);

    if (!monitor)
    {
        POINT cursor;

        if (PhGetCursorPos(&cursor))
            monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    }

    RtlZeroMemory(&monitorInfo, sizeof(MONITORINFO));
    monitorInfo.cbSize = sizeof(MONITORINFO);

    if (!monitor || !GetMonitorInfo(monitor, &monitorInfo))
    {
        PhCenterWindow(WindowHandle, NULL);
        return;
    }

    if (!PhGetWindowRect(WindowHandle, &rect))
        return;

    PhRectToRectangle(&rectangle, &rect);
    PhRectToRectangle(&bounds, &monitorInfo.rcWork);
    PhCenterRectangle(&rectangle, &bounds);

    MoveWindow(WindowHandle, rectangle.Left, rectangle.Top, rectangle.Width, rectangle.Height, FALSE);
}

PPH_STRING AtpFormatConnectionRequester(
    _In_ PAT_CONNECTION Connection
    );

VOID AtpDereferenceConsentRequest(
    _In_ PAT_CONSENT_REQUEST Request
    )
{
    if (InterlockedDecrement(&Request->RefCount) == 0)
    {
        if (Request->MainIcon)
            DestroyIcon(Request->MainIcon);

        PhClearReference(&Request->Instruction);
        PhClearReference(&Request->Content);
        PhClearReference(&Request->Footer);
        PhClearReference(&Request->FooterUpdate);

        if (Request->Connection)
            PhDereferenceObject(Request->Connection);

        PhFree(Request);
    }
}

VOID AtpEnsureLauncherVerified(
    _In_ PAT_CONNECTION Connection
    )
{
    PPH_STRING launcher = NULL;
    PPH_STRING signer = NULL;
    VERIFY_RESULT result;

    PhAcquireQueuedLockExclusive(&Connection->Lock);
    if (!Connection->LauncherVerifyChecked && Connection->LauncherImageName)
        launcher = PhReferenceObject(Connection->LauncherImageName);
    PhReleaseQueuedLockExclusive(&Connection->Lock);

    if (!launcher)
        return;

    result = PhVerifyFile(PhGetString(launcher), &signer);
    PhDereferenceObject(launcher);

    PhAcquireQueuedLockExclusive(&Connection->Lock);
    if (!Connection->LauncherVerifyChecked)
    {
        Connection->LauncherVerifyChecked = TRUE;
        Connection->LauncherVerifyResult = result;
        AtSanitizeDisplayString(signer);
        PhMoveReference(&Connection->LauncherSignerName, signer);
        signer = NULL;
    }
    PhReleaseQueuedLockExclusive(&Connection->Lock);

    PhClearReference(&signer);
}

VOID AtpAppendStdioClients(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_ PAT_CONNECTION Connection
    )
{
    ULONG i;

    for (i = 0; i < Connection->StdioClientIds->Count; i++)
    {
        HANDLE processId = Connection->StdioClientIds->Items[i];
        PPH_PROCESS_ITEM processItem;

        if (i != 0)
            PhAppendStringBuilder2(Builder, L", ");

        if (processItem = PhReferenceProcessItem(processId))
        {
            PPH_STRING name;

            name = PhFormatString(
                L"%s (%lu)",
                PhGetStringOrDefault(processItem->ProcessName, L"unknown"),
                HandleToUlong(processId)
                );
            AtSanitizeDisplayString(name);
            PhAppendStringBuilder(Builder, &name->sr);

            PhDereferenceObject(name);
            PhDereferenceObject(processItem);
        }
        else
        {
            PhAppendFormatStringBuilder(Builder, L"pid %lu", HandleToUlong(processId));
        }
    }
}

BOOLEAN AtpLauncherMatchesStdio(
    _In_ PAT_CONNECTION Connection
    )
{
    ULONG i;

    if (Connection->StdioOrigin != AtStdioResolved || !Connection->LauncherProcessId)
        return FALSE;

    for (i = 0; i < Connection->StdioClientIds->Count; i++)
    {
        if (HandleToUlong(Connection->StdioClientIds->Items[i]) == Connection->LauncherProcessId)
            return TRUE;
    }

    return FALSE;
}

BOOLEAN AtpLauncherContradictsStdio(
    _In_ PAT_CONNECTION Connection
    )
{
    return
        Connection->StdioOrigin == AtStdioResolved &&
        !!Connection->LauncherProcessId &&
        !AtpLauncherMatchesStdio(Connection);
}

// The launcher was found alive with the start time simcp reported, and it holds the broker's
// standard handles. Only such a launcher can be matched by a held connect answer.
BOOLEAN AtpIsLauncherVerified(
    _In_ PAT_CONNECTION Connection
    )
{
    return Connection->LauncherStartTime.QuadPart != 0 && AtpLauncherMatchesStdio(Connection);
}

// The answer held for this connection's launcher. Must be called with the lock held.
PAT_HELD_CONNECT_ANSWER AtpFindHeldConnectAnswer(
    _In_ PAT_CONNECTION Connection
    )
{
    SIZE_T i;

    if (!AtpConnectAnswers.Items)
        return NULL;

    for (i = 0; i < AtpConnectAnswers.Count; i++)
    {
        PAT_HELD_CONNECT_ANSWER held = PhItemArray(&AtpConnectAnswers, i);

        if (held->LauncherProcessId == Connection->LauncherProcessId &&
            held->LauncherStartTime.QuadPart == Connection->LauncherStartTime.QuadPart)
        {
            return held;
        }
    }

    return NULL;
}

AT_CONNECT_ANSWER AtpGetHeldConnectAnswer(
    _In_ PAT_CONNECTION Connection
    )
{
    AT_CONNECT_ANSWER answer = AtConnectAnswerAsk;
    PAT_HELD_CONNECT_ANSWER held;

    if (!AtpIsLauncherVerified(Connection))
        return AtConnectAnswerAsk;

    PhAcquireQueuedLockShared(&AtpConnectAnswerLock);

    if (held = AtpFindHeldConnectAnswer(Connection))
        answer = held->Answer;

    PhReleaseQueuedLockShared(&AtpConnectAnswerLock);

    return answer;
}

VOID AtpHoldConnectAnswer(
    _In_ PAT_CONNECTION Connection,
    _In_ BOOLEAN Allowed
    )
{
    AT_HELD_CONNECT_ANSWER entry;
    PAT_HELD_CONNECT_ANSWER held;

    // The prompt offers the checkbox only for a verified launcher.
    assert(AtpIsLauncherVerified(Connection));

    entry.LauncherProcessId = Connection->LauncherProcessId;
    entry.LauncherStartTime = Connection->LauncherStartTime;
    entry.Answer = Allowed ? AtConnectAnswerAllow : AtConnectAnswerDeny;

    PhAcquireQueuedLockExclusive(&AtpConnectAnswerLock);

    if (!AtpConnectAnswers.Items)
        PhInitializeArray(&AtpConnectAnswers, sizeof(AT_HELD_CONNECT_ANSWER), 4);

    if (held = AtpFindHeldConnectAnswer(Connection))
        *held = entry;
    else
        PhAddItemArray(&AtpConnectAnswers, &entry);

    PhReleaseQueuedLockExclusive(&AtpConnectAnswerLock);
}

PPH_STRING AtpFormatRequester(
    _In_ PAT_CONNECTION Connection
    )
{
    PH_STRING_BUILDER builder;
    PPH_STRING launcher = NULL;
    PPH_STRING broker = NULL;

    AtpEnsureLauncherVerified(Connection);

    PhInitializeStringBuilder(&builder, 128);

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    PhAppendStringBuilder2(&builder, L"Requested by ");

    if (Connection->ClientName)
    {
        PhAppendStringBuilder(&builder, &Connection->ClientName->sr);

        if (Connection->ClientVersion)
        {
            PhAppendCharStringBuilder(&builder, L' ');
            PhAppendStringBuilder(&builder, &Connection->ClientVersion->sr);
        }
    }
    else
    {
        PhAppendStringBuilder2(&builder, L"an unidentified client");
    }

    // Whoever holds the broker's standard handles is driving the session, and that is the one
    // identity here that was established rather than claimed.
    switch (Connection->StdioOrigin)
    {
    case AtStdioResolved:
        PhAppendStringBuilder2(&builder, L"\nClient: ");
        AtpAppendStdioClients(&builder, Connection);
        break;
    case AtStdioConsole:
        PhAppendStringBuilder2(&builder, L"\nClient: a console");
        break;
    default:
        PhAppendStringBuilder2(&builder, L"\nClient: not verified");
        break;
    }

    if (Connection->BrokerImageName)
        broker = PhGetBaseName(Connection->BrokerImageName);

    PhAppendFormatStringBuilder(&builder, L"\nBroker: %s (verified)", PhGetStringOrDefault(broker, L"unknown"));
    PhClearReference(&broker);

    // The claim survived the handshake, which refuses one the handles disprove, but holding them is
    // not the same as having created the broker: the verdict below is still about the image alone.
    if (Connection->LauncherImageName)
        launcher = PhGetBaseName(Connection->LauncherImageName);

    PhAppendFormatStringBuilder(&builder, L"\nLauncher: %s (self-reported)", PhGetStringOrDefault(launcher, L"unknown"));
    PhClearReference(&launcher);

    PhAppendFormatStringBuilder(&builder, L"\nUser: %s", PhGetStringOrDefault(Connection->UserName, L"unknown"));

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    return PhFinalStringBuilderString(&builder);
}

HICON AtpCreateRequestIcon(
    _In_ PAT_CONNECTION Connection
    )
{
    PPH_STRING clientImageName = NULL;
    HANDLE clientProcessId = NULL;
    ULONG clientCount = 0;
    ULONG i;
    LONG dpi;
    LONG largeSize;
    LONG smallSize;
    HICON clientIcon = NULL;
    HICON unusedIcon = NULL;
    HBITMAP clientBitmap = NULL;
    HBITMAP shieldBitmap = NULL;
    HBITMAP compositeBitmap = NULL;
    HBITMAP maskBitmap = NULL;
    HDC compositeDc = NULL;
    HDC sourceDc = NULL;
    HGDIOBJ oldComposite = NULL;
    HGDIOBJ oldSource = NULL;
    BITMAPINFO bitmapInfo;
    PVOID bits;
    BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    ICONINFO iconInfo;
    HICON result = NULL;

    // The verified client rather than the self-reported launcher. The broker holds its own stdin,
    // so it is skipped; anything but one other holder gets the stock shield.
    PhAcquireQueuedLockExclusive(&Connection->Lock);

    if (Connection->StdioOrigin == AtStdioResolved && Connection->StdioClientIds)
    {
        for (i = 0; i < Connection->StdioClientIds->Count; i++)
        {
            HANDLE processId = Connection->StdioClientIds->Items[i];

            if (HandleToUlong(processId) == Connection->BrokerProcessId)
                continue;

            clientProcessId = processId;
            clientCount++;
        }
    }

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    // Not the process provider: a client that has just started is not in it yet, which is the
    // ordinary case here.
    if (clientCount == 1)
        PhGetProcessImageFileNameByProcessId(clientProcessId, &clientImageName);

    if (!clientImageName)
        return NULL;

    dpi = PhGetWindowDpi(SystemInformer_GetWindowHandle());
    largeSize = PhGetSystemMetrics(SM_CXICON, dpi);
    smallSize = PhGetSystemMetrics(SM_CXSMICON, dpi);

    PhExtractIconEx(&clientImageName->sr, TRUE, 0, largeSize, largeSize, smallSize, smallSize, &clientIcon, &unusedIcon);
    PhDereferenceObject(clientImageName);

    if (unusedIcon)
        DestroyIcon(unusedIcon);
    if (!clientIcon)
        return NULL;

    // Both helpers yield premultiplied 32-bit bitmaps, so a plain alpha blend composes them.
    clientBitmap = PhIconToBitmap(clientIcon, largeSize, largeSize);
    DestroyIcon(clientIcon);

    if (!clientBitmap)
        return NULL;

    RtlZeroMemory(&bitmapInfo, sizeof(BITMAPINFO));
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = largeSize;
    bitmapInfo.bmiHeader.biHeight = -largeSize;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    if ((shieldBitmap = PhGetShieldBitmap(dpi, smallSize, smallSize)) &&
        (compositeDc = CreateCompatibleDC(NULL)) &&
        (sourceDc = CreateCompatibleDC(NULL)) &&
        (compositeBitmap = CreateDIBSection(compositeDc, &bitmapInfo, DIB_RGB_COLORS, &bits, NULL, 0)) &&
        (maskBitmap = CreateBitmap(largeSize, largeSize, 1, 1, NULL)))
    {
        oldComposite = SelectObject(compositeDc, compositeBitmap);

        oldSource = SelectObject(sourceDc, clientBitmap);
        GdiAlphaBlend(compositeDc, 0, 0, largeSize, largeSize, sourceDc, 0, 0, largeSize, largeSize, blend);

        SelectObject(sourceDc, shieldBitmap);
        GdiAlphaBlend(compositeDc, largeSize - smallSize, largeSize - smallSize, smallSize, smallSize, sourceDc, 0, 0, smallSize, smallSize, blend);

        SelectObject(sourceDc, oldSource);
        SelectObject(compositeDc, oldComposite);

        RtlZeroMemory(&iconInfo, sizeof(ICONINFO));
        iconInfo.fIcon = TRUE;
        iconInfo.hbmMask = maskBitmap;
        iconInfo.hbmColor = compositeBitmap;
        result = CreateIconIndirect(&iconInfo);
    }

    if (maskBitmap)
        DeleteBitmap(maskBitmap);
    if (compositeBitmap)
        DeleteBitmap(compositeBitmap);
    if (sourceDc)
        DeleteDC(sourceDc);
    if (compositeDc)
        DeleteDC(compositeDc);
    if (shieldBitmap)
        DeleteBitmap(shieldBitmap);

    DeleteBitmap(clientBitmap);

    return result;
}

PPH_STRING AtFormatCallerDescription(
    _In_ PAT_CONNECTION Connection
    )
{
    PH_STRING_BUILDER builder;

    PhInitializeStringBuilder(&builder, 256);

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    if (Connection->ClientName)
    {
        PhAppendStringBuilder(&builder, &Connection->ClientName->sr);

        if (Connection->ClientVersion)
        {
            PhAppendCharStringBuilder(&builder, L' ');
            PhAppendStringBuilder(&builder, &Connection->ClientVersion->sr);
        }
    }
    else
    {
        PhAppendStringBuilder2(&builder, L"an MCP client that did not identify itself");
    }

    PhAppendStringBuilder2(&builder, L" (unverified) launched via ");
    PhAppendStringBuilder2(&builder, PhGetStringOrDefault(Connection->LauncherImageName, L"an unknown process"));
    PhAppendStringBuilder2(&builder, L" (unverified)");

    PhAppendFormatStringBuilder(
        &builder,
        L"; running as %s at %s integrity",
        PhGetStringOrDefault(Connection->UserName, L"the current user"),
        Connection->IntegrityString ? Connection->IntegrityString : L"unknown"
        );

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    return PhFinalStringBuilderString(&builder);
}

VOID AtAudit(
    _In_ PAT_CONNECTION Connection,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target,
    _In_ PCWSTR Outcome
    )
{
    PPH_STRING message;
    PPH_STRING client;
    PPH_STRING target = NULL;

    PhAcquireQueuedLockExclusive(&Connection->Lock);
    client = Connection->ClientName ? PhReferenceObject(Connection->ClientName) : NULL;
    PhReleaseQueuedLockExclusive(&Connection->Lock);

    if (Target && Target->Kind != AtTargetNone)
        target = AtFormatTargetAudit(Target);

    if (target)
    {
        message = PhFormatString(
            L"AgentTools: connection %u (%s, client %s) %s on %s%s%s: %s",
            Connection->ConnectionId,
            PhGetStringOrDefault(Connection->UserName, L"unknown user"),
            PhGetStringOrDefault(client, L"unidentified"),
            Action->AuditName,
            PhGetString(target),
            Target->Parameter ? L" to " : L"",
            Target->Parameter ? PhGetString(Target->Parameter) : L"",
            Outcome
            );
    }
    else
    {
        message = PhFormatString(
            L"AgentTools: connection %u (%s, client %s) %s: %s",
            Connection->ConnectionId,
            PhGetStringOrDefault(Connection->UserName, L"unknown user"),
            PhGetStringOrDefault(client, L"unidentified"),
            Action->AuditName,
            Outcome
            );
    }

    if (message)
    {
        PhLogMessageEntry(PH_LOG_ENTRY_MESSAGE, message);
        PhDereferenceObject(message);
    }

    PhClearReference(&target);
    PhClearReference(&client);
}

HRESULT CALLBACK AtpConsentDialogCallback(
    _In_ HWND WindowHandle,
    _In_ UINT Notification,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ LONG_PTR Context
    )
{
    PAT_CONSENT_REQUEST request = (PAT_CONSENT_REQUEST)Context;

    switch (Notification)
    {
    case TDN_CREATED:
        {
            WritePointerRelease(&request->DialogHandle, WindowHandle);
            PhSetApplicationWindowIcon(WindowHandle);

            // The agent must not be able to read its own consent prompt through a screenshot or a
            // capture API; screen readers are unaffected.
            SetWindowDisplayAffinity(WindowHandle, WDA_EXCLUDEFROMCAPTURE);

            // Where the user is looking, not where the main window sits: a consent prompt that
            // comes up on another monitor is a consent prompt that gets missed.
            AtpCenterWindowOnUserMonitor(WindowHandle);

            // A custom main icon suppresses the task dialog's own sound.
            MessageBeep(MB_ICONEXCLAMATION);

            // Topmost because the foreground cannot be relied on: a worker thread may not take it
            // while the user is typing elsewhere. Raised without taking the input focus.
            SetWindowPos(WindowHandle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

            // The countdown and the waiter's bound both run from here, not from submission.
            request->ShownTick = PhQueryWaitTime();
            WriteRelease(&request->Shown, 1);

            if (request->OfferPolicies)
                AtpCreateSessionPolicyControls(WindowHandle, request);

            if (ReadAcquire(&request->Abandoned))
                SendMessage(WindowHandle, TDM_CLICK_BUTTON, IDNO, 0);
        }
        break;
    case TDN_DESTROYED:
        // Cleared here rather than after the dialog call returns, so nothing can post to a handle
        // the system is free to recycle.
        WritePointerRelease(&request->DialogHandle, NULL);
        break;
    case TDN_BUTTON_CLICKED:
        {
            // The drop-down only means something with the action button.
            if (wParam == IDYES && request->ComboHandle)
            {
                LONG index = ComboBox_GetCurSel(request->ComboHandle);

                if (index != CB_ERR)
                    request->Policy = (AT_SESSION_POLICY)ComboBox_GetItemData(request->ComboHandle, index);
            }
        }
        break;
    case TDN_TIMER:
        {
            ULONG elapsed = (ULONG)wParam;

            // Raise the dialog once it is on screen. A worker thread may not take the foreground
            // while the user is typing elsewhere; then the taskbar button flashes instead.
            if (!request->Raised)
            {
                request->Raised = TRUE;
                SetForegroundWindow(WindowHandle);

                if (GetForegroundWindow() != WindowHandle)
                {
                    FLASHWINFO flash;

                    RtlZeroMemory(&flash, sizeof(FLASHWINFO));
                    flash.cbSize = sizeof(FLASHWINFO);
                    flash.hwnd = WindowHandle;
                    flash.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
                    FlashWindowEx(&flash);
                }
            }

            // Bounded wait: deny when nobody answers.
            if (elapsed >= AT_CONSENT_TIMEOUT_MS || ReadAcquire(&request->Abandoned))
            {
                if (elapsed >= AT_CONSENT_TIMEOUT_MS)
                    request->TimedOut = TRUE;

                SendMessage(WindowHandle, TDM_CLICK_BUTTON, IDNO, 0);
            }
            else
            {
                ULONG seconds = (AT_CONSENT_TIMEOUT_MS - elapsed + 999) / 1000;
                PH_FORMAT format[3];
                PPH_STRING footer;

                if (request->FooterSeconds == seconds)
                    break;

                request->FooterSeconds = seconds;
                PhInitFormatS(&format[0], L"Automatically denied in ");
                PhInitFormatU(&format[1], seconds);
                PhInitFormatS(&format[2], L" seconds.");
                footer = PhFormat(format, RTL_NUMBER_OF(format), 64);
                SendMessage(WindowHandle, TDM_UPDATE_ELEMENT_TEXT, TDE_FOOTER, (LPARAM)footer->Buffer);

                // Footer is what config.pszFooter points at for the life of the dialog; the
                // countdown replaces this one instead.
                PhMoveReference(&request->FooterUpdate, footer);
            }
        }
        break;
    }

    return S_OK;
}

typedef struct _AT_BUTTON_ROW
{
    RECT Rect;
    HWND ButtonHandle;
    HWND DialogHandle;
} AT_BUTTON_ROW, *PAT_BUTTON_ROW;

BOOL CALLBACK AtpFindLeftmostButton(
    _In_ HWND WindowHandle,
    _In_ LPARAM Context
    )
{
    PAT_BUTTON_ROW row = (PAT_BUTTON_ROW)Context;
    WCHAR className[16];
    RECT rect;

    // TDN_CREATED arrives before the dialog is shown, so test the style bit, not IsWindowVisible.
    if ((PhGetWindowStyle(WindowHandle) & WS_VISIBLE) &&
        GetClassName(WindowHandle, className, RTL_NUMBER_OF(className)) &&
        PhEqualStringZ(className, L"Button", TRUE) &&
        (PhGetWindowStyle(WindowHandle) & BS_TYPEMASK) <= BS_DEFPUSHBUTTON)
    {
        PhGetWindowRect(WindowHandle, &rect);
        PhScreenToClientRect(row->DialogHandle, &rect);

        if (!row->ButtonHandle || rect.left < row->Rect.left)
        {
            row->Rect = rect;
            row->ButtonHandle = WindowHandle;
        }
    }

    return TRUE;
}

VOID AtpCreateSessionPolicyControls(
    _In_ HWND DialogHandle,
    _In_ PAT_CONSENT_REQUEST Request
    )
{
    static PCWSTR longLabel = L"Authorization this session:";
    static PCWSTR shortLabel = L"This session:";
    static PCWSTR items[] = { L"Ask every time", L"Allow for this session", L"Delegate to client" };
    AT_BUTTON_ROW row;
    PCWSTR labelText;
    HFONT font;
    LONG dpi;
    HDC hdc;
    HGDIOBJ oldFont = NULL;
    RECT textRect;
    LONG margin;
    LONG gap;
    LONG labelWidth;
    LONG comboWidth;
    LONG itemWidth = 0;
    LONG available;
    ULONG i;
    HWND label;
    HWND combo;
    LONG index;

    RtlZeroMemory(&row, sizeof(AT_BUTTON_ROW));
    row.DialogHandle = DialogHandle;
    EnumChildWindows(DialogHandle, AtpFindLeftmostButton, (LPARAM)&row);

    if (!row.ButtonHandle)
        return;

    font = GetWindowFont(row.ButtonHandle);
    dpi = PhGetWindowDpi(DialogHandle);
    margin = PhMultiplyDivideSigned(12, dpi, USER_DEFAULT_SCREEN_DPI);
    gap = PhMultiplyDivideSigned(6, dpi, USER_DEFAULT_SCREEN_DPI);
    available = row.Rect.left - margin - PhMultiplyDivideSigned(16, dpi, USER_DEFAULT_SCREEN_DPI);

    hdc = GetDC(DialogHandle);
    if (font)
        oldFont = SelectObject(hdc, font);

    // The drop-down is as wide as its widest item plus the arrow and the edit padding.
    for (i = 0; i < RTL_NUMBER_OF(items); i++)
    {
        RtlZeroMemory(&textRect, sizeof(RECT));
        DrawText(hdc, items[i], -1, &textRect, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
        itemWidth = max(itemWidth, textRect.right);
    }

    comboWidth = itemWidth + PhGetSystemMetrics(SM_CXVSCROLL, dpi) + PhMultiplyDivideSigned(14, dpi, USER_DEFAULT_SCREEN_DPI);

    // The long label when the row has room for it and the drop-down, else the short one.
    labelText = longLabel;
    RtlZeroMemory(&textRect, sizeof(RECT));
    DrawText(hdc, labelText, -1, &textRect, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
    labelWidth = textRect.right;

    if (labelWidth + gap + comboWidth > available)
    {
        labelText = shortLabel;
        RtlZeroMemory(&textRect, sizeof(RECT));
        DrawText(hdc, labelText, -1, &textRect, DT_CALCRECT | DT_SINGLELINE | DT_NOPREFIX);
        labelWidth = textRect.right;
    }

    if (oldFont)
        SelectObject(hdc, oldFont);
    PhReleaseDC(DialogHandle, hdc);

    comboWidth = min(comboWidth, available - labelWidth - gap);

    if (comboWidth < PhMultiplyDivideSigned(80, dpi, USER_DEFAULT_SCREEN_DPI))
        return;

    label = CreateWindowEx(
        0,
        WC_STATIC,
        labelText,
        WS_CHILD | WS_VISIBLE | SS_LEFT | SS_CENTERIMAGE,
        margin,
        row.Rect.top,
        labelWidth,
        row.Rect.bottom - row.Rect.top,
        DialogHandle,
        NULL,
        PluginInstance->DllBase,
        NULL
        );
    combo = CreateWindowEx(
        0,
        WC_COMBOBOX,
        NULL,
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST,
        margin + labelWidth + gap,
        row.Rect.top,
        comboWidth,
        (row.Rect.bottom - row.Rect.top) + PhMultiplyDivideSigned(80, dpi, USER_DEFAULT_SCREEN_DPI), // includes the list
        DialogHandle,
        NULL,
        PluginInstance->DllBase,
        NULL
        );

    if (!label || !combo)
        return;

    if (font)
    {
        SetWindowFont(label, font, FALSE);
        SetWindowFont(combo, font, FALSE);
    }

    // Above the DirectUI surface, which clips its siblings.
    SetWindowPos(label, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    SetWindowPos(combo, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);

    // The choice lasts for this connection; the persistent setting lives in Options.
    index = ComboBox_AddString(combo, items[0]);
    ComboBox_SetItemData(combo, index, AtSessionAsk);
    index = ComboBox_AddString(combo, items[1]);
    ComboBox_SetItemData(combo, index, AtSessionAllow);

    if (Request->OfferDelegate)
    {
        index = ComboBox_AddString(combo, items[2]);
        ComboBox_SetItemData(combo, index, AtSessionDelegate);
    }

    ComboBox_SetCurSel(combo, 0);

    // The dialog was themed before these controls existed. In dark mode, run theming again so the
    // drop-down gets its subclass and the label's parent answers WM_CTLCOLORSTATIC in theme colors.
    if (PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT))
        PhInitializeWindowTheme(DialogHandle, TRUE);

    Request->ComboHandle = combo;
}

VOID AtpCompleteConnectionRequest(
    _In_ PAT_CONSENT_REQUEST Request
    )
{
    PAT_CONNECTION connection = Request->Connection;
    BOOLEAN held = FALSE;
    PCWSTR reason;

    // The connection went away before anyone answered: nothing to record.
    if (ReadAcquire(&Request->Abandoned) && !Request->TimedOut)
        return;

    // TimedOut is published by the waiter before the Abandoned store the check above acquires, so
    // it is only reliable here; the worker may have computed HoldRequested against a stale FALSE.
    if (Request->HoldRequested && !Request->TimedOut)
    {
        AtpHoldConnectAnswer(connection, Request->Allowed);
        held = TRUE;
    }

    if (Request->Allowed)
    {
        WriteRelease((PLONG)&connection->Approval, AtApprovalAllowed);

        if (Request->AnsweredByHold)
            reason = L"allowed by the answer held for this launcher";
        else if (held)
            reason = L"allowed by the user, and held for this launcher's connections";
        else
            reason = L"allowed by the user";

        AtAudit(connection, &AtActionInfo[AtActionConnect], NULL, reason);
        return;
    }

    WriteRelease((PLONG)&connection->Approval, AtApprovalDenied);

    if (Request->Failed)
        reason = L"denied (the confirmation could not be shown)";
    else if (Request->TimedOut)
        reason = L"denied (no answer in time)";
    else if (Request->AnsweredByHold)
        reason = L"denied by the answer held for this launcher";
    else if (held)
        reason = L"denied by the user, and held for this launcher's connections";
    else
        reason = L"denied by the user";

    AtAudit(connection, &AtActionInfo[AtActionConnect], NULL, reason);

    if (Request->TimedOut)
    {
        PhShowIconNotification(
            L"Agent connection denied",
            L"An agent connected to System Informer and nobody allowed it in time. It was disconnected."
            );
    }

    AtConnectionClose(connection, SimcpCloseRejected,
        Request->Failed ? SimcpHelloRejectedInternal : SimcpHelloRejectedByUser);
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS NTAPI AtpConsentDialogWorker(
    _In_ PVOID Parameter
    )
{
    PAT_CONSENT_REQUEST request = Parameter;
    TASKDIALOGCONFIG config;
    TASKDIALOG_BUTTON buttons[2];
    ULONG button = IDNO;
    BOOLEAN holdAnswer = FALSE;
    AT_CONNECT_ANSWER held = AtConnectAnswerAsk;

    // Only the connection prompt offers the checkbox: nothing else publishes the answer, and the
    // controls AtpCreateSessionPolicyControls hand-places would sit on top of it.
    NT_ASSERT(!request->OfferHoldAnswer || (request->ConnectionRequest && !request->OfferPolicies));

    if (request->OfferHoldAnswer)
        held = AtpGetHeldConnectAnswer(request->Connection);

    // Prompts are shown one at a time, so a burst of connections queues up behind the first. An
    // answer the user chose to hold while this one waited answers it too, instead of asking again.
    if (held != AtConnectAnswerAsk)
    {
        request->AnsweredByHold = TRUE;
        button = held == AtConnectAnswerAllow ? IDYES : IDNO;
    }
    else if (!ReadAcquire(&request->Abandoned))
    {
        // Built now rather than at the handshake: by the time the dialog comes up the client has
        // usually sent initialize, so it can be named.
        if (request->ConnectionRequest)
            PhMoveReference(&request->Content, AtpFormatConnectionRequester(request->Connection));

        // No owner on purpose: an owner is disabled for the dialog's lifetime, and the user may
        // want to inspect the target in the main window before answering.
        RtlZeroMemory(&config, sizeof(TASKDIALOGCONFIG));
        config.cbSize = sizeof(TASKDIALOGCONFIG);
        config.hInstance = PluginInstance->DllBase;
        config.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_CALLBACK_TIMER | TDF_SIZE_TO_CONTENT;
        config.pszWindowTitle = L"System Informer";

        // The broker's icon badged with a shield; the stock shield when it cannot be read.
        if (request->MainIcon)
        {
            config.dwFlags |= TDF_USE_HICON_MAIN;
            config.hMainIcon = request->MainIcon;
        }
        else
        {
            config.pszMainIcon = TD_SHIELD_ICON;
        }
        config.pszMainInstruction = PhGetString(request->Instruction);
        config.pszContent = PhGetString(request->Content);
        config.pszFooter = PhGetString(request->Footer);
        config.pfCallback = AtpConsentDialogCallback;
        config.lpCallbackData = (LONG_PTR)request;
        config.cxWidth = 250;

        // The checkbox shares the button row with Approve and Deny, which at cxWidth 250 leaves
        // its label about 250 px at 100% scaling (Segoe UI 9pt). Keep the label within that so it
        // stays on one line.
        if (request->OfferHoldAnswer)
            config.pszVerificationText = L"Don't ask again for this agent's session";

        buttons[0].nButtonID = IDYES;
        buttons[0].pszButtonText = request->AcceptText ? request->AcceptText : L"Approve";
        buttons[1].nButtonID = IDNO;
        buttons[1].pszButtonText = request->DeclineText ? request->DeclineText : L"Deny";
        config.cButtons = RTL_NUMBER_OF(buttons);
        config.pButtons = buttons;
        config.nDefaultButton = IDNO;

        // A dialog that could not be shown is not a decision, and must not be reported as one.
        if (!PhShowTaskDialog(&config, &button, NULL, &holdAnswer))
        {
            request->Failed = TRUE;
            button = IDNO;
        }
    }

    // A late answer is not a decision: the waiter already denied.
    if (!ReadAcquire(&request->Abandoned))
    {
        request->Allowed = button == IDYES;

        // TDF_ALLOW_DIALOG_CANCELLATION returns IDCANCEL for Escape and the close button, and the
        // countdown dismisses with IDNO. Neither is an answer, so neither carries forward.
        request->HoldRequested = holdAnswer && !request->TimedOut && (button == IDYES || button == IDNO);
    }

    request->ComboHandle = NULL;

    WritePointerRelease(&request->DialogHandle, NULL);

    if (request->ConnectionRequest)
        AtpCompleteConnectionRequest(request);

    PhSetEvent(&request->CompletedEvent);

    return STATUS_SUCCESS;
}

VOID NTAPI AtpConsentDialogDeleteItem(
    _In_ PUSER_THREAD_START_ROUTINE Function,
    _In_ PVOID Context
    )
{
    AtpDereferenceConsentRequest(Context);
}

PAT_CONSENT_REQUEST AtpCreateConsentRequest(
    _In_ PCAT_ACTION_INFO Action,
    _In_ PAT_CONNECTION Connection
    )
{
    PAT_CONSENT_REQUEST request;

    request = PhAllocateZero(sizeof(AT_CONSENT_REQUEST));
    request->RefCount = 2; // the caller and the dialog work item
    PhInitializeEvent(&request->CompletedEvent);
    request->Action = Action;
    request->MainIcon = AtpCreateRequestIcon(Connection);
    request->Footer = PhFormatString(L"Automatically denied in %u seconds.", AT_CONSENT_TIMEOUT_MS / 1000);

    return request;
}

VOID AtpSubmitConsentRequest(
    _In_ PAT_CONSENT_REQUEST Request
    )
{
    Request->SubmitTick = PhQueryWaitTime();
    PhQueueItemWorkQueueEx(&AtpConsentWorkQueue, AtpConsentDialogWorker, Request, AtpConsentDialogDeleteItem, NULL);
}

AT_CONSENT_RESULT AtpWaitForConsentRequest(
    _In_ PAT_CONNECTION Connection,
    _In_ PAT_CONSENT_REQUEST Request,
    _In_ BOOLEAN AbandonOnCancel,
    _Out_ AT_SESSION_POLICY* Policy
    )
{
    AT_CONSENT_RESULT result = AtConsentTimeout;
    LARGE_INTEGER timeout;
    HWND dialogHandle;

    *Policy = AtSessionAsk;

    while (TRUE)
    {
        if (PhWaitForEvent(&Request->CompletedEvent, PhTimeoutFromMilliseconds(&timeout, 250)))
        {
            if (Request->TimedOut)
                result = AtConsentTimeout;
            else if (Request->Failed)
                result = AtConsentFailed;
            else
                result = Request->Allowed ? AtConsentAllowed : AtConsentDenied;

            *Policy = Request->Policy;
            break;
        }

        if (AtMcpPumpDuringWait(Connection) || AtConnectionIsClosing(Connection))
        {
            // The client cancelled the call (or went away): close the dialog, nothing to send.
            if (AbandonOnCancel || AtConnectionIsClosing(Connection))
            {
                WriteRelease(&Request->Abandoned, 1);
                if (dialogHandle = ReadPointerAcquire(&Request->DialogHandle))
                    PostMessage(dialogHandle, TDM_CLICK_BUTTON, IDNO, 0);
            }

            result = AtConsentCancelled;
            break;
        }

        // The dialog denies itself at the bound once shown; until then it may be queued behind
        // other requests, so the wait is bounded from submission as well.
        if (ReadAcquire(&Request->Shown) ?
            PhQueryWaitTime() - Request->ShownTick > UInt32x32To64(AT_CONSENT_TIMEOUT_MS + 5000, PH_TIMEOUT_MS) :
            PhQueryWaitTime() - Request->SubmitTick > UInt32x32To64(AT_CONSENT_QUEUE_TIMEOUT_MS, PH_TIMEOUT_MS))
        {
            Request->TimedOut = TRUE;
            WriteRelease(&Request->Abandoned, 1);
            if (dialogHandle = ReadPointerAcquire(&Request->DialogHandle))
                PostMessage(dialogHandle, TDM_CLICK_BUTTON, IDNO, 0);
            result = AtConsentTimeout;
            break;
        }
    }

    return result;
}

AT_CONSENT_RESULT AtpAskUser(
    _In_ PAT_TOOL_CALL Call,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target,
    _Out_ AT_SESSION_POLICY* Policy
    )
{
    PAT_CONNECTION connection = Call->Connection;
    PAT_CONSENT_REQUEST request;
    PPH_STRING requester;
    AT_CONSENT_RESULT result;

    requester = AtpFormatRequester(connection);
    request = AtpCreateConsentRequest(Action, connection);

    // The headline is the one thing to check: the action, its target and, when the action sets a
    // value, that value. The body is who asks.
    if (Target && Target->Kind != AtTargetNone)
    {
        PPH_STRING headline = AtFormatTargetHeadline(Target);

        request->Instruction = PhFormatString(
            L"%s %s%s%s?",
            Action->Headline,
            PhGetString(headline),
            Target->Parameter ? L" to " : L"",
            Target->Parameter ? PhGetString(Target->Parameter) : L""
            );
        PhDereferenceObject(headline);
    }
    else
    {
        request->Instruction = PhFormatString(L"%s?", Action->Headline);
    }

    // Every tool asks the same way; the drop-down decides whether this connection is asked again.
    request->OfferPolicies = TRUE;
    request->OfferDelegate = Call->ClientElicitation;

    if (Action->Tier == AtTierNetworkEgress)
        request->Content = PhFormatString(L"%s\n\nThis sends the request off this machine to a service on the internet.", PhGetString(requester));
    else
        request->Content = PhReferenceObject(requester);

    PhDereferenceObject(requester);

    AtpSubmitConsentRequest(request);
    result = AtpWaitForConsentRequest(connection, request, TRUE, Policy);

    if (result == AtConsentTimeout)
    {
        PhShowIconNotification(
            L"Agent request denied",
            L"An agent asked System Informer to perform an action and nobody confirmed it in time. The request was denied."
            );
    }

    AtpDereferenceConsentRequest(request);

    return result;
}

BOOLEAN AtpConfirmSessionPolicy(
    _In_ PAT_TOOL_CALL Call,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target,
    _In_ AT_SESSION_POLICY Policy
    )
{
    static CONST PH_STRINGREF undo = PH_STRINGREF_INIT(
        L"\n\nRevoke grants on the Agents options page, or disconnecting the agent, undoes it.");
    PAT_CONNECTION connection = Call->Connection;
    PAT_CONSENT_REQUEST request;
    AT_SESSION_POLICY policy;
    AT_CONSENT_RESULT result;
    PPH_STRING content;
    PPH_STRING target = NULL;
    PCWSTR scope;

    request = AtpCreateConsentRequest(Action, connection);
    PhMoveReference(&request->Footer,
        PhFormatString(L"No answer in %u seconds keeps asking each time.", AT_CONSENT_TIMEOUT_MS / 1000));

    if (Policy == AtSessionDelegate)
    {
        request->Instruction = PhCreateString(L"Let the client confirm this from now on?");
        content = PhFormatString(
            L"Later requests to %s are confirmed by the connected client instead of by System "
            L"Informer, which cannot check how the client presents them.",
            Action->Verb
            );
        request->AcceptText = L"Let the client ask";
        request->DeclineText = L"Keep asking here";
    }
    else
    {
        request->Instruction = PhCreateString(L"Stop asking about this for this connection?");

        if (Target)
            target = AtFormatTargetGrantScope(Target);

        // A classed grant covers every tool in the class, and the description says so.
        if (scope = AtConsentClassDescription(Action->Class))
            content = PhFormatString(L"This connection will be able to %s in %s without being asked again.", scope, PhGetStringOrDefault(target, L"any process"));
        else if (target)
            content = PhFormatString(L"This connection will be able to %s without being asked again, for %s only.", Action->Verb, PhGetString(target));
        else
            content = PhFormatString(L"This connection will be able to %s, against any target, without being asked again.", Action->Verb);

        PhClearReference(&target);

        request->AcceptText = L"Stop asking";
        request->DeclineText = L"Ask each time";
    }

    request->Content = PhConcatStringRef2(&content->sr, &undo);
    PhDereferenceObject(content);

    AtpSubmitConsentRequest(request);
    result = AtpWaitForConsentRequest(connection, request, TRUE, &policy);
    AtpDereferenceConsentRequest(request);

    return result == AtConsentAllowed;
}

PPH_STRING AtpFormatConnectionRequester(
    _In_ PAT_CONNECTION Connection
    )
{
    PH_STRING_BUILDER builder;
    PPH_STRING launcher = NULL;

    AtpEnsureLauncherVerified(Connection);

    PhInitializeStringBuilder(&builder, 256);

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    // The client's own name when it has sent initialize; the launcher as reported.
    if (Connection->ClientName)
    {
        PhAppendStringBuilder2(&builder, L"Requested by ");
        PhAppendStringBuilder(&builder, &Connection->ClientName->sr);

        if (Connection->ClientVersion)
        {
            PhAppendCharStringBuilder(&builder, L' ');
            PhAppendStringBuilder(&builder, &Connection->ClientVersion->sr);
        }

        PhAppendCharStringBuilder(&builder, L'\n');
    }

    if (Connection->LauncherImageName)
        launcher = PhGetBaseName(Connection->LauncherImageName);

    PhAppendFormatStringBuilder(
        &builder,
        L"Process: %s (PID %lu)%s",
        PhGetStringOrDefault(launcher, L"unknown"),
        Connection->LauncherProcessId,
        AtpLauncherMatchesStdio(Connection) ? L"" : L" (UNVERIFIED)"
        );
    PhClearReference(&launcher);

    if (Connection->LauncherVerifyChecked && Connection->LauncherVerifyResult == VrTrusted)
        PhAppendFormatStringBuilder(&builder, L"\nSigner: %s (trusted)", PhGetStringOrDefault(Connection->LauncherSignerName, L"unknown"));
    else if (!Connection->LauncherVerifyChecked || Connection->LauncherVerifyResult == VrUnknown)
        PhAppendStringBuilder2(&builder, L"\nSigner: not verified");
    else
        PhAppendStringBuilder2(&builder, L"\nSigner: not trusted");

    PhAppendFormatStringBuilder(&builder, L"\nUser: %s", PhGetStringOrDefault(Connection->UserName, L"unknown"));

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    return PhFinalStringBuilderString(&builder);
}

VOID AtConsentRequestConnection(
    _In_ PAT_CONNECTION Connection
    )
{
    PCAT_ACTION_INFO action = &AtActionInfo[AtActionConnect];
    PAT_CONSENT_REQUEST request;

    if (PhGetIntegerSetting(action->ConfirmSetting) == AT_CONFIRM_NONE)
    {
        WriteRelease((PLONG)&Connection->Approval, AtApprovalAllowed);
        return;
    }

    // An earlier prompt whose checkbox was ticked answers this one.
    switch (AtpGetHeldConnectAnswer(Connection))
    {
    case AtConnectAnswerAllow:
        WriteRelease((PLONG)&Connection->Approval, AtApprovalAllowed);
        AtAudit(Connection, action, NULL, L"allowed by the answer held for this launcher");
        return;
    case AtConnectAnswerDeny:
        WriteRelease((PLONG)&Connection->Approval, AtApprovalDenied);
        AtAudit(Connection, action, NULL, L"denied by the answer held for this launcher");
        AtConnectionClose(Connection, SimcpCloseRejected, SimcpHelloRejectedByUser);
        return;
    }

    request = AtpCreateConsentRequest(action, Connection);
    request->ConnectionRequest = TRUE;
    // Only a verified launcher can be recognised again, so only it can have an answer held.
    request->OfferHoldAnswer = AtpIsLauncherVerified(Connection);
    request->Connection = PhReferenceObject(Connection);
    request->Instruction = PhFormatString(L"%s?", action->Headline);
    // Content is built when the dialog comes up, so the client's name can be included.

    Connection->ApprovalRequest = request;
    AtpSubmitConsentRequest(request);
}

AT_CONSENT_RESULT AtConsentWaitForConnection(
    _In_ PAT_CONNECTION Connection
    )
{
    PAT_CONSENT_REQUEST request = Connection->ApprovalRequest;
    AT_CONSENT_RESULT result;
    AT_SESSION_POLICY policy;

    if (request)
    {
        result = AtpWaitForConsentRequest(Connection, request, FALSE, &policy);

        // The call was cancelled while the dialog is still up: keep it for the next call.
        if (result == AtConsentCancelled && !AtConnectionIsClosing(Connection))
            return AtConsentCancelled;

        Connection->ApprovalRequest = NULL;
        AtpDereferenceConsentRequest(request);
    }

    return ReadAcquire((PLONG)&Connection->Approval) == AtApprovalAllowed ? AtConsentAllowed : AtConsentDenied;
}

VOID AtConsentReleaseConnection(
    _In_ PAT_CONNECTION Connection
    )
{
    PAT_CONSENT_REQUEST request = Connection->ApprovalRequest;
    HWND dialogHandle;

    if (!request)
        return;

    WriteRelease(&request->Abandoned, 1);
    if (dialogHandle = ReadPointerAcquire(&request->DialogHandle))
        PostMessage(dialogHandle, TDM_CLICK_BUTTON, IDNO, 0);

    Connection->ApprovalRequest = NULL;
    AtpDereferenceConsentRequest(request);
}

PCWSTR AtConsentClassDescription(
    _In_ AT_CONSENT_CLASS Class
    )
{
    switch (Class)
    {
    case AtConsentClassHandleNames:
        return L"read the names of the objects behind handles";
    case AtConsentClassThreadStacks:
        return L"read thread stacks and their symbols";
    case AtConsentClassProcessMemory:
        return L"read the contents of process memory";
    }

    return NULL;
}

AT_SESSION_POLICY AtpGetSessionPolicy(
    _In_ PAT_CONNECTION Connection,
    _In_ PCAT_ACTION_INFO Action
    )
{
    AT_SESSION_POLICY policy;

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    if (Action->Class != AtConsentClassNone)
        policy = Connection->ClassPolicy[Action->Class];
    else
        policy = Connection->SessionPolicy[Action->Action];

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    return policy;
}

VOID AtpSetSessionPolicy(
    _In_ PAT_CONNECTION Connection,
    _In_ PCAT_ACTION_INFO Action,
    _In_ AT_SESSION_POLICY Policy
    )
{
    PhAcquireQueuedLockExclusive(&Connection->Lock);

    if (Action->Class != AtConsentClassNone)
        Connection->ClassPolicy[Action->Class] = Policy;
    else
        Connection->SessionPolicy[Action->Action] = Policy;

    PhReleaseQueuedLockExclusive(&Connection->Lock);
}

// Fills the scope fields of Grant from Target; the strings are not set.
VOID AtpGetGrantScope(
    _In_opt_ PAT_TARGET Target,
    _Out_ PAT_SESSION_GRANT Grant,
    _Out_ PPH_STRINGREF Name
    )
{
    memset(Grant, 0, sizeof(AT_SESSION_GRANT));
    PhInitializeEmptyStringRef(Name);
    Grant->Scope = AtTargetNone;

    if (!Target)
        return;

    if (Target->ProcessItem)
    {
        Grant->Scope = AtTargetProcess;
        Grant->ProcessId = HandleToUlong(Target->ProcessItem->ProcessId);
        Grant->SequenceNumber = Target->ProcessItem->ProcessSequenceNumber;
    }
    else if (Target->Kind == AtTargetService)
    {
        Grant->Scope = AtTargetService;
        *Name = Target->ServiceItem->Name->sr;
    }
    else if (Target->Kind == AtTargetDevice)
    {
        Grant->Scope = AtTargetDevice;
        *Name = Target->DeviceInstanceId->sr;
    }
}

BOOLEAN AtpFindGrant(
    _In_ PAT_CONNECTION Connection,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target
    )
{
    AT_SESSION_GRANT key;
    PH_STRINGREF name;
    BOOLEAN found = FALSE;
    ULONG i;

    AtpGetGrantScope(Target, &key, &name);

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    for (i = 0; i < Connection->Grants->Count; i++)
    {
        PAT_SESSION_GRANT grant = Connection->Grants->Items[i];

        if (Action->Class != AtConsentClassNone ? grant->Class != Action->Class : grant->Action != Action->Action)
            continue;
        if (grant->Scope != key.Scope)
            continue;
        if (grant->Scope == AtTargetProcess &&
            (grant->ProcessId != key.ProcessId || grant->SequenceNumber != key.SequenceNumber))
            continue;
        if ((grant->Scope == AtTargetService || grant->Scope == AtTargetDevice) &&
            !PhEqualStringRef(&grant->Name->sr, &name, TRUE))
            continue;

        found = TRUE;
        break;
    }

    PhReleaseQueuedLockExclusive(&Connection->Lock);

    return found;
}

VOID AtpAddGrant(
    _In_ PAT_CONNECTION Connection,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target
    )
{
    PAT_SESSION_GRANT grant;
    PH_STRINGREF name;

    if (AtpFindGrant(Connection, Action, Target))
        return;

    grant = PhAllocate(sizeof(AT_SESSION_GRANT));
    AtpGetGrantScope(Target, grant, &name);
    grant->Action = Action->Action;
    grant->Class = Action->Class;

    if (name.Length)
        grant->Name = PhCreateString2(&name);

    if (Target)
        grant->ScopeText = AtFormatTargetGrantScope(Target);
    else
        grant->ScopeText = PhCreateString(L"any target");

    PhAcquireQueuedLockExclusive(&Connection->Lock);
    PhAddItemList(Connection->Grants, grant);
    PhReleaseQueuedLockExclusive(&Connection->Lock);
}

VOID AtConsentClearGrants(
    _In_ PAT_CONNECTION Connection
    )
{
    ULONG i;

    PhAcquireQueuedLockExclusive(&Connection->Lock);

    for (i = 0; i < Connection->Grants->Count; i++)
    {
        PAT_SESSION_GRANT grant = Connection->Grants->Items[i];

        PhClearReference(&grant->Name);
        PhClearReference(&grant->ScopeText);
        PhFree(grant);
    }

    PhClearList(Connection->Grants);
    memset(Connection->SessionPolicy, 0, sizeof(Connection->SessionPolicy));
    memset(Connection->ClassPolicy, 0, sizeof(Connection->ClassPolicy));

    PhReleaseQueuedLockExclusive(&Connection->Lock);
}

VOID AtConsentRevokeGrants(
    _In_ ULONG ConnectionId
    )
{
    PPH_LIST connections;
    ULONG i;

    connections = AtServerSnapshotConnections();

    if (!connections)
        return;

    for (i = 0; i < connections->Count; i++)
    {
        PAT_CONNECTION connection = connections->Items[i];

        if (connection->ConnectionId != ConnectionId)
            continue;

        AtConsentClearGrants(connection);
        AtAudit(connection, &AtActionInfo[AtActionConnect], NULL, L"session grants revoked");
    }

    PhDereferenceObject(connections);
}

AT_CONSENT_RESULT AtConsentGate(
    _In_ PAT_TOOL_CALL Call,
    _In_ PCAT_ACTION_INFO Action,
    _In_opt_ PAT_TARGET Target
    )
{
    PAT_CONNECTION connection = Call->Connection;
    AT_CONSENT_RESULT result;
    AT_SESSION_POLICY policy;
    ULONG confirm;

    confirm = PhGetIntegerSetting(Action->ConfirmSetting);

    // Authorization not required: chosen per tool by the user in Options. The call itself is audited
    // by the caller either way; what is recorded here is that nobody was asked.
    if (confirm == AT_CONFIRM_NONE)
    {
        if (Action->Tier != AtTierRead)
            AtAudit(connection, Action, Target, L"allowed without confirmation");

        return AtConsentAllowed;
    }

    // A grant this connection holds for this target, chosen in the dialog. Revoke grants, or
    // Disconnect, clears it from the options page.
    if (AtpFindGrant(connection, Action, Target))
    {
        if (Action->Tier != AtTierRead)
            AtAudit(connection, Action, Target, L"allowed by a grant held for this connection");

        return AtConsentAllowed;
    }

    policy = AtpGetSessionPolicy(connection, Action);

    if (confirm == AT_CONFIRM_ALWAYS && policy != AtSessionDelegate)
    {
        result = AtpAskUser(Call, Action, Target, &policy);

        // A standing grant is broader than the request that was just approved, so it is confirmed
        // on its own. Declining withholds only the grant: this call was already allowed.
        if (result == AtConsentAllowed && policy != AtSessionAsk)
        {
            if (AtpConfirmSessionPolicy(Call, Action, Target, policy))
            {
                // The choice lasts for this connection only; Revoke grants voids it.
                if (policy == AtSessionAllow)
                {
                    PCWSTR outcome = L"granted for this connection on any target";

                    if (Target)
                        outcome = L"granted for this connection on this target";

                    AtpAddGrant(connection, Action, Target);
                    AtAudit(connection, Action, Target, outcome);
                }
                else
                {
                    AtpSetSessionPolicy(connection, Action, policy);
                    AtAudit(connection, Action, NULL, L"delegated to the client's prompt for this connection");
                }
            }
            else
            {
                policy = AtSessionAsk;
                AtAudit(connection, Action, NULL, L"standing grant not confirmed; this call only");
            }
        }
    }
    else
    {
        // Dialogs are off for this action: the client's elicitation UI is the human check, and
        // without one the call is refused. Every call goes to the client, because System
        // Informer cannot see how the client asked; remembering an answer is the client's job.
        result = AtMcpElicitConsent(Call, Action, Target);
    }

    switch (result)
    {
    case AtConsentAllowed:
        AtAudit(connection, Action, Target, L"allowed");
        break;
    case AtConsentDenied:
        AtAudit(connection, Action, Target, L"denied by the user");
        break;
    case AtConsentTimeout:
        AtAudit(connection, Action, Target, L"denied (no answer in time)");
        break;
    case AtConsentDeclined:
        AtAudit(connection, Action, Target, L"declined through the client");
        break;
    case AtConsentCancelled:
        AtAudit(connection, Action, Target, L"cancelled by the client");
        break;
    case AtConsentElicitationRequired:
        AtAudit(connection, Action, Target, L"refused (confirmation delegated to a client without elicitation)");
        break;
    case AtConsentInputRequired:
        AtAudit(connection, Action, Target, L"confirmation requested through the client");
        break;
    default:
        AtAudit(connection, Action, Target, L"confirmation failed");
        break;
    }

    return result;
}
