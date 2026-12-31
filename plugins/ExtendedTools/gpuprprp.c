/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2011
 *     dmex    2015-2026
 *
 */

#include "exttools.h"

typedef struct _ET_GPU_CONTEXT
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

    HWND GpuGroupBox;
    HWND MemGroupBox;
    HWND SharedGroupBox;
    HWND CommittedGroupBox;

    HWND GpuGraphHandle;
    HWND MemGraphHandle;
    HWND SharedGraphHandle;
    HWND CommittedGraphHandle;

    PH_GRAPH_STATE GpuGraphState;
    PH_GRAPH_STATE MemoryGraphState;
    PH_GRAPH_STATE MemorySharedGraphState;
    PH_GRAPH_STATE GpuCommittedGraphState;
} ET_GPU_CONTEXT, *PET_GPU_CONTEXT;

static RECT NormalGraphTextMargin = { 5, 5, 5, 5 };
static RECT NormalGraphTextPadding = { 3, 3, 3, 3 };

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtProcessGpuGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    );

VOID GpuPropUpdateWindowDpi(
    _In_ PET_GPU_CONTEXT Context
    )
{
    Context->WindowDpi = PhGetWindowDpi(Context->WindowHandle);
    Context->GraphMargin = PhScaleToDisplay(13, Context->WindowDpi);
    Context->GraphHeaderInset = PhScaleToDisplay(20, Context->WindowDpi);
    Context->GraphContentInset = PhScaleToDisplay(10, Context->WindowDpi);
    Context->GraphGap = PhScaleToDisplay(3, Context->WindowDpi);
}

VOID GpuPropGetGraphRects(
    _In_ PET_GPU_CONTEXT Context,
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

VOID GpuPropCreateGraphs(
    _In_ PET_GPU_CONTEXT Context
    )
{
    PH_GRAPH_CREATEPARAMS graphCreateParams;
    HFONT fontHandle;
    RECT groupRects[4];
    RECT graphRects[4];

    GpuPropGetGraphRects(Context, groupRects, graphRects);

    fontHandle = GetWindowFont(Context->WindowHandle);

    Context->GpuGroupBox = PhCreateWindow(
        WC_BUTTON,
        L"GPU",
        WS_VISIBLE | WS_CHILD | WS_CLIPSIBLINGS | BS_GROUPBOX,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        Context->WindowHandle,
        (HMENU)IDC_GROUPGPU,
        NULL,
        NULL
        );
    SetWindowFont(Context->GpuGroupBox, fontHandle, FALSE);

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
    graphCreateParams.Callback = EtProcessGpuGraphMessageCallback;
    graphCreateParams.Context = Context;

    Context->GpuGraphHandle = PhCreateWindow(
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
    Graph_SetTooltip(Context->GpuGraphHandle, TRUE);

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

VOID GpuPropCreatePanel(
    _In_ PET_GPU_CONTEXT Context
    )
{
    RECT margin;

    //Context->PanelHandle = PhCreateDialog(
    //    PluginInstance->DllBase,
    //    MAKEINTRESOURCE(IDD_PROCGPU_PANEL),
    //    Context->WindowHandle,
    //    GpuPanelDialogProc,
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

VOID GpuPropLayoutGraphs(
    _In_ PET_GPU_CONTEXT Context
    )
{
    HDWP deferHandle;
    RECT groupRects[4];
    RECT graphRects[4];

    Context->GpuGraphState.Valid = FALSE;
    Context->GpuGraphState.TooltipIndex = ULONG_MAX;
    Context->MemoryGraphState.Valid = FALSE;
    Context->MemoryGraphState.TooltipIndex = ULONG_MAX;
    Context->MemorySharedGraphState.Valid = FALSE;
    Context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
    Context->GpuCommittedGraphState.Valid = FALSE;
    Context->GpuCommittedGraphState.TooltipIndex = ULONG_MAX;

    GpuPropGetGraphRects(Context, groupRects, graphRects);

    deferHandle = BeginDeferWindowPos(8);

    deferHandle = DeferWindowPos(
        deferHandle,
        Context->GpuGroupBox,
        NULL,
        groupRects[0].left,
        groupRects[0].top,
        groupRects[0].right - groupRects[0].left,
        groupRects[0].bottom - groupRects[0].top,
        SWP_NOACTIVATE | SWP_NOZORDER
        );
    deferHandle = DeferWindowPos(
        deferHandle,
        Context->GpuGraphHandle,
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

VOID GpuPropUpdateGraphs(
    _In_ PET_GPU_CONTEXT Context
    )
{
    Context->GpuGraphState.Valid = FALSE;
    Context->GpuGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->GpuGraphHandle);

    Context->MemoryGraphState.Valid = FALSE;
    Context->MemoryGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->MemGraphHandle);

    Context->MemorySharedGraphState.Valid = FALSE;
    Context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->SharedGraphHandle);

    Context->GpuCommittedGraphState.Valid = FALSE;
    Context->GpuCommittedGraphState.TooltipIndex = ULONG_MAX;
    Graph_Update(Context->CommittedGraphHandle);
}

//VOID GpuPropUpdatePanel(
//    _Inout_ PET_GPU_CONTEXT Context
//    )
//{
//    PET_PROCESS_BLOCK block = Context->Block;
//    WCHAR runningTimeString[PH_TIMESPAN_STR_LEN_1] = L"N/A";
//
//    PhPrintTimeSpan(runningTimeString, block->GpuRunningTime * 10, PH_TIMESPAN_HMSM);
//    PhSetDialogItemText(Context->PanelHandle, IDC_ZRUNNINGTIME_V, runningTimeString);
//    PhSetDialogItemText(Context->PanelHandle, IDC_ZCONTEXTSWITCHES_V, PhaFormatUInt64(block->GpuContextSwitches, TRUE)->Buffer);
//
//    if (Context->DetailsHandle)
//    {
//        ET_PROCESS_GPU_STATISTICS processGpuStatistics;
//
//        if (Context->Block->ProcessItem->QueryHandle)
//            EtQueryProcessGpuStatistics(Context->Block->ProcessItem->QueryHandle, &processGpuStatistics);
//        else
//            RtlZeroMemory(&processGpuStatistics, sizeof(ET_PROCESS_GPU_STATISTICS));
//
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZDEDICATEDCOMMITTED_V, PhaFormatSize(processGpuStatistics.DedicatedCommitted, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSHAREDCOMMITTED_V, PhaFormatSize(processGpuStatistics.SharedCommitted, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZTOTALALLOCATED_V, PhaFormatSize(processGpuStatistics.BytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZTOTALRESERVED_V, PhaFormatSize(processGpuStatistics.BytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZWRITECOMBINEDALLOCATED_V, PhaFormatSize(processGpuStatistics.WriteCombinedBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZWRITECOMBINEDRESERVED_V, PhaFormatSize(processGpuStatistics.WriteCombinedBytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZCACHEDALLOCATED_V, PhaFormatSize(processGpuStatistics.CachedBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZCACHEDRESERVED_V, PhaFormatSize(processGpuStatistics.CachedBytesReserved, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSECTIONALLOCATED_V, PhaFormatSize(processGpuStatistics.SectionBytesAllocated, ULONG_MAX)->Buffer);
//        PhSetDialogItemText(Context->DetailsHandle, IDC_ZSECTIONRESERVED_V, PhaFormatSize(processGpuStatistics.SectionBytesReserved, ULONG_MAX)->Buffer);
//    }
//}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI GpuProcessesUpdatedHandler(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PET_GPU_CONTEXT context = Context;

    if (context && context->WindowHandle && context->Enabled)
    {
        PostMessage(context->WindowHandle, WM_PH_UPDATE_DIALOG, 0, 0);
    }
}

INT_PTR CALLBACK EtpGpuPageDlgProc(
    _In_ HWND WindowHandle,
    _In_ UINT WindowMessage,
    _In_ WPARAM wParam,
    _In_ LPARAM lParam
    )
{
    LPPROPSHEETPAGE propSheetPage;
    PPH_PROCESS_PROPPAGECONTEXT propPageContext;
    PPH_PROCESS_ITEM processItem;
    PET_GPU_CONTEXT context;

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

            context = PhAllocateZero(sizeof(ET_GPU_CONTEXT));
            context->WindowHandle = WindowHandle;
            context->Block = EtGetProcessBlock(processItem);
            context->Enabled = TRUE;
            propPageContext->Context = context;

            //PhInitializeLayoutManager(&context->LayoutManager, WindowHandle);

            PhInitializeGraphState(&context->GpuGraphState);
            PhInitializeGraphState(&context->MemoryGraphState);
            PhInitializeGraphState(&context->MemorySharedGraphState);
            PhInitializeGraphState(&context->GpuCommittedGraphState);

            GpuPropUpdateWindowDpi(context);
            GpuPropCreateGraphs(context);
            GpuPropCreatePanel(context);

            SetWindowPos(context->GpuGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->MemGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->SharedGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
            SetWindowPos(context->CommittedGroupBox, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);

            PhInitializeThemeWindowGroupBoxEx(context->GpuGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->MemGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->SharedGroupBox);
            PhInitializeThemeWindowGroupBoxEx(context->CommittedGroupBox);

            PhRegisterCallback(
                PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
                GpuProcessesUpdatedHandler,
                context,
                &context->ProcessesUpdatedRegistration
                );

            PhInitializeWindowTheme(WindowHandle, !!PhGetIntegerSetting(SETTING_ENABLE_THEME_SUPPORT));
        }
        break;
    case WM_DESTROY:
        {
            //PhDeleteLayoutManager(&context->LayoutManager);

            PhDeleteGraphState(&context->GpuGraphState);
            PhDeleteGraphState(&context->MemoryGraphState);
            PhDeleteGraphState(&context->MemorySharedGraphState);
            PhDeleteGraphState(&context->GpuCommittedGraphState);

            if (context->GpuGraphHandle)
                DestroyWindow(context->GpuGraphHandle);
            if (context->MemGraphHandle)
                DestroyWindow(context->MemGraphHandle);
            if (context->SharedGraphHandle)
                DestroyWindow(context->SharedGraphHandle);
            if (context->CommittedGraphHandle)
                DestroyWindow(context->CommittedGraphHandle);
            if (context->GpuGroupBox)
                DestroyWindow(context->GpuGroupBox);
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
    case WM_DPICHANGED_BEFOREPARENT:
        {
            GpuPropUpdateWindowDpi(context);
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

                    context->GpuGraphState.Valid = FALSE;
                    context->GpuGraphState.TooltipIndex = ULONG_MAX;
                    context->MemoryGraphState.Valid = FALSE;
                    context->MemoryGraphState.TooltipIndex = ULONG_MAX;
                    context->MemorySharedGraphState.Valid = FALSE;
                    context->MemorySharedGraphState.TooltipIndex = ULONG_MAX;
                    context->GpuCommittedGraphState.Valid = FALSE;
                    context->GpuCommittedGraphState.TooltipIndex = ULONG_MAX;

                    if (context->GpuGraphHandle)
                        Graph_Draw(context->GpuGraphHandle);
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
                GpuPropUpdateGraphs(context);
                //GpuPropUpdatePanel(context);
            }
        }
        break;
    case WM_SIZE:
        {
            GpuPropLayoutGraphs(context);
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

VOID EtProcessGpuPropertiesInitializing(
    _In_ PVOID Parameter
    )
{
    PPH_PLUGIN_PROCESS_PROPCONTEXT propContext = Parameter;

    if (EtGpuEnabled)
    {
        PhAddProcessPropPage(
            propContext->PropContext,
            PhCreateProcessPropPageContextEx(PluginInstance->DllBase, MAKEINTRESOURCE(IDD_PROCGPU), EtpGpuPageDlgProc, NULL)
            );
    }
}

_Function_class_(PH_GRAPH_MESSAGE_CALLBACK)
BOOLEAN EtProcessGpuGraphMessageCallback(
    _In_ HWND WindowHandle,
    _In_ ULONG Message,
    _In_ PVOID Parameter1,
    _In_ PVOID Parameter2,
    _In_ PVOID Context
    )
{
    PET_GPU_CONTEXT context = (PET_GPU_CONTEXT)Context;
    NMHDR *header = (NMHDR *)Parameter1;

    switch (header->code)
    {
    case GCN_GETDRAWINFO:
        {
            PPH_GRAPH_GETDRAWINFO getDrawInfo = (PPH_GRAPH_GETDRAWINFO)header;
            PPH_GRAPH_DRAW_INFO drawInfo = getDrawInfo->DrawInfo;

            if (header->hwndFrom == context->GpuGraphHandle)
            {
                drawInfo->Flags = PH_GRAPH_USE_GRID_X | PH_GRAPH_USE_GRID_Y | (EtEnableScaleText ? PH_GRAPH_LABEL_MAX_Y : 0);
                PhSiSetColorsGraphDrawInfo(drawInfo, PhGetIntegerSetting(SETTING_COLOR_CPU_KERNEL), 0, context->WindowDpi);
                PhGraphStateGetDrawInfo(&context->GpuGraphState, getDrawInfo, context->Block->GpuHistory.Count);

                if (!context->GpuGraphState.Valid)
                {
                    PhCopyCircularBuffer_FLOAT(&context->Block->GpuHistory, context->GpuGraphState.Data1, drawInfo->LineDataCount);

                    if (EtEnableScaleGraph)
                    {
                        FLOAT max = 0;

                        if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                        {
                            max = PhMaxMemorySingles(context->GpuGraphState.Data1, drawInfo->LineDataCount);
                        }
                        else
                        {
                            for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                            {
                                FLOAT data = context->GpuGraphState.Data1[i];

                                if (max < data)
                                    max = data;
                            }
                        }

                        if (max != 0)
                        {
                            PhDivideSinglesBySingle(context->GpuGraphState.Data1, max, drawInfo->LineDataCount);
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

                    context->GpuGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;
                    PH_FORMAT format[2];

                    // %.2f%%
                    PhInitFormatFD(&format[0], context->Block->GpuCurrentUsage * 100, 2);
                    PhInitFormatC(&format[1], L'%');

                    PhMoveReference(&context->GpuGraphState.Text, PhFormat(format, RTL_NUMBER_OF(format), 0));

                    hdc = Graph_GetBufferedContext(context->GpuGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->GpuGraphState.Text->sr,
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
                PhGraphStateGetDrawInfo(&context->MemoryGraphState, getDrawInfo, context->Block->GpuMemoryHistory.Count);

                if (!context->MemoryGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtGpuDedicatedLimit != 0 && !EtEnableScaleGraph)
                    {
                        max = (FLOAT)EtGpuDedicatedLimit / PAGE_SIZE;
                    }

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        FLOAT data1;

                        PhCopyConvertCircularBufferULONG(&context->Block->GpuMemoryHistory, context->MemoryGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->MemoryGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data1;

                            context->MemoryGraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->GpuMemoryHistory, i);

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
                        UInt32x32To64(context->Block->GpuCurrentMemUsage, PAGE_SIZE), ULONG_MAX));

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
                PhGraphStateGetDrawInfo(&context->MemorySharedGraphState, getDrawInfo, context->Block->GpuMemorySharedHistory.Count);

                if (!context->MemorySharedGraphState.Valid)
                {
                    FLOAT max = 0;

                    if (EtGpuSharedLimit != 0 && !EtEnableScaleGraph)
                    {
                        max = (FLOAT)EtGpuSharedLimit / PAGE_SIZE;
                    }

                    if (EtEnableAvxSupport && drawInfo->LineDataCount > 128)
                    {
                        FLOAT data1;

                        PhCopyConvertCircularBufferULONG(&context->Block->GpuMemorySharedHistory, context->MemorySharedGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->MemorySharedGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (ULONG i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data;

                            context->MemorySharedGraphState.Data1[i] = data = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->GpuMemorySharedHistory, i);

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
                        UInt32x32To64(context->Block->GpuCurrentMemSharedUsage, PAGE_SIZE), ULONG_MAX));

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
                PhGraphStateGetDrawInfo(&context->GpuCommittedGraphState, getDrawInfo, context->Block->GpuCommittedHistory.Count);

                if (!context->GpuCommittedGraphState.Valid)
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

                        PhCopyConvertCircularBufferULONG(&context->Block->GpuCommittedHistory, context->GpuCommittedGraphState.Data1, drawInfo->LineDataCount);

                        data1 = PhMaxMemorySingles(context->GpuCommittedGraphState.Data1, drawInfo->LineDataCount);

                        if (max < data1)
                            max = data1;
                    }
                    else
                    {
                        for (i = 0; i < drawInfo->LineDataCount; i++)
                        {
                            FLOAT data1;

                            context->GpuCommittedGraphState.Data1[i] = data1 = (FLOAT)PhGetItemCircularBuffer_ULONG(&context->Block->GpuCommittedHistory, i);

                            if (max < data1)
                                max = data1;
                        }
                    }

                    if (max != 0)
                    {
                        PhDivideSinglesBySingle(context->GpuCommittedGraphState.Data1, max, drawInfo->LineDataCount);
                    }

                    if (EtEnableScaleText)
                    {
                        drawInfo->LabelYFunction = PhSiSizeLabelYFunction;
                        drawInfo->LabelYFunctionParameter = max * PAGE_SIZE;
                    }

                    context->GpuCommittedGraphState.Valid = TRUE;
                }

                if (EtGraphShowText)
                {
                    HDC hdc;

                    PhMoveReference(&context->GpuCommittedGraphState.Text, PhFormatSize(
                        UInt32x32To64(context->Block->GpuCurrentCommitUsage, PAGE_SIZE), ULONG_MAX));

                    hdc = Graph_GetBufferedContext(context->CommittedGraphHandle);
                    PhSetGraphText(
                        hdc,
                        drawInfo,
                        &context->GpuCommittedGraphState.Text->sr,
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
                if (header->hwndFrom == context->GpuGraphHandle)
                {
                    if (context->GpuGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        FLOAT gpuUsage;
                        PH_FORMAT format[3];

                        gpuUsage = PhGetItemCircularBuffer_FLOAT(
                            &context->Block->GpuHistory,
                            getTooltipText->Index
                            );

                        // %.2f%%\n%s
                        PhInitFormatF(&format[0], gpuUsage * 100, 2);
                        PhInitFormatS(&format[1], L"%\n");
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->GpuGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->GpuGraphState.TooltipText);
                }
                else if (header->hwndFrom == context->MemGraphHandle)
                {
                    if (context->MemoryGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG gpuMemory;
                        PH_FORMAT format[3];

                        gpuMemory = PhGetItemCircularBuffer_ULONG(
                            &context->Block->GpuMemoryHistory,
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
                            &context->Block->GpuMemorySharedHistory,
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
                    if (context->GpuCommittedGraphState.TooltipIndex != getTooltipText->Index)
                    {
                        ULONG gpuCommitMemory;
                        PH_FORMAT format[3];

                        gpuCommitMemory = PhGetItemCircularBuffer_ULONG(
                            &context->Block->GpuCommittedHistory,
                            getTooltipText->Index
                        );

                        // %s\n%s
                        PhInitFormatSize(&format[0], UInt32x32To64(gpuCommitMemory, PAGE_SIZE));
                        PhInitFormatC(&format[1], L'\n');
                        PhInitFormatSR(&format[2], PH_AUTO_T(PH_STRING, PhGetStatisticsTimeString(NULL, getTooltipText->Index))->sr);

                        PhMoveReference(&context->GpuCommittedGraphState.TooltipText, PhFormat(format, RTL_NUMBER_OF(format), 0));
                    }

                    getTooltipText->Text = PhGetStringRef(context->GpuCommittedGraphState.TooltipText);
                }
            }
        }
        break;
    }

    return TRUE;
}
