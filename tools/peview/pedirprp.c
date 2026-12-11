/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2019-2026
 *
 */

#include <peview.h>
#include "colmgr.h"

#include "../thirdparty/ssdeep/fuzzy.h"
#include "../thirdparty/tlsh/tlsh_wrapper.h"

static PH_STRINGREF EmptyDirectoriesText = PH_STRINGREF_INIT(L"There are no directories to display.");
static PH_STRINGREF LoadingDirectoriesText = PH_STRINGREF_INIT(L"Loading directories from image...");

typedef enum _PV_DIRECTORY_TREE_COLUMN_ITEM
{
    PV_DIRECTORY_TREE_COLUMN_ITEM_INDEX,
    PV_DIRECTORY_TREE_COLUMN_ITEM_NAME,
    PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_START,
    PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_END,
    PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_START,
    PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_END,
    PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_SIZE,
    PV_DIRECTORY_TREE_COLUMN_ITEM_SLACK_SIZE,
    PV_DIRECTORY_TREE_COLUMN_ITEM_SECTION,
    PV_DIRECTORY_TREE_COLUMN_ITEM_HASH,
    PV_DIRECTORY_TREE_COLUMN_ITEM_ENTROPY,
    PV_DIRECTORY_TREE_COLUMN_ITEM_SSDEEP,
    PV_DIRECTORY_TREE_COLUMN_ITEM_TLSH,
    PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM
} PV_DIRECTORY_TREE_COLUMN_ITEM;

typedef struct _PV_DIRECTORY_NODE
{
    PH_TREENEW_NODE Node;

    ULONG64 UniqueId;

    PVOID RawStart;
    PVOID RawEnd;
    PVOID RvaStart;
    PVOID RvaEnd;
    ULONG RvaSize;
    ULONG64 SlackSize;
    FLOAT DirectoryEntropy;
    PPH_STRING UniqueIdString;
    PPH_STRING DirectoryNameString;
    PPH_STRING RawStartString;
    PPH_STRING RawEndString;
    PPH_STRING RvaStartString;
    PPH_STRING RvaEndString;
    PPH_STRING RvaSizeString;
    PPH_STRING SlackSizeString;
    PPH_STRING SectionNameString;
    PPH_STRING HashString;
    PPH_STRING EntropyString;
    PPH_STRING SsdeepString;
    PPH_STRING TlshString;

    PH_STRINGREF TextCache[PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM];
} PV_DIRECTORY_NODE, *PPV_DIRECTORY_NODE;

typedef struct _PV_DIRECTORY_CONTEXT
{
    HWND DialogHandle;
    HWND SearchHandle;
    HWND TreeNewHandle;
    HWND ParentWindowHandle;

    ULONG_PTR SearchMatchHandle;
    PPH_STRING TreeText;

    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;

    ULONG SearchResultsAddIndex;
    PPH_LIST SearchResults;
    PH_QUEUED_LOCK SearchResultsLock;

    PH_CM_MANAGER Cm;
    ULONG TreeNewSortColumn;
    PH_SORT_ORDER TreeNewSortOrder;
    PH_TN_FILTER_SUPPORT FilterSupport;
    PPH_HASHTABLE NodeHashtable;
    PPH_LIST NodeList;

    PH_RUNDOWN_PROTECT WorkerRundown;
} PV_DIRECTORY_CONTEXT, *PPV_DIRECTORY_CONTEXT;

BOOLEAN PvDirectoryNodeHashtableCompareFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    );

ULONG PvDirectoryNodeHashtableHashFunction(
    _In_ PVOID Entry
    );

VOID PvDestroyDirectoryNode(
    _In_ PPV_DIRECTORY_NODE Node
    );

VOID PvInitializeDirectoryTree(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ HWND ParentWindowHandle,
    _In_ HWND TreeNewHandle
    );

VOID PvDeleteDirectoryTree(
    _In_ PPV_DIRECTORY_CONTEXT Context
    );

VOID PvDirectoryAddTreeNode(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ PPV_DIRECTORY_NODE Entry
    );

BOOLEAN PvDirectoryTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    );

VOID PhLoadSettingsDirectoryList(
    _Inout_ PPV_DIRECTORY_CONTEXT Context
    );

VOID PhSaveSettingsDirectoryList(
    _Inout_ PPV_DIRECTORY_CONTEXT Context
    );

_Success_(return)
BOOLEAN PvGetSelectedDirectoryNodes(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _Out_ PPV_DIRECTORY_NODE **Nodes,
    _Out_ PULONG NumberOfNodes
    );

VOID PvAddPendingDirectoryNodes(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    ULONG i;
    BOOLEAN needsFullUpdate = FALSE;

    TreeNew_SetRedraw(Context->TreeNewHandle, FALSE);

    PhAcquireQueuedLockExclusive(&Context->SearchResultsLock);

    for (i = Context->SearchResultsAddIndex; i < Context->SearchResults->Count; i++)
    {
        PvDirectoryAddTreeNode(Context, Context->SearchResults->Items[i]);
        needsFullUpdate = TRUE;
    }
    Context->SearchResultsAddIndex = i;

    PhReleaseQueuedLockExclusive(&Context->SearchResultsLock);

    if (needsFullUpdate)
        TreeNew_NodesStructured(Context->TreeNewHandle);
    TreeNew_SetRedraw(Context->TreeNewHandle, TRUE);
}

VOID PvpPeEnumerateImageDataDirectory(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ ULONG Index,
    _In_ PWSTR Name
    )
{
    PPV_DIRECTORY_NODE directoryNode;
    ULONG directoryAddress = 0;
    ULONG directorySize = 0;
    PVOID imageDirectoryData = NULL;
    PIMAGE_DATA_DIRECTORY directory;
    PIMAGE_SECTION_HEADER directorySection = NULL;
    WCHAR value[PH_INT64_STR_LEN_1];

    directoryNode = PhAllocateZero(sizeof(PV_DIRECTORY_NODE));
    directoryNode->UniqueId = UInt32Add32To64(Index, 1);
    directoryNode->UniqueIdString = PhFormatUInt64(directoryNode->UniqueId, FALSE);
    directoryNode->DirectoryNameString = PhCreateString(Name);

    if (NT_SUCCESS(PhGetMappedImageDataDirectory(&PvMappedImage, Index, &directory)))
    {
        if (directory->VirtualAddress)
        {
            directoryAddress = directory->VirtualAddress;
        }

        if (directory->Size)
        {
            directorySize = directory->Size;
        }
    }

    if (directoryAddress && directorySize)
    {
        // The security directory is a special case using RAW instead of RVA (dmex)
        if (Index == IMAGE_DIRECTORY_ENTRY_SECURITY)
        {
            imageDirectoryData = PTR_ADD_OFFSET(PvMappedImage.ViewBase, directoryAddress);

            directoryNode->RawStart = UlongToPtr(directoryAddress);
            PhPrintPointer(value, directoryNode->RawStart);
            directoryNode->RawStartString = PhCreateString(value);

            directoryNode->RawEnd = PTR_ADD_OFFSET(directoryNode->RawStart, directorySize);
            //directoryNode->RawEnd = ALIGN_UP_POINTER_BY(PTR_ADD_OFFSET(directoryNode->RawStart, directorySize), PvMappedImage.NtHeaders->OptionalHeader.FileAlignment);
            PhPrintPointer(value, directoryNode->RawEnd);
            directoryNode->RawEndString = PhCreateString(value);

            if ((ULONG_PTR)directoryNode->RawEnd < PvMappedImage.ViewSize)
                directoryNode->SlackSize = PvMappedImage.ViewSize - (ULONG_PTR)directoryNode->RawEnd;
        }
        else
        {
            PhMappedImageRvaToSection(&PvMappedImage, directoryAddress, &directorySection);
            PhMappedImageRvaToVa(&PvMappedImage, directoryAddress, &imageDirectoryData);

            if (directorySection)
            {
                directoryNode->RawStart = PTR_ADD_OFFSET(UInt32Sub32To64(directoryAddress, directorySection->VirtualAddress), directorySection->PointerToRawData);
                PhPrintPointer(value, directoryNode->RawStart);
                directoryNode->RawStartString = PhCreateString(value);

                directoryNode->RawEnd = PTR_ADD_OFFSET(directoryNode->RawStart, directorySize);
                //directoryNode->RawEnd = ALIGN_UP_POINTER_BY(PTR_ADD_OFFSET(directoryNode->RawStart, directorySize), PvMappedImage.NtHeaders->OptionalHeader.FileAlignment);
                PhPrintPointer(value, directoryNode->RawEnd);
                directoryNode->RawEndString = PhCreateString(value);

                if (directorySection->SizeOfRawData)
                {
                    ULONG64 sectionRawEnd = UInt32Add32To64(directorySection->PointerToRawData, directorySection->SizeOfRawData);

                    if ((ULONG_PTR)directoryNode->RawEnd < sectionRawEnd)
                        directoryNode->SlackSize = sectionRawEnd - (ULONG_PTR)directoryNode->RawEnd;
                }
            }

            directoryNode->RvaStart = UlongToPtr(directoryAddress);
            PhPrintPointer(value, directoryNode->RvaStart);
            directoryNode->RvaStartString = PhCreateString(value);

            directoryNode->RvaEnd = (PVOID)(ULONG_PTR)UInt32Add32To64(directoryAddress, directorySize);
            PhPrintPointer(value, directoryNode->RvaEnd);
            directoryNode->RvaEndString = PhCreateString(value);
        }

        directoryNode->RvaSize = directorySize;
        directoryNode->RvaSizeString = PhFormatSize(directorySize, ULONG_MAX);
        directoryNode->SlackSizeString = PhFormatSize(directoryNode->SlackSize, ULONG_MAX);
    }

    if (directorySection)
    {
        ULONG sectionNameLength = 0;
        WCHAR sectionName[IMAGE_SIZEOF_SHORT_NAME + 1];

        if (NT_SUCCESS(PhGetMappedImageSectionName(directorySection, sectionName, RTL_NUMBER_OF(sectionName), &sectionNameLength)))
        {
            directoryNode->SectionNameString = PhCreateStringEx(sectionName, sectionNameLength * sizeof(WCHAR));
        }
    }

    if (imageDirectoryData && directorySize)
    {
        directoryNode->HashString = PvHashBuffer(imageDirectoryData, directorySize);

        __try
        {
            FLOAT imageDirectoryEntropy;

            if (PhCalculateEntropy(
                imageDirectoryData,
                directorySize,
                &imageDirectoryEntropy,
                NULL,
                NULL
                ))
            {
                directoryNode->DirectoryEntropy = imageDirectoryEntropy;
                directoryNode->EntropyString = PhFormatEntropy(imageDirectoryEntropy, 2, 0, 0, 0, 0);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            //directoryNode->EntropyString = PhGetNtMessage(GetExceptionCode());
            directoryNode->EntropyString = PhGetWin32Message(PhNtStatusToDosError(GetExceptionCode())); // WIN32_FROM_NTSTATUS
        }

        __try
        {
            char* ssdeepHashString = NULL;

            fuzzy_hash_buffer(
                imageDirectoryData,
                directorySize,
                &ssdeepHashString
                );

            if (ssdeepHashString)
            {
                directoryNode->SsdeepString = PhConvertUtf8ToUtf16(ssdeepHashString);
                free(ssdeepHashString);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            //directoryNode->SsdeepString = PhGetNtMessage(GetExceptionCode());
            directoryNode->SsdeepString = PhGetWin32Message(PhNtStatusToDosError(GetExceptionCode())); // WIN32_FROM_NTSTATUS
        }

        __try
        {
            char* tlshHashString = NULL;

            //
            // This can fail in TLSH library during finalization when
            // "buckets must be more than 50% non-zero" (see: tlsh_impl.cpp) (jxy-s)
            //
            PvGetTlshBufferHash(
                imageDirectoryData,
                directorySize,
                &tlshHashString
                );

            if (tlshHashString)
            {
                directoryNode->TlshString = PhConvertUtf8ToUtf16(tlshHashString);
                free(tlshHashString);
            }
        }
        __except (EXCEPTION_EXECUTE_HANDLER)
        {
            //sectionNode->TlshString = PhGetNtMessage(GetExceptionCode());
            directoryNode->TlshString = PhGetWin32Message(PhNtStatusToDosError(GetExceptionCode())); // WIN32_FROM_NTSTATUS
        }
    }

    PhAcquireQueuedLockExclusive(&Context->SearchResultsLock);
    PhAddItemList(Context->SearchResults, directoryNode);
    PhReleaseQueuedLockExclusive(&Context->SearchResultsLock);
}

NTSTATUS PvpPeDirectoryEnumerateThread(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    // for (ULONG i = 0; i < IMAGE_NUMBEROF_DIRECTORY_ENTRIES; i++)
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_EXPORT, L"Export");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_IMPORT, L"Import");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_RESOURCE, L"Resource");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_EXCEPTION, L"Exception");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_SECURITY, L"Security");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_BASERELOC, L"Base relocation");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_DEBUG, L"Debug");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_ARCHITECTURE, L"Architecture");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_GLOBALPTR, L"Global PTR");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_TLS, L"TLS");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_LOAD_CONFIG, L"Load configuration");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT, L"Bound imports");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_IAT, L"IAT");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT, L"Delay load imports");
    PvpPeEnumerateImageDataDirectory(Context, IMAGE_DIRECTORY_ENTRY_COM_DESCRIPTOR, L"CLR");
    PvpPeEnumerateImageDataDirectory(Context, 15, L"Reserved");

    PostMessage(Context->DialogHandle, WM_PV_SEARCH_FINISHED, 0, 0);
    PhReleaseRundownProtection(&Context->WorkerRundown);
    return STATUS_SUCCESS;
}

VOID NTAPI PvpPeDirectorySearchControl(
    _In_ ULONG_PTR MatchHandle,
    _In_opt_ PVOID Context
    )
{
    PPV_DIRECTORY_CONTEXT context = Context;

    assert(context);

    context->SearchMatchHandle = MatchHandle;

    if (!context->SearchMatchHandle)
    {
        //PhExpandAllNodes(TRUE);
        //PhDeselectAllNodes();
    }

    PhApplyTreeNewFilters(&context->FilterSupport);
}

INT_PTR CALLBACK PvPeDirectoryDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPV_DIRECTORY_CONTEXT context;

    if (uMsg == WM_INITDIALOG)
    {
        context = PhAllocateZero(sizeof(PV_DIRECTORY_CONTEXT));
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
            context->DialogHandle = hwndDlg;
            context->TreeNewHandle = GetDlgItem(hwndDlg, IDC_TREELIST);
            context->SearchHandle = GetDlgItem(hwndDlg, IDC_TREESEARCH);
            context->SearchResults = PhCreateList(1);

            PvCreateSearchControl(
                hwndDlg,
                context->SearchHandle,
                L"Search Directories (Ctrl+K)",
                PvpPeDirectorySearchControl,
                context
                );

            PvInitializeDirectoryTree(context, hwndDlg, context->TreeNewHandle);
            PhAddTreeNewFilter(&context->FilterSupport, PvDirectoryTreeFilterCallback, context);
            PhLoadSettingsDirectoryList(context);
            PvConfigTreeBorders(context->TreeNewHandle);

            TreeNew_SetEmptyText(context->TreeNewHandle, &LoadingDirectoriesText, 0);

            PhInitializeLayoutManager(&context->LayoutManager, hwndDlg);
            PhAddLayoutItem(&context->LayoutManager, context->SearchHandle, NULL, PH_ANCHOR_TOP | PH_ANCHOR_RIGHT);
            PhAddLayoutItem(&context->LayoutManager, context->TreeNewHandle, NULL, PH_ANCHOR_ALL);

            PhAcquireRundownProtection(&context->WorkerRundown);

            if (!NT_SUCCESS(PhCreateThread2(PvpPeDirectoryEnumerateThread, context)))
                PhReleaseRundownProtection(&context->WorkerRundown);

            PhInitializeWindowTheme(hwndDlg, PhEnableThemeSupport);
        }
        break;
    case WM_DESTROY:
        {
            // The worker only posts, so waiting here cannot deadlock.
            PhWaitForRundownProtection(&context->WorkerRundown);

            PhSaveSettingsDirectoryList(context);
            PvDeleteDirectoryTree(context);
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
            PvAddPendingDirectoryNodes(context);

            TreeNew_SetEmptyText(context->TreeNewHandle, &EmptyDirectoriesText, 0);

            TreeNew_NodesStructured(context->TreeNewHandle);
        }
        break;
    case WM_PV_SEARCH_SHOWMENU:
        {
            PPH_TREENEW_CONTEXT_MENU contextMenuEvent = (PPH_TREENEW_CONTEXT_MENU)lParam;
            PPH_EMENU menu;
            PPH_EMENU_ITEM selectedItem;
            PPV_DIRECTORY_NODE* directoryNodes = NULL;
            ULONG numberOfNodes = 0;

            if (!PvGetSelectedDirectoryNodes(context, &directoryNodes, &numberOfNodes))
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

VOID PhLoadSettingsDirectoryList(
    _Inout_ PPV_DIRECTORY_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhGetStringSetting(L"ImageDirectoryTreeListColumns");
    sortSettings = PhGetStringSetting(L"ImageDirectoryTreeListSort");
    //Context->Flags = PhGetIntegerSetting(L"ImageDirectoryTreeListFlags");

    PhCmLoadSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &settings->sr, &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PhSaveSettingsDirectoryList(
    _Inout_ PPV_DIRECTORY_CONTEXT Context
    )
{
    PPH_STRING settings;
    PPH_STRING sortSettings;

    settings = PhCmSaveSettingsEx(Context->TreeNewHandle, &Context->Cm, 0, &sortSettings);

    //PhSetIntegerSetting(L"ImageDirectoryTreeListFlags", Context->Flags);
    PhSetStringSetting2(L"ImageDirectoryTreeListColumns", &settings->sr);
    PhSetStringSetting2(L"ImageDirectoryTreeListSort", &sortSettings->sr);

    PhDereferenceObject(settings);
    PhDereferenceObject(sortSettings);
}

VOID PvDeleteDirectoryTree(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PvDestroyDirectoryNode(Context->NodeList->Items[i]);
    }

    PhDereferenceObject(Context->NodeHashtable);
    PhDereferenceObject(Context->NodeList);
}

struct _PH_TN_FILTER_SUPPORT* GetDirectoryListFilterSupport(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    return &Context->FilterSupport;
}

LONG PvDirectoryTreeNewPostSortFunction(
    _In_ LONG Result,
    _In_ PVOID Node1,
    _In_ PVOID Node2,
    _In_ PH_SORT_ORDER SortOrder
    )
{
    if (Result == 0)
        Result = uintptrcmp((ULONG_PTR)((PPV_DIRECTORY_NODE)Node1)->UniqueId, (ULONG_PTR)((PPV_DIRECTORY_NODE)Node2)->UniqueId);

    return PhModifySort(Result, SortOrder);
}

BOOLEAN PvDirectoryNodeHashtableCompareFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPV_DIRECTORY_NODE sectionNode1 = *(PPV_DIRECTORY_NODE*)Entry1;
    PPV_DIRECTORY_NODE sectionNode2 = *(PPV_DIRECTORY_NODE*)Entry2;

    return sectionNode1->UniqueId == sectionNode2->UniqueId;
}

ULONG PvDirectoryNodeHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    return PhHashInt64((ULONG_PTR)(*(PPV_DIRECTORY_NODE*)Entry)->UniqueId);
}

VOID PvDirectoryAddTreeNode(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ PPV_DIRECTORY_NODE Entry
    )
{
    PhInitializeTreeNewNode(&Entry->Node);

    memset(Entry->TextCache, 0, sizeof(PH_STRINGREF) * PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM);
    Entry->Node.TextCache = Entry->TextCache;
    Entry->Node.TextCacheSize = PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM;

    if (PhAddEntryHashtable(Context->NodeHashtable, &Entry)) // HACK
    {
        PhAddItemList(Context->NodeList, Entry);

        if (Context->FilterSupport.NodeList)
        {
            Entry->Node.Visible = PhApplyTreeNewFiltersToNode(&Context->FilterSupport, &Entry->Node);
        }
    }
}

PPV_DIRECTORY_NODE PvFindDirectoryNode(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ PPH_STRING Name
    )
{
    PV_DIRECTORY_NODE lookupSymbolNode;
    PPV_DIRECTORY_NODE lookupSymbolNodePtr = &lookupSymbolNode;
    PPV_DIRECTORY_NODE* threadNode;

    lookupSymbolNode.DirectoryNameString = Name;

    threadNode = (PPV_DIRECTORY_NODE*)PhFindEntryHashtable(
        Context->NodeHashtable,
        &lookupSymbolNodePtr
        );

    if (threadNode)
        return *threadNode;
    else
        return NULL;
}

VOID PvRemoveDirectoryNode(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ PPV_DIRECTORY_NODE Node
    )
{
    ULONG index;

    PhRemoveEntryHashtable(Context->NodeHashtable, &Node);

    if ((index = PhFindItemList(Context->NodeList, Node)) != ULONG_MAX)
        PhRemoveItemList(Context->NodeList, index);

    PvDestroyDirectoryNode(Node);
}

VOID PvDestroyDirectoryNode(
    _In_ PPV_DIRECTORY_NODE Node
    )
{
    //if (Node->UniqueIdString)
    //    PhDereferenceObject(Node->UniqueIdString);
    //if (Node->SectionNameString)
    //    PhDereferenceObject(Node->SectionNameString);
    //if (Node->RvaStartString)
    //    PhDereferenceObject(Node->RvaStartString);
    //if (Node->RvaEndString)
    //    PhDereferenceObject(Node->RvaEndString);
//if (Node->RvaSizeString)
//    PhDereferenceObject(Node->RvaSizeString);
//if (Node->SlackSizeString)
//    PhDereferenceObject(Node->SlackSizeString);
//if (Node->HashString)
//    PhDereferenceObject(Node->HashString);
    //if (Node->EntropyString)
    //    PhDereferenceObject(Node->EntropyString);
    //if (Node->SsdeepString)
    //    PhDereferenceObject(Node->SsdeepString);
    //if (Node->TlshString)
    //    PhDereferenceObject(Node->TlshString);

    PhFree(Node);
}

#define SORT_FUNCTION(Column) PvDirectoryTreeNewCompare##Column
#define BEGIN_SORT_FUNCTION(Column) static int __cdecl PvDirectoryTreeNewCompare##Column( \
    _In_ void *_context, \
    _In_ const void *_elem1, \
    _In_ const void *_elem2 \
    ) \
{ \
    PPV_DIRECTORY_NODE node1 = *(PPV_DIRECTORY_NODE *)_elem1; \
    PPV_DIRECTORY_NODE node2 = *(PPV_DIRECTORY_NODE *)_elem2; \
    int sortResult = 0;

#define END_SORT_FUNCTION \
    if (sortResult == 0) \
        sortResult = uintptrcmp((ULONG_PTR)node1->UniqueId, (ULONG_PTR)node2->UniqueId); \
    \
    return PhModifySort(sortResult, ((PPV_DIRECTORY_CONTEXT)_context)->TreeNewSortOrder); \
}

BEGIN_SORT_FUNCTION(Index)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->UniqueId, (ULONG_PTR)node2->UniqueId);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Name)
{
    sortResult = PhCompareStringWithNull(node1->DirectoryNameString, node2->DirectoryNameString, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RawStart)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->RawStart, (ULONG_PTR)node2->RawStart);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RawEnd)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->RawEnd, (ULONG_PTR)node2->RawEnd);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RvaStart)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->RvaStart, (ULONG_PTR)node2->RvaStart);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RvaEnd)
{
    sortResult = uintptrcmp((ULONG_PTR)node1->RvaEnd, (ULONG_PTR)node2->RvaEnd);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(RvaSize)
{
    sortResult = uintcmp(node1->RvaSize, node2->RvaSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(SlackSize)
{
    sortResult = uint64cmp(node1->SlackSize, node2->SlackSize);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Section)
{
    sortResult = PhCompareStringWithNull(node1->SectionNameString, node2->SectionNameString, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Hash)
{
    sortResult = PhCompareStringWithNull(node1->HashString, node2->HashString, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Entropy)
{
    sortResult = doublecmp(node1->DirectoryEntropy, node2->DirectoryEntropy);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Ssdeep)
{
    sortResult = PhCompareStringWithNull(node1->SsdeepString, node2->SsdeepString, FALSE);
}
END_SORT_FUNCTION

BEGIN_SORT_FUNCTION(Tlsh)
{
    sortResult = PhCompareStringWithNull(node1->TlshString, node2->TlshString, FALSE);
}
END_SORT_FUNCTION

BOOLEAN NTAPI PvDirectoryTreeNewCallback(
    _In_ HWND hwnd,
    _In_ PH_TREENEW_MESSAGE Message,
    _In_opt_ PVOID Parameter1,
    _In_opt_ PVOID Parameter2,
    _In_opt_ PVOID Context
    )
{
    PPV_DIRECTORY_CONTEXT context = Context;
    PPV_DIRECTORY_NODE node;

    if (!context)
        return FALSE;

    switch (Message)
    {
    case TreeNewGetChildren:
        {
            PPH_TREENEW_GET_CHILDREN getChildren = Parameter1;

            if (!getChildren)
                break;

            node = (PPV_DIRECTORY_NODE)getChildren->Node;

            if (!getChildren->Node)
            {
                static CONST _CoreCrtSecureSearchSortCompareFunction sortFunctions[] =
                {
                    SORT_FUNCTION(Index),
                    SORT_FUNCTION(Name),
                    SORT_FUNCTION(RawStart),
                    SORT_FUNCTION(RawEnd),
                    SORT_FUNCTION(RvaStart),
                    SORT_FUNCTION(RvaEnd),
                    SORT_FUNCTION(RvaSize),
                    SORT_FUNCTION(SlackSize),
                    SORT_FUNCTION(Section),
                    SORT_FUNCTION(Hash),
                    SORT_FUNCTION(Entropy),
                    SORT_FUNCTION(Ssdeep),
                    SORT_FUNCTION(Tlsh),
                };
                _CoreCrtSecureSearchSortCompareFunction sortFunction;

                static_assert(RTL_NUMBER_OF(sortFunctions) == PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM, "SortFunctions must equal maximum.");

                if (context->TreeNewSortColumn < PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM)
                    sortFunction = sortFunctions[context->TreeNewSortColumn];
                else
                    sortFunction = NULL;

                if (sortFunction)
                {
                    qsort_s(context->NodeList->Items, context->NodeList->Count, sizeof(PVOID), sortFunction, context);
                }

                getChildren->Children = (PPH_TREENEW_NODE *)context->NodeList->Items;
                getChildren->NumberOfChildren = context->NodeList->Count;
            }
        }
        return TRUE;
    case TreeNewIsLeaf:
        {
            PPH_TREENEW_IS_LEAF isLeaf = (PPH_TREENEW_IS_LEAF)Parameter1;

            if (!isLeaf)
                break;

            node = (PPV_DIRECTORY_NODE)isLeaf->Node;

            isLeaf->IsLeaf = TRUE;
        }
        return TRUE;
    case TreeNewGetCellText:
        {
            PPH_TREENEW_GET_CELL_TEXT getCellText = (PPH_TREENEW_GET_CELL_TEXT)Parameter1;

            if (!getCellText)
                break;

            node = (PPV_DIRECTORY_NODE)getCellText->Node;

            switch (getCellText->Id)
            {
            case PV_DIRECTORY_TREE_COLUMN_ITEM_INDEX:
                getCellText->Text = PhGetStringRef(node->UniqueIdString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_NAME:
                getCellText->Text = PhGetStringRef(node->DirectoryNameString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_START:
                getCellText->Text = PhGetStringRef(node->RawStartString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_END:
                getCellText->Text = PhGetStringRef(node->RawEndString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_START:
                getCellText->Text = PhGetStringRef(node->RvaStartString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_END:
                getCellText->Text = PhGetStringRef(node->RvaEndString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_SIZE:
                getCellText->Text = PhGetStringRef(node->RvaSizeString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_SLACK_SIZE:
                getCellText->Text = PhGetStringRef(node->SlackSizeString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_SECTION:
                getCellText->Text = PhGetStringRef(node->SectionNameString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_HASH:
                getCellText->Text = PhGetStringRef(node->HashString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_ENTROPY:
                getCellText->Text = PhGetStringRef(node->EntropyString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_SSDEEP:
                getCellText->Text = PhGetStringRef(node->SsdeepString);
                break;
            case PV_DIRECTORY_TREE_COLUMN_ITEM_TLSH:
                getCellText->Text = PhGetStringRef(node->TlshString);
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

            if (!getNodeColor)
                break;

            node = (PPV_DIRECTORY_NODE)getNodeColor->Node;

            //if (!node)
            //    NOTHING; // Dummy
            //else if (node->Characteristics & IMAGE_SCN_MEM_WRITE)
            //    getNodeColor->BackColor = RGB(0xf0, 0xa0, 0xa0);
            //else if (node->Characteristics & IMAGE_SCN_MEM_EXECUTE)
            //    getNodeColor->BackColor = RGB(0xff, 0x93, 0x14);
            //else if (node->Characteristics & IMAGE_SCN_CNT_CODE)
            //    getNodeColor->BackColor = RGB(0xe0, 0xf0, 0xe0);
            //else if (node->Characteristics & IMAGE_SCN_MEM_READ)
            //    getNodeColor->BackColor = RGB(0xc0, 0xf0, 0xc0);

            getNodeColor->Flags = TN_CACHE | TN_AUTO_FORECOLOR;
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
            data.DefaultSortOrder = AscendingSortOrder;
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

VOID PvDirectoryClearTree(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
        PvDestroyDirectoryNode(Context->NodeList->Items[i]);

    PhClearHashtable(Context->NodeHashtable);
    PhClearList(Context->NodeList);
}

PPV_DIRECTORY_NODE PvGetSelectedDirectoryNode(
    _In_ PPV_DIRECTORY_CONTEXT Context
    )
{
    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_DIRECTORY_NODE node = Context->NodeList->Items[i];

        if (node->Node.Selected)
            return node;
    }

    return NULL;
}

_Success_(return)
BOOLEAN PvGetSelectedDirectoryNodes(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _Out_ PPV_DIRECTORY_NODE **Nodes,
    _Out_ PULONG NumberOfNodes
    )
{
    PPH_LIST list = PhCreateList(2);

    for (ULONG i = 0; i < Context->NodeList->Count; i++)
    {
        PPV_DIRECTORY_NODE node = (PPV_DIRECTORY_NODE)Context->NodeList->Items[i];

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

VOID PvInitializeDirectoryTree(
    _In_ PPV_DIRECTORY_CONTEXT Context,
    _In_ HWND ParentWindowHandle,
    _In_ HWND TreeNewHandle
    )
{
    Context->NodeHashtable = PhCreateHashtable(
        sizeof(PPV_DIRECTORY_NODE),
        PvDirectoryNodeHashtableCompareFunction,
        PvDirectoryNodeHashtableHashFunction,
        100
        );
    Context->NodeList = PhCreateList(100);

    Context->ParentWindowHandle = ParentWindowHandle;
    Context->TreeNewHandle = TreeNewHandle;
    PhSetControlTheme(TreeNewHandle, L"explorer");

    TreeNew_SetCallback(TreeNewHandle, PvDirectoryTreeNewCallback, Context);
    TreeNew_SetRedraw(TreeNewHandle, FALSE);

    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_INDEX, TRUE, L"#", 40, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_INDEX, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_NAME, TRUE, L"Name", 130, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_NAME, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_START, TRUE, L"RAW (start)", 100, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_START, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_END, TRUE, L"RAW (end)", 100, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_RAW_END, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_START, TRUE, L"RVA (start)", 100, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_START, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_END, TRUE, L"RVA (end)", 100, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_END, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_SIZE, TRUE, L"Size", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_RVA_SIZE, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_SLACK_SIZE, TRUE, L"Slack space", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_SLACK_SIZE, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_SECTION, TRUE, L"Section", 100, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_SECTION, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_HASH, TRUE, L"Hash", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_HASH, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_ENTROPY, TRUE, L"Entropy", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_ENTROPY, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_SSDEEP, TRUE, L"SSDEEP", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_SSDEEP, 0, 0);
    PhAddTreeNewColumnEx2(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_TLSH, TRUE, L"TLSH", 80, PH_ALIGN_LEFT, PV_DIRECTORY_TREE_COLUMN_ITEM_TLSH, 0, 0);

    TreeNew_SetRowHeight(Context->TreeNewHandle, PvpGetTreeNewRowHeight(Context->TreeNewHandle));

    TreeNew_SetRedraw(TreeNewHandle, TRUE);
    TreeNew_SetSort(TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_INDEX, AscendingSortOrder);

    PhCmInitializeManager(&Context->Cm, TreeNewHandle, PV_DIRECTORY_TREE_COLUMN_ITEM_MAXIMUM, PvDirectoryTreeNewPostSortFunction);

    PhInitializeTreeNewFilterSupport(&Context->FilterSupport, TreeNewHandle, Context->NodeList);
}

static BOOLEAN PvDirectoryTreeFilterMatch(
    _In_ PPH_TREENEW_NODE Node,
    _In_ PVOID Context
    )
{
    PPV_DIRECTORY_CONTEXT context = Context;
    PPV_DIRECTORY_NODE node = (PPV_DIRECTORY_NODE)Node;

    if (!PhIsNullOrEmptyString(node->UniqueIdString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->UniqueIdString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->DirectoryNameString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->DirectoryNameString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->RvaStartString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->RvaStartString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->RvaEndString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->RvaEndString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->RvaSizeString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->RvaSizeString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->SlackSizeString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->SlackSizeString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->SectionNameString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->SectionNameString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->HashString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->HashString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->EntropyString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->EntropyString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->SsdeepString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->SsdeepString->sr))
            return TRUE;
    }

    if (!PhIsNullOrEmptyString(node->TlshString))
    {
        if (PvSearchControlMatch(context->SearchMatchHandle, &node->TlshString->sr))
            return TRUE;
    }

    return FALSE;
}

BOOLEAN PvDirectoryTreeFilterCallback(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    )
{
    PPV_DIRECTORY_CONTEXT context = Context;

    if (!context->SearchMatchHandle)
        return TRUE;

    return PvSearchControlMatchResult(context->SearchMatchHandle, PvDirectoryTreeFilterMatch(Node, context));
}
