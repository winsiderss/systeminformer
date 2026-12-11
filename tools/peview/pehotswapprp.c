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
#include "colmgr.h"

typedef enum _PV_HOTSWAP_TREE_COLUMN
{
    PV_HOTSWAP_TREE_COLUMN_INDEX,
    PV_HOTSWAP_TREE_COLUMN_NAME,
    PV_HOTSWAP_TREE_COLUMN_RVA,
    PV_HOTSWAP_TREE_COLUMN_ARGUMENTS,
    PV_HOTSWAP_TREE_COLUMN_STACKSIZE,
    PV_HOTSWAP_TREE_COLUMN_RETURN,
    PV_HOTSWAP_TREE_COLUMN_SYMBOL,
    PV_HOTSWAP_TREE_COLUMN_MAXIMUM
} PV_HOTSWAP_TREE_COLUMN;

typedef struct _PV_HOTSWAP_NODE
{
    PH_TREENEW_NODE Node;

    ULONG Index;
    ULONG Rva;
    ULONG StackSize;
    PPH_STRING IndexString;
    PPH_STRING Name;
    PPH_STRING RvaString;
    PPH_STRING Arguments;
    PPH_STRING StackSizeString;
    PPH_STRING Return;
    PPH_STRING Symbol;

    PH_STRINGREF TextCache[PV_HOTSWAP_TREE_COLUMN_MAXIMUM];
} PV_HOTSWAP_NODE, *PPV_HOTSWAP_NODE;

typedef struct _PV_PE_HOTSWAP_CONTEXT
{
    HWND WindowHandle;
    HWND SearchHandle;
    HWND TreeNewHandle;
    ULONG TreeNewSortColumn;
    PH_SORT_ORDER TreeNewSortOrder;
    PH_TN_FILTER_SUPPORT FilterSupport;
    PPH_LIST NodeList;
    ULONG_PTR SearchMatchHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
    HANDLE ThreadHandle;
    BOOLEAN Loading;
    BOOLEAN Cancel;
} PV_PE_HOTSWAP_CONTEXT, *PPV_PE_HOTSWAP_CONTEXT;

static PH_STRINGREF LoadingHotSwapText = PH_STRINGREF_INIT(L"Loading hot swap endpoints from image...");
static PH_STRINGREF EmptyHotSwapText = PH_STRINGREF_INIT(L"There are no hot swap endpoints to display.");

BOOLEAN NTAPI PvHotSwapTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

PCWSTR PvpHotSwapX64RegisterName(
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

PCWSTR PvpHotSwapArm64ReturnName(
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

VOID PvpHotSwapSetCallingConvention(
    _Inout_ PPV_HOTSWAP_NODE Node,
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

            PhAppendStringBuilder2(&arguments, (PWSTR)PvpHotSwapX64RegisterName(entry->ArgRegs[i]));
            PhAppendStringBuilder2(&arguments, L", ");
        }

        if (arguments.String->Length)
            PhRemoveEndStringBuilder(&arguments, 2);

        Node->Arguments = PhFinalStringBuilderString(&arguments);
        Node->StackSize = entry->ArgStackSize;
        Node->StackSizeString = PhFormatUInt64(entry->ArgStackSize, FALSE);
        Node->Return = PhCreateString((PWSTR)PvpHotSwapX64RegisterName(entry->RetReg));
    }
    else if (Machine == IMAGE_FILE_MACHINE_ARM64)
    {
        PIMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2 entry = CONTAINING_RECORD(Entry, IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, Common);

        if (Entry->Size < UFIELD_OFFSET(IMAGE_HOTSWAP_ARM64_ENDPOINT_INFO_ENTRY_V2, Name))
            return;

        Node->Arguments = PhFormatString(L"%lu integer, %lu floating point", entry->IntArgs, entry->FloatArgs);
        Node->StackSize = entry->ArgStackSize;
        Node->StackSizeString = PhFormatUInt64(entry->ArgStackSize, FALSE);
        Node->Return = PhCreateString((PWSTR)PvpHotSwapArm64ReturnName(entry->ReturnType));
    }
}

VOID PvpHotSwapEnumerate(
    _Inout_ PPV_PE_HOTSWAP_CONTEXT Context
    )
{
    PH_MAPPED_IMAGE_HOTSWAP_ENDPOINTS endpoints;
    USHORT machine;

    if (!NT_SUCCESS(PhGetMappedImageHotSwapEndpoints(&PvMappedImage, &endpoints)))
        return;

    machine = PvMappedImage.NtHeaders->FileHeader.Machine;

    for (ULONG i = 0; i < endpoints.NumberOfEntries; i++)
    {
        PPH_IMAGE_HOTSWAP_ENDPOINT endpoint = &endpoints.Entries[i];
        PPV_HOTSWAP_NODE node;

        // Each endpoint resolves a symbol, which can be slow.
        if (Context->Cancel)
            break;

        node = PhAllocateZero(sizeof(PV_HOTSWAP_NODE));
        PhInitializeTreeNewNode(&node->Node);
        node->Node.TextCache = node->TextCache;
        node->Node.TextCacheSize = PV_HOTSWAP_TREE_COLUMN_MAXIMUM;

        node->Index = i + 1;
        node->IndexString = PhFormatUInt64(node->Index, FALSE);
        node->Name = PhConvertUtf8ToUtf16Ex((PSTR)endpoint->Name, endpoint->Entry->NameSize - sizeof(ANSI_NULL));
        node->Rva = endpoint->Entry->Rva;
        node->RvaString = PhFormatString(L"0x%lx", node->Rva);

        PvpHotSwapSetCallingConvention(node, machine, endpoint->Entry);

        // The table is only accepted for 64-bit images.
        node->Symbol = PhGetSymbolFromAddress(
            PvSymbolProvider,
            PTR_ADD_OFFSET(PvMappedImage.NtHeaders->OptionalHeader.ImageBase, node->Rva),
            NULL,
            NULL,
            NULL,
            NULL
            );

        PhAddItemList(Context->NodeList, node);
    }

    PhFreeMappedImageHotSwapEndpoints(&endpoints);
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PvpPeHotSwapEnumerateThread(
    _In_ PPV_PE_HOTSWAP_CONTEXT Context
    )
{
    PvpHotSwapEnumerate(Context);

    PostMessage(Context->WindowHandle, WM_PV_SEARCH_FINISHED, 0, 0);

    return STATUS_SUCCESS;
}

VOID PvInitializeHotSwapTree(
    _In_ PPV_PE_HOTSWAP_CONTEXT Context
    )
{
    PPH_STRING settings;

    Context->NodeList = PhCreateList(64);

    PhSetControlTheme(Context->TreeNewHandle, L"explorer");
    TreeNew_SetCallback(Context->TreeNewHandle, PvHotSwapTreeNewCallback, Context);

    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_INDEX, TRUE, L"#", 40, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_NAME, TRUE, L"Name", 260, PH_ALIGN_LEFT, 1, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_RVA, TRUE, L"RVA", 80, PH_ALIGN_LEFT, 2, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_ARGUMENTS, TRUE, L"Arguments", 160, PH_ALIGN_LEFT, 3, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_STACKSIZE, TRUE, L"Stack size", 70, PH_ALIGN_LEFT, 4, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_RETURN, TRUE, L"Return", 60, PH_ALIGN_LEFT, 5, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_SYMBOL, TRUE, L"Symbol", 260, PH_ALIGN_LEFT, 6, 0);

    TreeNew_SetSort(Context->TreeNewHandle, PV_HOTSWAP_TREE_COLUMN_INDEX, AscendingSortOrder);

    settings = PhGetStringSetting(L"ImageHotSwapTreeColumns");
    PhCmLoadSettings(Context->TreeNewHandle, &settings->sr);
    PhDereferenceObject(settings);

    PhInitializeTreeNewFilterSupport(&Context->FilterSupport, Context->TreeNewHandle, Context->NodeList);
}

VOID PvDeleteHotSwapTree(
    _In_ PPV_PE_HOTSWAP_CONTEXT Context
    )
{
    PPH_STRING settings;

    settings = PhCmSaveSettings(Context->TreeNewHandle);
    PhSetStringSetting2(L"ImageHotSwapTreeColumns", &settings->sr);
    PhDereferenceObject(settings);

    PhDeleteTreeNewFilterSupport(&Context->FilterSupport);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_HOTSWAP_NODE node = Context->NodeList->Items[i];

        if (node->IndexString) PhDereferenceObject(node->IndexString);
        if (node->Name) PhDereferenceObject(node->Name);
        if (node->RvaString) PhDereferenceObject(node->RvaString);
        if (node->Arguments) PhDereferenceObject(node->Arguments);
        if (node->StackSizeString) PhDereferenceObject(node->StackSizeString);
        if (node->Return) PhDereferenceObject(node->Return);
        if (node->Symbol) PhDereferenceObject(node->Symbol);

        PhFree(node);
    }

    PhDereferenceObject(Context->NodeList);
}

#define SORT_FUNCTION(Column) PvHotSwapTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PvHotSwapTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPV_HOTSWAP_NODE node1 = *(PPV_HOTSWAP_NODE *)_elem1; \
    PPV_HOTSWAP_NODE node2 = *(PPV_HOTSWAP_NODE *)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
        sortResult = uintcmp(node1->Index, node2->Index); \
    return PhModifySort(sortResult, ((PPV_PE_HOTSWAP_CONTEXT)_context)->TreeNewSortOrder); \
}

BEGIN_SORT_FUNCTION(Index)
{
    sortResult = uintcmp(node1->Index, node2->Index);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Name)
{
    sortResult = PhCompareStringWithNull(node1->Name, node2->Name, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Rva)
{
    sortResult = uintcmp(node1->Rva, node2->Rva);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Arguments)
{
    sortResult = PhCompareStringWithNull(node1->Arguments, node2->Arguments, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(StackSize)
{
    sortResult = uintcmp(node1->StackSize, node2->StackSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Return)
{
    sortResult = PhCompareStringWithNull(node1->Return, node2->Return, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Symbol)
{
    sortResult = PhCompareStringWithNull(node1->Symbol, node2->Symbol, TRUE);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PvHotSwapTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTSWAP_CONTEXT context = Context;
    PPV_HOTSWAP_NODE node;

    if (!context)
        return FALSE;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;

            if (getChildren->Node || context->Loading)
            {
                getChildren->Children = NULL;
                getChildren->NumberOfChildren = 0;
                return TRUE;
            }

            static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
            {
                SORT_FUNCTION(Index),
                SORT_FUNCTION(Name),
                SORT_FUNCTION(Rva),
                SORT_FUNCTION(Arguments),
                SORT_FUNCTION(StackSize),
                SORT_FUNCTION(Return),
                SORT_FUNCTION(Symbol),
            };
            _CoreCrtSecureSearchSortCompareFunction sortFunction;

            static_assert(RTL_NUMBER_OF(sortFunctions) == PV_HOTSWAP_TREE_COLUMN_MAXIMUM, "SortFunctions must equal maximum.");

            if (context->TreeNewSortColumn < PV_HOTSWAP_TREE_COLUMN_MAXIMUM)
                sortFunction = sortFunctions[context->TreeNewSortColumn];
            else
                sortFunction = NULL;

            if (sortFunction && context->TreeNewSortOrder != NoSortOrder)
            {
                qsort_s(context->NodeList->Items, context->NodeList->Count, sizeof(PVOID), sortFunction, context);
            }

            getChildren->Children = (PPH_TREENEW_NODE*)context->NodeList->Items;
            getChildren->NumberOfChildren = context->NodeList->Count;
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;

            isLeaf->IsLeaf = TRUE;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = Parameter1;
            node = (PPV_HOTSWAP_NODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case PV_HOTSWAP_TREE_COLUMN_INDEX:
                getCellText->Text = PhGetStringRef(node->IndexString);
                break;
            case PV_HOTSWAP_TREE_COLUMN_NAME:
                getCellText->Text = PhGetStringRef(node->Name);
                break;
            case PV_HOTSWAP_TREE_COLUMN_RVA:
                getCellText->Text = PhGetStringRef(node->RvaString);
                break;
            case PV_HOTSWAP_TREE_COLUMN_ARGUMENTS:
                getCellText->Text = PhGetStringRef(node->Arguments);
                break;
            case PV_HOTSWAP_TREE_COLUMN_STACKSIZE:
                getCellText->Text = PhGetStringRef(node->StackSizeString);
                break;
            case PV_HOTSWAP_TREE_COLUMN_RETURN:
                getCellText->Text = PhGetStringRef(node->Return);
                break;
            case PV_HOTSWAP_TREE_COLUMN_SYMBOL:
                getCellText->Text = PhGetStringRef(node->Symbol);
                break;
            default:
                return FALSE;
            }

            getCellText->Flags = TN_CACHE;
        }
        return TRUE;
    case TreeNewGetNodeColor:
        {
            PPH_TREENEW_GET_NODE_COLOR getNodeColor = Parameter1;

            getNodeColor->Flags = TN_AUTO_FORECOLOR | TN_CACHE;
        }
        return TRUE;
    case TreeNewContextMenu:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenuEvent = Parameter1;

            SendMessage(context->WindowHandle, WM_PV_SEARCH_SHOWMENU, 0, (LPARAM)contextMenuEvent);
        }
        return TRUE;
    case TreeNewSortChanged:
        {
            TreeNew_GetSort(WindowHandle, &context->TreeNewSortColumn, &context->TreeNewSortOrder);
            TreeNew_NodesStructured(WindowHandle);
        }
        return TRUE;
    case TreeNewKeyDown:
        {
            PPH_TREENEW_KEY_EVENT keyEvent = Parameter1;

            switch (keyEvent->VirtualKey)
            {
            case 'C':
                {
                    if (PhGetKeyState(VK_CONTROL))
                    {
                        PPH_STRING text;

                        text = PhGetTreeNewText(WindowHandle, 0);
                        PhSetClipboardString(WindowHandle, &text->sr);
                        PhDereferenceObject(text);
                    }
                }
                break;
            case 'A':
                {
                    if (PhGetKeyState(VK_CONTROL))
                        TreeNew_SelectRange(WindowHandle, 0, -1);
                }
                break;
            }
        }
        return TRUE;
    }

    return FALSE;
}

static BOOLEAN PvHotSwapTreeFilterMatch(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTSWAP_CONTEXT context = Context;
    PPV_HOTSWAP_NODE node = (PPV_HOTSWAP_NODE)Node;

    if (!PhIsNullOrEmptyString(node->IndexString) && PvSearchControlMatch(context->SearchMatchHandle, &node->IndexString->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Name) && PvSearchControlMatch(context->SearchMatchHandle, &node->Name->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->RvaString) && PvSearchControlMatch(context->SearchMatchHandle, &node->RvaString->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Arguments) && PvSearchControlMatch(context->SearchMatchHandle, &node->Arguments->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->StackSizeString) && PvSearchControlMatch(context->SearchMatchHandle, &node->StackSizeString->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Return) && PvSearchControlMatch(context->SearchMatchHandle, &node->Return->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Symbol) && PvSearchControlMatch(context->SearchMatchHandle, &node->Symbol->sr))
        return TRUE;

    return FALSE;
}

BOOLEAN PvHotSwapTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTSWAP_CONTEXT context = Context;

    if (!context->SearchMatchHandle)
        return TRUE;

    return PvSearchControlMatchResult(context->SearchMatchHandle, PvHotSwapTreeFilterMatch(Node, context));
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
VOID NTAPI PvpPeHotSwapSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPV_PE_HOTSWAP_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatchHandle;

    // The worker is still appending to the node list. WM_PV_SEARCH_FINISHED applies the filter.
    if (context->Loading)
        return;

    PhApplyTreeNewFilters(&context->FilterSupport);
}

INT_PTR CALLBACK PvpPeHotSwapDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPV_PE_HOTSWAP_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PV_PE_HOTSWAP_CONTEXT));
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
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_TREELIST);
            context->SearchHandle = GetDlgItem(hwndDlg, IDC_TREESEARCH);

            PvCreateSearchControl(
                hwndDlg,
                context->SearchHandle,
                L"Search Hot Swap (Ctrl+K)",
                PvpPeHotSwapSearchControlCallback,
                context
                );

            PvConfigTreeBorders(context->TreeNewHandle);

            PvInitializeHotSwapTree(context);
            PhAddTreeNewFilter(&context->FilterSupport, PvHotSwapTreeFilterCallback, context);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->SearchHandle, NULL, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->TreeNewHandle, NULL, PH_ANCHOR_ALL);

            TreeNew_SetEmptyText(context->TreeNewHandle, &LoadingHotSwapText, 0);

            // Set before the worker starts: it keeps the window thread off the node list while the worker appends to it.
            context->Loading = TRUE;

            if (!NT_SUCCESS(PhCreateThreadEx(&context->ThreadHandle, PvpPeHotSwapEnumerateThread, context)))
            {
                context->ThreadHandle = NULL;
                context->Loading = FALSE;
                TreeNew_SetEmptyText(context->TreeNewHandle, &EmptyHotSwapText, 0);
            }

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            if (context->ThreadHandle)
            {
                context->Cancel = TRUE;
                PhWaitForSingleObject(context->ThreadHandle, INFINITE);
                NtClose(context->ThreadHandle);
                context->ThreadHandle = NULL;
            }

            PvDeleteHotSwapTree(context);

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
    case WM_PV_SEARCH_FINISHED:
        {
            context->Loading = FALSE;

            TreeNew_SetEmptyText(context->TreeNewHandle, &EmptyHotSwapText, 0);
            TreeNew_NodesStructured(context->TreeNewHandle);
            PhApplyTreeNewFilters(&context->FilterSupport);
        }
        break;
    case WM_PV_SEARCH_SHOWMENU:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenuEvent = (PPH_TREENEW_CONTEXT_MENU)lParam;
            PPH_EMENU menu;
            PPH_EMENU_ITEM selectedItem;

            menu = PhCreateEMenu();
            PhInsertEMenuItem(menu, PhCreateEMenuItem(0, USHRT_MAX, L"Copy", NULL, NULL), ULONG_MAX);
            PhInsertCopyCellEMenuItem(menu, USHRT_MAX, context->TreeNewHandle, contextMenuEvent->Column);

            selectedItem = PhShowEMenu(
                menu,
                hwndDlg,
                PH_EMENU_SHOW_SEND_COMMAND | PH_EMENU_SHOW_LEFTRIGHT,
                PH_ALIGN_LEFT | PH_ALIGN_TOP,
                contextMenuEvent->Location.x,
                contextMenuEvent->Location.y
                );

            if (selectedItem && selectedItem->Id != ULONG_MAX)
            {
                if (!PhHandleCopyCellEMenuItem(selectedItem) && selectedItem->Id == USHRT_MAX)
                {
                    PPH_STRING text;

                    text = PhGetTreeNewText(context->TreeNewHandle, 0);
                    PhSetClipboardString(context->TreeNewHandle, &text->sr);
                    PhDereferenceObject(text);
                }
            }

            PhDestroyEMenu(menu);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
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
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case PSN_QUERYINITIALFOCUS:
                SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, (LONG_PTR)context->TreeNewHandle);
                return TRUE;
            }
        }
        break;
    case WM_KEYDOWN:
        {
            if (LOWORD(wParam) == 'K' && PhGetKeyState(VK_CONTROL))
            {
                SetFocus(context->SearchHandle);
                return TRUE;
            }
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
