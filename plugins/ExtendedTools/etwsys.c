/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2010-2011
 *     dmex    2015-2026
 *
 */

#include "exttools.h"
#include "etwsys.h"

#define GRAPH_PADDING 3
static PPH_SYSINFO_SECTION DiskSection;
static HWND DiskDialog;
static PH_LAYOUT_MANAGER DiskLayoutManager;
static RECT DiskGraphMargin;
static RECT DiskGraphMarginScaled;
static HWND DiskReadGraphHandle;
static HWND DiskWriteGraphHandle;
static PH_GRAPH_STATE DiskReadGraphState;
static PH_GRAPH_STATE DiskWriteGraphState;
static HWND DiskPanel;
static HWND DiskPanelReadsDeltaLabel;
static HWND DiskPanelReadBytesDeltaLabel;
static HWND DiskPanelWritesDeltaLabel;
static HWND DiskPanelWriteBytesDeltaLabel;

static PPH_SYSINFO_SECTION NetworkSection;
static HWND NetworkDialog;
static PH_LAYOUT_MANAGER NetworkLayoutManager;
static RECT NetworkGraphMargin;
static RECT NetworkGraphMarginScaled;
static HWND NetworkReceiveGraphHandle;
static HWND NetworkSendGraphHandle;
static PH_GRAPH_STATE NetworkReceiveGraphState;
static PH_GRAPH_STATE NetworkSendGraphState;
static HWND NetworkPanel;
static HWND NetworkPanelReceiveDeltaLabel;
static HWND NetworkPanelReceiveBytesDeltaLabel;
static HWND NetworkPanelSendsDeltaLabel;
static HWND NetworkPanelSendBytesDeltaLabel;

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtpDiskGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtpNetworkGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

/**
 * Initializes the ETW system information sections.
 *
 * \param Pointers Plugin system information pointers.
 */
VOID EtEtwSystemInformationInitializing(
    _In_ PPH_PLUGIN_SYSINFO_POINTERS Pointers
    )
{
    PH_SYSINFO_SECTION section;

    RtlZeroMemory(&section, sizeof(PH_SYSINFO_SECTION));
    PhInitializeStringRef(&section.Name, L"Disk");
    section.Flags = 0;
    section.Callback = EtpDiskSysInfoSectionCallback;

    DiskSection = Pointers->CreateSection(&section);

    RtlZeroMemory(&section, sizeof(PH_SYSINFO_SECTION));
    PhInitializeStringRef(&section.Name, L"Network");
    section.Flags = 0;
    section.Callback = EtpNetworkSysInfoSectionCallback;

    NetworkSection = Pointers->CreateSection(&section);
}

/**
 * Callback for the Disk system information section.
 *
 * \param Section The system information section.
 * \param Message The message code.
 * \param Parameter1 Message-specific parameter.
 * \param Parameter2 Message-specific parameter.
 * \return TRUE if the message was handled, FALSE otherwise.
 */
_Function_class_(PH_SYSINFO_SECTION_CALLBACK)
BOOLEAN EtpDiskSysInfoSectionCallback(
    _In_ PPH_SYSINFO_SECTION Section,
    _In_ PH_SYSINFO_SECTION_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2
    )
{
    switch (Message)
    {
    case SysInfoDestroy:
        {
            if (DiskDialog)
            {
                EtpUninitializeDiskDialog();
                DiskDialog = NULL;
            }
        }
        return TRUE;
    case SysInfoTick:
        {
            if (DiskDialog)
            {
                EtpTickDiskDialog();
            }
        }
        return TRUE;
    case SysInfoViewChanging:
        {
            PH_SYSINFO_VIEW_TYPE view = (PH_SYSINFO_VIEW_TYPE)PtrToUlong(Parameter1);
            PPH_SYSINFO_SECTION section = (PPH_SYSINFO_SECTION)Parameter2;

            if (view == SysInfoSummaryView || section != Section)
                return TRUE;

            if (DiskReadGraphHandle)
            {
                DiskReadGraphState.Valid = FALSE;
                DiskReadGraphState.TooltipIndex = ULONG_MAX;
                Graph_Draw(DiskReadGraphHandle);
            }

            if (DiskWriteGraphHandle)
            {
                DiskWriteGraphState.Valid = FALSE;
                DiskWriteGraphState.TooltipIndex = ULONG_MAX;
                Graph_Draw(DiskWriteGraphHandle);
            }
        }
        return TRUE;
    case SysInfoCreateDialog:
        {
            PPH_SYSINFO_CREATE_DIALOG createDialog = Parameter1;

            createDialog->Instance = PluginInstance->DllBase;
            createDialog->Template = MAKEINTRESOURCE(IDD_SYSINFO_DISK);
            createDialog->DialogProc = EtpDiskDialogProc;
        }
        return TRUE;
    case SysInfoGraphGetDrawInfo:
        {
            PPH_GRAPH_DRAW_INFO drawInfo = Parameter1;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y | PH_GRAPH_USE_LINE_2;
            Section->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), Section->Parameters->WindowDpi);
            PhGetDrawInfoGraphBuffers(&Section->GraphState.Buffers, drawInfo, EtDiskReadHistory.Count);

            if (!Section->GraphState.Valid)
            {
                ULONG i;
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data1;
                    FLOAT data2;

                    PhCopyConvertCircularBufferULONG(&EtDiskReadHistory, Section->GraphState.Data1, drawInfo->LineDataCount);
                    PhCopyConvertCircularBufferULONG(&EtDiskWriteHistory, Section->GraphState.Data2, drawInfo->LineDataCount);

                    data1 = PhMaxMemorySingles(Section->GraphState.Data1, drawInfo->LineDataCount);
                    data2 = PhMaxMemorySingles(Section->GraphState.Data1, drawInfo->LineDataCount);

                    if (max < data1 + data2)
                        max = data1 + data2;
                }
                else
                {
                    for (i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data1;
                        FLOAT data2;

                        Section->GraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtDiskReadHistory, i);
                        Section->GraphState.Data2[i] = data2 = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtDiskWriteHistory, i);

                        if (max < data1 + data2)
                            max = data1 + data2;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        Section->GraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                    PhDivideSinglesBySingle(
                        Section->GraphState.Data2,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                Section->GraphState.Valid = TRUE;
            }
        }
        return TRUE;
    case SysInfoGraphGetTooltipText:
        {
            PPH_SYSINFO_GRAPH_GET_TOOLTIP_TEXT getTooltipText = Parameter1;
            ULONG64 diskRead;
            ULONG64 diskWrite;
            PH_FORMAT format[7];

            diskRead = PhGetItemCircularBuffer_ULONG(&EtDiskReadHistory, getTooltipText->Index);
            diskWrite = PhGetItemCircularBuffer_ULONG(&EtDiskWriteHistory, getTooltipText->Index);

            // R: %s\nW: %s%s\n%s
            PhInitFormatS(&format[0], L"R: ");
            PhInitFormatSize(&format[1], diskRead);
            PhInitFormatS(&format[2], L"\nW: ");
            PhInitFormatSize(&format[3], diskWrite);
            PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, EtpGetMaxDiskString(getTooltipText->Index))->sr);
            PhInitFormatC(&format[5], L'\n');
            PhInitFormatSR(&format[6], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

            PhMoveReference(&Section->GraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
            getTooltipText->Text = PhGetStringRef(Section->GraphState.TooltipText);
        }
        return TRUE;
    case SysInfoGraphDrawPanel:
        {
            PPH_SYSINFO_DRAW_PANEL drawPanel = Parameter1;
            PH_FORMAT format[4];

            drawPanel->Title = PhCreateString(L"Disk");

            // R: %s\nW: %s
            PhInitFormatS(&format[0], L"R: ");
            PhInitFormatSize(&format[1], EtDiskReadDelta.Delta);
            PhInitFormatS(&format[2], L"\nW: ");
            PhInitFormatSize(&format[3], EtDiskWriteDelta.Delta);

            drawPanel->SubTitle = PhFormat(format, RTL_NUMBER_OF(format), 0);
        }
        return TRUE;
    }

    return FALSE;
}

/**
 * Initializes the disk dialog state.
 */
VOID EtpInitializeDiskDialog(
    VOID
    )
{
    PhInitializeGraphState(&DiskReadGraphState);
    PhInitializeGraphState(&DiskWriteGraphState);
}

/**
 * Uninitializes the disk dialog state.
 */
VOID EtpUninitializeDiskDialog(
    VOID
    )
{
    PhDeleteGraphState(&DiskReadGraphState);
    PhDeleteGraphState(&DiskWriteGraphState);

    // Note: Required for SysInfoViewChanging (dmex)
    DiskReadGraphHandle = NULL;
    DiskWriteGraphHandle = NULL;
}

/**
 * Processes a tick for the disk dialog.
 */
VOID EtpTickDiskDialog(
    VOID
    )
{
    EtpUpdateDiskGraph();
    EtpUpdateDiskPanel();
}

/**
 * Dialog procedure for the Disk system information tab.
 *
 * \param WindowHandle The window handle.
 * \param WindowMessage The window message.
 * \param wParam Message-specific parameter.
 * \param lParam Message-specific parameter.
 * \return INT_PTR.
 */
INT_PTR CALLBACK EtpDiskDialogProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            PPH_LAYOUT_ITEM graphItem;
            PPH_LAYOUT_ITEM panelItem;
            RECT margin;

            DiskDialog = WindowHandle;

            EtpInitializeDiskDialog();

            PhInitializeLayoutManager(&DiskLayoutManager, WindowHandle);
            graphItem = PhAddLayoutItem(&DiskLayoutManager, GetDlgItem(WindowHandle, IDC_GRAPH_LAYOUT), NULL, PH_ANCHOR_ALL);
            panelItem = PhAddLayoutItem(&DiskLayoutManager, GetDlgItem(WindowHandle, IDC_PANEL_LAYOUT), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            DiskGraphMargin = graphItem->Margin;
            DiskGraphMarginScaled = DiskGraphMargin;
            PhGetMarginDpiValue(&DiskGraphMarginScaled, DiskSection->Parameters->WindowDpi, TRUE);

            SetWindowFont(GetDlgItem(WindowHandle, IDC_TITLE), DiskSection->Parameters->LargeFont, FALSE);

            DiskPanel = PhCreateDialog(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_SYSINFO_DISKPANEL), WindowHandle, EtpDiskPanelDialogProc, NULL);
            ShowWindow(DiskPanel, SW_SHOW);
            PhUpdateWindow(DiskPanel);

            margin = panelItem->Margin;
            PhGetMarginDpiValue(&margin, DiskSection->Parameters->WindowDpi, TRUE);
            PhAddLayoutItemEx(&DiskLayoutManager, DiskPanel, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM, &margin);

            EtpCreateDiskGraph();
            EtpUpdateDiskGraph();
            EtpUpdateDiskPanel();

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(L"EnableThemeSupport"));
        }
        break;
    case WM_DESTROY:
        {
            PhDeleteLayoutManager(&DiskLayoutManager);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            DiskGraphMarginScaled = DiskGraphMargin;
            PhGetMarginDpiValue(&DiskGraphMarginScaled, DiskSection->Parameters->WindowDpi, TRUE);

            if (DiskSection->Parameters->LargeFont)
            {
                SetWindowFont(GetDlgItem(WindowHandle, IDC_TITLE), DiskSection->Parameters->LargeFont, FALSE);
            }

            DiskReadGraphState.Valid = FALSE;
            DiskReadGraphState.TooltipIndex = ULONG_MAX;

            DiskWriteGraphState.Valid = FALSE;
            DiskWriteGraphState.TooltipIndex = ULONG_MAX;

            PhLayoutManagerUpdate(&DiskLayoutManager, DiskSection->Parameters->WindowDpi);
            PhLayoutManagerLayout(&DiskLayoutManager);
            EtpLayoutDiskGraphs(WindowHandle);
        }
        break;
    case WM_SIZE:
        {
            DiskReadGraphState.Valid = FALSE;
            DiskReadGraphState.TooltipIndex = ULONG_MAX;

            DiskWriteGraphState.Valid = FALSE;
            DiskWriteGraphState.TooltipIndex = ULONG_MAX;

            PhLayoutManagerLayout(&DiskLayoutManager);
            EtpLayoutDiskGraphs(WindowHandle);
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}

/**
 * Dialog procedure for the Disk system information panel.
 *
 * \param WindowHandle The window handle.
 * \param WindowMessage The window message.
 * \param wParam Message-specific parameter.
 * \param lParam Message-specific parameter.
 * \return INT_PTR.
 */
INT_PTR CALLBACK EtpDiskPanelDialogProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            HWND groupBoxHandle;

            groupBoxHandle = GetDlgItem(WindowHandle, IDC_ZGROUPBOX_V);
            PhSetWindowStyle(groupBoxHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
            SetWindowPos(groupBoxHandle, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            PhInitializeThemeWindowGroupBoxes(WindowHandle);

            DiskPanelReadsDeltaLabel = GetDlgItem(WindowHandle, IDC_ZREADSDELTA_V);
            DiskPanelReadBytesDeltaLabel = GetDlgItem(WindowHandle, IDC_ZREADBYTESDELTA_V);
            DiskPanelWritesDeltaLabel = GetDlgItem(WindowHandle, IDC_ZWRITESDELTA_V);
            DiskPanelWriteBytesDeltaLabel = GetDlgItem(WindowHandle, IDC_ZWRITEBYTESDELTA_V);
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtpDiskGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    NMHDR *header = (NMHDR *)Parameter1;

    if (header->hwndFrom == DiskReadGraphHandle)
    {
        EtpNotifyDiskReadGraph(header);
    }
    else if (header->hwndFrom == DiskWriteGraphHandle)
    {
        EtpNotifyDiskWriteGraph(header);
    }

    return TRUE;
}

/**
 * Calculates the label and graph rectangles for the disk dialog.
 *
 * \param WindowHandle The disk dialog window handle.
 * \param LabelRects The label rectangles.
 * \param GraphRects The graph rectangles.
 */
VOID EtpGetDiskGraphRects(
    _In_ HWND WindowHandle,
    _Out_writes_(2) RECT LabelRects[2],
    _Out_writes_(2) RECT GraphRects[2]
    )
{
    RECT clientRect;
    RECT labelRect;
    RECT marginRect;
    LONG graphWidth;
    LONG graphHeight;
    LONG graphPadding;
    LONG y;

    marginRect = DiskGraphMarginScaled;
    graphPadding = PhScaleToDisplay(GRAPH_PADDING, DiskSection->Parameters->WindowDpi);

    PhGetClientRect(WindowHandle, &clientRect);
    PhGetClientRect(GetDlgItem(WindowHandle, IDC_DISKREAD_L), &labelRect);
    graphWidth = clientRect.right - marginRect.left - marginRect.right;
    graphHeight = (clientRect.bottom - marginRect.top - marginRect.bottom - labelRect.bottom * 2 - graphPadding * 3) / 2;
    y = marginRect.top;

    for (ULONG i = 0; i < 2; i++)
    {
        LabelRects[i].left = marginRect.left;
        LabelRects[i].top = y;
        LabelRects[i].right = marginRect.left + labelRect.right;
        LabelRects[i].bottom = y + labelRect.bottom;
        y += labelRect.bottom + graphPadding;

        GraphRects[i].left = marginRect.left;
        GraphRects[i].top = y;
        GraphRects[i].right = marginRect.left + graphWidth;
        GraphRects[i].bottom = y + graphHeight;
        y += graphHeight + graphPadding;
    }

    GraphRects[1].bottom = clientRect.bottom - marginRect.bottom;
}

/**
 * Creates the graphs for the disk dialog.
 */
VOID EtpCreateDiskGraph(
    VOID
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    RECT labelRects[2];
    RECT graphRects[2];

    EtpGetDiskGraphRects(DiskDialog, labelRects, graphRects);

    RtlZeroMemory(&graphCreateParams, sizeof(PH_GRAPH_CREATEPARAMS));
    graphCreateParams.Size = sizeof(PH_GRAPH_CREATEPARAMS);
    graphCreateParams.Callback = EtpDiskGraphMessageCallback;

    DiskReadGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        DiskDialog,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(DiskReadGraphHandle, TRUE);

    DiskWriteGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        DiskDialog,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(DiskWriteGraphHandle, TRUE);
}

/**
 * Lays out the graphs within the disk dialog.
 *
 * \param WindowHandle The disk dialog window handle.
 */
VOID EtpLayoutDiskGraphs(
    _In_ HWND WindowHandle
    )
{
    RECT labelRects[2];
    RECT graphRects[2];
    HDWP deferHandle;

    EtpGetDiskGraphRects(WindowHandle, labelRects, graphRects);

    deferHandle = BeginDeferWindowPos(4);

    deferHandle = DeferWindowPos(
        deferHandle,
        GetDlgItem(WindowHandle, IDC_DISKREAD_L),
        NULL,
        labelRects[0].left,
        labelRects[0].top,
        0,
        0,
        SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        DiskReadGraphHandle,
        NULL,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        GetDlgItem(WindowHandle, IDC_DISKWRITE_L),
        NULL,
        labelRects[1].left,
        labelRects[1].top,
        0,
        0,
        SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        DiskWriteGraphHandle,
        NULL,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    EndDeferWindowPos(deferHandle);
}

/**
 * Handles notifications for the disk read graph.
 *
 * \param Header The notification header.
 */
VOID EtpNotifyDiskReadGraph(
    _In_ NMHDR *Header
    )
{
    switch (Header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)Header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
            DiskSection->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), 0, DiskSection->Parameters->WindowDpi);

            PhGraphStateGetDrawInfo(
                &DiskReadGraphState,
                getDrawInfo,
                EtDiskReadHistory.Count
                );

            if (!DiskReadGraphState.Valid)
            {
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data;

                    PhCopyConvertCircularBufferULONG(
                        &EtDiskReadHistory,
                        DiskReadGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    data = PhMaxMemorySingles(
                        DiskReadGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    if (max < data)
                        max = data;
                }
                else
                {
                    for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data;

                        DiskReadGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtDiskReadHistory, i);

                        if (max < data)
                            max = data;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        DiskReadGraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                DiskReadGraphState.Valid = TRUE;
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)Header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (DiskReadGraphState.TooltipIndex != getTooltipText->Index)
                {
                    ULONG64 diskRead;
                    PH_FORMAT format[5];

                    diskRead = PhGetItemCircularBuffer_ULONG(&EtDiskReadHistory, getTooltipText->Index);

                    // R: %s\nW: %s%s\n%s
                    PhInitFormatS(&format[0], L"R: ");
                    PhInitFormatSize(&format[1], diskRead);
                    PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, EtpGetMaxDiskString(getTooltipText->Index))->sr);
                    PhInitFormatC(&format[3], L'\n');
                    PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                    PhMoveReference(&DiskReadGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
                }

                getTooltipText->Text = PhGetStringRef(DiskReadGraphState.TooltipText);
            }
        }
        break;
    case GCN_MOUSEEVENT:
        {
            PPH_GRAPH_MOUSEEVENT mouseEvent = (PPH_GRAPH_MOUSEEVENT)Header;
            PPH_PROCESS_RECORD record = NULL;

            if (mouseEvent->Message == WM_LBUTTONDBLCLK && mouseEvent->Index < mouseEvent->TotalCount)
            {
                record = EtpReferenceMaxDiskRecord(mouseEvent->Index);
            }

            if (record)
            {
                PhShowProcessRecordDialog(DiskDialog, record);
                PhDereferenceProcessRecord(record);
            }
        }
        break;
    }
}

/**
 * Handles notifications for the disk write graph.
 *
 * \param Header The notification header.
 */
VOID EtpNotifyDiskWriteGraph(
    _In_ NMHDR *Header
    )
{
    switch (Header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)Header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
            DiskSection->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), 0, DiskSection->Parameters->WindowDpi);

            PhGraphStateGetDrawInfo(
                &DiskWriteGraphState,
                getDrawInfo,
                EtDiskWriteHistory.Count
                );

            if (!DiskWriteGraphState.Valid)
            {
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data;

                    PhCopyConvertCircularBufferULONG(
                        &EtDiskWriteHistory,
                        DiskWriteGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    data = PhMaxMemorySingles(
                        DiskWriteGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    if (max < data)
                        max = data;
                }
                else
                {
                    for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data;

                        DiskWriteGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtDiskWriteHistory, i);

                        if (max < data)
                            max = data;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        DiskWriteGraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                DiskWriteGraphState.Valid = TRUE;
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)Header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (DiskWriteGraphState.TooltipIndex != getTooltipText->Index)
                {
                    ULONG64 diskWrite;
                    PH_FORMAT format[5];

                    diskWrite = PhGetItemCircularBuffer_ULONG(&EtDiskWriteHistory, getTooltipText->Index);

                    // W: %s%s\n%s
                    PhInitFormatS(&format[0], L"W: ");
                    PhInitFormatSize(&format[1], diskWrite);
                    PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, EtpGetMaxDiskString(getTooltipText->Index))->sr);
                    PhInitFormatC(&format[3], L'\n');
                    PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                    PhMoveReference(&DiskWriteGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
                }

                getTooltipText->Text = PhGetStringRef(DiskWriteGraphState.TooltipText);
            }
        }
        break;
    case GCN_MOUSEEVENT:
        {
            PPH_GRAPH_MOUSEEVENT mouseEvent = (PPH_GRAPH_MOUSEEVENT)Header;
            PPH_PROCESS_RECORD record = NULL;

            if (mouseEvent->Message == WM_LBUTTONDBLCLK && mouseEvent->Index < mouseEvent->TotalCount)
            {
                record = EtpReferenceMaxDiskRecord(mouseEvent->Index);
            }

            if (record)
            {
                PhShowProcessRecordDialog(DiskDialog, record);
                PhDereferenceProcessRecord(record);
            }
        }
        break;
    }
}

/**
 * Updates the disk graphs.
 */
VOID EtpUpdateDiskGraph(
    VOID
    )
{
    DiskReadGraphState.Valid = FALSE;
    DiskReadGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(DiskReadGraphHandle);

    DiskWriteGraphState.Valid = FALSE;
    DiskWriteGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(DiskWriteGraphHandle);
}

/**
 * Updates the disk panel with current statistics.
 */
VOID EtpUpdateDiskPanel(
    VOID
    )
{
    PH_FORMAT format[1];
    WCHAR formatBuffer[256];

    PhInitFormatI64UGroupDigits(&format[0], EtDiskReadCountDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(DiskPanelReadsDeltaLabel, formatBuffer);
    else
        PhSetWindowText(DiskPanelReadsDeltaLabel, PhaFormatUInt64(EtDiskReadCountDelta.Delta, TRUE)->Buffer);

    PhInitFormatSize(&format[0], EtDiskReadDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(DiskPanelReadBytesDeltaLabel, formatBuffer);
    else
        PhSetWindowText(DiskPanelReadBytesDeltaLabel, PhaFormatSize(EtDiskReadDelta.Delta, ULONG_MAX)->Buffer);

    PhInitFormatI64UGroupDigits(&format[0], EtDiskWriteCountDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(DiskPanelWritesDeltaLabel, formatBuffer);
    else
        PhSetWindowText(DiskPanelWritesDeltaLabel, PhaFormatUInt64(EtDiskWriteCountDelta.Delta, TRUE)->Buffer);

    PhInitFormatSize(&format[0], EtDiskWriteDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(DiskPanelWriteBytesDeltaLabel, formatBuffer);
    else
        PhSetWindowText(DiskPanelWriteBytesDeltaLabel, PhaFormatSize(EtDiskWriteDelta.Delta, ULONG_MAX)->Buffer);
}

/**
 * References the process record with the maximum disk usage at a given index.
 *
 * \param Index The history index.
 * \return A pointer to the process record, or NULL if not found.
 */
PPH_PROCESS_RECORD EtpReferenceMaxDiskRecord(
    _In_ LONG Index
    )
{
    LARGE_INTEGER time;
    ULONG maxProcessId;

    maxProcessId = PhGetItemCircularBuffer_ULONG(&EtMaxDiskHistory, Index);

    if (!maxProcessId)
        return NULL;

    PhGetStatisticsTime(NULL, Index, &time);
    time.QuadPart += PH_TICKS_PER_SEC - 1;

    return PhFindProcessRecord(UlongToHandle(maxProcessId), &time);
}

/**
 * Retrieves a string describing the process with maximum disk usage at a given index.
 *
 * \param Index The history index.
 * \return A pointer to the usage string.
 */
PPH_STRING EtpGetMaxDiskString(
    _In_ LONG Index
    )
{
    PPH_PROCESS_RECORD maxProcessRecord;
#ifdef PH_RECORD_MAX_USAGE
    ULONG64 maxDiskUsage;
#endif

    if (maxProcessRecord = EtpReferenceMaxDiskRecord(Index))
    {
        PPH_STRING maxUsageString;
#ifdef PH_RECORD_MAX_USAGE
        PH_FORMAT format[6];

        maxDiskUsage = PhGetItemCircularBuffer_ULONG64(&PhMaxDiskUsageHistory, Index);

        // \n%s (%lu): %s
        PhInitFormatC(&format[0], L'\n');
        PhInitFormatSR(&format[1], maxProcessRecord->ProcessName->sr);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(maxProcessRecord->ProcessId));
        PhInitFormatS(&format[4], L"): ");
        PhInitFormatSize(&format[5], maxDiskUsage);
#else
        PH_FORMAT format[5];

        // \n%s (%lu)
        PhInitFormatC(&format[0], L'\n');
        PhInitFormatSR(&format[1], maxProcessRecord->ProcessName->sr);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(maxProcessRecord->ProcessId));
        PhInitFormatC(&format[4], L')');
#endif

        maxUsageString = PhFormat(format, RTL_NUMBER_OF(format), 128);

        PhDereferenceProcessRecord(maxProcessRecord);

        return maxUsageString;
    }

    return PhReferenceEmptyString();
}

/**
 * Callback for the Network system information section.
 *
 * \param Section The system information section.
 * \param Message The message code.
 * \param Parameter1 Message-specific parameter.
 * \param Parameter2 Message-specific parameter.
 * \return TRUE if the message was handled, FALSE otherwise.
 */
_Function_class_(PH_SYSINFO_SECTION_CALLBACK)
BOOLEAN EtpNetworkSysInfoSectionCallback(
    _In_ PPH_SYSINFO_SECTION Section,
    _In_ PH_SYSINFO_SECTION_MESSAGE Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2
    )
{
    switch (Message)
    {
    case SysInfoDestroy:
        {
            if (NetworkDialog)
            {
                EtpUninitializeNetworkDialog();
                NetworkDialog = NULL;
            }
        }
        return TRUE;
    case SysInfoTick:
        {
            if (NetworkDialog)
            {
                EtpTickNetworkDialog();
            }
        }
        return TRUE;
    case SysInfoCreateDialog:
        {
            PPH_SYSINFO_CREATE_DIALOG createDialog = Parameter1;

            createDialog->Instance = PluginInstance->DllBase;
            createDialog->Template = MAKEINTRESOURCE(IDD_SYSINFO_NET);
            createDialog->DialogProc = EtpNetworkDialogProc;
        }
        return TRUE;
    case SysInfoGraphGetDrawInfo:
        {
            PPH_GRAPH_DRAW_INFO drawInfo = Parameter1;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y | PH_GRAPH_USE_LINE_2;
            Section->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), Section->Parameters->WindowDpi);
            PhGetDrawInfoGraphBuffers(&Section->GraphState.Buffers, drawInfo, EtNetworkReceiveHistory.Count);

            if (!Section->GraphState.Valid)
            {
                ULONG i;
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data1;
                    FLOAT data2;

                    PhCopyConvertCircularBufferULONG(&EtNetworkReceiveHistory, Section->GraphState.Data1, drawInfo->LineDataCount);
                    PhCopyConvertCircularBufferULONG(&EtNetworkSendHistory, Section->GraphState.Data2, drawInfo->LineDataCount);

                    data1 = PhMaxMemorySingles(Section->GraphState.Data1, drawInfo->LineDataCount);
                    data2 = PhMaxMemorySingles(Section->GraphState.Data1, drawInfo->LineDataCount);

                    if (max < data1 + data2)
                        max = data1 + data2;
                }
                else
                {
                    for (i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data1;
                        FLOAT data2;

                        Section->GraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtNetworkReceiveHistory, i);
                        Section->GraphState.Data2[i] = data2 = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtNetworkSendHistory, i);

                        if (max < data1 + data2)
                            max = data1 + data2;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        Section->GraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                    PhDivideSinglesBySingle(
                        Section->GraphState.Data2,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                Section->GraphState.Valid = TRUE;
            }
        }
        return TRUE;
    case SysInfoGraphGetTooltipText:
        {
            PPH_SYSINFO_GRAPH_GET_TOOLTIP_TEXT getTooltipText = Parameter1;
            ULONG64 networkReceive;
            ULONG64 networkSend;
            PH_FORMAT format[7];

            networkReceive = PhGetItemCircularBuffer_ULONG(&EtNetworkReceiveHistory, getTooltipText->Index);
            networkSend = PhGetItemCircularBuffer_ULONG(&EtNetworkSendHistory, getTooltipText->Index);

            // R: %s\nS: %s%s\n%s
            PhInitFormatS(&format[0], L"R: ");
            PhInitFormatSize(&format[1], networkReceive);
            PhInitFormatS(&format[2], L"\nS: ");
            PhInitFormatSize(&format[3], networkSend);
            PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, EtpGetMaxNetworkString(getTooltipText->Index))->sr);
            PhInitFormatC(&format[5], L'\n');
            PhInitFormatSR(&format[6], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

            PhMoveReference(&Section->GraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
            getTooltipText->Text = PhGetStringRef(Section->GraphState.TooltipText);
        }
        return TRUE;
    case SysInfoGraphDrawPanel:
        {
            PPH_SYSINFO_DRAW_PANEL drawPanel = Parameter1;
            PH_FORMAT format[4];

            drawPanel->Title = PhCreateString(L"Network");

            // R: %s\nS: %s
            PhInitFormatS(&format[0], L"R: ");
            PhInitFormatSize(&format[1], EtNetworkReceiveDelta.Delta);
            PhInitFormatS(&format[2], L"\nS: ");
            PhInitFormatSize(&format[3], EtNetworkSendDelta.Delta);

            drawPanel->SubTitle = PhFormat(format, RTL_NUMBER_OF(format), 0);
        }
        return TRUE;
    }

    return FALSE;
}

/**
 * Initializes the network dialog state.
 */
VOID EtpInitializeNetworkDialog(
    VOID
    )
{
    PhInitializeGraphState(&NetworkReceiveGraphState);
    PhInitializeGraphState(&NetworkSendGraphState);
}

/**
 * Uninitializes the network dialog state.
 */
VOID EtpUninitializeNetworkDialog(
    VOID
    )
{
    PhDeleteGraphState(&NetworkReceiveGraphState);
    PhDeleteGraphState(&NetworkSendGraphState);

    // Note: Required for SysInfoViewChanging (dmex)
    NetworkReceiveGraphHandle = NULL;
    NetworkSendGraphHandle = NULL;
}

/**
 * Processes a tick for the network dialog.
 */
VOID EtpTickNetworkDialog(
    VOID
    )
{
    EtpUpdateNetworkGraph();
    EtpUpdateNetworkPanel();
}

/**
 * Dialog procedure for the Network system information tab.
 *
 * \param WindowHandle The window handle.
 * \param WindowMessage The window message.
 * \param wParam Message-specific parameter.
 * \param lParam Message-specific parameter.
 * \return INT_PTR.
 */
INT_PTR CALLBACK EtpNetworkDialogProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            PPH_LAYOUT_ITEM graphItem;
            PPH_LAYOUT_ITEM panelItem;
            RECT margin;

            NetworkDialog = WindowHandle;

            EtpInitializeNetworkDialog();

            PhInitializeLayoutManager(&NetworkLayoutManager, WindowHandle);
            graphItem = PhAddLayoutItem(&NetworkLayoutManager, GetDlgItem(WindowHandle, IDC_GRAPH_LAYOUT), NULL, PH_ANCHOR_ALL);
            panelItem = PhAddLayoutItem(&NetworkLayoutManager, GetDlgItem(WindowHandle, IDC_PANEL_LAYOUT), NULL, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM);
            NetworkGraphMargin = graphItem->Margin;
            NetworkGraphMarginScaled = NetworkGraphMargin;
            PhGetMarginDpiValue(&NetworkGraphMarginScaled, NetworkSection->Parameters->WindowDpi, TRUE);

            SetWindowFont(GetDlgItem(WindowHandle, IDC_TITLE), NetworkSection->Parameters->LargeFont, FALSE);

            NetworkPanel = PhCreateDialog(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_SYSINFO_NETPANEL), WindowHandle, EtpNetworkPanelDialogProc, NULL);
            ShowWindow(NetworkPanel, SW_SHOW);
            PhUpdateWindow(NetworkPanel);

            margin = panelItem->Margin;
            PhGetMarginDpiValue(&margin, NetworkSection->Parameters->WindowDpi, TRUE);
            PhAddLayoutItemEx(&NetworkLayoutManager, NetworkPanel, NULL, PH_ANCHOR_LEFT | PH_ANCHOR_RIGHT | PH_ANCHOR_BOTTOM, &margin);

            EtpCreateNetworkGraph();
            EtpUpdateNetworkGraph();
            EtpUpdateNetworkPanel();

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(L"EnableThemeSupport"));
        }
        break;
    case WM_DESTROY:
        {
            PhDeleteLayoutManager(&NetworkLayoutManager);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            NetworkGraphMarginScaled = NetworkGraphMargin;
            PhGetMarginDpiValue(&NetworkGraphMarginScaled, NetworkSection->Parameters->WindowDpi, TRUE);

            if (NetworkSection->Parameters->LargeFont)
            {
                SetWindowFont(GetDlgItem(WindowHandle, IDC_TITLE), NetworkSection->Parameters->LargeFont, FALSE);
            }

            NetworkReceiveGraphState.Valid = FALSE;
            NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;

            NetworkSendGraphState.Valid = FALSE;
            NetworkSendGraphState.TooltipIndex = ULONG_MAX;

            PhLayoutManagerUpdate(&NetworkLayoutManager, NetworkSection->Parameters->WindowDpi);
            PhLayoutManagerLayout(&NetworkLayoutManager);
            EtpLayoutNetworkGraphs(WindowHandle);
        }
        break;
    case WM_SIZE:
        {
            NetworkReceiveGraphState.Valid = FALSE;
            NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;

            NetworkSendGraphState.Valid = FALSE;
            NetworkSendGraphState.TooltipIndex = ULONG_MAX;

            PhLayoutManagerLayout(&NetworkLayoutManager);
            EtpLayoutNetworkGraphs(WindowHandle);
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}

/**
 * Dialog procedure for the Network system information panel.
 *
 * \param WindowHandle The window handle.
 * \param WindowMessage The window message.
 * \param wParam Message-specific parameter.
 * \param lParam Message-specific parameter.
 * \return INT_PTR.
 */
INT_PTR CALLBACK EtpNetworkPanelDialogProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            PhInitializeThemeWindowGroupBoxes(WindowHandle);
            NetworkPanelReceiveDeltaLabel = GetDlgItem(WindowHandle, IDC_ZRECEIVESDELTA_V);
            NetworkPanelReceiveBytesDeltaLabel = GetDlgItem(WindowHandle, IDC_ZRECEIVEBYTESDELTA_V);
            NetworkPanelSendsDeltaLabel = GetDlgItem(WindowHandle, IDC_ZSENDSDELTA_V);
            NetworkPanelSendBytesDeltaLabel = GetDlgItem(WindowHandle, IDC_ZSENDBYTESDELTA_V);
        }
        break;
    case WM_CTLCOLORBTN:
        return HANDLE_WM_CTLCOLORBTN(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORDLG:
        return HANDLE_WM_CTLCOLORDLG(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    case WM_CTLCOLORSTATIC:
        return HANDLE_WM_CTLCOLORSTATIC(WindowHandle, wParam, lParam, PhWindowThemeControlColor);
    }

    return FALSE;
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtpNetworkGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    NMHDR *header = (NMHDR *)Parameter1;

    if (header->hwndFrom == NetworkReceiveGraphHandle)
    {
        EtpNotifyNetworkReceiveGraph(header);
    }
    else if (header->hwndFrom == NetworkSendGraphHandle)
    {
        EtpNotifyNetworkSendGraph(header);
    }

    return TRUE;
}

/**
 * Calculates the label and graph rectangles for the network dialog.
 *
 * \param WindowHandle The network dialog window handle.
 * \param LabelRects The label rectangles.
 * \param GraphRects The graph rectangles.
 */
VOID EtpGetNetworkGraphRects(
    _In_ HWND WindowHandle,
    _Out_writes_(2) RECT LabelRects[2],
    _Out_writes_(2) RECT GraphRects[2]
    )
{
    RECT clientRect;
    RECT labelRect;
    RECT marginRect;
    LONG graphWidth;
    LONG graphHeight;
    LONG graphPadding;
    LONG y;

    marginRect = NetworkGraphMarginScaled;
    graphPadding = PhScaleToDisplay(GRAPH_PADDING, NetworkSection->Parameters->WindowDpi);

    PhGetClientRect(WindowHandle, &clientRect);
    PhGetClientRect(GetDlgItem(WindowHandle, IDC_NETRECEIVE_L), &labelRect);
    graphWidth = clientRect.right - marginRect.left - marginRect.right;
    graphHeight = (clientRect.bottom - marginRect.top - marginRect.bottom - labelRect.bottom * 2 - graphPadding * 3) / 2;
    y = marginRect.top;

    for (ULONG i = 0; i < 2; i++)
    {
        LabelRects[i].left = marginRect.left;
        LabelRects[i].top = y;
        LabelRects[i].right = marginRect.left + labelRect.right;
        LabelRects[i].bottom = y + labelRect.bottom;
        y += labelRect.bottom + graphPadding;

        GraphRects[i].left = marginRect.left;
        GraphRects[i].top = y;
        GraphRects[i].right = marginRect.left + graphWidth;
        GraphRects[i].bottom = y + graphHeight;
        y += graphHeight + graphPadding;
    }

    GraphRects[1].bottom = clientRect.bottom - marginRect.bottom;
}

/**
 * Creates the graphs for the network dialog.
 */
VOID EtpCreateNetworkGraph(
    VOID
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    RECT labelRects[2];
    RECT graphRects[2];

    EtpGetNetworkGraphRects(NetworkDialog, labelRects, graphRects);

    RtlZeroMemory(&graphCreateParams, sizeof(PH_GRAPH_CREATEPARAMS));
    graphCreateParams.Size = sizeof(PH_GRAPH_CREATEPARAMS);
    graphCreateParams.Callback = EtpNetworkGraphMessageCallback;

    NetworkReceiveGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        NetworkDialog,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(NetworkReceiveGraphHandle, TRUE);

    NetworkSendGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        NetworkDialog,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(NetworkSendGraphHandle, TRUE);
}

/**
 * Lays out the graphs within the network dialog.
 *
 * \param WindowHandle The network dialog window handle.
 */
VOID EtpLayoutNetworkGraphs(
    _In_ HWND WindowHandle
    )
{
    RECT labelRects[2];
    RECT graphRects[2];
    HDWP deferHandle;

    EtpGetNetworkGraphRects(WindowHandle, labelRects, graphRects);

    deferHandle = BeginDeferWindowPos(4);

    deferHandle = DeferWindowPos(
        deferHandle,
        GetDlgItem(WindowHandle, IDC_NETRECEIVE_L),
        NULL,
        labelRects[0].left,
        labelRects[0].top,
        0,
        0,
        SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        NetworkReceiveGraphHandle,
        NULL,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        GetDlgItem(WindowHandle, IDC_NETSEND_L),
        NULL,
        labelRects[1].left,
        labelRects[1].top,
        0,
        0,
        SWP_NOSIZE | SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        NetworkSendGraphHandle,
        NULL,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    EndDeferWindowPos(deferHandle);
}

/**
 * Handles notifications for the network receive graph.
 *
 * \param Header The notification header.
 */
VOID EtpNotifyNetworkReceiveGraph(
    _In_ NMHDR *Header
    )
{
    switch (Header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)Header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
            NetworkSection->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), 0, NetworkSection->Parameters->WindowDpi);

            PhGraphStateGetDrawInfo(
                &NetworkReceiveGraphState,
                getDrawInfo,
                EtNetworkReceiveHistory.Count
                );

            if (!NetworkReceiveGraphState.Valid)
            {
                ULONG i;
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data;

                    PhCopyConvertCircularBufferULONG(
                        &EtNetworkReceiveHistory,
                        NetworkReceiveGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    data = PhMaxMemorySingles(
                        NetworkReceiveGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    if (max < data)
                        max = data;
                }
                else
                {
                    for (i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data;

                        NetworkReceiveGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtNetworkReceiveHistory, i);

                        if (max < data)
                            max = data;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        NetworkReceiveGraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                NetworkReceiveGraphState.Valid = TRUE;
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)Header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (NetworkReceiveGraphState.TooltipIndex != getTooltipText->Index)
                {
                    ULONG64 networkReceive;
                    PH_FORMAT format[5];

                    networkReceive = PhGetItemCircularBuffer_ULONG(&EtNetworkReceiveHistory, getTooltipText->Index);

                    // R: %s\nS: %s%s\n%s
                    PhInitFormatS(&format[0], L"R: ");
                    PhInitFormatSize(&format[1], networkReceive);
                    PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, EtpGetMaxNetworkString(getTooltipText->Index))->sr);
                    PhInitFormatC(&format[3], L'\n');
                    PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                    PhMoveReference(&NetworkReceiveGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
                }

                getTooltipText->Text = PhGetStringRef(NetworkReceiveGraphState.TooltipText);
            }
        }
        break;
    case GCN_MOUSEEVENT:
        {
            PPH_GRAPH_MOUSEEVENT mouseEvent = (PPH_GRAPH_MOUSEEVENT)Header;
            PPH_PROCESS_RECORD record;

            record = NULL;

            if (mouseEvent->Message == WM_LBUTTONDBLCLK && mouseEvent->Index < mouseEvent->TotalCount)
            {
                record = EtpReferenceMaxNetworkRecord(mouseEvent->Index);
            }

            if (record)
            {
                PhShowProcessRecordDialog(NetworkDialog, record);
                PhDereferenceProcessRecord(record);
            }
        }
        break;
    }
}

/**
 * Handles notifications for the network send graph.
 *
 * \param Header The notification header.
 */
VOID EtpNotifyNetworkSendGraph(
    _In_ NMHDR *Header
    )
{
    switch (Header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)Header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
            NetworkSection->Parameters->ColorSetupFunction(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), 0, NetworkSection->Parameters->WindowDpi);

            PhGraphStateGetDrawInfo(
                &NetworkSendGraphState,
                getDrawInfo,
                EtNetworkSendHistory.Count
                );

            if (!NetworkSendGraphState.Valid)
            {
                FLOAT max = 1024 * 1024; // Minimum scaling of 1 MB

                if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                {
                    FLOAT data;

                    PhCopyConvertCircularBufferULONG(
                        &EtNetworkSendHistory,
                        NetworkSendGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    data = PhMaxMemorySingles(
                        NetworkSendGraphState.Data1,
                        drawInfo->LineDataCount
                        );

                    if (max < data)
                        max = data;
                }
                else
                {
                    for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                    {
                        FLOAT data;

                        NetworkSendGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&EtNetworkSendHistory, i);

                        if (max < data)
                            max = data;
                    }
                }

                if (max != 0)
                {
                    // Scale the data.

                    PhDivideSinglesBySingle(
                        NetworkSendGraphState.Data1,
                        max,
                        drawInfo->LineDataCount
                        );
                }

                drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                drawInfo->LabelYFunctionParameter = max;

                NetworkSendGraphState.Valid = TRUE;
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)Header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (NetworkSendGraphState.TooltipIndex != getTooltipText->Index)
                {
                    ULONG64 networkSend;
                    PH_FORMAT format[5];

                    networkSend = PhGetItemCircularBuffer_ULONG(&EtNetworkSendHistory, getTooltipText->Index);

                    // R: %s\nS: %s%s\n%s
                    PhInitFormatS(&format[0], L"S: ");
                    PhInitFormatSize(&format[1], networkSend);
                    PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, EtpGetMaxNetworkString(getTooltipText->Index))->sr);
                    PhInitFormatC(&format[3], L'\n');
                    PhInitFormatSR(&format[4], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                    PhMoveReference(&NetworkSendGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 128));
                }

                getTooltipText->Text = PhGetStringRef(NetworkSendGraphState.TooltipText);
            }
        }
        break;
    case GCN_MOUSEEVENT:
        {
            PPH_GRAPH_MOUSEEVENT mouseEvent = (PPH_GRAPH_MOUSEEVENT)Header;
            PPH_PROCESS_RECORD record;

            record = NULL;

            if (mouseEvent->Message == WM_LBUTTONDBLCLK && mouseEvent->Index < mouseEvent->TotalCount)
            {
                record = EtpReferenceMaxNetworkRecord(mouseEvent->Index);
            }

            if (record)
            {
                PhShowProcessRecordDialog(NetworkDialog, record);
                PhDereferenceProcessRecord(record);
            }
        }
        break;
    }
}

/**
 * Updates the network graphs.
 */
VOID EtpUpdateNetworkGraph(
    VOID
    )
{
    NetworkReceiveGraphState.Valid = FALSE;
    NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(NetworkReceiveGraphHandle);

    NetworkSendGraphState.Valid = FALSE;
    NetworkSendGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(NetworkSendGraphHandle);
}

/**
 * Updates the network panel with current statistics.
 */
VOID EtpUpdateNetworkPanel(
    VOID
    )
{
    PH_FORMAT format[1];
    WCHAR formatBuffer[256];

    PhInitFormatI64UGroupDigits(&format[0], EtNetworkReceiveCountDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(NetworkPanelReceiveDeltaLabel, formatBuffer);
    else
        PhSetWindowText(NetworkPanelReceiveDeltaLabel, PhaFormatUInt64(EtNetworkReceiveCountDelta.Delta, TRUE)->Buffer);

    PhInitFormatSize(&format[0], EtNetworkReceiveDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(NetworkPanelReceiveBytesDeltaLabel, formatBuffer);
    else
        PhSetWindowText(NetworkPanelReceiveBytesDeltaLabel, PhaFormatSize(EtNetworkReceiveDelta.Delta, ULONG_MAX)->Buffer);

    PhInitFormatI64UGroupDigits(&format[0], EtNetworkSendCountDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(NetworkPanelSendsDeltaLabel, formatBuffer);
    else
        PhSetWindowText(NetworkPanelSendsDeltaLabel, PhaFormatUInt64(EtNetworkSendCountDelta.Delta, TRUE)->Buffer);

    PhInitFormatSize(&format[0], EtNetworkSendDelta.Delta);

    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), NULL))
        PhSetWindowText(NetworkPanelSendBytesDeltaLabel, formatBuffer);
    else
        PhSetWindowText(NetworkPanelSendBytesDeltaLabel, PhaFormatSize(EtNetworkSendDelta.Delta, ULONG_MAX)->Buffer);
}

/**
 * References the process record with the maximum network usage at a given index.
 *
 * \param Index The history index.
 * \return A pointer to the process record, or NULL if not found.
 */
PPH_PROCESS_RECORD EtpReferenceMaxNetworkRecord(
    _In_ LONG Index
    )
{
    LARGE_INTEGER time;
    ULONG maxProcessId;

    maxProcessId = PhGetItemCircularBuffer_ULONG(&EtMaxNetworkHistory, Index);

    if (!maxProcessId)
        return NULL;

    PhGetStatisticsTime(NULL, Index, &time);
    time.QuadPart += PH_TICKS_PER_SEC - 1;

    return PhFindProcessRecord(UlongToHandle(maxProcessId), &time);
}

/**
 * Retrieves a string describing the process with maximum network usage at a given index.
 *
 * \param Index The history index.
 * \return A pointer to the usage string.
 */
PPH_STRING EtpGetMaxNetworkString(
    _In_ LONG Index
    )
{
    PPH_PROCESS_RECORD maxProcessRecord;
#ifdef PH_RECORD_MAX_USAGE
    ULONG64 maxNetworkUsage;
#endif

    if (maxProcessRecord = EtpReferenceMaxNetworkRecord(Index))
    {
        PPH_STRING maxUsageString;

#ifdef PH_RECORD_MAX_USAGE
        PH_FORMAT format[6];

        maxNetworkUsage = PhGetItemCircularBuffer_ULONG64(&PhMaxNetworkUsageHistory, Index);

        // \n%s (%lu): %s
        PhInitFormatC(&format[0], L'\n');
        PhInitFormatSR(&format[1], maxProcessRecord->ProcessName->sr);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(maxProcessRecord->ProcessId));
        PhInitFormatS(&format[4], L"): ");
        PhInitFormatSize(&format[5], maxNetworkUsage);
#else
        PH_FORMAT format[5];

        // \n%s (%lu)
        PhInitFormatC(&format[0], L'\n');
        PhInitFormatSR(&format[1], maxProcessRecord->ProcessName->sr);
        PhInitFormatS(&format[2], L" (");
        PhInitFormatU(&format[3], HandleToUlong(maxProcessRecord->ProcessId));
        PhInitFormatC(&format[4], L')');
#endif

        maxUsageString = PhFormat(format, RTL_NUMBER_OF(format), 128);

        PhDereferenceProcessRecord(maxProcessRecord);

        return maxUsageString;
    }

    return PhReferenceEmptyString();
}

