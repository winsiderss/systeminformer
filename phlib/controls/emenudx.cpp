/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2025-2026
 */

#include <ph.h>
#include <emenu.h>
#include <guisup.h>
#include <mapldr.h>
#include <treenew.h>
#include <settings.h>

// Native DirectComposition menu rendering
//
// DirectComposition (dcomp.dll, Windows 8+) is the native interface to the DWM
// compositor and the lowest-level public composition API on Windows; the
// Windows.UI.Composition and other system layers are built on the same engine. The menu
// describes a retained tree of visuals and surfaces, and DWM composes that tree on
// the GPU, independently of the menu's UI thread.
//
// Advantages over GDI, layered windows (UpdateLayeredWindow), a flip-model swap
// chain and Windows.UI.Composition:
//
// Memory
//  - WS_EX_NOREDIRECTIONBITMAP: DWM skips allocating a redirection surface for the
//    window; the composition surfaces are its only pixels.
//  - Surfaces are sub-allocated from shared compositor atlases (the reason BeginDraw
//    returns an update offset) instead of each owning a full texture.
//  - Only the menu body and the shadow have pixels. The shadow is drawn once per
//    menu, not on every redraw; the body padding is empty and skipped by the system.
//  - No back buffers are allocated (a swap chain requires at least two) and no
//    system-memory DIB is allocated (a layered window requires one per window).
//  - The D3D, D2D and DirectComposition devices are shared by all menus for the
//    lifetime of the application, and recreated only after device loss.
//
// Performance
//  - No Present() and no vsync wait on the UI thread: EndDraw and Commit() return
//    immediately and DWM picks up the change on its next frame.
//  - Rendering and the copy into the surface run on the GPU. (UpdateLayeredWindow
//    instead pushes the whole bitmap through the CPU on every update).
//  - Pixels are redrawn only when content changes (hover, scrolling, layout).
//    Moving, fading and scaling change visual properties and redraw nothing.
//  - Animations run in the compositor and stay smooth while the UI thread is busy.
//  - No WinRT activation, DispatcherQueue or HSTRINGs, and fewer modules loaded
//    than Windows.UI.Composition, so there is less work before the first menu.
//
// Rendering
//  - Per-pixel premultiplied alpha without WS_EX_LAYERED: anti-aliased rounded
//    corners and a shadow that blends with whatever is behind the menu.
//  - Commit() is atomic: the shadow, the body and their offsets always change
//    together, with no tearing and no partially drawn frames.
//  - No WM_PAINT or WM_ERASEBKGND painting, so no flicker or background flash, and
//    the first frame is committed before the window is shown.
//  - Visuals sit on whole device pixels, so text stays crisp at every DPI.
//
// Structure
//  - The shadow, the content and any future layer are independent visuals that can
//    be offset, clipped, faded or scaled without redrawing each other.
//  - Device loss is reported by D2D (D2DERR_RECREATE_TARGET) and recovered by
//    rebuilding the devices and visuals while the window stays open.
//
// Device chain (shared by every open menu, guarded by SharedLock):
//
//   D3D device                       D3D11 with BGRA support; D3D10.1 fallback; optional D3D12 via 11on12
//    -> IDXGIDevice
//    -> ID2D1Device                  SharedD2DFactory (multi-threaded) -> CreateDevice
//    -> IDCompositionDesktopDevice   PhDCompCreateDesktopDevice(SharedD2DDevice)
//        -> IDCompositionDevice2/3   QueryInterface on the desktop device
//
// Per-menu objects:
//
//   ID2D1DeviceContext               created from the shared D2D device
//   IDCompositionTarget              CreateTargetForHwnd(MenuWindow, topmost)
//    -> root visual -> host visual -> shadow visual + menu visual
//   IDCompositionSurface             menu body size in pixels, B8G8R8A8 premultiplied
//   ID2D1Bitmap1 MenuBitmap          cached render target of the same size
//
// Creating DirectComposition with the D2D device, rather than the DXGI device,
// lets DirectComposition batch the D2D drawing into its surfaces.
//
// Surface update (DrawDCompMenuSurface):
//
//   1. Render() draws the whole menu into MenuBitmap at a fixed origin and at the
//      window DPI. The bitmap is recreated only when the body size changes.
//   2. IDCompositionSurface::BeginDraw returns an IDXGISurface and an update
//      offset into the compositor's atlas. DirectComposition owns that surface
//      and its BeginDraw/EndDraw lifecycle.
//   3. The DXGI surface is wrapped in a target bitmap and MenuBitmap is copied to
//      the update offset at 96 DPI with DrawImage (SOURCE_COPY, nearest neighbor).
//      Rendering directly at the atlas offset would shift the menu by a fraction of
//      a DIP at non-integer scales, so glyph snapping, and the text, would move on
//      every hover redraw. The copy is in whole device pixels and cannot change it.
//   4. EndDraw on the surface, then Commit() on the device. The first commit is
//      waited for (WaitForCommitCompletion) before the window is shown, so the first
//      frame on screen already has the shadow.
//
// If drawing fails with D2DERR_RECREATE_TARGET, the menu releases the shared
// devices (RecoverFromDeviceLost), rebuilds its resources and draws once more.
// ResourceGeneration keeps the other open menus from releasing devices that the
// first menu has already recreated.
//
// The DirectComposition backend builds the following visual tree:
//
//   Root Visual
//    `- Shadow Host Visual   (opacity + scale animation, shared by both children)
//        |- Shadow Visual    (rounded-rect mask blurred once with the D2D shadow effect)
//        `- Menu Visual      (D2D menu surface, offset by the shadow padding)
//
// Layer diagram (bottom to top; the window is the menu body plus the shadow padding on every side):
//
//   |
//   [HWND MenuWindow] (Top-level desktop window, WS_POPUP, PhEMenuDX)
//   |   Size: menu body + PH_EMENU_DX_DC_SHADOW_PADDING on every side
// --|------------------------------------------------------------------------
//   |
//   |   DirectComposition objects:
//   |    - No HWNDs: no child windows, no z-order entries, nothing for
//   |      EnumWindows, FindWindow or WindowFromPoint to return.
//   |    - No USER32 or GDI handles: no DCs, bitmaps, regions or brushes, so
//   |      nothing counts against the per-process USER and GDI handle quotas.
//   |    - No window messages: no WM_PAINT, WM_ERASEBKGND, WM_NCHITTEST or
//   |      WM_WINDOWPOSCHANGED, and no message queue. Input arrives at
//   |      MenuWindow and is hit-tested by the menu in its own coordinates.
//   |    - No desktop objects: nothing is allocated from the desktop heap,
//   |      which every window, menu and hook on the same desktop shares.
//   |    - No window regions or redirection surfaces: shape, clipping and
//   |      stacking are properties of the visuals, applied by the compositor.
//   |    - Lifetime is COM reference counting: the menu releases the target and
//   |      the visual tree when it closes, independently of MenuWindow.
//   |
//   |   Everything below this line is a virtual compositor object composed by DWM.
// --|------------------------------------------------------------------------
//   |
//   \---[IDCompositionTarget] (CreateTargetForHwnd, topmost)
//       |
//       \---[RootVisual] (IDCompositionVisual2)
//           |
//           \---[HostVisual] (IDCompositionVisual3) [Optional]
//               |   Transform: IDCompositionScaleTransform (open: 0.98 -> 1.0, centered)
//               |   Opacity: open fade-in, close fade-out
//               |   Purpose: Animates the shadow and the menu in lock step
//               |            (PH_EMENU_DX_ENABLE_HOST_ANIMATION).
//               |
//               +---[ShadowVisual] (IDCompositionVisual2) [Z-Order: 0]
//               |   |   Offset: (0, SHADOW_OFFSET_Y)
//               |   |   Content: [ShadowSurface] (IDCompositionSurface, body + 2 * padding)
//               |   |
//               |   \---[DrawShadowSurface] (Logical Structure)
//               |       +-- [Mask] (FillRoundedRectangle -> CLSID_D2D1Shadow, std dev = BLUR_RADIUS / 3)
//               |       \-- [Cut-outs] (parent menu bodies and the opening surfaces)
//               |
//               \---[MenuVisual] (IDCompositionVisual2) [Z-Order: 1]
//                   |   Offset: (padding, padding) in whole pixels
//                   |   Content: [DCompSurface] (IDCompositionSurface, or the swap chain)
//                   |
//                   \---[DrawDCompMenuSurface] (Logical Structure)
//                       |   Pipeline: Render() -> MenuBitmap -> DCompSurface update offset
//                       |
//                       +---[MenuBitmap] (ID2D1Bitmap1, fixed origin, window DPI)
//                       |   +-- [Background] (FillRoundedRectangle: BackgroundBrush)
//                       |   +-- [Menu Items] (Hover / Check / Icon / Text / Shortcut / Chevron)
//                       |   +-- [Separators]
//                       |   +-- [Scroll Indicators] (Up/Down Arrow)
//                       |   \-- [Border] (DrawRoundedRectangle: BorderBrush)
//                       |
//                       \---[Copy] (DrawImage: SOURCE_COPY, nearest neighbor, 96 DPI)
//
// WinRT backend layer diagram (PH_EMENU_DX_ENABLE_WINRT_COMPOSITION):
//   |
//   [HWND MenuWindow] (Top-level desktop window, WS_POPUP, PhEMenuDX)
// --|------------------------------------------------------------------------
//   |
//   |   Windows.UI.Composition objects:
//   |    - No HWNDs: no child windows, no z-order entries, nothing for
//   |      EnumWindows, FindWindow or WindowFromPoint to return.
//   |    - No USER32 or GDI handles: no DCs, bitmaps, regions or brushes, so
//   |      nothing counts against the per-process USER and GDI handle quotas.
//   |    - No window messages: no WM_PAINT, WM_ERASEBKGND, WM_NCHITTEST or
//   |      WM_WINDOWPOSCHANGED, and no message queue. Input arrives at
//   |      MenuWindow and is hit-tested by the menu in its own coordinates.
//   |    - No desktop objects: nothing is allocated from the desktop heap,
//   |      which every window, menu and hook on the same desktop shares.
//   |    - No window regions or redirection surfaces: shape, clipping and
//   |      stacking are properties of the visuals, applied by the compositor.
//   |    - Lifetime is COM reference counting: the menu releases the target and
//   |      the visual tree when it closes, independently of MenuWindow.
//   |
//   |   Everything below this line is a virtual compositor object composed by DWM.
// --|------------------------------------------------------------------------
//   |
//   \---[IDesktopWindowTarget] (ICompositorDesktopInterop::CreateDesktopWindowTarget)
//       |
//       \---[RootVisual] (ContainerVisual)
//           |   Purpose: Orchestrates the stacking of shadow, backdrop, and content.
//           |
//           +---[ShadowVisual] (SpriteVisual) [Z-Order: 0]
//           |   |   Brush: [SurfaceBrush] (ShadowSurface, drawn by DrawShadowSurface)
//           |   |   Offset: (0, SHADOW_OFFSET_Y)
//           |
//           +---[BackdropVisual] (SpriteVisual) [Z-Order: 1]
//           |   |   Brush: [EffectBrush] (GaussianBlur over CompositionBackdropBrush)
//           |   |   Source: Mica wallpaper -> Host backdrop -> In-app backdrop
//           |   |   Clip: Rounded rectangle of the menu body
//           |
//           +---[BackdropCornerVisual] (SpriteVisual) [Z-Order: 2] [Optional]
//           |   |   Brush: BackdropBrush
//           |   |   Purpose: Fills the single square corner next to the parent menu.
//           |
//           \---[MenuVisual] (SpriteVisual) [Z-Order: 3]
//               |   Brush: [SurfaceBrush] (CompositionSurfaceBrush)
//               |   Surface: [CompositionSurface] (CompositionDrawingSurface)
//               |
//               \---[DrawDCompMenuSurface] (same pipeline as above)
//
// The shadow visual is a sibling of the menu visual because an effect applies to
// the visual and its whole subtree. Both visuals live under one host so a single
// opacity/scale animation drives the shadow and the content in lock step. That
// animation is opt-in (PH_EMENU_DX_ENABLE_HOST_ANIMATION). When enabled, DWM
// window transitions animate the whole window, shadow included.
//
// The optional WinRT backend supports backdrop brushes and drop shadows;
// the optional swap-chain backend presents its own D2D target bitmap.

#define PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
#define PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH
//#define PH_EMENU_DX_ENABLE_SWAPCHAIN
#define PH_EMENU_DX_ENABLE_DROPSHADOW
//#define PH_EMENU_DX_ENABLE_D3D12
#define PH_EMENU_DX_ENABLE_D3D11
#define PH_EMENU_DX_ENABLE_WARP // Render on the CPU instead of loading the display driver (requires PH_EMENU_DX_ENABLE_D3D11)
//#define PH_EMENU_DX_ENABLE_ANIMATIONS
//#define PH_EMENU_DX_ENABLE_HOST_ANIMATION // DirectComposition open/close animation (requires PH_EMENU_DX_ENABLE_ANIMATIONS)

#ifdef PH_EMENU_DX_ENABLE_D3D12
#include <d3d12.h>
#include <d3d11on12.h>
#endif
#include <d3d10_1.h>
#include <d3d10.h>
#include <d3d11.h>
#include <d2d1_1.h>
#include <dcomp.h>
#include <dwrite.h>
#include <wincodec.h>
#include <dwmapi.h>

#include <wrl.h>
#include <algorithm>
#include <span>
#include <utility>

using Microsoft::WRL::ComPtr;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
#include <windows.foundation.h>
#include <windows.graphics.directx.h>
#include <windows.graphics.effects.h>
#include <windows.graphics.effects.interop.h>
#include <windows.ui.composition.h>
#include <windows.ui.composition.desktop.h>
#include <windows.ui.composition.interop.h>
#include <DispatcherQueue.h>
#include <appresolver.h>

using namespace Microsoft::WRL;
using namespace ABI::Windows::Foundation;
using namespace ABI::Windows::UI::Composition;
using namespace ABI::Windows::UI::Composition::Desktop;
using namespace ABI::Windows::Graphics::DirectX;
using namespace ABI::Windows::Graphics::Effects;

class PhEMenuDxGaussianBlurEffect final : public RuntimeClass<
    RuntimeClassFlags<WinRtClassicComMix | InhibitRoOriginateError>,
    IGraphicsEffect,
    IGraphicsEffectSource,
    IGraphicsEffectD2D1Interop>
{
private:
    FLOAT BlurAmount{};
    HSTRING Name{};
    ComPtr<IGraphicsEffectSource> Source;

public:
    PhEMenuDxGaussianBlurEffect() = default;
    PhEMenuDxGaussianBlurEffect(const PhEMenuDxGaussianBlurEffect&) = delete;
    PhEMenuDxGaussianBlurEffect& operator=(const PhEMenuDxGaussianBlurEffect&) = delete;
    PhEMenuDxGaussianBlurEffect(PhEMenuDxGaussianBlurEffect&&) = delete;
    PhEMenuDxGaussianBlurEffect& operator=(PhEMenuDxGaussianBlurEffect&&) = delete;

    ~PhEMenuDxGaussianBlurEffect() override
    {
        PhDeleteWindowsRuntimeString(this->Name);
    }

    HRESULT RuntimeClassInitialize(_In_ FLOAT blurAmount, _In_ IGraphicsEffectSource* source)
    {
        this->BlurAmount = blurAmount;
        this->Source = source;
        return S_OK;
    }

    // IGraphicsEffect
    IFACEMETHODIMP get_Name(_Out_ HSTRING* name) override
    {
        if (!name)
            return E_POINTER;

        return PhDuplicateWindowsRuntimeString(this->Name, name);
    }

    IFACEMETHODIMP put_Name(_In_ HSTRING name) override
    {
        HSTRING newName = nullptr;
        const HRESULT status = PhDuplicateWindowsRuntimeString(name, &newName);
        if (HR_SUCCESS(status))
        {
            PhDeleteWindowsRuntimeString(this->Name);
            this->Name = newName;
        }
        return status;
    }

    // IGraphicsEffectD2D1Interop
    IFACEMETHODIMP GetEffectId(_Out_ GUID* id) noexcept override
    {
        if (!id)
            return E_POINTER;

        *id = CLSID_D2D1GaussianBlur;
        return S_OK;
    }

    IFACEMETHODIMP GetNamedPropertyMapping(
        _In_ LPCWSTR PropertyName,
        _Out_ UINT* Index,
        _Out_ GRAPHICS_EFFECT_PROPERTY_MAPPING* Mapping
        ) noexcept override
    {
        UNREFERENCED_PARAMETER(PropertyName);
        UNREFERENCED_PARAMETER(Index);
        UNREFERENCED_PARAMETER(Mapping);
        return E_INVALIDARG;
    }

    IFACEMETHODIMP GetPropertyCount(_Out_ PUINT Count) noexcept override
    {
        if (!Count)
            return E_POINTER;

        *Count = 3;
        return S_OK;
    }

    IFACEMETHODIMP GetProperty(_In_ UINT Index, _Outptr_ IPropertyValue** Value) noexcept override
    {
        HRESULT status;
        ComPtr<IPropertyValueStatics> propertyValueStatics;
        ComPtr<IInspectable> inspectable;

        if (!Value)
            return E_POINTER;

        *Value = nullptr;

        status = PhGetActivationFactory(
            L"WinTypes.dll",
            RuntimeClass_Windows_Foundation_PropertyValue,
            IID_PPV_ARGS(&propertyValueStatics)
            );

        if (HR_FAILED(status))
            return status;

        switch (Index)
        {
        case D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION:
            status = propertyValueStatics->CreateSingle(this->BlurAmount, &inspectable);
            break;
        case D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION:
            status = propertyValueStatics->CreateUInt32(D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED, &inspectable);
            break;
        case D2D1_GAUSSIANBLUR_PROP_BORDER_MODE:
            status = propertyValueStatics->CreateUInt32(D2D1_BORDER_MODE_HARD, &inspectable);
            break;
        default:
            return E_INVALIDARG;
        }

        if (HR_FAILED(status))
            return status;

        return inspectable.CopyTo(Value);
    }

    IFACEMETHODIMP GetSourceCount(_Out_ UINT* Count) noexcept override
    {
        if (!Count)
            return E_POINTER;

        *Count = 1;
        return S_OK;
    }

    IFACEMETHODIMP GetSource(_In_ UINT Index, _Outptr_ IGraphicsEffectSource** EffectSource) noexcept override
    {
        if (!EffectSource)
            return E_POINTER;

        *EffectSource = nullptr;

        if (Index != 0)
            return E_INVALIDARG;

        return this->Source.CopyTo(EffectSource);
    }
};

#ifndef __ICompositorWithBlurredWallpaperBackdropBrush_INTERFACE_DEFINED__
#define __ICompositorWithBlurredWallpaperBackdropBrush_INTERFACE_DEFINED__
MIDL_INTERFACE("0d8fb190-f122-5b8d-9fdd-543b0d8eb7f3")
ICompositorWithBlurredWallpaperBackdropBrush : public IInspectable
{
public:
    virtual HRESULT STDMETHODCALLTYPE TryCreateBlurredWallpaperBackdropBrush(
        /* [out][retval] */ ICompositionBackdropBrush** result) = 0;
};
#endif
#endif

// Private show flag; must not overlap PH_EMENU_SHOW_* in emenu.h.
#define PH_EMENU_SHOW_NO_ROUND_CORNERS 0x80000000
#define PH_EMENU_SHOW_SELECT_FIRST 0x40000000

BOOLEAN PhEnableEMenuDx = TRUE;
BOOLEAN PhEnableEMenuDxCompact = TRUE;

// Layout metrics in DIPs. The default set matches the modern Windows 11 context menu;
// the compact set (PhEnableEMenuDxCompact) matches the classic Windows 11 menu.
typedef struct _PH_EMENU_DX_METRICS
{
    FLOAT ItemHeight;
    FLOAT SeparatorHeight;
    FLOAT SeparatorWidth; // separator line thickness, in hairlines (device pixels at 100-199%)
    FLOAT SeparatorInset; // separator line inset from the left and right edges
    FLOAT VerticalPadding; // above the first and below the last item
    FLOAT MinWidth;
    FLOAT IconLeft; // left edge to the icon/check box
    FLOAT IconSize;
    FLOAT TextLeft; // left edge to the label
    FLOAT TextShortcutGap;
    FLOAT ShortcutRightMargin; // right edge to the end of the shortcut text
    FLOAT ArrowRightMargin; // right edge to the base of the submenu arrow
    FLOAT ArrowTipMargin; // right edge to the tip of the submenu arrow
    FLOAT RoundedCorner;
    FLOAT HoverMargin;
    FLOAT HoverCorner;
    FLOAT TextFontSize;
    FLOAT ShortcutFontSize;
    BOOLEAN ShortcutColorIsText; // shortcuts in the label color instead of grey
} PH_EMENU_DX_METRICS, *PPH_EMENU_DX_METRICS;

typedef enum _PH_EMENU_DX_BACKDROP_TYPE : ULONG
{
    PhEMenuDxBackdropNone,
    PhEMenuDxBackdropStandard, // CreateBackdropBrush (Win10 v1607+)
    PhEMenuDxBackdropHost,     // CreateHostBackdropBrush (Win10 v1703+)
    PhEMenuDxBackdropMica      // TryCreateBlurredWallpaperBackdropBrush (Win11 v21H2+)
} PH_EMENU_DX_BACKDROP_TYPE;

#if defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH)
// Root menus snapshot these values when they open. Submenus inherit the snapshot.
PH_EMENU_DX_BACKDROP_TYPE PhEMenuDxBackdropType = PhEMenuDxBackdropHost;
FLOAT PhEMenuDxBackdropBlurAmount = 30.0f;
#endif

typedef enum _PH_EMENU_DX_FLAT_SIDE : ULONG
{
    PhEMenuDxFlatSideNone,
    PhEMenuDxFlatSideTop,
    PhEMenuDxFlatSideBottom,
    PhEMenuDxFlatSideLeft,
    PhEMenuDxFlatSideRight,
    PhEMenuDxFlatCornerTopLeft,
    PhEMenuDxFlatCornerTopRight,
    PhEMenuDxFlatCornerBottomLeft,
    PhEMenuDxFlatCornerBottomRight
} PH_EMENU_DX_FLAT_SIDE;

class PH_EMENU_DX;
typedef PH_EMENU_DX* PPH_EMENU_DX;

class PH_EMENU_DX
{
public:
    PH_EMENU_DX(_In_ const PH_EMENU_DX& Other) = delete;
    PH_EMENU_DX& operator=(_In_ const PH_EMENU_DX& Other) = delete;
    PH_EMENU_DX(_In_ PH_EMENU_DX&& Other) = delete;
    PH_EMENU_DX& operator=(_In_ PH_EMENU_DX&& Other) = delete;

    PH_EMENU_DX(
        _In_ PPH_EMENU MenuItems,
        _In_ ULONG MenuFlags,
        _In_ ULONG MenuAlignment,
        _In_ BOOLEAN DarkMode,
        _In_opt_ PPH_EMENU_DX ParentMenu
        );

    ~PH_EMENU_DX();

    static BOOLEAN ShowInternal(
        _In_ PPH_EMENU Menu,
        _In_ HWND WindowHandle,
        _In_ ULONG Flags,
        _In_ ULONG Align,
        _In_ LONG X,
        _In_ LONG Y,
        _In_ BOOLEAN DarkMode,
        _In_opt_ PPH_EMENU_DX ParentContext,
        _Out_ PPH_EMENU_ITEM* SelectedItem
        );

    static VOID PreloadSharedResources();

    static VOID UnregisterWindowClass();

    static VOID CancelThreadMenus();

    static HBITMAP CreateGlyphBitmap(
        _In_ PCWSTR Glyph,
        _In_ BOOLEAN ColorFont,
        _In_ COLORREF Color,
        _In_ LONG Size
        );

    static BOOLEAN IsMenuSupported(
        _In_ PPH_EMENU Menu
        );

private:
    static LRESULT CALLBACK WindowProc(
        _In_ HWND WindowHandle,
        _In_ UINT WindowMessage,
        _In_ WPARAM wParam,
        _In_ LPARAM lParam
        );

    BOOLEAN Run(
        _In_ HWND WindowOwner,
        _In_ LONG X,
        _In_ LONG Y,
        _Out_ PPH_EMENU_ITEM* Selection
        );

    HRESULT BeforeEnteringMessageLoop(
        _In_ HWND WindowOwner,
        _In_ LONG X,
        _In_ LONG Y
        );

    BOOLEAN EnterMessageLoop() const;

    VOID AfterLeavingMessageLoop();

    HRESULT CreateMainWindow(
        _In_ HWND WindowOwner,
        _In_ LONG X,
        _In_ LONG Y
        );

    HRESULT ShowMainWindow();
    VOID DestroyMainWindow();

    HRESULT CreateD3DDevice();
    VOID DestroyD3DDevice();

    HRESULT CreateD2DDevice();
    VOID DestroyD2DDevice();

    HRESULT CreateDWriteFactory();
    VOID DestroyDWriteFactory();

    HRESULT CreateDCompDevice();
    VOID DestroyDCompDevice();

    HRESULT CreateResources();
    VOID ReleaseResources();

    HRESULT CreateDrawingResources();
    VOID DestroyDrawingResources();

    HRESULT InitializeTextFormats();
    HRESULT InitializeBrushes();

    HRESULT CreateDCompVisualTree();
    VOID DestroyDCompVisualTree();

    HRESULT CreateDCompTarget();
    VOID DestroyDCompTarget();

    HRESULT CreateDCompRootVisual();
    VOID DestroyDCompRootVisual();

    HRESULT CreateDCompMenuVisual();
    VOID DestroyDCompMenuVisual();

    HRESULT CreateDCompMenuSurface();
    VOID DestroyDCompMenuSurface();

    HRESULT DrawMenuBitmap();
    HRESULT DrawDCompMenuSurface();
    HRESULT EndDrawRestore(
        _In_opt_ ID2D1Image* PreviousTarget,
        _In_ FLOAT PreviousDpiX,
        _In_ FLOAT PreviousDpiY
        );

    HRESULT BindDCompRootVisualToTarget();
    HRESULT BindDCompMenuSurfaceToVisual();

    HRESULT SetBackfaceVisibilityOnDCompMenuVisual();
    HRESULT AddDCompMenuVisualToRootVisual();

    VOID InitializeShadow();

    LONG GetSurfacePaddingPixels() const;
    LONG GetBodyWidthPixels() const;
    LONG GetBodyHeightPixels() const;

    HRESULT CreateDCompShadowTree();
    VOID DestroyDCompShadowTree();

#if !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) || defined(PH_EMENU_DX_ENABLE_DROPSHADOW)
    HRESULT CreateShadowEffect(
        _Out_ ID2D1Effect** Effect
        );
    HRESULT DrawShadowSurface();
    VOID ExcludeOccludersFromShadow(
        _In_ POINT Offset
        );
#endif

    VOID StartOpenAnimation();
    VOID PlayCloseAnimation();

    static BOOLEAN IsPointInMenuBody(
        _In_ POINT Point
        );

    HRESULT CommitDCompDevice() const;

    BOOLEAN RecoverFromDeviceLost();
    VOID CommitUpdate();

    VOID Render() const;

    VOID CalculateLayout();

    static BOOLEAN IsAnchoredToControl(
        _In_ LONG X,
        _In_ LONG Y,
        _In_ BOOLEAN AnchorAbove
        );

    VOID CalculatePosition(
        _In_ LONG X,
        _In_ LONG Y,
        _Out_ PLONG OutX,
        _Out_ PLONG OutY
        );

    VOID ReleaseCachedLayouts();

    HRESULT CreateTextLayout(
        _In_ PWSTR Text,
        _In_ SIZE_T TextLen,
        _In_ IDWriteTextFormat* Format,
        _In_ FLOAT MaxWidth,
        _In_ FLOAT MaxHeight,
        _Out_ IDWriteTextLayout** Layout
        ) const;

    HRESULT CreateMenuGeometry(
        _In_ const D2D1_RECT_F& Rect,
        _In_ FLOAT Radius,
        _In_ PH_EMENU_DX_FLAT_SIDE Side,
        _Out_ ID2D1Geometry** Geometry
        ) const;

    HRESULT CreateMenuGeometry(
        _In_ const D2D1_RECT_F& Rect,
        _In_ FLOAT Radius,
        _Out_ ID2D1Geometry** Geometry
        ) const;

    HRESULT CreateBitmapFromIcon(
        _In_ HICON Icon,
        _Out_ ID2D1Bitmap** Bitmap
        ) const;

    HRESULT CreateBitmapFromHBitmap(
        _In_ HBITMAP BitmapHandle,
        _Out_ ID2D1Bitmap** Bitmap
        ) const;

    VOID RebuildTextLayouts();

    BOOLEAN CanScrollUp() const;
    BOOLEAN CanScrollDown() const;

    FLOAT GetItemTop(
        _In_ ULONG Index
        ) const;

    VOID EnsureItemVisible(
        _In_ ULONG Index
        );

    VOID SetHoverIndex(
        _In_ ULONG Index
        );

    VOID SelectFirstItem();

    VOID ActivateHoverItem();

    static PWSTR FindShortcutDelimiter(
        _In_ PWSTR Text
        );

    static WCHAR GetItemMnemonic(
        _In_ PPH_EMENU_ITEM Item
        );

    HRESULT OpenSubMenu(
        _In_ BOOLEAN SelectFirst
        );

    VOID CloseSubMenuChain() const;
    VOID DestroySubMenuChain();

    VOID HandleMouseMove(
        _In_ HWND WindowHandle,
        _In_ POINT pt
        );

    static LRESULT OnNcCreate(
        _In_ HWND WindowHandle,
        _In_ CREATESTRUCT* CreateStruct
        );

    LRESULT OnCreate(
        _In_ HWND WindowHandle
        ) const;

    VOID OnDestroy(
        _In_ HWND WindowHandle
        );

    VOID OnPaint(
        _In_ HWND WindowHandle
        );

    static BOOLEAN OnSetCursor(
        _In_ HWND WindowHandle,
        _In_ HWND CursorWindowHandle,
        _In_ ULONG HitTest,
        _In_ ULONG WindowMessage
        );

    VOID OnMouseWheel(
        _In_ HWND WindowHandle,
        _In_ SHORT WheelDelta
        );

    VOID OnMouseMove(
        _In_ HWND WindowHandle,
        _In_ LONG CursorX,
        _In_ LONG CursorY
        );

    VOID OnMouseLeave(
        _In_ HWND WindowHandle
        );

    VOID OnTimer(
        _In_ HWND WindowHandle,
        _In_ ULONG TimerId
        );

    VOID OnLButtonUp(
        _In_ HWND WindowHandle,
        _In_ LONG CursorX,
        _In_ LONG CursorY
        );

    VOID OnKeyDown(
        _In_ HWND WindowHandle,
        _In_ ULONG VirtualKey
        );

    VOID OnSysKeyDown(
        _In_ HWND WindowHandle,
        _In_ ULONG VirtualKey,
        _In_ BOOLEAN Repeat
        );

    BOOLEAN OnChar(
        _In_ HWND WindowHandle,
        _In_ WCHAR Character
        );

    VOID OnActivateApp(
        _In_ HWND WindowHandle,
        _In_ BOOLEAN Active
        );

    LRESULT OnActivate(
        _In_ HWND WindowHandle,
        _In_ ULONG Type,
        _In_ HWND OtherWindow
        );

    VOID OnCancelMode(
        _In_ HWND WindowHandle
        );

    VOID OnUpdateUiState(
        _In_ HWND WindowHandle,
        _In_ USHORT Action,
        _In_ USHORT UiStateFlags
        );

    static LRESULT CALLBACK MouseHookCallback(
        _In_ INT nCode,
        _In_ WPARAM wParam,
        _In_ LPARAM lParam
        );

    static PVOID GetDynamicProcedure(
        _Inout_ PVOID* CachedProcedure,
        _In_ PCWSTR LibraryName,
        _In_ PCSTR ProcedureName
        );

    static HRESULT DynamicD3D11CreateDevice(
        _In_opt_ IDXGIAdapter* Adapter,
        _In_ D3D_DRIVER_TYPE DriverType,
        _In_ UINT Flags,
        _Out_ ID3D11Device** Device,
        _Out_opt_ D3D_FEATURE_LEVEL* FeatureLevel,
        _Out_opt_ ID3D11DeviceContext** ImmediateContext
        );

    static HRESULT DynamicD3D10CreateDevice1(
        _In_ D3D10_DRIVER_TYPE DriverType,
        _In_ UINT Flags,
        _In_ D3D10_FEATURE_LEVEL1 HardwareLevel,
        _Out_ ID3D10Device1** Device
        );

    static HRESULT DynamicD2D1CreateFactory(
        _In_ D2D1_FACTORY_TYPE FactoryType,
        _In_ REFIID Iid,
        _In_opt_ const D2D1_FACTORY_OPTIONS* FactoryOptions,
        _Out_ void** Factory
        );

    static HRESULT DynamicDWriteCreateFactory(
        _In_ DWRITE_FACTORY_TYPE FactoryType,
        _In_ REFIID Iid,
        _Out_ IUnknown** Factory
        );

    static VOID ResetGlobalResources();

    static VOID ReleaseSharedResources();

    static HRESULT CreateSharedD3DDevice();
    static HRESULT CreateSharedD2DFactory();
    static HRESULT CreateSharedD2DDevice();
    static HRESULT CreateSharedDCompDevice();
    static HRESULT CreateSharedTextAndImagingFactories();
    static HRESULT InitializeSharedResources();
    static HRESULT InitializeGlyphResources();

    static VOID PreloadCompositionLibraries();
    HRESULT PreloadDrawingResources();

    static VOID PostCancelThreadMenus();

    VOID RegisterMenuContext();
    VOID UnregisterMenuContext();

    static BOOL IsWindowInMenuChain(
        _In_opt_ HWND hwnd
        );

    static RTL_ATOM PhRegisterMenuClass();

    // Guards the Shared* objects. Menus can run on any GUI thread, and a
    // device-lost reset on one thread must not race initialization on another.
    inline static PH_QUEUED_LOCK SharedLock = PH_QUEUED_LOCK_INIT;
    inline static ULONG SharedGeneration = 0;
#ifdef PH_EMENU_DX_ENABLE_D3D12
    inline static ID3D12Device* SharedD3D12Device = nullptr;
    inline static ID3D12CommandQueue* SharedD3D12CommandQueue = nullptr;
    inline static ID3D11Device* SharedD3D11Device12 = nullptr;
    inline static ID3D11On12Device* SharedD3D11On12Device = nullptr;
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
    inline static ID3D11Device* SharedD3D11Device = nullptr;
#endif
    inline static ID3D10Device1* SharedD3DDevice = nullptr;
    inline static ID2D1Factory1* SharedD2DFactory = nullptr;
    inline static ID2D1Device* SharedD2DDevice = nullptr;
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    // Windows.UI.Composition objects are bound to the thread (DispatcherQueue) that
    // created them, so each GUI thread gets its own compositor. Sharing one would
    // break every menu once the thread that created it (e.g. process properties) exits.
    struct THREAD_COMPOSITION
    {
        IUnknown* QueueController; // Only set when this code created the thread's queue.
        ICompositor* Compositor;
        ICompositionGraphicsDevice* GraphicsDevice;
        ULONG Generation; // SharedGeneration the graphics device was created from.
        BOOLEAN ComInitialized; // TRUE when this code acquired an STA COM reference on the thread.
    };

    inline static ULONG ThreadCompositionFlsIndex = FLS_OUT_OF_INDEXES;

    static THREAD_COMPOSITION* GetThreadComposition();
    static VOID ReleaseThreadComposition(_In_ THREAD_COMPOSITION* Composition);
    static VOID NTAPI ThreadCompositionFlsCallback(_In_ PVOID Data);
#else
    inline static IDCompositionDevice2* SharedDCompDevice = nullptr;
    inline static IDCompositionDesktopDevice* SharedDesktopDevice = nullptr;
    inline static IDCompositionDevice3* SharedCompositionDevice3 = nullptr;
#endif
    inline static IDWriteFactory* SharedDWriteFactory = nullptr;
    inline static IWICImagingFactory* SharedWicFactory = nullptr;

    inline static PH_QUEUED_LOCK MenuListLock = PH_QUEUED_LOCK_INIT;
    inline static PPH_LIST MenuList = nullptr;

    HWND MenuWindow{};
    HWND OwnerWindow{}; // The window passed to PhShowEMenuDX (not GW_OWNER, which is the top-level ancestor).
    ULONG ThreadId{};
    ULONG ResourceGeneration{};

    PPH_EMENU Menu{};
    const PH_EMENU_DX_METRICS* Metrics{};

    union
    {
        ULONG States{};
        struct
        {
            ULONG ShowKeyboardCues : 1;
            ULONG IsSubMenu : 1;
            ULONG IsDarkMode : 1;
            ULONG IsAcrylic : 1;
            ULONG ExitLoop : 1;
            ULONG ShadowEnabled : 1;
            ULONG AnimationsEnabled : 1;
            ULONG OpenAnimationPending : 1;
            ULONG SubMenuSwitchPending : 1; // the open submenu is closing and HoverItem's submenu replaces it
            ULONG SubMenuSwitching : 1; // the submenu being created replaces a sibling
            ULONG Spare : 22;
        };
    };

    ULONG Flags{};
    ULONG Align{};

    FLOAT Width{};
    FLOAT Height{};
    FLOAT ItemHeight{}; // Metrics rounded to whole device pixels (CalculateLayout)
    FLOAT SeparatorHeight{};
    FLOAT VerticalPadding{};
    FLOAT HairlineWidth{}; // one device pixel or more, in DIPs (CalculateLayout)
    FLOAT MaxTextWidth{};
    FLOAT MaxShortcutWidth{};

    FLOAT Dpi{};
    FLOAT Scale{};
    FLOAT SurfacePadding{}; // DIPs of transparent window area reserved around the menu for the shadow

    PPH_EMENU_ITEM SelectedItem{};
    PPH_EMENU_ITEM HoverItem{};
    LONG HoverIndex{};

    BOOLEAN Registered{};
    BOOLEAN HoverUpArrow{};
    BOOLEAN HoverDownArrow{};

#ifdef PH_EMENU_DX_ENABLE_D3D12
    ID3D12Device* D3D12Device{};
    ID3D12CommandQueue* D3D12CommandQueue{};
    ID3D12CommandAllocator* D3D12CommandAllocator{};
    ID3D12GraphicsCommandList* D3D12CommandList{};
    ID3D12Fence* D3D12Fence{};
    HANDLE D3D12FenceEvent{};
    UINT64 D3D12FenceValue{};
    ID3D11Device* D3DDevice{};
    ID3D11On12Device* D3D11On12Device{};
    ID3D11DeviceContext* D3D11DeviceContext{};
#else
    IUnknown* D3DDevice{};
#endif
    ID2D1Factory1* D2DFactory{};
    ID2D1Device* D2DDevice{};
    ID2D1DeviceContext* D2DDeviceContext{};
    ID2D1Bitmap1* MenuBitmap{}; // fixed-origin menu image, copied to the composition surface
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    IDXGISwapChain1* SwapChain{};
#endif
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ICompositor* Compositor{};
    ICompositionGraphicsDevice* CompositionGraphicsDevice{};
    IDesktopWindowTarget* CompositionTarget{};
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    ICompositionSurface* CompositionSurface{};
#else
    ICompositionDrawingSurface* CompositionSurface{};
#endif
    IContainerVisual* RootVisual{};
    ISpriteVisual* MenuVisual{};
#ifdef PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH
    ICompositionBrush* BackdropBrush{};
    ISpriteVisual* BackdropVisual{};
    ISpriteVisual* BackdropCornerVisual{};
#endif
#ifdef PH_EMENU_DX_ENABLE_DROPSHADOW
    ISpriteVisual* ShadowVisual{};
    ICompositionDrawingSurface* ShadowSurface{};
#endif
#else
    IDCompositionDevice2* DCompDevice{};
    IDCompositionTarget* DCompTarget{};
    IDCompositionSurface* DCompSurface{};
    IDCompositionVisual2* RootVisual{};
    IDCompositionVisual2* MenuVisual{};
    IDCompositionVisual2* HostVisual{};
    IDCompositionVisual3* HostVisual3{};
    IDCompositionScaleTransform* HostScaleTransform{};
    IDCompositionVisual2* ShadowVisual{};
    IDCompositionSurface* ShadowSurface{};
    IDCompositionDesktopDevice* DesktopDevice{};
    IDCompositionDevice3* CompositionDevice3{};
#endif
    IDWriteFactory* DWriteFactory{};
    IDWriteTextFormat* TextFormat{};
    IDWriteTextFormat* ShortcutFormat{};

    ID2D1Geometry* ClipGeometry{};
    ID2D1Geometry* BorderGeometry{};

    ID2D1SolidColorBrush* BackgroundBrush{};
    ID2D1SolidColorBrush* TextBrush{};
    ID2D1SolidColorBrush* ShortcutBrush{};
    ID2D1SolidColorBrush* HoverBrush{};
    ID2D1SolidColorBrush* BorderBrush{};
    ID2D1SolidColorBrush* SeparatorBrush{};

    IDWriteTextLayout** TextLayouts{};
    IDWriteTextLayout** ShortcutLayouts{};
    DWRITE_TEXT_METRICS* TextMetrics{};
    DWRITE_TEXT_METRICS* ShortcutMetrics{};
    ID2D1Bitmap** ItemBitmaps{};
    BOOLEAN* ItemBitmapFailed{};
    IWICImagingFactory* WicFactory{};

    PH_EMENU_DX_FLAT_SIDE FlatSide{};

    // Cached layouts to avoid repeated DWrite allocations during rendering.
    ULONG LayoutCount{}; // Number of entries in each cached array

    ULONG MenuShowDelay{};

    HHOOK MouseHookHandle{};

    // Scrolling members
    FLOAT ScrollOffset{}; // Current vertical scroll offset
    FLOAT ScrollViewTotalHeight{}; // Total height of all menu items, including hidden ones
    FLOAT ScrollViewVisibleHeight{}; // The maximum height the menu can occupy on screen

#if defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH)
    PH_EMENU_DX_BACKDROP_TYPE BackdropType{};
    FLOAT BackdropBlurAmount{ 30.0f };
#endif

    PH_EMENU_DX* SubMenuContext{};
    PH_EMENU_DX* ParentContext{};
};

#define PH_EMENU_DX_CLASSNAME L"PhEMenuDX"
#define PH_EMENU_DX_MIN_HEIGHT 20.0f

// DirectComposition shadow (DIPs). The effect's standard deviation is BLUR_RADIUS / 3,
// so the Gaussian is effectively zero at BLUR_RADIUS from the menu edge. PADDING must
// cover BLUR_RADIUS + OFFSET_Y + SPREAD so the shadow is never clipped by the window bounds.
#define PH_EMENU_DX_DC_SHADOW_BLUR_RADIUS 18.0f
#define PH_EMENU_DX_DC_SHADOW_OPACITY 0.28f
#define PH_EMENU_DX_DC_SHADOW_OPACITY_DARK 0.55f
#define PH_EMENU_DX_DC_SHADOW_OFFSET_Y 4.0f
#define PH_EMENU_DX_DC_SHADOW_SPREAD 0.0f
#define PH_EMENU_DX_DC_SHADOW_PADDING 24.0f

#if PH_EMENU_DX_ENABLE_ANIMATIONS && !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
#define PH_EMENU_DX_OPEN_SCALE_FROM 0.98f
#define PH_EMENU_DX_OPEN_SCALE_DURATION 0.167
#define PH_EMENU_DX_OPEN_FADE_DURATION 0.083
#define PH_EMENU_DX_CLOSE_FADE_DURATION 0.083
#define PH_EMENU_DX_EASE_DECELERATE_X1 0.1
#define PH_EMENU_DX_EASE_DECELERATE_Y1 0.9
#define PH_EMENU_DX_EASE_DECELERATE_X2 0.2
#define PH_EMENU_DX_EASE_DECELERATE_Y2 1.0
#define PH_EMENU_DX_EASE_SEGMENTS 8
#endif

// Menu glyph bitmaps: the Fluent icon font (Windows 11) or MDL2 assets (Windows 10)
// for monochrome glyphs, and the emoji font for color glyphs.
#define PH_EMENU_DX_GLYPH_FONT_NAME L"Segoe Fluent Icons"
#define PH_EMENU_DX_GLYPH_FONT_NAME_LEGACY L"Segoe MDL2 Assets"
#define PH_EMENU_DX_GLYPH_EMOJI_FONT_NAME L"Segoe UI Emoji"

#define PH_EMENU_DX_COLOR_FROM_RGB(Color, Alpha) D2D1::ColorF(GetRValue(Color) / 255.0f, GetGValue(Color) / 255.0f, GetBValue(Color) / 255.0f, (Alpha))

// The dark menu follows the window theme palette so it matches the themed TrackPopupMenu menus.
#define PH_EMENU_DX_DARK_BACKGROUND PH_EMENU_DX_COLOR_FROM_RGB(PhThemeWindowBackgroundColor, 1.0f)
#define PH_EMENU_DX_LIGHT_BACKGROUND D2D1::ColorF(0.98f, 0.98f, 0.98f, 1.0f)

#define PH_EMENU_DX_TEXT_BRUSH_OPACITY 1.0f
#define PH_EMENU_DX_SHORTCUT_BRUSH_OPACITY 1.0f
#define PH_EMENU_DX_HOVER_LIGHT_OPACITY 0.15f
#define PH_EMENU_DX_BORDER_DARK_OPACITY 0.12f
#define PH_EMENU_DX_BORDER_LIGHT_OPACITY 0.08f
#define PH_EMENU_DX_SEPARATOR_DARK_OPACITY 0.15f
#define PH_EMENU_DX_SEPARATOR_LIGHT_OPACITY 0.15f

#define PH_EMENU_DX_TEXT_COLOR_DARK D2D1::ColorF(D2D1::ColorF::White, PH_EMENU_DX_TEXT_BRUSH_OPACITY)
#define PH_EMENU_DX_TEXT_COLOR_LIGHT D2D1::ColorF(D2D1::ColorF::Black, PH_EMENU_DX_TEXT_BRUSH_OPACITY)
#define PH_EMENU_DX_SHORTCUT_COLOR_DARK D2D1::ColorF(D2D1::ColorF::Gray, PH_EMENU_DX_SHORTCUT_BRUSH_OPACITY)
#define PH_EMENU_DX_SHORTCUT_COLOR_LIGHT D2D1::ColorF(D2D1::ColorF::DimGray, PH_EMENU_DX_SHORTCUT_BRUSH_OPACITY)
#define PH_EMENU_DX_HOVER_COLOR_DARK PH_EMENU_DX_COLOR_FROM_RGB(PhThemeWindowHighlightColor, PH_EMENU_DX_FULL_OPACITY)
#define PH_EMENU_DX_HOVER_COLOR_LIGHT D2D1::ColorF(D2D1::ColorF::Black, PH_EMENU_DX_HOVER_LIGHT_OPACITY)
#define PH_EMENU_DX_BORDER_COLOR_DARK D2D1::ColorF(D2D1::ColorF::White, PH_EMENU_DX_BORDER_DARK_OPACITY)
#define PH_EMENU_DX_BORDER_COLOR_LIGHT D2D1::ColorF(D2D1::ColorF::Black, PH_EMENU_DX_BORDER_LIGHT_OPACITY)
#define PH_EMENU_DX_SEPARATOR_COLOR_DARK D2D1::ColorF(D2D1::ColorF::White, PH_EMENU_DX_SEPARATOR_DARK_OPACITY)
#define PH_EMENU_DX_SEPARATOR_COLOR_LIGHT D2D1::ColorF(D2D1::ColorF::Black, PH_EMENU_DX_SEPARATOR_LIGHT_OPACITY)

#define PH_EMENU_DX_CHECK_LINE_WIDTH 1.5f
#define PH_EMENU_DX_RADIO_DOT_RADIUS 3.0f
#define PH_EMENU_DX_ARROW_SIZE 4.0f // check mark
#define PH_EMENU_DX_CHEVRON_SIZE 3.5f // submenu arrow half height
#define PH_EMENU_DX_SCROLL_ARROW_PADDING 8.0f
#define PH_WINDOW_TIMER_SCROLL 2

#define PH_EMENU_DX_DEFAULT_MENU_SHOW_DELAY 400
#define PH_EMENU_DX_DPI_BASE 96.0f

#define PH_EMENU_DX_DISABLED_ICON_OPACITY 0.5f
#define PH_EMENU_DX_ICON_CHECK_MARGIN 2.0f
#define PH_EMENU_DX_SUBMENU_MAX_HEIGHT_PERCENT 0.7f
#define PH_EMENU_DX_ROOT_MAX_HEIGHT_PERCENT 0.8f
#define PH_EMENU_DX_FONT_NAME L"Segoe UI"
#define PH_EMENU_DX_SCROLL_TIMER_INTERVAL 50
#define PH_EMENU_DX_MAX_TEXT_WIDTH 1000.0f

#define PH_EMENU_DX_INITIAL_LIST_SIZE 2
#define PH_EMENU_DX_SCROLL_ARROW_SIZE 6.0f
#define PH_EMENU_DX_ARROW_SIZE_FACTOR 1.5f
#define PH_EMENU_DX_HALF_FACTOR 2.0f

#define PH_EMENU_DX_COLOR_TRANSPARENT D2D1::ColorF(0.0f, 0.0f, 0.0f, 0.0f)
#define PH_EMENU_DX_LOCALE_NAME L"en-us"
#define PH_EMENU_DX_SCROLL_STEP 3
#define PH_EMENU_DX_SCROLL_SPEED_DIVISOR 2.0f
#define PH_EMENU_DX_SUBMENU_X_OFFSET 4.0f
#define PH_EMENU_DX_ALPHA_THRESHOLD 0.001f
#define PH_EMENU_DX_ACRYLIC_TINT_ALPHA_DARK 0.55f
#define PH_EMENU_DX_ACRYLIC_TINT_ALPHA_LIGHT 0.65f
#define PH_EMENU_DX_OPAQUE_ALPHA_LEVEL 1.0f
#define PH_EMENU_DX_FULL_OPACITY 1.0f
#define PH_EMENU_DX_MAX_GLYPH_SIZE 4096

// Both sets are measured from the Windows 11 menus at 100% and 150%; the classic
// menu rounds in pixels, so the compact offsets match 150% exactly and 100% within 1 px.
constexpr PH_EMENU_DX_METRICS PhEMenuDxDefaultMetrics =
{
    .ItemHeight = 32.0f,  // ItemHeight
    .SeparatorHeight = 9.0f,   // SeparatorHeight
    .SeparatorWidth = 1.0f,   // SeparatorWidth
    .SeparatorInset = 4.0f,   // SeparatorInset
    .VerticalPadding = 4.0f,   // VerticalPadding
    .MinWidth = 268.0f, // MinWidth
    .IconLeft = 15.0f,  // IconLeft
    .IconSize = 16.0f,  // IconSize
    .TextLeft = 43.0f,  // TextLeft
    .TextShortcutGap = 32.0f,  // TextShortcutGap
    .ShortcutRightMargin = 16.0f,  // ShortcutRightMargin
    .ArrowRightMargin = 21.5f,  // ArrowRightMargin
    .ArrowTipMargin = 18.0f,  // ArrowTipMargin
    .RoundedCorner = 8.0f,   // RoundedCorner
    .HoverMargin = 4.0f,   // HoverMargin
    .HoverCorner = 4.0f,   // HoverCorner
    .TextFontSize = 14.0f,  // TextFontSize
    .ShortcutFontSize = 12.0f,  // ShortcutFontSize
    .ShortcutColorIsText = FALSE,  // ShortcutColorIsText
};

// The classic menu sizes itself to its content, so there is no minimum width, and
// shortcuts are right-aligned left of the submenu arrows in the label font and color.
constexpr PH_EMENU_DX_METRICS PhEMenuDxCompactMetrics =
{
    .ItemHeight = 22.0f,  // ItemHeight
    .SeparatorHeight = 7.0f,   // SeparatorHeight
    .SeparatorWidth = 1.0f,   // SeparatorWidth
    .SeparatorInset = 4.0f,   // SeparatorInset
    .VerticalPadding = 4.5f,   // VerticalPadding (equals HoverMargin so the highlight inset is even on all sides)
    .MinWidth = 0.0f,   // MinWidth
    .IconLeft = 10.0f,  // IconLeft
    .IconSize = 16.0f,  // IconSize
    .TextLeft = 36.0f,  // TextLeft
    .TextShortcutGap = 14.0f,  // TextShortcutGap
    .ShortcutRightMargin = 24.0f,  // ShortcutRightMargin
    .ArrowRightMargin = 18.5f,  // ArrowRightMargin
    .ArrowTipMargin = 15.0f,  // ArrowTipMargin
    .RoundedCorner = 8.0f,   // RoundedCorner
    .HoverMargin = 4.5f,   // HoverMargin
    .HoverCorner = 4.0f,   // HoverCorner
    .TextFontSize = 12.0f,  // TextFontSize (Segoe UI 9 pt)
    .ShortcutFontSize = 12.0f,  // ShortcutFontSize
    .ShortcutColorIsText = TRUE,   // ShortcutColorIsText
};

/**
 * Displays a menu using the DirectComposition menu renderer.
 *
 * \param Menu The menu.
 * \param WindowHandle A handle to the owner window.
 * \param Flags PH_EMENU_SHOW_* flags.
 * \param Align PH_ALIGN_* flags.
 * \param X The x-coordinate of the menu.
 * \param Y The y-coordinate of the menu.
 * \param DarkMode TRUE to draw the menu with the dark theme, otherwise FALSE.
 * \param SelectedItem A variable which receives the selected item, or NULL if no item was selected.
 * \return TRUE if the menu was displayed by this renderer, or FALSE if the caller should fall back to the native menu.
 * \remarks This function requires Windows 11 or later.
 */
BOOLEAN PhShowEMenuDX(
    _In_ PPH_EMENU Menu,
    _In_ HWND WindowHandle,
    _In_ ULONG Flags,
    _In_ ULONG Align,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ BOOLEAN DarkMode,
    _Out_ PPH_EMENU_ITEM* SelectedItem
    )
{
    *SelectedItem = nullptr;

    // The user can opt out and use the native menus.
    if (!PhEnableEMenuDx)
        return FALSE;

    // Before Windows 11, use the native menus so menu text is drawn by GDI.
    if (WindowsVersion < WINDOWS_11)
        return FALSE;

    // The composition tree is only displayed by DWM, which isn't running in Windows PE.
    if (!PhIsDesktopCompositionEnabled())
        return FALSE;

    // Let PhShowEMenu fall back to TrackPopupMenu for menus this renderer can't
    // reproduce (columns, right-to-left order, menu bars) and for empty menus.
    if (!PH_EMENU_DX::IsMenuSupported(Menu))
        return FALSE;

    return PH_EMENU_DX::ShowInternal(Menu, WindowHandle, Flags, Align, X, Y, DarkMode, nullptr, SelectedItem);
}

/**
 * Retrieves the height of a menu item drawn by the DirectComposition menu renderer.
 *
 * \return The item height, in pixels at 96 DPI.
 */
LONG NTAPI PhGetEMenuDxItemHeight(
    VOID
    )
{
    const PH_EMENU_DX_METRICS* metrics;

    if (PhEnableEMenuDxCompact)
        metrics = &PhEMenuDxCompactMetrics;
    else
        metrics = &PhEMenuDxDefaultMetrics;

    return static_cast<LONG>(metrics->ItemHeight);
}

/**
 * Closes the menus displayed by the DirectComposition menu renderer on the current thread.
 */
VOID PhCancelEMenuDX(
    VOID
    )
{
    PH_EMENU_DX::CancelThreadMenus();
}

LRESULT CALLBACK PH_EMENU_DX::WindowProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    const PPH_EMENU_DX context = static_cast<PPH_EMENU_DX>(PhGetWindowContextEx(WindowHandle));

    if (std::cmp_equal(WindowMessage, WM_NCCREATE))
    {
        return OnNcCreate(WindowHandle, reinterpret_cast<CREATESTRUCT*>(lParam));
    }

    if (!context)
        return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);

    switch (WindowMessage)
    {
    case WM_CREATE:
        return context->OnCreate(WindowHandle);
    case WM_PAINT:
        context->OnPaint(WindowHandle);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_DESTROY:
        context->OnDestroy(WindowHandle);
        break;
    case WM_NCDESTROY:
        {
            context->MenuWindow = nullptr;
            PhRemoveWindowContextEx(WindowHandle);
        }
        break;
    case WM_MOUSEACTIVATE:
        return MA_NOACTIVATE;
    case WM_SETCURSOR:
        {
            if (context->OnSetCursor(WindowHandle, reinterpret_cast<HWND>(wParam), LOWORD(lParam), HIWORD(lParam)))
                return TRUE;
        }
        break;
    case WM_NCHITTEST:
        {
            // The shadow padding is visually empty; let input fall through it.
            RECT windowRect;
            POINT point = {.x = GET_X_LPARAM(lParam), .y = GET_Y_LPARAM(lParam)};
            const LONG paddingPixels = context->GetSurfacePaddingPixels();

            if (paddingPixels && GetWindowRect(WindowHandle, &windowRect))
            {
                windowRect.left += paddingPixels;
                windowRect.top += paddingPixels;
                windowRect.right -= paddingPixels;
                windowRect.bottom -= paddingPixels;

                if (!PhPtInRect(&windowRect, &point))
                    return HTTRANSPARENT;
            }
        }
        return HTCLIENT;
    case WM_MOUSEWHEEL:
        context->OnMouseWheel(WindowHandle, GET_WHEEL_DELTA_WPARAM(wParam));
        break;
    case WM_MOUSEMOVE:
        context->OnMouseMove(WindowHandle, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        break;
    case WM_MOUSELEAVE:
        context->OnMouseLeave(WindowHandle);
        break;
    case WM_TIMER:
        context->OnTimer(WindowHandle, static_cast<ULONG>(wParam));
        break;
    case WM_LBUTTONUP:
        context->OnLButtonUp(WindowHandle, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
        break;
    case WM_RBUTTONUP:
        {
            // PH_EMENU_SHOW_LEFTRIGHT (TPM_RIGHTBUTTON): either button selects.
            if (FlagOn(context->Flags, PH_EMENU_SHOW_LEFTRIGHT))
            {
                context->OnLButtonUp(WindowHandle, GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam));
            }
        }
        break;
    case WM_KEYDOWN:
        context->OnKeyDown(WindowHandle, static_cast<ULONG>(wParam));
        break;
    case WM_SYSKEYDOWN:
        context->OnSysKeyDown(WindowHandle, static_cast<ULONG>(wParam), !!(lParam & 0x40000000));
        break;
    case WM_CHAR:
    case WM_SYSCHAR:
        {
            if (context->OnChar(WindowHandle, static_cast<WCHAR>(wParam)))
                return 0;
        }
        break;
    case WM_ACTIVATEAPP:
        context->OnActivateApp(WindowHandle, !!wParam);
        break;
    case WM_ACTIVATE:
        return context->OnActivate(WindowHandle, static_cast<ULONG>(wParam), reinterpret_cast<HWND>(lParam));
    case WM_CANCELMODE:
        context->OnCancelMode(WindowHandle);
        break;
    case WM_UPDATEUISTATE:
    case WM_CHANGEUISTATE:
        context->OnUpdateUiState(WindowHandle, LOWORD(wParam), HIWORD(wParam));
        break;
    }

    return DefWindowProc(WindowHandle, WindowMessage, wParam, lParam);
}

PH_EMENU_DX::PH_EMENU_DX(
    _In_ PPH_EMENU MenuItems,
    _In_ ULONG MenuFlags,
    _In_ ULONG MenuAlignment,
    _In_ BOOLEAN DarkMode,
    _In_opt_ PPH_EMENU_DX ParentMenu
    )
{
    this->Menu = MenuItems;
    this->Flags = MenuFlags;
    this->Align = MenuAlignment;
    this->IsDarkMode = DarkMode;
    this->HoverIndex = -1;
    this->ParentContext = ParentMenu;
    this->IsSubMenu = ParentMenu != nullptr;

#if defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH)
    if (ParentMenu)
    {
        this->BackdropType = ParentMenu->BackdropType;
        this->BackdropBlurAmount = ParentMenu->BackdropBlurAmount;
    }
    else if (PhEnableThemeAcrylicSupport && std::cmp_greater_equal(WindowsVersion, WINDOWS_10_RS2))
    {
        this->BackdropType = PhEMenuDxBackdropType;
        this->BackdropBlurAmount = PhEMenuDxBackdropBlurAmount;
    }

    this->IsAcrylic = this->BackdropType != PhEMenuDxBackdropNone;
#endif

    // Submenus keep the metrics of their root so a chain never mixes the two sizes.
    if (ParentMenu)
        this->Metrics = ParentMenu->Metrics;
    else
        this->Metrics = PhEnableEMenuDxCompact ? &PhEMenuDxCompactMetrics : &PhEMenuDxDefaultMetrics;
}

PH_EMENU_DX::~PH_EMENU_DX()
{
    this->AfterLeavingMessageLoop();
}

BOOLEAN PH_EMENU_DX::Run(
    _In_ HWND WindowOwner,
    _In_ LONG X,
    _In_ LONG Y,
    _Out_ PPH_EMENU_ITEM* Selection
    )
{
    BOOLEAN result = FALSE;

    if (Selection)
        *Selection = nullptr;

    if (HR_SUCCESS(this->BeforeEnteringMessageLoop(WindowOwner, X, Y)))
    {
        result = this->EnterMessageLoop();

        if (result && Selection)
        {
            *Selection = this->SelectedItem;
        }
    }

    this->AfterLeavingMessageLoop();
    return result;
}

HRESULT PH_EMENU_DX::BeforeEnteringMessageLoop(
    _In_ HWND WindowOwner,
    _In_ LONG X,
    _In_ LONG Y
    )
{
    // Determine DPI and scaling factors for the target monitor
    {
        RECT windowRect = { .left = X, .top = Y, .right = X + 1, .bottom = Y + 1 };

        this->Dpi = static_cast<FLOAT>(PhGetMonitorDpi(nullptr, &windowRect));

        if (this->Dpi == 0.0f)
        {
            this->Dpi = PH_EMENU_DX_DPI_BASE;
        }

        this->Scale = this->Dpi / PH_EMENU_DX_DPI_BASE;
    }

    // Calculate maximum visible height (in DIPs) from the work area of the target monitor
    {
        const POINT point = { .x = X, .y = Y };
        MONITORINFO monitorInfo = { .cbSize = sizeof(MONITORINFO) };

        if (GetMonitorInfo(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &monitorInfo))
        {
            const FLOAT screenHeight = static_cast<FLOAT>(monitorInfo.rcWork.bottom - monitorInfo.rcWork.top) / this->Scale;

            this->ScrollViewVisibleHeight = screenHeight * (this->IsSubMenu ? PH_EMENU_DX_SUBMENU_MAX_HEIGHT_PERCENT : PH_EMENU_DX_ROOT_MAX_HEIGHT_PERCENT);
            this->ScrollViewVisibleHeight = std::max(this->ScrollViewVisibleHeight, PH_EMENU_DX_MIN_HEIGHT);
        }
    }

    // Load user preferences for keyboard cues and menu delay
    {
        BOOL keyboardCues = TRUE;

        if (PhGetSystemParametersInfo(SPI_GETKEYBOARDCUES, 0, &keyboardCues, 0))
            this->ShowKeyboardCues = keyboardCues || PhGetKeyState(VK_MENU);
        else
            this->ShowKeyboardCues = !!PhGetKeyState(VK_MENU);
    }

    {
        ULONG menuVisibleDelay = 0;

        if (PhGetSystemParametersInfo(SPI_GETMENUSHOWDELAY, 0, &menuVisibleDelay, 0))
            this->MenuShowDelay = menuVisibleDelay;
        else
            this->MenuShowDelay = PH_EMENU_DX_DEFAULT_MENU_SHOW_DELAY;
    }

    this->InitializeShadow();

    // Initialize DirectWrite formats and calculate final layout/position
    HRESULT status = this->InitializeTextFormats();

    if (HR_FAILED(status))
        return status;

    this->CalculateLayout();
    this->CalculatePosition(X, Y, &X, &Y);

    if (FlagOn(this->Flags, PH_EMENU_SHOW_SELECT_FIRST))
        this->SelectFirstItem();

    this->OwnerWindow = WindowOwner;

    status = this->CreateMainWindow(WindowOwner, X, Y);

    if (HR_FAILED(status))
        return status;

    status = this->CreateResources();

    if (HR_FAILED(status))
        return status;

    status = this->InitializeBrushes();

    if (HR_FAILED(status))
        return status;

    status = this->DrawDCompMenuSurface();

    if (HR_FAILED(status))
        return status;

    status = this->CommitDCompDevice();

    if (HR_FAILED(status))
        return status;

    status = this->ShowMainWindow();

    return status;
}

BOOLEAN PH_EMENU_DX::EnterMessageLoop() const
{
    // Enter the modal message loop for the menu
    while (!this->ExitLoop)
    {
        MSG msg;

        if (!PeekMessage(&msg, nullptr, 0, 0, PM_NOREMOVE))
        {
            if (!this->ExitLoop && !WaitMessage())
                return FALSE;

            continue;
        }

        if (this->ExitLoop)
            break;

        const bool outsideClick =
            (std::cmp_equal(msg.message, WM_LBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_RBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_MBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_XBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_NCLBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_NCRBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_NCMBUTTONDOWN) ||
             std::cmp_equal(msg.message, WM_NCXBUTTONDOWN)) &&
            !IsWindowInMenuChain(msg.hwnd);

        // Let menu filters consume the click first. Otherwise leave it queued so
        // the owner can finish deactivating the menu before the click is delivered.
        if (outsideClick && !CallMsgFilter(&msg, MSGF_MENU))
        {
            CancelThreadMenus();
            break;
        }

        const BOOL result = GetMessage(&msg, nullptr, 0, 0);
        if (std::cmp_equal(result, -1))
            return FALSE;

        if (std::cmp_greater(result, 0))
        {
            // Route keyboard messages specifically to the menu window
            if (std::cmp_greater_equal(msg.message, WM_KEYFIRST) && std::cmp_less_equal(msg.message, WM_KEYLAST))
            {
                msg.hwnd = this->MenuWindow;
            }
            else if (std::cmp_equal(msg.message, WM_MOUSEWHEEL))
            {
                // The menu never has focus, so wheel input is delivered to the owner.
                // Send it to the menu under the cursor, or the innermost menu.
                const POINT point = {.x = GET_X_LPARAM(msg.lParam), .y = GET_Y_LPARAM(msg.lParam)};
                const HWND pointWindowHandle = WindowFromPoint(point);

                if (IsWindowInMenuChain(pointWindowHandle))
                    msg.hwnd = pointWindowHandle;
                else
                    msg.hwnd = this->MenuWindow;
            }

            if (!outsideClick && !CallMsgFilter(&msg, MSGF_MENU))
            {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
            }
        }
        else
        {
            PostQuitMessage(static_cast<LONG>(msg.wParam));
            break;
        }
    }

    return TRUE;
}

VOID PH_EMENU_DX::AfterLeavingMessageLoop()
{
    if (this->MouseHookHandle)
    {
        UnhookWindowsHookEx(this->MouseHookHandle);
        this->MouseHookHandle = nullptr;
    }

    this->DestroySubMenuChain();
    this->DestroyMainWindow();

    if (this->ParentContext && this->ParentContext->SubMenuContext == this)
    {
        this->ParentContext->SubMenuContext = nullptr;
    }

    if (this->Registered)
    {
        this->UnregisterMenuContext();
        this->Registered = FALSE;
    }

    this->ReleaseCachedLayouts();
    this->ReleaseResources();
}

HRESULT PH_EMENU_DX::CreateMainWindow(
    _In_ HWND WindowOwner,
    _In_ LONG X,
    _In_ LONG Y
    )
{
    const RTL_ATOM windowAtom = PhRegisterMenuClass();

    if (std::cmp_equal(windowAtom, RTL_ATOM_INVALID_ATOM))
        return E_FAIL;

    // Create the menu window
    {
        const LONG paddingPixels = this->GetSurfacePaddingPixels();
        const LONG windowWidth = this->GetBodyWidthPixels() + paddingPixels * 2;
        const LONG windowHeight = this->GetBodyHeightPixels() + paddingPixels * 2;

        this->MenuWindow = PhCreateWindowEx(
            MAKEINTATOM(windowAtom),
            nullptr,
#ifndef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
            // The shadow padding is transparent; a frame would be drawn around it.
            this->ShadowEnabled ? WS_POPUP : (WS_POPUP | WS_BORDER),
#else
            WS_POPUP,
#endif
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_NOREDIRECTIONBITMAP,
            X,
            Y,
            windowWidth,
            windowHeight,
            WindowOwner,
            nullptr,
            NtCurrentImageBase(),
            this
            );
    }

    if (!this->MenuWindow)
        return E_FAIL;

    this->RegisterMenuContext();
    this->Registered = TRUE;
    return S_OK;
}

HRESULT PH_EMENU_DX::ShowMainWindow()
{
    if (!this->MenuWindow)
        return E_UNEXPECTED;

    if (this->ParentContext)
    {
        this->ParentContext->SubMenuContext = this;
    }

    if (!this->IsSubMenu)
    {
        this->MouseHookHandle = SetWindowsHookEx(WH_MOUSE_LL, MouseHookCallback, nullptr, 0);
    }

#ifndef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    // Make sure the committed tree (menu and shadow) reached the compositor before
    // the window is mapped, so the first frame on screen already has the shadow.
    if (this->DCompDevice)
        this->DCompDevice->WaitForCommitCompletion();
#endif

    ShowWindow(this->MenuWindow, SW_SHOWNOACTIVATE);
    PhUpdateWindow(this->MenuWindow);

    // The tree was committed fully transparent; start the entrance only once the
    // window is visible so no animation frames are spent on an unmapped window.
    this->StartOpenAnimation();
    return S_OK;
}

VOID PH_EMENU_DX::DestroyMainWindow()
{
    if (this->MenuWindow)
    {
        this->PlayCloseAnimation();

        ShowWindow(this->MenuWindow, SW_HIDE);

        DestroyWindow(this->MenuWindow);
        this->MenuWindow = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateD3DDevice()
{
    HRESULT status = E_FAIL;

#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (HR_FAILED(status) && SharedD3D12Device && SharedD3D12CommandQueue && SharedD3D11Device12 && SharedD3D11On12Device)
    {
        this->D3D12Device = SharedD3D12Device;
        this->D3D12Device->AddRef();
        this->D3D12CommandQueue = SharedD3D12CommandQueue;
        this->D3D12CommandQueue->AddRef();
        this->D3DDevice = SharedD3D11Device12;
        this->D3DDevice->AddRef();
        this->D3D11On12Device = SharedD3D11On12Device;
        this->D3D11On12Device->AddRef();

        ((ID3D11Device*)this->D3DDevice)->GetImmediateContext(&this->D3D11DeviceContext);

        status = this->D3D12Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&this->D3D12CommandAllocator));

        if (HR_FAILED(status))
            goto D3D12Exit;

        status = this->D3D12Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, this->D3D12CommandAllocator, nullptr, IID_PPV_ARGS(&this->D3D12CommandList));

        if (HR_FAILED(status))
            goto D3D12Exit;

        status = this->D3D12CommandList->Close();

        if (HR_FAILED(status))
            goto D3D12Exit;

        status = this->D3D12Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&this->D3D12Fence));

        if (HR_FAILED(status))
            goto D3D12Exit;

        {
            this->D3D12FenceValue = 1;
            NTSTATUS eventStatus = PhCreateEvent(&this->D3D12FenceEvent, EVENT_ALL_ACCESS, SynchronizationEvent, FALSE);
            if (!NT_SUCCESS(eventStatus))
            {
                status = HRESULT_FROM_WIN32(RtlNtStatusToDosError(eventStatus));
            }
        }

    D3D12Exit:
        if (HR_FAILED(status))
        {
            this->DestroyD3DDevice();
        }
    }
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
    if (HR_FAILED(status) && SharedD3D11Device)
    {
        this->D3DDevice = SharedD3D11Device;
        this->D3DDevice->AddRef();
        status = S_OK;
    }
#endif
    if (HR_FAILED(status) && SharedD3DDevice)
    {
        status = SharedD3DDevice->QueryInterface(IID_PPV_ARGS(&this->D3DDevice));
        if (HR_SUCCESS(status))
            status = S_OK;
    }

    return status;
}

VOID PH_EMENU_DX::DestroyD3DDevice()
{
#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (this->D3D12FenceEvent)
    {
        NtClose(this->D3D12FenceEvent);
        this->D3D12FenceEvent = nullptr;
    }
    if (this->D3D12Fence)
    {
        this->D3D12Fence->Release();
        this->D3D12Fence = nullptr;
    }
    if (this->D3D12CommandList)
    {
        this->D3D12CommandList->Release();
        this->D3D12CommandList = nullptr;
    }
    if (this->D3D12CommandAllocator)
    {
        this->D3D12CommandAllocator->Release();
        this->D3D12CommandAllocator = nullptr;
    }
    if (this->D3D12CommandQueue)
    {
        this->D3D12CommandQueue->Release();
        this->D3D12CommandQueue = nullptr;
    }
    if (this->D3D11DeviceContext)
    {
        this->D3D11DeviceContext->Release();
        this->D3D11DeviceContext = nullptr;
    }
    if (this->D3D11On12Device)
    {
        this->D3D11On12Device->Release();
        this->D3D11On12Device = nullptr;
    }
    if (this->D3DDevice)
    {
        this->D3DDevice->Release();
        this->D3DDevice = nullptr;
    }
    if (this->D3D12Device)
    {
        this->D3D12Device->Release();
        this->D3D12Device = nullptr;
    }
#else
    if (this->D3DDevice)
    {
        this->D3DDevice->Release();
        this->D3DDevice = nullptr;
    }
#endif
}

HRESULT PH_EMENU_DX::CreateD2DDevice()
{
    HRESULT status = S_OK;

    if (!SharedD2DFactory || !SharedD2DDevice)
        return E_FAIL;

    this->D2DFactory = SharedD2DFactory;
    this->D2DFactory->AddRef();

    this->D2DDevice = SharedD2DDevice;
    this->D2DDevice->AddRef();

    status = this->D2DDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &this->D2DDeviceContext);

    if (HR_FAILED(status))
        return status;

    this->D2DDeviceContext->SetDpi(this->Dpi, this->Dpi);
    this->D2DDeviceContext->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    this->D2DDeviceContext->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);

    return status;
}

VOID PH_EMENU_DX::DestroyD2DDevice()
{
    if (this->D2DDeviceContext)
    {
        this->D2DDeviceContext->Release();
        this->D2DDeviceContext = nullptr;
    }
    if (this->D2DDevice)
    {
        this->D2DDevice->Release();
        this->D2DDevice = nullptr;
    }
    if (this->D2DFactory)
    {
        this->D2DFactory->Release();
        this->D2DFactory = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateDWriteFactory()
{
    HRESULT status = S_OK;

    PhAcquireQueuedLockExclusive(&SharedLock);

    if (!SharedDWriteFactory)
    {
        status = DynamicDWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&SharedDWriteFactory));
    }

    if (HR_SUCCESS(status) && SharedDWriteFactory)
    {
        this->DWriteFactory = SharedDWriteFactory;
        this->DWriteFactory->AddRef();
    }
    else if (HR_SUCCESS(status))
    {
        status = E_FAIL;
    }

    PhReleaseQueuedLockExclusive(&SharedLock);

    return status;
}

VOID PH_EMENU_DX::DestroyDWriteFactory()
{
    if (this->TextFormat)
    {
        this->TextFormat->Release();
        this->TextFormat = nullptr;
    }
    if (this->ShortcutFormat)
    {
        this->ShortcutFormat->Release();
        this->ShortcutFormat = nullptr;
    }
    if (this->DWriteFactory)
    {
        this->DWriteFactory->Release();
        this->DWriteFactory = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateDCompDevice()
{
    constexpr HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    THREAD_COMPOSITION* composition = GetThreadComposition();

    if (!composition || !composition->Compositor || !composition->GraphicsDevice)
        return E_FAIL;

    this->Compositor = composition->Compositor;
    this->Compositor->AddRef();
    this->CompositionGraphicsDevice = composition->GraphicsDevice;
    this->CompositionGraphicsDevice->AddRef();
#else
    if (!SharedDCompDevice || !SharedDesktopDevice)
        return E_FAIL;

    this->DCompDevice = SharedDCompDevice;
    this->DCompDevice->AddRef();
    this->DesktopDevice = SharedDesktopDevice;
    this->DesktopDevice->AddRef();
    this->CompositionDevice3 = SharedCompositionDevice3;
    if (this->CompositionDevice3)
        this->CompositionDevice3->AddRef();
#endif

    return status;
}

VOID PH_EMENU_DX::DestroyDCompDevice()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    if (this->CompositionGraphicsDevice)
    {
        this->CompositionGraphicsDevice->Release();
        this->CompositionGraphicsDevice = nullptr;
    }
    if (this->Compositor)
    {
        this->Compositor->Release();
        this->Compositor = nullptr;
    }
#else
    if (this->CompositionDevice3)
    {
        this->CompositionDevice3->Release();
        this->CompositionDevice3 = nullptr;
    }
    if (this->DesktopDevice)
    {
        this->DesktopDevice->Release();
        this->DesktopDevice = nullptr;
    }
    if (this->DCompDevice)
    {
        this->DCompDevice->Release();
        this->DCompDevice = nullptr;
    }
#endif
}

HRESULT PH_EMENU_DX::CreateResources()
{
    HRESULT status;

    // Take our own references to the shared objects while holding the lock so a
    // concurrent device-lost reset cannot release them underneath us.
    PhAcquireQueuedLockExclusive(&SharedLock);

    status = InitializeSharedResources();

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->CreateD3DDevice();

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->CreateD2DDevice();

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->CreateDCompDevice();

    if (HR_FAILED(status))
        goto CleanupExit;

    if (!this->WicFactory && SharedWicFactory)
    {
        this->WicFactory = SharedWicFactory;
        this->WicFactory->AddRef();
    }

    this->ResourceGeneration = SharedGeneration;

CleanupExit:
    PhReleaseQueuedLockExclusive(&SharedLock);

    if (HR_FAILED(status))
        return status;

    status = this->CreateDrawingResources();

    if (HR_FAILED(status))
        return status;

    status = this->CreateDCompVisualTree();

    return status;
}

VOID PH_EMENU_DX::ReleaseResources()
{
#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (this->D3D12CommandQueue && this->D3D12Fence)
    {
        UINT64 fenceValue = this->D3D12FenceValue++;
        this->D3D12CommandQueue->Signal(this->D3D12Fence, fenceValue);
        if (std::cmp_less(this->D3D12Fence->GetCompletedValue(), fenceValue))
        {
            this->D3D12Fence->SetEventOnCompletion(fenceValue, this->D3D12FenceEvent);
            NtWaitForSingleObject(this->D3D12FenceEvent, FALSE, nullptr);
        }
    }
#endif

    this->DestroyDCompVisualTree();
    this->DestroyDrawingResources();
    this->DestroyDCompDevice();
    this->DestroyDWriteFactory();
    this->DestroyD2DDevice();
    this->DestroyD3DDevice();
}

HRESULT PH_EMENU_DX::CreateDrawingResources()
{
    HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    {
        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> dxgiAdapter;
        ComPtr<IDXGIFactory2> dxgiFactory;

        status = ((IUnknown*)this->D3DDevice)->QueryInterface(IID_PPV_ARGS(&dxgiDevice));

        if (HR_FAILED(status))
            return status;

        status = dxgiDevice->GetAdapter(&dxgiAdapter);

        if (HR_FAILED(status))
            return status;

        status = dxgiAdapter->GetParent(IID_PPV_ARGS(&dxgiFactory));

        if (HR_FAILED(status))
            return status;

        {
            DXGI_SWAP_CHAIN_DESC1 description = { 0 };
            description.Width = static_cast<UINT>(this->GetBodyWidthPixels());
            description.Height = static_cast<UINT>(this->GetBodyHeightPixels());
            description.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            description.SampleDesc.Count = 1;
            description.BufferCount = 2;
            description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            description.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;

            status = dxgiFactory->CreateSwapChainForComposition(this->D3DDevice, &description, nullptr, &this->SwapChain);
        }
    }

    if (HR_FAILED(status))
        return status;
#endif

    if (!FlagOn(this->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS))
    {
        if (HR_SUCCESS(this->CreateMenuGeometry(D2D1::RectF(0, 0, this->Width, this->Height), this->Metrics->RoundedCorner, &this->ClipGeometry)))
        {
            // D2D 1.1: pass nullptr to PushLayer; no pre-allocated layer needed
        }

        const FLOAT hairlineOffset = this->HairlineWidth / PH_EMENU_DX_HALF_FACTOR;
        const D2D1_RECT_F borderRect = D2D1::RectF(
            hairlineOffset,
            hairlineOffset,
            this->Width - hairlineOffset,
            this->Height - hairlineOffset
            );
        const FLOAT borderRadius = this->Metrics->RoundedCorner - hairlineOffset;

        this->CreateMenuGeometry(borderRect, borderRadius, &this->BorderGeometry);
    }

    return status;
}

HRESULT PH_EMENU_DX::CreateMenuGeometry(
    _In_ const D2D1_RECT_F& Rect,
    _In_ FLOAT Radius,
    _In_ PH_EMENU_DX_FLAT_SIDE Side,
    _Out_ ID2D1Geometry** Geometry
    ) const
{
    *Geometry = nullptr;

    if (!this->D2DFactory)
        return E_UNEXPECTED;

    const FLOAT maxRadius = std::max(0.0f, std::min(Rect.right - Rect.left, Rect.bottom - Rect.top) / PH_EMENU_DX_HALF_FACTOR);
    Radius = std::clamp(Radius, 0.0f, maxRadius);

    if (Radius <= 0.0f)
    {
        ComPtr<ID2D1RectangleGeometry> rectGeometry;
        const HRESULT status = this->D2DFactory->CreateRectangleGeometry(&Rect, &rectGeometry);

        if (HR_SUCCESS(status))
            *Geometry = rectGeometry.Detach();

        return status;
    }

    if (Side == PhEMenuDxFlatSideNone)
    {
        const D2D1_ROUNDED_RECT roundRect = D2D1::RoundedRect(Rect, Radius, Radius);
        ComPtr<ID2D1RoundedRectangleGeometry> roundGeometry;
        const HRESULT status = this->D2DFactory->CreateRoundedRectangleGeometry(&roundRect, &roundGeometry);

        if (HR_SUCCESS(status))
            *Geometry = roundGeometry.Detach();

        return status;
    }

    const FLOAT rTL = (Side == PhEMenuDxFlatSideTop || Side == PhEMenuDxFlatSideLeft || Side == PhEMenuDxFlatCornerTopLeft) ? 0.0f : Radius;
    const FLOAT rTR = (Side == PhEMenuDxFlatSideTop || Side == PhEMenuDxFlatSideRight || Side == PhEMenuDxFlatCornerTopRight) ? 0.0f : Radius;
    const FLOAT rBR = (Side == PhEMenuDxFlatSideBottom || Side == PhEMenuDxFlatSideRight || Side == PhEMenuDxFlatCornerBottomRight) ? 0.0f : Radius;
    const FLOAT rBL = (Side == PhEMenuDxFlatSideBottom || Side == PhEMenuDxFlatSideLeft || Side == PhEMenuDxFlatCornerBottomLeft) ? 0.0f : Radius;

    ComPtr<ID2D1PathGeometry> pathGeometry;
    HRESULT status = this->D2DFactory->CreatePathGeometry(&pathGeometry);

    if (HR_FAILED(status))
        return status;

    ComPtr<ID2D1GeometrySink> sink;
    status = pathGeometry->Open(&sink);

    if (HR_FAILED(status))
        return status;

    sink->BeginFigure(D2D1::Point2F(Rect.left + rTL, Rect.top), D2D1_FIGURE_BEGIN_FILLED);

    // Top edge -> Top-right corner
    sink->AddLine(D2D1::Point2F(Rect.right - rTR, Rect.top));
    if (rTR > 0.0f)
    {
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(Rect.right, Rect.top + rTR),
            D2D1::SizeF(rTR, rTR),
            0.0f,
            D2D1_SWEEP_DIRECTION_CLOCKWISE,
            D2D1_ARC_SIZE_SMALL
            ));
    }

    // Right edge -> Bottom-right corner
    sink->AddLine(D2D1::Point2F(Rect.right, Rect.bottom - rBR));
    if (rBR > 0.0f)
    {
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(Rect.right - rBR, Rect.bottom),
            D2D1::SizeF(rBR, rBR),
            0.0f,
            D2D1_SWEEP_DIRECTION_CLOCKWISE,
            D2D1_ARC_SIZE_SMALL
            ));
    }

    // Bottom edge -> Bottom-left corner
    sink->AddLine(D2D1::Point2F(Rect.left + rBL, Rect.bottom));
    if (rBL > 0.0f)
    {
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(Rect.left, Rect.bottom - rBL),
            D2D1::SizeF(rBL, rBL),
            0.0f,
            D2D1_SWEEP_DIRECTION_CLOCKWISE,
            D2D1_ARC_SIZE_SMALL
            ));
    }

    // Left edge -> Top-left corner
    sink->AddLine(D2D1::Point2F(Rect.left, Rect.top + rTL));
    if (rTL > 0.0f)
    {
        sink->AddArc(D2D1::ArcSegment(
            D2D1::Point2F(Rect.left + rTL, Rect.top),
            D2D1::SizeF(rTL, rTL),
            0.0f,
            D2D1_SWEEP_DIRECTION_CLOCKWISE,
            D2D1_ARC_SIZE_SMALL
            ));
    }

    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    status = sink->Close();

    if (HR_SUCCESS(status))
        *Geometry = pathGeometry.Detach();

    return status;
}

HRESULT PH_EMENU_DX::CreateMenuGeometry(
    _In_ const D2D1_RECT_F& Rect,
    _In_ FLOAT Radius,
    _Out_ ID2D1Geometry** Geometry
    ) const
{
    return this->CreateMenuGeometry(Rect, Radius, this->FlatSide, Geometry);
}

VOID PH_EMENU_DX::DestroyDrawingResources()
{
    if (this->BackgroundBrush)
    {
        this->BackgroundBrush->Release();
        this->BackgroundBrush = nullptr;
    }
    if (this->TextBrush)
    {
        this->TextBrush->Release();
        this->TextBrush = nullptr;
    }
    if (this->ShortcutBrush)
    {
        this->ShortcutBrush->Release();
        this->ShortcutBrush = nullptr;
    }
    if (this->HoverBrush)
    {
        this->HoverBrush->Release();
        this->HoverBrush = nullptr;
    }
    if (this->BorderBrush)
    {
        this->BorderBrush->Release();
        this->BorderBrush = nullptr;
    }
    if (this->SeparatorBrush)
    {
        this->SeparatorBrush->Release();
        this->SeparatorBrush = nullptr;
    }
    if (this->BorderGeometry)
    {
        this->BorderGeometry->Release();
        this->BorderGeometry = nullptr;
    }
    if (this->ClipGeometry)
    {
        this->ClipGeometry->Release();
        this->ClipGeometry = nullptr;
    }
    if (this->WicFactory)
    {
        this->WicFactory->Release();
        this->WicFactory = nullptr;
    }
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    if (this->SwapChain)
    {
        this->SwapChain->Release();
        this->SwapChain = nullptr;
    }
#endif
}

HRESULT PH_EMENU_DX::InitializeTextFormats()
{
    HRESULT hr = this->CreateDWriteFactory();
    if (HR_FAILED(hr))
        return hr;

    PCWSTR fontFamily = PH_EMENU_DX_FONT_NAME;
    DWRITE_FONT_WEIGHT fontWeight = DWRITE_FONT_WEIGHT_NORMAL;
    DWRITE_FONT_STYLE fontStyle = DWRITE_FONT_STYLE_NORMAL;
    FLOAT textFontSize = this->Metrics->TextFontSize;
    FLOAT shortcutFontSize = this->Metrics->ShortcutFontSize;
    NONCLIENTMETRICS metrics = { .cbSize = sizeof(NONCLIENTMETRICS) };

    if (PhGetSystemParametersInfo(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, USER_DEFAULT_SCREEN_DPI))
    {
        if (metrics.lfMenuFont.lfFaceName[0] != UNICODE_NULL)
            fontFamily = metrics.lfMenuFont.lfFaceName;

        if (metrics.lfMenuFont.lfWeight > 0)
            fontWeight = static_cast<DWRITE_FONT_WEIGHT>(std::clamp<LONG>(metrics.lfMenuFont.lfWeight, DWRITE_FONT_WEIGHT_THIN, DWRITE_FONT_WEIGHT_ULTRA_BLACK));

        if (metrics.lfMenuFont.lfItalic)
            fontStyle = DWRITE_FONT_STYLE_ITALIC;

        if (metrics.lfMenuFont.lfHeight != 0)
        {
            FLOAT menuFontSize = static_cast<FLOAT>(abs(metrics.lfMenuFont.lfHeight));

            if (this->Metrics->TextFontSize > 0.0f)
                shortcutFontSize = menuFontSize * (this->Metrics->ShortcutFontSize / this->Metrics->TextFontSize);
            else
                shortcutFontSize = menuFontSize;

            textFontSize = menuFontSize;
        }
    }

    hr = this->DWriteFactory->CreateTextFormat(
        fontFamily,
        nullptr,
        fontWeight,
        fontStyle,
        DWRITE_FONT_STRETCH_NORMAL,
        textFontSize,
        L"en-us",
        &this->TextFormat
        );
    if (HR_FAILED(hr))
        return hr;

    hr = this->DWriteFactory->CreateTextFormat(
        fontFamily,
        nullptr,
        fontWeight,
        fontStyle,
        DWRITE_FONT_STRETCH_NORMAL,
        shortcutFontSize,
        L"en-us",
        &this->ShortcutFormat
        );
    if (HR_FAILED(hr))
        return hr;

    this->TextFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    this->TextFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    this->TextFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    this->ShortcutFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_NEAR);
    this->ShortcutFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_LEADING);
    this->ShortcutFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

    return S_OK;
}

HRESULT PH_EMENU_DX::InitializeBrushes()
{
    HRESULT result;
    D2D1_COLOR_F backgroundColor = this->IsDarkMode ? PH_EMENU_DX_DARK_BACKGROUND : PH_EMENU_DX_LIGHT_BACKGROUND;

    backgroundColor.a = this->IsAcrylic
        ? (this->IsDarkMode ? PH_EMENU_DX_ACRYLIC_TINT_ALPHA_DARK : PH_EMENU_DX_ACRYLIC_TINT_ALPHA_LIGHT)
        : PH_EMENU_DX_OPAQUE_ALPHA_LEVEL;

    result = this->D2DDeviceContext->CreateSolidColorBrush(backgroundColor, &this->BackgroundBrush);
    if (HR_FAILED(result)) return result;
    result = this->D2DDeviceContext->CreateSolidColorBrush(this->IsDarkMode ? PH_EMENU_DX_TEXT_COLOR_DARK : PH_EMENU_DX_TEXT_COLOR_LIGHT, &this->TextBrush);
    if (HR_FAILED(result)) return result;
    result = this->D2DDeviceContext->CreateSolidColorBrush(this->IsDarkMode ? PH_EMENU_DX_SHORTCUT_COLOR_DARK : PH_EMENU_DX_SHORTCUT_COLOR_LIGHT, &this->ShortcutBrush);
    if (HR_FAILED(result)) return result;
    result = this->D2DDeviceContext->CreateSolidColorBrush(this->IsDarkMode ? PH_EMENU_DX_HOVER_COLOR_DARK : PH_EMENU_DX_HOVER_COLOR_LIGHT, &this->HoverBrush);
    if (HR_FAILED(result)) return result;
    result = this->D2DDeviceContext->CreateSolidColorBrush(this->IsDarkMode ? PH_EMENU_DX_BORDER_COLOR_DARK : PH_EMENU_DX_BORDER_COLOR_LIGHT, &this->BorderBrush);
    if (HR_FAILED(result)) return result;
    result = this->D2DDeviceContext->CreateSolidColorBrush(this->IsDarkMode ? PH_EMENU_DX_SEPARATOR_COLOR_DARK : PH_EMENU_DX_SEPARATOR_COLOR_LIGHT, &this->SeparatorBrush);
    return result;
}

HRESULT PH_EMENU_DX::CreateDCompVisualTree()
{
    HRESULT status = this->CreateDCompTarget();

    if (HR_FAILED(status))
        return status;

    status = this->CreateDCompRootVisual();

    if (HR_FAILED(status))
        return status;

    status = this->BindDCompRootVisualToTarget();

    if (HR_FAILED(status))
        return status;

    status = this->CreateDCompMenuVisual();

    if (HR_FAILED(status))
        return status;

    status = this->CreateDCompMenuSurface();

    if (HR_FAILED(status))
        return status;

    status = this->BindDCompMenuSurfaceToVisual();

    if (HR_FAILED(status))
        return status;

    status = this->SetBackfaceVisibilityOnDCompMenuVisual();

    if (HR_FAILED(status))
        return status;

    status = this->CreateDCompShadowTree();

    if (HR_FAILED(status))
        return status;

    status = this->AddDCompMenuVisualToRootVisual();

    return status;
}

VOID PH_EMENU_DX::DestroyDCompVisualTree()
{
    this->DestroyDCompShadowTree();
    this->DestroyDCompMenuSurface();
    this->DestroyDCompMenuVisual();
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
#ifdef PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH
    if (this->BackdropCornerVisual)
    {
        this->BackdropCornerVisual->Release();
        this->BackdropCornerVisual = nullptr;
    }
    if (this->BackdropVisual)
    {
        this->BackdropVisual->Release();
        this->BackdropVisual = nullptr;
    }
    if (this->BackdropBrush)
    {
        this->BackdropBrush->Release();
        this->BackdropBrush = nullptr;
    }
#endif
#ifdef PH_EMENU_DX_ENABLE_DROPSHADOW
    if (this->ShadowVisual)
    {
        this->ShadowVisual->Release();
        this->ShadowVisual = nullptr;
    }
    if (this->ShadowSurface)
    {
        this->ShadowSurface->Release();
        this->ShadowSurface = nullptr;
    }
#endif
#endif
    this->DestroyDCompRootVisual();
    this->DestroyDCompTarget();
}

HRESULT PH_EMENU_DX::CreateDCompTarget()
{
    BOOL topmost = TRUE;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<ICompositorDesktopInterop> desktopInterop;
    HRESULT status = this->Compositor->QueryInterface(IID_PPV_ARGS(&desktopInterop));

    if (HR_FAILED(status))
        return status;

    status = desktopInterop->CreateDesktopWindowTarget(this->MenuWindow, topmost, &this->CompositionTarget);

    return status;
#else
    return this->DesktopDevice->CreateTargetForHwnd(this->MenuWindow, topmost, &this->DCompTarget);
#endif
}

VOID PH_EMENU_DX::DestroyDCompTarget()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    if (this->CompositionTarget)
    {
        this->CompositionTarget->Release();
        this->CompositionTarget = nullptr;
    }
#else
    if (this->DCompTarget)
    {
        this->DCompTarget->Release();
        this->DCompTarget = nullptr;
    }
#endif
}

HRESULT PH_EMENU_DX::CreateDCompRootVisual()
{
    HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    status = this->Compositor->CreateContainerVisual(&this->RootVisual);
#else
    status = this->DCompDevice->CreateVisual(&this->RootVisual);
#endif

    return status;
}

VOID PH_EMENU_DX::DestroyDCompRootVisual()
{
    if (this->RootVisual)
    {
        this->RootVisual->Release();
        this->RootVisual = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateDCompMenuVisual()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    return this->Compositor->CreateSpriteVisual(&this->MenuVisual);
#else
    return this->DCompDevice->CreateVisual(&this->MenuVisual);
#endif
}

VOID PH_EMENU_DX::DestroyDCompMenuVisual()
{
    if (this->MenuVisual)
    {
        this->MenuVisual->Release();
        this->MenuVisual = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateDCompMenuSurface()
{
    HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    {
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
        ComPtr<ICompositorInterop> compositorInterop;
        if (HR_SUCCESS(this->Compositor->QueryInterface(IID_PPV_ARGS(&compositorInterop))))
        {
            status = compositorInterop->CreateCompositionSurfaceForSwapChain(this->SwapChain, &this->CompositionSurface);
        }

        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: CreateCompositionSurfaceForSwapChain failed with 0x%08x\n", status);
        }
#else
        const Size size =
        {
            .Width = static_cast<FLOAT>(this->GetBodyWidthPixels()),
            .Height = static_cast<FLOAT>(this->GetBodyHeightPixels())
        };

        status = this->CompositionGraphicsDevice->CreateDrawingSurface(
            size,
            DirectXPixelFormat_B8G8R8A8UIntNormalized,
            DirectXAlphaMode_Premultiplied,
            &this->CompositionSurface
            );
        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: CreateDrawingSurface failed with 0x%08x (Size: %fx%f)\n", status, size.Width, size.Height);
        }
#endif
    }
#else
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    status = S_OK;
#else
    status = this->DCompDevice->CreateSurface(
        static_cast<UINT>(this->GetBodyWidthPixels()),
        static_cast<UINT>(this->GetBodyHeightPixels()),
        DXGI_FORMAT_B8G8R8A8_UNORM,
        DXGI_ALPHA_MODE_PREMULTIPLIED,
        &this->DCompSurface
        );
    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: DComp CreateSurface failed with 0x%08x\n", status);
    }
#endif
#endif

    return status;
}

VOID PH_EMENU_DX::DestroyDCompMenuSurface()
{
    if (this->MenuBitmap)
    {
        this->MenuBitmap->Release();
        this->MenuBitmap = nullptr;
    }
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    if (this->CompositionSurface)
    {
        this->CompositionSurface->Release();
        this->CompositionSurface = nullptr;
    }
#else
    if (this->DCompSurface)
    {
        this->DCompSurface->Release();
        this->DCompSurface = nullptr;
    }
#endif
}

/**
 * Ends drawing on the Direct2D device context and restores its previous target and DPI.
 *
 * \param PreviousTarget The target to restore, or NULL to clear the target.
 * \param PreviousDpiX The horizontal DPI to restore.
 * \param PreviousDpiY The vertical DPI to restore.
 * \return HRESULT Successful or errant status of EndDraw.
 */
HRESULT PH_EMENU_DX::EndDrawRestore(
    _In_opt_ ID2D1Image* PreviousTarget,
    _In_ FLOAT PreviousDpiX,
    _In_ FLOAT PreviousDpiY
    )
{
    HRESULT status;

    status = this->D2DDeviceContext->EndDraw();
    this->D2DDeviceContext->SetTarget(PreviousTarget);
    this->D2DDeviceContext->SetDpi(PreviousDpiX, PreviousDpiY);

    return status;
}

/**
 * Renders the menu into its fixed-origin bitmap.
 *
 * \return HRESULT Successful or errant status.
 */
HRESULT PH_EMENU_DX::DrawMenuBitmap()
{
    HRESULT status;
    ComPtr<ID2D1Image> previousTarget;
    FLOAT previousDpiX;
    FLOAT previousDpiY;
    const D2D1_SIZE_U surfaceSize = D2D1::SizeU(
        static_cast<UINT32>(this->GetBodyWidthPixels()),
        static_cast<UINT32>(this->GetBodyHeightPixels())
        );

    // DirectComposition places every update at a different atlas offset. Rendering
    // at that offset translates the menu by offset / Scale DIPs, which is inexact at
    // fractional scales, so glyph snapping rounds differently from one hover redraw
    // to the next and the text jumps. Render at a fixed origin with the resource
    // context instead and copy the pixels to the whole-pixel update offset.
    if (this->MenuBitmap)
    {
        const D2D1_SIZE_U bitmapSize = this->MenuBitmap->GetPixelSize();

        if (std::cmp_not_equal(bitmapSize.width, surfaceSize.width) || std::cmp_not_equal(bitmapSize.height, surfaceSize.height))
        {
            this->MenuBitmap->Release();
            this->MenuBitmap = nullptr;
        }
    }

    if (!this->MenuBitmap)
    {
        status = this->D2DDeviceContext->CreateBitmap(
            surfaceSize,
            nullptr,
            0,
            D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &this->MenuBitmap
            );

        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: Menu bitmap creation failed with 0x%08x\n", status);
            return status;
        }
    }

    this->D2DDeviceContext->GetTarget(&previousTarget);
    this->D2DDeviceContext->GetDpi(&previousDpiX, &previousDpiY);
    this->D2DDeviceContext->SetTarget(this->MenuBitmap);
    this->D2DDeviceContext->SetDpi(this->Dpi, this->Dpi);
    this->D2DDeviceContext->BeginDraw();
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());

    this->Render();

    status = this->EndDrawRestore(previousTarget.Get(), previousDpiX, previousDpiY);

    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Menu bitmap EndDraw failed with 0x%08x\n", status);
        return status;
    }

    return status;
}

HRESULT PH_EMENU_DX::DrawDCompMenuSurface()
{
    HRESULT status = E_UNEXPECTED;
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    IDXGISurface* dxgiSurface = nullptr;

    if (this->SwapChain)
    {
        // Get the back buffer of the swap chain
        status = this->SwapChain->GetBuffer(0, IID_PPV_ARGS(&dxgiSurface));

        if (HR_SUCCESS(status))
        {
            ID2D1Bitmap1* targetBitmap = nullptr;
            D2D1_BITMAP_PROPERTIES1 bitmapProperties =
            {
                { DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED },
                0.0f,
                0.0f,
                D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                nullptr
            };

            status = this->D2DDeviceContext->CreateBitmapFromDxgiSurface(dxgiSurface, &bitmapProperties, &targetBitmap);

            if (HR_SUCCESS(status))
            {
                this->D2DDeviceContext->SetTarget(targetBitmap);
                this->D2DDeviceContext->SetDpi(this->Dpi, this->Dpi);
                this->D2DDeviceContext->BeginDraw();

                this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());

                this->Render();

                this->D2DDeviceContext->Flush();
                status = this->EndDrawRestore(nullptr, this->Dpi, this->Dpi);

                if (HR_FAILED(status))
                {
                    dprintf("PhEMenuDx: D2D EndDraw failed with 0x%08x\n", status);
                }

                targetBitmap->Release();
            }
            else
            {
                dprintf("PhEMenuDx: CreateBitmapFromDxgiSurface failed with 0x%08x\n", status);
            }

            dxgiSurface->Release();

            if (HR_FAILED(status))
                return status;

            status = this->SwapChain->Present(1, 0);

            if (HR_FAILED(status))
            {
                dprintf("PhEMenuDx: SwapChain Present failed with 0x%08x\n", status);
            }
        }
        else
        {
            dprintf("PhEMenuDx: SwapChain GetBuffer failed with 0x%08x\n", status);
        }
    }
#else
    POINT offset;
    ComPtr<ID2D1Image> previousTarget;
    FLOAT previousDpiX;
    FLOAT previousDpiY;

    status = this->DrawMenuBitmap();

    if (HR_FAILED(status))
        return status;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<ICompositionDrawingSurfaceInterop> surfaceInterop;
    status = this->CompositionSurface->QueryInterface(IID_PPV_ARGS(&surfaceInterop));
    if (HR_FAILED(status))
        return status;
#else
    auto* surfaceInterop = this->DCompSurface;
#endif

    ComPtr<IDXGISurface> dxgiSurface;
    status = surfaceInterop->BeginDraw(nullptr, IID_PPV_ARGS(&dxgiSurface), &offset);
    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Composition surface BeginDraw failed with 0x%08x\n", status);
        return status;
    }

    ComPtr<ID2D1Bitmap1> targetBitmap;
    status = this->D2DDeviceContext->CreateBitmapFromDxgiSurface(
        dxgiSurface.Get(),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &targetBitmap
        );

    if (HR_SUCCESS(status))
    {
        this->D2DDeviceContext->GetTarget(&previousTarget);
        this->D2DDeviceContext->GetDpi(&previousDpiX, &previousDpiY);
        this->D2DDeviceContext->SetTarget(targetBitmap.Get());
        this->D2DDeviceContext->SetDpi(PH_EMENU_DX_DPI_BASE, PH_EMENU_DX_DPI_BASE);
        this->D2DDeviceContext->BeginDraw();
        this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());

        // Copy in device pixels so atlas offsets cannot change glyph snapping.
        const D2D1_POINT_2F targetOffset = D2D1::Point2F(static_cast<FLOAT>(offset.x), static_cast<FLOAT>(offset.y));
        this->D2DDeviceContext->DrawImage(
            this->MenuBitmap,
            &targetOffset,
            nullptr,
            D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
            D2D1_COMPOSITE_MODE_SOURCE_COPY
            );

        status = this->EndDrawRestore(previousTarget.Get(), previousDpiX, previousDpiY);

        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: Composition bitmap EndDraw failed with 0x%08x\n", status);
        }
    }

    if (HR_FAILED(status))
    {
        surfaceInterop->EndDraw();
        return status;
    }

    status = surfaceInterop->EndDraw();
#endif

    return status;
}

HRESULT PH_EMENU_DX::BindDCompRootVisualToTarget()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<ICompositionTarget> target;
    ComPtr<IVisual> visual;

    HRESULT status = this->CompositionTarget->QueryInterface(IID_PPV_ARGS(&target));

    if (HR_FAILED(status))
        return status;

    status = this->RootVisual->QueryInterface(IID_PPV_ARGS(&visual));

    if (HR_FAILED(status))
        return status;

    status = target->put_Root(visual.Get());

    return status;
#else
    return this->DCompTarget->SetRoot(this->RootVisual);
#endif
}

#if defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH)
/**
 * Creates a host backdrop brush.
 *
 * \param Compositor The compositor.
 * \param Brush A variable which receives the brush.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhEMenuDxCreateHostBackdropBrush(
    _In_ ICompositor* Compositor,
    _Outptr_ ICompositionBackdropBrush** Brush
    )
{
    ComPtr<ICompositor3> compositor3;
    HRESULT status;

    status = Compositor->QueryInterface(IID_PPV_ARGS(&compositor3));

    if (HR_FAILED(status))
        return status;

    return compositor3->CreateHostBackdropBrush(Brush);
}

/**
 * Creates a backdrop brush.
 *
 * \param Compositor The compositor.
 * \param Brush A variable which receives the brush.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhEMenuDxCreateBackdropBrush(
    _In_ ICompositor* Compositor,
    _Outptr_ ICompositionBackdropBrush** Brush
    )
{
    ComPtr<ICompositor2> compositor2;
    HRESULT status;

    status = Compositor->QueryInterface(IID_PPV_ARGS(&compositor2));

    if (HR_FAILED(status))
        return status;

    return compositor2->CreateBackdropBrush(Brush);
}

/**
 * Creates an effect brush which applies a Gaussian blur to a source brush.
 *
 * \param Compositor The compositor.
 * \param BlurAmount The blur amount.
 * \param SourceBrush The source brush.
 * \param EffectBrush A variable which receives the effect brush.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhEMenuDxCreateBlurEffectBrush(
    _In_ ICompositor* Compositor,
    _In_ FLOAT BlurAmount,
    _In_ ICompositionBrush* SourceBrush,
    _Outptr_ ICompositionEffectBrush** EffectBrush
    )
{
    ComPtr<ICompositionEffectSourceParameterFactory> sourceParamFactory;
    ComPtr<ICompositionEffectSourceParameter> sourceParam;
    ComPtr<IGraphicsEffectSource> effectSource;
    ComPtr<PhEMenuDxGaussianBlurEffect> blurEffect;
    ComPtr<ICompositionEffectFactory> effectFactory;
    ComPtr<ICompositionEffectBrush> effectBrush;
    HSTRING_REFERENCE backdropName = {};
    HSTRING backdropNameString;
    HRESULT status;

    status = PhDCompGetActivationFactory(
        RuntimeClass_Windows_UI_Composition_CompositionEffectSourceParameter,
        IID_PPV_ARGS(&sourceParamFactory)
        );

    if (HR_FAILED(status))
        return status;

    status = PhCreateWindowsRuntimeStringReference(L"Backdrop", &backdropName);

    if (HR_FAILED(status))
        return status;

    backdropNameString = HSTRING_FROM_STRING(backdropName);

    status = sourceParamFactory->Create(backdropNameString, &sourceParam);

    if (HR_FAILED(status))
        return status;

    status = sourceParam.As(&effectSource);

    if (HR_FAILED(status))
        return status;

    status = MakeAndInitialize<PhEMenuDxGaussianBlurEffect>(&blurEffect, BlurAmount, effectSource.Get());

    if (HR_FAILED(status))
        return status;

    status = Compositor->CreateEffectFactory(blurEffect.Get(), &effectFactory);

    if (HR_FAILED(status))
        return status;

    status = effectFactory->CreateBrush(&effectBrush);

    if (HR_FAILED(status))
        return status;

    status = effectBrush->SetSourceParameter(backdropNameString, SourceBrush);

    if (HR_FAILED(status))
        return status;

    *EffectBrush = effectBrush.Detach();
    return S_OK;
}

/**
 * Creates a sprite visual painted with a brush.
 *
 * \param Compositor The compositor.
 * \param Brush The brush.
 * \param SpriteVisual A variable which receives the sprite visual.
 * \param Visual A variable which receives the visual interface of the sprite visual.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhEMenuDxCreateBrushVisual(
    _In_ ICompositor* Compositor,
    _In_ ICompositionBrush* Brush,
    _Outptr_ ISpriteVisual** SpriteVisual,
    _Outptr_ IVisual** Visual
    )
{
    HRESULT status;

    status = Compositor->CreateSpriteVisual(SpriteVisual);

    if (HR_FAILED(status))
        return status;

    status = (*SpriteVisual)->put_Brush(Brush);

    if (HR_FAILED(status))
        return status;

    return (*SpriteVisual)->QueryInterface(IID_PPV_ARGS(Visual));
}

/**
 * Clips a visual to a rounded rectangle.
 *
 * \param Compositor The compositor.
 * \param Visual The visual.
 * \param Offset The offset of the rectangle.
 * \param Size The size of the rectangle.
 * \param CornerRadius The corner radius.
 * \return HRESULT Successful or errant status.
 */
HRESULT PhEMenuDxSetRoundedClip(
    _In_ ICompositor* Compositor,
    _In_ IVisual* Visual,
    _In_ Numerics::Vector2 Offset,
    _In_ Numerics::Vector2 Size,
    _In_ Numerics::Vector2 CornerRadius
    )
{
    ComPtr<ICompositor5> compositor5;
    ComPtr<ICompositor6> compositor6;
    ComPtr<ICompositionRoundedRectangleGeometry> roundedGeometry;
    ComPtr<ICompositionGeometry> geometry;
    ComPtr<ICompositionGeometricClip> geometricClip;
    ComPtr<ICompositionClip> clip;
    HRESULT status;

    status = Compositor->QueryInterface(IID_PPV_ARGS(&compositor5));

    if (HR_FAILED(status))
        return status;

    status = compositor5->CreateRoundedRectangleGeometry(&roundedGeometry);

    if (HR_FAILED(status))
        return status;

    roundedGeometry->put_Offset(Offset);
    roundedGeometry->put_Size(Size);
    roundedGeometry->put_CornerRadius(CornerRadius);

    status = roundedGeometry->QueryInterface(IID_PPV_ARGS(&geometry));

    if (HR_FAILED(status))
        return status;

    status = Compositor->QueryInterface(IID_PPV_ARGS(&compositor6));

    if (HR_FAILED(status))
        return status;

    status = compositor6->CreateGeometricClipWithGeometry(geometry.Get(), &geometricClip);

    if (HR_FAILED(status))
        return status;

    status = geometricClip->QueryInterface(IID_PPV_ARGS(&clip));

    if (HR_FAILED(status))
        return status;

    return Visual->put_Clip(clip.Get());
}
#endif

HRESULT PH_EMENU_DX::BindDCompMenuSurfaceToVisual()
{
    HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    const LONG paddingPixels = this->GetSurfacePaddingPixels();
    const LONG bodyWidth = this->GetBodyWidthPixels();
    const LONG bodyHeight = this->GetBodyHeightPixels();
    const Numerics::Vector2 bodySize =
    {
        .X = static_cast<FLOAT>(bodyWidth),
        .Y = static_cast<FLOAT>(bodyHeight)
    };
    const Numerics::Vector3 bodyOffset =
    {
        .X = static_cast<FLOAT>(paddingPixels),
        .Y = static_cast<FLOAT>(paddingPixels),
        .Z = 0.0f
    };

    {
        ComPtr<ISpriteVisual> spriteVisual = this->MenuVisual;
        ComPtr<ICompositionSurfaceBrush> surfaceBrush;
        ComPtr<ICompositionBrush> brush;
#ifndef PH_EMENU_DX_ENABLE_SWAPCHAIN
        ComPtr<ICompositionSurface> compositionSurface;
#endif

#ifndef PH_EMENU_DX_ENABLE_SWAPCHAIN
        status = this->CompositionSurface->QueryInterface(IID_PPV_ARGS(&compositionSurface));

        if (HR_FAILED(status))
            return status;

        status = this->Compositor->CreateSurfaceBrushWithSurface(compositionSurface.Get(), &surfaceBrush);
#else
        status = this->Compositor->CreateSurfaceBrushWithSurface(this->CompositionSurface, &surfaceBrush);
#endif

        if (HR_FAILED(status))
            return status;

        status = surfaceBrush->QueryInterface(IID_PPV_ARGS(&brush));

        if (HR_FAILED(status))
            return status;

        status = spriteVisual->put_Brush(brush.Get());

        if (HR_FAILED(status))
            return status;

        {
            ComPtr<IVisual> visual;

            status = spriteVisual->QueryInterface(IID_PPV_ARGS(&visual));

            if (HR_FAILED(status))
                return status;

            status = visual->put_Size(bodySize);

            if (HR_FAILED(status))
                return status;

            status = visual->put_Offset(bodyOffset);

            if (HR_FAILED(status))
                return status;
        }

        {
            ComPtr<IVisualCollection> children;

            status = this->RootVisual->get_Children(&children);

            if (HR_FAILED(status))
                return status;

            {
#ifdef PH_EMENU_DX_ENABLE_HOSTBACKDROPBRUSH
                if (this->BackdropType != PhEMenuDxBackdropNone)
                {
                    ComPtr<ICompositionBackdropBrush> backdropBrush;
                    ComPtr<ICompositionBrush> rawBackdropBrush;
                    ComPtr<ICompositionEffectBrush> effectBrush;
                    ComPtr<IVisual> backdropVisual;
                    HRESULT backdropStatus = E_FAIL;
                    HRESULT blurStatus;
                    BOOLEAN isInAppBackdrop = FALSE;

                    if (this->BackdropType == PhEMenuDxBackdropMica)
                    {
                        __x_ABI_CWindows_CUI_CComposition_CICompositorWithBlurredWallpaperBackdropBrush* compositorMica;

                        if (HR_SUCCESS(this->Compositor->QueryInterface(IID_PPV_ARGS(&compositorMica))))
                        {
                            backdropStatus = compositorMica->TryCreateBlurredWallpaperBackdropBrush(&backdropBrush);
                            compositorMica->Release();
                        }
                    }

                    // A TryCreate call can leave the brush empty without a failing HRESULT.
                    // Both a failed call and an empty result must advance to the next backend.
                    if (this->BackdropType != PhEMenuDxBackdropStandard &&
                        (HR_FAILED(backdropStatus) || !backdropBrush))
                    {
                        backdropBrush.Reset();
                        backdropStatus = PhEMenuDxCreateHostBackdropBrush(this->Compositor, &backdropBrush);
                    }

                    if (HR_FAILED(backdropStatus) || !backdropBrush)
                    {
                        backdropBrush.Reset();
                        backdropStatus = PhEMenuDxCreateBackdropBrush(this->Compositor, &backdropBrush);

                        if (HR_SUCCESS(backdropStatus) && backdropBrush)
                            isInAppBackdrop = TRUE;
                    }

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    if (!backdropBrush)
                    {
                        backdropStatus = E_FAIL;
                        goto BackdropExit;
                    }

                    backdropStatus = backdropBrush->QueryInterface(IID_PPV_ARGS(&rawBackdropBrush));

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    // Wrap the host backdrop in a Gaussian blur effect for frosted Acrylic.
                    blurStatus = PhEMenuDxCreateBlurEffectBrush(this->Compositor, this->BackdropBlurAmount, rawBackdropBrush.Get(), &effectBrush);

                    if (HR_SUCCESS(blurStatus))
                        backdropStatus = effectBrush->QueryInterface(IID_PPV_ARGS(&this->BackdropBrush));
                    else
                        backdropStatus = rawBackdropBrush.CopyTo(&this->BackdropBrush);

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    backdropStatus = PhEMenuDxCreateBrushVisual(this->Compositor, this->BackdropBrush, &this->BackdropVisual, &backdropVisual);

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    backdropStatus = backdropVisual->put_Size(bodySize);

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    backdropStatus = backdropVisual->put_Offset(bodyOffset);

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    {
                        // Clip the host backdrop to the menu's rounded body so
                        // it does not square off the corners into the shadow.
                        FLOAT cornerRadius = FlagOn(this->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS) ? 0.0f : (this->Metrics->RoundedCorner * this->Scale);
                        Numerics::Vector2 clipOffset = { .X = 0.0f, .Y = 0.0f };
                        Numerics::Vector2 clipSize = bodySize;
                        Numerics::Vector2 corner = { .X = cornerRadius, .Y = cornerRadius };
                        HRESULT clipStatus;

                        if (cornerRadius > 0.0f)
                        {
                            switch (this->FlatSide)
                            {
                            case PhEMenuDxFlatSideTop:
                                clipOffset.Y = -cornerRadius;
                                clipSize.Y += cornerRadius;
                                break;
                            case PhEMenuDxFlatSideBottom:
                                clipSize.Y += cornerRadius;
                                break;
                            case PhEMenuDxFlatSideLeft:
                                clipOffset.X = -cornerRadius;
                                clipSize.X += cornerRadius;
                                break;
                            case PhEMenuDxFlatSideRight:
                                clipSize.X += cornerRadius;
                                break;
                            default:
                                break;
                            }
                        }

                        clipStatus = PhEMenuDxSetRoundedClip(this->Compositor, backdropVisual.Get(), clipOffset, clipSize, corner);

                        if (HR_FAILED(clipStatus))
                        {
                            dprintf("PhEMenuDx: Acrylic rounded clip failed with 0x%08x\n", clipStatus);
                        }
                    }

                    backdropStatus = children->InsertAtBottom(backdropVisual.Get());

                    if (HR_FAILED(backdropStatus))
                        goto BackdropExit;

                    if (!isInAppBackdrop &&
                        !FlagOn(this->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS) &&
                        (this->FlatSide == PhEMenuDxFlatCornerTopLeft || this->FlatSide == PhEMenuDxFlatCornerTopRight ||
                         this->FlatSide == PhEMenuDxFlatCornerBottomLeft || this->FlatSide == PhEMenuDxFlatCornerBottomRight))
                    {
                        // The rounded backdrop clip cannot express one square corner.
                        // Fill just that corner with the same host backdrop brush.
                        ComPtr<IVisual> cornerVisual;
                        FLOAT radius = this->Metrics->RoundedCorner * this->Scale;
                        FLOAT cornerX = (this->FlatSide == PhEMenuDxFlatCornerTopRight || this->FlatSide == PhEMenuDxFlatCornerBottomRight) ? bodySize.X - radius : 0.0f;
                        FLOAT cornerY = (this->FlatSide == PhEMenuDxFlatCornerBottomLeft || this->FlatSide == PhEMenuDxFlatCornerBottomRight) ? bodySize.Y - radius : 0.0f;
                        HRESULT cornerStatus;

                        cornerStatus = PhEMenuDxCreateBrushVisual(this->Compositor, this->BackdropBrush, &this->BackdropCornerVisual, &cornerVisual);

                        if (HR_SUCCESS(cornerStatus))
                        {
                            cornerVisual->put_Size({ .X = radius, .Y = radius });
                            cornerVisual->put_Offset({ .X = bodyOffset.X + cornerX, .Y = bodyOffset.Y + cornerY, .Z = 0.0f });
                            children->InsertAtTop(cornerVisual.Get());
                        }
                        else if (this->BackdropCornerVisual)
                        {
                            this->BackdropCornerVisual->Release();
                            this->BackdropCornerVisual = nullptr;
                        }
                    }

                BackdropExit:
                    if (HR_SUCCESS(backdropStatus))
                    {
                        this->IsAcrylic = TRUE;
                    }
                    else
                    {
                        // Render an opaque menu when the backdrop could not be attached.
                        this->IsAcrylic = FALSE;

                        if (this->BackdropCornerVisual)
                        {
                            this->BackdropCornerVisual->Release();
                            this->BackdropCornerVisual = nullptr;
                        }
                        if (this->BackdropVisual)
                        {
                            this->BackdropVisual->Release();
                            this->BackdropVisual = nullptr;
                        }
                        if (this->BackdropBrush)
                        {
                            this->BackdropBrush->Release();
                            this->BackdropBrush = nullptr;
                        }
                    }

                    if (HR_FAILED(backdropStatus))
                    {
                        // Render an opaque menu when no backdrop is available.
                        this->IsAcrylic = FALSE;

                        if (this->BackdropVisual)
                        {
                            this->BackdropVisual->Release();
                            this->BackdropVisual = nullptr;
                        }
                        if (this->BackdropBrush)
                        {
                            this->BackdropBrush->Release();
                            this->BackdropBrush = nullptr;
                        }
                    }
                }
#endif

#ifdef PH_EMENU_DX_ENABLE_DROPSHADOW
                if (this->ShadowEnabled)
                {
                    const LONG shadowWidth = bodyWidth + paddingPixels * 2;
                    const LONG shadowHeight = bodyHeight + paddingPixels * 2;
                    ComPtr<ICompositionSurface> surface;
                    ComPtr<ICompositionSurfaceBrush> shadowSurfaceBrush;
                    ComPtr<ICompositionBrush> shadowBrush;
                    ComPtr<IVisual> shadowVisual;
                    HRESULT shadowStatus;

                    // Render and cut out parent bodies before attaching the shadow.
                    // A live DropShadow cannot exclude pixels after its blur.
                    shadowStatus = this->CompositionGraphicsDevice->CreateDrawingSurface(
                        { .Width = static_cast<FLOAT>(shadowWidth), .Height = static_cast<FLOAT>(shadowHeight) },
                        DirectXPixelFormat_B8G8R8A8UIntNormalized,
                        DirectXAlphaMode_Premultiplied,
                        &this->ShadowSurface);

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->DrawShadowSurface();

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->Compositor->CreateSpriteVisual(&this->ShadowVisual);

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->ShadowSurface->QueryInterface(IID_PPV_ARGS(&surface));

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->Compositor->CreateSurfaceBrushWithSurface(surface.Get(), &shadowSurfaceBrush);

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = shadowSurfaceBrush->QueryInterface(IID_PPV_ARGS(&shadowBrush));

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->ShadowVisual->put_Brush(shadowBrush.Get());

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowStatus = this->ShadowVisual->QueryInterface(IID_PPV_ARGS(&shadowVisual));

                    if (HR_FAILED(shadowStatus))
                        goto ShadowExit;

                    shadowVisual->put_Size({ .X = static_cast<FLOAT>(shadowWidth), .Y = static_cast<FLOAT>(shadowHeight) });
                    shadowVisual->put_Offset({ .X = 0.0f, .Y = static_cast<FLOAT>(static_cast<LONG>(PH_EMENU_DX_DC_SHADOW_OFFSET_Y * this->Scale)), .Z = 0.0f });
                    shadowStatus = children->InsertAtBottom(shadowVisual.Get());

                ShadowExit:
                    if (HR_FAILED(shadowStatus))
                    {
                        dprintf("PhEMenuDx: WinRT shadow setup failed with 0x%08x\n", shadowStatus);
                        if (this->ShadowVisual)
                        {
                            this->ShadowVisual->Release();
                            this->ShadowVisual = nullptr;
                        }
                        if (this->ShadowSurface)
                        {
                            this->ShadowSurface->Release();
                            this->ShadowSurface = nullptr;
                        }
                    }
                }
#endif
            }
        }
    }
#else
#ifdef PH_EMENU_DX_ENABLE_SWAPCHAIN
    status = this->MenuVisual->SetContent(this->SwapChain);
#else
    status = this->MenuVisual->SetContent(this->DCompSurface);
#endif

    if (HR_FAILED(status))
        return status;

    // Whole pixels keep the menu text crisp inside the padded window.
    status = this->MenuVisual->SetOffsetX(static_cast<FLOAT>(this->GetSurfacePaddingPixels()));

    if (HR_FAILED(status))
        return status;

    status = this->MenuVisual->SetOffsetY(static_cast<FLOAT>(this->GetSurfacePaddingPixels()));
#endif

    return status;
}

HRESULT PH_EMENU_DX::SetBackfaceVisibilityOnDCompMenuVisual()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    return S_OK;
#else
    return this->MenuVisual->SetBackFaceVisibility(DCOMPOSITION_BACKFACE_VISIBILITY_HIDDEN);
#endif
}

HRESULT PH_EMENU_DX::AddDCompMenuVisualToRootVisual()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<IVisualCollection> children;
    ComPtr<IVisual> visual;
    HRESULT status = this->RootVisual->get_Children(&children);

    if (HR_FAILED(status))
        return status;

    status = this->MenuVisual->QueryInterface(IID_PPV_ARGS(&visual));

    if (HR_FAILED(status))
        return status;

    status = children->InsertAtTop(visual.Get());

    return status;
#else
    if (!this->HostVisual)
        return this->RootVisual->AddVisual(this->MenuVisual, FALSE, nullptr);

    HRESULT status = this->RootVisual->AddVisual(this->HostVisual, FALSE, nullptr);

    if (HR_FAILED(status))
        return status;

    // Z-order is explicit: with a nullptr reference visual, insertAbove=TRUE means
    // bottom-most and FALSE means top-most, so the menu is anchored to the shadow.
    if (this->ShadowVisual)
    {
        status = this->HostVisual->AddVisual(this->ShadowVisual, FALSE, nullptr);

        if (HR_FAILED(status))
            return status;
    }

    status = this->HostVisual->AddVisual(this->MenuVisual, TRUE, this->ShadowVisual);

    return status;
#endif
}

VOID PH_EMENU_DX::InitializeShadow()
{
    BOOL dropShadow = TRUE;

    // Respect Performance Options: "Show shadows under windows" on both backends.
    if (!PhGetSystemParametersInfo(SPI_GETDROPSHADOW, 0, &dropShadow, 0))
        dropShadow = TRUE;

    this->SurfacePadding = 0.0f;
    this->ShadowEnabled = FALSE;
    this->AnimationsEnabled = FALSE;
    this->OpenAnimationPending = FALSE;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
#ifdef PH_EMENU_DX_ENABLE_DROPSHADOW
    if (dropShadow)
    {
        this->SurfacePadding = PH_EMENU_DX_DC_SHADOW_PADDING;
        this->ShadowEnabled = TRUE;
    }
#endif
#else
    if (dropShadow)
    {
        // The shadow is pre-rendered with D2D, so any DirectComposition device works.
        PhAcquireQueuedLockExclusive(&SharedLock);
        if (HR_SUCCESS(InitializeSharedResources()))
            this->ShadowEnabled = SharedDCompDevice != nullptr;
        PhReleaseQueuedLockExclusive(&SharedLock);
    }

    if (this->ShadowEnabled)
        this->SurfacePadding = PH_EMENU_DX_DC_SHADOW_PADDING;

#if PH_EMENU_DX_ENABLE_ANIMATIONS && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
    {
        BOOL clientAnimations = TRUE;

        // Settings: "Animation effects".
        if (!PhGetSystemParametersInfo(SPI_GETCLIENTAREAANIMATION, 0, &clientAnimations, 0))
            clientAnimations = TRUE;

        this->AnimationsEnabled = !!clientAnimations;
        // A submenu replacing a sibling appears at once so the shadow doesn't blink.
        this->OpenAnimationPending = this->AnimationsEnabled && !(this->ParentContext && this->ParentContext->SubMenuSwitching);
    }
#endif
#endif
}

LONG PH_EMENU_DX::GetSurfacePaddingPixels() const
{
    return static_cast<LONG>(this->SurfacePadding * this->Scale);
}

LONG PH_EMENU_DX::GetBodyWidthPixels() const
{
    return std::max(1L, static_cast<LONG>(roundf(this->Width * this->Scale)));
}

LONG PH_EMENU_DX::GetBodyHeightPixels() const
{
    return std::max(1L, static_cast<LONG>(roundf(this->Height * this->Scale)));
}

BOOLEAN PH_EMENU_DX::IsPointInMenuBody(
    _In_ POINT Point
    )
{
    BOOLEAN result = FALSE;

    PhAcquireQueuedLockShared(&MenuListLock);

    if (MenuList)
    {
        for (ULONG i = 0; std::cmp_less(i, MenuList->Count); i++)
        {
            const PPH_EMENU_DX menuContext = static_cast<PPH_EMENU_DX>(MenuList->Items[i]);
            RECT windowRect;
            LONG paddingPixels;

            if (std::cmp_not_equal(menuContext->ThreadId, HandleToUlong(NtCurrentThreadId())) || !menuContext->MenuWindow)
                continue;
            if (!PhGetWindowRect(menuContext->MenuWindow, &windowRect))
                continue;

            // The shadow padding belongs to the window but not to the menu.
            paddingPixels = menuContext->GetSurfacePaddingPixels();
            windowRect.left += paddingPixels;
            windowRect.top += paddingPixels;
            windowRect.right -= paddingPixels;
            windowRect.bottom -= paddingPixels;

            if (PhPtInRect(&windowRect, &Point))
            {
                result = TRUE;
                break;
            }
        }
    }

    PhReleaseQueuedLockShared(&MenuListLock);

    return result;
}

#if PH_EMENU_DX_ENABLE_ANIMATIONS && !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
/**
 * Evaluates one coordinate of a cubic Bezier easing curve. The curve has implicit end
 * points (0,0) and (1,1), as used by CSS and the Fluent motion curves.
 *
 * \param P1 The coordinate of the first control point.
 * \param P2 The coordinate of the second control point.
 * \param T The curve parameter, from 0 to 1.
 * \return The coordinate.
 */
double EMenuBezierCoordinate(
    _In_ double P1,
    _In_ double P2,
    _In_ double T
    )
{
    double u = 1.0 - T;

    return 3.0 * u * u * T * P1 + 3.0 * u * T * T * P2 + T * T * T;
}

/**
 * Evaluates the derivative of one coordinate of a cubic Bezier easing curve.
 *
 * \param P1 The coordinate of the first control point.
 * \param P2 The coordinate of the second control point.
 * \param T The curve parameter, from 0 to 1.
 * \return The derivative.
 */
double EMenuBezierDerivative(
    _In_ double P1,
    _In_ double P2,
    _In_ double T
    )
{
    double u = 1.0 - T;

    return 3.0 * u * u * P1 + 6.0 * u * T * (P2 - P1) + 3.0 * T * T * (1.0 - P2);
}

/**
 * Evaluates the deceleration easing curve and its slope (dy/dx) at the given progress X.
 *
 * \param X The progress, from 0 to 1.
 * \param Y A variable which receives the eased value.
 * \param Slope A variable which receives the slope of the curve.
 */
VOID EMenuEvaluateEase(
    _In_ double X,
    _Out_ double* Y,
    _Out_ double* Slope
    )
{
    const double x1 = PH_EMENU_DX_EASE_DECELERATE_X1;
    const double y1 = PH_EMENU_DX_EASE_DECELERATE_Y1;
    const double x2 = PH_EMENU_DX_EASE_DECELERATE_X2;
    const double y2 = PH_EMENU_DX_EASE_DECELERATE_Y2;
    double low = 0.0;
    double high = 1.0;
    double t = X;
    double dx;
    double dy;

    for (ULONG i = 0; std::cmp_less(i, 40); i++)
    {
        t = (low + high) / 2.0;

        if (EMenuBezierCoordinate(x1, x2, t) < X)
            low = t;
        else
            high = t;
    }

    dx = EMenuBezierDerivative(x1, x2, t);
    dy = EMenuBezierDerivative(y1, y2, t);

    *Y = EMenuBezierCoordinate(y1, y2, t);
    *Slope = dx > 1e-6 ? dy / dx : 0.0;
}

/**
 * Builds a DirectComposition animation between two values.
 *
 * DirectComposition animations are piecewise cubic polynomials in time. The Bezier
 * easing is sampled into Hermite segments (exact value and slope at each knot) so
 * the animation follows the real curve instead of a single-cubic approximation.
 *
 * \param Animation The animation.
 * \param From The start value.
 * \param To The end value.
 * \param Duration The duration, in seconds.
 * \param Eased TRUE to apply the deceleration easing curve, FALSE for a linear animation.
 * \return HRESULT Successful or errant status.
 */
HRESULT EMenuBuildAnimation(
    _In_ IDCompositionAnimation* Animation,
    _In_ FLOAT From,
    _In_ FLOAT To,
    _In_ double Duration,
    _In_ BOOLEAN Eased
    )
{
    HRESULT status;
    double delta = static_cast<double>(To) - static_cast<double>(From);

    if (!Eased)
    {
        status = Animation->AddCubic(0.0, From, static_cast<FLOAT>(delta / Duration), 0.0f, 0.0f);
    }
    else
    {
        double segment = Duration / PH_EMENU_DX_EASE_SEGMENTS;
        double y0;
        double slope0;

        status = S_OK;
        EMenuEvaluateEase(0.0, &y0, &slope0);

        for (ULONG i = 0; std::cmp_less(i, PH_EMENU_DX_EASE_SEGMENTS); i++)
        {
            double y1;
            double slope1;
            double v0;
            double v1;
            double m0;
            double m1;

            EMenuEvaluateEase(static_cast<double>(i + 1) / PH_EMENU_DX_EASE_SEGMENTS, &y1, &slope1);

            v0 = From + delta * y0;
            v1 = From + delta * y1;
            m0 = delta * slope0 / Duration;
            m1 = delta * slope1 / Duration;

            status = Animation->AddCubic(
                segment * i,
                static_cast<FLOAT>(v0),
                static_cast<FLOAT>(m0),
                static_cast<FLOAT>(3.0 * (v1 - v0) / (segment * segment) - (2.0 * m0 + m1) / segment),
                static_cast<FLOAT>(-2.0 * (v1 - v0) / (segment * segment * segment) + (m0 + m1) / (segment * segment))
                );

            if (HR_FAILED(status))
                return status;

            y0 = y1;
            slope0 = slope1;
        }
    }

    if (HR_FAILED(status))
        return status;

    status = Animation->End(Duration, To);

    return status;
}
#endif

HRESULT PH_EMENU_DX::CreateDCompShadowTree()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    return S_OK;
#else
    // Everything here is best effort: without the host or the shadow the menu
    // visual still renders, just without the elevation effect or entrance motion.
    LONG paddingPixels = this->GetSurfacePaddingPixels();
    LONG bodyWidth = this->GetBodyWidthPixels();
    LONG bodyHeight = this->GetBodyHeightPixels();

    if (HR_FAILED(this->DCompDevice->CreateVisual(&this->HostVisual)))
    {
        this->HostVisual = nullptr;
        this->OpenAnimationPending = FALSE;
        return S_OK;
    }

    this->HostVisual->QueryInterface(IID_PPV_ARGS(&this->HostVisual3));

#if PH_EMENU_DX_ENABLE_ANIMATIONS && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
    if (this->OpenAnimationPending)
    {
        FLOAT windowWidth = static_cast<FLOAT>(bodyWidth + paddingPixels * 2);
        FLOAT windowHeight = static_cast<FLOAT>(bodyHeight + paddingPixels * 2);
        BOOLEAN prepared = FALSE;

        // Start fully transparent and slightly small; StartOpenAnimation plays it
        // once the window is on screen.
        if (this->HostVisual3 && HR_SUCCESS(this->DCompDevice->CreateScaleTransform(&this->HostScaleTransform)))
        {
            prepared =
                HR_SUCCESS(this->HostScaleTransform->SetCenterX(windowWidth / 2.0f)) &&
                HR_SUCCESS(this->HostScaleTransform->SetCenterY(windowHeight / 2.0f)) &&
                HR_SUCCESS(this->HostScaleTransform->SetScaleX(PH_EMENU_DX_OPEN_SCALE_FROM)) &&
                HR_SUCCESS(this->HostScaleTransform->SetScaleY(PH_EMENU_DX_OPEN_SCALE_FROM)) &&
                HR_SUCCESS(this->HostVisual->SetTransform(this->HostScaleTransform)) &&
                HR_SUCCESS(this->HostVisual3->SetOpacity(0.0f));
        }

        if (!prepared)
        {
            if (this->HostVisual3)
                this->HostVisual3->SetOpacity(1.0f);
            if (this->HostScaleTransform)
            {
                this->HostVisual->SetTransform(static_cast<IDCompositionTransform*>(nullptr));
                this->HostScaleTransform->Release();
                this->HostScaleTransform = nullptr;
            }

            this->OpenAnimationPending = FALSE;
        }
    }
#endif

    if (this->ShadowEnabled)
    {
        HRESULT status;

        status = this->DCompDevice->CreateVisual(&this->ShadowVisual);

        // The surface covers the menu plus the padding so the blurred output can
        // never be clipped by the bounds of the visual.
        if (HR_FAILED(status))
            goto CleanupExit;

        status = this->DCompDevice->CreateSurface(
            static_cast<UINT>(bodyWidth + paddingPixels * 2),
            static_cast<UINT>(bodyHeight + paddingPixels * 2),
            DXGI_FORMAT_B8G8R8A8_UNORM,
            DXGI_ALPHA_MODE_PREMULTIPLIED,
            &this->ShadowSurface
            );

        if (HR_FAILED(status))
            goto CleanupExit;

        status = this->DrawShadowSurface();

        if (HR_FAILED(status))
            goto CleanupExit;

        status = this->ShadowVisual->SetContent(this->ShadowSurface);

        if (HR_FAILED(status))
            goto CleanupExit;

        status = this->ShadowVisual->SetOffsetX(0.0f);

        if (HR_FAILED(status))
            goto CleanupExit;

        status = this->ShadowVisual->SetOffsetY(static_cast<FLOAT>(static_cast<LONG>(PH_EMENU_DX_DC_SHADOW_OFFSET_Y * this->Scale)));

CleanupExit:
        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: Shadow setup failed with 0x%08x\n", status);

            if (this->ShadowSurface)
            {
                this->ShadowSurface->Release();
                this->ShadowSurface = nullptr;
            }
            if (this->ShadowVisual)
            {
                this->ShadowVisual->Release();
                this->ShadowVisual = nullptr;
            }
        }
    }

    return S_OK;
#endif
}

VOID PH_EMENU_DX::DestroyDCompShadowTree()
{
#ifndef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    if (this->ShadowSurface)
    {
        this->ShadowSurface->Release();
        this->ShadowSurface = nullptr;
    }
    if (this->ShadowVisual)
    {
        this->ShadowVisual->Release();
        this->ShadowVisual = nullptr;
    }
    if (this->HostScaleTransform)
    {
        this->HostScaleTransform->Release();
        this->HostScaleTransform = nullptr;
    }
    if (this->HostVisual3)
    {
        this->HostVisual3->Release();
        this->HostVisual3 = nullptr;
    }
    if (this->HostVisual)
    {
        this->HostVisual->Release();
        this->HostVisual = nullptr;
    }
#endif
}

#if !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) || defined(PH_EMENU_DX_ENABLE_DROPSHADOW)
/**
 * Creates the shadow effect of the menu, with the menu-shaped mask as its input.
 *
 * \param Effect A variable which receives the effect.
 * \return HRESULT Successful or errant status.
 */
HRESULT PH_EMENU_DX::CreateShadowEffect(
    _Out_ ID2D1Effect** Effect
    )
{
    HRESULT status;
    ComPtr<ID2D1Bitmap1> maskBitmap;
    ComPtr<ID2D1Image> previousTarget;
    ComPtr<ID2D1SolidColorBrush> maskBrush;
    ComPtr<ID2D1Effect> shadowEffect;
    FLOAT previousDpiX;
    FLOAT previousDpiY;
    const LONG paddingPixels = this->GetSurfacePaddingPixels();
    const LONG bodyWidth = this->GetBodyWidthPixels();
    const LONG bodyHeight = this->GetBodyHeightPixels();
    const LONG shadowWidth = bodyWidth + paddingPixels * 2;
    const LONG shadowHeight = bodyHeight + paddingPixels * 2;
    const FLOAT spreadPixels = static_cast<FLOAT>(static_cast<LONG>(PH_EMENU_DX_DC_SHADOW_SPREAD * this->Scale));
    const D2D1_RECT_F maskRect = D2D1::RectF(
        static_cast<FLOAT>(paddingPixels) - spreadPixels,
        static_cast<FLOAT>(paddingPixels) - spreadPixels,
        static_cast<FLOAT>(paddingPixels + bodyWidth) + spreadPixels,
        static_cast<FLOAT>(paddingPixels + bodyHeight) + spreadPixels
        );
    // A dark desktop and dark menu swallow a light-theme shadow, so it needs more weight.
    const D2D1_VECTOR_4F shadowColor = { .x = 0.0f, .y = 0.0f, .z = 0.0f, .w = this->IsDarkMode ? PH_EMENU_DX_DC_SHADOW_OPACITY_DARK : PH_EMENU_DX_DC_SHADOW_OPACITY };

    *Effect = nullptr;

    // The blur is rendered into the surface once instead of being a live composition
    // effect. DWM re-evaluates a visual effect for every dirty rect beneath it (hover
    // redraws of this menu or of the parent under the shadow), which makes the shadow
    // flicker and tear, and the effect can be missing from the first frames on screen.

    // Rasterize the menu-shaped mask with the resource context; it has no
    // DirectComposition drawing session of its own. Everything is in device pixels:
    // the visual offsets and the blur's standard deviation are pixel based too.
    status = this->D2DDeviceContext->CreateBitmap(
        D2D1::SizeU(static_cast<UINT32>(shadowWidth), static_cast<UINT32>(shadowHeight)),
        nullptr,
        0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &maskBitmap
        );

    if (HR_FAILED(status))
        return status;

    // Only the alpha channel feeds the shadow, so the mask is opaque and matches the menu geometry exactly.
    status = this->D2DDeviceContext->CreateSolidColorBrush(D2D1::ColorF(D2D1::ColorF::White), &maskBrush);

    if (HR_FAILED(status))
        return status;

    status = this->D2DDeviceContext->CreateEffect(CLSID_D2D1Shadow, &shadowEffect);

    if (HR_FAILED(status))
        return status;

    shadowEffect->SetInput(0, maskBitmap.Get());
    status = shadowEffect->SetValue(D2D1_SHADOW_PROP_BLUR_STANDARD_DEVIATION, PH_EMENU_DX_DC_SHADOW_BLUR_RADIUS * this->Scale / 3.0f);

    if (HR_FAILED(status))
        return status;

    status = shadowEffect->SetValue(D2D1_SHADOW_PROP_COLOR, shadowColor);

    if (HR_FAILED(status))
        return status;

    status = shadowEffect->SetValue(D2D1_SHADOW_PROP_OPTIMIZATION, D2D1_SHADOW_OPTIMIZATION_QUALITY);

    if (HR_FAILED(status))
        return status;

    this->D2DDeviceContext->GetTarget(&previousTarget);
    this->D2DDeviceContext->GetDpi(&previousDpiX, &previousDpiY);
    this->D2DDeviceContext->SetTarget(maskBitmap.Get());
    this->D2DDeviceContext->SetDpi(PH_EMENU_DX_DPI_BASE, PH_EMENU_DX_DPI_BASE);
    this->D2DDeviceContext->BeginDraw();
    this->D2DDeviceContext->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());
    this->D2DDeviceContext->Clear(PH_EMENU_DX_COLOR_TRANSPARENT);

    if (FlagOn(this->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS))
    {
        this->D2DDeviceContext->FillRectangle(&maskRect, maskBrush.Get());
    }
    else
    {
        ComPtr<ID2D1Geometry> maskGeometry;
        const FLOAT maskRadius = this->Metrics->RoundedCorner * this->Scale + spreadPixels;

        if (HR_SUCCESS(this->CreateMenuGeometry(maskRect, maskRadius, &maskGeometry)))
        {
            this->D2DDeviceContext->FillGeometry(maskGeometry.Get(), maskBrush.Get());
        }
        else
        {
            const D2D1_ROUNDED_RECT maskRoundedRect = D2D1::RoundedRect(maskRect, maskRadius, maskRadius);
            this->D2DDeviceContext->FillRoundedRectangle(&maskRoundedRect, maskBrush.Get());
        }
    }

    status = this->EndDrawRestore(previousTarget.Get(), previousDpiX, previousDpiY);

    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Shadow mask draw failed with 0x%08x\n", status);
        return status;
    }

    *Effect = shadowEffect.Detach();
    return S_OK;
}

HRESULT PH_EMENU_DX::DrawShadowSurface()
{
    HRESULT status;
    ComPtr<ID2D1Image> previousTarget;
    ComPtr<ID2D1SolidColorBrush> clearBrush;
    ComPtr<ID2D1Effect> shadowEffect;
    FLOAT previousDpiX;
    FLOAT previousDpiY;
    POINT offset;
    const LONG paddingPixels = this->GetSurfacePaddingPixels();
    const LONG shadowWidth = this->GetBodyWidthPixels() + paddingPixels * 2;
    const LONG shadowHeight = this->GetBodyHeightPixels() + paddingPixels * 2;

    status = this->CreateShadowEffect(&shadowEffect);

    if (HR_FAILED(status))
        return status;

    status = this->D2DDeviceContext->CreateSolidColorBrush(PH_EMENU_DX_COLOR_TRANSPARENT, &clearBrush);

    if (HR_FAILED(status))
        return status;

    // Blur the mask into the shadow surface.
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<ICompositionDrawingSurfaceInterop> surfaceInterop;
    status = this->ShadowSurface->QueryInterface(IID_PPV_ARGS(&surfaceInterop));
    if (HR_FAILED(status))
        return status;
#else
    auto* surfaceInterop = this->ShadowSurface;
#endif

    ComPtr<IDXGISurface> dxgiSurface;
    ComPtr<ID2D1Bitmap1> surfaceBitmap;
    status = surfaceInterop->BeginDraw(nullptr, IID_PPV_ARGS(&dxgiSurface), &offset);
    if (HR_FAILED(status))
        return status;

    status = this->D2DDeviceContext->CreateBitmapFromDxgiSurface(
        dxgiSurface.Get(),
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &surfaceBitmap);
    if (HR_FAILED(status))
    {
        surfaceInterop->EndDraw();
        return status;
    }

    const D2D1_RECT_F surfaceRect = D2D1::RectF(
        static_cast<FLOAT>(offset.x),
        static_cast<FLOAT>(offset.y),
        static_cast<FLOAT>(offset.x + shadowWidth),
        static_cast<FLOAT>(offset.y + shadowHeight)
        );

    this->D2DDeviceContext->GetTarget(&previousTarget);
    this->D2DDeviceContext->GetDpi(&previousDpiX, &previousDpiY);
    this->D2DDeviceContext->SetTarget(surfaceBitmap.Get());
    this->D2DDeviceContext->SetDpi(PH_EMENU_DX_DPI_BASE, PH_EMENU_DX_DPI_BASE);
    this->D2DDeviceContext->BeginDraw();
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());

    // BeginDraw returns a shared composition atlas surface; clip all drawing and
    // clear only our surface rectangle so neighboring atlas slots are untouched.
    this->D2DDeviceContext->PushAxisAlignedClip(&surfaceRect, D2D1_ANTIALIAS_MODE_ALIASED);

    this->D2DDeviceContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    this->D2DDeviceContext->FillRectangle(&surfaceRect, clearBrush.Get());
    this->D2DDeviceContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);

    this->D2DDeviceContext->DrawImage(shadowEffect.Get(), D2D1::Point2F(static_cast<FLOAT>(offset.x), static_cast<FLOAT>(offset.y)));
    this->ExcludeOccludersFromShadow(offset);

    this->D2DDeviceContext->PopAxisAlignedClip();

    status = this->EndDrawRestore(previousTarget.Get(), previousDpiX, previousDpiY);

    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Shadow surface draw failed with 0x%08x\n", status);
        surfaceInterop->EndDraw();
        return status;
    }

    status = surfaceInterop->EndDraw();

    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Shadow surface EndDraw failed with 0x%08x\n", status);
    }

    return status;
}

// A submenu window overlaps its parent menus, so its shadow would darken their edge.
// The shadow is a static bitmap, so the parent bodies are cut out of the bitmap itself
// (with their rounded corners) instead of with a window region, which DWM applies out
// of step with the composition. The submenu's own body is a separate visual above the
// shadow, so the part of it that overlaps a parent still sits on top. The surfaces the
// menu was opened from (the menu bar, toolbar menu bar or button) are cut out the same
// way, matching the shadow of the #32768 menu class (PhUpdateWindowShadow).
VOID PH_EMENU_DX::ExcludeOccludersFromShadow(
    _In_ POINT Offset
    )
{
    ComPtr<ID2D1SolidColorBrush> clearBrush;
    PPH_EMENU_DX rootContext;
    RECT ownerRects[8];
    ULONG ownerCount;
    RECT windowRect;
    FLOAT originX;
    FLOAT originY;

    if (!GetWindowRect(this->MenuWindow, &windowRect))
        return;
    if (HR_FAILED(this->D2DDeviceContext->CreateSolidColorBrush(PH_EMENU_DX_COLOR_TRANSPARENT, &clearBrush)))
        return;

    // Screen pixels to shadow surface pixels: the surface update starts at Offset and
    // the shadow visual is moved down by the shadow offset.
    originX = static_cast<FLOAT>(Offset.x - windowRect.left);
    originY = static_cast<FLOAT>(Offset.y - windowRect.top - static_cast<LONG>(PH_EMENU_DX_DC_SHADOW_OFFSET_Y * this->Scale));

    // Copy replaces the shadow pixels with transparency instead of blending over them.
    this->D2DDeviceContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_COPY);
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Translation(originX, originY));

    // Submenus are owned by their parent menu, so the surfaces come from the root
    // menu's owner. The menu window never activates, so the button that opened the
    // menu keeps the focus.
    for (rootContext = this; rootContext->ParentContext; rootContext = rootContext->ParentContext)
        NOTHING;

    ownerCount = PhGetWindowShadowOwnerOccluders(
        rootContext->OwnerWindow,
        GetFocus(),
        ownerRects,
        std::size(ownerRects)
        );

    const LONG paddingPixels = this->GetSurfacePaddingPixels();
    RECT menuBodyRect =
    {
        windowRect.left + paddingPixels,
        windowRect.top + paddingPixels,
        windowRect.right - paddingPixels,
        windowRect.bottom - paddingPixels
    };

    for (ULONG i = 0; std::cmp_less(i, ownerCount); i++)
    {
        RECT overlapRect;

        // Only exclude owner chrome (menu bar, toolbar, button) when the popup is
        // anchored adjacent to it, not when a context menu extends over it.
        if (PhIntersectRect(&overlapRect, &menuBodyRect, &ownerRects[i]) &&
            (overlapRect.right - overlapRect.left) > 2 &&
            (overlapRect.bottom - overlapRect.top) > 2)
        {
            continue;
        }

        D2D1_RECT_F ownerRect = D2D1::RectF(
            static_cast<FLOAT>(ownerRects[i].left),
            static_cast<FLOAT>(ownerRects[i].top),
            static_cast<FLOAT>(ownerRects[i].right),
            static_cast<FLOAT>(ownerRects[i].bottom)
            );

        this->D2DDeviceContext->FillRectangle(&ownerRect, clearBrush.Get());
    }

    for (PPH_EMENU_DX parent = this->ParentContext; parent; parent = parent->ParentContext)
    {
        RECT parentRect;
        LONG parentPadding;
        D2D1_RECT_F bodyRect;

        if (!parent->MenuWindow || !GetWindowRect(parent->MenuWindow, &parentRect))
            continue;

        // The shadow padding belongs to the parent window but not to its menu.
        parentPadding = parent->GetSurfacePaddingPixels();
        bodyRect = D2D1::RectF(
            static_cast<FLOAT>(parentRect.left + parentPadding),
            static_cast<FLOAT>(parentRect.top + parentPadding),
            static_cast<FLOAT>(parentRect.right - parentPadding),
            static_cast<FLOAT>(parentRect.bottom - parentPadding)
            );

        if (FlagOn(parent->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS))
        {
            this->D2DDeviceContext->FillRectangle(&bodyRect, clearBrush.Get());
        }
        else
        {
            ComPtr<ID2D1Geometry> parentGeometry;
            const FLOAT radius = parent->Metrics->RoundedCorner * parent->Scale;
            if (HR_SUCCESS(this->CreateMenuGeometry(bodyRect, radius, parent->FlatSide, &parentGeometry)))
                this->D2DDeviceContext->FillGeometry(parentGeometry.Get(), clearBrush.Get());
            else
                this->D2DDeviceContext->FillRoundedRectangle(D2D1::RoundedRect(bodyRect, radius, radius), clearBrush.Get());
        }
    }

    this->D2DDeviceContext->SetPrimitiveBlend(D2D1_PRIMITIVE_BLEND_SOURCE_OVER);
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());
}
#endif

VOID PH_EMENU_DX::StartOpenAnimation()
{
#if PH_EMENU_DX_ENABLE_ANIMATIONS && !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
    ComPtr<IDCompositionAnimation> opacityAnimation;
    ComPtr<IDCompositionAnimation> scaleXAnimation;
    ComPtr<IDCompositionAnimation> scaleYAnimation;
    HRESULT status;

    if (!this->OpenAnimationPending)
        return;

    this->OpenAnimationPending = FALSE;

    if (!this->HostVisual3 || !this->HostScaleTransform)
        return;

    status = this->DCompDevice->CreateAnimation(&opacityAnimation);

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->DCompDevice->CreateAnimation(&scaleXAnimation);

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->DCompDevice->CreateAnimation(&scaleYAnimation);

    if (HR_FAILED(status))
        goto CleanupExit;

    // Opacity and scale are applied to the host, so the shadow and the menu
    // content always fade and scale together.
    status = EMenuBuildAnimation(opacityAnimation.Get(), 0.0f, 1.0f, PH_EMENU_DX_OPEN_FADE_DURATION, TRUE);

    if (HR_FAILED(status))
        goto CleanupExit;

    status = EMenuBuildAnimation(scaleXAnimation.Get(), PH_EMENU_DX_OPEN_SCALE_FROM, 1.0f, PH_EMENU_DX_OPEN_SCALE_DURATION, TRUE);

    if (HR_FAILED(status))
        goto CleanupExit;

    status = EMenuBuildAnimation(scaleYAnimation.Get(), PH_EMENU_DX_OPEN_SCALE_FROM, 1.0f, PH_EMENU_DX_OPEN_SCALE_DURATION, TRUE);

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->HostVisual3->SetOpacity(opacityAnimation.Get());

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->HostScaleTransform->SetScaleX(scaleXAnimation.Get());

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->HostScaleTransform->SetScaleY(scaleYAnimation.Get());

CleanupExit:
    if (HR_FAILED(status))
    {
        // Never leave the menu invisible if the animation could not be set up.
        this->HostVisual3->SetOpacity(1.0f);
        this->HostScaleTransform->SetScaleX(1.0f);
        this->HostScaleTransform->SetScaleY(1.0f);
    }

    this->DCompDevice->Commit();
#endif
}

VOID PH_EMENU_DX::PlayCloseAnimation()
{
#if PH_EMENU_DX_ENABLE_ANIMATIONS && !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) && defined(PH_EMENU_DX_ENABLE_HOST_ANIMATION)
    ComPtr<IDCompositionAnimation> opacityAnimation;

    // Only the root plays the exit: submenus are torn down before it and stacking
    // a fade per level would delay the selected command.
    if (this->IsSubMenu || !this->AnimationsEnabled || !this->HostVisual3 || !this->DCompDevice || !this->MenuWindow)
        return;
    if (!IsWindowVisible(this->MenuWindow))
        return;

    if (HR_SUCCESS(this->DCompDevice->CreateAnimation(&opacityAnimation)) &&
        HR_SUCCESS(EMenuBuildAnimation(opacityAnimation.Get(), 1.0f, 0.0f, PH_EMENU_DX_CLOSE_FADE_DURATION, FALSE)) &&
        HR_SUCCESS(this->HostVisual3->SetOpacity(opacityAnimation.Get())) &&
        HR_SUCCESS(this->DCompDevice->Commit()))
    {
        // Keep the window alive until the compositor has presented the close fade.
        PhDCompWaitForCompositorClock(static_cast<ULONG>(PH_EMENU_DX_CLOSE_FADE_DURATION * 1000.0) + 16);
    }
#endif
}

HRESULT PH_EMENU_DX::CommitDCompDevice() const
{
#ifndef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    return this->DCompDevice->Commit();
#else
    return S_OK;
#endif
}

BOOLEAN PH_EMENU_DX::RecoverFromDeviceLost()
{
    HRESULT status;

    // Every open menu observes the removal. Only the first one (still on the
    // current generation) drops the shared objects; the rest just rebuild so
    // they don't tear down devices another menu has already recreated.
    PhAcquireQueuedLockExclusive(&SharedLock);
    if (std::cmp_equal(this->ResourceGeneration, SharedGeneration))
    {
        ReleaseSharedResources();
    }
    PhReleaseQueuedLockExclusive(&SharedLock);

    this->ReleaseCachedLayouts();
    this->ReleaseResources();

    status = this->InitializeTextFormats();

    if (HR_FAILED(status))
        goto FailExit;

    this->RebuildTextLayouts();

    status = this->CreateResources();

    if (HR_FAILED(status))
        goto FailExit;

    status = this->InitializeBrushes();

    if (HR_FAILED(status))
        goto FailExit;

    return TRUE;

FailExit:
    // Close the menu cleanly instead of leaving an unrecoverable window on screen.
    this->CloseSubMenuChain();
    this->ExitLoop = TRUE;
    if (this->MenuWindow)
        PostMessage(this->MenuWindow, WM_NULL, 0, 0);
    return FALSE;
}

VOID PH_EMENU_DX::CommitUpdate()
{
    HRESULT status = S_OK;
    BOOLEAN recovered = FALSE;

    if (!this->D3DDevice || !this->D2DDeviceContext || !this->BackgroundBrush || !this->TextBrush || !this->ShortcutBrush || !this->HoverBrush || !this->BorderBrush || !this->SeparatorBrush)
        return;

    // Check for device removal, hang, or reset.
    {
#ifdef PH_EMENU_DX_ENABLE_D3D12
        status = this->D3D12Device ? this->D3D12Device->GetDeviceRemovedReason() : E_UNEXPECTED;
#else
        ComPtr<ID3D11Device> d3d11Device;
        if (HR_SUCCESS(this->D3DDevice->QueryInterface(IID_PPV_ARGS(&d3d11Device))))
        {
            status = d3d11Device->GetDeviceRemovedReason();
        }
        else
        {
            ComPtr<ID3D10Device> d3d10Device;
            if (HR_SUCCESS(this->D3DDevice->QueryInterface(IID_PPV_ARGS(&d3d10Device))))
            {
                status = d3d10Device->GetDeviceRemovedReason();
            }
        }
#endif
        if (HR_FAILED(status))
        {
            if (!this->RecoverFromDeviceLost())
                return;

            recovered = TRUE;
        }
    }

    status = this->DrawDCompMenuSurface();

    if (std::cmp_equal(status, D2DERR_RECREATE_TARGET) && !recovered)
    {
        if (!this->RecoverFromDeviceLost())
            return;

        status = this->DrawDCompMenuSurface();
    }

    if (HR_FAILED(status))
        goto CleanupExit;

    status = this->CommitDCompDevice();

CleanupExit:
    if (HR_FAILED(status))
    {
        dprintf("PhEMenuDx: Surface update failed with 0x%08x\n", status);
    }
}

VOID PH_EMENU_DX::Render() const
{
    D2D1::Matrix3x2F baseTransform;
    this->D2DDeviceContext->GetTransform(&baseTransform);

    // Determine background transparency based on theme (Acrylic or Opaque)
    const FLOAT alpha = this->IsAcrylic
        ? (this->IsDarkMode ? PH_EMENU_DX_ACRYLIC_TINT_ALPHA_DARK : PH_EMENU_DX_ACRYLIC_TINT_ALPHA_LIGHT)
        : PH_EMENU_DX_OPAQUE_ALPHA_LEVEL;

    const D2D1_RECT_F rect = D2D1::RectF(0.0f, 0.0f, this->Width, this->Height);
    const D2D1_ROUNDED_RECT roundedRect = D2D1::RoundedRect(rect, this->Metrics->RoundedCorner, this->Metrics->RoundedCorner);
    const BOOLEAN noRound = BooleanFlagOn(this->Flags, PH_EMENU_SHOW_NO_ROUND_CORNERS);
    BOOLEAN layerPushed = FALSE;

    D2D1_TEXT_ANTIALIAS_MODE textAntialiasMode = D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE;
    D2D1_LAYER_OPTIONS layerOptions = D2D1_LAYER_OPTIONS_NONE;

    if (!this->IsAcrylic)
    {
        BOOL fontSmoothing = FALSE;
        UINT smoothingType = 0;

        if (PhGetSystemParametersInfo(SPI_GETFONTSMOOTHING, 0, &fontSmoothing, 0) &&
            fontSmoothing &&
            PhGetSystemParametersInfo(SPI_GETFONTSMOOTHINGTYPE, 0, &smoothingType, 0) &&
            smoothingType == FE_FONTSMOOTHINGCLEARTYPE)
        {
            textAntialiasMode = D2D1_TEXT_ANTIALIAS_MODE_CLEARTYPE;
            layerOptions = D2D1_LAYER_OPTIONS_INITIALIZE_FOR_CLEARTYPE;
        }
    }

    this->D2DDeviceContext->SetTextAntialiasMode(textAntialiasMode);

    // Clear the render target with transparency
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());
    this->D2DDeviceContext->Clear(PH_EMENU_DX_COLOR_TRANSPARENT);
    this->D2DDeviceContext->SetTransform(baseTransform);

    if (!noRound && this->ClipGeometry)
    {
        // Use a layer for high-quality rounded clipping if available
        const D2D1_LAYER_PARAMETERS layerParams = D2D1::LayerParameters(
            D2D1::InfiniteRect(),
            this->ClipGeometry,
            D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
            D2D1::IdentityMatrix(),
            1.0f,
            nullptr,
            layerOptions
            );
        this->D2DDeviceContext->PushLayer(&layerParams, nullptr);
        layerPushed = TRUE;
    }

    // Draw the menu background
    if (alpha > PH_EMENU_DX_ALPHA_THRESHOLD && this->BackgroundBrush)
    {
        if (noRound || layerPushed)
        {
            this->D2DDeviceContext->FillRectangle(&rect, this->BackgroundBrush);
        }
        else
        {
            this->D2DDeviceContext->FillRoundedRectangle(&roundedRect, this->BackgroundBrush);
        }
    }

    // Set up clipping for the scrollable area
    FLOAT clipTop = 0.0f;
    FLOAT clipBottom = this->Height;

    if (this->ScrollViewTotalHeight > this->Height)
    {
        if (this->ScrollOffset > 0)
            clipTop = this->ItemHeight;
        if (this->ScrollOffset < (this->ScrollViewTotalHeight - this->Height))
            clipBottom = this->Height - this->ItemHeight;
    }

    D2D1_RECT_F clipRect = D2D1::RectF(0, clipTop, this->Width, clipBottom);
    this->D2DDeviceContext->PushAxisAlignedClip(clipRect, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    // Apply scroll translation for item rendering
    this->D2DDeviceContext->SetTransform(baseTransform * D2D1::Matrix3x2F::Translation(0.0f, -this->ScrollOffset));

    FLOAT y = this->VerticalPadding;

    // Render each menu item

    for (ULONG i = 0; std::cmp_less(i, this->Menu->Items->Count); i++)
    {
        PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);
        FLOAT currentHeight = FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight;

        // Skip items that are outside the visible scroll region

        if (y + currentHeight >= this->ScrollOffset && y <= this->ScrollOffset + this->Height)
        {
            FLOAT hoverMargin = roundf(this->Metrics->HoverMargin * this->Scale) / this->Scale;
            D2D1_RECT_F itemRect = D2D1::RectF(hoverMargin, y, this->Width - hoverMargin, y + currentHeight);

            // Draw hover highlight if applicable

            if (item == this->HoverItem && !FlagOn(item->Flags, PH_EMENU_DISABLED))
            {
                if (noRound)
                {
                    this->D2DDeviceContext->FillRectangle(&itemRect, this->HoverBrush);
                }
                else
                {
                    D2D1_ROUNDED_RECT roundedHover = D2D1::RoundedRect(itemRect, this->Metrics->HoverCorner, this->Metrics->HoverCorner);
                    this->D2DDeviceContext->FillRoundedRectangle(&roundedHover, this->HoverBrush);
                }
            }

            // Draw separator or item content

            if (FlagOn(item->Flags, PH_EMENU_SEPARATOR))
            {
                // Whole device pixels, centered on a pixel boundary, so the line stays sharp.
                FLOAT lineWidth = this->Metrics->SeparatorWidth * this->HairlineWidth;
                FLOAT lineY = (floorf((y + currentHeight / PH_EMENU_DX_HALF_FACTOR - lineWidth / PH_EMENU_DX_HALF_FACTOR) * this->Scale) / this->Scale) + lineWidth / PH_EMENU_DX_HALF_FACTOR;

                this->D2DDeviceContext->DrawLine(D2D1::Point2F(this->Metrics->SeparatorInset, lineY), D2D1::Point2F(this->Width - this->Metrics->SeparatorInset, lineY), this->SeparatorBrush, lineWidth);
            }
            else
            {
                // Handle icon/bitmap creation and rendering

                if (std::cmp_less(i, this->LayoutCount) && this->ItemBitmaps && !this->ItemBitmaps[i] && (!this->ItemBitmapFailed || !this->ItemBitmapFailed[i]) && item->Bitmap)
                {
                    HRESULT bitmapStatus;

                    // Bitmap and Icon share storage in PH_EMENU_ITEM. PhShowEMenu callers
                    // supply HBITMAPs; anything that isn't a GDI bitmap is treated as an icon.
                    if (std::cmp_equal(GetObjectType(item->Bitmap), OBJ_BITMAP))
                    {
                        bitmapStatus = this->CreateBitmapFromHBitmap(item->Bitmap, &this->ItemBitmaps[i]);
                    }
                    else
                    {
                        bitmapStatus = this->CreateBitmapFromIcon(item->Icon, &this->ItemBitmaps[i]);
                    }

                    if (HR_FAILED(bitmapStatus) && this->ItemBitmapFailed)
                    {
                        this->ItemBitmapFailed[i] = TRUE;
                    }
                }

                if (std::cmp_less(i, this->LayoutCount) && this->ItemBitmaps && this->ItemBitmaps[i])
                {
                    D2D1_RECT_F iconRect = D2D1::RectF(this->Metrics->IconLeft, y + (currentHeight - this->Metrics->IconSize) / PH_EMENU_DX_HALF_FACTOR, this->Metrics->IconLeft + this->Metrics->IconSize, y + (currentHeight + this->Metrics->IconSize) / PH_EMENU_DX_HALF_FACTOR);

                    // The icon takes the place of the check mark, so a checked item gets
                    // a box behind its icon like the built-in menu.
                    if (FlagOn(item->Flags, PH_EMENU_CHECKED))
                    {
                        D2D1_RECT_F checkBoxRect = D2D1::RectF(
                            iconRect.left - PH_EMENU_DX_ICON_CHECK_MARGIN,
                            iconRect.top - PH_EMENU_DX_ICON_CHECK_MARGIN,
                            iconRect.right + PH_EMENU_DX_ICON_CHECK_MARGIN,
                            iconRect.bottom + PH_EMENU_DX_ICON_CHECK_MARGIN
                            );

                        if (noRound)
                        {
                            this->D2DDeviceContext->FillRectangle(&checkBoxRect, this->HoverBrush);
                            this->D2DDeviceContext->DrawRectangle(&checkBoxRect, this->BorderBrush, this->HairlineWidth);
                        }
                        else
                        {
                            D2D1_ROUNDED_RECT checkRect = D2D1::RoundedRect(
                                checkBoxRect,
                                this->Metrics->HoverCorner,
                                this->Metrics->HoverCorner
                                );

                            this->D2DDeviceContext->FillRoundedRectangle(&checkRect, this->HoverBrush);
                            this->D2DDeviceContext->DrawRoundedRectangle(&checkRect, this->BorderBrush, this->HairlineWidth);
                        }
                    }

                    this->D2DDeviceContext->DrawBitmap(
                        this->ItemBitmaps[i],
                        &iconRect,
                        FlagOn(item->Flags, PH_EMENU_DISABLED) ? PH_EMENU_DX_DISABLED_ICON_OPACITY : PH_EMENU_DX_FULL_OPACITY
                        );
                }
                else if (FlagOn(item->Flags, PH_EMENU_CHECKED))
                {
                    // Draw checkmark or radio dot

                    ID2D1SolidColorBrush* checkBrush = FlagOn(item->Flags, PH_EMENU_DISABLED) ? this->ShortcutBrush : this->TextBrush;

                    if (FlagOn(item->Flags, PH_EMENU_RADIOCHECK))
                    {
                        D2D1_ELLIPSE dot = D2D1::Ellipse(D2D1::Point2F(this->Metrics->IconLeft + this->Metrics->IconSize / PH_EMENU_DX_HALF_FACTOR, y + currentHeight / PH_EMENU_DX_HALF_FACTOR), PH_EMENU_DX_RADIO_DOT_RADIUS, PH_EMENU_DX_RADIO_DOT_RADIUS);

                        this->D2DDeviceContext->FillEllipse(&dot, checkBrush);
                    }
                    else
                    {
                        // Centered on the icon box so checks line up with item icons.
                        FLOAT checkCenter = this->Metrics->IconLeft + this->Metrics->IconSize / PH_EMENU_DX_HALF_FACTOR;
                        D2D1_POINT_2F p1 = D2D1::Point2F(checkCenter - PH_EMENU_DX_ARROW_SIZE * 1.5f, y + currentHeight / PH_EMENU_DX_HALF_FACTOR);
                        D2D1_POINT_2F p2 = D2D1::Point2F(checkCenter - PH_EMENU_DX_ARROW_SIZE * 0.5f, y + currentHeight / PH_EMENU_DX_HALF_FACTOR + PH_EMENU_DX_ARROW_SIZE);
                        D2D1_POINT_2F p3 = D2D1::Point2F(checkCenter + PH_EMENU_DX_ARROW_SIZE * 1.5f, y + currentHeight / PH_EMENU_DX_HALF_FACTOR - PH_EMENU_DX_ARROW_SIZE);
                        this->D2DDeviceContext->DrawLine(p1, p2, checkBrush, PH_EMENU_DX_CHECK_LINE_WIDTH);
                        this->D2DDeviceContext->DrawLine(p2, p3, checkBrush, PH_EMENU_DX_CHECK_LINE_WIDTH);
                    }
                }

                // Render item text and shortcut layouts
                if (item->Text)
                {
                    if (std::cmp_less(i, this->LayoutCount) && this->TextLayouts && this->TextLayouts[i])
                    {
                        D2D1_POINT_2F origin = D2D1::Point2F(this->Metrics->TextLeft, y + (currentHeight - this->TextMetrics[i].height) / PH_EMENU_DX_HALF_FACTOR);

                        this->D2DDeviceContext->DrawTextLayout(
                            origin,
                            this->TextLayouts[i],
                            FlagOn(item->Flags, PH_EMENU_DISABLED) ? this->ShortcutBrush : this->TextBrush
                            );
                    }

                    if (std::cmp_less(i, this->LayoutCount) && this->ShortcutLayouts && this->ShortcutLayouts[i])
                    {
                        // Shortcuts are right-aligned, like the built-in menu.
                        D2D1_POINT_2F origin = D2D1::Point2F(this->Width - this->Metrics->ShortcutRightMargin - this->ShortcutMetrics[i].width, y + (currentHeight - this->ShortcutMetrics[i].height) / PH_EMENU_DX_HALF_FACTOR);

                        // ShortcutBrush is also the disabled text color.
                        this->D2DDeviceContext->DrawTextLayout(
                            origin,
                            this->ShortcutLayouts[i],
                            this->Metrics->ShortcutColorIsText && !FlagOn(item->Flags, PH_EMENU_DISABLED) ? this->TextBrush : this->ShortcutBrush
                            );
                    }
                }

                // Draw submenu indicator arrow
                if (item->Items && std::cmp_greater(item->Items->Count, 0))
                {
                    ID2D1SolidColorBrush* arrowBrush = FlagOn(item->Flags, PH_EMENU_DISABLED) ? this->ShortcutBrush : this->TextBrush;
                    D2D1_POINT_2F p1 = D2D1::Point2F(this->Width - this->Metrics->ArrowRightMargin, y + currentHeight / PH_EMENU_DX_HALF_FACTOR - PH_EMENU_DX_CHEVRON_SIZE);
                    D2D1_POINT_2F p2 = D2D1::Point2F(this->Width - this->Metrics->ArrowTipMargin, y + currentHeight / PH_EMENU_DX_HALF_FACTOR);
                    D2D1_POINT_2F p3 = D2D1::Point2F(this->Width - this->Metrics->ArrowRightMargin, y + currentHeight / PH_EMENU_DX_HALF_FACTOR + PH_EMENU_DX_CHEVRON_SIZE);
                    this->D2DDeviceContext->DrawLine(p1, p2, arrowBrush, this->HairlineWidth);
                    this->D2DDeviceContext->DrawLine(p2, p3, arrowBrush, this->HairlineWidth);
                }
            }
        }
        y += currentHeight;
    }

    // Restore original transform and remove clipping
    this->D2DDeviceContext->SetTransform(baseTransform);
    this->D2DDeviceContext->PopAxisAlignedClip();

    // Draw scroll indicator arrows if the content is larger than the window
    if (this->ScrollViewTotalHeight > this->Height)
    {
        constexpr FLOAT arrowSize = PH_EMENU_DX_SCROLL_ARROW_SIZE;
        constexpr FLOAT arrowPadding = PH_EMENU_DX_SCROLL_ARROW_PADDING;
        ID2D1PathGeometry* pathGeometry = nullptr;
        ID2D1GeometrySink* geometrySink = nullptr;

        if (this->ScrollOffset > 0)
        {
            if (this->HoverUpArrow)
            {
                D2D1_RECT_F arrowRect = D2D1::RectF(0, 0, this->Width, this->ItemHeight);
                this->D2DDeviceContext->FillRectangle(&arrowRect, this->HoverBrush);
            }

            if (HR_SUCCESS(this->D2DFactory->CreatePathGeometry(&pathGeometry)))
            {
                if (HR_SUCCESS(pathGeometry->Open(&geometrySink)))
                {
                    D2D1_POINT_2F p1 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR, arrowPadding + arrowSize / PH_EMENU_DX_HALF_FACTOR);
                    D2D1_POINT_2F p2 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR - arrowSize, arrowPadding + arrowSize * PH_EMENU_DX_ARROW_SIZE_FACTOR);
                    D2D1_POINT_2F p3 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR + arrowSize, arrowPadding + arrowSize * PH_EMENU_DX_ARROW_SIZE_FACTOR);

                    geometrySink->BeginFigure(p1, D2D1_FIGURE_BEGIN_FILLED);
                    geometrySink->AddLine(p2);
                    geometrySink->AddLine(p3);
                    geometrySink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    geometrySink->Close();
                    geometrySink->Release();
                }

                this->D2DDeviceContext->FillGeometry(pathGeometry, this->TextBrush);
                pathGeometry->Release();
            }
        }

        if (this->ScrollOffset < (this->ScrollViewTotalHeight - this->Height))
        {
            if (this->HoverDownArrow)
            {
                D2D1_RECT_F arrowRect = D2D1::RectF(0, this->Height - this->ItemHeight, this->Width, this->Height);
                this->D2DDeviceContext->FillRectangle(&arrowRect, this->HoverBrush);
            }

            if (HR_SUCCESS(this->D2DFactory->CreatePathGeometry(&pathGeometry)))
            {
                if (HR_SUCCESS(pathGeometry->Open(&geometrySink)))
                {
                    D2D1_POINT_2F p1 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR, this->Height - arrowPadding - arrowSize / PH_EMENU_DX_HALF_FACTOR);
                    D2D1_POINT_2F p2 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR - arrowSize, this->Height - arrowPadding - arrowSize * PH_EMENU_DX_ARROW_SIZE_FACTOR);
                    D2D1_POINT_2F p3 = D2D1::Point2F(this->Width / PH_EMENU_DX_HALF_FACTOR + arrowSize, this->Height - arrowPadding - arrowSize * PH_EMENU_DX_ARROW_SIZE_FACTOR);

                    geometrySink->BeginFigure(p1, D2D1_FIGURE_BEGIN_FILLED);
                    geometrySink->AddLine(p2);
                    geometrySink->AddLine(p3);
                    geometrySink->EndFigure(D2D1_FIGURE_END_CLOSED);
                    geometrySink->Close();
                    geometrySink->Release();
                }

                this->D2DDeviceContext->FillGeometry(pathGeometry, this->TextBrush);
                pathGeometry->Release();
            }
        }
    }

    if (layerPushed)
    {
        this->D2DDeviceContext->PopLayer();
    }

    // Draw the final menu border
    FLOAT hairlineOffset = this->HairlineWidth / PH_EMENU_DX_HALF_FACTOR;
    D2D1_RECT_F borderRect = D2D1::RectF(
        hairlineOffset,
        hairlineOffset,
        this->Width - hairlineOffset,
        this->Height - hairlineOffset
        );

    if (noRound)
    {
        this->D2DDeviceContext->DrawRectangle(&borderRect, this->BorderBrush, this->HairlineWidth);
    }
    else if (this->BorderGeometry)
    {
        this->D2DDeviceContext->DrawGeometry(this->BorderGeometry, this->BorderBrush, this->HairlineWidth);
    }
    else
    {
        const FLOAT borderRadius = std::max(0.0f, this->Metrics->RoundedCorner - hairlineOffset);
        const D2D1_ROUNDED_RECT roundedBorder = D2D1::RoundedRect(borderRect, borderRadius, borderRadius);
        this->D2DDeviceContext->DrawRoundedRectangle(&roundedBorder, this->BorderBrush, this->HairlineWidth);
    }
}

VOID PH_EMENU_DX::CalculateLayout()
{
    // Whole device pixels keep row, hover and separator edges crisp at every scale;
    // layout, drawing and hit-testing all use these rounded values.
    this->ItemHeight = roundf(this->Metrics->ItemHeight * this->Scale) / this->Scale;
    this->SeparatorHeight = roundf(this->Metrics->SeparatorHeight * this->Scale) / this->Scale;
    this->VerticalPadding = roundf(this->Metrics->VerticalPadding * this->Scale) / this->Scale;
    // Lines are one device pixel up to 199%, two up to 299%, and so on, like Windows.
    this->HairlineWidth = (this->Scale >= 2.0f ? floorf(this->Scale) : 1.0f) / this->Scale;
    this->MaxTextWidth = 0;
    this->MaxShortcutWidth = 0;

    // Clear existing layouts before recalculating
    this->ReleaseCachedLayouts();

    if (!this->Menu || !this->Menu->Items || std::cmp_equal(this->Menu->Items->Count, 0) ||
        !this->DWriteFactory || !this->TextFormat || !this->ShortcutFormat)
    {
        this->Width = this->Metrics->MinWidth;
        this->Height = this->ItemHeight;
        return;
    }

    const ULONG count = this->Menu->Items->Count;

    // Allocate storage for text layouts and metrics for each menu item
    this->TextLayouts = static_cast<IDWriteTextLayout**>(PhAllocateZero(sizeof(IDWriteTextLayout*) * count));
    this->ShortcutLayouts = static_cast<IDWriteTextLayout**>(PhAllocateZero(sizeof(IDWriteTextLayout*) * count));
    this->TextMetrics = static_cast<DWRITE_TEXT_METRICS*>(PhAllocateZero(sizeof(DWRITE_TEXT_METRICS) * count));
    this->ShortcutMetrics = static_cast<DWRITE_TEXT_METRICS*>(PhAllocateZero(sizeof(DWRITE_TEXT_METRICS) * count));
    this->ItemBitmaps = static_cast<ID2D1Bitmap**>(PhAllocateZero(sizeof(ID2D1Bitmap*) * count));
    this->ItemBitmapFailed = static_cast<BOOLEAN*>(PhAllocateZero(sizeof(BOOLEAN) * count));
    this->LayoutCount = count;

    std::span textLayouts(this->TextLayouts, count);
    std::span shortcutLayouts(this->ShortcutLayouts, count);
    std::span textMetrics(this->TextMetrics, count);
    std::span shortcutMetrics(this->ShortcutMetrics, count);

    FLOAT maxTextHeight = 0.0f;

    // Iterate through items to create text layouts and calculate maximum widths
    for (ULONG i = 0; std::cmp_less(i, count); i++)
    {
        const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);

        if (FlagOn(item->Flags, PH_EMENU_SEPARATOR))
            continue;

        if (item->Text)
        {
            IDWriteTextLayout* layout = nullptr;
            PWSTR shortcut = FindShortcutDelimiter(item->Text);
            const SIZE_T textLen = shortcut ? (shortcut - item->Text) : PhCountStringZ(item->Text);

            // Create layout for the main item text
            if (HR_SUCCESS(this->CreateTextLayout(item->Text, textLen, this->TextFormat, PH_EMENU_DX_MAX_TEXT_WIDTH, this->ItemHeight, &layout)))
            {
                // Match MFS_DEFAULT: the default item is drawn in bold.
                if (FlagOn(item->Flags, PH_EMENU_DEFAULT))
                {
                    constexpr DWRITE_TEXT_RANGE range = { .startPosition = 0, .length = UINT32_MAX};
                    layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, range);
                }

                if (HR_SUCCESS(layout->GetMetrics(&textMetrics[i])))
                {
                    textLayouts[i] = layout;

                    this->MaxTextWidth = std::max(this->MaxTextWidth, textMetrics[i].width);
                    maxTextHeight = std::max(maxTextHeight, textMetrics[i].height);
                }
                else
                {
                    layout->Release();
                }

                layout = nullptr;
            }

            // Create layout for the shortcut text if present (separated by \b)
            if (shortcut)
            {
                shortcut++;

                if (HR_SUCCESS(this->DWriteFactory->CreateTextLayout(
                    shortcut,
                    static_cast<UINT32>(PhCountStringZ(shortcut)),
                    this->ShortcutFormat,
                    PH_EMENU_DX_MAX_TEXT_WIDTH,
                    this->ItemHeight,
                    &layout
                    )))
                {
                    // The built-in menu also draws the default item's shortcut in bold.
                    if (FlagOn(item->Flags, PH_EMENU_DEFAULT))
                    {
                        constexpr DWRITE_TEXT_RANGE range = { .startPosition = 0, .length = UINT32_MAX};
                        layout->SetFontWeight(DWRITE_FONT_WEIGHT_BOLD, range);
                    }

                    if (HR_SUCCESS(layout->GetMetrics(&shortcutMetrics[i])))
                    {
                        shortcutLayouts[i] = layout;

                        this->MaxShortcutWidth = std::max(this->MaxShortcutWidth, shortcutMetrics[i].width);
                        maxTextHeight = std::max(maxTextHeight, shortcutMetrics[i].height);
                    }
                    else
                    {
                        layout->Release();
                    }
                }
            }
        }
    }

    if (maxTextHeight > 0.0f)
    {
        FLOAT requiredHeight = ceilf(maxTextHeight + 6.0f);

        if (requiredHeight > this->Metrics->ItemHeight)
            this->ItemHeight = roundf(requiredHeight * this->Scale) / this->Scale;
    }

    // Determine final menu width based on column contents and padding
    this->Width = ceilf(
        this->Metrics->TextLeft +
        this->MaxTextWidth +
        this->Metrics->TextShortcutGap +
        this->MaxShortcutWidth +
        this->Metrics->ShortcutRightMargin
        );

    this->Width = std::max(this->Width, this->Metrics->MinWidth);

    // Calculate total height by summing up all items and separators
    this->Height = this->VerticalPadding * PH_EMENU_DX_HALF_FACTOR;

    for (ULONG i = 0; std::cmp_less(i, count); i++)
    {
        const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);

        if (FlagOn(item->Flags, PH_EMENU_SEPARATOR))
            this->Height += this->SeparatorHeight;
        else
            this->Height += this->ItemHeight;
    }

    this->Height = ceilf(this->Height);

    this->ScrollViewTotalHeight = this->Height;

    // Cap menu height if it exceeds the visible screen area
    if (this->ScrollViewVisibleHeight > 0.0f && this->ScrollViewTotalHeight > this->ScrollViewVisibleHeight)
    {
        this->Height = this->ScrollViewVisibleHeight;
    }

    this->Height = std::max(this->Height, PH_EMENU_DX_MIN_HEIGHT);

    this->HoverItem = nullptr;
    this->HoverIndex = -1;
}

/**
 * Determines whether a menu point is the edge of a drop-down anchor.
 *
 * \param X The horizontal coordinate passed to the menu, in screen pixels.
 * \param Y The vertical coordinate passed to the menu, in screen pixels.
 * \param AnchorAbove TRUE if the anchor is above Y (the menu opens downward),
 * FALSE if the anchor starts at Y (the menu opens upward).
 * \return TRUE if Y is the edge of a button, toolbar, rebar or menu bar item.
 * \remarks Drop-downs pass a control rectangle edge; context menus pass the
 * pointer position or a point inside a list, which is never a drop-down anchor.
 */
BOOLEAN PH_EMENU_DX::IsAnchoredToControl(
    _In_ LONG X,
    _In_ LONG Y,
    _In_ BOOLEAN AnchorAbove
    )
{
    POINT cursorPoint;
    ULONG messagePos;

    // A menu at the pointer is a context menu.
    messagePos = GetMessagePos();

    if (std::cmp_equal(GET_X_LPARAM(messagePos), X) && std::cmp_equal(GET_Y_LPARAM(messagePos), Y))
        return FALSE;
    if (GetCursorPos(&cursorPoint) && cursorPoint.x == X && cursorPoint.y == Y)
        return FALSE;

    // The anchor's bottom edge is exclusive, so probe the pixel above Y. The left or
    // right edge may be exclusive too (right-to-left menu bars), so probe both columns.
    for (const LONG x : { X, X - 1 })
    {
        const POINT point = { .x = x, .y = AnchorAbove ? Y - 1 : Y };
        HWND windowHandle;
        WCHAR className[32];

        ULONG processId = 0;

        if (!(windowHandle = WindowFromPoint(point)))
            continue;

        // The anchor is one of our windows on this thread; never block on another process or thread.
        const ULONG threadId = GetWindowThreadProcessId(windowHandle, &processId);

        if (processId != GetCurrentProcessId() || std::cmp_not_equal(threadId, HandleToUlong(NtCurrentThreadId())))
            continue;

        // A native menu bar is non-client area of its window.
        if (std::cmp_equal(SendMessage(windowHandle, WM_NCHITTEST, 0, MAKELPARAM(point.x, point.y)), HTMENU))
            return TRUE;

        if (!GetClassName(windowHandle, className, RTL_NUMBER_OF(className)))
            continue;

        if (PhEqualStringZ(className, WC_BUTTON, TRUE) ||
            PhEqualStringZ(className, TOOLBARCLASSNAME, TRUE) ||
            PhEqualStringZ(className, REBARCLASSNAME, TRUE))
        {
            return TRUE;
        }
    }

    return FALSE;
}

VOID PH_EMENU_DX::CalculatePosition(
    _In_ LONG X,
    _In_ LONG Y,
    _Out_ PLONG OutX,
    _Out_ PLONG OutY
    )
{
    const LONG menuWidth = this->GetBodyWidthPixels();
    const LONG menuHeight = this->GetBodyHeightPixels();
    LONG baseX = X;
    LONG baseY = Y;
    HMONITOR monitor;
    MONITORINFO monitorInfo;
    PH_RECTANGLE workArea;
    const POINT point = { .x = X, .y = Y };

    monitor = MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST);
    RtlZeroMemory(&monitorInfo, sizeof(MONITORINFO));
    monitorInfo.cbSize = sizeof(MONITORINFO);

    if (GetMonitorInfo(monitor, &monitorInfo))
    {
        PhRectToRectangle(&workArea, &monitorInfo.rcWork);

        if (FlagOn(this->Align, PH_ALIGN_RIGHT))
            baseX -= menuWidth;
        else if (!FlagOn(this->Align, PH_ALIGN_LEFT))
            baseX -= menuWidth / 2;

        // Match TrackPopupMenu: no vertical flag means TPM_VCENTERALIGN.
        if (FlagOn(this->Align, PH_ALIGN_BOTTOM))
            baseY -= menuHeight;
        else if (!FlagOn(this->Align, PH_ALIGN_TOP))
            baseY -= menuHeight / 2;

        // Flip edge-aligned menus to the other side of the point; centered
        // menus are shifted into the work area by PhAdjustRectangleToBounds.
        if (std::cmp_greater(baseX + menuWidth, workArea.Left + workArea.Width))
        {
            if (FlagOn(this->Align, PH_ALIGN_LEFT))
            {
                if (this->IsSubMenu && this->ParentContext)
                {
                    // Flip to the left side of the parent menu using the parent's own DPI scale.
                    const LONG parentBodyWidth = this->ParentContext->GetBodyWidthPixels();
                    const LONG overlapPixels = static_cast<LONG>(PH_EMENU_DX_SUBMENU_X_OFFSET * this->ParentContext->Scale);
                    baseX = X - parentBodyWidth - menuWidth + overlapPixels * 2;
                }
                else
                {
                    baseX = X - menuWidth;
                }
            }
        }

        if (this->IsSubMenu)
        {
            if (std::cmp_greater(baseY + menuHeight, workArea.Top + workArea.Height))
            {
                const LONG itemHeight = static_cast<LONG>(roundf(this->ItemHeight * this->Scale));
                const LONG verticalPadding = static_cast<LONG>(roundf(this->VerticalPadding * this->Scale));
                const LONG flippedY = baseY + itemHeight + (verticalPadding * 2) - menuHeight;

                if (std::cmp_greater_equal(flippedY, workArea.Top))
                {
                    baseY = flippedY;
                }
                else
                {
                    baseY = workArea.Top + workArea.Height - menuHeight;
                }

                baseY = std::max(baseY, workArea.Top);
            }
            else if (std::cmp_less(baseY, workArea.Top))
            {
                baseY = workArea.Top;
            }
        }
        else
        {
            if (std::cmp_greater(baseY + menuHeight, workArea.Top + workArea.Height))
            {
                if (FlagOn(this->Align, PH_ALIGN_TOP))
                    baseY = Y - menuHeight;
            }

            if (std::cmp_less(baseY, workArea.Top))
            {
                if (FlagOn(this->Align, PH_ALIGN_BOTTOM))
                    baseY = Y;
            }
        }

        if (std::cmp_less(baseX, workArea.Left))
        {
            if (FlagOn(this->Align, PH_ALIGN_RIGHT))
                baseX = X;
        }

        PH_RECTANGLE rect;
        rect.Left = baseX;
        rect.Top = baseY;
        rect.Width = menuWidth;
        rect.Height = menuHeight;
        PhAdjustRectangleToBounds(&rect, &workArea);

        baseX = rect.Left;
        baseY = rect.Top;

        if (std::cmp_less(rect.Height, menuHeight))
            this->Height = static_cast<FLOAT>(rect.Height) / this->Scale;
        if (std::cmp_less(rect.Width, menuWidth))
            this->Width = static_cast<FLOAT>(rect.Width) / this->Scale;
    }
    else
    {
        if (FlagOn(this->Align, PH_ALIGN_RIGHT))
            baseX -= menuWidth;
        else if (!FlagOn(this->Align, PH_ALIGN_LEFT))
            baseX -= menuWidth / 2;

        if (FlagOn(this->Align, PH_ALIGN_BOTTOM))
            baseY -= menuHeight;
        else if (!FlagOn(this->Align, PH_ALIGN_TOP))
            baseY -= menuHeight / 2;
    }

    if (this->IsSubMenu)
    {
        // Keep all four corners rounded unless an edge corner meets the item
        // that opened this submenu. A monitor-edge shift can move both corners
        // away from that item, even though the submenu still opens to its side.
        this->FlatSide = PhEMenuDxFlatSideNone;
        if (this->ParentContext && this->ParentContext->HoverIndex >= 0)
        {
            RECT parentRect;
            if (GetWindowRect(this->ParentContext->MenuWindow, &parentRect))
            {
                const FLOAT itemTop = static_cast<FLOAT>(parentRect.top + this->ParentContext->GetSurfacePaddingPixels()) +
                    (this->ParentContext->GetItemTop(static_cast<ULONG>(this->ParentContext->HoverIndex)) - this->ParentContext->ScrollOffset) * this->ParentContext->Scale;
                const FLOAT itemBottom = itemTop + this->ParentContext->ItemHeight * this->ParentContext->Scale;
                const FLOAT tolerance = this->Metrics->RoundedCorner * this->Scale;
                const BOOLEAN opensLeft = baseX + menuWidth <= X;
                const FLOAT topDistance = std::min(fabsf(static_cast<FLOAT>(baseY) - itemTop), fabsf(static_cast<FLOAT>(baseY) - itemBottom));
                const FLOAT bottomDistance = std::min(fabsf(static_cast<FLOAT>(baseY + menuHeight) - itemTop), fabsf(static_cast<FLOAT>(baseY + menuHeight) - itemBottom));

                if (topDistance <= tolerance && topDistance <= bottomDistance)
                    this->FlatSide = opensLeft ? PhEMenuDxFlatCornerTopRight : PhEMenuDxFlatCornerTopLeft;
                else if (bottomDistance <= tolerance)
                    this->FlatSide = opensLeft ? PhEMenuDxFlatCornerBottomRight : PhEMenuDxFlatCornerBottomLeft;
            }
        }
    }
    else if (FlagOn(this->Align, PH_ALIGN_TOP | PH_ALIGN_BOTTOM))
    {
        PH_EMENU_DX_FLAT_SIDE side;

        if (baseY + menuHeight <= Y)
            side = PhEMenuDxFlatSideBottom;
        else if (baseY >= Y)
            side = PhEMenuDxFlatSideTop;
        else
            side = FlagOn(this->Align, PH_ALIGN_BOTTOM) ? PhEMenuDxFlatSideBottom : PhEMenuDxFlatSideTop;

        // Context menus pass the same alignment as drop-downs; only a menu that
        // opens from the edge of a button, toolbar or menu bar gets a flat side.
        if (IsAnchoredToControl(X, Y, side == PhEMenuDxFlatSideTop))
            this->FlatSide = side;
        else
            this->FlatSide = PhEMenuDxFlatSideNone;
    }
    else
    {
        this->FlatSide = PhEMenuDxFlatSideNone;
    }

    *OutX = baseX - this->GetSurfacePaddingPixels();
    *OutY = baseY - this->GetSurfacePaddingPixels();
}

VOID PH_EMENU_DX::ReleaseCachedLayouts()
{
    // Use the allocation count, not the live item count, in case the menu changed.
    const ULONG count = this->LayoutCount;

    this->LayoutCount = 0;

    if (this->TextLayouts)
    {
        for (ULONG i = 0; std::cmp_less(i, count); i++)
        {
            if (this->TextLayouts[i])
            {
                this->TextLayouts[i]->Release();
                this->TextLayouts[i] = nullptr;
            }
        }

        PhFree(this->TextLayouts);
        this->TextLayouts = nullptr;
    }

    if (this->ShortcutLayouts)
    {
        for (ULONG i = 0; std::cmp_less(i, count); i++)
        {
            if (this->ShortcutLayouts[i])
            {
                this->ShortcutLayouts[i]->Release();
                this->ShortcutLayouts[i] = nullptr;
            }
        }

        PhFree(this->ShortcutLayouts);
        this->ShortcutLayouts = nullptr;
    }

    if (this->TextMetrics)
    {
        PhFree(this->TextMetrics);
        this->TextMetrics = nullptr;
    }

    if (this->ShortcutMetrics)
    {
        PhFree(this->ShortcutMetrics);
        this->ShortcutMetrics = nullptr;
    }

    if (this->ItemBitmaps)
    {
        for (ULONG i = 0; std::cmp_less(i, count); i++)
        {
            if (this->ItemBitmaps[i])
            {
                this->ItemBitmaps[i]->Release();
                this->ItemBitmaps[i] = nullptr;
            }
        }

        PhFree(this->ItemBitmaps);
        this->ItemBitmaps = nullptr;
    }

    if (this->ItemBitmapFailed)
    {
        PhFree(this->ItemBitmapFailed);
        this->ItemBitmapFailed = nullptr;
    }
}

HRESULT PH_EMENU_DX::CreateTextLayout(
    _In_ PWSTR Text,
    _In_ SIZE_T TextLen,
    _In_ IDWriteTextFormat* Format,
    _In_ FLOAT MaxWidth,
    _In_ FLOAT MaxHeight,
    _Out_ IDWriteTextLayout** Layout
    ) const
{
    HRESULT status;
    PH_STRING_BUILDER stringBuilder;
    LONG underlineIndex = LONG_ERROR;
    PWSTR processedText;
    SIZE_T processedLength;

    *Layout = nullptr;

    if (!this->DWriteFactory || !Format)
        return E_UNEXPECTED;

    PhInitializeStringBuilder(&stringBuilder, TextLen * sizeof(WCHAR));

    for (SIZE_T i = 0; std::cmp_less(i, TextLen); i++)
    {
        if (Text[i] == L'&')
        {
            if (std::cmp_less(i + 1, TextLen) && Text[i + 1] == L'&')
            {
                PhAppendCharStringBuilder(&stringBuilder, L'&');
                i++;
            }
            else if (std::cmp_equal(underlineIndex, -1) && std::cmp_less(i + 1, TextLen))
            {
                underlineIndex = static_cast<LONG>(stringBuilder.String->Length / sizeof(WCHAR));
            }

            continue;
        }

        PhAppendCharStringBuilder(&stringBuilder, Text[i]);
    }

    processedText = stringBuilder.String->Buffer;
    processedLength = stringBuilder.String->Length / sizeof(WCHAR);

    status = this->DWriteFactory->CreateTextLayout(
        processedText,
        static_cast<UINT32>(processedLength),
        Format,
        MaxWidth,
        MaxHeight,
        Layout
        );

    if (HR_SUCCESS(status))
    {
        // Only show underlines if keyboard cues are enabled
        if (std::cmp_not_equal(underlineIndex, LONG_ERROR) && this->ShowKeyboardCues)
        {
            const DWRITE_TEXT_RANGE range =
            {
                .startPosition = static_cast<UINT32>(underlineIndex),
                .length = 1
            };
            (*Layout)->SetUnderline(TRUE, range);
        }
    }

    PhDeleteStringBuilder(&stringBuilder);

    return status;
}

HRESULT PH_EMENU_DX::CreateBitmapFromIcon(
    _In_ HICON Icon,
    _Out_ ID2D1Bitmap** Bitmap
    ) const
{
    HRESULT status;
    ComPtr<IWICBitmap> wicBitmap;
    ComPtr<IWICFormatConverter> converter;

    *Bitmap = nullptr;

    // WicFactory is referenced from the shared factory in CreateResources.
    if (!this->WicFactory || !this->D2DDeviceContext)
        return E_FAIL;

    // CreateBitmapFromHICON produces straight-alpha 32bppBGRA, which D2D rejects;
    // convert to premultiplied 32bppPBGRA before uploading.
    status = this->WicFactory->CreateBitmapFromHICON(Icon, &wicBitmap);

    if (HR_FAILED(status))
        return status;

    status = this->WicFactory->CreateFormatConverter(&converter);

    if (HR_FAILED(status))
        return status;

    status = converter->Initialize(
        wicBitmap.Get(),
        GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone,
        nullptr,
        0.0,
        WICBitmapPaletteTypeCustom
        );

    if (HR_FAILED(status))
        return status;

    status = this->D2DDeviceContext->CreateBitmapFromWicBitmap(converter.Get(), Bitmap);

    return status;
}

HRESULT PH_EMENU_DX::CreateBitmapFromHBitmap(
    _In_ HBITMAP BitmapHandle,
    _Out_ ID2D1Bitmap** Bitmap
    ) const
{
    HRESULT status;
    ComPtr<IWICBitmap> wicBitmap;
    WICPixelFormatGUID pixelFormat;

    *Bitmap = nullptr;

    // WicFactory is referenced from the shared factory in CreateResources.
    if (!this->WicFactory || !this->D2DDeviceContext)
        return E_FAIL;

    status = this->WicFactory->CreateBitmapFromHBITMAP(
        BitmapHandle,
        nullptr,
        WICBitmapUsePremultipliedAlpha,
        &wicBitmap
        );

    if (HR_FAILED(status))
        return status;

    status = wicBitmap->GetPixelFormat(&pixelFormat);

    if (HR_FAILED(status))
        return status;

    if (IsEqualGUID(pixelFormat, GUID_WICPixelFormat32bppPBGRA))
    {
        return this->D2DDeviceContext->CreateBitmapFromWicBitmap(wicBitmap.Get(), Bitmap);
    }

    // Non-32bpp HBITMAPs (e.g. 24bpp, indexed, monochrome) must be converted for D2D.
    ComPtr<IWICFormatConverter> converter;
    status = this->WicFactory->CreateFormatConverter(&converter);

    if (HR_FAILED(status))
        return status;

    status = converter->Initialize(
        wicBitmap.Get(),
        GUID_WICPixelFormat32bppPBGRA,
        WICBitmapDitherTypeNone,
        nullptr,
        0.0,
        WICBitmapPaletteTypeCustom
        );

    if (HR_FAILED(status))
        return status;

    status = this->D2DDeviceContext->CreateBitmapFromWicBitmap(converter.Get(), Bitmap);

    return status;
}

VOID PH_EMENU_DX::RebuildTextLayouts()
{
    // CalculateLayout recomputes the menu size from scratch, but the window, surface
    // and clip geometry were sized from the clamped geometry. Keep that geometry and
    // the hover state, and only replace the cached layouts and bitmaps.
    const FLOAT width = this->Width;
    const FLOAT height = this->Height;
    const FLOAT totalHeight = this->ScrollViewTotalHeight;
    const PPH_EMENU_ITEM hoverItem = this->HoverItem;
    const LONG hoverIndex = this->HoverIndex;

    this->CalculateLayout();

    this->Width = width;
    this->Height = height;
    this->ScrollViewTotalHeight = totalHeight;
    this->HoverItem = hoverItem;
    this->HoverIndex = hoverIndex;
}

BOOLEAN PH_EMENU_DX::CanScrollUp() const
{
    return this->ScrollViewTotalHeight > this->Height && this->ScrollOffset > 0;
}

BOOLEAN PH_EMENU_DX::CanScrollDown() const
{
    return this->ScrollViewTotalHeight > this->Height && this->ScrollOffset < (this->ScrollViewTotalHeight - this->Height);
}

FLOAT PH_EMENU_DX::GetItemTop(
    _In_ ULONG Index
    ) const
{
    FLOAT itemTop = this->VerticalPadding;

    for (ULONG i = 0; std::cmp_less(i, Index) && std::cmp_less(i, this->Menu->Items->Count); i++)
    {
        const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);
        itemTop += FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight;
    }

    return itemTop;
}

VOID PH_EMENU_DX::EnsureItemVisible(
    _In_ ULONG Index
    )
{
    PPH_EMENU_ITEM item;
    FLOAT maxOffset;
    FLOAT itemTop;
    FLOAT itemBottom;

    if (this->ScrollViewTotalHeight <= this->Height || std::cmp_greater_equal(Index, this->Menu->Items->Count))
        return;

    item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[Index]);
    maxOffset = this->ScrollViewTotalHeight - this->Height;
    itemTop = this->GetItemTop(Index);
    itemBottom = itemTop + (FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight);

    // While visible, each scroll arrow covers one item height at its edge.
    if (itemTop < this->ScrollOffset + (this->CanScrollUp() ? this->ItemHeight : 0.0f))
        this->ScrollOffset = itemTop - this->ItemHeight;
    else if (itemBottom > this->ScrollOffset + this->Height - (this->CanScrollDown() ? this->ItemHeight : 0.0f))
        this->ScrollOffset = itemBottom + this->ItemHeight - this->Height;

    this->ScrollOffset = std::clamp(this->ScrollOffset, 0.0f, maxOffset);
}

VOID PH_EMENU_DX::SetHoverIndex(
    _In_ ULONG Index
    )
{
    // Any open submenu belongs to the previous hover item.
    this->CloseSubMenuChain();

    this->HoverIndex = static_cast<LONG>(Index);
    this->HoverItem = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[Index]);

    this->EnsureItemVisible(Index);
    this->CommitUpdate();
}

VOID PH_EMENU_DX::SelectFirstItem()
{
    LONG index = 0;

    while (std::cmp_less(index, this->Menu->Items->Count) &&
        FlagOn((static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[index]))->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
    {
        index++;
    }

    if (std::cmp_less(index, this->Menu->Items->Count))
        this->SetHoverIndex(static_cast<ULONG>(index));
}

VOID PH_EMENU_DX::ActivateHoverItem()
{
    if (!this->HoverItem || FlagOn(this->HoverItem->Flags, PH_EMENU_DISABLED | PH_EMENU_SEPARATOR))
        return;

    if (this->HoverItem->Items && std::cmp_greater(this->HoverItem->Items->Count, 0))
    {
        this->OpenSubMenu(TRUE);
    }
    else
    {
        this->CloseSubMenuChain();
        this->SelectedItem = this->HoverItem;
        this->ExitLoop = TRUE;
        PostMessage(this->MenuWindow, WM_NULL, 0, 0);
    }
}

PWSTR PH_EMENU_DX::FindShortcutDelimiter(
    _In_ PWSTR Text
    )
{
    for (PWSTR p = Text; *p != UNICODE_NULL; p++)
    {
        if (*p == L'\b' || *p == L'\t')
            return p;
    }

    return nullptr;
}

WCHAR PH_EMENU_DX::GetItemMnemonic(
    _In_ PPH_EMENU_ITEM Item
    )
{
    PWSTR text = Item->Text;

    if (!text)
        return UNICODE_NULL;

    // Same rules as CreateTextLayout: "&&" is a literal ampersand, the first
    // single '&' marks the mnemonic, and the shortcut text after '\b' or '\t' is ignored.
    for (; *text != UNICODE_NULL && *text != L'\b' && *text != L'\t'; text++)
    {
        if (*text == L'&')
        {
            text++;

            if (*text == L'&')
                continue;
            if (*text == UNICODE_NULL || *text == L'\b' || *text == L'\t')
                break;

            return PhUpcaseUnicodeChar(*text);
        }
    }

    return UNICODE_NULL;
}

HRESULT PH_EMENU_DX::OpenSubMenu(
    _In_ BOOLEAN SelectFirst
    )
{
    if (this->SubMenuContext)
    {
        // The open submenu is still unwinding its message loop. Its window is shown
        // from the OpenSubMenu call further up the stack, which opens the next one
        // as soon as the old one returns.
        if (this->SubMenuContext->ExitLoop)
            this->SubMenuSwitchPending = TRUE;
        return S_OK;
    }

    while (this->HoverItem && this->HoverItem->Items && std::cmp_greater(this->HoverItem->Items->Count, 0) && !FlagOn(this->HoverItem->Flags, PH_EMENU_DISABLED))
    {
        PPH_EMENU_ITEM selected = nullptr;
        RECT windowRect;
        FLOAT itemY = 0.0f;
        BOOLEAN shown;

        if (!PhGetWindowRect(this->MenuWindow, &windowRect))
        {
            this->SubMenuSwitching = FALSE;
            this->SubMenuSwitchPending = FALSE;
            return E_FAIL;
        }

        for (LONG i = 0; std::cmp_less(i, this->HoverIndex); i++)
        {
            const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);
            itemY += FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight;
        }

        const LONG paddingPixels = this->GetSurfacePaddingPixels();
        const LONG bodyWidth = this->GetBodyWidthPixels();
        const ULONG subMenuFlags = (this->Flags & ~PH_EMENU_SHOW_SELECT_FIRST) | (SelectFirst ? PH_EMENU_SHOW_SELECT_FIRST : 0);
        const LONG subMenuX = windowRect.left + paddingPixels + bodyWidth - static_cast<LONG>(PH_EMENU_DX_SUBMENU_X_OFFSET * this->Scale);
        const LONG subMenuY = windowRect.top + paddingPixels + static_cast<LONG>(roundf((itemY - this->ScrollOffset) * this->Scale));

        shown = ShowInternal(this->HoverItem, this->MenuWindow, subMenuFlags, PH_ALIGN_LEFT | PH_ALIGN_TOP, subMenuX, subMenuY, !!this->IsDarkMode, this, &selected);
        this->SubMenuSwitching = FALSE;

        if (shown && selected)
        {
            this->SelectedItem = selected;
            this->ExitLoop = TRUE;
            PostMessage(this->MenuWindow, WM_NULL, 0, 0);
            break;
        }

        // The hover moved to another submenu item while the old submenu was open:
        // open its replacement now, without the show delay or an entrance fade, so
        // the shadow doesn't blink between the two.
        if (!this->SubMenuSwitchPending || this->ExitLoop)
            break;

        this->SubMenuSwitchPending = FALSE;
        this->SubMenuSwitching = TRUE;
        SelectFirst = FALSE;
    }

    this->SubMenuSwitching = FALSE;
    this->SubMenuSwitchPending = FALSE;
    return S_OK;
}

VOID PH_EMENU_DX::CloseSubMenuChain() const
{
    PPH_EMENU_DX subContext = this->SubMenuContext;

    while (subContext)
    {
        subContext->ExitLoop = TRUE;
        if (subContext->MenuWindow)
            PostMessage(subContext->MenuWindow, WM_NULL, 0, 0);
        subContext = subContext->SubMenuContext;
    }
}

VOID PH_EMENU_DX::DestroySubMenuChain()
{
    if (this->SubMenuContext)
    {
        const PPH_EMENU_DX subContext = this->SubMenuContext;

        subContext->DestroySubMenuChain();
        subContext->ExitLoop = TRUE;

        if (IsWindow(subContext->MenuWindow))
        {
            PostMessage(subContext->MenuWindow, WM_NULL, 0, 0);
            DestroyWindow(subContext->MenuWindow);
            subContext->MenuWindow = nullptr;
        }
        else if (subContext->ThreadId)
        {
            PostThreadMessage(subContext->ThreadId, WM_NULL, 0, 0);
        }

        this->SubMenuContext = nullptr;
    }
}

VOID PH_EMENU_DX::HandleMouseMove(
    _In_ HWND WindowHandle,
    _In_ POINT pt
    )
{
    const FLOAT surfacePadding = static_cast<FLOAT>(this->GetSurfacePaddingPixels()) / this->Scale;

    const PPH_EMENU_ITEM oldHover = this->HoverItem;
    const FLOAT pt_x = static_cast<FLOAT>(pt.x) / this->Scale - surfacePadding;
    const FLOAT pt_y = static_cast<FLOAT>(pt.y) / this->Scale - surfacePadding;
    const FLOAT adjusted_pt_y = pt_y + this->ScrollOffset;
    const BOOLEAN inBody = pt_x >= 0.0f && pt_x < this->Width && pt_y >= 0.0f && pt_y < this->Height;
    const BOOLEAN oldHoverUp = this->HoverUpArrow;
    const BOOLEAN oldHoverDown = this->HoverDownArrow;

    this->HoverUpArrow = FALSE;
    this->HoverDownArrow = FALSE;

    // Arrow zones only exist inside the menu body while the arrow is drawn; otherwise
    // moving off the menu or scrolling outside it would trigger runaway auto-scrolling.
    if (inBody && this->CanScrollUp() && pt_y < this->ItemHeight)
    {
        this->HoverUpArrow = TRUE;
        PhSetTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL, PH_EMENU_DX_SCROLL_TIMER_INTERVAL, nullptr);
    }
    else if (inBody && this->CanScrollDown() && pt_y > this->Height - this->ItemHeight)
    {
        this->HoverDownArrow = TRUE;
        PhSetTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL, PH_EMENU_DX_SCROLL_TIMER_INTERVAL, nullptr);
    }
    else
    {
        PhKillTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL);
    }

    if (std::cmp_not_equal(oldHoverUp, this->HoverUpArrow) || std::cmp_not_equal(oldHoverDown, this->HoverDownArrow))
        this->CommitUpdate();

    this->HoverItem = nullptr;
    this->HoverIndex = -1;

    if (inBody && !this->HoverUpArrow && !this->HoverDownArrow &&
        pt_y >= this->VerticalPadding &&
        pt_y < this->Height - this->VerticalPadding)
    {
        FLOAT currentY = this->VerticalPadding;

        for (ULONG i = 0; std::cmp_less(i, this->Menu->Items->Count); i++)
        {
            const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);
            const FLOAT h = FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight;

            if (adjusted_pt_y >= currentY && adjusted_pt_y < currentY + h)
            {
                if (!FlagOn(item->Flags, PH_EMENU_SEPARATOR))
                {
                    this->HoverItem = item;
                    this->HoverIndex = static_cast<LONG>(i);
                }

                break;
            }

            currentY += h;
        }
    }

    if (this->HoverItem != oldHover)
    {
        this->CommitUpdate();

        // Like native menus, an open submenu stays until the show delay elapses so it
        // isn't torn down while the cursor crosses other items on the way into it. The
        // timer then closes it and opens the replacement (if any) in one step.
        if (this->SubMenuContext && this->SubMenuContext->Menu == this->HoverItem && !this->SubMenuContext->ExitLoop)
        {
            PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);
        }
        else if (this->SubMenuContext || (
            this->HoverItem &&
            this->HoverItem->Items &&
            std::cmp_greater(this->HoverItem->Items->Count, 0) &&
            !FlagOn(this->HoverItem->Flags, PH_EMENU_DISABLED)
            ))
        {
            PhSetTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT, std::max(this->MenuShowDelay, 1UL), nullptr);
        }
        else
        {
            PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);
        }
    }

    {
        TRACKMOUSEEVENT trackEvent;

        trackEvent.cbSize = sizeof(TRACKMOUSEEVENT);
        trackEvent.dwFlags = TME_LEAVE;
        trackEvent.hwndTrack = WindowHandle;
        trackEvent.dwHoverTime = 0;

        TrackMouseEvent(&trackEvent);
    }
}

LRESULT PH_EMENU_DX::OnNcCreate(
    _In_ HWND WindowHandle,
    _In_ CREATESTRUCT* CreateStruct
    )
{
    const PPH_EMENU_DX context = static_cast<PPH_EMENU_DX>(CreateStruct->lpCreateParams);
    context->MenuWindow = WindowHandle;
    PhSetWindowContextEx(WindowHandle, context);
    return TRUE;
}

LRESULT PH_EMENU_DX::OnCreate(
    _In_ HWND WindowHandle
    ) const
{
    // With the DirectComposition shadow the window is a transparent, padded surface
    // and the menu draws its own rounded corners; DWM must not round the window.
    if (std::cmp_greater_equal(WindowsVersion, WINDOWS_11))
    {
#ifndef PH_EMENU_DX_ENABLE_DROPSHADOW
        if (!ShadowEnabled)
        {
            ULONG ulongAttribute = DWMWCP_ROUND;
            WINDOWCOMPOSITIONATTRIBUTEDATA data;

            data.Attribute = WCA_CORNER_STYLE;
            data.Data = &ulongAttribute;
            data.Length = sizeof(ULONG);
            PhSetWindowCompositionAttribute(WindowHandle, &data);
        }

#endif
    }

    if (this->IsAcrylic)
    {
        BOOL useHostBackdropBrush = TRUE;
        PhSetWindowThemeAttribute(WindowHandle, DWMWA_USE_HOSTBACKDROPBRUSH, &useHostBackdropBrush, sizeof(useHostBackdropBrush));
    }

#if PH_EMENU_DX_ENABLE_ANIMATIONS
    // A submenu replacing a sibling appears at once; a DWM fade-in on every switch
    // makes the shadow blink.
    if (this->ParentContext && this->ParentContext->SubMenuSwitching)
#endif
    {
        BOOL transitionsDisabled = TRUE;

        PhSetWindowThemeAttribute(WindowHandle, DWMWA_TRANSITIONS_FORCEDISABLED, &transitionsDisabled, sizeof(BOOL));
    }

    return 0;
}

VOID PH_EMENU_DX::OnDestroy(
    _In_ HWND WindowHandle
    )
{
    this->ExitLoop = TRUE;
    this->DestroySubMenuChain();
    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);
    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL);
}

VOID PH_EMENU_DX::OnPaint(
    _In_ HWND WindowHandle
    )
{
    PAINTSTRUCT ps;

    if (BeginPaint(WindowHandle, &ps))
    {
        this->CommitUpdate();
        EndPaint(WindowHandle, &ps);
    }
}

BOOLEAN PH_EMENU_DX::OnSetCursor(
    _In_ HWND WindowHandle,
    _In_ HWND CursorWindowHandle,
    _In_ ULONG HitTest,
    _In_ ULONG WindowMessage
    )
{
    if (std::cmp_equal(HitTest, HTCLIENT))
    {
        PhSetCursor(PhLoadCursor(nullptr, IDC_ARROW));
        return TRUE;
    }

    return FALSE;
}

VOID PH_EMENU_DX::OnMouseWheel(
    _In_ HWND WindowHandle,
    _In_ SHORT WheelDelta
    )
{
    if (this->ScrollViewTotalHeight > this->Height)
    {
        const FLOAT steps = static_cast<FLOAT>(WheelDelta) / static_cast<FLOAT>(WHEEL_DELTA);
        const FLOAT scrollAmount = steps * this->ItemHeight * PH_EMENU_DX_SCROLL_STEP;
        POINT pt;

        // Scrolling moves the parent item out from under an open submenu.
        this->CloseSubMenuChain();

        this->ScrollOffset -= scrollAmount;

        this->ScrollOffset = std::clamp(this->ScrollOffset, 0.0f, this->ScrollViewTotalHeight - this->Height);

        this->CommitUpdate();

        if (PhGetClientPos(WindowHandle, &pt))
        {
            this->HandleMouseMove(WindowHandle, pt);
        }
    }
}

VOID PH_EMENU_DX::OnMouseMove(
    _In_ HWND WindowHandle,
    _In_ LONG CursorX,
    _In_ LONG CursorY
    )
{
    const POINT pt = { .x = CursorX, .y = CursorY };
    this->HandleMouseMove(WindowHandle, pt);
}

VOID PH_EMENU_DX::OnMouseLeave(
    _In_ HWND WindowHandle
    )
{
    const BOOLEAN hadScrollHover = this->HoverUpArrow || this->HoverDownArrow;

    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL);
    this->HoverUpArrow = FALSE;
    this->HoverDownArrow = FALSE;

    if (this->SubMenuContext)
    {
        POINT pt;

        if (PhGetCursorPos(&pt))
        {
            BOOLEAN inDescendantBody = FALSE;

            for (PPH_EMENU_DX sub = this->SubMenuContext; sub; sub = sub->SubMenuContext)
            {
                RECT childRect;
                LONG childPadding;

                if (!sub->MenuWindow || !GetWindowRect(sub->MenuWindow, &childRect))
                    continue;

                // Exclude the transparent shadow padding when testing submenu entry.
                childPadding = sub->GetSurfacePaddingPixels();
                childRect.left += childPadding;
                childRect.top += childPadding;
                childRect.right -= childPadding;
                childRect.bottom -= childPadding;

                if (PhPtInRect(&childRect, &pt))
                {
                    inDescendantBody = TRUE;
                    break;
                }
            }

            if (inDescendantBody)
            {
                ULONG index;
                BOOLEAN needsUpdate = hadScrollHover;

                // The cursor reached an open submenu: cancel a pending switch to an
                // item crossed on the way and highlight the item that owns it again.
                if (!this->SubMenuContext->ExitLoop)
                {
                    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);

                    if (this->HoverItem != this->SubMenuContext->Menu &&
                        std::cmp_not_equal((index = PhFindItemList(this->Menu->Items, this->SubMenuContext->Menu)), ULONG_MAX))
                    {
                        this->HoverItem = this->SubMenuContext->Menu;
                        this->HoverIndex = static_cast<LONG>(index);
                        needsUpdate = TRUE;
                    }
                }

                if (needsUpdate)
                    this->CommitUpdate();

                return;
            }
        }

        this->CloseSubMenuChain();
    }

    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);
    this->HoverItem = nullptr;
    this->HoverIndex = -1;
    this->CommitUpdate();
}

VOID PH_EMENU_DX::OnTimer(
    _In_ HWND WindowHandle,
    _In_ ULONG TimerId
    )
{
    if (std::cmp_equal(TimerId, PH_WINDOW_TIMER_DEFAULT))
    {
        PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);

        // The show delay elapsed on a different item than the one that owns the open
        // submenu. OpenSubMenu then marks the switch and the replacement is opened as
        // soon as the old submenu returns.
        if (this->SubMenuContext && this->SubMenuContext->Menu != this->HoverItem)
            this->CloseSubMenuChain();

        this->OpenSubMenu(FALSE);
    }
    else if (std::cmp_equal(TimerId, PH_WINDOW_TIMER_SCROLL))
    {
        const FLOAT surfacePadding = static_cast<FLOAT>(this->GetSurfacePaddingPixels()) / this->Scale;
        POINT pt;

        if (!PhGetClientPos(WindowHandle, &pt))
        {
            PhKillTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL);
            return;
        }

        const FLOAT pt_x = static_cast<FLOAT>(pt.x) / this->Scale - surfacePadding;
        const FLOAT pt_y = static_cast<FLOAT>(pt.y) / this->Scale - surfacePadding;
        const BOOLEAN inBody = pt_x >= 0.0f && pt_x < this->Width && pt_y >= 0.0f && pt_y < this->Height;
        const FLOAT scrollAmount = this->ItemHeight / PH_EMENU_DX_SCROLL_SPEED_DIVISOR;

        if (inBody && pt_y < this->ItemHeight && this->ScrollOffset > 0)
        {
            this->ScrollOffset -= scrollAmount;
            this->ScrollOffset = std::max(this->ScrollOffset, 0.0f);
            this->CommitUpdate();
            this->HandleMouseMove(WindowHandle, pt);
        }
        else if (inBody && pt_y > this->Height - this->ItemHeight && this->ScrollOffset < (this->ScrollViewTotalHeight - this->Height))
        {
            this->ScrollOffset += scrollAmount;
            this->ScrollOffset = std::min(this->ScrollOffset, this->ScrollViewTotalHeight - this->Height);
            this->CommitUpdate();
            this->HandleMouseMove(WindowHandle, pt);
        }
        else
        {
            PhKillTimer(WindowHandle, PH_WINDOW_TIMER_SCROLL);

            if (this->HoverUpArrow || this->HoverDownArrow)
            {
                this->HoverUpArrow = FALSE;
                this->HoverDownArrow = FALSE;
                this->CommitUpdate();
            }
        }
    }
}

VOID PH_EMENU_DX::OnLButtonUp(
    _In_ HWND WindowHandle,
    _In_ LONG CursorX,
    _In_ LONG CursorY
    )
{
    const FLOAT surfacePadding = static_cast<FLOAT>(this->GetSurfacePaddingPixels()) / this->Scale;
    const FLOAT pt_x = static_cast<FLOAT>(CursorX) / this->Scale - surfacePadding;
    const FLOAT pt_y = static_cast<FLOAT>(CursorY) / this->Scale - surfacePadding;
    const FLOAT adjusted_pt_y = pt_y + this->ScrollOffset;

    // Ignore clicks on a visible scroll arrow.
    if ((this->CanScrollUp() && pt_y < this->ItemHeight) ||
        (this->CanScrollDown() && pt_y > this->Height - this->ItemHeight))
    {
        return;
    }

    if (pt_x >= 0 && pt_x < this->Width && pt_y >= this->VerticalPadding && pt_y < this->Height - this->VerticalPadding)
    {
        FLOAT currentY = this->VerticalPadding;

        for (ULONG i = 0; std::cmp_less(i, this->Menu->Items->Count); i++)
        {
            const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);
            const FLOAT h = FlagOn(item->Flags, PH_EMENU_SEPARATOR) ? this->SeparatorHeight : this->ItemHeight;

            if (adjusted_pt_y >= currentY && adjusted_pt_y < currentY + h)
            {
                if (!FlagOn(item->Flags, PH_EMENU_DISABLED | PH_EMENU_SEPARATOR))
                {
                    if (item->Items && std::cmp_greater(item->Items->Count, 0))
                    {
                        PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);

                        if (this->HoverItem != item || std::cmp_not_equal(this->HoverIndex, static_cast<LONG>(i)))
                        {
                            this->HoverItem = item;
                            this->HoverIndex = static_cast<LONG>(i);
                            this->CommitUpdate();
                        }

                        if (this->SubMenuContext && this->SubMenuContext->Menu != item)
                            this->CloseSubMenuChain();

                        if (!this->SubMenuContext || this->SubMenuContext->ExitLoop)
                            this->OpenSubMenu(FALSE);
                    }
                    else
                    {
                        this->CloseSubMenuChain();
                        this->SelectedItem = item;
                        this->ExitLoop = TRUE;
                        PostMessage(WindowHandle, WM_NULL, 0, 0);
                    }
                }
                break;
            }

            currentY += h;
        }
    }
}

VOID PH_EMENU_DX::OnKeyDown(
    _In_ HWND WindowHandle,
    _In_ ULONG VirtualKey
    )
{
    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);

    if (std::cmp_equal(this->Menu->Items->Count, 0))
        return;

    switch (VirtualKey)
    {
    case VK_ESCAPE:
        {
            this->ExitLoop = TRUE;
            PostMessage(WindowHandle, WM_NULL, 0, 0);
        }
        break;
    case VK_RIGHT:
        {
            if (
                this->HoverItem &&
                this->HoverItem->Items &&
                std::cmp_greater(this->HoverItem->Items->Count, 0) &&
                !FlagOn(this->HoverItem->Flags, PH_EMENU_DISABLED)
                )
            {
                this->OpenSubMenu(TRUE);
            }
        }
        break;
    case VK_LEFT:
        {
            if (this->IsSubMenu)
            {
                this->ExitLoop = TRUE;
                PostMessage(WindowHandle, WM_NULL, 0, 0);
            }
        }
        break;
    case VK_UP:
        {
            LONG next = this->HoverIndex - 1;

            if (std::cmp_less(next, 0L))
                next = static_cast<LONG>(this->Menu->Items->Count) - 1;

            const LONG start = next;

            while (FlagOn((static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[next]))->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
            {
                next--;
                if (std::cmp_less(next, 0L))
                    next = static_cast<LONG>(this->Menu->Items->Count) - 1;
                if (std::cmp_equal(next, start))
                    break;
            }

            if (!FlagOn((static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[next]))->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
                this->SetHoverIndex(static_cast<ULONG>(next));
        }
        break;
    case VK_DOWN:
        {
            LONG next = this->HoverIndex + 1;

            if (std::cmp_greater_equal(next, this->Menu->Items->Count))
                next = 0;

            const LONG start = next;

            while (FlagOn((static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[next]))->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
            {
                next++;
                if (std::cmp_greater_equal(next, this->Menu->Items->Count))
                    next = 0;
                if (std::cmp_equal(next, start))
                    break;
            }

            if (!FlagOn((static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[next]))->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
                this->SetHoverIndex(static_cast<ULONG>(next));
        }
        break;
    case VK_RETURN:
        {
            this->ActivateHoverItem();
        }
        break;
    }
}

VOID PH_EMENU_DX::OnSysKeyDown(
    _In_ HWND WindowHandle,
    _In_ ULONG VirtualKey,
    _In_ BOOLEAN Repeat
    )
{
    if (std::cmp_equal(VirtualKey, VK_MENU))
    {
        // Ignore auto-repeat so holding Alt doesn't flicker the cues.
        if (Repeat)
            return;

        this->ShowKeyboardCues ^= 1u;
        this->RebuildTextLayouts();
        this->CommitUpdate();
    }
    else if (std::cmp_equal(VirtualKey, VK_F10))
    {
        this->ExitLoop = TRUE;
        PostMessage(WindowHandle, WM_NULL, 0, 0);
    }
}

BOOLEAN PH_EMENU_DX::OnChar(
    _In_ HWND WindowHandle,
    _In_ WCHAR Character
    )
{
    const ULONG count = this->Menu->Items->Count;
    ULONG matches = 0;
    LONG first = -1;
    LONG next = -1;
    WCHAR key;

    if (std::cmp_equal(count, 0) || Character < L' ')
        return FALSE;

    key = PhUpcaseUnicodeChar(Character);

    // Mnemonic selection: a unique match activates the item; several matches
    // cycle the hover through them, starting after the current item.
    for (ULONG i = 0; std::cmp_less(i, count); i++)
    {
        const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[i]);

        if (FlagOn(item->Flags, PH_EMENU_SEPARATOR | PH_EMENU_DISABLED))
            continue;
        if (GetItemMnemonic(item) != key)
            continue;

        matches++;

        if (std::cmp_equal(first, -1))
            first = static_cast<LONG>(i);
        if (std::cmp_equal(next, -1) && std::cmp_greater(i, this->HoverIndex))
            next = static_cast<LONG>(i);
    }

    if (std::cmp_equal(matches, 0))
        return FALSE;

    if (std::cmp_equal(next, -1))
        next = first;

    PhKillTimer(WindowHandle, PH_WINDOW_TIMER_DEFAULT);
    this->SetHoverIndex(static_cast<ULONG>(next));

    if (std::cmp_equal(matches, 1))
        this->ActivateHoverItem();

    return TRUE;
}

VOID PH_EMENU_DX::OnActivateApp(
    _In_ HWND WindowHandle,
    _In_ BOOLEAN Active
    )
{
    if (!Active)
    {
        this->ExitLoop = TRUE;
        PostMessage(WindowHandle, WM_NULL, 0, 0);
    }
}

LRESULT PH_EMENU_DX::OnActivate(
    _In_ HWND WindowHandle,
    _In_ ULONG Type,
    _In_ HWND OtherWindow
    )
{
    if (std::cmp_equal(LOWORD(Type), WA_INACTIVE))
    {
        const HWND otherWnd = OtherWindow;
        const HWND popup = otherWnd ? GetLastActivePopup(otherWnd) : nullptr;

        if (IsWindowInMenuChain(otherWnd) || IsWindowInMenuChain(popup))
            return 0;

        if ((this->SubMenuContext && otherWnd == this->SubMenuContext->MenuWindow) ||
            (this->ParentContext && otherWnd == this->ParentContext->MenuWindow))
            return 0;

        this->ExitLoop = TRUE;
        PostMessage(WindowHandle, WM_NULL, 0, 0);
    }

    return 0;
}

VOID PH_EMENU_DX::OnCancelMode(
    _In_ HWND WindowHandle
    )
{
    this->ExitLoop = TRUE;
    this->CloseSubMenuChain();
    PostMessage(WindowHandle, WM_NULL, 0, 0);
}

VOID PH_EMENU_DX::OnUpdateUiState(
    _In_ HWND WindowHandle,
    _In_ USHORT Action,
    _In_ USHORT UiStateFlags
    )
{
    if (FlagOn(UiStateFlags, UISF_HIDEACCEL))
    {
        const BOOL newShowCues = (std::cmp_equal(Action, UIS_CLEAR));

        if (std::cmp_not_equal(this->ShowKeyboardCues, newShowCues))
        {
            this->ShowKeyboardCues = newShowCues;
            this->RebuildTextLayouts();
            this->CommitUpdate();
        }
    }
}

LRESULT CALLBACK PH_EMENU_DX::MouseHookCallback(
    _In_ INT nCode,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    if (std::cmp_equal(nCode, HC_ACTION) &&
        (std::cmp_equal(wParam, WM_LBUTTONDOWN) ||
         std::cmp_equal(wParam, WM_RBUTTONDOWN) ||
         std::cmp_equal(wParam, WM_MBUTTONDOWN) ||
         std::cmp_equal(wParam, WM_XBUTTONDOWN)))
    {
        const PMSLLHOOKSTRUCT hs = reinterpret_cast<PMSLLHOOKSTRUCT>(lParam);

        // Compare against the menu bodies, not the windows: the transparent shadow
        // padding around a menu is part of its window but is not a menu click.
        if (IsPointInMenuBody(hs->pt))
            return CallNextHookEx(nullptr, nCode, wParam, lParam);

        // Clicks targeting another window on this thread are handled by EnterMessageLoop
        // after MSGF_MENU filtering so menu bar toggle clicks can be consumed first.
        const HWND targetWindow = WindowFromPoint(hs->pt);
        if (targetWindow && std::cmp_equal(GetWindowThreadProcessId(targetWindow, nullptr), HandleToUlong(NtCurrentThreadId())))
            return CallNextHookEx(nullptr, nCode, wParam, lParam);

        // Low-level hooks run on the installing thread. Post cancellation asynchronously
        // so we never re-enter WindowProc synchronously or stall system-wide mouse input.
        PostCancelThreadMenus();
    }

    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

/**
 * Posts WM_CANCELMODE asynchronously to every menu shown by the calling thread, innermost first.
 */
VOID PH_EMENU_DX::PostCancelThreadMenus()
{
    HWND* windows = nullptr;
    ULONG count = 0;
    const ULONG currentThreadId = HandleToUlong(NtCurrentThreadId());

    PhAcquireQueuedLockShared(&MenuListLock);
    if (MenuList && std::cmp_greater(MenuList->Count, 0))
    {
        windows = static_cast<HWND*>(PhAllocate(MenuList->Count * sizeof(HWND)));

        for (ULONG i = 0; std::cmp_less(i, MenuList->Count); i++)
        {
            const PPH_EMENU_DX menuContext = static_cast<PPH_EMENU_DX>(MenuList->Items[i]);

            if (std::cmp_equal(menuContext->ThreadId, currentThreadId) && menuContext->MenuWindow)
                windows[count++] = menuContext->MenuWindow;
        }
    }
    PhReleaseQueuedLockShared(&MenuListLock);

    if (windows)
    {
        for (ULONG i = count; std::cmp_greater(i, 0); i--)
            PostMessage(windows[i - 1], WM_CANCELMODE, 0, 0);
        PhFree(windows);
    }
}

/**
 * Cancels every menu (including submenus) shown by the calling thread, innermost first.
 */
VOID PH_EMENU_DX::CancelThreadMenus()
{
    HWND* windows = nullptr;
    ULONG count = 0;
    const ULONG currentThreadId = HandleToUlong(NtCurrentThreadId());

    PhAcquireQueuedLockShared(&MenuListLock);
    if (MenuList && std::cmp_greater(MenuList->Count, 0))
    {
        windows = static_cast<HWND*>(PhAllocate(MenuList->Count * sizeof(HWND)));

        for (ULONG i = 0; std::cmp_less(i, MenuList->Count); i++)
        {
            const PPH_EMENU_DX menuContext = static_cast<PPH_EMENU_DX>(MenuList->Items[i]);

            if (std::cmp_equal(menuContext->ThreadId, currentThreadId) && menuContext->MenuWindow)
                windows[count++] = menuContext->MenuWindow;
        }
    }
    PhReleaseQueuedLockShared(&MenuListLock);

    if (windows)
    {
        for (ULONG i = count; std::cmp_greater(i, 0); i--)
            SendMessage(windows[i - 1], WM_CANCELMODE, 0, 0);
        PhFree(windows);
    }
}

BOOLEAN PH_EMENU_DX::IsMenuSupported(
    _In_ PPH_EMENU Menu
    )
{
    constexpr ULONG unsupportedFlags = PH_EMENU_MENUBARBREAK | PH_EMENU_MENUBREAK | PH_EMENU_RIGHTORDER | PH_EMENU_MAINMENU | PH_EMENU_HIGHLIGHT;

    if (FlagOn(Menu->Flags, PH_EMENU_MAINMENU))
        return FALSE;
    if (!Menu->Items || std::cmp_equal(Menu->Items->Count, 0))
        return FALSE;

    for (ULONG i = 0; std::cmp_less(i, Menu->Items->Count); i++)
    {
        const PPH_EMENU_ITEM item = static_cast<PPH_EMENU_ITEM>(Menu->Items->Items[i]);

        if (FlagOn(item->Flags, unsupportedFlags))
            return FALSE;
        if (item->DelayFunction)
            return FALSE;

        // Empty submenus are drawn as plain items, so only recurse into populated ones.
        if (item->Items && std::cmp_not_equal(item->Items->Count, 0) && !IsMenuSupported(item))
            return FALSE;
    }

    return TRUE;
}

VOID PH_EMENU_DX::UnregisterWindowClass()
{
    ResetGlobalResources();

    PhAcquireQueuedLockExclusive(&MenuListLock);
    if (MenuList)
    {
        PhDereferenceObject(MenuList);
        MenuList = nullptr;
    }
    PhReleaseQueuedLockExclusive(&MenuListLock);

    //UnregisterClass(PH_EMENU_DX_CLASSNAME, reinterpret_cast<HINSTANCE>(PhInstanceHandle));
}

PVOID PH_EMENU_DX::GetDynamicProcedure(
    _Inout_ PVOID* CachedProcedure,
    _In_ PCWSTR LibraryName,
    _In_ PCSTR ProcedureName
    )
{
    PVOID procedure = ReadPointerAcquire(CachedProcedure);

    if (!procedure)
    {
        PVOID baseAddress;

        if (baseAddress = PhLoadLibrary(LibraryName))
        {
            if (procedure = PhGetProcedureAddress(baseAddress, ProcedureName, 0))
            {
                WritePointerRelease(CachedProcedure, procedure);
            }
        }
    }

    return procedure;
}

HRESULT PH_EMENU_DX::DynamicD3D11CreateDevice(
    _In_opt_ IDXGIAdapter* Adapter,
    _In_ D3D_DRIVER_TYPE DriverType,
    _In_ UINT Flags,
    _Out_ ID3D11Device** Device,
    _Out_opt_ D3D_FEATURE_LEVEL* FeatureLevel,
    _Out_opt_ ID3D11DeviceContext** ImmediateContext
    )
{
    using D3D11_CREATE_DEVICE_FN = HRESULT (WINAPI*)(IDXGIAdapter*, D3D_DRIVER_TYPE, HMODULE, UINT, const D3D_FEATURE_LEVEL*, UINT, UINT, ID3D11Device**, D3D_FEATURE_LEVEL*, ID3D11DeviceContext**);
    static PVOID procedure = nullptr;
    D3D11_CREATE_DEVICE_FN createDevice;

    *Device = nullptr;
    if (ImmediateContext)
        *ImmediateContext = nullptr;

    createDevice = reinterpret_cast<D3D11_CREATE_DEVICE_FN>(GetDynamicProcedure(&procedure, L"d3d11.dll", "D3D11CreateDevice"));

    if (!createDevice)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return createDevice(Adapter, DriverType, nullptr, Flags, nullptr, 0, D3D11_SDK_VERSION, Device, FeatureLevel, ImmediateContext);
}

HRESULT PH_EMENU_DX::DynamicD3D10CreateDevice1(
    _In_ D3D10_DRIVER_TYPE DriverType,
    _In_ UINT Flags,
    _In_ D3D10_FEATURE_LEVEL1 HardwareLevel,
    _Out_ ID3D10Device1** Device
    )
{
    using D3D10_CREATE_DEVICE1_FN = HRESULT (WINAPI*)(IDXGIAdapter*, D3D10_DRIVER_TYPE, HMODULE, UINT, D3D10_FEATURE_LEVEL1, UINT, ID3D10Device1**);
    static PVOID procedure = nullptr;
    D3D10_CREATE_DEVICE1_FN createDevice;

    *Device = nullptr;

    createDevice = reinterpret_cast<D3D10_CREATE_DEVICE1_FN>(GetDynamicProcedure(&procedure, L"d3d10_1.dll", "D3D10CreateDevice1"));

    if (!createDevice)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return createDevice(nullptr, DriverType, nullptr, Flags, HardwareLevel, D3D10_1_SDK_VERSION, Device);
}

HRESULT PH_EMENU_DX::DynamicD2D1CreateFactory(
    _In_ D2D1_FACTORY_TYPE FactoryType,
    _In_ REFIID Iid,
    _In_opt_ const D2D1_FACTORY_OPTIONS* FactoryOptions,
    _Out_ void** Factory
    )
{
    // D2D1CreateFactory has C++ overloads in d2d1.h, so spell out the export's type.
    using D2D1_CREATE_FACTORY_FN = HRESULT (WINAPI*)(D2D1_FACTORY_TYPE, REFIID, const D2D1_FACTORY_OPTIONS*, void**);
    static PVOID procedure = nullptr;
    D2D1_CREATE_FACTORY_FN createFactory;

    *Factory = nullptr;

    createFactory = reinterpret_cast<D2D1_CREATE_FACTORY_FN>(GetDynamicProcedure(&procedure, L"d2d1.dll", "D2D1CreateFactory"));

    if (!createFactory)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return createFactory(FactoryType, Iid, FactoryOptions, Factory);
}

HRESULT PH_EMENU_DX::DynamicDWriteCreateFactory(
    _In_ DWRITE_FACTORY_TYPE FactoryType,
    _In_ REFIID Iid,
    _Out_ IUnknown** Factory
    )
{
    using DWRITE_CREATE_FACTORY_FN = HRESULT (WINAPI*)(DWRITE_FACTORY_TYPE, REFIID, IUnknown**);
    static PVOID procedure = nullptr;
    DWRITE_CREATE_FACTORY_FN createFactory;

    *Factory = nullptr;

    createFactory = reinterpret_cast<DWRITE_CREATE_FACTORY_FN>(GetDynamicProcedure(&procedure, L"dwrite.dll", "DWriteCreateFactory"));

    if (!createFactory)
        return HRESULT_FROM_WIN32(ERROR_PROC_NOT_FOUND);

    return createFactory(FactoryType, Iid, Factory);
}

VOID PH_EMENU_DX::ResetGlobalResources()
{
    PhAcquireQueuedLockExclusive(&SharedLock);
    ReleaseSharedResources();
    PhReleaseQueuedLockExclusive(&SharedLock);
}

// Caller must hold SharedLock exclusively. Menus keep their own references,
// so objects in use by open menus stay alive until those menus release them.
VOID PH_EMENU_DX::ReleaseSharedResources()
{
#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (SharedD3D11On12Device)
    {
        SharedD3D11On12Device->Release();
        SharedD3D11On12Device = nullptr;
    }
    if (SharedD3D11Device12)
    {
        SharedD3D11Device12->Release();
        SharedD3D11Device12 = nullptr;
    }
    if (SharedD3D12CommandQueue)
    {
        SharedD3D12CommandQueue->Release();
        SharedD3D12CommandQueue = nullptr;
    }
    if (SharedD3D12Device)
    {
        SharedD3D12Device->Release();
        SharedD3D12Device = nullptr;
    }
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
    if (SharedD3D11Device)
    {
        SharedD3D11Device->Release();
        SharedD3D11Device = nullptr;
    }
#endif
    if (SharedD3DDevice)
    {
        SharedD3DDevice->Release();
        SharedD3DDevice = nullptr;
    }
    if (SharedD2DDevice)
    {
        SharedD2DDevice->Release();
        SharedD2DDevice = nullptr;
    }
    if (SharedD2DFactory)
    {
        SharedD2DFactory->Release();
        SharedD2DFactory = nullptr;
    }
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    // Other threads' graphics devices are rebuilt when they see the new generation.
    if (ThreadCompositionFlsIndex != FLS_OUT_OF_INDEXES)
    {
        THREAD_COMPOSITION* composition = static_cast<THREAD_COMPOSITION*>(FlsGetValue(ThreadCompositionFlsIndex));

        if (composition && composition->GraphicsDevice)
        {
            composition->GraphicsDevice->Release();
            composition->GraphicsDevice = nullptr;
        }
    }
#else
    if (SharedCompositionDevice3)
    {
        SharedCompositionDevice3->Release();
        SharedCompositionDevice3 = nullptr;
    }
    if (SharedDesktopDevice)
    {
        SharedDesktopDevice->Release();
        SharedDesktopDevice = nullptr;
    }
    if (SharedDCompDevice)
    {
        SharedDCompDevice->Release();
        SharedDCompDevice = nullptr;
    }
#endif
    if (SharedWicFactory)
    {
        SharedWicFactory->Release();
        SharedWicFactory = nullptr;
    }
    if (SharedDWriteFactory)
    {
        SharedDWriteFactory->Release();
        SharedDWriteFactory = nullptr;
    }

    SharedGeneration++;
}

HRESULT PH_EMENU_DX::CreateSharedD3DDevice()
{
    HRESULT status = E_FAIL;

    // Keep whichever device the shared D2D device was built on. Retrying a
    // previously failed backend here would leave D3D and D2D on different devices.
#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (SharedD3D12Device && SharedD3D12CommandQueue && SharedD3D11Device12 && SharedD3D11On12Device)
        return S_OK;
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
    if (SharedD3D11Device)
        return S_OK;
#endif
    if (SharedD3DDevice)
        return S_OK;

#if defined(PH_EMENU_DX_ENABLE_D3D12)
    if (HR_FAILED(status))
    {
        if (!SharedD3D12Device)
        {
            status = D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&SharedD3D12Device));

            if (HR_FAILED(status))
                goto D3D12Cleanup;

            {
                D3D12_COMMAND_QUEUE_DESC desc = { D3D12_COMMAND_LIST_TYPE_DIRECT };
                status = SharedD3D12Device->CreateCommandQueue(&desc, IID_PPV_ARGS(&SharedD3D12CommandQueue));
            }

            if (HR_FAILED(status))
                goto D3D12Cleanup;

            {
                IUnknown* commandQueues[] = { SharedD3D12CommandQueue };
                status = D3D11On12CreateDevice(
                    SharedD3D12Device,
                    D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                    nullptr,
                    0,
                    commandQueues,
                    static_cast<UINT>(std::size(commandQueues)),
                    0,
                    &SharedD3D11Device12,
                    nullptr,
                    nullptr
                    );
            }

            if (HR_FAILED(status))
                goto D3D12Cleanup;

            status = SharedD3D11Device12->QueryInterface(IID_PPV_ARGS(&SharedD3D11On12Device));

        D3D12Cleanup:
            if (HR_FAILED(status))
            {
                if (SharedD3D11On12Device)
                {
                    SharedD3D11On12Device->Release();
                    SharedD3D11On12Device = nullptr;
                }
                if (SharedD3D11Device12)
                {
                    SharedD3D11Device12->Release();
                    SharedD3D11Device12 = nullptr;
                }
                if (SharedD3D12CommandQueue)
                {
                    SharedD3D12CommandQueue->Release();
                    SharedD3D12CommandQueue = nullptr;
                }
                if (SharedD3D12Device)
                {
                    SharedD3D12Device->Release();
                    SharedD3D12Device = nullptr;
                }
            }
        }
    }
#endif
#if defined(PH_EMENU_DX_ENABLE_D3D11)
    if (HR_FAILED(status))
    {
        if (!SharedD3D11Device)
        {
            D3D_FEATURE_LEVEL featureLevel;
            ID3D11DeviceContext* d3dContext = nullptr;

            status = DynamicD3D11CreateDevice(
                nullptr,
#ifdef PH_EMENU_DX_ENABLE_WARP
                D3D_DRIVER_TYPE_WARP,
#else
                D3D_DRIVER_TYPE_HARDWARE,
#endif
                D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                &SharedD3D11Device,
                &featureLevel,
                &d3dContext
                );

            if (d3dContext)
                d3dContext->Release();

            // D2D and the compositors share the immediate context, which isn't thread safe
            // by default. Menus on other threads and the preload worker use it concurrently.
            if (HR_SUCCESS(status))
            {
                ComPtr<ID3D10Multithread> multithread;

                if (HR_SUCCESS(SharedD3D11Device->QueryInterface(IID_PPV_ARGS(&multithread))))
                    multithread->SetMultithreadProtected(TRUE);
            }
        }
        else
        {
            status = S_OK;
        }
    }
#endif
    if (HR_FAILED(status))
    {
        if (!SharedD3DDevice)
        {
            status = DynamicD3D10CreateDevice1(
                D3D10_DRIVER_TYPE_HARDWARE,
                D3D10_CREATE_DEVICE_BGRA_SUPPORT,
                D3D10_FEATURE_LEVEL_10_1,
                &SharedD3DDevice
                );
        }
        else
        {
            status = S_OK;
        }
    }

    return status;
}

HRESULT PH_EMENU_DX::CreateSharedD2DFactory()
{
    HRESULT status = S_OK;

    if (!SharedD2DFactory)
    {
        constexpr D2D1_FACTORY_OPTIONS options = { D2D1_DEBUG_LEVEL_NONE };

        status = DynamicD2D1CreateFactory(
            D2D1_FACTORY_TYPE_MULTI_THREADED, // Shared across GUI threads
            __uuidof(ID2D1Factory1),
            &options,
            reinterpret_cast<void**>(&SharedD2DFactory)
            );
    }

    return status;
}

HRESULT PH_EMENU_DX::CreateSharedD2DDevice()
{
    HRESULT status;
    IDXGIDevice* dxgiDevice = nullptr;

    status = CreateSharedD2DFactory();

    if (HR_FAILED(status))
        goto CleanupExit;

#ifdef PH_EMENU_DX_ENABLE_D3D12
    if (SharedD3D11Device12 && !dxgiDevice)
        status = SharedD3D11Device12->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
    if (SharedD3D11Device && !dxgiDevice)
        status = SharedD3D11Device->QueryInterface(IID_PPV_ARGS(&dxgiDevice));
#endif
    if (SharedD3DDevice && !dxgiDevice)
        status = SharedD3DDevice->QueryInterface(IID_PPV_ARGS(&dxgiDevice));

    if (HR_FAILED(status) || !dxgiDevice)
    {
        if (HR_SUCCESS(status))
            status = E_FAIL;
        goto CleanupExit;
    }

    if (SharedD2DFactory && !SharedD2DDevice)
    {
        status = SharedD2DFactory->CreateDevice(dxgiDevice, &SharedD2DDevice);
    }

CleanupExit:
    if (dxgiDevice)
        dxgiDevice->Release();

    return status;
}

HRESULT PH_EMENU_DX::CreateSharedDCompDevice()
{
    HRESULT status = S_OK;

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    THREAD_COMPOSITION* composition = GetThreadComposition();

    if (!composition)
        return E_OUTOFMEMORY;

    // Hold our own STA COM reference for the lifetime of this thread's composition
    // objects so they are released before the apartment tears down during thread exit.
    if (!composition->ComInitialized)
    {
        const HRESULT comStatus = PhInitializeWindowsRuntime(TRUE);

        if (comStatus == S_OK || comStatus == S_FALSE)
            composition->ComInitialized = TRUE;
    }

    // The graphics device wraps the shared D3D device; drop it after a device-lost reset.
    if (composition->GraphicsDevice && std::cmp_not_equal(composition->Generation, SharedGeneration))
    {
        composition->GraphicsDevice->Release();
        composition->GraphicsDevice = nullptr;
    }

    if (!composition->Compositor)
    {
        // The compositor needs a DispatcherQueue on this thread. Keep an existing
        // queue (owned by someone else) and only create one when there is none.
        if (!composition->QueueController)
        {
            PVOID controller = nullptr;

            if (HR_SUCCESS(PhCreateDispatcherQueueForCurrentThread(&controller)))
                composition->QueueController = static_cast<IUnknown*>(controller);
        }

        status = PhDCompActivateInstance(
            RuntimeClass_Windows_UI_Composition_Compositor,
            IID_PPV_ARGS(&composition->Compositor)
            );

        if (HR_FAILED(status) || !composition->Compositor)
            return HR_FAILED(status) ? status : E_FAIL;
    }

    if (!composition->GraphicsDevice && composition->Compositor)
    {
        ComPtr<ICompositorInterop> compositorInterop;
        ComPtr<IDXGIDevice> dxgiDeviceLocal;

        status = composition->Compositor->QueryInterface(IID_PPV_ARGS(&compositorInterop));

        if (HR_FAILED(status))
            return status;

        {
#ifdef PH_EMENU_DX_ENABLE_D3D12
            if (SharedD3D11Device12 && !dxgiDeviceLocal)
                status = SharedD3D11Device12->QueryInterface(IID_PPV_ARGS(&dxgiDeviceLocal));
#endif
#ifdef PH_EMENU_DX_ENABLE_D3D11
            if (SharedD3D11Device && !dxgiDeviceLocal)
                status = SharedD3D11Device->QueryInterface(IID_PPV_ARGS(&dxgiDeviceLocal));
#endif
            if (SharedD3DDevice && !dxgiDeviceLocal)
                status = SharedD3DDevice->QueryInterface(IID_PPV_ARGS(&dxgiDeviceLocal));

            if (HR_SUCCESS(status) && !dxgiDeviceLocal)
                status = E_FAIL;
        }

        if (HR_FAILED(status))
            return status;

        status = compositorInterop->CreateGraphicsDevice(dxgiDeviceLocal.Get(), &composition->GraphicsDevice);

        if (HR_FAILED(status) || !composition->GraphicsDevice)
            return HR_FAILED(status) ? status : E_FAIL;

        composition->Generation = SharedGeneration;
    }
#endif

#ifndef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    // A D2D rendering device lets DirectComposition batch surface drawing.
    if (!SharedDesktopDevice)
    {
        status = PhDCompCreateDesktopDevice(SharedD2DDevice, IID_PPV_ARGS(&SharedDesktopDevice));

        if (HR_FAILED(status) || !SharedDesktopDevice)
            return HR_FAILED(status) ? status : E_FAIL;
    }

    if (!SharedDCompDevice)
    {
        status = SharedDesktopDevice->QueryInterface(IID_PPV_ARGS(&SharedDCompDevice));

        if (HR_FAILED(status) || !SharedDCompDevice)
            return HR_FAILED(status) ? status : E_FAIL;
    }

    if (!SharedCompositionDevice3)
        SharedDesktopDevice->QueryInterface(IID_PPV_ARGS(&SharedCompositionDevice3));
#endif

    return status;
}

HRESULT PH_EMENU_DX::CreateSharedTextAndImagingFactories()
{
    HRESULT status = S_OK;

    if (!SharedWicFactory)
    {
        status = PhGetClassObject(L"windowscodecs.dll", CLSID_WICImagingFactory, IID_PPV_ARGS(&SharedWicFactory));

        if (HR_FAILED(status))
            return status;
    }

    if (!SharedDWriteFactory)
    {
        status = DynamicDWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(&SharedDWriteFactory));
    }

    return status;
}

// Caller must hold SharedLock exclusively. Missing objects are created on demand,
// so a transient failure is retried by the next menu instead of being cached.
HRESULT PH_EMENU_DX::InitializeSharedResources()
{
    HRESULT status;

    status = CreateSharedD3DDevice();

    if (HR_FAILED(status))
        return status;

    status = CreateSharedD2DDevice();

    if (HR_FAILED(status))
        return status;

    status = CreateSharedDCompDevice();

    if (HR_FAILED(status))
        return status;

    status = CreateSharedTextAndImagingFactories();

    return status;
}

// Creates the thread-independent shared objects so the first menu doesn't have to, then
// draws a representative menu off screen. The compositor is bound to the thread showing
// the menu and is still created on demand. Failures are ignored; the first menu retries
// whatever is missing.
VOID PH_EMENU_DX::PreloadSharedResources()
{
    HRESULT status;
    PPH_EMENU menu;

    PhAcquireQueuedLockExclusive(&SharedLock);

    status = CreateSharedD3DDevice();

    if (HR_SUCCESS(status))
        status = CreateSharedD2DDevice();

    if (HR_SUCCESS(status))
        status = CreateSharedTextAndImagingFactories();

    PhReleaseQueuedLockExclusive(&SharedLock);

    PreloadCompositionLibraries();

    if (HR_FAILED(status))
        return;

    // Cover the text styles and glyphs menus use: normal, bold and disabled labels,
    // shortcuts, a check mark, a separator and the hover highlight.
    menu = PhCreateEMenu();
    PhInsertEMenuItem(menu, PhCreateEMenuItem(PH_EMENU_DEFAULT, 1, L"ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz\bEnter", nullptr, nullptr), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(PH_EMENU_CHECKED, 2, L"ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz\bCtrl+Shift+C", nullptr, nullptr), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuSeparator(), ULONG_MAX);
    PhInsertEMenuItem(menu, PhCreateEMenuItem(PH_EMENU_DISABLED, 3, L"&Disabled...\bDel", nullptr, nullptr), ULONG_MAX);

    {
        PH_EMENU_DX context(menu, 0, 0, PhEnableThemeSupport, nullptr);

        status = context.PreloadDrawingResources();

        if (HR_FAILED(status))
        {
            dprintf("PhEMenuDx: Preload drawing failed with 0x%08x\n", status);
        }
    }

    PhDestroyEMenu(menu);
}

// Loads the composition libraries, which are otherwise loaded while the first menu opens.
VOID PH_EMENU_DX::PreloadCompositionLibraries()
{
#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
    ComPtr<IActivationFactory> compositorFactory;

    PhLoadLibrary(L"CoreMessaging.dll");
    PhDCompGetActivationFactory(RuntimeClass_Windows_UI_Composition_Compositor, IID_PPV_ARGS(&compositorFactory));
#endif
}

// Draws the menu and its shadow off screen, with no window or compositor. The first use of
// each D2D primitive and effect creates its shaders, and the first use of a font loads it;
// both are cached by the shared device and factories, not by the context drawing them.
// SharedLock is only held while taking references, so a menu opened meanwhile isn't blocked.
HRESULT PH_EMENU_DX::PreloadDrawingResources()
{
    HRESULT status;
    ComPtr<ID2D1Bitmap1> targetBitmap;
    RECT primaryRect = { .left = 0, .top = 0, .right = 1, .bottom = 1 };

    // Glyphs are cached per size, so use the scale of the primary monitor.
    this->Dpi = static_cast<FLOAT>(PhGetMonitorDpi(nullptr, &primaryRect));

    if (this->Dpi == 0.0f)
        this->Dpi = PH_EMENU_DX_DPI_BASE;

    this->Scale = this->Dpi / PH_EMENU_DX_DPI_BASE;

    status = this->InitializeTextFormats();

    if (HR_FAILED(status))
        return status;

    this->CalculateLayout();
    this->HoverItem = static_cast<PPH_EMENU_ITEM>(this->Menu->Items->Items[0]);

    PhAcquireQueuedLockExclusive(&SharedLock);
    status = this->CreateD2DDevice();
    PhReleaseQueuedLockExclusive(&SharedLock);

    if (HR_FAILED(status))
        return status;

    status = this->CreateDrawingResources();

    if (HR_FAILED(status))
        return status;

    status = this->InitializeBrushes();

    if (HR_FAILED(status))
        return status;

    status = this->DrawMenuBitmap();

    if (HR_FAILED(status))
        return status;

    // Stands in for the composition surfaces.
    status = this->D2DDeviceContext->CreateBitmap(
        this->MenuBitmap->GetPixelSize(),
        nullptr,
        0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &targetBitmap
        );

    if (HR_FAILED(status))
        return status;

#if !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) || defined(PH_EMENU_DX_ENABLE_DROPSHADOW)
    ComPtr<ID2D1Effect> shadowEffect;

    status = this->CreateShadowEffect(&shadowEffect);

    if (HR_FAILED(status))
        return status;
#endif

    this->D2DDeviceContext->SetTarget(targetBitmap.Get());
    this->D2DDeviceContext->SetDpi(PH_EMENU_DX_DPI_BASE, PH_EMENU_DX_DPI_BASE);
    this->D2DDeviceContext->BeginDraw();
    this->D2DDeviceContext->SetTransform(D2D1::Matrix3x2F::Identity());
#if !defined(PH_EMENU_DX_ENABLE_WINRT_COMPOSITION) || defined(PH_EMENU_DX_ENABLE_DROPSHADOW)
    this->D2DDeviceContext->DrawImage(shadowEffect.Get());
#endif
    this->D2DDeviceContext->DrawImage(
        this->MenuBitmap,
        D2D1_INTERPOLATION_MODE_NEAREST_NEIGHBOR,
        D2D1_COMPOSITE_MODE_SOURCE_COPY
        );

    return this->EndDrawRestore(nullptr, this->Dpi, this->Dpi);
}

// Caller must hold SharedLock exclusively. Glyph bitmaps only require the CPU-side
// D2D/WIC/DWrite factories and must not initialize D3D11 or WinRT Composition.
HRESULT PH_EMENU_DX::InitializeGlyphResources()
{
    HRESULT status = CreateSharedD2DFactory();

    if (HR_FAILED(status))
        return status;

    return CreateSharedTextAndImagingFactories();
}

#ifdef PH_EMENU_DX_ENABLE_WINRT_COMPOSITION
// Returns this thread's composition state, allocating it on first use. Only the
// owning thread touches it, so no lock is needed beyond SharedLock for the D3D device.
PH_EMENU_DX::THREAD_COMPOSITION* PH_EMENU_DX::GetThreadComposition()
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    THREAD_COMPOSITION* composition;

    if (PhBeginInitOnce(&initOnce))
    {
        // FLS callbacks run on the exiting thread, which is where the compositor must be released.
        ThreadCompositionFlsIndex = FlsAlloc(ThreadCompositionFlsCallback);
        PhEndInitOnce(&initOnce);
    }

    if (ThreadCompositionFlsIndex == FLS_OUT_OF_INDEXES)
        return nullptr;

    composition = static_cast<THREAD_COMPOSITION*>(FlsGetValue(ThreadCompositionFlsIndex));

    if (!composition)
    {
        composition = static_cast<THREAD_COMPOSITION*>(PhAllocateZeroSafe(sizeof(THREAD_COMPOSITION)));

        if (!composition)
            return nullptr;

        if (!FlsSetValue(ThreadCompositionFlsIndex, composition))
        {
            PhFree(composition);
            return nullptr;
        }
    }

    return composition;
}

VOID PH_EMENU_DX::ReleaseThreadComposition(
    _In_ THREAD_COMPOSITION* Composition
    )
{
    if (Composition->GraphicsDevice)
    {
        Composition->GraphicsDevice->Release();
        Composition->GraphicsDevice = nullptr;
    }
    if (Composition->Compositor)
    {
        Composition->Compositor->Release();
        Composition->Compositor = nullptr;
    }
    if (Composition->QueueController)
    {
        Composition->QueueController->Release();
        Composition->QueueController = nullptr;
    }
    if (Composition->ComInitialized)
    {
        Composition->ComInitialized = FALSE;
        PhUninitializeWindowsRuntime();
    }
}

VOID NTAPI PH_EMENU_DX::ThreadCompositionFlsCallback(
    _In_ PVOID Data
    )
{
    THREAD_COMPOSITION* composition = static_cast<THREAD_COMPOSITION*>(Data);

    if (!composition)
        return;

    // Don't call into WinRT/DWM while the process is tearing down.
    if (!RtlDllShutdownInProgress())
    {
        ReleaseThreadComposition(composition);
        PhFree(composition);
    }
}
#endif

VOID PH_EMENU_DX::RegisterMenuContext()
{
    this->ThreadId = HandleToUlong(NtCurrentThreadId());

    PhAcquireQueuedLockExclusive(&MenuListLock);
    if (!MenuList)
        MenuList = PhCreateList(PH_EMENU_DX_INITIAL_LIST_SIZE);
    PhAddItemList(MenuList, this);
    PhReleaseQueuedLockExclusive(&MenuListLock);
}

VOID PH_EMENU_DX::UnregisterMenuContext()
{
    PhAcquireQueuedLockExclusive(&MenuListLock);

    if (MenuList)
    {
        const ULONG index = PhFindItemList(MenuList, this);
        if (std::cmp_not_equal(index, ULONG_MAX))
            PhRemoveItemList(MenuList, index);
    }

    PhReleaseQueuedLockExclusive(&MenuListLock);
}

BOOL PH_EMENU_DX::IsWindowInMenuChain(
    _In_opt_ HWND hwnd
    )
{
    ULONG currentThreadId;

    if (!hwnd)
        return FALSE;

    // Only menus on the calling thread belong to its menu chain.
    currentThreadId = HandleToUlong(NtCurrentThreadId());

    PhAcquireQueuedLockShared(&MenuListLock);

    if (MenuList)
    {
        for (ULONG i = 0; std::cmp_less(i, MenuList->Count); i++)
        {
            const PPH_EMENU_DX cur = static_cast<PPH_EMENU_DX>(MenuList->Items[i]);

            if (std::cmp_not_equal(cur->ThreadId, currentThreadId))
                continue;

            if (cur->MenuWindow == hwnd || IsChild(cur->MenuWindow, hwnd))
            {
                PhReleaseQueuedLockShared(&MenuListLock);
                return TRUE;
            }
        }
    }

    PhReleaseQueuedLockShared(&MenuListLock);

    return FALSE;
}

RTL_ATOM PH_EMENU_DX::PhRegisterMenuClass()
{
    static PH_INITONCE initOnce = PH_INITONCE_INIT;
    static RTL_ATOM windowAtom = RTL_ATOM_INVALID_ATOM;

    if (PhBeginInitOnce(&initOnce))
    {
        WNDCLASSEX wcex;

        RtlZeroMemory(&wcex, sizeof(WNDCLASSEX));
        wcex.cbSize = sizeof(WNDCLASSEX);
        wcex.style = CS_GLOBALCLASS;// | CS_DROPSHADOW;
        wcex.lpfnWndProc = WindowProc;
        wcex.cbWndExtra = sizeof(PVOID);
        wcex.hInstance = reinterpret_cast<HINSTANCE>(PhInstanceHandle);
        wcex.hCursor = PhLoadCursor(nullptr, IDC_ARROW);
        wcex.lpszClassName = PH_EMENU_DX_CLASSNAME;
        windowAtom = RegisterClassEx(&wcex);

        PhEndInitOnce(&initOnce);
    }

    return windowAtom;
}

BOOLEAN PH_EMENU_DX::ShowInternal(
    _In_ PPH_EMENU Menu,
    _In_ HWND WindowHandle,
    _In_ ULONG Flags,
    _In_ ULONG Align,
    _In_ LONG X,
    _In_ LONG Y,
    _In_ BOOLEAN DarkMode,
    _In_opt_ PPH_EMENU_DX ParentContext,
    _Out_ PPH_EMENU_ITEM* SelectedItem
    )
{
    PH_EMENU_DX menuWindow(Menu, Flags, Align, DarkMode, ParentContext);
    return menuWindow.Run(WindowHandle, X, Y, SelectedItem);
}

/**
 * Creates the devices, fonts and shaders used by the DirectComposition menus ahead of the first menu.
 *
 * \remarks Creating a hardware D3D device loads the display driver and can take from a
 * hundred milliseconds to several seconds; a WARP device takes tens of milliseconds.
 * Call this function from a worker thread.
 */
VOID PhEMenuDxPreloadResources(
    VOID
    )
{
    // PhShowEMenuDX always uses the native menus in this case.
    if (!PhEnableEMenuDx)
        return;

    // Before Windows 11, PhShowEMenuDX always uses the native menus.
    if (WindowsVersion < WINDOWS_11)
        return;

    // Without DWM, PhShowEMenuDX always uses the native menus.
    if (!PhIsDesktopCompositionEnabled())
        return;

    PH_EMENU_DX::PreloadSharedResources();
}

VOID PhEMenuDxUnregisterClass()
{
    PH_EMENU_DX::UnregisterWindowClass();
}

// Renders a single font glyph into a 32bpp premultiplied top-down DIB. The result
// is an ordinary menu bitmap, so it works with both emenudx and TrackPopupMenu.
HBITMAP PH_EMENU_DX::CreateGlyphBitmap(
    _In_ PCWSTR Glyph,
    _In_ BOOLEAN ColorFont,
    _In_ COLORREF Color,
    _In_ LONG Size
    )
{
    HRESULT status = E_FAIL;
    HBITMAP bitmapHandle = nullptr;
    PVOID bits = nullptr;
    PCWSTR fontName = ColorFont ? PH_EMENU_DX_GLYPH_EMOJI_FONT_NAME : PH_EMENU_DX_GLYPH_FONT_NAME;
    ComPtr<ID2D1Factory1> d2dFactory;
    ComPtr<IDWriteFactory> dwriteFactory;
    ComPtr<IWICImagingFactory> wicFactory;
    ComPtr<IDWriteFontCollection> fontCollection;
    ComPtr<IDWriteTextFormat> textFormat;
    ComPtr<IDWriteTextLayout> textLayout;
    DWRITE_OVERHANG_METRICS overhang = {};
    ComPtr<IWICBitmap> wicBitmap;
    ComPtr<ID2D1RenderTarget> renderTarget;
    ComPtr<ID2D1SolidColorBrush> brush;

    if (!Glyph || Glyph[0] == UNICODE_NULL || std::cmp_less_equal(Size, 0) || std::cmp_greater(Size, PH_EMENU_DX_MAX_GLYPH_SIZE))
        return nullptr;

    PhAcquireQueuedLockExclusive(&SharedLock);
    if (HR_SUCCESS(InitializeGlyphResources()))
    {
        d2dFactory = SharedD2DFactory;
        dwriteFactory = SharedDWriteFactory;
        wicFactory = SharedWicFactory;
        status = d2dFactory && dwriteFactory && wicFactory ? S_OK : E_FAIL;
    }
    PhReleaseQueuedLockExclusive(&SharedLock);

    if (HR_FAILED(status))
        return nullptr;

    // Windows 10 has the MDL2 assets font, which shares most code points. A glyph the
    // icon font doesn't have would be drawn from a fallback font as a box or a letter,
    // so fail instead and let the caller pick another glyph.

    if (!ColorFont && HR_SUCCESS(dwriteFactory->GetSystemFontCollection(&fontCollection, FALSE)))
    {
        UINT32 index;
        BOOL exists = FALSE;
        ComPtr<IDWriteFontFamily> fontFamily;
        ComPtr<IDWriteFont> font;
        UINT32 codePoint = Glyph[0];

        if (HR_FAILED(fontCollection->FindFamilyName(fontName, &index, &exists)) || !exists)
        {
            fontName = PH_EMENU_DX_GLYPH_FONT_NAME_LEGACY;

            if (HR_FAILED(fontCollection->FindFamilyName(fontName, &index, &exists)) || !exists)
                return nullptr;
        }

        if (PH_UNICODE_UTF16_IS_HIGH_SURROGATE(Glyph[0]) && PH_UNICODE_UTF16_IS_LOW_SURROGATE(Glyph[1]))
        {
            codePoint = PH_UNICODE_UTF16_TO_CODE_POINT(Glyph[0], Glyph[1]);
        }

        if (HR_SUCCESS(fontCollection->GetFontFamily(index, &fontFamily)))
        {
            if (HR_SUCCESS(fontFamily->GetFirstMatchingFont(
                DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                &font
                )))
            {
                exists = FALSE;

                if (HR_FAILED(font->HasCharacter(codePoint, &exists)) || !exists)
                    return nullptr;
            }
        }
    }

    {
        FLOAT fontSize = static_cast<FLOAT>(Size);

        // Two passes: measure the drawn glyph (its ink, not the line box) and, for
        // emoji, grow or shrink the font so the ink fills the box. Fluent glyphs keep
        // the font size Windows draws them at. The second pass builds the final layout.
        for (ULONG pass = 0; std::cmp_less(pass, 2); pass++)
        {
            textFormat.Reset();
            textLayout.Reset();

            status = dwriteFactory->CreateTextFormat(
                fontName,
                nullptr,
                DWRITE_FONT_WEIGHT_NORMAL,
                DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                fontSize,
                PH_EMENU_DX_LOCALE_NAME,
                &textFormat
                );

            if (HR_FAILED(status))
                goto CleanupExit;

            textFormat->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER);
            textFormat->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
            textFormat->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);

            status = dwriteFactory->CreateTextLayout(
                Glyph,
                static_cast<UINT32>(PhCountStringZ(Glyph)),
                textFormat.Get(),
                static_cast<FLOAT>(Size),
                static_cast<FLOAT>(Size),
                &textLayout
                );

            if (HR_FAILED(status))
                goto CleanupExit;

            status = textLayout->GetOverhangMetrics(&overhang);

            if (HR_FAILED(status))
                goto CleanupExit;

            if (std::cmp_equal(pass, 0))
            {
                FLOAT inkWidth = static_cast<FLOAT>(Size) + overhang.left + overhang.right;
                FLOAT inkHeight = static_cast<FLOAT>(Size) + overhang.top + overhang.bottom;
                const FLOAT inkExtent = std::max(inkWidth, inkHeight);

                if (!ColorFont || inkExtent <= 0.0f)
                    break;

                fontSize = fontSize * static_cast<FLOAT>(Size) / inkExtent;
            }
        }
    }

    if (HR_FAILED(status))
        goto CleanupExit;

    status = wicFactory->CreateBitmap(
        static_cast<UINT>(Size),
        static_cast<UINT>(Size),
        GUID_WICPixelFormat32bppPBGRA,
        WICBitmapCacheOnLoad,
        &wicBitmap
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = d2dFactory->CreateWicBitmapRenderTarget(
        wicBitmap.Get(),
        D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            PH_EMENU_DX_DPI_BASE,
            PH_EMENU_DX_DPI_BASE
            ),
        &renderTarget
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    status = renderTarget->CreateSolidColorBrush(
        D2D1::ColorF(GetRValue(Color) / 255.0f, GetGValue(Color) / 255.0f, GetBValue(Color) / 255.0f),
        &brush
        );

    if (HR_FAILED(status))
        goto CleanupExit;

    {
        // Overhangs are how far the ink reaches past each edge of the box; shifting by
        // half their difference centers the ink itself.
        const D2D1_POINT_2F origin = D2D1::Point2F(
            (overhang.left - overhang.right) / PH_EMENU_DX_HALF_FACTOR,
            (overhang.top - overhang.bottom) / PH_EMENU_DX_HALF_FACTOR
            );

        // A transparent target can't take ClearType; the emoji font brings its own
        // colors and ignores the brush.
        renderTarget->BeginDraw();
        renderTarget->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        renderTarget->Clear(PH_EMENU_DX_COLOR_TRANSPARENT);
        renderTarget->DrawTextLayout(
            origin,
            textLayout.Get(),
            brush.Get(),
            ColorFont ? D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT : D2D1_DRAW_TEXT_OPTIONS_NONE
            );
        status = renderTarget->EndDraw();
    }

    if (HR_FAILED(status))
        goto CleanupExit;

    bitmapHandle = PhCreateDIBSection(nullptr, PHBF_TOPDOWNDIB, Size, Size, &bits);

    if (!bitmapHandle || !bits)
    {
        status = E_OUTOFMEMORY;
        goto CleanupExit;
    }

    {
        UINT stride;
        UINT bufferSize;

        if (!NT_SUCCESS(RtlUIntMult(static_cast<UINT>(Size), sizeof(ULONG), &stride)) ||
            !NT_SUCCESS(RtlUIntMult(stride, static_cast<UINT>(Size), &bufferSize)))
        {
            status = E_INVALIDARG;
            goto CleanupExit;
        }

        status = wicBitmap->CopyPixels(
            nullptr,
            stride,
            bufferSize,
            static_cast<PBYTE>(bits)
            );
    }

CleanupExit:
    if (HR_FAILED(status))
    {
        if (bitmapHandle)
        {
            DeleteBitmap(bitmapHandle);
            bitmapHandle = nullptr;
        }

        dprintf("PhEMenuDx: Glyph bitmap failed with 0x%08x\n", status);
    }

    return bitmapHandle;
}

/**
 * Renders a font glyph into a 32bpp premultiplied bitmap for use as a menu item bitmap.
 *
 * \param Glyph The glyph.
 * \param ColorFont TRUE to render the glyph using a color font, otherwise FALSE.
 * \param Color The color of the glyph.
 * \param Size The size of the bitmap, in pixels.
 * \return A handle to the bitmap, or NULL on failure.
 */
HBITMAP PhCreateEMenuGlyphBitmap(
    _In_ PCWSTR Glyph,
    _In_ BOOLEAN ColorFont,
    _In_ COLORREF Color,
    _In_ LONG Size
    )
{
    return PH_EMENU_DX::CreateGlyphBitmap(Glyph, ColorFont, Color, Size);
}
