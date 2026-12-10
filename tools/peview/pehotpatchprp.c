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

typedef struct _PV_PE_HOTPATCH_CONTEXT
{
    HWND WindowHandle;
    HWND ListViewHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
} PV_PE_HOTPATCH_CONTEXT, *PPV_PE_HOTPATCH_CONTEXT;

#define PV_HOTPATCH_GROUP_INFO 0
#define PV_HOTPATCH_GROUP_BASE(Index) (1 + (Index) * 2)
#define PV_HOTPATCH_GROUP_RECORDS(Index) (2 + (Index) * 2)

VOID PvpHotPatchAddValue(
    _In_ HWND ListViewHandle,
    _In_ INT GroupId,
    _In_ PCWSTR Name,
    _In_ PPH_STRING Value
    )
{
    INT lvItemIndex;

    lvItemIndex = PhAddListViewGroupItem(ListViewHandle, GroupId, MAXINT, Name, NULL);
    PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, Value->Buffer);
    PhDereferenceObject(Value);
}

PPH_STRING PvpHotPatchFormatFlags(
    _In_ ULONG Value,
    _In_ PPH_ACCESS_ENTRY Entries,
    _In_ ULONG NumberOfEntries
    )
{
    PPH_STRING string;
    PPH_STRING result;

    string = PhGetAccessString(Value, Entries, NumberOfEntries);
    result = PhFormatString(L"0x%lx (%s)", Value, string->Buffer);
    PhDereferenceObject(string);

    return result;
}

PCWSTR PvpHotPatchMachineName(
    _In_ ULONG Flags
    )
{
    if (Flags & IMAGE_HOT_PATCH_BASE_MACHINE_I386)
        return L"i386";
    if (Flags & IMAGE_HOT_PATCH_BASE_MACHINE_AMD64)
        return L"AMD64";
    if (Flags & IMAGE_HOT_PATCH_BASE_MACHINE_ARM64)
        return L"ARM64";

    return L"Any";
}

PCWSTR PvpHotPatchRecordTypeName(
    _In_ ULONG Chunk
    )
{
    switch (Chunk & IMAGE_HOT_PATCH_CHUNK_TYPE)
    {
    case IMAGE_HOT_PATCH_NONE:
        return L"None";
    case IMAGE_HOT_PATCH_FUNCTION:
        return L"Function";
    case IMAGE_HOT_PATCH_ABSOLUTE:
        return L"Absolute";
    case IMAGE_HOT_PATCH_REL32:
        return L"Rel32";
    case IMAGE_HOT_PATCH_CALL_TARGET:
        return L"Call target";
    case IMAGE_HOT_PATCH_INDIRECT:
        return L"Indirect";
    case IMAGE_HOT_PATCH_NO_CALL_TARGET:
        return L"No call target";
    case IMAGE_HOT_PATCH_DYNAMIC_VALUE:
        return L"Dynamic value";
    }

    return L"Unknown";
}

VOID PvpHotPatchAddRecord(
    _In_ HWND ListViewHandle,
    _In_ PPH_IMAGE_HOT_PATCH_RECORD Record
    )
{
    PH_STRING_BUILDER name;
    PH_STRING_BUILDER value;
    INT lvItemIndex;

    PhInitializeStringBuilder(&name, 64);
    PhAppendStringBuilder2(&name, (PWSTR)PvpHotPatchRecordTypeName(Record->Chunk));

    if (Record->Chunk & IMAGE_HOT_PATCH_CHUNK_INVERSE)
        PhAppendStringBuilder2(&name, L", inverse");
    if (Record->Chunk & IMAGE_HOT_PATCH_CHUNK_OBLIGATORY)
        PhAppendStringBuilder2(&name, L", obligatory");

    PhInitializeStringBuilder(&value, 64);

    for (ULONG i = 0; i < Record->NumberOfValues; i++)
    {
        PhAppendFormatStringBuilder(&value, L"0x%lx ", Record->Values[i]);
    }

    if (value.String->Length)
        PhRemoveEndStringBuilder(&value, 1);

    lvItemIndex = PhAddListViewGroupItem(
        ListViewHandle,
        PV_HOTPATCH_GROUP_RECORDS(Record->BaseIndex),
        MAXINT,
        name.String->Buffer,
        NULL
        );
    PhSetListViewSubItem(ListViewHandle, lvItemIndex, 1, value.String->Buffer);

    PhDeleteStringBuilder(&value);
    PhDeleteStringBuilder(&name);
}

VOID PvpHotPatchEnumerate(
    _In_ HWND ListViewHandle
    )
{
    static PH_ACCESS_ENTRY infoFlags[] =
    {
        { L"Patch order critical", IMAGE_HOT_PATCH_INFO_FLAG_PATCHORDERCRITICAL, FALSE, FALSE },
        { L"Hot swap", IMAGE_HOT_PATCH_INFO_FLAG_HOTSWAP, FALSE, FALSE },
    };
    static PH_ACCESS_ENTRY baseFlags[] =
    {
        { L"Obligatory", IMAGE_HOT_PATCH_BASE_OBLIGATORY, FALSE, FALSE },
        { L"Can roll back", IMAGE_HOT_PATCH_BASE_CAN_ROLL_BACK, FALSE, FALSE },
        { L"i386", IMAGE_HOT_PATCH_BASE_MACHINE_I386, FALSE, FALSE },
        { L"ARM64", IMAGE_HOT_PATCH_BASE_MACHINE_ARM64, FALSE, FALSE },
        { L"AMD64", IMAGE_HOT_PATCH_BASE_MACHINE_AMD64, FALSE, FALSE },
    };
    PH_MAPPED_IMAGE_HOT_PATCH hotPatch;
    PIMAGE_HOT_PATCH_INFO info;

    if (!NT_SUCCESS(PhGetMappedImageHotPatch(&PvMappedImage, &hotPatch)))
        return;

    info = hotPatch.Info;

    PhAddListViewGroup(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Hot patch information");
    PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Version", PhFormatString(L"%lu", info->Version));
    PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Size", PhFormatString(L"0x%lx", info->Size));
    PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Sequence number", PhFormatString(L"%lu", info->SequenceNumber));
    PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Base image list", PhFormatString(L"0x%lx", info->BaseImageList));
    PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Base image count", PhFormatString(L"%lu", info->BaseImageCount));

    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, BufferOffset))
        PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Buffer offset", PhFormatString(L"0x%lx", info->BufferOffset));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, ExtraPatchSize))
        PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Extra patch size", PhFormatString(L"%lu", info->ExtraPatchSize));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, MinSequenceNumber))
        PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Minimum sequence number", PhFormatString(L"%lu", info->MinSequenceNumber));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, Flags))
        PvpHotPatchAddValue(ListViewHandle, PV_HOTPATCH_GROUP_INFO, L"Flags", PvpHotPatchFormatFlags(info->Flags, infoFlags, RTL_NUMBER_OF(infoFlags)));

    for (ULONG i = 0; i < hotPatch.NumberOfBases; i++)
    {
        PIMAGE_HOT_PATCH_BASE base = hotPatch.Bases[i];
        INT groupId = PV_HOTPATCH_GROUP_BASE(i);
        PPH_STRING groupName;
        LARGE_INTEGER time;
        SYSTEMTIME systemTime;
        PPH_STRING timeString;

        groupName = PhFormatString(L"Base image %lu (%s)", i + 1, PvpHotPatchMachineName(base->Flags));
        PhAddListViewGroup(ListViewHandle, groupId, groupName->Buffer);
        PhDereferenceObject(groupName);

        RtlSecondsSince1970ToTime(base->OriginalTimeDateStamp, &time);
        PhLargeIntegerToLocalSystemTime(&systemTime, &time);
        timeString = PhFormatDateTime(&systemTime);

        PvpHotPatchAddValue(ListViewHandle, groupId, L"Sequence number", PhFormatString(L"%lu", base->SequenceNumber));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Flags", PvpHotPatchFormatFlags(base->Flags, baseFlags, RTL_NUMBER_OF(baseFlags)));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Original time stamp", PhFormatString(L"0x%lx (%s)", base->OriginalTimeDateStamp, timeString->Buffer));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Original checksum", PhFormatString(L"0x%lx", base->OriginalCheckSum));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Code integrity info", PhFormatString(L"0x%lx", base->CodeIntegrityInfo));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Code integrity size", PhFormatString(L"0x%lx", base->CodeIntegritySize));
        PvpHotPatchAddValue(ListViewHandle, groupId, L"Patch table", PhFormatString(L"0x%lx", base->PatchTable));

        if (info->Version >= 2)
            PvpHotPatchAddValue(ListViewHandle, groupId, L"Buffer offset", PhFormatString(L"0x%lx", base->BufferOffset));

        PhDereferenceObject(timeString);

        groupName = PhFormatString(L"Patch records for base image %lu", i + 1);
        PhAddListViewGroup(ListViewHandle, PV_HOTPATCH_GROUP_RECORDS(i), groupName->Buffer);
        PhDereferenceObject(groupName);
    }

    for (ULONG i = 0; i < hotPatch.NumberOfRecords; i++)
    {
        PvpHotPatchAddRecord(ListViewHandle, &hotPatch.Records[i]);
    }

    PhFreeMappedImageHotPatch(&hotPatch);
}

INT_PTR CALLBACK PvpPeHotPatchDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPV_PE_HOTPATCH_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PV_PE_HOTPATCH_CONTEXT));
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
            PhAddListViewColumn(context->ListViewHandle, 0, 0, 0, LVCFMT_LEFT, 220, L"Name");
            PhAddListViewColumn(context->ListViewHandle, 1, 1, 1, LVCFMT_LEFT, 360, L"Value");
            PhSetExtendedListView(context->ListViewHandle);
            PhLoadListViewColumnsFromSetting(L"ImageHotPatchListViewColumns", context->ListViewHandle);
            PvConfigTreeBorders(context->ListViewHandle);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->ListViewHandle, NULL, PH_ANCHOR_ALL);

            ListView_EnableGroupView(context->ListViewHandle, TRUE);
            PvpHotPatchEnumerate(context->ListViewHandle);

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
            PhSaveListViewColumnsToSetting(L"ImageHotPatchListViewColumns", context->ListViewHandle);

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
