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

typedef enum _PV_HOTPATCH_TREE_COLUMN
{
    PV_HOTPATCH_TREE_COLUMN_NAME,
    PV_HOTPATCH_TREE_COLUMN_VALUE,
    PV_HOTPATCH_TREE_COLUMN_PATCHRVA,
    PV_HOTPATCH_TREE_COLUMN_BASERVA,
    PV_HOTPATCH_TREE_COLUMN_SYMBOL,
    PV_HOTPATCH_TREE_COLUMN_MAXIMUM
} PV_HOTPATCH_TREE_COLUMN;

typedef struct _PV_HOTPATCH_NODE
{
    PH_TREENEW_NODE Node;

    ULONG UniqueId;
    ULONG PatchRva;
    ULONG BaseRva;
    BOOLEAN SortChildren; // The children are patch records, which follow the column sort.
    PPH_STRING Name;
    PPH_STRING Value;
    PPH_STRING PatchRvaString;
    PPH_STRING BaseRvaString;
    PPH_STRING Symbol;

    struct _PV_HOTPATCH_NODE* Parent;
    PPH_LIST Children;

    PH_STRINGREF TextCache[PV_HOTPATCH_TREE_COLUMN_MAXIMUM];
} PV_HOTPATCH_NODE, *PPV_HOTPATCH_NODE;

typedef struct _PV_PE_HOTPATCH_CONTEXT
{
    HWND WindowHandle;
    HWND SearchHandle;
    HWND TreeNewHandle;
    ULONG TreeNewSortColumn;
    PH_SORT_ORDER TreeNewSortOrder;
    PH_TN_FILTER_SUPPORT FilterSupport;
    PPH_LIST NodeList;
    PPH_LIST NodeRootList;
    ULONG_PTR SearchMatchHandle;
    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;
    HANDLE ThreadHandle;
    BOOLEAN Loading;
    BOOLEAN Cancel;
} PV_PE_HOTPATCH_CONTEXT, *PPV_PE_HOTPATCH_CONTEXT;

static PH_STRINGREF LoadingHotPatchText = PH_STRINGREF_INIT(L"Loading hot patch table from image...");
static PH_STRINGREF EmptyHotPatchText = PH_STRINGREF_INIT(L"There are no hot patch entries to display.");

BOOLEAN NTAPI PvHotPatchTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

PPV_HOTPATCH_NODE PvpHotPatchAddNode(
    _Inout_ PPV_PE_HOTPATCH_CONTEXT Context,
    _In_opt_ PPV_HOTPATCH_NODE ParentNode,
    _In_opt_ _Post_invalid_ PPH_STRING Name
    )
{
    PPV_HOTPATCH_NODE node;

    node = PhAllocateZero(sizeof(PV_HOTPATCH_NODE));
    PhInitializeTreeNewNode(&node->Node);
    node->Node.TextCache = node->TextCache;
    node->Node.TextCacheSize = PV_HOTPATCH_TREE_COLUMN_MAXIMUM;

    node->UniqueId = Context->NodeList->Count;
    node->Name = Name;
    node->Children = PhCreateList(1);

    PhAddItemList(Context->NodeList, node);

    if (ParentNode)
    {
        node->Parent = ParentNode;
        PhAddItemList(ParentNode->Children, node);
    }
    else
    {
        PhAddItemList(Context->NodeRootList, node);
    }

    return node;
}

VOID PvpHotPatchAddValue(
    _Inout_ PPV_PE_HOTPATCH_CONTEXT Context,
    _In_ PPV_HOTPATCH_NODE ParentNode,
    _In_ PCWSTR Name,
    _In_ _Post_invalid_ PPH_STRING Value
    )
{
    PPV_HOTPATCH_NODE node;

    node = PvpHotPatchAddNode(Context, ParentNode, PhCreateString(Name));
    node->Value = Value;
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

PPH_STRING PvpHotPatchGetSymbol(
    _In_ ULONG Rva
    )
{
    PVOID imageBase;

    if (PvMappedImage.Magic == IMAGE_NT_OPTIONAL_HDR32_MAGIC)
        imageBase = UlongToPtr(PvMappedImage.NtHeaders32->OptionalHeader.ImageBase);
    else
        imageBase = (PVOID)PvMappedImage.NtHeaders->OptionalHeader.ImageBase;

    return PhGetSymbolFromAddress(
        PvSymbolProvider,
        PTR_ADD_OFFSET(imageBase, Rva),
        NULL,
        NULL,
        NULL,
        NULL
        );
}

VOID PvpHotPatchAddRecord(
    _Inout_ PPV_PE_HOTPATCH_CONTEXT Context,
    _In_ PPV_HOTPATCH_NODE ParentNode,
    _In_ PPH_IMAGE_HOT_PATCH_RECORD Record
    )
{
    PPV_HOTPATCH_NODE node;
    PPH_STRING name;
    PH_STRING_BUILDER value;
    BOOLEAN inverse;

    inverse = !!(Record->Chunk & IMAGE_HOT_PATCH_CHUNK_INVERSE);

    if (inverse)
        name = PhFormatString(L"%s, inverse", PvpHotPatchRecordTypeName(Record->Chunk));
    else
        name = PhCreateString((PWSTR)PvpHotPatchRecordTypeName(Record->Chunk));

    node = PvpHotPatchAddNode(Context, ParentNode, name);

    PhInitializeStringBuilder(&value, 32);

    for (ULONG i = 0; i < Record->NumberOfValues; i++)
    {
        BOOLEAN patchImage;

        // The first value is the source, the location that gets patched, and the second is the
        // target it is pointed at. The source is in the base image and the target in the patch
        // image, or the other way around for an inverse record.
        if (i == 0 && (Record->Chunk & IMAGE_HOT_PATCH_CHUNK_SOURCE_RVA))
        {
            patchImage = inverse;
        }
        else if (i == 1 && (Record->Chunk & IMAGE_HOT_PATCH_CHUNK_TARGET_RVA))
        {
            patchImage = !inverse;
        }
        else
        {
            PhAppendFormatStringBuilder(&value, L"0x%lx ", Record->Values[i]);
            continue;
        }

        if (patchImage)
        {
            node->PatchRva = Record->Values[i];
            node->PatchRvaString = PhFormatString(L"0x%lx", node->PatchRva);
            node->Symbol = PvpHotPatchGetSymbol(node->PatchRva);
        }
        else
        {
            node->BaseRva = Record->Values[i];
            node->BaseRvaString = PhFormatString(L"0x%lx", node->BaseRva);
        }
    }

    if (value.String->Length)
    {
        PhRemoveEndStringBuilder(&value, 1);
        node->Value = PhFinalStringBuilderString(&value);
    }
    else
    {
        PhDeleteStringBuilder(&value);
    }
}

VOID PvpHotPatchEnumerate(
    _Inout_ PPV_PE_HOTPATCH_CONTEXT Context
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
    PPV_HOTPATCH_NODE infoNode;
    PPV_HOTPATCH_NODE* recordNodes;

    if (!NT_SUCCESS(PhGetMappedImageHotPatch(&PvMappedImage, &hotPatch)))
        return;

    info = hotPatch.Info;

    infoNode = PvpHotPatchAddNode(Context, NULL, PhCreateString(L"Hot patch information"));
    PvpHotPatchAddValue(Context, infoNode, L"Version", PhFormatString(L"%lu", info->Version));
    PvpHotPatchAddValue(Context, infoNode, L"Size", PhFormatString(L"0x%lx", info->Size));
    PvpHotPatchAddValue(Context, infoNode, L"Sequence number", PhFormatString(L"%lu", info->SequenceNumber));
    PvpHotPatchAddValue(Context, infoNode, L"Base image list", PhFormatString(L"0x%lx", info->BaseImageList));
    PvpHotPatchAddValue(Context, infoNode, L"Base image count", PhFormatString(L"%lu", info->BaseImageCount));

    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, BufferOffset))
        PvpHotPatchAddValue(Context, infoNode, L"Buffer offset", PhFormatString(L"0x%lx", info->BufferOffset));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, ExtraPatchSize))
        PvpHotPatchAddValue(Context, infoNode, L"Extra patch size", PhFormatString(L"%lu", info->ExtraPatchSize));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, MinSequenceNumber))
        PvpHotPatchAddValue(Context, infoNode, L"Minimum sequence number", PhFormatString(L"%lu", info->MinSequenceNumber));
    if (RTL_CONTAINS_FIELD(info, hotPatch.InfoSize, Flags))
        PvpHotPatchAddValue(Context, infoNode, L"Flags", PvpHotPatchFormatFlags(info->Flags, infoFlags, RTL_NUMBER_OF(infoFlags)));

    recordNodes = PhAllocate(sizeof(PPV_HOTPATCH_NODE) * hotPatch.NumberOfBases);

    for (ULONG i = 0; i < hotPatch.NumberOfBases; i++)
    {
        PIMAGE_HOT_PATCH_BASE base = hotPatch.Bases[i];
        PPV_HOTPATCH_NODE baseNode;

        baseNode = PvpHotPatchAddNode(
            Context,
            NULL,
            PhFormatString(L"Base image %lu (%s)", i + 1, PvpHotPatchMachineName(base->Flags))
            );

        PvpHotPatchAddValue(Context, baseNode, L"Sequence number", PhFormatString(L"%lu", base->SequenceNumber));
        PvpHotPatchAddValue(Context, baseNode, L"Flags", PvpHotPatchFormatFlags(base->Flags, baseFlags, RTL_NUMBER_OF(baseFlags)));
        // Not shown as a time: the stamp of a reproducible base image is a hash.
        PvpHotPatchAddValue(Context, baseNode, L"Original time stamp", PhFormatString(L"0x%lx", base->OriginalTimeDateStamp));
        PvpHotPatchAddValue(Context, baseNode, L"Original checksum", PhFormatString(L"0x%lx", base->OriginalCheckSum));
        PvpHotPatchAddValue(Context, baseNode, L"Code integrity info", PhFormatString(L"0x%lx", base->CodeIntegrityInfo));
        PvpHotPatchAddValue(Context, baseNode, L"Code integrity size", PhFormatString(L"0x%lx", base->CodeIntegritySize));
        PvpHotPatchAddValue(Context, baseNode, L"Patch table", PhFormatString(L"0x%lx", base->PatchTable));

        if (info->Version >= 2)
            PvpHotPatchAddValue(Context, baseNode, L"Buffer offset", PhFormatString(L"0x%lx", base->BufferOffset));

        recordNodes[i] = PvpHotPatchAddNode(Context, baseNode, NULL);
        recordNodes[i]->SortChildren = TRUE;
    }

    for (ULONG i = 0; i < hotPatch.NumberOfRecords; i++)
    {
        PPH_IMAGE_HOT_PATCH_RECORD record = &hotPatch.Records[i];

        // Each record resolves a symbol, which can be slow.
        if (Context->Cancel)
            break;

        PvpHotPatchAddRecord(Context, recordNodes[record->BaseIndex], record);
    }

    for (ULONG i = 0; i < hotPatch.NumberOfBases; i++)
    {
        recordNodes[i]->Name = PhFormatString(L"Patch records (%lu)", recordNodes[i]->Children->Count);
    }

    PhFree(recordNodes);
    PhFreeMappedImageHotPatch(&hotPatch);
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PvpPeHotPatchEnumerateThread(
    _In_ PPV_PE_HOTPATCH_CONTEXT Context
    )
{
    PvpHotPatchEnumerate(Context);

    PostMessage(Context->WindowHandle, WM_PV_SEARCH_FINISHED, 0, 0);

    return STATUS_SUCCESS;
}

VOID PvInitializeHotPatchTree(
    _In_ PPV_PE_HOTPATCH_CONTEXT Context
    )
{
    PPH_STRING settings;

    Context->NodeList = PhCreateList(64);
    Context->NodeRootList = PhCreateList(4);

    PhSetControlTheme(Context->TreeNewHandle, L"explorer");
    TreeNew_SetCallback(Context->TreeNewHandle, PvHotPatchTreeNewCallback, Context);

    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTPATCH_TREE_COLUMN_NAME, TRUE, L"Name", 200, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTPATCH_TREE_COLUMN_VALUE, TRUE, L"Value", 110, PH_ALIGN_LEFT, 1, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTPATCH_TREE_COLUMN_PATCHRVA, TRUE, L"Patch RVA", 80, PH_ALIGN_LEFT, 2, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTPATCH_TREE_COLUMN_BASERVA, TRUE, L"Base RVA", 80, PH_ALIGN_LEFT, 3, 0);
    PhAddTreeNewColumn(Context->TreeNewHandle, PV_HOTPATCH_TREE_COLUMN_SYMBOL, TRUE, L"Symbol", 250, PH_ALIGN_LEFT, 4, 0);

    // The unsorted state is the order of the table.
    TreeNew_SetTriState(Context->TreeNewHandle, TRUE);

    settings = PhGetStringSetting(L"ImageHotPatchTreeColumns");
    PhCmLoadSettings(Context->TreeNewHandle, &settings->sr);
    PhDereferenceObject(settings);

    PhInitializeTreeNewFilterSupport(&Context->FilterSupport, Context->TreeNewHandle, Context->NodeList);
}

VOID PvDeleteHotPatchTree(
    _In_ PPV_PE_HOTPATCH_CONTEXT Context
    )
{
    PPH_STRING settings;

    settings = PhCmSaveSettings(Context->TreeNewHandle);
    PhSetStringSetting2(L"ImageHotPatchTreeColumns", &settings->sr);
    PhDereferenceObject(settings);

    PhDeleteTreeNewFilterSupport(&Context->FilterSupport);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_HOTPATCH_NODE node = Context->NodeList->Items[i];

        PhDereferenceObject(node->Children);

        if (node->Name) PhDereferenceObject(node->Name);
        if (node->Value) PhDereferenceObject(node->Value);
        if (node->PatchRvaString) PhDereferenceObject(node->PatchRvaString);
        if (node->BaseRvaString) PhDereferenceObject(node->BaseRvaString);
        if (node->Symbol) PhDereferenceObject(node->Symbol);

        PhFree(node);
    }

    PhDereferenceObject(Context->NodeList);
    PhDereferenceObject(Context->NodeRootList);
}

#define SORT_FUNCTION(Column) PvHotPatchTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PvHotPatchTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPV_HOTPATCH_NODE node1 = *(PPV_HOTPATCH_NODE *)_elem1; \
    PPV_HOTPATCH_NODE node2 = *(PPV_HOTPATCH_NODE *)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
        sortResult = uintcmp(node1->UniqueId, node2->UniqueId); \
    return PhModifySort(sortResult, ((PPV_PE_HOTPATCH_CONTEXT)_context)->TreeNewSortOrder); \
}

BEGIN_SORT_FUNCTION(TableOrder)
{
    NOTHING;
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Name)
{
    sortResult = PhCompareStringWithNull(node1->Name, node2->Name, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Value)
{
    sortResult = PhCompareStringWithNull(node1->Value, node2->Value, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(PatchRva)
{
    sortResult = uintcmp(node1->PatchRva, node2->PatchRva);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(BaseRva)
{
    sortResult = uintcmp(node1->BaseRva, node2->BaseRva);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Symbol)
{
    sortResult = PhCompareStringWithNull(node1->Symbol, node2->Symbol, TRUE);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PvHotPatchTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTPATCH_CONTEXT context = Context;
    PPV_HOTPATCH_NODE node;

    if (!context)
        return FALSE;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            node = (PPV_HOTPATCH_NODE)getChildren->Node;

            if (!node)
            {
                if (context->Loading)
                {
                    getChildren->Children = NULL;
                    getChildren->NumberOfChildren = 0;
                    return TRUE;
                }

                getChildren->Children = (PPH_TREENEW_NODE*)context->NodeRootList->Items;
                getChildren->NumberOfChildren = context->NodeRootList->Count;
            }
            else
            {
                if (node->SortChildren)
                {
                    static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
                    {
                        SORT_FUNCTION(Name),
                        SORT_FUNCTION(Value),
                        SORT_FUNCTION(PatchRva),
                        SORT_FUNCTION(BaseRva),
                        SORT_FUNCTION(Symbol),
                    };
                    _CoreCrtSecureSearchSortCompareFunction sortFunction;

                    static_assert(RTL_NUMBER_OF(sortFunctions) == PV_HOTPATCH_TREE_COLUMN_MAXIMUM, "SortFunctions must equal maximum.");

                    if (context->TreeNewSortOrder != NoSortOrder && context->TreeNewSortColumn < PV_HOTPATCH_TREE_COLUMN_MAXIMUM)
                        sortFunction = sortFunctions[context->TreeNewSortColumn];
                    else
                        sortFunction = SORT_FUNCTION(TableOrder);

                    qsort_s(node->Children->Items, node->Children->Count, sizeof(PVOID), sortFunction, context);
                }

                getChildren->Children = (PPH_TREENEW_NODE*)node->Children->Items;
                getChildren->NumberOfChildren = node->Children->Count;
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;
            node = (PPV_HOTPATCH_NODE)isLeaf->Node;

            isLeaf->IsLeaf = node->Children->Count == 0;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = Parameter1;
            node = (PPV_HOTPATCH_NODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case PV_HOTPATCH_TREE_COLUMN_NAME:
                getCellText->Text = PhGetStringRef(node->Name);
                break;
            case PV_HOTPATCH_TREE_COLUMN_VALUE:
                getCellText->Text = PhGetStringRef(node->Value);
                break;
            case PV_HOTPATCH_TREE_COLUMN_PATCHRVA:
                getCellText->Text = PhGetStringRef(node->PatchRvaString);
                break;
            case PV_HOTPATCH_TREE_COLUMN_BASERVA:
                getCellText->Text = PhGetStringRef(node->BaseRvaString);
                break;
            case PV_HOTPATCH_TREE_COLUMN_SYMBOL:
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

static BOOLEAN PvHotPatchTreeFilterMatch(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTPATCH_CONTEXT context = Context;
    PPV_HOTPATCH_NODE node = (PPV_HOTPATCH_NODE)Node;

    if (!PhIsNullOrEmptyString(node->Name) && PvSearchControlMatch(context->SearchMatchHandle, &node->Name->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Value) && PvSearchControlMatch(context->SearchMatchHandle, &node->Value->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->PatchRvaString) && PvSearchControlMatch(context->SearchMatchHandle, &node->PatchRvaString->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->BaseRvaString) && PvSearchControlMatch(context->SearchMatchHandle, &node->BaseRvaString->sr))
        return TRUE;
    if (!PhIsNullOrEmptyString(node->Symbol) && PvSearchControlMatch(context->SearchMatchHandle, &node->Symbol->sr))
        return TRUE;

    return FALSE;
}

BOOLEAN PvHotPatchTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPV_PE_HOTPATCH_CONTEXT context = Context;

    if (!context->SearchMatchHandle)
        return TRUE;

    return PvSearchControlMatchResult(context->SearchMatchHandle, PvHotPatchTreeFilterMatch(Node, context));
}

VOID PvpHotPatchApplyFilter(
    _In_ PPV_PE_HOTPATCH_CONTEXT Context
    )
{
    PhApplyTreeNewFilters(&Context->FilterSupport);

    // The filter decides each node on its own, so a matching record would stay hidden behind
    // the groups above it that do not match.
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_HOTPATCH_NODE node = Context->NodeList->Items[i];

        if (!node->Node.Visible)
            continue;

        for (PPV_HOTPATCH_NODE parent = node->Parent; parent; parent = parent->Parent)
        {
            parent->Node.Visible = TRUE;
            parent->Node.Expanded = TRUE;
        }
    }

    TreeNew_NodesStructured(Context->TreeNewHandle);
}

_Function_class_(PH_SEARCHCONTROL_CALLBACK)
VOID NTAPI PvpPeHotPatchSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPV_PE_HOTPATCH_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatchHandle;

    // The worker is still appending to the node list. WM_PV_SEARCH_FINISHED applies the filter.
    if (context->Loading)
        return;

    PvpHotPatchApplyFilter(context);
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
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_TREELIST);
            context->SearchHandle = GetDlgItem(hwndDlg, IDC_TREESEARCH);

            PvCreateSearchControl(
                hwndDlg,
                context->SearchHandle,
                L"Search Hot Patch (Ctrl+K)",
                PvpPeHotPatchSearchControlCallback,
                context
                );

            PvConfigTreeBorders(context->TreeNewHandle);

            PvInitializeHotPatchTree(context);
            PhAddTreeNewFilter(&context->FilterSupport, PvHotPatchTreeFilterCallback, context);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->SearchHandle, NULL, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->TreeNewHandle, NULL, PH_ANCHOR_ALL);

            TreeNew_SetEmptyText(context->TreeNewHandle, &LoadingHotPatchText, 0);

            // Set before the worker starts: it keeps the window thread off the node lists while the worker appends to them.
            context->Loading = TRUE;

            if (!NT_SUCCESS(PhCreateThreadEx(&context->ThreadHandle, PvpPeHotPatchEnumerateThread, context)))
            {
                context->ThreadHandle = NULL;
                context->Loading = FALSE;
                TreeNew_SetEmptyText(context->TreeNewHandle, &EmptyHotPatchText, 0);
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

            PvDeleteHotPatchTree(context);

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

            TreeNew_SetEmptyText(context->TreeNewHandle, &EmptyHotPatchText, 0);
            PvpHotPatchApplyFilter(context);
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
