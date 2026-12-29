/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2022-2026
 *
 */

#include <ph.h>
#include <algorithm>
#include <utility>
#include <guisup.h>
#include <settings.h>
#include <mapldr.h>
#include <dcomp.h>
#include <Presentation.h>

#include <algorithm>

#include <math.h>

#define GDIPVER 0x0110
#include <unknwn.h>
//#include <wtypes.h>
#include <gdiplus.h>

using namespace Gdiplus;

//std::unique_ptr<Bitmap> make_bitmap(
//    _In_ LONG Width,
//    _In_ LONG Height,
//    _In_ PixelFormat Format
//    )
//{
//    return std::make_unique<Bitmap>(Width, Height, Format);
//}
//
//std::unique_ptr<Bitmap> make_bitmap(
//    _In_ LONG Width,
//    _In_ LONG Height,
//    _In_ LONG Stride,
//    _In_ PixelFormat Format,
//    _In_reads_opt_(_Inexpressible_("height * stride")) PBYTE Buffer
//    )
//{
//    return std::make_unique<Bitmap>(Width, Height, Stride, Format, Buffer);
//}
//
//std::unique_ptr<Graphics> make_graphics(
//    _In_ const std::unique_ptr<Bitmap>& image
//    )
//{
//    return std::unique_ptr<Graphics>(Graphics::FromImage(image.get()));
//}

/**
 * Initializes GDI+ for the current process.
 *
 * \return TRUE if GDI+ was initialized, otherwise FALSE.
 * \remarks Initialization is performed once; subsequent calls return the cached result.
 */
BOOLEAN PhInitializeGDIPlus(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static BOOLEAN initialized = FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        static ULONG_PTR gdiplusToken = 0;
        static GdiplusStartupInput gdiplusStartupInput = { nullptr, false, true };

        if (GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr) == Status::Ok)
        {
            initialized = TRUE;
        }

        PhEndInitOnce(&initOnce);
    }

    return initialized;
}

/**
 * Creates a GDI+ bitmap which wraps the pixels of a DIB section.
 *
 * \param OriginalBitmap A handle to a 32bpp DIB section.
 * \return A GDI+ bitmap, or nullptr if the bitmap is not a DIB section.
 */
static Bitmap* PhGdiplusCreateBitmapFromDIB(
    _In_ HBITMAP OriginalBitmap
    )
{
    DIBSECTION dib = {};

    if (std::cmp_equal(GetObject(OriginalBitmap, sizeof(DIBSECTION), &dib), sizeof(DIBSECTION)))
    {
        LONG width = dib.dsBmih.biWidth;
        LONG height = dib.dsBmih.biHeight;
        LONG pitch = dib.dsBm.bmWidthBytes;
        BYTE* bitmapBuffer = static_cast<BYTE*>(dib.dsBm.bmBits);

        return new Bitmap(width, height, pitch, PixelFormat32bppARGB, bitmapBuffer);
    }

    return nullptr;
}

// Note: This function is used to draw bitmaps with the current accent color
// as the background of the bitmap similar to what Task Manager does (dmex)
/**
 * Converts a bitmap to an icon using GDI+, filling the background with the specified color.
 *
 * \param OriginalBitmap A handle to a 32bpp DIB section.
 * \param Width The width of the icon.
 * \param Height The height of the icon.
 * \param Background The background color.
 * \return A handle to the icon, or nullptr on failure.
 */
HICON PhGdiplusConvertBitmapToIcon(
    _In_ HBITMAP OriginalBitmap,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ COLORREF Background
    )
{
    HICON icon;

    if (PhInitializeGDIPlus())
    {
        DIBSECTION dib;

        RtlZeroMemory(&dib, sizeof(DIBSECTION));

        if (std::cmp_not_equal(GetObject(OriginalBitmap, sizeof(DIBSECTION), &dib), sizeof(DIBSECTION)))
            return nullptr;

        LONG width = dib.dsBmih.biWidth;
        LONG height = dib.dsBmih.biHeight;
        LONG pitch = dib.dsBm.bmWidthBytes;
        BYTE* bitmapBuffer = static_cast<BYTE*>(dib.dsBm.bmBits);

        Bitmap image(width, height, pitch, PixelFormat32bppARGB, bitmapBuffer);
        Bitmap buffer(Width, Height, PixelFormat32bppARGB);
        Graphics graphics(&buffer);

        if (Background)
        {
            Color color(Color::DodgerBlue);
            color.SetFromCOLORREF(Background);
            graphics.Clear(color);
        }
        else
        {
            graphics.Clear(Color::DodgerBlue);
        }

        if (graphics.DrawImage(&image, 0, 0) == Status::Ok)
        {
            if (buffer.GetHICON(&icon) == Status::Ok)
            {
                return icon;
            }
        }
    }

    return nullptr;
}

/**
 * Converts a bitmap to an icon using GDI+.
 *
 * \param BitmapHandle A handle to the bitmap.
 * \return A handle to the icon, or nullptr on failure.
 */
HICON PhGdiplusConvertHBitmapToHIcon(
    _In_ HBITMAP BitmapHandle
    )
{
    HICON iconHandle = nullptr;

    if (PhInitializeGDIPlus())
    {
        Bitmap bitmap(BitmapHandle, nullptr);

        bitmap.GetHICON(&iconHandle);
    }

    return iconHandle;
}

/**
 * Fills an anti-aliased rounded rectangle within the clip region of a device context.
 *
 * \param Hdc Device context used for drawing.
 * \param Rect The rectangle to fill. The right and bottom edges are exclusive.
 * \param Radius The corner radius in pixels.
 * \param FillColor The fill color.
 * \return FALSE if GDI+ is unavailable or the fill failed.
 */
BOOLEAN PhGdiplusFillRoundRect(
    _In_ HDC Hdc,
    _In_ LPCRECT Rect,
    _In_ LONG Radius,
    _In_ COLORREF FillColor
    )
{
    const REAL left = static_cast<REAL>(Rect->left);
    const REAL top = static_cast<REAL>(Rect->top);
    const REAL right = static_cast<REAL>(Rect->right);
    const REAL bottom = static_cast<REAL>(Rect->bottom);
    const REAL diameter = std::min({ static_cast<REAL>(Radius) * 2.0f, right - left, bottom - top });

    if (!PhInitializeGDIPlus())
        return FALSE;
    if (diameter <= 0.0f)
        return FALSE;

    Graphics graphics(Hdc);
    GraphicsPath path;
    SolidBrush brush(Color(255, GetRValue(FillColor), GetGValue(FillColor), GetBValue(FillColor)));

    if (graphics.GetLastStatus() != Status::Ok)
        return FALSE;

    // Half-pixel offset puts integer coordinates on pixel edges, as GDI rectangles are.
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);

    path.AddArc(left, top, diameter, diameter, 180.0f, 90.0f);
    path.AddArc(right - diameter, top, diameter, diameter, 270.0f, 90.0f);
    path.AddArc(right - diameter, bottom - diameter, diameter, diameter, 0.0f, 90.0f);
    path.AddArc(left, bottom - diameter, diameter, diameter, 90.0f, 90.0f);
    path.CloseFigure();

    return graphics.FillPath(&brush, &path) == Status::Ok;
}

/**
 * Converts a bitmap to an icon, filling the background with the specified color.
 *
 * \param OriginalBitmap A handle to a 32bpp DIB section.
 * \param Width The width of the icon.
 * \param Height The height of the icon.
 * \param Background The background color.
 * \return A handle to the icon, or nullptr on failure.
 */
HICON PhConvertBitmapToIcon(
    _In_ HBITMAP OriginalBitmap,
    _In_ LONG Width,
    _In_ LONG Height,
    _In_ COLORREF Background
    )
{
    DIBSECTION dib;
    HDC srcDc;
    HDC dstDc;
    HBITMAP colorBitmap;
    HBITMAP maskBitmap;
    HBITMAP oldSrcBitmap;
    HBITMAP oldDstBitmap;
    PVOID colorBits;
    BITMAPINFO bitmapInfo;
    ICONINFO iconInfo;
    HICON icon;

    RtlZeroMemory(&dib, sizeof(DIBSECTION));

    if (std::cmp_not_equal(GetObject(OriginalBitmap, sizeof(DIBSECTION), &dib), sizeof(DIBSECTION)))
        return nullptr;

    // Create a 32bpp ARGB DIB section for the output color bitmap
    RtlZeroMemory(&bitmapInfo, sizeof(BITMAPINFO));
    bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bitmapInfo.bmiHeader.biWidth = Width;
    bitmapInfo.bmiHeader.biHeight = -Height; // top-down DIB
    bitmapInfo.bmiHeader.biPlanes = 1;
    bitmapInfo.bmiHeader.biBitCount = 32;
    bitmapInfo.bmiHeader.biCompression = BI_RGB;

    // hdc is ignored when using DIB_RGB_COLORS, NULL is safe.
    colorBitmap = CreateDIBSection(nullptr, &bitmapInfo, DIB_RGB_COLORS, &colorBits, nullptr, 0);
    if (!colorBitmap)
        return nullptr;

    // Fill the color bitmap with the background color (as premultiplied ARGB)
    {
        PULONG pixels = static_cast<PULONG>(colorBits);
        ULONG pixelCount = static_cast<ULONG>(Width) * static_cast<ULONG>(Height);
        ULONG bgArgb;

        // COLORREF is 0x00BBGGRR; convert to ARGB 0xAARRGGBB for the DIB
        bgArgb = (0xFF << 24) | // fully opaque
            (static_cast<ULONG>(GetRValue(Background)) << 16) |
            (static_cast<ULONG>(GetGValue(Background)) << 8) |
            static_cast<ULONG>(GetBValue(Background));

        PhFillMemoryUlong(pixels, bgArgb, pixelCount);
    }

    // AlphaBlend the source bitmap onto the background
    srcDc = CreateCompatibleDC(nullptr);
    dstDc = CreateCompatibleDC(nullptr);
    oldSrcBitmap = SelectBitmap(srcDc, OriginalBitmap);
    oldDstBitmap = SelectBitmap(dstDc, colorBitmap);

    {
        BLENDFUNCTION blendFunc;

        blendFunc.BlendOp = AC_SRC_OVER;
        blendFunc.BlendFlags = 0;
        blendFunc.SourceConstantAlpha = 255;
        blendFunc.AlphaFormat = AC_SRC_ALPHA;

        GdiAlphaBlend(
            dstDc,
            0, 0,
            Width,
            Height,
            srcDc,
            0, 0,
            dib.dsBmih.biWidth,
            dib.dsBmih.biHeight,
            blendFunc
            );
    }

    SelectBitmap(srcDc, oldSrcBitmap);
    SelectBitmap(dstDc, oldDstBitmap);
    DeleteDC(srcDc);
    DeleteDC(dstDc);

    // Create the monochrome mask bitmap (all zeros = fully opaque icon)
    maskBitmap = CreateBitmap(Width, Height, 1, 1, nullptr);
    if (!maskBitmap)
    {
        DeleteBitmap(colorBitmap);
        return nullptr;
    }

    // Zero the mask (0 = opaque everywhere)
    {
        HDC maskDc = CreateCompatibleDC(nullptr);
        HBITMAP oldMask = SelectBitmap(maskDc, maskBitmap);
        RECT r = { 0, 0, Width, Height };

        FillRect(maskDc, &r, GetStockBrush(BLACK_BRUSH));
        SelectBitmap(maskDc, oldMask);
        DeleteDC(maskDc);
    }

    // Create the icon from color + mask
    RtlZeroMemory(&iconInfo, sizeof(ICONINFO));
    iconInfo.fIcon = TRUE;
    iconInfo.xHotspot = 0;
    iconInfo.yHotspot = 0;
    iconInfo.hbmMask = maskBitmap;
    iconInfo.hbmColor = colorBitmap;

    icon = CreateIconIndirect(&iconInfo);

    // CreateIconIndirect copies the bitmaps, so we can delete them
    DeleteBitmap(colorBitmap);
    DeleteBitmap(maskBitmap);

    return icon;
}

#ifdef PHNT_TRANSPARENT_BITMAP
#include <uxtheme.h>
#include <algorithm>

/**
 * Renders and updates the contents of a layered transparent background window.
 *
 * \param WindowHandle A handle to the layered window.
 * \param ClientRect The client rectangle of the window.
 */
VOID PhUpdateTransparentBackgroundWindow(
    _In_ HWND WindowHandle,
    _In_ PRECT ClientRect
    )
{
    HDC hdc;
    SIZE windowSize;
    POINT windowPoint = { 0, 0 };
    BLENDFUNCTION blendFunction = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    PH_PAINTPARAMS paintParams = { sizeof(paintParams) };
    HDC bufferHdc;
    PH_BUFFERED_PAINT paintBuffer;

    hdc = GetDC(WindowHandle);

    windowSize.cx = ClientRect->right - ClientRect->left;
    windowSize.cy = ClientRect->bottom - ClientRect->top;

    paintParams.Flags = BPPF_ERASE | BPPF_NOCLIP; // Clear rectangle to ARGB 0,0,0,0
    paintParams.BlendFunction = &blendFunction;

    if (PhBeginBufferedPaint(hdc, ClientRect, PHBF_TOPDOWNDIB, &paintParams, &paintBuffer, &bufferHdc))
    {
        PhBufferedPaintSetAlpha(&paintBuffer, ClientRect, 128);

        UpdateLayeredWindow(
            WindowHandle,
            nullptr,
            &windowPoint,
            &windowSize,
            bufferHdc,
            &windowPoint,
            0,
            &blendFunction,
            ULW_ALPHA
            );

        PhEndBufferedPaint(&paintBuffer, FALSE);
    }
    else
    {
        static PH_INITONCE initOnce = PH_INITONCE_INIT;
        static BOOLEAN initialized = FALSE;
        HBITMAP bitmapHandle;
        HGDIOBJ oldBitmapHandle;

        if (PhBeginInitOnce(&initOnce))
        {
            ULONG_PTR gdiplusToken = 0;
            GdiplusStartupInput gdiplusStartupInput{};

            if (GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr) == Status::Ok)
            {
                initialized = TRUE;
            }

            PhEndInitOnce(&initOnce);
        }

        bufferHdc = CreateCompatibleDC(hdc);
        bitmapHandle = PhCreateDIBSection(hdc, PHBF_TOPDOWNDIB, ClientRect->right, ClientRect->bottom, nullptr);
        oldBitmapHandle = SelectBitmap(bufferHdc, bitmapHandle);

        if (initialized)
        {
            Graphics graphics(bufferHdc);
            graphics.Clear(Color(128, 0, 0, 0));
        }

        UpdateLayeredWindow(
            WindowHandle,
            nullptr,
            &windowPoint,
            &windowSize,
            bufferHdc,
            &windowPoint,
            0,
            &blendFunction,
            ULW_ALPHA
            );

        SelectBitmap(bufferHdc, oldBitmapHandle);
        DeleteBitmap(bitmapHandle);
        DeleteDC(bufferHdc);
    }

    PhReleaseDC(WindowHandle, hdc);
}
#endif

/**
 * Window procedure for the transparent background window.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhTransparentBackgroundWindowCallback(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (WindowMessage)
    {
    case WM_CREATE:
        {
            LPCREATESTRUCT createStruct = reinterpret_cast<LPCREATESTRUCT>(lParam);

            if (PhGetIntegerSetting(L"EnableStreamerMode"))
            {
                SetWindowDisplayAffinity(WindowHandle, WDA_EXCLUDEFROMCAPTURE);
            }

            if (createStruct->hwndParent)
            {
                HMENU menu = GetMenu(createStruct->hwndParent);

                if (menu)
                {
                    PhSetWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT, menu);
                    SetMenu(createStruct->hwndParent, nullptr);
                }
            }

#ifdef PHNT_TRANSPARENT_BITMAP
            RECT clientRect;

            clientRect.left = 0;
            clientRect.top = 0;
            clientRect.right = createStruct->cx;
            clientRect.bottom = createStruct->cy;

            PhUpdateTransparentBackgroundWindow(WindowHandle, &clientRect);
#else
            constexpr ULONG OpacityPercent = 50;

            // The opacity value is backwards - 0 means opaque, 100 means transparent.
            SetLayeredWindowAttributes(
                WindowHandle,
                0,
                255 * (100 - OpacityPercent) / 100,
                LWA_ALPHA
                );
#endif
        }
        break;
    case WM_DESTROY:
        {
            HMENU menu = static_cast<HMENU>(PhGetWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT));

            if (menu)
            {
                SetMenu(GetParent(WindowHandle), menu);
            }

            PhRemoveWindowContext(WindowHandle, PH_WINDOW_CONTEXT_DEFAULT);
        }
        break;
#ifndef PHNT_TRANSPARENT_BITMAP
    case WM_ERASEBKGND:
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            RECT clientRect;

            if (std::cmp_less_equal(GetClipBox(hdc, &clientRect), NULLREGION))
                return TRUE;

            FillRect(hdc, &clientRect, PhGetStockBrush(BLACK_BRUSH));
        }
        return TRUE;
#endif
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Registers the transparent background window class.
 *
 * \return The class atom, or INVALID_ATOM on failure.
 */
static RTL_ATOM PhInitializeBackgroundWindowClass(
    VOID
    )
{
    static RTL_ATOM windowAtom = 0;

    if (std::cmp_equal(windowAtom, INVALID_ATOM))
    {
        WNDCLASSEX wcex;

        RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.lpfnWndProc = PhTransparentBackgroundWindowCallback;
        wcex.hInstance = static_cast<HINSTANCE>(NtCurrentImageBase());
        wcex.hCursor = PhLoadCursor(nullptr, IDC_ARROW);
        wcex.lpszClassName = L"TransparentBackgroundWindowClass";

        windowAtom = RegisterClassEx(&wcex);

    }

    return windowAtom;
}

/**
 * Creates a layered transparent background window which covers the client and menu bar area of a window.
 *
 * \param ParentWindowHandle A handle to the window to cover.
 * \param DesktopWindow TRUE to create a top-level popup window, FALSE to create a child window.
 * \return A handle to the background window, or nullptr on failure.
 * \remarks This function requires Windows 8 or later.
 */
HWND PhCreateBackgroundWindow(
    _In_ HWND ParentWindowHandle,
    _In_ BOOLEAN DesktopWindow
    )
{
    RTL_ATOM windowAtom;
    HWND windowHandle;
    RECT windowRect = { 0 };

    if (std::cmp_less(WindowsVersion, WINDOWS_8))
        return nullptr;

    if (!PhGetClientRect(ParentWindowHandle, &windowRect))
        return nullptr;

    {
        MENUBARINFO menuInfo;

        memset(&menuInfo, 0, sizeof(MENUBARINFO));
        menuInfo.cbSize = sizeof(MENUBARINFO);

        if (GetMenuBarInfo(ParentWindowHandle, OBJID_MENU, 0, &menuInfo))
        {
            // rcBar is in screen coordinates; only its height extends the client area.
            windowRect.bottom += menuInfo.rcBar.bottom - menuInfo.rcBar.top;
        }
    }

    windowAtom = PhInitializeBackgroundWindowClass();

    if (std::cmp_equal(windowAtom, INVALID_ATOM))
        return nullptr;

    windowHandle = CreateWindowEx(
#ifdef PHNT_TRANSPARENT_BITMAP
        WS_EX_LAYERED | WS_EX_NOREDIRECTIONBITMAP,
#else
        WS_EX_LAYERED,
#endif
        MAKEINTATOM(windowAtom),
        nullptr,
        DesktopWindow ? WS_POPUPWINDOW : WS_CHILD,
        0,
        0,
        windowRect.right,
        windowRect.bottom,
        DesktopWindow ? nullptr : ParentWindowHandle,
        nullptr,
        static_cast<HINSTANCE>(NtCurrentImageBase()),
        nullptr
        );

    SetWindowPos(
        windowHandle,
        HWND_TOP,
        0,
        0,
        0,
        0,
        SWP_NOSIZE | SWP_NOMOVE | SWP_SHOWWINDOW
        );
    PhUpdateWindow(windowHandle);

    return windowHandle;
}

typedef struct _PH_WINDOW_SNAPSHOT_CONTEXT
{
    HWND SnapshotWindow;
    HWND TargetWindow;
    HBITMAP ScreenBitmap;
    HBITMAP BlurredBitmap;
    HDC MemoryDC;
    HDC BlurredDC;
    HBITMAP OldScreenBitmap;
    HBITMAP OldBlurredBitmap;
    RECT ScreenRect;
    RECT HighlightRect;
    BOOLEAN IsActive;
} PH_WINDOW_SNAPSHOT_CONTEXT, *PPH_WINDOW_SNAPSHOT_CONTEXT;

typedef struct _PH_WINDOW_FROM_POINT_CONTEXT
{
    HWND SnapshotWindow;
    HWND WindowHandle;
    POINT Point;
} PH_WINDOW_FROM_POINT_CONTEXT, *PPH_WINDOW_FROM_POINT_CONTEXT;

VOID PhDestroyWindowSnapshotSelection(
    _Inout_ PPH_WINDOW_SNAPSHOT_CONTEXT Context
    );

BOOLEAN PhCreateBlurredWindowSnapshotBitmap(
    _Inout_ PPH_WINDOW_SNAPSHOT_CONTEXT Context
    );

LRESULT CALLBACK PhWindowSnapshotSelectionWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    );

#ifndef DWMWA_CLOAKED
#define DWMWA_CLOAKED 14
#endif

/**
 * Determines whether a window is cloaked by DWM.
 *
 * \param WindowHandle A handle to the window.
 * \return TRUE if the window is cloaked, otherwise FALSE.
 */
BOOLEAN PhpIsWindowCloaked(
    _In_ HWND WindowHandle
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT (WINAPI* DwmGetWindowAttribute_I)(
        _In_ HWND WindowHandle,
        _In_ ULONG AttributeId,
        _Out_writes_bytes_(AttributeLength) PVOID Attribute,
        _In_ ULONG AttributeLength
        ) = nullptr;
    BOOL windowCloaked = FALSE;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(L"dwmapi.dll"))
        {
            DwmGetWindowAttribute_I = reinterpret_cast<decltype(DwmGetWindowAttribute_I)>(
                PhGetDllBaseProcedureAddress(baseAddress, "DwmGetWindowAttribute", 0));
        }

        PhEndInitOnce(&initOnce);
    }

    if (DwmGetWindowAttribute_I)
    {
        DwmGetWindowAttribute_I(WindowHandle, DWMWA_CLOAKED, &windowCloaked, sizeof(BOOL));
    }

    return !!windowCloaked;
}

/**
 * Window enumeration callback which finds the topmost visible, uncloaked window containing a point,
 * ignoring the snapshot window.
 *
 * \param WindowHandle A handle to the window.
 * \param lParam A pointer to a PH_WINDOW_FROM_POINT_CONTEXT structure.
 * \return TRUE to continue enumeration, FALSE when a window has been found.
 */
BOOL CALLBACK PhWindowFromPointEnumProc(
    _In_ HWND WindowHandle,
    _In_ LPARAM lParam
    )
{
    PPH_WINDOW_FROM_POINT_CONTEXT context;
    RECT windowRect;

    context = reinterpret_cast<PPH_WINDOW_FROM_POINT_CONTEXT>(lParam);

    if (WindowHandle == context->SnapshotWindow)
        return TRUE;

    if (!IsWindowVisible(WindowHandle))
        return TRUE;

    if (PhpIsWindowCloaked(WindowHandle))
        return TRUE;

    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return TRUE;

    if (!PhPtInRect(&windowRect, &context->Point))
        return TRUE;

    context->WindowHandle = WindowHandle;

    return FALSE;
}

/**
 * Retrieves the deepest child window which contains a point, ignoring the snapshot window.
 *
 * \param SnapshotWindow A handle to the snapshot window to ignore.
 * \param Point The point, in screen coordinates.
 * \return A handle to the window, or nullptr if no window contains the point.
 */
HWND PhWindowFromPointBelowSnapshot(
    _In_ HWND SnapshotWindow,
    _In_ POINT Point
    )
{
    PH_WINDOW_FROM_POINT_CONTEXT context;
    HWND windowHandle;

    context.SnapshotWindow = SnapshotWindow;
    context.WindowHandle = nullptr;
    context.Point = Point;

    EnumWindows(PhWindowFromPointEnumProc, reinterpret_cast<LPARAM>(&context));

    windowHandle = context.WindowHandle;

    while (windowHandle)
    {
        POINT clientPoint;
        HWND childWindowHandle;

        clientPoint = Point;
        PhScreenToClient(windowHandle, &clientPoint);

        childWindowHandle = ChildWindowFromPointEx(
            windowHandle,
            clientPoint,
            CWP_SKIPINVISIBLE | CWP_SKIPDISABLED
            );

        if (!childWindowHandle || childWindowHandle == windowHandle)
            break;

        windowHandle = childWindowHandle;
    }

    return windowHandle;
}

/**
 * Captures the virtual screen and creates a full-screen snapshot window for selecting a window.
 *
 * \param Context A variable which receives the snapshot context.
 * Call PhDestroyWindowSnapshotSelection() when you no longer need it.
 * \return TRUE if successful, otherwise FALSE.
 */
BOOLEAN PhCreateWindowSnapshotSelection(
    _Out_ PPH_WINDOW_SNAPSHOT_CONTEXT Context
)
{
    RECT screenRect;
    HDC screenDC;

    screenRect.left = PhGetSystemMetrics(SM_XVIRTUALSCREEN, 0);
    screenRect.top = PhGetSystemMetrics(SM_YVIRTUALSCREEN, 0);
    screenRect.right = screenRect.left + PhGetSystemMetrics(SM_CXVIRTUALSCREEN, 0);
    screenRect.bottom = screenRect.top + PhGetSystemMetrics(SM_CYVIRTUALSCREEN, 0);

    memset(Context, 0, sizeof(PH_WINDOW_SNAPSHOT_CONTEXT));
    Context->ScreenRect = screenRect;

    Context->MemoryDC = CreateCompatibleDC(nullptr);
    if (!Context->MemoryDC)
        return FALSE;

    Context->ScreenBitmap = PhCreateDIBSection(
        nullptr,
        PHBF_TOPDOWNDIB,
        screenRect.right - screenRect.left,
        screenRect.bottom - screenRect.top,
        nullptr
        );

    if (!Context->ScreenBitmap)
    {
        PhDestroyWindowSnapshotSelection(Context);
        return FALSE;
    }

    Context->OldScreenBitmap = SelectBitmap(Context->MemoryDC, Context->ScreenBitmap);

    screenDC = PhGetDC(nullptr);
    if (!screenDC)
    {
        PhDestroyWindowSnapshotSelection(Context);
        return FALSE;
    }

    BitBlt(
        Context->MemoryDC,
        0,
        0,
        screenRect.right - screenRect.left,
        screenRect.bottom - screenRect.top,
        screenDC,
        screenRect.left,
        screenRect.top,
        SRCCOPY
        );

    PhReleaseDC(nullptr, screenDC);

    if (!PhCreateBlurredWindowSnapshotBitmap(Context))
    {
        PhDestroyWindowSnapshotSelection(Context);
        return FALSE;
    }

    {
        static PH_INITONCE initOnce = PH_INITONCE_INIT;
        static RTL_ATOM windowAtom = RTL_ATOM_INVALID_ATOM;

        if (PhBeginInitOnce(&initOnce))
        {
            WNDCLASSEX wcex;

            RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
            wcex.cbSize = sizeof(WNDCLASSEX);
            wcex.style = CS_HREDRAW | CS_VREDRAW;
            wcex.lpfnWndProc = PhWindowSnapshotSelectionWndProc;
            wcex.hInstance = static_cast<HINSTANCE>(NtCurrentImageBase());
            wcex.hCursor = PhLoadCursor(nullptr, IDC_CROSS);
            wcex.hbrBackground = static_cast<HBRUSH>(PhGetStockObject(BLACK_BRUSH));
            wcex.lpszClassName = L"PhWindowSnapshotSelectionWindow";

            windowAtom = RegisterClassEx(&wcex);

            PhEndInitOnce(&initOnce);
        }

        if (std::cmp_equal(windowAtom, RTL_ATOM_INVALID_ATOM))
        {
            PhDestroyWindowSnapshotSelection(Context);
            return FALSE;
        }

        Context->SnapshotWindow = CreateWindowEx(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW,
            MAKEINTATOM(windowAtom),
            nullptr,
            WS_POPUP | WS_VISIBLE,
            screenRect.left,
            screenRect.top,
            screenRect.right - screenRect.left,
            screenRect.bottom - screenRect.top,
            nullptr,
            nullptr,
            static_cast<HINSTANCE>(NtCurrentImageBase()),
            Context
            );
    }

    if (!Context->SnapshotWindow)
    {
        PhDestroyWindowSnapshotSelection(Context);
        return FALSE;
    }

    Context->IsActive = TRUE;

    ShowWindow(Context->SnapshotWindow, SW_SHOWNA);
    PhUpdateWindow(Context->SnapshotWindow);
    SetWindowPos(
        Context->SnapshotWindow,
        HWND_TOPMOST,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW
        );
    PhUpdateWindow(Context->SnapshotWindow);
    SetForegroundWindow(Context->SnapshotWindow);
    SetFocus(Context->SnapshotWindow);

    return TRUE;
}

/**
 * Destroys the snapshot window and frees the resources of a snapshot context.
 *
 * \param Context The snapshot context.
 */
VOID PhDestroyWindowSnapshotSelection(
    _Inout_ PPH_WINDOW_SNAPSHOT_CONTEXT Context
    )
{
    if (Context->SnapshotWindow)
    {
        DestroyWindow(Context->SnapshotWindow);
        Context->SnapshotWindow = nullptr;
    }

    if (Context->ScreenBitmap)
    {
        if (Context->MemoryDC && Context->OldScreenBitmap)
        {
            SelectBitmap(Context->MemoryDC, Context->OldScreenBitmap);
            Context->OldScreenBitmap = nullptr;
        }

        DeleteBitmap(Context->ScreenBitmap);
        Context->ScreenBitmap = nullptr;
    }

    if (Context->BlurredBitmap)
    {
        if (Context->BlurredDC && Context->OldBlurredBitmap)
        {
            SelectBitmap(Context->BlurredDC, Context->OldBlurredBitmap);
            Context->OldBlurredBitmap = nullptr;
        }

        DeleteBitmap(Context->BlurredBitmap);
        Context->BlurredBitmap = nullptr;
    }

    if (Context->MemoryDC)
    {
        DeleteDC(Context->MemoryDC);
        Context->MemoryDC = nullptr;
    }

    if (Context->BlurredDC)
    {
        DeleteDC(Context->BlurredDC);
        Context->BlurredDC = nullptr;
    }

    Context->IsActive = FALSE;
}

/**
 * Creates a blurred copy of the captured screen bitmap.
 *
 * \param Context The snapshot context.
 * \return TRUE if successful, otherwise FALSE.
 */
BOOLEAN PhCreateBlurredWindowSnapshotBitmap(
    _Inout_ PPH_WINDOW_SNAPSHOT_CONTEXT Context
    )
{
    LONG screenWidth;
    LONG screenHeight;
    LONG smallWidth;
    LONG smallHeight;
    HDC smallDC;
    HBITMAP smallBitmap;
    HBITMAP oldSmallBitmap;
    INT oldStretchMode;

    screenWidth = Context->ScreenRect.right - Context->ScreenRect.left;
    screenHeight = Context->ScreenRect.bottom - Context->ScreenRect.top;

    if (std::cmp_less_equal(screenWidth, 0) || std::cmp_less_equal(screenHeight, 0))
        return FALSE;

    Context->BlurredDC = CreateCompatibleDC(nullptr);
    if (!Context->BlurredDC)
        return FALSE;

    Context->BlurredBitmap = PhCreateDIBSection(nullptr, PHBF_TOPDOWNDIB, screenWidth, screenHeight, nullptr);
    if (!Context->BlurredBitmap)
    {
        DeleteDC(Context->BlurredDC);
        Context->BlurredDC = nullptr;
        return FALSE;
    }

    Context->OldBlurredBitmap = SelectBitmap(Context->BlurredDC, Context->BlurredBitmap);

    smallWidth = screenWidth / 24;
    smallHeight = screenHeight / 24;

    if (std::cmp_less(smallWidth, 1))
        smallWidth = 1;

    if (std::cmp_less(smallHeight, 1))
        smallHeight = 1;

    smallDC = CreateCompatibleDC(nullptr);
    if (!smallDC)
    {
        SelectBitmap(Context->BlurredDC, Context->OldBlurredBitmap);
        DeleteBitmap(Context->BlurredBitmap);
        DeleteDC(Context->BlurredDC);
        Context->BlurredBitmap = nullptr;
        Context->BlurredDC = nullptr;
        return FALSE;
    }

    smallBitmap = PhCreateDIBSection(nullptr, PHBF_TOPDOWNDIB, smallWidth, smallHeight, nullptr);
    if (!smallBitmap)
    {
        DeleteDC(smallDC);
        SelectBitmap(Context->BlurredDC, Context->OldBlurredBitmap);
        DeleteBitmap(Context->BlurredBitmap);
        DeleteDC(Context->BlurredDC);
        Context->BlurredBitmap = nullptr;
        Context->BlurredDC = nullptr;
        return FALSE;
    }

    oldSmallBitmap = SelectBitmap(smallDC, smallBitmap);

    oldStretchMode = SetStretchBltMode(smallDC, HALFTONE);
    SetBrushOrgEx(smallDC, 0, 0, nullptr);

    StretchBlt(
        smallDC,
        0,
        0,
        smallWidth,
        smallHeight,
        Context->MemoryDC,
        0,
        0,
        screenWidth,
        screenHeight,
        SRCCOPY
        );

    if (oldStretchMode)
        SetStretchBltMode(smallDC, oldStretchMode);

    oldStretchMode = SetStretchBltMode(Context->BlurredDC, HALFTONE);
    SetBrushOrgEx(Context->BlurredDC, 0, 0, nullptr);

    StretchBlt(
        Context->BlurredDC,
        0,
        0,
        screenWidth,
        screenHeight,
        smallDC,
        0,
        0,
        smallWidth,
        smallHeight,
        SRCCOPY
        );

    if (oldStretchMode)
        SetStretchBltMode(Context->BlurredDC, oldStretchMode);

    SelectBitmap(smallDC, oldSmallBitmap);
    DeleteBitmap(smallBitmap);
    DeleteDC(smallDC);

    return TRUE;
}

/**
 * Window procedure for the window snapshot selection window.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhWindowSnapshotSelectionWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_WINDOW_SNAPSHOT_CONTEXT context;

    if (std::cmp_equal(WindowMessage, WM_CREATE))
    {
        context = static_cast<PPH_WINDOW_SNAPSHOT_CONTEXT>(reinterpret_cast<CREATESTRUCT*>(lParam)->lpCreateParams);
        PhSetWindowContext(WindowHandle, 0xFF, context);
    }
    else
    {
        context = static_cast<PPH_WINDOW_SNAPSHOT_CONTEXT>(PhGetWindowContext(WindowHandle, 0xFF));
    }

    if (!context)
        return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

    switch (WindowMessage)
    {
    case WM_DESTROY:
        context->IsActive = FALSE;
        PhRemoveWindowContext(WindowHandle, 0xFF);
        break;
    case WM_SHOWWINDOW:
        {
            if (wParam)
            {
                PhInvalidateRect(WindowHandle, nullptr, FALSE);
                PhUpdateWindow(WindowHandle);
            }
        }
        break;
    case WM_ACTIVATE:
        if (std::cmp_not_equal(LOWORD(wParam), WA_INACTIVE))
            PhInvalidateRect(WindowHandle, nullptr, FALSE);
        break;
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT:
        {
            PAINTSTRUCT paint;
            HDC hdc;

            hdc = BeginPaint(WindowHandle, &paint);

            if (hdc)
            {
                RECT clientRect;

                PhGetClientRect(WindowHandle, &clientRect);

                if (context->BlurredDC && context->BlurredBitmap)
                {
                    BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, context->BlurredDC, 0, 0, SRCCOPY);
                }
                else if (context->MemoryDC && context->ScreenBitmap)
                {
                    BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, context->MemoryDC, 0, 0, SRCCOPY);
                }
                else
                {
                    FillRect(hdc, &clientRect, (HBRUSH)PhGetStockBrush(BLACK_BRUSH));
                }

                if (
                    std::cmp_greater(context->HighlightRect.right, context->HighlightRect.left) &&
                    std::cmp_greater(context->HighlightRect.bottom, context->HighlightRect.top)
                    )
                {
                    RECT highlightRect;
                    HPEN pen;
                    HPEN oldPen;
                    HBRUSH oldBrush;

                    highlightRect.left = context->HighlightRect.left - context->ScreenRect.left;
                    highlightRect.top = context->HighlightRect.top - context->ScreenRect.top;
                    highlightRect.right = context->HighlightRect.right - context->ScreenRect.left;
                    highlightRect.bottom = context->HighlightRect.bottom - context->ScreenRect.top;

                    if (context->MemoryDC && context->ScreenBitmap)
                    {
                        BitBlt(
                            hdc,
                            highlightRect.left,
                            highlightRect.top,
                            highlightRect.right - highlightRect.left,
                            highlightRect.bottom - highlightRect.top,
                            context->MemoryDC,
                            highlightRect.left,
                            highlightRect.top,
                            SRCCOPY
                            );
                    }

                    pen = CreatePen(PS_SOLID, 4, RGB(0, 120, 215));
                    oldPen = SelectPen(hdc, pen);
                    oldBrush = SelectBrush(hdc, GetStockBrush(NULL_BRUSH));

                    Rectangle(
                        hdc,
                        highlightRect.left,
                        highlightRect.top,
                        highlightRect.right,
                        highlightRect.bottom
                        );

                    SelectBrush(hdc, oldBrush);
                    SelectPen(hdc, oldPen);
                    DeletePen(pen);
                }
            }

            EndPaint(WindowHandle, &paint);
        }
        return 0;
    case WM_MOUSEMOVE:
        {
            POINT point;
            HWND windowUnderCursor;
            RECT windowRect;
            RECT clippedRect;

            point.x = GET_X_LPARAM(lParam);
            point.y = GET_Y_LPARAM(lParam);

            PhClientToScreen(WindowHandle, &point);
            windowUnderCursor = PhWindowFromPointBelowSnapshot(WindowHandle, point);

            if (
                windowUnderCursor &&
                PhGetWindowRect(windowUnderCursor, &windowRect) &&
                PhIntersectRect(&clippedRect, &windowRect, &context->ScreenRect)
                )
            {
                if (
                    context->TargetWindow != windowUnderCursor ||
                    !PhEqualRect(&context->HighlightRect, &clippedRect)
                    )
                {
                    context->TargetWindow = windowUnderCursor;
                    context->HighlightRect = clippedRect;

                    PhInvalidateRect(WindowHandle, nullptr, FALSE);
                    PhUpdateWindow(WindowHandle);
                }
            }
            else if (context->TargetWindow)
            {
                context->TargetWindow = nullptr;
                memset(&context->HighlightRect, 0, sizeof(RECT));
                PhInvalidateRect(WindowHandle, nullptr, FALSE);
                PhUpdateWindow(WindowHandle);
            }
        }
        return 0;
    case WM_LBUTTONDOWN:
        {
            POINT point;

            point.x = GET_X_LPARAM(lParam);
            point.y = GET_Y_LPARAM(lParam);

            PhClientToScreen(WindowHandle, &point);
            context->TargetWindow = PhWindowFromPointBelowSnapshot(WindowHandle, point);

            context->IsActive = FALSE;
            DestroyWindow(WindowHandle);
        }
        return 0;
    case WM_KEYDOWN:
        if (std::cmp_equal(wParam, VK_ESCAPE))
        {
            context->TargetWindow = nullptr;
            context->IsActive = FALSE;
            DestroyWindow(WindowHandle);
            return 0;
        }
        break;
    case WM_SETCURSOR:
        PhSetCursor(PhLoadCursor(nullptr, IDC_CROSS));
        return TRUE;
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Displays a screen snapshot and lets the user select a window.
 *
 * \return A handle to the selected window, or nullptr if the selection was cancelled.
 */
HWND PhSelectWindowFromScreenSnapshot(
    VOID
    )
{
    PH_WINDOW_SNAPSHOT_CONTEXT context;
    HWND selectedWindow;

    if (!PhCreateWindowSnapshotSelection(&context))
        return nullptr;

    while (context.IsActive)
    {
        MSG message;
        BOOL result;

        result = GetMessage(&message, nullptr, 0, 0);

        if (std::cmp_less_equal(result, 0))
        {
            context.IsActive = FALSE;
            break;
        }

        if (!IsWindow(context.SnapshotWindow))
        {
            context.IsActive = FALSE;
            break;
        }

        TranslateMessage(&message);
        DispatchMessage(&message);
    }

    selectedWindow = context.TargetWindow;
    PhDestroyWindowSnapshotSelection(&context);

    return selectedWindow;
}

#define PH_WINDOW_TARGETING_OVERLAY_CLASS L"PhWindowTargetingOverlayWindow"

/**
 * Window procedure for the window targeting overlay window.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
static LRESULT CALLBACK PhWindowTargetingOverlayWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_WINDOW_TARGETING_CONTEXT context;

    if (std::cmp_equal(WindowMessage, WM_CREATE))
    {
        context = static_cast<PPH_WINDOW_TARGETING_CONTEXT>(reinterpret_cast<CREATESTRUCT*>(lParam)->lpCreateParams);
        PhSetWindowContext(WindowHandle, 0xFF, context);
    }
    else
    {
        context = static_cast<PPH_WINDOW_TARGETING_CONTEXT>(PhGetWindowContext(WindowHandle, 0xFF));
    }

    switch (WindowMessage)
    {
    case WM_DESTROY:
        PhRemoveWindowContext(WindowHandle, 0xFF);
        break;
    case WM_PAINT:
        {
            PAINTSTRUCT paint;
            HDC hdc;

            hdc = BeginPaint(WindowHandle, &paint);

            if (context && !PhRectEmpty(&context->TargetRect))
            {
                RECT borderRect = context->TargetRect;
                HPEN pen;
                HBRUSH brush;
                LONG oldDc;

                PhOffsetRect(&borderRect, -context->OverlayBounds.left, -context->OverlayBounds.top);
                PhInflateRect(&borderRect, 1, 1);

                oldDc = SaveDC(hdc);
                pen = CreatePen(PS_INSIDEFRAME, 2, RGB(0x60, 0x60, 0x60));
                SelectPen(hdc, pen);
                brush = PhStockNullBrush;
                SelectBrush(hdc, brush);
                Rectangle(hdc, borderRect.left, borderRect.top, borderRect.right, borderRect.bottom);
                RestoreDC(hdc, oldDc);
                DeletePen(pen);
            }

            EndPaint(WindowHandle, &paint);
        }
        return 0;
    case WM_NCHITTEST:
        return HTTRANSPARENT;
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Creates the window targeting overlay window if it does not already exist.
 *
 * \param Context The window targeting context.
 * \return TRUE if the overlay window exists, otherwise FALSE.
 */
BOOLEAN PhEnsureWindowTargetingOverlayWindow(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static RTL_ATOM windowAtom = RTL_ATOM_INVALID_ATOM;

    if (PhBeginInitOnce(&initOnce))
    {
        WNDCLASSEX wcex;

        RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.hInstance = static_cast<HINSTANCE>(NtCurrentImageBase());
        wcex.lpfnWndProc = PhWindowTargetingOverlayWndProc;
        wcex.lpszClassName = PH_WINDOW_TARGETING_OVERLAY_CLASS;
        wcex.hCursor = PhLoadCursor(nullptr, IDC_CROSS);

        windowAtom = RegisterClassEx(&wcex);

        PhEndInitOnce(&initOnce);
    }

    if (std::cmp_equal(windowAtom, RTL_ATOM_INVALID_ATOM))
        return FALSE;

    if (!Context->OverlayWindowHandle)
    {
        Context->OverlayWindowHandle = CreateWindowEx(
            WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TOPMOST,
            MAKEINTATOM(windowAtom),
            nullptr,
            WS_POPUP,
            0,
            0,
            0,
            0,
            nullptr,
            nullptr,
            static_cast<HINSTANCE>(NtCurrentImageBase()),
            Context
            );

        if (!Context->OverlayWindowHandle)
            return FALSE;

        SetLayeredWindowAttributes(Context->OverlayWindowHandle, 0, 120, LWA_ALPHA);
    }

    return TRUE;
}

/**
 * Moves the window targeting overlay over the target window, or hides it.
 *
 * \param Context The window targeting context.
 * \param TargetWindowHandle A handle to the target window. If NULL, the overlay is hidden.
 */
VOID PhUpdateWindowTargetingOverlay(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context,
    _In_opt_ HWND TargetWindowHandle
    )
{
    INT x;
    INT y;
    INT width;
    INT height;
    RECT targetRect = { 0 };

    if (!Context->OverlayHighlight)
        return;

    if (!PhEnsureWindowTargetingOverlayWindow(Context))
        return;

    x = PhGetSystemMetrics(SM_XVIRTUALSCREEN, 0);
    y = PhGetSystemMetrics(SM_YVIRTUALSCREEN, 0);
    width = PhGetSystemMetrics(SM_CXVIRTUALSCREEN, 0);
    height = PhGetSystemMetrics(SM_CYVIRTUALSCREEN, 0);

    Context->OverlayBounds.left = x;
    Context->OverlayBounds.top = y;
    Context->OverlayBounds.right = x + width;
    Context->OverlayBounds.bottom = y + height;

    if (TargetWindowHandle && PhGetWindowRect(TargetWindowHandle, &targetRect))
        Context->TargetRect = targetRect;
    else
        memset(&Context->TargetRect, 0, sizeof(RECT));

    SetWindowPos(
        Context->OverlayWindowHandle,
        HWND_TOPMOST,
        x,
        y,
        width,
        height,
        SWP_NOACTIVATE | SWP_SHOWWINDOW
        );

    if (!PhRectEmpty(&Context->TargetRect))
    {
        HRGN overlayRegion;
        HRGN targetRegion;

        overlayRegion = CreateRectRgn(0, 0, width, height);
        targetRegion = CreateRectRgn(
            Context->TargetRect.left - x,
            Context->TargetRect.top - y,
            Context->TargetRect.right - x,
            Context->TargetRect.bottom - y
            );

        CombineRgn(overlayRegion, overlayRegion, targetRegion, RGN_DIFF);

        if (!SetWindowRgn(Context->OverlayWindowHandle, overlayRegion, TRUE))
            DeleteRgn(overlayRegion);

        DeleteRgn(targetRegion);
    }
    else
    {
        SetWindowRgn(Context->OverlayWindowHandle, nullptr, TRUE);
    }

    ShowWindow(Context->OverlayWindowHandle, SW_SHOWNOACTIVATE);
    PhUpdateWindow(Context->OverlayWindowHandle);
    //InvalidateRect(Context->OverlayWindowHandle, nullptr, TRUE);
}

/**
 * Hides the window targeting overlay so that it does not interfere with hit testing.
 *
 * \param Context The window targeting context.
 */
VOID PhHideWindowTargetingOverlayForHitTest(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    if (Context->OverlayWindowHandle)
        ShowWindow(Context->OverlayWindowHandle, SW_HIDE);
}

/**
 * Destroys the window targeting overlay window.
 *
 * \param Context The window targeting context.
 */
VOID PhDestroyWindowTargetingOverlay(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    if (Context->OverlayWindowHandle)
    {
        DestroyWindow(Context->OverlayWindowHandle);
        Context->OverlayWindowHandle = nullptr;
    }
}

/**
 * Draws an inverted border around a window. Drawing the border a second time removes it.
 *
 * \param WindowHandle A handle to the window.
 */
VOID PhDrawWindowBorderForTargeting(
    _In_ HWND WindowHandle
    )
{
    RECT rect;
    HDC hdc;
    LONG dpiValue;
    LONG penWidth;

    if (!PhGetWindowRect(WindowHandle, &rect))
        return;

    hdc = GetWindowDC(WindowHandle);

    if (hdc)
    {
        LONG oldDc;
        HPEN pen;
        HBRUSH brush;

        dpiValue = PhGetWindowDpi(WindowHandle);
        penWidth = PhGetSystemMetrics(SM_CXBORDER, dpiValue) * 3;

        oldDc = SaveDC(hdc);

        SetROP2(hdc, R2_NOT);

        pen = CreatePen(PS_INSIDEFRAME, penWidth, RGB(0x00, 0x00, 0x00));
        SelectPen(hdc, pen);

        brush = PhStockNullBrush;
        SelectBrush(hdc, brush);

        Rectangle(hdc, 0, 0, rect.right - rect.left, rect.bottom - rect.top);

        RestoreDC(hdc, oldDc);
        DeletePen(pen);
        PhReleaseDC(WindowHandle, hdc);
    }
}

/**
 * Removes the targeting highlight from the current target window.
 *
 * \param Context The window targeting context.
 */
VOID PhEndWindowTargetingVisuals(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    if (Context->OverlayHighlight)
    {
        if (Context->OverlayWindowHandle)
            ShowWindow(Context->OverlayWindowHandle, SW_HIDE);
    }
    else if (Context->TargetWindowHandle && Context->TargetWindowDraw)
    {
        PhDrawWindowBorderForTargeting(Context->TargetWindowHandle);
    }

    Context->TargetWindowDraw = FALSE;
    memset(&Context->TargetRect, 0, sizeof(RECT));
}

/**
 * Highlights the target window.
 *
 * \param Context The window targeting context.
 * \param TargetWindowHandle A handle to the target window.
 */
VOID PhUpdateWindowTargetingVisuals(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context,
    _In_opt_ HWND TargetWindowHandle
    )
{
    if (Context->OverlayHighlight)
    {
        PhUpdateWindowTargetingOverlay(Context, TargetWindowHandle);
        Context->TargetWindowDraw = !!TargetWindowHandle;
    }
    else if (TargetWindowHandle)
    {
        PhDrawWindowBorderForTargeting(TargetWindowHandle);
        Context->TargetWindowDraw = TRUE;
    }
    else
    {
        Context->TargetWindowDraw = FALSE;
    }
}

/**
 * Restores the Z-order of the owner window after targeting.
 *
 * \param Context The window targeting context.
 */
VOID PhRestoreWindowTargetingOwner(
    _In_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    if (Context->OwnerWindowHandle && Context->OwnerWindowHandle != GetDesktopWindow())
    {
        SetWindowPos(
            Context->OwnerWindowHandle,
            Context->OwnerWindowTopMost ? HWND_TOPMOST : HWND_TOP,
            0,
            0,
            0,
            0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE
            );
    }
}

/**
 * Begins window targeting. The mouse is captured by the owner window and the cursor changes to a crosshair.
 *
 * \param OwnerWindowHandle An optional handle to the owner window. If NULL, the desktop window is used.
 * \param OverlayHighlight TRUE to highlight the target window with an overlay window, FALSE to draw an inverted border.
 * \param Callback An optional callback which filters candidate target windows.
 * \param Context A user-defined value to pass to the callback function.
 * \return The window targeting context. Call PhDestroyWindowTargeting() when you no longer need it.
 * \remarks Pass mouse messages received by the owner window to PhProcessWindowTargetingMessage().
 */
PPH_WINDOW_TARGETING_CONTEXT PhCreateWindowTargeting(
    _In_opt_ HWND OwnerWindowHandle,
    _In_ BOOLEAN OverlayHighlight,
    _In_opt_ PPH_WINDOW_TARGETING_CALLBACK Callback,
    _In_opt_ PVOID Context
    )
{
    PPH_WINDOW_TARGETING_CONTEXT targetingContext;

    targetingContext = static_cast<PPH_WINDOW_TARGETING_CONTEXT>(PhAllocate(sizeof(PH_WINDOW_TARGETING_CONTEXT)));
    memset(targetingContext, 0, sizeof(PH_WINDOW_TARGETING_CONTEXT));

    targetingContext->OwnerWindowHandle = OwnerWindowHandle ? OwnerWindowHandle : GetDesktopWindow();
    targetingContext->OwnerWindowTopMost = !!(PhGetWindowStyleEx(targetingContext->OwnerWindowHandle) & WS_EX_TOPMOST);
    targetingContext->OverlayHighlight = OverlayHighlight;
    targetingContext->Callback = Callback;
    targetingContext->CallbackContext = Context;

    SetCapture(targetingContext->OwnerWindowHandle);
    PhSetCursor(PhLoadCursor(nullptr, IDC_CROSS));

    if (OwnerWindowHandle)
    {
        SetWindowPos(
            OwnerWindowHandle,
            HWND_BOTTOM,
            0,
            0,
            0,
            0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE
            );
    }

    if (OverlayHighlight)
    {
        PhUpdateWindowTargetingOverlay(targetingContext, nullptr);
    }

    return targetingContext;
}

/**
 * Processes a window message for window targeting.
 *
 * \param Context The window targeting context.
 * \param WindowMessage The message received by the owner window.
 * \param TargetWindowHandle A variable which receives the selected window when targeting completes.
 * \return PhWindowTargetingCompleted when the mouse button is released, PhWindowTargetingCancelled
 * when mouse capture is lost, otherwise PhWindowTargetingContinue.
 */
PH_WINDOW_TARGETING_RESULT PhProcessWindowTargetingMessage(
    _Inout_ PPH_WINDOW_TARGETING_CONTEXT Context,
    _In_ UINT WindowMessage,
    _Out_opt_ HWND* TargetWindowHandle
    )
{
    if (TargetWindowHandle)
        *TargetWindowHandle = nullptr;

    switch (WindowMessage)
    {
    case WM_MOUSEMOVE:
        {
            POINT cursorPos;
            HWND windowHandle;

            if (!PhGetMessagePos(&cursorPos))
                break;

            if (Context->OverlayHighlight)
            {
                PhHideWindowTargetingOverlayForHitTest(Context);
            }

            windowHandle = WindowFromPoint(cursorPos);

            if (windowHandle && PhpIsWindowCloaked(windowHandle))
                windowHandle = nullptr;

            if (windowHandle && Context->Callback && !Context->Callback(windowHandle, Context->CallbackContext))
                windowHandle = nullptr;

            if (Context->TargetWindowHandle != windowHandle)
            {
                PhEndWindowTargetingVisuals(Context);
                Context->TargetWindowHandle = windowHandle;
                PhUpdateWindowTargetingVisuals(Context, windowHandle);
            }
            else if (Context->OverlayHighlight)
            {
                PhUpdateWindowTargetingVisuals(Context, windowHandle);
            }
        }
        break;
    case WM_LBUTTONUP:
        {
            Context->Completed = TRUE;

            PhSetCursor(PhLoadCursor(nullptr, IDC_ARROW));
            PhRestoreWindowTargetingOwner(Context);
            ReleaseCapture();
            PhEndWindowTargetingVisuals(Context);

            if (TargetWindowHandle)
            {
                *TargetWindowHandle = Context->TargetWindowHandle;
            }
        }
        return PhWindowTargetingCompleted;
    case WM_CAPTURECHANGED:
        {
            if (!Context->Completed)
            {
                Context->Completed = TRUE;
                Context->TargetWindowHandle = nullptr;
                PhEndWindowTargetingVisuals(Context);
                PhRestoreWindowTargetingOwner(Context);
                return PhWindowTargetingCancelled;
            }
        }
        break;
    }

    return PhWindowTargetingContinue;
}

/**
 * Ends window targeting and frees the window targeting context.
 *
 * \param Context The window targeting context.
 */
VOID PhDestroyWindowTargeting(
    _In_opt_ PPH_WINDOW_TARGETING_CONTEXT Context
    )
{
    if (!Context)
        return;

    PhEndWindowTargetingVisuals(Context);
    PhDestroyWindowTargetingOverlay(Context);

    if (GetCapture() == Context->OwnerWindowHandle)
        ReleaseCapture();

    PhRestoreWindowTargetingOwner(Context);
    PhFree(Context);
}

/**
 * Lets the user select a window by dragging the cursor over it, using a modal message loop.
 *
 * \param OwnerWindowHandle An optional handle to the owner window. If NULL, the desktop window is used.
 * \param OverlayHighlight TRUE to highlight the target window with an overlay window, FALSE to draw an inverted border.
 * \return A handle to the selected window, or nullptr if the selection was cancelled.
 */
HWND PhSelectWindowFromScreenTargeting(
    _In_opt_ HWND OwnerWindowHandle,
    _In_ BOOLEAN OverlayHighlight
    )
{
    PH_WINDOW_TARGETING_CONTEXT context;

    memset(&context, 0, sizeof(PH_WINDOW_TARGETING_CONTEXT));
    context.OwnerWindowHandle = OwnerWindowHandle ? OwnerWindowHandle : GetDesktopWindow();
    context.OverlayHighlight = OverlayHighlight;

    SetCapture(context.OwnerWindowHandle);
    PhSetCursor(PhLoadCursor(nullptr, IDC_CROSS));

    if (OwnerWindowHandle)
    {
        SetWindowPos(
            OwnerWindowHandle,
            HWND_BOTTOM,
            0,
            0,
            0,
            0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE
            );
    }

    PhUpdateWindowTargetingOverlay(&context, nullptr);

    while (!context.Completed)
    {
        MSG message;
        BOOL result;

        result = GetMessage(&message, nullptr, 0, 0);

        if (std::cmp_less_equal(result, 0))
            break;

        if (std::cmp_equal(message.message, WM_KEYDOWN) && std::cmp_equal(message.wParam, VK_ESCAPE))
        {
            context.TargetWindowHandle = nullptr;
            context.Completed = TRUE;
            break;
        }

        if (std::cmp_equal(message.message, WM_MOUSEMOVE))
        {
            POINT cursorPos;
            HWND windowHandle;

            PhGetCursorPos(&cursorPos);

            if (OverlayHighlight)
                PhHideWindowTargetingOverlayForHitTest(&context);

            windowHandle = WindowFromPoint(cursorPos);

            if (windowHandle && PhpIsWindowCloaked(windowHandle))
                windowHandle = nullptr;

            if (context.TargetWindowHandle != windowHandle)
            {
                if (!OverlayHighlight && context.TargetWindowHandle)
                    PhDrawWindowBorderForTargeting(context.TargetWindowHandle);

                context.TargetWindowHandle = windowHandle;

                if (OverlayHighlight)
                    PhUpdateWindowTargetingOverlay(&context, context.TargetWindowHandle);
                else if (context.TargetWindowHandle)
                    PhDrawWindowBorderForTargeting(context.TargetWindowHandle);
            }
            else if (OverlayHighlight)
            {
                PhUpdateWindowTargetingOverlay(&context, context.TargetWindowHandle);
            }

            continue;
        }

        if (std::cmp_equal(message.message, WM_LBUTTONUP) || std::cmp_equal(message.message, WM_LBUTTONDOWN))
        {
            POINT cursorPos;

            PhGetCursorPos(&cursorPos);

            if (OverlayHighlight)
                PhHideWindowTargetingOverlayForHitTest(&context);

            context.TargetWindowHandle = WindowFromPoint(cursorPos);

            if (context.TargetWindowHandle && PhpIsWindowCloaked(context.TargetWindowHandle))
                context.TargetWindowHandle = nullptr;

            context.Completed = TRUE;
            break;
        }

        TranslateMessage(&message);
        DispatchMessage(&message);
    }

    ReleaseCapture();
    PhSetCursor(PhLoadCursor(nullptr, IDC_ARROW));

    if (!OverlayHighlight && context.TargetWindowHandle)
        PhDrawWindowBorderForTargeting(context.TargetWindowHandle);

    if (OwnerWindowHandle)
    {
        SetWindowPos(
            OwnerWindowHandle,
            HWND_TOP,
            0,
            0,
            0,
            0,
            SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE
            );
    }

    PhDestroyWindowTargetingOverlay(&context);

    return context.TargetWindowHandle;
}

//
//#include <d2d1.h>
//#include <dwrite.h>
//#include <d2d1_3.h>
//
//static IDWriteTextFormat* PhDirectWriteTextFormat = nullptr;
//static ID2D1DCRenderTarget* PhDirectWriteRenderTarget = nullptr;
//static ID2D1SolidColorBrush* PhDirectWriteSolidBrush = nullptr;
//
//BOOLEAN PhCreateDirectWriteTextResources(
//    VOID
//    )
//{
//    D2D1_RENDER_TARGET_PROPERTIES render_target_properties =
//    {
//        .type = D2D1_RENDER_TARGET_TYPE_SOFTWARE,
//        .pixelFormat =
//        {
//            .format = DXGI_FORMAT_B8G8R8A8_UNORM,
//            .alphaMode = D2D1_ALPHA_MODE_IGNORE, // D2D1_ALPHA_MODE_PREMULTIPLIED
//        },
//        .dpiX = 0, .dpiY = 0,
//        .usage = D2D1_RENDER_TARGET_USAGE_GDI_COMPATIBLE,
//        .minLevel = D2D1_FEATURE_LEVEL_DEFAULT
//    };
//    HRESULT status;
//    ID2D1Factory* directFactory = nullptr;
//    IDWriteFactory* dwriteFactory = nullptr;
//
//    status = DWriteCreateFactory(
//        DWRITE_FACTORY_TYPE_SHARED,
//        __uuidof(IDWriteFactory),
//        reinterpret_cast<IUnknown**>(&dwriteFactory)
//        );
//
//    if (FAILED(status))
//        return FALSE;
//
//    status = dwriteFactory->CreateTextFormat(
//        L"Segoe UI",
//        nullptr,
//        DWRITE_FONT_WEIGHT_NORMAL,
//        DWRITE_FONT_STYLE_NORMAL,
//        DWRITE_FONT_STRETCH_NORMAL,
//        12,
//        L"", // locale
//        &PhDirectWriteTextFormat
//        );
//
//    if (FAILED(status))
//        return FALSE;
//
//    status = D2D1CreateFactory(
//        D2D1_FACTORY_TYPE_SINGLE_THREADED,
//        reinterpret_cast<IUnknown**>(&directFactory)
//        );
//
//    if (FAILED(status))
//        return FALSE;
//
//    status = directFactory->CreateDCRenderTarget(
//        &render_target_properties,
//        &PhDirectWriteRenderTarget
//        );
//
//    if (FAILED(status))
//        return FALSE;
//
//    status = PhDirectWriteRenderTarget->CreateSolidColorBrush(
//        D2D1::ColorF(D2D1::ColorF::Black, 1.0f),
//        &PhDirectWriteSolidBrush
//        );
//
//    if (FAILED(status))
//        return FALSE;
//
//    return TRUE;
//}
//
//VOID DirectWriteDrawText(
//    _In_ HDC Hdc,
//    _In_ PRECT ClientRect,
//    _In_ PWSTR Text,
//    _In_ SIZE_T TextLength
//    )
//{
//    static PH_INITONCE initOnce = PH_INITONCE_INIT;
//
//    if (PhBeginInitOnce(&initOnce))
//    {
//        PhCreateDirectWriteTextResources();
//        PhEndInitOnce(&initOnce);
//    }
//
//    if (FAILED(PhDirectWriteRenderTarget->BindDC(Hdc, ClientRect)))
//        return;
//
//    PhDirectWriteRenderTarget->BeginDraw();
//    PhDirectWriteRenderTarget->DrawText(
//        Text,
//        static_cast<UINT32>(TextLength),
//        PhDirectWriteTextFormat,
//        D2D1::RectF(0, 0, static_cast<FLOAT>(ClientRect->right), static_cast<FLOAT>(ClientRect->bottom)),
//        PhDirectWriteSolidBrush,
//        D2D1_DRAW_TEXT_OPTIONS_CLIP,
//        DWRITE_MEASURING_MODE_GDI_CLASSIC
//        );
//    PhDirectWriteRenderTarget->EndDraw();
//}

//
// Layered drop-shadow for popup windows.
//
// Windows 11 no longer honors CS_DROPSHADOW for the system menu class (#32768)
// and DWM non-client rendering doesn't apply to those windows either, so the
// shadow is composited ourselves: a click-through layered window is placed
// directly beneath the owner popup in the z-order and painted with a
// pre-multiplied ARGB rounded-rectangle falloff. (dmex)
//

#define PH_WINDOW_SHADOW_CLASSNAME L"PhWindowShadow"
#define PH_WINDOW_SHADOW_MARGIN 16      // Width of the shadow margin at 96 DPI.
#define PH_WINDOW_SHADOW_RADIUS 8       // Corner radius of the owner popup at 96 DPI.
#define PH_WINDOW_SHADOW_OFFSET_Y 4     // Downward shadow offset at 96 DPI.
#define PH_WINDOW_SHADOW_OPACITY 0.14f  // Peak edge alpha (matches D2D Gaussian edge = 0.28 * 0.5).
#define PH_WINDOW_SHADOW_FALLOFF 2.6f   // Falloff exponent (approximates Gaussian tail).
#define PH_WINDOW_SHADOW_DARK_MARGIN 16 // Shadow margin in dark theme at 96 DPI.
#define PH_WINDOW_SHADOW_DARK_OPACITY 0.28f // Peak edge alpha in dark mode (0.55 * 0.5).
#define PH_WINDOW_SHADOW_DARK_FALLOFF 2.8f
#define PH_WINDOW_SHADOW_PROPERTY ((ULONG)'shdw')
#define PH_WINDOW_SHADOW_CONTEXT_PROPERTY ((ULONG)'shdc')
#define PH_WINDOW_SHADOW_MAX_OCCLUDERS 8

typedef struct _PH_WINDOW_SHADOW_CONTEXT
{
    LONG ContentWidth;
    LONG ContentHeight;
    LONG Margin;
    FLOAT Opacity;
    FLOAT Falloff;
    LONG Radius;
    PH_WINDOW_SHADOW_SIDE Sides;
    LONG MarginLeft;
    LONG MarginTop;
    LONG MarginRight;
    LONG MarginBottom;
    LONG WindowDpi;
    RECT ExcludeRect[PH_WINDOW_SHADOW_MAX_OCCLUDERS]; // Buffer coordinates of the occluders, empty for none.
    LONG ExcludeRadius[PH_WINDOW_SHADOW_MAX_OCCLUDERS]; // Corner radius of the occluders.
    COLORREF BackgroundColor;
    HDC BufferDc;
    HBITMAP BufferBitmap;
    HBITMAP OldBitmap;
    PVOID Bits;
} PH_WINDOW_SHADOW_CONTEXT, *PPH_WINDOW_SHADOW_CONTEXT;

/**
 * Frees the bitmap buffer of a window shadow.
 *
 * \param Context The window shadow context.
 */
VOID PhDeleteWindowShadowBuffer(
    _Inout_ PPH_WINDOW_SHADOW_CONTEXT Context
    )
{
    if (Context->BufferDc && Context->OldBitmap)
    {
        SelectBitmap(Context->BufferDc, Context->OldBitmap);
        Context->OldBitmap = nullptr;
    }

    if (Context->BufferBitmap)
    {
        DeleteBitmap(Context->BufferBitmap);
        Context->BufferBitmap = nullptr;
    }

    if (Context->BufferDc)
    {
        DeleteDC(Context->BufferDc);
        Context->BufferDc = nullptr;
    }

    Context->Bits = nullptr;
}

/**
 * Creates the bitmap buffer of a window shadow, freeing any existing buffer.
 *
 * \param Context The window shadow context.
 * \param TotalWidth The width of the buffer, including the shadow margins.
 * \param TotalHeight The height of the buffer, including the shadow margins.
 * \return TRUE if successful, otherwise FALSE.
 */
BOOLEAN PhCreateWindowShadowBuffer(
    _Inout_ PPH_WINDOW_SHADOW_CONTEXT Context,
    _In_ LONG TotalWidth,
    _In_ LONG TotalHeight
    )
{
    PhDeleteWindowShadowBuffer(Context);

    Context->BufferDc = CreateCompatibleDC(nullptr);

    if (!Context->BufferDc)
        return FALSE;

    Context->BufferBitmap = PhCreateDIBSection(
        Context->BufferDc,
        PHBF_TOPDOWNDIB,
        TotalWidth,
        TotalHeight,
        &Context->Bits
        );

    if (!Context->BufferBitmap || !Context->Bits)
    {
        PhDeleteWindowShadowBuffer(Context);
        return FALSE;
    }

    Context->OldBitmap = SelectBitmap(Context->BufferDc, Context->BufferBitmap);

    return TRUE;
}

/**
 * Renders a soft-falloff shadow with rounded corners into the pre-multiplied
 * 32-bit ARGB buffer. The interior of the buffer is filled with the popup
 * background color so the owner window's rounded corners don't expose the
 * window beneath. Only the sides selected in the context are extended with a
 * shadow margin; the corner falloff is limited to those sides so a suppressed
 * edge stays flush with the owner popup. Shadow pixels inside the exclusion
 * rectangle (the part of the buffer overlapping the owner window) are left
 * transparent so the shadow isn't cast onto the owner.
 */
BOOLEAN PhIsPointInWindowShadowExclusion(
    _In_ PPH_WINDOW_SHADOW_CONTEXT Context,
    _In_ LONG x,
    _In_ LONG y
    )
{
    for (ULONG i = 0; std::cmp_less(i, RTL_NUMBER_OF(Context->ExcludeRect)); i++)
    {
        PRECT rect = &Context->ExcludeRect[i];
        LONG radius = Context->ExcludeRadius[i];
        FLOAT deltaX = 0.0f;
        FLOAT deltaY = 0.0f;

        if (!(std::cmp_greater_equal(x, rect->left) && x < rect->right && y >= rect->top && std::cmp_less(y, rect->bottom)))
            continue;

        // Windows 11 rounds the occluder corners, so the shadow stays visible
        // in the transparent corner area outside the rounded rectangle.

        if (radius <= 0)
            return TRUE;

        LONG cornerLeft = rect->left + radius;
        LONG cornerRight = rect->right - radius;
        LONG cornerTop = rect->top + radius;
        LONG cornerBottom = rect->bottom - radius;

        if (x < cornerLeft)
            deltaX = static_cast<FLOAT>(cornerLeft - x) - 0.5f;
        else if (x >= cornerRight)
            deltaX = static_cast<FLOAT>(x - cornerRight) + 0.5f;

        if (y < cornerTop)
            deltaY = static_cast<FLOAT>(cornerTop - y) - 0.5f;
        else if (y >= cornerBottom)
            deltaY = static_cast<FLOAT>(y - cornerBottom) + 0.5f;

        if ((deltaX * deltaX) + (deltaY * deltaY) <= static_cast<FLOAT>(radius) * static_cast<FLOAT>(radius))
            return TRUE;
    }

    return FALSE;
}

/**
 * Renders the shadow into the bitmap buffer of a window shadow.
 *
 * \param Context The window shadow context.
 */
VOID PhRenderWindowShadow(
    _In_ PPH_WINDOW_SHADOW_CONTEXT Context
    )
{
    PULONG pixels = static_cast<PULONG>(Context->Bits);
    LONG totalWidth = Context->ContentWidth + Context->MarginLeft + Context->MarginRight;
    LONG totalHeight = Context->ContentHeight + Context->MarginTop + Context->MarginBottom;
    LONG innerLeft = Context->MarginLeft;
    LONG innerTop = Context->MarginTop;
    LONG innerRight = Context->MarginLeft + Context->ContentWidth;
    LONG innerBottom = Context->MarginTop + Context->ContentHeight;
    FLOAT shadowRadius = static_cast<FLOAT>(Context->Margin);
    LONG offsetY = PhScaleToDisplay(PH_WINDOW_SHADOW_OFFSET_Y, Context->WindowDpi);
    LONG radius;
    ULONG background;
    LONG maximumRadius;

    // Clamp the corner radius for popups smaller than the radius itself.

    maximumRadius = std::min(Context->ContentWidth, Context->ContentHeight) / 2;
    radius = std::max(0L, std::min(Context->Radius, maximumRadius));
    FLOAT radiusSquared = static_cast<FLOAT>(radius) * static_cast<FLOAT>(radius);

    LONG cornerLeft = innerLeft + radius;
    LONG cornerRight = innerRight - radius;
    LONG cornerTop = innerTop + radius;
    LONG cornerBottom = innerBottom - radius;
    LONG shadowTop = cornerTop + offsetY;
    LONG shadowBottom = cornerBottom + offsetY;

    // The interior is fully opaque so the color needs no pre-multiplication.

    background = 0xff000000 |
        (static_cast<ULONG>(GetRValue(Context->BackgroundColor)) << 16) |
        (static_cast<ULONG>(GetGValue(Context->BackgroundColor)) << 8) |
        static_cast<ULONG>(GetBValue(Context->BackgroundColor));

    FLOAT invShadowRadius = shadowRadius > 0.0f ? (1.0f / shadowRadius) : 0.0f;
    FLOAT radiusFloat = static_cast<FLOAT>(radius);
    LONG fillLeft = (Context->Sides & PhWindowShadowSideLeft) ? cornerLeft : 0;
    LONG fillRight = (Context->Sides & PhWindowShadowSideRight) ? cornerRight : totalWidth;

    for (LONG y = 0; std::cmp_less(y, totalHeight); y++)
    {
        PULONG row = pixels + static_cast<SIZE_T>(y) * static_cast<SIZE_T>(totalWidth);
        FLOAT deltaY = 0.0f;
        FLOAT shadowDeltaY = 0.0f;

        if (y < cornerTop)
        {
            if (Context->Sides & PhWindowShadowSideTop)
            {
                deltaY = static_cast<FLOAT>(cornerTop - y) - 0.5f;
            }
        }
        else if (y >= cornerBottom)
        {
            if (Context->Sides & PhWindowShadowSideBottom)
            {
                deltaY = static_cast<FLOAT>(y - cornerBottom) + 0.5f;
            }
        }

        if (y < shadowTop)
        {
            if (Context->Sides & PhWindowShadowSideTop)
            {
                shadowDeltaY = static_cast<FLOAT>(shadowTop - y) - 0.5f;
            }
        }
        else if (y >= shadowBottom)
        {
            if (Context->Sides & PhWindowShadowSideBottom)
            {
                shadowDeltaY = static_cast<FLOAT>(y - shadowBottom) + 0.5f;
            }
        }

        FLOAT deltaY2 = deltaY * deltaY;
        FLOAT shadowDeltaY2 = shadowDeltaY * shadowDeltaY;

        for (LONG x = 0; std::cmp_less(x, totalWidth); x++)
        {
            // Fast path: interior horizontal span where deltaX == 0 and deltaY == 0
            // (always inside the rounded content box).
            if (deltaY2 <= radiusSquared && x == fillLeft && fillRight > fillLeft)
            {
                PhFillMemoryUlong(&row[fillLeft], background, static_cast<SIZE_T>(fillRight - fillLeft));
                x = fillRight - 1;
                continue;
            }

            FLOAT deltaX = 0.0f;

            // Distance from the pixel center to the inner content box, so all
            // four edges are symmetric (sampling the pixel corner painted a 1px
            // background line past the right and bottom edges). Edges without a
            // shadow are left square so the buffer stays opaque to the edge.

            if (x < cornerLeft)
            {
                if (Context->Sides & PhWindowShadowSideLeft)
                {
                    deltaX = static_cast<FLOAT>(cornerLeft - x) - 0.5f;
                }
            }
            else if (x >= cornerRight)
            {
                if (Context->Sides & PhWindowShadowSideRight)
                {
                    deltaX = static_cast<FLOAT>(x - cornerRight) + 0.5f;
                }
            }

            FLOAT deltaX2 = deltaX * deltaX;

            if (deltaX2 + deltaY2 <= radiusSquared)
            {
                // Inside the inner rounded content box.

                row[x] = background;
            }
            else if (PhIsPointInWindowShadowExclusion(Context, x, y))
            {
                // Overlaps an occluder (the menu bar or a parent menu).

                row[x] = 0;
            }
            else
            {
                FLOAT shadowDistance = sqrtf(deltaX2 + shadowDeltaY2) - radiusFloat;
                shadowDistance = std::max(shadowDistance, 0.0f);

                if (shadowDistance < shadowRadius)
                {
                    // Power falloff for a soft shadow edge. The shadow is
                    // black so the pre-multiplied color channels stay zero.

                    FLOAT factor = 1.0f - (shadowDistance * invShadowRadius);
                    BYTE alpha = static_cast<BYTE>(powf(factor, Context->Falloff) * Context->Opacity * 255.0f);

                    row[x] = static_cast<ULONG>(alpha) << 24;
                }
                else
                {
                    row[x] = 0; // Completely transparent.
                }
            }
        }
    }
}

/**
 * Window procedure for the window shadow window.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhWindowShadowWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    if (std::cmp_equal(WindowMessage, WM_NCDESTROY))
    {
        PPH_WINDOW_SHADOW_CONTEXT context;

        if (context = static_cast<PPH_WINDOW_SHADOW_CONTEXT>(PhGetWindowContext(WindowHandle, PH_WINDOW_SHADOW_CONTEXT_PROPERTY)))
        {
            PhDeleteWindowShadowBuffer(context);
            PhFree(context);

            PhRemoveWindowContext(WindowHandle, PH_WINDOW_SHADOW_CONTEXT_PROPERTY);
        }

        return 0;
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Registers the shadow window class.
 */
RTL_ATOM PhWindowShadowInitialization(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static RTL_ATOM registered = RTL_ATOM_INVALID_ATOM;

    if (PhBeginInitOnce(&initOnce))
    {
        WNDCLASSEX wcex;

        RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_GLOBALCLASS;
        wcex.lpfnWndProc = PhWindowShadowWndProc;
        wcex.hInstance = static_cast<HINSTANCE>(NtCurrentImageBase());
        wcex.lpszClassName = PH_WINDOW_SHADOW_CLASSNAME;

        registered = RegisterClassEx(&wcex);

        PhEndInitOnce(&initOnce);
    }

    return registered;
}

/**
 * Attaches a layered drop-shadow window to a popup window. The shadow is not
 * shown until PhUpdateWindowShadow is called, since the owner popup typically
 * isn't sized or positioned yet when the shadow is created.
 *
 * \param WindowHandle The popup window to attach the shadow to.
 * \return TRUE if a shadow was attached, otherwise FALSE.
 */
BOOLEAN PhCreateWindowShadow(
    _In_ HWND WindowHandle
    )
{
    HWND parentHandle;
    HWND shadowHandle;
    RTL_ATOM windowAtom;
    ULONG exStyle;
    PPH_WINDOW_SHADOW_CONTEXT context;

    if (PhGetWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY))
        return TRUE;

    // Without DWM (Windows PE), the opaque interior of the shadow is drawn over the popup.
    if (!PhIsDesktopCompositionEnabled())
        return FALSE;

    windowAtom = PhWindowShadowInitialization();
    if (std::cmp_equal(windowAtom, RTL_ATOM_INVALID_ATOM))
        return FALSE;

    // Menu popups (#32768) are unowned, so the owner is optional. Never the popup itself. (dmex)
    parentHandle = GetWindow(WindowHandle, GW_OWNER);

    exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP;

    // The shadow is z-ordered directly below the popup, which requires matching
    // the topmost band when the popup is topmost (menus always are). (dmex)
    if (PhGetWindowStyleEx(WindowHandle) & WS_EX_TOPMOST)
        exStyle |= WS_EX_TOPMOST;

    // WS_EX_TRANSPARENT passes mouse clicks through to whatever is underneath.
    // WS_EX_NOACTIVATE stops the window taking focus.
    // WS_EX_TOOLWINDOW keeps it out of the shell's window lists (Alt+Tab, task switchers).
    // WS_EX_NOREDIRECTIONBITMAP skips the DWM redirection surface, which the window
    // never paints into since UpdateLayeredWindow supplies the content. DWM still keeps
    // its own copy of the bits passed to UpdateLayeredWindow for composition, so this
    // doesn't remove the context buffer (retained only to avoid re-rendering on moves).
    // Combined with WS_EX_LAYERED this is undocumented behavior. (dmex)

    shadowHandle = CreateWindowEx(
        exStyle,
        MAKEINTATOM(windowAtom),
        nullptr,
        WS_POPUP,
        0,
        0,
        0,
        0,
        parentHandle,
        nullptr,
        static_cast<HINSTANCE>(NtCurrentImageBase()),
        nullptr
        );

    if (!shadowHandle)
        return FALSE;

    context = static_cast<PPH_WINDOW_SHADOW_CONTEXT>(PhAllocateZero(sizeof(PH_WINDOW_SHADOW_CONTEXT)));
    PhSetWindowContext(shadowHandle, PH_WINDOW_SHADOW_CONTEXT_PROPERTY, context);
    PhSetWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY, shadowHandle);

    return TRUE;
}

typedef struct _PH_WINDOW_SHADOW_OCCLUDERS
{
    HWND WindowHandle;
    ULONG Count;
    LONG MenuRadius;
    RECT Rect[PH_WINDOW_SHADOW_MAX_OCCLUDERS];
    LONG Radius[PH_WINDOW_SHADOW_MAX_OCCLUDERS];
} PH_WINDOW_SHADOW_OCCLUDERS, *PPH_WINDOW_SHADOW_OCCLUDERS;

/**
 * Adds an occluding rectangle which is excluded from the shadow.
 *
 * \param Occluders The occluder list.
 * \param Rect The occluding rectangle. Empty rectangles are ignored.
 * \param Radius The corner radius of the occluding rectangle.
 */
VOID PhAddWindowShadowOccluder(
    _Inout_ PPH_WINDOW_SHADOW_OCCLUDERS Occluders,
    _In_ PRECT Rect,
    _In_ LONG Radius
    )
{
    if (std::cmp_less(Occluders->Count, RTL_NUMBER_OF(Occluders->Rect)) && !IsRectEmpty(Rect))
    {
        Occluders->Rect[Occluders->Count] = *Rect;
        Occluders->Radius[Occluders->Count] = Radius;
        Occluders->Count++;
    }
}

/**
 * Window enumeration callback which adds other visible menu popup windows as shadow occluders.
 *
 * \param WindowHandle A handle to the window.
 * \param Context A pointer to a PH_WINDOW_SHADOW_OCCLUDERS structure.
 * \return TRUE to continue enumeration.
 */
BOOL CALLBACK PhEnumWindowShadowMenuOccluders(
    _In_ HWND WindowHandle,
    _In_ LPARAM Context
    )
{
    PPH_WINDOW_SHADOW_OCCLUDERS occluders = reinterpret_cast<PPH_WINDOW_SHADOW_OCCLUDERS>(Context);
    WCHAR className[16];
    RECT windowRect;

    if (WindowHandle == occluders->WindowHandle || !IsWindowVisible(WindowHandle))
        return TRUE;

    // Other open menu popups on the thread (the parent menus of a submenu).

    if (!NT_SUCCESS(PhGetClassName(WindowHandle, className, RTL_NUMBER_OF(className), NULL)))
        return TRUE;
    if (!PhEqualStringZ(className, L"#32768", FALSE))
        return TRUE;
    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return TRUE;

    PhAddWindowShadowOccluder(occluders, &windowRect, occluders->MenuRadius);

    return TRUE;
}

/**
 * Adds a toolbar menu bar (e.g. the ToolStatus menu bar) that opened the menu,
 * including the rebar (coolbar) band hosting it, as occluders.
 */
VOID PhAddWindowShadowToolbarOccluder(
    _Inout_ PPH_WINDOW_SHADOW_OCCLUDERS Occluders,
    _In_ HWND ToolbarHandle
    )
{
    WCHAR className[32];
    RECT toolbarRect;
    HWND rebarHandle;

    if (!NT_SUCCESS(PhGetClassName(ToolbarHandle, className, RTL_NUMBER_OF(className), NULL)))
        return;
    if (!PhEqualStringZ(className, TOOLBARCLASSNAME, TRUE))
        return;

    if (PhGetWindowRect(ToolbarHandle, &toolbarRect))
    {
        PhAddWindowShadowOccluder(Occluders, &toolbarRect, 0);
    }

    rebarHandle = GetParent(ToolbarHandle);
    if (!rebarHandle)
        return;

    if (!NT_SUCCESS(PhGetClassName(rebarHandle, className, RTL_NUMBER_OF(className), NULL)))
        return;

    if (!PhEqualStringZ(className, REBARCLASSNAME, TRUE))
        return;

    ULONG bandCount = (ULONG)SendMessage(rebarHandle, RB_GETBANDCOUNT, 0, 0);

    for (ULONG i = 0; std::cmp_less(i, bandCount); i++)
    {
        REBARBANDINFO bandInfo;
        RECT bandRect;

        memset(&bandInfo, 0, sizeof(REBARBANDINFO));
        bandInfo.cbSize = sizeof(REBARBANDINFO);
        bandInfo.fMask = RBBIM_CHILD;

        if (!SendMessage(rebarHandle, RB_GETBANDINFO, i, reinterpret_cast<LPARAM>(&bandInfo)))
            continue;
        if (bandInfo.hwndChild != ToolbarHandle)
            continue;

        if (SendMessage(rebarHandle, RB_GETRECT, i, reinterpret_cast<LPARAM>(&bandRect)))
        {
            MapWindowRect(rebarHandle, HWND_DESKTOP, &bandRect);
            PhAddWindowShadowOccluder(Occluders, &bandRect, 0);
        }

        break;
    }
}

/**
 * Adds a push button (e.g. an Options button) that opened the menu as an occluder.
 */
VOID PhAddWindowShadowButtonOccluder(
    _Inout_ PPH_WINDOW_SHADOW_OCCLUDERS Occluders,
    _In_ HWND ButtonHandle
    )
{
    WCHAR className[32];
    RECT buttonRect;

    if (!IsWindowVisible(ButtonHandle))
        return;
    if (!NT_SUCCESS(PhGetClassName(ButtonHandle, className, RTL_NUMBER_OF(className), NULL)))
        return;
    if (!PhEqualStringZ(className, WC_BUTTON, TRUE))
        return;

    if (PhGetWindowRect(ButtonHandle, &buttonRect))
    {
        PhAddWindowShadowOccluder(Occluders, &buttonRect, 0);
    }
}

/**
 * Adds the surfaces of the window that opened the menu: its menu bar, the
 * toolbar menu bar (coolbar) and the button the drop-down was opened from.
 */
VOID PhAddWindowShadowOwnerOccluders(
    _Inout_ PPH_WINDOW_SHADOW_OCCLUDERS Occluders,
    _In_opt_ HWND OwnerWindowHandle,
    _In_opt_ HWND FocusWindowHandle
    )
{
    if (OwnerWindowHandle && IsWindowVisible(OwnerWindowHandle))
    {
        MENUBARINFO menuBarInfo;

        // The menu bar the drop-down was opened from.

        memset(&menuBarInfo, 0, sizeof(MENUBARINFO));
        menuBarInfo.cbSize = sizeof(MENUBARINFO);

        if (GetMenuBarInfo(OwnerWindowHandle, OBJID_MENU, 0, &menuBarInfo))
        {
            RECT popupRect;
            RECT overlapRect;
            BOOLEAN excludeMenuBar = TRUE;

            if (Occluders->WindowHandle && PhGetWindowRect(Occluders->WindowHandle, &popupRect))
            {
                if (PhIntersectRect(&overlapRect, &popupRect, &menuBarInfo.rcBar) &&
                    (overlapRect.right - overlapRect.left) > 2 &&
                    (overlapRect.bottom - overlapRect.top) > 2)
                {
                    excludeMenuBar = FALSE;
                }
                else if (popupRect.top >= menuBarInfo.rcBar.bottom - 2)
                {
                    RECT ownerRect;

                    // Keep the dropdown's top shadow from poking into the title bar above the menu bar.
                    if (PhGetWindowRect(OwnerWindowHandle, &ownerRect) && ownerRect.top < menuBarInfo.rcBar.top)
                        menuBarInfo.rcBar.top = ownerRect.top;
                }
            }

            if (excludeMenuBar)
                PhAddWindowShadowOccluder(Occluders, &menuBarInfo.rcBar, 0);
        }

        // The toolbar menu bar (coolbar) the drop-down was opened from.

        PhAddWindowShadowToolbarOccluder(Occluders, OwnerWindowHandle);
    }

    // The button the drop-down was opened from. TrackPopupMenu is owned by the
    // dialog rather than the button, so use the button that has focus after the click.

    if (FocusWindowHandle && FocusWindowHandle != OwnerWindowHandle)
    {
        PhAddWindowShadowButtonOccluder(Occluders, FocusWindowHandle);
    }
}

/**
 * Collects the surfaces the shadow shouldn't be cast onto. The #32768 popups
 * aren't owned by the window or menu that opened them, so the menu owner comes
 * from the thread's menu mode state rather than GW_OWNER. (dmex)
 */
VOID PhQueryWindowShadowOccluders(
    _In_ HWND WindowHandle,
    _In_ LONG MenuRadius,
    _Out_ PPH_WINDOW_SHADOW_OCCLUDERS Occluders
    )
{
    ULONG threadId;
    GUITHREADINFO threadInfo;
    HWND ownerHandle;

    memset(Occluders, 0, sizeof(PH_WINDOW_SHADOW_OCCLUDERS));
    Occluders->WindowHandle = WindowHandle;
    Occluders->MenuRadius = MenuRadius;

    CLIENT_ID clientId = {};
    PhGetWindowClientId(WindowHandle, &clientId);
    threadId = HandleToUlong(clientId.UniqueThread);

    memset(&threadInfo, 0, sizeof(GUITHREADINFO));
    threadInfo.cbSize = sizeof(GUITHREADINFO);

    if (GetGUIThreadInfo(threadId, &threadInfo) && threadInfo.hwndMenuOwner)
        ownerHandle = threadInfo.hwndMenuOwner;
    else
        ownerHandle = GetWindow(WindowHandle, GW_OWNER);

    PhAddWindowShadowOwnerOccluders(Occluders, ownerHandle, threadInfo.hwndFocus);

    EnumThreadWindows(threadId, PhEnumWindowShadowMenuOccluders, reinterpret_cast<LPARAM>(Occluders));
}

/**
 * Retrieves the surfaces of the window that opened a menu (its menu bar, the
 * toolbar menu bar and rebar band, or the button) so a menu that composites its
 * own shadow can keep it off them.
 *
 * \param OwnerWindowHandle The window the menu was opened from.
 * \param FocusWindowHandle The window with the keyboard focus, used to find the
 * button the menu was opened from.
 * \param Rects An array that receives the screen rectangles of the surfaces.
 * \param Count The number of elements in the Rects array.
 * \return The number of rectangles written to the Rects array.
 */
ULONG PhGetWindowShadowOwnerOccluders(
    _In_opt_ HWND OwnerWindowHandle,
    _In_opt_ HWND FocusWindowHandle,
    _Out_writes_to_(Count, return) PRECT Rects,
    _In_ ULONG Count
    )
{
    PH_WINDOW_SHADOW_OCCLUDERS occluders;
    ULONG count;

    memset(&occluders, 0, sizeof(PH_WINDOW_SHADOW_OCCLUDERS));

    PhAddWindowShadowOwnerOccluders(&occluders, OwnerWindowHandle, FocusWindowHandle);

    count = std::min(occluders.Count, Count);
    memcpy(Rects, occluders.Rect, count * sizeof(RECT));

    return count;
}

/**
 * Positions the drop-shadow window beneath its owner popup, re-rendering the
 * shadow when the size, DPI or theme color changed since the last update.
 *
 * \param WindowHandle The popup window the shadow was attached to.
 * \param Sides The sides of the popup to draw the shadow on. Sides that aren't
 * included stay flush with the owner popup and are drawn with square corners.
 */
VOID PhUpdateWindowShadow(
    _In_ HWND WindowHandle,
    _In_ PH_WINDOW_SHADOW_SIDE Sides
    )
{
    HWND shadowHandle;
    PPH_WINDOW_SHADOW_CONTEXT context;
    RECT windowRect;
    COLORREF backgroundColor;
    LONG contentWidth;
    LONG contentHeight;
    LONG windowDpi;
    LONG marginLeft;
    LONG marginTop;
    LONG marginRight;
    LONG marginBottom;
    LONG margin;
    FLOAT opacity;
    FLOAT falloff;
    PH_WINDOW_SHADOW_OCCLUDERS occluders;
    RECT excludeRect[PH_WINDOW_SHADOW_MAX_OCCLUDERS];
    LONG excludeRadius[PH_WINDOW_SHADOW_MAX_OCCLUDERS];
    RECT shadowRect;

    if (!(shadowHandle = static_cast<HWND>(PhGetWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY))))
        return;
    if (!(context = static_cast<PPH_WINDOW_SHADOW_CONTEXT>(PhGetWindowContext(shadowHandle, PH_WINDOW_SHADOW_CONTEXT_PROPERTY))))
        return;

    if (!IsWindowVisible(WindowHandle))
    {
        ShowWindow(shadowHandle, SW_HIDE);
        return;
    }

    if (!PhGetWindowRect(WindowHandle, &windowRect))
        return;

    contentWidth = windowRect.right - windowRect.left;
    contentHeight = windowRect.bottom - windowRect.top;

    if (std::cmp_less_equal(contentWidth, 0) || std::cmp_less_equal(contentHeight, 0))
    {
        ShowWindow(shadowHandle, SW_HIDE);
        return;
    }

    BOOLEAN darkTheme = PhEnableThemeSupport &&
        (GetRValue(PhThemeWindowBackgroundColor) * 299 +
         GetGValue(PhThemeWindowBackgroundColor) * 587 +
         GetBValue(PhThemeWindowBackgroundColor) * 114 < 128 * 1000);

    windowDpi = PhGetWindowDpi(WindowHandle);
    backgroundColor = PhEnableThemeSupport ? PhThemeWindowBackgroundColor : GetSysColor(COLOR_MENU);
    margin = PhScaleToDisplay(darkTheme ? PH_WINDOW_SHADOW_DARK_MARGIN : PH_WINDOW_SHADOW_MARGIN, windowDpi);
    opacity = darkTheme ? PH_WINDOW_SHADOW_DARK_OPACITY : PH_WINDOW_SHADOW_OPACITY;
    falloff = darkTheme ? PH_WINDOW_SHADOW_DARK_FALLOFF : PH_WINDOW_SHADOW_FALLOFF;

    PhQueryWindowShadowOccluders(
        WindowHandle,
        std::cmp_greater_equal(WindowsVersion, WINDOWS_11) ? PhScaleToDisplay(PH_WINDOW_SHADOW_RADIUS, windowDpi) : 0,
        &occluders
        );

    marginLeft = (Sides & PhWindowShadowSideLeft) ? margin : 0;
    marginTop = (Sides & PhWindowShadowSideTop) ? margin : 0;
    marginRight = (Sides & PhWindowShadowSideRight) ? margin : 0;
    marginBottom = (Sides & PhWindowShadowSideBottom) ? margin : 0;

    // Draw every requested side, but clear the shadow pixels that intersect an
    // occluder (the menu bar or a parent menu) so it's never cast onto them.

    shadowRect.left = windowRect.left - marginLeft;
    shadowRect.top = windowRect.top - marginTop;
    shadowRect.right = windowRect.right + marginRight;
    shadowRect.bottom = windowRect.bottom + marginBottom;

    for (ULONG i = 0; std::cmp_less(i, RTL_NUMBER_OF(excludeRect)); i++)
    {
        RECT intersect;

        // Keep the whole occluder rect (not just the intersection) so its
        // rounded corners are tested against the real corner positions.

        if (std::cmp_less(i, occluders.Count) && PhIntersectRect(&intersect, &shadowRect, &occluders.Rect[i]))
        {
            excludeRect[i] = occluders.Rect[i];
            excludeRadius[i] = occluders.Radius[i];
            PhOffsetRect(&excludeRect[i], -shadowRect.left, -shadowRect.top);
        }
        else
        {
            PhSetRectEmpty(&excludeRect[i]);
            excludeRadius[i] = 0;
        }
    }

    if (
        std::cmp_not_equal(context->ContentWidth, contentWidth) ||
        std::cmp_not_equal(context->ContentHeight, contentHeight) ||
        std::cmp_not_equal(context->WindowDpi, windowDpi) ||
        std::cmp_not_equal(context->Margin, margin) ||
        context->Opacity != opacity ||
        context->Falloff != falloff ||
        std::cmp_not_equal(context->BackgroundColor, backgroundColor) ||
        context->Sides != Sides ||
        std::cmp_not_equal(memcmp(context->ExcludeRect, excludeRect, sizeof(excludeRect)), 0) ||
        std::cmp_not_equal(memcmp(context->ExcludeRadius, excludeRadius, sizeof(excludeRadius)), 0)
        )
    {
        context->ContentWidth = contentWidth;
        context->ContentHeight = contentHeight;
        context->WindowDpi = windowDpi;
        context->BackgroundColor = backgroundColor;
        context->Sides = Sides;
        memcpy(context->ExcludeRect, excludeRect, sizeof(excludeRect));
        memcpy(context->ExcludeRadius, excludeRadius, sizeof(excludeRadius));
        context->Margin = margin;
        context->Opacity = opacity;
        context->Falloff = falloff;
        context->Radius = PhScaleToDisplay(PH_WINDOW_SHADOW_RADIUS, windowDpi);
        context->MarginLeft = marginLeft;
        context->MarginTop = marginTop;
        context->MarginRight = marginRight;
        context->MarginBottom = marginBottom;

        if (!PhCreateWindowShadowBuffer(
            context,
            contentWidth + context->MarginLeft + context->MarginRight,
            contentHeight + context->MarginTop + context->MarginBottom
            ))
        {
            ShowWindow(shadowHandle, SW_HIDE);
            return;
        }

        PhRenderWindowShadow(context);
    }

    {
        POINT sourcePoint = { 0, 0 };
        POINT destinationPoint;
        SIZE windowSize;
        BLENDFUNCTION blendFunction;

        destinationPoint.x = windowRect.left - context->MarginLeft;
        destinationPoint.y = windowRect.top - context->MarginTop;
        windowSize.cx = contentWidth + context->MarginLeft + context->MarginRight;
        windowSize.cy = contentHeight + context->MarginTop + context->MarginBottom;

        memset(&blendFunction, 0, sizeof(BLENDFUNCTION));
        blendFunction.BlendOp = AC_SRC_OVER;
        blendFunction.SourceConstantAlpha = 255;
        blendFunction.AlphaFormat = AC_SRC_ALPHA; // Requires pre-multiplied alpha.

        UpdateLayeredWindow(
            shadowHandle,
            nullptr,
            &destinationPoint,
            &windowSize,
            context->BufferDc,
            &sourcePoint,
            0,
            &blendFunction,
            ULW_ALPHA
            );

        // Insert the shadow directly beneath the owner popup so it inherits
        // the topmost band of the popup without activating. (dmex)

        SetWindowPos(
            shadowHandle,
            WindowHandle,
            destinationPoint.x,
            destinationPoint.y,
            windowSize.cx,
            windowSize.cy,
            SWP_NOACTIVATE | SWP_NOREDRAW  | SWP_SHOWWINDOW
            );
        PhUpdateWindow(shadowHandle);
    }
}

/**
 * Destroys the drop-shadow window attached to a popup window.
 *
 * \param WindowHandle The popup window the shadow was attached to.
 */
VOID PhDestroyWindowShadow(
    _In_ HWND WindowHandle
    )
{
    HWND shadowHandle;

    if (shadowHandle = static_cast<HWND>(PhGetWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY)))
    {
        PhRemoveWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY);
        DestroyWindow(shadowHandle);
    }
}

/**
 * Sets the display affinity of the drop-shadow window attached to a popup
 * window, so the shadow is excluded from capture along with its owner.
 *
 * \param WindowHandle The popup window the shadow was attached to.
 * \param Affinity The WDA_* display affinity value.
 */
VOID PhSetWindowShadowDisplayAffinity(
    _In_ HWND WindowHandle,
    _In_ ULONG Affinity
    )
{
    HWND shadowHandle;

    if (shadowHandle = static_cast<HWND>(PhGetWindowContext(WindowHandle, PH_WINDOW_SHADOW_PROPERTY)))
    {
        SetWindowDisplayAffinity(shadowHandle, Affinity);
    }
}

//
// Monitor backdrop for prompts.
//
// Uses the same arrangement as the drop-shadow above, a layered window directly beneath
// the owner in the z-order, except it covers the owner's monitor with a uniform color so the
// owner stands out, and it absorbs the mouse so nothing behind the owner can be clicked.
//

#define PH_WINDOW_BACKDROP_CLASSNAME L"PhWindowBackdrop"
#define PH_WINDOW_BACKDROP_PROPERTY ((ULONG)'bkdw')
#define PH_WINDOW_BACKDROP_CONTEXT_PROPERTY ((ULONG)'bkdc')
#define PH_WINDOW_BACKDROP_TIMER_ID 1
#define PH_WINDOW_BACKDROP_TIMER_INTERVAL 15
#define PH_WINDOW_BACKDROP_MONITOR_TIMER_ID 2
#define PH_WINDOW_BACKDROP_MONITOR_TIMER_INTERVAL 200
#define PH_WINDOW_BACKDROP_FADE_TIME 250 // Duration of the fade in milliseconds.

typedef struct _PH_WINDOW_BACKDROP_CONTEXT
{
    HWND OwnerHandle;
    BYTE Opacity;
    ULONG64 StartTickCount;
} PH_WINDOW_BACKDROP_CONTEXT, *PPH_WINDOW_BACKDROP_CONTEXT;

/**
 * Gets the bounds of the monitor a window is on, which its backdrop covers.
 *
 * \param WindowHandle The window in front of the backdrop.
 * \param Rect A variable which receives the bounds of the monitor.
 * \return TRUE if the bounds were retrieved, otherwise FALSE.
 */
BOOLEAN PhGetWindowBackdropRect(
    _In_ HWND WindowHandle,
    _Out_ PRECT Rect
    )
{
    MONITORINFO monitorInfo;

    RtlZeroMemory(&monitorInfo, sizeof(MONITORINFO));
    monitorInfo.cbSize = sizeof(MONITORINFO);

    if (!GetMonitorInfo(MonitorFromWindow(WindowHandle, MONITOR_DEFAULTTONEAREST), &monitorInfo))
    {
        RtlZeroMemory(Rect, sizeof(RECT));
        return FALSE;
    }

    *Rect = monitorInfo.rcMonitor;
    return TRUE;
}

/**
 * Moves a backdrop to the monitor its owner is on.
 *
 * \param WindowHandle The backdrop window.
 * \param OwnerHandle The window in front of the backdrop.
 */
VOID PhUpdateWindowBackdropPosition(
    _In_ HWND WindowHandle,
    _In_ HWND OwnerHandle
    )
{
    RECT monitorRect;
    RECT windowRect;

    if (!PhGetWindowBackdropRect(OwnerHandle, &monitorRect))
        return;

    if (GetWindowRect(WindowHandle, &windowRect))
    {
        if (EqualRect(&monitorRect, &windowRect))
            return;
    }

    SetWindowPos(
        WindowHandle,
        nullptr,
        monitorRect.left,
        monitorRect.top,
        monitorRect.right - monitorRect.left,
        monitorRect.bottom - monitorRect.top,
        SWP_NOZORDER | SWP_NOACTIVATE
        );
}

/**
 * Window procedure for the window backdrop window.
 *
 * \param WindowHandle A handle to the window.
 * \param WindowMessage The message.
 * \param wParam The first message parameter.
 * \param lParam The second message parameter.
 * \return The result of the message processing.
 */
LRESULT CALLBACK PhWindowBackdropWndProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    PPH_WINDOW_BACKDROP_CONTEXT context;

    context = static_cast<PPH_WINDOW_BACKDROP_CONTEXT>(PhGetWindowContext(WindowHandle, PH_WINDOW_BACKDROP_CONTEXT_PROPERTY));

    if (!context)
        return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

    switch (WindowMessage)
    {
    case WM_NCDESTROY:
        {
            PhRemoveWindowContext(WindowHandle, PH_WINDOW_BACKDROP_CONTEXT_PROPERTY);
            PhFree(context);
        }
        return 0;
    case WM_TIMER:
        {
            ULONG64 elapsed;

            if (wParam == PH_WINDOW_BACKDROP_MONITOR_TIMER_ID)
            {
                // Follow the owner when it is dragged to another monitor.
                PhUpdateWindowBackdropPosition(WindowHandle, context->OwnerHandle);
                return 0;
            }

            if (wParam != PH_WINDOW_BACKDROP_TIMER_ID)
                break;

            elapsed = NtGetTickCount64() - context->StartTickCount;

            if (elapsed >= PH_WINDOW_BACKDROP_FADE_TIME)
            {
                elapsed = PH_WINDOW_BACKDROP_FADE_TIME;
                KillTimer(WindowHandle, PH_WINDOW_BACKDROP_TIMER_ID);
            }

            SetLayeredWindowAttributes(
                WindowHandle,
                0,
                static_cast<BYTE>(std::max(context->Opacity * elapsed / PH_WINDOW_BACKDROP_FADE_TIME, 1ULL)),
                LWA_ALPHA
                );
        }
        return 0;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_MBUTTONDOWN:
        {
            INPUT_MESSAGE_SOURCE source;

            // Remote control tools inject their input and work from a capture of the screen, which
            // may leave out both windows. Let their clicks through from here on, rather than have
            // the desktop ignore them for no visible reason.
            if (NT_SUCCESS(PhGetInputMessageSource(&source)))
            {
                if (source.originId == IMO_INJECTED)
                {
                    PhSetWindowExStyle(WindowHandle, WS_EX_TRANSPARENT, WS_EX_TRANSPARENT);
                    return 0;
                }
            }

            // Point the user back at the window that has to be answered, like a modal owner does.
            MessageBeep(MB_OK);
            SetForegroundWindow(context->OwnerHandle);
        }
        return 0;
    case WM_DISPLAYCHANGE:
        {
            // Keep covering the monitor when it is resized or removed.
            PhUpdateWindowBackdropPosition(WindowHandle, context->OwnerHandle);
        }
        return 0;
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

/**
 * Registers the backdrop window class.
 */
RTL_ATOM PhWindowBackdropInitialization(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static RTL_ATOM registered = RTL_ATOM_INVALID_ATOM;

    if (PhBeginInitOnce(&initOnce))
    {
        WNDCLASSEX wcex;

        RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_GLOBALCLASS;
        wcex.lpfnWndProc = PhWindowBackdropWndProc;
        wcex.hInstance = static_cast<HINSTANCE>(NtCurrentImageBase());
        wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wcex.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        wcex.lpszClassName = PH_WINDOW_BACKDROP_CLASSNAME;

        registered = RegisterClassEx(&wcex);

        PhEndInitOnce(&initOnce);
    }

    return registered;
}

/**
 * Fades the monitor behind a window, and follows the window to other monitors. The backdrop
 * absorbs mouse input, and clicking it activates the window in front. It never takes the focus
 * itself. An injected click, such as one from a remote control tool, makes the backdrop pass
 * the mouse through instead. Other monitors are neither faded nor blocked.
 *
 * \param WindowHandle The window to show in front of the backdrop. The window should
 * already be topmost, otherwise other topmost windows stay above the backdrop.
 * \param Opacity The final opacity of the backdrop, from 0 to 255.
 * \return TRUE if the backdrop was created, otherwise FALSE.
 * \remarks Call from the thread that owns the window, and call PhDestroyWindowBackdrop
 * before the window is destroyed. Only the mouse is blocked: keyboard input still goes to
 * the foreground window.
 */
BOOLEAN PhCreateWindowBackdrop(
    _In_ HWND WindowHandle,
    _In_ BYTE Opacity
    )
{
    HWND backdropHandle;
    RTL_ATOM windowAtom;
    ULONG exStyle;
    ULONG affinity;
    BOOL clientAnimations;
    RECT rect;
    PPH_WINDOW_BACKDROP_CONTEXT context;

    if (PhGetWindowContext(WindowHandle, PH_WINDOW_BACKDROP_PROPERTY))
        return TRUE;

    // Without DWM (Windows PE), nothing blends the backdrop with the desktop behind it.
    if (!PhIsDesktopCompositionEnabled())
        return FALSE;

    if (!PhGetWindowBackdropRect(WindowHandle, &rect))
        return FALSE;

    windowAtom = PhWindowBackdropInitialization();

    if (std::cmp_equal(windowAtom, RTL_ATOM_INVALID_ATOM))
        return FALSE;

    exStyle = WS_EX_LAYERED | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;

    if (PhGetWindowStyleEx(WindowHandle) & WS_EX_TOPMOST)
        exStyle |= WS_EX_TOPMOST;

    backdropHandle = CreateWindowEx(
        exStyle,
        MAKEINTATOM(windowAtom),
        nullptr,
        WS_POPUP,
        rect.left,
        rect.top,
        rect.right - rect.left,
        rect.bottom - rect.top,
        nullptr,
        nullptr,
        static_cast<HINSTANCE>(NtCurrentImageBase()),
        nullptr
        );

    if (!backdropHandle)
        return FALSE;

    context = static_cast<PPH_WINDOW_BACKDROP_CONTEXT>(PhAllocateZero(sizeof(PH_WINDOW_BACKDROP_CONTEXT)));
    context->OwnerHandle = WindowHandle;
    context->Opacity = Opacity;
    context->StartTickCount = NtGetTickCount64();
    PhSetWindowContext(backdropHandle, PH_WINDOW_BACKDROP_CONTEXT_PROPERTY, context);
    PhSetWindowContext(WindowHandle, PH_WINDOW_BACKDROP_PROPERTY, backdropHandle);

    // A window hidden from capture shouldn't be given away by its backdrop.
    if (GetWindowDisplayAffinity(WindowHandle, &affinity))
    {
        if (affinity != WDA_NONE)
            SetWindowDisplayAffinity(backdropHandle, affinity);
    }

    // Without animations, or a timer to run one, the backdrop starts at its final opacity.
    if (!PhGetSystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &clientAnimations, 0))
        clientAnimations = TRUE;

    if (clientAnimations)
    {
        if (SetTimer(backdropHandle, PH_WINDOW_BACKDROP_TIMER_ID, PH_WINDOW_BACKDROP_TIMER_INTERVAL, nullptr))
            Opacity = 1; // The mouse passes through a fully transparent window.
    }

    SetLayeredWindowAttributes(backdropHandle, 0, Opacity, LWA_ALPHA);
    SetTimer(backdropHandle, PH_WINDOW_BACKDROP_MONITOR_TIMER_ID, PH_WINDOW_BACKDROP_MONITOR_TIMER_INTERVAL, nullptr);

    SetWindowPos(
        backdropHandle,
        WindowHandle,
        0,
        0,
        0,
        0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW
        );

    return TRUE;
}

/**
 * Destroys the backdrop behind a window.
 *
 * \param WindowHandle The window the backdrop was created for.
 */
VOID PhDestroyWindowBackdrop(
    _In_ HWND WindowHandle
    )
{
    HWND backdropHandle;

    if (backdropHandle = static_cast<HWND>(PhGetWindowContext(WindowHandle, PH_WINDOW_BACKDROP_PROPERTY)))
    {
        PhRemoveWindowContext(WindowHandle, PH_WINDOW_BACKDROP_PROPERTY);
        DestroyWindow(backdropHandle);
    }
}

static decltype(&DCompositionCreateDevice) PhpDCompCreateDevice;
static decltype(&DCompositionCreateDevice2) PhpDCompCreateDevice2;
static decltype(&DCompositionCreateDevice3) PhpDCompCreateDevice3;
static decltype(&DCompositionBoostCompositorClock) PhpDCompBoostCompositorClock;
static decltype(&DCompositionWaitForCompositorClock) PhpDCompWaitForCompositorClock;
static decltype(&DCompositionCreateSurfaceHandle) PhpDCompCreateSurfaceHandle;
static decltype(&CreatePresentationFactory) PhpDCompCreatePresentationFactory;
static decltype(&DCompositionGetStatistics) PhpDCompGetStatistics;
static decltype(&DCompositionGetTargetStatistics) PhpDCompGetTargetStatistics;

/**
 * Loads dcomp.dll and resolves the DirectComposition functions.
 *
 * \return HRESULT Successful or errant status.
 * \remarks Initialization is performed once; subsequent calls return the cached result.
 */
HRESULT PhDCompInitialize(
    VOID
    )
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static HRESULT status;

    if (PhBeginInitOnce(&initOnce))
    {
        PVOID module;
        NTSTATUS loadStatus;
        
        loadStatus = PhLoadLibraryEx(
            &module, 
            L"dcomp.dll", 
            LOAD_LIBRARY_SEARCH_SYSTEM32
            );

        if (NT_SUCCESS(loadStatus))
        {
            PhpDCompCreateDevice = PhGetProcedureAddressT(module, DCompositionCreateDevice);
            PhpDCompCreateDevice2 = PhGetProcedureAddressT(module, DCompositionCreateDevice2);
            PhpDCompCreateDevice3 = PhGetProcedureAddressT(module, DCompositionCreateDevice3);
            PhpDCompBoostCompositorClock = PhGetProcedureAddressT(module, DCompositionBoostCompositorClock);
            PhpDCompWaitForCompositorClock = PhGetProcedureAddressT(module, DCompositionWaitForCompositorClock);
            PhpDCompCreateSurfaceHandle = PhGetProcedureAddressT(module, DCompositionCreateSurfaceHandle);
            PhpDCompCreatePresentationFactory = PhGetProcedureAddressT(module, CreatePresentationFactory);
            PhpDCompGetStatistics = PhGetProcedureAddressT(module, DCompositionGetStatistics);
            PhpDCompGetTargetStatistics = PhGetProcedureAddressT(module, DCompositionGetTargetStatistics);
            status = S_OK;
        }
        else
        {
            status = HRESULT_FROM_WIN32(RtlNtStatusToDosError(loadStatus));
        }

        PhEndInitOnce(&initOnce);
    }

    return status;
}

/**
 * Creates a DirectComposition device.
 *
 * \param RenderingDevice An optional DXGI rendering device.
 * \param Riid The interface identifier of the device.
 * \param Device A variable which receives the device.
 * \return HRESULT Successful or errant status.
 */
HRESULT NTAPI PhDCompCreateDevice(
    _In_opt_ struct IDXGIDevice* RenderingDevice,
    _In_ REFIID Riid,
    _COM_Outptr_ PVOID* Device
    )
{
    HRESULT status = PhDCompInitialize();

    if (!HR_SUCCESS(status))
        return status;
    if (!PhpDCompCreateDevice)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return PhpDCompCreateDevice(RenderingDevice, Riid, Device);
}

/**
 * Creates a DirectComposition desktop device, preferring DCompositionCreateDevice3 when available.
 *
 * \param RenderingDevice An optional rendering device.
 * \param Riid The interface identifier of the device.
 * \param Device A variable which receives the device.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhDCompCreateDesktopDevice(
    _In_opt_ IUnknown* RenderingDevice,
    _In_ REFIID Riid,
    _COM_Outptr_ PVOID* Device
    )
{
    HRESULT status = PhDCompInitialize();

    if (!HR_SUCCESS(status))
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
    if (!PhpDCompCreateDevice2)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    // Device3 also exposes IDCompositionDevice3, which owns CreateShadowEffect.
    if (PhpDCompCreateDevice3)
    {
        status = PhpDCompCreateDevice3(RenderingDevice, Riid, Device);

        if (HR_SUCCESS(status))
            return status;
    }

    return PhpDCompCreateDevice2(RenderingDevice, Riid, Device);
}

/**
 * Enables or disables boosting of the compositor clock.
 *
 * \param Enable TRUE to boost the compositor clock, FALSE to stop boosting.
 */
VOID PhDCompositionBoostCompositorClock(
    _In_ BOOLEAN Enable
    )
{
    PhDCompInitialize();

    if (PhpDCompBoostCompositorClock)
        PhpDCompBoostCompositorClock(Enable);
}

/**
 * Waits for compositor clock ticks for up to the specified duration.
 *
 * \param Duration The duration to wait, in milliseconds.
 * \remarks If the compositor clock is not available, the function sleeps for the duration.
 */
VOID PhDCompWaitForCompositorClock(
    _In_ ULONG Duration
    )
{
    LARGE_INTEGER now;
    LONGLONG deadline;

    PhDCompInitialize();

    if (!PhpDCompWaitForCompositorClock)
    {
        PhDelayExecution(Duration);
        return;
    }

    PhQueryUnbiasedInterruptTime(&now);
    deadline = now.QuadPart + static_cast<LONGLONG>(UInt32x32To64(Duration, PH_TIMEOUT_MS));

    while (now.QuadPart < deadline)
    {
        // Round up so a fractional millisecond still produces a blocking wait.
        ULONG remaining = static_cast<ULONG>(PH_TICKS_TO_MS(deadline - now.QuadPart + PH_TIMEOUT_MS - 1));
        ULONG waitResult = PhpDCompWaitForCompositorClock(0, nullptr, remaining);

        if (waitResult == WAIT_TIMEOUT || waitResult == WAIT_FAILED)
            break;

        PhQueryUnbiasedInterruptTime(&now);
    }
}

/**
 * Creates a DirectComposition surface handle.
 *
 * \param DesiredAccess The access rights for the surface handle.
 * \param SecurityAttributes Optional security attributes for the surface handle.
 * \param SurfaceHandle A variable which receives the surface handle.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhDCompCreateSurfaceHandle(
    _In_ ULONG DesiredAccess,
    _In_opt_ SECURITY_ATTRIBUTES* SecurityAttributes,
    _Out_ HANDLE* SurfaceHandle
    )
{
    PhDCompInitialize();

    if (!PhpDCompCreateSurfaceHandle)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return PhpDCompCreateSurfaceHandle(DesiredAccess, SecurityAttributes, SurfaceHandle);
}

/**
 * Creates a composition swapchain presentation factory.
 *
 * \param RenderingDevice The rendering device.
 * \param Riid The interface identifier of the factory.
 * \param Factory A variable which receives the factory.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhDCompCreatePresentationFactory(
    _In_ IUnknown* RenderingDevice,
    _In_ REFIID Riid,
    _COM_Outptr_ PVOID* Factory
    )
{
    PhDCompInitialize();

    if (!PhpDCompCreatePresentationFactory)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return PhpDCompCreatePresentationFactory(RenderingDevice, Riid, Factory);
}

/**
 * Retrieves composition statistics for the first composition target of a frame.
 *
 * \param FrameId The composition frame identifier.
 * \param TargetStats A variable which receives the target statistics.
 * \return HRESULT Successful or errant status. S_FALSE is returned if the frame has no targets.
 */
HRESULT PhDCompQueryFirstTargetStatistics(
    _In_ COMPOSITION_FRAME_ID FrameId,
    _Out_ COMPOSITION_TARGET_STATS* TargetStats
    )
{
    COMPOSITION_FRAME_STATS frameStats;
    COMPOSITION_TARGET_ID targets[COMPOSITION_STATS_MAX_TARGETS];
    UINT targetCount = 0;
    HRESULT status = PhDCompInitialize();

    if (!HR_SUCCESS(status))
        return status;
    if (!PhpDCompGetStatistics || !PhpDCompGetTargetStatistics)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    status = PhpDCompGetStatistics(FrameId, &frameStats, RTL_NUMBER_OF(targets), targets, &targetCount);
    if (!HR_SUCCESS(status))
        return status;
    if (!targetCount)
        return S_FALSE;

    return PhpDCompGetTargetStatistics(FrameId, &targets[0], TargetStats);
}

/**
 * Retrieves a Windows Runtime activation factory from dcomp.dll.
 *
 * \param RuntimeClass The name of the runtime class.
 * \param Riid The interface identifier of the factory.
 * \param Factory A variable which receives the factory.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhDCompGetActivationFactory(
    _In_ PCWSTR RuntimeClass,
    _In_ REFIID Riid,
    _Out_ PVOID* Factory
    )
{
#ifndef PH_BUILD_MSIX
    if (!HR_SUCCESS(PhDCompInitialize()))
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
#endif

    return PhGetActivationFactory(L"dcomp.dll", RuntimeClass, Riid, Factory);
}

/**
 * Activates a Windows Runtime class instance from dcomp.dll.
 *
 * \param RuntimeClass The name of the runtime class.
 * \param Riid The interface identifier of the instance.
 * \param Instance A variable which receives the instance.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhDCompActivateInstance(
    _In_ PCWSTR RuntimeClass,
    _In_ REFIID Riid,
    _Out_ PVOID* Instance
    )
{
#ifndef PH_BUILD_MSIX
    if (!HR_SUCCESS(PhDCompInitialize()))
        return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
#endif

    return PhActivateInstance(L"dcomp.dll", RuntimeClass, Riid, Instance);
}
