/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2015
 *     dmex    2017-2026
 *
 */

#include <phapp.h>
#include <memlist.h>

#include <emenu.h>

#include <extmgri.h>
#include <memprv.h>
#include <settings.h>
#include <phsettings.h>

VOID PhpClearMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    );

VOID PhpRebuildMemoryRootNodeList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    );

VOID PhpDestroyMemoryNode(
    _In_ PPH_MEMORY_NODE MemoryNode
    );

_Function_class_(PH_CM_POST_SORT_FUNCTION)
LONG PhpMemoryTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    );

BOOLEAN NTAPI PhpMemoryTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

VOID PhInitializeMemoryList(
    _In_ HWND ParentWindowHandle,
    _In_ HWND TreeNewHandle,
    _Out_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    BOOLEAN enableMonospaceFont = !!PhGetIntegerSetting(SETTING_ENABLE_MONOSPACE_FONT);

    memset(Context, 0, sizeof(PH_MEMORY_LIST_CONTEXT));
    Context->AllocationBaseNodeList = PhCreateList(100);
    Context->RegionNodeList = PhCreateList(400);
    Context->RootNodeList = PhCreateList(100);
    Context->ParentWindowHandle = ParentWindowHandle;
    Context->TreeNewHandle = TreeNewHandle;

    PhSetControlTheme(TreeNewHandle, L"explorer");
    TreeNew_SetRedraw(TreeNewHandle, FALSE);
    TreeNew_SetCallback(TreeNewHandle, PhpMemoryTreeNewCallback, Context);

    // Default columns
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_BASEADDRESS, TRUE, L"Base address", 120, PH_ALIGN_LEFT | (enableMonospaceFont ? PH_ALIGN_MONOSPACE_FONT : 0), -2, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_TYPE, TRUE, L"Type", 90, PH_ALIGN_LEFT, 0, 0);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_SIZE, TRUE, L"Size", 80, PH_ALIGN_RIGHT, 1, DT_RIGHT, TRUE);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_PROTECTION, TRUE, L"Protection", 60, PH_ALIGN_LEFT, 2, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_USE, TRUE, L"Use", 200, PH_ALIGN_LEFT, 3, 0);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_TOTALWS, TRUE, L"Total WS", 80, PH_ALIGN_RIGHT, 4, DT_RIGHT, TRUE);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_PRIVATEWS, TRUE, L"Private WS", 80, PH_ALIGN_RIGHT, 5, DT_RIGHT, TRUE);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_SHAREABLEWS, TRUE, L"Shareable WS", 80, PH_ALIGN_RIGHT, 6, DT_RIGHT, TRUE);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_SHAREDWS, TRUE, L"Shared WS", 80, PH_ALIGN_RIGHT, 7, DT_RIGHT, TRUE);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_LOCKEDWS, TRUE, L"Locked WS", 80, PH_ALIGN_RIGHT, 8, DT_RIGHT, TRUE);
    // Customizable columns
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_COMMITTED, FALSE, L"Committed", 80, PH_ALIGN_RIGHT, ULONG_MAX, DT_RIGHT, TRUE);
    PhAddTreeNewColumnEx(TreeNewHandle, PHMMTLC_PRIVATE, FALSE, L"Private", 80, PH_ALIGN_RIGHT, ULONG_MAX, DT_RIGHT, TRUE);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_SIGNING_LEVEL, FALSE, L"Signing level", 80, PH_ALIGN_LEFT, ULONG_MAX, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_ORIGINAL_PROTECTION, FALSE, L"Original protection", 80, PH_ALIGN_LEFT, ULONG_MAX, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_ORIGINAL_PAGES, FALSE, L"Original pages", 80, PH_ALIGN_LEFT, ULONG_MAX, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_MODIFIED_PAGES, TRUE, L"Modified pages", 90, PH_ALIGN_LEFT, ULONG_MAX, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_REGIONTYPE, FALSE, L"Region type", 80, PH_ALIGN_LEFT, ULONG_MAX, 0);
    PhAddTreeNewColumn(TreeNewHandle, PHMMTLC_PRIORITY, FALSE, L"Priority", 80, PH_ALIGN_LEFT, ULONG_MAX, 0);

    PhCmInitializeManager(&Context->Cm, TreeNewHandle, PHMMTLC_MAXIMUM, PhpMemoryTreeNewPostSortFunction);
    PhInitializeTreeNewFilterSupport(&Context->AllocationTreeFilterSupport, TreeNewHandle, Context->AllocationBaseNodeList);
    PhInitializeTreeNewFilterSupport(&Context->TreeFilterSupport, TreeNewHandle, Context->RegionNodeList);

    TreeNew_SetTriState(TreeNewHandle, TRUE);
    TreeNew_SetRedraw(TreeNewHandle, TRUE);
}

VOID PhpClearMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG i;

    for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
        PhpDestroyMemoryNode(Context->AllocationBaseNodeList->Items[i]);
    for (i = 0; i < Context->RegionNodeList->Count; i++)
        PhpDestroyMemoryNode(Context->RegionNodeList->Items[i]);

    PhClearList(Context->AllocationBaseNodeList);
    PhClearList(Context->RegionNodeList);
    PhClearList(Context->RootNodeList);
}

VOID PhDeleteMemoryList(
    _In_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    PhDeleteTreeNewFilterSupport(&Context->AllocationTreeFilterSupport);
    PhDeleteTreeNewFilterSupport(&Context->TreeFilterSupport);
    PhCmDeleteManager(&Context->Cm);

    PhpClearMemoryList(Context);

    PhDereferenceObject(Context->AllocationBaseNodeList);
    PhDereferenceObject(Context->RegionNodeList);
    PhDereferenceObject(Context->RootNodeList);
}

VOID PhLoadSettingsMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG flags;
    PPH_STRING settings;
    PPH_STRING sortSettings;

    flags = PhGetIntegerSetting(SETTING_MEMORY_LIST_FLAGS);
    settings = PhGetStringSetting(SETTING_MEMORY_TREE_LIST_COLUMNS);
    sortSettings = PhGetStringSetting(SETTING_MEMORY_TREE_LIST_SORT);

    Context->Flags = flags;

    PhCmLoadSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &settings->sr, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSaveSettingsMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhCmSaveSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &sortSettings);

    PhSetIntegerSetting(SETTING_MEMORY_LIST_FLAGS, Context->Flags);
    PhSetStringSetting2(SETTING_MEMORY_TREE_LIST_COLUMNS, &settings->sr);
    PhSetStringSetting2(SETTING_MEMORY_TREE_LIST_SORT, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSetOptionsMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ ULONG Options
    )
{
    switch (Options)
    {
    case PH_MEMORY_FLAGS_FREE_OPTION:
        Context->HideFreeRegions = !Context->HideFreeRegions;
        break;
    case PH_MEMORY_FLAGS_RESERVED_OPTION:
        Context->HideReservedRegions = !Context->HideReservedRegions;
        break;
    case PH_MEMORY_FLAGS_PRIVATE_OPTION:
        Context->HighlightPrivatePages = !Context->HighlightPrivatePages;
        break;
    case PH_MEMORY_FLAGS_SYSTEM_OPTION:
        Context->HighlightSystemPages = !Context->HighlightSystemPages;
        break;
    case PH_MEMORY_FLAGS_CFG_OPTION:
        Context->HighlightCfgPages = !Context->HighlightCfgPages;
        break;
    case PH_MEMORY_FLAGS_EXECUTE_OPTION:
        Context->HighlightExecutePages = !Context->HighlightExecutePages;
        break;
    case PH_MEMORY_FLAGS_MODIFIED_OPTION:
        Context->HighlightModifiedPages = !Context->HighlightModifiedPages;
        break;
    case PH_MEMORY_FLAGS_GUARD_OPTION:
        Context->HideGuardRegions = !Context->HideGuardRegions;
        break;
    case PH_MEMORY_FLAGS_ZERO_PAD_ADDRESSES:
        Context->ZeroPadAddresses = !Context->ZeroPadAddresses;
        break;
    }
}

VOID PhpDestroyMemoryNode(
    _In_ PPH_MEMORY_NODE MemoryNode
    )
{
    PhEmCallObjectOperation(EmMemoryNodeType, MemoryNode, EmObjectDelete);

    if (MemoryNode->SizeText)
        PhDereferenceObject(MemoryNode->SizeText);
    if (MemoryNode->UseText)
        PhDereferenceObject(MemoryNode->UseText);
    if (MemoryNode->TotalWsText)
        PhDereferenceObject(MemoryNode->TotalWsText);
    if (MemoryNode->PrivateWsText)
        PhDereferenceObject(MemoryNode->PrivateWsText);
    if (MemoryNode->ShareableWsText)
        PhDereferenceObject(MemoryNode->ShareableWsText);
    if (MemoryNode->SharedWsText)
        PhDereferenceObject(MemoryNode->SharedWsText);
    if (MemoryNode->LockedWsText)
        PhDereferenceObject(MemoryNode->LockedWsText);
    if (MemoryNode->CommittedText)
        PhDereferenceObject(MemoryNode->CommittedText);
    if (MemoryNode->PrivateText)
        PhDereferenceObject(MemoryNode->PrivateText);
    if (MemoryNode->ModifiedPagesText)
        PhDereferenceObject(MemoryNode->ModifiedPagesText);
    if (MemoryNode->RegionTypeText)
        PhDereferenceObject(MemoryNode->RegionTypeText);
    if (MemoryNode->PriorityText)
        PhDereferenceObject(MemoryNode->PriorityText);
    if (MemoryNode->Children)
        PhDereferenceObject(MemoryNode->Children);

    PhDereferenceObject(MemoryNode->MemoryItem);

    PhFree(MemoryNode);
}

PPH_MEMORY_NODE PhpAddAllocationBaseNode(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ PVOID AllocationBase
    )
{
    PPH_MEMORY_NODE memoryNode;
    PPH_MEMORY_ITEM memoryItem;

    memoryNode = PhAllocate(PhEmGetObjectSize(EmMemoryNodeType, sizeof(PH_MEMORY_NODE)));
    memset(memoryNode, 0, sizeof(PH_MEMORY_NODE));
    PhInitializeTreeNewNode(&memoryNode->Node);
    memoryNode->Node.Expanded = FALSE;

    memoryNode->IsAllocationBase = TRUE;
    memoryItem = PhCreateMemoryItem();
    memoryNode->MemoryItem = memoryItem;
    memoryItem->BaseAddress = AllocationBase;
    memoryItem->AllocationBase = AllocationBase;

    if (Context->ZeroPadAddresses)
        PhPrintPointerPadZeros(memoryItem->BaseAddressString, memoryItem->BaseAddress);
    else
        PhPrintPointer(memoryItem->BaseAddressString, memoryItem->BaseAddress);

    memoryNode->Children = PhCreateList(1);

    memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
    memoryNode->Node.TextCache = memoryNode->TextCache;
    memoryNode->Node.TextCacheSize = PHMMTLC_MAXIMUM;

    PhAddItemList(Context->AllocationBaseNodeList, memoryNode);

    if (Context->AllocationTreeFilterSupport.FilterList)
        memoryNode->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->AllocationTreeFilterSupport, &memoryNode->Node);

    PhEmCallObjectOperation(EmMemoryNodeType, memoryNode, EmObjectCreate);

    return memoryNode;
}

PPH_MEMORY_NODE PhpAddRegionNode(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ PPH_MEMORY_ITEM MemoryItem
    )
{
    PPH_MEMORY_NODE memoryNode;

    memoryNode = PhAllocate(PhEmGetObjectSize(EmMemoryNodeType, sizeof(PH_MEMORY_NODE)));
    memset(memoryNode, 0, sizeof(PH_MEMORY_NODE));
    PhInitializeTreeNewNode(&memoryNode->Node);

    memoryNode->IsAllocationBase = FALSE;
    memoryNode->MemoryItem = MemoryItem;
    PhReferenceObject(MemoryItem);

    memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
    memoryNode->Node.TextCache = memoryNode->TextCache;
    memoryNode->Node.TextCacheSize = PHMMTLC_MAXIMUM;

    PhAddItemList(Context->RegionNodeList, memoryNode);

    if (Context->TreeFilterSupport.FilterList)
        memoryNode->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->TreeFilterSupport, &memoryNode->Node);

    PhEmCallObjectOperation(EmMemoryNodeType, memoryNode, EmObjectCreate);

    return memoryNode;
}

VOID PhpCopyMemoryRegionTypeInfo(
    _In_ PPH_MEMORY_ITEM Source,
    _Inout_ PPH_MEMORY_ITEM Destination
    )
{
    if (Destination->RegionType == CustomRegion)
        PhClearReference(&Destination->u.Custom.Text);
    else if (Destination->RegionType == MappedFileRegion)
        PhClearReference(&Destination->u.MappedFile.FileName);

    Destination->RegionTypeEx = Source->RegionTypeEx;
    Destination->RegionType = Source->RegionType;
    Destination->u = Source->u;

    if (Destination->RegionType == CustomRegion)
        PhReferenceObject(Destination->u.Custom.Text);
    else if (Destination->RegionType == MappedFileRegion)
        PhReferenceObject(Destination->u.MappedFile.FileName);
}

VOID PhpRebuildMemoryRootNodeList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG i;

    PhClearList(Context->RootNodeList);

    for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
    {
        PPH_MEMORY_NODE allocationBaseNode = Context->AllocationBaseNodeList->Items[i];

        // An allocation base with a single region is displayed as that region, since the region
        // node carries the complete information set (use, priority, region type, signing level)
        // while the synthetic allocation base node does not.

        if (allocationBaseNode->Children->Count == 1)
            PhAddItemList(Context->RootNodeList, allocationBaseNode->Children->Items[0]);
        else
            PhAddItemList(Context->RootNodeList, allocationBaseNode);
    }
}

VOID PhReplaceMemoryList(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_opt_ PPH_MEMORY_ITEM_LIST List
    )
{
    PLIST_ENTRY listEntry;
    PPH_MEMORY_NODE allocationBaseNode = NULL;

    PhpClearMemoryList(Context);

    if (!List)
    {
        TreeNew_NodesStructured(Context->TreeNewHandle);
        return;
    }

    for (listEntry = List->ListHead.Flink; listEntry != &List->ListHead; listEntry = listEntry->Flink)
    {
        PPH_MEMORY_ITEM memoryItem = CONTAINING_RECORD(listEntry, PH_MEMORY_ITEM, ListEntry);
        PPH_MEMORY_NODE memoryNode;

        if (memoryItem->AllocationBaseItem == memoryItem)
            allocationBaseNode = PhpAddAllocationBaseNode(Context, memoryItem->AllocationBase);

        memoryNode = PhpAddRegionNode(Context, memoryItem);

        if (Context->HideFreeRegions && (memoryItem->State & MEM_FREE))
            memoryNode->Node.Visible = FALSE;
        if (Context->HideGuardRegions && (memoryItem->Protect & PAGE_GUARD))
            memoryNode->Node.Visible = FALSE;

        if (allocationBaseNode && memoryItem->AllocationBase == allocationBaseNode->MemoryItem->BaseAddress)
        {
            memoryNode->Parent = allocationBaseNode;
            PhAddItemList(allocationBaseNode->Children, memoryNode);

            // Aggregate various statistics.
            allocationBaseNode->MemoryItem->RegionSize += memoryItem->RegionSize;
            allocationBaseNode->MemoryItem->CommittedSize += memoryItem->CommittedSize;
            allocationBaseNode->MemoryItem->PrivateSize += memoryItem->PrivateSize;
            allocationBaseNode->MemoryItem->TotalWorkingSetPages += memoryItem->TotalWorkingSetPages;
            allocationBaseNode->MemoryItem->PrivateWorkingSetPages += memoryItem->PrivateWorkingSetPages;
            allocationBaseNode->MemoryItem->SharedWorkingSetPages += memoryItem->SharedWorkingSetPages;
            allocationBaseNode->MemoryItem->ShareableWorkingSetPages += memoryItem->ShareableWorkingSetPages;
            allocationBaseNode->MemoryItem->LockedWorkingSetPages += memoryItem->LockedWorkingSetPages;
            allocationBaseNode->MemoryItem->ModifiedWorkingSetPages += memoryItem->ModifiedWorkingSetPages;
            allocationBaseNode->MemoryItem->SharedOriginalPages += memoryItem->SharedOriginalPages;

            if (memoryItem->AllocationBaseItem == memoryItem)
            {
                allocationBaseNode->MemoryItem->Protect = memoryItem->AllocationProtect;
                allocationBaseNode->MemoryItem->State = memoryItem->State;
                allocationBaseNode->MemoryItem->Type = memoryItem->Type;

                PhGetMemoryProtectionString(allocationBaseNode->MemoryItem->Protect, allocationBaseNode->ProtectionText);
                //PhGetMemoryProtectionString(allocationBaseNode->MemoryItem->AllocationProtect, allocationBaseNode->OriginalProtectionText);

                if (memoryItem->RegionType != CustomRegion || memoryItem->u.Custom.PropertyOfAllocationBase)
                    PhpCopyMemoryRegionTypeInfo(memoryItem, allocationBaseNode->MemoryItem);

                if (Context->HideFreeRegions && (allocationBaseNode->MemoryItem->State & MEM_FREE))
                    allocationBaseNode->Node.Visible = FALSE;
                if (Context->HideGuardRegions && (allocationBaseNode->MemoryItem->Protect & PAGE_GUARD))
                    allocationBaseNode->Node.Visible = FALSE;
            }
            else
            {
                if (memoryItem->RegionType == UnknownRegion)
                    PhpCopyMemoryRegionTypeInfo(allocationBaseNode->MemoryItem, memoryItem);
            }
        }

        PhGetMemoryProtectionString(memoryItem->Protect, memoryNode->ProtectionText);
        PhGetMemoryProtectionString(memoryItem->AllocationProtect, memoryNode->OriginalProtectionText);
    }

    PhpRebuildMemoryRootNodeList(Context);

    PhApplyTreeNewFilters(&Context->AllocationTreeFilterSupport);
    PhApplyTreeNewFilters(&Context->TreeFilterSupport);
}

VOID PhRemoveMemoryNode(
    _Inout_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ PPH_MEMORY_ITEM_LIST List,
    _In_ PPH_MEMORY_NODE MemoryNode
    )
{
    ULONG index;

    // Remove from list and cleanup.

    PhRemoveElementAvlTree(&List->Set, &MemoryNode->MemoryItem->Links);
    RemoveEntryList(&MemoryNode->MemoryItem->ListEntry);

    if ((index = PhFindItemList(Context->RegionNodeList, MemoryNode)) != ULONG_MAX)
        PhRemoveItemList(Context->RegionNodeList, index);

    if (MemoryNode->Parent)
    {
        PPH_MEMORY_NODE allocationBaseNode = MemoryNode->Parent;

        if ((index = PhFindItemList(allocationBaseNode->Children, MemoryNode)) != ULONG_MAX)
            PhRemoveItemList(allocationBaseNode->Children, index);

        // The allocation base node is synthetic, so destroy it once its last region is gone.

        if (allocationBaseNode->Children->Count == 0)
        {
            if ((index = PhFindItemList(Context->AllocationBaseNodeList, allocationBaseNode)) != ULONG_MAX)
                PhRemoveItemList(Context->AllocationBaseNodeList, index);

            PhpDestroyMemoryNode(allocationBaseNode);
        }
    }

    PhpRebuildMemoryRootNodeList(Context);

    PhpDestroyMemoryNode(MemoryNode);

    TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhUpdateMemoryNode(
    _In_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ PPH_MEMORY_NODE MemoryNode
    )
{
    PhGetMemoryProtectionString(MemoryNode->MemoryItem->Protect, MemoryNode->ProtectionText);
    PhGetMemoryProtectionString(MemoryNode->MemoryItem->AllocationProtect, MemoryNode->OriginalProtectionText);
    memset(MemoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
    TreeNew_InvalidateNode(Context->TreeNewHandle, &MemoryNode->Node);
}

VOID PhInvalidateAllMemoryNodes(
    _In_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG i;

    for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
    {
        PPH_MEMORY_NODE memoryNode = Context->AllocationBaseNodeList->Items[i];

        memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
        TreeNew_InvalidateNode(Context->TreeNewHandle, &memoryNode->Node);
    }

    for (i = 0; i < Context->RegionNodeList->Count; i++)
    {
        PPH_MEMORY_NODE memoryNode = Context->RegionNodeList->Items[i];

        memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
        TreeNew_InvalidateNode(Context->TreeNewHandle, &memoryNode->Node);
    }

    TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhInvalidateAllMemoryBaseAddressNodes(
    _In_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG i;

    for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
    {
        PPH_MEMORY_NODE memoryNode = Context->AllocationBaseNodeList->Items[i];

        if (Context->ZeroPadAddresses)
            PhPrintPointerPadZeros(memoryNode->MemoryItem->BaseAddressString, memoryNode->MemoryItem->BaseAddress);
        else
            PhPrintPointer(memoryNode->MemoryItem->BaseAddressString, memoryNode->MemoryItem->BaseAddress);

        memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
        TreeNew_InvalidateNode(Context->TreeNewHandle, &memoryNode->Node);
    }

    for (i = 0; i < Context->RegionNodeList->Count; i++)
    {
        PPH_MEMORY_NODE memoryNode = Context->RegionNodeList->Items[i];

        if (Context->ZeroPadAddresses)
            PhPrintPointerPadZeros(memoryNode->MemoryItem->BaseAddressString, memoryNode->MemoryItem->BaseAddress);
        else
            PhPrintPointer(memoryNode->MemoryItem->BaseAddressString, memoryNode->MemoryItem->BaseAddress);

        memset(memoryNode->TextCache, 0, sizeof(PH_STRINGREF) * PHMMTLC_MAXIMUM);
        TreeNew_InvalidateNode(Context->TreeNewHandle, &memoryNode->Node);
    }

    if (Context->TreeNewSortOrder != NoSortOrder)
        TreeNew_NodesStructured(Context->TreeNewHandle);
}

VOID PhExpandAllMemoryNodes(
    _In_ PPH_MEMORY_LIST_CONTEXT Context,
    _In_ BOOLEAN Expand
    )
{
    ULONG i;
    BOOLEAN needsRestructure = FALSE;

    for (i = 0; i < Context->RootNodeList->Count; i++)
    {
        PPH_MEMORY_NODE node = Context->RootNodeList->Items[i];

        if (!node->Children || node->Children->Count == 0)
            continue;

        if (node->Node.Expanded != Expand)
        {
            node->Node.Expanded = Expand;
            needsRestructure = TRUE;
        }
    }

    if (needsRestructure)
        TreeNew_NodesStructured(Context->TreeNewHandle);
}

extern PCWSTR PhGetProcessHeapClassText(
    _In_ ULONG HeapClass
    );

PPH_STRING NTAPI PhGetMemoryRegionUseText(
    _In_ PPH_MEMORY_ITEM MemoryItem
    )
{
    PH_MEMORY_REGION_TYPE type = MemoryItem->RegionType;

    switch (type)
    {
    case UnknownRegion:
        return NULL;
    case CustomRegion:
        PhReferenceObject(MemoryItem->u.Custom.Text);
        return MemoryItem->u.Custom.Text;
    case UnusableRegion:
        return NULL;
    case MappedFileRegion:
        PhReferenceObject(MemoryItem->u.MappedFile.FileName);
        return MemoryItem->u.MappedFile.FileName;
    case UserSharedDataRegion:
        return PhCreateString(L"USER_SHARED_DATA");
    case HypervisorSharedDataRegion:
        return PhCreateString(L"HYPERVISOR_SHARED_DATA");
    case PebRegion:
    case Peb32Region:
        return PhFormatString(L"PEB%s", type == Peb32Region ? L" 32-bit" : L"");
    case TebRegion:
    case Teb32Region:
        return PhFormatString(L"TEB%s (thread %lu)",
            type == Teb32Region ? L" 32-bit" : L"", HandleToUlong(MemoryItem->u.Teb.ThreadId));
    case StackRegion:
    case Stack32Region:
        return PhFormatString(L"Stack%s (thread %lu)",
            type == Stack32Region ? L" 32-bit" : L"", HandleToUlong(MemoryItem->u.Stack.ThreadId));
    case HeapRegion:
    case Heap32Region:
        return PhFormatString(L"%s%s (ID %lu)",
            MemoryItem->u.Heap.ClassValid ? PhGetProcessHeapClassText(MemoryItem->u.Heap.Class) : L"Heap",
            type == Heap32Region ? L" 32-bit" : L"", (ULONG)MemoryItem->u.Heap.Index + 1);
    case HeapSegmentRegion:
    case HeapSegment32Region:
        return PhFormatString(L"%s Segment%s (ID %lu)",
            MemoryItem->u.HeapSegment.HeapItem->u.Heap.ClassValid ? PhGetProcessHeapClassText(MemoryItem->u.HeapSegment.HeapItem->u.Heap.Class) : L"Heap",
            type == HeapSegment32Region ? L" 32-bit" : L"", (ULONG)MemoryItem->u.HeapSegment.HeapItem->u.Heap.Index + 1);
    case CfgBitmapRegion:
    case CfgBitmap32Region:
        return PhFormatString(L"CFG Bitmap%s",
            type == CfgBitmap32Region ? L" 32-bit" : L"");
    case ApiSetMapRegion:
        return PhFormatString(L"ApiSetMap");
    case ReadOnlySharedMemoryRegion:
        return PhFormatString(L"CSR shared memory");
    case CodePageDataRegion:
        return PhFormatString(L"CodePage data");
    case GdiSharedHandleTableRegion:
        return PhFormatString(L"GDI shared handle table");
    case ShimDataRegion:
        return PhFormatString(L"Shim data");
    case ActivationContextDataRegion:
        switch (MemoryItem->u.ActivationContextData.Type)
        {
        case ProcessActivationContext:
            return PhFormatString(L"Process activation context data");
        case SystemActivationContext:
            return PhFormatString(L"System activation context data");
        default:
            return PhFormatString(L"Activation context data");
        }
    case WerRegistrationDataRegion:
        return PhFormatString(L"WER registration data");
    case SiloSharedDataRegion:
        return PhFormatString(L"Silo shared data");
    case TelemetryCoverageRegion:
        return PhFormatString(L"Telemetry coverage map");
    case ProcessParametersRegion:
        return PhFormatString(L"USER_PROCESS_PARAMETERS");
    case LeapSecondDataRegion:
        return PhFormatString(L"LEAP_SECOND_DATA");
    case DesktopHeapRegion:
        return PhFormatString(L"Desktop heap");
    case ShadowStackRegion:
        return PhFormatString(L"Shadow stack (thread %lu)", HandleToUlong(MemoryItem->u.ShadowStack.ThreadId));
    default:
        return NULL;
    }
}

VOID PhpUpdateMemoryNodeUseText(
    _Inout_ PPH_MEMORY_NODE MemoryNode
    )
{
    if (!MemoryNode->UseText)
        MemoryNode->UseText = PhGetMemoryRegionUseText(MemoryNode->MemoryItem);
}

VOID PhpUpdateMemoryRegionTypeExText(
    _Inout_ PPH_MEMORY_NODE MemoryNode
    )
{
    if (MemoryNode->IsAllocationBase)
        return;

    if (!MemoryNode->RegionTypeText)
        MemoryNode->RegionTypeText = PhGetMemoryRegionTypeExString(MemoryNode->MemoryItem);
}

PPH_STRING PhpFormatSizeIfNonZero(
    _In_ ULONG64 Size
    )
{
    if (Size != 0)
        return PhFormatSize(Size, ULONG_MAX);
    else
        return NULL;
}

#define SORT_FUNCTION(Column) PhpMemoryTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PhpMemoryTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPH_MEMORY_NODE node1 = *(PPH_MEMORY_NODE *)_elem1; \
    PPH_MEMORY_NODE node2 = *(PPH_MEMORY_NODE *)_elem2; \
    PPH_MEMORY_ITEM memoryItem1 = node1->MemoryItem; \
    PPH_MEMORY_ITEM memoryItem2 = node2->MemoryItem; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
        sortResult = uintptrcmp((ULONG_PTR)memoryItem1->BaseAddress, (ULONG_PTR)memoryItem2->BaseAddress); \
    \
    return PhModifySort(sortResult, ((PPH_MEMORY_LIST_CONTEXT)_context)->TreeNewSortOrder); \
}

_Function_class_(PH_CM_POST_SORT_FUNCTION)
LONG PhpMemoryTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    )
{
    if (Result == 0)
        Result = uintptrcmp((ULONG_PTR)((PPH_MEMORY_NODE)Node1)->MemoryItem->BaseAddress, (ULONG_PTR)((PPH_MEMORY_NODE)Node2)->MemoryItem->BaseAddress);

    return PhModifySort(Result, SortOrder);
}

BEGIN_SORT_FUNCTION(BaseAddress)
{
    sortResult = uintptrcmp((ULONG_PTR)memoryItem1->BaseAddress, (ULONG_PTR)memoryItem2->BaseAddress);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Type)
{
    sortResult = uintcmp(memoryItem1->Type | memoryItem1->State, memoryItem2->Type | memoryItem2->State);

    if (sortResult == 0)
        sortResult = intcmp(memoryItem1->RegionType, memoryItem2->RegionType);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Size)
{
    sortResult = uintptrcmp(memoryItem1->RegionSize, memoryItem2->RegionSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Protection)
{
    sortResult = PhCompareStringZ(node1->ProtectionText, node2->ProtectionText, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Use)
{
    PhpUpdateMemoryNodeUseText(node1);
    PhpUpdateMemoryNodeUseText(node2);
    sortResult = PhCompareStringWithNull(node1->UseText, node2->UseText, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(TotalWs)
{
    sortResult = uintptrcmp(memoryItem1->TotalWorkingSetPages, memoryItem2->TotalWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(PrivateWs)
{
    sortResult = uintptrcmp(memoryItem1->PrivateWorkingSetPages, memoryItem2->PrivateWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(ShareableWs)
{
    sortResult = uintptrcmp(memoryItem1->ShareableWorkingSetPages, memoryItem2->ShareableWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(SharedWs)
{
    sortResult = uintptrcmp(memoryItem1->SharedWorkingSetPages, memoryItem2->SharedWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(LockedWs)
{
    sortResult = uintptrcmp(memoryItem1->LockedWorkingSetPages, memoryItem2->LockedWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Committed)
{
    sortResult = uintptrcmp(memoryItem1->CommittedSize, memoryItem2->CommittedSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Private)
{
    sortResult = uintptrcmp(memoryItem1->PrivateSize, memoryItem2->PrivateSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(SigningLevel)
{
    sortResult = shortcmp(
        memoryItem1->RegionType == MappedFileRegion && memoryItem1->u.MappedFile.SigningLevelValid ? memoryItem1->u.MappedFile.SigningLevel : -1,
        memoryItem2->RegionType == MappedFileRegion && memoryItem2->u.MappedFile.SigningLevelValid ? memoryItem2->u.MappedFile.SigningLevel : -1
        );
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(OriginalProtection)
{
    sortResult = PhCompareStringZ(node1->OriginalProtectionText, node2->OriginalProtectionText, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(OriginalPages)
{
    // Only resident pages are classified, so compare against the classified page count.
    SIZE_T pages1 = memoryItem1->SharedOriginalPages + memoryItem1->ModifiedWorkingSetPages;
    SIZE_T pages2 = memoryItem2->SharedOriginalPages + memoryItem2->ModifiedWorkingSetPages;
    DOUBLE modified1 = (memoryItem1->SharedOriginalPages && pages1) ? ((DOUBLE)memoryItem1->SharedOriginalPages * 100.0 / (DOUBLE)pages1) : 0.0;
    DOUBLE modified2 = (memoryItem2->SharedOriginalPages && pages2) ? ((DOUBLE)memoryItem2->SharedOriginalPages * 100.0 / (DOUBLE)pages2) : 0.0;

    sortResult = doublecmp(modified1, modified2);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(ModifiedPages)
{
    sortResult = uintptrcmp(memoryItem1->ModifiedWorkingSetPages, memoryItem2->ModifiedWorkingSetPages);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RegionType)
{
    PhpUpdateMemoryRegionTypeExText(node1);
    PhpUpdateMemoryRegionTypeExText(node2);
    sortResult = PhCompareStringWithNull(node1->RegionTypeText, node2->RegionTypeText, TRUE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Priority)
{
    sortResult = uintptrcmp(memoryItem1->Priority, memoryItem2->Priority);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PhpMemoryTreeNewCallback(
    _In_ HWND WindowHandle,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PPH_MEMORY_LIST_CONTEXT context = Context;
    PPH_MEMORY_NODE node;

    if (PhCmForwardMessage(WindowHandle, Message, Parameter1, Parameter2, &context->Cm))
        return TRUE;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;
            node = (PPH_MEMORY_NODE)getChildren->Node;

            if (context->TreeNewSortOrder == NoSortOrder)
            {
                if (!node)
                {
                    getChildren->Children = (PPH_TREENEW_NODE *)context->RootNodeList->Items;
                    getChildren->NumberOfChildren = context->RootNodeList->Count;
                }
                else
                {
                    getChildren->Children = (PPH_TREENEW_NODE *)node->Children->Items;
                    getChildren->NumberOfChildren = node->Children->Count;
                }
            }
            else
            {
                if (!node)
                {
                    static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
                    {
                        SORT_FUNCTION(BaseAddress),
                        SORT_FUNCTION(Type),
                        SORT_FUNCTION(Size),
                        SORT_FUNCTION(Protection),
                        SORT_FUNCTION(Use),
                        SORT_FUNCTION(TotalWs),
                        SORT_FUNCTION(PrivateWs),
                        SORT_FUNCTION(ShareableWs),
                        SORT_FUNCTION(SharedWs),
                        SORT_FUNCTION(LockedWs),
                        SORT_FUNCTION(Committed),
                        SORT_FUNCTION(Private),
                        SORT_FUNCTION(SigningLevel),
                        SORT_FUNCTION(OriginalProtection),
                        SORT_FUNCTION(OriginalPages),
                        SORT_FUNCTION(ModifiedPages),
                        SORT_FUNCTION(RegionType),
                        SORT_FUNCTION(Priority),
                    };
                    _CoreCrtSecureSearchSortCompareFunction sortFunction;

                    static_assert(RTL_NUMBER_OF(sortFunctions) == PHMMTLC_MAXIMUM, "SortFunctions must equal maximum.");

                    if (!PhCmForwardSort(
                        (PPH_TREENEW_NODE *)context->RegionNodeList->Items,
                        context->RegionNodeList->Count,
                        context->TreeNewSortColumn,
                        context->TreeNewSortOrder,
                        &context->Cm
                        ))
                    {
                        if (context->TreeNewSortColumn < PHMMTLC_MAXIMUM)
                            sortFunction = sortFunctions[context->TreeNewSortColumn];
                        else
                            sortFunction = NULL;
                    }
                    else
                    {
                        sortFunction = NULL;
                    }

                    if (sortFunction)
                    {
                        qsort_s(context->RegionNodeList->Items, context->RegionNodeList->Count, sizeof(PVOID), sortFunction, context);
                    }

                    getChildren->Children = (PPH_TREENEW_NODE *)context->RegionNodeList->Items;
                    getChildren->NumberOfChildren = context->RegionNodeList->Count;
                }
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = Parameter1;
            node = (PPH_MEMORY_NODE)isLeaf->Node;

            if (context->TreeNewSortOrder == NoSortOrder)
                isLeaf->IsLeaf = !node->Children || node->Children->Count == 0;
            else
                isLeaf->IsLeaf = TRUE;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = Parameter1;
            PPH_MEMORY_ITEM memoryItem;

            node = (PPH_MEMORY_NODE)getCellText->Node;
            memoryItem = node->MemoryItem;

            switch (getCellText->Id)
            {
            case PHMMTLC_BASEADDRESS:
                PhInitializeStringRefLongHint(&getCellText->Text, memoryItem->BaseAddressString);
                break;
            case PHMMTLC_TYPE:
                {
                    if (FlagOn(memoryItem->State, MEM_FREE))
                    {
                        if (memoryItem->RegionType == UnusableRegion)
                            PhInitializeStringRef(&getCellText->Text, L"Free (Unusable)");
                        else
                            PhInitializeStringRef(&getCellText->Text, L"Free");
                    }
                    else if (node->IsAllocationBase)
                    {
                        PCPH_STRINGREF string;

                        if (string = PhGetMemoryTypeString(memoryItem->Type))
                        {
                            getCellText->Text.Length = string->Length;
                            getCellText->Text.Buffer = string->Buffer;
                        }
                        else
                        {
                            PhInitializeEmptyStringRef(&getCellText->Text);
                        }
                    }
                    else
                    {
                        PH_FORMAT format[3];
                        SIZE_T returnLength;

                        PhInitFormatSR(&format[0], *PhGetMemoryTypeString(memoryItem->Type));
                        PhInitFormatS(&format[1], L": ");
                        PhInitFormatSR(&format[2], *PhGetMemoryStateString(memoryItem->State));

                        if (PhFormatToBuffer(format, 3, node->TypeText, sizeof(node->TypeText), &returnLength))
                        {
                            getCellText->Text.Buffer = node->TypeText;
                            getCellText->Text.Length = returnLength - sizeof(UNICODE_NULL);
                        }
                    }
                }
                break;
            case PHMMTLC_SIZE:
                {
                    PhMoveReference(&node->SizeText, PhFormatSize(memoryItem->RegionSize, ULONG_MAX));
                    getCellText->Text = PhGetStringRef(node->SizeText);
                }
                break;
            case PHMMTLC_PROTECTION:
                {
                    if (node->ProtectionText[0] != UNICODE_NULL)
                        PhInitializeStringRefLongHint(&getCellText->Text, node->ProtectionText);
                }
                break;
            case PHMMTLC_USE:
                {
                    PhpUpdateMemoryNodeUseText(node);
                    getCellText->Text = PhGetStringRef(node->UseText);
                }
                break;
            case PHMMTLC_TOTALWS:
                {
                    PhMoveReference(&node->TotalWsText, PhpFormatSizeIfNonZero((ULONG64)memoryItem->TotalWorkingSetPages * PAGE_SIZE));
                    getCellText->Text = PhGetStringRef(node->TotalWsText);
                }
                break;
            case PHMMTLC_PRIVATEWS:
                {
                    PhMoveReference(&node->PrivateWsText, PhpFormatSizeIfNonZero((ULONG64)memoryItem->PrivateWorkingSetPages * PAGE_SIZE));
                    getCellText->Text = PhGetStringRef(node->PrivateWsText);
                }
                break;
            case PHMMTLC_SHAREABLEWS:
                {
                    PhMoveReference(&node->ShareableWsText, PhpFormatSizeIfNonZero((ULONG64)memoryItem->ShareableWorkingSetPages * PAGE_SIZE));
                    getCellText->Text = PhGetStringRef(node->ShareableWsText);
                }
                break;
            case PHMMTLC_SHAREDWS:
                {
                    PhMoveReference(&node->SharedWsText, PhpFormatSizeIfNonZero((ULONG64)memoryItem->SharedWorkingSetPages * PAGE_SIZE));
                    getCellText->Text = PhGetStringRef(node->SharedWsText);
                }
                break;
            case PHMMTLC_LOCKEDWS:
                {
                    PhMoveReference(&node->LockedWsText, PhpFormatSizeIfNonZero((ULONG64)memoryItem->LockedWorkingSetPages * PAGE_SIZE));
                    getCellText->Text = PhGetStringRef(node->LockedWsText);
                }
                break;
            case PHMMTLC_COMMITTED:
                {
                    PhMoveReference(&node->CommittedText, PhpFormatSizeIfNonZero(memoryItem->CommittedSize));
                    getCellText->Text = PhGetStringRef(node->CommittedText);
                }
                break;
            case PHMMTLC_PRIVATE:
                {
                    PhMoveReference(&node->PrivateText, PhpFormatSizeIfNonZero(memoryItem->PrivateSize));
                    getCellText->Text = PhGetStringRef(node->PrivateText);
                }
                break;
            case PHMMTLC_SIGNING_LEVEL:
                {
                    if (memoryItem->RegionType == MappedFileRegion && memoryItem->u.MappedFile.SigningLevelValid)
                    {
                        PCPH_STRINGREF string;

                        if (string = PhGetSigningLevelString(memoryItem->u.MappedFile.SigningLevel))
                        {
                            getCellText->Text.Length = string->Length;
                            getCellText->Text.Buffer = string->Buffer;
                        }
                    }
                }
                break;
            case PHMMTLC_ORIGINAL_PROTECTION:
                {
                    if (node->OriginalProtectionText[0] != UNICODE_NULL)
                        PhInitializeStringRefLongHint(&getCellText->Text, node->OriginalProtectionText);
                }
                break;
            case PHMMTLC_ORIGINAL_PAGES:
                {
                    if (node->IsAllocationBase)
                        break;

                    // SharedOriginal is only valid for resident pages, so the percentage is
                    // relative to the resident pages of the region, not the region size.
                    if (memoryItem->State & MEM_COMMIT && (memoryItem->Type & (MEM_MAPPED | MEM_IMAGE)) &&
                        (memoryItem->SharedOriginalPages || memoryItem->ModifiedWorkingSetPages))
                    {
                        SIZE_T count = memoryItem->SharedOriginalPages;
                        SIZE_T modified = memoryItem->ModifiedWorkingSetPages;
                        SIZE_T pages = count + modified;
                        PH_FORMAT format[4];

                        PhInitFormatFD(&format[0], count ? ((DOUBLE)count * 100.0 / (DOUBLE)pages) : 0.0, 2);

                        if (modified)
                        {
                            PhInitFormatS(&format[1], L"% (");
                            PhInitFormatI64U(&format[2], modified);
                            PhInitFormatS(&format[3], L")");
                            PhMoveReference(&node->OriginalPagesText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                        }
                        else
                        {
                            PhInitFormatS(&format[1], L"%");
                            PhMoveReference(&node->OriginalPagesText, PhFormat(format, 2, 0));
                        }

                        getCellText->Text = PhGetStringRef(node->OriginalPagesText);
                    }
                }
                break;
            case PHMMTLC_MODIFIED_PAGES:
                {
                    SIZE_T committedPages;

                    if (node->IsAllocationBase)
                        break;

                    committedPages = memoryItem->CommittedSize / PAGE_SIZE;

                    if ((memoryItem->State & MEM_COMMIT) &&
                        (memoryItem->Type & (MEM_MAPPED | MEM_IMAGE)) && committedPages)
                    {
                        PH_FORMAT format[4];

                        PhInitFormatFD(&format[0], (DOUBLE)memoryItem->ModifiedWorkingSetPages * 100.0 / (DOUBLE)committedPages, 2);
                        PhInitFormatS(&format[1], L"% (");
                        PhInitFormatI64U(&format[2], memoryItem->ModifiedWorkingSetPages);
                        PhInitFormatS(&format[3], L")");
                        PhMoveReference(&node->ModifiedPagesText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                        getCellText->Text = PhGetStringRef(node->ModifiedPagesText);
                    }
                }
                break;
            case PHMMTLC_REGIONTYPE:
                {
                    PhpUpdateMemoryRegionTypeExText(node);
                    getCellText->Text = PhGetStringRef(node->RegionTypeText);
                }
                break;
            case PHMMTLC_PRIORITY:
                {
                    if (memoryItem->Priority != 0)
                    {
                        PH_FORMAT format[4];

                        PhInitFormatSR(&format[0], *PhGetMemoryPagePriorityString((ULONG)memoryItem->Priority));
                        PhInitFormatS(&format[1], L" (");
                        PhInitFormatU(&format[2], (ULONG)memoryItem->Priority);
                        PhInitFormatS(&format[3], L")");

                        PhMoveReference(&node->PriorityText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                        getCellText->Text = PhGetStringRef(node->PriorityText);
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
            PPH_TREENEW_GET_NODE_COLOR getNodeColor = Parameter1;
            PPH_MEMORY_ITEM memoryItem;

            node = (PPH_MEMORY_NODE)getNodeColor->Node;
            memoryItem = node->MemoryItem;

            if (!memoryItem)
                NOTHING;
            else if (
                context->HighlightExecutePages && (
                memoryItem->Protect & PAGE_EXECUTE ||
                memoryItem->Protect & PAGE_EXECUTE_READ ||
                memoryItem->Protect & PAGE_EXECUTE_READWRITE ||
                memoryItem->Protect & PAGE_EXECUTE_WRITECOPY
                ))
            {
                getNodeColor->BackColor = PhCsColorMemoryExecutePages;
            }
            else if (
                context->HighlightCfgPages && (
                memoryItem->RegionType == CfgBitmapRegion ||
                memoryItem->RegionType == CfgBitmap32Region
                ))
            {
                getNodeColor->BackColor = PhCsColorMemoryCfgPages;
            }
            else if (
                context->HighlightSystemPages && (
                memoryItem->Type & SEC_IMAGE
                ))
            {
                getNodeColor->BackColor = PhCsColorMemorySystemPages;
            }
            else if (
                context->HighlightModifiedPages &&
                (memoryItem->Type & (MEM_MAPPED | MEM_IMAGE)) &&
                memoryItem->ModifiedWorkingSetPages
                )
            {
                getNodeColor->BackColor = PhCsColorMemoryModifiedPages;
            }
            else if (context->HighlightPrivatePages && memoryItem->Type & MEM_PRIVATE)
            {
                getNodeColor->BackColor = PhCsColorMemoryPrivatePages;
            }
            //else if (
            //    memoryItem->RegionType == StackRegion || memoryItem->RegionType == Stack32Region ||
            //    memoryItem->RegionType == HeapRegion || memoryItem->RegionType == Heap32Region ||
            //    memoryItem->RegionType == HeapSegmentRegion || memoryItem->RegionType == HeapSegment32Region
            //    ((memoryItem->Protect & PAGE_EXECUTE_WRITECOPY || memoryItem->Protect & PAGE_EXECUTE_READWRITE ||
            //    memoryItem->Protect & PAGE_READWRITE) && !(memoryItem->Type & SEC_IMAGE))
            //    )
            //{
            //    getNodeColor->BackColor = PhCsColorElevatedProcesses;
            //}
            //else if (memoryItem->Type & SEC_IMAGE)
            //    getNodeColor->BackColor = PhCsColorImmersiveProcesses;

            getNodeColor->Flags = TN_AUTO_FORECOLOR;
        }
        return TRUE;
    case TreeNewSortChanged:
        {
            PPH_TREENEW_SORT_CHANGED_EVENT sorting = Parameter1;

            context->TreeNewSortColumn = sorting->SortColumn;
            context->TreeNewSortOrder = sorting->SortOrder;

            // Force a rebuild to sort the items.
            TreeNew_NodesStructured(WindowHandle);
        }
        return TRUE;
    case TreeNewKeyDown:
        {
            PPH_TREENEW_KEY_EVENT keyEvent = Parameter1;

            switch (keyEvent->VirtualKey)
            {
            case 'C':
                if (PhGetKeyState(VK_CONTROL))
                    SendMessage(context->ParentWindowHandle, WM_COMMAND, ID_MEMORY_COPY, 0);
                break;
            case VK_RETURN:
                SendMessage(context->ParentWindowHandle, WM_COMMAND, ID_MEMORY_READWRITEMEMORY, 0);
                break;
            case VK_F5:
                SendMessage(context->ParentWindowHandle, WM_COMMAND, IDC_REFRESH, 0);
                break;
            }
        }
        return TRUE;
    case TreeNewHeaderRightClick:
        {
            PH_TN_COLUMN_MENU_DATA data;

            data.TreeNewHandle = WindowHandle;
            data.MouseEvent = Parameter1;
            data.DefaultSortColumn = 0;
            data.DefaultSortOrder = NoSortOrder;
            PhInitializeTreeNewColumnMenuEx(&data, PH_TN_COLUMN_MENU_SHOW_RESET_SORT);

            data.Selection = PhShowEMenu(data.Menu, WindowHandle, PH_EMENU_SHOW_LEFTRIGHT,
                PH_ALIGN_LEFT | PH_ALIGN_TOP, data.MouseEvent->ScreenLocation.x, data.MouseEvent->ScreenLocation.y);
            PhHandleTreeNewColumnMenu(&data);
            PhDeleteTreeNewColumnMenu(&data);
        }
        return TRUE;
    case TreeNewLeftDoubleClick:
        {
            PPH_TREENEW_MOUSE_EVENT mouseEvent = Parameter1;
            node = (PPH_MEMORY_NODE)mouseEvent->Node;

            if (node && node->IsAllocationBase)
                TreeNew_SetNodeExpanded(WindowHandle, node, !node->Node.Expanded);
            else
                SendMessage(context->ParentWindowHandle, WM_COMMAND, ID_MEMORY_READWRITEMEMORY, 0);
        }
        return TRUE;
    case TreeNewContextMenu:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenu = Parameter1;

            SendMessage(context->ParentWindowHandle, WM_COMMAND, ID_SHOWCONTEXTMENU, (LPARAM)contextMenu);
        }
        return TRUE;
    case TreeNewGetDialogCode:
        {
            PULONG code = Parameter2;

            if (PtrToUlong(Parameter1) == VK_RETURN)
            {
                *code = DLGC_WANTMESSAGE;
                return TRUE;
            }
        }
        return FALSE;
    }

    return FALSE;
}

PPH_MEMORY_NODE PhGetSelectedMemoryNode(
    _In_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    ULONG i;

    if (Context->TreeNewSortOrder == NoSortOrder)
    {
        for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
        {
            PPH_MEMORY_NODE node = Context->AllocationBaseNodeList->Items[i];

            if (node->Node.Selected)
                return node;
        }
    }

    for (i = 0; i < Context->RegionNodeList->Count; i++)
    {
        PPH_MEMORY_NODE node = Context->RegionNodeList->Items[i];

        if (node->Node.Selected)
            return node;
    }

    return NULL;
}

VOID PhGetSelectedMemoryNodes(
    _In_ PPH_MEMORY_LIST_CONTEXT Context,
    _Out_ PPH_MEMORY_NODE **MemoryNodes,
    _Out_ PULONG NumberOfMemoryNodes
    )
{
    PH_ARRAY array;
    ULONG i;

    PhInitializeArray(&array, sizeof(PVOID), 2);

    if (Context->TreeNewSortOrder == NoSortOrder)
    {
        for (i = 0; i < Context->AllocationBaseNodeList->Count; i++)
        {
            PPH_MEMORY_NODE node = Context->AllocationBaseNodeList->Items[i];

            if (node->Node.Selected)
                PhAddItemArray(&array, &node);
        }
    }

    for (i = 0; i < Context->RegionNodeList->Count; i++)
    {
        PPH_MEMORY_NODE node = Context->RegionNodeList->Items[i];

        if (node->Node.Selected)
            PhAddItemArray(&array, &node);
    }

    *NumberOfMemoryNodes = (ULONG)PhFinalArrayCount(&array);
    *MemoryNodes = PhFinalArrayItems(&array);
}

VOID PhDeselectAllMemoryNodes(
    _In_ PPH_MEMORY_LIST_CONTEXT Context
    )
{
    TreeNew_DeselectRange(Context->TreeNewHandle, 0, -1);
}
