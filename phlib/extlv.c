/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2012
 *     dmex    2017-2026
 *
 */

/*
 * The extended list view adds some functionality to the default list view control, such as sorting,
 * item colors and fonts, better redraw disabling, and the ability to change the cursor. This is
 * currently implemented by hooking the window procedure.
 */

#include <ph.h>
#include <guisup.h>
#include <emenu.h>

#define PH_MAX_COMPARE_FUNCTIONS 16

typedef struct _PH_EXTLV_CONTEXT
{
    HWND Handle;
    WNDPROC OldWndProc;
    PVOID Context;

    // Sorting

    BOOLEAN TriState;
    BOOLEAN SortFast;

    LONG SortColumn;
    LONG DefaultSortColumn;
    PH_SORT_ORDER SortOrder;
    PH_SORT_ORDER DefaultSortOrder;

    _Function_class_(PH_COMPARE_FUNCTION)
    PPH_COMPARE_FUNCTION TriStateCompareFunction;
    _Function_class_(PH_COMPARE_FUNCTION)
    PPH_COMPARE_FUNCTION CompareFunctions[PH_MAX_COMPARE_FUNCTIONS];

    ULONG FallbackColumns[PH_MAX_COMPARE_FUNCTIONS];
    ULONG NumberOfFallbackColumns;

    // Color and Font
    PPH_EXTLV_GET_ITEM_COLOR ItemColorFunction;
    PPH_EXTLV_DRAW_SUBITEM SubItemDrawFunction;
    PPH_EXTLV_GET_ITEM_FONT ItemFontFunction;
    PPH_EXTLV_GET_SUBITEM_TEXT_COLOR SubItemTextColorFunction;
    HFONT FontHandle;

    // Misc.

    LONG EnableRedraw;
    LONG WindowDpi;
    LONG RemainingSpaceColumn;
    LONG RemainingSpaceWidth;
    HCURSOR Cursor;
    PPH_LISTVIEW_CONTEXT ListViewContext;
} PH_EXTLV_CONTEXT, *PPH_EXTLV_CONTEXT;

LRESULT CALLBACK PhpExtendedListViewWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LONG PhpExtendedListViewCompareFunc(
    _In_ LPARAM lParam1,
    _In_ LPARAM lParam2,
    _In_ LPARAM lParamSort
    );

LONG PhpExtendedListViewCompareFastFunc(
    _In_ LPARAM lParam1,
    _In_ LPARAM lParam2,
    _In_ LPARAM lParamSort
    );

LONG PhpCompareListViewItems(
    _In_ PPH_EXTLV_CONTEXT Context,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ PVOID XParam,
    _In_ PVOID YParam,
    _In_ LONG Column,
    _In_ BOOLEAN EnableDefault
    );

LONG PhpDefaultCompareListViewItems(
    _In_ PPH_EXTLV_CONTEXT Context,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ LONG Column
    );

/**
 * Enables extended list view support for a list view control.
 *
 * \param WindowHandle A handle to the list view control.
 */
VOID PhSetExtendedListView(
    _In_ HWND WindowHandle
    )
{
    PhSetExtendedListViewEx(WindowHandle, 0, AscendingSortOrder);
}

VOID PhSetExtendedListViewEx(
    _In_ HWND WindowHandle,
    _In_ ULONG SortColumn,
    _In_ ULONG SortOrder
    )
{
    PPH_EXTLV_CONTEXT context;

    context = PhAllocateZero(sizeof(PH_EXTLV_CONTEXT));
    context->Handle = WindowHandle;
    context->Context = NULL;
    context->TriState = FALSE;
    context->SortColumn = SortColumn;
    context->DefaultSortColumn = SortColumn;
    context->SortOrder = SortOrder;
    context->DefaultSortOrder = SortOrder;
    context->SortFast = FALSE;
    context->TriStateCompareFunction = NULL;
    context->NumberOfFallbackColumns = 0;
    context->ItemColorFunction = NULL;
    context->ItemFontFunction = NULL;
    context->FontHandle = NULL;
    context->EnableRedraw = 1;
    context->Cursor = NULL;

    context->ListViewContext = PhListView_Initialize(WindowHandle);

    context->WindowDpi = PhGetWindowDpi(WindowHandle);
    context->RemainingSpaceColumn = INT_ERROR;

    if (context->FontHandle = PhCreateTreeWindowFont(context->WindowDpi))
        SetWindowFont(WindowHandle, context->FontHandle, FALSE);

    context->OldWndProc = PhGetWindowProcedure(WindowHandle);
    PhSetWindowContext(WindowHandle, MAXCHAR, context);
    PhSetWindowProcedure(WindowHandle, PhpExtendedListViewWndProc);

    ExtendedListView_Init(WindowHandle);
}

LRESULT CALLBACK PhpExtendedListViewWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_EXTLV_CONTEXT context;
    WNDPROC oldWndProc;

    context = PhGetWindowContext(WindowHandle, MAXCHAR);

    if (!context)
        return 0;

    oldWndProc = context->OldWndProc;

    switch (WindowMessage)
    {
    case WM_NCDESTROY:
        {
            PhSetWindowProcedure(WindowHandle, oldWndProc);
            PhRemoveWindowContext(WindowHandle, MAXCHAR);

            PhListView_Destroy(context->ListViewContext);

            if (context->FontHandle)
                DeleteFont(context->FontHandle);

            PhFree(context);
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case NM_CUSTOMDRAW:
                {
                    HWND headerHandle;

                    if (!PhEnableThemeSupport)
                        break;

                    if (PhListView_GetBackgroundColor(context->ListViewContext) != RGB(0, 0, 0))
                        break;

                    if (!PhListView_GetHeader(context->ListViewContext, &headerHandle))
                        break;

                    if (header->hwndFrom != headerHandle)
                        break;

                    LPNMCUSTOMDRAW customDraw = (LPNMCUSTOMDRAW)header;
                    LRESULT result = CallWindowProc(context->OldWndProc, WindowHandle, WindowMessage, wParam, lParam);

                    if (customDraw->dwDrawStage == CDDS_PREPAINT)
                        return result | CDRF_NOTIFYPOSTPAINT;

                    if (customDraw->dwDrawStage == CDDS_POSTPAINT)
                    {
                        RECT borderRect;

                        if (PhGetClientRect(headerHandle, &borderRect) && borderRect.bottom > borderRect.top)
                        {
                            COLORREF oldColor = SetDCBrushColor(customDraw->hdc, PhThemeWindowBorderColor);
                            borderRect.top = borderRect.bottom - 1;
                            FillRect(customDraw->hdc, &borderRect, PhStockDcBrush);
                            SetDCBrushColor(customDraw->hdc, oldColor);
                        }
                    }

                    return result;
                }
            case HDN_ITEMCLICK:
                {
                    HWND headerHandle;

                    if (!PhListView_GetHeader(context->ListViewContext, &headerHandle))
                        break;

                    if (header->hwndFrom == headerHandle)
                    {
                        LPNMHEADER header2 = (LPNMHEADER)header;

                        if (header2->iItem == context->SortColumn)
                        {
                            if (context->TriState)
                            {
                                if (context->SortOrder == AscendingSortOrder)
                                    context->SortOrder = DescendingSortOrder;
                                else if (context->SortOrder == DescendingSortOrder)
                                    context->SortOrder = NoSortOrder;
                                else
                                    context->SortOrder = AscendingSortOrder;
                            }
                            else
                            {
                                if (context->SortOrder == AscendingSortOrder)
                                    context->SortOrder = DescendingSortOrder;
                                else
                                    context->SortOrder = AscendingSortOrder;
                            }
                        }
                        else
                        {
                            context->SortColumn = header2->iItem;
                            context->SortOrder = AscendingSortOrder;
                        }

                        PhSetHeaderSortIcon(headerHandle, context->SortColumn, context->SortOrder);
                        ExtendedListView_SortItems(WindowHandle);
                    }
                }
                break;
            case NM_RCLICK:
                {
                    LPNMITEMACTIVATE itemActivate = (LPNMITEMACTIVATE)lParam;
                    HWND headerHandle;
                    PPH_EMENU menu;
                    PPH_EMENU_ITEM selectedItem;
                    POINT position;

                    if (!PhListView_GetHeader(context->ListViewContext, &headerHandle))
                        break;

                    if (header->hwndFrom != headerHandle)
                        break;

                    if (!PhGetMessagePos(&position))
                        break;

                    menu = PhCreateEMenu();
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 1, L"Size column to fit", NULL, NULL), ULONG_MAX);
                    PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 2, L"Size all columns to fit", NULL, NULL), ULONG_MAX);

                    if (context->SortOrder != context->DefaultSortOrder || context->SortColumn != context->DefaultSortColumn)
                    {
                        PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
                        PhInsertEMenuItem(menu, PhCreateEMenuItem(0, 3, L"Reset sort", NULL, NULL), ULONG_MAX);
                    }

                    selectedItem = PhShowEMenu(
                        menu,
                        WindowHandle,
                        PH_EMENU_SHOW_SEND_COMMAND | PH_EMENU_SHOW_LEFTRIGHT,
                        PH_ALIGN_LEFT | PH_ALIGN_TOP,
                        position.x,
                        position.y
                        );

                    if (selectedItem && selectedItem->Id)
                    {
                        switch (selectedItem->Id)
                        {
                        case 1:
                            {
                                LONG headerCount;

                                headerCount = Header_GetItemCount(headerHandle);

                                if (headerCount != INT_ERROR)
                                {
                                    if (!PhScreenToClient(WindowHandle, &position))
                                        break;

                                    for (LONG i = 0; i < headerCount; ++i)
                                    {
                                        RECT headerRect;

                                        if (Header_GetItemRect(headerHandle, i, &headerRect) && PhPtInRect(&headerRect, &position))
                                        {
                                            CallWindowProc(oldWndProc, WindowHandle, LVM_SETCOLUMNWIDTH, i, LVSCW_AUTOSIZE);
                                            break;
                                        }
                                    }
                                }
                            }
                            break;
                        case 2:
                            {
                                LONG headerCount;

                                headerCount = Header_GetItemCount(headerHandle);

                                if (headerCount != INT_ERROR)
                                {
                                    SendMessage(WindowHandle, WM_SETREDRAW, FALSE, 0);

                                    for (LONG i = 0; i < headerCount; i++)
                                    {
                                        HDITEM item;

                                        item.mask = HDI_ORDER;

                                        if (Header_GetItem(headerHandle, i, &item))
                                        {
                                            CallWindowProc(oldWndProc, WindowHandle, LVM_SETCOLUMNWIDTH, item.iOrder, LVSCW_AUTOSIZE);
                                        }
                                    }

                                    SendMessage(WindowHandle, WM_SETREDRAW, TRUE, 0);
                                    PhInvalidateRect(WindowHandle, NULL, FALSE);
                                }
                            }
                            break;
                        case 3:
                            {
                                ExtendedListView_SetSort(WindowHandle, context->DefaultSortColumn, context->DefaultSortOrder);
                                ExtendedListView_SortItems(WindowHandle);
                            }
                            break;
                        }
                    }

                    PhDestroyEMenu(menu);
                }
                return 1;
            }
        }
        break;
    case WM_REFLECT + WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case NM_CUSTOMDRAW:
                {
                    if (header->hwndFrom == WindowHandle)
                    {
                        LPNMLVCUSTOMDRAW customDraw = (LPNMLVCUSTOMDRAW)header;

                        switch (customDraw->nmcd.dwDrawStage)
                        {
                        case CDDS_PREPAINT:
                            return CDRF_NOTIFYITEMDRAW;
                        case CDDS_ITEMPREPAINT:
                            {
                                if (context->SubItemDrawFunction)
                                    return CDRF_NOTIFYSUBITEMDRAW;

                                BOOLEAN colorChanged = FALSE;
                                BOOLEAN selected = FALSE;
                                HFONT newFont = NULL;

                                if (context->ItemColorFunction)
                                {
                                    customDraw->clrTextBk = context->ItemColorFunction(
                                        (LONG)customDraw->nmcd.dwItemSpec,
                                        (PVOID)customDraw->nmcd.lItemlParam,
                                        context->Context
                                        );
                                    colorChanged = TRUE;
                                }

                                if (context->ItemFontFunction)
                                {
                                    newFont = context->ItemFontFunction(
                                        (LONG)customDraw->nmcd.dwItemSpec,
                                        (PVOID)customDraw->nmcd.lItemlParam,
                                        context->Context
                                        );
                                }

                                if (newFont)
                                    SelectFont(customDraw->nmcd.hdc, newFont);

                                // Fix text readability for hot and selected colored items (Dart Vanya)

                                if (PhEnableThemeSupport)
                                {
                                    ULONG state;

                                    if (context->ListViewContext && PhListView_GetItemState(
                                        context->ListViewContext,
                                        (LONG)customDraw->nmcd.dwItemSpec,
                                        LVIS_SELECTED,
                                        &state
                                        ))
                                    {
                                        if (FlagOn(customDraw->nmcd.uItemState, CDIS_HOT) || FlagOn(state, LVIS_SELECTED))
                                        {
                                            selected = TRUE;
                                        }
                                    }
                                    else
                                    {
                                        if (FlagOn(customDraw->nmcd.uItemState, CDIS_HOT) || FlagOn(CallWindowProc(
                                            oldWndProc,
                                            WindowHandle,
                                            LVM_GETITEMSTATE,
                                            customDraw->nmcd.dwItemSpec,
                                            LVIS_SELECTED
                                            ), LVIS_SELECTED))
                                        {
                                            selected = TRUE;
                                        }
                                    }
                                }

                                if (selected)
                                {
                                    customDraw->clrText = PhThemeWindowTextColor;
                                }
                                else if (colorChanged)
                                {
                                    if (PhGetColorBrightness(customDraw->clrTextBk) > 100) // slightly less than half
                                        customDraw->clrText = RGB(0x00, 0x00, 0x00);
                                    else
                                        customDraw->clrText = RGB(0xff, 0xff, 0xff);
                                }

                                {
                                    ULONG result = newFont ? CDRF_NEWFONT : CDRF_DODEFAULT;

                                    // Per-subitem text colors are skipped for colored, hot and selected rows. (dmex)
                                    if (context->SubItemTextColorFunction && !selected && !colorChanged)
                                        result |= CDRF_NOTIFYSUBITEMDRAW;

                                    return result;
                                }
                            }
                            break;
                        case CDDS_ITEMPREPAINT | CDDS_SUBITEM:
                            if (context->SubItemDrawFunction && context->SubItemDrawFunction(
                                (LONG)customDraw->nmcd.dwItemSpec,
                                customDraw->iSubItem,
                                customDraw->nmcd.hdc,
                                &customDraw->nmcd.rc,
                                (PVOID)customDraw->nmcd.lItemlParam,
                                context->Context
                                ))
                                return CDRF_SKIPDEFAULT;

                            if (context->SubItemTextColorFunction)
                            {
                                COLORREF textColor = context->SubItemTextColorFunction(
                                    (LONG)customDraw->nmcd.dwItemSpec,
                                    customDraw->iSubItem,
                                    (PVOID)customDraw->nmcd.lItemlParam,
                                    context->Context
                                    );

                                // The text color persists between subitems, always reset it.
                                if (textColor == CLR_DEFAULT)
                                    textColor = PhEnableThemeSupport ? PhThemeWindowTextColor : GetSysColor(COLOR_WINDOWTEXT);

                                customDraw->clrText = textColor;
                                return CDRF_NEWFONT;
                            }
                            break;
                        }
                    }
                }
                break;
            }
        }
        break;
    case WM_SETCURSOR:
        {
            if (context->Cursor)
            {
                PhSetCursor(context->Cursor);
                return TRUE;
            }
        }
        break;
    case WM_UPDATEUISTATE:
        {
            // Disable focus rectangles by setting or masking out the flag where appropriate.
            switch (LOWORD(wParam))
            {
            case UIS_SET:
                wParam |= UISF_HIDEFOCUS << 16;
                break;
            case UIS_CLEAR:
            case UIS_INITIALIZE:
                wParam &= ~(UISF_HIDEFOCUS << 16);
                break;
            }
        }
        break;
    case ELVM_ADDFALLBACKCOLUMN:
        {
            if (context->NumberOfFallbackColumns < PH_MAX_COMPARE_FUNCTIONS)
                context->FallbackColumns[context->NumberOfFallbackColumns++] = (ULONG)wParam;
            else
                return FALSE;
        }
        return TRUE;
    case ELVM_ADDFALLBACKCOLUMNS:
        {
            ULONG numberOfColumns = (ULONG)wParam;
            PULONG columns = (PULONG)lParam;

            if (context->NumberOfFallbackColumns + numberOfColumns <= PH_MAX_COMPARE_FUNCTIONS)
            {
                memcpy(
                    &context->FallbackColumns[context->NumberOfFallbackColumns],
                    columns,
                    numberOfColumns * sizeof(ULONG)
                    );
                context->NumberOfFallbackColumns += numberOfColumns;
            }
            else
            {
                return FALSE;
            }
        }
        return TRUE;
    case ELVM_INIT:
        {
            HWND windowHandle;

            if (PhListView_GetHeader(context->ListViewContext, &windowHandle))
            {
                PhSetHeaderSortIcon(windowHandle, context->SortColumn, context->SortOrder);
            }

            if (PhListView_GetToolTip(context->ListViewContext, &windowHandle))
            {
                // Fix tooltips showing behind Always On Top windows.
                SetWindowPos(windowHandle, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE);
            }

            // Make sure focus rectangles are disabled.
            SendMessage(WindowHandle, WM_CHANGEUISTATE, MAKELONG(UIS_SET, UISF_HIDEFOCUS), 0);
        }
        return TRUE;
    case ELVM_SETCOLUMNWIDTH:
        {
            ULONG column = (ULONG)wParam;
            LONG width = (LONG)lParam;

            if (width == ELVSCW_AUTOSIZE_REMAININGSPACE)
            {
                RECT clientRect;
                LONG availableWidth;
                LONG currentWidth;
                ULONG i;
                LVCOLUMN lvColumn;

                if (!PhGetClientRect(WindowHandle, &clientRect))
                    break;

                availableWidth = clientRect.right;
                if (PhGetWindowStyle(WindowHandle) & WS_VSCROLL)
                    availableWidth -= PhGetSystemMetrics(SM_CXVSCROLL, context->WindowDpi);

                i = 0;
                lvColumn.mask = LVCF_WIDTH;

                while (TRUE)
                {
                    if (i != column)
                    {
                        if (context->ListViewContext)
                        {
                            if (PhListView_GetColumn(context->ListViewContext, i, &lvColumn))
                            {
                                availableWidth -= lvColumn.cx;
                            }
                            else
                            {
                                break;
                            }
                        }
                        else
                        {
                            if (CallWindowProc(oldWndProc, WindowHandle, LVM_GETCOLUMN, i, (LPARAM)&lvColumn))
                            {
                                availableWidth -= lvColumn.cx;
                            }
                            else
                            {
                                break;
                            }
                        }
                    }

                    i++;
                }

                if (availableWidth < 40)
                    return TRUE;

                context->RemainingSpaceColumn = column;
                context->RemainingSpaceWidth = availableWidth;

                currentWidth = 0;

                if (context->ListViewContext)
                {
                    if (PhListView_GetColumn(context->ListViewContext, column, &lvColumn))
                        currentWidth = lvColumn.cx;
                }
                else
                {
                    if (CallWindowProc(oldWndProc, WindowHandle, LVM_GETCOLUMN, column, (LPARAM)&lvColumn))
                        currentWidth = lvColumn.cx;
                }

                if (currentWidth == availableWidth)
                    return TRUE;

                if (context->ListViewContext && PhListView_SetColumnWidth(context->ListViewContext, column, availableWidth))
                    return TRUE;

                return CallWindowProc(oldWndProc, WindowHandle, LVM_SETCOLUMNWIDTH, column, availableWidth);
            }

            if (context->ListViewContext && PhListView_SetColumnWidth(context->ListViewContext, column, width))
                return TRUE;

            return CallWindowProc(oldWndProc, WindowHandle, LVM_SETCOLUMNWIDTH, column, width);
        }
        break;
    case ELVM_SETCOMPAREFUNCTION:
        {
            PPH_COMPARE_FUNCTION compareFunction = (PPH_COMPARE_FUNCTION)lParam;
            ULONG column = (ULONG)wParam;

            if (column >= PH_MAX_COMPARE_FUNCTIONS)
                return FALSE;

            context->CompareFunctions[column] = compareFunction;
        }
        return TRUE;
    case ELVM_SETCONTEXT:
        {
            context->Context = (PVOID)lParam;
        }
        return TRUE;
    case ELVM_SETCURSOR:
        {
            context->Cursor = (HCURSOR)lParam;
        }
        return TRUE;
    case ELVM_SETITEMCOLORFUNCTION:
        {
            context->ItemColorFunction = (PPH_EXTLV_GET_ITEM_COLOR)lParam;
        }
        return TRUE;
    case ELVM_SETSUBITEMDRAWFUNCTION:
        context->SubItemDrawFunction = (PPH_EXTLV_DRAW_SUBITEM)lParam;
        return TRUE;
    case ELVM_SETITEMFONTFUNCTION:
        {
            context->ItemFontFunction = (PPH_EXTLV_GET_ITEM_FONT)lParam;
        }
        return TRUE;
    case ELVM_SETSUBITEMTEXTCOLORFUNCTION:
        {
            context->SubItemTextColorFunction = (PPH_EXTLV_GET_SUBITEM_TEXT_COLOR)lParam;
        }
        return TRUE;
    case ELVM_SETREDRAW:
        {
            if (wParam)
                context->EnableRedraw++;
            else
                context->EnableRedraw--;

            if (context->EnableRedraw == 1)
            {
                CallWindowProc(oldWndProc, WindowHandle, WM_SETREDRAW, TRUE, 0);
                PhInvalidateRect(WindowHandle, NULL, FALSE);
            }
            else if (context->EnableRedraw == 0)
            {
                CallWindowProc(oldWndProc, WindowHandle, WM_SETREDRAW, FALSE, 0);
            }
        }
        return TRUE;
    case ELVM_GETSORT:
        {
            PULONG sortColumn = (PULONG)wParam;
            PPH_SORT_ORDER sortOrder = (PPH_SORT_ORDER)lParam;

            if (sortColumn)
                *sortColumn = context->SortColumn;
            if (sortOrder)
                *sortOrder = context->SortOrder;
        }
        return TRUE;
    case ELVM_SETSORT:
        {
            HWND windowHandle;

            context->SortColumn = (ULONG)wParam;
            context->SortOrder = (PH_SORT_ORDER)lParam;

            if (PhListView_GetHeader(context->ListViewContext, &windowHandle))
            {
                PhSetHeaderSortIcon(windowHandle, context->SortColumn, context->SortOrder);
            }
        }
        return TRUE;
    case ELVM_SETSORTFAST:
        {
            context->SortFast = !!wParam;
        }
        return TRUE;
    case ELVM_SETTRISTATE:
        {
            context->TriState = !!wParam;
        }
        return TRUE;
    case ELVM_SETTRISTATECOMPAREFUNCTION:
        {
            PPH_EXTLV_SETCOMPAREFUNCTION compare = (PPH_EXTLV_SETCOMPAREFUNCTION)lParam;

            context->TriStateCompareFunction = compare->CompareFunction;
        }
        return TRUE;
    case ELVM_SORTITEMS:
        {
            BOOL result;

            if (context->SortFast)
            {
                // This sort method is faster than the normal sort because our comparison function
                // doesn't have to call the list view window procedure to get the item lParam
                // values. The disadvantage of this method is that default sorting is not available
                // - if a column doesn't have a comparison function, it doesn't get sorted at all.

                if (context->ListViewContext)
                {
                    result = !!PhListView_SortItems(
                        context->ListViewContext,
                        FALSE,
                        (PFNLVCOMPARE)PhpExtendedListViewCompareFastFunc,
                        context
                        );
                }
                else
                {
                    result = (BOOL)CallWindowProc( // ListView_SortItems
                        oldWndProc,
                        WindowHandle,
                        LVM_SORTITEMS,
                        (WPARAM)context,
                        (LPARAM)(PFNLVCOMPARE)PhpExtendedListViewCompareFastFunc
                        );
                }
            }
            else
            {
                if (context->ListViewContext)
                {
                    result = !!PhListView_SortItems(
                        context->ListViewContext,
                        TRUE,
                        (PFNLVCOMPARE)PhpExtendedListViewCompareFunc,
                        context
                        );
                }
                else
                {
                    result = (BOOL)CallWindowProc( // ListView_SortItemsEx
                        oldWndProc,
                        WindowHandle,
                        LVM_SORTITEMSEX,
                        (WPARAM)context,
                        (LPARAM)(PFNLVCOMPARE)PhpExtendedListViewCompareFunc
                        );
                }
            }

            return result;
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            HFONT fontHandle;
            LONG listviewDpi;
            LVCOLUMN lvColumn;
            BOOLEAN fillRemainingSpace;
            ULONG i;

            i = 0;
            lvColumn.mask = LVCF_WIDTH;
            listviewDpi = PhGetWindowDpi(WindowHandle);

            if (context->WindowDpi == 0 || context->WindowDpi == listviewDpi)
                break;

            if (fontHandle = PhCreateTreeWindowFont(listviewDpi))
                PhSwapReferenceFont(&context->FontHandle, WindowHandle, fontHandle, TRUE);

            // Workaround the ListView using incorrect widths for header columns by re-setting the width. (dmex)
            // Note: This resets the width a second time after the header control has already set the width.

            // The parent may have already sized this column for the new DPI, and scaling it again
            // would leave it too wide or too narrow. Skip this when the user has resized the column.
            fillRemainingSpace =
                context->RemainingSpaceColumn != INT_ERROR &&
                ListView_GetColumnWidth(WindowHandle, context->RemainingSpaceColumn) == context->RemainingSpaceWidth;

            ExtendedListView_SetRedraw(WindowHandle, FALSE);

            while (TRUE)
            {
                if (context->ListViewContext)
                {
                    if (PhListView_GetColumn(context->ListViewContext, i, &lvColumn))
                    {
                        lvColumn.cx = PhMultiplyDivideSigned(lvColumn.cx, listviewDpi, context->WindowDpi);

                        PhListView_SetColumn(context->ListViewContext, i, &lvColumn);
                    }
                    else
                    {
                        break;
                    }
                }
                else
                {
                    if (CallWindowProc(oldWndProc, WindowHandle, LVM_GETCOLUMN, i, (LPARAM)&lvColumn))
                    {
                        lvColumn.cx = PhMultiplyDivideSigned(lvColumn.cx, listviewDpi, context->WindowDpi);

                        CallWindowProc(oldWndProc, WindowHandle, LVM_SETCOLUMN, i, (LPARAM)&lvColumn);
                    }
                    else
                    {
                        break;
                    }
                }

                i++;
            }

            context->WindowDpi = listviewDpi;

            if (fillRemainingSpace)
                ExtendedListView_SetColumnWidth(WindowHandle, context->RemainingSpaceColumn, ELVSCW_AUTOSIZE_REMAININGSPACE);

            ExtendedListView_SetRedraw(WindowHandle, TRUE);
        }
        break;
    case WM_MOUSEWHEEL:
        {
            if (LOWORD(wParam) & MK_SHIFT)
            {
                SHORT wheelDelta = GET_WHEEL_DELTA_WPARAM(wParam);
                ULONG wheelScrollChars;

                if (!PhGetSystemParametersInfo(SPI_GETWHEELSCROLLCHARS, 0, &wheelScrollChars, 0))
                    wheelScrollChars = 3;

                LONG charsToScroll = (LONG)wheelScrollChars * -wheelDelta / WHEEL_DELTA;
                LONG count = charsToScroll < 0 ? -charsToScroll : charsToScroll;

                for (LONG i = 0; i < count; i++)
                {
                    SendMessage(WindowHandle, WM_HSCROLL, charsToScroll > 0 ? SB_LINERIGHT : SB_LINELEFT, 0);
                }

                return 0;
            }
        }
        break;
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Visually indicates the sort order of a header control item.
 *
 * \param WindowHandle A handle to the header control.
 * \param Index The index of the item.
 * \param Order The sort order of the item.
 */
VOID PhSetHeaderSortIcon(
    _In_ HWND WindowHandle,
    _In_ LONG Index,
    _In_ PH_SORT_ORDER Order
    )
{
    LONG count;
    LONG i;

    count = Header_GetItemCount(WindowHandle);

    if (count == INT_ERROR)
        return;

    for (i = 0; i < count; i++)
    {
        HDITEM item;

        item.mask = HDI_FORMAT;
        Header_GetItem(WindowHandle, i, &item);

        if (Order != NoSortOrder && i == Index)
        {
            if (Order == AscendingSortOrder)
            {
                item.fmt &= ~HDF_SORTDOWN;
                item.fmt |= HDF_SORTUP;
            }
            else if (Order == DescendingSortOrder)
            {
                item.fmt &= ~HDF_SORTUP;
                item.fmt |= HDF_SORTDOWN;
            }
        }
        else
        {
            item.fmt &= ~(HDF_SORTDOWN | HDF_SORTUP);
        }

        Header_SetItem(WindowHandle, i, &item);
    }
}

LONG PhpExtendedListViewCompareFunc(
    _In_ LPARAM lParam1,
    _In_ LPARAM lParam2,
    _In_ LPARAM lParamSort
    )
{
    PPH_EXTLV_CONTEXT context = (PPH_EXTLV_CONTEXT)lParamSort;
    LONG result;
    LONG x = (LONG)lParam1;
    LONG y = (LONG)lParam2;
    ULONG i;
    PULONG fallbackColumns;
    LVITEM xItem;
    LVITEM yItem;

    // Get the param values.

    xItem.mask = LVIF_PARAM | LVIF_STATE;
    xItem.iItem = x;
    xItem.iSubItem = 0;

    yItem.mask = LVIF_PARAM | LVIF_STATE;
    yItem.iItem = y;
    yItem.iSubItem = 0;

    if (context->ListViewContext)
    {
        if (!PhListView_GetItem(context->ListViewContext, &xItem))
            return 0;
        if (!PhListView_GetItem(context->ListViewContext, &yItem))
            return 0;
    }
    else
    {
        if (!CallWindowProc(context->OldWndProc, context->Handle, LVM_GETITEM, 0, (LPARAM)&xItem))
            return 0;
        if (!CallWindowProc(context->OldWndProc, context->Handle, LVM_GETITEM, 0, (LPARAM)&yItem))
            return 0;
    }

    // First, do tri-state sorting.

    if (
        context->TriState &&
        context->SortOrder == NoSortOrder &&
        context->TriStateCompareFunction
        )
    {
        result = context->TriStateCompareFunction(
            (PVOID)xItem.lParam,
            (PVOID)yItem.lParam,
            context->Context
            );

        if (result != 0)
            return result;
    }

    // Compare using the user-selected column and move on to the fallback columns if necessary.

    result = PhpCompareListViewItems(context, x, y, (PVOID)xItem.lParam, (PVOID)yItem.lParam, context->SortColumn, TRUE);

    if (result != 0)
        return result;

    fallbackColumns = context->FallbackColumns;

    for (i = context->NumberOfFallbackColumns; i != 0; i--)
    {
        ULONG fallbackColumn = *fallbackColumns++;

        if (fallbackColumn == context->SortColumn)
            continue;

        result = PhpCompareListViewItems(context, x, y, (PVOID)xItem.lParam, (PVOID)yItem.lParam, fallbackColumn, TRUE);

        if (result != 0)
            return result;
    }

    return 0;
}

LONG PhpExtendedListViewCompareFastFunc(
    _In_ LPARAM lParam1,
    _In_ LPARAM lParam2,
    _In_ LPARAM lParamSort
    )
{
    PPH_EXTLV_CONTEXT context = (PPH_EXTLV_CONTEXT)lParamSort;
    LONG result;
    ULONG i;
    PLONG fallbackColumns;

    if (!lParam1 || !lParam2)
        return 0;

    // First, do tri-state sorting.

    if (
        context->TriState &&
        context->SortOrder == NoSortOrder &&
        context->TriStateCompareFunction
        )
    {
        result = context->TriStateCompareFunction(
            (PVOID)lParam1,
            (PVOID)lParam2,
            context->Context
            );

        if (result != 0)
            return result;
    }

    // Compare using the user-selected column and move on to the fallback columns if necessary.

    result = PhpCompareListViewItems(context, 0, 0, (PVOID)lParam1, (PVOID)lParam2, context->SortColumn, FALSE);

    if (result != 0)
        return result;

    fallbackColumns = context->FallbackColumns;

    for (i = context->NumberOfFallbackColumns; i != 0; i--)
    {
        LONG fallbackColumn = *fallbackColumns++;

        if (fallbackColumn == context->SortColumn)
            continue;

        result = PhpCompareListViewItems(context, 0, 0, (PVOID)lParam1, (PVOID)lParam2, fallbackColumn, FALSE);

        if (result != 0)
            return result;
    }

    return 0;
}

LONG PhpCompareListViewItems(
    _In_ PPH_EXTLV_CONTEXT Context,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ PVOID XParam,
    _In_ PVOID YParam,
    _In_ LONG Column,
    _In_ BOOLEAN EnableDefault
    )
{
    if (
        Column < PH_MAX_COMPARE_FUNCTIONS &&
        Context->CompareFunctions[Column]
        )
    {
        LONG result;

        result = PhModifySort(
            Context->CompareFunctions[Column](XParam, YParam, Context->Context),
            Context->SortOrder
            );

        if (result != 0)
            return result;
    }

    if (EnableDefault)
    {
        return PhModifySort(
            PhpDefaultCompareListViewItems(Context, X, Y, Column),
            Context->SortOrder
            );
    }
    else
    {
        return 0;
    }
}

LONG PhpDefaultCompareListViewItems(
    _In_ PPH_EXTLV_CONTEXT Context,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ LONG Column
    )
{
    WCHAR xText[MAX_PATH + 1];
    WCHAR yText[MAX_PATH + 1];
    LVITEM item;

    // Get the X item text.

    item.mask = LVIF_TEXT;
    item.iItem = X;
    item.iSubItem = Column;
    item.pszText = xText;
    item.cchTextMax = MAX_PATH + 1;

    xText[0] = UNICODE_NULL;

    if (Context->ListViewContext)
        PhListView_GetItem(Context->ListViewContext, &item);
    else
        CallWindowProc(Context->OldWndProc, Context->Handle, LVM_GETITEM, 0, (LPARAM)&item);

    // Get the Y item text.

    item.iItem = Y;
    item.pszText = yText;
    item.cchTextMax = MAX_PATH + 1;

    yText[0] = UNICODE_NULL;

    if (Context->ListViewContext)
        PhListView_GetItem(Context->ListViewContext, &item);
    else
        CallWindowProc(Context->OldWndProc, Context->Handle, LVM_GETITEM, 0, (LPARAM)&item);

    // Compare them.

#if 1
    return PhCompareStringZNatural(xText, yText, TRUE);
#else
    return _wcsicmp(xText, yText);
#endif
}
