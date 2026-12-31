/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2011
 *     dmex    2015-2026
 *     jxy-s   2024
 *
 */

#include "exttools.h"

typedef struct _ET_NPU_CONTEXT
{
    HWND WindowHandle;
    //HWND PanelHandle;
    //HWND DetailsHandle;

    PET_PROCESS_BLOCK Block;
    PH_CALLBACK_REGISTRATION ProcessesUpdatedRegistration;
    BOOLEAN Enabled;
    LONG WindowDpi;
    LONG GraphMargin;
    LONG GraphHeaderInset;
    LONG GraphContentInset;
    LONG GraphGap;
    //PH_LAYOUT_MANAGER LayoutManager;

    HWND NpuGroupBox;
    HWND MemGroupBox;
    HWND SharedGroupBox;
    HWND CommittedGroupBox;

    HWND NpuGraphHandle;
    HWND MemGraphHandle;
    HWND SharedGraphHandle;
    HWND CommittedGraphHandle;

    PH_GRAPH_STATE NpuGraphState;
    PH_GRAPH_STATE MemoryGraphState;
    PH_GRAPH_STATE MemorySharedGraphState;
    PH_GRAPH_STATE NpuCommittedGraphState;
} ET_NPU_CONTEXT, *PET_NPU_CONTEXT;

static RECT NormalGraphTextMargin = { 5, 5, 5, 5 };
static RECT NormalGraphTextPadding = { 3, 3, 3, 3 };

VOID NpuPropUpdateWindowDpi(
    _In_ PET_NPU_CONTEXT Context
    )
{
    Context->WindowDpi = PhGetWindowDpi(Context->WindowHandle);
    Context->GraphMargin = PhScaleToDisplay(13, Context->WindowDpi);
    Context->GraphHeaderInset = PhScaleToDisplay(20, Context->WindowDpi);
    Context->GraphContentInset = PhScaleToDisplay(10, Context->WindowDpi);
    Context->GraphGap = PhScaleToDisplay(3, Context->WindowDpi);
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN NpuPropGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PET_NPU_CONTEXT context = (PET_NPU_CONTEXT)Context;
    NMHDR *header = (NMHDR *)Parameter1;

    switch (header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            if (header->hwndFrom == context->NpuGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | (EtEnableScaleText ? PH_GRAPH_LABEL_MAX_Y : 0);
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_CPU_KERNEL), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->NpuGraphState, getDrawInfo, context->Block->NpuHistory.Count);

                if (!context->NpuGraphState.Valid)
                {
                    PhCopyCircularBuffer_FLOAT(&context->Block->NpuHistory, context->NpuGraphState.Data1, drawInfo->LineDataCount);

                    if (EtEnableScaleGraph)
                    {
                        FLOAT max = 0;

                        if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                        {
                            max = PhMaxMemorySingles(context->NpuGraphState.Data1, drawInfo->LineDataCount);
                        }
                        else
                        {
                            for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                            {
                                FLOAT data = context->NpuGraphState.Data1[i];

                                if (max < data)
                                    max = data;
                            }
                        }

                        if (max != 0)
                        {
                            PhDivideSinglesBySingle(context->NpuGraphState.Data1, max, drawInfo->LineDataCount);
                        }

                        drawInfo->LabelYFunction = PhSiDoubleLabelYFunction;
                        drawInfo->LabelYFunctionParameter = max;
                    }
                    else
                    {
                        if (EtEnableScaleText)
                        {
                            drawInfo->LabelYFunction = PhSiDoubleLabelYFunction;
                            drawInfo->LabelYFunctionParameter = 1.0f;
                        }
                    }

                    context->NpuGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // %.2f%%
                    PhInitFormatF(&format[0], context->Block->NpuCurrentUsage * 100, 2);
                    PhInitFormatC(&format[1], L'%');

                    PhMoveReference(&context->NpuGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->NpuGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->NpuGraphState.Text->sr,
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
            else if (header->hwndFrom == context->MemGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | (EtEnableScaleText ? PH_GRAPH_LABEL_MAX_Y : 0);
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_PHYSICAL), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->MemoryGraphState, getDrawInfo, context->Block->NpuMemoryHistory.Count);

                if (!context->MemoryGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtNpuDedicatedLimit != 0 && !EtEnableScaleGraph)
                    {
                        max = (FLOAT)EtNpuDedicatedLimit / PAGE_SIZE;
                    }

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        FLOAT data1;

                        PhCopyConvertCircularBufferULONG(&context->Block->NpuMemoryHistory, context->MemoryGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->MemoryGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data1;

                            context->MemoryGraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->NpuMemoryHistory, i);

                            if (max < data1)
                                max = data1;
                        }
                    }

                    if (max != 0)
                    {
                        PhDivideSinglesBySingle(context->MemoryGraphState.Data1, max, drawInfo->LineDataCount);
                    }

                    if (EtEnableScaleText)
                    {
                        drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                        drawInfo->LabelYFunctionParameter = max * PAGE_SIZE;
                    }

                    context->MemoryGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;

                    PhMoveReference(&context->MemoryGraphState.Text, PhFormatSize(
                        UInt32x32To64(context->Block->NpuCurrentMemUsage, PAGE_SIZE), ULONG_MAX));

                    hdc = Graph_GetBufferedContext(context->MemGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->MemoryGraphState.Text->sr,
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
            else if (header->hwndFrom == context->SharedGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | (EtEnableScaleText ? PH_GRAPH_LABEL_MAX_Y : 0);
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_IO_WRITE), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->MemorySharedGraphState, getDrawInfo, context->Block->NpuMemorySharedHistory.Count);

                if (!context->MemorySharedGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtNpuSharedLimit != 0 && !EtEnableScaleGraph)
                    {
                        max = (FLOAT)EtNpuSharedLimit / PAGE_SIZE;
                    }

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        FLOAT data1;

                        PhCopyConvertCircularBufferULONG(&context->Block->NpuMemorySharedHistory, context->MemorySharedGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->MemorySharedGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->MemorySharedGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->NpuMemorySharedHistory, i);

                            if (max < data)
                                max = data;
                        }
                    }

                    if (max != 0)
                    {
                        PhDivideSinglesBySingle(context->MemorySharedGraphState.Data1, max, drawInfo->LineDataCount);
                    }

                    if (EtEnableScaleText)
                    {
                        drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                        drawInfo->LabelYFunctionParameter = max * PAGE_SIZE;
                    }

                    context->MemorySharedGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;

                    PhMoveReference(&context->MemorySharedGraphState.Text, PhFormatSize(
                        UInt32x32To64(context->Block->NpuCurrentMemSharedUsage, PAGE_SIZE), ULONG_MAX));

                    hdc = Graph_GetBufferedContext(context->SharedGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->MemorySharedGraphState.Text->sr,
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
            else if (header->hwndFrom == context->CommittedGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | (EtEnableScaleText ? PH_GRAPH_LABEL_MAX_Y : 0);
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_PRIVATE), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->NpuCommittedGraphState, getDrawInfo, context->Block->NpuCommittedHistory.Count);

                if (!context->NpuCommittedGraphState.Valid)
                {
                    ULONG i;
                    FLOAT max = 0;

                    if (!EtEnableScaleGraph)
                    {
                        max = 1024 * 1024; // minimum scaling
                    }

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        FLOAT data1;

                        PhCopyConvertCircularBufferULONG(&context->Block->NpuCommittedHistory, context->NpuCommittedGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->NpuCommittedGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data1;

                            context->NpuCommittedGraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->NpuCommittedHistory, i);

                            if (max < data1)
                                max = data1;
                        }
                    }

                    if (max != 0)
                    {
                        PhDivideSinglesBySingle(context->NpuCommittedGraphState.Data1, max, drawInfo->LineDataCount);
                    }

                    if (EtEnableScaleText)
                    {
                        drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                        drawInfo->LabelYFunctionParameter = max * PAGE_SIZE;
                    }

                    context->NpuCommittedGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;

                    PhMoveReference(&context->NpuCommittedGraphState.Text, PhFormatSize(
                        UInt32x32To64(context->Block->NpuCurrentCommitUsage, PAGE_SIZE), ULONG_MAX));

                    hdc = Graph_GetBufferedContext(context->CommittedGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->NpuCommittedGraphState.Text->sr,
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
                if (header->hwndFrom == context->NpuGraphHandle)
                {
                    if (context->NpuGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        FLOAT gpuUsage;
                        PH_FORMAT format[3];

                        gpuUsage = PhGetItemCircularBuffer_FLOAT(
                            &context->Block->NpuHistory,
                            getTooltipText->Index
                            );

                        // %.2f%%\n%s
                        PhInitFormatF(&format[0], gpuUsage * 100, 2);
                        PhInitFormatS(&format[1], L"%\n");
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->NpuGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->NpuGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->MemGraphHandle)
                {
                    if (context->MemoryGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG gpuMemory;
                        PH_FORMAT format[3];

                        gpuMemory = PhGetItemCircularBuffer_ULONG(
                            &context->Block->NpuMemoryHistory,
                            getTooltipText->Index
                            );

                        // %s\n%s
                        PhInitFormatSize(&format[0], UInt32x32To64(gpuMemory, PAGE_SIZE));
                        PhInitFormatC(&format[1], L'\n');
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->MemoryGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->MemoryGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->SharedGraphHandle)
                {
                    if (context->MemorySharedGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG gpuSharedMemory;
                        PH_FORMAT format[3];

                        gpuSharedMemory = PhGetItemCircularBuffer_ULONG(
                            &context->Block->NpuMemorySharedHistory,
                            getTooltipText->Index
                            );

                        // %s\n%s
                        PhInitFormatSize(&format[0], UInt32x32To64(gpuSharedMemory, PAGE_SIZE));
                        PhInitFormatC(&format[1], L'\n');
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->MemorySharedGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->MemorySharedGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->CommittedGraphHandle)
                {
                    if (context->NpuCommittedGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG gpuCommitMemory;
                        PH_FORMAT format[3];

                        gpuCommitMemory = PhGetItemCircularBuffer_ULONG(
                            &context->Block->NpuCommittedHistory,
                            getTooltipText->Index
                            );

                        // %s\n%s
                        PhInitFormatSize(&format[0], UInt32x32To64(gpuCommitMemory, PAGE_SIZE));
                        PhInitFormatC(&format[1], L'\n');
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->NpuCommittedGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->NpuCommittedGraphState.TooltipText);
                }
            }
        }
        break;
    }

    return TRUE;
}

VOID NpuPropGetGraphRects(
    _In_ PET_NPU_CONTEXT Context,
    _Out_writes_(4) RECT GroupRects[4],
    _Out_writes_(4) RECT GraphRects[4]
    )
{
    RECT clientRect;
    RECT margin;
    RECT innerMargin;
    LONG between;
    ULONG graphWidth;
    ULONG graphHeight;

    margin.left = margin.top = margin.right = margin.bottom = Context->GraphMargin;
    innerMargin.left = innerMargin.right = innerMargin.bottom = Context->GraphContentInset;
    innerMargin.top = Context->GraphHeaderInset;
    between = Context->GraphGap;

    PhGetClientRect(Context->WindowHandle, &clientRect);

    graphWidth = clientRect.right - margin.left - margin.right;
    graphHeight = (clientRect.bottom - margin.top - margin.bottom - between * 3) / 4;

    for (ULONG i = 0; i < 4; i++)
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

VOID NpuPropCreateGraphs(
    _In_ PET_NPU_CONTEXT Context
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    HFONT fontHandle;
    RECT groupRects[4];
    RECT graphRects[4];

    NpuPropGetGraphRects(Context, groupRects, graphRects);

    fontHandle = GetWindowFont(Context->WindowHandle);

    Context->NpuGroupBox = PhCreateWindow(
        WC_BUTTON,
        L"NPU",
        WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | BS_GROUPBOX,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        Context->WindowHandle,
        (HMENU)IDC_GROUPNPU,
        NULL,
        NULL
        );
    SetWindowFont(Context->NpuGroupBox, fontHandle, FALSE);

    Context->MemGroupBox = PhCreateWindow(
        WC_BUTTON,
        L"Dedicated memory",
        WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | BS_GROUPBOX,
        groupRects[1].left,
        groupRects[1].top,
        groupRects[1].right - groupRects[1].left,
        groupRects[1].bottom - groupRects[1].top,
        Context->WindowHandle,
        (HMENU)IDC_GROUPMEM,
        NULL,
        NULL
        );
    SetWindowFont(Context->MemGroupBox, fontHandle, FALSE);

    Context->SharedGroupBox = PhCreateWindow(
        WC_BUTTON,
        L"Shared memory",
        WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | BS_GROUPBOX,
        groupRects[2].left,
        groupRects[2].top,
        groupRects[2].right - groupRects[2].left,
        groupRects[2].bottom - groupRects[2].top,
        Context->WindowHandle,
        (HMENU)IDC_GROUPSHARED,
        NULL,
        NULL
        );
    SetWindowFont(Context->SharedGroupBox, fontHandle, FALSE);

    Context->CommittedGroupBox = PhCreateWindow(
        WC_BUTTON,
        L"Commit memory",
        WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | BS_GROUPBOX,
        groupRects[3].left,
        groupRects[3].top,
        groupRects[3].right - groupRects[3].left,
        groupRects[3].bottom - groupRects[3].top,
        Context->WindowHandle,
        (HMENU)IDC_GROUPCOMMIT,
        NULL,
        NULL
        );
    SetWindowFont(Context->CommittedGroupBox, fontHandle, FALSE);

    RtlZeroMemory(&graphCreateParams, sizeof(PH_GRAPH_CREATEPARAMS));
    graphCreateParams.Size = sizeof(PH_GRAPH_CREATEPARAMS);
    graphCreateParams.Callback = NpuPropGraphMessageCallback;
    graphCreateParams.Context = Context;

    Context->NpuGraphHandle = PhCreateWindow(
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
    Graph_SetTooltip(Context->NpuGraphHandle, TRUE);

    Context->MemGraphHandle = PhCreateWindow(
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
    Graph_SetTooltip(Context->MemGraphHandle, TRUE);

    Context->SharedGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[2].left,
        graphRects[2].top,
        graphRects[2].right - graphRects[2].left,
        graphRects[2].bottom - graphRects[2].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->SharedGraphHandle, TRUE);

    Context->CommittedGraphHandle = PhCreateWindow(
        PH_GRAPH_CLASSNAME,
        NULL,
        WS_VISIBLE | WS_CHILD | WS_BORDER | WS_CLIPSIBLINGS,
        graphRects[3].left,
        graphRects[3].top,
        graphRects[3].right - graphRects[3].left,
        graphRects[3].bottom - graphRects[3].top,
        Context->WindowHandle,
        NULL,
        NULL,
        &graphCreateParams
        );
    Graph_SetTooltip(Context->CommittedGraphHandle, TRUE);
}

VOID NpuPropCreatePanel(
    _In_ PET_NPU_CONTEXT Context
    )
{
    RECT margin;

    //Context->PanelHandle = PhCreateDialog(
    //    PluginInstance->DllBase,
    //    MAKEINTRESOURCE(IDD_PROCNPU_PANEL),
    //    Context->WindowHandle,
    //    NpuPanelDialogProc,
    //    Context
    //    );
    //
    //SetWindowPos(
    //    Context->PanelHandle,
    //    NULL,
    //    10, 0, 0, 0,
    //    SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOSIZE | SWP_NOZORDER
    //    );
    //
    //ShowWindow(Context->PanelHandle, SW_SHOW);

    margin.left = 0;
    margin.top = 0;
    margin.right = 0;
    margin.bottom = 10;
    MapDialogRect(Context->WindowHandle, &margin);

    //PhAddLayoutItemEx(
    //    &Context->LayoutManager,
    //    Context->PanelHandle,
    //    NULL,
    //    PH_ANCHOR_BOTTOM | PH_ANCHOR_LEFT,
    //    margin
    //    );

    SendMessage(Context->WindowHandle, WM_SIZE, 0, 0);
}

VOID NpuPropLayoutGraphs(
    _In_ PET_NPU_CONTEXT Context
    )
{
    HDWP deferHandle;
    RECT groupRects[4];
    RECT graphRects[4];

    Context->NpuGraphState.Valid = FALSE;
    Context->NpuGraphState.TooltipIndex = ULONG_MAX;
    Context->MemoryGraphState.Valid = FALSE;
    Context->MemoryGraphState.TooltipIndex = ULONG_MAX;
    Context->MemorySharedGraphState.Valid = FALSE;
    Context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
    Context->NpuCommittedGraphState.Valid = FALSE;
    Context->NpuCommittedGraphState.TooltipIndex = ULONG_MAX;

    NpuPropGetGraphRects(Context, groupRects, graphRects);

    deferHandle = BeginDeferWindowPos(8);

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NpuGroupBox,
        NULL,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->NpuGraphHandle,
        NULL,
        graphRects[0].left,
        graphRects[0].top,
        graphRects[0].right - graphRects[0].left,
        graphRects[0].bottom - graphRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->MemGroupBox,
        NULL,
        groupRects[1].left,
        groupRects[1].top,
        groupRects[1].right - groupRects[1].left,
        groupRects[1].bottom - groupRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->MemGraphHandle,
        NULL,
        graphRects[1].left,
        graphRects[1].top,
        graphRects[1].right - graphRects[1].left,
        graphRects[1].bottom - graphRects[1].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->SharedGroupBox,
        NULL,
        groupRects[2].left,
        groupRects[2].top,
        groupRects[2].right - groupRects[2].left,
        groupRects[2].bottom - groupRects[2].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->SharedGraphHandle,
        NULL,
        graphRects[2].left,
        graphRects[2].top,
        graphRects[2].right - graphRects[2].left,
        graphRects[2].bottom - graphRects[2].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->CommittedGroupBox,
        NULL,
        groupRects[3].left,
        groupRects[3].top,
        groupRects[3].right - groupRects[3].left,
        groupRects[3].bottom - groupRects[3].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->CommittedGraphHandle,
        NULL,
        graphRects[3].left,
        graphRects[3].top,
        graphRects[3].right - graphRects[3].left,
        graphRects[3].bottom - graphRects[3].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );

    EndDeferWindowPos(deferHandle);
}

VOID NpuPropUpdateGraphs(
    _In_ PET_NPU_CONTEXT Context
    )
{
    Context->NpuGraphState.Valid = FALSE;
    Context->NpuGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->NpuGraphHandle);

    Context->MemoryGraphState.Valid = FALSE;
    Context->MemoryGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->MemGraphHandle);

    Context->MemorySharedGraphState.Valid = FALSE;
    Context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->SharedGraphHandle);

    Context->NpuCommittedGraphState.Valid = FALSE;
    Context->NpuCommittedGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->CommittedGraphHandle);
}

//VOID NpuPropUpdatePanel(
//    _Inout_ PET_NPU_CONTEXT Context
//    )
//{
//    PET_PROCESS_BLOCK block = Context->Block;
//    WCHAR runningTimeString[PH_TIMESPAN_STR_LEN_1] = L"N/A";
//
//    PhPrintTimeSpan(runningTimeString, block->NpuRunningTime * 10, PH_TIMESPAN_HMSM);
//    PhSetDialogItemText(Context->PanelHandle, IDC_ZRUNNINGTIME_V, runningTimeString);
//    PhSetDialogItemText(Context->PanelHandle, IDC_ZCONTEXTSWITCHES_V, PhaFormatUInt64(block->NpuContextSwitches, TRUE)->Buffer);
//
//    if (Context->DetailsHandle)
//    {
//        ET_PROCESS_NPU_STATISTICS processNpuStatistics;
//
//        if (Context->Block->ProcessItem->QueryHandle)
//            EtQueryProcessNpuStatistics(Context->Block->ProcessItem->QueryHandle, &processNpuStatistics);
//        else
//            RtlZeroMemory(&processNpuStatistics, sizeof(ET_PROCESS_NPU_STATISTICS));
//
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZDEDICATEDCOMMITTED_V, PhaFormatSize(processNpuStatistics.DedicatedCommitted, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSHAREDCOMMITTED_V, PhaFormatSize(processNpuStatistics.SharedCommitted, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZTOTALALLOCATED_V, PhaFormatSize(processNpuStatistics.BytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZTOTALRESERVED_V, PhaFormatSize(processNpuStatistics.BytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZWRITECOMBINEDALLOCATED_V, PhaFormatSize(processNpuStatistics.WriteCombinedBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZWRITECOMBINEDRESERVED_V, PhaFormatSize(processNpuStatistics.WriteCombinedBytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZCACHEDALLOCATED_V, PhaFormatSize(processNpuStatistics.CachedBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZCACHEDRESERVED_V, PhaFormatSize(processNpuStatistics.CachedBytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSECTIONALLOCATED_V, PhaFormatSize(processNpuStatistics.SectionBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSECTIONRESERVED_V, PhaFormatSize(processNpuStatistics.SectionBytesReserved, ULONG_MAX)->Buffer);
//    }
//}

VOID NTAPI NpuProcessesUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PET_NPU_CONTEXT context = Context;

    if (context && context->WindowHandle && context->Enabled)
    {
        PostMessage(context->WindowHandle, WM_PH_UPDATE_DIALOG, 0, 0);
    }
}

INT_PTR CALLBACK EtpNpuPageDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LPPROPSHEETPAGE propSheetPage;
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PET_NPU_CONTEXT context;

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
            PhSetWindowStyle(WindowHandle, WS_CLIPCHILDREN, WS_CLIPCHILDREN);

            context = PhAllocateZero(sizeof(ET_NPU_CONTEXT));
            context->WindowHandle = WindowHandle;
            context->Block = EtGetProcessBlock(processItem);
            context->Enabled = TRUE;
            propPageContext->Context = context;

            //PhInitializeLayoutManager(&context->LayoutManager, WindowHandle);

            PhInitializeGraphState(&context->NpuGraphState);
            PhInitializeGraphState(&context->MemoryGraphState);
            PhInitializeGraphState(&context->MemorySharedGraphState);
            PhInitializeGraphState(&context->NpuCommittedGraphState);

            NpuPropUpdateWindowDpi(context);
            NpuPropCreateGraphs(context);
            NpuPropCreatePanel(context);

            SetWindowPos(context->NpuGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->MemGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->SharedGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->CommittedGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);

            PhInitializeThemeWindowGroupBoxEx(context->NpuGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->MemGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->SharedGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->CommittedGroupBox);

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                NpuProcessesUpdatedHandler,
                context,
                &context->ProcessesUpdatedRegistration
                );

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
        }
        break;
    case WM_DESTROY:
        {
            //PhDeleteLayoutManager(&context->LayoutManager);

            PhDeleteGraphState(&context->NpuGraphState);
            PhDeleteGraphState(&context->MemoryGraphState);
            PhDeleteGraphState(&context->MemorySharedGraphState);
            PhDeleteGraphState(&context->NpuCommittedGraphState);

            if (context->NpuGraphHandle)
                DestroyWindow(context->NpuGraphHandle);
            if (context->MemGraphHandle)
                DestroyWindow(context->MemGraphHandle);
            if (context->SharedGraphHandle)
                DestroyWindow(context->SharedGraphHandle);
            if (context->CommittedGraphHandle)
                DestroyWindow(context->CommittedGraphHandle);
            if (context->NpuGroupBox)
                DestroyWindow(context->NpuGroupBox);
            if (context->MemGroupBox)
                DestroyWindow(context->MemGroupBox);
            if (context->SharedGroupBox)
                DestroyWindow(context->SharedGroupBox);
            if (context->CommittedGroupBox)
                DestroyWindow(context->CommittedGroupBox);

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
            NpuPropUpdateWindowDpi(context);

            NpuPropLayoutGraphs(context);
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

                    context->NpuGraphState.Valid = FALSE;
                    context->NpuGraphState.TooltipIndex = ULONG_MAX;
                    context->MemoryGraphState.Valid = FALSE;
                    context->MemoryGraphState.TooltipIndex = ULONG_MAX;
                    context->MemorySharedGraphState.Valid = FALSE;
                    context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
                    context->NpuCommittedGraphState.Valid = FALSE;
                    context->NpuCommittedGraphState.TooltipIndex = ULONG_MAX;

                    if (context->NpuGraphHandle)
                        Graph_Draw(context->NpuGraphHandle);
                    if (context->MemGraphHandle)
                        Graph_Draw(context->MemGraphHandle);
                    if (context->SharedGraphHandle)
                        Graph_Draw(context->SharedGraphHandle);
                    if (context->CommittedGraphHandle)
                        Graph_Draw(context->CommittedGraphHandle);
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
                NpuPropUpdateGraphs(context);
                //NpuPropUpdatePanel(context);
            }
        }
        break;
    case WM_SIZE:
        {
            NpuPropLayoutGraphs(context);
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

VOID EtProcessNpuPropertiesInitializing(
    _In_ PVOID Parameter
    )
{
    PPH_PLUGIN_PROCESS_PROPCONTEXT propContext = Parameter;

    if (EtNpuEnabled)
    {
        PhAddProcessPropPage(
            propContext->PropContext,
            PhCreateProcessPropPageContextEx(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_PROCNPU), EtpNpuPageDlgProc, NULL)
            );
    }
}
