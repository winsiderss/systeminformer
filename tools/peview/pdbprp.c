/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2017-2026
 *
 */

#include <peview.h>
#include <emenu.h>
#include "colmgr.h"

static PH_STRINGREF EmptySymbolsText = PH_STRINGREF_INIT(L"There are no symbols to display.");
static PH_STRINGREF LoadingSymbolsText = PH_STRINGREF_INIT(L"Loading symbols...");

BOOLEAN SymbolNodeHashtableCompareFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    );
ULONG SymbolNodeHashtableHashFunction(
    _In_ PVOID Entry
    );
VOID PvDestroySymbolNode(
    _In_ PPV_SYMBOL_NODE Node
    );

VOID PvLoadSettingsSymbolsList(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhGetStringSetting(L"SymbolsTreeListColumns");
    sortSettings = PhGetStringSetting(L"SymbolsTreeListSort");
    Context->Flags = PhGetIntegerSetting(L"SymbolsTreeListFlags");

    PhCmLoadSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &settings->sr, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PvSaveSettingsSymbolsList(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhCmSaveSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &sortSettings);

    PhSetIntegerSetting(L"SymbolsTreeListFlags", Context->Flags);
    PhSetStringSetting2(L"SymbolsTreeListColumns", &settings->sr);
    PhSetStringSetting2(L"SymbolsTreeListSort", &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PvDeleteSymbolTree(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PvDestroySymbolNode(Context->NodeList->Items[i]);
    }

    PhDereferenceObject(Context->NodeHashtable);
    PhDereferenceObject(Context->NodeList);
    PhDereferenceObject(Context->NodeRootList);
}

struct _PH_TN_FILTER_SUPPORT* GetSymbolListFilterSupport(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    return &Context->FilterSupport;
}

BOOLEAN SymbolNodeHashtableCompareFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPV_SYMBOL_NODE node1 = *(PPV_SYMBOL_NODE *)Entry1;
    PPV_SYMBOL_NODE node2 = *(PPV_SYMBOL_NODE *)Entry2;

    return node1->UniqueId == node2->UniqueId;
}

ULONG SymbolNodeHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    return PhHashInt64((ULONG_PTR)(*(PPV_SYMBOL_NODE*)Entry)->UniqueId);
}

VOID PvSymbolAddTreeNode(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ PPV_SYMBOL_NODE Entry
    )
{
    PhInitializeTreeNewNode(&Entry->Node);

    memset(Entry->TextCache, 0, sizeof(PH_STRINGREF) * TREE_COLUMN_ITEM_MAXIMUM);
    Entry->Node.TextCache = Entry->TextCache;
    Entry->Node.TextCacheSize = TREE_COLUMN_ITEM_MAXIMUM;

    if (!Entry->Parent)
    {
        Entry->Node.Expanded = TRUE;
        PhAddItemList(Context->NodeRootList, Entry);
    }

    if (Entry->Children)
    {
        for (ULONG i = 0; i < Entry->Children->Count; i++)
        {
            PvSymbolAddTreeNode(Context, Entry->Children->Items[i]);
        }
    }

    if (PhAddEntryHashtable(Context->NodeHashtable, &Entry)) // HACK
    {
        PhAddItemList(Context->NodeList, Entry);

        if (Context->FilterSupport.NodeList)
        {
            Entry->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->FilterSupport, &Entry->Node);
        }
    }
}

PPV_SYMBOL_NODE PvFindSymbolNode(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ PPH_STRING Name
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_SYMBOL_NODE node = Context->NodeList->Items[i];

        if (PhEqualString(node->Name, Name, TRUE))
            return node;
    }

    return NULL;
}

VOID PvRemoveSymbolNode(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ PPV_SYMBOL_NODE Node
    )
{
    ULONG index = 0;

    PhRemoveEntryHashtable(Context->NodeHashtable, &Node);

    if ((index = PhFindItemList(Context->NodeList, Node)) != ULONG_MAX)
        PhRemoveItemList(Context->NodeList, index);

    PvDestroySymbolNode(Node);
}

VOID PvDestroySymbolNode(
    _In_ PPV_SYMBOL_NODE Node
    )
{
    if (Node->DataString)
        PhDereferenceObject(Node->DataString);
    if (Node->LocationString)
        PhDereferenceObject(Node->LocationString);

    PhFree(Node);
}

VOID PvSetOptionsSymbolsList(
    _Inout_ PPDB_SYMBOL_CONTEXT Context,
    _In_ ULONG Options
    )
{
    switch (Options)
    {
    case PV_SYMBOL_TREE_MENU_ITEM_HIDE_WRITE:
        Context->HideWriteSection = !Context->HideWriteSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIDE_EXECUTE:
        Context->HideExecuteSection = !Context->HideExecuteSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIDE_CODE:
        Context->HideCodeSection = !Context->HideCodeSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIDE_READ:
        Context->HideReadSection = !Context->HideReadSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIDE_PARAMETERS:
        Context->HideParameters = !Context->HideParameters;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_FILTER_WRITE:
        Context->FilterNonWriteSections = !Context->FilterNonWriteSections;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_WRITE:
        Context->HighlightWriteSection = !Context->HighlightWriteSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_EXECUTE:
        Context->HighlightExecuteSection = !Context->HighlightExecuteSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_CODE:
        Context->HighlightCodeSection = !Context->HighlightCodeSection;
        break;
    case PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_READ:
        Context->HighlightReadSection = !Context->HighlightReadSection;
        break;
    }
}

#define SORT_FUNCTION(Column) PvSymbolTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PvSymbolTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPV_SYMBOL_NODE node1 = *(PPV_SYMBOL_NODE *)_elem1; \
    PPV_SYMBOL_NODE node2 = *(PPV_SYMBOL_NODE *)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
        sortResult = uintptrcmp((ULONG_PTR)node1->UniqueId, (ULONG_PTR)node2->UniqueId); \
    \
    return PhModifySort(sortResult, ((PPDB_SYMBOL_CONTEXT)_context)->TreeNewSortOrder); \
}

LONG PvSymbolsTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    )
{
    if (Result == 0)
        Result = uintptrcmp((ULONG_PTR)((PPV_SYMBOL_NODE)Node1)->UniqueId, (ULONG_PTR)((PPV_SYMBOL_NODE)Node2)->UniqueId);

    return PhModifySort(Result, SortOrder);
}

BEGIN_SORT_FUNCTION(Index)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->UniqueId, (ULONG_PTR)node2->UniqueId);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Type)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->Type, (ULONG_PTR)node2->Type);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(VA)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->Address, (ULONG_PTR)node2->Address);

    if (sortResult == 0)
        sortResult = uintptrcmp((ULONG_PTR)node1->Node.Index, (ULONG_PTR)node2->Node.Index);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Symbol)
{
    sortResult = PhCompareStringWithNull(node1->Name, node2->Name, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Data)
{
    sortResult = PhCompareStringRefWithNullSortOrder(node1->Data, node2->Data, ((PPDB_SYMBOL_CONTEXT)_context)->TreeNewSortOrder, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Size)
{
    sortResult = uint64cmp(node1->Size, node2->Size);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Offset)
{
    sortResult = uint64cmp(node1->Offset, node2->Offset);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Value)
{
    sortResult = PhCompareStringWithNullSortOrder(node1->Value, node2->Value, ((PPDB_SYMBOL_CONTEXT)_context)->TreeNewSortOrder, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Section)
{
    if (node1->SectionNameLength && node2->SectionNameLength)
    {
        PH_STRINGREF text1;
        PH_STRINGREF text2;

        text1.Length = (node1->SectionNameLength - 1) * sizeof(WCHAR);
        text1.Buffer = node1->SectionName;
        text2.Length = (node2->SectionNameLength - 1) * sizeof(WCHAR);
        text2.Buffer = node2->SectionName;

        sortResult = PhCompareStringRef(&text1, &text2, TRUE);
    }
    else if (!node1->SectionNameLength)
    {
        return !node2->SectionNameLength ? 0 : 1;
    }
    else
    {
        return -1;
    }
}
END_SORT_FUNCTION

BOOLEAN NTAPI PvSymbolTreeNewCallback(
    _In_ HWND hwnd,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPDB_SYMBOL_CONTEXT context = Context;
    PPV_SYMBOL_NODE node;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            PPH_LIST list;

            static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
            {
                SORT_FUNCTION(Index),   // TREE_COLUMN_ITEM_INDEX
                SORT_FUNCTION(Type),    // TREE_COLUMN_ITEM_TYPE
                SORT_FUNCTION(VA),      // TREE_COLUMN_ITEM_VA
                SORT_FUNCTION(Symbol),  // TREE_COLUMN_ITEM_NAME
                SORT_FUNCTION(Data),    // TREE_COLUMN_ITEM_SYMBOL (SymTag/Data)
                SORT_FUNCTION(Size),    // TREE_COLUMN_ITEM_SIZE
                SORT_FUNCTION(Offset),  // TREE_COLUMN_ITEM_OFFSET
                SORT_FUNCTION(Value),   // TREE_COLUMN_ITEM_VALUE
                SORT_FUNCTION(Section), // TREE_COLUMN_ITEM_SECTION
            };
            C_ASSERT(RTL_NUMBER_OF(sortFunctions) == TREE_COLUMN_ITEM_MAXIMUM);

            node = (PPV_SYMBOL_NODE)getChildren->Node;
            list = node ? node->Children : context->NodeRootList;

            if (!list)
            {
                getChildren->Children = NULL;
                getChildren->NumberOfChildren = 0;
            }
            else
            {
                if (context->TreeNewSortOrder != NoSortOrder &&
                    context->TreeNewSortColumn < TREE_COLUMN_ITEM_MAXIMUM)
                {
                    qsort_s(list->Items, list->Count, sizeof(PVOID),
                        sortFunctions[context->TreeNewSortColumn], context);
                }

                getChildren->Children = (PPH_TREENEW_NODE *)list->Items;
                getChildren->NumberOfChildren = list->Count;
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = (PPH_TREENEW_IS_LEAF)Parameter1;
            node = (PPV_SYMBOL_NODE)isLeaf->Node;

            isLeaf->IsLeaf = !(node->Children && node->Children->Count);
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = (PPH_TREENEW_GET_CELL_TEXT)Parameter1;
            node = (PPV_SYMBOL_NODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case TREE_COLUMN_ITEM_INDEX:
                PhInitializeStringRefLongHint(&getCellText->Text, node->Index);
                break;
            case TREE_COLUMN_ITEM_TYPE:
                {
                    switch (node->Type)
                    {
                    case PV_SYMBOL_TYPE_FUNCTION:
                        PhInitializeStringRef(&getCellText->Text, L"FUNCTION");
                        break;
                    case PV_SYMBOL_TYPE_SYMBOL:
                        PhInitializeStringRef(&getCellText->Text, L"SYMBOL");
                        break;
                    case PV_SYMBOL_TYPE_LOCAL_VAR:
                        PhInitializeStringRef(&getCellText->Text, L"LOCAL_VAR");
                        break;
                    case PV_SYMBOL_TYPE_STATIC_LOCAL_VAR:
                        PhInitializeStringRef(&getCellText->Text, L"STATIC_LOCAL_VAR");
                        break;
                    case PV_SYMBOL_TYPE_PARAMETER:
                        PhInitializeStringRef(&getCellText->Text, L"PARAMETER");
                        break;
                    case PV_SYMBOL_TYPE_OBJECT_PTR:
                        PhInitializeStringRef(&getCellText->Text, L"OBJECT_PTR");
                        break;
                    case PV_SYMBOL_TYPE_STATIC_VAR:
                        PhInitializeStringRef(&getCellText->Text, L"STATIC_VAR");
                        break;
                    case PV_SYMBOL_TYPE_GLOBAL_VAR:
                        PhInitializeStringRef(&getCellText->Text, L"GLOBAL_VAR");
                        break;
                    case PV_SYMBOL_TYPE_STRUCT:
                        PhInitializeStringRef(&getCellText->Text, L"STRUCT");
                        break;
                    case PV_SYMBOL_TYPE_STATIC_MEMBER:
                        PhInitializeStringRef(&getCellText->Text, L"STATIC_MEMBER");
                        break;
                    case PV_SYMBOL_TYPE_CONSTANT:
                        PhInitializeStringRef(&getCellText->Text, L"CONSTANT");
                        break;
                    case PV_SYMBOL_TYPE_CLASS:
                        PhInitializeStringRef(&getCellText->Text, L"CLASS");
                        break;
                    case PV_SYMBOL_TYPE_MEMBER:
                        PhInitializeStringRef(&getCellText->Text, L"MEMBER");
                        break;
                    }
                }
                break;
            case TREE_COLUMN_ITEM_VA:
                PhInitializeStringRefLongHint(&getCellText->Text, node->Pointer);
                break;
            case TREE_COLUMN_ITEM_NAME:
                getCellText->Text = PhGetStringRef(node->Name);
                break;
            case TREE_COLUMN_ITEM_SYMBOL:
                {
                    if (node->Data)
                    {
                        getCellText->Text.Buffer = node->Data->Buffer;
                        getCellText->Text.Length = node->Data->Length;
                    }
                    else
                    {
                        PhInitializeEmptyStringRef(&getCellText->Text);
                    }
                }
                break;
            case TREE_COLUMN_ITEM_SIZE:
                {
                    if (node->Size != 0)
                    {
                        PH_FORMAT format[1];

                        PhInitFormatSize(&format[0], node->Size);

                        PhMoveReference(&node->SizeText, PhFormat(format, 1, 0));
                        getCellText->Text = node->SizeText->sr;
                    }
                }
                break;
            case TREE_COLUMN_ITEM_OFFSET:
                if (node->LocationString)
                    getCellText->Text = node->LocationString->sr;
                else
                    PhInitializeStringRef(&getCellText->Text, node->OffsetText);
                break;
            case TREE_COLUMN_ITEM_VALUE:
                getCellText->Text = PhGetStringRef(node->Value);
                break;
            case TREE_COLUMN_ITEM_SECTION:
                {
                    if (node->SectionNameLength != 0)
                    {
                        getCellText->Text.Length = (node->SectionNameLength - 1) * sizeof(WCHAR);
                        getCellText->Text.Buffer = node->SectionName;
                    }
                    else
                    {
                        PhInitializeEmptyStringRef(&getCellText->Text);
                    }
                }
                break;
            default:
                return FALSE;
            }

            getCellText->Flags = TN_CACHE;
        }
        return TRUE;
    case TreeNewGetNodeColor:
        {
            PPH_TREENEW_GET_NODE_COLOR getNodeColor = (PPH_TREENEW_GET_NODE_COLOR)Parameter1;
            node = (PPV_SYMBOL_NODE)getNodeColor->Node;

            if (!node)
                NOTHING; // Dummy
            else if (context->HighlightWriteSection && node->Characteristics & IMAGE_SCN_MEM_WRITE)
                getNodeColor->BackColor = RGB(0xf0, 0xa0, 0xa0);
            else if (context->HighlightExecuteSection && node->Characteristics & IMAGE_SCN_MEM_EXECUTE)
                getNodeColor->BackColor = RGB(0xff, 0x93, 0x14);
            else if (context->HighlightCodeSection && node->Characteristics & IMAGE_SCN_CNT_CODE)
                getNodeColor->BackColor = RGB(0xe0, 0xf0, 0xe0);
            else if (context->HighlightReadSection && node->Characteristics & IMAGE_SCN_MEM_READ)
                getNodeColor->BackColor = RGB(0xc0, 0xf0, 0xc0);

            getNodeColor->Flags = TN_AUTO_FORECOLOR;
        }
        return TRUE;
    case TreeNewSortChanged:
        {
            PPH_TREENEW_SORT_CHANGED_EVENT sorting = Parameter1;

            context->TreeNewSortColumn = sorting->SortColumn;
            context->TreeNewSortOrder = sorting->SortOrder;

            TreeNew_NodesStructured(hwnd);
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

                        text = PhGetTreeNewText(hwnd, 0);
                        PhSetClipboardString(hwnd, &text->sr);
                        PhDereferenceObject(text);
                    }
                }
                break;
            }
        }
        return TRUE;
    case TreeNewNodeExpanding:
        return TRUE;
    case TreeNewLeftDoubleClick:
        {
           // SendMessage(context->ParentWindowHandle, WM_COMMAND, WM_ACTION, (LPARAM)context);
        }
        return TRUE;
    case TreeNewContextMenu:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenu = Parameter1;

            SendMessage(context->ParentWindowHandle, WM_PV_SEARCH_SHOWMENU, 0, (LPARAM)contextMenu);
        }
        return TRUE;
    case TreeNewHeaderRightClick:
        {
            PH_TN_COLUMN_MENU_DATA data;

            data.TreeNewHandle = hwnd;
            data.MouseEvent = Parameter1;
            data.DefaultSortColumn = 0;
            data.DefaultSortOrder = NoSortOrder;
            PhInitializeTreeNewColumnMenuEx(&data, PH_TN_COLUMN_MENU_SHOW_RESET_SORT);

            data.Selection = PhShowEMenu(data.Menu, hwnd, PH_EMENU_SHOW_LEFTRIGHT,
                PH_ALIGN_LEFT | PH_ALIGN_TOP, data.MouseEvent->ScreenLocation.x, data.MouseEvent->ScreenLocation.y);
            PhHandleTreeNewColumnMenu(&data);
            PhDeleteTreeNewColumnMenu(&data);
        }
        return TRUE;
    }

    return FALSE;
}

VOID PvSymbolClearTree(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
        PvDestroySymbolNode(Context->NodeList->Items[i]);

    PhClearHashtable(Context->NodeHashtable);
    PhClearList(Context->NodeList);
    PhClearList(Context->NodeRootList);
}

PPV_SYMBOL_NODE PvGetSelectedSymbolNode(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_SYMBOL_NODE node = Context->NodeList->Items[i];

        if (node->Node.Selected)
            return node;
    }

    return NULL;
}

BOOLEAN PvGetSelectedSymbolNodes(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _Out_ PPV_SYMBOL_NODE **Nodes,
    _Out_ PULONG NumberOfNodes
    )
{
    PPH_LIST list = PhCreateList(2);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_SYMBOL_NODE node = (PPV_SYMBOL_NODE)Context->NodeList->Items[i];

        if (node->Node.Selected)
            PhAddItemList(list, node);
    }

    if (list->Count)
    {
        *Nodes = PhAllocateCopy(list->Items, sizeof(PVOID) * list->Count);
        *NumberOfNodes = list->Count;

        PhDereferenceObject(list);
        return TRUE;
    }

    PhDereferenceObject(list);
    return FALSE;
}

VOID PvInitializeSymbolTree(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ HWND ParentWindowHandle,
    _In_ HWND TreeNewHandle
    )
{
    Context->NodeHashtable = PhCreateHashtable(
        sizeof(PPV_SYMBOL_NODE),
        SymbolNodeHashtableCompareFunction,
        SymbolNodeHashtableHashFunction,
        100
        );
    Context->NodeList = PhCreateList(100);
    Context->NodeRootList = PhCreateList(16);

    Context->ParentWindowHandle = ParentWindowHandle;
    Context->TreeNewHandle = TreeNewHandle;
    PhSetControlTheme(TreeNewHandle, L"explorer");

    TreeNew_SetCallback(TreeNewHandle, PvSymbolTreeNewCallback, Context);
    TreeNew_SetRedraw(TreeNewHandle, FALSE);

    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_INDEX, TRUE, L"#", 80, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_INDEX, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_TYPE, TRUE, L"Type", 80, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_TYPE, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_VA, TRUE, L"RVA", 80, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_VA, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_NAME, TRUE, L"Symbol", 150, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_NAME, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_SYMBOL, TRUE, L"Tag", 150, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_SYMBOL, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_SIZE, TRUE, L"Size", 60, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_SIZE, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_OFFSET, TRUE, L"Offset", 140, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_OFFSET, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_VALUE, TRUE, L"Value", 80, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_VALUE, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, TREE_COLUMN_ITEM_SECTION, TRUE, L"Section", 60, PH_ALIGN_LEFT, TREE_COLUMN_ITEM_SECTION, 0, 0);

    TreeNew_SetRedraw(TreeNewHandle, TRUE);
    TreeNew_SetSort(TreeNewHandle, TREE_COLUMN_ITEM_INDEX, NoSortOrder);
    TreeNew_SetTriState(TreeNewHandle, TRUE);
    TreeNew_SetRowHeight(TreeNewHandle, PvpGetTreeNewRowHeight(TreeNewHandle));

    PhCmInitializeManager(&Context->Cm, TreeNewHandle, TREE_COLUMN_ITEM_MAXIMUM, PvSymbolsTreeNewPostSortFunction);

    PvLoadSettingsSymbolsList(Context);
    Context->TreeNewSortColumn = TREE_COLUMN_ITEM_INDEX;
    Context->TreeNewSortOrder = NoSortOrder;
    TreeNew_SetSort(TreeNewHandle, TREE_COLUMN_ITEM_INDEX, NoSortOrder);

    PhInitializeTreeNewFilterSupport(&Context->FilterSupport, TreeNewHandle, Context->NodeList);
}

static BOOLEAN PvSymbolTreeFilterMatch(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPDB_SYMBOL_CONTEXT context = Context;
    PPV_SYMBOL_NODE node = (PPV_SYMBOL_NODE)Node;

    switch (node->Type)
    {
    case PV_SYMBOL_TYPE_FUNCTION:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"FUNCTION"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_SYMBOL:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"SYMBOL"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_LOCAL_VAR:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"LOCAL_VAR"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_STATIC_LOCAL_VAR:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"STATIC_LOCAL_VAR"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_PARAMETER:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"PARAMETER"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_OBJECT_PTR:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"OBJECT_PTR"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_STATIC_VAR:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"STATIC_VAR"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_GLOBAL_VAR:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"GLOBAL_VAR"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_STRUCT:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"MEMBER"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_STATIC_MEMBER:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"STATIC_MEMBER"))
            return TRUE;
        break;
    case PV_SYMBOL_TYPE_CONSTANT:
        if (PvSearchControlMatchZ(context->SearchMatchHandle, L"CONSTANT"))
            return TRUE;
        break;
    }

    if (!PhIsNullOrEmptyString(node->Name))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->Name->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyStringRef(node->Data))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, node->Data))
            return TRUE;
    }

    if (node->Pointer[0])
    {
        if (PvSearchControlMatchZ(context->SearchMatchHandle, node->Pointer))
            return TRUE;
    }

    if (node->SectionNameLength != 0)
    {
        PH_STRINGREF text;

        text.Length = (node->SectionNameLength - 1) * sizeof(WCHAR);
        text.Buffer = node->SectionName;

        if (PvSearchControlMatch(context->SearchMatchHandle, &text))
            return TRUE;
    }

    return FALSE;
}

BOOLEAN PvSymbolTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    )
{
    PPDB_SYMBOL_CONTEXT context = Context;
    PPV_SYMBOL_NODE node = (PPV_SYMBOL_NODE)Node;

    //if (node->Address == 0)
    //    return TRUE;

    if (context->FilterNonWriteSections)
    {
        if (!FlagOn(node->Characteristics, IMAGE_SCN_MEM_WRITE))
            return FALSE;
    }
    else
    {
        if (context->HideWriteSection && FlagOn(node->Characteristics, IMAGE_SCN_MEM_WRITE))
            return FALSE;
        if (context->HideExecuteSection && node->Characteristics & IMAGE_SCN_MEM_EXECUTE)
            return FALSE;
        if (context->HideCodeSection && node->Characteristics & IMAGE_SCN_CNT_CODE)
            return FALSE;
        if (context->HideReadSection && node->Characteristics & IMAGE_SCN_MEM_READ)
            return FALSE;
    }

    if (context->HideParameters && node->Type == PV_SYMBOL_TYPE_PARAMETER)
        return FALSE;

    if (!context->SearchMatchHandle)
        return TRUE;

    return PvSearchControlMatchResult(context->SearchMatchHandle, PvSymbolTreeFilterMatch(Node, context));
}

VOID PvAddPendingSymbolNodes(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    ULONG i;
    BOOLEAN needsFullUpdate = FALSE;

    //TreeNew_SetRedraw(Context->WindowHandle, FALSE);

    PhAcquireQueuedLockExclusive(&SearchResultsLock);

    for (i = SearchResultsAddIndex; i < SearchResults->Count; i++)
    {
        PvSymbolAddTreeNode(Context, SearchResults->Items[i]);
        needsFullUpdate = TRUE;
    }
    SearchResultsAddIndex = i;

    PhReleaseQueuedLockExclusive(&SearchResultsLock);

    // N.B. This runs on a timer-queue thread as well as the UI thread. It must post: WM_DESTROY
    // waits for the timer callback to finish, which would deadlock against a blocking send.
    //if (needsFullUpdate)
        PostMessage(Context->WindowHandle, WM_PV_SEARCH_NODESSTRUCTURED, 0, 0);
   // TreeNew_SetRedraw(Context->WindowHandle, TRUE);
}

HANDLE PvSymbolGetGlobalTimerQueue(
    VOID
    )
{
    static HANDLE PhTimerQueueHandle = NULL;
    static PH_INITONCE PhTimerQueueHandleInitOnce = PH_INITONCE_INIT;

    if (PhBeginInitOnce(&PhTimerQueueHandleInitOnce))
    {
        RtlCreateTimerQueue(&PhTimerQueueHandle);

        PhEndInitOnce(&PhTimerQueueHandleInitOnce);
    }

    return PhTimerQueueHandle;
}

VOID CALLBACK PvSymbolTreeUpdateCallback(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ BOOLEAN TimerOrWaitFired
    )
{
    if (!Context->UpdateTimerHandle)
        return;

    PvAddPendingSymbolNodes(Context);

    RtlUpdateTimer(PvSymbolGetGlobalTimerQueue(), Context->UpdateTimerHandle, 1000, INFINITE);
}

VOID NTAPI PvpSymbolsSearchControlCallback(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPDB_SYMBOL_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatchHandle;

    PhApplyTreeNewFilters(GetSymbolListFilterSupport(context));
}

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PvpSymbolsWorkerThread(
    _In_ PPDB_SYMBOL_CONTEXT Context
    )
{
    NTSTATUS status;

    status = PeDumpFileSymbols(Context);

    // The worker only posts to the window, so WM_DESTROY can safely wait on this.
    PhReleaseRundownProtection(&Context->WorkerRundown);

    return status;
}

INT_PTR CALLBACK PvpSymbolsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPDB_SYMBOL_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PDB_SYMBOL_CONTEXT));
        PhInitializeRundownProtection(&context->WorkerRundown);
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
                L"Search Symbols (Ctrl+K)",
                PvpSymbolsSearchControlCallback,
                context
                );

            PvInitializeSymbolTree(context, hwndDlg, context->TreeNewHandle);
            PvConfigTreeBorders(context->TreeNewHandle);
            PhAddTreeNewFilter(GetSymbolListFilterSupport(context), PvSymbolTreeFilterCallback, context);

            SearchResults = PhCreateList(0x1000);
            context->UdtList = PhCreateList(0x100);

            TreeNew_SetEmptyText(context->TreeNewHandle, &LoadingSymbolsText, 0);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->SearchHandle, NULL, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->TreeNewHandle, NULL, PH_ANCHOR_ALL);

            PhAcquireRundownProtection(&context->WorkerRundown);

            if (!NT_SUCCESS(PhCreateThread2(PvpSymbolsWorkerThread, context)))
                PhReleaseRundownProtection(&context->WorkerRundown);

            RtlCreateTimer(
                PvSymbolGetGlobalTimerQueue(),
                &context->UpdateTimerHandle,
                PvSymbolTreeUpdateCallback,
                context,
                0,
                1000,
                0
                );

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            if (context->UpdateTimerHandle)
            {
                // INVALID_HANDLE_VALUE blocks until a running callback has finished.
                RtlDeleteTimer(PvSymbolGetGlobalTimerQueue(), context->UpdateTimerHandle, INVALID_HANDLE_VALUE);
                context->UpdateTimerHandle = NULL;
            }

            PhWaitForRundownProtection(&context->WorkerRundown);

            PvSaveSettingsSymbolsList(context);
            PvDeleteSymbolTree(context);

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
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_SIZE:
        {
            PhLayoutManagerLayout(&context->LayoutManager);
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDC_SETTINGS:
                {
                    RECT rect;
                    PPH_EMENU menu;
                    PPH_EMENU_ITEM writableMenuItem;
                    PPH_EMENU_ITEM executableMenuItem;
                    PPH_EMENU_ITEM codeMenuItem;
                    PPH_EMENU_ITEM readMenuItem;
                    PPH_EMENU_ITEM parametersMenuItem;
                    PPH_EMENU_ITEM filterWriteMenuItem;
                    PPH_EMENU_ITEM highlightWriteMenuItem;
                    PPH_EMENU_ITEM highlightExecuteMenuItem;
                    PPH_EMENU_ITEM highlightCodeMenuItem;
                    PPH_EMENU_ITEM highlightReadMenuItem;
                    PPH_EMENU_ITEM selectedItem;

                    if (!PhGetWindowRect(GetDlgItem(hwndDlg, IDC_SETTINGS), &rect))
                        break;

                    writableMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIDE_WRITE, L"Hide writable", NULL, NULL);
                    executableMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIDE_EXECUTE, L"Hide executable", NULL, NULL);
                    codeMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIDE_CODE, L"Hide code", NULL, NULL);
                    readMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIDE_READ, L"Hide readable", NULL, NULL);
                    parametersMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIDE_PARAMETERS, L"Hide parameters", NULL, NULL);
                    filterWriteMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_FILTER_WRITE, L"Filter non-writable", NULL, NULL);
                    highlightWriteMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_WRITE, L"Highlight writable", NULL, NULL);
                    highlightExecuteMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_EXECUTE, L"Highlight executable", NULL, NULL);
                    highlightCodeMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_CODE, L"Highlight code", NULL, NULL);
                    highlightReadMenuItem = PhCreateEMenuItem(0, PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_READ, L"Highlight readable", NULL, NULL);

                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, writableMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, executableMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, codeMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, readMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, parametersMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, filterWriteMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightWriteMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightExecuteMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightCodeMenuItem, ULONG_MAX);
                    PhInsertEMenuItem(menu, highlightReadMenuItem, ULONG_MAX);

                    if (context->HideWriteSection)
                        writableMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideExecuteSection)
                        executableMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideCodeSection)
                        codeMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideReadSection)
                        readMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HideParameters)
                        parametersMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->FilterNonWriteSections)
                        filterWriteMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightWriteSection)
                        highlightWriteMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightExecuteSection)
                        highlightExecuteMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightCodeSection)
                        highlightCodeMenuItem->Flags |= PH_EMENU_CHECKED;
                    if (context->HighlightReadSection)
                        highlightReadMenuItem->Flags |= PH_EMENU_CHECKED;

                    selectedItem = PhShowEMenu(
                        menu,
                        hwndDlg,
                        PH_EMENU_SHOW_LEFTRIGHT,
                        PH_ALIGN_LEFT | PH_ALIGN_TOP,
                        rect.left,
                        rect.bottom
                        );

                    if (selectedItem && selectedItem->Id)
                    {
                        PvSetOptionsSymbolsList(context, selectedItem->Id);
                        PvSaveSettingsSymbolsList(context);
                        PhApplyTreeNewFilters(&context->FilterSupport);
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
            case PSN_QUERYINITIALFOCUS:
                SetWindowLongPtr(hwndDlg, DWLP_MSGRESULT, (LONG_PTR)context->TreeNewHandle);
                return TRUE;
            }
        }
        break;
    case WM_PV_SEARCH_FINISHED:
        {
            if (context->UpdateTimerHandle)
            {
                // Wait for a running callback so it can't add nodes concurrently with the call below.
                RtlDeleteTimer(PvSymbolGetGlobalTimerQueue(), context->UpdateTimerHandle, INVALID_HANDLE_VALUE);
                context->UpdateTimerHandle = NULL;
            }

            PvAddPendingSymbolNodes(context);

            TreeNew_SetEmptyText(context->TreeNewHandle, &EmptySymbolsText, 0);

            TreeNew_NodesStructured(context->TreeNewHandle);
        }
        break;
    case WM_PV_SEARCH_SHOWMENU:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenuEvent = (PPH_TREENEW_CONTEXT_MENU)lParam;
            PPH_EMENU menu;
            PPH_EMENU_ITEM selectedItem;
            PPV_SYMBOL_NODE *symbolNodes = NULL;
            ULONG numberOfNodes = 0;

            if (!PvGetSelectedSymbolNodes(context, &symbolNodes, &numberOfNodes))
                break;

            if (numberOfNodes != 0)
            {
                menu = PhCreateEMenu();
                PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 1, L"Copy", NULL, NULL), ULONG_MAX);
                PhInsertCopyCellEMenuItem(menu, 1, context->TreeNewHandle, contextMenuEvent->Column);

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
                    BOOLEAN handled = FALSE;

                    handled = PhHandleCopyCellEMenuItem(selectedItem);

                    if (!handled && selectedItem->Id == 1)
                    {
                        PPH_STRING text;

                        text = PhGetTreeNewText(context->TreeNewHandle, 0);
                        PhSetClipboardString(context->TreeNewHandle, &text->sr);
                        PhDereferenceObject(text);
                    }
                }

                PhDestroyEMenu(menu);
            }
        }
        break;
    case WM_PV_SEARCH_NODESSTRUCTURED:
        {
            TreeNew_NodesStructured(context->TreeNewHandle);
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
            return (INT_PTR)PhGetStockBrush(DC_BRUSH);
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
    }

    return FALSE;
}

VOID PvPdbProperties(
    VOID
    )
{
    PPV_PROPCONTEXT propContext;

    if (!PhDoesFileExistWin32(PhGetString(PvFileName)))
    {
        PhShowStatus(NULL, L"Unable to load the pdb file", STATUS_FILE_NOT_AVAILABLE, 0);
        return;
    }

    if (propContext = PvCreatePropContext(PvFileName))
    {
        PPV_PROPPAGECONTEXT newPage;
        PV_CLR_PAGECONTEXT clrPageContext;
        PVOID pdbMetadataAddress;

        memset(&clrPageContext, 0, sizeof(PV_CLR_PAGECONTEXT));
        pdbMetadataAddress = NULL;

        newPage = PvCreatePropPageContext(
            MAKEINTRESOURCE(IDD_PESYMBOLS),
            PvpSymbolsDlgProc,
            NULL
            );
        PvAddPropPage(propContext, newPage);

        // CLR page for v1.0 PDBs which are CLR metadata images. (dmex)
        {
            HANDLE fileHandle;

            if (NT_SUCCESS(PhCreateFileWin32(
                &fileHandle,
                PhGetString(PvFileName),
                FILE_READ_ATTRIBUTES | FILE_READ_DATA | SYNCHRONIZE,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                )))
            {
                PVOID viewBase;
                SIZE_T size;

                if (NT_SUCCESS(PhMapViewOfEntireFile(
                    PhGetString(PvFileName),
                    fileHandle,
                    &viewBase,
                    &size
                    )))
                {
                    if (size > sizeof(ULONG) && RtlEqualMemory(viewBase, "BSJB", 4)) // BSJB signature 0x424a5342
                    {
                        pdbMetadataAddress = viewBase;
                        clrPageContext.PdbMetadataAddress = pdbMetadataAddress;

                        newPage = PvCreatePropPageContext(
                            MAKEINTRESOURCE(IDD_PECLR),
                            PvpPeClrDlgProc,
                            &clrPageContext
                            );
                        PvAddPropPage(propContext, newPage);
                    }
                    else
                    {
                        PhUnmapViewOfSection(NtCurrentProcess(), viewBase);
                    }
                }

                NtClose(fileHandle);
            }
        }

        PhModalPropertySheet(&propContext->PropSheetHeader);

        if (pdbMetadataAddress)
            PhUnmapViewOfSection(NtCurrentProcess(), pdbMetadataAddress);

        PhDereferenceObject(propContext);
    }
}
