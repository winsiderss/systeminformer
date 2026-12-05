/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010
 *     dmex    2020-2026
 *
 */

#include <phapp.h>
#include <phsettings.h>
#include <settings.h>
#include <emenu.h>

HWND PhPageFileWindowHandle = NULL;

typedef struct _PHP_PAGEFILE_PROPERTIES_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    HFONT WindowFont;
    PH_LAYOUT_MANAGER LayoutManager;
} PHP_PAGEFILE_PROPERTIES_CONTEXT, *PPHP_PAGEFILE_PROPERTIES_CONTEXT;

INT_PTR CALLBACK PhpPagefilesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

VOID PhShowPagefilesDialog(
    _In_ HWND ParentWindowHandle
    )
{
    if (!PhPageFileWindowHandle)
    {
        PhPageFileWindowHandle = PhCreateDialog(
            NtCurrentImageBase(),
            MAKEINTRESOURCE(IDD_PAGEFILES),
            PhCsForceNoParent ? NULL : ParentWindowHandle,
            PhpPagefilesDlgProc,
            NULL
            );
        PhRegisterDialog(PhPageFileWindowHandle);
        ShowWindow(PhPageFileWindowHandle, SW_SHOW);
        PhUpdateWindow(PhPageFileWindowHandle);
    }

    if (IsMinimized(PhPageFileWindowHandle))
    {
        ShowWindow(PhPageFileWindowHandle, SW_RESTORE);
        PhUpdateWindow(PhPageFileWindowHandle);
    }
    else
        SetForegroundWindow(PhPageFileWindowHandle);
}

VOID PhpAddPagefileItems(
    _In_ HWND ListViewHandle,
    _In_ PVOID Pagefiles
    )
{
    PSYSTEM_PAGEFILE_INFORMATION pagefile;

    pagefile = PH_FIRST_PAGEFILE(Pagefiles);

    while (pagefile)
    {
        INT lvItemIndex;
        PPH_STRING fileName;
        PPH_STRING newFileName;
        PPH_STRING usage;

        fileName = PhCreateStringFromUnicodeString(&pagefile->PageFileName);
        newFileName = PhGetFileName(fileName);
        PhDereferenceObject(fileName);

        lvItemIndex = PhAddListViewItem(ListViewHandle, MAXINT, newFileName->Buffer, NULL);
        PhDereferenceObject(newFileName);

        // Usage
        usage = PhFormatSize(UInt32x32To64(pagefile->TotalInUse, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, usage->Buffer);
        PhDereferenceObject(usage);

        // Peak usage
        usage = PhFormatSize(UInt32x32To64(pagefile->PeakUsage, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 2, usage->Buffer);
        PhDereferenceObject(usage);

        // Total
        usage = PhFormatSize(UInt32x32To64(pagefile->TotalSize, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 3, usage->Buffer);
        PhDereferenceObject(usage);

        pagefile = PH_NEXT_PAGEFILE(pagefile);
    }
}

VOID PhpAddPagefileItemsEx(
    _In_ HWND ListViewHandle,
    _In_ PVOID Pagefiles
    )
{
    PSYSTEM_PAGEFILE_INFORMATION_EX pagefile;

    pagefile = PH_FIRST_PAGEFILE_EX(Pagefiles);

    while (pagefile)
    {
        INT lvItemIndex;
        PPH_STRING fileName;
        PPH_STRING newFileName;
        PPH_STRING usage;

        fileName = PhCreateStringFromUnicodeString(&pagefile->Info.PageFileName);
        newFileName = PhGetFileName(fileName);
        PhDereferenceObject(fileName);

        lvItemIndex = PhAddListViewItem(ListViewHandle, MAXINT, newFileName->Buffer, NULL);
        PhDereferenceObject(newFileName);

        // Usage
        usage = PhFormatSize(UInt32x32To64(pagefile->Info.TotalInUse, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, usage->Buffer);
        PhDereferenceObject(usage);

        // Peak usage
        usage = PhFormatSize(UInt32x32To64(pagefile->Info.PeakUsage, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 2, usage->Buffer);
        PhDereferenceObject(usage);

        // Total
        usage = PhFormatSize(UInt32x32To64(pagefile->Info.TotalSize, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 3, usage->Buffer);
        PhDereferenceObject(usage);

        // Minimum
        usage = PhFormatSize(UInt32x32To64(pagefile->MinimumSize, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 4, usage->Buffer);
        PhDereferenceObject(usage);

        // Maximum
        usage = PhFormatSize(UInt32x32To64(pagefile->MaximumSize, PAGE_SIZE), ULONG_MAX);
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 5, usage->Buffer);
        PhDereferenceObject(usage);

        pagefile = PH_NEXT_PAGEFILE_EX(pagefile);
    }
}

INT_PTR CALLBACK PhpPagefilesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_PAGEFILE_PROPERTIES_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PHP_PAGEFILE_PROPERTIES_CONTEXT));
        context->WindowHandle = hwndDlg;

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
            NTSTATUS status;
            PVOID pagefiles;

            context->WindowHandle = hwndDlg;
            context->ListViewHandle = GetDlgItem(hwndDlg, IDC_LIST);

            PhSetApplicationWindowIcon(hwndDlg);

            PhAddListViewColumn(context->ListViewHandle, 0, 0, 0, LVCFMT_LEFT, 120, L"File name");
            PhAddListViewColumn(context->ListViewHandle, 1, 1, 1, LVCFMT_LEFT, 100, L"Usage");
            PhAddListViewColumn(context->ListViewHandle, 2, 2, 2, LVCFMT_LEFT, 100, L"Peak usage");
            PhAddListViewColumn(context->ListViewHandle, 3, 3, 3, LVCFMT_LEFT, 100, L"Total");

            if (WindowsVersion > WINDOWS_8)
            {
                PhAddListViewColumn(context->ListViewHandle, 4, 4, 4, LVCFMT_LEFT, 100, L"Minimum");
                PhAddListViewColumn(context->ListViewHandle, 5, 5, 5, LVCFMT_LEFT, 100, L"Maximum");
            }

            PhSetListViewStyle(context->ListViewHandle, FALSE, TRUE);
            PhSetControlTheme(context->ListViewHandle, L"explorer");
            context->WindowFont = PhCreateTreeWindowFont(PhGetWindowDpi(hwndDlg));
            SetWindowFont(context->ListViewHandle, context->WindowFont, FALSE);
            PhSetExtendedListView(context->ListViewHandle);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->ListViewHandle, NULL, PH_ANCHOR_ALL);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDC_REFRESH), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhAddLayoutItem(&context->LayoutManager, GetDlgItem(hwndDlg, IDOK), NULL, PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            PhLoadListViewColumnsFromSetting(SETTING_PAGE_FILE_LIST_VIEW_COLUMNS, context->ListViewHandle);

            ExtendedListView_SetRedraw(context->ListViewHandle, FALSE);
            ListView_DeleteAllItems(context->ListViewHandle);

            if (WindowsVersion > WINDOWS_8)
            {
                if (NT_SUCCESS(status = PhEnumPagefilesEx(&pagefiles)))
                {
                    PhpAddPagefileItemsEx(context->ListViewHandle, pagefiles);
                    PhFree(pagefiles);
                }
            }
            else
            {
                if (NT_SUCCESS(status = PhEnumPagefiles(&pagefiles)))
                {
                    PhpAddPagefileItems(context->ListViewHandle, pagefiles);
                    PhFree(pagefiles);
                }
            }

            ExtendedListView_SetRedraw(context->ListViewHandle, TRUE);

            if (!NT_SUCCESS(status))
            {
                PhShowStatus(hwndDlg, L"Unable to query pagefile information.", status, 0);
                DestroyWindow(hwndDlg);
            }

            if (PhValidWindowPlacementFromSetting(SETTING_PAGE_FILE_WINDOW_POSITION))
                PhLoadWindowPlacementFromSetting(SETTING_PAGE_FILE_WINDOW_POSITION, SETTING_PAGE_FILE_WINDOW_SIZE, hwndDlg);
            else
                PhCenterWindow(hwndDlg, GetParent(hwndDlg));

            PhSetDialogFocus(hwndDlg, GetDlgItem(hwndDlg, IDOK));

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            PhSaveListViewColumnsToSetting(SETTING_PAGE_FILE_LIST_VIEW_COLUMNS, context->ListViewHandle);
            PhSaveWindowPlacementToSetting(SETTING_PAGE_FILE_WINDOW_POSITION, SETTING_PAGE_FILE_WINDOW_SIZE, hwndDlg);

            PhUnregisterDialog(PhPageFileWindowHandle);
            PhPageFileWindowHandle = NULL;

            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);

            PhDeleteLayoutManager(&context->LayoutManager);

            if (context->WindowFont)
                DeleteFont(context->WindowFont);

            PhFree(context);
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
            case IDC_REFRESH:
                {
                    NTSTATUS status;
                    PVOID pagefiles;

                    ExtendedListView_SetRedraw(context->ListViewHandle, FALSE);
                    ListView_DeleteAllItems(context->ListViewHandle);

                    if (WindowsVersion > WINDOWS_8)
                    {
                        if (NT_SUCCESS(status = PhEnumPagefilesEx(&pagefiles)))
                        {
                            PhpAddPagefileItemsEx(context->ListViewHandle, pagefiles);
                            PhFree(pagefiles);
                        }
                    }
                    else
                    {
                        if (NT_SUCCESS(status = PhEnumPagefiles(&pagefiles)))
                        {
                            PhpAddPagefileItems(context->ListViewHandle, pagefiles);
                            PhFree(pagefiles);
                        }
                    }

                    ExtendedListView_SetRedraw(context->ListViewHandle, TRUE);

                    if (!NT_SUCCESS(status))
                    {
                        PhShowStatus(hwndDlg, L"Unable to query pagefile information.", status, 0);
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
                PhSwapReferenceFont(&context->WindowFont, context->ListViewHandle, windowFont, TRUE);

            PhLayoutManagerUpdate(&context->LayoutManager, LOWORD(wParam));
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_CONTEXTMENU:
        {
            if ((HWND)wParam == context->ListViewHandle)
            {
                POINT point;
                PPH_EMENU menu;
                PPH_EMENU item;
                PVOID* listviewItems = NULL;
                ULONG numberOfItems;

                point.x = GET_X_LPARAM(lParam);
                point.y = GET_Y_LPARAM(lParam);

                if (point.x == -1 && point.y == -1)
                    PhGetListViewContextMenuPoint(context->ListViewHandle, &point);

                if (PhGetSelectedListViewItemParams(context->ListViewHandle, &listviewItems, &numberOfItems))
                {
                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, IDC_COPY, L"&Copy", NULL, NULL), ULONG_MAX);
                    PhInsertCopyListViewEMenuItem(menu, IDC_COPY, context->ListViewHandle);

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
                                PhCopyListView(context->ListViewHandle);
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

