/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2011
 *     dmex    2017-2026
 *
 */

#ifndef PEVIEW_H
#define PEVIEW_H

#include <ph.h>
#include <cpysave.h>
#include <emenu.h>
#include <guisup.h>
#include <mapimg.h>
#include <mapldr.h>
#include <hexedit.h>
#include <prsht.h>
#include <prpsh.h>
#include <graphscroll.h>
#include <treehdr.h>
#include <treenew.h>
#include <secedit.h>
#include <settings.h>
#include <symprv.h>
#include <kphcomms.h>
#include <kphuser.h>
#include <hndlinfo.h>
#include <searchbox.h>

#include <shlobj.h>
#include <wintrust.h>

#include "colmgr.h"
#include "pvtheme.h"

#include "..\resource.h"

EXTERN_C PPH_STRING PvFileName;
EXTERN_C LARGE_INTEGER PvFileLastAccessTime;
EXTERN_C PH_MAPPED_IMAGE PvMappedImage;
EXTERN_C PIMAGE_COR20_HEADER PvImageCor20Header;
EXTERN_C PPH_SYMBOL_PROVIDER PvSymbolProvider;
EXTERN_C HICON PvImageSmallIcon;
EXTERN_C HICON PvImageLargeIcon;
EXTERN_C PH_IMAGE_VERSION_INFO PvImageVersionInfo;

// start

BOOLEAN PvShowStartPage(
    _In_ LONG ShowCommand
    );

EXTERN_C VOID PvStartPageFinishLoading(
    VOID
    );

BOOLEAN PvSelectFile(
    _In_ HWND WindowHandle
    );

VOID PvAddRecentFile(
    _In_ PPH_STRING FileName
    );

FORCEINLINE PCWSTR PvpGetStringOrNa(
    _In_ PPH_STRING String
    )
{
    return PhGetStringOrDefault(String, L"N/A");
}

FORCEINLINE LONG PvpGetTreeNewRowHeight(
    _In_ HWND WindowHandle
    )
{
    LONG rowHeight;

    rowHeight = (LONG)PhGetIntegerSetting(L"TreeListCustomRowSize");

    if (rowHeight)
    {
        if (rowHeight < 15)
            rowHeight = 15;

        return rowHeight;
    }

    // Unset means "control default", which is shorter than the listview pages. Match
    // them instead so a treenew page and a listview page line up. (dmex)
    return PhScaleToDisplay(PV_LISTVIEW_ROW_HEIGHT, PhGetWindowDpi(WindowHandle));
}

BOOLEAN PvpLoadDbgHelp(
    _Inout_ PPH_SYMBOL_PROVIDER* SymbolProvider
    );

VOID PvInitializeSuperclassControls(
    VOID
    );

// peprp

VOID PvPeProperties(
    VOID
    );

VOID PvShowPePropertiesWindow(
    VOID
    );

_Ret_maybenull_
HWND PvGetPePropertiesWindowHandle(
    VOID
    );

_Function_class_(PH_OPEN_OBJECT)
NTSTATUS PhpOpenFileSecurity(
    _Out_ PHANDLE Handle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_opt_ PVOID Context
    );

NTSTATUS PhpCloseFileSecurity(
    _In_opt_ HANDLE Handle,
    _In_opt_ BOOLEAN Release,
    _In_opt_ PVOID Context
    );

// libprp

NTSTATUS PvLibProperties(
    _In_ HANDLE FileHandle
    );

// exlfprp

VOID PvExlfProperties(
    VOID
    );

// misc

PPH_STRING PvResolveShortcutTarget(
    _In_ PPH_STRING ShortcutFileName
    );

PPH_STRING PvResolveReparsePointTarget(
    _In_ PPH_STRING FileName
    );

typedef NTSTATUS (NTAPI* PV_FILE_ALLOCATION_CALLBACK)(
    _In_ PFILE_ALLOCATED_RANGE_BUFFER Entry,
    _In_ PVOID Context
    );

NTSTATUS PvGetFileAllocatedRanges(
    _In_ HANDLE FileHandle,
    _In_ PV_FILE_ALLOCATION_CALLBACK Callback,
    _In_ PVOID Context
    );

VOID PvCopyListView(
    _In_ HWND ListViewHandle
    );

EXTERN_C BOOLEAN PvHandleCopyListViewEMenuItem(
    _In_ struct _PH_EMENU_ITEM* SelectedItem
    );

EXTERN_C BOOLEAN PvInsertCopyListViewEMenuItem(
    _In_ struct _PH_EMENU_ITEM* Menu,
    _In_ ULONG InsertAfterId,
    _In_ HWND ListViewHandle
    );

BOOLEAN PvGetListViewContextMenuPoint(
    _In_ HWND ListViewHandle,
    _Out_ PPOINT Point
    );

VOID PvHandleListViewNotifyForCopy(
    _In_ LPARAM lParam,
    _In_ HWND ListViewHandle
    );

VOID PvHandleListViewCommandCopy(
    _In_ HWND WindowHandle,
    _In_ LPARAM lParam,
    _In_ WPARAM wParam,
    _In_ HWND ListViewHandle
    );

VOID PvSaveWindowState(
    _In_ HWND WindowHandle
    );

VOID PvConfigTreeBorders(
    _In_ HWND WindowHandle
    );

VOID PvConfigListViewFont(
    _In_ HWND WindowHandle,
    _In_ HWND ListViewHandle
    );

VOID PvSetListViewImageList(
    _In_ HWND WindowHandle,
    _In_ HWND ListViewHandle
    );

VOID PvSetTreeViewImageList(
    _In_ HWND WindowHandle,
    _In_ HWND TreeViewHandle
    );

PPH_STRING PvHashBuffer(
    _In_reads_bytes_(Length) PVOID Buffer,
    _In_ ULONG Length
    );

// settings

VOID PvInitializeSettings(
    VOID
    );

VOID PvSaveSettings(
    VOID
    );

VOID PvUpdateCachedSettings(
    VOID
    );

EXTERN_C VOID PvShowOptionsWindow(
    _In_ HWND ParentWindow
    );

// Shared by the native options dialog and the WebView options form.
typedef struct _PV_OPTIONS_VALUES
{
    ULONG ThemeMode;
    ULONG BackdropType;
    ULONG MaxSizeUnit;
    BOOLEAN EnableTheme;
    BOOLEAN LegacyWindow;
    BOOLEAN ViewBorders;
    BOOLEAN RememberPage;
    BOOLEAN HideInvalidExports;
    PPH_STRING SymbolPath;
} PV_OPTIONS_VALUES, *PPV_OPTIONS_VALUES;

EXTERN_C VOID PvApplyWebOptions(_In_ HWND WindowHandle, _In_ PPV_OPTIONS_VALUES Values);
EXTERN_C VOID PvWebOptionsMaintenance(_In_ HWND WindowHandle, _In_ BOOLEAN Reset);

EXTERN_C BOOLEAN PvStartPageIsLoading(VOID);

// searchbox

VOID PvCreateSearchControl(
    _In_ HWND ParentWindowHandle,
    _In_ HWND WindowHandle,
    _In_opt_ PCWSTR BannerText,
    _In_ PPH_SEARCHCONTROL_CALLBACK Callback,
    _In_opt_ PVOID Context
    );

FORCEINLINE
BOOLEAN
PvSearchControlMatch(
    _In_ ULONG_PTR MatchHandle,
    _In_ PPH_STRINGREF Text
    )
{
    return PhSearchControlMatch(MatchHandle, Text);
}

FORCEINLINE
BOOLEAN
PvSearchControlMatchZ(
    _In_ ULONG_PTR MatchHandle,
    _In_ PCWSTR Text
    )
{
    return PhSearchControlMatchZ(MatchHandle, Text);
}

FORCEINLINE
BOOLEAN
PvSearchControlMatchLongHintZ(
    _In_ ULONG_PTR MatchHandle,
    _In_ PCWSTR Text
    )
{
    return PhSearchControlMatchLongHintZ(MatchHandle, Text);
}

FORCEINLINE
BOOLEAN
PvSearchControlMatchResult(
    _In_ ULONG_PTR MatchHandle,
    _In_ BOOLEAN Matched
    )
{
    return PhSearchControlMatchResult(MatchHandle, Matched);
}

FORCEINLINE
BOOLEAN
PvSearchControlMatchPointer(
    _In_ ULONG_PTR MatchHandle,
    _In_ PVOID Pointer
    )
{
    return PhSearchControlMatchPointer(MatchHandle, Pointer);
}

FORCEINLINE
BOOLEAN
PvSearchControlMatchPointerRange(
    _In_ ULONG_PTR MatchHandle,
    _In_ PVOID Pointer,
    _In_ SIZE_T Size
    )
{
    return PhSearchControlMatchPointerRange(MatchHandle, Pointer, Size);
}

// symbols

#define WM_PV_SEARCH_FINISHED (WM_APP + 701)
#define WM_PV_SEARCH_SHOWMENU (WM_APP + 702)
#define WM_PV_SEARCH_SETREDRAW (WM_APP + 703)
#define WM_PV_SEARCH_NODESSTRUCTURED (WM_APP + 704)

extern ULONG SearchResultsAddIndex;
extern PPH_LIST SearchResults;
extern PH_QUEUED_LOCK SearchResultsLock;

typedef enum _PV_SYMBOL_COLUMN_ITEM_NAME
{
    TREE_COLUMN_ITEM_INDEX,
    TREE_COLUMN_ITEM_TYPE,
    TREE_COLUMN_ITEM_VA,
    TREE_COLUMN_ITEM_NAME,
    TREE_COLUMN_ITEM_SYMBOL,
    TREE_COLUMN_ITEM_SIZE,
    TREE_COLUMN_ITEM_OFFSET,
    TREE_COLUMN_ITEM_VALUE,
    TREE_COLUMN_ITEM_SECTION,
    TREE_COLUMN_ITEM_MAXIMUM
} PV_SYMBOL_COLUMN_ITEM_NAME;

typedef enum _PV_SYMBOL_TYPE
{
    PV_SYMBOL_TYPE_UNKNOWN,
    PV_SYMBOL_TYPE_FUNCTION,
    PV_SYMBOL_TYPE_SYMBOL,
    PV_SYMBOL_TYPE_LOCAL_VAR,
    PV_SYMBOL_TYPE_STATIC_LOCAL_VAR,
    PV_SYMBOL_TYPE_PARAMETER,
    PV_SYMBOL_TYPE_OBJECT_PTR,
    PV_SYMBOL_TYPE_STATIC_VAR,
    PV_SYMBOL_TYPE_GLOBAL_VAR,
    PV_SYMBOL_TYPE_STRUCT,
    PV_SYMBOL_TYPE_STATIC_MEMBER,
    PV_SYMBOL_TYPE_CONSTANT,
    PV_SYMBOL_TYPE_MEMBER,
    PV_SYMBOL_TYPE_CLASS,
} PV_SYMBOL_TYPE;

typedef struct _PV_SYMBOL_NODE
{
    PH_TREENEW_NODE Node;

    struct _PV_SYMBOL_NODE* Parent;
    PPH_LIST Children;

    ULONG64 UniqueId;
    ULONG TypeId;
    PV_SYMBOL_TYPE Type;
    ULONG64 Size;
    ULONG64 Address;
    ULONG64 Offset;
    PPH_STRING Name;
    PPH_STRING SizeText;
    PPH_STRING Value;
    PPH_STRING DataString;
    PPH_STRING LocationString;
    PPH_STRINGREF Data;
    WCHAR Index[PH_INT64_STR_LEN_1];
    WCHAR Pointer[PH_PTR_STR_LEN_1];
    WCHAR OffsetText[PH_PTR_STR_LEN_1];

    ULONG Characteristics;
    ULONG SectionNameLength;
    WCHAR SectionName[IMAGE_SIZEOF_SHORT_NAME + 1];

    PH_STRINGREF TextCache[TREE_COLUMN_ITEM_MAXIMUM];
} PV_SYMBOL_NODE, *PPV_SYMBOL_NODE;

typedef struct _PH_TN_COLUMN_MENU_DATA
{
    HWND TreeNewHandle;
    PPH_TREENEW_HEADER_MOUSE_EVENT MouseEvent;
    ULONG DefaultSortColumn;
    PH_SORT_ORDER DefaultSortOrder;

    struct _PH_EMENU_ITEM *Menu;
    struct _PH_EMENU_ITEM *Selection;
    ULONG ProcessedId;
} PH_TN_COLUMN_MENU_DATA, *PPH_TN_COLUMN_MENU_DATA;

typedef enum PV_SYMBOL_TREE_MENU_ITEM
{
    PV_SYMBOL_TREE_MENU_ITEM_HIDE_WRITE = 1,
    PV_SYMBOL_TREE_MENU_ITEM_HIDE_EXECUTE,
    PV_SYMBOL_TREE_MENU_ITEM_HIDE_CODE,
    PV_SYMBOL_TREE_MENU_ITEM_HIDE_READ,
    PV_SYMBOL_TREE_MENU_ITEM_HIDE_PARAMETERS,
    PV_SYMBOL_TREE_MENU_ITEM_FILTER_TYPES,
    PV_SYMBOL_TREE_MENU_ITEM_FILTER_WRITE,
    PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_WRITE,
    PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_EXECUTE,
    PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_CODE,
    PV_SYMBOL_TREE_MENU_ITEM_HIGHLIGHT_READ,
    PV_SYMBOL_TREE_MENU_ITEM_MAXIMUM
} PV_SYMBOL_TREE_MENU_ITEM;

#define PH_TN_COLUMN_MENU_HIDE_COLUMN_ID ((ULONG)-1)
#define PH_TN_COLUMN_MENU_CHOOSE_COLUMNS_ID ((ULONG)-2)
#define PH_TN_COLUMN_MENU_SIZE_COLUMN_TO_FIT_ID ((ULONG)-3)
#define PH_TN_COLUMN_MENU_SIZE_ALL_COLUMNS_TO_FIT_ID ((ULONG)-4)
#define PH_TN_COLUMN_MENU_RESET_SORT_ID ((ULONG)-5)

VOID PhInitializeTreeNewColumnMenu(
    _Inout_ PPH_TN_COLUMN_MENU_DATA Data
    );

#define PH_TN_COLUMN_MENU_NO_VISIBILITY 0x1
#define PH_TN_COLUMN_MENU_SHOW_RESET_SORT 0x2

VOID PhInitializeTreeNewColumnMenuEx(
    _Inout_ PPH_TN_COLUMN_MENU_DATA Data,
    _In_ ULONG Flags
    );

BOOLEAN PhHandleTreeNewColumnMenu(
    _Inout_ PPH_TN_COLUMN_MENU_DATA Data
    );

VOID PhDeleteTreeNewColumnMenu(
    _In_ PPH_TN_COLUMN_MENU_DATA Data
    );

typedef struct _PH_TN_FILTER_SUPPORT
{
    PPH_LIST FilterList;
    HWND TreeNewHandle;
    PPH_LIST NodeList;
} PH_TN_FILTER_SUPPORT, *PPH_TN_FILTER_SUPPORT;

typedef BOOLEAN (NTAPI *PPH_TN_FILTER_FUNCTION)(
    _In_ PPH_TREENEW_NODE Node,
    _In_opt_ PVOID Context
    );

typedef struct _PH_TN_FILTER_ENTRY
{
    PPH_TN_FILTER_FUNCTION Filter;
    PVOID Context;
} PH_TN_FILTER_ENTRY, *PPH_TN_FILTER_ENTRY;

VOID PhInitializeTreeNewFilterSupport(
    _Out_ PPH_TN_FILTER_SUPPORT Support,
    _In_ HWND TreeNewHandle,
    _In_ PPH_LIST NodeList
    );

VOID PhDeleteTreeNewFilterSupport(
    _In_ PPH_TN_FILTER_SUPPORT Support
    );

PPH_TN_FILTER_ENTRY PhAddTreeNewFilter(
    _In_ PPH_TN_FILTER_SUPPORT Support,
    _In_ PPH_TN_FILTER_FUNCTION Filter,
    _In_opt_ PVOID Context
    );

VOID PhRemoveTreeNewFilter(
    _In_ PPH_TN_FILTER_SUPPORT Support,
    _In_ PPH_TN_FILTER_ENTRY Entry
    );

BOOLEAN PhApplyTreeNewFiltersToNode(
    _In_ PPH_TN_FILTER_SUPPORT Support,
    _In_ PPH_TREENEW_NODE Node
    );

VOID PhApplyTreeNewFilters(
    _In_ PPH_TN_FILTER_SUPPORT Support
    );

BOOLEAN PhInsertCopyCellEMenuItem(
    _In_ struct _PH_EMENU_ITEM* Menu,
    _In_ ULONG InsertAfterId,
    _In_ HWND TreeNewHandle,
    _In_ PPH_TREENEW_COLUMN Column
    );

BOOLEAN PhHandleCopyCellEMenuItem(
    _In_ struct _PH_EMENU_ITEM* SelectedItem
    );

// chcol.c

#define PV_CONTROL_TYPE_TREE_NEW 1

VOID PvShowChooseColumnsDialog(
    _In_ HWND ParentWindowHandle,
    _In_ HWND ControlHandle,
    _In_ ULONG Type
    );

// pdbprp.c

typedef struct _PDB_SYMBOL_CONTEXT
{
    HWND WindowHandle;
    HWND SearchHandle;
    HWND TreeNewHandle;
    HWND ParentWindowHandle;
    HANDLE UpdateTimerHandle;

    ULONG64 Count;
    ULONG64 BaseAddress;
    PPH_STRING FileName;
    ULONG_PTR SearchMatchHandle;
    PPH_STRING TreeText;

    PPH_LIST SymbolList;
    PPH_LIST UdtList;

    PH_LAYOUT_MANAGER LayoutManager;
    PPV_PROPPAGECONTEXT PropSheetContext;

    PH_CM_MANAGER Cm;
    ULONG TreeNewSortColumn;
    PH_SORT_ORDER TreeNewSortOrder;
    PH_TN_FILTER_SUPPORT FilterSupport;
    PPH_HASHTABLE NodeHashtable;
    PPH_LIST NodeList;
    PPH_LIST NodeRootList;

    PVOID IDiaSession;

    union
    {
        ULONG Flags;
        struct
        {
            ULONG HideWriteSection : 1;
            ULONG HideExecuteSection : 1;
            ULONG HideCodeSection : 1;
            ULONG HideReadSection : 1;
            ULONG FilterNonReadWriteTypes : 1;
            ULONG HighlightWriteSection : 1;
            ULONG HighlightExecuteSection : 1;
            ULONG HighlightCodeSection : 1;
            ULONG HighlightReadSection : 1;
            ULONG FilterNonWriteSections : 1;
            ULONG HideParameters : 1;
            ULONG Spare : 21;
        };
    };

    PH_RUNDOWN_PROTECT WorkerRundown;
} PDB_SYMBOL_CONTEXT, *PPDB_SYMBOL_CONTEXT;

INT_PTR CALLBACK PvpSymbolsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

_Function_class_(USER_THREAD_START_ROUTINE)
NTSTATUS PeDumpFileSymbols(
    _In_ PPDB_SYMBOL_CONTEXT Context
    );

VOID PdbDumpAddress(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ ULONG_PTR Rva,
    _In_opt_ PPV_SYMBOL_NODE Parent
    );

PPH_STRING PdbGetSymbolDetails(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_opt_ PPH_STRING Name,
    _In_opt_ ULONG Rva
    );

VOID PvPdbProperties(
    VOID
    );

VOID PvSymbolAddTreeNode(
    _In_ PPDB_SYMBOL_CONTEXT Context,
    _In_ PPV_SYMBOL_NODE Entry
    );

//

INT_PTR CALLBACK PvPeGeneralDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvStringsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeSectionsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeImportsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

typedef struct _PV_EXPORTS_PAGECONTEXT
{
    BOOLEAN FreePropPageContext;
    PVOID Context;
} PV_EXPORTS_PAGECONTEXT, *PPV_EXPORTS_PAGECONTEXT;

INT_PTR CALLBACK PvPeExportsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeRuntimeDebugDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeHeadersDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeLoadConfigDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeDirectoryDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

typedef struct _PV_CLR_PAGECONTEXT
{
    PVOID PdbMetadataAddress;
} PV_CLR_PAGECONTEXT, *PPV_CLR_PAGECONTEXT;

INT_PTR CALLBACK PvpPeClrDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeClrImportsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeClrTablesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeCgfDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeResourcesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

PPH_STRING PvpGetResourceTypeString(
    _In_ ULONG_PTR Type
    );

VOID PvShowResourceViewerDialog(
    _In_ HWND ParentWindowHandle,
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ ULONG ResourceOffset
    );

INT_PTR CALLBACK PvPeAppManifestDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPePropStoreDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeExtendedAttributesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeStreamsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpMappingsDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeLayoutDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeLinksDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeProcessesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeTlsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPePreviewDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeProdIdDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

typedef struct _PV_EXCEPTIONS_PAGECONTEXT
{
    BOOLEAN FreePropPageContext;
    PVOID Context;
} PV_EXCEPTIONS_PAGECONTEXT, *PPV_EXCEPTIONS_PAGECONTEXT;

INT_PTR CALLBACK PvpPeExceptionDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeRelocationDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeDynamicRelocationDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeSecurityDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeDebugDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvPeRuntimeDebugDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeEhContDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeVolatileDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeDebugPogoDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeDebugCrtDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeHashesDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeVersionInfoDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeCHPEDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeHotPatchDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeHotSwapDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpPeMuiResourceDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvGetProcAddressDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvGetLoadLibraryDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

// ELF

PWSTR PvpGetSymbolTypeName(
    _In_ UCHAR TypeInfo
    );

PWSTR PvpGetSymbolBindingName(
    _In_ UCHAR TypeInfo
    );

PWSTR PvpGetSymbolVisibility(
    _In_ UCHAR OtherInfo
    );

PPH_STRING PvpGetSymbolSectionName(
    _In_ ULONG Index
    );

INT_PTR CALLBACK PvpExlfGeneralDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpExlfImportsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpExlfExportsDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

INT_PTR CALLBACK PvpExlfDynamicDlgProc(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

// clrtableimport.cpp

typedef struct _PV_CLR_IMAGE_IMPORT_FUNCTION
{
    ULONG Flags;
    PPH_STRING FunctionName;
    PVOID Offset;
} PV_CLR_IMAGE_IMPORT_FUNCTION, *PPV_CLR_IMAGE_IMPORT_FUNCTION;

typedef struct _PV_CLR_IMAGE_IMPORT_DLL
{
    ULONG ImportToken;
    PPH_STRING ImportName;
    PPH_LIST Functions;
} PV_CLR_IMAGE_IMPORT_DLL, *PPV_CLR_IMAGE_IMPORT_DLL;

EXTERN_C
PPH_STRING
NTAPI
PvGetClrImageTargetFramework(
    VOID
    );

EXTERN_C
HRESULT
NTAPI
PvGetClrImageImports(
    _Out_ PPH_LIST* ClrImportsList
    );

typedef BOOLEAN (NTAPI* PPV_CLRTABLE_FUNCTION)(
    _In_ ULONG TableIndex,
    _In_ ULONG TableSize,
    _In_ ULONG TableCount,
    _In_ PPH_STRING TableName,
    _In_opt_ PVOID Offset,
    _In_opt_ PVOID Context
    );

EXTERN_C HRESULT PvClrImageEnumTables(
    _In_ PPV_CLRTABLE_FUNCTION Callback,
    _In_ PVOID Context
    );

#endif
