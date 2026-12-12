/*
 * Copyright (c) 2026 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2026
 */

#include <ph.h>
#include <guisup.h>
#include <guisupp.h>
#include <tabnew.h>
#include <graphprp.h>
#include <mapldr.h>

#include <settings.h>

#define PH_PROPSHEETNEW_REDRAW_FIX 1
#define PH_PROPSHEETNEW_REDRAW_UPDATENOW 1

/*
 * Custom resizable PropertySheet replacement built on PhTabNew (dmex)
 *
 *  - Tab control and page dialogs are *siblings* under the host window. The
 *    host supplies the logical area through TCM_ADJUSTRECT and the physical
 *    TabNew window occupies only the resulting tab strip.
 *  - Page dialogs are created lazily on first activation (unless the page
 *    sets PH_PROPSHEETNEW_PAGE_EAGER).
 *  - Page switching uses a single BeginDeferWindowPos batch with
 *    SWP_SHOWWINDOW_ONLY / SWP_HIDEWINDOW_ONLY, mirroring the main window's
 *    tab pattern (SystemInformer/mainwnd.c) to avoid flicker.
 *  - Min size: caller-provided, or 290x320 DLU mapped to pixels via
 *    MapDialogRect (matches procprp.c default).
 *  - Placement and active-page persistence are opt-in via flags.
 */

typedef struct _PH_PROPSHEETNEW_CONTEXT
{
    PH_PROPSHEETNEW Sheet;         // shallow copy of caller's descriptor
    HWND WindowHandle;             // host
    HWND TabControl;               // PhTabNew, sibling of pages
    HWND CloseButton;              // optional, when PH_PROPSHEETNEW_CLOSE_BUTTON set
    HFONT Font;                    // owned chrome font

    PPH_PROPSHEETNEW_PAGE Pages;   // owned mirror of Sheet.Pages
    ULONG PageCount;
    LONG CurrentIndex;              // -1 until first activation

    RECT PageRect;                 // host client coords; authoritative page area

    SIZE MinimumSize96;            // 96-DPI baseline pixels
    SIZE MinimumSize;
    LONG WindowDpi;

    union
    {
        ULONG Flags;
        struct
        {
            ULONG Modal : 1;
            ULONG Initialized : 1;
            ULONG QuitRequested : 1;
            ULONG LayoutInProgress : 1;
            ULONG Spare : 28;
        };
    };

    INT_PTR ModalResult;
    PPH_PROPSHEETNEW_BUILDER Builder;
} PH_PROPSHEETNEW_CONTEXT, *PPH_PROPSHEETNEW_CONTEXT;

typedef struct _PH_PROPSHEETNEW_BUILDER_PAGE
{
    PH_PROPSHEETNEW_PAGE Page;
    PPH_STRING Id;
    PPH_STRING Name;
    PPH_PROPSHEETNEW_PAGE_DELETE_CALLBACK DeleteContext;
} PH_PROPSHEETNEW_BUILDER_PAGE, *PPH_PROPSHEETNEW_BUILDER_PAGE;

struct _PH_PROPSHEETNEW_BUILDER
{
    PH_PROPSHEETNEW Sheet;
    PPH_STRING Caption;
    PPH_LIST Pages;
};

typedef struct _PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT
{
    PH_LAYOUT_MANAGER LayoutManager;
    PVOID Instance;
    PCWSTR Template;
} PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT, *PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT;

#define PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT 0x70736c79

PPH_OBJECT_TYPE PhPropSheetNewBuilderType = NULL;

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NTAPI PhPropSheetNewBuilderDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    );

LRESULT CALLBACK PhPropSheetNewWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

HWND PhPropSheetNewCreate(
    _In_ PPH_PROPSHEETNEW Sheet,
    _In_ BOOLEAN Modal,
    _Out_opt_ PPH_PROPSHEETNEW_CONTEXT* OutContext
    );

PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT PhpPropSheetNewGetPageLayoutContext(
    _In_ HWND PageWindow
    );

LONG PhPropSheetNewScale(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ LONG Value96
    );

VOID PhPropSheetNewGetPageRect(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _Out_ PRECT PageRect
    );

VOID PhPropSheetNewGetChromeRects(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _Out_opt_ PRECT TabArea,
    _Out_opt_ PRECT ButtonRect
    );

#define PH_PROPSHEETNEW_PADDING       7   // inner padding (px @ 96 DPI) around content
#define PH_PROPSHEETNEW_BTN_HEIGHT    23
#define PH_PROPSHEETNEW_BTN_WIDTH     84

// Page-switch DeferWindowPos flag combo (phlib has no SWP_SHOWWINDOW_ONLY of its own).
#define PHP_SWP_NOMOVE_NOSIZE     (SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER)
#define PHP_SWP_SHOWWINDOW_ONLY   (PHP_SWP_NOMOVE_NOSIZE | SWP_SHOWWINDOW)
#define PHP_SWP_HIDEWINDOW_ONLY   (PHP_SWP_NOMOVE_NOSIZE | SWP_HIDEWINDOW)

// ---------------------------------------------------------------------------
// Class registration
// ---------------------------------------------------------------------------

RTL_ATOM PhPropSheetNewRegisterClass(
    VOID
    )
{
    WNDCLASSEX wcex;

    RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
    wcex.cbSize = sizeof(WNDCLASSEX);
    wcex.style = CS_GLOBALCLASS | CS_DBLCLKS;
    wcex.lpfnWndProc = PhPropSheetNewWndProc;
    wcex.cbWndExtra = sizeof(PVOID);
    wcex.hInstance = NtCurrentImageBase();
    wcex.hCursor = PhLoadCursor(NULL, IDC_ARROW);
    wcex.hbrBackground = PhGetThemeWindowBackgroundBrush();
    wcex.lpszClassName = PH_PROPSHEETNEW_CLASSNAME;

    return RegisterClassEx(&wcex);
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

LONG PhPropSheetNewScaleDpi(
    _In_ LONG Value96,
    _In_ LONG Dpi
    )
{
    if (Dpi <= 0 || Dpi == USER_DEFAULT_SCREEN_DPI)
        return Value96;
    return PhMultiplyDivideSigned(Value96, Dpi, USER_DEFAULT_SCREEN_DPI);
}

VOID PhPropSheetNewUpdateMinimumSize(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    Context->MinimumSize.cx = PhPropSheetNewScaleDpi(Context->MinimumSize96.cx, Context->WindowDpi);
    Context->MinimumSize.cy = PhPropSheetNewScaleDpi(Context->MinimumSize96.cy, Context->WindowDpi);
}

VOID PhPropSheetNewInitializeMinimumSize(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    HDC hdc;
    HFONT oldFont = NULL;
    TEXTMETRIC tm;
    LONG cx = 290 * 2;   // ~520 px fallback at 96 DPI for Segoe UI 9pt
    LONG cy = 320 * 13 / 8;

    if (Context->Sheet.MinimumSize.cx > 0 && Context->Sheet.MinimumSize.cy > 0)
    {
        Context->MinimumSize96 = Context->Sheet.MinimumSize;
        PhPropSheetNewUpdateMinimumSize(Context);
        return;
    }

    // Convert the legacy 290x320 DLU baseline (matches procprp.c) to pixels
    // using the application font's metrics. MapDialogRect requires a real
    // dialog window — the host isn't one, so apply the DLU formula directly:
    //   pxX = MulDiv(dlu, avgCharWidth, 4)
    //   pxY = MulDiv(dlu, charHeight,   8)
    // against PhApplicationFont (Segoe UI 9pt typically), which gives the
    // same answer the dialog manager would.

    if (hdc = GetDC(Context->WindowHandle))
    {
        if (PhApplicationFont)
        {
            oldFont = SelectFont(hdc, PhApplicationFont);
        }

        if (GetTextMetrics(hdc, &tm))
        {
            LONG avgCharWidth = tm.tmAveCharWidth > 0 ? tm.tmAveCharWidth : 7;
            LONG charHeight = tm.tmHeight > 0 ? tm.tmHeight : 13;

            cx = PhMultiplyDivideSigned(290, avgCharWidth, 4);
            cy = PhMultiplyDivideSigned(320, charHeight, 8);

            if (Context->WindowDpi > 0 && Context->WindowDpi != USER_DEFAULT_SCREEN_DPI)
            {
                cx = PhMultiplyDivideSigned(cx, USER_DEFAULT_SCREEN_DPI, Context->WindowDpi);
                cy = PhMultiplyDivideSigned(cy, USER_DEFAULT_SCREEN_DPI, Context->WindowDpi);
            }
        }

        if (oldFont)
            SelectFont(hdc, oldFont);

        PhReleaseDC(Context->WindowHandle, hdc);
    }

    Context->MinimumSize96.cx = cx;
    Context->MinimumSize96.cy = cy;
    PhPropSheetNewUpdateMinimumSize(Context);
}

VOID PhPropSheetNewUpdateFont(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    HFONT newFont;

    if (!Context->CloseButton)
        return;

    newFont = PhCreateCommonFont(
        -11,
        FW_NORMAL,
        Context->WindowHandle,
        Context->WindowDpi
        );

    if (newFont)
    {
        if (Context->Font)
            DeleteFont(Context->Font);
        Context->Font = newFont;
    }

    if (Context->Font)
        SetWindowFont(Context->CloseButton, Context->Font, TRUE);
}

PPH_PROPSHEETNEW_PAGE PhPropSheetNewPageAt(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ ULONG TabIndex
    )
{
    if (TabIndex < 0 || TabIndex >= Context->PageCount)
        return NULL;

    return &Context->Pages[TabIndex];
}

VOID PhPropSheetNewCreatePageDialog(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ PPH_PROPSHEETNEW_PAGE Page
    )
{
    HWND windowHandle;
    RECT pageRect;
    BOOLEAN hostVisible;

    if (Page->DialogHandle || !Page->DialogProc || !Page->Template)
        return;

    windowHandle = PhCreateDialogFromTemplate(
        Context->WindowHandle,
        DS_SETFONT | DS_FIXEDSYS | DS_CONTROL | WS_CHILD |
        ((Page->Flags & PH_PROPSHEETNEW_PAGE_NOCLIP) ? 0 : (WS_CLIPSIBLINGS | WS_CLIPCHILDREN)),
        Page->Instance,
        Page->Template,
        Page->DialogProc,
        Page->Parameter
        );

    if (!windowHandle)
        return;

    // Reparent the dialog as a child of the host window. Dialogs
    // from PROPSHEETPAGE-style templates are typically created with
    // WS_POPUP|WS_CAPTION|WS_SYSMENU which we strip here. WS_EX_CONTROLPARENT
    // makes tab navigation traverse into the page.
    //SetWindowLongPtr(hwnd, GWL_STYLE, (PhGetWindowStyle(hwnd) & ~(WS_POPUP | WS_CAPTION | WS_SYSMENU)) | WS_CHILD | WS_CLIPSIBLINGS);

    PhSetWindowExStyle(windowHandle, WS_EX_CONTROLPARENT, WS_EX_CONTROLPARENT);

    SetParent(windowHandle, Context->WindowHandle);

    Page->DialogHandle = windowHandle;

    // Seed the page's layout context with its dialog template BEFORE the page
    // registers its layout items. PH's layout manager normally captures anchor
    // margins relative to the page's *current* client rect, which would force us
    // to register at the small template size. With the template stashed here,
    // PhPropSheetNewPageAddLayoutItemEx instead computes margins relative to the
    // design template size regardless of the page's current size — so the page
    // can be created at its full page-rect size up front and still anchor
    // correctly. (Mirrors the classic procprp template-relative margin HACK.)
    {
        PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT layoutContext;

        layoutContext = PhpPropSheetNewGetPageLayoutContext(windowHandle);
        layoutContext->Instance = Page->Instance;
        layoutContext->Template = Page->Template;
    }

    // Place the page at its exact final page-rect position and size up front.
    // The registration below runs the page's WM_SHOWWINDOW handler ->
    // PhEndPropPageLayout -> PhBringWindowToTop, which carries SWP_SHOWWINDOW and
    // would otherwise make the page briefly visible (the flash). When the host is
    // already on-screen (lazy creation on tab switch), suppress redraw on the host
    // for that transient so nothing paints. WM_SETREDRAW toggles WS_VISIBLE, so it
    // must not be used while the host is still hidden (initial creation) or
    // WM_SETREDRAW TRUE would show the host prematurely; a hidden host cannot
    // flash anyway. The page is hidden again before PhPropSheetNewSelectPage
    // shows it.
    PhPropSheetNewGetPageRect(Context, &pageRect);
    hostVisible = !!IsWindowVisible(Context->WindowHandle);

    SetWindowPos(
        windowHandle,
        NULL,
        pageRect.left,
        pageRect.top,
        pageRect.right - pageRect.left,
        pageRect.bottom - pageRect.top,
        SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW
        );

    if (hostVisible)
        SendMessage(Context->WindowHandle, WM_SETREDRAW, FALSE, 0);

    // Register layout items (template-relative margins) and lay the controls
    // out at the full page size — the page is created at the correct size.
    SendMessage(windowHandle, WM_SHOWWINDOW, TRUE, 0);
    PhPropSheetNewPageLayout(windowHandle);

    ShowWindow(windowHandle, SW_HIDE);

    if (hostVisible)
        SendMessage(Context->WindowHandle, WM_SETREDRAW, TRUE, 0);

    //PhInitializeWindowTheme(windowHandle, PhEnableThemeSupport);
}

/**
 * Retrieves the area a page dialog must occupy, in host client coordinates.
 *
 * PhPropSheetNewLayout caches the rectangle it derived from the tab control, so
 * this never depends on the tab having a valid cached layout of its own. Before
 * the first layout pass (or when the tab control is missing entirely) the area
 * is derived directly from the host client rect so pages are always sized.
 */
VOID PhPropSheetNewGetPageRect(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _Out_ PRECT PageRect
    )
{
    RECT pageRect;

    if (Context->PageRect.right > Context->PageRect.left &&
        Context->PageRect.bottom > Context->PageRect.top)
    {
        *PageRect = Context->PageRect;
        return;
    }

    PhPropSheetNewGetChromeRects(Context, &pageRect, NULL);

    if (Context->TabControl)
    {
        RECT adjustedRect = pageRect;

        // Only take the tab's answer when it is usable - an empty result means
        // the control has not laid out yet and would zero-size the page.
        TabCtrl_AdjustRect(Context->TabControl, FALSE, &adjustedRect);

        if (adjustedRect.right > adjustedRect.left && adjustedRect.bottom > adjustedRect.top)
            pageRect = adjustedRect;
    }

    *PageRect = pageRect;
}

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhPropSheetNewSendDpiChangedAfterParentCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PMSG message = (PMSG)Context;

    SendMessage(WindowHandle, WM_DPICHANGED_AFTERPARENT, message->wParam, message->lParam);

    return TRUE;
}

VOID PhPropSheetNewSendDpiChangedAfterParent(
    _In_ HWND WindowHandle,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    MSG message;

    memset(&message, 0, sizeof(MSG));
    message.wParam = wParam;
    message.lParam = lParam;

    PhEnumChildWindows(WindowHandle, PhPropSheetNewSendDpiChangedAfterParentCallback, &message);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

LONG PhPropSheetNewScale(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ LONG Value96
    )
{
    return PhPropSheetNewScaleDpi(Value96, Context->WindowDpi);
}

/**
 * Computes the host chrome geometry in client coordinates.
 *
 * Shared by WM_CREATE (so the tab control and Close button are created at their
 * real rectangles rather than 0x0) and by PhPropSheetNewLayout, so both agree on
 * the same arithmetic.
 *
 * \param TabArea Receives the full area available to the tab control - the
 * client rect deflated by the padding, less the bottom button strip. The strip
 * itself occupies only part of this once the tab reports its thickness.
 * \param ButtonRect Receives the Close button rectangle.
 */
VOID PhPropSheetNewGetChromeRects(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _Out_opt_ PRECT TabArea,
    _Out_opt_ PRECT ButtonRect
    )
{
    RECT clientRect;
    LONG padding;
    LONG buttonHeight;
    LONG buttonWidth;

    padding = PhPropSheetNewScale(Context, PH_PROPSHEETNEW_PADDING);
    buttonHeight = PhPropSheetNewScale(Context, PH_PROPSHEETNEW_BTN_HEIGHT);
    buttonWidth = PhPropSheetNewScale(Context, PH_PROPSHEETNEW_BTN_WIDTH);

    PhGetClientRect(Context->WindowHandle, &clientRect);

    if (TabArea)
    {
        TabArea->left = clientRect.left + padding;
        TabArea->top = clientRect.top + padding;
        TabArea->right = clientRect.right - padding;
        TabArea->bottom = clientRect.bottom - padding;

        if (FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_CLOSE_BUTTON))
            TabArea->bottom -= buttonHeight + padding;
    }

    if (ButtonRect)
    {
        ButtonRect->left = clientRect.right - padding - buttonWidth;
        ButtonRect->top = clientRect.bottom - padding - buttonHeight;
        ButtonRect->right = ButtonRect->left + buttonWidth;
        ButtonRect->bottom = ButtonRect->top + buttonHeight;
    }
}

VOID PhPropSheetNewLayout(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    RECT tabRect;
    RECT stripRect;
    RECT pageRect;
    RECT buttonRect;
    PPH_PROPSHEETNEW_PAGE current;
    HDWP defer;
    BOOLEAN hasCloseButton = (Context->Sheet.Flags & PH_PROPSHEETNEW_CLOSE_BUTTON) != 0;
#ifndef PH_PROPSHEETNEW_REDRAW_FIX
    BOOLEAN tabResized = FALSE;
#endif
    BOOLEAN deferFailed = FALSE;

    if (!Context->Initialized)
        return;
    if (Context->LayoutInProgress)
        return;

    PhPropSheetNewGetChromeRects(Context, &tabRect, &buttonRect);
    current = PhPropSheetNewPageAt(Context, Context->CurrentIndex);

    pageRect = tabRect;
    stripRect = tabRect;

    Context->LayoutInProgress = TRUE;

    // TCM_ADJUSTRECT records the complete logical area in TabNew and returns
    // the page rectangle. The physical TabNew window occupies only the strip.
    if (Context->TabControl)
    {
        ULONG side;

        TabCtrl_AdjustRect(Context->TabControl, FALSE, &pageRect);
        side = PhTabNew_GetSide(Context->TabControl);

        switch (side)
        {
        case TNS_BOTTOM:
            stripRect.top = pageRect.bottom;
            break;
        case TNS_LEFT:
            stripRect.right = pageRect.left;
            break;
        case TNS_RIGHT:
            stripRect.left = pageRect.right;
            break;
        case TNS_TOP:
        default:
            stripRect.bottom = pageRect.top;
            break;
        }

#ifndef PH_PROPSHEETNEW_REDRAW_FIX
        tabResized = !!
#endif
        SetWindowPos(
            Context->TabControl,
            NULL,
            stripRect.left,
            stripRect.top,
            stripRect.right - stripRect.left,
            stripRect.bottom - stripRect.top,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW
            );
    }

    // Publish the derived page area so PhPropSheetNewGetPageRect (and therefore
    // page creation and page switching) never has to re-query the tab control's
    // own cached layout, which is not valid until the tab has items. Degenerate
    // rectangles are discarded so a stale-but-valid area is preferred over one
    // that would collapse the page to nothing. (dmex)
    if (pageRect.right > pageRect.left && pageRect.bottom > pageRect.top)
        Context->PageRect = pageRect;

    defer = BeginDeferWindowPos(1);
    deferFailed = !defer;

    if (hasCloseButton && Context->CloseButton)
    {
        if (defer)
        {
            HDWP nextDefer = DeferWindowPos(
                defer,
                Context->CloseButton,
                NULL,
                buttonRect.left,
                buttonRect.top,
                buttonRect.right - buttonRect.left,
                buttonRect.bottom - buttonRect.top,
                SWP_NOZORDER | SWP_NOACTIVATE
                );

            if (nextDefer)
                defer = nextDefer;
            else
            {
                defer = NULL;
                deferFailed = TRUE;
            }
        }
    }

    if (defer && !EndDeferWindowPos(defer))
        deferFailed = TRUE;

    if (deferFailed)
    {
        if (hasCloseButton && Context->CloseButton)
        {
            SetWindowPos(
                Context->CloseButton,
                NULL,
                buttonRect.left,
                buttonRect.top,
                buttonRect.right - buttonRect.left,
                buttonRect.bottom - buttonRect.top,
                SWP_NOZORDER | SWP_NOACTIVATE
                );
        }
    }

    // Position the active page outside the deferred batch via a direct
    // SetWindowPos. Queuing the page move alongside the Close button in a single
    // DeferWindowPos pass can drop the reposition silently, so the page would
    // not follow the tab on resize (see PhPropSheetNewSelectPage).
    if (current && current->DialogHandle)
    {
        SetWindowPos(
            current->DialogHandle,
            NULL,
            pageRect.left,
            pageRect.top,
            pageRect.right - pageRect.left,
            pageRect.bottom - pageRect.top,
            SWP_NOZORDER | SWP_NOACTIVATE
            );

        PhPropSheetNewPageLayout(current->DialogHandle);
    }

#ifdef PH_PROPSHEETNEW_REDRAW_FIX
    if (Context->TabControl)
    {
        // No RDW_ERASE: TabNew paints its whole client from a back buffer, so a
        // separate erase pass only renders the strip twice per resize step. (dmex)
        RedrawWindow(
            Context->TabControl,
            NULL,
            NULL,
#ifdef PH_PROPSHEETNEW_REDRAW_UPDATENOW
            RDW_INVALIDATE | RDW_UPDATENOW
#else
            RDW_INVALIDATE
#endif
            );
    }

    // The host class omits CS_HREDRAW/CS_VREDRAW, so growing the window does not
    // invalidate the host's own client margins (the padding strips around the tab
    // control). Invalidate the uncovered right/bottom strips so WM_ERASEBKGND
    // repaints them; leaving them stale renders as garbage past the tab's edge.
    {
        RECT clientRect;
        RECT rightStrip;
        RECT bottomStrip;

        PhGetClientRect(Context->WindowHandle, &clientRect);

        PhSetRect(&rightStrip, tabRect.right, clientRect.top, clientRect.right, clientRect.bottom);
        PhSetRect(&bottomStrip, clientRect.left, tabRect.bottom, clientRect.right, clientRect.bottom);

        if (rightStrip.right > rightStrip.left)
            PhInvalidateRect(Context->WindowHandle, &rightStrip, TRUE);
        if (bottomStrip.bottom > bottomStrip.top)
            PhInvalidateRect(Context->WindowHandle, &bottomStrip, TRUE);
    }
#else
    if (tabResized)
    {
        PhInvalidateRect(
            Context->TabControl,
            NULL,
            FALSE
            );
    }
#endif

    Context->LayoutInProgress = FALSE;
}

// ---------------------------------------------------------------------------
// Page switching — DeferWindowPos batch mirroring mainwnd.c
// ---------------------------------------------------------------------------

LONG_PTR PhPropSheetNewSendPageNotify(
    _In_ PPH_PROPSHEETNEW_PAGE Page,
    _In_ ULONG Code
    )
{
    NMHDR header;

    if (!Page || !Page->DialogHandle)
        return 0;

    memset(&header, 0, sizeof(NMHDR));
    header.hwndFrom = Page->DialogHandle;
    header.idFrom = 0;
    header.code = Code;

    SetWindowLongPtr(Page->DialogHandle, DWLP_MSGRESULT, 0);
    SendMessage(Page->DialogHandle, WM_NOTIFY, 0, (LPARAM)&header);

    return GetWindowLongPtr(Page->DialogHandle, DWLP_MSGRESULT);
}

BOOLEAN PhPropSheetNewSelectPage(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ LONG NewIndex,
    _In_ BOOLEAN KillActive
    )
{
    HDWP defer;
    RECT pageRect;
    PPH_PROPSHEETNEW_PAGE current;
    PPH_PROPSHEETNEW_PAGE previous;
    ULONG i;
    BOOLEAN deferFailed = FALSE;

    if (NewIndex < 0 || (ULONG)NewIndex >= Context->PageCount)
        return FALSE;
    if (NewIndex == Context->CurrentIndex)
        return TRUE;

    previous = PhPropSheetNewPageAt(Context, Context->CurrentIndex);

    if (KillActive && previous && previous->DialogHandle)
    {
        if (PhPropSheetNewSendPageNotify(previous, PSN_KILLACTIVE))
            return FALSE;
    }

    current = &Context->Pages[NewIndex];

    // Lazy-create the incoming page's dialog before the batch so we can
    // position it inside the same DeferWindowPos pass.
    if (!current->DialogHandle)
    {
        PhPropSheetNewCreatePageDialog(Context, current);
    }

    if (current->DialogHandle)
        ShowWindow(current->DialogHandle, SW_HIDE);

    PhPropSheetNewGetPageRect(Context, &pageRect);

    defer = BeginDeferWindowPos(Context->PageCount + 1);
    deferFailed = !defer;

    for (i = 0; i < Context->PageCount; i++)
    {
        PPH_PROPSHEETNEW_PAGE page = &Context->Pages[i];

        if (!page->DialogHandle)
            continue;

        if ((INT)i == NewIndex)
        {
            // Reposition outside the deferred batch because User32 can drop
            // moves mixed with sibling SWP_HIDEWINDOW operations.
            SetWindowPos(
                page->DialogHandle,
                NULL,
                pageRect.left,
                pageRect.top,
                pageRect.right - pageRect.left,
                pageRect.bottom - pageRect.top,
                SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOCOPYBITS
                );
        }
        else
        {
            if (defer)
            {
                HDWP nextDefer;

                nextDefer = DeferWindowPos(
                    defer,
                    page->DialogHandle,
                    NULL,
                    0, 0, 0, 0,
                    PHP_SWP_HIDEWINDOW_ONLY
                    );

                if (nextDefer)
                {
                    defer = nextDefer;
                }
                else
                {
                    defer = NULL;
                    deferFailed = TRUE;

                    ShowWindow(page->DialogHandle, SW_HIDE);
                }
            }
            else
            {
                ShowWindow(page->DialogHandle, SW_HIDE);
            }
        }
    }

    if (defer && !EndDeferWindowPos(defer))
        deferFailed = TRUE;

    if (deferFailed)
    {
        for (i = 0; i < Context->PageCount; i++)
        {
            PPH_PROPSHEETNEW_PAGE page = &Context->Pages[i];

            if ((INT)i == NewIndex || !page->DialogHandle)
                continue;

            ShowWindow(page->DialogHandle, SW_HIDE);
        }
    }

    Context->CurrentIndex = NewIndex;

    // Show the now-positioned new page explicitly so WM_SHOWWINDOW fires.
    if (current->DialogHandle)
    {
        // Lay the page out and notify activation while it is still hidden so the
        // first visible frame is final. This mirrors the create-time ordering
        // (layout while hidden, then show) and avoids a post-show relayout that
        // would repaint the whole page after it is already on-screen.
        PhPropSheetNewPageLayout(current->DialogHandle);
        PhPropSheetNewSendPageNotify(current, PSN_SETACTIVE);

        // Show only after activation and geometry are ready. WM_SETREDRAW is
        // not a subtree presentation lock and may itself change WS_VISIBLE.
        ShowWindow(current->DialogHandle, SW_SHOW);
        RedrawWindow(
            current->DialogHandle,
            NULL,
            NULL,
            RDW_INVALIDATE | RDW_ERASE | RDW_FRAME | RDW_ALLCHILDREN |
                (IsWindowVisible(Context->WindowHandle) ? RDW_UPDATENOW : 0)
            );

        if (IsWindowVisible(Context->WindowHandle))
            SetFocus(current->DialogHandle);
    }

    return TRUE;
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

VOID PhPropSheetNewRestoreState(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    ULONG initialIndex = 0;
    BOOLEAN placementRestored = FALSE;
    RECT windowRect;

    if (FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_SAVE_PLACEMENT) &&
        (Context->Sheet.SettingNamePosition || Context->Sheet.SettingNameSize))
    {
        placementRestored = PhLoadWindowPlacementFromSetting(
            Context->Sheet.SettingNamePosition,
            Context->Sheet.SettingNameSize,
            Context->WindowHandle
            );
    }

    // No saved placement (first run or reset settings) leaves the window at
    // CW_USEDEFAULT, so fall back to centering on the parent. (dmex)
    if (!placementRestored && FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_CENTER))
    {
        PhCenterWindow(Context->WindowHandle, Context->Sheet.ParentWindow);
    }

    // Keep the window fully inside the nearest monitor work area (monitor
    // removed, resolution changed, or a parent partially offscreen). (dmex)
    if (PhGetWindowRect(Context->WindowHandle, &windowRect))
    {
        PH_RECTANGLE windowRectangle;

        PhRectToRectangle(&windowRectangle, &windowRect);
        PhAdjustRectangleToWorkingArea(NULL, &windowRectangle);

        if (windowRectangle.Left != windowRect.left ||
            windowRectangle.Top != windowRect.top ||
            windowRectangle.Width != windowRect.right - windowRect.left ||
            windowRectangle.Height != windowRect.bottom - windowRect.top)
        {
            MoveWindow(
                Context->WindowHandle,
                windowRectangle.Left,
                windowRectangle.Top,
                windowRectangle.Width,
                windowRectangle.Height,
                FALSE
                );
        }
    }

    if (FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_SAVE_ACTIVE_PAGE) &&
        Context->Sheet.SettingNameActivePage)
    {
        PPH_STRING saved = PhGetStringSetting(Context->Sheet.SettingNameActivePage);

        if (saved && !PhIsNullOrEmptyString(saved))
        {
            for (ULONG i = 0; i < Context->PageCount; i++)
            {
                PCWSTR pageId = Context->Pages[i].Id ? Context->Pages[i].Id : Context->Pages[i].Name;

                if (pageId && PhEqualStringZ(saved->Buffer, (PWSTR)pageId, TRUE))
                {
                    initialIndex = (LONG)i;
                    break;
                }
            }
        }

        if (saved)
        {
            PhDereferenceObject(saved);
        }
    }

    if (Context->PageCount > 0 && Context->CurrentIndex < 0)
    {
        Context->CurrentIndex = -1;
        if (Context->TabControl)
            PhTabNew_SetCurSel(Context->TabControl, initialIndex);
        PhPropSheetNewSelectPage(Context, initialIndex, TRUE);
    }
}

VOID PhPropSheetNewSaveState(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context
    )
{
    if (FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_SAVE_PLACEMENT) &&
        (Context->Sheet.SettingNamePosition || Context->Sheet.SettingNameSize))
    {
        PhSaveWindowPlacementToSetting(
            Context->Sheet.SettingNamePosition,
            Context->Sheet.SettingNameSize,
            Context->WindowHandle
            );
    }

    if ((FlagOn(Context->Sheet.Flags, PH_PROPSHEETNEW_SAVE_ACTIVE_PAGE)) &&
        Context->Sheet.SettingNameActivePage)
    {
        PPH_PROPSHEETNEW_PAGE current = PhPropSheetNewPageAt(Context, Context->CurrentIndex);

        if (current && (current->Id || current->Name))
        {
            PhSetStringSetting(Context->Sheet.SettingNameActivePage, current->Id ? current->Id : current->Name);
        }
    }
}

static BOOLEAN PhpPropSheetNewHandleKeyboardNavigation(
    _In_ PPH_PROPSHEETNEW_CONTEXT Context,
    _In_ PMSG Message
    )
{
    LONG newIndex;

    if (!Context || !Message || !Context->TabControl)
        return FALSE;
    if (Message->hwnd != Context->WindowHandle && !IsChild(Context->WindowHandle, Message->hwnd))
        return FALSE;
    if (Message->message != WM_KEYDOWN)
        return FALSE;
    if (Message->wParam != VK_TAB)
        return FALSE;
    if (!PhGetKeyState(VK_CONTROL))
        return FALSE;
    if (Context->PageCount <= 1)
        return TRUE;

    newIndex = Context->CurrentIndex;

    if (newIndex < 0 || (ULONG)newIndex >= Context->PageCount)
        newIndex = 0;
    else if (PhGetKeyState(VK_SHIFT))
        newIndex = newIndex > 0 ? newIndex - 1 : (LONG)Context->PageCount - 1;
    else
        newIndex = (ULONG)newIndex + 1 < Context->PageCount ? newIndex + 1 : 0;

    PhTabNew_SetCurSel(Context->TabControl, newIndex);

    return TRUE;
}

LRESULT CALLBACK PhPropSheetNewWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_PROPSHEETNEW_CONTEXT context = (PPH_PROPSHEETNEW_CONTEXT)PhGetWindowContextEx(WindowHandle);

    // Messages dispatched before WM_NCCREATE (and anything arriving after
    // WM_NCDESTROY has cleared the slot) have no context; every case below
    // dereferences it unconditionally. (dmex)
    if (!context && WindowMessage != WM_NCCREATE)
        return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

    switch (WindowMessage)
    {
    case WM_NCCREATE:
        {
            CREATESTRUCT *cs = (CREATESTRUCT *)lParam;

            context = (PPH_PROPSHEETNEW_CONTEXT)cs->lpCreateParams;
            context->WindowHandle = WindowHandle;
            context->WindowDpi = PhGetWindowDpi(WindowHandle);
            context->CurrentIndex = -1;

            PhSetWindowContextEx(WindowHandle, context);
        }
        break;
    case WM_CREATE:
        {
            RECT windowRect;
            RECT tabArea;
            RECT buttonRect;
            ULONG tabStyle;
            ULONG i;

            PhPropSheetNewInitializeMinimumSize(context);

            // The initial size is not derived from the minimum, so the host can
            // be created below it and the first resize would snap it larger.
            // RestoreState recenters after this when no placement was saved.
            if (PhGetWindowRect(WindowHandle, &windowRect))
            {
                LONG width = windowRect.right - windowRect.left;
                LONG height = windowRect.bottom - windowRect.top;

                if (width < context->MinimumSize.cx || height < context->MinimumSize.cy)
                {
                    SetWindowPos(
                        WindowHandle,
                        NULL,
                        0,
                        0,
                        max(width, context->MinimumSize.cx),
                        max(height, context->MinimumSize.cy),
                        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE
                        );
                }
            }

            // Create the chrome at its real geometry rather than 0x0. A control
            // sized 0x0 has an empty client rect, and helpers such as
            // PhGetClientRect treat that as failure - which previously left the
            // tab unable to compute its own strip thickness. (dmex)
            PhPropSheetNewGetChromeRects(context, &tabArea, &buttonRect);

            tabStyle = WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | WS_TABSTOP;
            tabStyle |= (context->Sheet.Layout == PhPropSheetNewLayoutLeft) ? TNS_LEFT : TNS_TOP;

            context->TabControl = PhCreateWindow(
                PH_TABNEW_CLASSNAME,
                NULL,
                tabStyle,
                tabArea.left,
                tabArea.top,
                tabArea.right - tabArea.left,
                tabArea.bottom - tabArea.top,
                WindowHandle,
                NULL,
                NtCurrentImageBase(),
                NULL
                );

            if (context->TabControl)
            {
                PhTabNew_SetSkin(context->TabControl, context->Sheet.Skin);
            }

            // Optional Close button (anchored bottom-right in PhPropSheetNewLayout).
            if (FlagOn(context->Sheet.Flags, PH_PROPSHEETNEW_CLOSE_BUTTON))
            {
                context->CloseButton = PhCreateWindow(
                    WC_BUTTON,
                    L"Close",
                    WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_TABSTOP | BS_PUSHBUTTON,
                    buttonRect.left,
                    buttonRect.top,
                    buttonRect.right - buttonRect.left,
                    buttonRect.bottom - buttonRect.top,
                    WindowHandle,
                    (HMENU)IDCANCEL,
                    NtCurrentImageBase(),
                    NULL
                    );

                PhPropSheetNewUpdateFont(context);
            }

            context->Initialized = TRUE;

            // Position the tab + Close button at their initial inset rects
            // BEFORE firing the Initialized callback. Callers that register
            // these windows with a layout manager (e.g. procprp) need them
            // already sized so the captured anchor margins are correct —
            // otherwise the manager will shrink them on every resize.
            PhPropSheetNewLayout(context);

            // Fire the post-create callback BEFORE any pages are created so
            // the caller can set up shared state (layout manager, theming,
            // etc.) that page WM_INITDIALOG handlers depend on.
            if (context->Sheet.Initialized)
                context->Sheet.Initialized(WindowHandle, context->Sheet.Context);

            // Insert tab strip items (no dialogs created yet).
            if (context->TabControl)
            {
                SendMessage(context->TabControl, WM_SETREDRAW, FALSE, 0);

                for (i = 0; i < context->PageCount; i++)
                {
                    PPH_PROPSHEETNEW_PAGE page = &context->Pages[i];
                    PH_TABNEW_INSERTITEM item;

                    item.Text = (PWSTR)page->Name;
                    item.ImageIndex = -1;
                    item.Param = (LPARAM)page;

                    PhTabNew_InsertItem(context->TabControl, -1, &item);
                }

                SendMessage(context->TabControl, WM_SETREDRAW, TRUE, 0);
            }

            // Eager page dialog creation (page WM_INITDIALOG runs here).
            for (i = 0; i < context->PageCount; i++)
            {
                PPH_PROPSHEETNEW_PAGE page = &context->Pages[i];

                if (page->Flags & PH_PROPSHEETNEW_PAGE_EAGER)
                {
                    PhPropSheetNewCreatePageDialog(context, page);
                    if (page->DialogHandle)
                        ShowWindow(page->DialogHandle, SW_HIDE);
                }
            }

            PhPropSheetNewLayout(context);
            PhPropSheetNewRestoreState(context);
        }
        break;
    case WM_NCDESTROY:
        {
            PhRemoveWindowContextEx(WindowHandle);

            if (!context->Modal)
            {
                if (context->Builder)
                    PhDereferenceObject(context->Builder);

                PhFree(context->Pages);
                PhFree(context);
            }
        }
        break;
    case WM_DESTROY:
        {
            context->QuitRequested = TRUE;

            PhPropSheetNewSaveState(context);

            for (ULONG i = 0; i < context->PageCount; i++)
            {
                if (context->Pages[i].DialogHandle)
                {
                    PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT layoutContext;

                    layoutContext = PhGetWindowContext(
                        context->Pages[i].DialogHandle,
                        PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT
                        );

                    if (layoutContext)
                    {
                        PhRemoveWindowContext(
                            context->Pages[i].DialogHandle,
                            PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT
                            );
                        PhDeleteLayoutManager(&layoutContext->LayoutManager);
                        PhFree(layoutContext);
                    }

                    DestroyWindow(context->Pages[i].DialogHandle);
                    context->Pages[i].DialogHandle = NULL;
                }
            }

            if (context->Font)
            {
                DeleteFont(context->Font);
                context->Font = NULL;
            }
        }
        break;
    case WM_SIZE:
        {
            if (!IsMinimized(WindowHandle))
            {
                PhPropSheetNewLayout(context);
            }
        }
        break;
    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT clipRect;

            if (GetClipBox(hdc, &clipRect) > NULLREGION)
            {
                FillRect(hdc, &clipRect, PhGetThemeWindowBackgroundBrush());
            }
        }
        return TRUE;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
        {
            if (PhThemeWindowUseDarkBackground())
            {
                LONG type;

                switch (WindowMessage)
                {
                case WM_CTLCOLORBTN:
                    type = CTLCOLOR_BTN;
                    break;
                case WM_CTLCOLORDLG:
                    type = CTLCOLOR_DLG;
                    break;
                default:
                    type = CTLCOLOR_STATIC;
                    break;
                }

                return (LRESULT)PhWindowThemeControlColor(WindowHandle, (HDC)wParam, (HWND)lParam, type);
            }
        }
        break;
    case WM_SIZING:
        {
            PhResizingMinimumSize(
                (PRECT)lParam,
                wParam,
                context->MinimumSize.cx,
                context->MinimumSize.cy
                );
        }
        return TRUE;
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        {
            PhUpdateWindowClassBackground(WindowHandle);
            PhInvalidateRect(WindowHandle, NULL, FALSE);
        }
        break;
    case WM_DPICHANGED:
        {
            PRECT newRect = (PRECT)lParam;
            LONG width;
            LONG height;

            context->WindowDpi = LOWORD(wParam);
            PhPropSheetNewUpdateMinimumSize(context);
            PhPropSheetNewUpdateFont(context);

            width = newRect->right - newRect->left;
            height = newRect->bottom - newRect->top;

            if (width < context->MinimumSize.cx)
                width = context->MinimumSize.cx;
            if (height < context->MinimumSize.cy)
                height = context->MinimumSize.cy;

            SetWindowPos(
                WindowHandle,
                NULL,
                newRect->left,
                newRect->top,
                width,
                height,
                SWP_NOZORDER | SWP_NOACTIVATE
                );

            PhPropSheetNewSendDpiChangedAfterParent(WindowHandle, wParam, lParam);
            PhPropSheetNewLayout(context);
        }
        return 0;
    case WM_NOTIFY:
        {
            NMHDR *hdr = (NMHDR *)lParam;

            if (hdr->hwndFrom == context->TabControl)
            {
                switch (hdr->code)
                {
                case PHTNN_SELCHANGING:
                    {
                        PPH_PROPSHEETNEW_PAGE page;

                        page = PhPropSheetNewPageAt(context, context->CurrentIndex);

                        if (page && page->DialogHandle)
                            return PhPropSheetNewSendPageNotify(page, PSN_KILLACTIVE) ? TRUE : FALSE;
                    }
                    break;
                case PHTNN_SELCHANGED:
                    {
                        LONG sel = PhTabNew_GetCurSel(context->TabControl);

                        PhPropSheetNewSelectPage(context, sel, FALSE);
                    }
                    break;
                case PHTNN_LAYOUT:
                    {
                        if (!context->LayoutInProgress)
                        {
                            PhPropSheetNewLayout(context);
                        }
                    }
                    break;
                }
            }
        }
        break;
    case WM_COMMAND:
        {
            if (GET_WM_COMMAND_HWND(wParam, lParam) == context->CloseButton && context->Sheet.Flags & PH_PROPSHEETNEW_CLOSE_BUTTON)
            {
                PostMessage(WindowHandle, WM_CLOSE, 0, 0);
                return 0;
            }
        }
        break;
    case WM_CLOSE:
        {
            context->ModalResult = IDCANCEL;
            context->QuitRequested = TRUE;
            DestroyWindow(WindowHandle);
        }
        return 0;
    case PSM_GETTABCONTROL:
        return (LRESULT)(context ? context->TabControl : NULL);
    case PSM_GETCURRENTPAGEHWND:
        {
            PPH_PROPSHEETNEW_PAGE page;

            if (!context)
                return (LRESULT)NULL;

            page = PhPropSheetNewPageAt(context, context->CurrentIndex);
            return (LRESULT)(page ? page->DialogHandle : NULL);
        }
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

PPH_PROPSHEETNEW_BUILDER PhPropSheetNewBuilderCreate(
    _In_ PPH_PROPSHEETNEW Sheet
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    PPH_PROPSHEETNEW_BUILDER builder;

    if (PhBeginInitOnce(&initOnce))
    {
        PhPropSheetNewBuilderType = PhCreateObjectType(
            L"PhPropSheetNewBuilder",
            0,
            PhPropSheetNewBuilderDeleteProcedure
            );
        PhEndInitOnce(&initOnce);
    }

    builder = PhCreateObjectZero(sizeof(PH_PROPSHEETNEW_BUILDER), PhPropSheetNewBuilderType);
    builder->Sheet = *Sheet;
    builder->Caption = PhCreateString(Sheet->Caption ? Sheet->Caption : L"");
    builder->Sheet.Caption = builder->Caption->Buffer;
    builder->Sheet.Pages = NULL;
    builder->Sheet.PageCount = 0;
    builder->Pages = PhCreateList(4);

    return builder;
}

BOOLEAN PhPropSheetNewBuilderAddPage(
    _Inout_ PPH_PROPSHEETNEW_BUILDER Builder,
    _In_ PPH_PROPSHEETNEW_PAGE_DESCRIPTOR Descriptor
    )
{
    PPH_PROPSHEETNEW_BUILDER_PAGE page;

    if (!Builder || !Descriptor || !Descriptor->Name || !Descriptor->Template || !Descriptor->DialogProc)
        return FALSE;

    page = PhAllocateZero(sizeof(PH_PROPSHEETNEW_BUILDER_PAGE));
    page->Id = PhCreateString(Descriptor->Id ? Descriptor->Id : Descriptor->Name);
    page->Name = PhCreateString(Descriptor->Name);
    page->Page.Id = page->Id->Buffer;
    page->Page.Name = page->Name->Buffer;
    page->Page.Instance = Descriptor->Instance;
    page->Page.Template = Descriptor->Template;
    page->Page.DialogProc = Descriptor->DialogProc;
    page->Page.Parameter = Descriptor->Context;
    page->Page.Flags = Descriptor->Flags;
    page->DeleteContext = Descriptor->DeleteContext;
    PhAddItemList(Builder->Pages, page);

    return TRUE;
}

HWND PhPropSheetNewBuilderShow(
    _Inout_ PPH_PROPSHEETNEW_BUILDER Builder
    )
{
    PPH_PROPSHEETNEW_CONTEXT context;
    PPH_PROPSHEETNEW_PAGE pages;
    HWND windowHandle;
    ULONG i;

    if (!Builder || Builder->Pages->Count == 0)
        return NULL;

    pages = PhAllocateZero(sizeof(PH_PROPSHEETNEW_PAGE) * Builder->Pages->Count);

    for (i = 0; i < Builder->Pages->Count; i++)
        pages[i] = ((PPH_PROPSHEETNEW_BUILDER_PAGE)Builder->Pages->Items[i])->Page;

    Builder->Sheet.Pages = pages;
    Builder->Sheet.PageCount = Builder->Pages->Count;
    windowHandle = PhPropSheetNewCreate(&Builder->Sheet, FALSE, &context);
    Builder->Sheet.Pages = NULL;
    Builder->Sheet.PageCount = 0;
    PhFree(pages);

    if (windowHandle)
    {
        context->Builder = PhReferenceObject(Builder);
        ShowWindow(windowHandle, SW_SHOW);
        PhUpdateWindow(windowHandle);
    }

    return windowHandle;
}

INT_PTR PhPropSheetNewBuilderShowModal(
    _Inout_ PPH_PROPSHEETNEW_BUILDER Builder
    )
{
    PPH_PROPSHEETNEW_PAGE pages;
    INT_PTR result;
    ULONG i;

    if (!Builder || Builder->Pages->Count == 0)
        return -1;

    pages = PhAllocateZero(sizeof(PH_PROPSHEETNEW_PAGE) * Builder->Pages->Count);

    for (i = 0; i < Builder->Pages->Count; i++)
        pages[i] = ((PPH_PROPSHEETNEW_BUILDER_PAGE)Builder->Pages->Items[i])->Page;

    Builder->Sheet.Pages = pages;
    Builder->Sheet.PageCount = Builder->Pages->Count;
    result = PhPropSheetNewShowModal(&Builder->Sheet);
    Builder->Sheet.Pages = NULL;
    Builder->Sheet.PageCount = 0;
    PhFree(pages);

    return result;
}

VOID PhPropSheetNewBuilderDestroy(
    _In_opt_ PPH_PROPSHEETNEW_BUILDER Builder
    )
{
    if (Builder)
        PhDereferenceObject(Builder);
}

VOID NTAPI PhPropSheetNewBuilderDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_PROPSHEETNEW_BUILDER Builder = Object;
    ULONG i;

    for (i = 0; i < Builder->Pages->Count; i++)
    {
        PPH_PROPSHEETNEW_BUILDER_PAGE page = Builder->Pages->Items[i];

        if (page->DeleteContext)
            page->DeleteContext(page->Page.Parameter);

        PhDereferenceObject(page->Id);
        PhDereferenceObject(page->Name);
        PhFree(page);
    }

    PhDereferenceObject(Builder->Pages);
    PhDereferenceObject(Builder->Caption);
}

PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT PhpPropSheetNewGetPageLayoutContext(
    _In_ HWND PageWindow
    )
{
    PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT context;

    context = PhGetWindowContext(PageWindow, PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT);

    if (!context)
    {
        context = PhAllocateZero(sizeof(PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT));
        PhInitializeLayoutManager(&context->LayoutManager, PageWindow);
        PhSetWindowContext(PageWindow, PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT, context);
    }

    return context;
}

PPH_LAYOUT_ITEM PhPropSheetNewPageAddLayoutItem(
    _In_ HWND PageWindow,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor
    )
{
    return PhPropSheetNewPageAddLayoutItemEx(
        PageWindow,
        Handle,
        ParentItem,
        Anchor,
        NULL,
        NULL
        );
}

PPH_LAYOUT_ITEM PhPropSheetNewPageAddLayoutItemEx(
    _In_ HWND PageWindow,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor,
    _In_opt_ PVOID Instance,
    _In_opt_ PCWSTR Template
    )
{
    PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT context;
    RECT originalPageRect;
    RECT originalPageSize;
    RECT margin;
    PDLGTEMPLATEEX dialogTemplate;

    context = PhpPropSheetNewGetPageLayoutContext(PageWindow);

    // Fall back to the page's stored dialog template (seeded in
    // PhPropSheetNewCreatePageDialog) when the caller didn't pass one. This lets
    // the common 4-arg PhPropSheetNewPageAddLayoutItem callers (e.g. procprp's
    // PhAddPropPageLayoutItem) capture margins relative to the design template
    // size, so the page can be positioned at its full page-rect size before
    // registration instead of registering at template size and reflowing.
    if (!Instance)
        Instance = context->Instance;
    if (!Template)
        Template = context->Template;

    if (Handle == PageWindow || ParentItem == PH_PROPSHEETNEW_PAGE_LAYOUT_PARENT)
        return &context->LayoutManager.RootItem;

    if (Instance && Template && NT_SUCCESS(PhLoadResource(Instance, Template, RT_DIALOG, NULL, &dialogTemplate)))
    {
        memset(&originalPageSize, 0, sizeof(originalPageSize));
        originalPageSize.right = dialogTemplate->cx;
        originalPageSize.bottom = dialogTemplate->cy;
        MapDialogRect(PageWindow, &originalPageSize);

        PhGetWindowRect(PageWindow, &originalPageRect);
        originalPageRect.right = originalPageRect.left + originalPageSize.right;
        originalPageRect.bottom = originalPageRect.top + originalPageSize.bottom;

        PhGetWindowRect(Handle, &margin);
        PhMapRect(&margin, &margin, &originalPageRect);
        PhConvertRect(&margin, &originalPageRect);

        return PhAddLayoutItemEx(
            &context->LayoutManager,
            Handle,
            ParentItem,
            Anchor,
            &margin
            );
    }

    return PhAddLayoutItem(&context->LayoutManager, Handle, ParentItem, Anchor);
}

VOID PhPropSheetNewPageLayout(
    _In_ HWND PageWindow
    )
{
    PPH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT context;

    context = PhGetWindowContext(PageWindow, PH_PROPSHEETNEW_PAGE_LAYOUT_CONTEXT_SLOT);

    if (context)
    {
        PhLayoutManagerUpdate(&context->LayoutManager, PhGetWindowDpi(PageWindow));
        PhLayoutManagerLayout(&context->LayoutManager);
    }
}

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

HWND PhPropSheetNewCreate(
    _In_ PPH_PROPSHEETNEW Sheet,
    _In_ BOOLEAN Modal,
    _Out_opt_ PPH_PROPSHEETNEW_CONTEXT* OutContext
    )
{
    static ATOM windowAtom = INVALID_ATOM;
    PPH_PROPSHEETNEW_CONTEXT context;
    HWND hwnd;
    ULONG style;
    LONG initialX;
    LONG initialY;
    LONG initialCx;
    LONG initialCy;
    LONG initialDpi;
    ULONG i;

    if (Sheet->PageCount == 0 || !Sheet->Pages)
        return NULL;

    context = PhAllocateZero(sizeof(PH_PROPSHEETNEW_CONTEXT));
    context->Sheet = *Sheet;
    context->Modal = !!Modal;
    context->PageCount = Sheet->PageCount;
    context->CurrentIndex = -1;

    context->Pages = PhAllocateZero(sizeof(PH_PROPSHEETNEW_PAGE) * context->PageCount);
    for (i = 0; i < context->PageCount; i++)
        context->Pages[i] = Sheet->Pages[i];

    if (Sheet->ParentWindow)
        initialDpi = PhGetWindowDpi(Sheet->ParentWindow);
    else
        initialDpi = PhGetMonitorDpi(NULL, NULL);

    initialCx = PhPropSheetNewScaleDpi(Sheet->InitialSize.cx > 0 ? Sheet->InitialSize.cx : 520, initialDpi);
    initialCy = PhPropSheetNewScaleDpi(Sheet->InitialSize.cy > 0 ? Sheet->InitialSize.cy : 420, initialDpi);

    style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;

    if (FlagOn(Sheet->Flags, PH_PROPSHEETNEW_RESIZABLE))
    {
        style |= WS_THICKFRAME | WS_MAXIMIZEBOX | WS_MINIMIZEBOX;
    }

    // Create the host at its final position instead of CW_USEDEFAULT (top-left of the screen)
    // so it can never be seen at the default location, whatever shows it before RestoreState
    // runs. RestoreState still refines the placement (minimum size, work area clamping).
    {
        PH_RECTANGLE rectangle = { 0 };

        initialX = CW_USEDEFAULT;
        initialY = CW_USEDEFAULT;

        if (
            FlagOn(Sheet->Flags, PH_PROPSHEETNEW_SAVE_PLACEMENT) &&
            Sheet->SettingNamePosition && Sheet->SettingNameSize
            )
        {
            PhLoadWindowPlacementFromRectangle(
                Sheet->SettingNamePosition,
                Sheet->SettingNameSize,
                &rectangle
                );
            
          
            if (rectangle.Width > 0 && rectangle.Height > 0 && (rectangle.Left || rectangle.Top))
            {
                initialX = rectangle.Left;
                initialY = rectangle.Top;
                initialCx = rectangle.Width;
                initialCy = rectangle.Height;
            }
        }

        if (initialX == CW_USEDEFAULT && FlagOn(Sheet->Flags, PH_PROPSHEETNEW_CENTER))
        {
            PH_RECTANGLE bounds = { 0 };
            RECT parentRect;
            MONITORINFO monitorInfo = { sizeof(MONITORINFO) };

            rectangle.Width = initialCx;
            rectangle.Height = initialCy;

            if (Sheet->ParentWindow &&
                IsWindowVisible(Sheet->ParentWindow) &&
                !IsMinimized(Sheet->ParentWindow) &&
                PhGetWindowRect(Sheet->ParentWindow, &parentRect))
            {
                PhRectToRectangle(&bounds, &parentRect);
            }
            else if (GetMonitorInfo(
                MonitorFromWindow(Sheet->ParentWindow, MONITOR_DEFAULTTOPRIMARY),
                &monitorInfo
                ))
            {
                PhRectToRectangle(&bounds, &monitorInfo.rcWork);
            }

            if (bounds.Width > 0 && bounds.Height > 0)
            {
                PhCenterRectangle(&rectangle, &bounds);
                PhAdjustRectangleToWorkingArea(NULL, &rectangle);
                initialX = rectangle.Left;
                initialY = rectangle.Top;
            }
        }
    }

    if (windowAtom == INVALID_ATOM)
    {
        windowAtom = PhPropSheetNewRegisterClass();
    }

    if (windowAtom == INVALID_ATOM)
    {
        PhShowError(Sheet->ParentWindow, L"Unable to register window class.", L"");
        return NULL;
    }

    // NOTE: WS_EX_CONTROLPARENT must NOT be set on the top-level host. The
    // modal loop drives it through IsDialogMessage, and the dialog manager
    // recurses into any WS_EX_CONTROLPARENT window it walks - on the root
    // window that traversal can loop, leaving the sheet unpainted. Page
    // dialogs get the style in PhPropSheetNewCreatePageDialog, which is
    // where it is actually needed for tab navigation. (dmex)

    hwnd = PhCreateWindowEx(
        MAKEINTATOM(windowAtom),
        Sheet->Caption,
        style,
        0,
        initialX,
        initialY,
        initialCx,
        initialCy,
        Sheet->ParentWindow,
        NULL,
        NtCurrentImageBase(),
        context
        );

    if (!hwnd)
    {
        PhFree(context->Pages);
        PhFree(context);
        if (OutContext)
            *OutContext = NULL;
        return NULL;
    }

    // Refresh the class brush before the first show; the brush captured at
    // registration is deleted on palette changes made while no sheet exists. (dmex)
    PhUpdateWindowClassBackground(hwnd);

    if (Sheet->Icon && !(Sheet->Flags & PH_PROPSHEETNEW_NOICON))
    {
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)Sheet->Icon);
        SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)Sheet->Icon);
    }

    if (OutContext)
        *OutContext = context;

    return hwnd;
}

// ---------------------------------------------------------------------------
// Public entry points
// ---------------------------------------------------------------------------

HWND PhPropSheetNewShow(
    _In_ PPH_PROPSHEETNEW Sheet
    )
{
    HWND windowHandle;

    if (windowHandle = PhPropSheetNewCreate(Sheet, FALSE, NULL))
    {
        ShowWindow(windowHandle, SW_SHOW);
        PhUpdateWindow(windowHandle);
    }

    return windowHandle;
}

INT_PTR PhPropSheetNewShowModal(
    _In_ PPH_PROPSHEETNEW Sheet
    )
{
    PPH_PROPSHEETNEW_CONTEXT context;
    HWND hwnd;
    HWND parentOwner;
    MSG msg;
    INT_PTR result;

    hwnd = PhPropSheetNewCreate(Sheet, TRUE, &context);
    if (!hwnd || !context)
        return -1;

    parentOwner = Sheet->ParentWindow;

    if (parentOwner)
    {
        EnableWindow(parentOwner, FALSE);
    }

    ShowWindow(hwnd, SW_SHOW);
    PhUpdateWindow(hwnd);

    while (GetMessage(&msg, NULL, 0, 0))
    {
        if (context->QuitRequested) // && !IsWindow(hwnd))
            break;

        if (context->Sheet.PreTranslateMessage &&
            context->Sheet.PreTranslateMessage(hwnd, &msg, context->Sheet.Context))
        {
            // Message consumed by the caller.
        }
        else if (PhpPropSheetNewHandleKeyboardNavigation(context, &msg))
        {
            // Message consumed by built-in property sheet navigation.
        }
        else if (!IsDialogMessage(hwnd, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }

        if (context->QuitRequested) // && !IsWindow(hwnd))
            break;
    }

    if (parentOwner)
    {
        EnableWindow(parentOwner, TRUE);
        SetForegroundWindow(parentOwner);
    }

    result = context->ModalResult;

    PhFree(context->Pages);
    PhFree(context);

    return result;
}

HWND PhPropSheetNewGetCurrentPage(
    _In_ HWND HostHandle
    )
{
    PPH_PROPSHEETNEW_CONTEXT context = (PPH_PROPSHEETNEW_CONTEXT)PhGetWindowContextEx(HostHandle);
    PPH_PROPSHEETNEW_PAGE page;

    if (!context)
        return NULL;

    page = PhPropSheetNewPageAt(context, context->CurrentIndex);
    return page ? page->DialogHandle : NULL;
}

HWND PhPropSheetNewGetTabControl(
    _In_ HWND HostHandle
    )
{
    PPH_PROPSHEETNEW_CONTEXT context = (PPH_PROPSHEETNEW_CONTEXT)PhGetWindowContextEx(HostHandle);

    return context ? context->TabControl : NULL;
}

BOOLEAN PhPropSheetNewSetCurrentPageByName(
    _In_ HWND HostHandle,
    _In_ PCWSTR Name
    )
{
    PPH_PROPSHEETNEW_CONTEXT context = (PPH_PROPSHEETNEW_CONTEXT)PhGetWindowContextEx(HostHandle);
    ULONG i;

    if (!context || !Name)
        return FALSE;

    for (i = 0; i < context->PageCount; i++)
    {
        if (context->Pages[i].Name &&
            PhEqualStringZ((PWSTR)context->Pages[i].Name, (PWSTR)Name, TRUE))
        {
            if (!PhPropSheetNewSelectPage(context, (LONG)i, TRUE))
                return FALSE;

            if (context->TabControl)
                PhTabNew_SetCurSel(context->TabControl, (LONG)i);
            return TRUE;
        }
    }

    return FALSE;
}

PVOID PhPropSheetNewGetContext(
    _In_ HWND HostHandle
    )
{
    PPH_PROPSHEETNEW_CONTEXT context = (PPH_PROPSHEETNEW_CONTEXT)PhGetWindowContextEx(HostHandle);

    return context ? context->Sheet.Context : NULL;
}
