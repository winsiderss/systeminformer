/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2014-2026
 *
 */

#include <phapp.h>
#include <phplug.h>
#include <settings.h>
#include <phsettings.h>
#include <mainwnd.h>
#include <emenu.h>
#include <procprv.h>
#include <srvprv.h>
#include <ntstrsafe.h>

#define WM_PH_LOG_UPDATED (WM_APP + 300)

INT_PTR CALLBACK PhpLogDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

HWND PhLogWindowHandle = NULL;
static PH_LAYOUT_MANAGER WindowLayoutManager;
static RECT MinimumSize;
static HWND AutoScrollHandle;
static HWND SearchWindowHandle;
static HWND ListViewHandle;
static HFONT WindowFont = NULL;
static PPH_LISTVIEW_CONTEXT ListViewContext;
static ULONG ListViewCount;
static ULONG_PTR SearchMatchHandle = 0;
static PPH_LIST FilteredLogIndices = NULL;
static PH_CALLBACK_REGISTRATION LoggedRegistration;
static BOOLEAN ListViewStateInitializing = FALSE;
static BOOLEAN ListViewAutoScroll = FALSE;

VOID PhShowLogDialog(
    VOID
    )
{
    if (!PhLogWindowHandle)
    {
        PhLogWindowHandle = PhCreateDialog(
            PhInstanceHandle,
            MAKEINTRESOURCE(IDD_LOG),
            NULL,
            PhpLogDlgProc,
            NULL
            );
        PhRegisterDialog(PhLogWindowHandle);
        ShowWindow(PhLogWindowHandle, SW_SHOW);
        PhUpdateWindow(PhLogWindowHandle);
    }

    if (IsMinimized(PhLogWindowHandle))
    {
        ShowWindow(PhLogWindowHandle, SW_RESTORE);
        PhUpdateWindow(PhLogWindowHandle);
    }
    else
        SetForegroundWindow(PhLogWindowHandle);
}

_Function_class_(PH_CALLBACK_FUNCTION)
static VOID NTAPI LoggedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    if (PhLogWindowHandle)
    {
        PostMessage(PhLogWindowHandle, WM_PH_LOG_UPDATED, 0, 0);
    }
}

static PPH_STRING PhpGetLogEntryVersion(
    _In_ PPH_LOG_ENTRY Entry
    )
{
    if (Entry->Type >= PH_LOG_ENTRY_PROCESS_FIRST && Entry->Type <= PH_LOG_ENTRY_PROCESS_LAST)
    {
        if (Entry->Process.Record && !PhIsNullOrEmptyString(Entry->Process.Record->FileVersion))
            return Entry->Process.Record->FileVersion;
    }
    else if (Entry->Type >= PH_LOG_ENTRY_SERVICE_FIRST && Entry->Type <= PH_LOG_ENTRY_SERVICE_LAST)
    {
        if (!PhIsNullOrEmptyString(Entry->Service.FileVersion))
            return Entry->Service.FileVersion;
    }

    return NULL;
}

static PPH_STRING PhpGetLogEntryCommandLine(
    _In_ PPH_LOG_ENTRY Entry
    )
{
    if (Entry->Type >= PH_LOG_ENTRY_PROCESS_FIRST && Entry->Type <= PH_LOG_ENTRY_PROCESS_LAST)
    {
        if (Entry->Process.Record && !PhIsNullOrEmptyString(Entry->Process.Record->CommandLine))
            return Entry->Process.Record->CommandLine;
    }

    return NULL;
}

static PPH_LOG_ENTRY PhpGetLogEntryAtListIndex(
    _In_ ULONG ListIndex
    )
{
    if (ListIndex >= ListViewCount)
        return NULL;

    if (SearchMatchHandle && FilteredLogIndices)
    {
        ULONG bufferIndex;

        if (ListIndex >= FilteredLogIndices->Count)
            return NULL;

        bufferIndex = PtrToUlong(FilteredLogIndices->Items[ListIndex]);

        if (bufferIndex >= PhLogBuffer.Count)
            return NULL;

        return PhGetItemCircularBuffer_PVOID(&PhLogBuffer, bufferIndex);
    }

    if (ListIndex >= PhLogBuffer.Count)
        return NULL;

    return PhGetItemCircularBuffer_PVOID(&PhLogBuffer, PhLogBuffer.Count - ListIndex - 1);
}

static BOOLEAN PhpLogEntryMatchesSearch(
    _In_ PPH_LOG_ENTRY Entry
    )
{
    PCPH_STRINGREF typeString;
    PPH_STRING message;
    PPH_STRING version;
    PPH_STRING commandLine;
    BOOLEAN matched = FALSE;

    if (!SearchMatchHandle)
        return TRUE;

    typeString = PhFormatLogType(Entry);

    if (PhSearchControlMatch(SearchMatchHandle, typeString))
        return TRUE;

    version = PhpGetLogEntryVersion(Entry);

    if (version && PhSearchControlMatch(SearchMatchHandle, &version->sr))
        return TRUE;

    commandLine = PhpGetLogEntryCommandLine(Entry);

    if (commandLine && PhSearchControlMatch(SearchMatchHandle, &commandLine->sr))
        return TRUE;

    message = PhFormatLogEntry(Entry);
    matched = PhSearchControlMatch(SearchMatchHandle, &message->sr);
    PhDereferenceObject(message);

    return matched;
}

static VOID PhpUpdateLogList(
    VOID
    )
{
    if (SearchMatchHandle)
    {
        ULONG count = PhLogBuffer.Count;

        if (!FilteredLogIndices)
            FilteredLogIndices = PhCreateList(64);
        else
            PhClearList(FilteredLogIndices);

        // Iterate oldest to newest so row 0 matches the unfiltered display order.
        while (count > 0)
        {
            PPH_LOG_ENTRY entry;

            count--;
            entry = PhGetItemCircularBuffer_PVOID(&PhLogBuffer, count);

            if (entry && PhSearchControlMatchResult(SearchMatchHandle, PhpLogEntryMatchesSearch(entry)))
                PhAddItemList(FilteredLogIndices, UlongToPtr(count));
        }

        ListViewCount = FilteredLogIndices->Count;
    }
    else
    {
        if (FilteredLogIndices)
            PhClearList(FilteredLogIndices);

        ListViewCount = PhLogBuffer.Count;
    }

    PhListView_SetItemCount(ListViewContext, ListViewCount, LVSICF_NOSCROLL);
    InvalidateRect(ListViewHandle, NULL, FALSE);

    if (ListViewCount >= 2 && ReadBooleanAcquire(&ListViewAutoScroll))
    {
        BOOLEAN itemVisible;

        if (PhListView_IsItemVisible(ListViewContext, ListViewCount - 1, &itemVisible) && !itemVisible)
        {
            PhListView_EnsureItemVisible(ListViewContext, ListViewCount - 1, FALSE);
        }
    }
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
static VOID NTAPI PhpLogSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    SearchMatchHandle = MatchHandle;
    PhpUpdateLogList();
}

static PPH_STRING PhpGetStringForSelectedLogEntries(
    _In_ BOOLEAN All
    )
{
    PH_STRING_BUILDER stringBuilder;
    ULONG i;

    if (ListViewCount == 0)
        return PhReferenceEmptyString();

    PhInitializeStringBuilder(&stringBuilder, 0x100);

    for (i = 0; i < ListViewCount; i++)
    {
        PPH_LOG_ENTRY entry;
        SYSTEMTIME systemTime;
        PCPH_STRINGREF string;
        PPH_STRING temp;
        PPH_STRING version;
        PPH_STRING commandLine;
        ULONG itemState;

        if (!All)
        {
            if (!PhListView_GetItemState(ListViewContext, i, LVIS_SELECTED, &itemState) || !FlagOn(itemState, LVIS_SELECTED))
                continue;
        }

        entry = PhpGetLogEntryAtListIndex(i);

        if (!entry)
            continue;

        PhLargeIntegerToLocalSystemTime(&systemTime, &entry->Time);
        temp = PhFormatDateTime(&systemTime);
        PhAppendStringBuilder(&stringBuilder, &temp->sr);
        PhDereferenceObject(temp);
        PhAppendStringBuilder2(&stringBuilder, L": ");

        string = PhFormatLogType(entry);
        PhAppendStringBuilder(&stringBuilder, string);
        PhAppendStringBuilder2(&stringBuilder, L" ");
        temp = PhFormatLogEntry(entry);
        PhAppendStringBuilder(&stringBuilder, &temp->sr);
        PhDereferenceObject(temp);

        version = PhpGetLogEntryVersion(entry);

        if (version)
        {
            PhAppendStringBuilder2(&stringBuilder, L" (");
            PhAppendStringBuilder(&stringBuilder, &version->sr);
            PhAppendStringBuilder2(&stringBuilder, L")");
        }

        commandLine = PhpGetLogEntryCommandLine(entry);

        if (commandLine)
        {
            PhAppendStringBuilder2(&stringBuilder, L" [");
            PhAppendStringBuilder(&stringBuilder, &commandLine->sr);
            PhAppendStringBuilder2(&stringBuilder, L"]");
        }

        PhAppendStringBuilder2(&stringBuilder, L"\r\n");
    }

    return PhFinalStringBuilderString(&stringBuilder);
}

INT_PTR CALLBACK PhpLogDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            PhSetApplicationWindowIcon(hwndDlg);

            AutoScrollHandle = GetDlgItem(hwndDlg, IDC_AUTOSCROLL);
            SearchWindowHandle = GetDlgItem(hwndDlg, IDC_SEARCH);
            ListViewHandle = GetDlgItem(hwndDlg, IDC_LIST);
            ListViewContext = PhListView_Initialize(ListViewHandle);

            PhCreateSearchControl(
                hwndDlg,
                SearchWindowHandle,
                L"Search Log",
                PhpLogSearchControlCallback,
                NULL
                );
            WindowFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg));

            PhSetListViewStyle(ListViewHandle, TRUE, TRUE);
            PhSetControlTheme(ListViewHandle, L"explorer");
            SetWindowFont(ListViewHandle, WindowFont, FALSE);
            PhSetExtendedListView(ListViewHandle);
            PhListView_AddColumn(ListViewContext, 0, 0, 0, LVCFMT_LEFT, 140, L"Time");
            PhListView_AddColumn(ListViewContext, 1, 1, 1, LVCFMT_LEFT, 140, L"Type");
            PhListView_AddColumn(ListViewContext, 2, 2, 2, LVCFMT_LEFT, 260, L"Message");
            PhListView_AddColumn(ListViewContext, 3, 3, 3, LVCFMT_LEFT, 100, L"Version");
            PhListView_AddColumn(ListViewContext, 4, 4, 4, LVCFMT_LEFT, 300, L"Command line");
            PhLoadListViewColumnsFromSetting(SETTING_LOG_LIST_VIEW_COLUMNS, ListViewHandle);

            PhInitializeLayoutManager(&WindowLayoutManager, hwndDlg);
            PhAddLayoutItem(&WindowLayoutManager, SearchWindowHandle, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&WindowLayoutManager, GetDlgItem(hwndDlg, IDC_LIST), NULL, PH_ANCHOR_ALL);
            PhAddLayoutItem(&WindowLayoutManager, GetDlgItem(hwndDlg, IDOK), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&WindowLayoutManager, GetDlgItem(hwndDlg, IDC_COPY), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&WindowLayoutManager, GetDlgItem(hwndDlg, IDC_SAVE), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&WindowLayoutManager, AutoScrollHandle, NULL, PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT);
            PhAddLayoutItem(&WindowLayoutManager, GetDlgItem(hwndDlg, IDC_CLEAR), NULL, PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT);

            MinimumSize.left = 0;
            MinimumSize.top = 0;
            MinimumSize.right = 290;
            MinimumSize.bottom = 150;
            MapDialogRect(hwndDlg, &MinimumSize);

            if (PhValidWindowPlacementFromSetting(SETTING_LOG_WINDOW_POSITION))
                PhLoadWindowPlacementFromSetting(SETTING_LOG_WINDOW_POSITION, SETTING_LOG_WINDOW_SIZE, hwndDlg);
            else
                PhCenterWindow(hwndDlg, PhMainWndHandle);

            ListViewStateInitializing = TRUE;
            WriteBooleanRelease(&ListViewAutoScroll, TRUE);
            Button_SetCheck(AutoScrollHandle, BST_CHECKED);
            ListViewStateInitializing = FALSE;

            PhRegisterCallback(PhGetGeneralCallback(GeneralCallbackLoggedEvent), LoggedCallback, NULL, &LoggedRegistration);
            PhpUpdateLogList();

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            PhSaveListViewColumnsToSetting(SETTING_LOG_LIST_VIEW_COLUMNS, ListViewHandle);
            PhSaveWindowPlacementToSetting(SETTING_LOG_WINDOW_POSITION, SETTING_LOG_WINDOW_SIZE, hwndDlg);

            PhDeleteLayoutManager(&WindowLayoutManager);

            PhUnregisterCallback(PhGetGeneralCallback(GeneralCallbackLoggedEvent), &LoggedRegistration);
            PhUnregisterDialog(PhLogWindowHandle);
            PhLogWindowHandle = NULL;

            PhListView_Destroy(ListViewContext);
            ListViewContext = NULL;

            SearchMatchHandle = 0;
            PhClearReference(&FilteredLogIndices);
            if (WindowFont)
            {
                DeleteFont(WindowFont);
                WindowFont = NULL;
            }
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDCANCEL:
            case IDOK:
                DestroyWindow(hwndDlg);
                break;
            case IDC_CLEAR:
                {
                    PhClearLogEntries();
                    PhpUpdateLogList();
                }
                break;
            case IDC_COPY:
                {
                    PPH_STRING string;
                    ULONG selectedCount = 0;

                    if (!PhListView_GetSelectedCount(ListViewContext, &selectedCount))
                        break;

                    if (selectedCount == 0)
                    {
                        // User didn't select anything, so copy all items.
                        string = PhpGetStringForSelectedLogEntries(TRUE);
                        PhListView_SetStateAllItems(ListViewContext, LVIS_SELECTED, LVIS_SELECTED);
                    }
                    else
                    {
                        string = PhpGetStringForSelectedLogEntries(FALSE);
                    }

                    PhSetClipboardString(hwndDlg, &string->sr);
                    PhDereferenceObject(string);
                }
                break;
            case IDC_SAVE:
                {
                    static PH_FILETYPE_FILTER filters[] =
                    {
                        { L"Text files (*.txt)", L"*.txt" },
                        { L"All files (*.*)", L"*.*" }
                    };
                    PVOID fileDialog;

                    fileDialog = PhCreateSaveFileDialog();

                    PhSetFileDialogFilter(fileDialog, filters, sizeof(filters) / sizeof(PH_FILETYPE_FILTER));
                    PhSetFileDialogFileName(fileDialog, L"System Informer Log.txt");

                    if (PhShowFileDialog(hwndDlg, fileDialog))
                    {
                        NTSTATUS status;
                        PPH_STRING fileName;
                        PPH_FILE_STREAM fileStream;
                        PPH_STRING string;

                        fileName = PH_AUTO(PhGetFileDialogFileName(fileDialog));

                        if (NT_SUCCESS(status = PhCreateFileStream(
                            &fileStream,
                            fileName->Buffer,
                            FILE_GENERIC_WRITE,
                            FILE_SHARE_READ,
                            FILE_OVERWRITE_IF,
                            0
                            )))
                        {
                            PhWriteStringAsUtf8FileStream(fileStream, (PPH_STRINGREF)&PhUnicodeByteOrderMark);
                            PhWritePhTextHeader(fileStream);

                            string = PhpGetStringForSelectedLogEntries(TRUE);
                            PhWriteStringAsUtf8FileStreamEx(fileStream, string->Buffer, string->Length);
                            PhDereferenceObject(string);

                            PhDereferenceObject(fileStream);
                        }

                        if (!NT_SUCCESS(status))
                            PhShowStatus(hwndDlg, L"Unable to create the file", status, 0);
                    }

                    PhFreeFileDialog(fileDialog);
                }
                break;
            case IDC_AUTOSCROLL:
                {
                    WriteBooleanRelease(&ListViewAutoScroll, Button_GetCheck(AutoScrollHandle) == BST_CHECKED);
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
            case LVN_GETDISPINFO:
                {
                    NMLVDISPINFO *dispInfo = (NMLVDISPINFO *)header;
                    PPH_LOG_ENTRY entry;

                    entry = PhpGetLogEntryAtListIndex((ULONG)dispInfo->item.iItem);

                    if (!entry)
                        break;

                    if (dispInfo->item.iSubItem == 0)
                    {
                        if (FlagOn(dispInfo->item.mask, LVIF_TEXT))
                        {
                            SYSTEMTIME systemTime;
                            PPH_STRING dateTime;

                            PhLargeIntegerToLocalSystemTime(&systemTime, &entry->Time);
                            dateTime = PhFormatDateTime(&systemTime);
                            RtlStringCchCopy(dispInfo->item.pszText, dispInfo->item.cchTextMax, dateTime->Buffer);
                            PhDereferenceObject(dateTime);
                        }
                    }
                    else if (dispInfo->item.iSubItem == 1)
                    {
                        if (FlagOn(dispInfo->item.mask, LVIF_TEXT))
                        {
                            PCPH_STRINGREF string;

                            string = PhFormatLogType(entry);
                            RtlStringCchCopy(dispInfo->item.pszText, dispInfo->item.cchTextMax, string->Buffer);
                        }
                    }
                    else if (dispInfo->item.iSubItem == 2)
                    {
                        if (FlagOn(dispInfo->item.mask, LVIF_TEXT))
                        {
                            PPH_STRING string;

                            string = PhFormatLogEntry(entry);
                            RtlStringCchCopy(dispInfo->item.pszText, dispInfo->item.cchTextMax, string->Buffer);
                            PhDereferenceObject(string);
                        }
                    }
                    else if (dispInfo->item.iSubItem == 3)
                    {
                        if (FlagOn(dispInfo->item.mask, LVIF_TEXT))
                        {
                            PPH_STRING version;

                            version = PhpGetLogEntryVersion(entry);

                            if (version)
                                wcsncpy_s(dispInfo->item.pszText, dispInfo->item.cchTextMax, version->Buffer, _TRUNCATE);
                            else
                                dispInfo->item.pszText[0] = UNICODE_NULL;
                        }
                    }
                    else if (dispInfo->item.iSubItem == 4)
                    {
                        if (FlagOn(dispInfo->item.mask, LVIF_TEXT))
                        {
                            PPH_STRING commandLine;

                            commandLine = PhpGetLogEntryCommandLine(entry);

                            if (commandLine)
                                wcsncpy_s(dispInfo->item.pszText, dispInfo->item.cchTextMax, commandLine->Buffer, _TRUNCATE);
                            else
                                dispInfo->item.pszText[0] = UNICODE_NULL;
                        }
                    }
                }
                break;
            case NM_DBLCLK:
                {
                    LPNMITEMACTIVATE itemActivate = (LPNMITEMACTIVATE)header;
                    PPH_LOG_ENTRY entry;

                    if (header->hwndFrom != ListViewHandle)
                        break;
                    if (itemActivate->iItem < 0 || (ULONG)itemActivate->iItem >= ListViewCount)
                        break;

                    entry = PhpGetLogEntryAtListIndex((ULONG)itemActivate->iItem);

                    if (!entry)
                        break;

                    if (entry->Type == PH_LOG_ENTRY_PROCESS_CREATE || entry->Type == PH_LOG_ENTRY_PROCESS_DELETE)
                    {
                        PPH_PROCESS_RECORD record;

                        if (record = entry->Process.Record)
                        {
                            // Reference the record before entering the modal dialog: its message
                            // loop pumps log updates, which can recycle this entry and release
                            // the entry's record reference while the dialog is showing it.
                            PhReferenceProcessRecord(record);
                            PhShowProcessRecordDialog(hwndDlg, record);
                            PhDereferenceProcessRecord(record);
                        }
                        else
                        {
                            PhShowStatus(hwndDlg, L"The process does not exist.", STATUS_INVALID_CID, 0);
                        }
                    }
                    else if (entry->Type >= PH_LOG_ENTRY_SERVICE_FIRST && entry->Type <= PH_LOG_ENTRY_SERVICE_LAST)
                    {
                        PPH_SERVICE_ITEM serviceItem;

                        if (serviceItem = PhReferenceServiceItem(&entry->Service.Name->sr))
                        {
                            PhShowServiceProperties(hwndDlg, serviceItem);
                            PhDereferenceObject(serviceItem);
                        }
                    }
                }
                break;
            }
        }
        break;
    case WM_DPICHANGED:
        {
            HFONT windowFont;

            if (windowFont = PhCreateTreeWindowFont(LOWORD(wParam)))
                PhSwapReferenceFont(&WindowFont, ListViewHandle, windowFont, TRUE);

            PhLayoutManagerUpdate(&WindowLayoutManager, LOWORD(wParam));
            PhLayoutManagerLayout(&WindowLayoutManager);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&WindowLayoutManager);
        }
        break;
    case WM_SIZING:
        {
            PhResizingMinimumSize((PRECT)lParam, wParam, MinimumSize.right, MinimumSize.bottom);
        }
        break;
    case WM_PH_LOG_UPDATED:
        {
            PhpUpdateLogList();
        }
        break;
    case WM_CONTEXTMENU:
        {
            if ((HWND)wParam == ListViewHandle)
            {
                POINT point;
                PPH_EMENU menu;
                PPH_EMENU item;
                PVOID* listviewItems;
                ULONG numberOfItems;

                point.x = GET_X_LPARAM(lParam);
                point.y = GET_Y_LPARAM(lParam);

                if (point.x == -1 && point.y == -1)
                    PhGetListViewContextMenuPoint(ListViewHandle, &point);

                if (PhGetSelectedListViewItemParams(ListViewHandle, &listviewItems, &numberOfItems))
                {
                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, IDC_COPY, L"&Copy", NULL, NULL), ULONG_MAX);
                    PhInsertCopyListViewEMenuItem(menu, IDC_COPY, ListViewHandle);

                    item = PhShowEMenu(
                        menu,
                        hwndDlg,
                        PH_EMENU_SHOW_SEND_COMMAND | PH_EMENU_SHOW_LEFTRIGHT,
                        PH_ALIGN_LEFT | PH_ALIGN_TOP,
                        point.x,
                        point.y
                        );

                    if (item)
                    {
                        BOOLEAN handled = FALSE;

                        handled = PhHandleCopyListViewEMenuItem(item);

                        //if (!handled && PhPluginsEnabled)
                        //    handled = PhPluginTriggerEMenuItem(&menuInfo, item);

                        if (!handled)
                        {
                            switch (item->Id)
                            {
                            case IDC_COPY:
                                PhCopyListView(ListViewHandle);
                                break;
                            }
                        }
                    }

                    PhDestroyEMenu(menu);

                    PhFree(listviewItems);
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

