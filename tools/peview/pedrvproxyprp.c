/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s    2026
 *
 */

#include <peview.h>

typedef struct _PV_PE_DRVPROXY_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
} PV_PE_DRVPROXY_CONTEXT, *PPV_PE_DRVPROXY_CONTEXT;

PCWSTR PvpDrvProxyX64RegisterName(
    _In_ IMAGE_HOTSWAP_X64_ENDPOINT_INFO_CC_REG Register
    )
{
    switch (Register)
    {
    case EndpointParamRegNone:
        return L"None";
    case EndpointParamRegRAX:
        return L"RAX";
    case EndpointParamRegRCX:
        return L"RCX";
    case EndpointParamRegRDX:
        return L"RDX";
    case EndpointParamRegR8:
        return L"R8";
    case EndpointParamRegR9:
        return L"R9";
    case EndpointParamRegXMM0:
        return L"XMM0";
    case EndpointParamRegXMM1:
        return L"XMM1";
    case EndpointParamRegXMM2:
        return L"XMM2";
    case EndpointParamRegXMM3:
        return L"XMM3";
    }

    return L"Unknown";
}

PCWSTR PvpDrvProxyArm64ReturnName(
    _In_ IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_CC_RETURN ReturnType
    )
{
    switch (ReturnType)
    {
    case EndpointReturnTypeNone:
        return L"None";
    case EndpointReturnTypeX0:
        return L"X0";
    case EndpointReturnTypeX0_X1:
        return L"X0-X1";
    case EndpointReturnTypeX0_X2:
        return L"X0-X2";
    case EndpointReturnTypeX0_X3:
        return L"X0-X3";
    case EndpointReturnTypeQ0:
        return L"Q0";
    case EndpointReturnTypeQ0_Q1:
        return L"Q0-Q1";
    case EndpointReturnTypeQ0_Q2:
        return L"Q0-Q2";
    case EndpointReturnTypeQ0_Q3:
        return L"Q0-Q3";
    case EndpointReturnTypeX8:
        return L"X8";
    }

    return L"Unknown";
}

VOID PvpDrvProxySetCallingConvention(
    _In_ HWND ListViewHandle,
    _In_ INT ItemIndex,
    _In_ USHORT Machine,
    _In_ PIMAGE_HOTSWAP_ENDPOINT_INFO_ENTRY_COMMON Entry
    )
{
    if (Machine == IMAGE_FILE_MACHINE_AMD64)
    {
        PIMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2 entry = CONTAINING_RECORD(Entry, IMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2, Common);
        PH_STRING_BUILDER arguments;

        if (Entry->Size < UFIELD_OFFSET(IMAGE_HOTSWAP_X64_ENDPOINT_INFO_ENTRY_V2, Name))
            return;

        PhInitializeStringBuilder(&arguments, 32);

        for (ULONG i = 0; i < RTL_NUMBER_OF(entry->ArgRegs); i++)
        {
            if (entry->ArgRegs[i] == EndpointParamRegNone)
                continue;

            PhAppendStringBuilder2(&arguments, (PWSTR)PvpDrvProxyX64RegisterName(entry->ArgRegs[i]));
            PhAppendStringBuilder2(&arguments, L", ");
        }

        if (arguments.String->Length)
            PhRemoveEndStringBuilder(&arguments, 2);

        PhSetListViewSubItem(ListViewHandle, ItemIndex, 3, arguments.String->Buffer);
        PhSetListViewSubItem(ListViewHandle, ItemIndex, 4, PhaFormatUInt64(entry->ArgStackSize, FALSE)->Buffer);
        PhSetListViewSubItem(ListViewHandle, ItemIndex, 5, (PWSTR)PvpDrvProxyX64RegisterName(entry->RetReg));

        PhDeleteStringBuilder(&arguments);
    }
    else if (Machine == IMAGE_FILE_MACHINE_ARM64)
    {
        PIMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2 entry = CONTAINING_RECORD(Entry, IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, Common);

        if (Entry->Size < UFIELD_OFFSET(IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, Name))
            return;

        PhSetListViewSubItem(
            ListViewHandle,
            ItemIndex,
            3,
            PhaFormatString(L"%lu integer, %lu floating point", entry->IntArgs, entry->FloatArgs)->Buffer
            );
        PhSetListViewSubItem(ListViewHandle, ItemIndex, 4, PhaFormatUInt64(entry->ArgStackSize, FALSE)->Buffer);
        PhSetListViewSubItem(ListViewHandle, ItemIndex, 5, (PWSTR)PvpDrvProxyArm64ReturnName(entry->ReturnType));
    }
}

VOID PvpDrvProxyEnumerate(
    _In_ HWND ListViewHandle
    )
{
    PH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS endpoints;
    USHORT machine;

    if (!NT_SUCCESS(PhGetMappedImageHotSwapEndpoints(&PvMappedImage, &endpoints)))
        return;

    machine = PvMappedImage.NtHeaders->FileHeader.Machine;

    ExtendedListView_SetRedraw(ListViewHandle, FALSE);

    for (ULONG i = 0; i < endpoints.NumberOfEntries; i++)
    {
        PPH_IMAGE_HOTSWAP_ENDPOINT endpoint = &endpoints.Entries[i];
        PPH_STRING name;
        INT lvItemIndex;
        WCHAR value[PH_PTR_STR_LEN_1];

        PhPrintUInt32(value, i + 1);
        lvItemIndex = PhAddListViewItem(ListViewHandle, MAXINT, value, NULL);

        name = PhConvertUtf8ToUtf16Ex((PSTR)endpoint->Name, endpoint->Entry->NameSize - sizeof(ANSI_NULL));
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, name->Buffer);
        PhDereferenceObject(name);

        PhPrintPointer(value, UlongToPtr(endpoint->Entry->Rva));
        PhSetListViewSubItem(ListViewHandle, lvItemIndex, 2, value);

        PvpDrvProxySetCallingConvention(ListViewHandle, lvItemIndex, machine, endpoint->Entry);
    }

    ExtendedListView_SortItems(ListViewHandle);
    ExtendedListView_SetRedraw(ListViewHandle, TRUE);

    PhFreeMappedImageHotSwapEndpoints(&endpoints);
}

INT_PTR CALLBACK PvpPeDriverProxyDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPV_PE_DRVPROXY_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PV_PE_DRVPROXY_CONTEXT));
        PhSetWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT, context);

        if (lParam)
        {
            LPPROPSHEETPAGE propSheetPage = (LPPROPSHEETPAGE)lParam;
            context->PropSheetContext = (PPV_PROPPAGECONTEXT)propSheetPage->lParam;
        }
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
            context->ListViewHandle = GetDlgItem(hwndDlg, IDC_LIST);

            PhSetListViewStyle(context->ListViewHandle, TRUE, TRUE);
            PvConfigListViewFont(hwndDlg, context->ListViewHandle);
            PhAddListViewColumn(context->ListViewHandle, 0, 0, 0, LVCFMT_LEFT, 40, L"#");
            PhAddListViewColumn(context->ListViewHandle, 1, 1, 1, LVCFMT_LEFT, 260, L"Name");
            PhAddListViewColumn(context->ListViewHandle, 2, 2, 2, LVCFMT_LEFT, 100, L"RVA");
            PhAddListViewColumn(context->ListViewHandle, 3, 3, 3, LVCFMT_LEFT, 160, L"Arguments");
            PhAddListViewColumn(context->ListViewHandle, 4, 4, 4, LVCFMT_LEFT, 80, L"Stack size");
            PhAddListViewColumn(context->ListViewHandle, 5, 5, 5, LVCFMT_LEFT, 80, L"Return");
            PhSetExtendedListView(context->ListViewHandle);
            PhLoadListViewColumnsFromSetting(L"ImageDriverProxyListViewColumns", context->ListViewHandle);
            PvConfigTreeBorders(context->ListViewHandle);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->ListViewHandle, NULL, PH_ANCHOR_ALL);

            PvpDrvProxyEnumerate(context->ListViewHandle);

            PvThemeInitializePageDialog(hwndDlg, PhEnableThemeSupport);
            PvThemeApplyListView(context->ListViewHandle);
        }
        break;
    case WM_THEMECHANGED:
        {
            PvThemeApplyListView(context->ListViewHandle);
        }
        break;
    case WM_DESTROY:
        {
            PhSaveListViewColumnsToSetting(L"ImageDriverProxyListViewColumns", context->ListViewHandle);

            PhDeleteLayoutManager(&context->LayoutManager);
            PhRemoveWindowContext(hwndDlg, PH_WINDOW_CONTEXT_DEFAULT);
            PhFree(context);
        }
        break;
    case WM_SHOWWINDOW:
        {
            if (context->PropSheetContext && !context->PropSheetContext->LayoutInitialized)
            {
                PvAddPropPageLayoutItem(hwndDlg, hwndDlg, PH_PROP_PAGE_TAB_CONTROL_PARENT, PH_ANCHOR_ALL);
                PvDoPropPageLayout(hwndDlg);

                context->PropSheetContext->LayoutInitialized = TRUE;
            }
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            PhLayoutManagerUpdate(&context->LayoutManager, LOWORD(wParam));
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_NOTIFY:
        {
            PvHandleListViewNotifyForCopy(lParam, context->ListViewHandle);
        }
        break;
    case WM_CONTEXTMENU:
        {
            PvHandleListViewCommandCopy(hwndDlg, lParam, wParam, context->ListViewHandle);
        }
        break;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
        {
            SetBkMode((HDC)wParam, TRANSPARENT);
            SetTextColor((HDC)wParam, RGB(0, 0, 0));
            SetDCBrushColor((HDC)wParam, RGB(255, 255, 255));
            return (INT_PTR)PhStockDcBrush;
        }
        break;
    }

    return FALSE;
}
