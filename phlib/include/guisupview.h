/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2016
 *     dmex    2016-2026
 *
 */

#ifndef _PH_GUISUPPVIEW_H
#define _PH_GUISUPPVIEW_H

//
// IListview (Undocumented)
//

#ifndef LVM_QUERYINTERFACE
#define LVM_QUERYINTERFACE (LVM_FIRST + 189) // IListView, IListView2, IOleWindow, IVisualProperties, IPropertyControlSite, IListViewFooter
#endif

#ifndef LV_MAX_WORKAREAS
#define LV_MAX_WORKAREAS 16
#endif

/**
 * Work area rectangle with its monitor DPI (IListView::SetWorkAreasWithDpi/GetWorkAreasWithDpi).
 * At most LV_MAX_WORKAREAS entries are used.
 */
typedef struct tagLVWORKAREAWITHDPI
{
    RECT rcWorkArea;
    UINT dpi;
} LVWORKAREAWITHDPI, *PLVWORKAREAWITHDPI;

// {96A23E16-A1BC-11D1-B084-00C04FC33AA5}
DEFINE_GUID(IID_ILVRange, 0x96A23E16, 0xA1BC, 0x11D1, 0xB0, 0x84, 0x00, 0xC0, 0x4F, 0xC3, 0x3A, 0xA5);
// {E5B16AF2-3990-4681-A609-1F060CD14269}
DEFINE_GUID(IID_IListView, 0xE5B16AF2, 0x3990, 0x4681, 0xA6, 0x09, 0x1F, 0x06, 0x0C, 0xD1, 0x42, 0x69);
// {C327E26B-13C2-47F7-98E5-79EED1265E41} (Windows 10 1703+; same vtable as IID_IListView)
DEFINE_GUID(IID_IListView2, 0xC327E26B, 0x13C2, 0x47F7, 0x98, 0xE5, 0x79, 0xEE, 0xD1, 0x26, 0x5E, 0x41);
// {E6DFF6FD-BCD5-4162-9C65-A3B18C616FDB}
DEFINE_GUID(IID_IDrawPropertyControl, 0xE6DFF6FD, 0xBCD5, 0x4162, 0x9C, 0x65, 0xA3, 0xB1, 0x8C, 0x61, 0x6F, 0xDB);
// {1572DD51-443C-44B0-ACE4-38A005FC697E}
DEFINE_GUID(IID_IDrawPropertyControlWin10, 0x1572DD51, 0x443C, 0x44B0, 0xAC, 0xE4, 0x38, 0xA0, 0x05, 0xFC, 0x69, 0x7E);
// {F0034DA8-8A22-4151-8F16-2EBA76565BCC}
DEFINE_GUID(IID_IListViewFooter, 0xF0034DA8, 0x8A22, 0x4151, 0x8F, 0x16, 0x2E, 0xBA, 0x76, 0x56, 0x5B, 0xCC);
// {88EB9442-913B-4AB4-A741-DD99DCB7558B}
DEFINE_GUID(IID_IListViewFooterCallback, 0x88EB9442, 0x913B, 0x4AB4, 0xA7, 0x41, 0xDD, 0x99, 0xDC, 0xB7, 0x55, 0x8B);
// {44C09D56-8D3B-419D-A462-7B956B105B47}
DEFINE_GUID(IID_IOwnerDataCallback, 0x44C09D56, 0x8D3B, 0x419D, 0xA4, 0x62, 0x7B, 0x95, 0x6B, 0x10, 0x5B, 0x47);
// {5E82A4DD-9561-476A-8634-1BEBACBA4A38}
DEFINE_GUID(IID_IPropertyControl, 0x5E82A4DD, 0x9561, 0x476A, 0x86, 0x34, 0x1B, 0xEB, 0xAC, 0xBA, 0x4A, 0x38);
// {6E71A510-732A-4557-9596-A827E36DAF8F}
DEFINE_GUID(IID_IPropertyControlBase, 0x6E71A510, 0x732A, 0x4557, 0x95, 0x96, 0xA8, 0x27, 0xE3, 0x6D, 0xAF, 0x8F);
// {7AF7F355-1066-4E17-B1F2-19FE2F099CD2}
DEFINE_GUID(IID_IPropertyValue, 0x7AF7F355, 0x1066, 0x4E17, 0xB1, 0xF2, 0x19, 0xFE, 0x2F, 0x09, 0x9C, 0xD2);
// {11A66240-5489-42C2-AEBF-286FC831524C}
DEFINE_GUID(IID_ISubItemCallback, 0x11A66240, 0x5489, 0x42C2, 0xAE, 0xBF, 0x28, 0x6F, 0xC8, 0x31, 0x52, 0x4C);

// CLSID_CAsyncSubItemControlsView: {A1DCCC29-7C70-4821-97AE-67F04105EC91}
DEFINE_GUID(CLSID_CAsyncSubItemControlsView, 0xa1dccc29, 0x7c70, 0x4821, 0x97, 0xae, 0x67, 0xf0, 0x41, 0x5, 0xec, 0x91);
// CLSID_CFooterAreaView: {EBE684BF-3301-4A6D-83CE-E4D6851BE881}
DEFINE_GUID(CLSID_CFooterAreaView, 0xebe684bf, 0x3301, 0x4a6d, 0x83, 0xce, 0xe4, 0xd6, 0x85, 0x1b, 0xe8, 0x81);
// CLSID_CGroupedVirtualModeView: {A08A0F2D-0647-4443-9450-C460F4791046}
DEFINE_GUID(CLSID_CGroupedVirtualModeView, 0xa08a0f2d, 0x647, 0x4443, 0x94, 0x50, 0xc4, 0x60, 0xf4, 0x79, 0x10, 0x46);
// CLSID_CGroupSubsetView: {64A11699-104A-482A-9D85-CCFEA2EE3C94}
DEFINE_GUID(CLSID_CGroupSubsetView, 0x64a11699, 0x104a, 0x482a, 0x9d, 0x85, 0xcc, 0xfe, 0xa2, 0xee, 0x3c, 0x94);
// CLSID_CSubItemControlsView: {13E88673-D30C-46BA-8F2E-97C5CD024E73}
DEFINE_GUID(CLSID_CSubItemControlsView, 0x13e88673, 0xd30c, 0x46ba, 0x8f, 0x2e, 0x97, 0xc5, 0xcd, 0x2, 0x4e, 0x73);

// {1E8F0D70-7399-41BF-8598-7949A2DEC898}
DEFINE_GUID(CLSID_CBooleanControl, 0x1E8F0D70, 0x7399, 0x41BF, 0x85, 0x98, 0x79, 0x49, 0xA2, 0xDE, 0xC8, 0x98);
// {e2183960-9d58-4e9c-878a-4acc06ca564a}
DEFINE_GUID(CLSID_CCustomDrawMultiValuePropertyControl, 0xE2183960, 0x9D58, 0x4E9C, 0x87, 0x8A, 0x4A, 0xCC, 0x06, 0xCA, 0x56, 0x4A);
// {AB517586-73CF-489c-8D8C-5AE0EAD0613A}
DEFINE_GUID(CLSID_CCustomDrawPercentFullControl, 0xAB517586, 0x73CF, 0x489c, 0x8D, 0x8C, 0x5A, 0xE0, 0xEA, 0xD0, 0x61, 0x3A);
// {0d81ea0d-13bf-44b2-af1c-fcdf6be7927c}
DEFINE_GUID(CLSID_CCustomDrawProgressControl, 0x0d81ea0d, 0x13bf, 0x44B2, 0xAF, 0x1C, 0xFC, 0xDF, 0x6B, 0xE7, 0x92, 0x7C);
// {15756be1-a4ad-449c-b576-df3df0e068d3}
DEFINE_GUID(CLSID_CHyperlinkControl, 0x15756BE1, 0xA4AD, 0x449C, 0xB5, 0x76, 0xDF, 0x3D, 0xF0, 0xE0, 0x68, 0xD3);
// {53a01e9d-61cc-4cb0-83b1-31bc8df63156}
DEFINE_GUID(CLSID_CIconListControl, 0x53A01E9D, 0x61CC, 0x4CB0, 0x83, 0xB1, 0x31, 0xBC, 0x8D, 0xF6, 0x31, 0x56);
// {6A205B57-2567-4a2c-B881-F787FAB579A3}
DEFINE_GUID(CLSID_CInPlaceCalendarControl, 0x6A205B57, 0x2567, 0x4A2C, 0xB8, 0x81, 0xF7, 0x87, 0xFA, 0xB5, 0x79, 0xA3);
// {0EEA25CC-4362-4a12-850B-86EE61B0D3EB}
DEFINE_GUID(CLSID_CInPlaceDropListComboControl, 0x0EEA25CC, 0x4362, 0x4A12, 0x85, 0x0B, 0x86, 0xEE, 0x61, 0xB0, 0xD3, 0xEB);
// {A9CF0EAE-901A-4739-A481-E35B73E47F6D}
DEFINE_GUID(CLSID_CInPlaceEditBoxControl, 0xA9CF0EAE, 0x901A, 0x4739, 0xA4, 0x81, 0xE3, 0x5B, 0x73, 0xE4, 0x7F, 0x6D);
// {8EE97210-FD1F-4b19-91DA-67914005F020}
DEFINE_GUID(CLSID_CInPlaceMLEditBoxControl, 0x8EE97210, 0xFD1F, 0x4B19, 0x91, 0xDA, 0x67, 0x91, 0x40, 0x05, 0xF0, 0x20);
// {8e85d0ce-deaf-4ea1-9410-fd1a2105ceb5}
DEFINE_GUID(CLSID_CInPlaceMultiValuePropertyControl, 0x8E85D0CE, 0xDEAF, 0x4EA1, 0x94, 0x10, 0xFD, 0x1A, 0x21, 0x05, 0xCE, 0xB5);
// {85e94d25-0712-47ed-8cde-b0971177c6a1}
DEFINE_GUID(CLSID_CRatingControl, 0x85e94d25, 0x0712, 0x47ed, 0x8C, 0xDE, 0xB0, 0x97, 0x11, 0x77, 0xC6, 0xA1);
// {527c9a9b-b9a2-44b0-84f9-f0dc11c2bcfb}
DEFINE_GUID(CLSID_CStaticPropertyControl, 0x527C9A9B, 0xB9A2, 0x44B0, 0x84, 0xF9, 0xF0, 0xDC, 0x11, 0xC2, 0xBC, 0xFB);

// Additional CLSIDs observed in DllGetClassObject
// {49EB6558-C09C-46DC-8668-1F848C290D0B}
DEFINE_GUID(CLSID_GUID_49EB6558_C09C_46DC_8668_1F848C290D0B, 0x49EB6558, 0xC09C, 0x46DC, 0x86, 0x68, 0x1F, 0x84, 0x8C, 0x29, 0x0D, 0x0B);
// {169A0691-8DF9-11D1-A1C4-00C04FD75D13}
DEFINE_GUID(CLSID_GUID_169A0691_8DF9_11D1_A1C4_00C04FD75D13, 0x169A0691, 0x8DF9, 0x11D1, 0xA1, 0xC4, 0x00, 0xC0, 0x4F, 0xD7, 0x5D, 0x13);
// {DD313E04-FEFF-11D1-8ECD-0000F87A470C}
DEFINE_GUID(CLSID_GUID_DD313E04_FEFF_11D1_8ECD_0000F87A470C, 0xDD313E04, 0xFEFF, 0x11D1, 0x8E, 0xCD, 0x00, 0x00, 0xF8, 0x7A, 0x47, 0x0C);
// {E9711A2F-350F-4EC1-8EBD-21245A8B9376}
DEFINE_GUID(CLSID_GUID_E9711A2F_350F_4EC1_8EBD_21245A8B9376, 0xE9711A2F, 0x350F, 0x4EC1, 0x8E, 0xBD, 0x21, 0x24, 0x5A, 0x8B, 0x93, 0x76);
// {6D48E7F7-8ECD-404C-8E30-81C49E8E36EE}
DEFINE_GUID(CLSID_GUID_6D48E7F7_8ECD_404C_8E30_81C49E8E36EE, 0x6D48E7F7, 0x8ECD, 0x404C, 0x8E, 0x30, 0x81, 0xC4, 0x9E, 0x8E, 0x36, 0xEE);
// {E0DF7408-44FF-47D8-BE3B-79729980CAD8}
DEFINE_GUID(CLSID_GUID_E0DF7408_44FF_47D8_BE3B_79729980CAD8, 0xE0DF7408, 0x44FF, 0x47D8, 0xBE, 0x3B, 0x79, 0x72, 0x99, 0x80, 0xCA, 0xD8);

typedef enum tagPROPDESC_CONTROL_TYPE
{
    PROP_DESC_CONTROL_TYPE_DISPLAY = 0,
    PROP_DESC_CONTROL_TYPE_EDIT = 1,
    PROP_DESC_CONTROL_TYPE_CALENDAR = 2,
    PROP_DESC_CONTROL_TYPE_TEXTBOX = 3
} PROPCTL_CONTROL_TYPE;

typedef enum PROPCTL_RECT_TYPE
{
    PCRT_MINIMUM = 0,
    PCRT_IDEAL = 1
} PROPCTL_RECT_TYPE;

typedef _Enum_is_bitflag_ enum _LV_SUBITEM_EDIT_MODE
{
    LV_SUBITEM_EDIT_MODE_NONE = 0x00000000,
    LV_SUBITEM_EDIT_MODE_BEGIN_EDIT = 0x00000001,
    LV_SUBITEM_EDIT_MODE_COMMIT = 0x00000002,
    LV_SUBITEM_EDIT_MODE_CANCEL = 0x00000004
} LV_SUBITEM_EDIT_MODE;
DEFINE_ENUM_FLAG_OPERATORS(LV_SUBITEM_EDIT_MODE);

typedef _Enum_is_bitflag_ enum _LV_PROPERTY_CONTROL_FLAGS
{
    LV_PROPERTY_CONTROL_FLAG_NONE = 0x00000000,
    LV_PROPERTY_CONTROL_FLAG_VISIBLE = 0x00000001,
    LV_PROPERTY_CONTROL_FLAG_READONLY = 0x00000002,
    LV_PROPERTY_CONTROL_FLAG_HIGHLIGHT = 0x00000004
} LV_PROPERTY_CONTROL_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_PROPERTY_CONTROL_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_PROPERTY_CONTROL_FORMAT_FLAGS
{
    LV_PROPERTY_CONTROL_FORMAT_FLAG_NONE = 0x00000000,
    LV_PROPERTY_CONTROL_FORMAT_FLAG_PREFIX_NAME = 0x00000001,
    LV_PROPERTY_CONTROL_FORMAT_FLAG_FILENAME = 0x00000002,
    LV_PROPERTY_CONTROL_FORMAT_FLAG_ALWAYS_KB = 0x00000004
} LV_PROPERTY_CONTROL_FORMAT_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_PROPERTY_CONTROL_FORMAT_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_DRAWPCTL_WINDOWLESS_DRAW_MODE
{
    LV_DRAWPCTL_WINDOWLESS_DRAW_MODE_NONE = 0x00000000,
    LV_DRAWPCTL_WINDOWLESS_DRAW_MODE_HOT = 0x00000001
} LV_DRAWPCTL_WINDOWLESS_DRAW_MODE;
DEFINE_ENUM_FLAG_OPERATORS(LV_DRAWPCTL_WINDOWLESS_DRAW_MODE);

typedef _Enum_is_bitflag_ enum _LV_DRAWPCTL_TOOLTIP_FLAGS
{
    LV_DRAWPCTL_TOOLTIP_FLAG_NONE = 0x00000000,
    LV_DRAWPCTL_TOOLTIP_FLAG_CLIPPED = 0x00000001,
    LV_DRAWPCTL_TOOLTIP_FLAG_CUSTOM = 0x00000002
} LV_DRAWPCTL_TOOLTIP_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_DRAWPCTL_TOOLTIP_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_SELECTION_FLAGS
{
    LV_LISTVIEW_SELECTION_FLAG_NONE = 0x00000000,
    LV_LISTVIEW_SELECTION_FLAG_KEEP_SELECTION_VISIBLE = 0x00000001
} LV_LISTVIEW_SELECTION_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_SELECTION_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_TYPEAHEAD_FLAGS
{
    LV_LISTVIEW_TYPEAHEAD_FLAG_NONE = 0x00000000,
    LV_LISTVIEW_TYPEAHEAD_FLAG_ENABLED = 0x00000001,
    LV_LISTVIEW_TYPEAHEAD_FLAG_PREFIX_MATCH = 0x00000002
} LV_LISTVIEW_TYPEAHEAD_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_TYPEAHEAD_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_ICON_BULLYING_MODE
{
    LV_LISTVIEW_ICON_BULLYING_DISABLED = 0,
    LV_LISTVIEW_ICON_BULLYING_ENABLED = 1
} LV_LISTVIEW_ICON_BULLYING_MODE;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_ICON_BULLYING_MODE);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_QUIRKS_FLAGS
{
    LV_LISTVIEW_QUIRK_NONE = 0x00000000,
    LV_LISTVIEW_QUIRK_WORKAREAS = 0x00000001,
    LV_LISTVIEW_QUIRK_WORKAREAS_DPI = 0x00000002,
    LV_LISTVIEW_QUIRK_LEGACY_COMPAT = 0x00000004
} LV_LISTVIEW_QUIRKS_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_QUIRKS_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_PROPERTY_CONTROL_CREATE_FLAGS
{
    LV_PROPERTY_CONTROL_CREATE_FLAG_NONE = 0x00000000,
    LV_PROPERTY_CONTROL_CREATE_FLAG_VISIBLE = 0x00000001,
    LV_PROPERTY_CONTROL_CREATE_FLAG_TOOLTIP = 0x00000002,
    LV_PROPERTY_CONTROL_CREATE_FLAG_HIGHLIGHT = 0x00000004,
    LV_PROPERTY_CONTROL_CREATE_FLAG_ACTIVE = 0x00000008, // triggers v_CreateActiveWindow (in-place edit)
    LV_PROPERTY_CONTROL_CREATE_FLAG_TRACKING = 0x00000010 // mouse tracking / focus timer
} LV_PROPERTY_CONTROL_CREATE_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_PROPERTY_CONTROL_CREATE_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_SETITEMCOUNT_FLAGS
{
    LV_LISTVIEW_SETITEMCOUNT_FLAG_NONE = 0x00000000,
    LV_LISTVIEW_SETITEMCOUNT_FLAG_NOINVALIDATEALL = 0x00000001, // LVSICF_NOINVALIDATEALL
    LV_LISTVIEW_SETITEMCOUNT_FLAG_NOSCROLL = 0x00000002         // LVSICF_NOSCROLL
} LV_LISTVIEW_SETITEMCOUNT_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_SETITEMCOUNT_FLAGS);

typedef _Enum_is_bitflag_ enum _LV_LISTVIEW_ITEM_STATE_FLAGS
{
    // CListView::GetItemState/SetItemState pass these straight through as LVITEM.state/stateMask.
    LV_LISTVIEW_ITEM_STATE_NONE = 0x00000000,
    LV_LISTVIEW_ITEM_STATE_FOCUSED = 0x00000001,        // LVIS_FOCUSED
    LV_LISTVIEW_ITEM_STATE_SELECTED = 0x00000002,       // LVIS_SELECTED
    LV_LISTVIEW_ITEM_STATE_CUT = 0x00000004,            // LVIS_CUT
    LV_LISTVIEW_ITEM_STATE_DROPHILITED = 0x00000008,    // LVIS_DROPHILITED
    LV_LISTVIEW_ITEM_STATE_GLOW = 0x00000010,           // LVIS_GLOW
    LV_LISTVIEW_ITEM_STATE_ACTIVATING = 0x00000020,     // LVIS_ACTIVATING
    LV_LISTVIEW_ITEM_STATE_OVERLAYMASK = 0x00000F00,    // LVIS_OVERLAYMASK
    LV_LISTVIEW_ITEM_STATE_STATEIMAGEMASK = 0x0000F000  // LVIS_STATEIMAGEMASK
} LV_LISTVIEW_ITEM_STATE_FLAGS;
DEFINE_ENUM_FLAG_OPERATORS(LV_LISTVIEW_ITEM_STATE_FLAGS);

#ifndef __IOwnerDataCallback_INTERFACE_DEFINED__
#define __IOwnerDataCallback_INTERFACE_DEFINED__

typedef interface IOwnerDataCallback IOwnerDataCallback;

/**
 * IOwnerDataCallback
 *
 * Callback interface used by owner-data list views to query and set
 * positions and grouping relations of items, and to receive cache hints.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("44C09D56-8D3B-419D-A462-7B956B105B47")
IOwnerDataCallback : public IUnknown
{
public:
    /**
     * Retrieves the current position of an item.
     *
     * \param ItemIndex The zero-based index of the item.
     * \param Position Receives the item's position in view coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemPosition(_In_ LONG ItemIndex, _Out_ LPPOINT Position) = 0;

    /**
     * Sets the position of an item.
     *
     * \param ItemIndex The zero-based index of the item.
     * \param Position The desired item position in view coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItemPosition(_In_ LONG ItemIndex, _In_ POINT Position) = 0;

    /**
     * Maps a group-wide index to the control-wide item index.
     *
     * \param GroupIndex Zero-based list view group index.
     * \param GroupWideItemIndex Zero-based index of the item within the group.
     * \param TotalItemIndex Receives the control-wide item index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemInGroup(_In_ LONG GroupIndex, _In_ LONG GroupWideItemIndex, _Out_ PLONG TotalItemIndex) = 0;

    /**
     * Retrieves the group for a specific occurrence of an item.
     *
     * \param ItemIndex Control-wide zero-based item index.
     * \param OccurrenceIndex Zero-based occurrence index of the item.
     * \param GroupIndex Receives the group's zero-based index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemGroup(_In_ LONG ItemIndex, _In_ LONG OccurrenceIndex, _Out_ PLONG GroupIndex) = 0;

    /**
     * Retrieves how often an item occurs in the control.
     *
     * \param ItemIndex Control-wide zero-based item index.
     * \param OccurrenceCount Receives the number of occurrences.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemGroupCount(_In_ LONG ItemIndex, _Out_ PLONG OccurrenceCount) = 0;

    /**
     * Provides a cache hint for a range of items.
     *
     * \param FirstItem First item to cache (group-wide index).
     * \param LastItem Last item to cache (group-wide index).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE OnCacheHint(_In_ LVITEMINDEX FirstItem, _In_ LVITEMINDEX LastItem) = 0;
};

#else

typedef struct IOwnerDataCallbackVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IOwnerDataCallback *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IOwnerDataCallback *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IOwnerDataCallback *This);
    HRESULT (STDMETHODCALLTYPE *GetItemPosition)(_In_ IOwnerDataCallback *This, _In_ LONG ItemIndex, _Out_ LPPOINT Position);
    HRESULT (STDMETHODCALLTYPE *SetItemPosition)(_In_ IOwnerDataCallback *This, _In_ LONG ItemIndex, _In_ POINT Position);
    HRESULT (STDMETHODCALLTYPE *GetItemInGroup)(_In_ IOwnerDataCallback *This, _In_ LONG GroupIndex, _In_ LONG GroupWideItemIndex, _Out_ PLONG TotalItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetItemGroup)(_In_ IOwnerDataCallback *This, _In_ LONG ItemIndex, _In_ LONG OccurrenceIndex, _Out_ PLONG GroupIndex);
    HRESULT (STDMETHODCALLTYPE *GetItemGroupCount)(_In_ IOwnerDataCallback *This, _In_ LONG ItemIndex, _Out_ PLONG OccurrenceCount);
    HRESULT (STDMETHODCALLTYPE *OnCacheHint)(_In_ IOwnerDataCallback *This, _In_ LVITEMINDEX FirstItem, _In_ LVITEMINDEX LastItem);

    END_INTERFACE
} IOwnerDataCallbackVtbl;

interface IOwnerDataCallback
{
    CONST_VTBL struct IOwnerDataCallbackVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IOwnerDataCallback_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IOwnerDataCallback_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IOwnerDataCallback_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IOwnerDataCallback_GetItemPosition(This,ItemIndex,Position) \
    ((This)->lpVtbl->GetItemPosition(This,ItemIndex,Position))
#define IOwnerDataCallback_SetItemPosition(This,ItemIndex,Position) \
    ((This)->lpVtbl->SetItemPosition(This,ItemIndex,Position))
#define IOwnerDataCallback_GetItemInGroup(This,GroupIndex,GroupWideItemIndex,TotalItemIndex) \
    ((This)->lpVtbl->GetItemInGroup(This,GroupIndex,GroupWideItemIndex,TotalItemIndex))
#define IOwnerDataCallback_GetItemGroup(This,ItemIndex,OccurrenceIndex,GroupIndex) \
    ((This)->lpVtbl->GetItemGroup(This,ItemIndex,OccurrenceIndex,GroupIndex))
#define IOwnerDataCallback_GetItemGroupCount(This,ItemIndex,OccurrenceCount) \
    ((This)->lpVtbl->GetItemGroupCount(This,ItemIndex,OccurrenceCount))
#define IOwnerDataCallback_OnCacheHint(This,FirstItem,LastItem) \
    ((This)->lpVtbl->OnCacheHint(This,FirstItem,LastItem))
#endif

#endif // C++ or C interface
#endif // __IOwnerDataCallback_INTERFACE_DEFINED__

#ifndef __ISubItemCallback_INTERFACE_DEFINED__
#define __ISubItemCallback_INTERFACE_DEFINED__

typedef interface ISubItemCallback ISubItemCallback;

/**
 * ISubItemCallback
 *
 * Callback interface for subitem operations in a custom list view. Allows
 * retrieving subitem titles, providing editing/controls per subitem or group,
 * and invoking custom verbs.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("11A66240-5489-42C2-AEBF-286FC831524C")
ISubItemCallback : public IUnknown
{
public:
    /**
     * Retrieves the title of a subitem.
     *
     * \param SubItemIndex Zero-based subitem index.
     * \param Buffer Wide-character buffer to receive the title.
     * \param BufferSize Buffer size in characters.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSubItemTitle(_In_ LONG SubItemIndex, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize) = 0;

    /**
     * Retrieves a control interface for a specific subitem.
     *
     * \param ItemIndex Zero-based item index.
     * \param SubItemIndex Zero-based subitem index.
     * \param RequiredInterface IID of the required control interface.
     * \param ppObject Receives the interface pointer for the subitem control.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSubItemControl(_In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ REFIID RequiredInterface, _COM_Outptr_ void** ppObject) = 0; // IPropertyControl

    /**
     * Begins editing a subitem.
     *
     * \param ItemIndex Zero-based item index.
     * \param SubItemIndex Zero-based subitem index.
     * \param Mode Edit mode flags.
     * \param RequiredInterface IID of the required editing control interface.
     * \param ppObject Receives the interface pointer for the editing control.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE BeginSubItemEdit(
        _In_ LONG ItemIndex,
        _In_ LONG SubItemIndex,
        _In_ LV_SUBITEM_EDIT_MODE Mode,
        _In_ REFIID RequiredInterface,
        _COM_Outptr_ void** ppObject
        ) = 0; // IPropertyControl

    /**
     * Ends editing of a subitem.
     *
     * \param ItemIndex Zero-based item index.
     * \param SubItemIndex Zero-based subitem index.
     * \param Mode Edit mode flags.
     * \param ppObject The property control used during editing.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EndSubItemEdit(_In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ LV_SUBITEM_EDIT_MODE Mode, _Inout_opt_ void** ppObject) = 0; // IPropertyControl

    /**
     * Begins editing a group.
     *
     * \param GroupIndex Zero-based group index.
     * \param RequiredInterface IID of the required editing control interface.
     * \param ppObject Receives the interface pointer for the editing control.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE BeginGroupEdit(_In_ LONG GroupIndex, _In_ REFIID RequiredInterface, _COM_Outptr_ void** ppObject) = 0; // IPropertyControl

    /**
     * Ends editing of a group.
     *
     * \param GroupIndex Zero-based group index.
     * \param Mode Edit mode flags.
     * \param ppObject The property control used during editing.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EndGroupEdit(_In_ LONG GroupIndex, _In_ LV_SUBITEM_EDIT_MODE Mode, _Inout_opt_ void** ppObject) = 0; // IPropertyControl

    /**
     * Invokes a custom verb on a subitem.
     *
     * \param ItemIndex Zero-based item index.
     * \param Verb The verb to invoke (wide string).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE OnInvokeVerb(_In_ LONG ItemIndex, _In_ LPCWSTR Verb) = 0;
};

#else

typedef struct ISubItemCallbackVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ ISubItemCallback *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ ISubItemCallback *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ ISubItemCallback *This);
    HRESULT (STDMETHODCALLTYPE *GetSubItemTitle)(_In_ ISubItemCallback *This, _In_ LONG SubItemIndex, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize);
    HRESULT (STDMETHODCALLTYPE *GetSubItemControl)(_In_ ISubItemCallback *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ REFIID RequiredInterface, _COM_Outptr_ void** ppObject);
    HRESULT (STDMETHODCALLTYPE *BeginSubItemEdit)(_In_ ISubItemCallback *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ LV_SUBITEM_EDIT_MODE Mode, _In_ REFIID RequiredInterface, _COM_Outptr_ void** ppObject);
    HRESULT (STDMETHODCALLTYPE *EndSubItemEdit)(_In_ ISubItemCallback *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ LV_SUBITEM_EDIT_MODE Mode, _Inout_opt_ void** ppObject);
    HRESULT (STDMETHODCALLTYPE *BeginGroupEdit)(_In_ ISubItemCallback *This, _In_ LONG GroupIndex, _In_ REFIID RequiredInterface, _COM_Outptr_ void** ppObject);
    HRESULT (STDMETHODCALLTYPE *EndGroupEdit)(_In_ ISubItemCallback *This, _In_ LONG GroupIndex, _In_ LV_SUBITEM_EDIT_MODE Mode, _Inout_opt_ void** ppObject);
    HRESULT (STDMETHODCALLTYPE *OnInvokeVerb)(_In_ ISubItemCallback *This, _In_ LONG ItemIndex, _In_ LPCWSTR Verb);

    END_INTERFACE
} ISubItemCallbackVtbl;

interface ISubItemCallback
{
    CONST_VTBL struct ISubItemCallbackVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define ISubItemCallback_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define ISubItemCallback_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define ISubItemCallback_Release(This) \
    ((This)->lpVtbl->Release(This))
#define ISubItemCallback_GetSubItemTitle(This,SubItemIndex,Buffer,BufferSize) \
    ((This)->lpVtbl->GetSubItemTitle(This,SubItemIndex,Buffer,BufferSize))
#define ISubItemCallback_GetSubItemControl(This,ItemIndex,SubItemIndex,RequiredInterface,ppObject) \
    ((This)->lpVtbl->GetSubItemControl(This,ItemIndex,SubItemIndex,RequiredInterface,ppObject))
#define ISubItemCallback_BeginSubItemEdit(This,ItemIndex,SubItemIndex,Mode,RequiredInterface,ppObject) \
    ((This)->lpVtbl->BeginSubItemEdit(This,ItemIndex,SubItemIndex,Mode,RequiredInterface,ppObject))
#define ISubItemCallback_EndSubItemEdit(This,ItemIndex,SubItemIndex,Mode,ppObject) \
    ((This)->lpVtbl->EndSubItemEdit(This,ItemIndex,SubItemIndex,Mode,ppObject))
#define ISubItemCallback_BeginGroupEdit(This,GroupIndex,RequiredInterface,ppObject) \
    ((This)->lpVtbl->BeginGroupEdit(This,GroupIndex,RequiredInterface,ppObject))
#define ISubItemCallback_EndGroupEdit(This,GroupIndex,Mode,ppObject) \
    ((This)->lpVtbl->EndGroupEdit(This,GroupIndex,Mode,ppObject))
#define ISubItemCallback_OnInvokeVerb(This,ItemIndex,Verb) \
    ((This)->lpVtbl->OnInvokeVerb(This,ItemIndex,Verb))
#endif

#endif // C++ or C interface
#endif // __ISubItemCallback_INTERFACE_DEFINED__

#ifndef __IPropertyValue_INTERFACE_DEFINED__
#define __IPropertyValue_INTERFACE_DEFINED__

typedef interface IPropertyValue IPropertyValue;

/**
 * IPropertyValue (IID_IPropertyValue).
 *
 * A property key and its value (or values) passed to property controls.
 * Implemented by the Windows shell, not comctl32.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("7AF7F355-1066-4E17-B1F2-19FE2F099CD2")
IPropertyValue : public IUnknown
{
public:
    /**
     * Sets the property key the value belongs to.
     *
     * \param PropertyKey The property key.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetPropertyKey(_In_ PROPERTYKEY const* PropertyKey) = 0;

    /**
     * Retrieves the property key the value belongs to.
     *
     * \param PropertyKey Receives the property key.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetPropertyKey(_Out_ PROPERTYKEY* PropertyKey) = 0;

    /**
     * Retrieves the value.
     *
     * \param Value Receives a copy of the value; the caller clears it.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetValue(_Out_ PROPVARIANT* Value) = 0;

    /**
     * Initializes the value.
     *
     * \param Value The initial value.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InitValue(_In_ PROPVARIANT const* Value) = 0;

    /**
     * Searches a multi-value property for a value.
     *
     * \param Value The value to find.
     * \param ValueIndex Receives the index of the value.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE HasValue(_In_ PROPVARIANT const* Value, _Out_ PLONG ValueIndex) = 0;

    /**
     * Inserts a value into a multi-value property.
     *
     * \param ValueIndex Index the value is inserted at.
     * \param Value The value to insert.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertValue(_In_ LONG ValueIndex, _In_ PROPVARIANT const* Value) = 0;

    /**
     * Appends a value to a multi-value property.
     *
     * \param Value The value to append.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE AppendValue(_In_ PROPVARIANT const* Value) = 0;

    /**
     * Removes a value from a multi-value property.
     *
     * \param Value The value to remove.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE DeleteValue(_In_ PROPVARIANT const* Value) = 0;

    /**
     * Retrieves one value of a multi-value property.
     *
     * \param ValueIndex Zero-based value index.
     * \param Value Receives a copy of the value; the caller clears it.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetValueAt(_In_ LONG ValueIndex, _Out_ PROPVARIANT* Value) = 0;

    /**
     * Retrieves the number of values in a multi-value property.
     *
     * \param Count Receives the number of values.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetCount(_Out_ PLONG Count) = 0;
};

#else

typedef struct IPropertyValueVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IPropertyValue *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IPropertyValue *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IPropertyValue *This);
    HRESULT (STDMETHODCALLTYPE *SetPropertyKey)(_In_ IPropertyValue *This, _In_ PROPERTYKEY const* PropertyKey);
    HRESULT (STDMETHODCALLTYPE *GetPropertyKey)(_In_ IPropertyValue *This, _Out_ PROPERTYKEY* PropertyKey);
    HRESULT (STDMETHODCALLTYPE *GetValue)(_In_ IPropertyValue *This, _Out_ PROPVARIANT* Value);
    HRESULT (STDMETHODCALLTYPE *InitValue)(_In_ IPropertyValue *This, _In_ PROPVARIANT const* Value);
    HRESULT (STDMETHODCALLTYPE *HasValue)(_In_ IPropertyValue *This, _In_ PROPVARIANT const* Value, _Out_ PLONG ValueIndex);
    HRESULT (STDMETHODCALLTYPE *InsertValue)(_In_ IPropertyValue *This, _In_ LONG ValueIndex, _In_ PROPVARIANT const* Value);
    HRESULT (STDMETHODCALLTYPE *AppendValue)(_In_ IPropertyValue *This, _In_ PROPVARIANT const* Value);
    HRESULT (STDMETHODCALLTYPE *DeleteValue)(_In_ IPropertyValue *This, _In_ PROPVARIANT const* Value);
    HRESULT (STDMETHODCALLTYPE *GetValueAt)(_In_ IPropertyValue *This, _In_ LONG ValueIndex, _Out_ PROPVARIANT* Value);
    HRESULT (STDMETHODCALLTYPE *GetCount)(_In_ IPropertyValue *This, _Out_ PLONG Count);

    END_INTERFACE
} IPropertyValueVtbl;

interface IPropertyValue
{
    CONST_VTBL struct IPropertyValueVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IPropertyValue_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IPropertyValue_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IPropertyValue_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IPropertyValue_SetPropertyKey(This,PropertyKey) \
    ((This)->lpVtbl->SetPropertyKey(This,PropertyKey))
#define IPropertyValue_GetPropertyKey(This,PropertyKey) \
    ((This)->lpVtbl->GetPropertyKey(This,PropertyKey))
#define IPropertyValue_GetValue(This,Value) \
    ((This)->lpVtbl->GetValue(This,Value))
#define IPropertyValue_InitValue(This,Value) \
    ((This)->lpVtbl->InitValue(This,Value))
#define IPropertyValue_HasValue(This,Value,ValueIndex) \
    ((This)->lpVtbl->HasValue(This,Value,ValueIndex))
#define IPropertyValue_InsertValue(This,ValueIndex,Value) \
    ((This)->lpVtbl->InsertValue(This,ValueIndex,Value))
#define IPropertyValue_AppendValue(This,Value) \
    ((This)->lpVtbl->AppendValue(This,Value))
#define IPropertyValue_DeleteValue(This,Value) \
    ((This)->lpVtbl->DeleteValue(This,Value))
#define IPropertyValue_GetValueAt(This,ValueIndex,Value) \
    ((This)->lpVtbl->GetValueAt(This,ValueIndex,Value))
#define IPropertyValue_GetCount(This,Count) \
    ((This)->lpVtbl->GetCount(This,Count))
#endif

#endif // C++ or C interface
#endif // __IPropertyValue_INTERFACE_DEFINED__

#ifndef __IPropertyControlBase_INTERFACE_DEFINED__
#define __IPropertyControlBase_INTERFACE_DEFINED__

typedef interface IPropertyControlBase IPropertyControlBase;

/**
 * IPropertyControlBase (IID_IPropertyControlBase).
 *
 * Common methods of the shell property controls used for subitems.
 * Implemented by the Windows shell, not comctl32.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("6E71A510-732A-4557-9596-A827E36DAF8F")
IPropertyControlBase : public IUnknown
{
public:
    /**
     * Initializes the control.
     *
     * \param Site The hosting site.
     * \param Type The control type (PROPDESC_CONTROL_TYPE).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Initialize(_In_ IUnknown* Site, _In_ enum tagPROPDESC_CONTROL_TYPE Type) = 0;

    /**
     * Calculates the size of the control.
     *
     * \param RectType Which rectangle to measure.
     * \param hdc Device context used for measuring.
     * \param Proposed Optional proposed size.
     * \param Size Receives the size.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSize(_In_ enum PROPCTL_RECT_TYPE RectType, _In_ HDC hdc, _In_opt_ SIZE const* Proposed, _Out_ SIZE* Size) = 0;

    /**
     * Sets the visual style used by the control.
     *
     * \param SubAppName Optional application name (see SetWindowTheme).
     * \param SubIdList Optional class ID list (see SetWindowTheme).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWindowTheme(_In_opt_ PCWSTR SubAppName, _In_opt_ PCWSTR SubIdList) = 0;

    /**
     * Sets the font used by the control.
     *
     * \param Font The font, or NULL for the default.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFont(_In_opt_ HFONT Font) = 0;

    /**
     * Sets the text color used by the control.
     *
     * \param ColorRef The text color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetForeColor(_In_ COLORREF ColorRef) = 0;

    /**
     * Retrieves the control flags.
     *
     * \param Flags Receives the flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFlags(_Out_ LV_PROPERTY_CONTROL_FLAGS* Flags) = 0;

    /**
     * Changes the control flags.
     *
     * \param Mask Flags to change.
     * \param Flags New values for the flags in Mask.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFlags(_In_ LV_PROPERTY_CONTROL_FLAGS Mask, _In_ LV_PROPERTY_CONTROL_FLAGS Flags) = 0;

    /**
     * Calculates the window rectangle needed for a client rectangle.
     *
     * \param WindowHandle The control window.
     * \param WindowRect Receives the window rectangle.
     * \param ClientRect Optional client rectangle.
     * \param Flags Adjustment flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE AdjustWindowRectPCB(_In_ HWND WindowHandle, _Out_ RECT* WindowRect, _In_opt_ RECT const* ClientRect, _In_ LONG Flags) = 0;

    /**
     * Sets the value the control displays.
     *
     * \param Value The value object (IPropertyValue), or NULL.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetValue(_In_opt_ IUnknown* Value) = 0;

    /**
     * Performs the control's default action.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InvokeDefaultAction(void) = 0;

    /**
     * Destroys the control's window and resources.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Destroy(void) = 0;

    /**
     * Sets how the value is formatted for display.
     *
     * \param Flags Format flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFormatFlags(_In_ LV_PROPERTY_CONTROL_FORMAT_FLAGS Flags) = 0;

    /**
     * Retrieves how the value is formatted for display.
     *
     * \param Flags Receives the format flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFormatFlags(_Out_ LV_PROPERTY_CONTROL_FORMAT_FLAGS* Flags) = 0;
};

#else

typedef struct IPropertyControlBaseVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IPropertyControlBase *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IPropertyControlBase *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IPropertyControlBase *This);
    HRESULT (STDMETHODCALLTYPE *Initialize)(_In_ IPropertyControlBase *This, _In_ IUnknown* Site, _In_ enum tagPROPDESC_CONTROL_TYPE Type);
    HRESULT (STDMETHODCALLTYPE *GetSize)(_In_ IPropertyControlBase *This, _In_ enum PROPCTL_RECT_TYPE RectType, _In_ HDC hdc, _In_opt_ SIZE const* Proposed, _Out_ SIZE* Size);
    HRESULT (STDMETHODCALLTYPE *SetWindowTheme)(_In_ IPropertyControlBase *This, _In_opt_ PCWSTR SubAppName, _In_opt_ PCWSTR SubIdList);
    HRESULT (STDMETHODCALLTYPE *SetFont)(_In_ IPropertyControlBase *This, _In_opt_ HFONT Font);
    HRESULT (STDMETHODCALLTYPE *SetForeColor)(_In_ IPropertyControlBase *This, _In_ COLORREF ColorRef);
    HRESULT (STDMETHODCALLTYPE *GetFlags)(_In_ IPropertyControlBase *This, _Out_ LV_PROPERTY_CONTROL_FLAGS* Flags);
    HRESULT (STDMETHODCALLTYPE *SetFlags)(_In_ IPropertyControlBase *This, _In_ LV_PROPERTY_CONTROL_FLAGS Mask, _In_ LV_PROPERTY_CONTROL_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *AdjustWindowRectPCB)(_In_ IPropertyControlBase *This, _In_ HWND WindowHandle, _Out_ RECT* WindowRect, _In_opt_ RECT const* ClientRect, _In_ LONG Flags);
    HRESULT (STDMETHODCALLTYPE *SetValue)(_In_ IPropertyControlBase *This, _In_opt_ IUnknown* Value);
    HRESULT (STDMETHODCALLTYPE *InvokeDefaultAction)(_In_ IPropertyControlBase *This);
    HRESULT (STDMETHODCALLTYPE *Destroy)(_In_ IPropertyControlBase *This);
    HRESULT (STDMETHODCALLTYPE *SetFormatFlags)(_In_ IPropertyControlBase *This, _In_ LV_PROPERTY_CONTROL_FORMAT_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetFormatFlags)(_In_ IPropertyControlBase *This, _Out_ LV_PROPERTY_CONTROL_FORMAT_FLAGS* Flags);

    END_INTERFACE
} IPropertyControlBaseVtbl;

interface IPropertyControlBase
{
    CONST_VTBL struct IPropertyControlBaseVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IPropertyControlBase_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IPropertyControlBase_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IPropertyControlBase_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IPropertyControlBase_Initialize(This,Site,Type) \
    ((This)->lpVtbl->Initialize(This,Site,Type))
#define IPropertyControlBase_GetSize(This,RectType,hdc,Proposed,Size) \
    ((This)->lpVtbl->GetSize(This,RectType,hdc,Proposed,Size))
#define IPropertyControlBase_SetWindowTheme(This,SubAppName,SubIdList) \
    ((This)->lpVtbl->SetWindowTheme(This,SubAppName,SubIdList))
#define IPropertyControlBase_SetFont(This,Font) \
    ((This)->lpVtbl->SetFont(This,Font))
#define IPropertyControlBase_SetForeColor(This,ColorRef) \
    ((This)->lpVtbl->SetForeColor(This,ColorRef))
#define IPropertyControlBase_GetFlags(This,Flags) \
    ((This)->lpVtbl->GetFlags(This,Flags))
#define IPropertyControlBase_SetFlags(This,Mask,Flags) \
    ((This)->lpVtbl->SetFlags(This,Mask,Flags))
#define IPropertyControlBase_AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags) \
    ((This)->lpVtbl->AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags))
#define IPropertyControlBase_SetValue(This,Value) \
    ((This)->lpVtbl->SetValue(This,Value))
#define IPropertyControlBase_InvokeDefaultAction(This) \
    ((This)->lpVtbl->InvokeDefaultAction(This))
#define IPropertyControlBase_Destroy(This) \
    ((This)->lpVtbl->Destroy(This))
#define IPropertyControlBase_SetFormatFlags(This,Flags) \
    ((This)->lpVtbl->SetFormatFlags(This,Flags))
#define IPropertyControlBase_GetFormatFlags(This,Flags) \
    ((This)->lpVtbl->GetFormatFlags(This,Flags))
#endif

#endif // C++ or C interface
#endif // __IPropertyControlBase_INTERFACE_DEFINED__

#ifndef __IListViewFooterCallback_INTERFACE_DEFINED__
#define __IListViewFooterCallback_INTERFACE_DEFINED__

typedef interface IListViewFooterCallback IListViewFooterCallback;

/**
 * IListViewFooterCallback (IID_IListViewFooterCallback).
 *
 * Implemented by the application to receive footer button notifications.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("88EB9442-913B-4AB4-A741-DD99DCB7558B")
IListViewFooterCallback : public IUnknown
{
public:
    /**
     * Called when a footer button is clicked.
     *
     * \param ItemIndex Zero-based button index.
     * \param ItemLParam The value passed to IListViewFooter::InsertButton.
     * \param RemoveFooter Set to TRUE to remove the footer.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE OnButtonClicked(_In_ LONG ItemIndex, _In_ LPARAM ItemLParam, _Out_ PLONG RemoveFooter) = 0;

    /**
     * Called when a footer button is destroyed.
     *
     * \param ItemIndex Zero-based button index.
     * \param ItemLParam The value passed to IListViewFooter::InsertButton.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE OnDestroyButton(_In_ LONG ItemIndex, _In_ LPARAM ItemLParam) = 0;
};

#else

typedef struct IListViewFooterCallbackVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IListViewFooterCallback *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IListViewFooterCallback *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IListViewFooterCallback *This);
    HRESULT (STDMETHODCALLTYPE *OnButtonClicked)(_In_ IListViewFooterCallback *This, _In_ LONG ItemIndex, _In_ LPARAM ItemLParam, _Out_ PLONG RemoveFooter);
    HRESULT (STDMETHODCALLTYPE *OnDestroyButton)(_In_ IListViewFooterCallback *This, _In_ LONG ItemIndex, _In_ LPARAM ItemLParam);

    END_INTERFACE
} IListViewFooterCallbackVtbl;

interface IListViewFooterCallback
{
    CONST_VTBL struct IListViewFooterCallbackVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IListViewFooterCallback_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IListViewFooterCallback_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IListViewFooterCallback_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IListViewFooterCallback_OnButtonClicked(This,ItemIndex,ItemLParam,RemoveFooter) \
    ((This)->lpVtbl->OnButtonClicked(This,ItemIndex,ItemLParam,RemoveFooter))
#define IListViewFooterCallback_OnDestroyButton(This,ItemIndex,ItemLParam) \
    ((This)->lpVtbl->OnDestroyButton(This,ItemIndex,ItemLParam))
#endif

#endif // C++ or C interface
#endif // __IListViewFooterCallback_INTERFACE_DEFINED__

#ifndef __IListViewFooter_INTERFACE_DEFINED__
#define __IListViewFooter_INTERFACE_DEFINED__

typedef interface IListViewFooter IListViewFooter;

/**
 * IListViewFooter (IID_IListViewFooter).
 *
 * Footer area with buttons shown below the items, returned by LVM_QUERYINTERFACE.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("F0034DA8-8A22-4151-8F16-2EBA76565BCC")
IListViewFooter : public IUnknown
{
public:
    /**
     * Checks whether the footer area is shown.
     *
     * \param Visible Receives TRUE if the footer is visible.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE IsVisible(_Out_ PBOOL Visible) = 0;

    /**
     * Retrieves the footer button that has focus.
     *
     * \param ItemIndex Receives the focused button index, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFooterFocus(_Out_ PLONG ItemIndex) = 0;

    /**
     * Moves focus to a footer button.
     *
     * \param ItemIndex Zero-based button index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFooterFocus(_In_ LONG ItemIndex) = 0;

    /**
     * Sets the text shown above the footer buttons.
     *
     * \param Text The text.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetIntroText(_In_ PCWSTR Text) = 0;

    /**
     * Shows the footer area.
     *
     * \param Callback Callback that receives button notifications.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Show(_In_ IListViewFooterCallback* Callback) = 0;

    /**
     * Removes all footer buttons.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE RemoveAllButtons(void) = 0;

    /**
     * Inserts a footer button.
     *
     * \param InsertAt Index the button is inserted at.
     * \param ButtonText The button text.
     * \param SubText Optional secondary text.
     * \param ImageIndex Index into the list view's image list.
     * \param lParam Application value associated with the button.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertButton(
        _In_ LONG InsertAt,
        _In_ PCWSTR ButtonText,
        _In_opt_ PCWSTR SubText,
        _In_ UINT ImageIndex,
        _In_ LONG_PTR lParam
        ) = 0;

    /**
     * Retrieves the application value associated with a footer button.
     *
     * \param ItemIndex Zero-based button index.
     * \param lParam Receives the value passed to InsertButton.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetButtonLParam(_In_ LONG ItemIndex, _Out_ LONG_PTR* lParam) = 0;
};

#else

typedef struct IListViewFooterVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IListViewFooter *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IListViewFooter *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IListViewFooter *This);
    HRESULT (STDMETHODCALLTYPE *IsVisible)(_In_ IListViewFooter *This, _Out_ PBOOL Visible);
    HRESULT (STDMETHODCALLTYPE *GetFooterFocus)(_In_ IListViewFooter *This, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *SetFooterFocus)(_In_ IListViewFooter *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *SetIntroText)(_In_ IListViewFooter *This, _In_ PCWSTR Text);
    HRESULT (STDMETHODCALLTYPE *Show)(_In_ IListViewFooter *This, _In_ IListViewFooterCallback* Callback);
    HRESULT (STDMETHODCALLTYPE *RemoveAllButtons)(_In_ IListViewFooter *This);
    HRESULT (STDMETHODCALLTYPE *InsertButton)(_In_ IListViewFooter *This, _In_ LONG InsertAt, _In_ PCWSTR ButtonText, _In_opt_ PCWSTR SubText, _In_ UINT ImageIndex, _In_ LONG_PTR lParam);
    HRESULT (STDMETHODCALLTYPE *GetButtonLParam)(_In_ IListViewFooter *This, _In_ LONG ItemIndex, _Out_ LONG_PTR* lParam);

    END_INTERFACE
} IListViewFooterVtbl;

interface IListViewFooter
{
    CONST_VTBL struct IListViewFooterVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IListViewFooter_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IListViewFooter_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IListViewFooter_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IListViewFooter_IsVisible(This,Visible) \
    ((This)->lpVtbl->IsVisible(This,Visible))
#define IListViewFooter_GetFooterFocus(This,ItemIndex) \
    ((This)->lpVtbl->GetFooterFocus(This,ItemIndex))
#define IListViewFooter_SetFooterFocus(This,ItemIndex) \
    ((This)->lpVtbl->SetFooterFocus(This,ItemIndex))
#define IListViewFooter_SetIntroText(This,Text) \
    ((This)->lpVtbl->SetIntroText(This,Text))
#define IListViewFooter_Show(This,Callback) \
    ((This)->lpVtbl->Show(This,Callback))
#define IListViewFooter_RemoveAllButtons(This) \
    ((This)->lpVtbl->RemoveAllButtons(This))
#define IListViewFooter_InsertButton(This,InsertAt,ButtonText,SubText,ImageIndex,lParam) \
    ((This)->lpVtbl->InsertButton(This,InsertAt,ButtonText,SubText,ImageIndex,lParam))
#define IListViewFooter_GetButtonLParam(This,ItemIndex,lParam) \
    ((This)->lpVtbl->GetButtonLParam(This,ItemIndex,lParam))
#endif

#endif // C++ or C interface
#endif // __IListViewFooter_INTERFACE_DEFINED__

#ifndef __IDrawPropertyControl_INTERFACE_DEFINED__
#define __IDrawPropertyControl_INTERFACE_DEFINED__

typedef interface IDrawPropertyControl IDrawPropertyControl;

/**
 * IDrawPropertyControl
 *
 * This interface defines methods for custom drawing of property controls within the application's
 * graphical user interface. Implementers provide the logic necessary to render the visuals.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("E6DFF6FD-BCD5-4162-9C65-A3B18C616FDB")
IDrawPropertyControl : public IUnknown
{
public:
    //
    // IPropertyControlBase
    //

    /**
     * Initializes the control.
     *
     * \param Site The hosting site.
     * \param Type The control type (PROPDESC_CONTROL_TYPE).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Initialize(_In_ IUnknown* Site, _In_ enum tagPROPDESC_CONTROL_TYPE Type) = 0; // 2/calendar, 3/textbox

    /**
     * Calculates the size of the control.
     *
     * \param RectType Which rectangle to measure.
     * \param DeviceContext Device context used for measuring.
     * \param ProposedSize Optional proposed size.
     * \param Size Receives the size.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSize(_In_ enum PROPCTL_RECT_TYPE RectType, _In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ SIZE* Size) = 0;

    /**
     * Sets the visual style used by the control.
     *
     * \param SubAppName Optional application name (see SetWindowTheme).
     * \param SubIdList Optional class ID list (see SetWindowTheme).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWindowTheme(_In_opt_ PCWSTR SubAppName, _In_opt_ PCWSTR SubIdList) = 0;

    /**
     * Sets the font used by the control.
     *
     * \param Font The font, or NULL for the default.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFont(_In_opt_ HFONT Font) = 0;

    /**
     * Sets the text color used by the control.
     *
     * \param ColorRef The text color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetForeColor(_In_ ULONG ColorRef) = 0;

    /**
     * Retrieves the control flags.
     *
     * \param Flags Receives the flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFlags(_Out_ PLONG Flags) = 0;

    /**
     * Changes the control flags.
     *
     * \param Mask Flags to change.
     * \param Flags New values for the flags in Mask.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFlags(_In_ LV_PROPERTY_CONTROL_FLAGS Mask, _In_ LV_PROPERTY_CONTROL_FLAGS Flags) = 0;

    /**
     * Calculates the window rectangle needed for a client rectangle.
     *
     * \param WindowHandle The control window.
     * \param WindowRect Receives the window rectangle.
     * \param ClientRect Optional client rectangle.
     * \param Flags Adjustment flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE AdjustWindowRectPCB(_In_ HWND WindowHandle, _Out_ RECT* WindowRect, _In_opt_ RECT const* ClientRect, _In_ LONG Flags) = 0;

    /**
     * Sets the value the control displays.
     *
     * \param Value The value object (IPropertyValue), or NULL.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetValue(_In_opt_ IUnknown* Value) = 0;

    /**
     * Performs the control's default action.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InvokeDefaultAction(void) = 0;

    /**
     * Destroys the control's window and resources.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Destroy(void) = 0;

    /**
     * Sets how the value is formatted for display.
     *
     * \param Flags Format flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFormatFlags(_In_ LV_PROPERTY_CONTROL_FORMAT_FLAGS Flags) = 0;

    /**
     * Retrieves how the value is formatted for display.
     *
     * \param Flags Receives the format flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFormatFlags(_Out_ LV_PROPERTY_CONTROL_FORMAT_FLAGS* Flags) = 0;

    //
    // IDrawPropertyControl
    //

    /**
     * Retrieves flags describing how the control draws.
     *
     * \param Flags Receives the draw flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetDrawFlags(_Out_ PLONG Flags) = 0;

    /**
     * Draws the control without a window.
     *
     * \param DeviceContext Device context to draw into.
     * \param DrawingRectangle Rectangle to draw in.
     * \param DrawMode Draw mode flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE WindowlessDraw(_In_ HDC DeviceContext, _In_ RECT DrawingRectangle, _In_ LV_DRAWPCTL_WINDOWLESS_DRAW_MODE DrawMode) = 0;

    /**
     * Checks whether the control has anything to draw.
     * \return S_OK if the control has visible content, otherwise S_FALSE.
     */
    virtual HRESULT STDMETHODCALLTYPE HasVisibleContent(void) = 0;

    /**
     * Retrieves the text the control displays.
     *
     * \param Text Receives the text; the caller frees it with CoTaskMemFree.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetDisplayText(_Outptr_ PWSTR* Text) = 0;

    /**
     * Retrieves tooltip information for the control.
     *
     * \param DeviceContext Device context used for measuring.
     * \param ProposedSize Optional proposed size.
     * \param TooltipFlags Receives tooltip flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTooltipInfo(_In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ PLONG TooltipFlags) = 0;
};

#else

typedef struct IDrawPropertyControlVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IDrawPropertyControl *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IDrawPropertyControl *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IDrawPropertyControl *This);
    HRESULT (STDMETHODCALLTYPE *Initialize)(_In_ IDrawPropertyControl *This, _In_ IUnknown* Site, _In_ enum tagPROPDESC_CONTROL_TYPE Type);
    HRESULT (STDMETHODCALLTYPE *GetSize)(_In_ IDrawPropertyControl *This, _In_ enum PROPCTL_RECT_TYPE RectType, _In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ SIZE* Size);
    HRESULT (STDMETHODCALLTYPE *SetWindowTheme)(_In_ IDrawPropertyControl *This, _In_opt_ PCWSTR SubAppName, _In_opt_ PCWSTR SubIdList);
    HRESULT (STDMETHODCALLTYPE *SetFont)(_In_ IDrawPropertyControl *This, _In_opt_ HFONT Font);
    HRESULT (STDMETHODCALLTYPE *SetForeColor)(_In_ IDrawPropertyControl *This, _In_ ULONG ColorRef);
    HRESULT (STDMETHODCALLTYPE *GetFlags)(_In_ IDrawPropertyControl *This, _Out_ PLONG Flags);
    HRESULT (STDMETHODCALLTYPE *SetFlags)(_In_ IDrawPropertyControl *This, _In_ LV_PROPERTY_CONTROL_FLAGS Mask, _In_ LV_PROPERTY_CONTROL_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *AdjustWindowRectPCB)(_In_ IDrawPropertyControl *This, _In_ HWND WindowHandle, _Out_ RECT* WindowRect, _In_opt_ RECT const* ClientRect, _In_ LONG Flags);
    HRESULT (STDMETHODCALLTYPE *SetValue)(_In_ IDrawPropertyControl *This, _In_opt_ IUnknown* Value);
    HRESULT (STDMETHODCALLTYPE *InvokeDefaultAction)(_In_ IDrawPropertyControl *This);
    HRESULT (STDMETHODCALLTYPE *Destroy)(_In_ IDrawPropertyControl *This);
    HRESULT (STDMETHODCALLTYPE *SetFormatFlags)(_In_ IDrawPropertyControl *This, _In_ LV_PROPERTY_CONTROL_FORMAT_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetFormatFlags)(_In_ IDrawPropertyControl *This, _Out_ LV_PROPERTY_CONTROL_FORMAT_FLAGS* Flags);
    HRESULT (STDMETHODCALLTYPE *GetDrawFlags)(_In_ IDrawPropertyControl *This, _Out_ PLONG Flags);
    HRESULT (STDMETHODCALLTYPE *WindowlessDraw)(_In_ IDrawPropertyControl *This, _In_ HDC DeviceContext, _In_ RECT DrawingRectangle, _In_ LV_DRAWPCTL_WINDOWLESS_DRAW_MODE DrawMode);
    HRESULT (STDMETHODCALLTYPE *HasVisibleContent)(_In_ IDrawPropertyControl *This);
    HRESULT (STDMETHODCALLTYPE *GetDisplayText)(_In_ IDrawPropertyControl *This, _Outptr_ PWSTR* Text);
    HRESULT (STDMETHODCALLTYPE *GetTooltipInfo)(_In_ IDrawPropertyControl *This, _In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ PLONG TooltipFlags);

    END_INTERFACE
} IDrawPropertyControlVtbl;

interface IDrawPropertyControl
{
    CONST_VTBL struct IDrawPropertyControlVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IDrawPropertyControl_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IDrawPropertyControl_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IDrawPropertyControl_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IDrawPropertyControl_Initialize(This,Site,Type) \
    ((This)->lpVtbl->Initialize(This,Site,Type))
#define IDrawPropertyControl_GetSize(This,RectType,DeviceContext,ProposedSize,Size) \
    ((This)->lpVtbl->GetSize(This,RectType,DeviceContext,ProposedSize,Size))
#define IDrawPropertyControl_SetWindowTheme(This,SubAppName,SubIdList) \
    ((This)->lpVtbl->SetWindowTheme(This,SubAppName,SubIdList))
#define IDrawPropertyControl_SetFont(This,Font) \
    ((This)->lpVtbl->SetFont(This,Font))
#define IDrawPropertyControl_SetForeColor(This,ColorRef) \
    ((This)->lpVtbl->SetForeColor(This,ColorRef))
#define IDrawPropertyControl_GetFlags(This,Flags) \
    ((This)->lpVtbl->GetFlags(This,Flags))
#define IDrawPropertyControl_SetFlags(This,Mask,Flags) \
    ((This)->lpVtbl->SetFlags(This,Mask,Flags))
#define IDrawPropertyControl_AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags) \
    ((This)->lpVtbl->AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags))
#define IDrawPropertyControl_SetValue(This,Value) \
    ((This)->lpVtbl->SetValue(This,Value))
#define IDrawPropertyControl_InvokeDefaultAction(This) \
    ((This)->lpVtbl->InvokeDefaultAction(This))
#define IDrawPropertyControl_Destroy(This) \
    ((This)->lpVtbl->Destroy(This))
#define IDrawPropertyControl_SetFormatFlags(This,Flags) \
    ((This)->lpVtbl->SetFormatFlags(This,Flags))
#define IDrawPropertyControl_GetFormatFlags(This,Flags) \
    ((This)->lpVtbl->GetFormatFlags(This,Flags))
#define IDrawPropertyControl_GetDrawFlags(This,Flags) \
    ((This)->lpVtbl->GetDrawFlags(This,Flags))
#define IDrawPropertyControl_WindowlessDraw(This,DeviceContext,DrawingRectangle,DrawMode) \
    ((This)->lpVtbl->WindowlessDraw(This,DeviceContext,DrawingRectangle,DrawMode))
#define IDrawPropertyControl_HasVisibleContent(This) \
    ((This)->lpVtbl->HasVisibleContent(This))
#define IDrawPropertyControl_GetDisplayText(This,Text) \
    ((This)->lpVtbl->GetDisplayText(This,Text))
#define IDrawPropertyControl_GetTooltipInfo(This,DeviceContext,ProposedSize,TooltipFlags) \
    ((This)->lpVtbl->GetTooltipInfo(This,DeviceContext,ProposedSize,TooltipFlags))
#endif

#endif // C++ or C interface
#endif // __IDrawPropertyControl_INTERFACE_DEFINED__

#ifndef __IDrawPropertyControlWin10_INTERFACE_DEFINED__
#define __IDrawPropertyControlWin10_INTERFACE_DEFINED__

typedef interface IDrawPropertyControlWin10 IDrawPropertyControlWin10;

/**
 * IDrawPropertyControlWin10 (IID_IDrawPropertyControlWin10).
 *
 * IDrawPropertyControl with a windowless parent window and DPI change notification.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("1572DD51-443C-44B0-ACE4-38A005FC697E")
IDrawPropertyControlWin10 : public IDrawPropertyControl
{
public:
    virtual HRESULT STDMETHODCALLTYPE GetFormatFlags(_Out_ PLONG Flags) = 0;

    /**
     * Sets the window that hosts the windowless control.
     *
     * \param WindowHandle The parent window.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWindowlessParentWindow(_In_ HWND WindowHandle) = 0;

    // Win11

    /**
     * Notifies the control that the DPI changed.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE OnDPIChanged(void) = 0;
};

#else

typedef struct IDrawPropertyControlWin10Vtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IDrawPropertyControlWin10 *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IDrawPropertyControlWin10 *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IDrawPropertyControlWin10 *This);
    HRESULT (STDMETHODCALLTYPE *Initialize)(_In_ IDrawPropertyControlWin10 *This, _In_ IUnknown* Site, _In_ enum tagPROPDESC_CONTROL_TYPE Type);
    HRESULT (STDMETHODCALLTYPE *GetSize)(_In_ IDrawPropertyControlWin10 *This, _In_ enum PROPCTL_RECT_TYPE RectType, _In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ SIZE* Size);
    HRESULT (STDMETHODCALLTYPE *SetWindowTheme)(_In_ IDrawPropertyControlWin10 *This, _In_opt_ PCWSTR SubAppName, _In_opt_ PCWSTR SubIdList);
    HRESULT (STDMETHODCALLTYPE *SetFont)(_In_ IDrawPropertyControlWin10 *This, _In_opt_ HFONT Font);
    HRESULT (STDMETHODCALLTYPE *SetForeColor)(_In_ IDrawPropertyControlWin10 *This, _In_ ULONG ColorRef);
    HRESULT (STDMETHODCALLTYPE *GetFlags)(_In_ IDrawPropertyControlWin10 *This, _Out_ PLONG Flags);
    HRESULT (STDMETHODCALLTYPE *SetFlags)(_In_ IDrawPropertyControlWin10 *This, _In_ LV_PROPERTY_CONTROL_FLAGS Mask, _In_ LV_PROPERTY_CONTROL_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *AdjustWindowRectPCB)(_In_ IDrawPropertyControlWin10 *This, _In_ HWND WindowHandle, _Out_ RECT* WindowRect, _In_opt_ RECT const* ClientRect, _In_ LONG Flags);
    HRESULT (STDMETHODCALLTYPE *SetValue)(_In_ IDrawPropertyControlWin10 *This, _In_opt_ IUnknown* Value);
    HRESULT (STDMETHODCALLTYPE *InvokeDefaultAction)(_In_ IDrawPropertyControlWin10 *This);
    HRESULT (STDMETHODCALLTYPE *Destroy)(_In_ IDrawPropertyControlWin10 *This);
    HRESULT (STDMETHODCALLTYPE *SetFormatFlags)(_In_ IDrawPropertyControlWin10 *This, _In_ LV_PROPERTY_CONTROL_FORMAT_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetFormatFlags)(_In_ IDrawPropertyControlWin10 *This, _Out_ PLONG Flags);
    HRESULT (STDMETHODCALLTYPE *GetDrawFlags)(_In_ IDrawPropertyControlWin10 *This, _Out_ PLONG Flags);
    HRESULT (STDMETHODCALLTYPE *WindowlessDraw)(_In_ IDrawPropertyControlWin10 *This, _In_ HDC DeviceContext, _In_ RECT DrawingRectangle, _In_ LV_DRAWPCTL_WINDOWLESS_DRAW_MODE DrawMode);
    HRESULT (STDMETHODCALLTYPE *HasVisibleContent)(_In_ IDrawPropertyControlWin10 *This);
    HRESULT (STDMETHODCALLTYPE *GetDisplayText)(_In_ IDrawPropertyControlWin10 *This, _Outptr_ PWSTR* Text);
    HRESULT (STDMETHODCALLTYPE *GetTooltipInfo)(_In_ IDrawPropertyControlWin10 *This, _In_ HDC DeviceContext, _In_opt_ SIZE const* ProposedSize, _Out_ PLONG TooltipFlags);
    HRESULT (STDMETHODCALLTYPE *SetWindowlessParentWindow)(_In_ IDrawPropertyControlWin10 *This, _In_ HWND WindowHandle);
    HRESULT (STDMETHODCALLTYPE *OnDPIChanged)(_In_ IDrawPropertyControlWin10 *This);

    END_INTERFACE
} IDrawPropertyControlWin10Vtbl;

interface IDrawPropertyControlWin10
{
    CONST_VTBL struct IDrawPropertyControlWin10Vtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IDrawPropertyControlWin10_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IDrawPropertyControlWin10_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IDrawPropertyControlWin10_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IDrawPropertyControlWin10_Initialize(This,Site,Type) \
    ((This)->lpVtbl->Initialize(This,Site,Type))
#define IDrawPropertyControlWin10_GetSize(This,RectType,DeviceContext,ProposedSize,Size) \
    ((This)->lpVtbl->GetSize(This,RectType,DeviceContext,ProposedSize,Size))
#define IDrawPropertyControlWin10_SetWindowTheme(This,SubAppName,SubIdList) \
    ((This)->lpVtbl->SetWindowTheme(This,SubAppName,SubIdList))
#define IDrawPropertyControlWin10_SetFont(This,Font) \
    ((This)->lpVtbl->SetFont(This,Font))
#define IDrawPropertyControlWin10_SetForeColor(This,ColorRef) \
    ((This)->lpVtbl->SetForeColor(This,ColorRef))
#define IDrawPropertyControlWin10_GetFlags(This,Flags) \
    ((This)->lpVtbl->GetFlags(This,Flags))
#define IDrawPropertyControlWin10_SetFlags(This,Mask,Flags) \
    ((This)->lpVtbl->SetFlags(This,Mask,Flags))
#define IDrawPropertyControlWin10_AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags) \
    ((This)->lpVtbl->AdjustWindowRectPCB(This,WindowHandle,WindowRect,ClientRect,Flags))
#define IDrawPropertyControlWin10_SetValue(This,Value) \
    ((This)->lpVtbl->SetValue(This,Value))
#define IDrawPropertyControlWin10_InvokeDefaultAction(This) \
    ((This)->lpVtbl->InvokeDefaultAction(This))
#define IDrawPropertyControlWin10_Destroy(This) \
    ((This)->lpVtbl->Destroy(This))
#define IDrawPropertyControlWin10_SetFormatFlags(This,Flags) \
    ((This)->lpVtbl->SetFormatFlags(This,Flags))
#define IDrawPropertyControlWin10_GetFormatFlags(This,Flags) \
    ((This)->lpVtbl->GetFormatFlags(This,Flags))
#define IDrawPropertyControlWin10_GetDrawFlags(This,Flags) \
    ((This)->lpVtbl->GetDrawFlags(This,Flags))
#define IDrawPropertyControlWin10_WindowlessDraw(This,DeviceContext,DrawingRectangle,DrawMode) \
    ((This)->lpVtbl->WindowlessDraw(This,DeviceContext,DrawingRectangle,DrawMode))
#define IDrawPropertyControlWin10_HasVisibleContent(This) \
    ((This)->lpVtbl->HasVisibleContent(This))
#define IDrawPropertyControlWin10_GetDisplayText(This,Text) \
    ((This)->lpVtbl->GetDisplayText(This,Text))
#define IDrawPropertyControlWin10_GetTooltipInfo(This,DeviceContext,ProposedSize,TooltipFlags) \
    ((This)->lpVtbl->GetTooltipInfo(This,DeviceContext,ProposedSize,TooltipFlags))
#define IDrawPropertyControlWin10_SetWindowlessParentWindow(This,WindowHandle) \
    ((This)->lpVtbl->SetWindowlessParentWindow(This,WindowHandle))
#define IDrawPropertyControlWin10_OnDPIChanged(This) \
    ((This)->lpVtbl->OnDPIChanged(This))
#endif

#endif // C++ or C interface
#endif // __IDrawPropertyControlWin10_INTERFACE_DEFINED__

#ifndef __IPropertyControl_INTERFACE_DEFINED__
#define __IPropertyControl_INTERFACE_DEFINED__

typedef interface IPropertyControl IPropertyControl;

/**
 * IPropertyControl (IID_IPropertyControl).
 *
 * In-place editing control for a subitem property.
 * Implemented by the Windows shell, not comctl32.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("5E82A4DD-9561-476A-8634-1BEBACBA4A38")
IPropertyControl : public IUnknown
{
public:
    /**
     * Retrieves the control's current value.
     *
     * \param riid IID of the interface to return (usually IID_IPropertyValue).
     * \param ppvObject Receives the interface.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetValue(_In_ REFIID riid, _COM_Outptr_ void** ppvObject) = 0;

    /**
     * Creates the control's window.
     *
     * \param ParentWindowHandle The parent window.
     * \param ItemRectangle Rectangle of the item being edited.
     * \param ClipRectangle Optional clipping rectangle.
     * \param CreateFlags Creation flags.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE Create(_In_ HWND ParentWindowHandle, _In_ RECT const* ItemRectangle, _In_opt_ RECT const* ClipRectangle, _In_ LV_PROPERTY_CONTROL_CREATE_FLAGS CreateFlags) = 0;

    /**
     * Moves the control.
     *
     * \param ItemRectangle New rectangle of the item being edited.
     * \param ClipRectangle Optional clipping rectangle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetPosition(_In_ RECT const* ItemRectangle, _In_opt_ RECT const* ClipRectangle) = 0;

    /**
     * Checks whether the value was changed.
     *
     * \param Modified Receives TRUE if the value was changed.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE IsModified(_Out_ PBOOL Modified) = 0;

    /**
     * Sets or clears the modified flag.
     *
     * \param Modified TRUE to mark the value as changed.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetModified(_In_ BOOL Modified) = 0;

    /**
     * Notifies the control that its value failed validation.
     *
     * \param ValidationText Text describing the failure.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE ValidationFailed(_In_ PCWSTR ValidationText) = 0;

    /**
     * Retrieves the control state.
     *
     * \param State Receives the state.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetState(_Out_ PULONG State) = 0;
};

#else

typedef struct IPropertyControlVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IPropertyControl *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IPropertyControl *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IPropertyControl *This);
    HRESULT (STDMETHODCALLTYPE *GetValue)(_In_ IPropertyControl *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    HRESULT (STDMETHODCALLTYPE *Create)(_In_ IPropertyControl *This, _In_ HWND ParentWindowHandle, _In_ RECT const* ItemRectangle, _In_opt_ RECT const* ClipRectangle, _In_ LV_PROPERTY_CONTROL_CREATE_FLAGS CreateFlags);
    HRESULT (STDMETHODCALLTYPE *SetPosition)(_In_ IPropertyControl *This, _In_ RECT const* ItemRectangle, _In_opt_ RECT const* ClipRectangle);
    HRESULT (STDMETHODCALLTYPE *IsModified)(_In_ IPropertyControl *This, _Out_ PBOOL Modified);
    HRESULT (STDMETHODCALLTYPE *SetModified)(_In_ IPropertyControl *This, _In_ BOOL Modified);
    HRESULT (STDMETHODCALLTYPE *ValidationFailed)(_In_ IPropertyControl *This, _In_ PCWSTR ValidationText);
    HRESULT (STDMETHODCALLTYPE *GetState)(_In_ IPropertyControl *This, _Out_ PULONG State);

    END_INTERFACE
} IPropertyControlVtbl;

interface IPropertyControl
{
    CONST_VTBL struct IPropertyControlVtbl *lpVtbl;
};

#ifdef COBJMACROS
#define IPropertyControl_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IPropertyControl_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IPropertyControl_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IPropertyControl_GetValue(This,riid,ppvObject) \
    ((This)->lpVtbl->GetValue(This,riid,ppvObject))
#define IPropertyControl_Create(This,ParentWindowHandle,ItemRectangle,ClipRectangle,CreateFlags) \
    ((This)->lpVtbl->Create(This,ParentWindowHandle,ItemRectangle,ClipRectangle,CreateFlags))
#define IPropertyControl_SetPosition(This,ItemRectangle,ClipRectangle) \
    ((This)->lpVtbl->SetPosition(This,ItemRectangle,ClipRectangle))
#define IPropertyControl_IsModified(This,Modified) \
    ((This)->lpVtbl->IsModified(This,Modified))
#define IPropertyControl_SetModified(This,Modified) \
    ((This)->lpVtbl->SetModified(This,Modified))
#define IPropertyControl_ValidationFailed(This,ValidationText) \
    ((This)->lpVtbl->ValidationFailed(This,ValidationText))
#define IPropertyControl_GetState(This,State) \
    ((This)->lpVtbl->GetState(This,State))
#endif

#endif // C++ or C interface
#endif // __IPropertyControl_INTERFACE_DEFINED__

#ifndef __ILVRange_INTERFACE_DEFINED__
#define __ILVRange_INTERFACE_DEFINED__

typedef interface ILVRange ILVRange;

// Tracks selected or cut item ranges for a list-view control.
#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("96A23E16-A1BC-11D1-B084-00C04FC33AA5")
ILVRange : public IUnknown
{
public:
    virtual HRESULT STDMETHODCALLTYPE IncludeRange(_In_ LONG FirstItem, _In_ LONG LastItem) = 0;
    virtual HRESULT STDMETHODCALLTYPE ExcludeRange(_In_ LONG FirstItem, _In_ LONG LastItem) = 0;
    virtual HRESULT STDMETHODCALLTYPE InvertRange(_In_ LONG FirstItem, _In_ LONG LastItem) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertItem(_In_ LONG ItemIndex) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveItem(_In_ LONG ItemIndex) = 0;
    virtual HRESULT STDMETHODCALLTYPE Clear(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsSelected(_In_ LONG ItemIndex) = 0;
    virtual HRESULT STDMETHODCALLTYPE IsEmpty(void) = 0;
    virtual HRESULT STDMETHODCALLTYPE NextSelected(_In_ LONG ItemIndex, _Out_ PLONG NextItem) = 0;
    virtual HRESULT STDMETHODCALLTYPE NextUnSelected(_In_ LONG ItemIndex, _Out_ PLONG NextItem) = 0;
    virtual HRESULT STDMETHODCALLTYPE CountIncluded(_Out_ PLONG Count) = 0;
};

#else

typedef struct ILVRangeVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ ILVRange *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ ILVRange *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ ILVRange *This);
    HRESULT (STDMETHODCALLTYPE *IncludeRange)(_In_ ILVRange *This, _In_ LONG FirstItem, _In_ LONG LastItem);
    HRESULT (STDMETHODCALLTYPE *ExcludeRange)(_In_ ILVRange *This, _In_ LONG FirstItem, _In_ LONG LastItem);
    HRESULT (STDMETHODCALLTYPE *InvertRange)(_In_ ILVRange *This, _In_ LONG FirstItem, _In_ LONG LastItem);
    HRESULT (STDMETHODCALLTYPE *InsertItem)(_In_ ILVRange *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *RemoveItem)(_In_ ILVRange *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *Clear)(_In_ ILVRange *This);
    HRESULT (STDMETHODCALLTYPE *IsSelected)(_In_ ILVRange *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *IsEmpty)(_In_ ILVRange *This);
    HRESULT (STDMETHODCALLTYPE *NextSelected)(_In_ ILVRange *This, _In_ LONG ItemIndex, _Out_ PLONG NextItem);
    HRESULT (STDMETHODCALLTYPE *NextUnSelected)(_In_ ILVRange *This, _In_ LONG ItemIndex, _Out_ PLONG NextItem);
    HRESULT (STDMETHODCALLTYPE *CountIncluded)(_In_ ILVRange *This, _Out_ PLONG Count);

    END_INTERFACE
} ILVRangeVtbl;

interface ILVRange
{
    CONST_VTBL struct ILVRangeVtbl *lpVtbl;
};

#ifdef COBJMACROS

#define ILVRange_QueryInterface(This, riid, ppvObject) \
    ((This)->lpVtbl->QueryInterface(This, riid, ppvObject))
#define ILVRange_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define ILVRange_Release(This) \
    ((This)->lpVtbl->Release(This))
#define ILVRange_IncludeRange(This, FirstItem, LastItem) \
    ((This)->lpVtbl->IncludeRange(This, FirstItem, LastItem))
#define ILVRange_ExcludeRange(This, FirstItem, LastItem) \
    ((This)->lpVtbl->ExcludeRange(This, FirstItem, LastItem))
#define ILVRange_InvertRange(This, FirstItem, LastItem) \
    ((This)->lpVtbl->InvertRange(This, FirstItem, LastItem))
#define ILVRange_InsertItem(This, ItemIndex) \
    ((This)->lpVtbl->InsertItem(This, ItemIndex))
#define ILVRange_RemoveItem(This, ItemIndex) \
    ((This)->lpVtbl->RemoveItem(This, ItemIndex))
#define ILVRange_Clear(This) \
    ((This)->lpVtbl->Clear(This))
#define ILVRange_IsSelected(This, ItemIndex) \
    ((This)->lpVtbl->IsSelected(This, ItemIndex))
#define ILVRange_IsEmpty(This) \
    ((This)->lpVtbl->IsEmpty(This))
#define ILVRange_NextSelected(This, ItemIndex, NextItem) \
    ((This)->lpVtbl->NextSelected(This, ItemIndex, NextItem))
#define ILVRange_NextUnSelected(This, ItemIndex, NextItem) \
    ((This)->lpVtbl->NextUnSelected(This, ItemIndex, NextItem))
#define ILVRange_CountIncluded(This, Count) \
    ((This)->lpVtbl->CountIncluded(This, Count))

#endif // COBJMACROS
#endif // C++ or C interface
#endif // __ILVRange_INTERFACE_DEFINED__

#ifndef __IListView_INTERFACE_DEFINED__
#define __IListView_INTERFACE_DEFINED__

typedef interface IListView IListView;

/**
 * IListView (IID_IListView, Windows 10 1507 and later; the CListView interface in comctl32 v6).
 *
 * Undocumented COM interface over the list view control, returned by LVM_QUERYINTERFACE.
 * Most methods mirror an LVM_* message. Methods that need a fully created control return
 * E_UNEXPECTED before the control is initialized.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("E5B16AF2-3990-4681-A609-1F060CD14269")
IListView : public IUnknown
{
public:
    //
    // IOleWindow
    //

    /**
     * Retrieves the list view window handle (IOleWindow).
     *
     * \param WindowHandle Receives the list view window handle.
     * \return S_OK, or E_FAIL if the control has no window.
     */
    virtual HRESULT STDMETHODCALLTYPE GetWindow(_Out_ HWND* WindowHandle) = 0;

    /**
     * Context-sensitive help mode (IOleWindow). Not implemented.
     *
     * \param EnterMode TRUE to enter context-sensitive help mode, FALSE to leave it.
     * \return Always E_NOTIMPL.
     */
    virtual HRESULT STDMETHODCALLTYPE ContextSensitiveHelp(_In_ BOOL EnterMode) = 0;

    //
    // IListView
    //

    /**
     * Retrieves the handle to the image list used by the list view.
     *
     * \param ImageListType The type of image list to retrieve (e.g., normal, small, state).
     * \param ImageList Pointer to a variable that receives the handle to the image list.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetImageList(_In_ LONG ImageListType, _Out_ HIMAGELIST* ImageList) = 0;

    /**
     * Sets a new image list for the list view and optionally retrieves the handle to the previous image list.
     *
     * \param ImageListType The type of image list to set (e.g., normal, small, state).
     * \param NewImageList Handle to the new image list to associate with the list view.
     * \param OldImageList Pointer to a variable that receives the handle to the previous image list.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetImageList(_In_ LONG ImageListType, _In_opt_ HIMAGELIST NewImageList, _Out_opt_ HIMAGELIST* OldImageList) = 0;

    /**
     * Retrieves the current background color of the list view.
     *
     * \param Color Pointer to a variable that receives the background color (COLORREF).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetBackgroundColor(_Out_ COLORREF* Color) = 0;

    /**
     * Sets the background color of the list view.
     *
     * \param Color The new background color (COLORREF) to set.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetBackgroundColor(_In_ COLORREF Color) = 0;

    /**
     * \brief Retrieves the current text color used by the list view.
     *
     * \param[out] Color Pointer to a COLORREF variable that receives the current text color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTextColor(_Out_ COLORREF* Color) = 0;

    /**
     * \brief Sets the foreground (text) color for the list view.
     *
     * \param[in] Color The COLORREF value specifying the new text color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetTextColor(_In_ COLORREF Color) = 0;

    /**
     * \brief Retrieves the current background color used for the text in the list view.
     *
     * \param[out] Color Pointer to a COLORREF variable that receives the current text background color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTextBackgroundColor(_Out_ COLORREF* Color) = 0;

    /**
     * \brief Sets the background color for the text in the list view.
     *
     * \param[in] Color The COLORREF value specifying the new text background color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetTextBackgroundColor(_In_ COLORREF Color) = 0;

    /**
     * Retrieves the color used to draw hot-tracked item text.
     *
     * \param Color Receives the hot-light color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetHotLightColor(_Out_ COLORREF* Color) = 0;

    /**
     * Sets the color used to draw hot-tracked item text.
     *
     * \param Color The new hot-light color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetHotLightColor(_In_ COLORREF Color) = 0;

    /**
     * Retrieves the number of items in the list view (LVM_GETITEMCOUNT).
     *
     * \param ItemCount Receives the number of items.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemCount(_Out_ PLONG ItemCount) = 0;

    /**
     * Sets the number of items in a virtual (LVS_OWNERDATA) list view (LVM_SETITEMCOUNT).
     *
     * \param ItemCount The new number of items.
     * \param Flags LVSICF_* flags (LV_LISTVIEW_SETITEMCOUNT_FLAGS).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItemCount(_In_ LONG ItemCount, _In_ LV_LISTVIEW_SETITEMCOUNT_FLAGS Flags) = 0;

    /**
     * Retrieves an item's or subitem's attributes (LVM_GETITEM).
     *
     * \param Item LVITEMW whose mask, iItem and iSubItem select what to retrieve; receives the attributes.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItem(_Inout_ LVITEMW* Item) = 0;

    /**
     * Sets an item's or subitem's attributes (LVM_SETITEM).
     *
     * \param Item LVITEMW describing the item and the attributes to set.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItem(_In_ LVITEMW* const Item) = 0;

    /**
     * Retrieves the state of an item (LVM_GETITEMSTATE).
     *
     * \param ItemIndex Zero-based item index.
     * \param GroupIndex Group index (LVITEMINDEX.iGroup); 0 when the view is not grouped.
     * \param Mask LVIS_* state bits to retrieve.
     * \param State Receives the requested LVIS_* state bits; 0 if the item does not exist.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemState(_In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _Out_ LV_LISTVIEW_ITEM_STATE_FLAGS* State) = 0;

    /**
     * Changes the state of an item (LVM_SETITEMSTATE).
     *
     * \param ItemIndex Zero-based item index, or -1 to apply the change to all items.
     * \param GroupIndex Group index (LVITEMINDEX.iGroup); 0 when the view is not grouped.
     * \param Mask LVIS_* state bits to change.
     * \param State New values for the bits in Mask.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItemState(_In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS State) = 0;

    /**
     * Retrieves the text of an item or subitem (LVM_GETITEMTEXT).
     *
     * \param ItemIndex Zero-based item index.
     * \param SubItemIndex One-based subitem index, or 0 for the item label.
     * \param Buffer Buffer that receives the text.
     * \param BufferSize Size of Buffer in characters.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemText(_In_ LONG ItemIndex, _In_ LONG SubItemIndex, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize) = 0;

    /**
     * Changes the text of an item or subitem (LVM_SETITEMTEXT).
     *
     * \param ItemIndex Zero-based item index.
     * \param SubItemIndex One-based subitem index, or 0 for the item label.
     * \param Text The new text, or LPSTR_TEXTCALLBACKW.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItemText(_In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ PCWSTR Text) = 0;

    /**
     * Retrieves the background image (LVM_GETBKIMAGE).
     *
     * \param pBkImage LVBKIMAGEW whose ulFlags select what to retrieve; receives the image information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetBackgroundImage(_Inout_ LVBKIMAGEW* pBkImage) = 0;

    /**
     * Sets the background image (LVM_SETBKIMAGE).
     *
     * \param BkImage LVBKIMAGEW describing the image.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetBackgroundImage(_In_ LVBKIMAGEW* const BkImage) = 0;

    /**
     * Retrieves the column that has keyboard focus during subitem navigation.
     *
     * \param ColumnIndex Receives the focused column index, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFocusedColumn(_Out_ PLONG ColumnIndex) = 0;

    /**
     * Changes internal selection behavior flags.
     *
     * The stored flags become (Current & ~Mask) | (Flags & Mask).
     *
     * \param Mask Flags to change.
     * \param Flags New values for the flags in Mask.
     * \return Always S_OK.
     */
    virtual HRESULT STDMETHODCALLTYPE SetSelectionFlags(_In_ LV_LISTVIEW_SELECTION_FLAGS Mask, _In_ LV_LISTVIEW_SELECTION_FLAGS Flags) = 0;

    /**
     * Retrieves the selected (highlighted) column (LVM_GETSELECTEDCOLUMN).
     *
     * \param ColumnIndex Receives the selected column index, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSelectedColumn(_Out_ PLONG ColumnIndex) = 0;

    /**
     * Highlights a column (LVM_SETSELECTEDCOLUMN).
     *
     * \param ColumnIndex Column index, or -1 to remove the highlight.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetSelectedColumn(_In_ LONG ColumnIndex) = 0;

    /**
     * Retrieves the current view (LVM_GETVIEW).
     *
     * \param View Receives an LV_VIEW_* value.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetView(_Out_ PULONG View) = 0;

    /**
     * Sets the current view (LVM_SETVIEW).
     *
     * \param View An LV_VIEW_* value.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetView(_In_ ULONG View) = 0;

    /**
     * Inserts an item (LVM_INSERTITEM).
     *
     * \param Item LVITEMW describing the item; iItem is the insert position.
     * \param ItemIndex Receives the index of the new item, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertItem(_In_ LVITEMW* const Item, _Out_ PLONG ItemIndex) = 0;

    /**
     * Removes an item (LVM_DELETEITEM).
     *
     * \param ItemIndex Zero-based index of the item to remove.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE DeleteItem(_In_ LONG ItemIndex) = 0;

    /**
     * Removes all items (LVM_DELETEALLITEMS).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE DeleteAllItems(void) = 0;

    /**
     * Redraws an item and rearranges the view if auto-arrange is on (LVM_UPDATE).
     *
     * \param ItemIndex Zero-based item index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE UpdateItem(_In_ LONG ItemIndex) = 0;

    /**
     * Retrieves the bounding rectangle of part of an item (LVM_GETITEMINDEXRECT).
     *
     * \param ItemIndex The item (and group) to query.
     * \param RectangleType LVIR_BOUNDS, LVIR_ICON, LVIR_LABEL or LVIR_SELECTBOUNDS (0-3).
     * \param Rectangle Receives the rectangle in client coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemRect(_In_ LVITEMINDEX ItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle) = 0;

    /**
     * Retrieves the bounding rectangle of part of a subitem (LVM_GETITEMINDEXRECT).
     *
     * \param ItemIndex The item (and group) to query.
     * \param SubItemIndex One-based subitem index, or 0 for the item.
     * \param RectangleType LVIR_BOUNDS, LVIR_ICON or LVIR_LABEL.
     * \param Rectangle Receives the rectangle in client coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSubItemRect(_In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle) = 0;

    /**
     * Determines which item or subitem is at a point (LVM_SUBITEMHITTEST).
     *
     * \param HitTestData LVHITTESTINFO with pt set; receives flags, iItem, iSubItem and iGroup.
     * \return S_OK, or E_FAIL if nothing is at the point.
     */
    virtual HRESULT STDMETHODCALLTYPE HitTestSubItem(_Inout_ LVHITTESTINFO* HitTestData) = 0;

    /**
     * Retrieves the incremental search string (LVM_GETISEARCHSTRING).
     *
     * Returns an empty string when the list view does not have focus.
     *
     * \param Buffer Buffer that receives the search string.
     * \param BufferSize Size of Buffer in characters.
     * \param CopiedChars Receives the length of the search string.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetIncrSearchString(_Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize, _Out_ PLONG CopiedChars) = 0;

    /**
     * Retrieves the spacing between items (LVM_GETITEMSPACING).
     *
     * \param SmallIconView TRUE for small icon view spacing, FALSE for icon view spacing.
     * \param HorizontalSpacing Receives the horizontal spacing.
     * \param VerticalSpacing Receives the vertical spacing.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemSpacing(_In_ BOOL SmallIconView, _Out_ PLONG HorizontalSpacing, _Out_ PLONG VerticalSpacing) = 0;

    /**
     * Sets the spacing between icons in icon view (LVM_SETICONSPACING).
     *
     * May re-arrange the items in icon and small icon views.
     *
     * \param HorizontalSpacing Horizontal spacing in pixels (truncated to 16 bits), or -1 for the default.
     * \param VerticalSpacing Vertical spacing in pixels (truncated to 16 bits), or -1 for the default.
     * \param OldHorizontalSpacing Optionally receives the previous horizontal spacing.
     * \param OldVerticalSpacing Optionally receives the previous vertical spacing.
     * \return Always S_OK.
     */
    virtual HRESULT STDMETHODCALLTYPE SetIconSpacing(_In_ LONG HorizontalSpacing, _In_ LONG VerticalSpacing, _Out_opt_ PLONG OldHorizontalSpacing, _Out_opt_ PLONG OldVerticalSpacing) = 0;

    /**
     * Searches for an item with the given properties (LVM_GETNEXTITEMINDEX).
     *
     * \param ItemIndex The item to start from; iItem -1 starts at the beginning.
     * \param Flags LVNI_* flags.
     * \param NextItemIndex Receives the item found; iItem is -1 if none.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetNextItem(_In_ LVITEMINDEX ItemIndex, _In_ ULONG Flags, _Out_ LVITEMINDEX* NextItemIndex) = 0;

    /**
     * Searches for an item (LVM_FINDITEM).
     *
     * \param StartItemIndex The item to start after; iItem -1 starts at the beginning.
     * \param FindInfo LVFINDINFOW describing the search.
     * \param FoundItemIndex Receives the item found; iItem is -1 if none.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE FindItem(_In_ LVITEMINDEX StartItemIndex, _In_ LVFINDINFOW const* FindInfo, _Out_ LVITEMINDEX* FoundItemIndex) = 0;

    /**
     * Retrieves the selection mark (LVM_GETSELECTIONMARK).
     *
     * \param SelectionMark Receives the selection mark item; iItem is -1 if none.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSelectionMark(_Out_ LVITEMINDEX* SelectionMark) = 0;

    /**
     * Sets the selection mark (LVM_SETSELECTIONMARK).
     *
     * \param NewSelectionMark The new selection mark item.
     * \param OldSelectionMark Optionally receives the previous selection mark.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetSelectionMark(_In_ LVITEMINDEX NewSelectionMark, _Out_opt_ LVITEMINDEX* OldSelectionMark) = 0;

    /**
     * Retrieves the position of an item (LVM_GETITEMPOSITION).
     *
     * \param ItemIndex The item to query.
     * \param Position Receives the upper-left corner in view coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetItemPosition(_In_ LVITEMINDEX ItemIndex, _Out_ POINT* Position) = 0;

    /**
     * Moves an item in icon or small icon view (LVM_SETITEMPOSITION32).
     *
     * \param ItemIndex Zero-based item index.
     * \param Position The new upper-left corner in view coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetItemPosition(_In_ LONG ItemIndex, _In_ POINT const* Position) = 0;

    /**
     * Scrolls the content of the view (LVM_SCROLL).
     *
     * \param HorizontalScrollDistance Horizontal scroll distance in pixels.
     * \param VerticalScrollDistance Vertical scroll distance in pixels.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE ScrollView(_In_ LONG HorizontalScrollDistance, _In_ LONG VerticalScrollDistance) = 0;

    /**
     * Scrolls an item into view (LVM_ENSUREVISIBLE).
     *
     * \param ItemIndex The item (and group) to show.
     * \param PartialOk TRUE if a partially visible item is acceptable.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EnsureItemVisible(_In_ LVITEMINDEX ItemIndex, _In_ BOOL PartialOk) = 0;

    /**
     * Scrolls a subitem into view.
     *
     * \param ItemIndex The item (and group) to show.
     * \param SubItemIndex The subitem (column) to show.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EnsureSubItemVisible(_In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex) = 0;

    /**
     * Starts in-place editing of a subitem.
     *
     * \param ItemIndex The item (and group) to edit.
     * \param SubItemIndex The subitem to edit.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EditSubItem(_In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex) = 0;

    /**
     * Forces a range of items to be redrawn (LVM_REDRAWITEMS).
     *
     * \param FirstItemIndex Index of the first item to redraw.
     * \param LastItemIndex Index of the last item to redraw.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE RedrawItems(_In_ LONG FirstItemIndex, _In_ LONG LastItemIndex) = 0;

    /**
     * Arranges items in icon view (LVM_ARRANGE).
     *
     * \param Mode An LVA_* value.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE ArrangeItems(_In_ LONG Mode) = 0;

    /**
     * Recomputes item layout, then invalidates the control and updates the scroll bars.
     *
     * \param Mode Passed to the current view's layout routine.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE RecomputeItems(_In_ LONG Mode) = 0;

    /**
     * Retrieves the label edit control (LVM_GETEDITCONTROL).
     *
     * \param EditWindowHandle Receives the edit control handle, or NULL if no label is being edited.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetEditControl(_Out_ HWND* EditWindowHandle) = 0;

    /**
     * Starts in-place editing of an item label (LVM_EDITLABEL).
     *
     * \param ItemIndex The item (and group) to edit.
     * \param InitialEditText Optional initial text for the edit control.
     * \param EditWindowHandle Receives the edit control handle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EditLabel(_In_ LVITEMINDEX ItemIndex, _In_opt_ PCWSTR InitialEditText, _Out_ HWND* EditWindowHandle) = 0;

    /**
     * Starts in-place editing of a group header label.
     *
     * \param GroupIndex The group to edit.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EditGroupLabel(_In_ LONG GroupIndex) = 0;

    /**
     * Cancels in-place label editing (LVM_CANCELEDITLABEL).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE CancelEditLabel(void) = 0;

    /**
     * Retrieves the item and subitem being edited.
     *
     * \param ItemIndex Receives the item being edited.
     * \param SubItemIndex Receives the subitem being edited.
     * \return S_OK, or E_FAIL if nothing is being edited.
     */
    virtual HRESULT STDMETHODCALLTYPE GetEditItem(_Out_ LVITEMINDEX* ItemIndex, _Out_ PLONG SubItemIndex) = 0;

    /**
     * Determines which item is at a point (LVM_HITTEST).
     *
     * \param HitTestData LVHITTESTINFO with pt set; receives flags, iItem and iGroup.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE HitTest(_Inout_ LVHITTESTINFO* HitTestData) = 0;

    /**
     * Measures a string in the list view font (LVM_GETSTRINGWIDTH).
     *
     * \param String The string to measure.
     * \param Width Receives the width in pixels.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetStringWidth(_In_ PCWSTR String, _Out_ PLONG Width) = 0;

    /**
     * Retrieves column attributes (LVM_GETCOLUMN).
     *
     * \param ColumnIndex Zero-based column index.
     * \param Column LVCOLUMNW whose mask selects what to retrieve; receives the attributes.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetColumn(_In_ LONG ColumnIndex, _Inout_ LVCOLUMNW* Column) = 0;

    /**
     * Changes column attributes (LVM_SETCOLUMN).
     *
     * \param ColumnIndex Zero-based column index.
     * \param Column LVCOLUMNW describing the attributes to set.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetColumn(_In_ LONG ColumnIndex, _In_ LVCOLUMNW* const Column) = 0;

    /**
     * Retrieves the left-to-right column order (LVM_GETCOLUMNORDERARRAY).
     *
     * \param NumberOfColumns Number of entries in Columns.
     * \param Columns Receives the column indexes in display order.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetColumnOrderArray(_In_ LONG NumberOfColumns, _Out_writes_(NumberOfColumns) PLONG Columns) = 0;

    /**
     * Sets the left-to-right column order (LVM_SETCOLUMNORDERARRAY).
     *
     * \param NumberOfColumns Number of entries in Columns.
     * \param Columns Column indexes in display order.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetColumnOrderArray(_In_ LONG NumberOfColumns, _In_reads_(NumberOfColumns) const LONG* Columns) = 0;

    /**
     * Retrieves the header control (LVM_GETHEADER).
     *
     * \param HeaderWindowHandle Receives the header control handle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetHeaderControl(_Out_ HWND* HeaderWindowHandle) = 0;

    /**
     * Inserts a column (LVM_INSERTCOLUMN).
     *
     * \param InsertAt Index the new column is inserted at.
     * \param Column LVCOLUMNW describing the column.
     * \param ColumnIndex Receives the index of the new column, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertColumn(_In_ LONG InsertAt, _In_ LVCOLUMNW* const Column, _Out_ PLONG ColumnIndex) = 0;

    /**
     * Removes a column (LVM_DELETECOLUMN).
     *
     * \param ColumnIndex Zero-based column index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE DeleteColumn(_In_ LONG ColumnIndex) = 0;

    /**
     * Creates a drag image for an item (LVM_CREATEDRAGIMAGE).
     *
     * \param ItemIndex Zero-based item index.
     * \param UpperLeft Optional initial location of the upper-left corner of the image.
     * \param ImageList Receives the drag image list; the caller destroys it.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE CreateDragImage(_In_ LONG ItemIndex, _In_opt_ POINT const* UpperLeft, _Out_ HIMAGELIST* ImageList) = 0;

    /**
     * Retrieves the bounding rectangle of all items in icon or small icon view (LVM_GETVIEWRECT).
     *
     * \param Rectangle Receives the rectangle in view coordinates.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetViewRect(_Out_ RECT* Rectangle) = 0;

    /**
     * Retrieves the client area available to the current view.
     *
     * \param UseViewRect TRUE to compute the area from the current view rectangle (accounting for the scroll bars the content needs); FALSE to use the current client area.
     * \param ClientRectangle Receives the client rectangle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetClientRect(_In_ BOOL UseViewRect, _Out_ RECT* ClientRectangle) = 0;

    /**
     * Retrieves the width of a column (LVM_GETCOLUMNWIDTH).
     *
     * \param ColumnIndex Zero-based column index; ignored in list view.
     * \param Width Receives the width in pixels.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetColumnWidth(_In_ LONG ColumnIndex, _Out_ PLONG Width) = 0;

    /**
     * Changes the width of a column (LVM_SETCOLUMNWIDTH).
     *
     * \param ColumnIndex Zero-based column index; must be 0 in list view.
     * \param Width Width in pixels, or LVSCW_AUTOSIZE / LVSCW_AUTOSIZE_USEHEADER.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetColumnWidth(_In_ LONG ColumnIndex, _In_ LONG Width) = 0;

    /**
     * Retrieves the callback mask (LVM_GETCALLBACKMASK).
     *
     * \param Mask Receives the LVIS_* state bits the application stores itself.
     * \return HRESULT indicating success or failure.
     * \sa https://learn.microsoft.com/en-us/windows/win32/controls/lvm-getcallbackmask
     */
    virtual HRESULT STDMETHODCALLTYPE GetCallbackMask(_Out_ PULONG Mask) = 0;

    /**
     * Sets the callback mask (LVM_SETCALLBACKMASK).
     *
     * \param Mask LVIS_* state bits the application stores itself.
     * \return HRESULT indicating success or failure.
     * \sa https://learn.microsoft.com/en-us/windows/win32/controls/lvm-setcallbackmask
     */
    virtual HRESULT STDMETHODCALLTYPE SetCallbackMask(_In_ ULONG Mask) = 0;

    /**
     * Retrieves the topmost visible item in list or report view (LVM_GETTOPINDEX).
     *
     * \param TopIndex Receives the item index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTopIndex(_Out_ PLONG TopIndex) = 0;

    /**
     * Retrieves how many items fit vertically in list or report view (LVM_GETCOUNTPERPAGE).
     *
     * \param CountPerPage Receives the number of fully visible items.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetCountPerPage(_Out_ PLONG CountPerPage) = 0;

    /**
     * Retrieves the view origin (LVM_GETORIGIN).
     *
     * \param Origin Receives the view origin.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetOrigin(_Out_ POINT* Origin) = 0;

    /**
     * Retrieves the number of selected items (LVM_GETSELECTEDCOUNT).
     *
     * \param SelectedCount Receives the number of selected items.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetSelectedCount(_Out_ PLONG SelectedCount) = 0;

    /**
     * Sorts the items (LVM_SORTITEMS / LVM_SORTITEMSEX).
     *
     * \param SortingByIndex TRUE to pass item indexes to ComparisonFunction (LVM_SORTITEMSEX); FALSE to pass item lParam values (LVM_SORTITEMS).
     * \param lParam Application value passed to ComparisonFunction.
     * \param ComparisonFunction The comparison callback.
     * \return S_OK, E_INVALIDARG if ComparisonFunction is NULL, or E_FAIL.
     */
    virtual HRESULT STDMETHODCALLTYPE SortItems(_In_ BOOL SortingByIndex, _In_ LPARAM lParam, _In_ PFNLVCOMPARE ComparisonFunction) = 0;

    /**
     * Retrieves the extended list view styles (LVM_GETEXTENDEDLISTVIEWSTYLE).
     *
     * \param Style Receives the LVS_EX_* styles.
     * \return HRESULT indicating success or failure.
     * \sa https://learn.microsoft.com/en-us/windows/win32/controls/lvm-getextendedlistviewstyle
     */
    virtual HRESULT STDMETHODCALLTYPE GetExtendedStyle(_Out_ PULONG Style) = 0;

    /**
     * Changes the extended list view styles (LVM_SETEXTENDEDLISTVIEWSTYLE).
     *
     * \param Mask LVS_EX_* styles to change, or 0 to change all styles.
     * \param Style New values for the styles in Mask.
     * \param OldStyle Optionally receives the previous styles.
     * \return HRESULT indicating success or failure.
     * \sa https://learn.microsoft.com/en-us/windows/win32/controls/lvm-setextendedlistviewstyle
     */
    virtual HRESULT STDMETHODCALLTYPE SetExtendedStyle(_In_ ULONG Mask, _In_ ULONG Style, _Out_opt_ PULONG OldStyle) = 0;

    /**
     * Retrieves the hover time before an item is selected (LVM_GETHOVERTIME).
     *
     * \param Time Receives the hover time in milliseconds.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetHoverTime(_Out_ PULONG Time) = 0;

    /**
     * Sets the hover time before an item is selected (LVM_SETHOVERTIME).
     *
     * \param Time Hover time in milliseconds, or -1 for the default.
     * \param OldSetting Optionally receives the previous hover time.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetHoverTime(_In_ ULONG Time, _Out_opt_ PULONG OldSetting) = 0;

    /**
     * Retrieves the tooltip control (LVM_GETTOOLTIPS).
     *
     * \param ToolTipWindowHandle Receives the tooltip control handle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetToolTip(_Out_ HWND* ToolTipWindowHandle) = 0;

    /**
     * Sets the tooltip control (LVM_SETTOOLTIPS).
     *
     * \param ToolTipWindowHandle The new tooltip control.
     * \param OldToolTipWindowHandle Optionally receives the previous tooltip control.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetToolTip(_In_ HWND ToolTipWindowHandle, _Out_opt_ HWND* OldToolTipWindowHandle) = 0;

    /**
     * Retrieves the hot item (LVM_GETHOTITEM).
     *
     * \param HotItem Receives the hot item; iItem is -1 if none.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetHotItem(_Out_ LVITEMINDEX* HotItem) = 0;

    /**
     * Sets the hot item (LVM_SETHOTITEM).
     *
     * \param NewHotItem The new hot item.
     * \param OldHotItem Optionally receives the previous hot item.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetHotItem(_In_ LVITEMINDEX NewHotItem, _Out_opt_ LVITEMINDEX* OldHotItem) = 0;

    /**
     * Retrieves the cursor shown over hot items (LVM_GETHOTCURSOR).
     *
     * \param Cursor Receives the cursor handle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetHotCursor(_Out_ HCURSOR* Cursor) = 0;

    /**
     * Sets the cursor shown over hot items (LVM_SETHOTCURSOR).
     *
     * \param Cursor The new cursor.
     * \param OldCursor Optionally receives the previous cursor.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetHotCursor(_In_ HCURSOR Cursor, _Out_opt_ HCURSOR* OldCursor) = 0;

    /**
     * Calculates the approximate size needed to display a number of items (LVM_APPROXIMATEVIEWRECT).
     *
     * \param ItemCount Number of items, or -1 for all items.
     * \param Width On input the proposed width, or -1 for the current width; receives the approximate width.
     * \param Height On input the proposed height, or -1 for the current height; receives the approximate height.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE ApproximateViewRect(_In_ LONG ItemCount, _Inout_ PLONG Width, _Inout_ PLONG Height) = 0;

    /**
     * Replaces a selection range object (LVM_SETRANGEOBJECT).
     *
     * \param RangeObjectType LVSR_SELECTION (0) or LVSR_CUT (1).
     * \param RangeObject The new range object, or NULL. The list view keeps a reference.
     * \return S_OK, or E_FAIL for an unknown RangeObjectType.
     */
    virtual HRESULT STDMETHODCALLTYPE SetRangeObject(_In_ LONG RangeObjectType, _In_opt_ ILVRange* RangeObject) = 0;

    /**
     * Retrieves the work areas (LVM_GETWORKAREAS).
     *
     * \param NumberOfWorkAreas Number of entries in WorkAreas.
     * \param WorkAreas Receives the work area rectangles.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetWorkAreas(_In_ LONG NumberOfWorkAreas, _Out_writes_(NumberOfWorkAreas) PRECT WorkAreas) = 0;

    /**
     * Sets the work areas (LVM_SETWORKAREAS).
     *
     * \param NumberOfWorkAreas Number of entries in WorkAreas (at most LV_MAX_WORKAREAS).
     * \param WorkAreas The work area rectangles.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWorkAreas(_In_ LONG NumberOfWorkAreas, _In_reads_(NumberOfWorkAreas) RECT const* WorkAreas) = 0;

    /**
     * Retrieves the number of work areas (LVM_GETNUMBEROFWORKAREAS).
     *
     * \param NumberOfWorkAreas Receives the number of work areas.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetWorkAreaCount(_Out_ PLONG NumberOfWorkAreas) = 0;

    /**
     * Discards the cached empty-view text so it is requested again (LVN_GETEMPTYMARKUP).
     *
     * Repaints the control when it has no items.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE ResetEmptyText(void) = 0;

    /**
     * Enables or disables group view (LVM_ENABLEGROUPVIEW).
     *
     * \param Enable TRUE to enable group view.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE EnableGroupView(_In_ BOOL Enable) = 0;

    /**
     * Checks whether group view is enabled (LVM_ISGROUPVIEWENABLED).
     *
     * \param IsEnabled Receives TRUE if group view is enabled.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE IsGroupViewEnabled(_Out_ PBOOL IsEnabled) = 0;

    /**
     * Sorts the groups (LVM_SORTGROUPS).
     *
     * \param pComparisonFunction The group comparison callback.
     * \param lParam Application value passed to the callback.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SortGroups(_In_ PFNLVGROUPCOMPARE pComparisonFunction, _In_opt_ PVOID lParam) = 0;

    /**
     * Retrieves group information (LVM_GETGROUPINFO / LVM_GETGROUPINFOBYINDEX).
     *
     * \param GetGroupInfoByIndex TRUE if GroupIDOrIndex is a group index, FALSE if it is a group ID.
     * \param GroupIDOrIndex The group ID or index.
     * \param Group LVGROUP whose mask selects what to retrieve; receives the information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupInfo(_In_ BOOL GetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _Inout_ LVGROUP* Group) = 0;

    /**
     * Changes group information (LVM_SETGROUPINFO).
     *
     * \param SetGroupInfoByIndex TRUE if GroupIDOrIndex is a group index, FALSE if it is a group ID.
     * \param GroupIDOrIndex The group ID or index.
     * \param Group LVGROUP describing the attributes to set.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetGroupInfo(_In_ BOOL SetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _In_ LVGROUP* const Group) = 0;

    /**
     * Retrieves the rectangle of a group (LVM_GETGROUPRECT).
     *
     * \param GetGroupRectByIndex TRUE if GroupIDOrIndex is a group index, FALSE if it is a group ID.
     * \param GroupIDOrIndex The group ID or index.
     * \param RectangleType An LVGGR_* value.
     * \param pRectangle Receives the rectangle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupRect(_In_ BOOL GetGroupRectByIndex, _In_ LONG GroupIDOrIndex, _In_ LONG RectangleType, _Out_ PRECT pRectangle) = 0;

    /**
     * Retrieves the state of a group (LVM_GETGROUPSTATE).
     *
     * \param GroupID The group ID.
     * \param Mask LVGS_* state bits to retrieve.
     * \param State Receives the requested state bits; 0 if the group does not exist.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupState(_In_ LONG GroupID, _In_ ULONG Mask, _Out_ PULONG State) = 0;

    /**
     * Checks whether a group exists (LVM_HASGROUP).
     *
     * \param GroupID The group ID.
     * \param HasGroup Receives TRUE if the group exists.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE HasGroup(_In_ LONG GroupID, _Out_ PBOOL HasGroup) = 0;

    /**
     * Inserts a group (LVM_INSERTGROUP).
     *
     * \param InsertAt Index the group is inserted at, or -1 to append.
     * \param Group LVGROUP describing the group.
     * \param GroupID Receives the index of the new group, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertGroup(_In_ LONG InsertAt, _In_ LVGROUP* const Group, _Out_ PLONG GroupID) = 0;

    /**
     * Removes a group (LVM_REMOVEGROUP).
     *
     * \param GroupID The group ID.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE RemoveGroup(_In_ LONG GroupID) = 0;

    /**
     * Inserts a group into an ordered list of groups (LVM_INSERTGROUPSORTED).
     *
     * \param Group LVINSERTGROUPSORTED describing the group and the comparison callback.
     * \param GroupID Receives the index of the new group.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE InsertGroupSorted(_In_ LVINSERTGROUPSORTED const* Group, _Out_ PLONG GroupID) = 0;

    /**
     * Retrieves group metrics (LVM_GETGROUPMETRICS).
     *
     * \param Metrics LVGROUPMETRICS whose mask selects what to retrieve; receives the metrics.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupMetrics(_Inout_ LVGROUPMETRICS* Metrics) = 0;

    /**
     * Sets group metrics (LVM_SETGROUPMETRICS).
     *
     * \param Metrics LVGROUPMETRICS describing the metrics to set.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetGroupMetrics(_In_ LVGROUPMETRICS* const Metrics) = 0;

    /**
     * Removes all groups (LVM_REMOVEALLGROUPS).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE RemoveAllGroups(void) = 0;

    /**
     * Retrieves the group that has focus (LVM_GETFOCUSEDGROUP).
     *
     * \param GroupID Receives the focused group index, or -1.
     * \return S_OK, or E_FAIL if no group has focus.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFocusedGroup(_Out_ PLONG GroupID) = 0;

    /**
     * Retrieves the number of groups (LVM_GETGROUPCOUNT).
     *
     * \param Count Receives the number of groups.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupCount(_Out_ PLONG Count) = 0;

    /**
     * Sets the callback a virtual (LVS_OWNERDATA) list view uses for item positions and grouping.
     *
     * \param Callback The callback, or NULL to remove it.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetOwnerDataCallback(_In_opt_ IOwnerDataCallback* Callback) = 0;

    /**
     * Retrieves tile view information (LVM_GETTILEVIEWINFO).
     *
     * \param Info LVTILEVIEWINFO whose dwMask selects what to retrieve; receives the information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTileViewInfo(_Inout_ LVTILEVIEWINFO* Info) = 0;

    /**
     * Sets tile view information (LVM_SETTILEVIEWINFO).
     *
     * \param Info LVTILEVIEWINFO describing the settings.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetTileViewInfo(_In_ LVTILEVIEWINFO* const Info) = 0;

    /**
     * Retrieves tile information for an item (LVM_GETTILEINFO).
     *
     * \param TileInfo LVTILEINFO with iItem set; receives the tile information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetTileInfo(_Inout_ LVTILEINFO* TileInfo) = 0;

    /**
     * Sets tile information for an item (LVM_SETTILEINFO).
     *
     * \param TileInfo LVTILEINFO describing the tile.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetTileInfo(_In_ LVTILEINFO* const TileInfo) = 0;

    /**
     * Retrieves the insertion mark position (LVM_GETINSERTMARK).
     *
     * \param InsertMarkDetails Receives the insertion mark information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetInsertMark(_Out_ LVINSERTMARK* InsertMarkDetails) = 0;

    /**
     * Sets the insertion mark position (LVM_SETINSERTMARK).
     *
     * \param InsertMarkDetails The insertion mark information.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetInsertMark(_In_ LVINSERTMARK const* InsertMarkDetails) = 0;

    /**
     * Retrieves the rectangle around the insertion mark (LVM_GETINSERTMARKRECT).
     *
     * \param pInsertMarkRectangle Receives the rectangle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetInsertMarkRect(_Out_ LPRECT pInsertMarkRectangle) = 0;

    /**
     * Retrieves the insertion mark color (LVM_GETINSERTMARKCOLOR).
     *
     * \param Color Receives the color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetInsertMarkColor(_Out_ COLORREF* Color) = 0;

    /**
     * Sets the insertion mark color (LVM_SETINSERTMARKCOLOR).
     *
     * \param Color The new color.
     * \param OldColor Optionally receives the previous color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetInsertMarkColor(_In_ COLORREF Color, _Out_opt_ COLORREF* OldColor) = 0;

    /**
     * Finds the insertion point nearest a point (LVM_INSERTMARKHITTEST).
     *
     * \param Point The point to test, in client coordinates.
     * \param InsertMarkDetails Receives the nearest insertion point.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE HitTestInsertMark(_In_ POINT const* Point, _Out_ LVINSERTMARK* InsertMarkDetails) = 0;

    /**
     * Sets tooltip text for an item or subitem (LVM_SETINFOTIP).
     *
     * \param InfoTip LVSETINFOTIP describing the item and text.
     * \return S_OK, E_INVALIDARG if InfoTip is NULL, or E_FAIL.
     */
    virtual HRESULT STDMETHODCALLTYPE SetInfoTip(_In_ LVSETINFOTIP* const InfoTip) = 0;

    /**
     * Retrieves the border color used with LVS_EX_BORDERSELECT (LVM_GETOUTLINECOLOR).
     *
     * \param Color Receives the color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetOutlineColor(_Out_ COLORREF* Color) = 0;

    /**
     * Sets the border color used with LVS_EX_BORDERSELECT (LVM_SETOUTLINECOLOR).
     *
     * \param Color The new color.
     * \param OldColor Optionally receives the previous color.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetOutlineColor(_In_ COLORREF Color, _Out_opt_ COLORREF* OldColor) = 0;

    /**
     * Retrieves the item frozen in place in icon view.
     *
     * \param ItemIndex Receives the frozen item index, or -1.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFrozenItem(_Out_ PLONG ItemIndex) = 0;

    /**
     * Freezes or unfreezes an item in place in icon view.
     *
     * Fails with E_FAIL unless the view is LV_VIEW_ICON.
     *
     * \param Freeze TRUE to freeze ItemIndex, FALSE to unfreeze.
     * \param ItemIndex Zero-based item index (used when Freeze is TRUE).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFrozenItem(_In_ BOOL Freeze, _In_ LONG ItemIndex) = 0;

    /**
     * Retrieves the rectangle of the frozen slot in icon view.
     *
     * \param Rect Receives the slot rectangle.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetFrozenSlot(_Out_ RECT* Rect) = 0;

    /**
     * Freezes or unfreezes the slot at a point in icon view.
     *
     * Fails with E_FAIL unless the view is LV_VIEW_ICON and the list view is not LVS_OWNERDATA.
     *
     * \param Freeze TRUE to freeze the slot at Point, FALSE to unfreeze.
     * \param Point Point in the slot to freeze (used when Freeze is TRUE).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetFrozenSlot(_In_ BOOL Freeze, _In_opt_ POINT const* Point) = 0;

    /**
     * Retrieves the margins around the view content.
     *
     * \param Margin Receives the margins.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetViewMargin(_Out_ RECT* Margin) = 0;

    /**
     * Sets the margins around the view content.
     *
     * \param Margin The new margins.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetViewMargin(_In_ RECT const* Margin) = 0;

    /**
     * Shows the infotip for an item selected with the keyboard (LVM_KEYBOARDSELECTED).
     *
     * \param ItemIndex The item (and group).
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetKeyboardSelected(_In_ LVITEMINDEX ItemIndex) = 0;

    /**
     * Maps an item index to its unique ID (LVM_MAPINDEXTOID).
     *
     * \param ItemIndex Zero-based item index.
     * \param ItemID Receives the item ID.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE MapIndexToId(_In_ LONG ItemIndex, _Out_ PLONG ItemID) = 0;

    /**
     * Maps an item ID to its current index (LVM_MAPIDTOINDEX).
     *
     * \param ItemID The item ID.
     * \param ItemIndex Receives the item index.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE MapIdToIndex(_In_ LONG ItemID, _Out_ PLONG ItemIndex) = 0;

    /**
     * Checks whether an item is visible (LVM_ISITEMVISIBLE).
     *
     * \param ItemIndex The item (and group).
     * \param Visible Receives TRUE if the item is visible.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE IsItemVisible(_In_ LVITEMINDEX ItemIndex, _Out_ BOOL* Visible) = 0;

    /**
     * Turns an internal alpha-shadow flag on or off and forwards it to the active label edit control.
     *
     * Only the low byte is used.
     *
     * \param Enable TRUE to enable.
     * \return Always S_OK.
     */
    virtual HRESULT STDMETHODCALLTYPE EnableAlphaShadow(_In_ BOOL Enable) = 0;

    /**
     * Retrieves how many rows are shown for groups displayed as a subset.
     *
     * \param NumberOfRowsDisplayed Receives the number of rows.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetGroupSubsetCount(_Out_ PLONG NumberOfRowsDisplayed) = 0;

    /**
     * Sets how many rows are shown for groups displayed as a subset (LVGS_SUBSETED).
     *
     * \param NumberOfRowsToDisplay The number of rows.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetGroupSubsetCount(_In_ LONG NumberOfRowsToDisplay) = 0;

    /**
     * Retrieves the number of item slots that fit in the client area.
     *
     * Uses the count per page in list and report views.
     *
     * \param Count Receives the slot count.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetVisibleSlotCount(_Out_ PLONG Count) = 0;

    /**
     * Retrieves the margins around column content.
     *
     * \param Margin Receives the margins; zeroed on failure.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetColumnMargin(_Out_ RECT* Margin) = 0;

    /**
     * Sets the callback used for subitem titles, editing and controls.
     *
     * \param Callback The callback, or NULL to remove it.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetSubItemCallback(_In_opt_ ISubItemCallback* Callback) = 0;

    /**
     * Retrieves the first and last items in the client area.
     *
     * \param FirstItem Receives the first visible item; -1 on failure.
     * \param LastItem Receives the last visible item; -1 on failure.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE GetVisibleItemRange(_Out_ LVITEMINDEX* FirstItem, _Out_ LVITEMINDEX* LastItem) = 0;

    /**
     * Changes type-ahead (incremental search) flags.
     *
     * The stored flags become (Current & ~Mask) | (Flags & Mask).
     *
     * \param Mask Flags to change.
     * \param Flags New values for the flags in Mask.
     * \return HRESULT indicating success or failure.
     */
    virtual HRESULT STDMETHODCALLTYPE SetTypeAheadFlags(_In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Mask, _In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Flags) = 0;
};

#else

typedef struct IListViewVtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IListView *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IListView *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IListView *This);
    HRESULT (STDMETHODCALLTYPE *GetWindow)(_In_ IListView *This, _Out_ HWND* WindowHandle);
    HRESULT (STDMETHODCALLTYPE *ContextSensitiveHelp)(_In_ IListView *This, _In_ BOOL EnterMode);
    HRESULT (STDMETHODCALLTYPE *GetImageList)(_In_ IListView *This, _In_ LONG ImageListType, _Out_ HIMAGELIST* ImageList);
    HRESULT (STDMETHODCALLTYPE *SetImageList)(_In_ IListView *This, _In_ LONG ImageListType, _In_opt_ HIMAGELIST NewImageList, _Out_opt_ HIMAGELIST* OldImageList);
    HRESULT (STDMETHODCALLTYPE *GetBackgroundColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetBackgroundColor)(_In_ IListView *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetTextColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetTextColor)(_In_ IListView *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetTextBackgroundColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetTextBackgroundColor)(_In_ IListView *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetHotLightColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetHotLightColor)(_In_ IListView *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetItemCount)(_In_ IListView *This, _Out_ PLONG ItemCount);
    HRESULT (STDMETHODCALLTYPE *SetItemCount)(_In_ IListView *This, _In_ LONG ItemCount, _In_ LV_LISTVIEW_SETITEMCOUNT_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetItem)(_In_ IListView *This, _Inout_ LVITEMW* Item);
    HRESULT (STDMETHODCALLTYPE *SetItem)(_In_ IListView *This, _In_ LVITEMW* const Item);
    HRESULT (STDMETHODCALLTYPE *GetItemState)(_In_ IListView *This, _In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _Out_ LV_LISTVIEW_ITEM_STATE_FLAGS* State);
    HRESULT (STDMETHODCALLTYPE *SetItemState)(_In_ IListView *This, _In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS State);
    HRESULT (STDMETHODCALLTYPE *GetItemText)(_In_ IListView *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize);
    HRESULT (STDMETHODCALLTYPE *SetItemText)(_In_ IListView *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ PCWSTR Text);
    HRESULT (STDMETHODCALLTYPE *GetBackgroundImage)(_In_ IListView *This, _Inout_ LVBKIMAGEW* pBkImage);
    HRESULT (STDMETHODCALLTYPE *SetBackgroundImage)(_In_ IListView *This, _In_ LVBKIMAGEW* const BkImage);
    HRESULT (STDMETHODCALLTYPE *GetFocusedColumn)(_In_ IListView *This, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *SetSelectionFlags)(_In_ IListView *This, _In_ LV_LISTVIEW_SELECTION_FLAGS Mask, _In_ LV_LISTVIEW_SELECTION_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetSelectedColumn)(_In_ IListView *This, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *SetSelectedColumn)(_In_ IListView *This, _In_ LONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *GetView)(_In_ IListView *This, _Out_ PULONG View);
    HRESULT (STDMETHODCALLTYPE *SetView)(_In_ IListView *This, _In_ ULONG View);
    HRESULT (STDMETHODCALLTYPE *InsertItem)(_In_ IListView *This, _In_ LVITEMW* const Item, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteItem)(_In_ IListView *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteAllItems)(_In_ IListView *This);
    HRESULT (STDMETHODCALLTYPE *UpdateItem)(_In_ IListView *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetItemRect)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle);
    HRESULT (STDMETHODCALLTYPE *GetSubItemRect)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle);
    HRESULT (STDMETHODCALLTYPE *HitTestSubItem)(_In_ IListView *This, _Inout_ LVHITTESTINFO* HitTestData);
    HRESULT (STDMETHODCALLTYPE *GetIncrSearchString)(_In_ IListView *This, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize, _Out_ PLONG CopiedChars);
    HRESULT (STDMETHODCALLTYPE *GetItemSpacing)(_In_ IListView *This, _In_ BOOL SmallIconView, _Out_ PLONG HorizontalSpacing, _Out_ PLONG VerticalSpacing);
    HRESULT (STDMETHODCALLTYPE *SetIconSpacing)(_In_ IListView *This, _In_ LONG HorizontalSpacing, _In_ LONG VerticalSpacing, _Out_opt_ PLONG OldHorizontalSpacing, _Out_opt_ PLONG OldVerticalSpacing);
    HRESULT (STDMETHODCALLTYPE *GetNextItem)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ ULONG Flags, _Out_ LVITEMINDEX* NextItemIndex);
    HRESULT (STDMETHODCALLTYPE *FindItem)(_In_ IListView *This, _In_ LVITEMINDEX StartItemIndex, _In_ LVFINDINFOW const* FindInfo, _Out_ LVITEMINDEX* FoundItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetSelectionMark)(_In_ IListView *This, _Out_ LVITEMINDEX* SelectionMark);
    HRESULT (STDMETHODCALLTYPE *SetSelectionMark)(_In_ IListView *This, _In_ LVITEMINDEX NewSelectionMark, _Out_opt_ LVITEMINDEX* OldSelectionMark);
    HRESULT (STDMETHODCALLTYPE *GetItemPosition)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _Out_ POINT* Position);
    HRESULT (STDMETHODCALLTYPE *SetItemPosition)(_In_ IListView *This, _In_ LONG ItemIndex, _In_ POINT const* Position);
    HRESULT (STDMETHODCALLTYPE *ScrollView)(_In_ IListView *This, _In_ LONG HorizontalScrollDistance, _In_ LONG VerticalScrollDistance);
    HRESULT (STDMETHODCALLTYPE *EnsureItemVisible)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ BOOL PartialOk);
    HRESULT (STDMETHODCALLTYPE *EnsureSubItemVisible)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *EditSubItem)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *RedrawItems)(_In_ IListView *This, _In_ LONG FirstItemIndex, _In_ LONG LastItemIndex);
    HRESULT (STDMETHODCALLTYPE *ArrangeItems)(_In_ IListView *This, _In_ LONG Mode);
    HRESULT (STDMETHODCALLTYPE *RecomputeItems)(_In_ IListView *This, _In_ LONG Mode);
    HRESULT (STDMETHODCALLTYPE *GetEditControl)(_In_ IListView *This, _Out_ HWND* EditWindowHandle);
    HRESULT (STDMETHODCALLTYPE *EditLabel)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _In_opt_ PCWSTR InitialEditText, _Out_ HWND* EditWindowHandle);
    HRESULT (STDMETHODCALLTYPE *EditGroupLabel)(_In_ IListView *This, _In_ LONG GroupIndex);
    HRESULT (STDMETHODCALLTYPE *CancelEditLabel)(_In_ IListView *This);
    HRESULT (STDMETHODCALLTYPE *GetEditItem)(_In_ IListView *This, _Out_ LVITEMINDEX* ItemIndex, _Out_ PLONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *HitTest)(_In_ IListView *This, _Inout_ LVHITTESTINFO* HitTestData);
    HRESULT (STDMETHODCALLTYPE *GetStringWidth)(_In_ IListView *This, _In_ PCWSTR String, _Out_ PLONG Width);
    HRESULT (STDMETHODCALLTYPE *GetColumn)(_In_ IListView *This, _In_ LONG ColumnIndex, _Inout_ LVCOLUMNW* Column);
    HRESULT (STDMETHODCALLTYPE *SetColumn)(_In_ IListView *This, _In_ LONG ColumnIndex, _In_ LVCOLUMNW* const Column);
    HRESULT (STDMETHODCALLTYPE *GetColumnOrderArray)(_In_ IListView *This, _In_ LONG NumberOfColumns, _Out_writes_(NumberOfColumns) PLONG Columns);
    HRESULT (STDMETHODCALLTYPE *SetColumnOrderArray)(_In_ IListView *This, _In_ LONG NumberOfColumns, _In_reads_(NumberOfColumns) const LONG* Columns);
    HRESULT (STDMETHODCALLTYPE *GetHeaderControl)(_In_ IListView *This, _Out_ HWND* HeaderWindowHandle);
    HRESULT (STDMETHODCALLTYPE *InsertColumn)(_In_ IListView *This, _In_ LONG InsertAt, _In_ LVCOLUMNW* const Column, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteColumn)(_In_ IListView *This, _In_ LONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *CreateDragImage)(_In_ IListView *This, _In_ LONG ItemIndex, _In_opt_ POINT const* UpperLeft, _Out_ HIMAGELIST* ImageList);
    HRESULT (STDMETHODCALLTYPE *GetViewRect)(_In_ IListView *This, _Out_ RECT* Rectangle);
    HRESULT (STDMETHODCALLTYPE *GetClientRect)(_In_ IListView *This, _In_ BOOL UseViewRect, _Out_ RECT* ClientRectangle);
    HRESULT (STDMETHODCALLTYPE *GetColumnWidth)(_In_ IListView *This, _In_ LONG ColumnIndex, _Out_ PLONG Width);
    HRESULT (STDMETHODCALLTYPE *SetColumnWidth)(_In_ IListView *This, _In_ LONG ColumnIndex, _In_ LONG Width);
    HRESULT (STDMETHODCALLTYPE *GetCallbackMask)(_In_ IListView *This, _Out_ PULONG Mask);
    HRESULT (STDMETHODCALLTYPE *SetCallbackMask)(_In_ IListView *This, _In_ ULONG Mask);
    HRESULT (STDMETHODCALLTYPE *GetTopIndex)(_In_ IListView *This, _Out_ PLONG TopIndex);
    HRESULT (STDMETHODCALLTYPE *GetCountPerPage)(_In_ IListView *This, _Out_ PLONG CountPerPage);
    HRESULT (STDMETHODCALLTYPE *GetOrigin)(_In_ IListView *This, _Out_ POINT* Origin);
    HRESULT (STDMETHODCALLTYPE *GetSelectedCount)(_In_ IListView *This, _Out_ PLONG SelectedCount);
    HRESULT (STDMETHODCALLTYPE *SortItems)(_In_ IListView *This, _In_ BOOL SortingByIndex, _In_ LPARAM lParam, _In_ PFNLVCOMPARE ComparisonFunction);
    HRESULT (STDMETHODCALLTYPE *GetExtendedStyle)(_In_ IListView *This, _Out_ PULONG Style);
    HRESULT (STDMETHODCALLTYPE *SetExtendedStyle)(_In_ IListView *This, _In_ ULONG Mask, _In_ ULONG Style, _Out_opt_ PULONG OldStyle);
    HRESULT (STDMETHODCALLTYPE *GetHoverTime)(_In_ IListView *This, _Out_ PULONG Time);
    HRESULT (STDMETHODCALLTYPE *SetHoverTime)(_In_ IListView *This, _In_ ULONG Time, _Out_opt_ PULONG OldSetting);
    HRESULT (STDMETHODCALLTYPE *GetToolTip)(_In_ IListView *This, _Out_ HWND* ToolTipWindowHandle);
    HRESULT (STDMETHODCALLTYPE *SetToolTip)(_In_ IListView *This, _In_ HWND ToolTipWindowHandle, _Out_opt_ HWND* OldToolTipWindowHandle);
    HRESULT (STDMETHODCALLTYPE *GetHotItem)(_In_ IListView *This, _Out_ LVITEMINDEX* HotItem);
    HRESULT (STDMETHODCALLTYPE *SetHotItem)(_In_ IListView *This, _In_ LVITEMINDEX NewHotItem, _Out_opt_ LVITEMINDEX* OldHotItem);
    HRESULT (STDMETHODCALLTYPE *GetHotCursor)(_In_ IListView *This, _Out_ HCURSOR* Cursor);
    HRESULT (STDMETHODCALLTYPE *SetHotCursor)(_In_ IListView *This, _In_ HCURSOR Cursor, _Out_opt_ HCURSOR* OldCursor);
    HRESULT (STDMETHODCALLTYPE *ApproximateViewRect)(_In_ IListView *This, _In_ LONG ItemCount, _Inout_ PLONG Width, _Inout_ PLONG Height);
    HRESULT (STDMETHODCALLTYPE *SetRangeObject)(_In_ IListView *This, _In_ LONG RangeObjectType, _In_opt_ ILVRange* RangeObject);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreas)(_In_ IListView *This, _In_ LONG NumberOfWorkAreas, _Out_writes_(NumberOfWorkAreas) PRECT WorkAreas);
    HRESULT (STDMETHODCALLTYPE *SetWorkAreas)(_In_ IListView *This, _In_ LONG NumberOfWorkAreas, _In_reads_(NumberOfWorkAreas) RECT const* WorkAreas);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreaCount)(_In_ IListView *This, _Out_ PLONG NumberOfWorkAreas);
    HRESULT (STDMETHODCALLTYPE *ResetEmptyText)(_In_ IListView *This);
    HRESULT (STDMETHODCALLTYPE *EnableGroupView)(_In_ IListView *This, _In_ BOOL Enable);
    HRESULT (STDMETHODCALLTYPE *IsGroupViewEnabled)(_In_ IListView *This, _Out_ PBOOL IsEnabled);
    HRESULT (STDMETHODCALLTYPE *SortGroups)(_In_ IListView *This, _In_ PFNLVGROUPCOMPARE pComparisonFunction, _In_opt_ PVOID lParam);
    HRESULT (STDMETHODCALLTYPE *GetGroupInfo)(_In_ IListView *This, _In_ BOOL GetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _Inout_ LVGROUP* Group);
    HRESULT (STDMETHODCALLTYPE *SetGroupInfo)(_In_ IListView *This, _In_ BOOL SetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _In_ LVGROUP* const Group);
    HRESULT (STDMETHODCALLTYPE *GetGroupRect)(_In_ IListView *This, _In_ BOOL GetGroupRectByIndex, _In_ LONG GroupIDOrIndex, _In_ LONG RectangleType, _Out_ PRECT pRectangle);
    HRESULT (STDMETHODCALLTYPE *GetGroupState)(_In_ IListView *This, _In_ LONG GroupID, _In_ ULONG Mask, _Out_ PULONG State);
    HRESULT (STDMETHODCALLTYPE *HasGroup)(_In_ IListView *This, _In_ LONG GroupID, _Out_ PBOOL HasGroup);
    HRESULT (STDMETHODCALLTYPE *InsertGroup)(_In_ IListView *This, _In_ LONG InsertAt, _In_ LVGROUP* const Group, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *RemoveGroup)(_In_ IListView *This, _In_ LONG GroupID);
    HRESULT (STDMETHODCALLTYPE *InsertGroupSorted)(_In_ IListView *This, _In_ LVINSERTGROUPSORTED const* Group, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *GetGroupMetrics)(_In_ IListView *This, _Inout_ LVGROUPMETRICS* Metrics);
    HRESULT (STDMETHODCALLTYPE *SetGroupMetrics)(_In_ IListView *This, _In_ LVGROUPMETRICS* const Metrics);
    HRESULT (STDMETHODCALLTYPE *RemoveAllGroups)(_In_ IListView *This);
    HRESULT (STDMETHODCALLTYPE *GetFocusedGroup)(_In_ IListView *This, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *GetGroupCount)(_In_ IListView *This, _Out_ PLONG Count);
    HRESULT (STDMETHODCALLTYPE *SetOwnerDataCallback)(_In_ IListView *This, _In_opt_ IOwnerDataCallback* Callback);
    HRESULT (STDMETHODCALLTYPE *GetTileViewInfo)(_In_ IListView *This, _Inout_ LVTILEVIEWINFO* Info);
    HRESULT (STDMETHODCALLTYPE *SetTileViewInfo)(_In_ IListView *This, _In_ LVTILEVIEWINFO* const Info);
    HRESULT (STDMETHODCALLTYPE *GetTileInfo)(_In_ IListView *This, _Inout_ LVTILEINFO* TileInfo);
    HRESULT (STDMETHODCALLTYPE *SetTileInfo)(_In_ IListView *This, _In_ LVTILEINFO* const TileInfo);
    HRESULT (STDMETHODCALLTYPE *GetInsertMark)(_In_ IListView *This, _Out_ LVINSERTMARK* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *SetInsertMark)(_In_ IListView *This, _In_ LVINSERTMARK const* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *GetInsertMarkRect)(_In_ IListView *This, _Out_ LPRECT pInsertMarkRectangle);
    HRESULT (STDMETHODCALLTYPE *GetInsertMarkColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetInsertMarkColor)(_In_ IListView *This, _In_ COLORREF Color, _Out_opt_ COLORREF* OldColor);
    HRESULT (STDMETHODCALLTYPE *HitTestInsertMark)(_In_ IListView *This, _In_ POINT const* Point, _Out_ LVINSERTMARK* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *SetInfoTip)(_In_ IListView *This, _In_ LVSETINFOTIP* const InfoTip);
    HRESULT (STDMETHODCALLTYPE *GetOutlineColor)(_In_ IListView *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetOutlineColor)(_In_ IListView *This, _In_ COLORREF Color, _Out_opt_ COLORREF* OldColor);
    HRESULT (STDMETHODCALLTYPE *GetFrozenItem)(_In_ IListView *This, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *SetFrozenItem)(_In_ IListView *This, _In_ BOOL Freeze, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetFrozenSlot)(_In_ IListView *This, _Out_ RECT* Rect);
    HRESULT (STDMETHODCALLTYPE *SetFrozenSlot)(_In_ IListView *This, _In_ BOOL Freeze, _In_opt_ POINT const* Point);
    HRESULT (STDMETHODCALLTYPE *GetViewMargin)(_In_ IListView *This, _Out_ RECT* Margin);
    HRESULT (STDMETHODCALLTYPE *SetViewMargin)(_In_ IListView *This, _In_ RECT const* Margin);
    HRESULT (STDMETHODCALLTYPE *SetKeyboardSelected)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex);
    HRESULT (STDMETHODCALLTYPE *MapIndexToId)(_In_ IListView *This, _In_ LONG ItemIndex, _Out_ PLONG ItemID);
    HRESULT (STDMETHODCALLTYPE *MapIdToIndex)(_In_ IListView *This, _In_ LONG ItemID, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *IsItemVisible)(_In_ IListView *This, _In_ LVITEMINDEX ItemIndex, _Out_ BOOL* Visible);
    HRESULT (STDMETHODCALLTYPE *EnableAlphaShadow)(_In_ IListView *This, _In_ BOOL Enable);
    HRESULT (STDMETHODCALLTYPE *GetGroupSubsetCount)(_In_ IListView *This, _Out_ PLONG NumberOfRowsDisplayed);
    HRESULT (STDMETHODCALLTYPE *SetGroupSubsetCount)(_In_ IListView *This, _In_ LONG NumberOfRowsToDisplay);
    HRESULT (STDMETHODCALLTYPE *GetVisibleSlotCount)(_In_ IListView *This, _Out_ PLONG Count);
    HRESULT (STDMETHODCALLTYPE *GetColumnMargin)(_In_ IListView *This, _Out_ RECT* Margin);
    HRESULT (STDMETHODCALLTYPE *SetSubItemCallback)(_In_ IListView *This, _In_opt_ ISubItemCallback* Callback);
    HRESULT (STDMETHODCALLTYPE *GetVisibleItemRange)(_In_ IListView *This, _Out_ LVITEMINDEX* FirstItem, _Out_ LVITEMINDEX* LastItem);
    HRESULT (STDMETHODCALLTYPE *SetTypeAheadFlags)(_In_ IListView *This, _In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Mask, _In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Flags);

    END_INTERFACE
} IListViewVtbl;

interface IListView
{
    CONST_VTBL struct IListViewVtbl *lpVtbl;
};


#ifdef COBJMACROS

#define IListView_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IListView_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IListView_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IListView_GetWindow(This, WindowHandle) \
    ((This)->lpVtbl->GetWindow(This, WindowHandle))
#define IListView_ContextSensitiveHelp(This, EnterMode) \
    ((This)->lpVtbl->ContextSensitiveHelp(This, EnterMode))
#define IListView_GetImageList(This, ImageListType, ImageList) \
    ((This)->lpVtbl->GetImageList(This, ImageListType, ImageList))
#define IListView_SetImageList(This, ImageListType, NewImageList, OldImageList) \
    ((This)->lpVtbl->SetImageList(This, ImageListType, NewImageList, OldImageList))
#define IListView_GetBackgroundColor(This, Color) \
    ((This)->lpVtbl->GetBackgroundColor(This, Color))
#define IListView_SetBackgroundColor(This, Color) \
    ((This)->lpVtbl->SetBackgroundColor(This, Color))
#define IListView_GetTextColor(This, Color) \
    ((This)->lpVtbl->GetTextColor(This, Color))
#define IListView_SetTextColor(This, Color) \
    ((This)->lpVtbl->SetTextColor(This, Color))
#define IListView_GetTextBackgroundColor(This, Color) \
    ((This)->lpVtbl->GetTextBackgroundColor(This, Color))
#define IListView_SetTextBackgroundColor(This, Color) \
    ((This)->lpVtbl->SetTextBackgroundColor(This, Color))
#define IListView_GetHotLightColor(This, Color) \
    ((This)->lpVtbl->GetHotLightColor(This, Color))
#define IListView_SetHotLightColor(This, Color) \
    ((This)->lpVtbl->SetHotLightColor(This, Color))
#define IListView_GetItemCount(This, ItemCount) \
    ((This)->lpVtbl->GetItemCount(This, ItemCount))
#define IListView_SetItemCount(This, ItemCount, Flags) \
    ((This)->lpVtbl->SetItemCount(This, ItemCount, Flags))
#define IListView_GetItem(This, Item) \
    ((This)->lpVtbl->GetItem(This, Item))
#define IListView_SetItem(This, Item) \
    ((This)->lpVtbl->SetItem(This, Item))
#define IListView_GetItemState(This, ItemIndex, GroupIndex, Mask, State) \
    ((This)->lpVtbl->GetItemState(This, ItemIndex, GroupIndex, Mask, State))
#define IListView_SetItemState(This, ItemIndex, GroupIndex, Mask, State) \
    ((This)->lpVtbl->SetItemState(This, ItemIndex, GroupIndex, Mask, State))
#define IListView_GetItemText(This, ItemIndex, SubItemIndex, Buffer, BufferSize) \
    ((This)->lpVtbl->GetItemText(This, ItemIndex, SubItemIndex, Buffer, BufferSize))
#define IListView_SetItemText(This, ItemIndex, SubItemIndex, Text) \
    ((This)->lpVtbl->SetItemText(This, ItemIndex, SubItemIndex, Text))
#define IListView_GetBackgroundImage(This, BkImage) \
    ((This)->lpVtbl->GetBackgroundImage(This, BkImage))
#define IListView_SetBackgroundImage(This, BkImage) \
    ((This)->lpVtbl->SetBackgroundImage(This, BkImage))
#define IListView_GetFocusedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->GetFocusedColumn(This, ColumnIndex))
#define IListView_SetSelectionFlags(This, Mask, flags) \
    ((This)->lpVtbl->SetSelectionFlags(This, Mask, flags))
#define IListView_GetSelectedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->GetSelectedColumn(This, ColumnIndex))
#define IListView_SetSelectedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->SetSelectedColumn(This, ColumnIndex))
#define IListView_GetView(This, View) \
    ((This)->lpVtbl->GetView(This, View))
#define IListView_SetView(This, View) \
    ((This)->lpVtbl->SetView(This, View))
#define IListView_InsertItem(This,Item, ItemIndex) \
    ((This)->lpVtbl->InsertItem(This, Item, ItemIndex))
#define IListView_DeleteItem(This, ItemIndex) \
    ((This)->lpVtbl->DeleteItem(This, ItemIndex))
#define IListView_DeleteAllItems(This) \
    ((This)->lpVtbl->DeleteAllItems(This))
#define IListView_UpdateItem(This, ItemIndex) \
    ((This)->lpVtbl->UpdateItem(This, ItemIndex))
#define IListView_GetItemRect(This, ItemIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetItemRect(This, ItemIndex, rectangleType, Rectangle))
#define IListView_GetSubItemRect(This, ItemIndex, SubItemIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetSubItemRect(This, ItemIndex, SubItemIndex, rectangleType, Rectangle))
#define IListView_HitTestSubItem(This, HitTestData) \
    ((This)->lpVtbl->HitTestSubItem(This, HitTestData))
#define IListView_GetIncrSearchString(This, Buffer, bufferSize, CopiedChars) \
    ((This)->lpVtbl->GetIncrSearchString(This, Buffer, bufferSize, CopiedChars))
#define IListView_GetItemSpacing(This, smallIconView, HorizontalSpacing, VerticalSpacing) \
    ((This)->lpVtbl->GetItemSpacing(This, smallIconView, HorizontalSpacing, VerticalSpacing))
#define IListView_SetIconSpacing(This, horizontalSpacing, verticalSpacing, HorizontalSpacing, VerticalSpacing) \
    ((This)->lpVtbl->SetIconSpacing(This, horizontalSpacing, verticalSpacing, HorizontalSpacing, VerticalSpacing))
#define IListView_GetNextItem(This, ItemIndex, flags, NextItemIndex) \
    ((This)->lpVtbl->GetNextItem(This, ItemIndex, flags, NextItemIndex))
#define IListView_FindItem(This, startItemIndex, FindInfo, FoundItemIndex) \
    ((This)->lpVtbl->FindItem(This, startItemIndex, FindInfo, FoundItemIndex))
#define IListView_GetSelectionMark(This, SelectionMark) \
    ((This)->lpVtbl->GetSelectionMark(This, SelectionMark))
#define IListView_SetSelectionMark(This, newSelectionMark, OldSelectionMark) \
    ((This)->lpVtbl->SetSelectionMark(This, newSelectionMark, OldSelectionMark))
#define IListView_GetItemPosition(This, ItemIndex, Position) \
    ((This)->lpVtbl->GetItemPosition(This, ItemIndex, Position))
#define IListView_SetItemPosition(This, ItemIndex, Position) \
    ((This)->lpVtbl->SetItemPosition(This, ItemIndex, Position))
#define IListView_ScrollView(This, HorizontalScrollDistance, VerticalScrollDistance) \
    ((This)->lpVtbl->ScrollView(This, HorizontalScrollDistance, VerticalScrollDistance))
#define IListView_EnsureItemVisible(This, ItemIndex, PartialOk) \
    ((This)->lpVtbl->EnsureItemVisible(This, ItemIndex, PartialOk))
#define IListView_EnsureSubItemVisible(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->EnsureSubItemVisible(This, ItemIndex, SubItemIndex))
#define IListView_EditSubItem(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->EditSubItem(This, ItemIndex, SubItemIndex))
#define IListView_RedrawItems(This, FirstItemIndex, LastItemIndex) \
    ((This)->lpVtbl->RedrawItems(This, FirstItemIndex, LastItemIndex))
#define IListView_ArrangeItems(This, mode) \
    ((This)->lpVtbl->ArrangeItems(This, mode))
#define IListView_RecomputeItems(This, Mode) \
    ((This)->lpVtbl->RecomputeItems(This, Mode))
#define IListView_GetEditControl(This, EditWindowHandle) \
    ((This)->lpVtbl->GetEditControl(This, EditWindowHandle))
#define IListView_EditLabel(This, ItemIndex, initialEditText, EditWindowHandle) \
    ((This)->lpVtbl->EditLabel(This, ItemIndex, initialEditText, EditWindowHandle))
#define IListView_EditGroupLabel(This, groupIndex) \
    ((This)->lpVtbl->EditGroupLabel(This, groupIndex))
#define IListView_CancelEditLabel(This) \
    ((This)->lpVtbl->CancelEditLabel(This))
#define IListView_GetEditItem(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->GetEditItem(This, ItemIndex, SubItemIndex))
#define IListView_HitTest(This, HitTestData) \
    ((This)->lpVtbl->HitTest(This, HitTestData))
#define IListView_GetStringWidth(This, String, Width) \
    ((This)->lpVtbl->GetStringWidth(This, String, Width))
#define IListView_GetColumn(This, columnIndex, Column) \
    ((This)->lpVtbl->GetColumn(This, columnIndex, Column))
#define IListView_SetColumn(This, columnIndex, Column) \
    ((This)->lpVtbl->SetColumn(This, columnIndex, Column))
#define IListView_GetColumnOrderArray(This, numberOfColumns, Columns) \
    ((This)->lpVtbl->GetColumnOrderArray(This, numberOfColumns, Columns))
#define IListView_SetColumnOrderArray(This, numberOfColumns, Columns) \
    ((This)->lpVtbl->SetColumnOrderArray(This, numberOfColumns, Columns))
#define IListView_GetHeaderControl(This, HeaderWindowHandle) \
    ((This)->lpVtbl->GetHeaderControl(This, HeaderWindowHandle))
#define IListView_InsertColumn(This, insertAt, Column, ColumnIndex) \
    ((This)->lpVtbl->InsertColumn(This, insertAt, Column, ColumnIndex))
#define IListView_DeleteColumn(This, columnIndex) \
    ((This)->lpVtbl->DeleteColumn(This, columnIndex))
#define IListView_CreateDragImage(This, ItemIndex, UpperLeft, HImageList) \
    ((This)->lpVtbl->CreateDragImage(This, ItemIndex, UpperLeft, HImageList))
#define IListView_GetViewRect(This, Rectangle) \
    ((This)->lpVtbl->GetViewRect(This, Rectangle))
#define IListView_GetClientRect(This, UseViewRect, ClientRectangle) \
    ((This)->lpVtbl->GetClientRect(This, UseViewRect, ClientRectangle))
#define IListView_GetColumnWidth(This, columnIndex, Width) \
    ((This)->lpVtbl->GetColumnWidth(This, columnIndex, Width))
#define IListView_SetColumnWidth(This, columnIndex, width) \
    ((This)->lpVtbl->SetColumnWidth(This, columnIndex, width))
#define IListView_GetCallbackMask(This, Mask) \
    ((This)->lpVtbl->GetCallbackMask(This, Mask))
#define IListView_SetCallbackMask(This, mask) \
    ((This)->lpVtbl->SetCallbackMask(This, mask))
#define IListView_GetTopIndex(This, TopIndex) \
    ((This)->lpVtbl->GetTopIndex(This, TopIndex))
#define IListView_GetCountPerPage(This, CountPerPage) \
    ((This)->lpVtbl->GetCountPerPage(This, CountPerPage))
#define IListView_GetOrigin(This, Origin) \
    ((This)->lpVtbl->GetOrigin(This, Origin))
#define IListView_GetSelectedCount(This, SelectedCount) \
    ((This)->lpVtbl->GetSelectedCount(This, SelectedCount))
#define IListView_SortItems(This, SortingByIndex, lParam, ComparisonFunction) \
    ((This)->lpVtbl->SortItems(This, SortingByIndex, lParam, ComparisonFunction))
#define IListView_GetExtendedStyle(This, Style) \
    ((This)->lpVtbl->GetExtendedStyle(This, Style))
#define IListView_SetExtendedStyle(This, mask, style, OldStyle) \
    ((This)->lpVtbl->SetExtendedStyle(This, mask, style, OldStyle))
#define IListView_GetHoverTime(This, Time) \
    ((This)->lpVtbl->GetHoverTime(This, Time))
#define IListView_SetHoverTime(This, time, OldSetting) \
    ((This)->lpVtbl->SetHoverTime(This, time, OldSetting))
#define IListView_GetToolTip(This, ToolTipWindowHandle) \
    ((This)->lpVtbl->GetToolTip(This, ToolTipWindowHandle))
#define IListView_SetToolTip(This, ToolTipWindowHandle, OldToolTipWindowHandle) \
    ((This)->lpVtbl->SetToolTip(This, ToolTipWindowHandle, OldToolTipWindowHandle))
#define IListView_GetHotItem(This, HotItem) \
    ((This)->lpVtbl->GetHotItem(This, HotItem))
#define IListView_SetHotItem(This, newHotItem, OldHotItem) \
    ((This)->lpVtbl->SetHotItem(This, newHotItem, OldHotItem))
#define IListView_GetHotCursor(This, HCursor) \
    ((This)->lpVtbl->GetHotCursor(This, HCursor))
#define IListView_SetHotCursor(This, hCursor, HOldCursor) \
    ((This)->lpVtbl->SetHotCursor(This, hCursor, HOldCursor))
#define IListView_ApproximateViewRect(This, itemCount, Width, Height) \
    ((This)->lpVtbl->ApproximateViewRect(This, itemCount, Width, Height))
#define IListView_SetRangeObject(This, RangeObjectType, RangeObject) \
    ((This)->lpVtbl->SetRangeObject(This, RangeObjectType, RangeObject))
#define IListView_GetWorkAreas(This, numberOfWorkAreas, WorkAreas) \
    ((This)->lpVtbl->GetWorkAreas(This, numberOfWorkAreas, WorkAreas))
#define IListView_SetWorkAreas(This, numberOfWorkAreas, WorkAreas) \
    ((This)->lpVtbl->SetWorkAreas(This, numberOfWorkAreas, WorkAreas))
#define IListView_GetWorkAreaCount(This, NumberOfWorkAreas) \
    ((This)->lpVtbl->GetWorkAreaCount(This, NumberOfWorkAreas))
#define IListView_ResetEmptyText(This) \
    ((This)->lpVtbl->ResetEmptyText(This))
#define IListView_EnableGroupView(This, enable) \
    ((This)->lpVtbl->EnableGroupView(This, enable))
#define IListView_IsGroupViewEnabled(This, IsEnabled) \
    ((This)->lpVtbl->IsGroupViewEnabled(This, IsEnabled))
#define IListView_SortGroups(This, ComparisonFunction, lParam) \
    ((This)->lpVtbl->SortGroups(This, ComparisonFunction, lParam))
#define IListView_GetGroupInfo(This, GetGroupInfoByIndex, GroupIDOrIndex, Group) \
    ((This)->lpVtbl->GetGroupInfo(This, GetGroupInfoByIndex, GroupIDOrIndex, Group))
#define IListView_SetGroupInfo(This, SetGroupInfoByIndex, GroupIDOrIndex, Group) \
    ((This)->lpVtbl->SetGroupInfo(This, SetGroupInfoByIndex, GroupIDOrIndex, Group))
#define IListView_GetGroupRect(This, GetGroupRectByIndex, GroupIDOrIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetGroupRect(This, GetGroupRectByIndex, GroupIDOrIndex, rectangleType, Rectangle))
#define IListView_GetGroupState(This, groupID, mask, State) \
    ((This)->lpVtbl->GetGroupState(This, groupID, mask, State))
#define IListView_HasGroup(This, groupID, HasGroup) \
    ((This)->lpVtbl->HasGroup(This, groupID, HasGroup))
#define IListView_InsertGroup(This, insertAt, Group, GroupID) \
    ((This)->lpVtbl->InsertGroup(This, insertAt, Group, GroupID))
#define IListView_RemoveGroup(This, groupID) \
    ((This)->lpVtbl->RemoveGroup(This, groupID))
#define IListView_InsertGroupSorted(This, Group, GroupID) \
    ((This)->lpVtbl->InsertGroupSorted(This, Group, GroupID))
#define IListView_GetGroupMetrics(This, Metrics) \
    ((This)->lpVtbl->GetGroupMetrics(This, Metrics))
#define IListView_SetGroupMetrics(This, Metrics) \
    ((This)->lpVtbl->SetGroupMetrics(This, Metrics))
#define IListView_RemoveAllGroups(This) \
    ((This)->lpVtbl->RemoveAllGroups(This))
#define IListView_GetFocusedGroup(This, GroupID) \
    ((This)->lpVtbl->GetFocusedGroup(This, GroupID))
#define IListView_GetGroupCount(This, Count) \
    ((This)->lpVtbl->GetGroupCount(This, Count))
#define IListView_SetOwnerDataCallback(This, Callback) \
    ((This)->lpVtbl->SetOwnerDataCallback(This, Callback))
#define IListView_GetTileViewInfo(This, Info) \
    ((This)->lpVtbl->GetTileViewInfo(This, Info))
#define IListView_SetTileViewInfo(This, Info) \
    ((This)->lpVtbl->SetTileViewInfo(This, Info))
#define IListView_GetTileInfo(This, TileInfo) \
    ((This)->lpVtbl->GetTileInfo(This, TileInfo))
#define IListView_SetTileInfo(This, TileInfo) \
    ((This)->lpVtbl->SetTileInfo(This, TileInfo))
#define IListView_GetInsertMark(This, InsertMarkDetails) \
    ((This)->lpVtbl->GetInsertMark(This, InsertMarkDetails))
#define IListView_SetInsertMark(This, InsertMarkDetails) \
    ((This)->lpVtbl->SetInsertMark(This, InsertMarkDetails))
#define IListView_GetInsertMarkRect(This, InsertMarkRectangle) \
    ((This)->lpVtbl->GetInsertMarkRect(This, InsertMarkRectangle))
#define IListView_GetInsertMarkColor(This, Color) \
    ((This)->lpVtbl->GetInsertMarkColor(This, Color))
#define IListView_SetInsertMarkColor(This, color, OldColor) \
    ((This)->lpVtbl->SetInsertMarkColor(This, color, OldColor))
#define IListView_HitTestInsertMark(This, Point, InsertMarkDetails) \
    ((This)->lpVtbl->HitTestInsertMark(This, Point, InsertMarkDetails))
#define IListView_SetInfoTip(This, InfoTip) \
    ((This)->lpVtbl->SetInfoTip(This, InfoTip))
#define IListView_GetOutlineColor(This, Color) \
    ((This)->lpVtbl->GetOutlineColor(This, Color))
#define IListView_SetOutlineColor(This, color, OldColor) \
    ((This)->lpVtbl->SetOutlineColor(This, color, OldColor))
#define IListView_GetFrozenItem(This, ItemIndex) \
    ((This)->lpVtbl->GetFrozenItem(This, ItemIndex))
#define IListView_SetFrozenItem(This, Freeze, ItemIndex) \
    ((This)->lpVtbl->SetFrozenItem(This, Freeze, ItemIndex))
#define IListView_GetFrozenSlot(This, Rect) \
    ((This)->lpVtbl->GetFrozenSlot(This, Rect))
#define IListView_SetFrozenSlot(This, Freeze, Point) \
    ((This)->lpVtbl->SetFrozenSlot(This, Freeze, Point))
#define IListView_GetViewMargin(This, Margin) \
    ((This)->lpVtbl->GetViewMargin(This, Margin))
#define IListView_SetViewMargin(This, Margin) \
    ((This)->lpVtbl->SetViewMargin(This, Margin))
#define IListView_SetKeyboardSelected(This, ItemIndex) \
    ((This)->lpVtbl->SetKeyboardSelected(This, ItemIndex))
#define IListView_MapIndexToId(This, ItemIndex, ItemID) \
    ((This)->lpVtbl->MapIndexToId(This, ItemIndex, ItemID))
#define IListView_MapIdToIndex(This, itemID, ItemIndex) \
    ((This)->lpVtbl->MapIdToIndex(This, itemID, ItemIndex))
#define IListView_IsItemVisible(This, ItemIndex, Visible) \
    ((This)->lpVtbl->IsItemVisible(This, ItemIndex, Visible))
#define IListView_EnableAlphaShadow(This, enable) \
    ((This)->lpVtbl->EnableAlphaShadow(This, enable))
#define IListView_GetGroupSubsetCount(This, NumberOfRowsDisplayed) \
    ((This)->lpVtbl->GetGroupSubsetCount(This, NumberOfRowsDisplayed))
#define IListView_SetGroupSubsetCount(This, numberOfRowsToDisplay) \
    ((This)->lpVtbl->SetGroupSubsetCount(This, numberOfRowsToDisplay))
#define IListView_GetVisibleSlotCount(This, Count) \
    ((This)->lpVtbl->GetVisibleSlotCount(This, Count))
#define IListView_GetColumnMargin(This, Margin) \
    ((This)->lpVtbl->GetColumnMargin(This, Margin))
#define IListView_SetSubItemCallback(This, Callback) \
    ((This)->lpVtbl->SetSubItemCallback(This, Callback))
#define IListView_GetVisibleItemRange(This, FirstItem, LastItem) \
    ((This)->lpVtbl->GetVisibleItemRange(This, FirstItem, LastItem))
#define IListView_SetTypeAheadFlags(This, mask, flags) \
    ((This)->lpVtbl->SetTypeAheadFlags(This, mask, flags))

#endif // COBJMACROS

#endif // C++ or C interface
#endif // __IListView_INTERFACE_DEFINED__

#ifndef __IListView2_INTERFACE_DEFINED__
#define __IListView2_INTERFACE_DEFINED__

typedef interface IListView2 IListView2;

/**
 * IListView2 (Windows 10 1703 and later, IID_IListView2).
 *
 * Extends IListView with per-work-area DPI and image lists. CListView answers
 * QueryInterface for both IID_IListView and IID_IListView2 with the same vtable.
 */

#if defined(__cplusplus) && !defined(CINTERFACE)

MIDL_INTERFACE("C327E26B-13C2-47F7-98E5-79EED1265E41")
IListView2 : public IListView
{
public:
    /**
     * \brief Sets the work areas with DPI awareness for the view.
     *
     * \param [in] NumberOfWorkAreas The number of work areas to set (clamped to LV_MAX_WORKAREAS).
     * \param [in] WorkAreasWithDpi Array of LVWORKAREAWITHDPI structures that define the work areas and their DPI.
     * \return HRESULT Returns S_OK if successful, or an error code otherwise.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWorkAreasWithDpi(_In_ LONG NumberOfWorkAreas, _In_reads_(NumberOfWorkAreas) LVWORKAREAWITHDPI const* WorkAreasWithDpi) = 0;

    /**
     * \brief Retrieves the work areas along with their associated DPI settings.
     *
     * \param [in] NumberOfWorkAreas The number of entries in WorkAreasWithDpi (the buffer is zeroed first).
     * \param [out] WorkAreasWithDpi Array that receives the work areas and their DPI.
     *
     * \return HRESULT indicating success or failure of the operation.
     */
    virtual HRESULT STDMETHODCALLTYPE GetWorkAreasWithDpi(_In_ LONG NumberOfWorkAreas, _Out_writes_(NumberOfWorkAreas) LVWORKAREAWITHDPI* WorkAreasWithDpi) = 0;

    /**
     * Sets the image list for the work area.
     *
     * \param [in] WorkAreaIndex The work area index.
     * \param [in] ImageListType The type of image list (LVSIL_*).
     * \param [in] ImageListHandle Handle to the image list to be set.
     * \param [out] OldImageListHandle Receives the handle to the previous image list.
     * \return HRESULT Returns S_OK on success, or an error code otherwise.
     */
    virtual HRESULT STDMETHODCALLTYPE SetWorkAreaImageList(_In_ LONG WorkAreaIndex, _In_ LONG ImageListType, _In_opt_ HIMAGELIST ImageListHandle, _Out_opt_ HIMAGELIST* OldImageListHandle) = 0;

    /**
     * Retrieves the image list associated with a specified work area.
     *
     * \param [in] WorkAreaIndex The work area index.
     * \param [in] ImageListType The type of image list (LVSIL_*).
     * \param [out] ImageListHandle Receives the handle to the image list.
     * \return HRESULT Returns S_OK on success, or an error code otherwise.
     */
    virtual HRESULT STDMETHODCALLTYPE GetWorkAreaImageList(_In_ LONG WorkAreaIndex, _In_ LONG ImageListType, _Out_ HIMAGELIST* ImageListHandle) = 0;

    /**
     * Enables or disables the "Icon Bullying" feature.
     *
     * This method controls the behavior of icon manipulation within the interface.
     *
     * \param Mode Specifies the mode for icon bullying.
     * \return HRESULT indicating success or failure of the operation.
     */
    virtual HRESULT STDMETHODCALLTYPE EnableIconBullying(_In_ LV_LISTVIEW_ICON_BULLYING_MODE Mode) = 0;

    // Windows 11 22H2 and later (added without a new IID).

    /**
     * \brief Enables or configures specific quirks or compatibility modes.
     *
     * \param Flags A bitmask of flags specifying which quirks to enable.
     * \return HRESULT indicating success or failure of the operation.
     */
    virtual HRESULT STDMETHODCALLTYPE EnableQuirks(_In_ LV_LISTVIEW_QUIRKS_FLAGS Flags) = 0;
};

#else

typedef struct IListView2Vtbl
{
    BEGIN_INTERFACE

    HRESULT (STDMETHODCALLTYPE *QueryInterface)(_In_ IListView2 *This, _In_ REFIID riid, _COM_Outptr_ void** ppvObject);
    ULONG (STDMETHODCALLTYPE *AddRef)(_In_ IListView2 *This);
    ULONG (STDMETHODCALLTYPE *Release)(_In_ IListView2 *This);
    HRESULT (STDMETHODCALLTYPE *GetWindow)(_In_ IListView2 *This, _Out_ HWND* WindowHandle);
    HRESULT (STDMETHODCALLTYPE *ContextSensitiveHelp)(_In_ IListView2 *This, _In_ BOOL EnterMode);
    HRESULT (STDMETHODCALLTYPE *GetImageList)(_In_ IListView2 *This, _In_ LONG ImageListType, _Out_ HIMAGELIST* ImageList);
    HRESULT (STDMETHODCALLTYPE *SetImageList)(_In_ IListView2 *This, _In_ LONG ImageListType, _In_opt_ HIMAGELIST NewImageList, _Out_opt_ HIMAGELIST* OldImageList);
    HRESULT (STDMETHODCALLTYPE *GetBackgroundColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetBackgroundColor)(_In_ IListView2 *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetTextColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetTextColor)(_In_ IListView2 *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetTextBackgroundColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetTextBackgroundColor)(_In_ IListView2 *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetHotLightColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetHotLightColor)(_In_ IListView2 *This, _In_ COLORREF Color);
    HRESULT (STDMETHODCALLTYPE *GetItemCount)(_In_ IListView2 *This, _Out_ PLONG ItemCount);
    HRESULT (STDMETHODCALLTYPE *SetItemCount)(_In_ IListView2 *This, _In_ LONG ItemCount, _In_ LV_LISTVIEW_SETITEMCOUNT_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetItem)(_In_ IListView2 *This, _Inout_ LVITEMW* Item);
    HRESULT (STDMETHODCALLTYPE *SetItem)(_In_ IListView2 *This, _In_ LVITEMW* const Item);
    HRESULT (STDMETHODCALLTYPE *GetItemState)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _Out_ LV_LISTVIEW_ITEM_STATE_FLAGS* State);
    HRESULT (STDMETHODCALLTYPE *SetItemState)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_ LONG GroupIndex, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS Mask, _In_ LV_LISTVIEW_ITEM_STATE_FLAGS State);
    HRESULT (STDMETHODCALLTYPE *GetItemText)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize);
    HRESULT (STDMETHODCALLTYPE *SetItemText)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_ LONG SubItemIndex, _In_ PCWSTR Text);
    HRESULT (STDMETHODCALLTYPE *GetBackgroundImage)(_In_ IListView2 *This, _Inout_ LVBKIMAGEW* pBkImage);
    HRESULT (STDMETHODCALLTYPE *SetBackgroundImage)(_In_ IListView2 *This, _In_ LVBKIMAGEW* const BkImage);
    HRESULT (STDMETHODCALLTYPE *GetFocusedColumn)(_In_ IListView2 *This, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *SetSelectionFlags)(_In_ IListView2 *This, _In_ LV_LISTVIEW_SELECTION_FLAGS Mask, _In_ LV_LISTVIEW_SELECTION_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *GetSelectedColumn)(_In_ IListView2 *This, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *SetSelectedColumn)(_In_ IListView2 *This, _In_ LONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *GetView)(_In_ IListView2 *This, _Out_ PULONG View);
    HRESULT (STDMETHODCALLTYPE *SetView)(_In_ IListView2 *This, _In_ ULONG View);
    HRESULT (STDMETHODCALLTYPE *InsertItem)(_In_ IListView2 *This, _In_ LVITEMW* const Item, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteItem)(_In_ IListView2 *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteAllItems)(_In_ IListView2 *This);
    HRESULT (STDMETHODCALLTYPE *UpdateItem)(_In_ IListView2 *This, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetItemRect)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle);
    HRESULT (STDMETHODCALLTYPE *GetSubItemRect)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex, _In_ LONG RectangleType, _Out_ PRECT Rectangle);
    HRESULT (STDMETHODCALLTYPE *HitTestSubItem)(_In_ IListView2 *This, _Inout_ LVHITTESTINFO* HitTestData);
    HRESULT (STDMETHODCALLTYPE *GetIncrSearchString)(_In_ IListView2 *This, _Out_writes_(BufferSize) PWSTR Buffer, _In_ LONG BufferSize, _Out_ PLONG CopiedChars);
    HRESULT (STDMETHODCALLTYPE *GetItemSpacing)(_In_ IListView2 *This, _In_ BOOL SmallIconView, _Out_ PLONG HorizontalSpacing, _Out_ PLONG VerticalSpacing);
    HRESULT (STDMETHODCALLTYPE *SetIconSpacing)(_In_ IListView2 *This, _In_ LONG HorizontalSpacing, _In_ LONG VerticalSpacing, _Out_opt_ PLONG OldHorizontalSpacing, _Out_opt_ PLONG OldVerticalSpacing);
    HRESULT (STDMETHODCALLTYPE *GetNextItem)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ ULONG Flags, _Out_ LVITEMINDEX* NextItemIndex);
    HRESULT (STDMETHODCALLTYPE *FindItem)(_In_ IListView2 *This, _In_ LVITEMINDEX StartItemIndex, _In_ LVFINDINFOW const* FindInfo, _Out_ LVITEMINDEX* FoundItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetSelectionMark)(_In_ IListView2 *This, _Out_ LVITEMINDEX* SelectionMark);
    HRESULT (STDMETHODCALLTYPE *SetSelectionMark)(_In_ IListView2 *This, _In_ LVITEMINDEX NewSelectionMark, _Out_opt_ LVITEMINDEX* OldSelectionMark);
    HRESULT (STDMETHODCALLTYPE *GetItemPosition)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _Out_ POINT* Position);
    HRESULT (STDMETHODCALLTYPE *SetItemPosition)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_ POINT const* Position);
    HRESULT (STDMETHODCALLTYPE *ScrollView)(_In_ IListView2 *This, _In_ LONG HorizontalScrollDistance, _In_ LONG VerticalScrollDistance);
    HRESULT (STDMETHODCALLTYPE *EnsureItemVisible)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ BOOL PartialOk);
    HRESULT (STDMETHODCALLTYPE *EnsureSubItemVisible)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *EditSubItem)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_ LONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *RedrawItems)(_In_ IListView2 *This, _In_ LONG FirstItemIndex, _In_ LONG LastItemIndex);
    HRESULT (STDMETHODCALLTYPE *ArrangeItems)(_In_ IListView2 *This, _In_ LONG Mode);
    HRESULT (STDMETHODCALLTYPE *RecomputeItems)(_In_ IListView2 *This, _In_ LONG Mode);
    HRESULT (STDMETHODCALLTYPE *GetEditControl)(_In_ IListView2 *This, _Out_ HWND* EditWindowHandle);
    HRESULT (STDMETHODCALLTYPE *EditLabel)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _In_opt_ PCWSTR InitialEditText, _Out_ HWND* EditWindowHandle);
    HRESULT (STDMETHODCALLTYPE *EditGroupLabel)(_In_ IListView2 *This, _In_ LONG GroupIndex);
    HRESULT (STDMETHODCALLTYPE *CancelEditLabel)(_In_ IListView2 *This);
    HRESULT (STDMETHODCALLTYPE *GetEditItem)(_In_ IListView2 *This, _Out_ LVITEMINDEX* ItemIndex, _Out_ PLONG SubItemIndex);
    HRESULT (STDMETHODCALLTYPE *HitTest)(_In_ IListView2 *This, _Inout_ LVHITTESTINFO* HitTestData);
    HRESULT (STDMETHODCALLTYPE *GetStringWidth)(_In_ IListView2 *This, _In_ PCWSTR String, _Out_ PLONG Width);
    HRESULT (STDMETHODCALLTYPE *GetColumn)(_In_ IListView2 *This, _In_ LONG ColumnIndex, _Inout_ LVCOLUMNW* Column);
    HRESULT (STDMETHODCALLTYPE *SetColumn)(_In_ IListView2 *This, _In_ LONG ColumnIndex, _In_ LVCOLUMNW* const Column);
    HRESULT (STDMETHODCALLTYPE *GetColumnOrderArray)(_In_ IListView2 *This, _In_ LONG NumberOfColumns, _Out_writes_(NumberOfColumns) PLONG Columns);
    HRESULT (STDMETHODCALLTYPE *SetColumnOrderArray)(_In_ IListView2 *This, _In_ LONG NumberOfColumns, _In_reads_(NumberOfColumns) const LONG* Columns);
    HRESULT (STDMETHODCALLTYPE *GetHeaderControl)(_In_ IListView2 *This, _Out_ HWND* HeaderWindowHandle);
    HRESULT (STDMETHODCALLTYPE *InsertColumn)(_In_ IListView2 *This, _In_ LONG InsertAt, _In_ LVCOLUMNW* const Column, _Out_ PLONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *DeleteColumn)(_In_ IListView2 *This, _In_ LONG ColumnIndex);
    HRESULT (STDMETHODCALLTYPE *CreateDragImage)(_In_ IListView2 *This, _In_ LONG ItemIndex, _In_opt_ POINT const* UpperLeft, _Out_ HIMAGELIST* ImageList);
    HRESULT (STDMETHODCALLTYPE *GetViewRect)(_In_ IListView2 *This, _Out_ RECT* Rectangle);
    HRESULT (STDMETHODCALLTYPE *GetClientRect)(_In_ IListView2 *This, _In_ BOOL UseViewRect, _Out_ RECT* ClientRectangle);
    HRESULT (STDMETHODCALLTYPE *GetColumnWidth)(_In_ IListView2 *This, _In_ LONG ColumnIndex, _Out_ PLONG Width);
    HRESULT (STDMETHODCALLTYPE *SetColumnWidth)(_In_ IListView2 *This, _In_ LONG ColumnIndex, _In_ LONG Width);
    HRESULT (STDMETHODCALLTYPE *GetCallbackMask)(_In_ IListView2 *This, _Out_ PULONG Mask);
    HRESULT (STDMETHODCALLTYPE *SetCallbackMask)(_In_ IListView2 *This, _In_ ULONG Mask);
    HRESULT (STDMETHODCALLTYPE *GetTopIndex)(_In_ IListView2 *This, _Out_ PLONG TopIndex);
    HRESULT (STDMETHODCALLTYPE *GetCountPerPage)(_In_ IListView2 *This, _Out_ PLONG CountPerPage);
    HRESULT (STDMETHODCALLTYPE *GetOrigin)(_In_ IListView2 *This, _Out_ POINT* Origin);
    HRESULT (STDMETHODCALLTYPE *GetSelectedCount)(_In_ IListView2 *This, _Out_ PLONG SelectedCount);
    HRESULT (STDMETHODCALLTYPE *SortItems)(_In_ IListView2 *This, _In_ BOOL SortingByIndex, _In_ LPARAM lParam, _In_ PFNLVCOMPARE ComparisonFunction);
    HRESULT (STDMETHODCALLTYPE *GetExtendedStyle)(_In_ IListView2 *This, _Out_ PULONG Style);
    HRESULT (STDMETHODCALLTYPE *SetExtendedStyle)(_In_ IListView2 *This, _In_ ULONG Mask, _In_ ULONG Style, _Out_opt_ PULONG OldStyle);
    HRESULT (STDMETHODCALLTYPE *GetHoverTime)(_In_ IListView2 *This, _Out_ PULONG Time);
    HRESULT (STDMETHODCALLTYPE *SetHoverTime)(_In_ IListView2 *This, _In_ ULONG Time, _Out_opt_ PULONG OldSetting);
    HRESULT (STDMETHODCALLTYPE *GetToolTip)(_In_ IListView2 *This, _Out_ HWND* ToolTipWindowHandle);
    HRESULT (STDMETHODCALLTYPE *SetToolTip)(_In_ IListView2 *This, _In_ HWND ToolTipWindowHandle, _Out_opt_ HWND* OldToolTipWindowHandle);
    HRESULT (STDMETHODCALLTYPE *GetHotItem)(_In_ IListView2 *This, _Out_ LVITEMINDEX* HotItem);
    HRESULT (STDMETHODCALLTYPE *SetHotItem)(_In_ IListView2 *This, _In_ LVITEMINDEX NewHotItem, _Out_opt_ LVITEMINDEX* OldHotItem);
    HRESULT (STDMETHODCALLTYPE *GetHotCursor)(_In_ IListView2 *This, _Out_ HCURSOR* Cursor);
    HRESULT (STDMETHODCALLTYPE *SetHotCursor)(_In_ IListView2 *This, _In_ HCURSOR Cursor, _Out_opt_ HCURSOR* OldCursor);
    HRESULT (STDMETHODCALLTYPE *ApproximateViewRect)(_In_ IListView2 *This, _In_ LONG ItemCount, _Inout_ PLONG Width, _Inout_ PLONG Height);
    HRESULT (STDMETHODCALLTYPE *SetRangeObject)(_In_ IListView2 *This, _In_ LONG RangeObjectType, _In_opt_ ILVRange* RangeObject);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreas)(_In_ IListView2 *This, _In_ LONG NumberOfWorkAreas, _Out_writes_(NumberOfWorkAreas) PRECT WorkAreas);
    HRESULT (STDMETHODCALLTYPE *SetWorkAreas)(_In_ IListView2 *This, _In_ LONG NumberOfWorkAreas, _In_reads_(NumberOfWorkAreas) RECT const* WorkAreas);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreaCount)(_In_ IListView2 *This, _Out_ PLONG NumberOfWorkAreas);
    HRESULT (STDMETHODCALLTYPE *ResetEmptyText)(_In_ IListView2 *This);
    HRESULT (STDMETHODCALLTYPE *EnableGroupView)(_In_ IListView2 *This, _In_ BOOL Enable);
    HRESULT (STDMETHODCALLTYPE *IsGroupViewEnabled)(_In_ IListView2 *This, _Out_ PBOOL IsEnabled);
    HRESULT (STDMETHODCALLTYPE *SortGroups)(_In_ IListView2 *This, _In_ PFNLVGROUPCOMPARE pComparisonFunction, _In_opt_ PVOID lParam);
    HRESULT (STDMETHODCALLTYPE *GetGroupInfo)(_In_ IListView2 *This, _In_ BOOL GetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _Inout_ LVGROUP* Group);
    HRESULT (STDMETHODCALLTYPE *SetGroupInfo)(_In_ IListView2 *This, _In_ BOOL SetGroupInfoByIndex, _In_ LONG GroupIDOrIndex, _In_ LVGROUP* const Group);
    HRESULT (STDMETHODCALLTYPE *GetGroupRect)(_In_ IListView2 *This, _In_ BOOL GetGroupRectByIndex, _In_ LONG GroupIDOrIndex, _In_ LONG RectangleType, _Out_ PRECT pRectangle);
    HRESULT (STDMETHODCALLTYPE *GetGroupState)(_In_ IListView2 *This, _In_ LONG GroupID, _In_ ULONG Mask, _Out_ PULONG State);
    HRESULT (STDMETHODCALLTYPE *HasGroup)(_In_ IListView2 *This, _In_ LONG GroupID, _Out_ PBOOL HasGroup);
    HRESULT (STDMETHODCALLTYPE *InsertGroup)(_In_ IListView2 *This, _In_ LONG InsertAt, _In_ LVGROUP* const Group, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *RemoveGroup)(_In_ IListView2 *This, _In_ LONG GroupID);
    HRESULT (STDMETHODCALLTYPE *InsertGroupSorted)(_In_ IListView2 *This, _In_ LVINSERTGROUPSORTED const* Group, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *GetGroupMetrics)(_In_ IListView2 *This, _Inout_ LVGROUPMETRICS* Metrics);
    HRESULT (STDMETHODCALLTYPE *SetGroupMetrics)(_In_ IListView2 *This, _In_ LVGROUPMETRICS* const Metrics);
    HRESULT (STDMETHODCALLTYPE *RemoveAllGroups)(_In_ IListView2 *This);
    HRESULT (STDMETHODCALLTYPE *GetFocusedGroup)(_In_ IListView2 *This, _Out_ PLONG GroupID);
    HRESULT (STDMETHODCALLTYPE *GetGroupCount)(_In_ IListView2 *This, _Out_ PLONG Count);
    HRESULT (STDMETHODCALLTYPE *SetOwnerDataCallback)(_In_ IListView2 *This, _In_opt_ IOwnerDataCallback* Callback);
    HRESULT (STDMETHODCALLTYPE *GetTileViewInfo)(_In_ IListView2 *This, _Inout_ LVTILEVIEWINFO* Info);
    HRESULT (STDMETHODCALLTYPE *SetTileViewInfo)(_In_ IListView2 *This, _In_ LVTILEVIEWINFO* const Info);
    HRESULT (STDMETHODCALLTYPE *GetTileInfo)(_In_ IListView2 *This, _Inout_ LVTILEINFO* TileInfo);
    HRESULT (STDMETHODCALLTYPE *SetTileInfo)(_In_ IListView2 *This, _In_ LVTILEINFO* const TileInfo);
    HRESULT (STDMETHODCALLTYPE *GetInsertMark)(_In_ IListView2 *This, _Out_ LVINSERTMARK* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *SetInsertMark)(_In_ IListView2 *This, _In_ LVINSERTMARK const* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *GetInsertMarkRect)(_In_ IListView2 *This, _Out_ LPRECT pInsertMarkRectangle);
    HRESULT (STDMETHODCALLTYPE *GetInsertMarkColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetInsertMarkColor)(_In_ IListView2 *This, _In_ COLORREF Color, _Out_opt_ COLORREF* OldColor);
    HRESULT (STDMETHODCALLTYPE *HitTestInsertMark)(_In_ IListView2 *This, _In_ POINT const* Point, _Out_ LVINSERTMARK* InsertMarkDetails);
    HRESULT (STDMETHODCALLTYPE *SetInfoTip)(_In_ IListView2 *This, _In_ LVSETINFOTIP* const InfoTip);
    HRESULT (STDMETHODCALLTYPE *GetOutlineColor)(_In_ IListView2 *This, _Out_ COLORREF* Color);
    HRESULT (STDMETHODCALLTYPE *SetOutlineColor)(_In_ IListView2 *This, _In_ COLORREF Color, _Out_opt_ COLORREF* OldColor);
    HRESULT (STDMETHODCALLTYPE *GetFrozenItem)(_In_ IListView2 *This, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *SetFrozenItem)(_In_ IListView2 *This, _In_ BOOL Freeze, _In_ LONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *GetFrozenSlot)(_In_ IListView2 *This, _Out_ RECT* Rect);
    HRESULT (STDMETHODCALLTYPE *SetFrozenSlot)(_In_ IListView2 *This, _In_ BOOL Freeze, _In_opt_ POINT const* Point);
    HRESULT (STDMETHODCALLTYPE *GetViewMargin)(_In_ IListView2 *This, _Out_ RECT* Margin);
    HRESULT (STDMETHODCALLTYPE *SetViewMargin)(_In_ IListView2 *This, _In_ RECT const* Margin);
    HRESULT (STDMETHODCALLTYPE *SetKeyboardSelected)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex);
    HRESULT (STDMETHODCALLTYPE *MapIndexToId)(_In_ IListView2 *This, _In_ LONG ItemIndex, _Out_ PLONG ItemID);
    HRESULT (STDMETHODCALLTYPE *MapIdToIndex)(_In_ IListView2 *This, _In_ LONG ItemID, _Out_ PLONG ItemIndex);
    HRESULT (STDMETHODCALLTYPE *IsItemVisible)(_In_ IListView2 *This, _In_ LVITEMINDEX ItemIndex, _Out_ BOOL* Visible);
    HRESULT (STDMETHODCALLTYPE *EnableAlphaShadow)(_In_ IListView2 *This, _In_ BOOL Enable);
    HRESULT (STDMETHODCALLTYPE *GetGroupSubsetCount)(_In_ IListView2 *This, _Out_ PLONG NumberOfRowsDisplayed);
    HRESULT (STDMETHODCALLTYPE *SetGroupSubsetCount)(_In_ IListView2 *This, _In_ LONG NumberOfRowsToDisplay);
    HRESULT (STDMETHODCALLTYPE *GetVisibleSlotCount)(_In_ IListView2 *This, _Out_ PLONG Count);
    HRESULT (STDMETHODCALLTYPE *GetColumnMargin)(_In_ IListView2 *This, _Out_ RECT* Margin);
    HRESULT (STDMETHODCALLTYPE *SetSubItemCallback)(_In_ IListView2 *This, _In_opt_ ISubItemCallback* Callback);
    HRESULT (STDMETHODCALLTYPE *GetVisibleItemRange)(_In_ IListView2 *This, _Out_ LVITEMINDEX* FirstItem, _Out_ LVITEMINDEX* LastItem);
    HRESULT (STDMETHODCALLTYPE *SetTypeAheadFlags)(_In_ IListView2 *This, _In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Mask, _In_ LV_LISTVIEW_TYPEAHEAD_FLAGS Flags);
    HRESULT (STDMETHODCALLTYPE *SetWorkAreasWithDpi)(_In_ IListView2 *This, _In_ LONG NumberOfWorkAreas, _In_reads_(NumberOfWorkAreas) LVWORKAREAWITHDPI const* WorkAreasWithDpi);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreasWithDpi)(_In_ IListView2 *This, _In_ LONG NumberOfWorkAreas, _Out_writes_(NumberOfWorkAreas) LVWORKAREAWITHDPI* WorkAreasWithDpi);
    HRESULT (STDMETHODCALLTYPE *SetWorkAreaImageList)(_In_ IListView2 *This, _In_ LONG WorkAreaIndex, _In_ LONG ImageListType, _In_opt_ HIMAGELIST ImageListHandle, _Out_opt_ HIMAGELIST* OldImageListHandle);
    HRESULT (STDMETHODCALLTYPE *GetWorkAreaImageList)(_In_ IListView2 *This, _In_ LONG WorkAreaIndex, _In_ LONG ImageListType, _Out_ HIMAGELIST* ImageListHandle);
    HRESULT (STDMETHODCALLTYPE *EnableIconBullying)(_In_ IListView2 *This, _In_ LV_LISTVIEW_ICON_BULLYING_MODE Mode);
    HRESULT (STDMETHODCALLTYPE *EnableQuirks)(_In_ IListView2 *This, _In_ LV_LISTVIEW_QUIRKS_FLAGS Flags);

    END_INTERFACE
} IListView2Vtbl;

interface IListView2
{
    CONST_VTBL struct IListView2Vtbl *lpVtbl;
};


#ifdef COBJMACROS

#define IListView2_QueryInterface(This,riid,ppvObject) \
    ((This)->lpVtbl->QueryInterface(This,riid,ppvObject))
#define IListView2_AddRef(This) \
    ((This)->lpVtbl->AddRef(This))
#define IListView2_Release(This) \
    ((This)->lpVtbl->Release(This))
#define IListView2_GetWindow(This, WindowHandle) \
    ((This)->lpVtbl->GetWindow(This, WindowHandle))
#define IListView2_ContextSensitiveHelp(This, EnterMode) \
    ((This)->lpVtbl->ContextSensitiveHelp(This, EnterMode))
#define IListView2_GetImageList(This, ImageListType, ImageList) \
    ((This)->lpVtbl->GetImageList(This, ImageListType, ImageList))
#define IListView2_SetImageList(This, ImageListType, NewImageList, OldImageList) \
    ((This)->lpVtbl->SetImageList(This, ImageListType, NewImageList, OldImageList))
#define IListView2_GetBackgroundColor(This, Color) \
    ((This)->lpVtbl->GetBackgroundColor(This, Color))
#define IListView2_SetBackgroundColor(This, Color) \
    ((This)->lpVtbl->SetBackgroundColor(This, Color))
#define IListView2_GetTextColor(This, Color) \
    ((This)->lpVtbl->GetTextColor(This, Color))
#define IListView2_SetTextColor(This, Color) \
    ((This)->lpVtbl->SetTextColor(This, Color))
#define IListView2_GetTextBackgroundColor(This, Color) \
    ((This)->lpVtbl->GetTextBackgroundColor(This, Color))
#define IListView2_SetTextBackgroundColor(This, Color) \
    ((This)->lpVtbl->SetTextBackgroundColor(This, Color))
#define IListView2_GetHotLightColor(This, Color) \
    ((This)->lpVtbl->GetHotLightColor(This, Color))
#define IListView2_SetHotLightColor(This, Color) \
    ((This)->lpVtbl->SetHotLightColor(This, Color))
#define IListView2_GetItemCount(This, ItemCount) \
    ((This)->lpVtbl->GetItemCount(This, ItemCount))
#define IListView2_SetItemCount(This, ItemCount, Flags) \
    ((This)->lpVtbl->SetItemCount(This, ItemCount, Flags))
#define IListView2_GetItem(This, Item) \
    ((This)->lpVtbl->GetItem(This, Item))
#define IListView2_SetItem(This, Item) \
    ((This)->lpVtbl->SetItem(This, Item))
#define IListView2_GetItemState(This, ItemIndex, GroupIndex, Mask, State) \
    ((This)->lpVtbl->GetItemState(This, ItemIndex, GroupIndex, Mask, State))
#define IListView2_SetItemState(This, ItemIndex, GroupIndex, Mask, State) \
    ((This)->lpVtbl->SetItemState(This, ItemIndex, GroupIndex, Mask, State))
#define IListView2_GetItemText(This, ItemIndex, SubItemIndex, Buffer, BufferSize) \
    ((This)->lpVtbl->GetItemText(This, ItemIndex, SubItemIndex, Buffer, BufferSize))
#define IListView2_SetItemText(This, ItemIndex, SubItemIndex, Text) \
    ((This)->lpVtbl->SetItemText(This, ItemIndex, SubItemIndex, Text))
#define IListView2_GetBackgroundImage(This, BkImage) \
    ((This)->lpVtbl->GetBackgroundImage(This, BkImage))
#define IListView2_SetBackgroundImage(This, BkImage) \
    ((This)->lpVtbl->SetBackgroundImage(This, BkImage))
#define IListView2_GetFocusedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->GetFocusedColumn(This, ColumnIndex))
#define IListView2_SetSelectionFlags(This, Mask, flags) \
    ((This)->lpVtbl->SetSelectionFlags(This, Mask, flags))
#define IListView2_GetSelectedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->GetSelectedColumn(This, ColumnIndex))
#define IListView2_SetSelectedColumn(This, ColumnIndex) \
    ((This)->lpVtbl->SetSelectedColumn(This, ColumnIndex))
#define IListView2_GetView(This, View) \
    ((This)->lpVtbl->GetView(This, View))
#define IListView2_SetView(This, View) \
    ((This)->lpVtbl->SetView(This, View))
#define IListView2_InsertItem(This,Item, ItemIndex) \
    ((This)->lpVtbl->InsertItem(This, Item, ItemIndex))
#define IListView2_DeleteItem(This, ItemIndex) \
    ((This)->lpVtbl->DeleteItem(This, ItemIndex))
#define IListView2_DeleteAllItems(This) \
    ((This)->lpVtbl->DeleteAllItems(This))
#define IListView2_UpdateItem(This, ItemIndex) \
    ((This)->lpVtbl->UpdateItem(This, ItemIndex))
#define IListView2_GetItemRect(This, ItemIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetItemRect(This, ItemIndex, rectangleType, Rectangle))
#define IListView2_GetSubItemRect(This, ItemIndex, SubItemIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetSubItemRect(This, ItemIndex, SubItemIndex, rectangleType, Rectangle))
#define IListView2_HitTestSubItem(This, HitTestData) \
    ((This)->lpVtbl->HitTestSubItem(This, HitTestData))
#define IListView2_GetIncrSearchString(This, Buffer, bufferSize, CopiedChars) \
    ((This)->lpVtbl->GetIncrSearchString(This, Buffer, bufferSize, CopiedChars))
#define IListView2_GetItemSpacing(This, smallIconView, HorizontalSpacing, VerticalSpacing) \
    ((This)->lpVtbl->GetItemSpacing(This, smallIconView, HorizontalSpacing, VerticalSpacing))
#define IListView2_SetIconSpacing(This, horizontalSpacing, verticalSpacing, HorizontalSpacing, VerticalSpacing) \
    ((This)->lpVtbl->SetIconSpacing(This, horizontalSpacing, verticalSpacing, HorizontalSpacing, VerticalSpacing))
#define IListView2_GetNextItem(This, ItemIndex, flags, NextItemIndex) \
    ((This)->lpVtbl->GetNextItem(This, ItemIndex, flags, NextItemIndex))
#define IListView2_FindItem(This, startItemIndex, FindInfo, FoundItemIndex) \
    ((This)->lpVtbl->FindItem(This, startItemIndex, FindInfo, FoundItemIndex))
#define IListView2_GetSelectionMark(This, SelectionMark) \
    ((This)->lpVtbl->GetSelectionMark(This, SelectionMark))
#define IListView2_SetSelectionMark(This, newSelectionMark, OldSelectionMark) \
    ((This)->lpVtbl->SetSelectionMark(This, newSelectionMark, OldSelectionMark))
#define IListView2_GetItemPosition(This, ItemIndex, Position) \
    ((This)->lpVtbl->GetItemPosition(This, ItemIndex, Position))
#define IListView2_SetItemPosition(This, ItemIndex, Position) \
    ((This)->lpVtbl->SetItemPosition(This, ItemIndex, Position))
#define IListView2_ScrollView(This, HorizontalScrollDistance, VerticalScrollDistance) \
    ((This)->lpVtbl->ScrollView(This, HorizontalScrollDistance, VerticalScrollDistance))
#define IListView2_EnsureItemVisible(This, ItemIndex, PartialOk) \
    ((This)->lpVtbl->EnsureItemVisible(This, ItemIndex, PartialOk))
#define IListView2_EnsureSubItemVisible(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->EnsureSubItemVisible(This, ItemIndex, SubItemIndex))
#define IListView2_EditSubItem(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->EditSubItem(This, ItemIndex, SubItemIndex))
#define IListView2_RedrawItems(This, FirstItemIndex, LastItemIndex) \
    ((This)->lpVtbl->RedrawItems(This, FirstItemIndex, LastItemIndex))
#define IListView2_ArrangeItems(This, mode) \
    ((This)->lpVtbl->ArrangeItems(This, mode))
#define IListView2_RecomputeItems(This, Mode) \
    ((This)->lpVtbl->RecomputeItems(This, Mode))
#define IListView2_GetEditControl(This, EditWindowHandle) \
    ((This)->lpVtbl->GetEditControl(This, EditWindowHandle))
#define IListView2_EditLabel(This, ItemIndex, initialEditText, EditWindowHandle) \
    ((This)->lpVtbl->EditLabel(This, ItemIndex, initialEditText, EditWindowHandle))
#define IListView2_EditGroupLabel(This, groupIndex) \
    ((This)->lpVtbl->EditGroupLabel(This, groupIndex))
#define IListView2_CancelEditLabel(This) \
    ((This)->lpVtbl->CancelEditLabel(This))
#define IListView2_GetEditItem(This, ItemIndex, SubItemIndex) \
    ((This)->lpVtbl->GetEditItem(This, ItemIndex, SubItemIndex))
#define IListView2_HitTest(This, HitTestData) \
    ((This)->lpVtbl->HitTest(This, HitTestData))
#define IListView2_GetStringWidth(This, String, Width) \
    ((This)->lpVtbl->GetStringWidth(This, String, Width))
#define IListView2_GetColumn(This, columnIndex, Column) \
    ((This)->lpVtbl->GetColumn(This, columnIndex, Column))
#define IListView2_SetColumn(This, columnIndex, Column) \
    ((This)->lpVtbl->SetColumn(This, columnIndex, Column))
#define IListView2_GetColumnOrderArray(This, numberOfColumns, Columns) \
    ((This)->lpVtbl->GetColumnOrderArray(This, numberOfColumns, Columns))
#define IListView2_SetColumnOrderArray(This, numberOfColumns, Columns) \
    ((This)->lpVtbl->SetColumnOrderArray(This, numberOfColumns, Columns))
#define IListView2_GetHeaderControl(This, HeaderWindowHandle) \
    ((This)->lpVtbl->GetHeaderControl(This, HeaderWindowHandle))
#define IListView2_InsertColumn(This, insertAt, Column, ColumnIndex) \
    ((This)->lpVtbl->InsertColumn(This, insertAt, Column, ColumnIndex))
#define IListView2_DeleteColumn(This, columnIndex) \
    ((This)->lpVtbl->DeleteColumn(This, columnIndex))
#define IListView2_CreateDragImage(This, ItemIndex, UpperLeft, HImageList) \
    ((This)->lpVtbl->CreateDragImage(This, ItemIndex, UpperLeft, HImageList))
#define IListView2_GetViewRect(This, Rectangle) \
    ((This)->lpVtbl->GetViewRect(This, Rectangle))
#define IListView2_GetClientRect(This, UseViewRect, ClientRectangle) \
    ((This)->lpVtbl->GetClientRect(This, UseViewRect, ClientRectangle))
#define IListView2_GetColumnWidth(This, columnIndex, Width) \
    ((This)->lpVtbl->GetColumnWidth(This, columnIndex, Width))
#define IListView2_SetColumnWidth(This, columnIndex, width) \
    ((This)->lpVtbl->SetColumnWidth(This, columnIndex, width))
#define IListView2_GetCallbackMask(This, Mask) \
    ((This)->lpVtbl->GetCallbackMask(This, Mask))
#define IListView2_SetCallbackMask(This, mask) \
    ((This)->lpVtbl->SetCallbackMask(This, mask))
#define IListView2_GetTopIndex(This, TopIndex) \
    ((This)->lpVtbl->GetTopIndex(This, TopIndex))
#define IListView2_GetCountPerPage(This, CountPerPage) \
    ((This)->lpVtbl->GetCountPerPage(This, CountPerPage))
#define IListView2_GetOrigin(This, Origin) \
    ((This)->lpVtbl->GetOrigin(This, Origin))
#define IListView2_GetSelectedCount(This, SelectedCount) \
    ((This)->lpVtbl->GetSelectedCount(This, SelectedCount))
#define IListView2_SortItems(This, SortingByIndex, lParam, ComparisonFunction) \
    ((This)->lpVtbl->SortItems(This, SortingByIndex, lParam, ComparisonFunction))
#define IListView2_GetExtendedStyle(This, Style) \
    ((This)->lpVtbl->GetExtendedStyle(This, Style))
#define IListView2_SetExtendedStyle(This, mask, style, OldStyle) \
    ((This)->lpVtbl->SetExtendedStyle(This, mask, style, OldStyle))
#define IListView2_GetHoverTime(This, Time) \
    ((This)->lpVtbl->GetHoverTime(This, Time))
#define IListView2_SetHoverTime(This, time, OldSetting) \
    ((This)->lpVtbl->SetHoverTime(This, time, OldSetting))
#define IListView2_GetToolTip(This, ToolTipWindowHandle) \
    ((This)->lpVtbl->GetToolTip(This, ToolTipWindowHandle))
#define IListView2_SetToolTip(This, ToolTipWindowHandle, OldToolTipWindowHandle) \
    ((This)->lpVtbl->SetToolTip(This, ToolTipWindowHandle, OldToolTipWindowHandle))
#define IListView2_GetHotItem(This, HotItem) \
    ((This)->lpVtbl->GetHotItem(This, HotItem))
#define IListView2_SetHotItem(This, newHotItem, OldHotItem) \
    ((This)->lpVtbl->SetHotItem(This, newHotItem, OldHotItem))
#define IListView2_GetHotCursor(This, HCursor) \
    ((This)->lpVtbl->GetHotCursor(This, HCursor))
#define IListView2_SetHotCursor(This, hCursor, HOldCursor) \
    ((This)->lpVtbl->SetHotCursor(This, hCursor, HOldCursor))
#define IListView2_ApproximateViewRect(This, itemCount, Width, Height) \
    ((This)->lpVtbl->ApproximateViewRect(This, itemCount, Width, Height))
#define IListView2_SetRangeObject(This, RangeObjectType, RangeObject) \
    ((This)->lpVtbl->SetRangeObject(This, RangeObjectType, RangeObject))
#define IListView2_GetWorkAreas(This, numberOfWorkAreas, WorkAreas) \
    ((This)->lpVtbl->GetWorkAreas(This, numberOfWorkAreas, WorkAreas))
#define IListView2_SetWorkAreas(This, numberOfWorkAreas, WorkAreas) \
    ((This)->lpVtbl->SetWorkAreas(This, numberOfWorkAreas, WorkAreas))
#define IListView2_GetWorkAreaCount(This, NumberOfWorkAreas) \
    ((This)->lpVtbl->GetWorkAreaCount(This, NumberOfWorkAreas))
#define IListView2_ResetEmptyText(This) \
    ((This)->lpVtbl->ResetEmptyText(This))
#define IListView2_EnableGroupView(This, enable) \
    ((This)->lpVtbl->EnableGroupView(This, enable))
#define IListView2_IsGroupViewEnabled(This, IsEnabled) \
    ((This)->lpVtbl->IsGroupViewEnabled(This, IsEnabled))
#define IListView2_SortGroups(This, ComparisonFunction, lParam) \
    ((This)->lpVtbl->SortGroups(This, ComparisonFunction, lParam))
#define IListView2_GetGroupInfo(This, GetGroupInfoByIndex, GroupIDOrIndex, Group) \
    ((This)->lpVtbl->GetGroupInfo(This, GetGroupInfoByIndex, GroupIDOrIndex, Group))
#define IListView2_SetGroupInfo(This, SetGroupInfoByIndex, GroupIDOrIndex, Group) \
    ((This)->lpVtbl->SetGroupInfo(This, SetGroupInfoByIndex, GroupIDOrIndex, Group))
#define IListView2_GetGroupRect(This, GetGroupRectByIndex, GroupIDOrIndex, rectangleType, Rectangle) \
    ((This)->lpVtbl->GetGroupRect(This, GetGroupRectByIndex, GroupIDOrIndex, rectangleType, Rectangle))
#define IListView2_GetGroupState(This, groupID, mask, State) \
    ((This)->lpVtbl->GetGroupState(This, groupID, mask, State))
#define IListView2_HasGroup(This, groupID, HasGroup) \
    ((This)->lpVtbl->HasGroup(This, groupID, HasGroup))
#define IListView2_InsertGroup(This, insertAt, Group, GroupID) \
    ((This)->lpVtbl->InsertGroup(This, insertAt, Group, GroupID))
#define IListView2_RemoveGroup(This, groupID) \
    ((This)->lpVtbl->RemoveGroup(This, groupID))
#define IListView2_InsertGroupSorted(This, Group, GroupID) \
    ((This)->lpVtbl->InsertGroupSorted(This, Group, GroupID))
#define IListView2_GetGroupMetrics(This, Metrics) \
    ((This)->lpVtbl->GetGroupMetrics(This, Metrics))
#define IListView2_SetGroupMetrics(This, Metrics) \
    ((This)->lpVtbl->SetGroupMetrics(This, Metrics))
#define IListView2_RemoveAllGroups(This) \
    ((This)->lpVtbl->RemoveAllGroups(This))
#define IListView2_GetFocusedGroup(This, GroupID) \
    ((This)->lpVtbl->GetFocusedGroup(This, GroupID))
#define IListView2_GetGroupCount(This, Count) \
    ((This)->lpVtbl->GetGroupCount(This, Count))
#define IListView2_SetOwnerDataCallback(This, Callback) \
    ((This)->lpVtbl->SetOwnerDataCallback(This, Callback))
#define IListView2_GetTileViewInfo(This, Info) \
    ((This)->lpVtbl->GetTileViewInfo(This, Info))
#define IListView2_SetTileViewInfo(This, Info) \
    ((This)->lpVtbl->SetTileViewInfo(This, Info))
#define IListView2_GetTileInfo(This, TileInfo) \
    ((This)->lpVtbl->GetTileInfo(This, TileInfo))
#define IListView2_SetTileInfo(This, TileInfo) \
    ((This)->lpVtbl->SetTileInfo(This, TileInfo))
#define IListView2_GetInsertMark(This, InsertMarkDetails) \
    ((This)->lpVtbl->GetInsertMark(This, InsertMarkDetails))
#define IListView2_SetInsertMark(This, InsertMarkDetails) \
    ((This)->lpVtbl->SetInsertMark(This, InsertMarkDetails))
#define IListView2_GetInsertMarkRect(This, InsertMarkRectangle) \
    ((This)->lpVtbl->GetInsertMarkRect(This, InsertMarkRectangle))
#define IListView2_GetInsertMarkColor(This, Color) \
    ((This)->lpVtbl->GetInsertMarkColor(This, Color))
#define IListView2_SetInsertMarkColor(This, color, OldColor) \
    ((This)->lpVtbl->SetInsertMarkColor(This, color, OldColor))
#define IListView2_HitTestInsertMark(This, Point, InsertMarkDetails) \
    ((This)->lpVtbl->HitTestInsertMark(This, Point, InsertMarkDetails))
#define IListView2_SetInfoTip(This, InfoTip) \
    ((This)->lpVtbl->SetInfoTip(This, InfoTip))
#define IListView2_GetOutlineColor(This, Color) \
    ((This)->lpVtbl->GetOutlineColor(This, Color))
#define IListView2_SetOutlineColor(This, color, OldColor) \
    ((This)->lpVtbl->SetOutlineColor(This, color, OldColor))
#define IListView2_GetFrozenItem(This, ItemIndex) \
    ((This)->lpVtbl->GetFrozenItem(This, ItemIndex))
#define IListView2_SetFrozenItem(This, Freeze, ItemIndex) \
    ((This)->lpVtbl->SetFrozenItem(This, Freeze, ItemIndex))
#define IListView2_GetFrozenSlot(This, Rect) \
    ((This)->lpVtbl->GetFrozenSlot(This, Rect))
#define IListView2_SetFrozenSlot(This, Freeze, Point) \
    ((This)->lpVtbl->SetFrozenSlot(This, Freeze, Point))
#define IListView2_GetViewMargin(This, Margin) \
    ((This)->lpVtbl->GetViewMargin(This, Margin))
#define IListView2_SetViewMargin(This, Margin) \
    ((This)->lpVtbl->SetViewMargin(This, Margin))
#define IListView2_SetKeyboardSelected(This, ItemIndex) \
    ((This)->lpVtbl->SetKeyboardSelected(This, ItemIndex))
#define IListView2_MapIndexToId(This, ItemIndex, ItemID) \
    ((This)->lpVtbl->MapIndexToId(This, ItemIndex, ItemID))
#define IListView2_MapIdToIndex(This, itemID, ItemIndex) \
    ((This)->lpVtbl->MapIdToIndex(This, itemID, ItemIndex))
#define IListView2_IsItemVisible(This, ItemIndex, Visible) \
    ((This)->lpVtbl->IsItemVisible(This, ItemIndex, Visible))
#define IListView2_EnableAlphaShadow(This, enable) \
    ((This)->lpVtbl->EnableAlphaShadow(This, enable))
#define IListView2_GetGroupSubsetCount(This, NumberOfRowsDisplayed) \
    ((This)->lpVtbl->GetGroupSubsetCount(This, NumberOfRowsDisplayed))
#define IListView2_SetGroupSubsetCount(This, numberOfRowsToDisplay) \
    ((This)->lpVtbl->SetGroupSubsetCount(This, numberOfRowsToDisplay))
#define IListView2_GetVisibleSlotCount(This, Count) \
    ((This)->lpVtbl->GetVisibleSlotCount(This, Count))
#define IListView2_GetColumnMargin(This, Margin) \
    ((This)->lpVtbl->GetColumnMargin(This, Margin))
#define IListView2_SetSubItemCallback(This, Callback) \
    ((This)->lpVtbl->SetSubItemCallback(This, Callback))
#define IListView2_GetVisibleItemRange(This, FirstItem, LastItem) \
    ((This)->lpVtbl->GetVisibleItemRange(This, FirstItem, LastItem))
#define IListView2_SetTypeAheadFlags(This, mask, flags) \
    ((This)->lpVtbl->SetTypeAheadFlags(This, mask, flags))
#define IListView2_SetWorkAreasWithDpi(This, NumberOfWorkAreas, WorkAreasWithDpi) \
    ((This)->lpVtbl->SetWorkAreasWithDpi(This, NumberOfWorkAreas, WorkAreasWithDpi))
#define IListView2_GetWorkAreasWithDpi(This, NumberOfWorkAreas, WorkAreasWithDpi) \
    ((This)->lpVtbl->GetWorkAreasWithDpi(This, NumberOfWorkAreas, WorkAreasWithDpi))
#define IListView2_SetWorkAreaImageList(This, WorkAreaIndex, ImageListType, ImageListHandle, OldImageListHandle) \
    ((This)->lpVtbl->SetWorkAreaImageList(This, WorkAreaIndex, ImageListType, ImageListHandle, OldImageListHandle))
#define IListView2_GetWorkAreaImageList(This, WorkAreaIndex, ImageListType, ImageListHandle) \
    ((This)->lpVtbl->GetWorkAreaImageList(This, WorkAreaIndex, ImageListType, ImageListHandle))
#define IListView2_EnableIconBullying(This, Mode) \
    ((This)->lpVtbl->EnableIconBullying(This, Mode))
#define IListView2_EnableQuirks(This, Flags) \
    ((This)->lpVtbl->EnableQuirks(This, Flags))

#endif // COBJMACROS

#endif // C++ or C interface
#endif // __IListView2_INTERFACE_DEFINED__

#if !defined(__cplusplus) || defined(CINTERFACE)
// comctl32 CListView vtables: IListView = 144 entries (1507+), IListView2 = 149 (1703+) + EnableQuirks (11 22H2+).
C_ASSERT(sizeof(IListViewVtbl) == 144 * sizeof(PVOID));
C_ASSERT(sizeof(IListView2Vtbl) == 150 * sizeof(PVOID));
#endif

#endif
