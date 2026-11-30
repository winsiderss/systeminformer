/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2009-2016
 *     dmex    2017-2026
 *
 */

#include <ph.h>
#include <apiimport.h>
#include <guisup.h>
#include <mapimg.h>
#include <mapldr.h>
#include <settings.h>
#include <guisupp.h>

#include <commoncontrols.h>
#include <shellscalingapi.h>
#include <wincodec.h>
#include <uxtheme.h>

_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN NTAPI PhpWindowContextHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    );

_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG NTAPI PhpWindowContextHashtableHashFunction(
    _In_ PVOID Entry
    );

_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
BOOLEAN NTAPI PhpWindowCallbackHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    );

_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
ULONG NTAPI PhpWindowCallbackHashtableHashFunction(
    _In_ PVOID Entry
    );

VOID NTAPI PhWindowFlsCallback(
    _In_ PVOID FlsData
    );

typedef struct _PH_WINDOW_PROPERTY_CONTEXT
{
    ULONG PropertyHash;
    HWND WindowHandle;
    PVOID Context;
} PH_WINDOW_PROPERTY_CONTEXT, *PPH_WINDOW_PROPERTY_CONTEXT;

HFONT PhApplicationFont = NULL;
HFONT PhTreeWindowFont = NULL;
HFONT PhMonospaceFont = NULL;
LONG PhFontQuality = CLEARTYPE_QUALITY;

static PH_INITONCE SharedIconCacheInitOnce = PH_INITONCE_INIT;
static PPH_HASHTABLE SharedIconCacheHashtable;
static PH_QUEUED_LOCK SharedIconCacheLock = PH_QUEUED_LOCK_INIT;

static PPH_HASHTABLE WindowCallbackHashTable = NULL;
static PH_QUEUED_LOCK WindowCallbackListLock = PH_QUEUED_LOCK_INIT;
static ULONG WindowCallbackFlsIndex = FLS_OUT_OF_INDEXES;
static ULONG_PTR WindowCallbackCookie = 0;
static PH_INITONCE PhpBufferedPaintInitOnce = PH_INITONCE_INIT;
static ULONG PhpBufferedPaintUxThemeFlsIndex = FLS_OUT_OF_INDEXES;
static ULONG PhBufferedPaintFlsIndex = FLS_OUT_OF_INDEXES;

static typeof(&OpenThemeDataForDpi) OpenThemeDataForDpi_I = NULL;
static typeof(&OpenThemeData) OpenThemeData_I = NULL;
static typeof(&CloseThemeData) CloseThemeData_I = NULL;
static typeof(&SetWindowTheme) SetWindowTheme_I = NULL;
static typeof(&IsThemeActive) IsThemeActive_I = NULL;
static typeof(&IsAppThemed) IsAppThemed_I = NULL;
static typeof(&IsThemePartDefined) IsThemePartDefined_I = NULL;
static _GetThemeClass GetThemeClass_I = NULL;
static typeof(&GetThemeColor) GetThemeColor_I = NULL;
static typeof(&GetThemeInt) GetThemeInt_I = NULL;
static typeof(&GetThemePartSize) GetThemePartSize_I = NULL;
static typeof(&GetThemeMargins) GetThemeMargins_I = NULL;
static typeof(&DrawThemeBackground) DrawThemeBackground_I = NULL;
static typeof(&DrawThemeBackgroundEx) DrawThemeBackgroundEx_I = NULL;
static typeof(&DrawThemeParentBackground) DrawThemeParentBackground_I = NULL;
static typeof(&IsThemeBackgroundPartiallyTransparent) IsThemeBackgroundPartiallyTransparent_I = NULL;
static _AllowDarkModeForWindow AllowDarkModeForWindow_I = NULL; // Win10-RS5 (uxtheme.dll ordinal 133)
static _IsDarkModeAllowedForWindow IsDarkModeAllowedForWindow_I = NULL; // Win10-RS5 (uxtheme.dll ordinal 137)
static typeof(&GetDpiForShellUIComponent) GetDpiForShellUIComponent_I = NULL; // win81+
static typeof(&GetDpiForMonitor) GetDpiForMonitor_I = NULL; // win81+
static typeof(&GetDpiForWindow) GetDpiForWindow_I = NULL; // win10rs1+
static typeof(&GetDpiForSystem) GetDpiForSystem_I = NULL; // win10rs1+
//static _GetDpiForSession GetDpiForSession_I = NULL; // ordinal 2713
static typeof(&GetSystemDpiForProcess) GetSystemDpiForProcess_I = NULL;
static typeof(&GetSystemMetricsForDpi) GetSystemMetricsForDpi_I = NULL;
static typeof(&SystemParametersInfoForDpi) SystemParametersInfoForDpi_I = NULL;
static _CreateMRUList CreateMRUList_I = NULL;
static _AddMRUString AddMRUString_I = NULL;
static _EnumMRUList EnumMRUList_I = NULL;
static _FreeMRUList FreeMRUList_I = NULL;

/**
 * Initializes the GUI support layer used by the support library.
 *
 * Loads optional GUI-related DLLs (uxtheme, shcore, user32 variants) and
 * resolves optional function pointers used for theme/DPI operations.
 * Also initializes internal structures such as the WindowCallback FLS slot
 * and the shared icon cache.
 */
VOID PhGuiSupportInitialization(
    VOID
    )
{
    PVOID baseAddress;

    PhStockDcBrush = PhGetStockBrush(DC_BRUSH);
    PhStockNullBrush = PhGetStockBrush(NULL_BRUSH);

    WindowCallbackCookie = (ULONG_PTR)PhGenerateRandomNumber64();
    WindowCallbackFlsIndex = FlsAlloc(PhWindowFlsCallback);
    WindowCallbackHashTable = PhCreateHashtable(
        sizeof(PH_PLUGIN_WINDOW_CALLBACK_REGISTRATION),
        PhpWindowCallbackHashtableEqualFunction,
        PhpWindowCallbackHashtableHashFunction,
        10
        );

    if (baseAddress = PhLoadLibrary(L"uxtheme.dll"))
    {
        OpenThemeDataForDpi_I = PhGetDllBaseProcedureAddress(baseAddress, "OpenThemeDataForDpi", 0);
        OpenThemeData_I = PhGetDllBaseProcedureAddress(baseAddress, "OpenThemeData", 0);
        CloseThemeData_I = PhGetDllBaseProcedureAddress(baseAddress, "CloseThemeData", 0);
        SetWindowTheme_I = PhGetDllBaseProcedureAddress(baseAddress, "SetWindowTheme", 0);
        IsThemeActive_I = PhGetDllBaseProcedureAddress(baseAddress, "IsThemeActive", 0);
        IsAppThemed_I = PhGetDllBaseProcedureAddress(baseAddress, "IsAppThemed", 0);
        IsThemePartDefined_I = PhGetDllBaseProcedureAddress(baseAddress, "IsThemePartDefined", 0);
        IsThemeBackgroundPartiallyTransparent_I = PhGetDllBaseProcedureAddress(baseAddress, "IsThemeBackgroundPartiallyTransparent", 0);
        GetThemeColor_I = PhGetDllBaseProcedureAddress(baseAddress, "GetThemeColor", 0);
        GetThemeInt_I = PhGetDllBaseProcedureAddress(baseAddress, "GetThemeInt", 0);
        GetThemePartSize_I = PhGetDllBaseProcedureAddress(baseAddress, "GetThemePartSize", 0);
        GetThemeMargins_I = PhGetDllBaseProcedureAddress(baseAddress, "GetThemeMargins", 0);
        DrawThemeBackground_I = PhGetDllBaseProcedureAddress(baseAddress, "DrawThemeBackground", 0);
        DrawThemeBackgroundEx_I = PhGetDllBaseProcedureAddress(baseAddress, "DrawThemeBackgroundEx", 0);
        DrawThemeParentBackground_I = PhGetDllBaseProcedureAddress(baseAddress, "DrawThemeParentBackground", 0);

        if (WindowsVersion >= WINDOWS_11)
        {
            GetThemeClass_I = PhGetDllBaseProcedureAddress(baseAddress, NULL, 74);
        }
        if (WindowsVersion >= WINDOWS_10_RS5)
        {
            AllowDarkModeForWindow_I = PhGetDllBaseProcedureAddress(baseAddress, NULL, 133);
            IsDarkModeAllowedForWindow_I = PhGetDllBaseProcedureAddress(baseAddress, NULL, 137);
        }
    }

    if (WindowsVersion >= WINDOWS_8_1)
    {
        if (baseAddress = PhLoadLibrary(L"shcore.dll"))
        {
            GetDpiForMonitor_I = PhGetDllBaseProcedureAddress(baseAddress, "GetDpiForMonitor", 0);
            //GetDpiForShellUIComponent_I = PhGetDllBaseProcedureAddress(baseAddress, "GetDpiForShellUIComponent", 0);
        }
    }

    if (WindowsVersion >= WINDOWS_10_RS1)
    {
        if (baseAddress = PhLoadLibrary(L"user32.dll"))
        {
            GetDpiForWindow_I = PhGetDllBaseProcedureAddress(baseAddress, "GetDpiForWindow", 0);
            GetDpiForSystem_I = PhGetDllBaseProcedureAddress(baseAddress, "GetDpiForSystem", 0);
            GetSystemMetricsForDpi_I = PhGetDllBaseProcedureAddress(baseAddress, "GetSystemMetricsForDpi", 0);
            SystemParametersInfoForDpi_I = PhGetDllBaseProcedureAddress(baseAddress, "SystemParametersInfoForDpi", 0);
        }
    }
}

/**
 * Maps a font quality setting to the corresponding GDI constant.
 *
 * \param FontQuality The font quality setting (0-6).
 * \return The corresponding GDI font quality constant.
 */
LONG PhGetFontQualitySetting(
    _In_ LONG FontQuality
    )
{
    switch (FontQuality)
    {
    case 0: return DEFAULT_QUALITY;
    case 1: return DRAFT_QUALITY;
    case 2: return PROOF_QUALITY;
    case 3: return NONANTIALIASED_QUALITY;
    case 4: return ANTIALIASED_QUALITY;
    case 5: return CLEARTYPE_QUALITY;
    case 6: return CLEARTYPE_NATURAL_QUALITY;
    }

    return DEFAULT_QUALITY;
}

/**
 * Creates a font with specified properties.
 *
 * \param Name Optional pointer to the font name (typeface).
 * \param Size The desired font size in points.
 * \param Weight The font weight (e.g., FW_NORMAL, FW_BOLD).
 * \param PitchAndFamily The pitch and family of the font.
 * \param Dpi The dots per inch (DPI) value for scaling.
 * \return Handle to the created font, or NULL if creation fails.
 */
HFONT PhCreateFontHandle(
    _In_opt_ PCWSTR Name,
    _In_ LONG Size,
    _In_ LONG Weight,
    _In_ LONG PitchAndFamily,
    _In_ LONG Dpi
    )
{
    return CreateFont(
        PhMultiplyDivideSigned(-Size, Dpi, 72),
        0,
        0,
        0,
        Weight,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        PhFontQuality,
        PitchAndFamily,
        Name
    );
}

static PH_INITONCE PhpFontCacheInitOnce = PH_INITONCE_INIT;
static PPH_OBJECT_TYPE PhpFontType = NULL;
static PPH_LIST PhpFontCache = NULL;
static PH_QUEUED_LOCK PhpFontCacheLock = PH_QUEUED_LOCK_INIT;

_Function_class_(PH_TYPE_DELETE_PROCEDURE)
static VOID NTAPI PhpFontDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PPH_FONT font = (PPH_FONT)Object;
    ULONG i;

    UNREFERENCED_PARAMETER(Flags);

    PhAcquireQueuedLockExclusive(&PhpFontCacheLock);

    for (i = 0; i < PhpFontCache->Count; i++)
    {
        if (PhpFontCache->Items[i] == font)
        {
            PhRemoveItemList(PhpFontCache, i);
            break;
        }
    }

    PhReleaseQueuedLockExclusive(&PhpFontCacheLock);

    if (font->Handle)
        DeleteFont(font->Handle);
}

static VOID PhpInitializeFontCache(
    VOID
    )
{
    if (PhBeginInitOnce(&PhpFontCacheInitOnce))
    {
        PhpFontType = PhCreateObjectType(L"Font", 0, PhpFontDeleteProcedure);
        PhpFontCache = PhCreateList(16);
        PhEndInitOnce(&PhpFontCacheInitOnce);
    }
}

PPH_FONT PhCreateFontObjectFromLogFont(
    _In_ PLOGFONT LogFont,
    _In_ LONG Dpi
    )
{
    PPH_FONT font;
    HFONT handle;
    ULONG i;

    PhpInitializeFontCache();

    handle = CreateFontIndirect(LogFont);
    if (!handle)
        return NULL;

    PhAcquireQueuedLockExclusive(&PhpFontCacheLock);

    for (i = 0; i < PhpFontCache->Count; i++)
    {
        font = (PPH_FONT)PhpFontCache->Items[i];

        if (font->Dpi == Dpi && memcmp(&font->LogFont, LogFont, sizeof(LOGFONT)) == 0)
        {
            PhReferenceObject(font);
            PhReleaseQueuedLockExclusive(&PhpFontCacheLock);
            DeleteFont(handle);
            return font;
        }
    }

    font = PhCreateObjectZero(sizeof(PH_FONT), PhpFontType);
    font->Handle = handle;
    font->LogFont = *LogFont;
    font->Dpi = Dpi;
    PhAddItemList(PhpFontCache, font);

    PhReleaseQueuedLockExclusive(&PhpFontCacheLock);
    return font;
}

VOID PhSwapOwnedFont(
    _Inout_ PPH_FONT *Font,
    _In_opt_ HWND WindowHandle,
    _In_opt_ PPH_FONT NewFont,
    _In_ BOOLEAN Redraw
    )
{
    PPH_FONT oldFont = *Font;

    *Font = NewFont;

    if (WindowHandle)
        SetWindowFont(WindowHandle, PhGetFontHandle(NewFont), Redraw);

    if (oldFont)
        PhDereferenceObject(oldFont);
}

/**
 * Creates a common font with the specified size and weight.
 *
 * \param Size The font size in logical units.
 * \param Weight The font weight (e.g., FW_NORMAL, FW_BOLD).
 * \param WindowHandle Optional handle to a window for DPI awareness. If NULL, uses system DPI.
 * \param WindowDpi The DPI of the target window for scaling calculations.
 * \return A handle to the created font object, or NULL if the operation fails.
 */
HFONT PhCreateCommonFont(
    _In_ LONG Size,
    _In_ LONG Weight,
    _In_opt_ HWND WindowHandle,
    _In_ LONG WindowDpi
    )
{
    HFONT fontHandle;
    LOGFONT logFont;

    if (!PhGetSystemParametersInfo(SPI_GETICONTITLELOGFONT, sizeof(LOGFONT), &logFont, WindowDpi))
        return NULL;

    fontHandle = CreateFont(
        -PhMultiplyDivideSigned(Size, WindowDpi, 72),
        0,
        0,
        0,
        Weight,
        FALSE,
        FALSE,
        FALSE,
        DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS,
        CLIP_DEFAULT_PRECIS,
        PhFontQuality,
        DEFAULT_PITCH,
        logFont.lfFaceName
        );

    if (!fontHandle)
        return NULL;

    if (WindowHandle)
    {
        SetWindowFont(WindowHandle, fontHandle, TRUE);
    }

    return fontHandle;
}

HFONT PhCreateIconTitleFont(
    _In_opt_ LONG WindowDpi
    )
{
    LOGFONT logFont;

    if (PhGetSystemParametersInfo(SPI_GETICONTITLELOGFONT, sizeof(LOGFONT), &logFont, WindowDpi))
    {
        logFont.lfQuality = (UCHAR)PhFontQuality;
        return CreateFontIndirect(&logFont);
    }

    return NULL;
}

HFONT PhCreateMessageFont(
    _In_opt_ LONG WindowDpi
    )
{
    NONCLIENTMETRICS metrics = { sizeof(metrics) };

    if (PhGetSystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, WindowDpi))
    {
        metrics.lfMessageFont.lfQuality = (UCHAR)PhFontQuality;
        return CreateFontIndirect(&metrics.lfMessageFont);
    }

    return NULL;
}

HFONT PhDuplicateFont(
    _In_ HFONT Font
    )
{
    LOGFONT logFont;

    if (GetObject(Font, sizeof(LOGFONT), &logFont))
    {
        logFont.lfQuality = (UCHAR)PhFontQuality;
        return CreateFontIndirect(&logFont);
    }

    return NULL;
}

HFONT PhDuplicateFontWithNewWeight(
    _In_ HFONT Font,
    _In_ LONG NewWeight
    )
{
    LOGFONT logFont;

    if (GetObject(Font, sizeof(LOGFONT), &logFont))
    {
        logFont.lfWeight = NewWeight;
        logFont.lfQuality = (UCHAR)PhFontQuality;
        return CreateFontIndirect(&logFont);
    }

    return NULL;
}

HFONT PhDuplicateFontWithNewHeight(
    _In_ HFONT Font,
    _In_ LONG NewHeight,
    _In_ LONG DpiValue
    )
{
    LOGFONT logFont;

    if (GetObject(Font, sizeof(LOGFONT), &logFont))
    {
        logFont.lfHeight = PhScaleToDisplay(NewHeight, DpiValue);
        logFont.lfQuality = (UCHAR)PhFontQuality;
        return CreateFontIndirect(&logFont);
    }

    return NULL;
}

HFONT PhDuplicateFontUpdateDpi(
    _In_ HFONT Font,
    _In_ LONG WindowDpi
    )
{
    return PhDuplicateFontUpdateDpiEx(Font, WindowDpi, USER_DEFAULT_SCREEN_DPI);
}

HFONT PhDuplicateFontUpdateDpiEx(
    _In_ HFONT Font,
    _In_ LONG NewDpi,
    _In_ LONG OldDpi
    )
{
    LOGFONT logFont;

    if (GetObject(Font, sizeof(LOGFONT), &logFont))
    {
        if (OldDpi != 0 && OldDpi != NewDpi)
            logFont.lfHeight = PhMultiplyDivideSigned(logFont.lfHeight, NewDpi, OldDpi);

        logFont.lfQuality = (UCHAR)PhFontQuality;

        return CreateFontIndirect(&logFont);
    }

    return NULL;
}

HFONT PhInitializeFont(
    _In_ LONG WindowDpi
    )
{
    HFONT fontHandle;

    if (fontHandle = PhCreateFontHandle(L"Microsoft Sans Serif", 8, FW_NORMAL, DEFAULT_PITCH, WindowDpi))
        return fontHandle;
    if (fontHandle = PhCreateFontHandle(L"Tahoma", 8, FW_NORMAL, DEFAULT_PITCH, WindowDpi))
        return fontHandle;
    if (fontHandle = PhCreateMessageFont(WindowDpi))
        return fontHandle;

    // Owned font factories must never return a stock handle. Callers that
    // need a stock fallback must request it explicitly through the raw API.
    return NULL;
}

HFONT PhInitializeMonospaceFont(
    _In_ LONG WindowDpi
    )
{
    HFONT fontHandle;

    if (fontHandle = PhCreateFontHandle(L"Lucida Console", 9, FW_DONTCARE, FF_MODERN, WindowDpi))
        return fontHandle;
    if (fontHandle = PhCreateFontHandle(L"Courier New", 9, FW_DONTCARE, FF_MODERN, WindowDpi))
        return fontHandle;
    if (fontHandle = PhCreateFontHandle(NULL, 9, FW_DONTCARE, FF_MODERN, WindowDpi))
        return fontHandle;

    //{
    //    NONCLIENTMETRICS metrics;
    //
    //    memset(&metrics, 0, sizeof(NONCLIENTMETRICS));
    //    metrics.cbSize = sizeof(NONCLIENTMETRICS);
    //
    //    if (PhGetSystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICS), &metrics, WindowDpi))
    //    {
    //        return CreateFontIndirect(&metrics.lfMessageFont);
    //    }
    //}

    LOGFONT logFont;

    fontHandle = GetStockFont(SYSTEM_FIXED_FONT);

    if (GetObject(fontHandle, sizeof(LOGFONT), &logFont))
    {
        logFont.lfWeight = PhMultiplyDivideSigned(-logFont.lfWeight, WindowDpi, 72);
        return CreateFontIndirect(&logFont);
    }

    // Do not return SYSTEM_FIXED_FONT here because it is a shared stock object
    // and must not be deleted by the caller.
    return NULL;
}

static HFONT PhpCreateFontFromSetting(
    _In_ PCWSTR SettingName,
    _In_ LONG WindowDpi,
    _In_opt_ HFONT (*Fallback)(LONG)
    )
{
    PPH_STRING fontHexString;
    LOGFONT font;
    HFONT fontHandle;

    fontHexString = PhGetStringSetting(SettingName);

    if (
        fontHexString->Length / sizeof(WCHAR) / 2 == sizeof(LOGFONT) &&
        PhHexStringToBuffer(&fontHexString->sr, (PUCHAR)&font)
        )
    {
        font.lfQuality = (UCHAR)PhFontQuality;

        if (fontHandle = CreateFontIndirect(&font))
        {
            PhDereferenceObject(fontHexString);
            return fontHandle;
        }
    }

    PhDereferenceObject(fontHexString);

    if (Fallback)
        return Fallback(WindowDpi);

    return NULL;
}

HFONT PhCreateApplicationFont(
    _In_ LONG WindowDpi
    )
{
    return PhInitializeFont(WindowDpi);
}

HFONT PhCreateTreeWindowFont(
    _In_ LONG WindowDpi
    )
{
    return PhpCreateFontFromSetting(L"Font", WindowDpi, PhCreateIconTitleFont);
}

HFONT PhCreateMonospaceFont(
    _In_ LONG WindowDpi
    )
{
    return PhpCreateFontFromSetting(L"FontMonospace", WindowDpi, PhInitializeMonospaceFont);
}

static PPH_FONT PhpCreateFontObjectFromHandle(_In_ HFONT Handle, _In_ LONG Dpi)
{
    LOGFONT logFont;
    PPH_FONT font;

    if (!Handle || GetObject(Handle, sizeof(LOGFONT), &logFont) != sizeof(LOGFONT))
        return NULL;

    font = PhCreateFontObjectFromLogFont(&logFont, Dpi);
    DeleteFont(Handle);
    return font;
}

PPH_FONT PhCreateCommonFontObject(_In_ LONG Size, _In_ LONG Weight, _In_opt_ HWND WindowHandle, _In_ LONG WindowDpi)
{
    PPH_FONT font = PhpCreateFontObjectFromHandle(PhCreateCommonFont(Size, Weight, NULL, WindowDpi), WindowDpi);

    if (WindowHandle)
        SetWindowFont(WindowHandle, PhGetFontHandle(font), TRUE);

    return font;
}

PPH_FONT PhCreateApplicationFontObject(_In_ LONG WindowDpi)
{
    return PhpCreateFontObjectFromHandle(PhCreateApplicationFont(WindowDpi), WindowDpi);
}

PPH_FONT PhCreateTreeWindowFontObject(_In_ LONG WindowDpi)
{
    return PhpCreateFontObjectFromHandle(PhCreateTreeWindowFont(WindowDpi), WindowDpi);
}

PPH_FONT PhCreateMonospaceFontObject(_In_ LONG WindowDpi)
{
    return PhpCreateFontObjectFromHandle(PhCreateMonospaceFont(WindowDpi), WindowDpi);
}

PPH_FONT PhDuplicateFontObject(_In_ HFONT Font, _In_ LONG Dpi)
{
    return PhpCreateFontObjectFromHandle(PhDuplicateFont(Font), Dpi);
}

PPH_FONT PhDuplicateFontWithNewWeightObject(_In_ HFONT Font, _In_ LONG NewWeight, _In_ LONG Dpi)
{
    return PhpCreateFontObjectFromHandle(PhDuplicateFontWithNewWeight(Font, NewWeight), Dpi);
}

PPH_FONT PhDuplicateFontWithNewHeightObject(_In_ HFONT Font, _In_ LONG NewHeight, _In_ LONG Dpi)
{
    return PhpCreateFontObjectFromHandle(PhDuplicateFontWithNewHeight(Font, NewHeight, Dpi), Dpi);
}

/**
 * The PhGetDC function retrieves a handle to a device context (DC).
 * \return The handle to the requested stock object.
 */
HDC PhGetDC(
    _In_opt_ HWND WindowHandle
    )
{
    //return GetDC(WindowHandle);
    return GetDCEx(WindowHandle, NULL, DCX_USESTYLE);
}

/**
 * Releases a device context previously obtained via PhGetDC.
 *
 * \param WindowHandle The window handle associated with the DC; may be NULL to indicate the desktop.
 * \param Hdc The HDC to release. After this call the handle is no longer valid for the caller.
 */
VOID PhReleaseDC(
    _In_opt_ HWND WindowHandle,
    _In_ _Frees_ptr_ HDC Hdc
    )
{
    ReleaseDC(WindowHandle, Hdc);
}

/**
 * The PhGetStockBrush function retrieves a handle to one of the stock pens, brushes, fonts, or palettes.
 *
 * \param Index The type of stock object.
 * \return The handle to the requested stock object.
 */
HGDIOBJ PhGetStockObject(
    _In_ LONG Index
    )
{
    return GetStockObject(Index);
}

/**
 * Opens the theme data for the specified window handle, class list, and window DPI.
 *
 * \param WindowHandle The handle to the window for which to open the theme data. Can be NULL.
 * \param ClassList The class list of the theme to open.
 * \param WindowDpi The DPI of the window.
 * \return The handle to the opened theme data, or NULL if the theme data could not be opened.
 */
HTHEME PhOpenThemeData(
    _In_opt_ HWND WindowHandle,
    _In_ PCWSTR ClassList,
    _In_ LONG WindowDpi
    )
{
    if (OpenThemeDataForDpi_I && WindowDpi)
    {
        return OpenThemeDataForDpi_I(WindowHandle, ClassList, WindowDpi);
    }

    if (OpenThemeData_I)
    {
        return OpenThemeData_I(WindowHandle, ClassList);
    }

    return NULL;
}

/**
 * Closes theme data opened with PhOpenThemeData.
 *
 * \param ThemeHandle Theme handle previously returned by PhOpenThemeData.
 */
VOID PhCloseThemeData(
    _In_ HTHEME ThemeHandle
    )
{
    if (CloseThemeData_I)
    {
        CloseThemeData_I(ThemeHandle);
    }
}

/**
 * Applies a theme class to a control (wrapper around SetWindowTheme).
 *
 * \param Handle Handle to the control window.
 * \param Theme Optional class list string to apply, or NULL to remove theme.
 */
VOID PhSetControlTheme(
    _In_ HWND Handle,
    _In_opt_ PCWSTR Theme
    )
{
    if (SetWindowTheme_I)
    {
        SetWindowTheme_I(Handle, Theme, NULL);
    }
}

/**
 * Queries whether visual themes are active on the system.
 *
 * \return TRUE if themes are active, otherwise FALSE.
 */
BOOLEAN PhIsThemeActive(
    VOID
    )
{
    if (!IsThemeActive_I)
        return FALSE;

    return !!IsThemeActive_I();
}

BOOLEAN PhIsAppThemed(
    VOID
    )
{
    if (!IsAppThemed_I)
        return FALSE;

    return !!IsAppThemed_I();
}

/**
 * Determines whether a theme part/state is defined for the given theme data.
 *
 * \param ThemeHandle Theme handle returned by PhOpenThemeData.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \return TRUE if the part/state is defined, otherwise FALSE.
 */
BOOLEAN PhIsThemePartDefined(
    _In_ HTHEME ThemeHandle,
    _In_ LONG PartId,
    _In_ LONG StateId
    )
{
    if (!IsThemePartDefined_I)
        return FALSE;

    return !!IsThemePartDefined_I(ThemeHandle, PartId, StateId);
}

/**
 * Retrieves the class name associated with theme data.
 *
 * \param ThemeHandle Theme handle.
 * \param Class Buffer that receives the class name (null-terminated).
 * \param ClassLength Length of the Class buffer in characters.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
_Success_(return)
BOOLEAN PhGetThemeClass(
    _In_ HTHEME ThemeHandle,
    _Out_writes_z_(ClassLength) PWSTR Class,
    _In_ ULONG ClassLength
    )
{
    if (!GetThemeClass_I)
        return FALSE;

    return SUCCEEDED(GetThemeClass_I(ThemeHandle, Class, ClassLength));
}

/**
 * Retrieves a color value from theme data.
 *
 * \param ThemeHandle Theme handle.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param PropId Property identifier to query.
 * \param Color Receives the COLORREF value on success.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
_Success_(return)
BOOLEAN PhGetThemeColor(
    _In_ HTHEME ThemeHandle,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_ LONG PropId,
    _Out_ COLORREF* Color
    )
{
    if (!GetThemeColor_I)
        return FALSE;

    return SUCCEEDED(GetThemeColor_I(ThemeHandle, PartId, StateId, PropId, Color));
}

/**
 * Retrieves an integer property from theme data.
 *
 * \param ThemeHandle Theme handle.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param PropId Property identifier to query.
 * \param Value Receives the integer value on success.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
_Success_(return)
BOOLEAN PhGetThemeInt(
    _In_ HTHEME ThemeHandle,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_ LONG PropId,
    _Out_ PLONG Value
    )
{
    if (!GetThemeInt_I)
        return FALSE;

    return SUCCEEDED(GetThemeInt_I(ThemeHandle, PartId, StateId, PropId, (PLONG)Value));
}

/**
 * Retrieves the size of a theme part.
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Optional device context for size calculation.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param Rect Optional bounding rect used by some parts.
 * \param Flags THEMEPARTSIZE selector (min/actual/true).
 * \param Size Receives the part size on success.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
_Success_(return)
BOOLEAN PhGetThemePartSize(
    _In_ HTHEME ThemeHandle,
    _In_opt_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_opt_ LPCRECT Rect,
    _In_ THEMEPARTSIZE Flags,
    _Out_ PSIZE Size
    )
{
    if (!GetThemePartSize_I)
        return FALSE;

    return SUCCEEDED(GetThemePartSize_I(ThemeHandle, hdc, PartId, StateId, Rect, (enum THEMESIZE)Flags, Size));
}

/**
 * Retrieves theme margins for a part/property.
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Optional device context.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param PropId Margin property identifier.
 * \param Rect Optional bounding rect used by some margin queries.
 * \param Margins Receives the THEMEMARGINS on success.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
_Success_(return)
BOOLEAN PhGetThemeMargins(
    _In_ HTHEME ThemeHandle,
    _In_opt_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_ LONG PropId,
    _In_opt_ LPCRECT Rect,
    _Out_ PTHEMEMARGINS Margins
    )
{
    if (!GetThemeMargins_I)
        return FALSE;

    return SUCCEEDED(GetThemeMargins_I(ThemeHandle, hdc, PartId, StateId, PropId, Rect, (PMARGINS)Margins));
}

/**
 * Draws a themed background for a part/state into the specified DC.
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Destination device context.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param Rect Destination rectangle.
 * \param ClipRect Optional clip rectangle.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
BOOLEAN PhDrawThemeBackground(
    _In_ HTHEME ThemeHandle,
    _In_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_ LPCRECT Rect,
    _In_opt_ LPCRECT ClipRect
    )
{
    if (!DrawThemeBackground_I)
        return FALSE;

    return SUCCEEDED(DrawThemeBackground_I(ThemeHandle, hdc, PartId, StateId, Rect, ClipRect));
}

/**
 * Draws a themed background using extended drawing options.
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Destination device context.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param Rect Destination rectangle.
 * \param Options Extended drawing options.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
BOOLEAN PhDrawThemeBackgroundEx(
    _In_ HTHEME ThemeHandle,
    _In_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_ LPCRECT Rect,
    _In_ PVOID Options
    )
{
    const DTBGOPTS* options = (const DTBGOPTS*)Options;

    if (!DrawThemeBackgroundEx_I)
        return FALSE;

    return SUCCEEDED(DrawThemeBackgroundEx_I(ThemeHandle, hdc, PartId, StateId, Rect, Options));
}

/**
 * Draws themed text for a part/state.
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Destination device context.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param Text Pointer to the text buffer.
 * \param cchText Number of characters in Text.
 * \param TextFlags Text drawing flags for DrawThemeText.
 * \param Rect Destination rectangle.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
BOOLEAN PhDrawThemeText(
    _In_ HTHEME ThemeHandle,
    _In_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_reads_(cchText) PCWSTR Text,
    _In_ LONG cchText,
    _In_ ULONG TextFlags,
    _In_ LPCRECT Rect
    )
{
    static typeof(&DrawThemeText) DrawThemeText_I = NULL;

    if (!DrawThemeText_I)
        DrawThemeText_I = PhGetModuleProcAddress(L"uxtheme.dll", "DrawThemeText");

    if (!DrawThemeText_I)
        return FALSE;

    return HR_SUCCESS(DrawThemeText_I(ThemeHandle, hdc, PartId, StateId, Text, cchText, TextFlags, 0, Rect));
}

/**
 * Draws themed text for a part/state with extended options (DrawThemeTextEx).
 *
 * \param ThemeHandle Theme handle.
 * \param hdc Destination device context.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \param Text Pointer to the text buffer.
 * \param cchText Number of characters in Text.
 * \param TextFlags Text drawing flags.
 * \param Rect In/out destination rectangle; may be modified by the call.
 * \param Options Optional pointer to DTTOPTS structure.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
BOOLEAN PhDrawThemeTextEx(
    _In_ HTHEME ThemeHandle,
    _In_ HDC hdc,
    _In_ LONG PartId,
    _In_ LONG StateId,
    _In_reads_(cchText) PCWSTR Text,
    _In_ LONG cchText,
    _In_ ULONG TextFlags,
    _Inout_ LPRECT Rect,
    _In_opt_ const PVOID Options // DTTOPTS*
    )
{
    static typeof(&DrawThemeTextEx) DrawThemeTextEx_I = NULL;

    if (!DrawThemeTextEx_I)
        DrawThemeTextEx_I = PhGetModuleProcAddress(L"uxtheme.dll", "DrawThemeTextEx");

    if (!DrawThemeTextEx_I)
        return FALSE;

    return HR_SUCCESS(DrawThemeTextEx_I(ThemeHandle, hdc, PartId, StateId, Text, cchText, TextFlags, Rect, Options));
}

/**
 * Tests whether a theme background is partially transparent for a given part/state.
 *
 * \param ThemeHandle Theme handle.
 * \param PartId Part identifier.
 * \param StateId State identifier.
 * \return TRUE if the theme background is partially transparent, otherwise FALSE.
 */
BOOLEAN PhIsThemeBackgroundPartiallyTransparent(
    _In_ HTHEME ThemeHandle,
    _In_ LONG PartId,
    _In_ LONG StateId
    )
{
    if (!IsThemeBackgroundPartiallyTransparent_I)
        return FALSE;

    return !!IsThemeBackgroundPartiallyTransparent_I(ThemeHandle, PartId, StateId);
}

/**
 * Draws the parent background for a window using theme APIs.
 *
 * \param WindowHandle Window handle whose parent background will be drawn.
 * \param Hdc Destination device context.
 * \param Rect Optional rectangle within the window to draw.
 * \return TRUE on success, FALSE on failure or if API not present.
 */
BOOLEAN PhDrawThemeParentBackground(
    _In_ HWND WindowHandle,
    _In_ HDC Hdc,
    _In_opt_ const PRECT Rect
    )
{
    if (!DrawThemeParentBackground_I)
        return FALSE;

    return HR_SUCCESS(DrawThemeParentBackground_I(WindowHandle, Hdc, Rect));
}

/**
 * Enables or disables dark mode for a window (when supported).
 *
 * \param WindowHandle Handle of the window.
 * \param Enabled TRUE to enable dark mode, FALSE to disable.
 * \return TRUE on success, FALSE if API not present or call failed.
 */
BOOLEAN PhAllowDarkModeForWindow(
    _In_ HWND WindowHandle,
    _In_ BOOL Enabled
    )
{
    if (!AllowDarkModeForWindow_I)
        return FALSE;

    return !!AllowDarkModeForWindow_I(WindowHandle, Enabled);
}

/**
 * Queries whether dark mode is allowed for a given window.
 *
 * \param WindowHandle Handle of the window to test.
 * \return TRUE if dark mode is allowed, otherwise FALSE.
 */
BOOLEAN PhIsDarkModeAllowedForWindow(
    _In_ HWND WindowHandle
    )
{
    if (!IsDarkModeAllowedForWindow_I)
        return FALSE;

    return !!IsDarkModeAllowedForWindow_I(WindowHandle);
}

// rev from EtwRundown.dll!EtwpLogDPISettingsInfo (dmex)
//LONG PhGetUserOrMachineDpi(
//    VOID
//    )
//{
//    static PH_STRINGREF machineKeyName = PH_STRINGREF_INIT(L"System\\CurrentControlSet\\Hardware Profiles\\Current\\Software\\Fonts");
//    static PH_STRINGREF userKeyName = PH_STRINGREF_INIT(L"Control Panel\\Desktop");
//    HANDLE keyHandle;
//    LONG dpi = 0;
//
//    if (NT_SUCCESS(PhOpenKey(&keyHandle, KEY_QUERY_VALUE, PH_KEY_USERS, &userKeyName, 0)))
//    {
//        dpi = PhQueryRegistryUlongZ(keyHandle, L"LogPixels");
//        NtClose(keyHandle);
//    }
//
//    if (dpi == 0)
//    {
//        if (NT_SUCCESS(PhOpenKey(&keyHandle, KEY_QUERY_VALUE, PH_KEY_LOCAL_MACHINE, &machineKeyName, 0)))
//        {
//            dpi = PhQueryRegistryUlongZ(keyHandle, L"LogPixels");
//            NtClose(keyHandle);
//        }
//    }
//
//    return dpi;
//}

/**
 * Retrieves the client rectangle adjusted for scroll range/position.
 *
 * \param WindowHandle The window whose client rectangle is queried.
 * \param ClientRect Receives the adjusted client rectangle.
 * \return TRUE on success, FALSE on failure or empty client rect.
 */
BOOLEAN PhGetClientRectOffsetScroll(
    _In_ HWND WindowHandle,
    _Out_ PRECT ClientRect
    )
{
    LONG scrollRangeMax;
    LONG scrollRangeMin;
    LONG scrollPosition;

    if (!PhGetClientRect(WindowHandle, ClientRect))
        return FALSE;

    if (!(ClientRect->right && ClientRect->bottom))
        return FALSE;

    ULONG windowStyle = PhGetWindowStyle(WindowHandle);

    if (FlagOn(windowStyle, WS_HSCROLL))
    {
        if (GetScrollRange(WindowHandle, SB_HORZ, &scrollRangeMin, &scrollRangeMax))
        {
            scrollPosition = GetScrollPos(WindowHandle, SB_HORZ);
            ClientRect->right = ClientRect->left + scrollRangeMax;
            PhOffsetRect(ClientRect, -scrollPosition, 0);
        }
    }

    if (FlagOn(windowStyle, WS_VSCROLL))
    {
        if (GetScrollRange(WindowHandle, SB_VERT, &scrollRangeMin, &scrollRangeMax))
        {
            scrollPosition = GetScrollPos(WindowHandle, SB_VERT);
            ClientRect->bottom = ClientRect->top + scrollRangeMax;
            PhOffsetRect(ClientRect, 0, -scrollPosition);
        }
    }

    return TRUE;
}

/**
 * Determines whether a window belongs to a hung (non-responsive) application.
 *
 * \param WindowHandle Handle to the window to test. May be NULL (result will be FALSE).
 * \return TRUE if the system reports the window is hung (not responding), otherwise FALSE.
 */
BOOLEAN PhIsHungAppWindow(
    _In_ HWND WindowHandle
    )
{
    return !!IsHungAppWindow(WindowHandle);
}

/**
 * Returns the shell (desktop) window handle.
 *
 * \return HWND of the shell window (may be NULL).
 */
HWND PhGetShellWindow(
    VOID
    )
{
    return GetShellWindow();
}

/**
 * Marks a child window so it doesn't activate when created.
 *
 * \param WindowHandle Child window handle.
 * \param ThreadId Currently ignored; retained for compatibility.
 * \return TRUE on success, FALSE if API not present or call fails.
 */
BOOLEAN PhSetChildWindowNoActivate(
    _In_ HWND WindowHandle,
    _In_ HANDLE ThreadId
    )
{
    typedef ULONG (WINAPI* SetChildWindowNoActivate)(
        _In_ HWND WindowHandle
        );
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(SetChildWindowNoActivate) SetChildWindowNoActivate_I = NULL; // NtUserSetChildWindowNoActivate

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"user32.dll"))
        {
            SetChildWindowNoActivate_I = PhGetDllBaseProcedureAddress(baseAddress, NULL, 2005);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!SetChildWindowNoActivate_I)
        return FALSE;

    return !!SetChildWindowNoActivate_I(WindowHandle);
}

/**
 * Checks whether the given window belongs to the specified thread's desktop.
 *
 * \param WindowHandle The window to check.
 * \param ThreadId Thread id owning the desktop to check.
 * \return TRUE if the window belongs to the thread's desktop, otherwise FALSE.
 */
BOOLEAN PhCheckWindowThreadDesktop(
    _In_ HWND WindowHandle,
    _In_ HANDLE ThreadId
    )
{
    typedef LOGICAL (WINAPI* CheckWindowThreadDesktop)(
        _In_ HWND WindowHandle,
        _In_ ULONG ThreadId
        );
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static CheckWindowThreadDesktop CheckWindowThreadDesktop_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"user32.dll"))
        {
            CheckWindowThreadDesktop_I = PhGetDllBaseProcedureAddress(baseAddress, "CheckWindowThreadDesktop", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!CheckWindowThreadDesktop_I)
        return FALSE;

    return !!CheckWindowThreadDesktop_I(WindowHandle, HandleToUlong(ThreadId));
}

/**
 * Gets an effective DPI for a monitor/window rectangle.
 *
 * \param WindowHandle Optional window handle used to locate a monitor.
 * \param WindowRect Optional rectangle used to locate a monitor.
 * \return DPI (horizontal) for the monitor or USER_DEFAULT_SCREEN_DPI on failure.
 */
LONG PhGetMonitorDpi(
    _In_opt_ HWND WindowHandle,
    _In_opt_ PRECT WindowRect
    )
{
    if (WindowRect && GetDpiForMonitor_I)
    {
        LONG dpi_x, dpi_y;
        HMONITOR monitor;

        monitor = MonitorFromRect(WindowRect, MONITOR_DEFAULTTONEAREST);

        if (HR_SUCCESS(GetDpiForMonitor_I(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y)))
            return dpi_x;
    }
    else if (WindowHandle && GetDpiForMonitor_I)
    {
        LONG dpi_x, dpi_y;
        HMONITOR monitor;

        monitor = MonitorFromWindow(WindowHandle, MONITOR_DEFAULTTONEAREST);

        if (HR_SUCCESS(GetDpiForMonitor_I(monitor, MDT_EFFECTIVE_DPI, &dpi_x, &dpi_y)))
            return dpi_x;
    }

    return USER_DEFAULT_SCREEN_DPI;
}

/**
 * Retrieves an effective DPI for the taskbar area (used as a reasonable
 * approximation for shell UI DPI). The function attempts several fallbacks
 * shell window bounds -> monitor DPI, then DpiValue from other sources,
 * and finally USER_DEFAULT_SCREEN_DPI.
 *
 * \return Effective taskbar DPI (pixels per inch) or USER_DEFAULT_SCREEN_DPI on failure.
 */
LONG PhGetTaskbarDpi(
    VOID
    )
{
    LONG dpi = 0;
    HWND windowHandle;
    RECT windowRect = { 0 };

    if (windowHandle = PhGetShellWindow())
    {
        PhGetWindowRect(windowHandle, &windowRect);
    }

    if (PhRectEmpty(&windowRect))
    {
        if (windowHandle = GetDesktopWindow())
        {
            PhGetWindowRect(windowHandle, &windowRect);
        }
    }

    //if (PhRectEmpty(&windowRect))
    //{
    //    APPBARDATA appbarData = { sizeof(APPBARDATA) };
    //
    //    if (SHAppBarMessage(ABM_GETTASKBARPOS, &appbarData))
    //    {
    //        windowRect = appbarData.rc;
    //    }
    //}

    if (!PhRectEmpty(&windowRect))
    {
        dpi = PhGetMonitorDpi(NULL, &windowRect);
    }

    if (dpi == 0)
    {
        dpi = PhGetDpiValue(NULL, NULL);
    }

    //if (dpi == 0)
    //{
    //    dpi = PhGetShellDpi();
    //}

    if (dpi == 0)
    {
        dpi = USER_DEFAULT_SCREEN_DPI;
    }

    return dpi;
}

/**
 * Retrieves the DPI for the specified window.
 *
 * Uses multiple strategies depending on OS version:
 * - On Windows 10+: queries per-window/per-monitor values.
 * - On older systems: queries device context LOGPIXELSX.
 *
 * \param WindowHandle Window handle to query DPI for.
 * \return DPI (horizontal) for the window or USER_DEFAULT_SCREEN_DPI on failure.
 */
LONG PhGetWindowDpi(
    _In_ HWND WindowHandle
    )
{
    if (WindowsVersion >= WINDOWS_10)
    {
        LONG dpi;
        RECT windowRect;

        if (dpi = PhGetDpiValue(WindowHandle, NULL))
            return dpi;

        if (PhGetWindowRect(WindowHandle, &windowRect))
        {
            if (dpi = PhGetDpiValue(NULL, &windowRect))
                return dpi;
        }
    }
    else // Windows 7 and Windows 8
    {
        LONG dpi;
        HDC screenHdc;

        if (screenHdc = PhGetDC(WindowHandle))
        {
            dpi = GetDeviceCaps(screenHdc, LOGPIXELSX);
            PhReleaseDC(WindowHandle, screenHdc);
            return dpi;
        }
    }

    return USER_DEFAULT_SCREEN_DPI;
}

/**
 * Retrieves the DPI user32 uses for the non-client area (caption, menu bar) of a window.
 *
 * Mirrors user32!NcGetWindowDPI: the window DPI is used only when the window receives
 * non-client DPI scaling (top-level) or child DPI messages (child), otherwise the system DPI.
 * Both conditions are approximated with per-monitor v2 awareness since the internal
 * flags (EnableNonClientDpiScaling, EnableChildWindowDpiMessage) are not queryable.
 *
 * \param WindowHandle Window handle to query DPI for.
 * \return Non-client DPI for the window.
 */
LONG PhGetWindowNcDpi(
    _In_ HWND WindowHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetWindowDpiAwarenessContext) GetWindowDpiAwarenessContext_I = NULL;
    static typeof(&AreDpiAwarenessContextsEqual) AreDpiAwarenessContextsEqual_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (WindowsVersion >= WINDOWS_10_RS1 && (baseAddress = PhGetLoaderEntryDllBaseZ(L"user32.dll")))
        {
            GetWindowDpiAwarenessContext_I = PhGetDllBaseProcedureAddress(baseAddress, "GetWindowDpiAwarenessContext", 0);
            AreDpiAwarenessContextsEqual_I = PhGetDllBaseProcedureAddress(baseAddress, "AreDpiAwarenessContextsEqual", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (WindowHandle && GetWindowDpiAwarenessContext_I && AreDpiAwarenessContextsEqual_I)
    {
        DPI_AWARENESS_CONTEXT context;

        if (context = GetWindowDpiAwarenessContext_I(WindowHandle))
        {
            if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
                return PhGetWindowDpi(WindowHandle);
        }

        return PhGetDpiValue(NULL, NULL);
    }

    // Windows 7, 8 and 10 TH: non-client area is always drawn at the system DPI.
    return PhGetWindowDpi(WindowHandle);
}

/**
 * Attempts to determine DPI using modern APIs and fallbacks.
 *
 * \param WindowHandle Optional window handle to query.
 * \param WindowRect Optional rectangle used to locate a monitor.
 * \return Determined DPI or USER_DEFAULT_SCREEN_DPI on failure.
 */
LONG PhGetDpiValue(
    _In_opt_ HWND WindowHandle,
    _In_opt_ PRECT WindowRect
    )
{
    LONG dpi;

    // Windows 10 (RS1)
    if (WindowHandle && GetDpiForWindow_I)
    {
        if (dpi = GetDpiForWindow_I(WindowHandle))
            return dpi;
    }

    // Windows 8.1
    if (WindowRect && GetDpiForMonitor_I)
    {
        if (dpi = PhGetMonitorDpi(NULL, WindowRect))
            return dpi;
    }

    if (WindowHandle && GetDpiForMonitor_I)
    {
        if (dpi = PhGetMonitorDpi(WindowHandle, NULL))
            return dpi;
    }

    // Windows 10 (RS1)
    {
        if (GetDpiForSystem_I)
        {
            return GetDpiForSystem_I();
        }
    }

    // Windows 7 and Windows 8
    {
        HDC screenHdc;

        if (screenHdc = PhGetDC(NULL))
        {
            dpi = GetDeviceCaps(screenHdc, LOGPIXELSX);
            PhReleaseDC(NULL, screenHdc);
            if (dpi) { return dpi; }
        }
    }

    return USER_DEFAULT_SCREEN_DPI;
}

//LONG PhGetSystemMetrics(
//    _In_ LONG Index,
//    _In_opt_ LONG DpiValue
//    )
//{
//    if (DpiValue > 0 && GetSystemMetricsForDpi_I)
//    {
//        return GetSystemMetricsForDpi_I(Index, DpiValue);
//    }
//
//    return GetSystemMetrics(Index);
//}

#define PH_SYS_METRICS_MAX_INDEX 100
#define PH_SYS_METRICS_MAX_DPI_SLOTS 8 // Supports 8 different DPI scales

typedef struct _PH_SYS_METRIC_ENTRY
{
    LONG Dpi;
    LONG Metrics[PH_SYS_METRICS_MAX_INDEX];
} PH_SYS_METRIC_ENTRY, *PPH_SYS_METRIC_ENTRY;

static PH_SYS_METRIC_ENTRY PhpSystemMetricsCache[PH_SYS_METRICS_MAX_DPI_SLOTS] = { 0 };
static volatile LONG PhpNextFreeDpiSlot = 0;

/**
 * Retrieves the system metrics for the specified index.
 *
 * \param Index The index of the system metric to retrieve.
 * \param DpiValue The DPI value to use for retrieving the system metric. If not provided, the default DPI value will be used.
 * \return The value of the system metric.
 */
LONG PhGetSystemMetrics(
    _In_ LONG Index,
    _In_opt_ LONG DpiValue
    )
{
    LONG dpi = (DpiValue > 0) ? DpiValue : USER_DEFAULT_SCREEN_DPI; // Default to 96 DPI

    if (Index < 0 || Index >= PH_SYS_METRICS_MAX_INDEX)
        goto SkipCache;

    // 1. Search for existing DPI slot (Lock-free read)
    for (LONG i = 0; i < PH_SYS_METRICS_MAX_DPI_SLOTS; i++)
    {
        if (PhpSystemMetricsCache[i].Dpi == dpi)
        {
            LONG value = PhpSystemMetricsCache[i].Metrics[Index];
            if (value != 0) return value;

            // Slot exists but index not yet populated
            value = (DpiValue > 0 && GetSystemMetricsForDpi_I) ?
                    GetSystemMetricsForDpi_I(Index, dpi) : GetSystemMetrics(Index);

            PhpSystemMetricsCache[i].Metrics[Index] = value;
            return value;
        }
    }

    // 2. DPI not cached, attempt to claim a new slot atomically
    LONG slot = InterlockedIncrement(&PhpNextFreeDpiSlot) - 1;
    if (slot < PH_SYS_METRICS_MAX_DPI_SLOTS)
    {
        PhpSystemMetricsCache[slot].Dpi = dpi;

        if ((DpiValue > 0 && GetSystemMetricsForDpi_I))
        {
            LONG value = GetSystemMetricsForDpi_I(Index, dpi);
            PhpSystemMetricsCache[slot].Metrics[Index] = value;
            return value;
        }
        else
        {
            LONG value = GetSystemMetrics(Index);
            PhpSystemMetricsCache[slot].Metrics[Index] = value;
            return value;
        }
    }

SkipCache:
    if (DpiValue > 0 && GetSystemMetricsForDpi_I)
        return GetSystemMetricsForDpi_I(Index, DpiValue);

    return GetSystemMetrics(Index);
}

/**
 * Retrieves the system DPI for a process.
 *
 * \param ProcessHandle Handle to the target process.
 * \return The return value will be dependent based upon the process passed as a parameter.
 * If the specified process has a DPI_AWARENESS value of DPI_AWARENESS_UNAWARE, the return value will be 96.
 * That is because the current context always assumes a DPI of 96. For any other DPI_AWARENESS value,
 * the return value will be the actual system DPI of the given process.
 */
LONG PhGetSystemDpiForProcess(
    _In_ HANDLE ProcessHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID user32Handle;

        if (user32Handle = PhLoadLibrary(L"user32.dll"))
        {
            GetSystemDpiForProcess_I = PhGetDllBaseProcedureAddress(user32Handle, "GetSystemDpiForProcess", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!GetSystemDpiForProcess_I)
        return USER_DEFAULT_SCREEN_DPI;

    return GetSystemDpiForProcess_I(ProcessHandle);
}

/**
 * Queries whether the system is running in Safe Boot (clean boot) mode.
 *
 * \return TRUE if the system is in Safe Boot mode, otherwise FALSE.
 */
BOOLEAN PhGetSystemSafeBootMode(
    VOID
    )
{
    if (WindowsVersion < WINDOWS_NEW)
    {
        return !!USER_SHARED_DATA->SafeBootMode;
    }

    return !!PhGetSystemMetrics(SM_CLEANBOOT, 0);
}

/**
 * Wrapper for SystemParametersInfo that supports a DPI-aware variant when available.
 *
 * \param Action The SPI_* action to perform.
 * \param Param1 Additional parameter for the action (see SystemParametersInfo docs).
 * \param Param2 Pointer to or buffer for action-specific data.
 * \param DpiValue Optional DPI to pass to SystemParametersInfoForDpi when supported (>0).
 * \return BOOL nonzero on success, zero on failure.
 */
BOOL PhGetSystemParametersInfo(
    _In_ LONG Action,
    _In_ ULONG Param1,
    _Pre_maybenull_ _Post_valid_ PVOID Param2,
    _In_opt_ LONG DpiValue
    )
{
    if (DpiValue > 0 && SystemParametersInfoForDpi_I)
    {
        return SystemParametersInfoForDpi_I(Action, Param1, Param2, 0, DpiValue);
    }

    return SystemParametersInfo(Action, Param1, Param2, 0);
}

/**
 * Inserts a tab into a tab control at the specified index with given text.
 *
 * \param TabControlHandle Handle to the tab control.
 * \param Index Zero-based index to insert the new tab at.
 * \param Text Text label for the new tab.
 * \return Index of the inserted item on success, or an error value on failure.
 */
LONG PhAddTabControlTab(
    _In_ HWND TabControlHandle,
    _In_ LONG Index,
    _In_ PCWSTR Text
    )
{
    TCITEM item;

    item.mask = TCIF_TEXT;
    item.pszText = (PWSTR)Text;

    return TabCtrl_InsertItem(TabControlHandle, Index, &item);
}

/**
 * Retrieves the window text as a referenced PPH_STRING object.
 *
 * This is a convenience wrapper around PhGetWindowTextEx that requests
 * the default behavior (no special flags).
 *
 * \param WindowHandle Window handle whose text is requested.
 * \return A reference to a PPH_STRING. Caller should PhDereferenceObject when done.
 */
PPH_STRING PhGetWindowText(
    _In_ HWND WindowHandle
    )
{
    PPH_STRING text;

    PhGetWindowTextEx(WindowHandle, 0, &text);
    return text;
}

/**
 * Retrieves window text with extended options.
 *
 * If PH_GET_WINDOW_TEXT_INTERNAL is specified the function uses InternalGetWindowText.
 * If PH_GET_WINDOW_TEXT_LENGTH_ONLY is specified only the length is retrieved.
 *
 * \param WindowHandle Window handle to query.
 * \param Flags Combination of PH_GET_WINDOW_TEXT_* flags that control behavior.
 * \param Text Optional out parameter that receives a referenced PPH_STRING when provided.
 * \return Number of characters in the retrieved text (not including terminating NULL).
 */
ULONG PhGetWindowTextEx(
    _In_ HWND WindowHandle,
    _In_ ULONG Flags,
    _Out_opt_ PPH_STRING *Text
    )
{
    PPH_STRING string;
    ULONG length;

    if (Flags & PH_GET_WINDOW_TEXT_INTERNAL)
    {
        if (Flags & PH_GET_WINDOW_TEXT_LENGTH_ONLY)
        {
            WCHAR buffer[32];
            length = InternalGetWindowText(WindowHandle, buffer, sizeof(buffer) / sizeof(WCHAR));
            if (Text) *Text = NULL;
        }
        else
        {
            // TODO: Resize the buffer until we get the entire thing.
            string = PhCreateStringEx(NULL, 256 * sizeof(WCHAR));
            length = InternalGetWindowText(WindowHandle, string->Buffer, (ULONG)string->Length / sizeof(WCHAR) + 1);
            string->Length = length * sizeof(WCHAR);

            if (Text)
                *Text = string;
            else
                PhDereferenceObject(string);
        }

        return length;
    }
    else
    {
        length = GetWindowTextLength(WindowHandle);

        if (length == 0 || (Flags & PH_GET_WINDOW_TEXT_LENGTH_ONLY))
        {
            if (Text)
                *Text = PhReferenceEmptyString();

            return length;
        }

        string = PhCreateStringEx(NULL, length * sizeof(WCHAR));

        if (GetWindowText(WindowHandle, string->Buffer, (ULONG)string->Length / sizeof(WCHAR) + 1))
        {
            if (Text)
                *Text = string;
            else
                PhDereferenceObject(string);

            return length;
        }
        else
        {
            if (Text)
                *Text = PhReferenceEmptyString();

            PhDereferenceObject(string);

            return 0;
        }
    }
}

/**
 * Retrieves window text into a caller-supplied buffer.
 *
 * \param WindowHandle Window handle to query.
 * \param Flags PH_GET_WINDOW_TEXT_INTERNAL to use internal API; otherwise uses GetWindowText.
 * \param Buffer Buffer that receives the text (may be NULL if BufferLength is 0).
 * \param BufferLength Size of Buffer in characters.
 * \param ReturnLength Optional receives the number of characters written (not including NULL).
 * \return STATUS_SUCCESS on success or an appropriate NTSTATUS error code.
 */
NTSTATUS PhGetWindowTextToBuffer(
    _In_ HWND WindowHandle,
    _In_ ULONG Flags,
    _Out_writes_bytes_(BufferLength) PWSTR Buffer,
    _In_opt_ ULONG BufferLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    NTSTATUS status;
    ULONG length;

    if (Flags & PH_GET_WINDOW_TEXT_INTERNAL)
        length = InternalGetWindowText(WindowHandle, Buffer, BufferLength);
    else
        length = GetWindowText(WindowHandle, Buffer, BufferLength);

    if (length == 0)
        status = PhGetLastWin32ErrorAsNtStatus();
    else
        status = STATUS_SUCCESS;

    if (ReturnLength)
        *ReturnLength = length;

    return status;
}

/**
 * Retrieves the class name of a window.
 *
 * \param WindowHandle Window handle to query.
 * \param Buffer Buffer that receives the class name (wide string).
 * \param BufferLength Length of Buffer in characters.
 * \param ReturnLength Optional receives the number of characters written (not including NULL).
 * \return STATUS_SUCCESS on success or an NTSTATUS error on failure.
 */
NTSTATUS PhGetClassName(
    _In_ HWND WindowHandle,
    _Out_writes_bytes_(BufferLength) PWSTR Buffer,
    _In_ ULONG BufferLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    NTSTATUS status;
    LONG length;

    length = GetClassName(WindowHandle, Buffer, BufferLength);

    if (length == 0)
        status = PhGetLastWin32ErrorAsNtStatus();
    else
        status = STATUS_SUCCESS;

    if (ReturnLength)
        *ReturnLength = length;

    return status;
}

/**
 * Retrieves the string for a combobox item.
 *
 * \param WindowHandle Handle of the combobox control.
 * \param Index Zero-based item index or INT_ERROR to use current selection.
 * \return A referenced PPH_STRING on success, PhReferenceEmptyString() for empty string, or NULL on error.
 * \remarks If Index is INT_ERROR the current selection is used.
 */
PPH_STRING PhGetComboBoxString(
    _In_ HWND WindowHandle,
    _In_ LONG Index
    )
{
    PPH_STRING string;
    LONG length;

    if (Index == INT_ERROR)
    {
        Index = ComboBox_GetCurSel(WindowHandle);

        if (Index == CB_ERR)
            return NULL;
    }

    length = ComboBox_GetLBTextLen(WindowHandle, Index);

    if (length == CB_ERR)
        return NULL;
    if (length == 0)
        return PhReferenceEmptyString();

    string = PhCreateStringEx(NULL, length * sizeof(WCHAR));

    if (ComboBox_GetLBText(WindowHandle, Index, string->Buffer) != CB_ERR)
    {
        return string;
    }
    else
    {
        PhDereferenceObject(string);
        return NULL;
    }
}

/**
 * Selects a string in a combobox.
 *
 * \param WindowHandle Handle of the combobox control.
 * \param String String to select.
 * \param Partial If TRUE, selects the first item that matches partially; otherwise performs exact match.
 * \return Index of the selected item, or CB_ERR if not found.
 */
LONG PhSelectComboBoxString(
    _In_ HWND WindowHandle,
    _In_ PCWSTR String,
    _In_ BOOLEAN Partial
    )
{
    if (Partial)
    {
        return ComboBox_SelectString(WindowHandle, INT_ERROR, String);
    }
    else
    {
        LONG index;

        index = ComboBox_FindStringExact(WindowHandle, INT_ERROR, String);

        if (index == CB_ERR)
            return CB_ERR;

        ComboBox_SetCurSel(WindowHandle, index);

        PhInvalidateRect(WindowHandle, NULL, FALSE);

        return index;
    }
}

/**
 * Deletes all strings from a combobox.
 *
 * \param ComboBoxHandle Handle to the combobox control.
 * \param ResetContent If TRUE, calls ComboBox_ResetContent after deleting individual strings.
 */
VOID PhDeleteComboBoxStrings(
    _In_ HWND ComboBoxHandle,
    _In_ BOOLEAN ResetContent
    )
{
    LONG total;

    if ((total = ComboBox_GetCount(ComboBoxHandle)) == CB_ERR)
        return;

    for (LONG i = 0; i < total; i++)
    {
        ComboBox_DeleteString(ComboBoxHandle, i);
    }

    if (ResetContent)
    {
        ComboBox_ResetContent(ComboBoxHandle);
    }
}

/**
 * Retrieves the string for a listbox item.
 *
 * \param WindowHandle Handle of the listbox control.
 * \param Index Zero-based item index or INT_ERROR to use current selection.
 * \return A newly created PPH_STRING on success, or NULL on error/empty. Caller must PhDereferenceObject when done.
 * \remarks If Index is INT_ERROR the current selection is used.
 */
PPH_STRING PhGetListBoxString(
    _In_ HWND WindowHandle,
    _In_ LONG Index
    )
{
    PPH_STRING string;
    LONG length;

    if (Index == INT_ERROR)
    {
        Index = ListBox_GetCurSel(WindowHandle);

        if (Index == LB_ERR)
            return NULL;
    }

    length = ListBox_GetTextLen(WindowHandle, Index);

    if (length == LB_ERR)
        return NULL;
    if (length == 0)
        return NULL;

    string = PhCreateStringEx(NULL, length * sizeof(WCHAR));

    if (ListBox_GetText(WindowHandle, Index, string->Buffer) != LB_ERR)
    {
        return string;
    }
    else
    {
        PhDereferenceObject(string);
        return NULL;
    }
}

/**
 * Loads a bitmap resource and replaces the specified imagelist entry with it.
 *
 * \param ImageList HIMAGELIST to update.
 * \param Index Index of the image to replace.
 * \param InstanceHandle Module instance handle containing the bitmap.
 * \param BitmapName Resource name of the bitmap.
 */
VOID PhSetImageListBitmap(
    _In_ HIMAGELIST ImageList,
    _In_ LONG Index,
    _In_ HINSTANCE InstanceHandle,
    _In_ PCWSTR BitmapName
    )
{
    HBITMAP bitmap;

    bitmap = LoadImage(InstanceHandle, BitmapName, IMAGE_BITMAP, 0, 0, 0);

    if (bitmap)
    {
        PhImageListReplace(ImageList, Index, bitmap, NULL);
        DeleteBitmap(bitmap);
    }
}

/**
 * Hashtable equality function used for shared icon cache.
 *
 * Compares two icon cache entries by instance handle, dimensions, DPI and
 * resource/name. Handles both string and integer resource identifiers.
 *
 * \param Entry1 Pointer to first PHP_ICON_ENTRY.
 * \param Entry2 Pointer to second PHP_ICON_ENTRY.
 * \return TRUE if entries represent the same icon lookup key, otherwise FALSE.
 */
_Function_class_(PH_HASHTABLE_EQUAL_FUNCTION)
static BOOLEAN SharedIconCacheHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPHP_ICON_ENTRY entry1 = Entry1;
    PPHP_ICON_ENTRY entry2 = Entry2;

    if (entry1->InstanceHandle != entry2->InstanceHandle ||
        entry1->Width != entry2->Width ||
        entry1->Height != entry2->Height ||
        entry1->DpiValue != entry2->DpiValue)
    {
        return FALSE;
    }

    if (IS_INTRESOURCE(entry1->Name))
    {
        if (IS_INTRESOURCE(entry2->Name))
            return PtrToUlong(entry1->Name) == PtrToUlong(entry2->Name);
        else
            return FALSE;
    }
    else
    {
        if (!IS_INTRESOURCE(entry2->Name))
            return PhEqualStringZ(entry1->Name, entry2->Name, FALSE);
        else
            return FALSE;
    }
}

/**
 * Hashtable hash function used for shared icon cache.
 *
 * Computes a hash for a PHP_ICON_ENTRY by mixing the name (or resource id),
 * instance handle, dimensions and DPI value.
 *
 * \param Entry Pointer to PHP_ICON_ENTRY.
 * \return Computed hash value.
 */
_Function_class_(PH_HASHTABLE_HASH_FUNCTION)
static ULONG SharedIconCacheHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    PPHP_ICON_ENTRY entry = Entry;
    ULONG nameHash;

    if (IS_INTRESOURCE(entry->Name))
        nameHash = PtrToUlong(entry->Name);
    else
        nameHash = PhHashBytes((PUCHAR)entry->Name, PhCountStringZ(entry->Name));

    return nameHash ^ (PtrToUlong(entry->InstanceHandle) >> 5) ^ (entry->Width << 3) ^ entry->Height ^ entry->DpiValue;
}

/**
 * Loads or returns a shared icon from cache.
 *
 * If PH_LOAD_ICON_SHARED is specified the function will attempt to return
 * a cached shared icon handle. If not found it will load, possibly scale,
 * and optionally insert the icon into the shared cache.
 *
 * \param ImageBaseAddress Optional module base to load the icon from.
 * \param Name The resource name or identifier.
 * \param Flags Flags controlling loading behavior (size, shared, strict, ...).
 * \param Width Desired width (or 0 to use defaults).
 * \param Height Desired height (or 0 to use defaults).
 * \param Dpi DPI value for scaling.
 * \return Handle to an HICON on success, otherwise NULL.
 */
HICON PhLoadIcon(
    _In_opt_ PVOID ImageBaseAddress,
    _In_ PCWSTR Name,
    _In_ ULONG Flags,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ LONG Dpi
    )
{
    PHP_ICON_ENTRY entry;
    PPHP_ICON_ENTRY actualEntry;
    HICON icon = NULL;
    LONG width;
    LONG height;

    if (PhBeginInitOnce(&SharedIconCacheInitOnce))
    {
        SharedIconCacheHashtable = PhCreateHashtable(sizeof(PHP_ICON_ENTRY),
            SharedIconCacheHashtableEqualFunction, SharedIconCacheHashtableHashFunction, 10);
        PhEndInitOnce(&SharedIconCacheInitOnce);
    }

    if (Flags & PH_LOAD_ICON_SHARED)
    {
        PhAcquireQueuedLockExclusive(&SharedIconCacheLock);

        entry.InstanceHandle = ImageBaseAddress;
        entry.Name = Name;
        entry.Width = PhpGetIconEntrySize(Width, Flags);
        entry.Height = PhpGetIconEntrySize(Height, Flags);
        entry.DpiValue = Dpi;
        actualEntry = PhFindEntryHashtable(SharedIconCacheHashtable, &entry);

        if (actualEntry)
        {
            icon = actualEntry->Icon;
            PhReleaseQueuedLockExclusive(&SharedIconCacheLock);
            return icon;
        }
    }

    if (Flags & (PH_LOAD_ICON_SIZE_SMALL | PH_LOAD_ICON_SIZE_LARGE))
    {
        if (Flags & PH_LOAD_ICON_SIZE_SMALL)
        {
            width = PhGetSystemMetrics(SM_CXSMICON, Dpi);
            height = PhGetSystemMetrics(SM_CYSMICON, Dpi);
        }
        else
        {
            width = PhGetSystemMetrics(SM_CXICON, Dpi);
            height = PhGetSystemMetrics(SM_CYICON, Dpi);
        }

        LoadIconWithScaleDown(ImageBaseAddress, Name, width, height, &icon);
    }
    else
    {
        LoadIconWithScaleDown(ImageBaseAddress, Name, Width, Height, &icon);
    }

    if (!icon && !(Flags & PH_LOAD_ICON_STRICT))
    {
        if (Flags & PH_LOAD_ICON_SIZE_SMALL)
        {
            width = PhGetSystemMetrics(SM_CXSMICON, Dpi);
            height = PhGetSystemMetrics(SM_CYSMICON, Dpi);
        }
        else
        {
            width = PhGetSystemMetrics(SM_CXICON, Dpi);
            height = PhGetSystemMetrics(SM_CYICON, Dpi);
        }

        icon = LoadImage(ImageBaseAddress, Name, IMAGE_ICON, width, height, 0);
    }

    if (Flags & PH_LOAD_ICON_SHARED)
    {
        if (icon)
        {
            if (!IS_INTRESOURCE(Name))
                entry.Name = PhDuplicateStringZ(Name);
            entry.Icon = icon;
            PhAddEntryHashtable(SharedIconCacheHashtable, &entry);
        }

        PhReleaseQueuedLockExclusive(&SharedIconCacheLock);
    }

    return icon;
}

/**
 * Gets the default icon used for executable files.
 *
 * \param SmallIcon A variable which receives the small default executable icon. Do not destroy the
 * icon using DestroyIcon(); it is shared between callers.
 * \param LargeIcon A variable which receives the large default executable icon. Do not destroy the
 * icon using DestroyIcon(); it is shared between callers.
 * \param Dpi The DPI used for sizing the returned icons.
 */
BOOLEAN PhGetStockApplicationIconEx(
    _Out_opt_ HICON *SmallIcon,
    _Out_opt_ HICON *LargeIcon,
    _In_ LONG Dpi
    )
{
    HICON smallIcon = NULL;
    HICON largeIcon = NULL;

    // imageres,11 (Windows 10 and above), user32,0 (Vista and above) or shell32,2 (XP) contains
    // the default application icon.

    if (WindowsVersion < WINDOWS_10)
    {
        static CONST PH_STRINGREF imageFileName = PH_STRINGREF_INIT(L"\\SystemRoot\\System32\\user32.dll");

        PhExtractIconEx(
            &imageFileName,
            TRUE,
            0,
            PhGetSystemMetrics(SM_CXICON, Dpi),
            PhGetSystemMetrics(SM_CYICON, Dpi),
            PhGetSystemMetrics(SM_CXSMICON, Dpi),
            PhGetSystemMetrics(SM_CYSMICON, Dpi),
            &largeIcon,
            &smallIcon
            );
    }
    else
    {
        static CONST PH_STRINGREF imageFileName = PH_STRINGREF_INIT(L"\\SystemRoot\\System32\\imageres.dll");

        PhExtractIconEx(
            &imageFileName,
            TRUE,
            11,
            PhGetSystemMetrics(SM_CXICON, Dpi),
            PhGetSystemMetrics(SM_CYICON, Dpi),
            PhGetSystemMetrics(SM_CXSMICON, Dpi),
            PhGetSystemMetrics(SM_CYSMICON, Dpi),
            &largeIcon,
            &smallIcon
            );
    }

    if (!smallIcon)
        smallIcon = PhLoadIcon(NULL, IDI_APPLICATION, PH_LOAD_ICON_SIZE_SMALL, 0, 0, Dpi);
    if (!largeIcon)
        largeIcon = PhLoadIcon(NULL, IDI_APPLICATION, PH_LOAD_ICON_SIZE_LARGE, 0, 0, Dpi);

    if (LargeIcon && SmallIcon)
    {
        if (largeIcon && smallIcon)
        {
            *LargeIcon = largeIcon;
            *SmallIcon = smallIcon;
            return TRUE;
        }

        if (largeIcon)
            DestroyIcon(largeIcon);
        if (smallIcon)
            DestroyIcon(smallIcon);

        return FALSE;
    }

    if (LargeIcon && largeIcon)
    {
        *LargeIcon = largeIcon;
        return TRUE;
    }

    if (SmallIcon && smallIcon)
    {
        *SmallIcon = smallIcon;
        return TRUE;
    }

    if (largeIcon)
        DestroyIcon(largeIcon);
    if (smallIcon)
        DestroyIcon(smallIcon);

    return FALSE;
}

/**
 * Gets the default icon used for executable files at the caller-supplied DPI.
 *
 * \param SmallIcon A variable which receives the small default executable icon. Do not destroy the
 * icon using DestroyIcon(); it is shared between callers.
 * \param LargeIcon A variable which receives the large default executable icon. Do not destroy the
 * icon using DestroyIcon(); it is shared between callers.
 * \param WindowDpi The DPI to size the icons for; typically PhGetWindowDpi(hwnd) of the consumer.
 */
NTSTATUS PhGetStockApplicationIcon(
    _Out_opt_ HICON *SmallIcon,
    _Out_opt_ HICON *LargeIcon,
    _In_ LONG WindowDpi
    )
{
    // Cache one entry per distinct DPI seen so the shared icon contract holds across monitors.
    static struct
    {
        LONG Dpi;
        HICON SmallIcon;
        HICON LargeIcon;
    } cache[4] = { 0 };
    static ULONG cacheNext = 0;
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    HICON smallIcon = NULL;
    HICON largeIcon = NULL;
    ULONG slot;

    for (slot = 0; slot < RTL_NUMBER_OF(cache); slot++)
    {
        if (cache[slot].Dpi == WindowDpi && (cache[slot].SmallIcon || cache[slot].LargeIcon))
        {
            smallIcon = cache[slot].SmallIcon;
            largeIcon = cache[slot].LargeIcon;
            break;
        }
    }

    // This no longer uses SHGetFileInfo because it is *very* slow and causes many other DLLs to be
    // loaded, increasing memory usage. The worst thing about it, however, is that it is horribly
    // incompatible with multi-threading. The first time it is called, it tries to perform some
    // one-time initialization. It guards this with a lock, but when multiple threads try to call
    // the function at the same time, instead of waiting for initialization to finish it simply
    // fails the other threads.

    if (!smallIcon || !largeIcon)
    {
        if (WindowsVersion < WINDOWS_10)
        {
            // imageres,11 (Windows 10 and above), user32,0 (Vista and above) or shell32,2 (XP) contains
            // the default application icon.

            static CONST PH_STRINGREF imageFileName = PH_STRINGREF_INIT(L"\\SystemRoot\\System32\\user32.dll");

            status = PhExtractIconEx(
                &imageFileName,
                TRUE,
                11,
                PhGetSystemMetrics(SM_CXICON, WindowDpi),
                PhGetSystemMetrics(SM_CYICON, WindowDpi),
                PhGetSystemMetrics(SM_CXSMICON, WindowDpi),
                PhGetSystemMetrics(SM_CYSMICON, WindowDpi),
                &largeIcon,
                &smallIcon
                );
        }
        else
        {
            static CONST PH_STRINGREF imageFileName = PH_STRINGREF_INIT(L"\\SystemRoot\\System32\\imageres.dll");

            status = PhExtractIconEx(
                &imageFileName,
                TRUE,
                11,
                PhGetSystemMetrics(SM_CXICON, WindowDpi),
                PhGetSystemMetrics(SM_CYICON, WindowDpi),
                PhGetSystemMetrics(SM_CXSMICON, WindowDpi),
                PhGetSystemMetrics(SM_CYSMICON, WindowDpi),
                &largeIcon,
                &smallIcon
                );
        }

        if (!smallIcon)
            smallIcon = PhLoadIcon(NULL, IDI_APPLICATION, PH_LOAD_ICON_SIZE_SMALL, 0, 0, WindowDpi);
        if (!largeIcon)
            largeIcon = PhLoadIcon(NULL, IDI_APPLICATION, PH_LOAD_ICON_SIZE_LARGE, 0, 0, WindowDpi);

        // Insert into the next round-robin slot, freeing whatever was there.
        slot = cacheNext % RTL_NUMBER_OF(cache);
        cacheNext++;

        if (cache[slot].SmallIcon)
            DestroyIcon(cache[slot].SmallIcon);
        if (cache[slot].LargeIcon)
            DestroyIcon(cache[slot].LargeIcon);

        cache[slot].Dpi = WindowDpi;
        cache[slot].SmallIcon = smallIcon;
        cache[slot].LargeIcon = largeIcon;
    }

    if (LargeIcon && SmallIcon)
    {
        if (largeIcon && smallIcon)
        {
            *LargeIcon = largeIcon;
            *SmallIcon = smallIcon;
            return STATUS_SUCCESS;
        }

        if (largeIcon)
            DestroyIcon(largeIcon);
        if (smallIcon)
            DestroyIcon(smallIcon);

        return status;
    }

    if (LargeIcon && largeIcon)
    {
        *LargeIcon = largeIcon;
        return STATUS_SUCCESS;
    }

    if (SmallIcon && smallIcon)
    {
        *SmallIcon = smallIcon;
        return STATUS_SUCCESS;
    }

    if (largeIcon)
        DestroyIcon(largeIcon);
    if (smallIcon)
        DestroyIcon(smallIcon);

    return status;
}

//HICON PhGetFileShellIcon(
//    _In_opt_ PWSTR FileName,
//    _In_opt_ PWSTR DefaultExtension,
//    _In_ BOOLEAN LargeIcon
//    )
//{
//    SHFILEINFO fileInfo;
//    ULONG iconFlag;
//    HICON icon;
//
//    if (DefaultExtension && PhEqualStringZ(DefaultExtension, L".exe", TRUE))
//    {
//        // Special case for executable files (see above for reasoning).
//
//        icon = NULL;
//
//        if (FileName)
//        {
//            PhExtractIcon(
//                FileName,
//                LargeIcon ? &icon : NULL,
//                !LargeIcon ? &icon : NULL
//                );
//        }
//
//        if (!icon)
//        {
//            PhGetStockApplicationIcon(
//                !LargeIcon ? &icon : NULL,
//                LargeIcon ? &icon : NULL
//                );
//
//            if (icon)
//                icon = CopyIcon(icon);
//        }
//
//        return icon;
//    }
//
//    iconFlag = LargeIcon ? SHGFI_LARGEICON : SHGFI_SMALLICON;
//    icon = NULL;
//    memset(&fileInfo, 0, sizeof(SHFILEINFO));
//
//    if (FileName && SHGetFileInfo(
//        FileName,
//        0,
//        &fileInfo,
//        sizeof(SHFILEINFO),
//        SHGFI_ICON | iconFlag
//        ))
//    {
//        icon = fileInfo.hIcon;
//    }
//
//    if (!icon && DefaultExtension)
//    {
//        memset(&fileInfo, 0, sizeof(SHFILEINFO));
//
//        if (SHGetFileInfo(
//            DefaultExtension,
//            FILE_ATTRIBUTE_NORMAL,
//            &fileInfo,
//            sizeof(SHFILEINFO),
//            SHGFI_ICON | iconFlag | SHGFI_USEFILEATTRIBUTES
//            ))
//            icon = fileInfo.hIcon;
//    }
//
//    return icon;
//}

/**
 * Sets clipboard data for the specified format.
 *
 * \param WindowHandle Owner window for OpenClipboard (may be NULL).
 * \param Format Clipboard format identifier (e.g. CF_UNICODETEXT).
 * \param Data Handle to  the data to place on the clipboard.
 */
VOID PhpSetClipboardData(
    _In_ HWND WindowHandle,
    _In_ ULONG Format,
    _In_ HANDLE Data
    )
{
    if (OpenClipboard(WindowHandle))
    {
        if (!EmptyClipboard())
            goto Fail;

        if (!SetClipboardData(Format, Data))
            goto Fail;

        CloseClipboard();

        return;
    }

Fail:
    GlobalFree(Data);
}

/**
 * Copies a unicode string into the clipboard as CF_UNICODETEXT.
 *
 * \param WindowHandle Owner window used for OpenClipboard (may be NULL).
 * \param String Pointer to a PH_STRINGREF describing the unicode buffer and length in bytes.
 */
VOID PhSetClipboardString(
    _In_ HWND WindowHandle,
    _In_ PCPH_STRINGREF String
    )
{
    HANDLE data;
    PVOID memory;

    data = GlobalAlloc(GMEM_MOVEABLE, String->Length + sizeof(UNICODE_NULL));
    memory = GlobalLock(data);

    memcpy(memory, String->Buffer, String->Length);
    *(PWCHAR)PTR_ADD_OFFSET(memory, String->Length) = UNICODE_NULL;

    GlobalUnlock(memory);

    PhpSetClipboardData(WindowHandle, CF_UNICODETEXT, data);
}

/**
 * Retrieves a unicode string from the clipboard (CF_UNICODETEXT). If the clipboard does not
 * contain CF_UNICODETEXT, or it cannot be opened, a reference to the empty string is returned.
 *
 * \param WindowHandle Owner window used for OpenClipboard (may be NULL).
 * \return Referenced PPH_STRING containing the clipboard text.
 */
PPH_STRING PhGetClipboardString(
    _In_ HWND WindowHandle
    )
{
    PPH_STRING string;
    HGLOBAL data;

    string = PhReferenceEmptyString();

    if (!IsClipboardFormatAvailable(CF_UNICODETEXT))
        return string;

    if (!OpenClipboard(WindowHandle))
        return string;

    data = GetClipboardData(CF_UNICODETEXT);
    if (data)
    {
        PVOID str;

        str = GlobalLock(data);
        if (str)
        {
            PhMoveReference(&string, PhCreateString(str));
            GlobalUnlock(data);
        }
    }

    CloseClipboard();

    return string;
}

/**
 * Creates a dialog from a dialog-template resource copying the template.
 *
 * This allows modifying the copied template (style) prior to creating the
 * dialog. The allocated template copy is freed after CreateDialogIndirectParam
 * returns.
 *
 * \param Parent Parent window handle for the dialog.
 * \param Style Style bits to apply to the dialog template.
 * \param Instance Module instance whose resources contain the template.
 * \param Template Resource name of the dialog template.
 * \param DialogProc Dialog procedure for the new dialog.
 * \param Parameter Optional parameter passed to DialogProc via lParam.
 * \return HWND of the created dialog on success, or NULL on failure.
 */
HWND PhCreateDialogFromTemplate(
    _In_ HWND Parent,
    _In_ ULONG Style,
    _In_ PVOID Instance,
    _In_ PCWSTR Template,
    _In_ DLGPROC DialogProc,
    _In_ PVOID Parameter
    )
{
    PDLGTEMPLATEEX dialogTemplate;
    HWND dialogHandle;

    if (!NT_SUCCESS(PhLoadResourceCopy(Instance, Template, RT_DIALOG, NULL, &dialogTemplate)))
        return NULL;

    if (dialogTemplate->signature == USHRT_MAX)
    {
        dialogTemplate->style = Style;
    }
    else
    {
        ((DLGTEMPLATE *)dialogTemplate)->style = Style;
    }

    dialogHandle = CreateDialogIndirectParam(
        Instance,
        (DLGTEMPLATE *)dialogTemplate,
        Parent,
        DialogProc,
        (LPARAM)Parameter
        );

    PhFree(dialogTemplate);

    return dialogHandle;
}

/**
 * Creates a dialog from a dialog-template resource.
 *
 * \param Instance Module instance whose resources contain the dialog template.
 * \param Template Resource name of the dialog template.
 * \param ParentWindow Optional parent window handle.
 * \param DialogProc Dialog procedure for the dialog.
 * \param Parameter Optional parameter passed to DialogProc via lParam.
 * \return HWND of the created dialog on success, or NULL on failure.
 */
HWND PhCreateDialog(
    _In_ PVOID Instance,
    _In_ PCWSTR Template,
    _In_opt_ HWND ParentWindow,
    _In_ DLGPROC DialogProc,
    _In_opt_ PVOID Parameter
    )
{
    PDLGTEMPLATEEX dialogTemplate;
    HWND dialogHandle;

    if (!NT_SUCCESS(PhLoadResource(Instance, Template, RT_DIALOG, NULL, &dialogTemplate)))
        return NULL;

    dialogHandle = CreateDialogIndirectParam(
        Instance,
        (LPDLGTEMPLATE)dialogTemplate,
        ParentWindow,
        DialogProc,
        (LPARAM)Parameter
        );

    return dialogHandle;
}

/**
 * Creates a window with extended styles.
 *
 * \param ClassName Window class name.
 * \param WindowName Window title (may be NULL).
 * \param Style Window style flags.
 * \param ExStyle Extended window style flags.
 * \param X Initial x position.
 * \param Y Initial y position.
 * \param Width Initial width.
 * \param Height Initial height.
 * \param ParentWindow Optional parent or owner window handle.
 * \param MenuHandle Optional menu or child-control identifier.
 * \param InstanceHandle Optional module instance handle.
 * \param Parameter Optional creation parameter passed to WM_CREATE.
 * \return HWND of the created window, or NULL on failure.
 */
HWND PhCreateWindowEx(
    _In_ PCWSTR ClassName,
    _In_opt_ PCWSTR WindowName,
    _In_ ULONG Style,
    _In_ ULONG ExStyle,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_opt_ HWND ParentWindow,
    _In_opt_ HMENU MenuHandle,
    _In_opt_ PVOID InstanceHandle,
    _In_opt_ PVOID Parameter
    )
{
    HWND windowHandle;

    windowHandle = CreateWindowEx(
        ExStyle,
        ClassName,
        WindowName,
        Style,
        X,
        Y,
        Width,
        Height,
        ParentWindow,
        MenuHandle,
        InstanceHandle,
        Parameter
        );

    return windowHandle;
}

/**
 * Creates a message-only window.
 *
 * \return HWND of the created message window or NULL on failure.
 */
HWND PhCreateMessageWindow(
    VOID
    )
{
    HWND windowHandle;

    windowHandle = CreateWindowEx(
        0,
        L"Message",
        NULL,
        0,
        0, 0, 0, 0,
        HWND_MESSAGE,
        NULL,
        NULL,
        NULL
        );

    return windowHandle;
}

/**
 * Displays a modal dialog box from a dialog-template resource.
 *
 * \param Instance Module instance whose resources contain the dialog template.
 * \param Template Resource name of the dialog template.
 * \param ParentWindow Optional parent window handle.
 * \param DialogProc Dialog procedure for the dialog.
 * \param Parameter Optional parameter passed to DialogProc via lParam.
 * \return Dialog result (as returned by DialogBoxIndirectParam) or INT_ERROR on failure.
 */
INT_PTR PhDialogBox(
    _In_ PVOID Instance,
    _In_ PCWSTR Template,
    _In_opt_ HWND ParentWindow,
    _In_ DLGPROC DialogProc,
    _In_opt_ PVOID Parameter
    )
{
    PDLGTEMPLATEEX dialogTemplate;
    INT_PTR dialogResult;

    if (!NT_SUCCESS(PhLoadResource(Instance, Template, RT_DIALOG, NULL, &dialogTemplate)))
        return INT_ERROR;

    dialogResult = DialogBoxIndirectParam(
        Instance,
        (LPDLGTEMPLATE)dialogTemplate,
        ParentWindow,
        DialogProc,
        (LPARAM)Parameter
        );

    return dialogResult;
}

/**
 * Loads a menu resource by name from a module.
 *
 * \param DllBase Module base (mapped image or HMODULE) containing the menu resource.
 * \param MenuName Resource name of the menu to load.
 * \return HMENU created from the menu template, or NULL on failure.
 */
HMENU PhLoadMenu(
    _In_ PVOID DllBase,
    _In_ PCWSTR MenuName
    )
{
    LPMENUTEMPLATE templateBuffer;

    if (NT_SUCCESS(PhLoadResource(
        DllBase,
        MenuName,
        RT_MENU,
        NULL,
        &templateBuffer
        )))
    {
        return LoadMenuIndirect(templateBuffer);
    }

    return NULL;
}

/**
 * Property-sheet window procedure used to provide consistent behaviour across
 * property-sheets created by the library.
 *
 * This procedure is installed as a wrapper that:
 * - Restores the previous window procedure on WM_NCDESTROY.
 * - Forwards WM_KEYDOWN messages to the current page to allow page-level key handling.
 * - Prevents the hidden OK button from closing the dialog when activated.
 *
 * \param hwnd Property sheet window handle.
 * \param uMsg Window message.
 * \param wParam WPARAM.
 * \param lParam LPARAM.
 * \return Result from the original window procedure or message-specific result.
 */
LRESULT CALLBACK PhDefaultPropSheetWindowProcedure(
    _In_ HWND hwnd,
    _In_ UINT uMsg,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    WNDPROC oldWndProc;

    oldWndProc = PhGetWindowContext(hwnd, 0xF);

    if (!oldWndProc)
        return 0;

    switch (uMsg)
    {
    case WM_NCDESTROY:
        {
            PhSetWindowProcedure(hwnd, oldWndProc);
            PhRemoveWindowContext(hwnd, 0xF);
        }
        break;
    case WM_SYSCOMMAND:
        {
            switch (wParam & 0xFFF0)
            {
            case SC_CLOSE:
                {
                    PostMessage(hwnd, WM_CLOSE, 0, 0);
                    return 0;
                }
                break;
            }
        }
        break;
    case WM_COMMAND:
        {
            switch (GET_WM_COMMAND_ID(wParam, lParam))
            {
            case IDOK:
                // Prevent the OK button from working (even though
                // it's already hidden). This prevents the Enter
                // key from closing the dialog box.
                return 0;
            }
        }
        break;
    case WM_KEYDOWN: // forward key messages
        {
            HWND pageWindowHandle;

            if (pageWindowHandle = PropSheet_GetCurrentPageHwnd(hwnd))
            {
                if (SendMessage(pageWindowHandle, uMsg, wParam, lParam))
                {
                    return TRUE;
                }
            }
        }
        break;
    case WM_DPICHANGED:
        {
            // The COMCTL32 propsheet wndproc does not reliably apply the OS-suggested rect on
            // a cross-monitor drag — for service-properties-style propsheets this collapses the
            // window to a near-degenerate size (~28x31 px going 144 DPI -> 96 DPI). Apply the
            // suggested rect ourselves. (dmex)
            PRECT CONST newRect = (PRECT)lParam;

            CallWindowProc(oldWndProc, hwnd, uMsg, wParam, lParam);

            SetWindowPos(
                hwnd,
                NULL,
                newRect->left,
                newRect->top,
                newRect->right - newRect->left,
                newRect->bottom - newRect->top,
                SWP_NOZORDER | SWP_NOACTIVATE
                );

            return 0;
        }
        break;
    }

    return CallWindowProc(oldWndProc, hwnd, uMsg, wParam, lParam);
}

/**
 * Property-sheet callback used to initialise property-sheets created by the
 * library. Sets up the wrapper window procedure and hides the OK button.
 *
 * \param hwndDlg Property sheet window handle.
 * \param uMsg Callback message (PSCB_INITIALIZED expected).
 * \param lParam Additional parameter (unused).
 * \return 0 always.
 */
INT CALLBACK PhModalPropSheetWindowProcedure(
    _In_ HWND hwndDlg,
    _In_ UINT uMsg,
    _In_ LPARAM lParam
    )
{
    switch (uMsg)
    {
    case PSCB_INITIALIZED:
        {
            PhSetWindowContext(hwndDlg, 0xF, (PVOID)PhGetWindowProcedure(hwndDlg));
            PhSetWindowProcedure(hwndDlg, PhDefaultPropSheetWindowProcedure);

            // Hide the OK button.
            ShowWindow(GetDlgItem(hwndDlg, IDOK), SW_HIDE);
            // Set the Cancel button's text to "Close".
            PhSetDialogItemText(hwndDlg, IDCANCEL, L"Close");
        }
        break;
    }

    return 0;
}

/**
 * Displays a property sheet using a custom message loop to avoid a known
 * PropertySheet bug which may discard WM_QUIT in rare cases.
 *
 * The function temporarily disables/enables the top level owner window and
 * pumps messages until the sheet closes. An automatic pool is created and
 * drained on each loop iteration to manage transient allocations.
 *
 * \param Header Pointer to a PROPSHEETHEADER structure describing the property sheet.
 * \return TRUE on success, FALSE on failure.
 */
BOOLEAN PhModalPropertySheet(
    _Inout_ PROPSHEETHEADER *Header
    )
{
    // PropertySheet incorrectly discards WM_QUIT messages in certain cases, so we will use our own
    // message loop. An example of this is when GetMessage (called by PropertySheet's message loop)
    // dispatches a message directly from kernel-mode that causes the property sheet to close. In
    // that case PropertySheet will retrieve the WM_QUIT message but will ignore it because of its
    // buggy logic.

    // This is also a good opportunity to introduce an auto-pool.

    PH_AUTO_POOL autoPool;
    HWND oldFocus;
    HWND topLevelOwner;
    HWND hwnd;
    BOOL result;
    MSG message;

    PhInitializeAutoPool(&autoPool);

    oldFocus = GetFocus();
    topLevelOwner = Header->hwndParent;

    while (topLevelOwner && (PhGetWindowStyle(topLevelOwner) & WS_CHILD))
        topLevelOwner = GetParent(topLevelOwner);

    if (topLevelOwner && (topLevelOwner == GetDesktopWindow() || EnableWindow(topLevelOwner, FALSE)))
        topLevelOwner = NULL;

    Header->dwFlags |= PSH_MODELESS;
    // Allow to close other modeless property sheets (ex. Handle properties) by clicking the X on
    // the taskbar window thumbnail, also forward key messages (Dart Vanya)
    if (!Header->pfnCallback)
    {
        Header->dwFlags |= PSH_USECALLBACK;
        Header->pfnCallback = PhModalPropSheetWindowProcedure;
    }

    hwnd = (HWND)PropertySheet(Header);

    if (!hwnd)
    {
        if (topLevelOwner)
            EnableWindow(topLevelOwner, TRUE);

        return FALSE;
    }

    while (result = GetMessage(&message, NULL, 0, 0))
    {
        if (result == INT_ERROR)
            break;

        if (!PropSheet_IsDialogMessage(hwnd, &message))
        {
            TranslateMessage(&message);
            DispatchMessage(&message);
        }

        PhDrainAutoPool(&autoPool);

        // Destroy the window when necessary.
        if (!PropSheet_GetCurrentPageHwnd(hwnd))
            break;
    }

    if (result == 0)
        PostQuitMessage((INT)message.wParam);
    if (Header->hwndParent && GetActiveWindow() == hwnd)
        SetActiveWindow(Header->hwndParent);
    if (topLevelOwner)
        EnableWindow(topLevelOwner, TRUE);
    if (oldFocus && IsWindow(oldFocus))
        SetFocus(oldFocus);

    DestroyWindow(hwnd);
    PhDeleteAutoPool(&autoPool);

    return TRUE;
}

#if PH_LAYOUT_MANAGER_V2
#define PHP_LAYOUT_MANAGER_IN_PROGRESS 0x1
#define PHP_LAYOUT_MANAGER_LAYOUT_PENDING 0x2

/**
 * Initializes a the root layout item instance for the specified window.
 *
 * \param Manager Pointer to the PH_LAYOUT_MANAGER to initialize.
 * \param RootWindowHandle Handle of the root window for layout operations.
 * \return TRUE on success, FALSE on failure.
 */
BOOLEAN PhInitializeLayoutManager(
    _Out_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND RootWindowHandle
    )
{
    PH_LAYOUT_MANAGER manager;

    memset(&manager, 0, sizeof(PH_LAYOUT_MANAGER));

    manager.List = PhCreateList(4);
    manager.WindowDpi = PhGetWindowDpi(RootWindowHandle);

    manager.RootItem.Handle = RootWindowHandle;
    manager.RootItem.ParentItem = NULL;
    manager.RootItem.LayoutParentItem = NULL;
    manager.RootItem.LayoutNumber = 0;
    manager.RootItem.NumberOfChildren = 0;
    manager.RootItem.DeferHandle = NULL;

    if (!PhGetClientRect(RootWindowHandle, &manager.RootItem.Rect))
    {
        PhDereferenceObject(manager.List);
        return FALSE;
    }

    PhGetSizeDpiValue(&manager.RootItem.Rect, manager.WindowDpi, FALSE);

    // The root window style is declared by the dialog template or CreateWindowEx
    // and determines the invalidation strategy used by PhLayoutManagerLayout. (dmex)
    manager.ClipChildren = BooleanFlagOn(PhGetWindowStyle(RootWindowHandle), WS_CLIPCHILDREN);

    *Manager = manager;

    return TRUE;
}

/**
 * Destroys a layout manager created by PhInitializeLayoutManager.
 * \param Manager Pointer to the PH_LAYOUT_MANAGER to delete.
 */
VOID PhDeleteLayoutManager(
    _Inout_ PPH_LAYOUT_MANAGER Manager
    )
{
    ULONG i;

    if (!Manager->List)
        return;

    for (i = 0; i < Manager->List->Count; i++)
        PhFree(Manager->List->Items[i]);

    PhDereferenceObject(Manager->List);
    memset(Manager, 0, sizeof(PH_LAYOUT_MANAGER));
}

/**
 * Adds a layout item for a window using default margin (zero).
 *
 * Convenience wrapper around PhAddLayoutItemEx which passes a zero margin.
 *
 * \param Manager Pointer to the layout manager.
 * \param Handle Window handle to manage.
 * \param ParentItem Optional parent layout item; if NULL the root item is used.
 * \param Anchor Anchor flags controlling layout behaviour.
 * \return Pointer to the newly created PPH_LAYOUT_ITEM, or NULL on failure (e.g. the window rect could not be queried).
 */
PPH_LAYOUT_ITEM PhAddLayoutItem(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor
    )
{
    PPH_LAYOUT_ITEM layoutItem;
    RECT dummy = { 0 };

    layoutItem = PhAddLayoutItemEx(
        Manager,
        Handle,
        ParentItem,
        Anchor,
        &dummy
        );

    if (!layoutItem)
        return NULL;

    layoutItem->Margin = layoutItem->Rect;
    PhConvertRect(&layoutItem->Margin, &layoutItem->ParentItem->Rect);

    if (layoutItem->ParentItem != layoutItem->LayoutParentItem)
    {
        // Fix the margin because the item has a dummy parent. They share the same layout parent item.
        layoutItem->Margin.top -= layoutItem->ParentItem->Rect.top;
        layoutItem->Margin.left -= layoutItem->ParentItem->Rect.left;
        layoutItem->Margin.right = layoutItem->ParentItem->Margin.right;
        layoutItem->Margin.bottom = layoutItem->ParentItem->Margin.bottom;
    }

    return layoutItem;
}

/**
 * Adds a layout item with explicit margin values.
 *
 * \param Manager Pointer to the layout manager.
 * \param Handle Window handle to manage.
 * \param ParentItem Optional parent layout item; if NULL the root item is used.
 * \param Anchor Anchor flags controlling layout behaviour.
 * \param Margin Pointer to a RECT that specifies the margin in pixels at
 * Manager->WindowDpi. Use PhAddLayoutItemExLogical for a margin copied from
 * an existing PH_LAYOUT_ITEM.
 * \return Pointer to the newly created PPH_LAYOUT_ITEM.
 */
PPH_LAYOUT_ITEM PhAddLayoutItemEx(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor,
    _In_ PRECT Margin
    )
{
    PPH_LAYOUT_ITEM item;

    if (!Manager->List)
        return NULL;

    if (ParentItem)
    {
        BOOLEAN parentFound;
        ULONG i;

        parentFound = ParentItem == &Manager->RootItem;

        for (i = 0; !parentFound && i < Manager->List->Count; i++)
        {
            parentFound = Manager->List->Items[i] == ParentItem;
        }

        if (!parentFound)
            return NULL;
    }
    else
    {
        ParentItem = &Manager->RootItem;
    }

    item = PhAllocateZero(sizeof(PH_LAYOUT_ITEM));
    item->Handle = Handle;
    item->ParentItem = ParentItem;
    item->LayoutParentItem = ParentItem;
    item->LayoutNumber = Manager->LayoutNumber;
    item->NumberOfChildren = 0;
    item->DeferHandle = NULL;
    item->Anchor = Anchor;
    item->Margin = *Margin;
    PhGetMarginDpiValue(&item->Margin, Manager->WindowDpi, FALSE);

    while (FlagOn(item->LayoutParentItem->Anchor, PH_LAYOUT_DUMMY_MASK) && item->LayoutParentItem->LayoutParentItem)
    {
        item->LayoutParentItem = item->LayoutParentItem->LayoutParentItem;
    }

    if (!PhGetWindowRect(Handle, &item->Rect))
    {
        // Window is in an unexpected state (e.g. already destroyed).
        // Caller cannot do anything sensible with an item that has no rect.
        PhFree(item);
        return NULL;
    }

    item->LayoutParentItem->NumberOfChildren++;

    MapWindowRect(HWND_DESKTOP, item->LayoutParentItem->Handle, &item->Rect);

    if (FlagOn(item->Anchor, PH_LAYOUT_TAB_CONTROL))
    {
        // We want to convert the tab control rectangle to the tab page display rectangle.
        TabCtrl_AdjustRect(Handle, FALSE, &item->Rect);
    }

    PhGetSizeDpiValue(&item->Rect, Manager->WindowDpi, FALSE);

    PhAddItemList(Manager->List, item);

    if (FlagOn(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_IN_PROGRESS))
    {
        SetFlag(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_LAYOUT_PENDING);
    }

    return item;
}

/**
 * Adds the two layout items required to manage a tab control.
 *
 * This adds:
 *  - The tab control itself with PH_ANCHOR_ALL | PH_LAYOUT_IMMEDIATE_RESIZE
 *    so the window is resized synchronously and subsequent TabCtrl_AdjustRect
 *    calls return the updated content rect.
 *  - A dummy item (PH_LAYOUT_TAB_CONTROL) whose Rect tracks the tab page
 *    client area. Use this as the ParentItem when adding child controls
 *    that live on tab pages.
 *
 * Order is critical: the IMMEDIATE_RESIZE item must precede the dummy so
 * that SetWindowPos on the tab control happens before the dummy's
 * TabCtrl_AdjustRect query during PhLayoutManagerLayout.
 *
 * \param Manager Pointer to the layout manager.
 * \param TabControlHandle Handle of the SysTabControl32 window.
 * \param TabControlItem Optionally receives the layout item for the tab control window.
 * \param TabPageItem Receives the dummy parent item for tab page children.
 * \return TRUE on success, FALSE on failure.
 */
BOOLEAN PhAddTabControlLayoutItem(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND TabControlHandle,
    _Out_opt_ PPH_LAYOUT_ITEM *TabControlItem,
    _Out_ PPH_LAYOUT_ITEM *TabPageItem
    )
{
    PPH_LAYOUT_ITEM tabControlItem;
    PPH_LAYOUT_ITEM tabPageItem;

    tabControlItem = PhAddLayoutItem(
        Manager,
        TabControlHandle,
        NULL,
        PH_ANCHOR_ALL | PH_LAYOUT_IMMEDIATE_RESIZE
        );

    if (!tabControlItem)
        return FALSE;

    tabPageItem = PhAddLayoutItem(
        Manager,
        TabControlHandle,
        NULL,
        PH_LAYOUT_TAB_CONTROL
        );

    if (!tabPageItem)
    {
        assert(Manager->List->Items[Manager->List->Count - 1] == tabControlItem);

        Manager->RootItem.NumberOfChildren--;
        PhRemoveItemList(Manager->List, Manager->List->Count - 1);
        PhFree(tabControlItem);

        return FALSE;
    }

    if (TabControlItem)
        *TabControlItem = tabControlItem;
    *TabPageItem = tabPageItem;

    return TRUE;
}

typedef struct _PHP_LAYOUT_BATCH
{
    PPH_LAYOUT_ITEM ParentItem;
    HDWP DeferHandle;
    BOOLEAN Failed;
} PHP_LAYOUT_BATCH, *PPHP_LAYOUT_BATCH;

/**
 * Performs layout calculations for a single layout item and its parents.
 *
 * \param Manager Pointer to the layout manager.
 * \param Item Pointer to the layout item to layout.
 */
BOOLEAN PhpLayoutItemLayout(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _Inout_ PPH_LAYOUT_ITEM Item
    )
{
    RECT margin;
    RECT rect;
    LONG diff;
    BOOLEAN hasDummyParent;

    // The root item's LayoutNumber is reserved for layout-manager state.
    if (!Item->ParentItem)
        return TRUE;

    if (Item->LayoutNumber == Manager->LayoutNumber)
        return TRUE;

    if (!PhpLayoutItemLayout(Manager, Item->ParentItem))
        return FALSE;

    if (Item->ParentItem != Item->LayoutParentItem)
    {
        if (!PhpLayoutItemLayout(Manager, Item->LayoutParentItem))
            return FALSE;

        hasDummyParent = TRUE;
    }
    else
    {
        hasDummyParent = FALSE;
    }

    if (!PhGetWindowRect(Item->Handle, &Item->Rect))
        return FALSE;

    MapWindowRect(HWND_DESKTOP, Item->LayoutParentItem->Handle, &Item->Rect);

    if (FlagOn(Item->Anchor, PH_LAYOUT_TAB_CONTROL))
    {
        // We want to convert the tab control rectangle to the tab page display rectangle.
        TabCtrl_AdjustRect(Item->Handle, FALSE, &Item->Rect);
    }

    PhGetSizeDpiValue(&Item->Rect, Manager->WindowDpi, FALSE);

    if (Item->Rect.right < Item->Rect.left)
        Item->Rect.right = Item->Rect.left;
    if (Item->Rect.bottom < Item->Rect.top)
        Item->Rect.bottom = Item->Rect.top;

    if (!FlagOn(Item->Anchor, PH_LAYOUT_DUMMY_MASK))
    {
        margin = Item->Margin;
        rect = Item->Rect;

        // Convert right/bottom into margins to make the calculations
        // easier.
        PhConvertRect(&rect, &Item->LayoutParentItem->Rect);

        if (!FlagOn(Item->Anchor, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT))
        {
            // Neither side anchored: keep the item horizontally centered
            // within the parent's new width while preserving the item's
            // current width.
            LONG layoutParentWidth;
            LONG parentLeft;
            LONG parentWidth;
            LONG itemWidth;
            LONG newLeft;

            layoutParentWidth = Item->LayoutParentItem->Rect.right - Item->LayoutParentItem->Rect.left;

            if (hasDummyParent)
            {
                parentLeft = Item->ParentItem->Rect.left;
                parentWidth = Item->ParentItem->Rect.right - Item->ParentItem->Rect.left;
            }
            else
            {
                parentLeft = 0;
                parentWidth = layoutParentWidth;
            }

            if (parentWidth < 0)
                parentWidth = 0;

            itemWidth = layoutParentWidth - rect.left - rect.right;

            if (itemWidth < 0)
                itemWidth = 0;

            newLeft = parentLeft + (parentWidth - itemWidth) / 2;

            rect.left = newLeft;
            rect.right = layoutParentWidth - (newLeft + itemWidth);
        }
        else if (FlagOn(Item->Anchor, PH_ANCHOR_RIGHT))
        {
            if (FlagOn(Item->Anchor, PH_ANCHOR_LEFT))
            {
                rect.left = (hasDummyParent ? Item->ParentItem->Rect.left : 0) + margin.left;
                rect.right = margin.right;
            }
            else
            {
                diff = margin.right - rect.right;

                rect.left -= diff;
                rect.right += diff;
            }
        }

        if (!FlagOn(Item->Anchor, PH_ANCHOR_TOP | PH_ANCHOR_BOTTOM))
        {
            // Neither side anchored: keep the item vertically centered
            // within the parent's new height while preserving the item's
            // current height.
            LONG layoutParentHeight;
            LONG parentTop;
            LONG parentHeight;
            LONG itemHeight;
            LONG newTop;

            layoutParentHeight = Item->LayoutParentItem->Rect.bottom - Item->LayoutParentItem->Rect.top;

            if (hasDummyParent)
            {
                parentTop = Item->ParentItem->Rect.top;
                parentHeight = Item->ParentItem->Rect.bottom - Item->ParentItem->Rect.top;
            }
            else
            {
                parentTop = 0;
                parentHeight = layoutParentHeight;
            }

            if (parentHeight < 0)
                parentHeight = 0;

            itemHeight = layoutParentHeight - rect.top - rect.bottom;

            if (itemHeight < 0)
                itemHeight = 0;

            newTop = parentTop + (parentHeight - itemHeight) / 2;

            rect.top = newTop;
            rect.bottom = layoutParentHeight - (newTop + itemHeight);
        }
        else if (FlagOn(Item->Anchor, PH_ANCHOR_BOTTOM))
        {
            if (FlagOn(Item->Anchor, PH_ANCHOR_TOP))
            {
                // tab control hack
                rect.top = (hasDummyParent ? Item->ParentItem->Rect.top : 0) + margin.top;
                rect.bottom = margin.bottom;
            }
            else
            {
                diff = margin.bottom - rect.bottom;

                rect.top -= diff;
                rect.bottom += diff;
            }
        }

        // Convert the right/bottom back into co-ordinates.
        PhConvertRect(&rect, &Item->LayoutParentItem->Rect);

        if (rect.right < rect.left)
            rect.right = rect.left;
        if (rect.bottom < rect.top)
            rect.bottom = rect.top;

        Item->Rect = rect;

        if (FlagOn(Item->Anchor, PH_LAYOUT_IMMEDIATE_RESIZE))
        {
            // This is needed for tab controls, so that TabCtrl_AdjustRect will give us an
            // up-to-date result. SWP_NOREDRAW suppresses the tab-frame repaint that would
            // otherwise flash before the deferred children settle into their new positions.
            // A single RedrawWindow is issued in PhLayoutManagerLayout after the batch flushes.
            PhGetSizeDpiValue(&rect, Manager->WindowDpi, TRUE);

            if (!SetWindowPos(
                Item->Handle,
                HWND_DESKTOP,
                rect.left,
                rect.top,
                rect.right - rect.left,
                rect.bottom - rect.top,
                SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOREDRAW
                ))
            {
                return FALSE;
            }
        }
    }

    Item->LayoutNumber = Manager->LayoutNumber;

    return TRUE;
}

PPHP_LAYOUT_BATCH PhpFindLayoutBatch(
    _In_reads_(NumberOfBatches) PPHP_LAYOUT_BATCH Batches,
    _In_ ULONG NumberOfBatches,
    _In_ PPH_LAYOUT_ITEM ParentItem
    )
{
    ULONG i;

    for (i = 0; i < NumberOfBatches; i++)
    {
        if (Batches[i].ParentItem == ParentItem)
            return &Batches[i];
    }

    return NULL;
}

/**
 * Returns the SetWindowPos flags used for ordinary layout items.
 *
 * Without WS_CLIPCHILDREN the root paints over its children while they move,
 * so redraw is suppressed here and PhLayoutManagerLayout repaints the root once
 * after every batch has settled.
 *
 * \param Manager Pointer to the layout manager.
 * \return The SWP_* flags for DeferWindowPos and SetWindowPos.
 */
FORCEINLINE
ULONG PhpLayoutManagerWindowPosFlags(
    _In_ PPH_LAYOUT_MANAGER Manager
    )
{
    if (Manager->ClipChildren)
        return SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER;

    return SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOREDRAW | SWP_NOCOPYBITS;
}

VOID PhpLayoutManagerApplyBatchFallback(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Count
    )
{
    ULONG i;

    for (i = 0; i < Count; i++)
    {
        PPH_LAYOUT_ITEM item = Manager->List->Items[i];
        RECT rect;

        if (item->LayoutNumber != Manager->LayoutNumber || item->LayoutParentItem != ParentItem ||
            FlagOn(item->Anchor, PH_LAYOUT_DUMMY_MASK | PH_LAYOUT_IMMEDIATE_RESIZE))
        {
            continue;
        }

        rect = item->Rect;
        PhGetSizeDpiValue(&rect, Manager->WindowDpi, TRUE);

        SetWindowPos(
            item->Handle,
            HWND_DESKTOP,
            rect.left,
            rect.top,
            rect.right - rect.left,
            rect.bottom - rect.top,
            PhpLayoutManagerWindowPosFlags(Manager)
            );
    }
}

VOID PhpLayoutManagerApply(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ ULONG Count
    )
{
    PPHP_LAYOUT_BATCH batches;
    ULONG numberOfBatches;
    ULONG i;

    batches = PhAllocateStack(sizeof(PHP_LAYOUT_BATCH) * (Count + 1));
    RtlZeroMemory(batches, sizeof(PHP_LAYOUT_BATCH) * (Count + 1));

    batches[0].ParentItem = &Manager->RootItem;
    numberOfBatches = 1;

    for (i = 0; i < Count; i++)
    {
        PPH_LAYOUT_ITEM item = Manager->List->Items[i];

        if (item->NumberOfChildren > 0)
        {
            batches[numberOfBatches++].ParentItem = item;
        }
    }

    for (i = 0; i < Count; i++)
    {
        PPH_LAYOUT_ITEM item = Manager->List->Items[i];
        PPHP_LAYOUT_BATCH batch;
        HDWP deferHandle;
        RECT rect;

        if (item->LayoutNumber != Manager->LayoutNumber ||
            FlagOn(item->Anchor, PH_LAYOUT_DUMMY_MASK | PH_LAYOUT_IMMEDIATE_RESIZE))
        {
            continue;
        }

        batch = PhpFindLayoutBatch(
            batches,
            numberOfBatches,
            item->LayoutParentItem
            );

        if (!batch || batch->Failed)
            continue;

        if (!batch->DeferHandle)
        {
            batch->DeferHandle = BeginDeferWindowPos(batch->ParentItem->NumberOfChildren);

            if (!batch->DeferHandle)
            {
                batch->Failed = TRUE;
                continue;
            }
        }

        rect = item->Rect;
        PhGetSizeDpiValue(&rect, Manager->WindowDpi, TRUE);

        deferHandle = DeferWindowPos(
            batch->DeferHandle,
            item->Handle,
            NULL,
            rect.left,
            rect.top,
            rect.right - rect.left,
            rect.bottom - rect.top,
            PhpLayoutManagerWindowPosFlags(Manager)
            );

        if (deferHandle)
        {
            batch->DeferHandle = deferHandle;
        }
        else
        {
            // A failed DeferWindowPos invalidates the entire existing batch.
            batch->DeferHandle = NULL;
            batch->Failed = TRUE;
        }
    }

    // Batches are stored root-first and then in item insertion order, so actual
    // parent windows settle before batches that position their descendants.

    for (i = 0; i < numberOfBatches; i++)
    {
        PPHP_LAYOUT_BATCH batch = &batches[i];
        BOOLEAN useFallback = batch->Failed;

        if (batch->DeferHandle)
        {
            HDWP deferHandle = batch->DeferHandle;

            // Detach the consumed handle before EndDeferWindowPos sends messages.
            batch->DeferHandle = NULL;

            if (!EndDeferWindowPos(deferHandle))
                useFallback = TRUE;
        }

        if (useFallback)
        {
            PhpLayoutManagerApplyBatchFallback(
                Manager,
                batch->ParentItem,
                Count
                );
        }
    }

    PhFreeStack(batches);
}

/**
 * Performs a layout pass for all items managed by the layout manager.
 *
 * \param Manager Pointer to the layout manager.
 */
VOID PhLayoutManagerLayout(
    _Inout_ PPH_LAYOUT_MANAGER Manager
    )
{
    BOOLEAN layoutPending;

    if (!Manager->List)
        return;

    if (FlagOn(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_IN_PROGRESS))
    {
        SetFlag(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_LAYOUT_PENDING);
        return;
    }

    do
    {
        ULONG count;
        ULONG i;

        Manager->RootItem.LayoutNumber = PHP_LAYOUT_MANAGER_IN_PROGRESS;
        Manager->LayoutNumber++;

        if (Manager->LayoutNumber == 0)
        {
            // Avoid a generation collision after ULONG wraparound.
            Manager->LayoutNumber = 1;

            for (i = 0; i < Manager->List->Count; i++)
            {
                ((PPH_LAYOUT_ITEM)Manager->List->Items[i])->LayoutNumber = 0;
            }
        }

        count = Manager->List->Count;

        if (PhGetClientRect(Manager->RootItem.Handle, &Manager->RootItem.Rect))
        {
            PhGetSizeDpiValue(&Manager->RootItem.Rect, Manager->WindowDpi, FALSE);

            for (i = 0; i < count; i++)
            {
                PhpLayoutItemLayout(
                    Manager,
                    Manager->List->Items[i]
                    );
            }

            // A synchronous window message may have invalidated the pass while an
            // immediate measurement barrier was applied. Recalculate before
            // committing any ordinary item positions.
            if (!FlagOn(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_LAYOUT_PENDING))
            {
                PhpLayoutManagerApply(Manager, count);

                // Items were moved with SWP_NOREDRAW; repaint the root and its
                // children once now that every batch has reached its final geometry.
                if (!Manager->ClipChildren)
                {
                    RedrawWindow(
                        Manager->RootItem.Handle,
                        NULL,
                        NULL,
                        RDW_ERASE | RDW_FRAME | RDW_INVALIDATE | RDW_ALLCHILDREN
                        );
                }

                // Paint only after every deferred batch has reached its final geometry.
                for (i = 0; i < count; i++)
                {
                    PPH_LAYOUT_ITEM item = Manager->List->Items[i];

                    if (item->LayoutNumber != Manager->LayoutNumber)
                    {
                        continue;
                    }

                    // The root RedrawWindow already covers forced invalidation.
                    if (Manager->ClipChildren && FlagOn(item->Anchor, PH_LAYOUT_FORCE_INVALIDATE))
                    {
                        InvalidateRect(item->Handle, NULL, FALSE);
                    }

                    if (FlagOn(item->Anchor, PH_LAYOUT_IMMEDIATE_RESIZE))
                    {
                        RedrawWindow(
                            item->Handle,
                            NULL,
                            NULL,
                            RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW
                            );
                    }
                }
            }
        }

        layoutPending = BooleanFlagOn(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_LAYOUT_PENDING);
        Manager->RootItem.LayoutNumber = 0;
    } while (layoutPending);
}

/**
 * Updates the layout manager's DPI value.
 *
 * If WindowDpi is non-zero it is used directly; otherwise the DPI for the
 * manager's root window is queried.
 *
 * \param Manager Pointer to the layout manager.
 * \param WindowDpi New DPI value or 0 to query the root window DPI.
 */
VOID PhLayoutManagerUpdate(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ LONG WindowDpi
    )
{
    if (WindowDpi)
        Manager->WindowDpi = WindowDpi;
    else
        Manager->WindowDpi = PhGetWindowDpi(Manager->RootItem.Handle);

    if (FlagOn(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_IN_PROGRESS))
    {
        SetFlag(Manager->RootItem.LayoutNumber, PHP_LAYOUT_MANAGER_LAYOUT_PENDING);
    }
}

#else
/**
 * Initializes a the root layout item instance for the specified window.
 *
 * \param Manager Pointer to the PH_LAYOUT_MANAGER to initialize.
 * \param RootWindowHandle Handle of the root window for layout operations.
 * \return TRUE on success, FALSE on failure.
 */
BOOLEAN PhInitializeLayoutManager(
    _Out_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND RootWindowHandle
    )
{
    memset(Manager, 0, sizeof(PH_LAYOUT_MANAGER));

    Manager->List = PhCreateList(4);
    if (!Manager->List)
        return FALSE;

    Manager->WindowDpi = PhGetWindowDpi(RootWindowHandle);

    Manager->RootItem.Handle = RootWindowHandle;
    Manager->RootItem.ParentItem = NULL;
    Manager->RootItem.LayoutParentItem = NULL;
    Manager->RootItem.LayoutNumber = 0;
    Manager->RootItem.NumberOfChildren = 0;
    Manager->RootItem.DeferHandle = NULL;

    if (PhGetClientRect(RootWindowHandle, &Manager->RootItem.Rect))
    {
        PhGetSizeDpiValue(&Manager->RootItem.Rect, Manager->WindowDpi, FALSE);
        return TRUE;
    }

    return FALSE;
}

/**
 * Destroys a layout manager created by PhInitializeLayoutManager.
 * \param Manager Pointer to the PH_LAYOUT_MANAGER to delete.
 */
VOID PhDeleteLayoutManager(
    _Inout_ PPH_LAYOUT_MANAGER Manager
    )
{
    ULONG i;

    for (i = 0; i < Manager->List->Count; i++)
        PhFree(Manager->List->Items[i]);

    PhDereferenceObject(Manager->List);
}

/**
 * Adds a layout item for a window using default margin (zero).
 *
 * Convenience wrapper around PhAddLayoutItemEx which passes a zero margin.
 *
 * \param Manager Pointer to the layout manager.
 * \param Handle Window handle to manage.
 * \param ParentItem Optional parent layout item; if NULL the root item is used.
 * \param Anchor Anchor flags controlling layout behaviour.
 * \return Pointer to the newly created PPH_LAYOUT_ITEM, or NULL on failure (e.g. the window rect could not be queried).
 */
PPH_LAYOUT_ITEM PhAddLayoutItem(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor
    )
{
    PPH_LAYOUT_ITEM layoutItem;
    RECT dummy = { 0 };

    layoutItem = PhAddLayoutItemEx(
        Manager,
        Handle,
        ParentItem,
        Anchor,
        &dummy
        );

    if (!layoutItem)
        return NULL;

    layoutItem->Margin = layoutItem->Rect;
    PhConvertRect(&layoutItem->Margin, &layoutItem->ParentItem->Rect);

    if (layoutItem->ParentItem != layoutItem->LayoutParentItem)
    {
        // Fix the margin because the item has a dummy parent. They share the same layout parent
        // item.
        layoutItem->Margin.top -= layoutItem->ParentItem->Rect.top;
        layoutItem->Margin.left -= layoutItem->ParentItem->Rect.left;
        layoutItem->Margin.right = layoutItem->ParentItem->Margin.right;
        layoutItem->Margin.bottom = layoutItem->ParentItem->Margin.bottom;
    }

    return layoutItem;
}

/**
 * Adds a layout item with explicit margin values.
 *
 * \param Manager Pointer to the layout manager.
 * \param Handle Window handle to manage.
 * \param ParentItem Optional parent layout item; if NULL the root item is used.
 * \param Anchor Anchor flags controlling layout behaviour.
 * \param Margin Pointer to a RECT that specifies the margin for the item.
 * \return Pointer to the newly created PPH_LAYOUT_ITEM.
 */
PPH_LAYOUT_ITEM PhAddLayoutItemEx(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND Handle,
    _In_opt_ PPH_LAYOUT_ITEM ParentItem,
    _In_ ULONG Anchor,
    _In_ PRECT Margin
    )
{
    PPH_LAYOUT_ITEM item;

    if (!ParentItem)
        ParentItem = &Manager->RootItem;

    item = PhAllocateZero(sizeof(PH_LAYOUT_ITEM));
    item->Handle = Handle;
    item->ParentItem = ParentItem;
    item->LayoutParentItem = ParentItem;
    item->LayoutNumber = Manager->LayoutNumber;
    item->NumberOfChildren = 0;
    item->DeferHandle = NULL;
    item->Anchor = Anchor;

    while (FlagOn(item->LayoutParentItem->Anchor, PH_LAYOUT_DUMMY_MASK) && item->LayoutParentItem->LayoutParentItem)
    {
        item->LayoutParentItem = item->LayoutParentItem->LayoutParentItem;
    }

    if (!PhGetWindowRect(Handle, &item->Rect))
    {
        // Window is in an unexpected state (e.g. already destroyed).
        // Caller cannot do anything sensible with an item that has no rect.
        PhFree(item);
        return NULL;
    }

    item->LayoutParentItem->NumberOfChildren++;

    MapWindowRect(HWND_DESKTOP, item->LayoutParentItem->Handle, &item->Rect);

    if (FlagOn(item->Anchor, PH_LAYOUT_TAB_CONTROL))
    {
        // We want to convert the tab control rectangle to the tab page display rectangle.
        TabCtrl_AdjustRect(Handle, FALSE, &item->Rect);
    }

    PhGetSizeDpiValue(&item->Rect, Manager->WindowDpi, FALSE);
    item->Margin = *Margin;
    PhGetMarginDpiValue(&item->Margin, Manager->WindowDpi, FALSE);

    PhAddItemList(Manager->List, item);

    return item;
}

/**
 * Adds the two layout items required to manage a tab control.
 *
 * This adds:
 *  - The tab control itself with PH_ANCHOR_ALL | PH_LAYOUT_IMMEDIATE_RESIZE
 *    so the window is resized synchronously and subsequent TabCtrl_AdjustRect
 *    calls return the updated content rect.
 *  - A dummy item (PH_LAYOUT_TAB_CONTROL) whose Rect tracks the tab page
 *    client area. Use this as the ParentItem when adding child controls
 *    that live on tab pages.
 *
 * Order is critical: the IMMEDIATE_RESIZE item must precede the dummy so
 * that SetWindowPos on the tab control happens before the dummy's
 * TabCtrl_AdjustRect query during PhLayoutManagerLayout.
 *
 * \param Manager Pointer to the layout manager.
 * \param TabControlHandle Handle of the SysTabControl32 window.
 * \param TabControlItem Optionally receives the layout item for the tab control window.
 * \param TabPageItem Receives the dummy parent item for tab page children.
 * \return TRUE on success, FALSE on failure.
 */
BOOLEAN PhAddTabControlLayoutItem(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ HWND TabControlHandle,
    _Out_opt_ PPH_LAYOUT_ITEM *TabControlItem,
    _Out_ PPH_LAYOUT_ITEM *TabPageItem
    )
{
    PPH_LAYOUT_ITEM tabControlItem;
    PPH_LAYOUT_ITEM tabPageItem;

    tabControlItem = PhAddLayoutItem(Manager, TabControlHandle, NULL, PH_ANCHOR_ALL | PH_LAYOUT_IMMEDIATE_RESIZE);
    tabPageItem = PhAddLayoutItem(Manager, TabControlHandle, NULL, PH_LAYOUT_TAB_CONTROL);

    if (!tabControlItem || !tabPageItem)
        return FALSE;

    if (TabControlItem)
        *TabControlItem = tabControlItem;
    *TabPageItem = tabPageItem;

    return TRUE;
}

/**
 * Performs layout calculations for a single layout item and its parents.
 *
 * \param Manager Pointer to the layout manager.
 * \param Item Pointer to the layout item to layout.
 */
VOID PhpLayoutItemLayout(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _Inout_ PPH_LAYOUT_ITEM Item
    )
{
    RECT margin;
    RECT rect;
    LONG diff;
    BOOLEAN hasDummyParent;

    if (Item->NumberOfChildren > 0 && !Item->DeferHandle)
        Item->DeferHandle = BeginDeferWindowPos(Item->NumberOfChildren);

    if (Item->LayoutNumber == Manager->LayoutNumber)
        return;

    // If this is the root item we must stop here.
    if (!Item->ParentItem)
        return;

    PhpLayoutItemLayout(Manager, Item->ParentItem);

    if (Item->ParentItem != Item->LayoutParentItem)
    {
        PhpLayoutItemLayout(Manager, Item->LayoutParentItem);
        hasDummyParent = TRUE;
    }
    else
    {
        hasDummyParent = FALSE;
    }

    PhGetWindowRect(Item->Handle, &Item->Rect);

    MapWindowRect(HWND_DESKTOP, Item->LayoutParentItem->Handle, &Item->Rect);

    if (FlagOn(Item->Anchor, PH_LAYOUT_TAB_CONTROL))
    {
        // We want to convert the tab control rectangle to the tab page display rectangle.
        TabCtrl_AdjustRect(Item->Handle, FALSE, &Item->Rect);
    }

    PhGetSizeDpiValue(&Item->Rect, Manager->WindowDpi, FALSE);

    if (!FlagOn(Item->Anchor, PH_LAYOUT_DUMMY_MASK))
    {
        margin = Item->Margin;
        rect = Item->Rect;

        // Convert right/bottom into margins to make the calculations
        // easier.
        PhConvertRect(&rect, &Item->LayoutParentItem->Rect);

        if (!FlagOn(Item->Anchor, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT))
        {
            // Neither side anchored: keep the item horizontally centered
            // within the parent's new width while preserving the item's
            // current width.
            LONG parentWidth = Item->LayoutParentItem->Rect.right - Item->LayoutParentItem->Rect.left;
            LONG itemWidth = parentWidth - rect.left - rect.right;
            LONG newLeft;

            if (itemWidth < 0)
                itemWidth = 0;

            newLeft = (hasDummyParent ? Item->ParentItem->Rect.left : 0)
                + (parentWidth - itemWidth) / 2;

            rect.left = newLeft;
            rect.right = parentWidth - (newLeft + itemWidth);
        }
        else if (FlagOn(Item->Anchor, PH_ANCHOR_RIGHT))
        {
            if (FlagOn(Item->Anchor, PH_ANCHOR_LEFT))
            {
                rect.left = (hasDummyParent ? Item->ParentItem->Rect.left : 0) + margin.left;
                rect.right = margin.right;
            }
            else
            {
                diff = margin.right - rect.right;

                rect.left -= diff;
                rect.right += diff;
            }
        }

        if (!FlagOn(Item->Anchor, PH_ANCHOR_TOP | PH_ANCHOR_BOTTOM))
        {
            // Neither side anchored: keep the item vertically centered
            // within the parent's new height while preserving the item's
            // current height.
            LONG parentHeight = Item->LayoutParentItem->Rect.bottom - Item->LayoutParentItem->Rect.top;
            LONG itemHeight = parentHeight - rect.top - rect.bottom;
            LONG newTop;

            if (itemHeight < 0)
                itemHeight = 0;

            newTop = (hasDummyParent ? Item->ParentItem->Rect.top : 0)
                + (parentHeight - itemHeight) / 2;

            rect.top = newTop;
            rect.bottom = parentHeight - (newTop + itemHeight);
        }
        else if (FlagOn(Item->Anchor, PH_ANCHOR_BOTTOM))
        {
            if (FlagOn(Item->Anchor, PH_ANCHOR_TOP))
            {
                // tab control hack
                rect.top = (hasDummyParent ? Item->ParentItem->Rect.top : 0) + margin.top;
                rect.bottom = margin.bottom;
            }
            else
            {
                diff = margin.bottom - rect.bottom;

                rect.top -= diff;
                rect.bottom += diff;
            }
        }

        // Convert the right/bottom back into co-ordinates.
        PhConvertRect(&rect, &Item->LayoutParentItem->Rect);
        Item->Rect = rect;
        PhGetSizeDpiValue(&rect, Manager->WindowDpi, TRUE);

        if (!FlagOn(Item->Anchor, PH_LAYOUT_IMMEDIATE_RESIZE))
        {
            Item->LayoutParentItem->DeferHandle = DeferWindowPos(
                Item->LayoutParentItem->DeferHandle, Item->Handle,
                NULL, rect.left, rect.top,
                rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER
                );
        }
        else
        {
            // This is needed for tab controls, so that TabCtrl_AdjustRect will give us an
            // up-to-date result. SWP_NOREDRAW suppresses the tab-frame repaint that would
            // otherwise flash before the deferred children settle into their new positions.
            // A single RedrawWindow is issued in PhLayoutManagerLayout after the batch flushes.
            SetWindowPos(
                Item->Handle,
                NULL, rect.left, rect.top,
                rect.right - rect.left, rect.bottom - rect.top,
                SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_NOREDRAW
                );
        }
    }

    Item->LayoutNumber = Manager->LayoutNumber;
}

/**
 * Performs a layout pass for all items managed by the layout manager.
 *
 * \param Manager Pointer to the layout manager.
 */
VOID PhLayoutManagerLayout(
    _Inout_ PPH_LAYOUT_MANAGER Manager
    )
{
    ULONG count = Manager->List->Count;
    PPH_LAYOUT_ITEM* items = (PPH_LAYOUT_ITEM*)Manager->List->Items;

    Manager->LayoutNumber++;

    if (!PhGetClientRect(Manager->RootItem.Handle, &Manager->RootItem.Rect) ||
        PhRectEmpty(&Manager->RootItem.Rect))
    {
        return;
    }

    PhGetSizeDpiValue(&Manager->RootItem.Rect, Manager->WindowDpi, FALSE);

    // BeginDeferWindowPos before the child items are laid out.
    for (ULONG i = 0; i < count; i++)
    {
        PhpLayoutItemLayout(Manager, items[i]);
    }

    // EndDeferWindowPos after all child items are laid out.
    for (ULONG i = 0; i < count; i++)
    {
        PPH_LAYOUT_ITEM item = items[i];

        if (item->DeferHandle)
        {
            EndDeferWindowPos(item->DeferHandle);
            item->DeferHandle = NULL;
        }

        if (FlagOn(item->Anchor, PH_LAYOUT_FORCE_INVALIDATE))
        {
            PhInvalidateRect(item->Handle, NULL, FALSE);
        }
        else if (FlagOn(item->Anchor, PH_LAYOUT_IMMEDIATE_RESIZE))
        {
            // Children have settled into their new positions inside the deferred batch.
            // Repaint the tab frame in one shot to avoid the flash that SWP_NOREDRAW suppressed.
            RedrawWindow(item->Handle, NULL, NULL, RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        }
    }

    if (Manager->RootItem.DeferHandle)
    {
        EndDeferWindowPos(Manager->RootItem.DeferHandle);
        Manager->RootItem.DeferHandle = NULL;
    }
}

/**
 * Updates the layout manager's DPI value.
 *
 * If WindowDpi is non-zero it is used directly; otherwise the DPI for the
 * manager's root window is queried.
 *
 * \param Manager Pointer to the layout manager.
 * \param WindowDpi New DPI value or 0 to query the root window DPI.
 */
VOID PhLayoutManagerUpdate(
    _Inout_ PPH_LAYOUT_MANAGER Manager,
    _In_ LONG WindowDpi
    )
{
    if (WindowDpi)
        Manager->WindowDpi = WindowDpi;
    else
        Manager->WindowDpi = PhGetWindowDpi(Manager->RootItem.Handle);
}
#endif

/**
 * Window property context hashtable equality function.
 *
 * Compares two PH_WINDOW_PROPERTY_CONTEXT entries for equality by
 * comparing the window handle and property hash.
 *
 * \param Entry1 First entry pointer.
 * \param Entry2 Second entry pointer.
 * \return TRUE if the entries are equal, otherwise FALSE.
 */
_Use_decl_annotations_
BOOLEAN NTAPI PhpWindowContextHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    PPH_WINDOW_PROPERTY_CONTEXT entry1 = Entry1;
    PPH_WINDOW_PROPERTY_CONTEXT entry2 = Entry2;

    return
        entry1->WindowHandle == entry2->WindowHandle &&
        entry1->PropertyHash == entry2->PropertyHash;
}

/**
 * Window property context hashtable hash function.
 *
 * Produces a hash for a PH_WINDOW_PROPERTY_CONTEXT entry by combining
 * the window handle and the property hash to produce an unsigned value.
 *
 * \param Entry Entry pointer.
 * \return Computed hash value.
 */
_Use_decl_annotations_
ULONG NTAPI PhpWindowContextHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    PPH_WINDOW_PROPERTY_CONTEXT entry = Entry;

    return PhHashIntPtr((ULONG_PTR)entry->WindowHandle) ^ entry->PropertyHash; // PhHashInt32
}

VOID NTAPI PhWindowFlsCallback(
    _In_ PVOID FlsData
    )
{
    PPH_HASHTABLE hashtable = (PPH_HASHTABLE)FlsData;

    PhClearReference(&hashtable);
}

/**
 * Returns or creates the per-thread window-context hashtable stored in FLS.
 *
 * If the hashtable does not exist for the current thread it is created and
 * stored in the thread's FLS slot. On failure the function will fail-fast.
 *
 * \return Pointer to the per-thread PPH_HASHTABLE.
 */
static PPH_HASHTABLE PhGetWindowContextHashTable(
    VOID
    )
{
    PPH_HASHTABLE hashtable;

    if (hashtable = FlsGetValue(WindowCallbackFlsIndex))
        return hashtable;

    hashtable = PhCreateHashtable(
        sizeof(PH_WINDOW_PROPERTY_CONTEXT),
        PhpWindowContextHashtableEqualFunction,
        PhpWindowContextHashtableHashFunction,
        5
        );

    if (!FlsSetValue(WindowCallbackFlsIndex, hashtable))
    {
        PhShowStatus(NULL, L"Unable to create the window context.", 0, PhGetLastError());
        RtlFailFast(FAST_FAIL_INVALID_FLS_DATA);
    }

    return hashtable;
}

/**
 * Retrieves a stored context pointer for a window and property hash.
 *
 * \param WindowHandle The window handle.
 * \param PropertyHash The property hash key.
 * \return The stored context pointer, or NULL if not found.
 */
PVOID PhGetWindowContext(
    _In_ HWND WindowHandle,
    _In_ ULONG PropertyHash
    )
{
    PH_WINDOW_PROPERTY_CONTEXT lookupEntry;
    PPH_WINDOW_PROPERTY_CONTEXT entry;

    lookupEntry.WindowHandle = WindowHandle;
    lookupEntry.PropertyHash = PropertyHash;

    entry = PhFindEntryHashtable(PhGetWindowContextHashTable(), &lookupEntry);

    if (entry)
        return entry->Context;
    else
        return NULL;
}

/**
 * Stores a window context value associated with a property hash.
 *
 * If an entry for the given window/property pair already exists it will be
 * updated by PhAddEntryHashtable semantics.
 *
 * \param WindowHandle The window handle.
 * \param PropertyHash The property hash key.
 * \param Context The context pointer to store.
 */
VOID PhSetWindowContext(
    _In_ HWND WindowHandle,
    _In_ ULONG PropertyHash,
    _In_ PVOID Context
    )
{
    PH_WINDOW_PROPERTY_CONTEXT entry;

    memset(&entry, 0, sizeof(PH_WINDOW_PROPERTY_CONTEXT));
    entry.WindowHandle = WindowHandle;
    entry.PropertyHash = PropertyHash;
    entry.Context = Context;

    PhAddEntryHashtable(PhGetWindowContextHashTable(), &entry);
}

/**
 * Removes a stored window context entry.
 *
 * \param WindowHandle The window handle.
 * \param PropertyHash The property hash key to remove.
 */
VOID PhRemoveWindowContext(
    _In_ HWND WindowHandle,
    _In_ ULONG PropertyHash
    )
{
    PH_WINDOW_PROPERTY_CONTEXT lookupEntry;

    lookupEntry.WindowHandle = WindowHandle;
    lookupEntry.PropertyHash = PropertyHash;

    PhRemoveEntryHashtable(PhGetWindowContextHashTable(), &lookupEntry);
}

/**
 * Encodes a pointer using the window context cookie.
 *
 * \param[in] Pointer The pointer to encode.
 * \return The encoded pointer.
 */
PVOID PhEncodePtr(
    _In_opt_ PVOID Pointer
    )
{
    return (PVOID)((ULONG_PTR)Pointer ^ WindowCallbackCookie);
}

/**
 * Decodes a pointer using the window context cookie.
 *
 * \param[in] Pointer The pointer to decode.
 * \return The decoded pointer.
 */
PVOID PhDecodePtr(
    _In_opt_ PVOID Pointer
    )
{
    return (PVOID)((ULONG_PTR)Pointer ^ WindowCallbackCookie);
}

/**
 * Retrieves the window context pointer associated with a window handle.
 *
 * \param[in] WindowHandle A handle to the window from which to retrieve the context.
 * \return A pointer to the window context, or NULL if no context has been set.
 */
PVOID PhGetWindowContextEx(
    _In_ HWND WindowHandle
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    return PhGetWindowContext(WindowHandle, MAXCHAR);
#else
    LONG_PTR context;

    //assert(GetClassLongPtr(WindowHandle, GCL_CBWNDEXTRA) == sizeof(PVOID));
    context = GetWindowLongPtr(WindowHandle, 0);

    if (!context)
        return NULL;

    return PhDecodePtr((PVOID)context);
#endif
}

/**
 * Sets the extended window context for a window handle.
 *
 * \param[in] WindowHandle The handle to the window for which to set the context.
 * \param[in] Context A pointer to the context data to associate with the window.
 * \return This function does not return a value.
 * \remarks The window must have sufficient extra bytes allocated to store a PVOID
 * if PHNT_WINDOW_CLASS_CONTEXT is not defined.
 */
VOID PhSetWindowContextEx(
    _In_ HWND WindowHandle,
    _In_ PVOID Context
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    PhSetWindowContext(WindowHandle, MAXCHAR, Context);
#else
    //assert(GetClassLongPtr(WindowHandle, GCL_CBWNDEXTRA) == sizeof(PVOID));
    SetWindowLongPtr(WindowHandle, 0, (LONG_PTR)PhEncodePtr(Context));
#endif
}

/**
 * Removes the window context from a window handle.
 *
 * \param[in] WindowHandle The handle to the window from which to remove the context.
 * \remarks
 * If PHNT_WINDOW_CLASS_CONTEXT is defined, this function delegates to PhRemoveWindowContext
 * with MAXCHAR as the context identifier. Otherwise, it clears the window's extra data by
 * setting the window long pointer at offset 0 to NULL.
 */
VOID PhRemoveWindowContextEx(
    _In_ HWND WindowHandle
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    PhRemoveWindowContext(WindowHandle, MAXCHAR);
#else
    //assert(GetClassLongPtr(WindowHandle, GCL_CBWNDEXTRA) == sizeof(PVOID));
    SetWindowLongPtr(WindowHandle, 0, (LONG_PTR)NULL);
#endif
}

PVOID PhGetDialogContext(
    _In_ HWND WindowHandle
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    return PhGetWindowContext(WindowHandle, MAXCHAR);
#else
    LONG_PTR context;

    context = GetWindowLongPtr(WindowHandle, DWLP_USER);

    if (!context)
        return NULL;

    return PhDecodePtr((PVOID)context);
#endif
}

VOID PhSetDialogContext(
    _In_ HWND WindowHandle,
    _In_ PVOID Context
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    PhSetWindowContext(WindowHandle, MAXCHAR, Context);
#else
    SetWindowLongPtr(WindowHandle, DWLP_USER, (LONG_PTR)PhEncodePtr(Context));
#endif
}

VOID PhRemoveDialogContext(
    _In_ HWND WindowHandle
    )
{
#if defined(PHNT_WINDOW_CLASS_CONTEXT)
    PhRemoveWindowContext(WindowHandle, MAXCHAR);
#else
    SetWindowLongPtr(WindowHandle, DWLP_USER, (LONG_PTR)NULL);
#endif
}

//
// Window and Desktop enumeration
//

typedef struct _PH_DESKTOP_ENUM_CONTEXT
{
    _Function_class_(PH_DESKTOP_ENUM_CALLBACK)
    _In_ PPH_DESKTOP_ENUM_CALLBACK Callback;
    _In_opt_ PVOID Context;
    BOOLEAN StopSearch;
} PH_DESKTOP_ENUM_CONTEXT, *PPH_DESKTOP_ENUM_CONTEXT;

static BOOL CALLBACK PhEnumDesktopsCallback(
    _In_ PWSTR DesktopName,
    _In_opt_ LPARAM Context
    )
{
    PPH_DESKTOP_ENUM_CONTEXT context = (PPH_DESKTOP_ENUM_CONTEXT)Context;

    if (context->Callback(DesktopName, context->Context))
        return TRUE;

    context->StopSearch = TRUE;
    return FALSE;
}

/**
 * Enumerates all desktops of the specified window station.
 *
 * \param WindowStationHandle A handle to the window station to enumerate desktops of.
 * If NULL, the current process window station is used.
 * \param Callback The callback function to be called for each desktop.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumDesktops(
    _In_opt_ HWINSTA WindowStationHandle,
    _In_ PPH_DESKTOP_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PH_DESKTOP_ENUM_CONTEXT context;
    HWINSTA windowStationHandle;

    memset(&context, 0, sizeof(PH_DESKTOP_ENUM_CONTEXT));
    context.Callback = Callback;
    context.Context = Context;

    windowStationHandle = WindowStationHandle ? WindowStationHandle : GetProcessWindowStation();

    if (EnumDesktops(windowStationHandle, PhEnumDesktopsCallback, (LPARAM)&context) || context.StopSearch)
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

typedef struct _PH_WINDOWSTATION_ENUM_CONTEXT
{
    _Function_class_(PH_WINDOWSTATION_ENUM_CALLBACK)
    _In_ PPH_WINDOWSTATION_ENUM_CALLBACK Callback;
    _In_opt_ PVOID Context;
    BOOLEAN StopSearch;
    PPH_LIST SeenNames;
} PH_WINDOWSTATION_ENUM_CONTEXT, *PPH_WINDOWSTATION_ENUM_CONTEXT;

static BOOL CALLBACK PhEnumWindowStationsWin32Callback(
    _In_ PWSTR WindowStationName,
    _In_opt_ LPARAM Context
    )
{
    PPH_WINDOWSTATION_ENUM_CONTEXT context = (PPH_WINDOWSTATION_ENUM_CONTEXT)Context;

    PhAddItemList(context->SeenNames, PhCreateString(WindowStationName));

    if (context->Callback(WindowStationName, context->Context))
        return TRUE;

    context->StopSearch = TRUE;
    return FALSE;
}

_Function_class_(PH_ENUM_DIRECTORY_OBJECTS)
static NTSTATUS NTAPI PhEnumWindowStationsDirectoryCallback(
    _In_ HANDLE RootDirectory,
    _In_ PPH_STRINGREF Name,
    _In_ PPH_STRINGREF TypeName,
    _In_opt_ PVOID Context
    )
{
    PPH_WINDOWSTATION_ENUM_CONTEXT context = (PPH_WINDOWSTATION_ENUM_CONTEXT)Context;
    static const PH_STRINGREF windowStationType = PH_STRINGREF_INIT(L"WindowStation");
    PPH_STRING nameString;

    if (!PhEqualStringRef(TypeName, &windowStationType, TRUE))
        return STATUS_SUCCESS;

    for (ULONG i = 0; i < context->SeenNames->Count; i++)
    {
        if (PhEqualStringRef(&((PPH_STRING)context->SeenNames->Items[i])->sr, Name, TRUE))
            return STATUS_SUCCESS;
    }

    nameString = PhCreateString2(Name);
    PhAddItemList(context->SeenNames, nameString);

    if (!context->Callback(nameString->Buffer, context->Context))
    {
        context->StopSearch = TRUE;
    }

    return context->StopSearch ? STATUS_NO_MORE_ENTRIES : STATUS_SUCCESS;
}

/**
 * Enumerates all window stations visible to the current session using both the Win32
 * EnumWindowStations API and the object manager directory for comprehensive coverage.
 * Results from both sources are deduplicated before the callback is invoked.
 *
 * Enumerates four sources:
 * 1. Win32 EnumWindowStations (current session, access-filtered by the kernel).
 * 2. Object directory \\Windows\\WindowStations (session 0 / global service stations).
 * 3. Object directory \\Sessions\\N\\Windows\\WindowStations (current session, catches stations
 *    hidden from EnumWindowStations by access filtering).
 * 4. System-wide handle enumeration: duplicates all open window station handles to
 *    discover stations from other sessions.
 *
 * \param Types Combination of PH_WINDOWSTATION_ENUM_TYPE flags specifying which enumeration
 *        methods to use. Use PH_WINDOWSTATION_ENUM_ALL for comprehensive enumeration.
 * \param Callback The callback function to be called for each window station.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumWindowStations(
    _In_ PH_WINDOWSTATION_ENUM_TYPE Types,
    _In_ PPH_WINDOWSTATION_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    NTSTATUS status = STATUS_UNSUCCESSFUL;
    PH_WINDOWSTATION_ENUM_CONTEXT context;
    HANDLE directoryHandle;
    ULONG sessionId;

    memset(&context, 0, sizeof(PH_WINDOWSTATION_ENUM_CONTEXT));
    context.Callback = Callback;
    context.Context = Context;
    context.SeenNames = PhCreateList(8);

    //
    // Win32 EnumWindowStations (current session, access-filtered)
    //

    if (FlagOn(Types, PH_WINDOWSTATION_ENUM_WIN32))
    {
        EnumWindowStations(PhEnumWindowStationsWin32Callback, (LPARAM)&context);
    }

    if (context.StopSearch)
        goto CleanupExit;

    //
    // Object directory \Windows\WindowStations (session 0 / global service stations)
    //

    if (FlagOn(Types, PH_WINDOWSTATION_ENUM_GLOBAL_DIRECTORY))
    {
        static const PH_STRINGREF globalPath = PH_STRINGREF_INIT(L"\\Windows\\WindowStations");

        if (NT_SUCCESS(PhOpenDirectoryObject(
            &directoryHandle,
            DIRECTORY_QUERY,
            NULL,
            &globalPath
            )))
        {
            PhEnumDirectoryObjects(
                directoryHandle,
                PhEnumWindowStationsDirectoryCallback,
                &context
                );
            NtClose(directoryHandle);
        }
    }

    if (context.StopSearch)
        goto CleanupExit;

    //
    // Object directory \Sessions\N\Windows\WindowStations (filtered by EnumWindowStations)
    // Skip for session 0 since \Windows\WindowStations is the same directory.
    //

    if (FlagOn(Types, PH_WINDOWSTATION_ENUM_SESSION_DIRECTORY))
    {
        if (NT_SUCCESS(PhGetProcessSessionId(NtCurrentProcess(), &sessionId)) && sessionId != 0)
        {
            PPH_STRING sessionPath;
            PH_FORMAT format[3];

            // \\Sessions\\%lu\\Windows\\WindowStations
            PhInitFormatS(&format[0], L"\\Sessions\\");
            PhInitFormatU(&format[1], sessionId);
            PhInitFormatS(&format[2], L"\\Windows\\WindowStations");

            sessionPath = PhFormat(format, RTL_NUMBER_OF(format), 0);

            if (NT_SUCCESS(PhOpenDirectoryObject(
                &directoryHandle,
                DIRECTORY_QUERY,
                NULL,
                &sessionPath->sr
                )))
            {
                PhEnumDirectoryObjects(
                    directoryHandle,
                    PhEnumWindowStationsDirectoryCallback,
                    &context
                    );
                NtClose(directoryHandle);
            }

            PhDereferenceObject(sessionPath);
        }
    }

    if (context.StopSearch)
        goto CleanupExit;

    //
    // System handle enumeration. Duplicate all open window station handles to
    // discover stations from sessions other than our own that were not visible via the
    // object directory paths above.
    //

    //if (FlagOn(Types, PH_WINDOWSTATION_ENUM_SYSTEM_HANDLES))
    //{
    //    PSYSTEM_HANDLE_INFORMATION_EX handles;
    //    ULONG windowStationTypeNumber;
    //
    //    windowStationTypeNumber = PhGetObjectTypeNumberZ(L"WindowStation");
    //
    //    if (windowStationTypeNumber != ULONG_MAX && NT_SUCCESS(PhEnumHandlesEx(&handles)))
    //    {
    //        HANDLE currentProcessId = NtCurrentProcessId();
    //        HANDLE lastProcessId = NULL;
    //        HANDLE processHandle = NULL;
    //
    //        for (ULONG_PTR i = 0; i < handles->NumberOfHandles && !context.StopSearch; i++)
    //        {
    //            PSYSTEM_HANDLE_TABLE_ENTRY_INFO_EX handle = &handles->Handles[i];
    //
    //            if (handle->ObjectTypeIndex != (USHORT)windowStationTypeNumber)
    //                continue;
    //
    //            if (handle->UniqueProcessId != lastProcessId)
    //            {
    //                if (processHandle && processHandle != NtCurrentProcess())
    //                    NtClose(processHandle);
    //
    //                lastProcessId = handle->UniqueProcessId;
    //                processHandle = NULL;
    //
    //                if (lastProcessId == currentProcessId)
    //                    processHandle = NtCurrentProcess();
    //                else
    //                    PhOpenProcess(&processHandle, PROCESS_DUP_HANDLE, lastProcessId);
    //            }
    //
    //            if (!processHandle)
    //                continue;
    //
    //            {
    //                HANDLE dupHandle;
    //                NTSTATUS dupStatus;
    //
    //                dupStatus = NtDuplicateObject(
    //                    processHandle,
    //                    (HANDLE)handle->HandleValue,
    //                    NtCurrentProcess(),
    //                    &dupHandle,
    //                    WINSTA_READATTRIBUTES,
    //                    0,
    //                    0
    //                    );
    //
    //                if (NT_SUCCESS(dupStatus))
    //                {
    //                    PPH_STRING nameString;
    //
    //                    if (NT_SUCCESS(PhGetUserObjectNameInformation(dupHandle, &nameString)))
    //                    {
    //                        BOOLEAN seen = FALSE;
    //
    //                        for (ULONG j = 0; j < context.SeenNames->Count; j++)
    //                        {
    //                            if (PhEqualString(
    //                                (PPH_STRING)context.SeenNames->Items[j],
    //                                nameString,
    //                                TRUE
    //                                ))
    //                            {
    //                                seen = TRUE;
    //                                break;
    //                            }
    //                        }
    //
    //                        if (!seen)
    //                        {
    //                            PhAddItemList(context.SeenNames, PhReferenceObject(nameString));
    //
    //                            if (!context.Callback(nameString->Buffer, context.Context))
    //                                context.StopSearch = TRUE;
    //                        }
    //
    //                        PhDereferenceObject(nameString);
    //                    }
    //
    //                    NtClose(dupHandle);
    //                }
    //            }
    //        }
    //
    //        if (processHandle && processHandle != NtCurrentProcess())
    //            NtClose(processHandle);
    //
    //        PhFree(handles);
    //    }
    //}

CleanupExit:
    PhDereferenceObjects(context.SeenNames->Items, context.SeenNames->Count);
    PhDereferenceObject(context.SeenNames);

    return STATUS_SUCCESS;
}

typedef struct _PH_WINDOW_ENUM_CONTEXT
{
    _Function_class_(PH_WINDOW_ENUM_CALLBACK)
    _In_ PPH_WINDOW_ENUM_CALLBACK Callback;
    _In_opt_ PVOID Context;
    BOOLEAN StopSearch;
} PH_WINDOW_ENUM_CONTEXT, *PPH_WINDOW_ENUM_CONTEXT;

static BOOL CALLBACK PhEnumWindowsCallback(
    _In_ HWND WindowHandle,
    _In_opt_ LPARAM Context
    )
{
    PPH_WINDOW_ENUM_CONTEXT context = (PPH_WINDOW_ENUM_CONTEXT)Context;

    if (context->Callback(WindowHandle, context->Context))
        return TRUE;

    context->StopSearch = TRUE;
    // Note: If EnumWindowsProc returns zero, the return value is also zero.
    // The callback should call SetLastError, but we can check StopSearch (dmex)
    return FALSE;
}

/**
 * Enumerates all top-level windows on the screen.
 *
 * \param Callback The callback function to be called for each child window.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumWindows(
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PH_WINDOW_ENUM_CONTEXT context;

    memset(&context, 0, sizeof(PH_WINDOW_ENUM_CONTEXT));
    context.Callback = Callback;
    context.Context = Context;

    if (EnumWindows(PhEnumWindowsCallback, (LPARAM)&context) || context.StopSearch)
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Enumerates windows using FindWindowEx.
 * This function enumerates windows that EnumWindows may miss, such as UWP/Metro apps.
 *
 * \param ParentWindow The parent window to enumerate children of. If NULL, enumerates all top-level windows.
 * \param Callback The callback function to be called for each window.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumWindowsEx(
    _In_opt_ HWND ParentWindow,
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    HWND windowHandle = NULL;
    ULONG i = 0;

    while (i < 0x8000 && (windowHandle = FindWindowEx(ParentWindow, windowHandle, NULL, NULL)))
    {
        if (!Callback(windowHandle, Context))
            return STATUS_SUCCESS;

        i++;
    }

    return STATUS_SUCCESS;
}

/**
 * Walks the window chain using GetWindow, enumerating windows in their exact Z-order.
 * This is a flexible function that can enumerate windows using any command:
 *
 * - GW_HWNDFIRST - First sibling
 * - GW_HWNDLAST - Last sibling
 * - GW_HWNDNEXT - Next sibling
 * - GW_HWNDPREV - Previous sibling
 * - GW_OWNER - Owner window
 * - GW_CHILD - First child
 *
 * Usage example:
 *
 * // Enumerate all siblings of a window
 * PhEnumGetWindow(hwnd, GW_HWNDNEXT, 1000, MyCallback, context);
 *
 * // Enumerate children
 * PhEnumGetWindow(hwnd, GW_CHILD, 1000, MyCallback, context);
 *
 * \param StartWindow The window to start enumeration from. If NULL, starts with the first top-level window.
 * \param Command The GetWindow command (GW_HWNDFIRST, GW_HWNDLAST, GW_HWNDNEXT, GW_HWNDPREV, GW_OWNER, GW_CHILD).
 * \param Callback The callback function to be called for each window.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumGetWindow(
    _In_opt_ HWND StartWindow,
    _In_ ULONG Command,
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    HWND windowHandle;
    ULONG i = 0;

    if (StartWindow)
    {
        windowHandle = StartWindow;
    }
    else
    {
        // Get the first window if StartWindow is NULL
        windowHandle = GetWindow(GetDesktopWindow(), GW_CHILD);
    }

    if (!windowHandle)
    {
        return STATUS_SUCCESS;
    }

    while (i < 0x8000 && windowHandle)
    {
        HWND nextWindow;

        if (!Callback(windowHandle, Context))
            break;

        // Get the next window before incrementing, in case callback modifies window
        nextWindow = GetWindow(windowHandle, Command);

        // Break if we've looped back to the start (shouldn't happen but safety check)
        if (nextWindow == StartWindow || (i > 0 && nextWindow == windowHandle))
            break;

        windowHandle = nextWindow;
        i++;
    }

    return STATUS_SUCCESS;
}

/**
 * Enumerates all top-level windows in Z-order (top to bottom).
 * This is a convenience wrapper around PhEnumGetWindow that enumerates top-level windows.
 *
 * \param Callback The callback function to be called for each window.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumWindowsZOrder(
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    HWND windowHandle;
    ULONG i = 0;

    // Get the first top-level window
    windowHandle = GetWindow(GetDesktopWindow(), GW_CHILD);

    if (!windowHandle)
    {
        return STATUS_SUCCESS;
    }

    // Enumerate all top-level windows in Z-order
    while (i < 0x8000 && windowHandle)
    {
        HWND nextWindow;

        if (!Callback(windowHandle, Context))
            return STATUS_SUCCESS;

        nextWindow = GetWindow(windowHandle, GW_HWNDNEXT);
        windowHandle = nextWindow;
        i++;
    }

    return STATUS_SUCCESS;
}

/**
 * Enumerates the child windows of the specified window handle.
 *
 * \param WindowHandle The handle of the parent window.
 * \param Callback The callback function to be called for each child window.
 * \param Context An optional context parameter to be passed to the callback function.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhEnumChildWindows(
    _In_opt_ HWND WindowHandle,
    _In_ PH_WINDOW_ENUM_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PH_WINDOW_ENUM_CONTEXT context;

    memset(&context, 0, sizeof(PH_WINDOW_ENUM_CONTEXT));
    context.Callback = Callback;
    context.Context = Context;

    if (EnumChildWindows(WindowHandle, PhEnumWindowsCallback, (LPARAM)&context))
        return STATUS_SUCCESS;

    //HWND childWindow = NULL;
    //ULONG i = 0;
    //
    //while (i < Limit && (childWindow = FindWindowEx(WindowHandle, childWindow, NULL, NULL)))
    //{
    //    if (!Callback(childWindow, Context))
    //        return;
    //
    //    i++;
    //}

    // Note: EnumChildWindows doesn't support GetLastError. (dmex)
    return STATUS_UNSUCCESSFUL;
}

/**
 * Builds a list of window handles and returns a pointer to a contiguous array of HWND values.
 *
 * \param DesktopHandle Optional desktop handle. If NULL, the current desktop is used.
 * \param ParentWindowHandle Optional parent window handle. If NULL, enumerates top-level windows.
 * \param IncludeChildren When TRUE, includes child windows in the result list.
 * \param ExcludeImmersive When TRUE, excludes immersive (UWP/Metro) windows.
 * \param ThreadId Optional GUI thread identifier to filter results. If NULL, windows from all threads are returned.
 * \param NumberOfHandles Receives the number of HWND entries in \a Handles.
 * \param Handles Receives a pointer to an array of HWND values. The caller must free the returned buffer using PhFree().
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhBuildHwndList(
    _In_opt_ HANDLE DesktopHandle,
    _In_opt_ HWND ParentWindowHandle,
    _In_ BOOLEAN IncludeChildren,
    _In_ BOOLEAN ExcludeImmersive,
    _In_opt_ HANDLE ThreadId,
    _Out_ PULONG NumberOfHandles,
    _Outptr_result_buffer_(*NumberOfHandles) HWND** Handles
    )
{
    NTSTATUS status;
    HWND *buffer;
    ULONG entryCount = 0x1000 / sizeof(HWND);
    ULONG returnCount;

    *NumberOfHandles = 0;
    *Handles = NULL;

    if (!NtUserBuildHwndList_Import())
        return STATUS_PROCEDURE_NOT_FOUND;

    while (TRUE)
    {
        SIZE_T allocationSize;

        if (!NT_SUCCESS(RtlSizeTMult(entryCount, sizeof(HWND), &allocationSize)))
            return STATUS_INTEGER_OVERFLOW;

        buffer = (HWND *)PhAllocateZeroSafe(allocationSize);
        if (!buffer)
            return STATUS_NO_MEMORY;

        returnCount = 0;
        status = NtUserBuildHwndList_Import()(
            (HDESK)DesktopHandle,
            ParentWindowHandle,
            IncludeChildren,
            ExcludeImmersive,
            HandleToUlong(ThreadId),
            entryCount,
            buffer,
            &returnCount
            );

        if (status == STATUS_BUFFER_TOO_SMALL)
        {
            PhFree(buffer);
            if (returnCount <= entryCount)
                return status;
            entryCount = returnCount;
            continue;
        }

        if (!NT_SUCCESS(status))
        {
            PhFree(buffer);
            return status;
        }

        // The native count is in HWND elements and includes the (HWND)1 terminator.
        if (returnCount == 0 || returnCount > entryCount || buffer[returnCount - 1] != (HWND)1)
        {
            PhFree(buffer);
            return STATUS_DATA_ERROR;
        }

        *NumberOfHandles = returnCount - 1;
        *Handles = buffer;
        return STATUS_SUCCESS;
    }
}

typedef struct _GET_PROCESS_MAIN_WINDOW_CONTEXT
{
    HWND Window;
    HWND ImmersiveWindow;
    HANDLE ProcessId;
    BOOLEAN IsImmersive;
    BOOLEAN SkipInvisible;
} GET_PROCESS_MAIN_WINDOW_CONTEXT, *PGET_PROCESS_MAIN_WINDOW_CONTEXT;

_Function_class_(PH_WINDOW_ENUM_CALLBACK)
BOOLEAN CALLBACK PhpGetProcessMainWindowEnumWindowsProc(
    _In_ HWND WindowHandle,
    _In_ PVOID Context
    )
{
    PGET_PROCESS_MAIN_WINDOW_CONTEXT context = (PGET_PROCESS_MAIN_WINDOW_CONTEXT)Context;
    CLIENT_ID clientId;
    WINDOWINFO windowInfo;

    if (context->SkipInvisible && !IsWindowVisible(WindowHandle))
        return TRUE;

    if (!NT_SUCCESS(PhGetWindowClientId(WindowHandle, &clientId)))
        return TRUE;

    //if (UlongToHandle(processId) == context->ProcessId && (context->SkipInvisible ?
    //    !((parentWindow = GetParent(WindowHandle)) && IsWindowVisible(parentWindow)) && // skip windows with a visible parent
    //    PhGetWindowTextEx(WindowHandle, PH_GET_WINDOW_TEXT_INTERNAL | PH_GET_WINDOW_TEXT_LENGTH_ONLY, NULL) != 0 : TRUE)) // skip windows with no title

    if (clientId.UniqueProcess == context->ProcessId)
    {
        if (!context->ImmersiveWindow && context->IsImmersive &&
            GetProp(WindowHandle, L"Windows.ImmersiveShell.IdentifyAsMainCoreWindow"))
        {
            context->ImmersiveWindow = WindowHandle;
        }

        windowInfo.cbSize = sizeof(WINDOWINFO);

        if (!context->Window && GetWindowInfo(WindowHandle, &windowInfo) && (windowInfo.dwStyle & WS_DLGFRAME))
        {
            context->Window = WindowHandle;

            // If we're not looking at an immersive process, there's no need to search any more windows.
            if (!context->IsImmersive)
                return FALSE;
        }
    }

    return TRUE;
}

HWND PhGetProcessMainWindow(
    _In_opt_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle
    )
{
    return PhGetProcessMainWindowEx(ProcessId, ProcessHandle, TRUE);
}

HWND PhGetProcessMainWindowEx(
    _In_opt_ HANDLE ProcessId,
    _In_opt_ HANDLE ProcessHandle,
    _In_ BOOLEAN SkipInvisible
    )
{
    GET_PROCESS_MAIN_WINDOW_CONTEXT context;
    HANDLE processHandle = NULL;

    memset(&context, 0, sizeof(GET_PROCESS_MAIN_WINDOW_CONTEXT));
    context.ProcessId = ProcessId;
    context.SkipInvisible = SkipInvisible;

    if (ProcessHandle)
        processHandle = ProcessHandle;
    else
        PhOpenProcess(&processHandle, PROCESS_QUERY_LIMITED_INFORMATION, ProcessId);

    if (processHandle && WindowsVersion >= WINDOWS_8)
        context.IsImmersive = PhIsImmersiveProcess(processHandle);

    PhEnumWindows(PhpGetProcessMainWindowEnumWindowsProc, &context);
    //PhEnumChildWindows(NULL, 0x800, PhpGetProcessMainWindowEnumWindowsProc, &context);

    if (!ProcessHandle && processHandle)
        NtClose(processHandle);

    return context.ImmersiveWindow ? context.ImmersiveWindow : context.Window;
}

ULONG PhGetDialogItemValue(
    _In_ HWND WindowHandle,
    _In_ LONG ControlID
    )
{
    ULONG64 controlValue = 0;
    HWND controlHandle;
    PPH_STRING controlText;

    if (controlHandle = GetDlgItem(WindowHandle, ControlID))
    {
        if (controlText = PhGetWindowText(controlHandle))
        {
            PhStringToInteger64(&controlText->sr, 10, &controlValue);
            PhDereferenceObject(controlText);
        }
    }

    return (ULONG)controlValue;
}

/**
 * Sets the text of a control in a dialog box to the string representation of a specified integer value.
 *
 * \param WindowHandle The handle of the parent window.
 * \param ControlID The control to be changed.
 * \param Value The integer value used to generate the item text.
 * \param Signed Indicates whether the Value parameter is signed or unsigned.
 */
VOID PhSetDialogItemValue(
    _In_ HWND WindowHandle,
    _In_ LONG ControlID,
    _In_ ULONG Value,
    _In_ BOOLEAN Signed
    )
{
    HWND controlHandle;
    WCHAR valueString[PH_INT32_STR_LEN_1];

    if (Signed)
        PhPrintInt32(valueString, (LONG)Value);
    else
        PhPrintUInt32(valueString, Value);

    if (controlHandle = GetDlgItem(WindowHandle, ControlID))
    {
        PhSetWindowText(controlHandle, valueString);
    }
}

/**
 * Sets the title or text of a control in a dialog box.
 *
 * \param WindowHandle The handle of the parent window.
 * \param ControlID The control with a title or text to be set.
 * \param WindowText The text to be copied to the control.
 */
BOOLEAN PhSetDialogItemText(
    _In_ HWND WindowHandle,
    _In_ LONG ControlID,
    _In_ PCWSTR WindowText
    )
{
    HWND controlHandle;

    if (controlHandle = GetDlgItem(WindowHandle, ControlID))
    {
        if (PhSetWindowText(controlHandle, WindowText))
            return TRUE;
    }

    return FALSE;
}

/**
 * Sets the title or text of a control.
 *
 * \param WindowHandle The handle of the parent window.
 * \param WindowText The text to be copied to the control.
 */
BOOLEAN PhSetWindowText(
    _In_ HWND WindowHandle,
    _In_ PCWSTR WindowText
    )
{
    ULONG_PTR result = 0;

    if (NT_SUCCESS(PhSendMessageTimeout(
        WindowHandle,
        WM_SETTEXT,
        0,
        (LPARAM)WindowText,
        1000,
        &result
        )))
    {
        return TRUE;
    }

    //if (SendMessage(WindowHandle, WM_SETTEXT, 0, (LPARAM)WindowText) > 0)
    //{
    //    return TRUE;
    //}

    //if (DefWindowProc(WindowHandle, WM_SETTEXT, 0, (LPARAM)WindowText) > 0)
    //{
    //    return TRUE;
    //}

    return FALSE;
}

VOID PhSetGroupBoxText(
    _In_ HWND WindowHandle,
    _In_ PCWSTR WindowText
    )
{
    // Suspend the groupbox when setting the text otherwise
    // the groupbox doesn't paint the text with dark theme colors. (dmex)

    SendMessage(WindowHandle, WM_SETREDRAW, FALSE, 0);
    PhSetWindowText(WindowHandle, WindowText);
    SendMessage(WindowHandle, WM_SETREDRAW, TRUE, 0);

    PhInvalidateRect(WindowHandle, NULL, FALSE);
}

VOID PhSetWindowAlwaysOnTop(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN AlwaysOnTop
    )
{
    SetFocus(WindowHandle); // HACK - SetWindowPos doesn't work properly without this (wj32)
    SetWindowPos(
        WindowHandle,
        AlwaysOnTop ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0,
        SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE
        );
}

/**
 * Determines whether the specified window is overlapped by other windows.
 *
 * \param WindowHandle Handle to the window to check for overlap.
 * \return TRUE if the window is overlapped by other windows; FALSE otherwise.
 */
BOOLEAN PhIsWindowOverlapped(
    _In_ HWND WindowHandle
    )
{
    RECT rectThisWindow = { 0 };
    RECT rectOtherWindow = { 0 };
    RECT rectIntersection = { 0 };
    HWND windowHandle = WindowHandle;

    if (!PhGetWindowRect(WindowHandle, &rectThisWindow))
        return FALSE;

    while ((windowHandle = GetWindow(windowHandle, GW_HWNDPREV)) && windowHandle != WindowHandle)
    {
        if (!(PhGetWindowStyle(windowHandle) & WS_VISIBLE))
            continue;

        if (!PhGetWindowRect(windowHandle, &rectOtherWindow))
            continue;

        if (!(PhGetWindowStyleEx(windowHandle) & WS_EX_TOPMOST) &&
            PhIntersectRect(&rectIntersection, &rectThisWindow, &rectOtherWindow))
        {
            return TRUE;
        }
    }

    return FALSE;
}

NTSTATUS PhSendMessageTimeout(
    _In_ HWND WindowHandle,
    _In_ ULONG WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam,
    _In_ ULONG Timeout,
    _Out_opt_ PULONG_PTR Result
    )
{
    ULONG_PTR result = 0;

    if (SendMessageTimeout(
        WindowHandle,
        WindowMessage,
        wParam,
        lParam,
        SMTO_ABORTIFHUNG | SMTO_BLOCK,
        Timeout,
        &result
        ))
    {
        if (Result)
        {
            *Result = result;
        }

        return STATUS_SUCCESS;
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Window-callback registration equality function.
 *
 * Compares two  window-callback registration entries by window handle.
 *
 * \param Entry1 First entry pointer.
 * \param Entry2 Second entry pointer.
 * \return TRUE if the window handles match, otherwise FALSE.
 */
_Use_decl_annotations_
BOOLEAN NTAPI PhpWindowCallbackHashtableEqualFunction(
    _In_ PVOID Entry1,
    _In_ PVOID Entry2
    )
{
    return
        ((PPH_PLUGIN_WINDOW_CALLBACK_REGISTRATION)Entry1)->WindowHandle ==
        ((PPH_PLUGIN_WINDOW_CALLBACK_REGISTRATION)Entry2)->WindowHandle;
}

/**
 * Window-callback registration hash function.
 *
 * Returns a hash derived from the window handle member of the registration.
 *
 * \param Entry Entry pointer.
 * \return Computed hash value.
 */
_Use_decl_annotations_
ULONG NTAPI PhpWindowCallbackHashtableHashFunction(
    _In_ PVOID Entry
    )
{
    return PhHashIntPtr((ULONG_PTR)((PPH_PLUGIN_WINDOW_CALLBACK_REGISTRATION)Entry)->WindowHandle);
}

VOID PhRegisterWindowCallback(
    _In_ HWND WindowHandle,
    _In_ PH_PLUGIN_WINDOW_EVENT_TYPE Type,
    _In_opt_ PVOID Context
    )
{
    PH_PLUGIN_WINDOW_CALLBACK_REGISTRATION entry;

    entry.WindowHandle = WindowHandle;
    entry.Type = Type;

    switch (Type) // HACK
    {
    case PH_PLUGIN_WINDOW_EVENT_TYPE_TOPMOST:
        if (PhGetIntegerSetting(L"MainWindowAlwaysOnTop"))
            PhSetWindowAlwaysOnTop(WindowHandle, TRUE);
        break;
    }

    PhAcquireQueuedLockExclusive(&WindowCallbackListLock);
    PhAddEntryHashtable(WindowCallbackHashTable, &entry);
    PhReleaseQueuedLockExclusive(&WindowCallbackListLock);
}

VOID PhUnregisterWindowCallback(
    _In_ HWND WindowHandle
    )
{
    PH_PLUGIN_WINDOW_CALLBACK_REGISTRATION lookupEntry;
    PPH_PLUGIN_WINDOW_CALLBACK_REGISTRATION entry;

    lookupEntry.WindowHandle = WindowHandle;

    PhAcquireQueuedLockExclusive(&WindowCallbackListLock);
    entry = PhFindEntryHashtable(WindowCallbackHashTable, &lookupEntry);
    assert(entry);
    PhRemoveEntryHashtable(WindowCallbackHashTable, entry);
    PhReleaseQueuedLockExclusive(&WindowCallbackListLock);
}

VOID PhWindowNotifyTopMostEvent(
    _In_ BOOLEAN TopMost
    )
{
    PPH_PLUGIN_WINDOW_CALLBACK_REGISTRATION entry;
    ULONG i = 0;

    PhAcquireQueuedLockExclusive(&WindowCallbackListLock);

    while (PhEnumHashtable(WindowCallbackHashTable, &entry, &i))
    {
        if (entry->Type & PH_PLUGIN_WINDOW_EVENT_TYPE_TOPMOST)
        {
            PhSetWindowAlwaysOnTop(entry->WindowHandle, TopMost);
        }
    }

    PhReleaseQueuedLockExclusive(&WindowCallbackListLock);
}

/**
 * Retrieves the environment variables for the specified user.
 *
 * \param Environment A pointer to the new environment block.
 * \param TokenHandle Token to query for user environment variables.
 * If this is a primary token, the token must have TOKEN_QUERY and TOKEN_DUPLICATE access.
 * If the token is an impersonation token, it must have TOKEN_QUERY access.
 * If this parameter is NULL, the returned environment block contains system variables only.
 * \param Inherit Specifies whether to inherit variables from the current process' environment. If this value is TRUE, the process inherits the current process' environment.
 * \return A pointer to the imported procedure, or NULL if the procedure could not be imported.
 * \remarks User-specific environment variables such as %USERPROFILE% are set only when the user's profile is loaded. To load a user's profile, call the LoadUserProfile function.
 */
NTSTATUS PhCreateEnvironmentBlock(
    _Out_ PVOID* Environment,
    _In_opt_ HANDLE TokenHandle,
    _In_ BOOLEAN Inherit
    )
{
    //#include <UserEnv.h>
    //HANDLE profileHandle;
    //
    //if (TokenHandle)
    //{
    //    PROFILEINFO profileInfo = { sizeof(PROFILEINFO) };
    //    LoadUserProfile(TokenHandle, &profileInfo);
    //    profileHandle = profileInfo.hProfile;
    //}

    *Environment = NULL;

    if (CreateEnvironmentBlock_Import()(Environment, TokenHandle, Inherit))
    {
        return STATUS_SUCCESS;
    }

    //if (TokenHandle && profileHandle)
    //{
    //    UnloadUserProfile(TokenHandle, profileHandle);
    //}

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Frees environment variables created by the CreateEnvironmentBlock function.
 *
 * \param Environment A pointer to the new environment block.
 */
VOID PhDestroyEnvironmentBlock(
    _In_ _Post_invalid_ PVOID Environment
    )
{
    DestroyEnvironmentBlock_Import()(Environment);
}

_Success_(return)
BOOLEAN PhRegenerateUserEnvironment(
    _Out_opt_ PVOID* NewEnvironment,
    _In_ BOOLEAN UpdateCurrentEnvironment
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOL (WINAPI *RegenerateUserEnvironment_I)(
        _Out_ PVOID* NewEnvironment,
        _In_ BOOL UpdateCurrentEnvironment
        ) = NULL;
    PVOID environment;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID shell32Handle;

        if (shell32Handle = PhLoadLibrary(L"shell32.dll"))
        {
            RegenerateUserEnvironment_I = PhGetDllBaseProcedureAddress(shell32Handle, "RegenerateUserEnvironment", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!RegenerateUserEnvironment_I)
        return FALSE;

    if (RegenerateUserEnvironment_I(&environment, UpdateCurrentEnvironment))
    {
        if (NewEnvironment)
        {
            *NewEnvironment = environment;
        }
        else
        {
            if (DestroyEnvironmentBlock_Import() && !UpdateCurrentEnvironment)
            {
                DestroyEnvironmentBlock_Import()(environment);
            }
        }

        return TRUE;
    }

    return FALSE;
}

HICON PhGetInternalWindowIcon(
    _In_ HWND WindowHandle,
    _In_ UINT Type
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HICON (WINAPI *InternalGetWindowIcon_I)(
        _In_ HWND WindowHandle,
        _In_ ULONG Type
        ) = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID shell32Handle;

        if (shell32Handle = PhLoadLibrary(L"shell32.dll"))
        {
            InternalGetWindowIcon_I = PhGetDllBaseProcedureAddress(shell32Handle, "InternalGetWindowIcon", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!InternalGetWindowIcon_I)
        return NULL;

    return InternalGetWindowIcon_I(WindowHandle, Type);
}

BOOLEAN PhIsImmersiveProcess(
    _In_ HANDLE ProcessHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&IsImmersiveProcess) IsImmersiveProcess_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion >= WINDOWS_8)
            IsImmersiveProcess_I = PhGetDllProcedureAddressZ(L"user32.dll", "IsImmersiveProcess", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!IsImmersiveProcess_I)
        return FALSE;

    return !!IsImmersiveProcess_I(ProcessHandle);
}

_Success_(return)
BOOLEAN PhGetProcessUIContextInformation(
    _In_ HANDLE ProcessHandle,
    _Out_ PPROCESS_UICONTEXT_INFORMATION UIContext
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetProcessUIContextInformation) GetProcessUIContextInformation_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        if (WindowsVersion >= WINDOWS_8)
            GetProcessUIContextInformation_I = PhGetDllProcedureAddressZ(L"user32.dll", "GetProcessUIContextInformation", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!GetProcessUIContextInformation_I)
        return FALSE;

    return !!GetProcessUIContextInformation_I(ProcessHandle, UIContext);
}

_Success_(return)
BOOLEAN PhGetProcessDpiAwareness(
    _In_ HANDLE ProcessHandle,
    _Out_ PPH_PROCESS_DPI_AWARENESS ProcessDpiAwareness
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetDpiAwarenessContextForProcess) GetDpiAwarenessContextForProcess_I = NULL;
    static typeof(&AreDpiAwarenessContextsEqual) AreDpiAwarenessContextsEqual_I = NULL;
    static BOOL (WINAPI* GetProcessDpiAwarenessInternal_I)(_In_ HANDLE hprocess, _Out_ PROCESS_DPI_AWARENESS* value) = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetLoaderEntryDllBaseZ(L"user32.dll"))
        {
            if (WindowsVersion >= WINDOWS_10_RS1)
            {
                GetDpiAwarenessContextForProcess_I = PhGetDllBaseProcedureAddress(baseAddress, "GetDpiAwarenessContextForProcess", 0);
                AreDpiAwarenessContextsEqual_I = PhGetDllBaseProcedureAddress(baseAddress, "AreDpiAwarenessContextsEqual", 0);
            }

            if (!(GetDpiAwarenessContextForProcess_I && AreDpiAwarenessContextsEqual_I))
            {
                GetProcessDpiAwarenessInternal_I = PhGetDllBaseProcedureAddress(baseAddress, "GetProcessDpiAwarenessInternal", 0);
            }
        }

        PhEndInitOnce(&initOnce);
    }

    if (GetDpiAwarenessContextForProcess_I && AreDpiAwarenessContextsEqual_I)
    {
        DPI_AWARENESS_CONTEXT context = GetDpiAwarenessContextForProcess_I(ProcessHandle);

        if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_UNAWARE))
        {
            *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_UNAWARE;
            return TRUE;
        }

        if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_SYSTEM_AWARE))
        {
            *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_SYSTEM_DPI_AWARE;
            return TRUE;
        }

        if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE))
        {
            *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_PER_MONITOR_DPI_AWARE;
            return TRUE;
        }

        if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2))
        {
            *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_PER_MONITOR_AWARE_V2;
            return TRUE;
        }

        if (AreDpiAwarenessContextsEqual_I(context, DPI_AWARENESS_CONTEXT_UNAWARE_GDISCALED))
        {
            *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_UNAWARE_GDISCALED;
            return TRUE;
        }
    }

    if (GetProcessDpiAwarenessInternal_I)
    {
        PROCESS_DPI_AWARENESS dpiAwareness = PROCESS_DPI_UNAWARE;

        if (GetProcessDpiAwarenessInternal_I(ProcessHandle, &dpiAwareness))
        {
            switch (dpiAwareness)
            {
            case PROCESS_DPI_UNAWARE:
                *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_UNAWARE;
                return TRUE;
            case PROCESS_SYSTEM_DPI_AWARE:
                *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_SYSTEM_DPI_AWARE;
                return TRUE;
            case PROCESS_PER_MONITOR_DPI_AWARE:
                *ProcessDpiAwareness = PH_PROCESS_DPI_AWARENESS_PER_MONITOR_DPI_AWARE;
                return TRUE;
            }
        }
    }

    return FALSE;
}

NTSTATUS PhGetPhysicallyInstalledSystemMemory(
    _Out_ PULONGLONG TotalMemory,
    _Out_ PULONGLONG ReservedMemory
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetPhysicallyInstalledSystemMemory) GetPhysicallyInstalledSystemMemory_I = NULL;
    ULONGLONG physicallyInstalledSystemMemory = 0;

    if (PhBeginInitOnce(&initOnce))
    {
        GetPhysicallyInstalledSystemMemory_I = PhGetDllProcedureAddressZ(L"kernel32.dll", "GetPhysicallyInstalledSystemMemory", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!GetPhysicallyInstalledSystemMemory_I)
    {
        return STATUS_PROCEDURE_NOT_FOUND;
    }

    if (GetPhysicallyInstalledSystemMemory_I(&physicallyInstalledSystemMemory))
    {
        *TotalMemory = physicallyInstalledSystemMemory * ULONGLONG_C(1024);
        *ReservedMemory = physicallyInstalledSystemMemory * ULONGLONG_C(1024)- UInt32x32To64(PhSystemBasicInformation.NumberOfPhysicalPages, PAGE_SIZE);
        return STATUS_SUCCESS;
    }

    *TotalMemory = 0;
    *ReservedMemory = 0;
    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Retrieves the GUI resources used by a session.
 *
 * \param Flags The flags to be used for retrieving the GUI resources.
 * \param Total Pointer to a variable that will receive the total number of GUI resources.
 * \return Returns the status code indicating the success or failure of the operation.
 */
NTSTATUS PhGetSessionGuiResources(
    _In_ ULONG Flags,
    _Out_ PULONG Total
    )
{
    return PhGetProcessGuiResources(GR_GLOBAL, Flags, Total);
}

/**
 * Retrieves the GUI resources used by a process.
 *
 * \param ProcessHandle The handle to the process for which to retrieve the GUI resources.
 * \param Flags The flags to be used for retrieving the GUI resources.
 * \param Total Pointer to a variable that will receive the total number of GUI resources.
 * \return Returns the status code indicating the success or failure of the operation.
 */
NTSTATUS PhGetProcessGuiResources(
    _In_ HANDLE ProcessHandle,
    _In_ ULONG Flags,
    _Out_ PULONG Total
    )
{
    if (*Total = GetGuiResources(ProcessHandle, Flags))
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Retrieves information about the active window or a specified GUI thread.
 *
 * \param ThreadId The identifier for the thread for which information is to be retrieved. If this parameter is NULL, the function returns information for the foreground thread.
 * \param ThreadInfo A pointer to a GUITHREADINFO structure that receives information describing the thread.
 * \return Returns the status code indicating the success or failure of the operation.
 */
NTSTATUS PhGetGUIThreadInfo(
    _In_opt_ HANDLE ThreadId,
    _Out_ PGUITHREADINFO ThreadInfo
    )
{
    ThreadInfo->cbSize = sizeof(GUITHREADINFO);

    if (GetGUIThreadInfo(HandleToUlong(ThreadId), ThreadInfo))
    {
        return STATUS_SUCCESS;
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

BOOLEAN PhGetThreadWin32Thread(
    _In_ HANDLE ThreadId
    )
{
    GUITHREADINFO info;

    return NT_SUCCESS(PhGetGUIThreadInfo(ThreadId, &info));
}

NTSTATUS PhGetSendMessageReceiver(
    _In_ HANDLE ThreadId,
    _Out_ HWND *WindowHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetSendMessageReceiver) GetSendMessageReceiver_I = NULL;
    HWND windowHandle;

    // GetSendMessageReceiver is an undocumented function exported by
    // user32.dll. It retrieves the handle of the window which a thread
    // is sending a message to. (wj32)

    if (PhBeginInitOnce(&initOnce))
    {
        GetSendMessageReceiver_I = PhGetDllProcedureAddressZ(L"user32.dll", "GetSendMessageReceiver", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!GetSendMessageReceiver_I)
    {
        return STATUS_PROCEDURE_NOT_FOUND;
    }

    if (windowHandle = GetSendMessageReceiver_I(ThreadId))
    {
        *WindowHandle = windowHandle;
        return STATUS_SUCCESS;
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

// rev from ExtractIconExW
_Success_(return)
BOOLEAN PhExtractIcon(
    _In_ PCWSTR FileName,
    _Out_opt_ HICON *IconLarge,
    _Out_opt_ HICON *IconSmall
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static LONG (WINAPI *PrivateExtractIconExW)(
        _In_ PCWSTR FileName,
        _In_ LONG IconIndex,
        _Out_opt_ HICON* IconLarge,
        _Out_opt_ HICON* IconSmall,
        _In_ LONG IconCount
        ) = NULL;
    HICON iconLarge = NULL;
    HICON iconSmall = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PrivateExtractIconExW = PhGetDllProcedureAddressZ(L"user32.dll", "PrivateExtractIconExW", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!PrivateExtractIconExW)
        return FALSE;

    if (PrivateExtractIconExW(
        FileName,
        0,
        IconLarge ? &iconLarge : NULL,
        IconSmall ? &iconSmall : NULL,
        1
        ) > 0)
    {
        if (IconLarge)
            *IconLarge = iconLarge;
        if (IconSmall)
            *IconSmall = iconSmall;

        return TRUE;
    }

    if (iconLarge)
        DestroyIcon(iconLarge);
    if (iconSmall)
        DestroyIcon(iconSmall);

    return FALSE;
}

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
 ((ULONG)(BYTE)(ch0) | ((ULONG)(BYTE)(ch1) << 8) | \
 ((ULONG)(BYTE)(ch2) << 16) | ((ULONG)(BYTE)(ch3) << 24 ))
#endif

// https://docs.microsoft.com/en-us/windows/win32/menurc/newheader
// One or more RESDIR structures immediately follow the NEWHEADER structure.
typedef struct _NEWHEADER
{
    USHORT Reserved;
    USHORT ResourceType;
    USHORT ResourceCount;
} NEWHEADER, *PNEWHEADER;

/**
 * Creates an icon handle from a resource directory within a mapped image.
 *
 * \param MappedImage Pointer to a mapped image structure containing the resource data.
 * \param ResourceDirectory Pointer to the resource directory within the mapped image.
 * \param IconDirectory Pointer to the icon directory structure.
 * \param Width The desired width of the icon in pixels.
 * \param Height The desired height of the icon in pixels.
 * \param Flags Flags that control the icon creation behavior.
 * \param IconHandle Pointer to an HICON variable that receives the handle to the created icon.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhCreateIconFromResourceDirectory(
    _In_ PPH_MAPPED_IMAGE MappedImage,
    _In_ PVOID ResourceDirectory,
    _In_ PVOID IconDirectory,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ ULONG Flags,
    _Out_ HICON* IconHandle
    )
{
    NTSTATUS status;
    HICON iconHandle;
    LONG iconResourceId;
    ULONG iconResourceLength;
    PVOID iconResourceBuffer;

    if (!(iconResourceId = LookupIconIdFromDirectoryEx(
        IconDirectory,
        TRUE,
        Width,
        Height,
        Flags
        )))
    {
        return PhGetLastWin32ErrorAsNtStatus();
    }

    status = PhGetMappedImageResourceIndex(
        MappedImage,
        ResourceDirectory,
        -iconResourceId,
        RT_ICON,
        &iconResourceLength,
        &iconResourceBuffer
        );

    if (!NT_SUCCESS(status))
        return status;

    if (
        ((PBITMAPINFOHEADER)iconResourceBuffer)->biSize != sizeof(BITMAPINFOHEADER) &&
        ((PBITMAPCOREHEADER)iconResourceBuffer)->bcSize != sizeof(BITMAPCOREHEADER) &&
        ((PBITMAPCOREHEADER)iconResourceBuffer)->bcSize != MAKEFOURCC(137, 'P', 'N', 'G') &&
        ((PBITMAPCOREHEADER)iconResourceBuffer)->bcSize != MAKEFOURCC('J', 'P', 'E', 'G')
        )
    {
        return STATUS_RESOURCE_TYPE_NOT_FOUND;
    }

    if (!(iconHandle = CreateIconFromResourceEx(
        iconResourceBuffer,
        iconResourceLength,
        TRUE,
        0x30000,
        Width,
        Height,
        Flags
        )))
    {
        return PhGetLastWin32ErrorAsNtStatus();
    }

    *IconHandle = iconHandle;
    return STATUS_SUCCESS;
}

// rev from LdrLoadAlternateResourceModuleEx and GetMunResourceModuleForEnumIfExist (dmex)
/**
 * Retrieves the filename of the \SystemResources\.mun alternate resource (mandatory on 19H1 and later).
 *
 * \param FileName A string containing a file name.
 * \param NativeFileName The type of name format.
 * \param FilePathType
 * \param ResourceFileName A pointer to the MUN filename.
 * \return Successful or errant status.
 * \remarks LdrLoadAlternateResourceModuleEx and GetMunResourceModuleForEnumIfExist always search the parent directory
 * and this function has the same logic and semantics. For example: C:\Windows\explorer.exe -> C:\SystemResources\explorer.exe.mun
 */
NTSTATUS PhGetSystemResourcesFileName(
    _In_ PCPH_STRINGREF FileName,
    _In_ BOOLEAN NativeFileName,
    _In_ RTL_PATH_TYPE FilePathType,
    _Out_ PPH_STRING* ResourceFileName
    )
{
    static CONST PH_STRINGREF directoryName = PH_STRINGREF_INIT(L"\\SystemResources\\");
    static CONST PH_STRINGREF extensionName = PH_STRINGREF_INIT(L".mun");
    PPH_STRING fileName;
    PH_STRINGREF directoryPart;
    PH_STRINGREF fileNamePart;
    PH_STRINGREF baseNamePart;

    if (WindowsVersion < WINDOWS_10_19H1)
        return STATUS_UNSUCCESSFUL;
    if (FilePathType == RtlPathTypeUncAbsolute)
        return STATUS_OBJECT_PATH_SYNTAX_BAD;
    if (!PhGetBasePath(FileName, &directoryPart, &fileNamePart))
        return STATUS_OBJECT_PATH_INVALID;

    if (directoryPart.Length && fileNamePart.Length)
    {
        if (!PhGetBasePath(&directoryPart, &baseNamePart, NULL))
            return STATUS_OBJECT_PATH_INVALID;

        fileName = PhConcatStringRef4(
            &baseNamePart,
            &directoryName,
            &fileNamePart,
            &extensionName
            );

        if (NativeFileName)
        {
            if (PhDoesFileExist(&fileName->sr))
            {
                *ResourceFileName = fileName;
                return STATUS_SUCCESS;
            }
        }
        else
        {
            if (PhDoesFileExistWin32(PhGetString(fileName)))
            {
                *ResourceFileName = fileName;
                return STATUS_SUCCESS;
            }
        }

        PhClearReference(&fileName);
    }

    return STATUS_UNSUCCESSFUL;
}

/**
 * Extracts icons from the specified executable file.
 *
 * \param FileName A string containing a file name.
 * \param NativeFileName The type of name format.
 * \param IconIndex The zero-based index of the icon within the group or a negative number for a specific resource identifier.
 * \param IconLargeWidth
 * \param IconLargeHeight
 * \param IconSmallWidth
 * \param IconSmallHeight
 * \param IconLarge A handle to the large icon within the group or handle to the an icon from the resource identifier.
 * \param IconSmall A handle to the small icon within the group or handle to the an icon from the resource identifier.
 * \return Successful or errant status.
 * \remarks Use this function instead of PrivateExtractIconExW() because images are mapped with SEC_COMMIT and READONLY
 * while PrivateExtractIconExW loads images with EXECUTE and SEC_IMAGE (section allocations and relocation processing).
 */
NTSTATUS PhExtractIconEx(
    _In_ PCPH_STRINGREF FileName,
    _In_ BOOLEAN NativeFileName,
    _In_ LONG IconIndex,
    _In_ LONG IconLargeWidth,
    _In_ LONG IconLargeHeight,
    _In_ LONG IconSmallWidth,
    _In_ LONG IconSmallHeight,
    _Out_opt_ HICON *IconLarge,
    _Out_opt_ HICON *IconSmall
    )
{
    NTSTATUS status;
    HICON iconLarge = NULL;
    HICON iconSmall = NULL;
    PPH_STRING resourceFileName = NULL;
    PH_STRINGREF fileName;
    PH_MAPPED_IMAGE mappedImage;
    PIMAGE_DATA_DIRECTORY dataDirectory;
    PIMAGE_RESOURCE_DIRECTORY resourceDirectory;
    ULONG iconDirectoryResourceLength;
    PNEWHEADER iconDirectoryResource;
    RTL_PATH_TYPE fileNameType;

    fileNameType = PhDetermineDosPathNameType(FileName);

    if (!(fileNameType == RtlPathTypeRooted || fileNameType == RtlPathTypeDriveAbsolute))
        return STATUS_OBJECT_PATH_SYNTAX_BAD;

    status = PhGetSystemResourcesFileName(
        FileName,
        NativeFileName,
        fileNameType,
        &resourceFileName
        );

    if (NT_SUCCESS(status))
    {
        fileName.Buffer = resourceFileName->Buffer;
        fileName.Length = resourceFileName->Length;
    }
    else
    {
        fileName.Buffer = FileName->Buffer;
        fileName.Length = FileName->Length;
    }

    if (PhIsNullOrEmptyStringRef(&fileName))
    {
        PhClearReference(&resourceFileName);
        return FALSE;
    }

    __try
    {
        if (NativeFileName)
        {
            status = PhLoadMappedImageEx(
                &fileName,
                NULL,
                &mappedImage
                );
        }
        else
        {
            status = PhLoadMappedImage(
                PhGetStringRefZ(&fileName),
                NULL,
                &mappedImage
                );
        }

        if (!NT_SUCCESS(status))
        {
            PhClearReference(&resourceFileName);
            return FALSE;
        }

        status = PhGetMappedImageDataDirectory(
            &mappedImage,
            IMAGE_DIRECTORY_ENTRY_RESOURCE,
            &dataDirectory
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        status = PhMappedImageRvaToVa(
            &mappedImage,
            dataDirectory->VirtualAddress,
            &resourceDirectory
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        status = PhGetMappedImageResourceIndex(
            &mappedImage,
            resourceDirectory,
            IconIndex,
            RT_GROUP_ICON,
            &iconDirectoryResourceLength,
            &iconDirectoryResource
            );

        if (!NT_SUCCESS(status))
            goto CleanupExit;

        if (iconDirectoryResource->ResourceType != RES_ICON)
            goto CleanupExit;

        if (IconLarge)
        {
            status = PhCreateIconFromResourceDirectory(
                &mappedImage,
                resourceDirectory,
                iconDirectoryResource,
                IconLargeWidth,
                IconLargeHeight,
                LR_DEFAULTCOLOR,
                &iconLarge
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;
        }

        if (IconSmall)
        {
            status = PhCreateIconFromResourceDirectory(
                &mappedImage,
                resourceDirectory,
                iconDirectoryResource,
                IconSmallWidth,
                IconSmallHeight,
                LR_DEFAULTCOLOR,
                &iconSmall
                );

            if (!NT_SUCCESS(status))
                goto CleanupExit;
        }
    }
    __except (EXCEPTION_EXECUTE_HANDLER)
    {
        status = GetExceptionCode();
    }

CleanupExit:

    PhUnloadMappedImage(&mappedImage);
    PhClearReference(&resourceFileName);

    if (IconLarge && IconSmall)
    {
        if (iconLarge && iconSmall)
        {
            *IconLarge = iconLarge;
            *IconSmall = iconSmall;
            return TRUE;
        }

        if (iconLarge)
            DestroyIcon(iconLarge);
        if (iconSmall)
            DestroyIcon(iconSmall);

        return FALSE;
    }

    if (IconLarge && iconLarge)
    {
        *IconLarge = iconLarge;
        return TRUE;
    }

    if (IconSmall && iconSmall)
    {
        *IconSmall = iconSmall;
        return TRUE;
    }

    if (iconLarge)
        DestroyIcon(iconLarge);
    if (iconSmall)
        DestroyIcon(iconSmall);

    return FALSE;
}

// Imagelist support

HIMAGELIST PhImageListCreate(
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ LONG Flags,
    _In_ LONG InitialCount,
    _In_ LONG GrowCount
    )
{
    HRESULT status;
    IImageList2* imageList;

    status = ImageList_CoCreateInstance(
        &CLSID_ImageList,
        NULL,
        &IID_IImageList2,
        &imageList
        );

    if (SUCCEEDED(status))
    {
        status = IImageList2_Initialize(
            imageList,
            Width,
            Height,
            Flags,
            InitialCount,
            GrowCount
            );
    }

    //if (FAILED(status))
    //{
    //    status = ImageList_CoCreateInstance(
    //        &CLSID_ImageList,
    //        NULL,
    //        &IID_IImageList,
    //        &imageList
    //        );
    //}

    if (FAILED(status))
        return NULL;

    return IImageListToHIMAGELIST(imageList);
}

BOOLEAN PhImageListDestroy(
    _In_opt_ HIMAGELIST ImageListHandle
    )
{
    if (!ImageListHandle)
        return TRUE;

    return SUCCEEDED(IImageList2_Release((IImageList2*)ImageListHandle));
}

BOOLEAN PhImageListSetImageCount(
    _In_ HIMAGELIST ImageListHandle,
    _In_ ULONG Count
    )
{
    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_SetImageCount((IImageList2*)ImageListHandle, Count));
}

BOOLEAN PhImageListGetImageCount(
    _In_ HIMAGELIST ImageListHandle,
    _Out_ PLONG Count
    )
{
    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_GetImageCount((IImageList2*)ImageListHandle, Count));
}

BOOLEAN PhImageListSetBkColor(
    _In_ HIMAGELIST ImageListHandle,
    _In_ COLORREF BackgroundColor
    )
{
    COLORREF previousColor = 0;

    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_SetBkColor(
        (IImageList2*)ImageListHandle,
        BackgroundColor,
        &previousColor
        ));
}

LONG PhImageListAddIcon(
    _In_ HIMAGELIST ImageListHandle,
    _In_ HICON IconHandle
    )
{
    LONG index = INT_ERROR;

    if (!ImageListHandle)
        return INT_ERROR;

    IImageList2_ReplaceIcon(
        (IImageList2*)ImageListHandle,
        INT_ERROR,
        IconHandle,
        &index
        );

    return index;
}

LONG PhImageListAddBitmap(
    _In_ HIMAGELIST ImageListHandle,
    _In_ HBITMAP BitmapImage,
    _In_opt_ HBITMAP BitmapMask
    )
{
    LONG index = INT_ERROR;

    if (!ImageListHandle)
        return INT_ERROR;

    IImageList2_Add(
        (IImageList2*)ImageListHandle,
        BitmapImage,
        BitmapMask,
        &index
        );

    return index;
}

BOOLEAN PhImageListRemoveIcon(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Index
    )
{
    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_Remove(
        (IImageList2*)ImageListHandle,
        Index
        ));
}

HICON PhImageListGetIcon(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Index,
    _In_ ULONG Flags
    )
{
    HICON iconhandle = NULL;

    if (!ImageListHandle)
        return NULL;

    IImageList2_GetIcon(
        (IImageList2*)ImageListHandle,
        Index,
        Flags,
        &iconhandle
        );

    return iconhandle;
}

BOOLEAN PhImageListGetIconSize(
    _In_ HIMAGELIST ImageListHandle,
    _Out_ PLONG cx,
    _Out_ PLONG cy
    )
{
    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_GetIconSize(
        (IImageList2*)ImageListHandle,
        cx,
        cy
        ));
}

BOOLEAN PhImageListReplace(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Index,
    _In_ HBITMAP BitmapImage,
    _In_opt_ HBITMAP BitmapMask
    )
{
    if (!ImageListHandle)
        return FALSE;

    return SUCCEEDED(IImageList2_Replace(
        (IImageList2*)ImageListHandle,
        Index,
        BitmapImage,
        BitmapMask
        ));
}

BOOLEAN PhImageListDrawIcon(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Index,
    _In_ HDC Hdc,
    _In_ LONG x,
    _In_ LONG y,
    _In_ UINT32 Style,
    _In_ BOOLEAN Disabled
    )
{
    if (!ImageListHandle)
        return FALSE;

    return PhImageListDrawEx(
        ImageListHandle,
        Index,
        Hdc,
        x,
        y,
        0,
        0,
        CLR_DEFAULT,
        CLR_DEFAULT,
        Style,
        Disabled ? ILS_SATURATE : ILS_NORMAL
        );
}

BOOLEAN PhImageListDrawEx(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Index,
    _In_ HDC Hdc,
    _In_ LONG x,
    _In_ LONG y,
    _In_ LONG dx,
    _In_ LONG dy,
    _In_ COLORREF BackColor,
    _In_ COLORREF ForeColor,
    _In_ UINT32 Style,
    _In_ ULONG State
    )
{
    IMAGELISTDRAWPARAMS imagelistDraw;

    if (!ImageListHandle)
        return FALSE;

    memset(&imagelistDraw, 0, sizeof(IMAGELISTDRAWPARAMS));
    imagelistDraw.cbSize = sizeof(IMAGELISTDRAWPARAMS);
    imagelistDraw.himl = ImageListHandle;
    imagelistDraw.hdcDst = Hdc;
    imagelistDraw.i = Index;
    imagelistDraw.x = x;
    imagelistDraw.y = y;
    imagelistDraw.cx = dx;
    imagelistDraw.cy = dy;
    imagelistDraw.rgbBk = BackColor;
    imagelistDraw.rgbFg = ForeColor;
    imagelistDraw.fStyle = Style;
    imagelistDraw.fState = State;

    return SUCCEEDED(IImageList2_Draw((IImageList2*)ImageListHandle, &imagelistDraw));
}

BOOLEAN PhImageListSetIconSize(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG cx,
    _In_ LONG cy
    )
{
    return SUCCEEDED(IImageList2_SetIconSize((IImageList2*)ImageListHandle, cx, cy));
}

BOOLEAN PhImageListBeginDrag(
    _In_ HIMAGELIST ImageListHandle,
    _In_ LONG Track,
    _In_ LONG HotspotX,
    _In_ LONG HotspotY
    )
{
    return !!ImageList_BeginDrag(ImageListHandle, Track, HotspotX, HotspotY);
}

BOOLEAN PhImageListDragEnter(
    _In_ HWND LockWindowHandle,
    _In_ LONG x,
    _In_ LONG y
    )
{
    return !!ImageList_DragEnter(LockWindowHandle, x, y);
}

BOOLEAN PhImageListDragShowNolock(
    _In_ BOOLEAN Show
    )
{
    return !!ImageList_DragShowNolock(Show);
}

BOOLEAN PhImageListDragMove(
    _In_ LONG x,
    _In_ LONG y
    )
{
    return !!ImageList_DragMove(x, y);
}

BOOLEAN PhImageListDragLeave(
    _In_ HWND LockWindowHandle
    )
{
    return !!ImageList_DragLeave(LockWindowHandle);
}

VOID PhImageListEndDrag(
    VOID
    )
{
    ImageList_EndDrag();
}

static const PH_FLAG_MAPPING PhpInitiateShutdownMappings[] =
{
    { PH_SHUTDOWN_RESTART, SHUTDOWN_RESTART },
    { PH_SHUTDOWN_POWEROFF, SHUTDOWN_POWEROFF },
    { PH_SHUTDOWN_INSTALL_UPDATES, SHUTDOWN_INSTALL_UPDATES },
    { PH_SHUTDOWN_HYBRID, SHUTDOWN_HYBRID },
    { PH_SHUTDOWN_RESTART_BOOTOPTIONS, SHUTDOWN_RESTART_BOOTOPTIONS },
    { PH_CREATE_PROCESS_EXTENDED_STARTUPINFO, EXTENDED_STARTUPINFO_PRESENT },
};

ULONG PhInitiateShutdown(
    _In_ ULONG Flags
    )
{
    ULONG status;
    ULONG newFlags;

    newFlags = 0;
    PhMapFlags1(&newFlags, Flags, PhpInitiateShutdownMappings, ARRAYSIZE(PhpInitiateShutdownMappings));

    status = InitiateShutdown(
        NULL,
        NULL,
        0,
        SHUTDOWN_FORCE_OTHERS | newFlags,
        SHTDN_REASON_FLAG_PLANNED
        );

    return status;
}

/**
 * Sets shutdown parameters for the current process relative to the other processes in the system.
 *
 * \param Level The shutdown priority for the current process.
 * \param Flags Optional flags for terminating the current process.
 *
 * \return Successful or errant status.
 */
BOOLEAN PhSetProcessShutdownParameters(
    _In_ ULONG Level,
    _In_ ULONG Flags
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&SetProcessShutdownParameters) SetProcessShutdownParameters_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"kernel32.dll"))
        {
            SetProcessShutdownParameters_I = PhGetDllBaseProcedureAddress(baseAddress, "SetProcessShutdownParameters", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!SetProcessShutdownParameters_I)
        return FALSE;

    return !!SetProcessShutdownParameters_I(Level, Flags);
}

// Timeline drawing support

VOID PhCustomDrawTreeTimeLine(
    _In_ HDC Hdc,
    _In_ PRECT CellRect,
    _In_ ULONG Flags,
    _In_opt_ PLARGE_INTEGER StartTime,
    _In_ PLARGE_INTEGER CreateTime
    )
{
    RECT drawRect = *CellRect;
    LONG percent;
    LARGE_INTEGER systemTime;
    LARGE_INTEGER startTime;
    LARGE_INTEGER createTime;

    if (StartTime)
    {
        PhQuerySystemTime(&systemTime);
        startTime.QuadPart = systemTime.QuadPart - StartTime->QuadPart;
        createTime.QuadPart = systemTime.QuadPart - CreateTime->QuadPart;
    }
    else
    {
        static LARGE_INTEGER bootTime = { 0 };

        if (bootTime.QuadPart == 0)
        {
            PhGetSystemBootTime(&bootTime);
        }

        PhQuerySystemTime(&systemTime);
        startTime.QuadPart = systemTime.QuadPart - bootTime.QuadPart;
        createTime.QuadPart = systemTime.QuadPart - CreateTime->QuadPart;
    }

    // Clamp percent between 0 and 100, avoid division by zero.
    if (createTime.QuadPart > startTime.QuadPart || startTime.QuadPart <= 0)
    {
        SetFlag(Flags, PH_DRAW_TIMELINE_OVERFLOW);
        percent = 100;
    }
    else if (createTime.QuadPart <= 0)
    {
        percent = 0;
    }
    else
    {
        ULONG64 timelinePercent = 0;

        PhMultiplyDivide128(
            createTime.QuadPart,
            100,
            startTime.QuadPart,
            (ULONG64)startTime.QuadPart / 2, 
            &timelinePercent
            );
        percent = (LONG)timelinePercent;

        if (percent < 0) percent = 0;
        else if (percent > 100) percent = 100;
    }

    // Fill background and set brush color.
    if (FlagOn(Flags, PH_DRAW_TIMELINE_DARKTHEME))
    {
        FillRect(Hdc, CellRect, PhThemeWindowBackgroundBrush);
        SetDCBrushColor(Hdc, FlagOn(Flags, PH_DRAW_TIMELINE_OVERFLOW) ? RGB(128, 128, 128) : RGB(0, 130, 135));
        SelectBrush(Hdc, PhStockDcBrush);
    }
    else
    {
        FillRect(Hdc, CellRect, (HBRUSH)(COLOR_BTNFACE + 1));
        SetDCBrushColor(Hdc, FlagOn(Flags, PH_DRAW_TIMELINE_OVERFLOW) ? RGB(128, 128, 128) : RGB(158, 202, 158));
        SelectBrush(Hdc, PhStockDcBrush);
    }

    PhInflateRect(&drawRect, -1, -1);
    drawRect.bottom += 1;

    //RECT fillRect = *CellRect;
    //fillRect.right = fillRect.left + ((fillRect.right - fillRect.left) * percent) / 100;
    //PatBlt(
    //    Hdc,
    //    fillRect.left,
    //    fillRect.top,
    //    fillRect.right - fillRect.left,
    //    fillRect.bottom - fillRect.top,
    //    PATCOPY
    //    );
    //
    //LONG left = CellRect->right - PhMultiplyDivideSigned(CellRect->right - CellRect->left, percent, 100);
    //PatBlt(
    //    Hdc,
    //    left,
    //    CellRect->top,
    //    CellRect->right - left,
    //    CellRect->bottom - CellRect->top,
    //    PATCOPY
    //    );

    LONG width = CellRect->right - CellRect->left;
    LONG left = CellRect->right - PhMultiplyDivideSigned(width, percent, 100);
    PatBlt(
        Hdc,
        left,
        CellRect->top,
        width - (left - CellRect->left),
        CellRect->bottom - CellRect->top,
        PATCOPY
        );

    FrameRect(Hdc, CellRect, PhGetStockBrush(GRAY_BRUSH));
}

// Windows Imaging Component (WIC) bitmap support

HBITMAP PhCreateDIBSection(
    _In_opt_ HDC Hdc,
    _In_ PH_BUFFERFORMAT Format,
    _In_ LONG Width,
    _In_ LONG Height,
    _Out_opt_ PVOID* Bits
    )
{
    if (Bits)
    {
        *Bits = NULL;
    }

    switch (Format)
    {
    case PHBF_COMPATIBLEBITMAP:
        {
            return CreateCompatibleBitmap(Hdc, Width, Height);
        }
        break;
    case PHBF_DIB:
    case PHBF_TOPDOWNDIB:
    case PHBF_TOPDOWNMONODIB:
        {
            BITMAPINFO bitmapInfo;

            memset(&bitmapInfo, 0, sizeof(BITMAPINFOHEADER));
            bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bitmapInfo.bmiHeader.biWidth = Width;
            bitmapInfo.bmiHeader.biHeight = Format == PHBF_TOPDOWNDIB ? -Height : Height;
            bitmapInfo.bmiHeader.biPlanes = 1;
            bitmapInfo.bmiHeader.biBitCount = Format == PHBF_TOPDOWNMONODIB ? 1 : 32;
            bitmapInfo.bmiHeader.biCompression = BI_RGB;

            return CreateDIBSection(Hdc, &bitmapInfo, DIB_RGB_COLORS, Bits, NULL, 0);
        }
        break;
    }

    return NULL;
}

HBITMAP PhCreateBitmapHandle(
    _In_ LONG Width,
    _In_ LONG Height,
    _Outptr_opt_ _When_(return != NULL, _Notnull_) PVOID* Bits
    )
{
    HDC hdc;
    HBITMAP bitmapHandle;
    BITMAPINFO bitmapInfo;

    memset(&bitmapInfo, 0, sizeof(BITMAPINFO));
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = Width;
    bitmapInfo.bmiHeader.biHeight = -Height;
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    hdc = PhGetDC(NULL);
    bitmapHandle = CreateDIBSection(hdc, &bitmapInfo, DIB_RGB_COLORS, Bits, NULL, 0);
    PhReleaseDC(NULL, hdc);

    return bitmapHandle;
}

static PCGUID PhpGetImageFormatDecoderType(
    _In_ PH_IMAGE_FORMAT_TYPE Format
    )
{
    switch (Format)
    {
    case PH_IMAGE_FORMAT_TYPE_ICO:
        return &GUID_ContainerFormatIco;
    case PH_IMAGE_FORMAT_TYPE_BMP:
        return &GUID_ContainerFormatBmp;
    case PH_IMAGE_FORMAT_TYPE_JPG:
        return &GUID_ContainerFormatJpeg;
    case PH_IMAGE_FORMAT_TYPE_PNG:
        return &GUID_ContainerFormatPng;
    }

    return &GUID_ContainerFormatRaw;
}

HRESULT PhCreateImagingFactory(
    _Out_ IWICImagingFactory** ImagingFactory
    )
{
    typedef HRESULT (WINAPI* WICCreateImagingFactory_Proxy)(
        _In_  UINT SDKVersion,
        _Out_ IWICImagingFactory** ppIImagingFactory
        );
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static WICCreateImagingFactory_Proxy CreateImagingFactory_I = NULL;
    HRESULT status;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"windowscodecs.dll"))
        {
            CreateImagingFactory_I = PhGetDllBaseProcedureAddress(baseAddress, "WICCreateImagingFactory_Proxy", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (CreateImagingFactory_I)
    {
        status = CreateImagingFactory_I(
            WINCODEC_SDK_VERSION,
            ImagingFactory
            );
    }
    else
    {
        status = PhGetClassObject(
            L"windowscodecs.dll",
            &CLSID_WICImagingFactory,
            &IID_IWICImagingFactory,
            ImagingFactory
            );
    }

    return status;
}

HBITMAP PhLoadImageFormatFromResource(
    _In_ PVOID DllBase,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_ PH_IMAGE_FORMAT_TYPE Format,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    BOOLEAN success = FALSE;
    HBITMAP bitmapHandle = NULL;
    ULONG resourceLength = 0;
    WICInProcPointer resourceBuffer = NULL;
    PVOID bitmapBuffer = NULL;
    IWICImagingFactory* wicImagingFactory = NULL;
    IWICStream* wicBitmapStream = NULL;
    IWICBitmapSource* wicBitmapSource = NULL;
    IWICBitmapDecoder* wicBitmapDecoder = NULL;
    IWICBitmapFrameDecode* wicBitmapFrame = NULL;
    WICPixelFormatGUID pixelFormat;
    UINT sourceWidth = 0;
    UINT sourceHeight = 0;

    if (!NT_SUCCESS(PhLoadResource(DllBase, Name, Type, &resourceLength, &resourceBuffer)))
        goto CleanupExit;

    if (FAILED(PhCreateImagingFactory(&wicImagingFactory)))
        goto CleanupExit;
    if (FAILED(IWICImagingFactory_CreateStream(wicImagingFactory, &wicBitmapStream)))
        goto CleanupExit;
    if (FAILED(IWICStream_InitializeFromMemory(wicBitmapStream, resourceBuffer, resourceLength)))
        goto CleanupExit;
    if (FAILED(IWICImagingFactory_CreateDecoder(wicImagingFactory, PhpGetImageFormatDecoderType(Format), &GUID_VendorMicrosoftBuiltIn, &wicBitmapDecoder)))
        goto CleanupExit;
    if (FAILED(IWICBitmapDecoder_Initialize(wicBitmapDecoder, (IStream*)wicBitmapStream, WICDecodeMetadataCacheOnDemand)))
        goto CleanupExit;
    if (FAILED(IWICBitmapDecoder_GetFrame(wicBitmapDecoder, 0, &wicBitmapFrame)))
        goto CleanupExit;
    if (FAILED(IWICBitmapFrameDecode_GetPixelFormat(wicBitmapFrame, &pixelFormat)))
        goto CleanupExit;

    if (IsEqualGUID(&pixelFormat, &GUID_WICPixelFormat32bppBGRA)) // CreateDIBSection format
    {
        if (FAILED(IWICBitmapFrameDecode_QueryInterface(wicBitmapFrame, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;
    }
    else
    {
        IWICFormatConverter* wicFormatConverter = NULL;

        if (FAILED(IWICImagingFactory_CreateFormatConverter(wicImagingFactory, &wicFormatConverter)))
            goto CleanupExit;

        if (FAILED(IWICFormatConverter_Initialize(
            wicFormatConverter,
            (IWICBitmapSource*)wicBitmapFrame,
            &GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone,
            NULL,
            0.0f,
            WICBitmapPaletteTypeCustom
            )))
        {
            IWICFormatConverter_Release(wicFormatConverter);
            goto CleanupExit;
        }

        if (FAILED(IWICFormatConverter_QueryInterface(wicFormatConverter, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;

        IWICFormatConverter_Release(wicFormatConverter);
    }

    if (!(bitmapHandle = PhCreateBitmapHandle(Width, Height, &bitmapBuffer)))
        goto CleanupExit;

    if (SUCCEEDED(IWICBitmapSource_GetSize(wicBitmapSource, &sourceWidth, &sourceHeight)) && sourceWidth == Width && sourceHeight == Height)
    {
        UINT stride;
        UINT pixelCount;
        UINT size;

        if (!NT_SUCCESS(RtlUIntMult(Width, sizeof(RGBQUAD), &stride)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(Width, Height, &pixelCount)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(pixelCount, sizeof(RGBQUAD), &size)))
            goto CleanupExit;

        if (SUCCEEDED(IWICBitmapSource_CopyPixels(
            wicBitmapSource,
            NULL,
            stride,
            size,
            bitmapBuffer
            )))
        {
            success = TRUE;
        }
    }
    else
    {
        IWICBitmapScaler* wicBitmapScaler = NULL;

        if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wicImagingFactory, &wicBitmapScaler)))
        {
            if (SUCCEEDED(IWICBitmapScaler_Initialize(
                wicBitmapScaler,
                wicBitmapSource,
                Width,
                Height,
                WindowsVersion < WINDOWS_10 ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeHighQualityCubic
                )))
            {
                if (SUCCEEDED(IWICBitmapScaler_CopyPixels(
                    wicBitmapScaler,
                    NULL,
                    Width * sizeof(RGBQUAD),
                    Width * Height * sizeof(RGBQUAD),
                    bitmapBuffer
                    )))
                {
                    success = TRUE;
                }
            }

            IWICBitmapScaler_Release(wicBitmapScaler);
        }
    }

CleanupExit:

    if (wicBitmapSource)
        IWICBitmapSource_Release(wicBitmapSource);
    if (wicBitmapDecoder)
        IWICBitmapDecoder_Release(wicBitmapDecoder);
    if (wicBitmapFrame)
        IWICBitmapFrameDecode_Release(wicBitmapFrame);
    if (wicBitmapStream)
        IWICStream_Release(wicBitmapStream);
    if (wicImagingFactory)
        IWICImagingFactory_Release(wicImagingFactory);

    if (!success)
    {
        if (bitmapHandle) DeleteBitmap(bitmapHandle);
        return NULL;
    }

    return bitmapHandle;
}

HBITMAP PhLoadImageFromAddress(
    _In_ PVOID Buffer,
    _In_ ULONG BufferLength,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    BOOLEAN success = FALSE;
    HBITMAP bitmapHandle = NULL;
    PVOID bitmapBuffer = NULL;
    IWICImagingFactory* wicImagingFactory = NULL;
    IWICStream* wicBitmapStream = NULL;
    IWICBitmapSource* wicBitmapSource = NULL;
    IWICBitmapDecoder* wicBitmapDecoder = NULL;
    IWICBitmapFrameDecode* wicBitmapFrame = NULL;
    WICPixelFormatGUID pixelFormat;
    UINT sourceWidth = 0;
    UINT sourceHeight = 0;

    if (FAILED(PhCreateImagingFactory(&wicImagingFactory)))
        goto CleanupExit;
    if (FAILED(IWICImagingFactory_CreateStream(wicImagingFactory, &wicBitmapStream)))
        goto CleanupExit;
    if (FAILED(IWICStream_InitializeFromMemory(wicBitmapStream, Buffer, BufferLength)))
        goto CleanupExit;
    if (FAILED(IWICImagingFactory_CreateDecoderFromStream(wicImagingFactory, (IStream*)wicBitmapStream, &GUID_VendorMicrosoftBuiltIn, WICDecodeMetadataCacheOnDemand, &wicBitmapDecoder)))
        goto CleanupExit;
    if (FAILED(IWICBitmapDecoder_GetFrame(wicBitmapDecoder, 0, &wicBitmapFrame)))
        goto CleanupExit;
    if (FAILED(IWICBitmapFrameDecode_GetPixelFormat(wicBitmapFrame, &pixelFormat)))
        goto CleanupExit;

    if (IsEqualGUID(&pixelFormat, &GUID_WICPixelFormat32bppBGRA))
    {
        if (FAILED(IWICBitmapFrameDecode_QueryInterface(wicBitmapFrame, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;
    }
    else
    {
        IWICFormatConverter* wicFormatConverter = NULL;

        if (FAILED(IWICImagingFactory_CreateFormatConverter(wicImagingFactory, &wicFormatConverter)))
            goto CleanupExit;

        if (FAILED(IWICFormatConverter_Initialize(
            wicFormatConverter,
            (IWICBitmapSource*)wicBitmapFrame,
            &GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone,
            NULL,
            0.0f,
            WICBitmapPaletteTypeCustom
            )))
        {
            IWICFormatConverter_Release(wicFormatConverter);
            goto CleanupExit;
        }

        if (FAILED(IWICFormatConverter_QueryInterface(wicFormatConverter, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;

        IWICFormatConverter_Release(wicFormatConverter);
    }

    if (!(bitmapHandle = PhCreateBitmapHandle(Width, Height, &bitmapBuffer)))
        goto CleanupExit;

    if (SUCCEEDED(IWICBitmapSource_GetSize(wicBitmapSource, &sourceWidth, &sourceHeight)) && sourceWidth == Width && sourceHeight == Height)
    {
        UINT stride;
        UINT pixelCount;
        UINT size;

        if (!NT_SUCCESS(RtlUIntMult(Width, sizeof(RGBQUAD), &stride)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(Width, Height, &pixelCount)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(pixelCount, sizeof(RGBQUAD), &size)))
            goto CleanupExit;

        if (SUCCEEDED(IWICBitmapSource_CopyPixels(
            wicBitmapSource,
            NULL,
            stride,
            size,
            bitmapBuffer
            )))
        {
            success = TRUE;
        }
    }
    else
    {
        IWICBitmapScaler* wicBitmapScaler = NULL;

        if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wicImagingFactory, &wicBitmapScaler)))
        {
            if (SUCCEEDED(IWICBitmapScaler_Initialize(
                wicBitmapScaler,
                wicBitmapSource,
                Width,
                Height,
                WindowsVersion < WINDOWS_10 ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeHighQualityCubic
                )))
            {
                UINT stride;
                UINT pixelCount;
                UINT size;

                if (!NT_SUCCESS(RtlUIntMult(Width, sizeof(RGBQUAD), &stride)))
                    goto CleanupExit;
                if (!NT_SUCCESS(RtlUIntMult(Width, Height, &pixelCount)))
                    goto CleanupExit;
                if (!NT_SUCCESS(RtlUIntMult(pixelCount, sizeof(RGBQUAD), &size)))
                    goto CleanupExit;

                if (SUCCEEDED(IWICBitmapScaler_CopyPixels(
                    wicBitmapScaler,
                    NULL,
                    stride,
                    size,
                    bitmapBuffer
                    )))
                {
                    success = TRUE;
                }
            }

            IWICBitmapScaler_Release(wicBitmapScaler);
        }
    }

CleanupExit:

    if (wicBitmapSource)
        IWICBitmapSource_Release(wicBitmapSource);
    if (wicBitmapDecoder)
        IWICBitmapDecoder_Release(wicBitmapDecoder);
    if (wicBitmapFrame)
        IWICBitmapFrameDecode_Release(wicBitmapFrame);
    if (wicBitmapStream)
        IWICStream_Release(wicBitmapStream);
    if (wicImagingFactory)
        IWICImagingFactory_Release(wicImagingFactory);

    if (!success)
    {
        if (bitmapHandle) DeleteBitmap(bitmapHandle);
        return NULL;
    }

    return bitmapHandle;
}

// Load image and auto-detect the format (dmex)
HBITMAP PhLoadImageFromResource(
    _In_ PVOID DllBase,
    _In_ PCWSTR Name,
    _In_ PCWSTR Type,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    ULONG resourceLength;
    WICInProcPointer resourceBuffer;

    if (NT_SUCCESS(PhLoadResource(DllBase, Name, Type, &resourceLength, &resourceBuffer)))
    {
        return PhLoadImageFromAddress(resourceBuffer, resourceLength, Width, Height);
    }

    return NULL;
}

// Load image and auto-detect the format (dmex)
HBITMAP PhLoadImageFromFile(
    _In_ PCWSTR FileName,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    BOOLEAN success = FALSE;
    HBITMAP bitmapHandle = NULL;
    PVOID bitmapBuffer = NULL;
    IWICImagingFactory* wicImagingFactory = NULL;
    IWICBitmapSource* wicBitmapSource = NULL;
    IWICBitmapDecoder* wicBitmapDecoder = NULL;
    IWICBitmapFrameDecode* wicBitmapFrame = NULL;
    WICPixelFormatGUID pixelFormat;
    UINT sourceWidth = 0;
    UINT sourceHeight = 0;

    if (FAILED(PhCreateImagingFactory(&wicImagingFactory)))
        goto CleanupExit;
    if (FAILED(IWICImagingFactory_CreateDecoderFromFilename(wicImagingFactory, FileName, &GUID_VendorMicrosoftBuiltIn, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &wicBitmapDecoder)))
        goto CleanupExit;
    if (FAILED(IWICBitmapDecoder_GetFrame(wicBitmapDecoder, 0, &wicBitmapFrame)))
        goto CleanupExit;
    if (FAILED(IWICBitmapFrameDecode_GetPixelFormat(wicBitmapFrame, &pixelFormat)))
        goto CleanupExit;

    if (IsEqualGUID(&pixelFormat, &GUID_WICPixelFormat32bppBGRA))
    {
        if (FAILED(IWICBitmapFrameDecode_QueryInterface(wicBitmapFrame, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;
    }
    else
    {
        IWICFormatConverter* wicFormatConverter = NULL;

        if (FAILED(IWICImagingFactory_CreateFormatConverter(wicImagingFactory, &wicFormatConverter)))
            goto CleanupExit;

        if (FAILED(IWICFormatConverter_Initialize(
            wicFormatConverter,
            (IWICBitmapSource*)wicBitmapFrame,
            &GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone,
            NULL,
            0.0f,
            WICBitmapPaletteTypeCustom
            )))
        {
            IWICFormatConverter_Release(wicFormatConverter);
            goto CleanupExit;
        }

        if (FAILED(IWICFormatConverter_QueryInterface(wicFormatConverter, &IID_IWICBitmapSource, &wicBitmapSource)))
            goto CleanupExit;

        IWICFormatConverter_Release(wicFormatConverter);
    }

    if (!(bitmapHandle = PhCreateBitmapHandle(Width, Height, &bitmapBuffer)))
        goto CleanupExit;

    if (SUCCEEDED(IWICBitmapSource_GetSize(wicBitmapSource, &sourceWidth, &sourceHeight)) && sourceWidth == Width && sourceHeight == Height)
    {
        UINT stride;
        UINT pixelCount;
        UINT size;

        if (!NT_SUCCESS(RtlUIntMult(Width, sizeof(RGBQUAD), &stride)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(Width, Height, &pixelCount)))
            goto CleanupExit;
        if (!NT_SUCCESS(RtlUIntMult(pixelCount, sizeof(RGBQUAD), &size)))
            goto CleanupExit;

        if (SUCCEEDED(IWICBitmapSource_CopyPixels(
            wicBitmapSource,
            NULL,
            stride,
            size,
            bitmapBuffer
            )))
        {
            success = TRUE;
        }
    }
    else
    {
        IWICBitmapScaler* wicBitmapScaler = NULL;

        if (SUCCEEDED(IWICImagingFactory_CreateBitmapScaler(wicImagingFactory, &wicBitmapScaler)))
        {
            if (SUCCEEDED(IWICBitmapScaler_Initialize(
                wicBitmapScaler,
                wicBitmapSource,
                Width,
                Height,
                WindowsVersion < WINDOWS_10 ? WICBitmapInterpolationModeFant : WICBitmapInterpolationModeHighQualityCubic
                )))
            {
                UINT stride;
                UINT pixelCount;
                UINT size;

                if (!NT_SUCCESS(RtlUIntMult(Width, sizeof(RGBQUAD), &stride)))
                    goto CleanupExit;
                if (!NT_SUCCESS(RtlUIntMult(Width, Height, &pixelCount)))
                    goto CleanupExit;
                if (!NT_SUCCESS(RtlUIntMult(pixelCount, sizeof(RGBQUAD), &size)))
                    goto CleanupExit;

                if (SUCCEEDED(IWICBitmapScaler_CopyPixels(
                    wicBitmapScaler,
                    NULL,
                    stride,
                    size,
                    bitmapBuffer
                    )))
                {
                    success = TRUE;
                }
            }

            IWICBitmapScaler_Release(wicBitmapScaler);
        }
    }

CleanupExit:

    if (wicBitmapSource)
        IWICBitmapSource_Release(wicBitmapSource);
    if (wicBitmapDecoder)
        IWICBitmapDecoder_Release(wicBitmapDecoder);
    if (wicBitmapFrame)
        IWICBitmapFrameDecode_Release(wicBitmapFrame);
    if (wicImagingFactory)
        IWICImagingFactory_Release(wicImagingFactory);

    if (!success)
    {
        if (bitmapHandle) DeleteBitmap(bitmapHandle);
        return NULL;
    }

    return bitmapHandle;
}

NTSTATUS PhGetWindowCompositionAttribute(
    _In_ HWND WindowHandle,
    _Inout_ PWINDOWCOMPOSITIONATTRIBUTEDATA AttributeData
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOL (WINAPI* GetWindowCompositionAttribute_I)(
        _In_ HWND WindowHandle,
        _Inout_ PWINDOWCOMPOSITIONATTRIBUTEDATA AttributeData
        ) = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        GetWindowCompositionAttribute_I = PhGetDllProcedureAddressZ(L"user32.dll", "GetWindowCompositionAttribute", 0);
        PhEndInitOnce(&initOnce);
    }

    if (GetWindowCompositionAttribute_I)
    {
        if (GetWindowCompositionAttribute_I(WindowHandle, AttributeData))
        {
            return STATUS_SUCCESS;
        }
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Sets a DWM window composition attribute.
 *
 * \param WindowHandle A handle to the target window.
 * \param AttributeData The attribute, data buffer and buffer length to set.
 * \return NTSTATUS Successful or errant status.
 * \remarks user32!SetWindowCompositionAttribute is a pure forwarder to
 * win32u!NtUserSetWindowCompositionAttribute with no client-side validation, so the
 * system call is invoked directly.
 */
NTSTATUS PhSetWindowCompositionAttribute(
    _In_ HWND WindowHandle,
    _In_ PWINDOWCOMPOSITIONATTRIBUTEDATA AttributeData
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&NtUserSetWindowCompositionAttribute) NtUserSetWindowCompositionAttribute_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetDllHandle(L"win32u.dll"))
        {
            NtUserSetWindowCompositionAttribute_I = PhGetDllBaseProcedureAddress(baseAddress, "NtUserSetWindowCompositionAttribute", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!NtUserSetWindowCompositionAttribute_I)
        return STATUS_PROCEDURE_NOT_FOUND;

    if (NtUserSetWindowCompositionAttribute_I(WindowHandle, AttributeData))
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

NTSTATUS PhSetWindowAcrylicCompositionColor(
    _In_ HWND WindowHandle,
    _In_ ULONG GradientColor
    )
{
    ACCENT_POLICY policy =
    {
        ACCENT_ENABLE_ACRYLICBLURBEHIND,
        ACCENT_WINDOWS11_LUMINOSITY | ACCENT_BORDER_ALL,
        GradientColor,
        0
    };
    WINDOWCOMPOSITIONATTRIBUTEDATA attribute =
    {
        WCA_ACCENT_POLICY,
        &policy,
        sizeof(ACCENT_POLICY)
    };

    return PhSetWindowCompositionAttribute(WindowHandle, &attribute);
}

/**
 * Cloaks or uncloaks a window.
 *
 * A cloaked window remains visible to the window manager (and continues to be
 * composed and rendered) but is not displayed on screen.
 *
 * \param WindowHandle A handle to the target window.
 * \param Cloak TRUE to cloak the window, FALSE to uncloak the window.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhSetWindowCloak(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Cloak
    )
{
    ULONG cloak = Cloak ? TRUE : FALSE;
    WINDOWCOMPOSITIONATTRIBUTEDATA attribute =
    {
        WCA_CLOAK,
        &cloak,
        sizeof(ULONG)
    };

    return PhSetWindowCompositionAttribute(WindowHandle, &attribute);
}

/**
 * Sets the color DWM uses to fill the window's redirection bitmap.
 *
 * The fill color is shown by the compositor before the window has painted
 * (for example during creation or resizing), avoiding white flashes.
 *
 * \param WindowHandle A handle to the target window.
 * \param FillColor The COLORREF used to fill the redirection bitmap.
 * \return NTSTATUS Successful or errant status.
 * \remarks win32kfull!NtUserSetWindowCompositionAttribute (WCA_REDIRECTIONBITMAP_FILL_COLOR, 0x23):
 * - Any non-zero value whose top byte is not 0xFF fails with ERROR_INVALID_PARAMETER,
 *   so FillColor | 0xFF000000 is required.
 * - The top byte is discarded and only the low 24 bits are stored (tagWND+0xB4 = value & 0x00FFFFFF).
 * - A value of 0 returns the window to the default fill (tagWND+0xB4 = 0xFFFFFFFF).
 *   This helper passes 0 through unchanged to reset the fill; any other color gets the marker byte.
 *   As a consequence pure black (RGB(0, 0, 0)) cannot be set; use RGB(0, 0, 1) instead.
 * - The low 24 bits are stored as-is, so they are in COLORREF (0x00BBGGRR) order.
 */
NTSTATUS PhSetWindowRedirectionBitmapFillColor(
    _In_ HWND WindowHandle,
    _In_ COLORREF FillColor
    )
{
    ULONG fillColor = FillColor ? (FillColor | 0xFF000000) : 0;
    WINDOWCOMPOSITIONATTRIBUTEDATA attribute =
    {
        WCA_REDIRECTIONBITMAP_FILL_COLOR,
        &fillColor,
        sizeof(ULONG)
    };

    return PhSetWindowCompositionAttribute(WindowHandle, &attribute);
}

/**
 * Enables or disables alpha for the window's DWM redirection bitmap.
 *
 * \param WindowHandle A handle to the target window.
 * \param Enable TRUE to have DWM honor the redirection bitmap alpha channel, FALSE to treat it as opaque.
 * \return NTSTATUS Successful or errant status.
 * \remarks win32kfull!SetWindowCompositionAlpha (WCA_REDIRECTIONBITMAP_ALPHA, 0x24):
 * - It only applies to top-level windows or layered child windows.
 * - The value becomes a single on/off flag (value != 0), stored as bit 19 (0x80000)
 *   of the window's composition flags.
 * - If the flag is already in the requested state, the call returns success and does nothing else.
 * - Otherwise it updates the flag and passes attribute 0x24 on to DWM.
 * - It never reads the fill color, so it does not change the WCA_REDIRECTIONBITMAP_FILL_COLOR
 *   check. The attribute is set-only (querying it fails with ERROR_INVALID_PARAMETER).
 */
NTSTATUS PhSetWindowRedirectionBitmapAlpha(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Enable
    )
{
    BOOL enable = !!Enable;
    WINDOWCOMPOSITIONATTRIBUTEDATA attribute =
    {
        WCA_REDIRECTIONBITMAP_ALPHA,
        &enable,
        sizeof(BOOL)
    };

    return PhSetWindowCompositionAttribute(WindowHandle, &attribute);
}

/**
 * Queries the persisted "Animation effects" preference from the registry.
 *
 * \return TRUE if animations are enabled (or the preference could not be read),
 * FALSE if animations are disabled.
 * \remarks This reads the per-user UserPreferencesMask value (byte 4, bit 0x02),
 * which backs SPI_GETCLIENTAREAANIMATION. It reflects the persisted setting rather
 * than the live session value and is unaffected by SystemParametersInfo hooks.
 */
BOOLEAN PhGetSystemAnimationsEnabledRegistry(
    VOID
    )
{
    BOOLEAN enabled = TRUE;
    HANDLE keyHandle;
    PKEY_VALUE_PARTIAL_INFORMATION info;

    if (NT_SUCCESS(PhOpenKeyZ(
        &keyHandle,
        KEY_QUERY_VALUE,
        PH_KEY_CURRENT_USER,
        L"Control Panel\\Desktop",
        0
        )))
    {
        if (NT_SUCCESS(PhQueryValueKeyZ(
            keyHandle,
            L"UserPreferencesMask",
            KeyValuePartialInformation,
            &info
            )))
        {
            if (info->Type == REG_BINARY && info->DataLength > 4)
                enabled = !!(info->Data[4] & 0x02);

            PhFree(info);
        }

        NtClose(keyHandle);
    }

    return enabled;
}

HCURSOR PhLoadArrowCursor(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HCURSOR arrowCursorHandle = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        arrowCursorHandle = PhLoadCursor(NULL, IDC_ARROW);
        PhEndInitOnce(&initOnce);
    }

    return arrowCursorHandle;
}

HCURSOR PhLoadDividerCursor(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HCURSOR dividerCursorHandle = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        //dividerCursorHandle = PhLoadCursor(NULL, IDC_SIZEWE);

        if (baseAddress = PhGetLoaderEntryDllBaseZ(L"comctl32.dll"))
        {
            dividerCursorHandle = PhLoadCursor(baseAddress, IDC_DIVIDER);
        }

        PhEndInitOnce(&initOnce);
    }

    return dividerCursorHandle;
}

NTSTATUS PhGetUserObjectInformation(
    _In_ HANDLE Handle,
    _In_ LONG Index,
    _Out_writes_bytes_opt_(UserObjectInformationLength) PVOID UserObjectInformation,
    _In_ ULONG UserObjectInformationLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    if (GetUserObjectInformation(
        Handle,
        Index,
        UserObjectInformation,
        UserObjectInformationLength,
        ReturnLength
        ))
    {
        return STATUS_SUCCESS;
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

NTSTATUS PhIsInteractiveUserSession(
    VOID
    )
{
    NTSTATUS status;
    USEROBJECTFLAGS flags;

    memset(&flags, 0, sizeof(USEROBJECTFLAGS));

    status = PhGetUserObjectInformation(
        GetProcessWindowStation(),
        UOI_FLAGS,
        &flags,
        sizeof(USEROBJECTFLAGS),
        NULL
        );

    if (NT_SUCCESS(status))
    {
        if (BooleanFlagOn(flags.dwFlags, WSF_VISIBLE))
            return STATUS_SUCCESS;

        return STATUS_NOT_GUI_PROCESS;
    }

    return status;
}

NTSTATUS PhGetUserObjectNameInformation(
    _In_ HANDLE Handle,
    _Out_ PPH_STRING* String
    )
{
    NTSTATUS status;
    PPH_STRING string;
    ULONG returnLength;

    status = PhGetUserObjectInformation(
        Handle,
        UOI_NAME,
        NULL,
        0,
        &returnLength
        );

    if (status != STATUS_BUFFER_TOO_SMALL)
        return STATUS_INVALID_BUFFER_SIZE;
    if (!(returnLength % sizeof(WCHAR)) == 0 && returnLength > sizeof(UNICODE_NULL))
        return STATUS_INVALID_BUFFER_SIZE;

    string = PhCreateStringEx(NULL, returnLength - sizeof(UNICODE_NULL));

    status = PhGetUserObjectInformation(
        Handle,
        UOI_NAME,
        string->Buffer,
        (ULONG)string->Length + sizeof(UNICODE_NULL),
        &returnLength
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(string);
        goto CleanupExit;
    }

    PhTrimToNullTerminatorString(string);
    *String = string;
    return STATUS_SUCCESS;

CleanupExit:
    return status;
}

NTSTATUS PhGetUserObjectTypeInformation(
    _In_ HANDLE Handle,
    _Out_ PPH_STRING* String
    )
{
    NTSTATUS status;
    PPH_STRING string;
    ULONG returnLength;

    status = PhGetUserObjectInformation(
        Handle,
        UOI_TYPE,
        NULL,
        0,
        &returnLength
        );

    if (status != STATUS_BUFFER_TOO_SMALL)
        return STATUS_INVALID_BUFFER_SIZE;
    if (!(returnLength % sizeof(WCHAR)) == 0 && returnLength > sizeof(UNICODE_NULL))
        return STATUS_INVALID_BUFFER_SIZE;

    string = PhCreateStringEx(NULL, returnLength - sizeof(UNICODE_NULL));

    status = PhGetUserObjectInformation(
        Handle,
        UOI_TYPE,
        string->Buffer,
        (ULONG)string->Length + sizeof(UNICODE_NULL),
        &returnLength
        );

    if (!NT_SUCCESS(status))
    {
        PhDereferenceObject(string);
        goto CleanupExit;
    }

    PhTrimToNullTerminatorString(string);
    *String = string;
    return STATUS_SUCCESS;

CleanupExit:
    return status;
}

NTSTATUS PhGetUserObjectSidInformationToBuffer(
    _In_ HANDLE Handle,
    _Out_ PPH_USER_OBJECT_SID ObjectSid,
    _In_ ULONG ObjectSidLength,
    _Out_opt_ PULONG ReturnLength
    )
{
    NTSTATUS status;

    status = PhGetUserObjectInformation(
        Handle,
        UOI_USER_SID,
        ObjectSid,
        ObjectSidLength,
        ReturnLength
        );

    return status;
}

NTSTATUS PhGetUserObjectSidInformationCopy(
    _In_ HANDLE Handle,
    _Out_ PSID* ObjectSid
    )
{
    NTSTATUS status;
    ULONG returnLength;
    UCHAR objectSidBuffer[SECURITY_MAX_SID_SIZE];
    PSID objectSid = (PSID)objectSidBuffer;

    status = PhGetUserObjectInformation(
        Handle,
        UOI_USER_SID,
        objectSidBuffer,
        sizeof(objectSidBuffer),
        &returnLength
        );

    if (NT_SUCCESS(status))
    {
        *ObjectSid = PhAllocateCopy(objectSid, PhLengthSid(objectSid));
    }

    return status;
}

PPH_STRING PhGetCurrentWindowStationName(
    VOID
    )
{
    PPH_STRING string;

    if (NT_SUCCESS(PhGetUserObjectNameInformation(
        GetProcessWindowStation(),
        &string
        )))
    {
        return string;
    }

    return PhCreateString(L"WinSta0"); // assume the current window station is WinSta0
}

PPH_STRING PhGetCurrentThreadDesktopName(
    VOID
    )
{
    HDESK desktopHandle;
    PPH_STRING string;

    if (desktopHandle = GetThreadDesktop(HandleToUlong(NtCurrentThreadId())))
    {
        if (NT_SUCCESS(PhGetUserObjectNameInformation(desktopHandle, &string)))
        {
            return string;
        }
    }

    return PhCreateString(L"Default"); // assume the current thread desktop is Default
}

static BOOLEAN PhpInitializeMRUList(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static PVOID comctl32ModuleHandle = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        if (comctl32ModuleHandle = PhLoadLibrary(L"comctl32.dll"))
        {
            CreateMRUList_I = PhGetDllBaseProcedureAddress(comctl32ModuleHandle, "CreateMRUListW", 0);
            AddMRUString_I = PhGetDllBaseProcedureAddress(comctl32ModuleHandle, "AddMRUStringW", 0);
            EnumMRUList_I = PhGetDllBaseProcedureAddress(comctl32ModuleHandle, "EnumMRUListW", 0);
            FreeMRUList_I = PhGetDllBaseProcedureAddress(comctl32ModuleHandle, "FreeMRUList", 0);

            if (!(CreateMRUList_I && AddMRUString_I && EnumMRUList_I && FreeMRUList_I))
            {
                PhFreeLibrary(comctl32ModuleHandle);
                comctl32ModuleHandle = NULL;
            }
        }

        PhEndInitOnce(&initOnce);
    }

    if (comctl32ModuleHandle)
        return TRUE;

    return FALSE;
}

BOOLEAN PhRecentListAddCommand(
    _In_ PPH_STRINGREF Command
)
{
    static CONST PH_STRINGREF prefixSr = PH_STRINGREF_INIT(L"\\1");
    BOOLEAN result = FALSE;
    MRUINFO info;
    HANDLE listHandle;

    if (!PhpInitializeMRUList())
        return FALSE;

    memset(&info, 0, sizeof(MRUINFO));
    info.cbSize = sizeof(MRUINFO);
    info.uMaxItems = UINT_MAX;
    info.hKey = HKEY_CURRENT_USER;
    info.lpszSubKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU";

    if (listHandle = CreateMRUList_I(&info))
    {
        PPH_STRING command = PhConcatStringRef2(Command, &prefixSr);

        if (AddMRUString_I(listHandle, PhGetString(command)) != INT_ERROR)
        {
            result = TRUE;
        }

        PhDereferenceObject(command);

        FreeMRUList_I(listHandle);
    }

    return result;
}

VOID PhEnumerateRecentList(
    _In_ PPH_ENUM_MRULIST_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    MRUINFO info;
    HANDLE listHandle;
    LONG listCount;

    if (!PhpInitializeMRUList())
        return;

    memset(&info, 0, sizeof(MRUINFO));
    info.cbSize = sizeof(MRUINFO);
    info.uMaxItems = UINT_MAX;
    info.hKey = HKEY_CURRENT_USER;
    info.lpszSubKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\RunMRU";

    if (!(listHandle = CreateMRUList_I(&info)))
        return;

    listCount = EnumMRUList_I(
        listHandle,
        MAXINT,
        NULL,
        0
        );

    for (LONG i = 0; i < listCount; i++)
    {
        PH_STRINGREF string;
        SIZE_T returnLength;
        WCHAR buffer[DOS_MAX_PATH_LENGTH] = L"";

        returnLength = EnumMRUList_I(
            listHandle,
            i,
            buffer,
            RTL_NUMBER_OF(buffer)
            );

        if (returnLength >= RTL_NUMBER_OF(buffer))
            continue;
        if (returnLength < sizeof(UNICODE_NULL))
            continue;

        buffer[returnLength] = UNICODE_NULL;

        string.Buffer = buffer;
        string.Length = returnLength * sizeof(WCHAR);

        // trim \\1 (dmex)
        if (string.Buffer[returnLength - 1] == L'1' && string.Buffer[returnLength - 2] == L'\\')
        {
            string.Buffer[returnLength - 2] = UNICODE_NULL;
            string.Length -= 4;
        }

        if (!Callback(&string, Context))
            break;
    }

    FreeMRUList_I(listHandle);
}

/**
 * Forcibly closes the specified window.
 *
 * \param WindowHandle A handle to the window to be closed.
 * \param Force If TRUE, force the destruction of the window if an initial attempt to gently close the window using WM_CLOSE fails. If FALSE, only WM_CLOSE is attempted.
 * \return NTSTATUS Successful or errant status.
 * \remarks https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-endtask
 */
NTSTATUS PhTerminateWindow(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Force
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOL (WINAPI* EndTask_I)(_In_ HWND hWnd, _In_ BOOL fShutDown, _In_ BOOL fForce) = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        EndTask_I = PhGetDllProcedureAddressZ(L"user32.dll", "EndTask", 0);
        PhEndInitOnce(&initOnce);
    }

    if (!EndTask_I)
        return STATUS_PROCEDURE_NOT_FOUND;

    if (EndTask_I(WindowHandle, FALSE, !!Force))
        return STATUS_SUCCESS;

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Queries information for a window using the user subsystem entry NtUserQueryWindow.
 *
 * \param WindowHandle A handle to the target window.
 * \param WindowInfo The WINDOWINFOCLASS selector describing which piece of information to query.
 * \return The value returned by NtUserQueryWindow on success. Returns 0 (NULL) if the
 * function is unavailable or the call fails.
 */
ULONG_PTR PhUserQueryWindow(
    _In_ HWND WindowHandle,
    _In_ WINDOWINFOCLASS WindowInfo
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&NtUserQueryWindow) NtUserQueryWindow_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetDllHandle(L"win32u.dll"))
        {
            NtUserQueryWindow_I = PhGetDllBaseProcedureAddress(baseAddress, "NtUserQueryWindow", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (NtUserQueryWindow_I)
    {
        return NtUserQueryWindow_I(WindowHandle, WindowInfo);
    }

    return 0;
}

/**
 * Opens a handle to the process associated with the specified window.
 *
 * \param ProcessHandle Pointer to a variable that receives the process handle.
 * \param DesiredAccess The access rights requested for the process handle.
 * \param WindowHandle Handle to the window whose associated process is to be opened.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS PhOpenWindowProcess(
    _Out_ PHANDLE ProcessHandle,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ HWND WindowHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&NtUserGetWindowProcessHandle) NtUserGetWindowProcessHandle_I = NULL;
    HANDLE processHandle;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetDllHandle(L"win32u.dll"))
        {
            NtUserGetWindowProcessHandle_I = PhGetDllBaseProcedureAddress(baseAddress, "NtUserGetWindowProcessHandle", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (!NtUserGetWindowProcessHandle_I)
    {
        *ProcessHandle = NULL;
        return STATUS_PROCEDURE_NOT_FOUND;
    }

    if (processHandle = NtUserGetWindowProcessHandle_I(WindowHandle, DesiredAccess))
    {
        *ProcessHandle = processHandle;
        return STATUS_SUCCESS;
    }

    *ProcessHandle = NULL;
    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Retrieves the source of the input message.
 *
 * \param InputMessageSource The INPUT_MESSAGE_SOURCE that holds the device type and the ID of the input message source.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcurrentinputmessagesource
 */
NTSTATUS PhGetInputMessageSource(
    _Out_ INPUT_MESSAGE_SOURCE* InputMessageSource
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetCurrentInputMessageSource) GetCurrentInputMessageSource_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetDllHandle(L"user32.dll"))
        {
            GetCurrentInputMessageSource_I = PhGetDllBaseProcedureAddress(baseAddress, "GetCurrentInputMessageSource", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (GetCurrentInputMessageSource_I)
    {
        if (GetCurrentInputMessageSource_I(InputMessageSource))
        {
            return STATUS_SUCCESS;
        }

        return PhGetLastWin32ErrorAsNtStatus();
    }

    return STATUS_PROCEDURE_NOT_FOUND;
}

/**
 * Retrieves the source of the input message (GetCurrentInputMessageSourceInSendMessage).
 *
 * \param InputMessageSource The INPUT_MESSAGE_SOURCE that holds the device type and the ID of the input message source.
 * \return NTSTATUS Successful or errant status.
 * \sa https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getcimssm
 */
NTSTATUS PhGetInputMessageSourceSM(
    _Out_ INPUT_MESSAGE_SOURCE* InputMessageSource
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static typeof(&GetCIMSSM) GetCIMSSM_I = NULL;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhGetDllHandle(L"user32.dll"))
        {
            GetCIMSSM_I = PhGetDllBaseProcedureAddress(baseAddress, "GetCIMSSM", 0);
        }

        PhEndInitOnce(&initOnce);
    }

    if (GetCIMSSM_I)
    {
        if (GetCIMSSM_I(InputMessageSource))
        {
            return STATUS_SUCCESS;
        }

        return PhGetLastWin32ErrorAsNtStatus();
    }

    return STATUS_PROCEDURE_NOT_FOUND;
}

/**
 * Registers the devices that supply the raw input data.
 *
 * \param Devices An array of RAWINPUTDEVICE structures that represent the devices that supply the raw input.
 * \param Count The number of RAWINPUTDEVICE structures in the array.
 * \return TRUE if the function succeeds, otherwise FALSE.
 */
BOOLEAN NTAPI PhRegisterRawInputDevices(
    _In_reads_(Count) PCRAWINPUTDEVICE Devices,
    _In_ ULONG Count
    )
{
    return RegisterRawInputDevices(Devices, Count, sizeof(RAWINPUTDEVICE));
}

/**
 * Retrieves the raw input from the specified device.
 *
 * \param RawInputHandle A handle to the RAWINPUT structure.
 * \param Command The command flag.
 * \param Buffer A pointer to the data that comes from the RAWINPUT structure.
 * \param Size The size, in bytes, of the data in Buffer.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS NTAPI PhGetRawInputData(
    _In_ HRAWINPUT RawInputHandle,
    _In_ ULONG Command,
    _Out_opt_ PVOID Buffer,
    _Inout_ PULONG Size
    )
{
    if (GetRawInputData(RawInputHandle, Command, Buffer, Size, sizeof(RAWINPUTHEADER)) != UINT_ERROR)
    {
        return STATUS_SUCCESS;
    }

    return PhGetLastWin32ErrorAsNtStatus();
}

/**
 * Retrieves the raw input from the specified device and allocates a buffer for it.
 *
 * \param RawInputHandle A handle to the RAWINPUT structure.
 * \return A pointer to the allocated RAWINPUT structure, or NULL if the operation failed.
 */
PRAWINPUT NTAPI PhGetRawInput(
    _In_ HRAWINPUT RawInputHandle
    )
{
    PRAWINPUT rawInput;
    ULONG size;

    if (!NT_SUCCESS(PhGetRawInputData(RawInputHandle, RID_INPUT, NULL, &size)))
        return NULL;

    rawInput = PhAllocate(size);

    if (!NT_SUCCESS(PhGetRawInputData(RawInputHandle, RID_INPUT, rawInput, &size)))
    {
        PhFree(rawInput);
        return NULL;
    }

    return rawInput;
}

// Buffered paint
//
// Implements a UxTheme-free buffered paint API using per-thread FLS caching for
// zero-allocation repaint paths. Each thread owns one cache slot holding a
// memory DC and a 32-bpp top-down DIB section. PhBeginBufferedPaint reuses the
// cached bitmap when it is large enough and reallocates only when a larger
// surface is needed. Oversized rectangles (larger than PH_BP_MAX_CACHE_AREA)
// and GDI failures fall back to transient per-call allocations.
//
// Each thread has its own FLS slot, so no locking is required. Nested
// PhBeginBufferedPaint calls on the same thread are asserted against in debug
// builds.

#define PH_BP_MIN_DIM 64                    // never shrink the cache below this
#define PH_BP_MAX_CACHE_AREA (4096 * 2160)  // larger rects allocate per-call

/**
 * Per-thread buffered paint cache, stored in FLS. The PH_BP_CACHE and
 * PPH_BP_CACHE typedefs are declared in guisup.h; this completes the tag.
 */
typedef struct _PH_BP_CACHE
{
    HDC Hdc;            // memory DC (created once, reused)
    HBITMAP Bitmap;     // DIB section currently sized AllocWidth x AllocHeight
    PVOID Bits;         // raw pixel pointer from CreateDIBSection (32 bpp)
    LONG AllocWidth;    // allocated bitmap width
    LONG AllocHeight;   // allocated bitmap height
    BOOLEAN InUse;      // nesting guard
} PH_BP_CACHE;

/**
 * FLS destructor for a per-thread cache slot.
 *
 * \param Parameter The PH_BP_CACHE slot being released on thread exit.
 */
VOID NTAPI PhFreeBufferedPaintCache(
    _In_ PVOID Parameter
    )
{
    PPH_BP_CACHE cache = Parameter;

    if (!cache)
        return;

    // If the thread died mid-paint InUse is TRUE; we cannot safely deselect, so
    // we leak the objects rather than corrupt GDI state.
    if (!cache->InUse)
    {
        if (cache->Bitmap)
            DeleteBitmap(cache->Bitmap);
        if (cache->Hdc)
            DeleteDC(cache->Hdc);
    }

    PhFree(cache);
}

/**
 * Returns the calling thread's buffered paint cache slot, allocating one on
 * first use. Returns NULL when the FLS index has not been initialized.
 */
_Must_inspect_result_
PPH_BP_CACHE PhGetBufferedPaintCache(
    VOID
    )
{
    PPH_BP_CACHE cache;

    if (PhBufferedPaintFlsIndex == FLS_OUT_OF_INDEXES)
        return NULL;

    cache = FlsGetValue(PhBufferedPaintFlsIndex);

    if (!cache)
    {
        cache = PhAllocateZero(sizeof(PH_BP_CACHE));

        if (cache)
        {
            FlsSetValue(PhBufferedPaintFlsIndex, cache);
        }
    }

    return cache;
}

/**
 * Ensures the cache slot owns a top-down 32-bpp DIB section at least
 * Width x Height pixels, reusing the existing bitmap when large enough.
 */
BOOLEAN PhEnsureBufferedPaintBitmap(
    _In_ PPH_BP_CACHE Cache,
    _In_ HDC ReferenceHdc,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    PVOID bits;
    HBITMAP bitmap;
    LONG allocWidth = __max(Width, PH_BP_MIN_DIM);
    LONG allocHeight = __max(Height, PH_BP_MIN_DIM);

    if (Cache->Bitmap &&
        Cache->AllocWidth >= Width &&
        Cache->AllocHeight >= Height)
    {
        return TRUE; // cached bitmap is large enough
    }

    if (Cache->Bitmap)
    {
        DeleteBitmap(Cache->Bitmap);
        Cache->Bitmap = NULL;
        Cache->Bits = NULL;
    }

    if (bitmap = PhCreateDIBSection(
        ReferenceHdc,
        PHBF_TOPDOWNDIB,
        allocWidth,
        allocHeight,
        &bits
        ))
    {
        Cache->AllocWidth = allocWidth;
        Cache->AllocHeight = allocHeight;
        Cache->Bitmap = bitmap;
        Cache->Bits = bits;
        return TRUE;
    }

    return FALSE;
}

/**
 * Allocates a fresh DC and DIB for an oversized or fallback paint. Returns a
 * heap-allocated cache slot owned by the caller's PH_BUFFERED_PAINT.
 */
PPH_BP_CACHE PhAllocateTransientBufferedPaint(
    _In_ HDC ReferenceHdc,
    _In_ LONG Width,
    _In_ LONG Height
    )
{
    PPH_BP_CACHE cache;
    HBITMAP bitmap;

    cache = PhAllocateZero(sizeof(PH_BP_CACHE));

    if (!cache)
        return NULL;

    cache->Hdc = CreateCompatibleDC(ReferenceHdc);

    if (!cache->Hdc)
        goto CleanupExit;

    bitmap = PhCreateDIBSection(
        ReferenceHdc,
        PHBF_TOPDOWNDIB,
        Width,
        Height,
        &cache->Bits
        );

    if (!bitmap)
        goto CleanupExit;

    cache->Bitmap = bitmap;
    cache->AllocWidth = Width;
    cache->AllocHeight = Height;
    return cache;

CleanupExit:
    if (cache->Hdc)
        DeleteDC(cache->Hdc);
    PhFree(cache);
    return NULL;
}

#ifndef PHLIB_PAINT_BUFFER
static VOID NTAPI PhpBufferedPaintUxThemeFlsCallback(
    _In_opt_ PVOID Value
    )
{
    if (Value)
        BufferedPaintUnInit();
}
#endif

/**
 * Initializes UxTheme buffered painting on the calling thread. FLS indices
 * are allocated once per process; their callbacks release thread state.
 *
 * \return TRUE on success. Safe to call multiple times on a thread.
 */
BOOLEAN PhBufferedPaintInit(
    VOID
    )
{
    if (PhBeginInitOnce(&PhpBufferedPaintInitOnce))
    {
#ifndef PHLIB_PAINT_BUFFER
        PhpBufferedPaintUxThemeFlsIndex = FlsAlloc(PhpBufferedPaintUxThemeFlsCallback);
#else
        PhBufferedPaintFlsIndex = FlsAlloc(PhFreeBufferedPaintCache);
#endif
        PhEndInitOnce(&PhpBufferedPaintInitOnce);
    }

#ifndef PHLIB_PAINT_BUFFER
    if (PhpBufferedPaintUxThemeFlsIndex == FLS_OUT_OF_INDEXES)
        return FALSE;

    if (FlsGetValue(PhpBufferedPaintUxThemeFlsIndex))
        return TRUE;

    if (!HR_SUCCESS(BufferedPaintInit()))
        return FALSE;

    if (!FlsSetValue(PhpBufferedPaintUxThemeFlsIndex, (PVOID)1))
    {
        BufferedPaintUnInit();
        return FALSE;
    }

    return TRUE;
#else
    return PhBufferedPaintFlsIndex != FLS_OUT_OF_INDEXES;
#endif
}

/**
 * Uninitializes UxTheme buffered painting on the calling thread. Other
 * threads retain their state until they call this function or exit.
 */
VOID PhBufferedPaintUnInit(
    VOID
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (PhpBufferedPaintUxThemeFlsIndex != FLS_OUT_OF_INDEXES &&
        FlsGetValue(PhpBufferedPaintUxThemeFlsIndex))
    {
        if (FlsSetValue(PhpBufferedPaintUxThemeFlsIndex, NULL))
            BufferedPaintUnInit();
    }
#endif
}

/**
 * Acquires (or creates) the per-thread cached DC and DIB, prepares it to cover
 * TargetRect, and returns the memory DC in PaintHdc.
 *
 * \param TargetHdc The DC that the buffer will be blitted to on End.
 * \param TargetRect The paint rectangle in TargetHdc coordinates.
 * \param BufferedPaint Receives the buffered paint state.
 * \param PaintHdc Receives the memory DC to paint into.
 * \return TRUE on success. On FALSE the caller should draw directly into
 * TargetHdc.
 */
_Must_inspect_result_
BOOLEAN PhBeginBufferedPaint(
    _In_ HDC TargetHdc,
    _In_ const RECT* TargetRect,
    _In_ PH_BUFFERFORMAT Format,
    _In_opt_ const PH_PAINTPARAMS* PaintParams,
    _Out_ PPH_BUFFERED_PAINT BufferedPaint,
    _Out_ HDC* PaintHdc
    )
{
    LONG width;
    LONG height;
#ifdef PHLIB_PAINT_BUFFER
    PPH_BP_CACHE cache;
#endif

    memset(BufferedPaint, 0, sizeof(PH_BUFFERED_PAINT));
    *PaintHdc = NULL;

    width = TargetRect->right - TargetRect->left;
    height = TargetRect->bottom - TargetRect->top;

    if (width <= 0 || height <= 0)
        return FALSE;

#ifndef PHLIB_PAINT_BUFFER
    {
        HPAINTBUFFER paintBuffer;
        HDC paintHdc;
        BP_PAINTPARAMS paintParams;
        PBP_PAINTPARAMS paintParamsPointer = NULL;

        if (PaintParams)
        {
            memset(&paintParams, 0, sizeof(paintParams));
            paintParams.cbSize = sizeof(paintParams);
            paintParams.dwFlags = PaintParams->Flags;
            paintParams.prcExclude = (RECT*)PaintParams->ExcludeRect;

            if (PaintParams->BlendFunction)
                paintParams.pBlendFunction = (BLENDFUNCTION*)PaintParams->BlendFunction;

            paintParamsPointer = &paintParams;
        }

        if (!PhBufferedPaintInit())
            return FALSE;

        if (!(paintBuffer = BeginBufferedPaint(
            TargetHdc,
            TargetRect,
            (BP_BUFFERFORMAT)Format,
            paintParamsPointer,
            &paintHdc
            )))
        {
            return FALSE;
        }

        BufferedPaint->PaintBuffer = paintBuffer;
        BufferedPaint->TargetHdc = TargetHdc;
        BufferedPaint->TargetRect = *TargetRect;
        BufferedPaint->PaintWidth = width;
        BufferedPaint->PaintHeight = height;
        BufferedPaint->Valid = TRUE;
        *PaintHdc = paintHdc;
        return TRUE;
    }
#else
    cache = PhGetBufferedPaintCache();

    // Reuse the per-thread DC and DIB. Creating them on every call and storing them in the
    // cache leaked one DC and one bitmap per paint until the process hit the GDI quota. (dmex)
    if (cache && !cache->InUse)
    {
        if (!cache->Hdc)
            cache->Hdc = CreateCompatibleDC(TargetHdc);

        // Snapshot the DC so End can undo whatever the caller selected into it (fonts,
        // brushes, clip, origin); otherwise those objects stay selected in the reused DC
        // and their owners can't delete them.
        if (cache->Hdc && PhEnsureBufferedPaintBitmap(cache, TargetHdc, width, height) && SaveDC(cache->Hdc))
        {
            BufferedPaint->OwnsDc = FALSE;
            BufferedPaint->OwnsBitmap = FALSE;
            cache->InUse = TRUE;
        }
        else
        {
            cache = NULL;
        }
    }
    else
    {
        cache = NULL;
    }

    // Nested paint on this thread or cache failure: use a transient buffer owned (and
    // destroyed) by PhEndBufferedPaint.
    if (!cache)
    {
        if (!(cache = PhAllocateTransientBufferedPaint(TargetHdc, width, height)))
            return FALSE;

        BufferedPaint->OwnsDc = TRUE;
        BufferedPaint->OwnsBitmap = TRUE;
    }

    BufferedPaint->Cache = cache;
    BufferedPaint->TargetHdc = TargetHdc;
    BufferedPaint->TargetRect = *TargetRect;
    BufferedPaint->PaintWidth = width;
    BufferedPaint->PaintHeight = height;
    BufferedPaint->Valid = TRUE;
    BufferedPaint->OldBitmap = SelectBitmap(cache->Hdc, cache->Bitmap);

    // Shift the logical origin so GDI and GDI+ map our original RECT coordinates
    // down to (0,0) on the memory bitmap automatically.
    SetWindowOrgEx(cache->Hdc, TargetRect->left, TargetRect->top, NULL);

    // Copy the existing screen pixels into the buffer. This initializes the whole paint
    // rectangle, so stale content from another control sharing the cached bitmap can't
    // bleed through, and translucent overlays (like button hovers) don't draw over blackness.
    BitBlt(
        cache->Hdc,
        TargetRect->left,
        TargetRect->top,
        width,
        height,
        TargetHdc,
        TargetRect->left,
        TargetRect->top,
        SRCCOPY
        );

    *PaintHdc = cache->Hdc;
    return TRUE;
#endif
}

/**
 * Blits (when UpdateTarget) the buffer to the target DC, deselects the bitmap,
 * and returns the cache slot to its free state (or destroys transient objects).
 *
 * \param BufferedPaint The buffered paint state from PhBeginBufferedPaint.
 * \param UpdateTarget TRUE to blit the buffer to the target DC.
 */
VOID PhEndBufferedPaint(
    _In_ PPH_BUFFERED_PAINT BufferedPaint,
    _In_ BOOLEAN UpdateTarget
    )
{
    if (!BufferedPaint || !BufferedPaint->Valid)
        return;

#ifndef PHLIB_PAINT_BUFFER
    if (BufferedPaint->PaintBuffer)
    {
        EndBufferedPaint(BufferedPaint->PaintBuffer, UpdateTarget);
        BufferedPaint->PaintBuffer = NULL;
    }

    BufferedPaint->Valid = FALSE;
#else
    if (UpdateTarget &&BufferedPaint->PaintWidth > 0 && BufferedPaint->PaintHeight > 0)
    {
        BitBlt(
            BufferedPaint->TargetHdc,
            BufferedPaint->TargetRect.left, BufferedPaint->TargetRect.top,
            BufferedPaint->PaintWidth, BufferedPaint->PaintHeight,
            BufferedPaint->Cache->Hdc,
            BufferedPaint->TargetRect.left, BufferedPaint->TargetRect.top,
            SRCCOPY
            );
    }

    if (BufferedPaint->OldBitmap)
    {
        SelectBitmap(BufferedPaint->Cache->Hdc, BufferedPaint->OldBitmap);
        BufferedPaint->OldBitmap = NULL;
    }

    // The cached DC is reused by the next paint on this thread; restore the state saved by Begin.
    if (!BufferedPaint->OwnsDc)
        RestoreDC(BufferedPaint->Cache->Hdc, -1);

    if (BufferedPaint->OwnsDc || BufferedPaint->OwnsBitmap)
    {
        if (BufferedPaint->OwnsBitmap && BufferedPaint->Cache->Bitmap)
        {
            DeleteBitmap(BufferedPaint->Cache->Bitmap);
            BufferedPaint->Cache->Bitmap = NULL;
        }

        if (BufferedPaint->OwnsDc && BufferedPaint->Cache->Hdc)
        {
            DeleteDC(BufferedPaint->Cache->Hdc);
            BufferedPaint->Cache->Hdc = NULL;
        }

        PhFree(BufferedPaint->Cache);
        BufferedPaint->Cache = NULL;
    }
    else if (BufferedPaint->Cache)
    {
        BufferedPaint->Cache->InUse = FALSE;
    }
#endif
}

/**
 * Clears (zeroes) the sub-rectangle Rect of the buffer. Zeros in a 32-bpp
 * top-down DIB mean transparent black (ARGB 0x00000000). Pass Rect = NULL to
 * clear the entire paint rectangle.
 */
BOOLEAN PhBufferedPaintClear(
    _In_ PPH_BUFFERED_PAINT BufferedPaint,
    _In_opt_ const RECT* Rect
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
        return FALSE;

    return HR_SUCCESS(BufferedPaintClear(BufferedPaint->PaintBuffer, Rect));
#else
    RECT clearRect;

    if (!BufferedPaint || !BufferedPaint->Valid)
        return FALSE;

    clearRect = Rect ? *Rect : BufferedPaint->TargetRect;

    // Fast path: use the raw bits pointer when available.
    if (BufferedPaint->Cache->Bits)
    {
        LONG rowStride = BufferedPaint->Cache->AllocWidth * 4; // 4 bytes per pixel
        LONG x0 = clearRect.left - BufferedPaint->TargetRect.left;
        LONG y0 = clearRect.top - BufferedPaint->TargetRect.top;
        LONG x1 = clearRect.right - BufferedPaint->TargetRect.left;
        LONG y1 = clearRect.bottom - BufferedPaint->TargetRect.top;
        LONG clampX0 = __max(x0, 0);
        LONG clampY0 = __max(y0, 0);
        LONG clampX1 = __min(x1, BufferedPaint->PaintWidth);
        LONG clampY1 = __min(y1, BufferedPaint->PaintHeight);
        LONG spanBytes = (clampX1 - clampX0) * 4;
        LONG row;
        PBYTE base = BufferedPaint->Cache->Bits;

        if (spanBytes <= 0 || clampY1 <= clampY0)
            return TRUE;

        for (row = clampY0; row < clampY1; row++)
        {
            memset(base + (SIZE_T)row * rowStride + (SIZE_T)clampX0 * 4, 0, (SIZE_T)spanBytes);
        }

        return TRUE;
    }

    // Fallback: PatBlt with a black brush.
    {
        LONG x = clearRect.left;
        LONG y = clearRect.top;
        LONG width = clearRect.right - clearRect.left;
        LONG height = clearRect.bottom - clearRect.top;

        return !!PatBlt(BufferedPaint->Cache->Hdc, x, y, width, height, BLACKNESS);
    }
#endif
}

/**
 * Sets the alpha channel of every pixel in sub-rectangle Rect to Alpha. This is
 * a direct write to the DIB bits; no GDI round-trip is needed.
 *
 * \param Alpha 0 = fully transparent, 255 = fully opaque.
 * \param Rect Sub-rectangle in buffer coordinates. Pass NULL for the full rect.
 * \return FALSE if the buffer has no DIB bits (fallback compatible-bitmap path).
 */
BOOLEAN PhBufferedPaintSetAlpha(
    _In_ PPH_BUFFERED_PAINT BufferedPaint,
    _In_opt_ const RECT* Rect,
    _In_ BYTE Alpha
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
        return FALSE;

    return HR_SUCCESS(BufferedPaintSetAlpha(BufferedPaint->PaintBuffer, Rect, Alpha));
#else
    RECT setRect;
    LONG x0, y0, x1, y1, row, col;
    PBYTE base;
    LONG rowStride;

    if (!BufferedPaint || !BufferedPaint->Valid)
        return FALSE;

    if (!BufferedPaint->Cache->Bits)
        return FALSE; // compatible bitmap - no direct access

    setRect = Rect ? *Rect : BufferedPaint->TargetRect;

    x0 = __max(setRect.left - BufferedPaint->TargetRect.left, 0);
    y0 = __max(setRect.top - BufferedPaint->TargetRect.top, 0);
    x1 = __min(setRect.right - BufferedPaint->TargetRect.left, BufferedPaint->PaintWidth);
    y1 = __min(setRect.bottom - BufferedPaint->TargetRect.top, BufferedPaint->PaintHeight);

    if (x1 <= x0 || y1 <= y0)
        return TRUE;

    base = BufferedPaint->Cache->Bits;
    rowStride = BufferedPaint->Cache->AllocWidth * 4;

    for (row = y0; row < y1; row++)
    {
        PBYTE rowPointer = base + (SIZE_T)row * rowStride + (SIZE_T)x0 * 4;

        for (col = x0; col < x1; col++, rowPointer += 4)
        {
            rowPointer[3] = Alpha; // BGRA layout: byte[3] is alpha
        }
    }

    return TRUE;
#endif
}

/**
 * Returns a pointer to the top-left pixel of the buffer DIB and the row stride
 * in pixels (the DIB is 32 bpp, so one RGBQUAD per pixel).
 *
 * \param Bits Receives the start of the pixel data.
 * \param WidthInPixels Receives the number of pixels per scan line (AllocWidth,
 * which may be wider than the paint width for caching reasons).
 * \return FALSE if the buffer has no DIB bits (fallback compatible-bitmap path
 * or invalid handle).
 */
BOOLEAN PhGetBufferedPaintBits(
    _In_ const PH_BUFFERED_PAINT* BufferedPaint,
    _Out_ RGBQUAD** Bits,
    _Out_ PLONG WidthInPixels
    )
{
    *Bits = NULL;
    *WidthInPixels = 0;

#ifndef PHLIB_PAINT_BUFFER
    RGBQUAD* bits;
    INT widthInPixels;

    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
        return FALSE;

    if (!HR_SUCCESS(GetBufferedPaintBits(BufferedPaint->PaintBuffer, &bits, &widthInPixels)))
        return FALSE;

    *Bits = bits;
    *WidthInPixels = widthInPixels;
    return TRUE;
#else
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->Cache)
        return FALSE;

    if (!BufferedPaint->Cache->Bits)
        return FALSE;

    *Bits = BufferedPaint->Cache->Bits;
    *WidthInPixels = BufferedPaint->Cache->AllocWidth;
    return TRUE;
#endif
}

/**
 * Extended variant of PhGetBufferedPaintBits that also returns the byte stride
 * and a pointer to the first pixel of the paint rectangle.
 *
 * \param Bits Receives the pixel data base pointer (top-left of allocation).
 * \param WidthInPixels Receives the scan-line width in pixels (>= paint width).
 * \param WidthInBytes Receives the scan-line width in bytes (AllocWidth * 4).
 * \param FirstPaintPixel Receives a pointer to the first paint pixel, ready for
 * direct pixel loops over the paint width and height.
 * \return FALSE if no DIB bits are available.
 */
BOOLEAN PhGetBufferedPaintBitsEx(
    _In_ const PH_BUFFERED_PAINT* BufferedPaint,
    _Out_ RGBQUAD** Bits,
    _Out_ PLONG WidthInPixels,
    _Out_ PLONG WidthInBytes,
    _Out_ RGBQUAD** FirstPaintPixel
    )
{
    assert(Bits);
    assert(WidthInPixels);
    assert(WidthInBytes);
    assert(FirstPaintPixel);

    *Bits = NULL;
    *WidthInPixels = 0;
    *WidthInBytes = 0;
    *FirstPaintPixel = NULL;

#ifndef PHLIB_PAINT_BUFFER
    {
        RGBQUAD* bits;
        INT widthInPixels;

        if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
            return FALSE;

        if (!HR_SUCCESS(GetBufferedPaintBits(BufferedPaint->PaintBuffer, &bits, &widthInPixels)))
            return FALSE;

        // UxTheme's buffer covers exactly the target rectangle, so the first
        // paint pixel is the start of the bits.
        *Bits = bits;
        *WidthInPixels = widthInPixels;
        *WidthInBytes = widthInPixels * 4;
        *FirstPaintPixel = bits;
        return TRUE;
    }
#else
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->Cache || !BufferedPaint->Cache->Bits)
        return FALSE;

    *Bits = BufferedPaint->Cache->Bits;
    *WidthInPixels = BufferedPaint->Cache->AllocWidth;
    *WidthInBytes = BufferedPaint->Cache->AllocWidth * 4;
    // The top-down DIB's row 0 corresponds to TargetRect.top in window
    // coordinates because SetWindowOrgEx was applied to the memory DC. The pixel
    // at (TargetRect.left, TargetRect.top) is therefore always at offset 0 in
    // the surface.
    *FirstPaintPixel = BufferedPaint->Cache->Bits;
    return TRUE;
#endif
}

/**
 * Returns the memory DC to paint into. Valid between Begin and End. Returns
 * NULL if BufferedPaint is invalid.
 */
HDC PhGetBufferedPaintDC(
    _In_ const PH_BUFFERED_PAINT* BufferedPaint
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
        return NULL;

    return GetBufferedPaintDC(BufferedPaint->PaintBuffer);
#else
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->Cache)
        return NULL;

    return BufferedPaint->Cache->Hdc;
#endif
}

/**
 * Returns the original DC that was passed to PhBeginBufferedPaint.
 */
HDC PhGetBufferedPaintTargetDC(
    _In_ const PH_BUFFERED_PAINT* BufferedPaint
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer)
        return NULL;

    return GetBufferedPaintTargetDC(BufferedPaint->PaintBuffer);
#else
    if (!BufferedPaint || !BufferedPaint->Valid)
        return NULL;

    return BufferedPaint->TargetHdc;
#endif
}

/**
 * Returns the paint rectangle that was passed to PhBeginBufferedPaint.
 */
BOOLEAN PhGetBufferedPaintTargetRect(
    _In_ const PH_BUFFERED_PAINT* BufferedPaint,
    _Out_ PRECT Rect
    )
{
#ifndef PHLIB_PAINT_BUFFER
    if (!BufferedPaint || !BufferedPaint->Valid || !BufferedPaint->PaintBuffer ||
        !HR_SUCCESS(GetBufferedPaintTargetRect(BufferedPaint->PaintBuffer, Rect)))
    {
        memset(Rect, 0, sizeof(RECT));
        return FALSE;
    }

    return TRUE;
#else
    if (!BufferedPaint || !BufferedPaint->Valid)
    {
        memset(Rect, 0, sizeof(RECT));
        return FALSE;
    }

    *Rect = BufferedPaint->TargetRect;
    return TRUE;
#endif
}

COLORREF NTAPI PhHeatMapColor(
    _In_ FLOAT Ratio
    )
{
    // Five-stop CPU heatmap palette:
    // 0.00 #2E7D32 -> 0.25 #8BC34A -> 0.50 #FBC02D -> 0.75 #F57C00 -> 1.00 #C62828
    // 0.0 (cool/green) to 1.0 (hot/red)
    UCHAR r;
    UCHAR g;
    UCHAR b;
    FLOAT t;

    if (Ratio < 0.0f)
        Ratio = 0.0f;
    if (Ratio > 1.0f)
        Ratio = 1.0f;

    if (Ratio <= 0.25f)
    {
        t = Ratio / 0.25f;
        r = (UCHAR)(46.0f + (139.0f - 46.0f) * t + 0.5f);
        g = (UCHAR)(125.0f + (195.0f - 125.0f) * t + 0.5f);
        b = (UCHAR)(50.0f + (74.0f - 50.0f) * t + 0.5f);
    }
    else if (Ratio <= 0.5f)
    {
        t = (Ratio - 0.25f) / 0.25f;
        r = (UCHAR)(139.0f + (251.0f - 139.0f) * t + 0.5f);
        g = (UCHAR)(195.0f + (192.0f - 195.0f) * t + 0.5f);
        b = (UCHAR)(74.0f + (45.0f - 74.0f) * t + 0.5f);
    }
    else if (Ratio <= 0.75f)
    {
        t = (Ratio - 0.5f) / 0.25f;
        r = (UCHAR)(251.0f + (245.0f - 251.0f) * t + 0.5f);
        g = (UCHAR)(192.0f + (124.0f - 192.0f) * t + 0.5f);
        b = (UCHAR)(45.0f + (0.0f - 45.0f) * t + 0.5f);
    }
    else
    {
        t = (Ratio - 0.75f) / 0.25f;
        r = (UCHAR)(245.0f + (198.0f - 245.0f) * t + 0.5f);
        g = (UCHAR)(124.0f + (40.0f - 124.0f) * t + 0.5f);
        b = (UCHAR)(0.0f + (40.0f - 0.0f) * t + 0.5f);
    }

    return RGB(r, g, b);
}
