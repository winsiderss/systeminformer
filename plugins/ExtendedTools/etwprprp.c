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

static RECT NormalGraphTextMargin = { 5, 5, 5, 5 };
static RECT NormalGraphTextPadding = { 3, 3, 3, 3 };

typedef struct _ET_DISK_CONTEXT
{
    HWND WindowHandle;
    PET_PROCESS_BLOCK Block;
    PH_CALLBACK_REGISTRATION ProcessesUpdatedRegistration;
    BOOLEAN Enabled;
    LONG WindowDpi;
    LONG GraphMargin;
    LONG GraphHeaderInset;
    LONG GraphContentInset;
    LONG GraphGap;

    PH_LAYOUT_MANAGER LayoutManager;

    HWND DiskReadGroupBox;
    HWND DiskWriteGroupBox;
    HWND DiskReadGraphHandle;
    HWND DiskWriteGraphHandle;
    HWND PanelHandle;

    PH_GRAPH_STATE DiskReadGraphState;
    PH_GRAPH_STATE DiskWriteGraphState;
} ET_DISK_CONTEXT, *PET_DISK_CONTEXT;

typedef struct _ET_NET_CONTEXT
{
    HWND WindowHandle;
    PET_PROCESS_BLOCK Block;
    PH_CALLBACK_REGISTRATION ProcessesUpdatedRegistration;
    BOOLEAN Enabled;
    LONG WindowDpi;
    LONG GraphMargin;
    LONG GraphHeaderInset;
    LONG GraphContentInset;
    LONG GraphGap;

    PH_LAYOUT_MANAGER LayoutManager;

    HWND NetworkSendGroupBox;
    HWND NetworkReceiveGroupBox;
    HWND NetworkSendGraphHandle;
    HWND NetworkReceiveGraphHandle;
    HWND PanelHandle;

    PH_GRAPH_STATE NetworkSendGraphState;
    PH_GRAPH_STATE NetworkReceiveGraphState;
} ET_NET_CONTEXT, *PET_NET_CONTEXT;

INT_PTR CALLBACK EtwDiskNetworkPanelDialogProc(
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

            PhSetWindowStyle(WindowHandle, WS_CLIPSIBLINGS | WS_CLIPCHILDREN, WS_CLIPSIBLINGS | WS_CLIPCHILDREN);

            if (groupBoxHandle = GetDlgItem(WindowHandle, IDC_ZGROUPBOX_V))
            {
                SetWindowPos(groupBoxHandle, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
                PhSetWindowStyle(groupBoxHandle, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
                PhInitializeThemeWindowGroupBoxEx(groupBoxHandle);
            }

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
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

VOID EtwDiskUpdateWindowDpi(
    _In_ PET_DISK_CONTEXT Context
    )
{
    Context->WindowDpi = PhGetWindowDpi(Context->WindowHandle);
    Context->GraphMargin = PhScaleToDisplay(13, Context->WindowDpi);
    Context->GraphHeaderInset = PhScaleToDisplay(20, Context->WindowDpi);
    Context->GraphContentInset = PhScaleToDisplay(10, Context->WindowDpi);
    Context->GraphGap = PhScaleToDisplay(3, Context->WindowDpi);
    PhLayoutManagerUpdate(&Context->LayoutManager, Context->WindowDpi);
    PhLayoutManagerLayout(&Context->LayoutManager);
}

VOID EtwNetworkUpdateWindowDpi(
    _In_ PET_NET_CONTEXT Context
    )
{
    Context->WindowDpi = PhGetWindowDpi(Context->WindowHandle);
    Context->GraphMargin = PhScaleToDisplay(13, Context->WindowDpi);
    Context->GraphHeaderInset = PhScaleToDisplay(20, Context->WindowDpi);
    Context->GraphContentInset = PhScaleToDisplay(10, Context->WindowDpi);
    Context->GraphGap = PhScaleToDisplay(3, Context->WindowDpi);
    PhLayoutManagerUpdate(&Context->LayoutManager, Context->WindowDpi);
    PhLayoutManagerLayout(&Context->LayoutManager);
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtwDiskGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PET_DISK_CONTEXT context = (PET_DISK_CONTEXT)Context;
    NMHDR *header = (NMHDR *)Parameter1;

    switch (header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            if (header->hwndFrom == context->DiskReadGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->DiskReadGraphState, getDrawInfo, context->Block->DiskReadHistory.Count);

                if (!context->DiskReadGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        PhCopyConvertCircularBufferULONG64(&context->Block->DiskReadHistory, context->DiskReadGraphState.Data1, drawInfo->LineDataCount);
                        max = PhMaxMemorySingles(context->DiskReadGraphState.Data1, drawInfo->LineDataCount);
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->DiskReadGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG64(&context->Block->DiskReadHistory, i);

                            if (max < data)
                                max = data;
                        }
                    }

                    // Minimum scaling of 1 MB.
                    //if (max < 1024 * 1024)
                    //    max = 1024 * 1024;

                    if (max != 0)
                    {
                        // Scale the data.

                        PhDivideSinglesBySingle(
                            context->DiskReadGraphState.Data1,
                            max,
                            drawInfo->LineDataCount
                            );
                    }

                    drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                    drawInfo->LabelYFunctionParameter = max;

                    context->DiskReadGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // R: %s, W: %s
                    PhInitFormatS(&format[0], L"R: ");
                    PhInitFormatSize(&format[1], context->Block->CurrentDiskRead);

                    PhMoveReference(&context->DiskReadGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->DiskReadGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->DiskReadGraphState.Text->sr,
                        &NormalGraphTextMargin,
                        &NormalGraphTextPadding,
                        PH_ALIGN_TOP | PH_ALIGN_LEFT
                        );
                }
                else
                {
                    drawInfo->Text.Buffer = NULL;
                }
            }
            else if (header->hwndFrom == context->DiskWriteGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->DiskWriteGraphState, getDrawInfo, context->Block->DiskWriteHistory.Count);

                if (!context->DiskWriteGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        PhCopyConvertCircularBufferULONG64(&context->Block->DiskWriteHistory, context->DiskWriteGraphState.Data1, drawInfo->LineDataCount);
                        max = PhMaxMemorySingles(context->DiskWriteGraphState.Data1, drawInfo->LineDataCount);
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->DiskWriteGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG64(&context->Block->DiskWriteHistory, i);

                            if (max < data)
                                max = data;
                        }
                    }

                    // Minimum scaling of 1 MB.
                    //if (max < 1024 * 1024)
                    //    max = 1024 * 1024;

                    if (max != 0)
                    {
                        // Scale the data.

                        PhDivideSinglesBySingle(
                            context->DiskWriteGraphState.Data1,
                            max,
                            drawInfo->LineDataCount
                            );
                    }

                    drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                    drawInfo->LabelYFunctionParameter = max;

                    context->DiskWriteGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // R: %s, W: %s
                    PhInitFormatS(&format[0], L"W: ");
                    PhInitFormatSize(&format[1], context->Block->CurrentDiskWrite);

                    PhMoveReference(&context->DiskWriteGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->DiskWriteGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->DiskWriteGraphState.Text->sr,
                        &NormalGraphTextMargin,
                        &NormalGraphTextPadding,
                        PH_ALIGN_TOP | PH_ALIGN_LEFT
                        );
                }
                else
                {
                    drawInfo->Text.Buffer = NULL;
                }
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (header->hwndFrom == context->DiskReadGraphHandle)
                {
                    if (context->DiskReadGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG64 diskRead;
                        PH_FORMAT format[4];

                        diskRead = PhGetItemCircularBuffer_ULONG64(
                            &context->Block->DiskReadHistory,
                            getTooltipText->Index
                            );

                        // R: %s\nW: %s\n%s
                        PhInitFormatS(&format[0], L"R: ");
                        PhInitFormatSize(&format[1], diskRead);
                        PhInitFormatC(&format[2], L'\n');
                        PhInitFormatSR(&format[3], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->DiskReadGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->DiskReadGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->DiskWriteGraphHandle)
                {
                    if (context->DiskWriteGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG64 diskWrite;
                        PH_FORMAT format[4];

                        diskWrite = PhGetItemCircularBuffer_ULONG64(
                            &context->Block->DiskWriteHistory,
                            getTooltipText->Index
                            );

                        // R: %s\nW: %s\n%s
                        PhInitFormatS(&format[0], L"W: ");
                        PhInitFormatSize(&format[1], diskWrite);
                        PhInitFormatC(&format[2], L'\n');
                        PhInitFormatSR(&format[3], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->DiskWriteGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->DiskWriteGraphState.TooltipText);
                }
            }
        }
        break;
    }

    return TRUE;
}

VOID EtwDiskGetGraphRects(
    _In_ PET_DISK_CONTEXT Context,
    _Out_writes_(2) RECT GroupRects[2],
    _Out_writes_(2) RECT GraphRects[2]
    )
{
    RECT clientRect;
    RECT panelRect;
    RECT margin;
    RECT innerMargin;
    LONG between;
    LONG graphWidth;
    LONG graphHeight;

    margin.left = margin.top = margin.right = margin.bottom = Context->GraphMargin;
    innerMargin.left = innerMargin.right = innerMargin.bottom = Context->GraphContentInset;
    innerMargin.top = Context->GraphHeaderInset;
    between = Context->GraphGap;

    PhGetClientRect(Context->WindowHandle, &clientRect);

    // Limit the rectangle bottom to the top of the panel.
    if (Context->PanelHandle && PhGetWindowRect(Context->PanelHandle, &panelRect))
    {
        MapWindowRect(NULL, Context->WindowHandle, &panelRect);
        clientRect.bottom = panelRect.top + 10; // +10 removing extra spacing
    }

    graphWidth = clientRect.right - margin.left - margin.right;
    graphHeight = (clientRect.bottom - margin.top - margin.bottom - between * 2) / 2;

    for (ULONG i = 0; i < 2; i++)
    {
        GroupRects[i].left = margin.left;
        GroupRects[i].top = margin.top + (graphHeight + between) * i;
        GroupRects[i].right = GroupRects[i].left + graphWidth;
        GroupRects[i].bottom = GroupRects[i].top + graphHeight;

        GraphRects[i].left = GroupRects[i].left + innerMargin.left;
        GraphRects[i].top = GroupRects[i].top + innerMargin.top;
        GraphRects[i].right = GroupRects[i].right - innerMargin.right;
        GraphRects[i].bottom = GroupRects[i].bottom - innerMargin.bottom;
    }
}

VOID EtwDiskCreateGraphs(
    _In_ PET_DISK_CONTEXT Context
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    RECT groupRects[2];
    RECT graphRects[2];

    EtwDiskGetGraphRects(Context, groupRects, graphRects);

    RtlZeroMemory(&graphCreateParams, sizeof(PH_GRAPH_CREATEPARAMS));
    graphCreateParams.Size = sizeof(PH_GRAPH_CREATEPARAMS);
    graphCreateParams.Callback = EtwDiskGraphMessageCallback;
    graphCreateParams.Context = Context;

    Context->DiskReadGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->DiskReadGraphHandle, TRUE);

    Context->DiskWriteGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->DiskWriteGraphHandle, TRUE);
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtwNetworkGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PET_NET_CONTEXT context = (PET_NET_CONTEXT)Context;
    NMHDR *header = (NMHDR *)Parameter1;

    switch (header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            if (header->hwndFrom == context->NetworkReceiveGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_READ_OTHER), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->NetworkReceiveGraphState, getDrawInfo, context->Block->NetworkReceiveHistory.Count);

                if (!context->NetworkReceiveGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        PhCopyConvertCircularBufferULONG64(&context->Block->NetworkReceiveHistory, context->NetworkReceiveGraphState.Data1, drawInfo->LineDataCount);
                        max = PhMaxMemorySingles(context->NetworkReceiveGraphState.Data1, drawInfo->LineDataCount);
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->NetworkReceiveGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG64(&context->Block->NetworkReceiveHistory, i);

                            if (max < data)
                                max = data;
                        }
                    }

                    // Minimum scaling of 1 MB.
                    //if (max < 1024 * 1024)
                    //    max = 1024 * 1024;

                    if (max != 0)
                    {
                        // Scale the data.

                        PhDivideSinglesBySingle(
                            context->NetworkReceiveGraphState.Data1,
                            max,
                            drawInfo->LineDataCount
                            );
                    }

                    drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                    drawInfo->LabelYFunctionParameter = max;

                    context->NetworkReceiveGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // R: %s, W: %s
                    PhInitFormatS(&format[0], L"R: ");
                    PhInitFormatSize(&format[1], context->Block->CurrentNetworkReceive);

                    PhMoveReference(&context->NetworkReceiveGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->NetworkReceiveGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->NetworkReceiveGraphState.Text->sr,
                        &NormalGraphTextMargin,
                        &NormalGraphTextPadding,
                        PH_ALIGN_TOP | PH_ALIGN_LEFT
                        );
                }
                else
                {
                    drawInfo->Text.Buffer = NULL;
                }
            }
            else if (header->hwndFrom == context->NetworkSendGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | PH_GRAPH_LABEL_MAX_Y;
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->NetworkSendGraphState, getDrawInfo, context->Block->NetworkSendHistory.Count);

                if (!context->NetworkSendGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        PhCopyConvertCircularBufferULONG64(&context->Block->NetworkSendHistory, context->NetworkSendGraphState.Data1, drawInfo->LineDataCount);
                        max = PhMaxMemorySingles(context->NetworkSendGraphState.Data1, drawInfo->LineDataCount);
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->NetworkSendGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG64(&context->Block->NetworkSendHistory, i);

                            if (max < data)
                                max = data;
                        }
                    }

                    // Minimum scaling of 1 MB.
                    //if (max < 1024 * 1024)
                    //    max = 1024 * 1024;

                    if (max != 0)
                    {
                        // Scale the data.

                        PhDivideSinglesBySingle(
                            context->NetworkSendGraphState.Data1,
                            max,
                            drawInfo->LineDataCount
                            );
                    }

                    drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                    drawInfo->LabelYFunctionParameter = max;

                    context->NetworkSendGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // R: %s, S: %s
                    PhInitFormatS(&format[0], L"S: ");
                    PhInitFormatSize(&format[1], context->Block->CurrentNetworkSend);

                    PhMoveReference(&context->NetworkSendGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->NetworkSendGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->NetworkSendGraphState.Text->sr,
                        &NormalGraphTextMargin,
                        &NormalGraphTextPadding,
                        PH_ALIGN_TOP | PH_ALIGN_LEFT
                        );
                }
                else
                {
                    drawInfo->Text.Buffer = NULL;
                }
            }
        }
        break;
    case GCN_GETTOOLTIPTEXT:
        {
            PPH_GRAPH_GETTOOLTIPTEXT getTooltipText = (PPH_GRAPH_GETTOOLTIPTEXT)header;

            if (getTooltipText->Index < getTooltipText->TotalCount)
            {
                if (header->hwndFrom == context->NetworkReceiveGraphHandle)
                {
                    if (context->NetworkReceiveGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG64 networkReceive;
                        PH_FORMAT format[4];

                        networkReceive = PhGetItemCircularBuffer_ULONG64(
                            &context->Block->NetworkReceiveHistory,
                            getTooltipText->Index
                            );

                        // R: %s\nS: %s\n%s
                        PhInitFormatS(&format[0], L"R: ");
                        PhInitFormatSize(&format[1], networkReceive);
                        PhInitFormatC(&format[2], L'\n');
                        PhInitFormatSR(&format[3], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->NetworkReceiveGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->NetworkReceiveGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->NetworkSendGraphHandle)
                {
                    if (context->NetworkSendGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG64 networkSend;
                        PH_FORMAT format[4];

                        networkSend = PhGetItemCircularBuffer_ULONG64(
                            &context->Block->NetworkSendHistory,
                            getTooltipText->Index
                            );

                        // R: %s\nS: %s\n%s
                        PhInitFormatS(&format[0], L"S: ");
                        PhInitFormatSize(&format[1], networkSend);
                        PhInitFormatC(&format[2], L'\n');
                        PhInitFormatSR(&format[3], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->NetworkSendGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->NetworkSendGraphState.TooltipText);
                }
            }
        }
        break;
    }

    return TRUE;
}

VOID EtwNetworkGetGraphRects(
    _In_ PET_NET_CONTEXT Context,
    _Out_writes_(2) RECT GroupRects[2],
    _Out_writes_(2) RECT GraphRects[2]
    )
{
    RECT clientRect;
    RECT panelRect;
    RECT margin;
    RECT innerMargin;
    LONG between;
    LONG graphWidth;
    LONG graphHeight;

    margin.left = margin.top = margin.right = margin.bottom = Context->GraphMargin;
    innerMargin.left = innerMargin.right = innerMargin.bottom = Context->GraphContentInset;
    innerMargin.top = Context->GraphHeaderInset;
    between = Context->GraphGap;

    PhGetClientRect(Context->WindowHandle, &clientRect);

    // Limit the rectangle bottom to the top of the panel.
    if (Context->PanelHandle && PhGetWindowRect(Context->PanelHandle, &panelRect))
    {
        MapWindowRect(NULL, Context->WindowHandle, &panelRect);
        clientRect.bottom = panelRect.top + 10; // +10 removing extra spacing
    }

    graphWidth = clientRect.right - margin.left - margin.right;
    graphHeight = (clientRect.bottom - margin.top - margin.bottom - between * 2) / 2;

    for (ULONG i = 0; i < 2; i++)
    {
        GroupRects[i].left = margin.left;
        GroupRects[i].top = margin.top + (graphHeight + between) * i;
        GroupRects[i].right = GroupRects[i].left + graphWidth;
        GroupRects[i].bottom = GroupRects[i].top + graphHeight;

        GraphRects[i].left = GroupRects[i].left + innerMargin.left;
        GraphRects[i].top = GroupRects[i].top + innerMargin.top;
        GraphRects[i].right = GroupRects[i].right - innerMargin.right;
        GraphRects[i].bottom = GroupRects[i].bottom - innerMargin.bottom;
    }
}

VOID EtwNetworkCreateGraphs(
    _In_ PET_NET_CONTEXT Context
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    RECT groupRects[2];
    RECT graphRects[2];

    EtwNetworkGetGraphRects(Context, groupRects, graphRects);

    RtlZeroMemory(&graphCreateParams, sizeof(PH_GRAPH_CREATEPARAMS));
    graphCreateParams.Size = sizeof(PH_GRAPH_CREATEPARAMS);
    graphCreateParams.Callback = EtwNetworkGraphMessageCallback;
    graphCreateParams.Context = Context;

    Context->NetworkSendGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->NetworkSendGraphHandle, TRUE);

    Context->NetworkReceiveGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->NetworkReceiveGraphHandle, TRUE);
}

VOID EtwDiskCreatePanel(
    _In_ PET_DISK_CONTEXT Context
    )
{
    RECT margin;

    Context->PanelHandle = PhCreateDialog(
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_PROCDISK_PANEL),
        Context->WindowHandle,
        EtwDiskNetworkPanelDialogProc,
        Context
        );

    SetWindowPos(
        Context->PanelHandle,
        NULL,
        10, 0, 0, 0,
        SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOSIZE | SWP_NOZORDER
        );

    ShowWindow(Context->PanelHandle, SW_SHOW);
    PhUpdateWindow(Context->PanelHandle);

    margin.left = 0;
    margin.top = 0;
    margin.right = 0;
    margin.bottom = 10;
    MapDialogRect(Context->WindowHandle, &margin);

    PhAddLayoutItemEx(
        &Context->LayoutManager,
        Context->PanelHandle,
        NULL,
        PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT,
        &margin
        );

    SendMessage(Context->WindowHandle, WM_SIZE, 0, 0);
}

VOID EtwNetworkCreatePanel(
    _In_ PET_NET_CONTEXT Context
    )
{
    RECT margin;

    Context->PanelHandle = PhCreateDialog(
        PluginInstance->DllBase,
        MAKEINTRESOURCE(IDD_PROCNET_PANEL),
        Context->WindowHandle,
        EtwDiskNetworkPanelDialogProc,
        Context
        );

    SetWindowPos(
        Context->PanelHandle,
        NULL,
        10, 0, 0, 0,
        SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOSIZE | SWP_NOZORDER
        );

    ShowWindow(Context->PanelHandle, SW_SHOW);
    PhUpdateWindow(Context->PanelHandle);

    margin.left = 0;
    margin.top = 0;
    margin.right = 0;
    margin.bottom = 10;
    MapDialogRect(Context->WindowHandle, &margin);

    PhAddLayoutItemEx(
        &Context->LayoutManager,
        Context->PanelHandle,
        NULL,
        PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT,
        &margin
        );

    SendMessage(Context->WindowHandle, WM_SIZE, 0, 0);
}

VOID EtwDiskLayoutGraphs(
    _In_ PET_DISK_CONTEXT Context
    )
{
    HDWP deferHandle;
    RECT groupRects[2];
    RECT graphRects[2];

    PhLayoutManagerLayout(&Context->LayoutManager);

    Context->DiskReadGraphState.Valid = FALSE;
    Context->DiskReadGraphState.TooltipIndex = ULONG_MAX;
    Context->DiskWriteGraphState.Valid = FALSE;
    Context->DiskWriteGraphState.TooltipIndex = ULONG_MAX;

    EtwDiskGetGraphRects(Context, groupRects, graphRects);

    deferHandle = BeginDeferWindowPos(4);

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->DiskReadGroupBox,
        NULL,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->DiskReadGraphHandle,
        NULL,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->DiskWriteGroupBox,
        NULL,
        groupRects[1].left,
        groupRects[1].top,
        groupRects[1].right - groupRects[1].left,
        groupRects[1].bottom - groupRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->DiskWriteGraphHandle,
        NULL,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    EndDeferWindowPos(deferHandle);
}

VOID EtwNetworkLayoutGraphs(
    _In_ PET_NET_CONTEXT Context
    )
{
    HDWP deferHandle;
    RECT groupRects[2];
    RECT graphRects[2];

    PhLayoutManagerLayout(&Context->LayoutManager);

    Context->NetworkSendGraphState.Valid = FALSE;
    Context->NetworkSendGraphState.TooltipIndex = ULONG_MAX;
    Context->NetworkReceiveGraphState.Valid = FALSE;
    Context->NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;

    EtwNetworkGetGraphRects(Context, groupRects, graphRects);

    deferHandle = BeginDeferWindowPos(4);

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NetworkReceiveGroupBox,
        NULL,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NetworkReceiveGraphHandle,
        NULL,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NetworkSendGroupBox,
        NULL,
        groupRects[1].left,
        groupRects[1].top,
        groupRects[1].right - groupRects[1].left,
        groupRects[1].bottom - groupRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NetworkSendGraphHandle,
        NULL,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    EndDeferWindowPos(deferHandle);
}

VOID EtwDiskUpdateGraphs(
    _In_ PET_DISK_CONTEXT Context
    )
{
    Context->DiskReadGraphState.Valid = FALSE;
    Context->DiskReadGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->DiskReadGraphHandle);

    Context->DiskWriteGraphState.Valid = FALSE;
    Context->DiskWriteGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->DiskWriteGraphHandle);
}

VOID EtwNetworkUpdateGraphs(
    _In_ PET_NET_CONTEXT Context
    )
{
    Context->NetworkReceiveGraphState.Valid = FALSE;
    Context->NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->NetworkReceiveGraphHandle);

    Context->NetworkSendGraphState.Valid = FALSE;
    Context->NetworkSendGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->NetworkSendGraphHandle);
}

VOID EtwDiskUpdatePanel(
    _Inout_ PET_DISK_CONTEXT Context
    )
{
    PET_PROCESS_BLOCK block = Context->Block;

    PhSetDialogItemText(Context->PanelHandle, IDC_ZREADS_V, PhaFormatUInt64(block->DiskReadCount, TRUE)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZREADBYTES_V, PhaFormatSize(block->DiskReadRawDelta.Value, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZREADBYTESDELTA_V, PhaFormatSize(block->DiskReadRawDelta.Delta, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZWRITES_V, PhaFormatUInt64(block->DiskWriteCount, TRUE)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZWRITEBYTES_V, PhaFormatSize(block->DiskWriteRawDelta.Value, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZWRITEBYTESDELTA_V, PhaFormatSize(block->DiskWriteRawDelta.Delta, ULONG_MAX)->Buffer);
}

VOID EtwNetworkUpdatePanel(
    _Inout_ PET_NET_CONTEXT Context
    )
{
    PET_PROCESS_BLOCK block = Context->Block;

    PhSetDialogItemText(Context->PanelHandle, IDC_ZRECEIVES_V, PhaFormatUInt64(block->NetworkReceiveCount, TRUE)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZRECEIVEBYTES_V, PhaFormatSize(block->NetworkReceiveRawDelta.Value, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZRECEIVEBYTESDELTA_V, PhaFormatSize(block->NetworkReceiveRawDelta.Delta, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZSENDS_V, PhaFormatUInt64(block->NetworkSendCount, TRUE)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZSENDBYTES_V, PhaFormatSize(block->NetworkSendRawDelta.Value, ULONG_MAX)->Buffer);
    PhSetDialogItemText(Context->PanelHandle, IDC_ZSENDBYTESDELTA_V, PhaFormatSize(block->NetworkSendRawDelta.Delta, ULONG_MAX)->Buffer);
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI EtwDiskUpdateHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PET_DISK_CONTEXT context = Context;

    if (context && context->WindowHandle && context->Enabled)
    {
        PostMessage(context->WindowHandle, WM_PH_UPDATE_DIALOG, 0, 0);
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI EtwNetworkUpdateHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PET_NET_CONTEXT context = Context;

    if (context && context->WindowHandle && context->Enabled)
    {
        PostMessage(context->WindowHandle, WM_PH_UPDATE_DIALOG, 0, 0);
    }
}

INT_PTR CALLBACK EtwDiskPageDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LPPROPSHEETPAGE propSheetPage;
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PET_DISK_CONTEXT context;

    if (PhPropPageDlgProcHeader(WindowHandle, WindowMessage, lParam, &propSheetPage, &propPageContext, &processItem))
    {
        context = propPageContext->Context;
    }
    else
    {
        return FALSE;
    }

    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            context = PhAllocateZero(sizeof(ET_DISK_CONTEXT));
            context->WindowHandle = WindowHandle;
            context->Block = EtGetProcessBlock(processItem);
            context->Enabled = TRUE;
            context->DiskReadGroupBox = GetDlgItem(WindowHandle, IDC_GROUPDISKREAD);
            context->DiskWriteGroupBox = GetDlgItem(WindowHandle, IDC_GROUPDISKWRITE);
            propPageContext->Context = context;

            PhInitializeLayoutManager(&context->LayoutManager, WindowHandle);

            PhInitializeGraphState(&context->DiskReadGraphState);
            PhInitializeGraphState(&context->DiskWriteGraphState);

            EtwDiskUpdateWindowDpi(context);
            EtwDiskCreateGraphs(context);
            EtwDiskCreatePanel(context);
            EtwDiskUpdatePanel(context);

            {
                PhSetWindowStyle(context->DiskReadGroupBox, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
                PhSetWindowStyle(context->DiskWriteGroupBox, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);

                SetWindowPos(context->DiskReadGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
                SetWindowPos(context->DiskWriteGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);

                PhInitializeThemeWindowGroupBoxEx(context->DiskReadGroupBox);
                PhInitializeThemeWindowGroupBoxEx(context->DiskWriteGroupBox);
            }

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                EtwDiskUpdateHandler,
                context,
                &context->ProcessesUpdatedRegistration
                );

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
        }
        break;
    case WM_DESTROY:
        {
            PhDeleteLayoutManager(&context->LayoutManager);

            PhDeleteGraphState(&context->DiskReadGraphState);
            PhDeleteGraphState(&context->DiskWriteGraphState);

            if (context->DiskReadGraphHandle)
                DestroyWindow(context->DiskReadGraphHandle);
            if (context->DiskWriteGraphHandle)
                DestroyWindow(context->DiskWriteGraphHandle);
            if (context->PanelHandle)
                DestroyWindow(context->PanelHandle);

            PhUnregisterCallback(PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent), &context->ProcessesUpdatedRegistration);
            PhFree(context);
        }
        break;
    case WM_SHOWWINDOW:
        {
            if (PhBeginPropPageLayout(WindowHandle, propPageContext))
                PhEndPropPageLayout(WindowHandle, propPageContext);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            EtwDiskUpdateWindowDpi(context);

            EtwDiskLayoutGraphs(context);
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case PSN_SETACTIVE:
                {
                    context->Enabled = TRUE;

                    context->DiskReadGraphState.Valid = FALSE;
                    context->DiskReadGraphState.TooltipIndex = ULONG_MAX;
                    context->DiskWriteGraphState.Valid = FALSE;
                    context->DiskWriteGraphState.TooltipIndex = ULONG_MAX;

                    if (context->DiskReadGraphHandle)
                        Graph_Draw(context->DiskReadGraphHandle);
                    if (context->DiskWriteGraphHandle)
                        Graph_Draw(context->DiskWriteGraphHandle);
                }
                break;
            case PSN_KILLACTIVE:
                context->Enabled = FALSE;
                break;
            }
        }
        break;
    case WM_PH_UPDATE_DIALOG:
        {
            if (!(processItem->State & PH_PROCESS_ITEM_REMOVED) && context->Enabled)
            {
                EtwDiskUpdateGraphs(context);
                EtwDiskUpdatePanel(context);
            }
        }
        break;
    case WM_SIZE:
        {
            EtwDiskLayoutGraphs(context);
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

INT_PTR CALLBACK EtwNetworkPageDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LPPROPSHEETPAGE propSheetPage;
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PET_NET_CONTEXT context;

    if (PhPropPageDlgProcHeader(WindowHandle, WindowMessage, lParam, &propSheetPage, &propPageContext, &processItem))
    {
        context = propPageContext->Context;
    }
    else
    {
        return FALSE;
    }

    switch (WindowMessage)
    {
    case WM_INITDIALOG:
        {
            context = PhAllocateZero(sizeof(ET_NET_CONTEXT));
            context->WindowHandle = WindowHandle;
            context->Block = EtGetProcessBlock(processItem);
            context->Enabled = TRUE;
            context->NetworkReceiveGroupBox  = GetDlgItem(WindowHandle, IDC_GROUPNETRECEIVE);
            context->NetworkSendGroupBox = GetDlgItem(WindowHandle, IDC_GROUPNETSEND);
            propPageContext->Context = context;

            PhInitializeLayoutManager(&context->LayoutManager, WindowHandle);

            PhInitializeGraphState(&context->NetworkReceiveGraphState);
            PhInitializeGraphState(&context->NetworkSendGraphState);

            EtwNetworkUpdateWindowDpi(context);
            EtwNetworkCreateGraphs(context);
            EtwNetworkCreatePanel(context);
            EtwNetworkUpdatePanel(context);

            {
                PhSetWindowStyle(context->NetworkReceiveGroupBox, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);
                PhSetWindowStyle(context->NetworkSendGroupBox, WS_CLIPSIBLINGS, WS_CLIPSIBLINGS);

                SetWindowPos(context->NetworkReceiveGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
                SetWindowPos(context->NetworkSendGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);

                PhInitializeThemeWindowGroupBoxEx(context->NetworkReceiveGroupBox);
                PhInitializeThemeWindowGroupBoxEx(context->NetworkSendGroupBox);
            }

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                EtwNetworkUpdateHandler,
                context,
                &context->ProcessesUpdatedRegistration
                );

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
        }
        break;
    case WM_DESTROY:
        {
            PhDeleteLayoutManager(&context->LayoutManager);

            PhDeleteGraphState(&context->NetworkReceiveGraphState);
            PhDeleteGraphState(&context->NetworkSendGraphState);

            if (context->NetworkReceiveGraphHandle)
                DestroyWindow(context->NetworkReceiveGraphHandle);
            if (context->NetworkSendGraphHandle)
                DestroyWindow(context->NetworkSendGraphHandle);
            if (context->PanelHandle)
                DestroyWindow(context->PanelHandle);

            PhUnregisterCallback(PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent), &context->ProcessesUpdatedRegistration);
            PhFree(context);
        }
        break;
    case WM_SHOWWINDOW:
        {
            if (PhBeginPropPageLayout(WindowHandle, propPageContext))
                PhEndPropPageLayout(WindowHandle, propPageContext);
        }
        break;
    case WM_DPICHANGED_AFTERPARENT:
        {
            EtwNetworkUpdateWindowDpi(context);

            EtwNetworkLayoutGraphs(context);
        }
        break;
    case WM_NOTIFY:
        {
            LPNMHDR header = (LPNMHDR)lParam;

            switch (header->code)
            {
            case PSN_SETACTIVE:
                {
                    context->Enabled = TRUE;

                    context->NetworkReceiveGraphState.Valid = FALSE;
                    context->NetworkReceiveGraphState.TooltipIndex = ULONG_MAX;
                    context->NetworkSendGraphState.Valid = FALSE;
                    context->NetworkSendGraphState.TooltipIndex = ULONG_MAX;

                    if (context->NetworkReceiveGraphHandle)
                        Graph_Draw(context->NetworkReceiveGraphHandle);
                    if (context->NetworkSendGraphHandle)
                        Graph_Draw(context->NetworkSendGraphHandle);
                }
                break;
            case PSN_KILLACTIVE:
                context->Enabled = FALSE;
                break;
            }
        }
        break;
    case WM_PH_UPDATE_DIALOG:
        {
            if (!(processItem->State & PH_PROCESS_ITEM_REMOVED) && context->Enabled)
            {
                EtwNetworkUpdateGraphs(context);
                EtwNetworkUpdatePanel(context);
            }
        }
        break;
    case WM_SIZE:
        {
            EtwNetworkLayoutGraphs(context);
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

VOID EtProcessEtwPropertiesInitializing(
    _In_ PVOID Parameter
    )
{
    PPH_PLUGIN_PROCESS_PROPCONTEXT propContext = Parameter;

    PhAddProcessPropPage(
        propContext->PropContext,
        PhCreateProcessPropPageContextEx(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_PROCDISK), EtwDiskPageDlgProc, NULL)
        );

    PhAddProcessPropPage(
        propContext->PropContext,
        PhCreateProcessPropPageContextEx(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_PROCNET), EtwNetworkPageDlgProc, NULL)
        );
}
