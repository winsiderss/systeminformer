/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2018-2026
 *
 */

#include <ph.h>
#include <guisup.h>
#include <emenu.h>
#include <treenew.h>
#include <mapldr.h>

#include <dwmapi.h>
#include <uxtheme.h>
#include <vsstyle.h>
#include <vssym32.h>

typedef struct _PHP_THEME_MENU_METRICS
{
    LONG Dpi;
    LONG TextInset;
    LONG TextOffsetY;
    LONG GutterWidth;
    LONG DefaultItemSize;
    LONG ExtraItemWidth;
    LONG ExtraItemHeight;
} PHP_THEME_MENU_METRICS, *PPHP_THEME_MENU_METRICS;

typedef struct _PHP_THEME_WINDOW_CONTEXT
{
    WNDPROC DefaultWindowProc;
    PHP_THEME_MENU_METRICS MenuMetrics;
    LONG MenuBarExtraWidth;
    LONG MenuBarExtraHeight;
    LONG ButtonImageInset;
    LONG ButtonImageSpacing;
} PHP_THEME_WINDOW_CONTEXT, *PPHP_THEME_WINDOW_CONTEXT;

typedef struct _PHP_THEME_LISTVIEW_GROUP_METRICS
{
    LONG FontHeight;
    LONG ButtonSize;
    LONG ButtonMargin;
    LONG ChevronHalfWidth;
    LONG ChevronHalfHeight;
    LONG PenWidth;
    LONG ButtonReserve;
    LONG TextInset;
    LONG RuleGap;
} PHP_THEME_LISTVIEW_GROUP_METRICS, *PPHP_THEME_LISTVIEW_GROUP_METRICS;

typedef struct _PHP_THEME_WINDOW_LISTVIEW_CONTEXT
{
    WNDPROC DefaultWindowProc;
    LONG WindowDpi;
    PHP_THEME_LISTVIEW_GROUP_METRICS GroupMetrics;
} PHP_THEME_WINDOW_LISTVIEW_CONTEXT, *PPHP_THEME_WINDOW_LISTVIEW_CONTEXT;

typedef struct _PHP_THEME_WINDOW_TAB_CONTEXT
{
    WNDPROC DefaultWindowProc;
    LONG WindowDpi;
    BOOLEAN MouseActive;
    POINT CursorPos;
    BOOLEAN Painted;
} PHP_THEME_WINDOW_TAB_CONTEXT, *PPHP_THEME_WINDOW_TAB_CONTEXT;

typedef struct _PHP_THEME_WINDOW_GROUPBOX_CONTEXT
{
    WNDPROC DefaultWindowProc;
    LONG WindowDpi;
    BOOLEAN Painted;
    LONG TextOffsetX;
    LONG TextPadding;
} PHP_THEME_WINDOW_GROUPBOX_CONTEXT, *PPHP_THEME_WINDOW_GROUPBOX_CONTEXT;

typedef struct _PHP_THEME_WINDOW_STATUSBAR_CONTEXT
{
    WNDPROC DefaultWindowProc;
    LONG WindowDpi;
    // legacy bitfield replaced by explicit flags (status kept in Flags field when needed)
    BOOLEAN MouseActive;
    POINT CursorPos;

    HTHEME ThemeHandle;
    ULONG Flags; // status flags for statusbar context (bitfield replacement)
    HRGN NcPaintRegion; // scratch region reused across WM_NCPAINT (dmex)
    LONG TextPadding;
} PHP_THEME_WINDOW_STATUSBAR_CONTEXT, *PPHP_THEME_WINDOW_STATUSBAR_CONTEXT;

#define PHP_THEME_STATUSBAR_FLAG_HOT (1u << 3)
#define PHP_THEME_LISTBOX_FLAG_COMBO (1u << 4) // ComboLBox: the drop-down list of a combo box
#define PHP_THEME_LISTBOX_FLAG_REDRAW_OFF (1u << 5) // the owner turned redraw off with WM_SETREDRAW

typedef struct _PHP_THEME_WINDOW_COMBO_CONTEXT
{
    WNDPROC DefaultWindowProc;
    HTHEME ThemeHandle;
    LONG WindowDpi;
    BOOLEAN MouseActive;
    POINT CursorPos;
    BOOLEAN Painted;
} PHP_THEME_WINDOW_COMBO_CONTEXT, *PPHP_THEME_WINDOW_COMBO_CONTEXT;

typedef struct _PHP_THEME_WINDOW_EDIT_CONTEXT
{
    WNDPROC DefaultWindowProc;
    HWND ParentWindowHandle;
    LONG WindowDpi;

    struct
    {
        ULONG Hot : 1;
        ULONG HotTrack : 1;
        ULONG WindowFocus : 1;
        ULONG ReadOnly : 1;
        ULONG Multiline : 1;
        ULONG NoBorder : 1;
        ULONG Spare : 26;
    };

    HWND PreviousFocusWindowHandle;

    HBRUSH WindowBrush;
    HBRUSH FrameBrush;
    LONG BorderSize;
    HRGN NcPaintRegion; // scratch region reused across WM_NCPAINT (dmex)
} PHP_THEME_WINDOW_EDIT_CONTEXT, *PPHP_THEME_WINDOW_EDIT_CONTEXT;

typedef struct _PHP_THEME_WINDOW_PROGRESS_CONTEXT
{
    WNDPROC DefaultWindowProc;
    LONG WindowDpi;
    BOOLEAN Painted;
} PHP_THEME_WINDOW_PROGRESS_CONTEXT, *PPHP_THEME_WINDOW_PROGRESS_CONTEXT;

typedef struct _PHP_THEME_PAINT_BUFFER
{
    HDC TargetDc;
    HDC PaintDc;
    HDC MemoryDc;
    HBITMAP Bitmap;
    HBITMAP OldBitmap;
    HPAINTBUFFER BufferedPaint;
    RECT Rect;
} PHP_THEME_PAINT_BUFFER, *PPHP_THEME_PAINT_BUFFER;

typedef struct _PHP_THEME_WINDOW_ENUM_CONTEXT
{
    BOOLEAN Reinitialize;
} PHP_THEME_WINDOW_ENUM_CONTEXT, *PPHP_THEME_WINDOW_ENUM_CONTEXT;

VOID PhpInitializeWindowTheme(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN EnableThemeSupport,
    _In_ BOOLEAN IncludeChildren
    );

VOID PhpApplyThemeWindow(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Reinitialize
    );

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpThemeWindowEnumChildWindows(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    );

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpReInitializeThemeWindowEnumChildWindows(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    );

VOID PhpReInitializeThemeDialogWindow(
    _In_ HWND WindowHandle
    );

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
VOID PhpFontZoomInitialize(
    VOID
    );

BOOLEAN CALLBACK PhpThemeWindowForwardSysColorChangeCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    );

LRESULT CALLBACK PhpThemeWindowSubclassProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowGroupBoxSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhThemeWindowGroupBoxExSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowTabControlWndSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowListBoxControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowListViewControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowComboBoxControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowACLUISubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhEditBorderWndSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

LRESULT CALLBACK PhpThemeWindowProgressBarSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

VOID PhpThemeWindowEditThemeChanged(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle
    );

VOID PhpThemeWindowEditRedrawFrame(
    _In_ HWND WindowHandle
    );

VOID PhpThemeWindowEditExcludeClient(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT WindowRect,
    _In_ PRECT ScreenWindowRect
    );

VOID PhpThemeWindowEditPaintNativeFrame(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WNDPROC DefaultWindowProc,
    _In_ WPARAM wParam
    );

BOOLEAN PhpThemeWindowEditPaintFrame(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WPARAM wParam
    );

VOID ThemeWindowRenderClippedGroupBoxControl(
    _In_ PPHP_THEME_WINDOW_GROUPBOX_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect
    );

VOID ThemeWindowRenderProgressBarControl(
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect
    );

VOID ThemeWindowRenderTabControl(
    _In_ PPHP_THEME_WINDOW_TAB_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect,
    _In_ WNDPROC WindowProcedure
    );

VOID ThemeWindowComboBoxExcludeRect(
    _In_ PPHP_THEME_WINDOW_COMBO_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT ClientRect,
    _In_ WNDPROC WindowProcedure
    );

VOID ThemeWindowRenderComboBox(
    _In_ PPHP_THEME_WINDOW_COMBO_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect,
    _In_ WNDPROC WindowProcedure
    );

VOID PhpThemeWindowEditUpdateFrameStyle(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle
    );

VOID PhpUninitializeWindowTheme(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN IncludeProcessWindows,
    _In_ BOOLEAN RedrawRoot
    );

VOID PhWindowThemeSetDarkMode(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN EnableDarkMode
    );
LRESULT CALLBACK PhpThemeWindowDrawListViewGroup(
    _In_ LPNMLVCUSTOMDRAW DrawInfo
);
VOID PhpThemeRefreshBackgroundBrush(
    _In_ COLORREF BackgroundColor
);
VOID PhpThemeCopyPaletteToGlobals(
    _In_ const PH_WINDOW_THEME_PALETTE* Palette
);
VOID PhpThemeUpdateWindowClasses(
    VOID
);
struct _PHP_THEME_BRUSH* PhpThemeGetClassBrush(
    VOID
);

typedef enum _PreferredAppMode
{
    PreferredAppModeDefault,
    PreferredAppModeAllowDark,
    PreferredAppModeForceDark,
    PreferredAppModeForceLight
} PreferredAppMode;

/**
 * Sets the preferred uxtheme app mode to match the current theme and flushes the menu themes.
 * \remarks This function requires Windows 10 RS5 or later.
 */
VOID PhpApplyUxThemeAppMode(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOLEAN (WINAPI *allowDarkModeForApp)(BOOLEAN);
    static PreferredAppMode (WINAPI *setPreferredAppMode)(PreferredAppMode);
    static VOID (WINAPI *flushMenuThemes)(VOID);
    BOOLEAN darkMode;

    if (WindowsVersion < WINDOWS_10_RS5)
        return;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress = PhGetLoaderEntryDllBaseZ(L"uxtheme.dll");

        if (!baseAddress)
            baseAddress = PhLoadLibrary(L"uxtheme.dll");

        if (baseAddress)
        {
            if (WindowsVersion >= WINDOWS_10_19H1)
                setPreferredAppMode = PhGetDllBaseProcedureAddress(baseAddress, NULL, 135);
            else
                allowDarkModeForApp = PhGetDllBaseProcedureAddress(baseAddress, NULL, 135);

            flushMenuThemes = PhGetDllBaseProcedureAddress(baseAddress, NULL, 136);
        }

        PhEndInitOnce(&initOnce);
    }

    darkMode = PhThemeWindowUseDarkBackground();

    if (setPreferredAppMode)
        setPreferredAppMode(!PhEnableThemeSupport ? PreferredAppModeDefault :
            darkMode ? PreferredAppModeForceDark : PreferredAppModeForceLight);
    else if (allowDarkModeForApp)
        allowDarkModeForApp(darkMode);

    if (flushMenuThemes)
        flushMenuThemes();
}

// Win10-RS5 (uxtheme.dll ordinal 139)
BOOL (WINAPI *IsDarkModeAllowedForApp_I)(
    _In_ HWND WindowHandle
    ) = NULL;

#ifdef DEBUG
#define DEBUG_BEGINPAINT_RECT(WindowHandle, RcPaint) \
{\
    RECT rect;\
    PhGetClientRect((WindowHandle), &rect);\
    assert(PhEqualRect(&rect, &(RcPaint)));\
}
#else
#define DEBUG_BEGINPAINT_RECT(RcPaint)
#endif

BOOLEAN PhEnableThemeSupport = FALSE;
BOOLEAN PhEnableThemeAcrylicSupport = FALSE;
BOOLEAN PhEnableThemeAcrylicWindowSupport = FALSE;
BOOLEAN PhEnableThemeNativeButtons = FALSE;
BOOLEAN PhEnableWindowBorderColor = TRUE;
HBRUSH PhThemeWindowBackgroundBrush = NULL;
COLORREF PhThemeWindowForegroundColor = RGB(28, 28, 28);
COLORREF PhThemeWindowBackgroundColor = RGB(0, 0, 0);
COLORREF PhThemeWindowBackground2Color = RGB(0, 0, 0);
COLORREF PhThemeWindowHighlightColor = RGB(128, 128, 128);
COLORREF PhThemeWindowHighlight2Color = RGB(143, 143, 143);
COLORREF PhThemeWindowTextColor = RGB(255, 255, 255);
COLORREF PhThemeWindowDisabledTextColor = RGB(155, 155, 155);
COLORREF PhThemeWindowBorderColor = RGB(95, 95, 95);
COLORREF PhThemeWindowEditColor = RGB(26, 26, 26);
COLORREF PhThemeWindowScrollbarColor = RGB(23, 23, 23);
COLORREF PhThemeWindowFilteredBorderColor = RGB(255, 0, 0);
COLORREF PhThemeWindowProtectedBorderColor = RGB(255, 128, 0);
COLORREF PhThemeWindowFocusBorderColor = RGB(0, 120, 215);
COLORREF PhThemeWindowGroupBoxFrameColor = RGB(45, 45, 45);
COLORREF PhThemeWindowWindowFrameColor = RGB(95, 95, 95);
COLORREF PhThemeWindowEditHotBorderColor = RGB(52, 52, 52);
COLORREF PhThemeWindowEditNormalBorderColor = RGB(45, 45, 45);
COLORREF PhThemeWindowMenuSelectedTextColor = RGB(255, 255, 255);
COLORREF PhThemeWindowMenuDisabledTextColor = RGB(155, 155, 155);

// Reference-counted window class background brush. Every tracked class holds a
// reference to the brush it currently uses, so a brush replaced by a theme change
// is deleted only after the last class has been re-pointed. (dmex)
typedef struct _PHP_THEME_BRUSH
{
    LONG RefCount;
    COLORREF Color;
    HBRUSH Brush;
} PHP_THEME_BRUSH, *PPHP_THEME_BRUSH;

typedef struct _PHP_THEME_WINDOW_CLASS
{
    RTL_ATOM Atom;
    BOOLEAN External;
    PPH_STRING ClassName;
    PPHP_THEME_BRUSH Brush;
} PHP_THEME_WINDOW_CLASS, *PPHP_THEME_WINDOW_CLASS;

PPHP_THEME_WINDOW_CLASS PhpThemeFindWindowClass(
    _In_ RTL_ATOM Atom
    );
PPHP_THEME_WINDOW_CLASS PhpThemeAddWindowClass(
    _In_ RTL_ATOM Atom,
    _In_ BOOLEAN External,
    _In_opt_ PCWSTR ClassName
    );
PPHP_THEME_WINDOW_CLASS PhpThemeResolveExternalWindowClass(
    _In_ HWND WindowHandle,
    _In_ RTL_ATOM Atom
    );
VOID PhpThemeSetWindowClassBrush(
    _In_ HWND WindowHandle,
    _Inout_ PPHP_THEME_WINDOW_CLASS Entry,
    _In_ PPHP_THEME_BRUSH Brush
    );

PH_QUEUED_LOCK PhpThemeWindowClassLock = PH_QUEUED_LOCK_INIT;
PPH_LIST PhpThemeWindowClassList = NULL;
PPHP_THEME_BRUSH PhpThemeClassBrush = NULL;

// Cached NULL brush returned by PhGetStockBrush(NULL_BRUSH)
HBRUSH PhStockNullBrush = NULL;

// Cached DC brush returned by PhGetStockBrush(DC_BRUSH)
HBRUSH PhStockDcBrush = NULL;

// Set once a palette has been explicitly selected (e.g. via PhApplyThemeMode at
// startup) so PhInitializeWindowTheme's default-palette InitOnce does not clobber
// the chosen theme with the hard-coded Dark/System default.
static BOOLEAN PhpWindowThemePaletteApplied = FALSE;

// Registered message posted to themed windows owned by other threads so each
// window re-applies the theme on its own thread instead of being subclassed
// and re-themed cross-thread by PhReInitializeWindowTheme. (dmex)
static ULONG PhpThemeReInitializeMessage = 0;

static CONST PH_WINDOW_THEME_PALETTE PhpWindowThemeLightPalette =
{
    RGB(255, 255, 255), // ForegroundColor
    RGB(243, 245, 247), // BackgroundColor // RGB(255, 255, 255)
    RGB(245, 245, 245), // Background2Color
    RGB(204, 232, 255), // HighlightColor
    RGB(153, 209, 255), // Highlight2Color
    RGB(0, 0, 0),       // TextColor
    RGB(109, 109, 109), // DisabledTextColor
    RGB(160, 160, 160), // BorderColor
    RGB(229, 241, 251), // PressedColor
    RGB(255, 255, 255), // EditColor
    RGB(240, 240, 240), // ScrollbarColor
    RGB(60, 60, 60),    // DropdownGlyphColor
    RGB(0, 120, 215),   // WindowActiveBorderColor
    RGB(160, 160, 160), // WindowInactiveBorderColor
    RGB(255, 0, 0),     // FilteredBorderColor
    RGB(255, 128, 0),   // ProtectedBorderColor
    RGB(0, 120, 215),   // FocusBorderColor
    RGB(160, 160, 160), // GroupBoxFrameColor
    RGB(0, 0, 0),       // WindowFrameColor
    RGB(204, 232, 255), // EditHotBorderColor
    RGB(208, 208, 208), // EditNormalBorderColor
    RGB(255, 255, 255), // MenuSelectedTextColor
    RGB(109, 109, 109)  // MenuDisabledTextColor
};

static CONST PH_WINDOW_THEME_PALETTE PhpWindowThemeDarkPalette =
{
    RGB(28, 28, 28),    // ForegroundColor
    RGB(0, 0, 0),       // BackgroundColor
    RGB(65, 65, 65),    // Background2Color
    RGB(128, 128, 128), // HighlightColor
    RGB(143, 143, 143), // Highlight2Color
    RGB(255, 255, 255), // TextColor
    RGB(155, 155, 155), // DisabledTextColor
    RGB(95, 95, 95),    // BorderColor
    RGB(78, 78, 78),    // PressedColor
    RGB(26, 26, 26),    // EditColor
    RGB(23, 23, 23),    // ScrollbarColor
    RGB(222, 222, 222), // DropdownGlyphColor
    RGB(0, 120, 215),   // WindowActiveBorderColor
    RGB(90, 90, 90),    // WindowInactiveBorderColor
    RGB(255, 0, 0),     // FilteredBorderColor
    RGB(255, 128, 0),   // ProtectedBorderColor
    RGB(0, 120, 215),   // FocusBorderColor
    RGB(45, 45, 45),    // GroupBoxFrameColor
    RGB(95, 95, 95),    // WindowFrameColor
    RGB(52, 52, 52),    // EditHotBorderColor
    RGB(45, 45, 45),    // EditNormalBorderColor
    RGB(255, 255, 255), // MenuSelectedTextColor
    RGB(155, 155, 155)  // MenuDisabledTextColor
};

// Windows 11 File Explorer colors. The Highlight/Focus/border entries are
// placeholders replaced with accent-derived colors by PhpResolveExplorerPalette
// when the user's accent color is available.
static CONST PH_WINDOW_THEME_PALETTE PhpWindowThemeExplorerDarkPalette =
{
    RGB(32, 32, 32),    // ForegroundColor
    RGB(32, 32, 32),    // BackgroundColor
    RGB(43, 43, 43),    // Background2Color
    RGB(61, 61, 61),    // HighlightColor
    RGB(74, 74, 74),    // Highlight2Color
    RGB(255, 255, 255), // TextColor
    RGB(154, 154, 154), // DisabledTextColor
    RGB(56, 56, 56),    // BorderColor
    RGB(56, 56, 56),    // PressedColor
    RGB(45, 45, 45),    // EditColor
    RGB(32, 32, 32),    // ScrollbarColor
    RGB(222, 222, 222), // DropdownGlyphColor
    RGB(0, 120, 215),   // WindowActiveBorderColor
    RGB(56, 56, 56),    // WindowInactiveBorderColor
    RGB(255, 0, 0),     // FilteredBorderColor
    RGB(255, 128, 0),   // ProtectedBorderColor
    RGB(0, 120, 215),   // FocusBorderColor
    RGB(56, 56, 56),    // GroupBoxFrameColor
    RGB(56, 56, 56),    // WindowFrameColor
    RGB(0, 120, 215),   // EditHotBorderColor
    RGB(56, 56, 56),    // EditNormalBorderColor
    RGB(255, 255, 255), // MenuSelectedTextColor
    RGB(154, 154, 154)  // MenuDisabledTextColor
};

static CONST PH_WINDOW_THEME_PALETTE PhpWindowThemeExplorerLightPalette =
{
    RGB(255, 255, 255), // ForegroundColor
    RGB(255, 255, 255), // BackgroundColor
    RGB(243, 243, 243), // Background2Color
    RGB(217, 217, 217), // HighlightColor
    RGB(234, 234, 234), // Highlight2Color
    RGB(0, 0, 0),       // TextColor
    RGB(109, 109, 109), // DisabledTextColor
    RGB(229, 229, 229), // BorderColor
    RGB(234, 234, 234), // PressedColor
    RGB(255, 255, 255), // EditColor
    RGB(243, 243, 243), // ScrollbarColor
    RGB(60, 60, 60),    // DropdownGlyphColor
    RGB(0, 120, 215),   // WindowActiveBorderColor
    RGB(229, 229, 229), // WindowInactiveBorderColor
    RGB(255, 0, 0),     // FilteredBorderColor
    RGB(255, 128, 0),   // ProtectedBorderColor
    RGB(0, 120, 215),   // FocusBorderColor
    RGB(229, 229, 229), // GroupBoxFrameColor
    RGB(229, 229, 229), // WindowFrameColor
    RGB(0, 120, 215),   // EditHotBorderColor
    RGB(229, 229, 229), // EditNormalBorderColor
    RGB(255, 255, 255), // MenuSelectedTextColor
    RGB(109, 109, 109)  // MenuDisabledTextColor
};

static PH_WINDOW_THEME_PALETTE PhpWindowThemeExplorerPalette = { 0 };
static PH_WINDOW_THEME_PALETTE PhpWindowThemeCustom1Palette = { 0 };
static BOOLEAN PhpWindowThemeCustom1PaletteInitialized = FALSE;
static PH_WINDOW_THEME_PALETTE PhpWindowThemeCustom2Palette = { 0 };
static PH_WINDOW_THEME_PALETTE PhpWindowThemeSystemPalette = { 0 };
static PH_WINDOW_THEME_PALETTE PhpWindowThemeCurrentPalette =
{
    RGB(28, 28, 28),
    RGB(0, 0, 0),
    RGB(65, 65, 65),
    RGB(128, 128, 128),
    RGB(143, 143, 143),
    RGB(255, 255, 255),
    RGB(155, 155, 155),
    RGB(95, 95, 95),
    RGB(78, 78, 78),
    RGB(60, 60, 60),
    RGB(23, 23, 23),
    RGB(222, 222, 222),
    RGB(0, 120, 215),
    RGB(90, 90, 90),
    RGB(255, 0, 0),
    RGB(255, 128, 0),
    RGB(0, 120, 215),
    RGB(95, 95, 95),
    RGB(95, 95, 95),
    RGB(143, 143, 143),
    RGB(60, 60, 60),
    RGB(255, 255, 255),
    RGB(155, 155, 155)
};
static PH_WINDOW_THEME_ID PhpWindowThemeCurrentId = PhWindowThemeDark;

#define PHP_THEME_WINDOW_EDIT_COLOR PhpWindowThemeCurrentPalette.EditColor
#define PHP_THEME_WINDOW_SCROLLBAR_COLOR PhpWindowThemeCurrentPalette.ScrollbarColor
#define PHP_THEME_WINDOW_DISABLED_TEXT_COLOR PhpWindowThemeCurrentPalette.DisabledTextColor
#define PHP_THEME_WINDOW_BORDER_COLOR PhpWindowThemeCurrentPalette.BorderColor
#define PHP_THEME_WINDOW_PRESSED_COLOR PhpWindowThemeCurrentPalette.PressedColor
#define PHP_THEME_WINDOW_DROPDOWN_GLYPH_COLOR PhpWindowThemeCurrentPalette.DropdownGlyphColor

// The only place in this file where GetSysColor* is called. Populates a
// palette from current Windows system colors so that drawing code can read
// from PhpWindowThemeCurrentPalette unconditionally even when the user has
// disabled custom theming.
/**
 * Builds a palette from the current Windows system colors.
 *
 * \param Palette A variable which receives the palette.
 */
VOID PhpResolveSystemPalette(
    _Out_ PPH_WINDOW_THEME_PALETTE Palette
    )
{
    COLORREF window = GetSysColor(COLOR_WINDOW);
    COLORREF windowText = GetSysColor(COLOR_WINDOWTEXT);
    COLORREF highlight = GetSysColor(COLOR_HIGHLIGHT);
    COLORREF highlightText = GetSysColor(COLOR_HIGHLIGHTTEXT);
    COLORREF grayText = GetSysColor(COLOR_GRAYTEXT);
    COLORREF hotlight = GetSysColor(COLOR_HOTLIGHT);
    COLORREF btnShadow = GetSysColor(COLOR_BTNSHADOW);
    COLORREF windowFrame = GetSysColor(COLOR_WINDOWFRAME);
    COLORREF scrollbar = GetSysColor(COLOR_SCROLLBAR);
    COLORREF btnFace = GetSysColor(COLOR_BTNFACE);

    Palette->ForegroundColor = window;
    Palette->BackgroundColor = window;
    Palette->Background2Color = btnFace;
    Palette->HighlightColor = highlight;
    Palette->Highlight2Color = highlight;
    Palette->TextColor = windowText;
    Palette->DisabledTextColor = grayText;
    Palette->BorderColor = btnShadow;
    Palette->PressedColor = btnFace;
    Palette->EditColor = window;
    Palette->ScrollbarColor = scrollbar;
    Palette->DropdownGlyphColor = windowText;
    Palette->WindowActiveBorderColor = hotlight;
    Palette->WindowInactiveBorderColor = btnShadow;
    Palette->FilteredBorderColor = RGB(255, 0, 0);
    Palette->ProtectedBorderColor = RGB(255, 128, 0);
    Palette->FocusBorderColor = hotlight;
    Palette->GroupBoxFrameColor = btnShadow;
    Palette->WindowFrameColor = windowFrame;
    Palette->EditHotBorderColor = highlight;
    Palette->EditNormalBorderColor = RGB(208, 208, 208);
    Palette->MenuSelectedTextColor = highlightText;
    Palette->MenuDisabledTextColor = grayText;
}

// Reads the user's accent color (the same value DWM and Explorer use for
// selection tinting). The registry value is stored as 0xAABBGGRR while COLORREF
// is 0x00BBGGRR with the red and blue channels swapped relative to the DWM
// layout. Returns FALSE when the value is missing so callers keep their
// neutral fallback colors.
/**
 * Queries the Windows accent color.
 *
 * \param AccentColor A variable which receives the accent color.
 * \return TRUE if successful, otherwise FALSE.
 */
BOOLEAN PhpQueryWindowsAccentColor(
    _Out_ COLORREF* AccentColor
    )
{
    static CONST PH_STRINGREF keyPath = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\DWM");
    HANDLE keyHandle;
    BOOLEAN success = FALSE;

    if (NT_SUCCESS(PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_CURRENT_USER,
        &keyPath,
        0
        )))
    {
        ULONG accentColor;

        if (accentColor = PhQueryRegistryUlongZ(keyHandle, L"AccentColor"))
        {
            *AccentColor = RGB(
                (BYTE)(accentColor),
                (BYTE)(accentColor >> 8),
                (BYTE)(accentColor >> 16)
                );
            success = TRUE;
        }

        NtClose(keyHandle);
    }

    return success;
}

// Composites Foreground over Background with the specified alpha (0-255).
/**
 * Blends two colors.
 *
 * \param Background The background color.
 * \param Foreground The foreground color.
 * \param Alpha The opacity of the foreground color, from 0 to 255.
 * \return The blended color.
 */
COLORREF PhpBlendColor(
    _In_ COLORREF Background,
    _In_ COLORREF Foreground,
    _In_ ULONG Alpha
    )
{
    ULONG inverse = 255 - Alpha;

    return RGB(
        (BYTE)((GetRValue(Foreground) * Alpha + GetRValue(Background) * inverse) / 255),
        (BYTE)((GetGValue(Foreground) * Alpha + GetGValue(Background) * inverse) / 255),
        (BYTE)((GetBValue(Foreground) * Alpha + GetBValue(Background) * inverse) / 255)
        );
}

// Builds the Explorer palette for the current light/dark preference, tinting the
// selection and focus colors with the user's accent color the way Explorer does.
// Re-resolved on every palette selection so accent and light/dark changes apply.
/**
 * Builds the Explorer palette, tinted with the Windows accent color.
 *
 * \param Palette A variable which receives the palette.
 * \param DarkMode TRUE to build the dark palette, FALSE to build the light palette.
 */
VOID PhpResolveExplorerPalette(
    _Out_ PPH_WINDOW_THEME_PALETTE Palette,
    _In_ BOOLEAN DarkMode
    )
{
    COLORREF accentColor;

    *Palette = DarkMode ? PhpWindowThemeExplorerDarkPalette : PhpWindowThemeExplorerLightPalette;

    if (!PhpQueryWindowsAccentColor(&accentColor))
        return;

    Palette->HighlightColor = PhpBlendColor(Palette->BackgroundColor, accentColor, DarkMode ? 90 : 64);
    Palette->Highlight2Color = PhpBlendColor(Palette->BackgroundColor, accentColor, DarkMode ? 128 : 90);
    Palette->FocusBorderColor = accentColor;
    Palette->WindowActiveBorderColor = accentColor;
    Palette->EditHotBorderColor = accentColor;
}

// Enumerate only direct children; recursive callbacks visit descendants before parents.
/**
 * Enumerates the direct child windows of a window.
 *
 * \param WindowHandle A handle to the parent window.
 * \param Callback A callback function invoked for each child window. Return FALSE from the callback to stop enumeration.
 * \param Context A user-defined value to pass to the callback function.
 */
VOID PhpThemeEnumDirectChildWindows(
    _In_ HWND WindowHandle,
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    HWND childWindow = NULL;

    while (childWindow = FindWindowEx(WindowHandle, childWindow, NULL, NULL))
    {
        if (!Callback(childWindow, Context))
            break;
    }
}

typedef struct _PHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT
{
    HBRUSH PreviousBrush;
    PPHP_THEME_BRUSH ClassBrush;
} PHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT, *PPHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT;

/**
 * Window enumeration callback which updates the class background brush of a window and its descendants.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT structure.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpUpdateThemeWindowClassBrushEnumChildWindows(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT context = Context;
    PPHP_THEME_WINDOW_CLASS entry;
    RTL_ATOM atom;

    PhpThemeEnumDirectChildWindows(
        WindowHandle,
        PhpUpdateThemeWindowClassBrushEnumChildWindows,
        Context
        );

    atom = (RTL_ATOM)GetClassWord(WindowHandle, GCW_ATOM);

    if (!(entry = PhpThemeFindWindowClass(atom)))
        entry = PhpThemeResolveExternalWindowClass(WindowHandle, atom);

    // An untracked class still pointing at the previous palette brush is tracked
    // from now on so it is never left with a deleted handle. (dmex)
    if (!entry && context->PreviousBrush &&
        (HBRUSH)GetClassLongPtr(WindowHandle, GCLP_HBRBACKGROUND) == context->PreviousBrush)
    {
        entry = PhpThemeAddWindowClass(atom, TRUE, NULL);
    }

    if (entry)
    {
        PhpThemeSetWindowClassBrush(WindowHandle, entry, context->ClassBrush);
    }

    if (PhGetWindowProcedure(WindowHandle) == PhEditBorderWndSubclassProc)
    {
        PPHP_THEME_WINDOW_EDIT_CONTEXT editContext;

        if (editContext = PhGetWindowContext(WindowHandle, SHRT_MAX))
        {
            if (context->PreviousBrush && editContext->WindowBrush == context->PreviousBrush)
                editContext->WindowBrush = PhThemeWindowBackgroundBrush;

            editContext->FrameBrush = PhStockDcBrush;
        }
    }

    return TRUE;
}

/**
 * Re-points the background brush of every tracked window class that has a window
 * in this process. Classes without a window keep their reference to the previous
 * brush so the handle stays valid.
 *
 * \param PreviousBrush The palette brush being replaced, or NULL.
 */
VOID PhpUpdateThemeWindowClassBrushes(
    _In_opt_ HBRUSH PreviousBrush
    )
{
    PHP_THEME_WINDOW_CLASS_BRUSH_CONTEXT context;
    HWND currentWindow = NULL;

    PhAcquireQueuedLockExclusive(&PhpThemeWindowClassLock);

    context.PreviousBrush = PreviousBrush;
    context.ClassBrush = PhpThemeGetClassBrush();

    do
    {
        if (currentWindow = FindWindowEx(NULL, currentWindow, NULL, NULL))
        {
            CLIENT_ID clientId;

            if (NT_SUCCESS(PhGetWindowClientId(currentWindow, &clientId)) &&
                clientId.UniqueProcess == NtCurrentProcessId())
            {
                HMENU menuHandle;

                PhpUpdateThemeWindowClassBrushEnumChildWindows(
                    currentWindow,
                    &context
                    );

                // A menu bar keeps the brush handle from PhInitializeWindowThemeMainMenu and
                // paints its empty area white once that brush is deleted.
                if (menuHandle = GetMenu(currentWindow))
                {
                    MENUINFO menuInfo;

                    memset(&menuInfo, 0, sizeof(MENUINFO));
                    menuInfo.cbSize = sizeof(MENUINFO);
                    menuInfo.fMask = MIM_BACKGROUND;

                    if (GetMenuInfo(menuHandle, &menuInfo) && menuInfo.hbrBack == PreviousBrush)
                    {
                        PhInitializeWindowThemeMainMenu(menuHandle);
                        DrawMenuBar(currentWindow);
                    }
                }
            }
        }
    } while (currentWindow);

    PhReleaseQueuedLockExclusive(&PhpThemeWindowClassLock);
}

/**
 * Updates the background brush of all tracked window classes to the current brush.
 */
VOID PhpThemeUpdateWindowClasses(
    VOID
    )
{
    PhpUpdateThemeWindowClassBrushes(NULL);
}

/**
 * Applies a palette to the theme globals and recreates the background brush.
 *
 * \param Palette The palette.
 */
VOID PhpApplyWindowThemePalette(
    _In_ const PH_WINDOW_THEME_PALETTE* Palette
    )
{
    PhpThemeCopyPaletteToGlobals(Palette);
    PhpThemeRefreshBackgroundBrush(Palette->BackgroundColor);
}

/**
 * Selects the window theme palette.
 *
 * \param ThemeId The theme identifier.
 * \param Palette An optional palette for the custom themes. Ignored for other themes.
 * \return TRUE if successful, or FALSE if the theme identifier is not valid.
 */
BOOLEAN PhSetWindowThemePalette(
    _In_ PH_WINDOW_THEME_ID ThemeId,
    _In_opt_ const PH_WINDOW_THEME_PALETTE* Palette
    )
{
    const PH_WINDOW_THEME_PALETTE* selectedPalette;

    switch (ThemeId)
    {
    case PhWindowThemeLight:
        selectedPalette = &PhpWindowThemeLightPalette;
        break;
    case PhWindowThemeDark:
        selectedPalette = &PhpWindowThemeDarkPalette;
        break;
    case PhWindowThemeCustom1:
        if (Palette)
        {
            PhpWindowThemeCustom1Palette = *Palette;
            PhpWindowThemeCustom1PaletteInitialized = TRUE;
        }

        selectedPalette = &PhpWindowThemeCustom1Palette;
        break;
    case PhWindowThemeCustom2:
        if (Palette)
            PhpWindowThemeCustom2Palette = *Palette;

        selectedPalette = &PhpWindowThemeCustom2Palette;
        break;
    case PhWindowThemeSystem:
        PhpResolveSystemPalette(&PhpWindowThemeSystemPalette);
        selectedPalette = &PhpWindowThemeSystemPalette;
        break;
    case PhWindowThemeExplorer:
        PhpResolveExplorerPalette(&PhpWindowThemeExplorerPalette, PhQueryWindowsUseDarkMode());
        selectedPalette = &PhpWindowThemeExplorerPalette;
        break;
    default:
        return FALSE;
    }

    PhpWindowThemeCurrentId = ThemeId;
    PhpApplyWindowThemePalette(selectedPalette);
    PhpWindowThemePaletteApplied = TRUE;

    return TRUE;
}

/**
 * Selects the window theme palette and re-themes a window.
 *
 * \param ThemeId The theme identifier.
 * \param RootWindow An optional handle to the window to re-theme.
 * \return TRUE if successful, or FALSE if the theme identifier is not valid.
 */
BOOLEAN PhSetCurrentWindowTheme(
    _In_ PH_WINDOW_THEME_ID ThemeId,
    _In_opt_ HWND RootWindow
    )
{
    if (!PhSetWindowThemePalette(ThemeId, NULL))
        return FALSE;

    if (RootWindow)
        PhReInitializeWindowTheme(RootWindow);

    return TRUE;
}

/**
 * Retrieves the current window theme palette.
 *
 * \return The current palette.
 */
const PH_WINDOW_THEME_PALETTE* PhGetWindowThemePalette(
    VOID
    )
{
    return &PhpWindowThemeCurrentPalette;
}

/**
 * Fills a rectangle with a solid color.
 *
 * \param Hdc A handle to the device context.
 * \param Rect The rectangle.
 * \param Color The fill color.
 */
VOID PhpThemeFillRect(
    _In_ HDC Hdc,
    _In_ PRECT Rect,
    _In_ COLORREF Color
    )
{
    SetDCBrushColor(Hdc, Color);
    FillRect(Hdc, Rect, PhStockDcBrush);
}

/**
 * Blends two colors.
 *
 * \param Color The dominant color.
 * \param OtherColor The color blended in.
 * \param Eighths The weight of Color in eighths, 0 to 8.
 * \return The blended color.
 */
COLORREF PhpThemeBlendColor(
    _In_ COLORREF Color,
    _In_ COLORREF OtherColor,
    _In_ ULONG Eighths
    )
{
    ULONG otherEighths = 8 - Eighths;

    return RGB(
        (GetRValue(Color) * Eighths + GetRValue(OtherColor) * otherEighths) / 8,
        (GetGValue(Color) * Eighths + GetGValue(OtherColor) * otherEighths) / 8,
        (GetBValue(Color) * Eighths + GetBValue(OtherColor) * otherEighths) / 8
        );
}

/**
 * Returns the color of a list view group header's label, rule and collapse button, midway
 * between the text and background colors.
 */
COLORREF PhpThemeListViewGroupColor(
    VOID
    )
{
    return PhpThemeBlendColor(PhThemeWindowTextColor, PhThemeWindowBackgroundColor, 4);
}

/**
 * Draws a one-pixel border around a rectangle.
 *
 * \param Hdc A handle to the device context.
 * \param Rect The rectangle.
 * \param Color The border color.
 */
VOID PhpThemeFrameRect(
    _In_ HDC Hdc,
    _In_ PRECT Rect,
    _In_ COLORREF Color
    )
{
    SetDCBrushColor(Hdc, Color);
    FrameRect(Hdc, Rect, PhStockDcBrush);
}

typedef _Function_class_(PHP_THEME_PAINT_CALLBACK)
VOID CALLBACK PHP_THEME_PAINT_CALLBACK(
    _In_ HWND WindowHandle,
    _In_ HDC PaintDc,
    _In_ PRECT ClientRect,
    _In_opt_ PVOID Context
    );
typedef PHP_THEME_PAINT_CALLBACK* PPHP_THEME_PAINT_CALLBACK;

typedef struct _PHP_THEME_TAB_PAINT_CONTEXT
{
    PPHP_THEME_WINDOW_TAB_CONTEXT Context;
    WNDPROC WindowProcedure;
} PHP_THEME_TAB_PAINT_CONTEXT, *PPHP_THEME_TAB_PAINT_CONTEXT;

typedef struct _PHP_THEME_COMBO_PAINT_CONTEXT
{
    PPHP_THEME_WINDOW_COMBO_CONTEXT Context;
    WNDPROC WindowProcedure;
} PHP_THEME_COMBO_PAINT_CONTEXT, *PPHP_THEME_COMBO_PAINT_CONTEXT;

/**
 * Creates the theme background brush if it does not already exist.
 */
VOID PhpThemeEnsureBackgroundBrush(
    VOID
    )
{
    if (!PhThemeWindowBackgroundBrush)
        PhThemeWindowBackgroundBrush = CreateSolidBrush(PhThemeWindowBackgroundColor);
}

/**
 * Determines whether the current window palette is a dark one.
 *
 * \return TRUE when theme support is enabled and the window background color is dark.
 */
BOOLEAN PhThemeWindowUseDarkBackground(
    VOID
    )
{
    if (!PhEnableThemeSupport)
        return FALSE;

    switch (PhpWindowThemeCurrentId)
    {
    case PhWindowThemeSystem:
    case PhWindowThemeLight:
        return FALSE;
    case PhWindowThemeDark:
        return TRUE;
    default:
        return PhGetColorBrightness(PhThemeWindowBackgroundColor) < 128;
    }
}

/**
 * Retrieves the brush that paints the background of a themed top-level window.
 *
 * \return The themed background brush, or a brush of the system COLOR_BTNFACE color
 * when the palette is light or theme support is disabled. The handle is owned by the
 * theme and must not be deleted.
 * \remarks Never returns NULL, so callers can use the result as a window class
 * background without leaving the client area unpainted (a white first frame).
 */
HBRUSH PhGetThemeWindowBackgroundBrush(
    VOID
    )
{
    HBRUSH brush;

    PhAcquireQueuedLockExclusive(&PhpThemeWindowClassLock);
    brush = PhpThemeGetClassBrush()->Brush;
    PhReleaseQueuedLockExclusive(&PhpThemeWindowClassLock);

    // The theme keeps its own reference to the current brush, so the handle stays
    // valid until the next theme change. (dmex)
    return brush;
}

/**
 * Increments the reference count of a theme brush.
 *
 * \param Brush The theme brush.
 */
VOID PhpReferenceThemeBrush(
    _Inout_ PPHP_THEME_BRUSH Brush
    )
{
    _InterlockedIncrement(&Brush->RefCount);
}

/**
 * Decrements the reference count of a theme brush, deleting it when the count reaches zero.
 *
 * \param Brush The theme brush.
 */
VOID PhpDereferenceThemeBrush(
    _Inout_ PPHP_THEME_BRUSH Brush
    )
{
    if (_InterlockedDecrement(&Brush->RefCount) == 0)
    {
        DeleteBrush(Brush->Brush);
        PhFree(Brush);
    }
}

/**
 * Retrieves the current window class background brush, replacing it when the
 * palette or theme support changed. The lock must be held exclusively.
 *
 * \return The current brush. The theme holds the reference; callers that store it
 * must take their own.
 */
PPHP_THEME_BRUSH PhpThemeGetClassBrush(
    VOID
    )
{
    COLORREF color;

    // A light palette (or theme support disabled) uses the system button face color.
    // It is wrapped in our own brush rather than GetSysColorBrush so every class
    // brush follows the same lifetime rule. (dmex)
    if (PhThemeWindowUseDarkBackground())
        color = PhThemeWindowBackgroundColor;
    else
        color = GetSysColor(COLOR_BTNFACE);

    if (!PhpThemeClassBrush || PhpThemeClassBrush->Color != color)
    {
        PPHP_THEME_BRUSH previousBrush = PhpThemeClassBrush;
        PPHP_THEME_BRUSH brush;

        brush = PhAllocate(sizeof(PHP_THEME_BRUSH));
        brush->RefCount = 1;
        brush->Color = color;
        brush->Brush = CreateSolidBrush(color);

        PhpThemeClassBrush = brush;

        if (previousBrush)
            PhpDereferenceThemeBrush(previousBrush);
    }

    return PhpThemeClassBrush;
}

/**
 * Finds a tracked window class by atom.
 *
 * \param Atom The class atom.
 * \return The window class entry, or NULL if the class is not tracked.
 */
PPHP_THEME_WINDOW_CLASS PhpThemeFindWindowClass(
    _In_ RTL_ATOM Atom
    )
{
    if (!PhpThemeWindowClassList || !Atom)
        return NULL;

    for (ULONG i = 0; i < PhpThemeWindowClassList->Count; i++)
    {
        PPHP_THEME_WINDOW_CLASS entry = PhpThemeWindowClassList->Items[i];

        if (entry->Atom == Atom)
            return entry;
    }

    return NULL;
}

/**
 * Adds a window class to the list of tracked window classes.
 *
 * \param Atom The class atom.
 * \param External TRUE if the class was not registered by this module, otherwise FALSE.
 * \param ClassName An optional class name.
 * \return The new window class entry.
 */
PPHP_THEME_WINDOW_CLASS PhpThemeAddWindowClass(
    _In_ RTL_ATOM Atom,
    _In_ BOOLEAN External,
    _In_opt_ PCWSTR ClassName
    )
{
    PPHP_THEME_WINDOW_CLASS entry;

    if (!PhpThemeWindowClassList)
    {
        // comctl32 and system classes used by the project. Those not superclassed
        // are not registered by us, so they are tracked by name and their class
        // brush is set from their first window. (dmex)
        static CONST PCWSTR externalClassNames[] =
        {
            WC_LISTVIEW, WC_TREEVIEW, WC_TABCONTROL, WC_BUTTON, WC_LISTBOX,
            WC_SCROLLBAR, WC_LINK, WC_IPADDRESS, WC_PAGESCROLLER, WC_COMBOBOXEX,
            PROGRESS_CLASS, TRACKBAR_CLASS, UPDOWN_CLASS, TOOLTIPS_CLASS,
            HOTKEY_CLASS, DATETIMEPICK_CLASS, MONTHCAL_CLASS, ANIMATE_CLASS,
        };

        PhpThemeWindowClassList = PhCreateList(32);

        for (ULONG i = 0; i < RTL_NUMBER_OF(externalClassNames); i++)
        {
            WNDCLASSEX windowClass = { sizeof(WNDCLASSEX) };
            RTL_ATOM classAtom;

            classAtom = (RTL_ATOM)GetClassInfoEx(NULL, externalClassNames[i], &windowClass);

            if (!PhpThemeFindWindowClass(classAtom))
                PhpThemeAddWindowClass(classAtom, TRUE, externalClassNames[i]);
        }
    }

    entry = PhAllocateZero(sizeof(PHP_THEME_WINDOW_CLASS));
    entry->Atom = Atom;
    entry->External = External;

    if (ClassName && !IS_INTRESOURCE(ClassName))
        entry->ClassName = PhCreateString(ClassName);

    PhAddItemList(PhpThemeWindowClassList, entry);

    return entry;
}

/**
 * Points the class of \a WindowHandle at \a Brush and moves the class reference
 * from its previous brush to \a Brush. The lock must be held exclusively.
 */
VOID PhpThemeSetWindowClassBrush(
    _In_ HWND WindowHandle,
    _Inout_ PPHP_THEME_WINDOW_CLASS Entry,
    _In_ PPHP_THEME_BRUSH Brush
    )
{
    PPHP_THEME_BRUSH previousBrush;

    if (Entry->Brush == Brush)
        return;

    PhpReferenceThemeBrush(Brush);
    //SetClassLongPtr(WindowHandle, GCLP_HBRBACKGROUND, (LONG_PTR)Brush->Brush);

    previousBrush = Entry->Brush;
    Entry->Brush = Brush;

    if (previousBrush)
        PhpDereferenceThemeBrush(previousBrush);
}

/**
 * Resolves an external class entry that could not be resolved when it was added
 * (the class was not registered yet, e.g. before comctl32 initialization).
 */
PPHP_THEME_WINDOW_CLASS PhpThemeResolveExternalWindowClass(
    _In_ HWND WindowHandle,
    _In_ RTL_ATOM Atom
    )
{
    WCHAR className[256];
    PWSTR baseName;
    ULONG length;

    if (!PhpThemeWindowClassList)
        return NULL;

    if (!(length = GetClassName(WindowHandle, className, RTL_NUMBER_OF(className))))
        return NULL;

    // comctl32 v6 class names may carry the activation context version prefix
    // ("6.0.x.y!SysListView32"). (dmex)
    if (baseName = wcsrchr(className, L'!'))
        baseName++;
    else
        baseName = className;

    for (ULONG i = 0; i < PhpThemeWindowClassList->Count; i++)
    {
        PPHP_THEME_WINDOW_CLASS entry = PhpThemeWindowClassList->Items[i];

        if (entry->External && !entry->Atom && entry->ClassName &&
            PhEqualStringZ(entry->ClassName->Buffer, baseName, TRUE))
        {
            entry->Atom = Atom;
            return entry;
        }
    }

    return NULL;
}

/**
 * Tracks a class registered by the system or comctl32 so its class background
 * brush is set and re-pointed whenever a window of that class exists.
 *
 * \param ClassName The class name.
 */
VOID PhRegisterThemeExternalWindowClass(
    _In_ PCWSTR ClassName
    )
{
    WNDCLASSEX windowClass = { sizeof(WNDCLASSEX) };
    RTL_ATOM atom;

    atom = (RTL_ATOM)GetClassInfoEx(NULL, ClassName, &windowClass);

    PhAcquireQueuedLockExclusive(&PhpThemeWindowClassLock);

    // The class might not be registered yet; it is then resolved by name when
    // its first window is created.
    if (!PhpThemeFindWindowClass(atom))
        PhpThemeAddWindowClass(atom, TRUE, ClassName);

    PhReleaseQueuedLockExclusive(&PhpThemeWindowClassLock);
}

/**
 * Re-points the window class background brush of \a WindowHandle at the current
 * themed background brush.
 *
 * \param WindowHandle Handle to a window whose class background should be updated.
 */
VOID PhUpdateWindowClassBackground(
    _In_ HWND WindowHandle
    )
{
    PPHP_THEME_WINDOW_CLASS entry;
    PPHP_THEME_BRUSH brush;
    RTL_ATOM atom;

    PhAcquireQueuedLockExclusive(&PhpThemeWindowClassLock);

    brush = PhpThemeGetClassBrush();

    atom = (RTL_ATOM)GetClassWord(WindowHandle, GCW_ATOM);

    // Start tracking an unknown class so its brush is never left dangling.
    if (!(entry = PhpThemeFindWindowClass(atom)))
        entry = PhpThemeAddWindowClass(atom, TRUE, NULL);

    PhpThemeSetWindowClassBrush(WindowHandle, entry, brush);

    PhReleaseQueuedLockExclusive(&PhpThemeWindowClassLock);
}

/**
 * Fills the clipping region of a device context with the theme background brush.
 *
 * \param Hdc A handle to the device context.
 * \return TRUE.
 */
BOOLEAN PhEraseWindowBackground(
    _In_ HDC Hdc
    )
{
    RECT clipRect;

    if (GetClipBox(Hdc, &clipRect) != ERROR)
    {
        FillRect(Hdc, &clipRect, PhThemeWindowBackgroundBrush);
    }

    return TRUE;
}

/**
 * Copies a palette to the current palette and the theme color globals.
 *
 * \param Palette The palette.
 */
VOID PhpThemeCopyPaletteToGlobals(
    _In_ const PH_WINDOW_THEME_PALETTE* Palette
    )
{
    PhpWindowThemeCurrentPalette = *Palette;
    PhThemeWindowForegroundColor = Palette->ForegroundColor;
    PhThemeWindowBackgroundColor = RGB(0, 0, 0);
    PhThemeWindowBackground2Color = RGB(0, 0, 0);
    PhThemeWindowHighlightColor = Palette->HighlightColor;
    PhThemeWindowHighlight2Color = Palette->Highlight2Color;
    PhThemeWindowTextColor = Palette->TextColor;
    PhThemeWindowDisabledTextColor = Palette->DisabledTextColor;
    PhThemeWindowBorderColor = Palette->BorderColor;
    PhThemeWindowEditColor = Palette->EditColor;
    PhThemeWindowScrollbarColor = Palette->ScrollbarColor;
    PhThemeWindowFilteredBorderColor = Palette->FilteredBorderColor;
    PhThemeWindowProtectedBorderColor = Palette->ProtectedBorderColor;
    PhThemeWindowFocusBorderColor = Palette->FocusBorderColor;
    PhThemeWindowGroupBoxFrameColor = Palette->GroupBoxFrameColor;
    PhThemeWindowWindowFrameColor = Palette->WindowFrameColor;
    PhThemeWindowEditHotBorderColor = Palette->EditHotBorderColor;
    PhThemeWindowEditNormalBorderColor = Palette->EditNormalBorderColor;
    PhThemeWindowMenuSelectedTextColor = Palette->MenuSelectedTextColor;
    PhThemeWindowMenuDisabledTextColor = Palette->MenuDisabledTextColor;
}

/**
 * Replaces the theme background brush and updates the window classes which use it.
 *
 * \param BackgroundColor The new background color.
 */
VOID PhpThemeRefreshBackgroundBrush(
    _In_ COLORREF BackgroundColor
    )
{
    HBRUSH previousBrush;

    previousBrush = PhThemeWindowBackgroundBrush;
    PhThemeWindowBackgroundBrush = CreateSolidBrush(BackgroundColor);

    PhpUpdateThemeWindowClassBrushes(previousBrush);

    if (previousBrush)
        DeleteBrush(previousBrush);
}

/**
 * Restores the original window procedure of a subclassed window and removes its context.
 *
 * \param WindowHandle A handle to the window.
 * \param DefaultWindowProc The original window procedure.
 * \param ContextTag The tag of the window context.
 */
VOID PhpThemeRestoreSubclassWindowProcedure(
    _In_ HWND WindowHandle,
    _In_ WNDPROC DefaultWindowProc,
    _In_ ULONG ContextTag
    )
{
    PhSetWindowProcedure(WindowHandle, DefaultWindowProc);
    PhRemoveWindowContext(WindowHandle, ContextTag);
}

/**
 * Removes the theme subclass from a control and frees its context.
 *
 * \param WindowHandle A handle to the control.
 * \param DefaultWindowProc The original window procedure.
 * \param ContextTag The tag of the window context.
 * \param Context The context to free.
 * \param PaintRegion An optional cached paint region to delete.
 */
VOID PhpThemeDestroyControlContext(
    _In_ HWND WindowHandle,
    _In_ WNDPROC DefaultWindowProc,
    _In_ ULONG ContextTag,
    _In_ PVOID Context,
    _Inout_opt_ HRGN* PaintRegion
    )
{
    PhpThemeRestoreSubclassWindowProcedure(WindowHandle, DefaultWindowProc, ContextTag);

    if (PaintRegion)
        PhDeleteScratchRegion(PaintRegion);

    PhFree(Context);
}

/**
 * Removes the theme subclass from a list box and frees its context.
 *
 * \param WindowHandle A handle to the list box.
 * \param Context The list box context.
 */
VOID PhpThemeDestroyListBoxContext(
    _In_ HWND WindowHandle,
    _In_ PPHP_THEME_WINDOW_STATUSBAR_CONTEXT Context
    )
{
    if (Context->ThemeHandle)
        PhCloseThemeData(Context->ThemeHandle);

    PhpThemeDestroyControlContext(WindowHandle, Context->DefaultWindowProc, LONG_MAX, Context, &Context->NcPaintRegion);
}

/**
 * Handles WM_PAINT using a buffered paint callback.
 *
 * \param WindowHandle A handle to the window.
 * \param PaintCallback The paint callback.
 * \param Context A user-defined value to pass to the paint callback.
 */
VOID PhpThemePaintBufferedWindow(
    _In_ HWND WindowHandle,
    _In_ PPHP_THEME_PAINT_CALLBACK PaintCallback,
    _In_opt_ PVOID Context
    )
{
    PAINTSTRUCT paintStruct;
    RECT clientRect;
    HDC hdc;
    HDC bufferDc;
    PH_BUFFERED_PAINT paintBuffer;

    hdc = BeginPaint(WindowHandle, &paintStruct);
    if (!hdc)
        return;

    if (!PaintCallback)
    {
        EndPaint(WindowHandle, &paintStruct);
        return;
    }

    if (!PhGetClientRect(WindowHandle, &clientRect))
    {
        EndPaint(WindowHandle, &paintStruct);
        return;
    }

    if (PhBeginBufferedPaint(hdc, &paintStruct.rcPaint, PHBF_TOPDOWNDIB, NULL, &paintBuffer, &bufferDc))
    {
        if (PaintCallback)
            PaintCallback(WindowHandle, bufferDc, &clientRect, Context);
        PhEndBufferedPaint(&paintBuffer, TRUE);
    }
    else
    {
        if (PaintCallback)
            PaintCallback(WindowHandle, hdc, &clientRect, Context);
    }

    EndPaint(WindowHandle, &paintStruct);
}

/**
 * Dispatches an NM_CUSTOMDRAW notification to the themed renderer for the control class.
 *
 * \param CustomDraw The custom draw information.
 * \return The custom draw result.
 */
LRESULT PhpThemeWindowHandleCustomDraw(
    _In_ LPNMCUSTOMDRAW CustomDraw
    )
{
    WCHAR className[MAX_PATH];

    if (!NT_SUCCESS(PhGetClassName(CustomDraw->hdr.hwndFrom, className, RTL_NUMBER_OF(className), NULL)))
        className[0] = UNICODE_NULL;

    if (PhEqualStringZ(className, WC_BUTTON, FALSE))
        return PhThemeWindowDrawButton(CustomDraw);

    if (PhEqualStringZ(className, REBARCLASSNAME, FALSE))
        return PhThemeWindowDrawRebar(CustomDraw);

    if (PhEqualStringZ(className, TOOLBARCLASSNAME, FALSE))
        return PhThemeWindowDrawToolbar((LPNMTBCUSTOMDRAW)CustomDraw);

    if (PhEqualStringZ(className, WC_LISTVIEW, FALSE))
    {
        LPNMLVCUSTOMDRAW listViewCustomDraw = (LPNMLVCUSTOMDRAW)CustomDraw;

        if (listViewCustomDraw->dwItemType == LVCDI_GROUP)
            return PhpThemeWindowDrawListViewGroup(listViewCustomDraw);
    }

    return CDRF_DODEFAULT;
}

/**
 * Excludes the visible sibling windows that overlap a window from its paint DC, as
 * WS_CLIPSIBLINGS would, but only within an interior rectangle. Siblings that enclose the
 * window, such as an outer group box, are not excluded.
 *
 * \param WindowHandle A handle to the window being painted.
 * \param Hdc The window's client-area device context.
 * \param InteriorRect The client-area rectangle sibling clipping is limited to. A group box
 * passes the area inside its frame so a control that overlaps the frame does not cut it.
 */
VOID PhpThemeExcludeSiblingWindows(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT InteriorRect
    )
{
    RECT windowRect;
    HWND siblingHandle;

    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return;

    for (siblingHandle = GetWindow(WindowHandle, GW_HWNDFIRST); siblingHandle; siblingHandle = GetWindow(siblingHandle, GW_HWNDNEXT))
    {
        RECT siblingRect;
        RECT intersectRect;

        if (siblingHandle == WindowHandle || !IsWindowVisible(siblingHandle))
            continue;
        if (!PhGetWindowRect(siblingHandle, &siblingRect))
            continue;
        if (!IntersectRect(&intersectRect, &windowRect, &siblingRect))
            continue;
        if (EqualRect(&intersectRect, &windowRect))
            continue;

        MapWindowRect(HWND_DESKTOP, WindowHandle, &siblingRect);

        if (!IntersectRect(&siblingRect, &siblingRect, InteriorRect))
            continue;

        ExcludeClipRect(Hdc, siblingRect.left, siblingRect.top, siblingRect.right, siblingRect.bottom);
    }
}

/**
 * Excludes the sibling controls inside a group box's frame from its paint DC.
 * Dialog group boxes usually lack WS_CLIPSIBLINGS and can sit above the controls they
 * contain, so painting the whole box would cover controls that do not repaint after it.
 *
 * \param WindowHandle A handle to the group box.
 * \param Hdc The group box's client-area device context.
 * \param ClientRect The group box's client rectangle.
 */
VOID PhpThemeExcludeGroupBoxSiblings(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT ClientRect
    )
{
    RECT interiorRect;
    TEXTMETRIC textMetric;
    HFONT oldFont;

    // The frame's top edge runs through the middle of the caption.
    oldFont = SelectFont(Hdc, GetWindowFont(WindowHandle));

    if (!GetTextMetrics(Hdc, &textMetric))
        textMetric.tmHeight = 0;

    SelectFont(Hdc, oldFont);

    interiorRect = *ClientRect;
    interiorRect.left += 1;
    interiorRect.top += textMetric.tmHeight / 2 + 1;
    interiorRect.right -= 1;
    interiorRect.bottom -= 1;

    PhpThemeExcludeSiblingWindows(WindowHandle, Hdc, &interiorRect);
}

/**
 * Buffered paint callback for themed progress bars.
 *
 * \param WindowHandle A handle to the progress bar.
 * \param PaintDc A handle to the paint device context.
 * \param ClientRect The client rectangle.
 * \param Context Unused.
 */
VOID CALLBACK PhpThemePaintProgressBarCallback(
    _In_ HWND WindowHandle,
    _In_ HDC PaintDc,
    _In_ PRECT ClientRect,
    _In_opt_ PVOID Context
    )
{
    ThemeWindowRenderProgressBarControl(WindowHandle, PaintDc, ClientRect);
}

/**
 * Buffered paint callback for themed tab controls.
 *
 * \param WindowHandle A handle to the tab control.
 * \param PaintDc A handle to the paint device context.
 * \param ClientRect The client rectangle.
 * \param Context A pointer to a PHP_THEME_TAB_PAINT_CONTEXT structure.
 */
VOID CALLBACK PhpThemePaintTabControlCallback(
    _In_ HWND WindowHandle,
    _In_ HDC PaintDc,
    _In_ PRECT ClientRect,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_TAB_PAINT_CONTEXT paintContext = Context;

    ThemeWindowRenderTabControl(
        paintContext->Context,
        WindowHandle,
        PaintDc,
        ClientRect,
        paintContext->WindowProcedure
        );
}

/**
 * Buffered paint callback for themed combo boxes.
 *
 * \param WindowHandle A handle to the combo box.
 * \param PaintDc A handle to the paint device context.
 * \param ClientRect The client rectangle.
 * \param Context A pointer to a PHP_THEME_COMBO_PAINT_CONTEXT structure.
 */
VOID CALLBACK PhpThemePaintComboBoxCallback(
    _In_ HWND WindowHandle,
    _In_ HDC PaintDc,
    _In_ PRECT ClientRect,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_COMBO_PAINT_CONTEXT paintContext = Context;

    ThemeWindowComboBoxExcludeRect(
        paintContext->Context,
        WindowHandle,
        PaintDc,
        ClientRect,
        paintContext->WindowProcedure
        );

    ThemeWindowRenderComboBox(
        paintContext->Context,
        WindowHandle,
        PaintDc,
        ClientRect,
        paintContext->WindowProcedure
        );
}

/**
 * Applies the window theme to a window and its child windows.
 *
 * \param WindowHandle A handle to the window.
 * \param EnableThemeSupport TRUE to apply the custom theme, FALSE to apply the system theme only.
 */
VOID PhInitializeWindowTheme(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN EnableThemeSupport
    )
{
    PhpFontZoomInitialize();
    PhpInitializeWindowTheme(WindowHandle, EnableThemeSupport, TRUE);
}

/**
 * Calculates the menu metrics for a DPI.
 *
 * \param Metrics A variable which receives the metrics.
 * \param Dpi The DPI.
 */
VOID PhpThemeUpdateMenuMetrics(
    _Out_ PPHP_THEME_MENU_METRICS Metrics,
    _In_ LONG Dpi
    )
{
    Metrics->Dpi = Dpi;
    Metrics->TextInset = PhScaleToDisplay(8, Dpi);
    Metrics->TextOffsetY = PhScaleToDisplay(3, Dpi);
    Metrics->GutterWidth = PhScaleToDisplay(25, Dpi);
    Metrics->DefaultItemSize = PhScaleToDisplay(100, Dpi);
    Metrics->ExtraItemWidth = PhScaleToDisplay(90, Dpi);
    Metrics->ExtraItemHeight = PhScaleToDisplay(1, Dpi);
}

/**
 * Calculates the metrics of a themed window for its current DPI.
 *
 * \param Context The themed window context.
 * \param WindowHandle A handle to the window.
 */
VOID PhpThemeUpdateWindowMetrics(
    _Out_ PPHP_THEME_WINDOW_CONTEXT Context,
    _In_ HWND WindowHandle
    )
{
    LONG ncDpi = PhGetWindowNcDpi(WindowHandle);

    LONG dpi = PhGetWindowDpi(WindowHandle);

    PhpThemeUpdateMenuMetrics(&Context->MenuMetrics, dpi);
    Context->ButtonImageInset = PhScaleToDisplay(1, dpi);
    Context->ButtonImageSpacing = PhScaleToDisplay(5, dpi);
    Context->MenuBarExtraWidth = PhScaleToDisplay(16, ncDpi) / 2;
    Context->MenuBarExtraHeight = PhScaleToDisplay(8, ncDpi);
}

/**
 * Retrieves the theme context of a themed window.
 *
 * \param WindowHandle A handle to the window.
 * \return The theme context, or NULL if the window is not themed.
 */
PPHP_THEME_WINDOW_CONTEXT PhpThemeGetWindowMetricsContext(
    _In_ HWND WindowHandle
    )
{
    if (PhGetWindowProcedure(WindowHandle) == PhpThemeWindowSubclassProc)
        return PhGetWindowContext(WindowHandle, LONG_MAX);

    return NULL;
}

/**
 * Retrieves the menu metrics of a window.
 *
 * \param WindowHandle A handle to the window.
 * \param Fallback A variable which receives the metrics if the window is not themed.
 * \return The menu metrics.
 */
PPHP_THEME_MENU_METRICS PhpThemeGetMenuMetrics(
    _In_ HWND WindowHandle,
    _Out_ PPHP_THEME_MENU_METRICS Fallback
    )
{
    PPHP_THEME_WINDOW_CONTEXT context = PhpThemeGetWindowMetricsContext(WindowHandle);

    if (context)
        return &context->MenuMetrics;

    PhpThemeUpdateMenuMetrics(Fallback, PhGetWindowDpi(WindowHandle));
    return Fallback;
}

/**
 * Calculates the list view group header metrics for a DPI.
 *
 * \param Metrics A variable which receives the metrics.
 * \param Dpi The DPI.
 */
VOID PhpThemeUpdateListViewGroupMetrics(
    _Out_ PPHP_THEME_LISTVIEW_GROUP_METRICS Metrics,
    _In_ LONG Dpi
    )
{
    Metrics->FontHeight = PhScaleToDisplay(-11, Dpi);
    Metrics->ButtonSize = PhScaleToDisplay(16, Dpi);
    Metrics->ButtonMargin = PhScaleToDisplay(6, Dpi);
    Metrics->ChevronHalfWidth = PhScaleToDisplay(4, Dpi);
    Metrics->ChevronHalfHeight = PhScaleToDisplay(2, Dpi);
    Metrics->PenWidth = PhScaleToDisplay(1, Dpi);
    Metrics->ButtonReserve = PhScaleToDisplay(26, Dpi);
    Metrics->TextInset = PhScaleToDisplay(10, Dpi);
    Metrics->RuleGap = PhScaleToDisplay(2, Dpi);
}

/**
 * Applies the window theme to a window.
 *
 * \param WindowHandle A handle to the window.
 * \param EnableThemeSupport TRUE to apply the custom theme, FALSE to apply the system theme only.
 * \param IncludeChildren TRUE to also theme the child windows, otherwise FALSE.
 */
VOID PhpInitializeWindowTheme(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN EnableThemeSupport,
    _In_ BOOLEAN IncludeChildren
    )
{
    static PH_INITONCE paletteInitOnce = PH_INITONCE_INIT;

    PhBufferedPaintInit();

    if (PhBeginInitOnce(&paletteInitOnce))
    {
        // Populate the palette + mirror globals before any paint code runs.
        // When custom theming is disabled, the System palette resolves from
        // GetSysColor so menus, backgrounds and borders inherit the user's
        // current Windows color scheme instead of the dark defaults. Skip this
        // when a palette was already selected (e.g. PhApplyThemeMode at startup)
        // so the chosen Light/Dark/Custom theme is not overwritten.
        if (!PhpWindowThemePaletteApplied)
            PhSetWindowThemePalette(EnableThemeSupport ? PhWindowThemeDark : PhWindowThemeSystem, NULL);
        PhpApplyUxThemeAppMode();
        PhEndInitOnce(&paletteInitOnce);
    }

    PhInitializeThemeWindowFrame(WindowHandle);

    PhpThemeEnsureBackgroundBrush();

    if (EnableThemeSupport)
    {
        WNDPROC defaultWindowProc;

        defaultWindowProc = PhGetWindowProcedure(WindowHandle);

        if (defaultWindowProc != PhpThemeWindowSubclassProc)
        {
            PPHP_THEME_WINDOW_CONTEXT context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_CONTEXT));

            context->DefaultWindowProc = defaultWindowProc;
            PhpThemeUpdateWindowMetrics(context, WindowHandle);
            PhSetWindowContext(WindowHandle, LONG_MAX, context);
            PhSetWindowProcedure(WindowHandle, PhpThemeWindowSubclassProc);

            if (WindowsVersion >= WINDOWS_10_RS5)
            {
                WCHAR windowClassName[MAX_PATH];

                if (NT_SUCCESS(PhGetClassName(WindowHandle, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)))
                {
                    if (PhEqualStringZ(windowClassName, L"PhTreeNew", FALSE) || PhEqualStringZ(windowClassName, WC_LISTVIEW, FALSE))
                    {
                        PhAllowDarkModeForWindow(WindowHandle, PhThemeWindowUseDarkBackground());   // HACK for dynamically generated plugin tabs
                    }
                }
            }
        }

        if (IncludeChildren)
        {
            PhpThemeEnumDirectChildWindows(
                WindowHandle,
                PhpThemeWindowEnumChildWindows,
                NULL
                );
        }

        // Nested dialogs may initialize here too. Let their invalid regions
        // coalesce instead of painting while ancestors are still being themed.
      //  RedrawWindow(WindowHandle, NULL, NULL,
      //      RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
    }
    else
    {
        //EnableThemeDialogTexture(WindowHandle, ETDT_ENABLETAB);
    }
}

/**
 * Removes the window theme from a window, its child windows and the other windows of the process.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhUninitializeWindowTheme(
    _In_ HWND WindowHandle
    )
{
    PhpUninitializeWindowTheme(WindowHandle, TRUE, TRUE);
}

/**
 * Removes the window theme from a window and its child windows.
 *
 * \param WindowHandle A handle to the window.
 * \param IncludeProcessWindows TRUE to also remove the theme from the other top-level windows of the process.
 * \param RedrawRoot TRUE to redraw the window afterwards, otherwise FALSE.
 */
VOID PhpUninitializeWindowTheme(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN IncludeProcessWindows,
    _In_ BOOLEAN RedrawRoot
    )
{
    HWND currentWindow = NULL;
    WCHAR windowClassName[MAX_PATH];

    if (!WindowHandle)
        return;

    if (!NT_SUCCESS(PhGetClassName(WindowHandle, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)))
        windowClassName[0] = UNICODE_NULL;

    do
    {
        if (currentWindow = FindWindowEx(WindowHandle, currentWindow, NULL, NULL))
        {
            PhpUninitializeWindowTheme(currentWindow, FALSE, FALSE);
        }
    } while (currentWindow);

    PhInitializeThemeWindowFrame(WindowHandle);

    if (PhEqualStringZ(windowClassName, L"PhTreeNew", FALSE))
    {
        TreeNew_ThemeSupport(WindowHandle, FALSE);

        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = TreeNew_GetTooltips(WindowHandle);

            HWND headerWindow;

            PhWindowThemeSetDarkMode(tooltipWindow, FALSE);
            PhWindowThemeSetDarkMode(WindowHandle, FALSE);
            PhAllowDarkModeForWindow(WindowHandle, FALSE);

            // Undo the dark item-view theme applied to the native headers.
            if (headerWindow = TreeNew_GetFixedHeader(WindowHandle))
            {
                PhAllowDarkModeForWindow(headerWindow, FALSE);
                PhSetControlTheme(headerWindow, L"Explorer");
                PhInvalidateRect(headerWindow, NULL, FALSE);
            }

            if (headerWindow = TreeNew_GetHeader(WindowHandle))
            {
                PhAllowDarkModeForWindow(headerWindow, FALSE);
                PhSetControlTheme(headerWindow, L"Explorer");
                PhInvalidateRect(headerWindow, NULL, FALSE);
            }
        }

        //PhSetControlTheme(WindowHandle, L"");
        PhSetWindowFrameChanged(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_TABCONTROL, FALSE))
    {
        PPHP_THEME_WINDOW_TAB_CONTEXT context;

        if (
            PhGetWindowProcedure(WindowHandle) == PhpThemeWindowTabControlWndSubclassProc &&
            (context = PhGetWindowContext(WindowHandle, LONG_MAX))
            )
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, context->DefaultWindowProc, LONG_MAX);
            PhFree(context);
        }
    }
    else if (PhEqualStringZ(windowClassName, WC_SCROLLBAR, FALSE))
    {
        PhWindowThemeSetDarkMode(WindowHandle, FALSE);
    }
    else if (PhEqualStringZ(windowClassName, L"PhScrollNew", FALSE))
    {
        PhAllowDarkModeForWindow(WindowHandle, FALSE);
        //SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
    }
    else if (PhEqualStringZ(windowClassName, L"PhTabNew", FALSE))
    {
        SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
    }
    else if (PhEqualStringZ(windowClassName, L"PhHeaderNew", FALSE))
    {
        PhAllowDarkModeForWindow(WindowHandle, FALSE);
        SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
    }
    else if (PhEqualStringZ(windowClassName, L"PhGraph", FALSE))
    {
        PhSetWindowFrameChanged(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_LISTVIEW, FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = ListView_GetToolTips(WindowHandle);

            PhAllowDarkModeForWindow(WindowHandle, FALSE);
            PhSetControlTheme(WindowHandle, L"Explorer");
            PhWindowThemeSetDarkMode(tooltipWindow, FALSE);
        }

        PhSetWindowFrameChanged(WindowHandle);

        if (PhGetWindowProcedure(WindowHandle) == PhpThemeWindowListViewControlSubclassProc)
        {
            PPHP_THEME_WINDOW_LISTVIEW_CONTEXT context = PhGetWindowContext(WindowHandle, LONG_MAX);

            if (context)
            {
                PhpThemeDestroyControlContext(WindowHandle, context->DefaultWindowProc, LONG_MAX, context, NULL);
            }
        }

        ListView_SetBkColor(WindowHandle, CLR_NONE);
        ListView_SetTextBkColor(WindowHandle, CLR_NONE);
        ListView_SetTextColor(WindowHandle, CLR_DEFAULT);
    }
    else if (PhEqualStringZ(windowClassName, WC_TREEVIEW, FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = TreeView_GetToolTips(WindowHandle);

            PhWindowThemeSetDarkMode(WindowHandle, FALSE);
            PhWindowThemeSetDarkMode(tooltipWindow, FALSE);
        }

        TreeView_SetBkColor(WindowHandle, CLR_NONE);
        TreeView_SetTextColor(WindowHandle, CLR_DEFAULT);
    }
    else if (PhEqualStringZ(windowClassName, L"RICHEDIT50W", FALSE))
    {
        SendMessage(WindowHandle, WM_USER + 67, TRUE, 0);
        PhWindowThemeSetDarkMode(WindowHandle, FALSE);
        PhSetWindowFrameChanged(WindowHandle);
    }
    else if (
        PhEqualStringZ(windowClassName, WC_LISTBOX, FALSE) ||
        PhEqualStringZ(windowClassName, L"ComboLBox", FALSE)
        )
    {
        PPHP_THEME_WINDOW_STATUSBAR_CONTEXT context;

        if (WindowsVersion >= WINDOWS_10_RS5)
            PhWindowThemeSetDarkMode(WindowHandle, FALSE);

        if (
            PhGetWindowProcedure(WindowHandle) == (WNDPROC)PhpThemeWindowListBoxControlSubclassProc &&
            (context = PhGetWindowContext(WindowHandle, LONG_MAX))
            )
        {
            PhpThemeDestroyListBoxContext(WindowHandle, context);
        }
    }
    else if (PhEqualStringZ(windowClassName, WC_COMBOBOX, FALSE))
    {
        PPHP_THEME_WINDOW_COMBO_CONTEXT context;
        COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

        if (SendMessage(WindowHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)&info))
        {
            if (info.hwndList)
                PhWindowThemeSetDarkMode(info.hwndList, FALSE);
        }

        if (
            PhGetWindowProcedure(WindowHandle) == (WNDPROC)PhpThemeWindowComboBoxControlSubclassProc &&
            (context = PhGetWindowContext(WindowHandle, LONG_MAX))
            )
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, context->DefaultWindowProc, LONG_MAX);

            if (context->ThemeHandle)
                PhCloseThemeData(context->ThemeHandle);

            PhFree(context);
        }

        //InvalidateRect(WindowHandle, NULL, FALSE);
    }
    else if (PhEqualStringZ(windowClassName, L"CHECKLIST_ACLUI", FALSE))
    {
        WNDPROC oldWndProc;

        if (WindowsVersion >= WINDOWS_10_RS5)
            PhWindowThemeSetDarkMode(WindowHandle, FALSE);

        if (
            GetWindowLongPtr(WindowHandle, GWLP_WNDPROC) == (LONG_PTR)PhpThemeWindowACLUISubclassProc &&
            (oldWndProc = PhGetWindowContext(WindowHandle, LONG_MAX))
            )
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);
        }
    }
    else if (PhEqualStringZ(windowClassName, WC_BUTTON, FALSE))
    {
        ULONG style = PhGetWindowStyle(WindowHandle);

        if ((style & BS_TYPEMASK) == BS_GROUPBOX)
        {
            PPHP_THEME_WINDOW_GROUPBOX_CONTEXT context;
            LONG_PTR windowProc = GetWindowLongPtr(WindowHandle, GWLP_WNDPROC);

            if (
                (windowProc == (LONG_PTR)PhpThemeWindowGroupBoxSubclassProc ||
                windowProc == (LONG_PTR)PhThemeWindowGroupBoxExSubclassProc) &&
                (context = PhGetWindowContext(WindowHandle, LONG_MAX))
                )
            {
                PhpThemeRestoreSubclassWindowProcedure(WindowHandle, context->DefaultWindowProc, LONG_MAX);
                PhFree(context);
            }
        }
        else
        {
            PhWindowThemeSetDarkMode(WindowHandle, FALSE);
        }
    }
    else if (PhEqualStringZ(windowClassName, WC_EDIT, FALSE))
    {
        PPHP_THEME_WINDOW_EDIT_CONTEXT context;

        if (PhGetWindowStyle(WindowHandle) & ES_MULTILINE)
            PhWindowThemeSetDarkMode(WindowHandle, FALSE);

        PhSetControlTheme(WindowHandle, L"Explorer");
        //SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);

        if (
            PhGetWindowProcedure(WindowHandle) == PhEditBorderWndSubclassProc &&
            (context = PhGetWindowContext(WindowHandle, SHRT_MAX))
            )
        {
            PhpThemeDestroyControlContext(WindowHandle, context->DefaultWindowProc, SHRT_MAX, context, &context->NcPaintRegion);
        }

        SetWindowPos(WindowHandle, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    else if (PhEqualStringZ(windowClassName, WC_LINK, FALSE))
    {
        PhAllowDarkModeForWindow(WindowHandle, FALSE);
        PhSetControlTheme(WindowHandle, L"Explorer");
    }

    if (PhGetWindowContext(WindowHandle, LONG_MAX) && PhGetWindowProcedure(WindowHandle) == PhpThemeWindowSubclassProc)
    {
        PPHP_THEME_WINDOW_CONTEXT context = PhGetWindowContext(WindowHandle, LONG_MAX);

        PhpThemeRestoreSubclassWindowProcedure(WindowHandle, context->DefaultWindowProc, LONG_MAX);
        PhFree(context);
    }

    // Only roots request a repaint, after all their descendants are restyled.
    // Queue rather than synchronously painting during a process-wide transition.
    if (RedrawRoot)
        RedrawWindow(WindowHandle, NULL, NULL,
            RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);

    if (IncludeProcessWindows)
    {
        currentWindow = NULL;

        do
        {
            if (currentWindow = FindWindowEx(NULL, currentWindow, NULL, NULL))
            {
                CLIENT_ID clientId;

                if (NT_SUCCESS(PhGetWindowClientId(currentWindow, &clientId)) &&
                    clientId.UniqueProcess == NtCurrentProcessId() && currentWindow != WindowHandle)
                {
                    PhpUninitializeWindowTheme(currentWindow, FALSE, TRUE);
                }
            }
        } while (currentWindow);
    }
}

// Reads the per-user "AppsUseLightTheme" preference from the registry. This is
// the low-level fallback used when the uxtheme dark-mode exports are missing
// (pre-Win10-RS5). Returns TRUE when apps should use the light theme.
/**
 * Queries a boolean Windows personalization preference.
 *
 * \param Name The name of the registry value.
 * \return TRUE if the preference is enabled or missing, otherwise FALSE.
 */
BOOLEAN PhpQueryThemePreference(
    _In_ PCWSTR Name
    )
{
    static CONST PH_STRINGREF keyPath = PH_STRINGREF_INIT(L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize");
    HANDLE keyHandle;
    BOOLEAN enabled = TRUE;

    if (NT_SUCCESS(PhOpenKey(&keyHandle, KEY_READ, PH_KEY_CURRENT_USER, &keyPath, 0)))
    {
        // The registry helper returns ULONG_MAX for missing or invalid DWORDs.
        ULONG value = PhQueryRegistryUlongZ(keyHandle, Name);
        if (value != ULONG_MAX)
            enabled = !!value;
        NtClose(keyHandle);
    }

    return enabled;
}

// Read the Windows preference independently of the process app-mode override.
/**
 * Determines whether Windows is configured to use dark mode for apps.
 *
 * \return TRUE if apps should use dark mode, otherwise FALSE.
 */
BOOLEAN PhQueryWindowsUseDarkMode(
    VOID
    )
{
    return !PhpQueryThemePreference(L"AppsUseLightTheme");
}

// Reads the Windows transparency effects preference (Settings >
// Personalization > Colors). DWM does not composite the Mica/acrylic backdrop
// when this is off. Kept private: the applications carry their own copy of this
// query (SystemInformer/delayhook.c, tools/peview/delayhook.c) and phlib must
// not collide with those symbols at link time.
/**
 * Determines whether Windows transparency effects are enabled.
 *
 * \return TRUE if transparency effects are enabled, otherwise FALSE.
 */
BOOLEAN PhpQueryThemeTransparencyEnabled(
    VOID
    )
{
    return PhpQueryThemePreference(L"EnableTransparency");
}

// Applies a user-facing theme mode (see PH_THEME_MODE) by selecting the
// matching palette. Only meaningful when PhEnableThemeSupport is TRUE; callers
// must honour the master gate. When RootWindow is supplied the change is
// applied live (palette swap + re-theme); otherwise only the palette is
// selected (startup, before the window exists).
/**
 * Applies a theme mode.
 *
 * \param Mode The theme mode (PH_THEME_MODE).
 * \param RootWindow An optional handle to the window to re-theme.
 */
VOID PhApplyThemeMode(
    _In_ ULONG Mode,
    _In_opt_ HWND RootWindow
    )
{
    PH_WINDOW_THEME_ID themeId;

    switch (Mode)
    {
    case PhThemeModeLight:
        themeId = PhWindowThemeLight;
        break;
    case PhThemeModeDark:
        themeId = PhWindowThemeDark;
        break;
    case PhThemeModeCustom:
        // The custom palette is zero-initialized until configured; seed it from
        // the dark palette so selecting Custom never yields an unusable UI.
        if (!PhpWindowThemeCustom1PaletteInitialized)
        {
            PhpWindowThemeCustom1Palette = PhpWindowThemeDarkPalette;
            PhpWindowThemeCustom1PaletteInitialized = TRUE;
        }
        themeId = PhWindowThemeCustom1;
        break;
    case PhThemeModeExplorer:
        themeId = PhWindowThemeExplorer;
        break;
    case PhThemeModeAutomatic:
    default:
        themeId = PhQueryWindowsUseDarkMode() ? PhWindowThemeDark : PhWindowThemeLight;
        break;
    }

    if (Mode == PhThemeModeAutomatic || Mode == PhThemeModeExplorer)
    {
        HIGHCONTRASTW contrast = { sizeof(HIGHCONTRASTW) };

        if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
            (contrast.dwFlags & HCF_HIGHCONTRASTON))
            themeId = PhWindowThemeSystem;
    }

    if (RootWindow)
        PhSetCurrentWindowTheme(themeId, RootWindow);
    else
        PhSetWindowThemePalette(themeId, NULL);
}

/**
 * Applies the window theme to a window, using dark mode if Windows is configured to use dark mode.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhInitializeWindowThemeEx(
    _In_ HWND WindowHandle
    )
{
    PhInitializeWindowTheme(WindowHandle, PhQueryWindowsUseDarkMode());
}

/**
 * Re-applies the window theme to a window and its child windows after the theme changed.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhReInitializeWindowTheme(
    _In_ HWND WindowHandle
    )
{
    PHP_THEME_WINDOW_ENUM_CONTEXT enumContext;
    HWND currentWindow = NULL;

    PhpApplyUxThemeAppMode();

    PhInitializeThemeWindowFrame(WindowHandle);

    // Re-point the class background brush of every tracked class at the current brush.
    // Theme support being toggled changes the class brush without a palette change. (dmex)
    PhUpdateWindowClassBackground(WindowHandle);
    PhpThemeUpdateWindowClasses();

    if (!PhEnableThemeSupport)
        return;

    PhpThemeEnsureBackgroundBrush();

    enumContext.Reinitialize = TRUE;

    PhpApplyThemeWindow(WindowHandle, TRUE);

    PhpThemeEnumDirectChildWindows(
        WindowHandle,
        PhpReInitializeThemeWindowEnumChildWindows,
        &enumContext
        );

    RedrawWindow(WindowHandle, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);

    if (!PhpThemeReInitializeMessage)
        PhpThemeReInitializeMessage = RegisterWindowMessage(L"PhThemeReInitialize");

    do
    {
        if (currentWindow = FindWindowEx(NULL, currentWindow, NULL, NULL))
        {
            CLIENT_ID clientId;
            WCHAR windowClassName[MAX_PATH];

            if (currentWindow == WindowHandle)
                continue;

            if (!NT_SUCCESS(PhGetWindowClientId(currentWindow, &clientId)))
                continue;

            if (clientId.UniqueProcess != NtCurrentProcessId())
                continue;

            if (!NT_SUCCESS(PhGetClassName(currentWindow, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)))
                continue;

            //dprintf("PhReInitializeWindowTheme: %S\r\n", windowClassName);

            if (!PhEqualStringZ(windowClassName, L"#32770", FALSE))
                continue;

            if (clientId.UniqueThread != NtCurrentThreadId())
            {
                // Windows owned by other GUI threads (System Information, properties, etc)
                // must not be subclassed or re-themed from this thread. Ask windows that
                // are already themed to refresh themselves on their own thread and leave
                // windows that opted out of the theme subclass untouched. (dmex)
                if (PhpThemeReInitializeMessage && PhpThemeGetWindowMetricsContext(currentWindow))
                {
                    PostMessage(currentWindow, PhpThemeReInitializeMessage, 0, 0);
                }

                continue;
            }

            PhpReInitializeThemeDialogWindow(currentWindow);
        }
    } while (currentWindow);

    //RedrawWindow(WindowHandle, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

#define DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1 19
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_CAPTION_COLOR
#define DWMWA_CAPTION_COLOR 35
#endif
#ifndef DWMWA_BORDER_COLOR
#define DWMWA_BORDER_COLOR 34
#endif
#ifndef DWMWA_COLOR_DEFAULT
#define DWMWA_COLOR_DEFAULT 0xffffffff
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

/**
 * Retrieves a DWM window attribute.
 *
 * \param WindowHandle A handle to the window.
 * \param AttributeId The DWMWA_* attribute identifier.
 * \param Attribute A buffer which receives the attribute value.
 * \param AttributeLength The size of the buffer, in bytes.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhGetWindowThemeAttribute(
    _In_ HWND WindowHandle,
    _In_ ULONG AttributeId,
    _Out_writes_bytes_(AttributeLength) PVOID Attribute,
    _In_ ULONG AttributeLength
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT (WINAPI* DwmGetWindowAttribute_I)(
        _In_ HWND WindowHandle,
        _In_ ULONG AttributeId,
        _Out_writes_bytes_(AttributeLength) PVOID Attribute,
        _In_ ULONG AttributeLength
        );

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"dwmapi.dll"))
        {
            DwmGetWindowAttribute_I = PhGetDllBaseProcedureAddress(baseAddress, "DwmGetWindowAttribute", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!DwmGetWindowAttribute_I)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return DwmGetWindowAttribute_I(WindowHandle, AttributeId, Attribute, AttributeLength);
}

/**
 * Sets a DWM window attribute.
 *
 * \param WindowHandle A handle to the window.
 * \param AttributeId The DWMWA_* attribute identifier.
 * \param Attribute The attribute value.
 * \param AttributeLength The size of the attribute value, in bytes.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhSetWindowThemeAttribute(
    _In_ HWND WindowHandle,
    _In_ ULONG AttributeId,
    _In_reads_bytes_(AttributeLength) PVOID Attribute,
    _In_ ULONG AttributeLength
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT (WINAPI* DwmSetWindowAttribute_I)(
        _In_ HWND WindowHandle,
        _In_ ULONG AttributeId,
        _In_reads_bytes_(AttributeLength) PVOID Attribute,
        _In_ ULONG AttributeLength
        );

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"dwmapi.dll"))
        {
            DwmSetWindowAttribute_I = PhGetDllBaseProcedureAddress(baseAddress, "DwmSetWindowAttribute", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!DwmSetWindowAttribute_I)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return DwmSetWindowAttribute_I(WindowHandle, AttributeId, Attribute, AttributeLength);
}

/**
 * Determines whether the desktop of the current thread is composed by DWM.
 *
 * \return TRUE if DWM is composing the desktop, otherwise FALSE.
 * \remarks DWM isn't running in Windows PE and Windows RE. The documentation says
 * DwmIsCompositionEnabled always returns TRUE since Windows 8, but it still queries
 * the current state (IsThreadDesktopComposited).
 */
BOOLEAN PhIsDesktopCompositionEnabled(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT (WINAPI* DwmIsCompositionEnabled_I)(
        _Out_ PBOOL Enabled
        );
    HRESULT status;
    BOOL enabled = FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"dwmapi.dll"))
        {
            DwmIsCompositionEnabled_I = PhGetDllBaseProcedureAddress(baseAddress, "DwmIsCompositionEnabled", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!DwmIsCompositionEnabled_I)
        return FALSE;

    status = DwmIsCompositionEnabled_I(&enabled);

    if (HR_FAILED(status))
        return FALSE;

    return !!enabled;
}

/**
 * Sets the border color of a window.
 *
 * \param WindowHandle A handle to the window.
 * \param Color The border color.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhSetWindowBorderColor(
    _In_ HWND WindowHandle,
    _In_ COLORREF Color
    )
{
    return PhSetWindowThemeAttribute(WindowHandle, DWMWA_BORDER_COLOR, &Color, sizeof(COLORREF));
}

/**
 * Retrieves the window border color for the specified state.
 *
 * \param IsActive TRUE if the window is active, otherwise FALSE.
 * \param IsHandleFiltered TRUE if the process handle is filtered, otherwise FALSE.
 * \param IsProtectedProcess TRUE if the process is protected, otherwise FALSE.
 * \param IsIsolatedUserMode TRUE if the process is an Isolated User Mode process, otherwise FALSE.
 * \return The border color. If custom border colors are disabled, the default color is returned.
 */
COLORREF PhGetWindowBorderColor(
    _In_ BOOLEAN IsActive,
    _In_ BOOLEAN IsHandleFiltered,
    _In_ BOOLEAN IsProtectedProcess,
    _In_ BOOLEAN IsIsolatedUserMode
    )
{
    if (!PhEnableWindowBorderColor)
    {
        if (WindowsVersion >= WINDOWS_11)
            return DWMWA_COLOR_DEFAULT;
        return 0;
    }

    if (IsHandleFiltered)
        return PhpWindowThemeCurrentPalette.FilteredBorderColor;

    if (IsProtectedProcess || IsIsolatedUserMode)
        return PhpWindowThemeCurrentPalette.ProtectedBorderColor;

    return IsActive
        ? PhpWindowThemeCurrentPalette.WindowActiveBorderColor
        : PhpWindowThemeCurrentPalette.WindowInactiveBorderColor;
}

/**
 * Extends the window frame into the client area so DWM composites the system
 * backdrop wherever the client pixels have an alpha of zero. Pass an all-zero
 * MARGINS to remove a previous extension.
 *
 * \param WindowHandle The window to extend the frame into.
 * \param Margins The client area margins to extend the frame into.
 * \return Successful or errant status.
 */
HRESULT PhSetWindowFrameMargins(
    _In_ HWND WindowHandle,
    _In_ const PH_WINDOW_MARGINS* Margins
    )
{
    C_ASSERT(sizeof(PH_WINDOW_MARGINS) == sizeof(MARGINS));
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT (WINAPI* DwmExtendFrameIntoClientArea_I)(
        _In_ HWND WindowHandle,
        _In_ const MARGINS* Margins
        );

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"dwmapi.dll"))
        {
            DwmExtendFrameIntoClientArea_I = PhGetDllBaseProcedureAddress(baseAddress, "DwmExtendFrameIntoClientArea", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!DwmExtendFrameIntoClientArea_I)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return DwmExtendFrameIntoClientArea_I(WindowHandle, (const MARGINS*)Margins);
}

/**
 * Retrieves the window border color for the active state.
 *
 * \param IsActive TRUE if the window is active, otherwise FALSE.
 * \return The border color.
 */
COLORREF PhGetWindowActiveBorderColor(
    _In_ BOOLEAN IsActive
    )
{
    return PhGetWindowBorderColor(IsActive, FALSE, FALSE, FALSE);
}

/**
 * Updates the border color of a window for the active state.
 *
 * \param WindowHandle A handle to the window.
 * \param Active TRUE if the window is active, otherwise FALSE.
 * \param UseAccentColor Use the DWM colorization color when active.
 */
VOID PhUpdateThemeWindowBorderColor(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Active,
    _In_ BOOLEAN UseAccentColor
    )
{
    COLORREF borderColor;

    borderColor = PhGetWindowActiveBorderColor(Active);

    if (UseAccentColor && Active && PhEnableWindowBorderColor)
    {
        static PH_INITONCE initOnce = PH_INITONCE_INIT;
        static HRESULT (WINAPI* DwmGetColorizationColor_I)(
            _Out_ PULONG Colorization,
            _Out_ PBOOL OpaqueBlend
            );

        if (PhBeginInitOnce(&initOnce))
        {
            PVOID baseAddress;

            baseAddress = PhLoadLibrary(L"dwmapi.dll");

            if (baseAddress)
            {
                DwmGetColorizationColor_I = PhGetDllBaseProcedureAddress(baseAddress, "DwmGetColorizationColor", 0);
            }

            PhEndInitOnce(&initOnce);
        }

        if (DwmGetColorizationColor_I)
        {
            HRESULT status;
            ULONG colorization;
            BOOL opaqueBlend;

            status = DwmGetColorizationColor_I(&colorization, &opaqueBlend);

            if (SUCCEEDED(status))
                borderColor = RGB((colorization >> 16) & 0xff, (colorization >> 8) & 0xff, colorization & 0xff);
        }
    }

    if (borderColor)
        PhSetWindowBorderColor(WindowHandle, borderColor);
}

/**
 * Applies the theme to the frame of a window, such as the dark title bar and the backdrop.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhInitializeThemeWindowFrame(
    _In_ HWND WindowHandle
    )
{
    if (WindowsVersion >= WINDOWS_10_RS5)
    {
        BOOL boolAttribute;
        ULONG ulongAttribute;

        if (PhEnableThemeSupport)
        {
            BOOLEAN darkMode = PhThemeWindowUseDarkBackground();

            PhAllowDarkModeForWindow(WindowHandle, darkMode);
            PhSetControlTheme(WindowHandle, darkMode ? L"DarkMode_Explorer" : L"Explorer");

            boolAttribute = !!darkMode;

            if (FAILED(PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE, &boolAttribute, sizeof(BOOL))))
            {
                PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &boolAttribute, sizeof(BOOL));
            }

            if (WindowsVersion >= WINDOWS_11)
            {
                COLORREF captionColor = (PhpWindowThemeCurrentId == PhWindowThemeExplorer ||
                    PhpWindowThemeCurrentId == PhWindowThemeSystem) ? DWMWA_COLOR_DEFAULT : PhThemeWindowBackgroundColor;

                PhSetWindowThemeAttribute(WindowHandle, DWMWA_CAPTION_COLOR, &captionColor, sizeof(COLORREF));
            }
        }
        else
        {
            COLORREF colorAttribute;

            PhAllowDarkModeForWindow(WindowHandle, FALSE);
            PhSetControlTheme(WindowHandle, L"Explorer");

            boolAttribute = FALSE;
            PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE, &boolAttribute, sizeof(BOOL));
            PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &boolAttribute, sizeof(BOOL));

            if (WindowsVersion >= WINDOWS_11)
            {
                colorAttribute = DWMWA_COLOR_DEFAULT;
                PhSetWindowThemeAttribute(WindowHandle, DWMWA_CAPTION_COLOR, &colorAttribute, sizeof(COLORREF));
                PhSetWindowThemeAttribute(WindowHandle, DWMWA_BORDER_COLOR, &colorAttribute, sizeof(COLORREF));
            }

            SetWindowPos(
                WindowHandle,
                NULL,
                0,
                0,
                0,
                0,
                SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED
                );
        }

        if (WindowsVersion >= WINDOWS_11_22H2)
        {
            // DWMSBT_MAINWINDOW (Mica) for the Explorer theme, DWMSBT_AUTO otherwise.
            ulongAttribute = (PhEnableThemeSupport && PhpWindowThemeCurrentId == PhWindowThemeExplorer) ? 2 : 1;
            PhSetWindowThemeAttribute(WindowHandle, DWMWA_SYSTEMBACKDROP_TYPE, &ulongAttribute, sizeof(ULONG));
        }

        if (WindowsVersion < WINDOWS_11 && !(PhGetWindowStyle(WindowHandle) & WS_CHILD))
            PhSetWindowFrameChanged(WindowHandle);

        // Fill top-level and layered child windows with the theme background before paint.
        if (!(PhGetWindowStyle(WindowHandle) & WS_CHILD) || (PhGetWindowStyleEx(WindowHandle) & WS_EX_LAYERED))
        {
            PhSetWindowRedirectionBitmapFillColor(WindowHandle, RGB(1, 0, 0));
        }
    }

    PhUpdateThemeWindowBorderColor(WindowHandle, GetActiveWindow() == WindowHandle, FALSE);
}

/**
 * Enables or disables the dark visual style of a control.
 *
 * \param WindowHandle A handle to the control.
 * \param EnableDarkMode TRUE to enable the dark visual style, otherwise FALSE.
 */
VOID PhWindowThemeSetDarkMode(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN EnableDarkMode
    )
{
    //BOOL boolAttribute;

    if (EnableDarkMode && PhEnableThemeSupport)
    {
        PhSetControlTheme(WindowHandle, L"DarkMode_Explorer");
        //PhSetControlTheme(WindowHandle, L"DarkMode_ItemsView");

        //if (WindowsVersion >= WINDOWS_11)
        //{
        //    boolAttribute = TRUE;
        //
        //    if (FAILED(PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE, &boolAttribute, sizeof(BOOL))))
        //    {
        //        PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &boolAttribute, sizeof(BOOL));
        //    }
        //}
    }
    else
    {
        PhSetControlTheme(WindowHandle, L"Explorer");
        //PhSetControlTheme(WindowHandle, L"ItemsView");

        //if (WindowsVersion >= WINDOWS_11)
        //{
        //    boolAttribute = FALSE;
        //
        //    if (FAILED(PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE, &boolAttribute, sizeof(BOOL))))
        //    {
        //        PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_IMMERSIVE_DARK_MODE_BEFORE_20H1, &boolAttribute, sizeof(BOOL));
        //    }
        //}
    }
}

/**
 * Handles WM_CTLCOLOR* messages for themed child controls.
 *
 * \param WindowHandle A handle to the parent window.
 * \param Hdc A handle to the device context of the child control.
 * \param ChildWindowHandle A handle to the child control.
 * \param Type The CTLCOLOR_* control type.
 * \return The background brush of the control.
 */
HBRUSH PhWindowThemeControlColor(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ HWND ChildWindowHandle,
    _In_ LONG Type
    )
{
    SetBkMode(Hdc, Type == CTLCOLOR_EDIT ? OPAQUE : TRANSPARENT);

    if (PhEnableThemeSupport && (Type == CTLCOLOR_EDIT || Type == CTLCOLOR_STATIC))
    {
        PPHP_THEME_WINDOW_EDIT_CONTEXT context;

        if ((context = PhGetWindowContext(ChildWindowHandle, SHRT_MAX)) &&
            PhGetWindowProcedure(ChildWindowHandle) == PhEditBorderWndSubclassProc &&
            !context->NoBorder)
        {
            SetBkMode(Hdc, OPAQUE);
            SetBkColor(Hdc, PHP_THEME_WINDOW_EDIT_COLOR);
            SetTextColor(Hdc, PhThemeWindowTextColor);
            SetDCBrushColor(Hdc, PHP_THEME_WINDOW_EDIT_COLOR);
            return PhStockDcBrush;
        }
    }

    switch (Type)
    {
    case CTLCOLOR_EDIT:
        {
            SetBkColor(Hdc, PHP_THEME_WINDOW_EDIT_COLOR);
            SetTextColor(Hdc, PhThemeWindowTextColor);
            SetDCBrushColor(Hdc, PHP_THEME_WINDOW_EDIT_COLOR);
            return PhStockDcBrush;
        }
        break;
    case CTLCOLOR_SCROLLBAR:
        {
            SetBkMode(Hdc, TRANSPARENT);
            //SetDCBrushColor(Hdc, PHP_THEME_WINDOW_SCROLLBAR_COLOR);
            return PhThemeWindowBackgroundBrush;
        }
        break;
    case CTLCOLOR_MSGBOX:
    case CTLCOLOR_LISTBOX:
    case CTLCOLOR_BTN:
    case CTLCOLOR_DLG:
    case CTLCOLOR_STATIC:
        {
            SetTextColor(Hdc, PhThemeWindowTextColor);
            return PhThemeWindowBackgroundBrush;
        }
        break;
    }

    return PhThemeWindowBackgroundBrush;
}

/**
 * Retrieves the background brush for menu bars.
 *
 * \return The background brush.
 */
HBRUSH PhpGetThemeBarBackgroundBrush(
    VOID
    )
{
    if (PhGetColorBrightness(PhGetWindowThemePalette()->BackgroundColor) < 128)
        return PhGetStockBrush(BLACK_BRUSH);

    return PhThemeWindowBackgroundBrush;
}

/**
 * Paints over the line which Windows draws between the menu bar and the client area.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhWindowThemeMainMenuBorder(
    _In_ HWND WindowHandle
    )
{
    if (GetMenu(WindowHandle))
    {
        RECT clientRect;
        RECT windowRect;
        HDC hdc;

        if (!PhGetClientRect(WindowHandle, &clientRect))
            return;
        if (!PhGetWindowRect(WindowHandle, &windowRect))
            return;

        MapWindowPoints(WindowHandle, NULL, (PPOINT)&clientRect, 2);
        PhOffsetRect(&clientRect, -windowRect.left, -windowRect.top);

        // the rcBar is offset by the window rect (thanks to adzm) (dmex)
        // Cover the entire gap between the bottom of the menu bar and the top
        // of the client area — a fixed 1px leaves a residual line at high DPI.
        RECT rcAnnoyingLine = clientRect;
        MENUBARINFO menuBarInfo = { sizeof(MENUBARINFO) };

        rcAnnoyingLine.bottom = rcAnnoyingLine.top;

        if (GetMenuBarInfo(WindowHandle, OBJID_MENU, 0, &menuBarInfo))
        {
            // Nothing to cover while the menu bar is hidden (for example during a
            // minimize or when the bar has no height). (dmex)
            if (menuBarInfo.rcBar.bottom <= menuBarInfo.rcBar.top)
                return;

            rcAnnoyingLine.top = menuBarInfo.rcBar.bottom - windowRect.top;
        }
        else
        {
            rcAnnoyingLine.top--;
        }

        if (rcAnnoyingLine.top >= rcAnnoyingLine.bottom)
            rcAnnoyingLine.top = rcAnnoyingLine.bottom - 1;

        if (PhRectEmpty(&rcAnnoyingLine))
            return;

        if (hdc = GetWindowDC(WindowHandle))
        {
            FillRect(hdc, &rcAnnoyingLine, PhpGetThemeBarBackgroundBrush());

            PhReleaseDC(WindowHandle, hdc);
        }
    }
}

/**
 * Subclasses a tab control to draw it with the window theme.
 *
 * \param TabControlWindow A handle to the tab control.
 */
VOID PhInitializeThemeWindowTabControl(
    _In_ HWND TabControlWindow
    )
{
    PPHP_THEME_WINDOW_TAB_CONTEXT context;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_TAB_CONTEXT));
    context->DefaultWindowProc = PhGetWindowProcedure(TabControlWindow);
    context->WindowDpi = PhGetWindowDpi(TabControlWindow);
    context->CursorPos.x = LONG_MIN;
    context->CursorPos.y = LONG_MIN;

    SetWindowFont(TabControlWindow, PhApplicationFont, FALSE);

    PhSetWindowContext(TabControlWindow, LONG_MAX, context);
    PhSetWindowProcedure(TabControlWindow, PhpThemeWindowTabControlWndSubclassProc);

    //InvalidateRect(TabControlWindow, NULL, FALSE);
}

/**
 * Calculates the metrics of a themed group box for its current DPI.
 *
 * \param Context The group box context.
 * \param WindowHandle A handle to the group box.
 */
VOID PhpThemeUpdateGroupBoxMetrics(
    _Inout_ PPHP_THEME_WINDOW_GROUPBOX_CONTEXT Context,
    _In_ HWND WindowHandle
    )
{
    Context->WindowDpi = PhGetWindowDpi(WindowHandle);
    Context->TextOffsetX = PhScaleToDisplay(9, Context->WindowDpi);
    Context->TextPadding = PhScaleToDisplay(3, Context->WindowDpi);
}

/**
 * Subclasses a group box to draw it with the window theme.
 *
 * \param GroupBoxHandle A handle to the group box.
 */
VOID PhInitializeThemeWindowGroupBox(
    _In_ HWND GroupBoxHandle
    )
{
    PPHP_THEME_WINDOW_GROUPBOX_CONTEXT context;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_GROUPBOX_CONTEXT));
    context->DefaultWindowProc = PhGetWindowProcedure(GroupBoxHandle);
    PhpThemeUpdateGroupBoxMetrics(context, GroupBoxHandle);
    PhSetWindowContext(GroupBoxHandle, LONG_MAX, context);
    PhSetWindowProcedure(GroupBoxHandle, PhpThemeWindowGroupBoxSubclassProc);

    //PhSetWindowStyle(GroupBoxHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);

    //InvalidateRect(GroupBoxHandle, NULL, FALSE);
}

/**
 * Subclasses a group box to draw it with the window theme, clipping the frame of sibling controls.
 *
 * \param GroupBoxHandle A handle to the group box.
 */
VOID PhInitializeThemeWindowGroupBoxEx(
    _In_ HWND GroupBoxHandle
    )
{
    PPHP_THEME_WINDOW_GROUPBOX_CONTEXT context;
    WNDPROC windowProcedure;

    windowProcedure = PhGetWindowProcedure(GroupBoxHandle);

    if (windowProcedure == PhThemeWindowGroupBoxExSubclassProc)
        return;

    // Remove the generic groupbox subclass applied by PhInitializeWindowTheme so its context isn't leaked. (dmex)
    if (
        windowProcedure == PhpThemeWindowGroupBoxSubclassProc &&
        (context = PhGetWindowContext(GroupBoxHandle, LONG_MAX))
        )
    {
        PhpThemeRestoreSubclassWindowProcedure(GroupBoxHandle, context->DefaultWindowProc, LONG_MAX);
        PhFree(context);
    }

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_GROUPBOX_CONTEXT));
    context->DefaultWindowProc = PhGetWindowProcedure(GroupBoxHandle);
    PhpThemeUpdateGroupBoxMetrics(context, GroupBoxHandle);
    PhSetWindowContext(GroupBoxHandle, LONG_MAX, context);
    PhSetWindowProcedure(GroupBoxHandle, PhThemeWindowGroupBoxExSubclassProc);

    //PhSetWindowStyle(GroupBoxHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);

    //InvalidateRect(GroupBoxHandle, NULL, FALSE);
}

typedef struct _PHP_THEME_GROUPBOX_ENUM_CONTEXT
{
    ULONG Count;
    HWND Handles[64];
} PHP_THEME_GROUPBOX_ENUM_CONTEXT, *PPHP_THEME_GROUPBOX_ENUM_CONTEXT;

// Dialog templates commonly reuse IDC_STATIC for group boxes, so enumerate
// the child windows rather than looking them up by ID. (dmex)
/**
 * Window enumeration callback which collects group box controls.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PHP_THEME_GROUPBOX_ENUM_CONTEXT structure.
 * \return TRUE to continue enumeration, or FALSE when the collection is full.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpInitializeThemeWindowGroupBoxesEnumCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_GROUPBOX_ENUM_CONTEXT context = Context;
    WCHAR windowClassName[16];

    if (
        NT_SUCCESS(PhGetClassName(WindowHandle, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)) &&
        PhEqualStringZ(windowClassName, WC_BUTTON, TRUE) &&
        (PhGetWindowStyle(WindowHandle) & BS_TYPEMASK) == BS_GROUPBOX
        )
    {
        context->Handles[context->Count++] = WindowHandle;
    }

    return context->Count < RTL_NUMBER_OF(context->Handles);
}

/**
 * Prepares every group box on a WS_CLIPCHILDREN dialog to paint its own interior.
 *
 * WS_CLIPCHILDREN excludes the group box rects from the dialog background erase and the
 * default group box only draws its frame, so the interior shows stale pixels. Each group
 * box is clipped against its siblings, moved to the bottom of the z-order (so the controls
 * it contains stay on top) and subclassed to fill its interior.
 *
 * \param ParentWindowHandle The dialog that owns the group boxes.
 */
VOID PhInitializeThemeWindowGroupBoxes(
    _In_ HWND ParentWindowHandle
    )
{
    PHP_THEME_GROUPBOX_ENUM_CONTEXT context;

    context.Count = 0;

    PhpThemeEnumDirectChildWindows(
        ParentWindowHandle,
        PhpInitializeThemeWindowGroupBoxesEnumCallback,
        &context
        );

    // Reorder after enumerating; SetWindowPos changes the sibling chain. (dmex)
    for (ULONG i = 0; i < context.Count; i++)
    {
        PhSetWindowStyle(context.Handles[i], WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
        SetWindowPos(context.Handles[i], HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
        PhInitializeThemeWindowGroupBoxEx(context.Handles[i]);
    }
}

/**
 * Sets the background brush of a menu and its submenus to the theme background brush.
 *
 * \param MenuHandle A handle to the menu.
 */
VOID PhInitializeWindowThemeMainMenu(
    _In_ HMENU MenuHandle
    )
{
    MENUINFO menuInfo;

    memset(&menuInfo, 0, sizeof(MENUINFO));
    menuInfo.cbSize = sizeof(MENUINFO);
    menuInfo.fMask = MIM_BACKGROUND | MIM_APPLYTOSUBMENUS;
    menuInfo.hbrBack = PhThemeWindowBackgroundBrush;

    SetMenuInfo(MenuHandle, &menuInfo);
}

/**
 * Opens the Explorer list-view visual style for menu-bar item backgrounds.
 */
HTHEME PhpThemeWindowOpenMenuTheme(
    _In_ HWND WindowHandle
    )
{
    return PhOpenThemeData(NULL, L"Explorer::ListView", PhGetWindowNcDpi(WindowHandle));
}

/**
 * Handles the undocumented UAH menu bar messages to draw the menu bar with the window theme.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \param Result A variable which receives the result of the message processing.
 * \return TRUE if the message was handled, otherwise FALSE.
 */
BOOLEAN PhThemeWindowUahWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _Out_ LRESULT *Result
    )
{
    switch (WindowMessage)
    {
    case WM_UAHDESTROYWINDOW:
    case WM_UAHINITMENU:
    case WM_UAHNCPAINTMENUPOPUP:
        {
            PUAHMENU item = (PUAHMENU)lParam;

            // These messages maintain native menu state and metrics. Preserve the
            // default procedure's result rather than replacing its bookkeeping.
            *Result = DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
        }
        return TRUE;
    case WM_UAHMEASUREMENUITEM:
        {
            PUAHMEASUREMENUITEM item = (PUAHMEASUREMENUITEM)lParam;
            MENUITEMINFO menuItemInfo;
            WCHAR menuText[256];
            SIZE textSize;
            LONG dpiValue;
            HFONT oldFont = NULL;

            if (!item || !item->um.hmenu)
                break;

            *Result = DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

            // Popup menu items carry accelerator text, check/submenu glyph
            // columns and use the popup metrics, so keep the default measurement
            // and only resize the menu bar items.
            if (item->um.dwFlags & UAHMENU_FLAG_POPUP)
            {
                // Give text items the row height of the DirectComposition menu so both
                // menu renderers have the same spacing.
                memset(&menuItemInfo, 0, sizeof(menuItemInfo));
                menuItemInfo.cbSize = sizeof(menuItemInfo);
                menuItemInfo.fMask = MIIM_FTYPE;

                if (GetMenuItemInfo(item->um.hmenu, item->umi.iPosition, TRUE, &menuItemInfo) &&
                    !(menuItemInfo.fType & (MFT_SEPARATOR | MFT_OWNERDRAW)))
                {
                    LONG itemHeight;

                    dpiValue = PhGetWindowDpi(WindowHandle);
                    itemHeight = PhScaleToDisplay(PhGetEMenuDxItemHeight(), dpiValue);

                    if (item->mis.itemHeight < (UINT)itemHeight)
                        item->mis.itemHeight = itemHeight;
                }

                return TRUE;
            }

            memset(&menuItemInfo, 0, sizeof(menuItemInfo));
            menuItemInfo.cbSize = sizeof(menuItemInfo);
            menuItemInfo.fMask = MIIM_STRING | MIIM_FTYPE;
            menuItemInfo.dwTypeData = menuText;
            menuItemInfo.cch = RTL_NUMBER_OF(menuText);

            if (!GetMenuItemInfo(item->um.hmenu, item->umi.iPosition, TRUE, &menuItemInfo))
                return TRUE;

            // Owner-drawn items are sized by the owner window (WM_MEASUREITEM).
            if (menuItemInfo.fType & (MFT_SEPARATOR | MFT_OWNERDRAW))
                return TRUE;

            if (PhTreeWindowFont)
                oldFont = SelectFont(item->um.hdc, PhTreeWindowFont);

            if (GetTextExtentPoint32(item->um.hdc, menuText, menuItemInfo.cch, &textSize))
            {
                PPHP_THEME_WINDOW_CONTEXT context = PhpThemeGetWindowMetricsContext(WindowHandle);

                dpiValue = context ? 0 : PhGetWindowNcDpi(WindowHandle);
                item->mis.itemWidth = textSize.cx + (context ? context->MenuBarExtraWidth : PhScaleToDisplay(16, dpiValue) / 2);
                item->mis.itemHeight = max(
                    item->mis.itemHeight,
                    (UINT)(textSize.cy + (context ? context->MenuBarExtraHeight : PhScaleToDisplay(8, dpiValue)))
                    );
            }

            if (oldFont)
                SelectFont(item->um.hdc, oldFont);

            return TRUE;
        }
    case WM_UAHDRAWMENU:
        {
            PUAHMENU menu = (PUAHMENU)lParam;
            MENUBARINFO menuBarInfo;
            RECT windowRect;
            RECT menuRect;

            if (!menu || !menu->hdc)
                break;

            // The DC is a window DC whose clip box can span the entire window
            // (e.g. when the menu is dismissed by clicking outside the app), so
            // only fill the menu bar rectangle in window coordinates.
            memset(&menuBarInfo, 0, sizeof(menuBarInfo));
            menuBarInfo.cbSize = sizeof(menuBarInfo);

            if (!GetMenuBarInfo(WindowHandle, OBJID_MENU, 0, &menuBarInfo))
                break;
            if (!GetWindowRect(WindowHandle, &windowRect))
                break;

            menuRect = menuBarInfo.rcBar;
            PhOffsetRect(&menuRect, -windowRect.left, -windowRect.top);

            if (!PhEnableThemeSupport)
            {
                HTHEME themeHandle;
                BOOLEAN themedBackgroundDrawn = FALSE;

                // Use the native menu bar visual style when the custom theme is disabled. (dmex)
                if (themeHandle = PhOpenThemeData(WindowHandle, VSCLASS_MENU, PhGetWindowNcDpi(WindowHandle)))
                {
                    themedBackgroundDrawn = PhDrawThemeBackground(
                        themeHandle,
                        menu->hdc,
                        MENU_BARBACKGROUND,
                        GetActiveWindow() == WindowHandle ? MB_ACTIVE : MB_INACTIVE,
                        &menuRect,
                        NULL
                        );

                    PhCloseThemeData(themeHandle);
                }

                if (!themedBackgroundDrawn)
                    FillRect(menu->hdc, &menuRect, GetSysColorBrush(COLOR_MENUBAR));
            }
            else
            {
                FillRect(menu->hdc, &menuRect, PhpGetThemeBarBackgroundBrush());
            }

            *Result = 0;
            return TRUE;
        }
    case WM_UAHDRAWMENUITEM:
        {
            PUAHDRAWMENUITEM item = (PUAHDRAWMENUITEM)lParam;
            MENUITEMINFO menuItemInfo;
            WCHAR menuText[MAX_PATH];
            PWSTR menuTextBuffer;
            RECT itemRect;
            COLORREF oldTextColor;
            INT oldBkMode;
            HFONT oldFont = NULL;
            UINT drawFlags;
            HTHEME themeHandle;
            BOOLEAN themedBackgroundDrawn = FALSE;

            if (!item || !item->um.hmenu || !item->dis.hDC)
                break;

            // Popup menu items need the check, accelerator and submenu columns,
            // so leave them to the default procedure and only draw menu bar items.
            if (item->um.dwFlags & UAHMENU_FLAG_POPUP)
                break;

            memset(&menuItemInfo, 0, sizeof(menuItemInfo));
            menuItemInfo.cbSize = sizeof(menuItemInfo);
            menuItemInfo.fMask = MIIM_STRING | MIIM_FTYPE | MIIM_STATE | MIIM_BITMAP;
            menuItemInfo.dwTypeData = menuText;
            menuItemInfo.cch = RTL_NUMBER_OF(menuText);

            if (!GetMenuItemInfo(item->um.hmenu, item->umi.iPosition, TRUE, &menuItemInfo))
                break;

            // Owner-drawn items and item bitmaps (including the MDI child
            // minimize/restore/close OEM bitmaps) need the native layout.
            if ((menuItemInfo.fType & MFT_OWNERDRAW) || menuItemInfo.hbmpItem)
                break;

            menuTextBuffer = menuText;

            // Skip the leading right-justify marker (same as user32).
            if (menuItemInfo.cch && menuTextBuffer[0] == L'\b')
            {
                menuTextBuffer++;
                menuItemInfo.cch--;
            }

            itemRect = item->dis.rcItem;

            drawFlags = DT_CENTER | DT_VCENTER | DT_SINGLELINE;

            if (item->dis.itemState & ODS_NOACCEL)
                drawFlags |= DT_HIDEPREFIX;

            if (!PhEnableThemeSupport)
            {
                COLORREF textColor;
                LONG backgroundState;
                LONG itemState;
                BOOLEAN disabled;

                // Use the native menu bar visual style when the custom theme is disabled. (dmex)
                disabled = !!(menuItemInfo.fState & (MFS_DISABLED | MFS_GRAYED)) || !!(item->dis.itemState & ODS_INACTIVE);
                backgroundState = (item->dis.itemState & ODS_INACTIVE) ? MB_INACTIVE : MB_ACTIVE;

                if (item->dis.itemState & ODS_SELECTED)
                    itemState = disabled ? MBI_DISABLEDPUSHED : MBI_PUSHED;
                else if (item->dis.itemState & ODS_HOTLIGHT)
                    itemState = disabled ? MBI_DISABLEDHOT : MBI_HOT;
                else
                    itemState = disabled ? MBI_DISABLED : MBI_NORMAL;

                textColor = GetSysColor(disabled ? COLOR_GRAYTEXT : COLOR_MENUTEXT);

                if (themeHandle = PhOpenThemeData(WindowHandle, VSCLASS_MENU, PhGetWindowNcDpi(WindowHandle)))
                {
                    themedBackgroundDrawn = PhDrawThemeBackground(
                        themeHandle,
                        item->dis.hDC,
                        MENU_BARBACKGROUND,
                        backgroundState,
                        &itemRect,
                        NULL
                        );

                    if (themedBackgroundDrawn && !(menuItemInfo.fType & MFT_SEPARATOR))
                    {
                        PhGetThemeColor(themeHandle, MENU_BARITEM, itemState, TMT_TEXTCOLOR, &textColor);
                    }

                    PhCloseThemeData(themeHandle);
                }

                // Hot and pushed items use the Explorer list-view selection, same as the custom theme. (dmex)
                if (themedBackgroundDrawn && (item->dis.itemState & (ODS_SELECTED | ODS_HOTLIGHT)) && !(menuItemInfo.fType & MFT_SEPARATOR))
                {
                    if (themeHandle = PhpThemeWindowOpenMenuTheme(WindowHandle))
                    {
                        PhDrawThemeBackground(
                            themeHandle,
                            item->dis.hDC,
                            LVP_LISTITEM,
                            (item->dis.itemState & ODS_SELECTED) ? LISS_SELECTED : LISS_HOT,
                            &itemRect,
                            NULL
                            );

                        PhCloseThemeData(themeHandle);
                    }
                }

                if (!themedBackgroundDrawn)
                {
                    FillRect(
                        item->dis.hDC,
                        &itemRect,
                        GetSysColorBrush(item->dis.itemState & (ODS_SELECTED | ODS_HOTLIGHT) ? COLOR_MENUHILIGHT : COLOR_MENUBAR)
                        );
                }

                if (!(menuItemInfo.fType & MFT_SEPARATOR))
                {
                    oldBkMode = SetBkMode(item->dis.hDC, TRANSPARENT);
                    if (PhTreeWindowFont)
                        oldFont = SelectFont(item->dis.hDC, PhTreeWindowFont);
                    oldTextColor = SetTextColor(item->dis.hDC, textColor);

                    DrawText(item->dis.hDC, menuTextBuffer, menuItemInfo.cch, &itemRect, drawFlags);
                    SetTextColor(item->dis.hDC, oldTextColor);
                    if (oldFont)
                        SelectFont(item->dis.hDC, oldFont);
                    SetBkMode(item->dis.hDC, oldBkMode);
                }

                *Result = 0;
                return TRUE;
            }

            if (menuItemInfo.fType & MFT_SEPARATOR)
            {
                FillRect(item->dis.hDC, &itemRect, PhpGetThemeBarBackgroundBrush());
                *Result = 0;
                return TRUE;
            }

            if (themeHandle = PhpThemeWindowOpenMenuTheme(WindowHandle))
            {
                if (item->dis.itemState & ODS_SELECTED)
                {
                    themedBackgroundDrawn = PhDrawThemeBackground(
                        themeHandle,
                        item->dis.hDC,
                        LVP_LISTITEM,
                        LISS_SELECTED,
                        &itemRect,
                        NULL
                        );
                }
                else if (item->dis.itemState & ODS_HOTLIGHT)
                {
                    themedBackgroundDrawn = PhDrawThemeBackground(
                        themeHandle,
                        item->dis.hDC,
                        LVP_LISTITEM,
                        LISS_HOT,
                        &itemRect,
                        NULL
                        );
                }

                PhCloseThemeData(themeHandle);
            }

            if (!themedBackgroundDrawn)
            {
                if (item->dis.itemState & ODS_SELECTED)
                {
                    PhpThemeFillRect(item->dis.hDC, &itemRect, PHP_THEME_WINDOW_PRESSED_COLOR);
                }
                else if (item->dis.itemState & ODS_HOTLIGHT)
                {
                    SetDCBrushColor(item->dis.hDC, PhThemeWindowHighlightColor);
                    FillRect(item->dis.hDC, &itemRect, PhStockDcBrush);
                }
                else
                {
                    FillRect(item->dis.hDC, &itemRect, PhpGetThemeBarBackgroundBrush());
                }
            }

            oldBkMode = SetBkMode(item->dis.hDC, TRANSPARENT);
            if (PhTreeWindowFont)
                oldFont = SelectFont(item->dis.hDC, PhTreeWindowFont);
            oldTextColor = SetTextColor(
                item->dis.hDC,
                menuItemInfo.fState & (MFS_DISABLED | MFS_GRAYED) ? PHP_THEME_WINDOW_DISABLED_TEXT_COLOR :
                PhThemeWindowTextColor
                );

            DrawText(item->dis.hDC, menuTextBuffer, menuItemInfo.cch, &itemRect, drawFlags);
            SetTextColor(item->dis.hDC, oldTextColor);
            if (oldFont)
                SelectFont(item->dis.hDC, oldFont);
            SetBkMode(item->dis.hDC, oldBkMode);

            *Result = 0;
            return TRUE;
        }
    }

    return FALSE;
}

/**
 * Subclasses a list box to draw it with the window theme.
 *
 * \param ListBoxControl A handle to the list box.
 */
VOID PhInitializeWindowThemeListboxControl(
    _In_ HWND ListBoxControl
    )
{
    PPHP_THEME_WINDOW_STATUSBAR_CONTEXT context;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_STATUSBAR_CONTEXT));
    context->DefaultWindowProc = (WNDPROC)GetWindowLongPtr(ListBoxControl, GWLP_WNDPROC);
    context->WindowDpi = PhGetWindowDpi(ListBoxControl);
    context->TextPadding = PhScaleToDisplay(2, context->WindowDpi);
    context->CursorPos.x = LONG_MIN;
    context->CursorPos.y = LONG_MIN;

    {
        WCHAR className[MAX_PATH];

        if (NT_SUCCESS(PhGetClassName(ListBoxControl, className, RTL_NUMBER_OF(className), NULL)) &&
            PhEqualStringZ(className, L"ComboLBox", FALSE))
        {
            context->Flags |= PHP_THEME_LISTBOX_FLAG_COMBO;
        }
    }

    PhSetWindowContext(ListBoxControl, LONG_MAX, context);
    SetWindowLongPtr(ListBoxControl, GWLP_WNDPROC, (LONG_PTR)PhpThemeWindowListBoxControlSubclassProc);

    //InvalidateRect(ListBoxControl, NULL, FALSE);
    //SetWindowPos(ListBoxControl, HWND_TOP, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
}

/**
 * Subclasses a combo box to draw it with the window theme.
 *
 * \param ComboBoxControl A handle to the combo box.
 */
VOID PhInitializeWindowThemeComboboxControl(
    _In_ HWND ComboBoxControl
    )
{
    PPHP_THEME_WINDOW_COMBO_CONTEXT context;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_COMBO_CONTEXT));
    context->DefaultWindowProc = (WNDPROC)GetWindowLongPtr(ComboBoxControl, GWLP_WNDPROC);
    context->WindowDpi = PhGetWindowDpi(ComboBoxControl);
    context->ThemeHandle = PhOpenThemeData(ComboBoxControl, VSCLASS_COMBOBOX, context->WindowDpi);
    context->CursorPos.x = LONG_MIN;
    context->CursorPos.y = LONG_MIN;

    PhSetWindowContext(ComboBoxControl, LONG_MAX, context);
    SetWindowLongPtr(ComboBoxControl, GWLP_WNDPROC, (LONG_PTR)PhpThemeWindowComboBoxControlSubclassProc);

    //InvalidateRect(ComboBoxControl, NULL, FALSE);
}

/**
 * Subclasses an ACL editor window to draw it with the window theme.
 *
 * \param ACLUIControl A handle to the ACL editor window.
 */
VOID PhInitializeWindowThemeACLUI(
    _In_ HWND ACLUIControl
)
{
    PhSetWindowContext(ACLUIControl, LONG_MAX, PhGetWindowProcedure(ACLUIControl));
    PhSetWindowProcedure(ACLUIControl, PhpThemeWindowACLUISubclassProc);

    //InvalidateRect(ACLUIControl, NULL, FALSE);
}

/**
 * Subclasses an edit control to draw its border with the window theme.
 *
 * \param EditControl A handle to the edit control.
 */
VOID PhInitializeWindowThemeEditControl(
    _In_ HWND EditControl
    )
{
    PPHP_THEME_WINDOW_EDIT_CONTEXT context;
    WCHAR windowClassName[MAX_PATH];

    if (!NT_SUCCESS(PhGetClassName(EditControl, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)))
        return;
    if (!PhEqualStringZ(windowClassName, WC_EDIT, FALSE))
        return;
    if (PhGetWindowContext(EditControl, SHRT_MAX))
        return;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_EDIT_CONTEXT));
    context->DefaultWindowProc = PhGetWindowProcedure(EditControl);
    context->ParentWindowHandle = GetParent(EditControl);
    context->WindowDpi = PhGetWindowDpi(EditControl);
    context->WindowFocus = GetFocus() == EditControl;
    context->BorderSize = PhGetSystemMetrics(SM_CXBORDER, context->WindowDpi);

    // Remember edits created without a border (NOT WS_BORDER) before WS_EX_CLIENTEDGE is forced below. (dmex)
    context->NoBorder = !(PhGetWindowStyle(EditControl) & WS_BORDER) && !(PhGetWindowStyleEx(EditControl) & WS_EX_CLIENTEDGE);

    PhpThemeWindowEditThemeChanged(context, EditControl);

    PhSetWindowContext(EditControl, SHRT_MAX, context);
    PhSetWindowProcedure(EditControl, PhEditBorderWndSubclassProc);
    PhSetWindowExStyle(EditControl, WS_EX_CLIENTEDGE, WS_EX_CLIENTEDGE);
    SetWindowPos(EditControl, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

    //PhpThemeWindowEditRedrawFrame(EditControl);
    //InvalidateRect(EditControl, NULL, FALSE);
}

/**
 * Applies the window theme to a window based on its class.
 *
 * \param WindowHandle A handle to the window.
 * \param Reinitialize TRUE if the window was already themed and the theme changed, otherwise FALSE.
 */
VOID PhpApplyThemeWindow(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Reinitialize
    )
{
    WCHAR windowClassName[MAX_PATH];
    BOOLEAN darkMode = PhThemeWindowUseDarkBackground();

    if (!NT_SUCCESS(PhGetClassName(WindowHandle, windowClassName, RTL_NUMBER_OF(windowClassName), NULL)))
        windowClassName[0] = UNICODE_NULL;

    if (PhEqualStringZ(windowClassName, L"#32770", TRUE))
    {
        if (!PhGetWindowContext(WindowHandle, LONG_MAX) || PhGetWindowProcedure(WindowHandle) != PhpThemeWindowSubclassProc)
            // Descendants were already visited by the children-first traversal.
            PhpInitializeWindowTheme(WindowHandle, TRUE, FALSE);
        else if (Reinitialize)
            PhInitializeThemeWindowFrame(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_BUTTON, FALSE))
    {
        ULONG style = PhGetWindowStyle(WindowHandle);

        if ((style & BS_TYPEMASK) == BS_GROUPBOX)
        {
            if (!PhGetWindowContext(WindowHandle, LONG_MAX))
                PhInitializeThemeWindowGroupBox(WindowHandle);
            //else
            //    PhSetWindowStyle(WindowHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
        }
        else    // apply theme for CheckBox, Radio (Dart Vanya)
        {
            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
        }
    }
    else if (PhEqualStringZ(windowClassName, WC_TABCONTROL, FALSE))
    {
        if (!PhGetWindowContext(WindowHandle, LONG_MAX))
            PhInitializeThemeWindowTabControl(WindowHandle);
        else
            SetWindowFont(WindowHandle, PhApplicationFont, FALSE);
    }
    else if (PhEqualStringZ(windowClassName, WC_SCROLLBAR, FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
        }
    }
    else if (PhEqualStringZ(windowClassName, L"PhScrollNew", FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            PhAllowDarkModeForWindow(WindowHandle, darkMode);
            SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
        }
    }
    else if (PhEqualStringZ(windowClassName, L"PhTabNew", FALSE))
    {
        // The control rebuilds its cached theme brushes from the current palette
        // on WM_THEMECHANGED; without this a runtime palette switch leaves the
        // tab strip painted with the previous theme's colors.
        SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
    }
    else if (PhEqualStringZ(windowClassName, L"PhHeaderNew", FALSE))
    {
        // Same reason as PhTabNew: the header caches its theme handle and
        // resolves its colors from PhEnableThemeSupport at WM_THEMECHANGED.
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            PhAllowDarkModeForWindow(WindowHandle, darkMode);
        }

        SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0);
    }
    else if (PhEqualStringZ(windowClassName, L"PhGraph", FALSE))
    {
        PhSetWindowFrameChanged(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_LISTVIEW, FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = ListView_GetToolTips(WindowHandle);

            PhAllowDarkModeForWindow(WindowHandle, darkMode);
            PhSetControlTheme(WindowHandle, darkMode ? L"DarkMode_ItemsView" : L"Explorer");
            PhWindowThemeSetDarkMode(tooltipWindow, darkMode);
        }

        if (!PhGetWindowContext(WindowHandle, LONG_MAX))
        {
            PPHP_THEME_WINDOW_LISTVIEW_CONTEXT context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_LISTVIEW_CONTEXT));

            context->DefaultWindowProc = PhGetWindowProcedure(WindowHandle);
            context->WindowDpi = PhGetWindowDpi(WindowHandle);
            PhpThemeUpdateListViewGroupMetrics(&context->GroupMetrics, context->WindowDpi);
            PhSetWindowContext(WindowHandle, LONG_MAX, context);
            PhSetWindowProcedure(WindowHandle, PhpThemeWindowListViewControlSubclassProc);
        }

        PhSetWindowFrameChanged(WindowHandle);

        ListView_SetBkColor(WindowHandle, PhThemeWindowBackgroundColor);
        ListView_SetTextBkColor(WindowHandle, PhThemeWindowBackgroundColor);
        ListView_SetTextColor(WindowHandle, PhThemeWindowTextColor);
    }
    else if (PhEqualStringZ(windowClassName, WC_TREEVIEW, FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = TreeView_GetToolTips(WindowHandle);

            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
            PhWindowThemeSetDarkMode(tooltipWindow, darkMode);
        }

        TreeView_SetBkColor(WindowHandle, PhThemeWindowBackgroundColor);// RGB(30, 30, 30));
        //TreeView_SetTextBkColor(WindowHandle, RGB(30, 30, 30));
        TreeView_SetTextColor(WindowHandle, PhThemeWindowTextColor);
        //InvalidateRect(WindowHandle, NULL, FALSE);
    }
    else if (PhEqualStringZ(windowClassName, L"RICHEDIT50W", FALSE))
    {
        #define EM_SETBKGNDCOLOR (WM_USER + 67)
        SendMessage(WindowHandle, EM_SETBKGNDCOLOR, 0, PhThemeWindowBackgroundColor);
        PhWindowThemeSetDarkMode(WindowHandle, darkMode);
        //InvalidateRect(WindowHandle, NULL, FALSE);
    }
    else if (PhEqualStringZ(windowClassName, L"PhTreeNew", FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND tooltipWindow = TreeNew_GetTooltips(WindowHandle);

            PhWindowThemeSetDarkMode(tooltipWindow, darkMode);
            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
            PhAllowDarkModeForWindow(WindowHandle, darkMode);
        }

        PhSetWindowFrameChanged(WindowHandle);

        TreeNew_ThemeSupport(WindowHandle, TRUE);

        // Trees without TN_STYLE_CUSTOM_HEADERDRAW let the native header paint itself
        // (TnHeaderCustomPaint returns CDRF_DODEFAULT), so the header controls need the
        // dark item-view theme of their own. Without it comctl32 draws the light class
        // over a dark background: a near-black header with black text. The controls are
        // created during treenew WM_CREATE, before this window is dark-mode capable, so
        // anything they painted in the meantime has to be invalidated as well.
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            HWND headerWindow;

            if (headerWindow = TreeNew_GetFixedHeader(WindowHandle))
            {
                PhAllowDarkModeForWindow(headerWindow, darkMode);
                PhSetControlTheme(headerWindow, darkMode ? L"DarkMode_ItemsView" : L"Explorer");
                PhInvalidateRect(headerWindow, NULL, FALSE);
            }

            if (headerWindow = TreeNew_GetHeader(WindowHandle))
            {
                PhAllowDarkModeForWindow(headerWindow, darkMode);
                PhSetControlTheme(headerWindow, darkMode ? L"DarkMode_ItemsView" : L"Explorer");
                PhInvalidateRect(headerWindow, NULL, FALSE);
            }
        }

        //InvalidateRect(WindowHandle, NULL, TRUE);
    }
    else if (
        PhEqualStringZ(windowClassName, WC_LISTBOX, FALSE) ||
        PhEqualStringZ(windowClassName, L"ComboLBox", FALSE)
        )
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
        }

        if (!PhGetWindowContext(WindowHandle, LONG_MAX))
            PhInitializeWindowThemeListboxControl(WindowHandle);
        else
            PhSetWindowFrameChanged(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_COMBOBOX, FALSE))
    {
        COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

        if (SendMessage(WindowHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)&info))
        {
            //if (info.hwndItem)
            //{
            //    SendMessage(info.hwndItem, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(0, 0));
            //}

            if (info.hwndList)
            {
                PhWindowThemeSetDarkMode(info.hwndList, darkMode);
            }
        }

        //if ((PhGetWindowStyle(WindowHandle) & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST)
        {
            if (!PhGetWindowContext(WindowHandle, LONG_MAX))
                PhInitializeWindowThemeComboboxControl(WindowHandle);
            //else
            //    InvalidateRect(WindowHandle, NULL, FALSE);
        }
    }
    else if (PhEqualStringZ(windowClassName, L"CHECKLIST_ACLUI", FALSE))
    {
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            PhWindowThemeSetDarkMode(WindowHandle, darkMode);
        }

        if (!PhGetWindowContext(WindowHandle, LONG_MAX))
            PhInitializeWindowThemeACLUI(WindowHandle);
    }
    else if (PhEqualStringZ(windowClassName, WC_EDIT, FALSE))
    {
        // Multiline edits keep the native (dark) theme border. Single-line bordered edits get a
        // custom border from PhInitializeWindowThemeEditControl, so don't apply DarkMode_Explorer
        // to them or it draws a competing native edge underneath the custom one. (dmex)
        if (PhGetWindowStyle(WindowHandle) & ES_MULTILINE)
        {
            PhWindowThemeSetDarkMode(
                WindowHandle,
                darkMode
                );
        }

        PhInitializeWindowThemeEditControl(WindowHandle);

        SendMessage(WindowHandle, WM_THEMECHANGED, 0, 0); // searchbox.c
    }
    else if (PhEqualStringZ(windowClassName, WC_LINK, FALSE))
    {
        // SysLink theme support (Dart Vanya)
        PhAllowDarkModeForWindow(WindowHandle, darkMode);
    }

    //RedrawWindow(WindowHandle, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

/**
 * Window enumeration callback which applies the window theme to a window and its descendants.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PHP_THEME_WINDOW_ENUM_CONTEXT structure.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpThemeWindowEnumChildWindows(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_WINDOW_ENUM_CONTEXT enumContext = Context;

    PhpThemeEnumDirectChildWindows(
        WindowHandle,
        PhpThemeWindowEnumChildWindows,
        Context
        );

    PhpApplyThemeWindow(WindowHandle, enumContext ? enumContext->Reinitialize : FALSE);

    return TRUE;
}

/**
 * Window enumeration callback which re-applies the window theme to a window and its descendants.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PHP_THEME_WINDOW_ENUM_CONTEXT structure.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpReInitializeThemeWindowEnumChildWindows(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PPHP_THEME_WINDOW_ENUM_CONTEXT enumContext = Context;

    PhpThemeEnumDirectChildWindows(
        WindowHandle,
        PhpReInitializeThemeWindowEnumChildWindows,
        Context
        );

    PhpApplyThemeWindow(WindowHandle, enumContext ? enumContext->Reinitialize : TRUE);

    return TRUE;
}

/**
 * Re-applies the current theme to a top-level dialog and its descendants.
 *
 * \param WindowHandle The dialog window. Must be owned by the calling thread.
 */
VOID PhpReInitializeThemeDialogWindow(
    _In_ HWND WindowHandle
    )
{
    PHP_THEME_WINDOW_ENUM_CONTEXT enumContext;

    enumContext.Reinitialize = TRUE;

    PhpApplyThemeWindow(WindowHandle, TRUE);

    PhpThemeEnumDirectChildWindows(
        WindowHandle,
        PhpReInitializeThemeWindowEnumChildWindows,
        &enumContext
        );

    RedrawWindow(WindowHandle, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

/**
 * Handles WM_DRAWITEM for owner-drawn controls and menus using the window theme.
 *
 * \param WindowHandle A handle to the owner window.
 * \param DrawInfo The draw item information.
 * \return TRUE if the item was drawn, otherwise FALSE.
 */
BOOLEAN PhThemeWindowDrawItem(
    _In_ HWND WindowHandle,
    _In_ PDRAWITEMSTRUCT DrawInfo
    )
{
    BOOLEAN isGrayed = (DrawInfo->itemState & CDIS_GRAYED) == CDIS_GRAYED;
    BOOLEAN isChecked = (DrawInfo->itemState & CDIS_CHECKED) == CDIS_CHECKED;
    BOOLEAN isDisabled = (DrawInfo->itemState & CDIS_DISABLED) == CDIS_DISABLED;
    BOOLEAN isSelected = (DrawInfo->itemState & CDIS_SELECTED) == CDIS_SELECTED;
    //BOOLEAN isHighlighted = (DrawInfo->itemState & CDIS_HOT) == CDIS_HOT;
    BOOLEAN isFocused = (DrawInfo->itemState & CDIS_FOCUS) == CDIS_FOCUS;
    //BOOLEAN isGrayed = (DrawInfo->itemState & ODS_GRAYED) == ODS_GRAYED;
    //BOOLEAN isChecked = (DrawInfo->itemState & ODS_CHECKED) == ODS_CHECKED;
    //BOOLEAN isDisabled = (DrawInfo->itemState & ODS_DISABLED) == ODS_DISABLED;
    //BOOLEAN isSelected = (DrawInfo->itemState & ODS_SELECTED) == ODS_SELECTED;
    BOOLEAN isHighlighted = (DrawInfo->itemState & ODS_HOTLIGHT) == ODS_HOTLIGHT;

    SetBkMode(DrawInfo->hDC, TRANSPARENT);

    switch (DrawInfo->CtlType)
    {
    case ODT_MENU:
        {
            PPH_EMENU_ITEM menuItemInfo = (PPH_EMENU_ITEM)DrawInfo->itemData;
            RECT rect = DrawInfo->rcItem;
            PHP_THEME_MENU_METRICS fallback;
            PPHP_THEME_MENU_METRICS metrics;
            LONG dpiValue;
            ULONG drawTextFlags = DT_SINGLELINE | DT_NOCLIP;

            // Owner-drawn items without an EMENU item (e.g. menu bar buttons)
            // are drawn by the owner window procedure.
            if (!menuItemInfo)
                return FALSE;
            metrics = PhpThemeGetMenuMetrics(WindowHandle, &fallback);
            dpiValue = metrics->Dpi;
            //HFONT fontHandle;
            //HFONT oldFont = NULL;

            if (DrawInfo->itemState & ODS_NOACCEL)
            {
                drawTextFlags |= DT_HIDEPREFIX;
            }

            //if (fontHandle = PhCreateMessageFont(dpiValue))
            //{
            //    oldFont = SelectFont(DrawInfo->hDC, fontHandle);
            //}
            //
            //FillRect(
            //    DrawInfo->hDC,
            //    &DrawInfo->rcItem,
            //    CreateSolidBrush(RGB(0, 0, 0))
            //    );
            //SetTextColor(DrawInfo->hDC, RGB(0xff, 0xff, 0xff));

            if (DrawInfo->itemState & ODS_HOTLIGHT)
            {
                SetTextColor(DrawInfo->hDC, PhThemeWindowTextColor);
                SetDCBrushColor(DrawInfo->hDC, PhThemeWindowHighlightColor);
                FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhStockDcBrush);
            }
            else if (isDisabled)
            {
                SetTextColor(DrawInfo->hDC, PhThemeWindowMenuDisabledTextColor);
                FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhThemeWindowBackgroundBrush);
            }
            else if (isSelected)
            {
                SetTextColor(DrawInfo->hDC, PhThemeWindowTextColor);
                SetDCBrushColor(DrawInfo->hDC, PhThemeWindowHighlightColor);
                FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhStockDcBrush);
            }
            else
            {
                SetTextColor(DrawInfo->hDC, PhThemeWindowMenuSelectedTextColor);
                FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhThemeWindowBackgroundBrush);
            }

            if (isChecked)
            {
                static CONST PH_STRINGREF menuCheckText = PH_STRINGREF_INIT(L"\u2713");
                COLORREF oldTextColor;

                //HFONT marlettFontHandle = CreateFont(
                //    0, 0, 0, 0,
                //    FW_DONTCARE,
                //    FALSE,
                //    FALSE,
                //    FALSE,
                //    DEFAULT_CHARSET,
                //    OUT_OUTLINE_PRECIS,
                //    CLIP_DEFAULT_PRECIS,
                //    CLEARTYPE_QUALITY,
                //    VARIABLE_PITCH,
                //    L"Arial Unicode MS"
                //    );

                oldTextColor = SetTextColor(DrawInfo->hDC, PhThemeWindowTextColor);

                DrawInfo->rcItem.left += metrics->TextInset;
                DrawInfo->rcItem.top += metrics->TextOffsetY;
                DrawText(
                    DrawInfo->hDC,
                    menuCheckText.Buffer,
                    (UINT)menuCheckText.Length / sizeof(WCHAR),
                    &DrawInfo->rcItem,
                    DT_VCENTER | DT_NOCLIP
                    );
                DrawInfo->rcItem.left -= metrics->TextInset;
                DrawInfo->rcItem.top -= metrics->TextOffsetY;

                SetTextColor(DrawInfo->hDC, oldTextColor);
            }

            if (menuItemInfo->Flags & PH_EMENU_SEPARATOR)
            {
                FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhThemeWindowBackgroundBrush);

                //DrawInfo->rcItem.top += metrics->ExtraItemHeight;
                //DrawInfo->rcItem.bottom -= PhScaleToDisplay(2, dpiValue);
                //DrawFocusRect(drawInfo->hDC, &drawInfo->rcItem);

                // +5 font margin, +1 extra padding
                //INT cxMenuCheck = GetSystemMetrics(SM_CXMENUCHECK) + (GetSystemMetrics(SM_CXEDGE) * 2) + 5 + 1;
                INT cyEdge = PhGetSystemMetrics(SM_CYEDGE, dpiValue);
                //
                //SetRect(
                //    &DrawInfo->rcItem,
                //    DrawInfo->rcItem.left + cxMenuCheck, // 25
                //    DrawInfo->rcItem.top + cyEdge,
                //    DrawInfo->rcItem.right,
                //    DrawInfo->rcItem.bottom - cyEdge
                //    );

                SetDCBrushColor(DrawInfo->hDC, PHP_THEME_WINDOW_BORDER_COLOR);
                SelectBrush(DrawInfo->hDC, PhStockDcBrush);
                PatBlt(DrawInfo->hDC, DrawInfo->rcItem.left, DrawInfo->rcItem.top + cyEdge, DrawInfo->rcItem.right - DrawInfo->rcItem.left, 1, PATCOPY);

                //DrawEdge(drawInfo->hDC, &drawInfo->rcItem, BDR_RAISEDINNER, BF_TOP);
            }
            else
            {
                PH_STRINGREF part = { 0 };
                PH_STRINGREF firstPart = { 0 };
                PH_STRINGREF secondPart = { 0 };

                PhInitializeStringRefLongHint(&part, menuItemInfo->Text);
                PhSplitStringRefAtLastChar(&part, L'\b', &firstPart, &secondPart);

                //SetDCBrushColor(DrawInfo->hDC, PhThemeWindowForegroundColor);
                //FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhStockDcBrush);

                if (menuItemInfo->Bitmap)
                {
                    HDC bufferDc;
                    BITMAP bitmapInfo;
                    LONG bitmapWidth;
                    LONG bitmapHeight;
                    BLENDFUNCTION blendFunction;

                    blendFunction.BlendOp = AC_SRC_OVER;
                    blendFunction.BlendFlags = 0;
                    blendFunction.SourceConstantAlpha = 255;
                    blendFunction.AlphaFormat = AC_SRC_ALPHA;

                    if (GetObject(menuItemInfo->Bitmap, sizeof(bitmapInfo), &bitmapInfo))
                    {
                        bitmapWidth = bitmapInfo.bmWidth;
                        bitmapHeight = bitmapInfo.bmHeight;
                    }
                    else
                    {
                        bitmapWidth = PhGetSystemMetrics(SM_CXSMICON, dpiValue);
                        bitmapHeight = PhGetSystemMetrics(SM_CYSMICON, dpiValue);
                    }

                    bufferDc = CreateCompatibleDC(DrawInfo->hDC);
                    SelectBitmap(bufferDc, menuItemInfo->Bitmap);

                    GdiAlphaBlend(
                        DrawInfo->hDC,
                        DrawInfo->rcItem.left + 4,
                        DrawInfo->rcItem.top + 4,
                        bitmapWidth,
                        bitmapHeight,
                        bufferDc,
                        0,
                        0,
                        bitmapWidth,
                        bitmapHeight,
                        blendFunction
                        );

                    DeleteDC(bufferDc);
                }

                DrawInfo->rcItem.left += metrics->GutterWidth;
                DrawInfo->rcItem.right -= metrics->GutterWidth;

                if ((menuItemInfo->Flags & PH_EMENU_MAINMENU) == PH_EMENU_MAINMENU)
                {
                    if (firstPart.Length)
                    {
                        DrawText(
                            DrawInfo->hDC,
                            firstPart.Buffer,
                            (UINT)firstPart.Length / sizeof(WCHAR),
                            &DrawInfo->rcItem,
                            DT_LEFT | DT_SINGLELINE | DT_CENTER | DT_VCENTER | drawTextFlags
                            );
                    }
                }
                else
                {
                    if (firstPart.Length)
                    {
                        DrawText(
                            DrawInfo->hDC,
                            firstPart.Buffer,
                            (UINT)firstPart.Length / sizeof(WCHAR),
                            &DrawInfo->rcItem,
                            DT_LEFT | DT_VCENTER | drawTextFlags
                            );
                    }
                }

                if (secondPart.Length)
                {
                    DrawText(
                        DrawInfo->hDC,
                        secondPart.Buffer,
                        (UINT)secondPart.Length / sizeof(WCHAR),
                        &DrawInfo->rcItem,
                        DT_RIGHT | DT_VCENTER | drawTextFlags
                        );
                }
            }

            //if (oldFont)
            //{
            //    SelectFont(DrawInfo->hDC, oldFont);
            //}

            if (menuItemInfo->Items && menuItemInfo->Items->Count && (menuItemInfo->Flags & PH_EMENU_MAINMENU) != PH_EMENU_MAINMENU)
            {
                HTHEME themeHandle;

                if (themeHandle = PhOpenThemeData(DrawInfo->hwndItem, VSCLASS_MENU, dpiValue))
                {
                    //if (IsThemeBackgroundPartiallyTransparent(themeHandle, MENU_POPUPSUBMENU, isDisabled ? MSM_DISABLED : MSM_NORMAL))
                    //    DrawThemeParentBackground(DrawInfo->hwndItem, DrawInfo->hDC, NULL);

                    rect.left = rect.right - metrics->GutterWidth;

                    PhDrawThemeBackground(
                        themeHandle,
                        DrawInfo->hDC,
                        MENU_POPUPSUBMENU,
                        isDisabled ? MSM_DISABLED : MSM_NORMAL,
                        &rect,
                        NULL
                        );

                    PhCloseThemeData(themeHandle);
                }
            }

            ExcludeClipRect(DrawInfo->hDC, rect.left, rect.top, rect.right, rect.bottom); // exclude last

            //if (fontHandle)
            //{
            //    DeleteFont(fontHandle);
            //}

            return TRUE;
        }
    case ODT_COMBOBOX:
        {
            SetTextColor(DrawInfo->hDC, PhThemeWindowMenuSelectedTextColor);
            FillRect(DrawInfo->hDC, &DrawInfo->rcItem, PhThemeWindowBackgroundBrush);

            INT length = ComboBox_GetLBTextLen(DrawInfo->hwndItem, DrawInfo->itemID);

            if (length == CB_ERR)
                break;

            if (length < MAX_PATH)
            {
                WCHAR comboText[MAX_PATH] = L"";

                if (ComboBox_GetLBText(DrawInfo->hwndItem, DrawInfo->itemID, comboText) == CB_ERR)
                    break;

                DrawText(
                    DrawInfo->hDC,
                    comboText,
                    (UINT)PhCountStringZ(comboText),
                    &DrawInfo->rcItem,
                    DT_LEFT | DT_END_ELLIPSIS | DT_SINGLELINE
                    );
            }

            return TRUE;
        }
        break;
    }

    return FALSE;
}

/**
 * Handles WM_MEASUREITEM for owner-drawn menus using the window theme.
 *
 * \param WindowHandle A handle to the owner window.
 * \param DrawInfo The measure item information.
 * \return TRUE if the item was measured, otherwise FALSE.
 */
BOOLEAN PhThemeWindowMeasureItem(
    _In_ HWND WindowHandle,
    _In_ PMEASUREITEMSTRUCT DrawInfo
    )
{
    if (DrawInfo->CtlType == ODT_MENU)
    {
        PPH_EMENU_ITEM menuItemInfo = (PPH_EMENU_ITEM)DrawInfo->itemData;
        PHP_THEME_MENU_METRICS fallback;
        PPHP_THEME_MENU_METRICS metrics;
        LONG dpiValue;

        // Owner-drawn items without an EMENU item (e.g. menu bar buttons)
        // are measured by the owner window procedure.
        if (!menuItemInfo)
            return FALSE;

        metrics = PhpThemeGetMenuMetrics(WindowHandle, &fallback);
        dpiValue = metrics->Dpi;
        DrawInfo->itemWidth = metrics->DefaultItemSize;
        DrawInfo->itemHeight = metrics->DefaultItemSize;

        if ((menuItemInfo->Flags & PH_EMENU_SEPARATOR) == PH_EMENU_SEPARATOR)
        {
            DrawInfo->itemHeight = PhGetSystemMetrics(SM_CYMENU, dpiValue) >> 2;
        }
        else if (menuItemInfo->Text)
        {
            //HFONT fontHandle;
            HDC hdc;

            //fontHandle = PhCreateMessageFont(dpiValue);

            if (hdc = GetDC(WindowHandle))
            {
                PCWSTR text;
                SIZE_T textCount;
                SIZE textSize;
                //HFONT oldFont = NULL;
                INT cyborder = PhGetSystemMetrics(SM_CYBORDER, dpiValue);
                INT cymenu = PhGetSystemMetrics(SM_CYMENU, dpiValue);

                text = menuItemInfo->Text;
                textCount = PhCountStringZ(text);

                //if (fontHandle)
                //{
                //    oldFont = SelectFont(hdc, fontHandle);
                //}

                if ((menuItemInfo->Flags & PH_EMENU_MAINMENU) == PH_EMENU_MAINMENU)
                {
                    if (GetTextExtentPoint32(hdc, text, (ULONG)textCount, &textSize))
                    {
                        DrawInfo->itemWidth = textSize.cx + (cyborder * 2);
                        DrawInfo->itemHeight = cymenu + (cyborder * 2) + 1;
                    }
                }
                else
                {
                    if (GetTextExtentPoint32(hdc, text, (ULONG)textCount, &textSize))
                    {
                        DrawInfo->itemWidth = textSize.cx + (cyborder * 2) + metrics->ExtraItemWidth; // HACK
                        DrawInfo->itemHeight = cymenu + (cyborder * 2) + metrics->ExtraItemHeight;
                    }
                }

                //if (oldFont)
                //{
                //    SelectFont(hdc, oldFont);
                //}

                PhReleaseDC(WindowHandle, hdc);
            }

            //if (fontHandle)
            //{
            //    DeleteFont(fontHandle);
            //}
        }

        return TRUE;
    }

    return FALSE;
}

// TODO: Use imagelist instead of loading images from uxtheme.
//HIMAGELIST CreateTreeViewCheckBoxes(HWND hwnd, int cx, int cy)
//{
//    const int frames = 6;
//
//    // Get a DC for our window.
//    HDC hdcScreen = GetDC(hwnd);
//
//    // Get a button theme for the window, if available.
//    HTHEME htheme = OpenThemeData(hwnd, L"button");
//
//    // If there is a theme, then ask it for the size
//    // of a checkbox and use that size.
//    if (htheme)
//    {
//        SIZE size;
//        PhGetThemePartSize(htheme, hdcScreen, BP_CHECKBOX, CBS_UNCHECKEDNORMAL, NULL, TS_DRAW, &size);
//        cx = size.cx;
//        cy = size.cy;
//    }
//
//    // Create a 32bpp bitmap that holds the desired number of frames.
//    BITMAPINFO bi = { sizeof(BITMAPINFOHEADER), cx * frames, cy, 1, 32 };
//    void* p;
//    HBITMAP hbmCheckboxes = CreateDIBSection(hdcScreen, &bi, DIB_RGB_COLORS, &p, NULL, 0);
//
//    // Create a compatible memory DC.
//    HDC hdcMem = CreateCompatibleDC(hdcScreen);
//
//    // Select our bitmap into it so we can draw to it.
//    HBITMAP hbmOld = SelectBitmap(hdcMem, hbmCheckboxes);
//
//    // Set up the rectangle into which we do our drawing.
//    RECT rc = { 0, 0, cx, cy };
//
//    // Frame 0 is not used. Draw nothing.
//    PhOffsetRect(&rc, cx, 0);
//
//    if (htheme)
//    {
//        // Frame 1: Unchecked.
//        PhDrawThemeBackground(htheme, hdcMem, BP_CHECKBOX, CBS_UNCHECKEDNORMAL, &rc, NULL);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 2: Checked.
//        PhDrawThemeBackground(htheme, hdcMem, BP_CHECKBOX, CBS_CHECKEDNORMAL, &rc, NULL);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 3: Indeterminate.
//        PhDrawThemeBackground(htheme, hdcMem, BP_CHECKBOX, CBS_MIXEDNORMAL, &rc, NULL);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 4: Disabled, unchecked.
//        PhDrawThemeBackground(htheme, hdcMem, BP_CHECKBOX, CBS_UNCHECKEDDISABLED, &rc, NULL);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 5: Disabled, checked.
//        PhDrawThemeBackground(htheme, hdcMem, BP_CHECKBOX, CBS_CHECKEDDISABLED, &rc, NULL);
//
//        // Done with the theme.
//        PhCloseThemeData(htheme);
//    }
//    else
//    {
//        // Flags common to all of our DrawFrameControl calls:
//        // Draw a flat checkbox.
//        UINT baseFlags = DFCS_FLAT | DFCS_BUTTONCHECK;
//
//        // Frame 1: Unchecked.
//        DrawFrameControl(hdcMem, &rc, DFC_BUTTON, baseFlags);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 2: Checked.
//        DrawFrameControl(hdcMem, &rc, DFC_BUTTON, baseFlags | DFCS_CHECKED);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 3: Indeterminate.
//        DrawFrameControl(hdcMem, &rc, DFC_BUTTON, baseFlags | DFCS_CHECKED | DFCS_BUTTON3STATE);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 4: Disabled, unchecked.
//        DrawFrameControl(hdcMem, &rc, DFC_BUTTON, baseFlags | DFCS_INACTIVE);
//        PhOffsetRect(&rc, cx, 0);
//
//        // Frame 5: Disabled, checked.
//        DrawFrameControl(hdcMem, &rc, DFC_BUTTON, baseFlags | DFCS_INACTIVE | DFCS_CHECKED);
//    }
//
//    // The bitmap is ready. Clean up.
//    SelectBitmap(hdcMem, hbmOld);
//    DeleteDC(hdcMem);
//    ReleaseDC(hwnd, hdcScreen);
//
//    // Create an imagelist from this bitmap.
//    HIMAGELIST himl = PhImageListCreate(cx, cy, ILC_COLOR, frames, frames);
//    PhImageListAddBitmap(himl, hbmCheckboxes, NULL);
//
//    // Don't need the bitmap any more.
//    DeleteObject(hbmCheckboxes);
//
//    return himl;
//}
//
//VOID OnThemeChange(HWND hwnd) // WM_THEMECHANGE
//{
//    // Rebuild the state images to match the new theme.
//    HIMAGELIST himl = CreateTreeViewCheckBoxes(g_hwndChild, 16, 16);
//    ImageList_Destroy(TreeView_SetImageList(g_hwndChild, himl, TVSIL_STATE));
//}

/**
 * Draws the icon of a button.
 *
 * \param DrawInfo The custom draw information.
 * \param ButtonIcon A handle to the icon.
 * \param ButtonRect The button rectangle.
 * \param WindowDpi The DPI of the window.
 */
VOID PhThemeDrawButtonIcon(
    _In_ LPNMCUSTOMDRAW DrawInfo,
    _In_ HICON ButtonIcon,
    _In_ PRECT ButtonRect,
    _In_ LONG WindowDpi
    )
{
    BOOL result;
    ICONINFO iconInfo;
    BITMAP bmp;
    LONG width = PhGetSystemMetrics(SM_CXSMICON, WindowDpi);
    LONG height = PhGetSystemMetrics(SM_CYSMICON, WindowDpi);

    memset(&iconInfo, 0, sizeof(ICONINFO));
    memset(&bmp, 0, sizeof(BITMAP));

    result = GetIconInfo(ButtonIcon, &iconInfo);

    if (result)
    {
        if (iconInfo.hbmColor)
        {
            if (GetObject(iconInfo.hbmColor, sizeof(BITMAP), &bmp))
            {
                width = bmp.bmWidth;
                height = bmp.bmHeight;
            }
        }
        else if (iconInfo.hbmMask)
        {
            if (GetObject(iconInfo.hbmMask, sizeof(BITMAP), &bmp))
            {
                width = bmp.bmWidth;
                height = bmp.bmHeight / 2;
            }
        }

        if (iconInfo.hbmColor)
            DeleteBitmap(iconInfo.hbmColor);
        if (iconInfo.hbmMask)
            DeleteBitmap(iconInfo.hbmMask);
    }

    DrawIconEx(
        DrawInfo->hdc,
        ButtonRect->left + ((ButtonRect->right - ButtonRect->left) - width) / 2,
        ButtonRect->top + ((ButtonRect->bottom - ButtonRect->top) - height) / 2,
        ButtonIcon,
        width,
        height,
        0,
        NULL,
        DI_NORMAL
        );

    if (!result) // HACK
    {
        BUTTON_IMAGELIST imageList = { 0 };

        if (Button_GetImageList(DrawInfo->hdr.hwndFrom, &imageList) && imageList.himl)
        {
            PPHP_THEME_WINDOW_CONTEXT context = PhpThemeGetWindowMetricsContext(GetParent(DrawInfo->hdr.hwndFrom));
            BOOLEAN useCachedMetrics = context && context->MenuMetrics.Dpi == WindowDpi;
            LONG imageInset = useCachedMetrics ? context->ButtonImageInset : PhScaleToDisplay(1, WindowDpi);
            LONG imageSpacing = useCachedMetrics ? context->ButtonImageSpacing : PhScaleToDisplay(5, WindowDpi);

            ButtonRect->left += imageInset;

            PhImageListDrawIcon(
                imageList.himl,
                0,
                DrawInfo->hdc,
                ButtonRect->left, // + ((ButtonRect->right - ButtonRect->left) - width) / 2,
                ButtonRect->top + ((ButtonRect->bottom - ButtonRect->top) - height) / 2,
                ILD_NORMAL,
                FALSE
                );

            ButtonRect->left += imageSpacing;
        }
    }
}

/**
 * Handles NM_CUSTOMDRAW for buttons using the window theme.
 *
 * \param DrawInfo The custom draw information.
 * \return The custom draw result.
 */
LRESULT CALLBACK PhThemeWindowDrawButton(
    _In_ LPNMCUSTOMDRAW DrawInfo
    )
{
    ULONG buttonStyle;

    buttonStyle = PhGetWindowStyle(DrawInfo->hdr.hwndFrom);
    // COMMANDLINK unsupported
    if ((buttonStyle & BS_COMMANDLINK) == BS_COMMANDLINK || (buttonStyle & BS_DEFCOMMANDLINK) == BS_DEFCOMMANDLINK)
        return CDRF_DODEFAULT;

    BOOLEAN isGrayed = (DrawInfo->uItemState & CDIS_GRAYED) == CDIS_GRAYED;
    BOOLEAN isChecked = (DrawInfo->uItemState & CDIS_CHECKED) == CDIS_CHECKED;
    BOOLEAN isMixed = (DrawInfo->uItemState & CDIS_INDETERMINATE) == CDIS_INDETERMINATE;
    BOOLEAN isDisabled = (DrawInfo->uItemState & CDIS_DISABLED) == CDIS_DISABLED;
    BOOLEAN isSelected = (DrawInfo->uItemState & CDIS_SELECTED) == CDIS_SELECTED;
    BOOLEAN isHighlighted = (DrawInfo->uItemState & CDIS_HOT) == CDIS_HOT;
    BOOLEAN isFocused = (DrawInfo->uItemState & CDIS_FOCUS) == CDIS_FOCUS;
    BOOLEAN isKeyboardFocused = isFocused && (DrawInfo->uItemState & CDIS_SHOWKEYBOARDCUES) == CDIS_SHOWKEYBOARDCUES;
    RECT bufferRect =
    {
        0, 0,
        DrawInfo->rc.right - DrawInfo->rc.left,
        DrawInfo->rc.bottom - DrawInfo->rc.top
    };

    switch (DrawInfo->dwDrawStage)
    {
    case CDDS_PREPAINT:
        {
            PPH_STRING buttonText;
            HICON buttonIcon;
            LONG dpiValue;
            COLORREF borderColor;

            ULONG buttonType = buttonStyle & BS_TYPEMASK;
            BOOLEAN isCheckbox = buttonType == BS_AUTOCHECKBOX || buttonType == BS_CHECKBOX || buttonType == BS_AUTO3STATE || buttonType == BS_3STATE;
            BOOLEAN isRadio = buttonType == BS_AUTORADIOBUTTON || buttonType == BS_RADIOBUTTON;

            if (!isCheckbox && !isRadio && PhEnableThemeNativeButtons && !PhEnableThemeAcrylicWindowSupport)
                return CDRF_DODEFAULT;

            borderColor = PhGetColorBrightness(PhGetWindowThemePalette()->BackgroundColor) < 128 ?
                PhThemeWindowBorderColor : PhThemeWindowBackground2Color;
            dpiValue = PhGetWindowDpi(DrawInfo->hdr.hwndFrom);
            buttonText = PhGetWindowText(DrawInfo->hdr.hwndFrom);

            if (!(buttonIcon = Static_GetIcon(DrawInfo->hdr.hwndFrom, 0)))
                buttonIcon = (HICON)SendMessage(DrawInfo->hdr.hwndFrom, BM_GETIMAGE, IMAGE_ICON, 0);

            // Add support for disabled and tristate checkboxes, support for radio with multiline (ex. TaskDialog) (Dart Vanya)
            if (isCheckbox || isRadio)
            {
                INT state = isCheckbox ? CBS_UNCHECKEDNORMAL : RBS_UNCHECKEDNORMAL;
                HTHEME themeHandle;

                isChecked = Button_GetCheck(DrawInfo->hdr.hwndFrom) & BST_CHECKED;
                isMixed =  Button_GetCheck(DrawInfo->hdr.hwndFrom) & BST_INDETERMINATE;

                if (isCheckbox)
                {
                    if (isDisabled)
                        state = isChecked ? CBS_CHECKEDDISABLED : isMixed ? CBS_MIXEDDISABLED : CBS_UNCHECKEDDISABLED;
                    else if (isSelected)
                        state = isChecked ? CBS_CHECKEDPRESSED : isMixed ? CBS_MIXEDPRESSED : CBS_UNCHECKEDPRESSED;
                    else if (isHighlighted)
                        state = isChecked ? CBS_CHECKEDHOT : isMixed ? CBS_MIXEDHOT : CBS_UNCHECKEDHOT;
                    else
                        state = isChecked ? CBS_CHECKEDNORMAL : isMixed ? CBS_MIXEDNORMAL : CBS_UNCHECKEDNORMAL;
                }
                else
                {
                    if (isDisabled)
                        state = isChecked ? RBS_CHECKEDDISABLED : RBS_UNCHECKEDDISABLED;
                    else if (isSelected)
                        state = isChecked ? RBS_CHECKEDPRESSED : RBS_UNCHECKEDPRESSED;
                    else if (isHighlighted)
                        state = isChecked ? RBS_CHECKEDHOT : RBS_UNCHECKEDHOT;
                    else
                        state = isChecked ? RBS_CHECKEDNORMAL : RBS_UNCHECKEDNORMAL;
                }

                if (buttonIcon)
                {
                    if (isSelected || isChecked)
                    {
                        SetTextColor(DrawInfo->hdc, PhThemeWindowTextColor);
                        PhpThemeFillRect(DrawInfo->hdc, &DrawInfo->rc, PHP_THEME_WINDOW_PRESSED_COLOR);
                    }
                    else if (isHighlighted)
                    {
                        SetTextColor(DrawInfo->hdc, PhThemeWindowTextColor);
                        PhpThemeFillRect(DrawInfo->hdc, &DrawInfo->rc, PhThemeWindowHighlightColor);
                    }
                    else
                    {
                        SetTextColor(DrawInfo->hdc, !isDisabled ? PhThemeWindowTextColor : PHP_THEME_WINDOW_DISABLED_TEXT_COLOR);
                        //SetDCBrushColor(DrawInfo->hdc, PhThemeWindowBackgroundColor); // WindowForegroundColor
                        FillRect(DrawInfo->hdc, &DrawInfo->rc, PhThemeWindowBackgroundBrush);
                    }

                    PhpThemeFrameRect(DrawInfo->hdc, &DrawInfo->rc, borderColor);

                    PhThemeDrawButtonIcon(DrawInfo, buttonIcon, &bufferRect, dpiValue);
                }
                else
                {
                    SetBkMode(DrawInfo->hdc, TRANSPARENT);
                    SetTextColor(DrawInfo->hdc, !isDisabled ? PhThemeWindowTextColor : PHP_THEME_WINDOW_DISABLED_TEXT_COLOR);

                    if (themeHandle = PhOpenThemeData(DrawInfo->hdr.hwndFrom, VSCLASS_BUTTON, dpiValue))
                    {
                        SIZE checkBoxSize = { 0 };
                        SIZE textSize = { 0 };
                        INT linesCount;

                        PhGetThemePartSize(
                            themeHandle,
                            DrawInfo->hdc,
                            isCheckbox ? BP_CHECKBOX : BP_RADIOBUTTON,
                            state,
                            &bufferRect,
                            THEMEPARTSIZE_TRUE,
                            &checkBoxSize
                            );
                        GetTextExtentPoint32W(DrawInfo->hdc, L"T", 1, &textSize);

                        bufferRect.left = 0;
                        bufferRect.right = checkBoxSize.cx;
                        linesCount = (bufferRect.bottom - bufferRect.top) / textSize.cy;
                        if (linesCount > 1)
                            bufferRect.bottom -= textSize.cy * (linesCount - 1);    // HACK (very sensitive value)

                        //if (IsThemeBackgroundPartiallyTransparent(themeHandle, isCheckbox ? BP_CHECKBOX : BP_RADIOBUTTON, state))
                        //    DrawThemeParentBackground(DrawInfo->hdr.hwndFrom, DrawInfo->hdc, NULL);

                        PhDrawThemeBackground(
                            themeHandle,
                            DrawInfo->hdc,
                            isCheckbox ? BP_CHECKBOX : BP_RADIOBUTTON,
                            state,
                            &bufferRect,
                            NULL
                            );

                        bufferRect = DrawInfo->rc;
                        bufferRect.left = checkBoxSize.cx + 4; // TNP_ICON_RIGHT_PADDING

                        if (linesCount == 1)
                        {
                            DrawText(
                                DrawInfo->hdc,
                                buttonText->Buffer,
                                (UINT)buttonText->Length / sizeof(WCHAR),
                                &bufferRect,
                                DT_LEFT | DT_SINGLELINE | DT_VCENTER | (!isKeyboardFocused ? DT_HIDEPREFIX : 0)
                                );
                        }
                        else
                        {
                            DrawText(
                                DrawInfo->hdc,
                                buttonText->Buffer,
                                (UINT)buttonText->Length / sizeof(WCHAR),
                                &bufferRect,
                                DT_LEFT | DT_TOP | DT_CALCRECT | (!isKeyboardFocused ? DT_HIDEPREFIX : 0)
                                );

                            bufferRect.top = (DrawInfo->rc.bottom - DrawInfo->rc.top) / 2 - (bufferRect.bottom - bufferRect.top) / 2 - 1;
                            bufferRect.bottom = DrawInfo->rc.bottom, bufferRect.right = DrawInfo->rc.right;

                            DrawText(
                                DrawInfo->hdc,
                                buttonText->Buffer,
                                (UINT)buttonText->Length / sizeof(WCHAR),
                                &bufferRect,
                                DT_LEFT | DT_TOP | (!isKeyboardFocused ? DT_HIDEPREFIX : 0)
                                );
                        }

                        if (isKeyboardFocused)
                        {
                            DrawText(
                                DrawInfo->hdc,
                                buttonText->Buffer,
                                (UINT)buttonText->Length / sizeof(WCHAR),
                                &bufferRect,
                                DT_LEFT | DT_TOP | DT_CALCRECT
                                );
                            PhInflateRect(&bufferRect, 1, 0);
                            bufferRect.top += 1, bufferRect.bottom += 2;
                            if (bufferRect.bottom > DrawInfo->rc.bottom - 1) bufferRect.bottom = DrawInfo->rc.bottom - 1;

                            for (INT i = 0; i < bufferRect.right - bufferRect.left - 1; i += 2)
                                SetPixel(DrawInfo->hdc, bufferRect.left + i + 1, bufferRect.bottom, PhThemeWindowHighlight2Color);
                            for (INT i = 0; i < bufferRect.bottom - bufferRect.top - 1; i += 2)
                                SetPixel(DrawInfo->hdc, bufferRect.right, bufferRect.bottom - i - 1, PhThemeWindowHighlight2Color);
                            for (INT i = 0; i < bufferRect.right - bufferRect.left - 1; i += 2)
                                SetPixel(DrawInfo->hdc, bufferRect.right - i - 1, bufferRect.top, PhThemeWindowHighlight2Color);
                            for (INT i = 0; i < bufferRect.bottom - bufferRect.top - 1; i += 2)
                                SetPixel(DrawInfo->hdc, bufferRect.left, bufferRect.top + i + 1, PhThemeWindowHighlight2Color);
                        }

                        PhCloseThemeData(themeHandle);
                    }
                    else
                    {
                        if (isChecked)
                        {
                            HFONT newFont = PhDuplicateFontWithNewHeight(PhApplicationFont, 16, dpiValue);
                            HFONT oldFont;

                            oldFont = SelectFont(DrawInfo->hdc, newFont);
                            DrawText(
                                DrawInfo->hdc,
                                L"\u2611",
                                1,
                                &DrawInfo->rc,
                                DT_LEFT | DT_SINGLELINE | DT_VCENTER
                                );
                            SelectFont(DrawInfo->hdc, oldFont);
                            DeleteFont(newFont);
                        }
                        else
                        {
                            HFONT newFont = PhDuplicateFontWithNewHeight(PhApplicationFont, 22, dpiValue);
                            HFONT oldFont;

                            oldFont = SelectFont(DrawInfo->hdc, newFont);
                            DrawText(
                                DrawInfo->hdc,
                                L"\u2610",
                                1,
                                &DrawInfo->rc,
                                DT_LEFT | DT_SINGLELINE | DT_VCENTER
                                );
                            SelectFont(DrawInfo->hdc, oldFont);
                            DeleteFont(newFont);
                        }

                        bufferRect.left = 17;
                        bufferRect.right = DrawInfo->rc.right;

                        DrawText(
                            DrawInfo->hdc,
                            buttonText->Buffer,
                            (UINT)buttonText->Length / sizeof(WCHAR),
                            &bufferRect,
                            DT_LEFT | DT_VCENTER | DT_SINGLELINE | (!isKeyboardFocused ? DT_HIDEPREFIX : 0)
                            );
                    }
                }
            }
            else
            {
                if (isSelected)
                {
                    SetTextColor(DrawInfo->hdc, PhThemeWindowTextColor);
                    PhpThemeFillRect(DrawInfo->hdc, &DrawInfo->rc, PHP_THEME_WINDOW_PRESSED_COLOR);
                }
                else if (isHighlighted)
                {
                    SetTextColor(DrawInfo->hdc, PhThemeWindowTextColor);
                    PhpThemeFillRect(DrawInfo->hdc, &DrawInfo->rc, PhThemeWindowHighlightColor);
                }
                else
                {
                    SetTextColor(DrawInfo->hdc, !isDisabled ? PhThemeWindowTextColor : PHP_THEME_WINDOW_DISABLED_TEXT_COLOR);
                    //SetDCBrushColor(DrawInfo->hdc, PhThemeWindowBackgroundColor); // WindowForegroundColor
                    FillRect(DrawInfo->hdc, &DrawInfo->rc, PhThemeWindowBackgroundBrush);
                }

                SetBkMode(DrawInfo->hdc, TRANSPARENT);
                PhpThemeFrameRect(DrawInfo->hdc, &DrawInfo->rc, isFocused ? PhThemeWindowHighlightColor : borderColor);

                PhThemeDrawButtonIcon(DrawInfo, buttonIcon, &bufferRect, dpiValue);

                if ((buttonStyle & BS_ICON) != BS_ICON)
                {
                    DrawText(
                        DrawInfo->hdc,
                        buttonText->Buffer,
                        (UINT)buttonText->Length / sizeof(WCHAR),
                        &bufferRect,
                        DT_CENTER | DT_SINGLELINE | DT_VCENTER | (!isKeyboardFocused ? DT_HIDEPREFIX : 0)
                        );
                }
            }
            PhDereferenceObject(buttonText);
        }

        return CDRF_SKIPDEFAULT;
    }

    return CDRF_DODEFAULT;
}

/**
 * Handles NM_CUSTOMDRAW for rebars using the window theme.
 *
 * \param DrawInfo The custom draw information.
 * \return The custom draw result.
 */
LRESULT CALLBACK PhThemeWindowDrawRebar(
    _In_ LPNMCUSTOMDRAW DrawInfo
    )
{
    switch (DrawInfo->dwDrawStage)
    {
    case CDDS_PREPAINT:
        {
            if (PhEnableThemeSupport)
            {
                // Note: The background is erased by the WM_PAINT in PhRebarWindowHookProcedure
                SetTextColor(DrawInfo->hdc, PhThemeWindowTextColor);
                FillRect(DrawInfo->hdc, &DrawInfo->rc, PhpGetThemeBarBackgroundBrush());
            }
        }
        return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    case CDDS_ITEMPREPAINT:
        return CDRF_DODEFAULT;
    case CDDS_POSTPAINT:
        {
            HWND rebarHandle = DrawInfo->hdr.hwndFrom;
            ULONG bandCount = (ULONG)SendMessage(rebarHandle, RB_GETBANDCOUNT, 0, 0);
            LONG dpiValue = PhGetWindowDpi(rebarHandle);
            LONG penWidth = PhScaleToDisplay(1, dpiValue);
            LONG chevronSize = PhScaleToDisplay(3, dpiValue);
            LONG chevronGap = PhScaleToDisplay(4, dpiValue);
            COLORREF textColor;
            COLORREF normalFill;
            COLORREF hotFill;
            COLORREF pressedFill;
            HPEN chevronPen;

            if (PhEnableThemeSupport)
            {
                textColor = PhThemeWindowTextColor;
                normalFill = PhThemeWindowBackgroundColor;
                hotFill = PhThemeWindowHighlightColor;
                pressedFill = PHP_THEME_WINDOW_PRESSED_COLOR;
            }
            else
            {
                textColor = GetSysColor(COLOR_WINDOWTEXT);
                normalFill = GetSysColor(COLOR_WINDOW);
                hotFill = RGB(0xe5, 0xf3, 0xff);
                pressedFill = RGB(0xcc, 0xe8, 0xff);
            }

            if (penWidth <= 0)
                penWidth = 1;

            chevronPen = CreatePen(PS_SOLID, penWidth, textColor);

            if (!chevronPen)
                break;

            HPEN oldPen = SelectPen(DrawInfo->hdc, chevronPen);

            for (ULONG i = 0; i < bandCount; i++)
            {
                REBARBANDINFO bandInfo =
                {
                    sizeof(REBARBANDINFO),
                    RBBIM_STYLE | RBBIM_CHEVRONLOCATION | RBBIM_CHEVRONSTATE
                };
                RECT chevronRect;
                COLORREF fillColor;
                LONG totalWidth;
                LONG startX;
                LONG centerY;
                POINT chevron1[3];
                POINT chevron2[3];

                if (!SendMessage(rebarHandle, RB_GETBANDINFO, i, (LPARAM)&bandInfo))
                    continue;

                if (!FlagOn(bandInfo.fStyle, RBBS_USECHEVRON) ||
                    FlagOn(bandInfo.uChevronState, STATE_SYSTEM_INVISIBLE) ||
                    IsRectEmpty(&bandInfo.rcChevronLocation))
                {
                    continue;
                }

                chevronRect = bandInfo.rcChevronLocation;

                if (FlagOn(bandInfo.uChevronState, STATE_SYSTEM_PRESSED))
                    fillColor = pressedFill;
                else if (FlagOn(bandInfo.uChevronState, STATE_SYSTEM_HOTTRACKED))
                    fillColor = hotFill;
                else
                    fillColor = normalFill;

                PhpThemeFillRect(DrawInfo->hdc, &chevronRect, fillColor);

                totalWidth = chevronSize + chevronGap;
                startX = chevronRect.left + ((chevronRect.right - chevronRect.left) - totalWidth) / 2;
                centerY = chevronRect.top + (chevronRect.bottom - chevronRect.top) / 2;

                chevron1[0].x = startX;
                chevron1[0].y = centerY - chevronSize;
                chevron1[1].x = startX + chevronSize;
                chevron1[1].y = centerY;
                chevron1[2].x = startX;
                chevron1[2].y = centerY + chevronSize;

                chevron2[0].x = startX + chevronGap;
                chevron2[0].y = centerY - chevronSize;
                chevron2[1].x = startX + chevronGap + chevronSize;
                chevron2[1].y = centerY;
                chevron2[2].x = startX + chevronGap;
                chevron2[2].y = centerY + chevronSize;

                Polyline(DrawInfo->hdc, chevron1, RTL_NUMBER_OF(chevron1));
                Polyline(DrawInfo->hdc, chevron2, RTL_NUMBER_OF(chevron2));
            }

            SelectPen(DrawInfo->hdc, oldPen);
            DeletePen(chevronPen);
        }
        return CDRF_DODEFAULT;
    }

    return CDRF_DODEFAULT;
}

/**
 * Handles NM_CUSTOMDRAW for toolbars using the window theme.
 *
 * \param DrawInfo The custom draw information.
 * \return The custom draw result.
 */
LRESULT CALLBACK PhThemeWindowDrawToolbar(
    _In_ LPNMTBCUSTOMDRAW DrawInfo
    )
{
    switch (DrawInfo->nmcd.dwDrawStage)
    {
    case CDDS_PREPAINT:
        return CDRF_NOTIFYITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    case CDDS_ITEMPREPAINT:
        {
            TBBUTTONINFO buttonInfo =
            {
                sizeof(TBBUTTONINFO),
                TBIF_STYLE | TBIF_COMMAND | TBIF_STATE | TBIF_IMAGE
            };

            SetBkMode(DrawInfo->nmcd.hdc, TRANSPARENT);

            LONG dpiValue;
            INT bitmapWidth = 0;
            INT bitmapHeight = 0;
            LONG edgeWidth;

            ULONG currentIndex = (ULONG)SendMessage(
                DrawInfo->nmcd.hdr.hwndFrom,
                TB_COMMANDTOINDEX,
                DrawInfo->nmcd.dwItemSpec,
                0
                );
            BOOLEAN isHighlighted = SendMessage(
                DrawInfo->nmcd.hdr.hwndFrom,
                TB_GETHOTITEM,
                0,
                0
                ) == currentIndex;
            BOOLEAN isEnabled = SendMessage(
                DrawInfo->nmcd.hdr.hwndFrom,
                TB_ISBUTTONENABLED,
                DrawInfo->nmcd.dwItemSpec,
                0
                ) != 0;

            if (SendMessage(
                DrawInfo->nmcd.hdr.hwndFrom,
                TB_GETBUTTONINFO,
                (ULONG)DrawInfo->nmcd.dwItemSpec,
                (LPARAM)&buttonInfo
                ) == INT_ERROR)
            {
                break;
            }

            BOOLEAN isDropDown = !!(buttonInfo.fsStyle & BTNS_WHOLEDROPDOWN);

            BOOLEAN isPressed = !!(buttonInfo.fsState & TBSTATE_PRESSED);
            BOOLEAN isChecked = !!(buttonInfo.fsState & TBSTATE_CHECKED);

            SetTextColor(
                DrawInfo->nmcd.hdc,
                isEnabled ? PhThemeWindowTextColor : PHP_THEME_WINDOW_DISABLED_TEXT_COLOR
                );

            if (isPressed)
            {
                // click: mouse currently held down
                PhpThemeFillRect(DrawInfo->nmcd.hdc, &DrawInfo->nmcd.rc, PHP_THEME_WINDOW_PRESSED_COLOR);
            }
            else if (isChecked)
            {
                // active / latched: reuse pressed color; brighten when also hovered
                PhpThemeFillRect(
                    DrawInfo->nmcd.hdc,
                    &DrawInfo->nmcd.rc,
                    isHighlighted ? PhThemeWindowHighlight2Color : PHP_THEME_WINDOW_PRESSED_COLOR
                    );
            }
            else if (isHighlighted)
            {
                // hover
                SetDCBrushColor(DrawInfo->nmcd.hdc, PhThemeWindowHighlightColor);
                FillRect(DrawInfo->nmcd.hdc, &DrawInfo->nmcd.rc, PhStockDcBrush);
            }
            else
            {
                // normal
                FillRect(DrawInfo->nmcd.hdc, &DrawInfo->nmcd.rc, PhpGetThemeBarBackgroundBrush());
            }

            dpiValue = PhGetWindowDpi(DrawInfo->nmcd.hdr.hwndFrom);
            edgeWidth = PhGetSystemMetrics(SM_CXEDGE, dpiValue);

            SelectFont(DrawInfo->nmcd.hdc, GetWindowFont(DrawInfo->nmcd.hdr.hwndFrom));

            if (buttonInfo.iImage != I_IMAGECALLBACK)
            {
                HIMAGELIST toolbarImageList;

                if (toolbarImageList = (HIMAGELIST)SendMessage(
                    DrawInfo->nmcd.hdr.hwndFrom,
                    TB_GETIMAGELIST,
                    0,
                    0
                    ))
                {
                    LONG x;
                    LONG y;

                    PhImageListGetIconSize(toolbarImageList, &bitmapWidth, &bitmapHeight);

                    if (buttonInfo.fsStyle & BTNS_SHOWTEXT)
                    {
                        x = DrawInfo->nmcd.rc.left + edgeWidth;
                        y = DrawInfo->nmcd.rc.top + ((DrawInfo->nmcd.rc.bottom - DrawInfo->nmcd.rc.top) - bitmapHeight) / 2;
                    }
                    else
                    {
                        x = DrawInfo->nmcd.rc.left + ((DrawInfo->nmcd.rc.right - DrawInfo->nmcd.rc.left) - bitmapWidth) / 2 - (isDropDown * 4);
                        y = DrawInfo->nmcd.rc.top + ((DrawInfo->nmcd.rc.bottom - DrawInfo->nmcd.rc.top) - bitmapHeight) / 2;
                    }

                    PhImageListDrawIcon(
                        toolbarImageList,
                        buttonInfo.iImage,
                        DrawInfo->nmcd.hdc,
                        x,
                        y,
                        ILD_NORMAL,
                        !isEnabled
                        );

                    if (isDropDown)
                    {
                        HDC hdc = DrawInfo->nmcd.hdc;
                        RECT glyphRect = DrawInfo->nmcd.rc;
                        int triangleLeft = glyphRect.right - 11;
                        int triangleTop = (glyphRect.bottom - glyphRect.top) / 2 - 2;
                        POINT vertices[] = { {triangleLeft, triangleTop}, {triangleLeft + 6, triangleTop}, {triangleLeft + 3, triangleTop + 3} };
                        SetDCPenColor(hdc, PHP_THEME_WINDOW_DROPDOWN_GLYPH_COLOR);
                        SetDCBrushColor(hdc, PHP_THEME_WINDOW_DROPDOWN_GLYPH_COLOR);
                        SelectPen(hdc, PhGetStockPen(DC_PEN));
                        SelectBrush(hdc, PhStockDcBrush);
                        Polygon(hdc, vertices, _countof(vertices));
                    }

                    //return CDRF_SKIPDEFAULT | CDRF_NOTIFYPOSTPAINT;
                }
            }
            else
            {
                return CDRF_DODEFAULT; // Required for I_IMAGECALLBACK (dmex)
            }

            if (buttonInfo.fsStyle & BTNS_SHOWTEXT)
            {
                RECT textRect = DrawInfo->nmcd.rc;
                WCHAR buttonText[MAX_PATH] = L"";

                SendMessage(
                    DrawInfo->nmcd.hdr.hwndFrom,
                    TB_GETBUTTONTEXT,
                    (ULONG)DrawInfo->nmcd.dwItemSpec,
                    (LPARAM)buttonText
                    );

                textRect.left += edgeWidth + bitmapWidth - (isDropDown * 12); // PhScaleToDisplay(10, dpiValue);
                DrawText(
                    DrawInfo->nmcd.hdc,
                    buttonText,
                    (UINT)PhCountStringZ(buttonText),
                    &textRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX
                    );
            }

            //DrawInfo->clrText = RGB(0x0, 0xff, 0);
            //return TBCDRF_USECDCOLORS | CDRF_NEWFONT;
        }
        return CDRF_SKIPDEFAULT;
    }

    return CDRF_DODEFAULT;
}

/**
 * Draws the collapse button of a list view group header.
 *
 * \param WindowHandle A handle to the list view.
 * \param Hdc A handle to the device context.
 * \param HeaderRect The group header rectangle.
 * \param Metrics The list view group metrics.
 * \param Collapsed TRUE if the group is collapsed, otherwise FALSE.
 */
VOID PhpThemeWindowDrawListViewGroupButton(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT HeaderRect,
    _In_ const PHP_THEME_LISTVIEW_GROUP_METRICS *Metrics,
    _In_ BOOLEAN Collapsed
    )
{
    INT savedDc;
    POINT cursorPoint;
    BOOLEAN hot = FALSE;
    RECT buttonRect;
    POINT chevron[3];
    HPEN chevronPen;
    LONG buttonSize;
    LONG buttonMargin;
    LONG chevronHalfWidth;
    LONG chevronHalfHeight;
    LONG penWidth;
    LONG centerX;
    LONG centerY;

    buttonSize = Metrics->ButtonSize;
    buttonMargin = Metrics->ButtonMargin;
    chevronHalfWidth = Metrics->ChevronHalfWidth;
    chevronHalfHeight = Metrics->ChevronHalfHeight;
    penWidth = Metrics->PenWidth;

    if (buttonSize < 12)
        buttonSize = 12;
    if (chevronHalfWidth < 3)
        chevronHalfWidth = 3;
    if (chevronHalfHeight < 2)
        chevronHalfHeight = 2;
    if (penWidth < 1)
        penWidth = 1;

    if (HeaderRect->right - HeaderRect->left < buttonSize + buttonMargin)
        return;

    buttonRect.right = HeaderRect->right - buttonMargin;
    buttonRect.left = buttonRect.right - buttonSize;
    buttonRect.top = HeaderRect->top + ((HeaderRect->bottom - HeaderRect->top) - buttonSize) / 2;
    buttonRect.bottom = buttonRect.top + buttonSize;

    // Hit-test the cursor against the button (CDIS_HOT isn't set for group headers).
    if (PhGetCursorPos(&cursorPoint) && PhScreenToClient(WindowHandle, &cursorPoint))
    {
        hot = !!PtInRect(&buttonRect, cursorPoint);
    }

    savedDc = SaveDC(Hdc);
    if (!savedDc)
        return;

    if (hot)
    {
        // Outlined circle on hover (matches the light listview group button).
        SelectPen(Hdc, PhGetStockPen(DC_PEN));
        SelectBrush(Hdc, PhGetStockBrush(NULL_BRUSH));
        SetDCPenColor(Hdc, PhpThemeListViewGroupColor());
        Ellipse(Hdc, buttonRect.left, buttonRect.top, buttonRect.right, buttonRect.bottom);
    }

    centerX = buttonRect.left + (buttonRect.right - buttonRect.left) / 2;
    centerY = buttonRect.top + (buttonRect.bottom - buttonRect.top) / 2;

    // Collapsed: "v" (expand), expanded: "^" (collapse).
    chevron[0].x = centerX - chevronHalfWidth;
    chevron[1].x = centerX;
    chevron[2].x = centerX + chevronHalfWidth;

    if (Collapsed)
    {
        chevron[0].y = centerY - chevronHalfHeight;
        chevron[1].y = centerY + chevronHalfHeight;
        chevron[2].y = centerY - chevronHalfHeight;
    }
    else
    {
        chevron[0].y = centerY + chevronHalfHeight;
        chevron[1].y = centerY - chevronHalfHeight;
        chevron[2].y = centerY + chevronHalfHeight;
    }

    if (chevronPen = CreatePen(PS_SOLID, penWidth + 1, PhpThemeListViewGroupColor()))
    {
        SelectPen(Hdc, chevronPen);
        Polyline(Hdc, chevron, RTL_NUMBER_OF(chevron));
        RestoreDC(Hdc, savedDc);
        DeletePen(chevronPen);
        return;
    }

    RestoreDC(Hdc, savedDc);
}

/**
 * Handles NM_CUSTOMDRAW for list view group headers using the window theme.
 *
 * \param DrawInfo The custom draw information.
 * \return The custom draw result.
 */
LRESULT CALLBACK PhpThemeWindowDrawListViewGroup(
    _In_ LPNMLVCUSTOMDRAW DrawInfo
    )
{
    switch (DrawInfo->nmcd.dwDrawStage)
    {
    case CDDS_PREPAINT:
        {
            HWND windowHandle = DrawInfo->nmcd.hdr.hwndFrom;
            PPHP_THEME_WINDOW_LISTVIEW_CONTEXT context = NULL;
            PHP_THEME_LISTVIEW_GROUP_METRICS fallback;
            const PHP_THEME_LISTVIEW_GROUP_METRICS *groupMetrics;
            LONG dpiValue;
            HFONT fontHandle = NULL;
            HFONT oldFontHandle = NULL;
            LVGROUP groupInfo;

            if (PhGetWindowProcedure(windowHandle) == PhpThemeWindowListViewControlSubclassProc)
                context = PhGetWindowContext(windowHandle, LONG_MAX);

            if (context)
            {
                dpiValue = context->WindowDpi;
                groupMetrics = &context->GroupMetrics;
            }
            else
            {
                dpiValue = PhGetWindowDpi(windowHandle);
                PhpThemeUpdateListViewGroupMetrics(&fallback, dpiValue);
                groupMetrics = &fallback;
            }

            {
                NONCLIENTMETRICS metrics = { sizeof(NONCLIENTMETRICS) };

                if (PhGetSystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, dpiValue))
                {
                    metrics.lfMessageFont.lfHeight = groupMetrics->FontHeight;
                    metrics.lfMessageFont.lfWeight = FW_BOLD;

                    fontHandle = CreateFontIndirect(&metrics.lfMessageFont);
                }
            }

            SetBkMode(DrawInfo->nmcd.hdc, TRANSPARENT);
            //SelectFont(DrawInfo->nmcd.hdc, GetWindowFont(DrawInfo->nmcd.hdr.hwndFrom));
            if (fontHandle)
            {
                oldFontHandle = SelectFont(DrawInfo->nmcd.hdc, fontHandle);
            }

            memset(&groupInfo, 0, sizeof(LVGROUP));
            groupInfo.cbSize = sizeof(LVGROUP);
            groupInfo.mask = LVGF_HEADER | LVGF_STATE;
            groupInfo.stateMask = LVGS_COLLAPSIBLE | LVGS_COLLAPSED;

            if (ListView_GetGroupInfo(DrawInfo->nmcd.hdr.hwndFrom, (ULONG)DrawInfo->nmcd.dwItemSpec, &groupInfo) != INT_ERROR)
            {
                RECT textRect;
                BOOLEAN collapsible;
                BOOLEAN hot = FALSE;
                POINT cursorPoint;

                collapsible = !!(groupInfo.state & LVGS_COLLAPSIBLE);

                // CDIS_HOT isn't set for group headers, so hit-test the cursor. Only a collapsible
                // header can be clicked, so only it shows the hover.
                if (collapsible && GetCursorPos(&cursorPoint) && ScreenToClient(DrawInfo->nmcd.hdr.hwndFrom, &cursorPoint))
                {
                    hot = !!PtInRect(&DrawInfo->rcText, cursorPoint);
                }

                // A bold heading followed by a rule in the same color, like the native light group header.
                SetTextColor(DrawInfo->nmcd.hdc, PhpThemeListViewGroupColor());

                if (hot)
                    PhpThemeFillRect(DrawInfo->nmcd.hdc, &DrawInfo->rcText, PhMakeColorBrighter(PhThemeWindowBackground2Color, 8));
                else
                    FillRect(DrawInfo->nmcd.hdc, &DrawInfo->rcText, PhThemeWindowBackgroundBrush);

                textRect = DrawInfo->rcText;

                if (collapsible)
                {
                    textRect.right -= groupMetrics->ButtonReserve;

                    if (textRect.right < textRect.left)
                        textRect.right = textRect.left;
                }

                if (groupInfo.pszHeader)
                {
                    UINT headerLength = (UINT)PhCountStringZ(groupInfo.pszHeader);
                    RECT measureRect;
                    RECT lineRect;

                    textRect.left += groupMetrics->TextInset;
                    DrawText(
                        DrawInfo->nmcd.hdc,
                        groupInfo.pszHeader,
                        headerLength,
                        &textRect,
                        DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX | DT_END_ELLIPSIS
                        );

                    measureRect = textRect;
                    DrawText(
                        DrawInfo->nmcd.hdc,
                        groupInfo.pszHeader,
                        headerLength,
                        &measureRect,
                        DT_LEFT | DT_SINGLELINE | DT_HIDEPREFIX | DT_CALCRECT
                        );

                    lineRect.left = measureRect.right + groupMetrics->ChevronHalfHeight;
                    lineRect.right = textRect.right;
                    lineRect.top = textRect.top + (textRect.bottom - textRect.top) / 2;
                    lineRect.bottom = lineRect.top + 1;

                    if (lineRect.left < lineRect.right)
                    {
                        PhpThemeFillRect(DrawInfo->nmcd.hdc, &lineRect, PhpThemeListViewGroupColor());
                    }
                }

                if (collapsible)
                {
                    PhpThemeWindowDrawListViewGroupButton(
                        DrawInfo->nmcd.hdr.hwndFrom,
                        DrawInfo->nmcd.hdc,
                        &DrawInfo->rcText,
                        groupMetrics,
                        !!(groupInfo.state & LVGS_COLLAPSED)
                        );
                }
            }

            if (oldFontHandle)
            {
                SelectFont(DrawInfo->nmcd.hdc, oldFontHandle);
            }

            if (fontHandle)
            {
                DeleteFont(fontHandle);
            }
        }
        return CDRF_SKIPDEFAULT;
    }

    return CDRF_DODEFAULT;
}

/**
 * Window enumeration callback which forwards WM_SYSCOLORCHANGE to a child window.
 *
 * \param WindowHandle A handle to the window.
 * \param Context Unused.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpThemeWindowForwardSysColorChangeCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    // WM_SYSCOLORCHANGE is only delivered to top-level windows; forward it to
    // descendant common controls (e.g. toolbars using the "3D Objects" color) so
    // they refresh their cached system colors instead of painting with stale ones.
    SendMessage(WindowHandle, WM_SYSCOLORCHANGE, 0, 0);

    return TRUE;
}

/**
 * Subclass window procedure for themed top-level windows and dialogs.
 *
 * \param hWnd A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowSubclassProc(
    _In_ HWND hWnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(hWnd, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    if (PhpThemeReInitializeMessage && uMsg == PhpThemeReInitializeMessage)
    {
        // Posted by PhReInitializeWindowTheme on another thread. (dmex)
        PhpReInitializeThemeDialogWindow(hWnd);
        return 0;
    }

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(hWnd, oldWndProc, LONG_MAX);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        PhpThemeUpdateWindowMetrics(context, hWnd);
        break;
    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT clientRect;

            // Fill only the region that actually needs erasing. Filling the entire
            // client rect repaints the area behind every child control, which shows
            // up as a full-window flash on each step of a resize drag. (dmex)
            if (GetClipBox(hdc, &clientRect) <= NULLREGION)
                return TRUE;

            SetBkMode(hdc, TRANSPARENT);
            FillRect(hdc, &clientRect, PhThemeWindowBackgroundBrush);

            return TRUE;
        }
        break;
    case WM_SYSCOLORCHANGE:
        {
            LRESULT result = CallWindowProc(oldWndProc, hWnd, uMsg, wParam, lParam);

            PhEnumChildWindows(hWnd, PhpThemeWindowForwardSysColorChangeCallback, NULL);

            return result;
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR data = (LPNMHDR)lParam;

            switch (data->code)
            {
            case NM_CUSTOMDRAW:
                {
                    LRESULT result = PhpThemeWindowHandleCustomDraw((LPNMCUSTOMDRAW)lParam);

                    if (result != CDRF_DODEFAULT)
                        return result;
                }
                break;
            }
        }
        break;
    case WM_CTLCOLOREDIT:
        {
            HDC hdc = (HDC)wParam;

            if (PhGetWindowProcedure((HWND)lParam) == PhEditBorderWndSubclassProc)
                return (INT_PTR)PhWindowThemeControlColor(hWnd, hdc, (HWND)lParam, CTLCOLOR_EDIT);

            SetBkMode(hdc, OPAQUE);
            SetBkColor(hdc, PhThemeWindowBackground2Color);
            SetTextColor(hdc, PhThemeWindowTextColor);
            SetDCBrushColor(hdc, PhThemeWindowBackground2Color);
            return (INT_PTR)PhStockDcBrush;
        }
        break;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORDLG:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORLISTBOX:
        {
            HDC hdc = (HDC)wParam;

            if (uMsg == WM_CTLCOLORSTATIC && PhGetWindowProcedure((HWND)lParam) == PhEditBorderWndSubclassProc)
                return (INT_PTR)PhWindowThemeControlColor(hWnd, hdc, (HWND)lParam, CTLCOLOR_STATIC);

            if (uMsg == WM_CTLCOLORBTN)     // for correct drawing of system KEYBOARDCUES
                SetBkColor(hdc, PhThemeWindowBackground2Color);
            else
                SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, PhThemeWindowTextColor);
            return (INT_PTR)PhThemeWindowBackgroundBrush;
        }
        break;

    case WM_MEASUREITEM:
        if (PhThemeWindowMeasureItem(hWnd, (LPMEASUREITEMSTRUCT)lParam))
            return TRUE;
        break;
    case WM_DRAWITEM:
        if (PhThemeWindowDrawItem(hWnd, (LPDRAWITEMSTRUCT)lParam))
            return TRUE;
        break;
    case WM_NCPAINT:
    case WM_NCACTIVATE:
        {
            LRESULT result;

            if (uMsg == WM_NCACTIVATE)
                PhUpdateThemeWindowBorderColor(hWnd, !!wParam, FALSE);

            result = CallWindowProc(oldWndProc, hWnd, uMsg, wParam, lParam);

            PhWindowThemeMainMenuBorder(hWnd);

            return result;
        }
    }

    return CallWindowProc(oldWndProc, hWnd, uMsg, wParam, lParam);
}

/**
 * Draws a group box using the window theme.
 *
 * \param WindowHandle A handle to the group box.
 * \param bufferDc A handle to the device context.
 * \param clientRect The client rectangle.
 * \param WindowProcedure The original window procedure.
 */
VOID ThemeWindowRenderGroupBoxControl(
    _In_ HWND WindowHandle,
    _In_ HDC bufferDc,
    _In_ PRECT clientRect,
    _In_ WNDPROC WindowProcedure
    )
{
    ULONG returnLength;
    WCHAR text[0x80];
    LONG dpiValue;

    SetBkMode(bufferDc, TRANSPARENT);
    SelectFont(bufferDc, GetWindowFont(WindowHandle));
    SetDCBrushColor(bufferDc, PhThemeWindowBackground2Color);
    FrameRect(bufferDc, clientRect, PhStockDcBrush);

    dpiValue = PhGetWindowDpi(WindowHandle);

    if (NT_SUCCESS(PhGetWindowTextToBuffer(WindowHandle, PH_GET_WINDOW_TEXT_INTERNAL, text, RTL_NUMBER_OF(text), &returnLength)))
    {
        SIZE nameSize = { 0 };
        RECT bufferRect;

        GetTextExtentPoint32(
            bufferDc,
            text,
            returnLength,
            &nameSize
            );

        bufferRect.left = 0;
        bufferRect.top = 0;
        bufferRect.right = clientRect->right;
        bufferRect.bottom = nameSize.cy;

        SetTextColor(bufferDc, PhThemeWindowTextColor);
        SetDCBrushColor(bufferDc, PhThemeWindowBackground2Color);
        FillRect(bufferDc, &bufferRect, PhStockDcBrush);

        bufferRect.left += PhScaleToDisplay(10, dpiValue);
        DrawText(
            bufferDc,
            text,
            returnLength,
            &bufferRect,
            DT_LEFT | DT_END_ELLIPSIS | DT_SINGLELINE
            );
    }
}

/**
 * Draws a group box using the window theme, excluding the area of sibling controls.
 *
 * \param Context The group box context.
 * \param WindowHandle A handle to the group box.
 * \param BufferDc A handle to the device context.
 * \param ClientRect The client rectangle.
 */
VOID ThemeWindowRenderClippedGroupBoxControl(
    _In_ PPHP_THEME_WINDOW_GROUPBOX_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect
    )
{
    ULONG returnLength = 0;
    WCHAR text[0x80];
    HFONT oldFont;
    SIZE textSize = { 0 };

    SetBkMode(BufferDc, TRANSPARENT);
    FillRect(BufferDc, ClientRect, PhThemeWindowBackgroundBrush);

    oldFont = SelectFont(BufferDc, GetWindowFont(WindowHandle));

    if (!oldFont)
        oldFont = SelectFont(BufferDc, PhGetStockObject(DEFAULT_GUI_FONT));

    if (NT_SUCCESS(PhGetWindowTextToBuffer(WindowHandle, PH_GET_WINDOW_TEXT_INTERNAL, text, RTL_NUMBER_OF(text), &returnLength)))
    {
        GetTextExtentPoint32(
            BufferDc,
            text,
            returnLength,
            &textSize
            );
    }

    {
        RECT frameRect = *ClientRect;
        HPEN framePen;
        HPEN oldPen;
        HBRUSH oldBrush;

        frameRect.top += textSize.cy / 2;

        framePen = CreatePen(PS_SOLID, 1, PhThemeWindowGroupBoxFrameColor);
        oldPen = framePen ? SelectPen(BufferDc, framePen) : NULL;
        oldBrush = SelectBrush(BufferDc, PhStockNullBrush);

        if (framePen)
            Rectangle(BufferDc, frameRect.left, frameRect.top, frameRect.right, frameRect.bottom);

        if (oldBrush)
            SelectBrush(BufferDc, oldBrush);
        if (oldPen)
            SelectPen(BufferDc, oldPen);
        if (framePen)
            DeletePen(framePen);
    }

    if (returnLength)
    {
        LONG textOffsetX = Context->TextOffsetX;
        LONG textPadding = Context->TextPadding;
        RECT textRect = { textOffsetX, 0, textOffsetX + textSize.cx + textPadding * 2, textSize.cy };

        SetTextColor(BufferDc, PhThemeWindowTextColor);
        SetDCBrushColor(BufferDc, PhThemeWindowBackgroundColor);
        FillRect(BufferDc, &textRect, PhStockDcBrush);

        TextOut(BufferDc, textOffsetX + textPadding, 0, text, returnLength);
    }

    if (oldFont)
        SelectFont(BufferDc, oldFont);
}

/**
 * Subclass window procedure for themed group boxes.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowGroupBoxSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_GROUPBOX_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        PhpThemeUpdateGroupBoxMetrics(context, WindowHandle);
        break;
    case WM_ERASEBKGND:
    //    {
    //        HDC hdc = (HDC)wParam;
    //        RECT clientRect;

    //        if (FlagOn(PhGetWindowStyle(WindowHandle), WS_CLIPSIBLINGS))
    //            return TRUE;

    //        if (!PhGetClientRect(WindowHandle, &clientRect))
    //            break;

    //        ThemeWindowRenderGroupBoxControl(WindowHandle, hdc, &clientRect, oldWndProc);
    //    }
        return TRUE;
    case WM_ENABLE:
        if (!wParam)    // fix drawing when window visible and switches to disabled
            return 0;
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT paintStruct;
            RECT clientRect;
            HDC hdc;
            HDC bufferDc;
            PH_BUFFERED_PAINT paintBuffer;

            if (!(hdc = BeginPaint(WindowHandle, &paintStruct)))
                return 0;

            if (PhGetClientRect(WindowHandle, &clientRect))
            {
                PhpThemeExcludeGroupBoxSiblings(WindowHandle, hdc, &clientRect);

                if (PhBeginBufferedPaint(hdc, &paintStruct.rcPaint, PHBF_TOPDOWNDIB, NULL, &paintBuffer, &bufferDc))
                {
                    ThemeWindowRenderClippedGroupBoxControl(context, WindowHandle, bufferDc, &clientRect);
                    PhEndBufferedPaint(&paintBuffer, TRUE);
                }
                else
                {
                    ThemeWindowRenderClippedGroupBoxControl(context, WindowHandle, hdc, &clientRect);
                }
            }

            EndPaint(WindowHandle, &paintStruct);
        }
        return 0;
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Draws a group box using the window theme for PhInitializeThemeWindowGroupBoxEx().
 *
 * \param Context The group box context.
 * \param WindowHandle A handle to the group box.
 * \param BufferDc A handle to the device context.
 * \param ClientRect The client rectangle.
 */
VOID ThemeWindowRenderGroupBoxExControl(
    _In_ PPHP_THEME_WINDOW_GROUPBOX_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect
    )
{
    HFONT font;
    HFONT oldFont;
    PPH_STRING text;
    SIZE textSize;
    RECT frameRect;
    HPEN framePen;
    HPEN oldPen;
    HBRUSH oldBrush;

    SetBkMode(BufferDc, TRANSPARENT);
    FillRect(BufferDc, ClientRect, PhThemeWindowBackgroundBrush);

    // Setup font for text measurement.
    font = GetWindowFont(WindowHandle);
    oldFont = SelectFont(BufferDc, font);

    // Get and measure the group box title text using PPH_STRING.
    text = PhGetWindowText(WindowHandle);
    textSize.cx = 0;
    textSize.cy = 0;

    if (!PhIsNullOrEmptyString(text))
    {
        GetTextExtentPoint32(
            BufferDc,
            text->Buffer,
            (ULONG)(text->Length / sizeof(WCHAR)),
            &textSize
            );
    }

    // Draw the frame border. The top edge starts at the vertical midpoint of
    // the text so the label sits centered on the top line.
    frameRect = *ClientRect;
    frameRect.top += (textSize.cy / 2);

    framePen = CreatePen(PS_SOLID, 1, PhThemeWindowGroupBoxFrameColor);
    oldPen = SelectPen(BufferDc, framePen);
    oldBrush = SelectBrush(BufferDc, PhGetStockObject(NULL_BRUSH));

    Rectangle(BufferDc, frameRect.left, frameRect.top, frameRect.right, frameRect.bottom);

    SelectBrush(BufferDc, oldBrush);
    SelectPen(BufferDc, oldPen);
    DeletePen(framePen);

    // Draw the text label over the top border line.
    if (!PhIsNullOrEmptyString(text))
    {
        RECT textRect;
        LONG textOffsetX = Context->TextOffsetX;
        LONG textPadding = Context->TextPadding;

        textRect.left = textOffsetX;
        textRect.top = 0;
        textRect.right = textOffsetX + textSize.cx + (textPadding * 2);
        textRect.bottom = textSize.cy;

        FillRect(BufferDc, &textRect, PhThemeWindowBackgroundBrush);
        SetTextColor(BufferDc, PhThemeWindowTextColor);
        TextOut(
            BufferDc,
            textOffsetX + textPadding,
            0,
            text->Buffer,
            (ULONG)(text->Length / sizeof(WCHAR))
            );
    }

    if (text)
        PhDereferenceObject(text);

    SelectFont(BufferDc, oldFont);
}

/**
 * Subclass window procedure for themed group boxes initialized by PhInitializeThemeWindowGroupBoxEx().
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhThemeWindowGroupBoxExSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_GROUPBOX_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);
            PhFree(context);
        }
        break;
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        PhpThemeUpdateGroupBoxMetrics(context, WindowHandle);
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT:
        {
            PAINTSTRUCT ps;
            HDC hdc;
            RECT clientRect;
            HDC memoryDc;
            PH_BUFFERED_PAINT paintBuffer;
            PH_PAINTPARAMS paintParams;
            BOOLEAN bufferedPaint;

            if (!(hdc = BeginPaint(WindowHandle, &ps)))
                return 0;

            context->Painted = TRUE;
            PhGetClientRect(WindowHandle, &clientRect);
            PhpThemeExcludeGroupBoxSiblings(WindowHandle, hdc, &clientRect);

            memset(&paintParams, 0, sizeof(PH_PAINTPARAMS));
            paintParams.Size = sizeof(PH_PAINTPARAMS);
            paintParams.Flags = BPPF_ERASE | BPPF_NOCLIP;

            bufferedPaint = PhBeginBufferedPaint(
                hdc,
                &clientRect,
                PHBF_COMPATIBLEBITMAP,
                &paintParams,
                &paintBuffer,
                &memoryDc
                );

            if (bufferedPaint)
            {
                ThemeWindowRenderGroupBoxExControl(context, WindowHandle, memoryDc, &clientRect);
                PhEndBufferedPaint(&paintBuffer, TRUE);
            }
            else
            {
                ThemeWindowRenderGroupBoxExControl(context, WindowHandle, hdc, &clientRect);
            }

            EndPaint(WindowHandle, &ps);
        }
        return 0;
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Draws a progress bar using the window theme.
 *
 * \param WindowHandle A handle to the progress bar.
 * \param BufferDc A handle to the device context.
 * \param ClientRect The client rectangle.
 */
VOID ThemeWindowRenderProgressBarControl(
    _In_ HWND WindowHandle,
    _In_ HDC BufferDc,
    _In_ PRECT ClientRect
    )
{
    LONG_PTR style;
    INT position;
    INT state;
    RECT fillRect;
    COLORREF fillColor;
    LONG borderSize;

    style = PhGetWindowStyle(WindowHandle);

    SetBkMode(BufferDc, TRANSPARENT);
    SetDCBrushColor(BufferDc, PhThemeWindowBackground2Color);
    FillRect(BufferDc, ClientRect, PhStockDcBrush);

    borderSize = 1;
    fillRect = *ClientRect;
    PhInflateRect(&fillRect, -borderSize, -borderSize);

    state = (INT)SendMessage(WindowHandle, PBM_GETSTATE, 0, 0);

    switch (state)
    {
    case PBST_ERROR:
        fillColor = RGB(196, 43, 28);
        break;
    case PBST_PAUSED:
        fillColor = RGB(230, 180, 40);
        break;
    default:
        fillColor = PhThemeWindowHighlightColor;
        break;
    }

    if (style & PBS_MARQUEE)
    {
        // Marquee mode animates via the control's own timer/PBM_SETMARQUEE;
        // draw a static highlighted bar since we own WM_PAINT entirely.
        SetDCBrushColor(BufferDc, fillColor);
        FillRect(BufferDc, &fillRect, PhStockDcBrush);
    }
    else
    {
        PBRANGE range;

        SendMessage(WindowHandle, PBM_GETRANGE, TRUE, (LPARAM)&range);
        position = (INT)SendMessage(WindowHandle, PBM_GETPOS, 0, 0);

        if (range.iHigh > range.iLow)
        {
            LONG fillWidth = PhMultiplyDivideSigned(
                fillRect.right - fillRect.left,
                position - range.iLow,
                range.iHigh - range.iLow
                );
            RECT barRect = fillRect;

            barRect.right = barRect.left + fillWidth;

            if (barRect.right > barRect.left)
            {
                SetDCBrushColor(BufferDc, fillColor);
                FillRect(BufferDc, &barRect, PhStockDcBrush);
            }
        }
    }

    SetDCBrushColor(BufferDc, PhThemeWindowBorderColor);
    FrameRect(BufferDc, ClientRect, PhStockDcBrush);
}

/**
 * Subclass window procedure for themed progress bars.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowProgressBarSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_PROGRESS_CONTEXT context;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, context->DefaultWindowProc, LONG_MAX);
            PhFree(context);
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT:
        context->Painted = TRUE;
        PhpThemePaintBufferedWindow(WindowHandle, PhpThemePaintProgressBarCallback, NULL);
        return 0;
    case PBM_SETPOS:
    case PBM_DELTAPOS:
    case PBM_SETRANGE:
    case PBM_SETRANGE32:
    case PBM_SETSTATE:
    case PBM_SETMARQUEE:
        {
            LRESULT result = CallWindowProc(context->DefaultWindowProc, WindowHandle, uMsg, wParam, lParam);
            PhInvalidateRect(WindowHandle, NULL, FALSE);
            return result;
        }
    }

    return CallWindowProc(context->DefaultWindowProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Subclasses a progress bar to draw it with the window theme.
 *
 * \param ProgressBarHandle A handle to the progress bar.
 */
VOID PhInitializeThemeWindowProgressBar(
    _In_ HWND ProgressBarHandle
    )
{
    PPHP_THEME_WINDOW_PROGRESS_CONTEXT context;

    context = PhAllocateZero(sizeof(PHP_THEME_WINDOW_PROGRESS_CONTEXT));
    context->DefaultWindowProc = PhGetWindowProcedure(ProgressBarHandle);
    context->WindowDpi = PhGetWindowDpi(ProgressBarHandle);

    PhSetWindowContext(ProgressBarHandle, LONG_MAX, context);
    PhSetWindowProcedure(ProgressBarHandle, PhpThemeWindowProgressBarSubclassProc);

    //InvalidateRect(ProgressBarHandle, NULL, FALSE);
}

/**
 * Draws a tab control using the window theme.
 *
 * \param Context The tab control context.
 * \param WindowHandle A handle to the tab control.
 * \param bufferDc A handle to the device context.
 * \param clientRect The client rectangle.
 * \param WindowProcedure The original window procedure.
 */
VOID ThemeWindowRenderTabControl(
    _In_ PPHP_THEME_WINDOW_TAB_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC bufferDc,
    _In_ PRECT clientRect,
    _In_ WNDPROC WindowProcedure
    )
{
    LONG currentSelection;
    LONG count;
    RECT contentRect;
    TCITEM tabItem;
    HFONT oldFont;
    LONG cxEdge;
    LONG cyEdge;
    LONG cxPad;
    LONG cyPad;
    WCHAR tabHeaderText[MAX_PATH] = L"";
    RECT clipRect;

    // The paint DC only covers the invalid region (a rcPaint-sized buffer or the
    // BeginPaint DC), so fill just that and skip tabs outside of it. (dmex)
    if (GetClipBox(bufferDc, &clipRect) <= NULLREGION)
        return;

    SetBkMode(bufferDc, TRANSPARENT);
    SetTextColor(bufferDc, PhThemeWindowTextColor);
    FillRect(bufferDc, &clipRect, PhThemeWindowBackgroundBrush);

    oldFont = SelectFont(bufferDc, GetWindowFont(WindowHandle));
    cxEdge = PhGetSystemMetrics(SM_CXEDGE, Context->WindowDpi);
    cyEdge = PhGetSystemMetrics(SM_CYEDGE, Context->WindowDpi);
    cxPad = cxEdge * 3;
    cyPad = (cyEdge * 3) / 2;

    // Only take the header height from TabCtrl_AdjustRect. comctl32 caches its edge
    // metrics at creation and doesn't update them on DPI changes, so the left/right/bottom
    // margins it returns are stale and leave an unframed strip along the edges. (dmex)
    contentRect = *clientRect;
    TabCtrl_AdjustRect(WindowHandle, FALSE, &contentRect);
    contentRect.left = clientRect->left;
    contentRect.right = clientRect->right;
    contentRect.bottom = clientRect->bottom;
    contentRect.top -= cyEdge;

    SetDCBrushColor(bufferDc, PhThemeWindowBackground2Color);
    FrameRect(bufferDc, &contentRect, PhStockDcBrush);
    PhInflateRect(&contentRect, -1, -1);
    SetDCBrushColor(bufferDc, PhThemeWindowBackgroundColor);
    FillRect(bufferDc, &contentRect, PhStockDcBrush);

    currentSelection = TabCtrl_GetCurSel(WindowHandle);
    count = TabCtrl_GetItemCount(WindowHandle);

    memset(&tabItem, 0, sizeof(TCITEM));
    tabItem.mask = TCIF_TEXT;
    tabItem.cchTextMax = RTL_NUMBER_OF(tabHeaderText);
    tabItem.pszText = tabHeaderText;

    for (LONG pass = 0; pass < 2; pass++)
    {
        for (LONG i = 0; i < count; i++)
        {
            RECT itemRect;
            RECT textRect;
            BOOLEAN selected;
            BOOLEAN hot;

            selected = i == currentSelection;

            if ((pass == 0 && selected) || (pass == 1 && !selected))
                continue;
            if (!TabCtrl_GetItemRect(WindowHandle, i, &itemRect))
                continue;

            hot = PhPtInRect(&itemRect, &Context->CursorPos);
            textRect = itemRect;

            if (selected)
            {
                PhInflateRect(&itemRect, cxEdge, cyEdge);
            }

            if (!RectVisible(bufferDc, &itemRect))
                continue;

            PhpThemeFillRect(
                bufferDc,
                &itemRect,
                hot ? PhThemeWindowBackground2Color : PhThemeWindowBackgroundColor
                );

            if (selected)
            {
                PhpThemeFrameRect(bufferDc, &itemRect, PhThemeWindowBackground2Color);
            }

            if (selected)
            {
                RECT selectedGap = itemRect;

                selectedGap.top = itemRect.bottom - cyEdge;
                PhpThemeFillRect(
                    bufferDc,
                    &selectedGap,
                    hot ? PhThemeWindowBackground2Color : PhThemeWindowBackgroundColor
                    );
            }

            if (TabCtrl_GetItem(WindowHandle, i, &tabItem))
            {
                PhInflateRect(&textRect, -cxPad, -cyPad);

                if (selected)
                    PhOffsetRect(&textRect, 0, -cyEdge);

                SetTextColor(bufferDc, PhThemeWindowTextColor);
                DrawText(
                    bufferDc,
                    tabItem.pszText,
                    (UINT)PhCountStringZ(tabItem.pszText),
                    &textRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX | DT_END_ELLIPSIS
                    );
            }
        }
    }

    if (oldFont)
        SelectFont(bufferDc, oldFont);
}

/**
 * Draws a tab control using the window theme (previous implementation).
 *
 * \param Context The tab control context.
 * \param WindowHandle A handle to the tab control.
 * \param bufferDc A handle to the device context.
 * \param clientRect The client rectangle.
 * \param WindowProcedure The original window procedure.
 */
VOID ThemeWindowRenderTabControlOld(
    _In_ PPHP_THEME_WINDOW_TAB_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC bufferDc,
    _In_ PRECT clientRect,
    _In_ WNDPROC WindowProcedure
    )
{
    //RECT windowRect;

    //GetWindowRect(WindowHandle, &windowRect);

    //CallWindowProc(WindowProcedure, WindowHandle, WM_PRINTCLIENT, (WPARAM)bufferDc, PRF_CLIENT);

    //TabCtrl_AdjustRect(WindowHandle, FALSE, clientRect); // Make sure we don't paint in the client area.
    //ExcludeClipRect(bufferDc, clientRect->left, clientRect->top, clientRect->right, clientRect->bottom);

    //windowRect.right -= windowRect.left;
    //windowRect.bottom -= windowRect.top;
    //windowRect.left = 0;
    //windowRect.top = 0;

    //clientRect->left = windowRect.left;
    //clientRect->top = windowRect.top;
    //clientRect->right = windowRect.right;
    //clientRect->bottom = windowRect.bottom;

    SetBkMode(bufferDc, TRANSPARENT);
    SelectFont(bufferDc, GetWindowFont(WindowHandle));

    SetTextColor(bufferDc, PhThemeWindowTextColor);
    FillRect(bufferDc, clientRect, PhThemeWindowBackgroundBrush);

    //switch (PhpThemeColorMode)
    //{
    //case 0: // New colors
    //    {
    //        //SetTextColor(DrawInfo->hdc, RGB(0x0, 0x0, 0x0));
    //        //SetDCBrushColor(DrawInfo->hdc, GetSysColor(COLOR_3DFACE)); // RGB(0xff, 0xff, 0xff));
    //    }
    //    break;
    INT currentSelection = TabCtrl_GetCurSel(WindowHandle);
    INT count = TabCtrl_GetItemCount(WindowHandle);
    RECT itemRect = { 0 };
    INT headerBottom;
    INT oldTop;

    oldTop = clientRect->top;
    TabCtrl_GetItemRect(WindowHandle, 0, &itemRect);
    clientRect->top += (itemRect.bottom - itemRect.top) * TabCtrl_GetRowCount(WindowHandle) + 2;

    //SetDCBrushColor(bufferDc, PhThemeWindowBackground2Color);
    //FrameRect(bufferDc, clientRect, PhStockDcBrush);
    headerBottom = clientRect->top;
    clientRect->top = oldTop;

    TCITEM tabItem;
    WCHAR tabHeaderText[MAX_PATH] = L"";

    memset(&tabItem, 0, sizeof(TCITEM));

    tabItem.mask = TCIF_TEXT | TCIF_IMAGE | TCIF_STATE;
    tabItem.dwStateMask = TCIS_BUTTONPRESSED | TCIS_HIGHLIGHTED;
    tabItem.cchTextMax = RTL_NUMBER_OF(tabHeaderText);
    tabItem.pszText = tabHeaderText;

    HBRUSH dcBrush = PhStockDcBrush;

    for (INT i = 0; i < count; i++)
    {
        if (i == currentSelection)
            continue;

        TabCtrl_GetItemRect(WindowHandle, i, &itemRect);

        PhOffsetRect(&itemRect, 2, 2);
        itemRect.bottom += itemRect.bottom + 1 < headerBottom ? 1 : -1;
        itemRect.right += itemRect.right + 1 < clientRect->right;

        if (PhPtInRect(&itemRect, &Context->CursorPos))
        {
            //switch (PhpThemeColorMode)
            //{
            //case 0: // New colors
            //    {
            //        if (currentSelection == i)
            //        {
            //            SetTextColor(bufferDc, RGB(0xff, 0xff, 0xff));
            //            SetDCBrushColor(bufferDc, PhThemeWindowHighlightColor);
            //            FillRect(bufferDc, &itemRect, PhStockDcBrush);
            //        }
            //        else
            //        {
            //            SetTextColor(bufferDc, PhThemeWindowTextColor);
            //            SetDCBrushColor(bufferDc, PhThemeWindowBackgroundColor);
            //            FillRect(bufferDc, &itemRect, PhStockDcBrush);
            //        }
            //    }
            //    break;
            //case 1: // Old colors
            //SetTextColor(bufferDc, PhThemeWindowTextColor);
            SetDCBrushColor(bufferDc, PhThemeWindowHighlightColor);
            FillRect(bufferDc, &itemRect, dcBrush);

        }
        else
        {
            {
                SetDCBrushColor(bufferDc, PhThemeWindowBackgroundColor);
                FillRect(bufferDc, &itemRect, dcBrush);
            }
        }

        {
            if (TabCtrl_GetItem(WindowHandle, i, &tabItem))
            {
                DrawText(
                    bufferDc,
                    tabItem.pszText,
                    (UINT)PhCountStringZ(tabItem.pszText),
                    &itemRect,
                    DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX
                );
            }
        }
    }

    {
        TabCtrl_GetItemRect(WindowHandle, currentSelection, &itemRect);

        PhOffsetRect(&itemRect, 2, 2);
        itemRect.bottom += itemRect.bottom + 1 < headerBottom ? 1 : -1;
        itemRect.right += itemRect.right + 1 < clientRect->right;
        PhInflateRect(&itemRect, 1, 1);     // draw selected tab slightly bigger
        itemRect.bottom -= 1;
        SetDCBrushColor(bufferDc, PhPtInRect(&itemRect, &Context->CursorPos) ? PhThemeWindowHighlightColor : RGB(0x50, 0x50, 0x50));
        FillRect(bufferDc, &itemRect, dcBrush);

        if (TabCtrl_GetItem(WindowHandle, currentSelection, &tabItem))
        {
            DrawText(
                bufferDc,
                tabItem.pszText,
                (UINT)PhCountStringZ(tabItem.pszText),
                &itemRect,
                DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_HIDEPREFIX
            );
        }

    }
}

/**
 * Subclass window procedure for themed tab controls.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowTabControlWndSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_TAB_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);

            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
    case WM_THEMECHANGED:
        {
            context->WindowDpi = PhGetWindowDpi(WindowHandle);
        }
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_MOUSEMOVE:
        {
            TCHITTESTINFO hitTest;
            INT oldIndex;
            INT newIndex;
            RECT itemRect;
            LONG cxEdge = PhGetSystemMetrics(SM_CXEDGE, context->WindowDpi);
            LONG cyEdge = PhGetSystemMetrics(SM_CYEDGE, context->WindowDpi);

            if (!context->MouseActive)
            {
                TRACKMOUSEEVENT trackEvent =
                {
                    sizeof(TRACKMOUSEEVENT),
                    TME_LEAVE,
                    WindowHandle,
                    0
                };

                TrackMouseEvent(&trackEvent);
                context->MouseActive = TRUE;
            }

            hitTest.pt = context->CursorPos;
            oldIndex = TabCtrl_HitTest(WindowHandle, &hitTest);
            hitTest.pt.x = GET_X_LPARAM(lParam);
            hitTest.pt.y = GET_Y_LPARAM(lParam);
            newIndex = TabCtrl_HitTest(WindowHandle, &hitTest);
            context->CursorPos = hitTest.pt;

            if (oldIndex != newIndex)
            {
                if (oldIndex >= 0 && TabCtrl_GetItemRect(WindowHandle, oldIndex, &itemRect))
                {
                    PhInflateRect(&itemRect, cxEdge, cyEdge);
                    PhInvalidateRect(WindowHandle, &itemRect, FALSE);
                }

                if (newIndex >= 0 && TabCtrl_GetItemRect(WindowHandle, newIndex, &itemRect))
                {
                    PhInflateRect(&itemRect, cxEdge, cyEdge);
                    PhInvalidateRect(WindowHandle, &itemRect, FALSE);
                }
            }
        }
        break;
    case WM_MOUSELEAVE:
        {
            TCHITTESTINFO hitTest;
            INT oldIndex;
            RECT itemRect;

            hitTest.pt = context->CursorPos;
            oldIndex = TabCtrl_HitTest(WindowHandle, &hitTest);

            context->CursorPos.x = LONG_MIN;
            context->CursorPos.y = LONG_MIN;

            context->MouseActive = FALSE;

            if (oldIndex >= 0 && TabCtrl_GetItemRect(WindowHandle, oldIndex, &itemRect))
            {
                PhInflateRect(
                    &itemRect,
                    PhGetSystemMetrics(SM_CXEDGE, context->WindowDpi),
                    PhGetSystemMetrics(SM_CYEDGE, context->WindowDpi)
                    );
                PhInvalidateRect(WindowHandle, &itemRect, FALSE);
            }
        }
        break;
    case WM_PAINT:
        {
            PHP_THEME_TAB_PAINT_CONTEXT paintContext =
            {
                context,
                oldWndProc
            };

            context->Painted = TRUE;
            PhpThemePaintBufferedWindow(WindowHandle, PhpThemePaintTabControlCallback, &paintContext);
        }
        return 0;
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Returns whether a list box is painted by the theme instead of by the control.
 */
BOOLEAN PhpThemeListBoxIsCustomPainted(
    _In_ HWND WindowHandle
    )
{
    if (!PhEnableThemeSupport)
        return FALSE;

    // Owner-drawn list boxes are painted by their owner, and LBS_NODATA ones hold no text.
    return !(PhGetWindowStyle(WindowHandle) & (LBS_OWNERDRAWFIXED | LBS_OWNERDRAWVARIABLE | LBS_NODATA));
}

/**
 * Returns the index of the list box item under the cursor, or -1.
 */
INT PhpThemeListBoxHotItem(
    _In_ PPHP_THEME_WINDOW_STATUSBAR_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WNDPROC WindowProcedure
    )
{
    ULONG result;

    if (Context->CursorPos.x == LONG_MIN)
        return -1;

    result = (ULONG)CallWindowProc(WindowProcedure, WindowHandle, LB_ITEMFROMPOINT, 0, MAKELPARAM(Context->CursorPos.x, Context->CursorPos.y));

    // The high word is set when the point is outside the client area of the item.
    if (HIWORD(result))
        return -1;

    return LOWORD(result);
}

/**
 * Paints a list box with the theme's hover and selection colors, which the control would
 * otherwise draw with the system highlight color.
 */
VOID PhpThemeWindowRenderListBox(
    _In_ PPHP_THEME_WINDOW_STATUSBAR_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WNDPROC WindowProcedure,
    _In_ HDC Hdc,
    _In_ PRECT ClientRect
    )
{
    ULONG style = PhGetWindowStyle(WindowHandle);
    BOOLEAN multiColumn = !!(style & LBS_MULTICOLUMN);
    BOOLEAN multiSelect = !!(style & (LBS_MULTIPLESEL | LBS_EXTENDEDSEL));
    BOOLEAN focused;
    BOOLEAN enabled;
    HBRUSH backgroundBrush;
    HFONT oldFont;
    ULONG textFlags;
    LONG textPadding;
    INT count;
    INT caretIndex;
    INT hotIndex;

    // The drop-down list never takes the focus; its combo box does.
    focused = (Context->Flags & PHP_THEME_LISTBOX_FLAG_COMBO) || GetFocus() == WindowHandle;
    enabled = !!IsWindowEnabled(WindowHandle);

    if (!(backgroundBrush = (HBRUSH)SendMessage(GetParent(WindowHandle), WM_CTLCOLORLISTBOX, (WPARAM)Hdc, (LPARAM)WindowHandle)))
        backgroundBrush = PhThemeWindowBackgroundBrush;

    FillRect(Hdc, ClientRect, backgroundBrush);
    SetBkMode(Hdc, TRANSPARENT);
    oldFont = SelectFont(Hdc, GetWindowFont(WindowHandle));

    textFlags = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX;

    if (style & LBS_USETABSTOPS)
        textFlags |= DT_EXPANDTABS;

    textPadding = Context->TextPadding;
    count = (INT)CallWindowProc(WindowProcedure, WindowHandle, LB_GETCOUNT, 0, 0);
    caretIndex = (INT)CallWindowProc(WindowProcedure, WindowHandle, LB_GETCARETINDEX, 0, 0);
    hotIndex = PhpThemeListBoxHotItem(Context, WindowHandle, WindowProcedure);

    for (INT i = (INT)CallWindowProc(WindowProcedure, WindowHandle, LB_GETTOPINDEX, 0, 0); i >= 0 && i < count; i++)
    {
        RECT itemRect;
        BOOLEAN selected;
        BOOLEAN hot;
        COLORREF fillColor;
        BOOLEAN fill = TRUE;
        INT textLength;
        WCHAR textBuffer[0x100];
        PWSTR text;

        if (CallWindowProc(WindowProcedure, WindowHandle, LB_GETITEMRECT, i, (LPARAM)&itemRect) == LB_ERR)
            break;
        if (itemRect.left >= ClientRect->right)
            break;
        if (itemRect.top >= ClientRect->bottom)
        {
            if (!multiColumn)
                break;
            continue;
        }
        if (!RectVisible(Hdc, &itemRect))
            continue;

        selected = CallWindowProc(WindowProcedure, WindowHandle, LB_GETSEL, i, 0) > 0;
        hot = enabled && i == hotIndex;

        // Same states and colors as the themed tree and list view items.
        if (selected && hot)
            fillColor = PhMakeColorBrighter(PhThemeWindowHighlightColor, 8);
        else if (selected && focused)
            fillColor = PhThemeWindowHighlightColor;
        else if (selected)
            fillColor = PhMakeColorBrighter(PhThemeWindowBackground2Color, 16);
        else if (hot)
            fillColor = PhMakeColorBrighter(PhThemeWindowBackground2Color, 8);
        else
            fill = FALSE;

        if (fill)
            PhpThemeFillRect(Hdc, &itemRect, fillColor);

        // Multiple selection moves the caret independently of the selection, so show it.
        if (multiSelect && focused && i == caretIndex)
            PhpThemeFrameRect(Hdc, &itemRect, PhThemeWindowBorderColor);

        textLength = (INT)CallWindowProc(WindowProcedure, WindowHandle, LB_GETTEXTLEN, i, 0);

        if (textLength <= 0)
            continue;

        if ((ULONG)textLength < RTL_NUMBER_OF(textBuffer))
            text = textBuffer;
        else
            text = PhAllocate((textLength + 1) * sizeof(WCHAR));

        textLength = (INT)CallWindowProc(WindowProcedure, WindowHandle, LB_GETTEXT, i, (LPARAM)text);

        if (textLength > 0)
        {
            RECT textRect = itemRect;
            COLORREF textColor;

            if (enabled)
                textColor = PhThemeWindowTextColor;
            else
                textColor = PhThemeWindowDisabledTextColor;

            textRect.left += textPadding;
            textRect.right -= textPadding;
            SetTextColor(Hdc, textColor);
            DrawText(Hdc, text, textLength, &textRect, textFlags);
        }

        if (text != textBuffer)
            PhFree(text);
    }

    if (oldFont)
        SelectFont(Hdc, oldFont);
}

/**
 * Passes a message to the list box with its own drawing turned off, then repaints it. The
 * list box draws selection and focus changes straight to the screen in the system
 * highlight color instead of through WM_PAINT.
 */
LRESULT PhpThemeListBoxCallWithoutDrawing(
    _In_ PPHP_THEME_WINDOW_STATUSBAR_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WNDPROC WindowProcedure,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LRESULT result;

    if (Context->Flags & PHP_THEME_LISTBOX_FLAG_REDRAW_OFF)
        return CallWindowProc(WindowProcedure, WindowHandle, uMsg, wParam, lParam);

    CallWindowProc(WindowProcedure, WindowHandle, WM_SETREDRAW, FALSE, 0);
    result = CallWindowProc(WindowProcedure, WindowHandle, uMsg, wParam, lParam);

    // The message can destroy the window, such as a click that closes a drop-down.
    if (!IsWindow(WindowHandle))
        return result;

    CallWindowProc(WindowProcedure, WindowHandle, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(WindowHandle, NULL, FALSE);

    return result;
}

/**
 * Subclass window procedure for themed list boxes.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowListBoxControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_STATUSBAR_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeDestroyListBoxContext(WindowHandle, context);
        }
        break;
    case WM_SETREDRAW:
        {
            if (wParam)
                context->Flags &= ~PHP_THEME_LISTBOX_FLAG_REDRAW_OFF;
            else
                context->Flags |= PHP_THEME_LISTBOX_FLAG_REDRAW_OFF;
        }
        break;
    case WM_ERASEBKGND:
        {
            if (PhpThemeListBoxIsCustomPainted(WindowHandle))
                return TRUE;
        }
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT paintStruct;
            RECT clientRect;
            HDC hdc;
            HDC bufferDc;
            PH_BUFFERED_PAINT paintBuffer;

            if (!PhpThemeListBoxIsCustomPainted(WindowHandle))
                break;

            if (!(hdc = BeginPaint(WindowHandle, &paintStruct)))
                return 0;

            if (PhGetClientRect(WindowHandle, &clientRect))
            {
                if (PhBeginBufferedPaint(hdc, &paintStruct.rcPaint, PHBF_TOPDOWNDIB, NULL, &paintBuffer, &bufferDc))
                {
                    PhpThemeWindowRenderListBox(context, WindowHandle, oldWndProc, bufferDc, &clientRect);
                    PhEndBufferedPaint(&paintBuffer, TRUE);
                }
                else
                {
                    PhpThemeWindowRenderListBox(context, WindowHandle, oldWndProc, hdc, &clientRect);
                }
            }

            EndPaint(WindowHandle, &paintStruct);
        }
        return 0;
    case WM_MOUSEMOVE:
        {
            INT oldHotIndex;
            INT newHotIndex;

            if (!PhpThemeListBoxIsCustomPainted(WindowHandle))
                break;

            if (!context->MouseActive)
            {
                TRACKMOUSEEVENT trackEvent = { sizeof(TRACKMOUSEEVENT), TME_LEAVE, WindowHandle, 0 };

                TrackMouseEvent(&trackEvent);
                context->MouseActive = TRUE;
            }

            oldHotIndex = PhpThemeListBoxHotItem(context, WindowHandle, oldWndProc);
            context->CursorPos.x = GET_X_LPARAM(lParam);
            context->CursorPos.y = GET_Y_LPARAM(lParam);
            newHotIndex = PhpThemeListBoxHotItem(context, WindowHandle, oldWndProc);

            // A captured move is a drag selection, which the list box draws itself.
            if (GetCapture() == WindowHandle)
                return PhpThemeListBoxCallWithoutDrawing(context, WindowHandle, oldWndProc, uMsg, wParam, lParam);

            if (oldHotIndex != newHotIndex)
            {
                RECT itemRect;

                if (oldHotIndex >= 0 && CallWindowProc(oldWndProc, WindowHandle, LB_GETITEMRECT, oldHotIndex, (LPARAM)&itemRect) != LB_ERR)
                    InvalidateRect(WindowHandle, &itemRect, FALSE);
                if (newHotIndex >= 0 && CallWindowProc(oldWndProc, WindowHandle, LB_GETITEMRECT, newHotIndex, (LPARAM)&itemRect) != LB_ERR)
                    InvalidateRect(WindowHandle, &itemRect, FALSE);
            }
        }
        break;
    case WM_MOUSELEAVE:
        {
            context->MouseActive = FALSE;
            context->CursorPos.x = LONG_MIN;
            context->CursorPos.y = LONG_MIN;

            if (PhpThemeListBoxIsCustomPainted(WindowHandle))
                InvalidateRect(WindowHandle, NULL, FALSE);
        }
        break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_LBUTTONDBLCLK:
    case WM_KEYDOWN:
    case WM_CHAR:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
    case WM_TIMER:
    case WM_CAPTURECHANGED:
    case LB_SETSEL:
    case LB_SETCURSEL:
    case LB_SELITEMRANGE:
    case LB_SELITEMRANGEEX:
    case LB_SETCARETINDEX:
    case LB_SELECTSTRING:
        {
            if (PhpThemeListBoxIsCustomPainted(WindowHandle))
                return PhpThemeListBoxCallWithoutDrawing(context, WindowHandle, oldWndProc, uMsg, wParam, lParam);
        }
        break;
    //case WM_MOUSEMOVE:
    //case WM_NCMOUSEMOVE:
    //    {
    //        POINT windowPoint;
    //        RECT windowRect;
    //
    //        GetCursorPos(&windowPoint);
    //        GetWindowRect(WindowHandle, &windowRect);
    //        context->Hot = PhPtInRect(&windowRect, windowPoint);
    //
    //        if (!context->HotTrack)
    //        {
    //            TRACKMOUSEEVENT trackMouseEvent;
    //            trackMouseEvent.cbSize = sizeof(TRACKMOUSEEVENT);
    //            trackMouseEvent.dwFlags = TME_LEAVE;
    //            trackMouseEvent.hwndTrack = WindowHandle;
    //            trackMouseEvent.dwHoverTime = 0;
    //
    //            context->HotTrack = TRUE;
    //
    //            TrackMouseEvent(&trackMouseEvent);
    //        }
    //
    //        RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
    //    }
    //    break;
    //case WM_MOUSELEAVE:
    //case WM_NCMOUSELEAVE:
    //    {
    //        POINT windowPoint;
    //        RECT windowRect;
    //
    //        context->HotTrack = FALSE;
    //
    //        GetCursorPos(&windowPoint);
    //        GetWindowRect(WindowHandle, &windowRect);
    //        context->Hot = PhPtInRect(&windowRect, windowPoint);
    //
    //        RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
    //    }
    //    break;
    //case WM_CAPTURECHANGED:
    //    {
    //        POINT windowPoint;
    //        RECT windowRect;
    //
    //        GetCursorPos(&windowPoint);
    //        GetWindowRect(WindowHandle, &windowRect);
    //        context->Hot = PhPtInRect(&windowRect, windowPoint);
    //
    //        RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
    //    }
    //    break;
    case WM_NCCALCSIZE:
        {
            LPNCCALCSIZE_PARAMS ncCalcSize = (NCCALCSIZE_PARAMS*)lParam;

            CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);

            PhInflateRect(&ncCalcSize->rgrc[0], 1, 1);
        }
        return 0;
    case WM_NCPAINT:
        {
            HDC hdc;
            ULONG flags;
            RECT clientRect;
            RECT windowRect;
            HRGN updateRegion;
            LONG dpiValue = context->WindowDpi;
            // WM_NCCALCSIZE above returns 1px of the default edge to the client
            // area, so the remaining non-client band is one pixel narrower than
            // SM_CXEDGE/SM_CYEDGE. Use the same band width everywhere below.
            INT cxEdge = PhGetSystemMetrics(SM_CXEDGE, dpiValue);
            INT cyEdge = PhGetSystemMetrics(SM_CYEDGE, dpiValue);

            updateRegion = (HRGN)wParam;

            if (!PhGetWindowRect(WindowHandle, &windowRect))
                break;

            // draw the scrollbar without the border. DefWindowProc doesn't take
            // ownership of the region, so reuse a cached one instead of allocating
            // a new region on every non-client paint. (dmex)
            {
                HRGN rectregion = PhGetScratchRegion(&context->NcPaintRegion);

                if (rectregion)
                {
                    SetRectRgn(
                        rectregion,
                        windowRect.left + cxEdge,
                        windowRect.top + cyEdge,
                        windowRect.right - cxEdge,
                        windowRect.bottom - cyEdge
                        );

                    if (updateRegion != HRGN_FULL)
                        CombineRgn(rectregion, rectregion, updateRegion, RGN_AND);
                    DefWindowProc(WindowHandle, WM_NCPAINT, (WPARAM)rectregion, 0);
                }
            }

            if (updateRegion == HRGN_FULL)
                updateRegion = NULL;

            flags = DCX_WINDOW | DCX_CACHE | DCX_USESTYLE;

            if (updateRegion)
                flags |= DCX_INTERSECTRGN | DCX_NODELETERGN;

            if (hdc = GetDCEx(WindowHandle, updateRegion, flags))
            {
                PhOffsetRect(&windowRect, -windowRect.left, -windowRect.top);
                clientRect = windowRect;
                clientRect.left += cxEdge;
                clientRect.top += cyEdge;
                clientRect.right -= cxEdge;
                clientRect.bottom -= cyEdge;

                {
                    SCROLLBARINFO scrollInfo = { sizeof(SCROLLBARINFO) };

                    if (GetScrollBarInfo(WindowHandle, OBJID_VSCROLL, &scrollInfo))
                    {
                        if ((scrollInfo.rgstate[0] & STATE_SYSTEM_INVISIBLE) == 0)
                        {
                            clientRect.right -= PhGetSystemMetrics(SM_CXVSCROLL, dpiValue);
                        }
                    }
                }

                ExcludeClipRect(hdc, clientRect.left, clientRect.top, clientRect.right, clientRect.bottom);

                if (context->Flags & PHP_THEME_STATUSBAR_FLAG_HOT)
                {
                    SetDCBrushColor(hdc, PhThemeWindowHighlightColor);
                    FrameRect(hdc, &windowRect, PhStockDcBrush);
                }
                else
                {
                    PhpThemeFrameRect(hdc, &windowRect, PhThemeWindowEditNormalBorderColor);
                }

                PhReleaseDC(WindowHandle, hdc);
                return TRUE;
            }
        }
        break;
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
    case WM_THEMECHANGED:
        {
            context->WindowDpi = PhGetWindowDpi(WindowHandle);
            context->TextPadding = PhScaleToDisplay(2, context->WindowDpi);
        }
        break;
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Draws the non-client border of a control with the window theme.
 *
 * \param WindowHandle A handle to the control.
 * \param UpdateRegion An optional update region, as passed to WM_NCPAINT.
 * \return TRUE if the border was drawn, or FALSE if the control has no border.
 */
BOOLEAN NTAPI PhThemeWindowDrawControlBorder(
    _In_ HWND WindowHandle,
    _In_opt_ HRGN UpdateRegion
    )
{
    ULONG style;
    ULONG exStyle;
    LONG dpiValue;
    LONG borderX = 0;
    LONG borderY = 0;
    RECT windowRect;
    RECT innerRect;
    ULONG flags;
    HDC hdc;

    style = PhGetWindowStyle(WindowHandle);
    exStyle = PhGetWindowStyleEx(WindowHandle);
    dpiValue = PhGetWindowDpi(WindowHandle);

    if (style & WS_BORDER)
    {
        borderX += PhGetSystemMetrics(SM_CXBORDER, dpiValue);
        borderY += PhGetSystemMetrics(SM_CYBORDER, dpiValue);
    }

    if (exStyle & WS_EX_CLIENTEDGE)
    {
        borderX += PhGetSystemMetrics(SM_CXEDGE, dpiValue);
        borderY += PhGetSystemMetrics(SM_CYEDGE, dpiValue);
    }

    if (!borderX && !borderY)
        return FALSE;
    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return FALSE;

    PhOffsetRect(&windowRect, -windowRect.left, -windowRect.top);
    innerRect = windowRect;
    innerRect.left += borderX;
    innerRect.top += borderY;
    innerRect.right -= borderX;
    innerRect.bottom -= borderY;

    if (UpdateRegion == HRGN_FULL)
        UpdateRegion = NULL;

    flags = DCX_WINDOW | DCX_CACHE | DCX_USESTYLE;

    if (UpdateRegion)
        flags |= DCX_INTERSECTRGN | DCX_NODELETERGN;

    if (!(hdc = GetDCEx(WindowHandle, UpdateRegion, flags)))
        return FALSE;

    ExcludeClipRect(hdc, innerRect.left, innerRect.top, innerRect.right, innerRect.bottom);
    FillRect(hdc, &windowRect, PhThemeWindowBackgroundBrush);
    PhpThemeFrameRect(hdc, &windowRect, PhThemeWindowEditNormalBorderColor);

    ReleaseDC(WindowHandle, hdc);
    return TRUE;
}

/**
 * Subclass window procedure for themed list views.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowListViewControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_LISTVIEW_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        PhpThemeDestroyControlContext(WindowHandle, oldWndProc, LONG_MAX, context, NULL);
        break;
    case WM_DPICHANGED:
    case WM_DPICHANGED_AFTERPARENT:
        context->WindowDpi = PhGetWindowDpi(WindowHandle);
        PhpThemeUpdateListViewGroupMetrics(&context->GroupMetrics, context->WindowDpi);
        break;
    case WM_NCPAINT:
        {
            LRESULT result;

            // The default handler paints the scrollbars; the border band is repainted over it.
            result = CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);

            if (PhEnableThemeSupport)
                PhThemeWindowDrawControlBorder(WindowHandle, (HRGN)wParam);

            return result;
        }
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Draws a combo box using the window theme.
 *
 * \param Context The combo box context.
 * \param WindowHandle A handle to the combo box.
 * \param bufferDc A handle to the device context.
 * \param clientRect The client rectangle.
 * \param WindowProcedure The original window procedure.
 */
VOID ThemeWindowRenderComboBox(
    _In_ PPHP_THEME_WINDOW_COMBO_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC bufferDc,
    _In_ PRECT clientRect,
    _In_ WNDPROC WindowProcedure
    )
{
    RECT bufferRect =
    {
        0, 0,
       clientRect->right - clientRect->left,
       clientRect->bottom - clientRect->top
    };
    ULONG windowStyle = PhGetWindowStyle(WindowHandle);
    HFONT fontHandle;
    HFONT oldFont;
    //BOOLEAN isFocused = GetFocus() == WindowHandle;

    SetBkMode(bufferDc, TRANSPARENT);
    fontHandle = (HFONT)CallWindowProc(WindowProcedure, WindowHandle, WM_GETFONT, 0, 0);
    oldFont = SelectFont(bufferDc, fontHandle ? fontHandle : PhGetStockObject(DEFAULT_GUI_FONT));
    PhpThemeFillRect(bufferDc, clientRect, PhThemeWindowBackground2Color);

    if (PhPtInRect(clientRect, &Context->CursorPos))
    {
        SetDCBrushColor(bufferDc, PhThemeWindowBorderColor);
    }
    else
    {
        SetDCBrushColor(bufferDc, PhThemeWindowEditNormalBorderColor);
    }

    SetTextColor(bufferDc, PhThemeWindowTextColor);
    FrameRect(bufferDc, clientRect, PhStockDcBrush);

    if (Context->ThemeHandle)
    {
        COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

        // The theme part size of CP_DROPDOWNBUTTONRIGHT is only the image border (a few pixels),
        // which clips the glyph against the frame. Draw into the native button rectangle instead.
        if (CallWindowProc(WindowProcedure, WindowHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)&info))
            bufferRect.left = info.rcButton.left;
        else
            bufferRect.left = clientRect->right - PhGetSystemMetrics(SM_CXVSCROLL, Context->WindowDpi);

        PhDrawThemeBackground(
            Context->ThemeHandle,
            bufferDc,
            CP_DROPDOWNBUTTONRIGHT,
            CBXSR_DISABLED,
            &bufferRect,
            NULL
            );

        bufferRect.left = 0;
    }
    else
    {
        DrawFrameControl(bufferDc, &bufferRect, DFC_SCROLL, DFCS_SCROLLDOWN);
    }

    if ((windowStyle & CBS_DROPDOWNLIST) == CBS_DROPDOWNLIST)
    {
        INT index = ComboBox_GetCurSel(WindowHandle);

        if (index == CB_ERR)
            goto CleanupExit;

        INT length = ComboBox_GetLBTextLen(WindowHandle, index);

        if (length == CB_ERR)
            goto CleanupExit;

        if (length < MAX_PATH)
        {
            WCHAR comboText[MAX_PATH] = L"";

            if (ComboBox_GetLBText(WindowHandle, index, comboText) == CB_ERR)
                goto CleanupExit;

            bufferRect.left += 5;
            bufferRect.right -= 15; // info.rcItem.right
            DrawText(
                bufferDc,
                comboText,
                (UINT)PhCountStringZ(comboText),
                &bufferRect,
                DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS
                );
        }
    }

CleanupExit:
    if (oldFont)
        SelectFont(bufferDc, oldFont);
}

/**
 * Excludes the edit area of an editable combo box from the clipping region.
 *
 * \param Context The combo box context.
 * \param WindowHandle A handle to the combo box.
 * \param Hdc A handle to the device context.
 * \param clientRect The client rectangle.
 * \param WindowProcedure The original window procedure.
 */
VOID ThemeWindowComboBoxExcludeRect(
    _In_ PPHP_THEME_WINDOW_COMBO_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT clientRect,
    _In_ WNDPROC WindowProcedure
    )
{
    ULONG windowStyle = PhGetWindowStyle(WindowHandle);

    if ((windowStyle & CBS_DROPDOWNLIST) != CBS_DROPDOWNLIST || (windowStyle & CBS_DROPDOWN) != CBS_DROPDOWN)
    {
        COMBOBOXINFO info = { sizeof(COMBOBOXINFO) };

        if (CallWindowProc(WindowProcedure, WindowHandle, CB_GETCOMBOBOXINFO, 0, (LPARAM)&info))
        {
            //INT borderSize = 0;
            //if (Context->ThemeHandle)
            //{
            //    if (PhGetThemeInt(Context->ThemeHandle, 0, 0, TMT_BORDERSIZE, &borderSize))
            //    {
            //        borderSize = borderSize * 2;
            //    }
            //}

            ExcludeClipRect(
                Hdc,
                info.rcItem.left,
                info.rcItem.top,
                info.rcItem.right,
                info.rcItem.bottom
                );
        }
    }
}

/**
 * Subclass window procedure for themed combo boxes.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowComboBoxControlSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_COMBO_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    oldWndProc = context->DefaultWindowProc;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);

            if (context->ThemeHandle)
            {
                PhCloseThemeData(context->ThemeHandle);
            }

            PhFree(context);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
    case WM_THEMECHANGED:
        {
            if (context->ThemeHandle)
            {
                PhCloseThemeData(context->ThemeHandle);
                context->ThemeHandle = NULL;
            }

            context->WindowDpi = PhGetWindowDpi(WindowHandle);
            context->ThemeHandle = PhOpenThemeData(WindowHandle, VSCLASS_COMBOBOX, context->WindowDpi);
        }
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_MOUSEMOVE:
        {
            BOOLEAN wasHot;
            RECT clientRect;

            if (!context->MouseActive)
            {
                TRACKMOUSEEVENT trackEvent =
                {
                    sizeof(TRACKMOUSEEVENT),
                    TME_LEAVE,
                    WindowHandle,
                    0
                };

                TrackMouseEvent(&trackEvent);
                context->MouseActive = TRUE;
            }

            PhGetClientRect(WindowHandle, &clientRect);
            wasHot = PhPtInRect(&clientRect, &context->CursorPos);
            context->CursorPos.x = GET_X_LPARAM(lParam);
            context->CursorPos.y = GET_Y_LPARAM(lParam);

            if (wasHot != PhPtInRect(&clientRect, &context->CursorPos))
                PhInvalidateRect(WindowHandle, NULL, FALSE);
        }
        break;
    case WM_MOUSELEAVE:
        {
            BOOLEAN wasHot;
            RECT clientRect;

            PhGetClientRect(WindowHandle, &clientRect);
            wasHot = PhPtInRect(&clientRect, &context->CursorPos);
            context->CursorPos.x = LONG_MIN;
            context->CursorPos.y = LONG_MIN;
            context->MouseActive = FALSE;

            if (wasHot)
                PhInvalidateRect(WindowHandle, NULL, FALSE);
        }
        break;
    case WM_PAINT:
        {
            PHP_THEME_COMBO_PAINT_CONTEXT paintContext =
            {
                context,
                oldWndProc
            };

            context->Painted = TRUE;
            PhpThemePaintBufferedWindow(WindowHandle, PhpThemePaintComboBoxCallback, &paintContext);
        }
        return 0;
    }

    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Subclass window procedure for themed ACL editor windows.
 *
 * \param WindowHandle A handle to the window.
 * \param uMsg The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhpThemeWindowACLUISubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )  
{
    WNDPROC oldWndProc;

    if (!(oldWndProc = PhGetWindowContext(WindowHandle, LONG_MAX)))
        return FALSE;

    switch (uMsg)
    {
    case WM_VSCROLL:
    case WM_HSCROLL:
    case WM_MOUSEWHEEL:
    case WM_MOUSEHWHEEL:
        PhInvalidateRect(WindowHandle, NULL, FALSE);
        break;
    case WM_NOTIFY:
        {
            LPNMHDR data = (LPNMHDR)lParam;

            if (data->code == NM_CUSTOMDRAW)
            {
                LPNMCUSTOMDRAW customDraw = (LPNMCUSTOMDRAW)lParam;
                WCHAR className[MAX_PATH];

                if (customDraw->dwDrawStage == CDDS_PREPAINT && !(customDraw->uItemState & CDIS_FOCUS))
                {
                    if (
                        NT_SUCCESS(PhGetClassName(customDraw->hdr.hwndFrom, className, RTL_NUMBER_OF(className), NULL)) &&
                        PhEqualStringZ(className, WC_BUTTON, FALSE)
                        )
                    {
                        HDC hdc = GetDC(WindowHandle);
                        RECT rectControl = customDraw->rc;
                        PhInflateRect(&rectControl, 2, 2);
                        MapWindowRect(customDraw->hdr.hwndFrom, WindowHandle, &rectControl);
                        FillRect(hdc, &rectControl, PhThemeWindowBackgroundBrush);   // fix the annoying white border left by the previous active control
                        PhReleaseDC(WindowHandle, hdc);
                    }
                }
            }
        }
        break;
    case WM_NCDESTROY:
        {
            PhpThemeRestoreSubclassWindowProcedure(WindowHandle, oldWndProc, LONG_MAX);
        }
        break;
    case WM_ERASEBKGND:
        {
            HDC hdc = (HDC)wParam;
            RECT clientRect;

            if (GetClipBox(hdc, &clientRect) <= NULLREGION)
                return TRUE;

            FillRect(hdc, &clientRect, PhThemeWindowBackgroundBrush);
        }
        return TRUE;
    case WM_CTLCOLORSTATIC:
        {
            HDC hdc = (HDC)wParam;

            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, PhThemeWindowTextColor);
            return (INT_PTR)PhThemeWindowBackgroundBrush;
        }
    }
    return CallWindowProc(oldWndProc, WindowHandle, uMsg, wParam, lParam);
}

/**
 * Draws the border of a control.
 *
 * \param Hdc A handle to the device context.
 * \param Rect The control rectangle.
 * \param Focused TRUE if the control has the focus, otherwise FALSE.
 * \param Hot TRUE if the mouse is over the control, otherwise FALSE.
 */
VOID PhTheme_PaintControlBorder(
    _In_ HDC Hdc,
    _In_ PRECT Rect,
    _In_ BOOLEAN Focused,
    _In_ BOOLEAN Hot
    )
{
    COLORREF outerColor;
    //COLORREF innerColor;

    if (Focused && !PhEnableThemeSupport)
    {
        outerColor = PhThemeWindowFocusBorderColor;
        //innerColor = PhThemeWindowEditHotBorderColor;
    }
    else if (Focused || Hot)
    {
        outerColor = PhThemeWindowEditHotBorderColor;
        //innerColor = PhThemeWindowEditNormalBorderColor;
    }
    else
    {
        outerColor = PhEnableThemeSupport ? PhThemeWindowEditNormalBorderColor : GetSysColor(COLOR_WINDOWFRAME);
        //innerColor = PhThemeWindowEditNormalBorderColor;
    }

    // Fill the entire non-client band first so no ring of stale pixels survives
    // between the frame lines. The caller excludes the client area from the clip,
    // so this cannot bleed into client pixels.
    //FillRect(Hdc, Rect, PhThemeWindowBackgroundBrush);

    // Draw outer border (1px)
    SetDCBrushColor(Hdc, outerColor);
    FrameRect(Hdc, Rect, PhStockDcBrush);

    // Draw inner border (1px) if space remains. The inner line sits directly
    // inside the outer line so both fit within the reserved WS_EX_CLIENTEDGE band.
    RECT rcInner = *Rect;
    PhInflateRect(&rcInner, -1, -1);
    //if (rcInner.right > rcInner.left && rcInner.bottom > rcInner.top)
    //{
        SetDCBrushColor(Hdc, PhEnableThemeSupport ? PHP_THEME_WINDOW_EDIT_COLOR : GetSysColor(COLOR_WINDOW));
        FrameRect(Hdc, &rcInner, PhStockDcBrush);
    //}
}

/**
 * Updates the cached state and metrics of a themed edit control.
 *
 * \param Context The edit control context.
 * \param WindowHandle A handle to the edit control.
 */
VOID PhpThemeWindowEditThemeChanged(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle
    )
{
    ULONG style;

    style = PhGetWindowStyle(WindowHandle);

    Context->ReadOnly = !!(style & ES_READONLY);
    Context->Multiline = !!(style & ES_MULTILINE);
    Context->WindowFocus = GetFocus() == WindowHandle;

    Context->WindowBrush = PhStockDcBrush;
    Context->FrameBrush = PhStockDcBrush;
    // Match the non-client band actually reserved by WS_EX_CLIENTEDGE so the
    // painted frame and the client exclusion stay in sync across DPI changes.
    Context->BorderSize = PhGetSystemMetrics(SM_CXEDGE, Context->WindowDpi);
}

/**
 * Redraws the frame of an edit control.
 *
 * \param WindowHandle A handle to the edit control.
 */
VOID PhpThemeWindowEditRedrawFrame(
    _In_ HWND WindowHandle
    )
{
    RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
}

/**
 * Ensures that an edit control has the WS_EX_CLIENTEDGE style.
 *
 * \param Context The edit control context.
 * \param WindowHandle A handle to the edit control.
 */
VOID PhpThemeWindowEditUpdateFrameStyle(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle
    )
{
    PhSetWindowExStyle(WindowHandle, WS_EX_CLIENTEDGE, WS_EX_CLIENTEDGE);
}

/**
 * Excludes the client area of an edit control from the clipping region.
 *
 * \param Context The edit control context.
 * \param WindowHandle A handle to the edit control.
 * \param Hdc A handle to the window device context.
 * \param WindowRect The window rectangle, relative to the window.
 * \param ScreenWindowRect The window rectangle, in screen coordinates.
 */
VOID PhpThemeWindowEditExcludeClient(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_ PRECT WindowRect,
    _In_ PRECT ScreenWindowRect
    )
{
    ExcludeClipRect(
        Hdc,
        WindowRect->left + Context->BorderSize,
        WindowRect->top + Context->BorderSize,
        WindowRect->right - Context->BorderSize,
        WindowRect->bottom - Context->BorderSize
        );

    if (Context->Multiline)
    {
        ULONG style;

        style = PhGetWindowStyle(WindowHandle);

        if (style & WS_VSCROLL)
        {
            SCROLLBARINFO scrollInfo = { sizeof(SCROLLBARINFO) };

            if (GetScrollBarInfo(WindowHandle, OBJID_VSCROLL, &scrollInfo) &&
                (scrollInfo.rgstate[0] & STATE_SYSTEM_INVISIBLE) == 0)
            {
                RECT scrollBarRect = scrollInfo.rcScrollBar;

                PhOffsetRect(&scrollBarRect, -ScreenWindowRect->left, -ScreenWindowRect->top);
                ExcludeClipRect(Hdc, scrollBarRect.left, scrollBarRect.top, scrollBarRect.right, scrollBarRect.bottom);
            }
        }

        if (style & WS_HSCROLL)
        {
            SCROLLBARINFO scrollInfo = { sizeof(SCROLLBARINFO) };

            if (GetScrollBarInfo(WindowHandle, OBJID_HSCROLL, &scrollInfo) &&
                (scrollInfo.rgstate[0] & STATE_SYSTEM_INVISIBLE) == 0)
            {
                RECT scrollBarRect = scrollInfo.rcScrollBar;

                PhOffsetRect(&scrollBarRect, -ScreenWindowRect->left, -ScreenWindowRect->top);
                ExcludeClipRect(Hdc, scrollBarRect.left, scrollBarRect.top, scrollBarRect.right, scrollBarRect.bottom);
            }
        }
    }
}

/**
 * Lets the original window procedure paint the non-client area inside the themed border, such as scroll bars.
 *
 * \param Context The edit control context.
 * \param WindowHandle A handle to the edit control.
 * \param DefaultWindowProc The original window procedure.
 * \param wParam The update region, as passed to WM_NCPAINT.
 */
VOID PhpThemeWindowEditPaintNativeFrame(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WNDPROC DefaultWindowProc,
    _In_ WPARAM wParam
    )
{
    RECT windowRect;
    HRGN updateRegion;
    HRGN nativeRegion;

    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return;

    PhInflateRect(&windowRect, -Context->BorderSize, -Context->BorderSize);

    if (windowRect.right <= windowRect.left || windowRect.bottom <= windowRect.top)
        return;

    // CallWindowProc doesn't take ownership of the region, so reuse a cached one
    // instead of allocating a new region on every non-client paint. (dmex)
    if (nativeRegion = PhGetScratchRegion(&Context->NcPaintRegion))
    {
        SetRectRgn(
            nativeRegion,
            windowRect.left,
            windowRect.top,
            windowRect.right,
            windowRect.bottom
            );

        updateRegion = (HRGN)wParam;

        if (updateRegion && updateRegion != HRGN_FULL)
        {
            CombineRgn(nativeRegion, nativeRegion, updateRegion, RGN_AND);
        }

        CallWindowProc(DefaultWindowProc, WindowHandle, WM_NCPAINT, (WPARAM)nativeRegion, 0);
    }
}

/**
 * Draws the themed border of an edit control.
 *
 * \param Context The edit control context.
 * \param WindowHandle A handle to the edit control.
 * \param wParam The update region, as passed to WM_NCPAINT.
 * \return TRUE if the border was drawn, otherwise FALSE.
 */
BOOLEAN PhpThemeWindowEditPaintFrame(
    _In_ PPHP_THEME_WINDOW_EDIT_CONTEXT Context,
    _In_ HWND WindowHandle,
    _In_ WPARAM wParam
    )
{
    RECT windowRect;
    LONG width;
    LONG height;
    HDC hdc;
    HRGN updateRegion;
    ULONG flags;
    RECT windowRectScreen;

    // Only paint when matching non-client space was reserved (WS_EX_CLIENTEDGE);
    // otherwise the frame lands on client pixels and WM_PAINT overdraws it.
    ///if (!Context->DrawCustomBorder)
    //    return FALSE;

    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return TRUE;

    windowRectScreen = windowRect;
    width = windowRect.right - windowRect.left;
    height = windowRect.bottom - windowRect.top;

    if (PhRectEmpty(&windowRect))
        return TRUE;

    updateRegion = (HRGN)wParam;

    if (updateRegion != HRGN_FULL && updateRegion != NULL)
    {
        if (!RectInRegion(updateRegion, &windowRectScreen))
            return FALSE;   // frame area isn't dirty at all — skip GetDCEx entirely
    }

    if (updateRegion == HRGN_FULL)
        updateRegion = NULL;

    flags = DCX_WINDOW | DCX_CACHE | DCX_USESTYLE;

    if (updateRegion)
        flags |= DCX_INTERSECTRGN | DCX_NODELETERGN;

    if (hdc = GetDCEx(WindowHandle, updateRegion, flags))
    {
        PhOffsetRect(&windowRect, -windowRect.left, -windowRect.top);

        PhpThemeWindowEditExcludeClient(Context, WindowHandle, hdc, &windowRect, &windowRectScreen);
        // Borderless edits get no frame; bordered edits retain hover/focus highlighting. (dmex)
        if (Context->NoBorder)
        {
            HWND parentHandle;
            HBRUSH brush = NULL;

            // The frame band of a borderless edit has to blend into whatever the parent
            // paints behind the control, so ask the parent for the same brush the client
            // area erases with instead of assuming the window background. (dmex)
            if (parentHandle = GetParent(WindowHandle))
            {
                brush = (HBRUSH)SendMessage(
                    parentHandle,
                    (Context->ReadOnly || !IsWindowEnabled(WindowHandle)) ? WM_CTLCOLORSTATIC : WM_CTLCOLOREDIT,
                    (WPARAM)hdc,
                    (LPARAM)WindowHandle
                    );
            }

            FillRect(hdc, &windowRect, brush ? brush : PhThemeWindowBackgroundBrush);
        }
        else
            PhTheme_PaintControlBorder(hdc, &windowRect, !!Context->WindowFocus, !!Context->Hot);

        PhReleaseDC(WindowHandle, hdc);
        return TRUE;
    }

    return FALSE;
}

/**
 * Subclass window procedure for themed edit controls.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhEditBorderWndSubclassProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPHP_THEME_WINDOW_EDIT_CONTEXT context;
    WNDPROC oldWndProc;

    if (!(context = PhGetWindowContext(WindowHandle, SHRT_MAX)))
        return 0;

    oldWndProc = context->DefaultWindowProc;

    switch (WindowMessage)
    {
    case WM_NCDESTROY:
        {
            PhpThemeDestroyControlContext(WindowHandle, oldWndProc, SHRT_MAX, context, &context->NcPaintRegion);
        }
        break;
    case WM_SHOWWINDOW:
        {
            LRESULT result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            if (wParam)
            {
                PhpThemeWindowEditRedrawFrame(WindowHandle);
            }

            return result;
        }
    case WM_ERASEBKGND:
        return TRUE;
    case WM_STYLECHANGED:
        {
            LRESULT result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            if (wParam == GWL_STYLE)
            {
                PhpThemeWindowEditThemeChanged(context, WindowHandle);
                PhpThemeWindowEditUpdateFrameStyle(context, WindowHandle);

                SetWindowPos(WindowHandle, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

                RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
            }

            return result;
        }
    case EM_SETREADONLY:
        {
            LRESULT result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            // The edit control updates ES_READONLY internally without sending WM_STYLECHANGED. (dmex)
            if (result)
            {
                context->ReadOnly = !!wParam;
                RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);
            }

            return result;
        }
    case WM_NCPAINT:
        {
            //if (!context->DrawCustomBorder)
            //    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            PhpThemeWindowEditPaintNativeFrame(context, WindowHandle, oldWndProc, wParam);

            if (!PhpThemeWindowEditPaintFrame(context, WindowHandle, wParam))
                return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
        }
        return 0;
    case WM_MOUSEMOVE:
    case WM_NCMOUSEMOVE:
        {
            LRESULT result;
            POINT windowPoint;
            RECT windowRect;

            if (!context->HotTrack)
            {
                TRACKMOUSEEVENT trackMouseEvent;

                trackMouseEvent.cbSize = sizeof(TRACKMOUSEEVENT);
                trackMouseEvent.dwFlags = TME_LEAVE | TME_NONCLIENT;
                trackMouseEvent.hwndTrack = WindowHandle;
                trackMouseEvent.dwHoverTime = 0;

                context->HotTrack = TRUE;

                TrackMouseEvent(&trackMouseEvent);
            }

            if (PhGetMessagePos(&windowPoint) && PhGetWindowRect(WindowHandle, &windowRect))
            {
                BOOLEAN hot;
                BOOLEAN hotChanged;

                hot = PhPtInRect(&windowRect, &windowPoint);
                hotChanged = context->Hot != hot;
                context->Hot = hot;

                result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

                if (hotChanged)
                    PhpThemeWindowEditRedrawFrame(WindowHandle);

                return result;
            }

            result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            return result;
        }
    case WM_MOUSELEAVE:
    case WM_NCMOUSELEAVE:
        {
            LRESULT result;
            POINT windowPoint;
            RECT windowRect;
            BOOLEAN hot = FALSE;
            BOOLEAN hotChanged;

            context->HotTrack = FALSE;

            // Note: Ignore the rect test when another window overlapping the edit is under the cursor. (dmex)
            if (PhGetMessagePos(&windowPoint) && PhGetWindowRect(WindowHandle, &windowRect))
                hot = PhPtInRect(&windowRect, &windowPoint) && WindowFromPoint(windowPoint) == WindowHandle;

            hotChanged = context->Hot != hot;
            context->Hot = hot;

            result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            if (hotChanged)
                RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);

            return result;
        }
    case WM_SETFOCUS:
        {
            LRESULT result;

            context->WindowFocus = TRUE;
            context->PreviousFocusWindowHandle = (HWND)wParam;

            result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);

            return result;
        }
    case WM_KILLFOCUS:
        {
            LRESULT result;

            context->WindowFocus = FALSE;

            result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);

            return result;
        }
    case WM_SETTINGCHANGE:
    case WM_SYSCOLORCHANGE:
    case WM_THEMECHANGED:
        {
            LRESULT result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            PhpThemeWindowEditThemeChanged(context, WindowHandle);
            PhpThemeWindowEditUpdateFrameStyle(context, WindowHandle);
            SetWindowPos(WindowHandle, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

            RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);

            return result;
        }
    case WM_DPICHANGED_AFTERPARENT:
        {
            LRESULT result = CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);

            context->WindowDpi = PhGetWindowDpi(context->ParentWindowHandle);

            PhpThemeWindowEditThemeChanged(context, WindowHandle);
            PhpThemeWindowEditUpdateFrameStyle(context, WindowHandle);
            SetWindowPos(WindowHandle, NULL, 0, 0, 0, 0, SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);

            RedrawWindow(WindowHandle, NULL, NULL, RDW_FRAME | RDW_INVALIDATE);

            return result;
        }
    }

    return CallWindowProc(oldWndProc, WindowHandle, WindowMessage, wParam, lParam);
}

//
// Ctrl + mouse wheel font zoom
//
// Zooms the parent of the window under the cursor and all of its children.
// Messages are intercepted with the process message pump hook (RegisterMessagePumpHook)
// when available, otherwise with a per-thread WH_GETMESSAGE hook. (dmex)
//

#define PH_FONT_ZOOM_MIN (-6)
#define PH_FONT_ZOOM_MAX 20
#define PH_FONT_ZOOM_ORIGINAL_FONT_PROP L"PhFontZoomOriginalFont"

typedef struct _PH_FONT_ZOOM_FONT
{
    HFONT OriginalFont;
    HFONT ZoomedFont;
} PH_FONT_ZOOM_FONT, *PPH_FONT_ZOOM_FONT;

typedef struct _PH_FONT_ZOOM_ENTRY
{
    HWND WindowHandle;
    LONG Zoom;
    PPH_LIST Fonts; // PPH_FONT_ZOOM_FONT
} PH_FONT_ZOOM_ENTRY, *PPH_FONT_ZOOM_ENTRY;

typedef struct _PH_FONT_ZOOM_APPLY_CONTEXT
{
    PPH_FONT_ZOOM_ENTRY Entry;
    PPH_LIST NewFonts;
} PH_FONT_ZOOM_APPLY_CONTEXT, *PPH_FONT_ZOOM_APPLY_CONTEXT;

PH_QUEUED_LOCK PhpFontZoomLock = PH_QUEUED_LOCK_INIT;
PPH_LIST PhpFontZoomEntries = NULL; // PPH_FONT_ZOOM_ENTRY
__declspec(thread) HHOOK PhpFontZoomThreadHook = NULL;

/**
 * Deletes the zoomed fonts in a list and frees the list.
 *
 * \param Fonts An optional list of PH_FONT_ZOOM_FONT entries.
 */
VOID PhpFontZoomFreeFonts(
    _In_opt_ PPH_LIST Fonts
    )
{
    if (!Fonts)
        return;

    for (ULONG i = 0; i < Fonts->Count; i++)
    {
        PPH_FONT_ZOOM_FONT font = Fonts->Items[i];

        if (font->ZoomedFont)
            DeleteFont(font->ZoomedFont);

        PhFree(font);
    }

    PhDereferenceObject(Fonts);
}

// Removes entries for windows that no longer exist and frees their fonts.
/**
 * Removes font zoom entries for windows that no longer exist.
 */
VOID PhpFontZoomPruneEntries(
    VOID
    )
{
    if (!PhpFontZoomEntries)
        return;

    for (ULONG i = PhpFontZoomEntries->Count; i > 0; i--)
    {
        PPH_FONT_ZOOM_ENTRY entry = PhpFontZoomEntries->Items[i - 1];

        if (!IsWindow(entry->WindowHandle))
        {
            PhpFontZoomFreeFonts(entry->Fonts);
            PhFree(entry);
            PhRemoveItemList(PhpFontZoomEntries, i - 1);
        }
    }
}

/**
 * Retrieves the zoomed version of a font, creating it if necessary.
 *
 * \param Context The font zoom context.
 * \param OriginalFont A handle to the original font.
 * \return A handle to the zoomed font, or NULL if the original font should be used.
 */
HFONT PhpFontZoomGetZoomedFont(
    _In_ PPH_FONT_ZOOM_APPLY_CONTEXT Context,
    _In_ HFONT OriginalFont
    )
{
    PPH_FONT_ZOOM_FONT font;
    LOGFONT logFont;
    LONG zoom = Context->Entry->Zoom;

    if (zoom == 0)
        return NULL; // restore the original font

    for (ULONG i = 0; i < Context->NewFonts->Count; i++)
    {
        font = Context->NewFonts->Items[i];

        if (font->OriginalFont == OriginalFont)
            return font->ZoomedFont;
    }

    if (!GetObject(OriginalFont, sizeof(LOGFONT), &logFont))
        return NULL;

    // Negative lfHeight is the character height, positive is the cell height; grow away from zero.
    if (logFont.lfHeight < 0)
        logFont.lfHeight = min(logFont.lfHeight - zoom, -1);
    else if (logFont.lfHeight > 0)
        logFont.lfHeight = max(logFont.lfHeight + zoom, 1);
    else
        return NULL;

    font = PhAllocateZero(sizeof(PH_FONT_ZOOM_FONT));
    font->OriginalFont = OriginalFont;
    font->ZoomedFont = CreateFontIndirect(&logFont);
    PhAddItemList(Context->NewFonts, font);

    return font->ZoomedFont;
}

/**
 * Applies the zoomed font to a window.
 *
 * \param WindowHandle A handle to the window.
 * \param Context The font zoom context.
 */
VOID PhpFontZoomApplyWindow(
    _In_ HWND WindowHandle,
    _In_ PPH_FONT_ZOOM_APPLY_CONTEXT Context
    )
{
    HFONT originalFont;
    HFONT zoomedFont;
    WCHAR className[MAX_PATH];

    if (!(originalFont = GetProp(WindowHandle, PH_FONT_ZOOM_ORIGINAL_FONT_PROP)))
    {
        if (!(originalFont = GetWindowFont(WindowHandle)))
            return;

        SetProp(WindowHandle, PH_FONT_ZOOM_ORIGINAL_FONT_PROP, originalFont);
    }

    zoomedFont = PhpFontZoomGetZoomedFont(Context, originalFont);
    SetWindowFont(WindowHandle, zoomedFont ? zoomedFont : originalFont, TRUE);

    if (
        NT_SUCCESS(PhGetClassName(WindowHandle, className, RTL_NUMBER_OF(className), NULL)) &&
        PhEqualStringZ(className, PH_TREENEW_CLASSNAME, FALSE)
        )
    {
        TreeNew_NodesStructured(WindowHandle);
    }
}

/**
 * Window enumeration callback which applies the zoomed font to a child window.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PH_FONT_ZOOM_APPLY_CONTEXT structure.
 * \return TRUE to continue enumeration.
 */
_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpFontZoomEnumChildCallback(
    _In_ HWND WindowHandle,
    _In_opt_ PVOID Context
    )
{
    PhpFontZoomApplyWindow(WindowHandle, Context);
    return TRUE;
}

/**
 * Changes the font zoom level of a window and its child windows.
 *
 * \param WindowHandle A handle to the window.
 * \param Step The change in zoom level, such as 1 or -1.
 */
VOID PhpFontZoomWindow(
    _In_ HWND WindowHandle,
    _In_ LONG Step
    )
{
    PPH_FONT_ZOOM_ENTRY entry = NULL;
    PH_FONT_ZOOM_APPLY_CONTEXT context;
    LONG zoom;
    BOOLEAN zoomChanged;

    PhAcquireQueuedLockExclusive(&PhpFontZoomLock);

    if (!PhpFontZoomEntries)
        PhpFontZoomEntries = PhCreateList(4);

    PhpFontZoomPruneEntries();

    for (ULONG i = 0; i < PhpFontZoomEntries->Count; i++)
    {
        if (((PPH_FONT_ZOOM_ENTRY)PhpFontZoomEntries->Items[i])->WindowHandle == WindowHandle)
        {
            entry = PhpFontZoomEntries->Items[i];
            break;
        }
    }

    if (!entry)
    {
        entry = PhAllocateZero(sizeof(PH_FONT_ZOOM_ENTRY));
        entry->WindowHandle = WindowHandle;
        PhAddItemList(PhpFontZoomEntries, entry);
    }

    zoom = entry->Zoom + Step;
    zoom = max(zoom, PH_FONT_ZOOM_MIN);
    zoom = min(zoom, PH_FONT_ZOOM_MAX);

    zoomChanged = zoom != entry->Zoom;

    if (zoomChanged)
    {
        entry->Zoom = zoom;
        context.Entry = entry;
        context.NewFonts = PhCreateList(4);

        // Note: Don't use WM_SETREDRAW here. On a top-level window it clears WS_VISIBLE,
        // so the next wheel messages hit-test through to the window behind us. (dmex)
        PhpFontZoomApplyWindow(WindowHandle, &context);
        PhEnumChildWindows(WindowHandle, PhpFontZoomEnumChildCallback, &context);

        // The windows now use the new fonts; release the previous set.
        PhpFontZoomFreeFonts(entry->Fonts);
        entry->Fonts = context.NewFonts;
    }

    PhReleaseQueuedLockExclusive(&PhpFontZoomLock);

    if (zoomChanged)
    {
        HWND rootWindow = GetAncestor(WindowHandle, GA_ROOT);

        if (rootWindow)
        {
            SendMessage(rootWindow, WM_PH_FONT_ZOOM_CHANGED, 0, 0);
            RedrawWindow(rootWindow, NULL, NULL, RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN);
        }
    }
}

// Returns TRUE if the message was handled and has been discarded.
/**
 * Handles Ctrl+mouse wheel messages to zoom the font of the window under the cursor.
 *
 * \param Message The message. The message is changed to WM_NULL if it was handled.
 * \return TRUE if the message was handled, otherwise FALSE.
 */
BOOLEAN PhpFontZoomHandleMessage(
    _Inout_ PMSG Message
    )
{
    POINT point;
    HWND targetWindow;
    HWND parentWindow;
    CLIENT_ID clientId;
    SHORT wheelDelta;

    if (Message->message != WM_MOUSEWHEEL)
        return FALSE;
    if (!(GET_KEYSTATE_WPARAM(Message->wParam) & MK_CONTROL))
        return FALSE;
    if (!(wheelDelta = GET_WHEEL_DELTA_WPARAM(Message->wParam)))
        return FALSE;

    point.x = GET_X_LPARAM(Message->lParam);
    point.y = GET_Y_LPARAM(Message->lParam);

    if (!(targetWindow = WindowFromPoint(point)))
        targetWindow = Message->hwnd;
    if (!targetWindow)
        return FALSE;

    // Only zoom windows that belong to this process.
    if (!NT_SUCCESS(PhGetWindowClientId(targetWindow, &clientId)) ||
        clientId.UniqueProcess != NtCurrentProcessId())
        return FALSE;

    if (!(parentWindow = GetAncestor(targetWindow, GA_PARENT)) || parentWindow == GetDesktopWindow())
        parentWindow = targetWindow;

    PhpFontZoomWindow(parentWindow, wheelDelta > 0 ? 1 : -1);

    Message->message = WM_NULL;
    return TRUE;
}

/**
 * Message hook procedure which handles font zoom messages.
 *
 * \param Code The hook code.
 * \param wParam The removal flag.
 * \param lParam A pointer to the message.
 * \return The result of the next hook in the chain.
 */
LRESULT CALLBACK PhpFontZoomGetMessageHookProc(
    _In_ INT Code,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    if (Code == HC_ACTION && wParam == PM_REMOVE)
    {
        PhpFontZoomHandleMessage((PMSG)lParam);
    }

    return CallNextHookEx(NULL, Code, wParam, lParam);
}

/**
 * Installs the font zoom message hook for the current thread.
 */
VOID PhpFontZoomInitialize(
    VOID
    )
{
    // A process-wide message pump hook can interfere with the shell's modal
    // file dialog. Use a standard message hook on each themed UI thread.
    if (!PhpFontZoomThreadHook)
    {
        PhpFontZoomThreadHook = SetWindowsHookEx(
            WH_GETMESSAGE,
            PhpFontZoomGetMessageHookProc,
            NULL,
            HandleToUlong(NtCurrentThreadId())
            );
    }
}
