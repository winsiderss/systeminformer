/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2011-2015
 *     dmex    2016-2026
 *     jxy-s   2024
 *
 */

#include "exttools.h"
#include <devguid.h>
#include <ntddvdeo.h>
#include "npumon.h"

static PH_CALLBACK_REGISTRATION ProcessesUpdatedCallbackRegistration;

BOOLEAN EtNpuEnabled = FALSE;
BOOLEAN EtNpuSupported = FALSE;
BOOLEAN EtNpuD3DEnabled = FALSE;
PPH_LIST EtpNpuAdapterList;

ULONG EtNpuTotalNodeCount = 0;
ULONG EtNpuTotalSegmentCount = 0;
ULONG EtNpuNextNodeIndex = 0;

FLOAT EtNpuNodeUsage = 0;
PH_CIRCULAR_BUFFER_FLOAT EtNpuNodeHistory;
PH_CIRCULAR_BUFFER_ULONG EtMaxNpuNodeHistory; // ID of max. NPU usage process
PH_CIRCULAR_BUFFER_FLOAT EtMaxNpuNodeUsageHistory;

static PET_ACCELERATOR_NODE_SAMPLE EtNpuNodeSamples;
static PFLOAT EtNpuNodesUsage;
PPH_CIRCULAR_BUFFER_FLOAT EtNpuNodesHistory;

ULONG64 EtNpuDedicatedLimit = 0;
ULONG64 EtNpuDedicatedUsage = 0;
ULONG64 EtNpuSharedLimit = 0;
ULONG64 EtNpuSharedUsage = 0;
FLOAT EtNpuPowerUsageLimit = 100.0f;
FLOAT EtNpuPowerUsage = 0.0f;
FLOAT EtNpuTemperatureLimit = 0.0f;
FLOAT EtNpuTemperature = 0.0f;
ULONG64 EtNpuFanRpmLimit = 0;
ULONG64 EtNpuFanRpm = 0;
PH_CIRCULAR_BUFFER_ULONG64 EtNpuDedicatedHistory;
PH_CIRCULAR_BUFFER_ULONG64 EtNpuSharedHistory;
PH_CIRCULAR_BUFFER_FLOAT EtNpuPowerUsageHistory;
PH_CIRCULAR_BUFFER_FLOAT EtNpuTemperatureHistory;
PH_CIRCULAR_BUFFER_ULONG64 EtNpuFanRpmHistory;

/**
 * Initializes NPU monitoring functionality, allocating history buffers
 * and registering necessary callbacks if monitoring is supported.
 *
 * \param DiscoveredAdapterList The transient adapter discovery list owned by
 * the load callback.
 */
VOID EtNpuMonitorInitialization(
    _In_opt_ PPH_LIST DiscoveredAdapterList
    )
{
    if (PhGetIntegerSetting(SETTING_NAME_ENABLE_NPU_MONITOR))
    {
        EtNpuSupported = EtWindowsVersion >= WINDOWS_10_22H2;
        EtNpuD3DEnabled = EtNpuSupported && !!PhGetIntegerSetting(SETTING_NAME_ENABLE_NPUPERFCOUNTERS);

        EtpNpuAdapterList = PhCreateList(4);

        if (EtpNpuInitializeD3DStatistics(DiscoveredAdapterList))
            EtNpuEnabled = TRUE;
    }

    if (EtNpuD3DEnabled)
    {
        EtPerfCounterInitialization();
    }

    if (EtNpuEnabled)
    {
        ULONG i;

        PhInitializeCircularBuffer_FLOAT(&EtNpuNodeHistory, EtSampleCount);
        PhInitializeCircularBuffer_ULONG(&EtMaxNpuNodeHistory, EtSampleCount);
        PhInitializeCircularBuffer_FLOAT(&EtMaxNpuNodeUsageHistory, EtSampleCount);
        PhInitializeCircularBuffer_ULONG64(&EtNpuDedicatedHistory, EtSampleCount);
        PhInitializeCircularBuffer_ULONG64(&EtNpuSharedHistory, EtSampleCount);
        if (EtNpuSupported)
        {
            PhInitializeCircularBuffer_FLOAT(&EtNpuPowerUsageHistory, EtSampleCount);
            PhInitializeCircularBuffer_FLOAT(&EtNpuTemperatureHistory, EtSampleCount);
            PhInitializeCircularBuffer_ULONG64(&EtNpuFanRpmHistory, EtSampleCount);
        }

        if (!EtNpuD3DEnabled)
        {
            EtNpuNodeSamples = PhAllocateZero(sizeof(ET_ACCELERATOR_NODE_SAMPLE) * EtNpuTotalNodeCount);
            EtNpuNodesUsage = PhAllocateZero(sizeof(FLOAT) * EtNpuTotalNodeCount);
        }
        EtNpuNodesHistory = PhAllocateZero(sizeof(PH_CIRCULAR_BUFFER_FLOAT) * EtNpuTotalNodeCount);

        for (i = 0; i < EtNpuTotalNodeCount; i++)
        {
            PhInitializeCircularBuffer_FLOAT(&EtNpuNodesHistory[i], EtSampleCount);
        }

        PhRegisterCallback(
            PhGetGeneralCallback(GeneralCallbackProcessProviderUpdatedEvent),
            EtNpuProcessesUpdatedCallback,
            NULL,
            &ProcessesUpdatedCallbackRegistration
            );
    }
}

PETP_NPU_ADAPTER EtpAddNpuAdapter(
    _In_ PPH_STRING DeviceInterface,
    _In_ D3DKMT_HANDLE AdapterHandle,
    _In_ LUID AdapterLuid,
    _In_ ULONG NumberOfSegments,
    _In_ ULONG NumberOfNodes
    )
{
    PETP_NPU_ADAPTER adapter;

    adapter = EtpAllocateNpuAdapter(NumberOfSegments);
    adapter->DeviceInterface = PhReferenceObject(DeviceInterface);
    adapter->AdapterLuid = AdapterLuid;
    adapter->NodeCount = NumberOfNodes;
    adapter->SegmentCount = NumberOfSegments;
    RtlInitializeBitMap(&adapter->ApertureBitMap, adapter->ApertureBitMapBuffer, NumberOfSegments);

    if (DeviceInterface)
    {
        PPH_STRING description;

        if (EtQueryDeviceProperties(DeviceInterface, &description, NULL, NULL, NULL, NULL))
        {
            adapter->Description = description;
        }
    }

    if (EtNpuSupported)
    {
        adapter->NodeNameList = PhCreateList(adapter->NodeCount);

        for (ULONG i = 0; i < adapter->NodeCount; i++)
        {
            D3DKMT_NODEMETADATA metaDataInfo;

            RtlZeroMemory(&metaDataInfo, sizeof(D3DKMT_NODEMETADATA));
            metaDataInfo.NodeOrdinalAndAdapterIndex = MAKEWORD(i, 0);

            if (NT_SUCCESS(EtQueryAdapterInformation(
                AdapterHandle,
                KMTQAITYPE_NODEMETADATA,
                &metaDataInfo,
                sizeof(D3DKMT_NODEMETADATA)
                )))
            {
                PhAddItemList(adapter->NodeNameList, EtGetNodeEngineTypeString(&metaDataInfo));
            }
            else
            {
                PhAddItemList(adapter->NodeNameList, PhReferenceEmptyString());
            }
        }
    }

    PhAddItemList(EtpNpuAdapterList, adapter);

    return adapter;
}

/**
 * Initializes NPU D3D statistics from a previously discovered adapter list.
 *
 * \param DiscoveredAdapterList The adapter discovery list to inspect. Only
 * adapters identified as pure NPUs are processed.
 * \return TRUE if at least one adapter was successfully initialized, FALSE otherwise.
 */
BOOLEAN EtpNpuInitializeD3DStatistics(
    _In_opt_ PPH_LIST DiscoveredAdapterList
    )
{
    D3DKMT_QUERYSTATISTICS queryStatistics;
    D3DKMT_ADAPTER_PERFDATACAPS perfCaps;
    ULONG processedCount = 0;

    if (!DiscoveredAdapterList)
        return FALSE;

    for (ULONG i = 0; i < DiscoveredAdapterList->Count; i++)
    {
        PET_DISCOVERED_ADAPTER entry = DiscoveredAdapterList->Items[i];
        D3DKMT_HANDLE adapterHandle = 0;
        LUID adapterLuid;

        if (!entry->Attributes.TypeNpu)
            continue;

        if (entry->Attributes.TypeGpu || entry->Attributes.TypeComputeAccelerator)
            continue;

        adapterLuid = entry->AdapterLuid;

        if (entry->AdapterHandle)
        {
            adapterHandle = entry->AdapterHandle;
        }
        else if (entry->DeviceInterface)
        {
            if (!NT_SUCCESS(EtOpenAdapterFromDeviceName(
                &adapterHandle,
                &adapterLuid,
                PhGetString(entry->DeviceInterface)
                )))
            {
                continue;
            }
        }

        if (!adapterHandle)
            continue;

        if (EtNpuSupported && processedCount > 0)
        {
            if (EtIsSoftwareDevice(adapterHandle))
            {
                if (entry->AdapterHandle == 0)
                    EtCloseAdapterHandle(adapterHandle);
                continue;
            }
        }

        if (EtNpuSupported)
        {
            D3DKMT_SEGMENTSIZEINFO segmentInfo;

            RtlZeroMemory(&segmentInfo, sizeof(D3DKMT_SEGMENTSIZEINFO));

            if (NT_SUCCESS(EtQueryAdapterInformation(
                adapterHandle,
                KMTQAITYPE_GETSEGMENTSIZE,
                &segmentInfo,
                sizeof(D3DKMT_SEGMENTSIZEINFO)
                )))
            {
                EtNpuDedicatedLimit += segmentInfo.DedicatedVideoMemorySize;
                EtNpuSharedLimit += segmentInfo.SharedSystemMemorySize;
            }

            RtlZeroMemory(&perfCaps, sizeof(D3DKMT_ADAPTER_PERFDATACAPS));

            if (NT_SUCCESS(EtQueryAdapterInformation(
                adapterHandle,
                KMTQAITYPE_ADAPTERPERFDATA_CAPS,
                &perfCaps,
                sizeof(D3DKMT_ADAPTER_PERFDATACAPS)
                )))
            {
                //
                // Use the highest limit since we show one graph for all.
                // The temperature caps are in deci-Celsius (1 = 0.1C).
                //
                EtNpuTemperatureLimit = max(EtNpuTemperatureLimit, (FLOAT)max(perfCaps.TemperatureWarning, perfCaps.TemperatureMax) / 10);
                EtNpuFanRpmLimit = max(EtNpuFanRpmLimit, (ULONG64)perfCaps.MaxFanRPM);
            }
        }

        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_ADAPTER;
        queryStatistics.AdapterLuid = adapterLuid;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
        {
            PETP_NPU_ADAPTER gpuAdapter;

            gpuAdapter = EtpAddNpuAdapter(
                entry->DeviceInterface,
                adapterHandle,
                adapterLuid,
                queryStatistics.QueryResult.AdapterInformation.NbSegments,
                queryStatistics.QueryResult.AdapterInformation.NodeCount
                );

            gpuAdapter->FirstNodeIndex = EtNpuNextNodeIndex;
            EtNpuTotalNodeCount += gpuAdapter->NodeCount;
            EtNpuTotalSegmentCount += gpuAdapter->SegmentCount;
            EtNpuNextNodeIndex += gpuAdapter->NodeCount;

            for (ULONG ii = 0; ii < gpuAdapter->SegmentCount; ii++)
            {
                RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
                queryStatistics.Type = D3DKMT_QUERYSTATISTICS_SEGMENT;
                queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
                queryStatistics.QuerySegment.SegmentId = ii;

                if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
                {
                    ULONG64 commitLimit;
                    ULONG aperture;

                    if (EtWindowsVersion >= WINDOWS_8)
                    {
                        commitLimit = queryStatistics.QueryResult.SegmentInformation.CommitLimit;
                        aperture = queryStatistics.QueryResult.SegmentInformation.Aperture;
                    }
                    else
                    {
                        PD3DKMT_QUERYSTATISTICS_SEGMENT_INFORMATION_V1 segmentInfoV1;

                        segmentInfoV1 = (PD3DKMT_QUERYSTATISTICS_SEGMENT_INFORMATION_V1)&queryStatistics.QueryResult;
                        commitLimit = segmentInfoV1->CommitLimit;
                        aperture = segmentInfoV1->Aperture;
                    }

                    if (!EtNpuSupported || !EtNpuD3DEnabled)
                    {
                        if (aperture)
                            EtNpuSharedLimit += commitLimit;
                        else
                            EtNpuDedicatedLimit += commitLimit;
                    }

                    if (aperture)
                        RtlSetBits(&gpuAdapter->ApertureBitMap, ii, 1);
                }
            }
        }

        if (entry->AdapterHandle == 0)
            EtCloseAdapterHandle(adapterHandle);

        processedCount++;
    }

    if (EtNpuSupported && processedCount > 0)
    {
        // Set limit at 100C (dmex)
        if (EtNpuTemperatureLimit == 0)
            EtNpuTemperatureLimit = 100;
    }

    if (EtNpuTotalNodeCount == 0)
        return FALSE;

    return TRUE;
}

PETP_NPU_ADAPTER EtpAllocateNpuAdapter(
    _In_ ULONG NumberOfSegments
    )
{
    PETP_NPU_ADAPTER adapter;
    SIZE_T sizeNeeded;

    sizeNeeded = FIELD_OFFSET(ETP_NPU_ADAPTER, ApertureBitMapBuffer);
    sizeNeeded += BYTES_NEEDED_FOR_BITS(NumberOfSegments);

    adapter = PhAllocate(sizeNeeded);
    RtlZeroMemory(adapter, sizeNeeded);

    return adapter;
}

VOID EtpNpuUpdateProcessSegmentInformation(
    _In_ PET_PROCESS_BLOCK Block
    )
{
    ULONG i;
    ULONG j;
    PETP_NPU_ADAPTER gpuAdapter;
    D3DKMT_QUERYSTATISTICS queryStatistics;
    ULONG64 dedicatedUsage;
    ULONG64 sharedUsage;
    ULONG64 commitUsage;
    ULONG64 dedicatedCommitted;
    ULONG64 sharedCommitted;

    if (!Block->ProcessItem->QueryHandle)
        return;

    dedicatedUsage = 0;
    sharedUsage = 0;
    commitUsage = 0;
    dedicatedCommitted = 0;
    sharedCommitted = 0;

    for (i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        gpuAdapter = EtpNpuAdapterList->Items[i];

        // Query dedicated usage (local segment group)
        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_SEGMENT_GROUP;
        queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
        queryStatistics.hProcess = Block->ProcessItem->QueryHandle;
        queryStatistics.QueryProcessSegmentGroup = D3DKMT_MEMORY_SEGMENT_GROUP_LOCAL;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
        {
            dedicatedUsage += queryStatistics.QueryResult.ProcessSegmentGroupInformation.Usage;
        }

        // Query shared usage (non-local segment group)
        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_SEGMENT_GROUP;
        queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
        queryStatistics.hProcess = Block->ProcessItem->QueryHandle;
        queryStatistics.QueryProcessSegmentGroup = D3DKMT_MEMORY_SEGMENT_GROUP_NON_LOCAL;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
        {
            sharedUsage += queryStatistics.QueryResult.ProcessSegmentGroupInformation.Usage;
        }

        for (j = 0; j < gpuAdapter->SegmentCount; j++)
        {
            RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
            queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_SEGMENT;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            queryStatistics.hProcess = Block->ProcessItem->QueryHandle;
            queryStatistics.QueryProcessSegment.SegmentId = j;

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                ULONG64 bytesCommitted;

                if (EtWindowsVersion >= WINDOWS_8)
                    bytesCommitted = queryStatistics.QueryResult.ProcessSegmentInformation.BytesCommitted;
                else
                    bytesCommitted = (ULONG)queryStatistics.QueryResult.ProcessSegmentInformation.BytesCommitted;

                if (RtlCheckBit(&gpuAdapter->ApertureBitMap, j))
                    sharedCommitted += bytesCommitted;
                else
                    dedicatedCommitted += bytesCommitted;
            }
        }

        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS;
        queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
        queryStatistics.hProcess = Block->ProcessItem->QueryHandle;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
        {
            commitUsage += queryStatistics.QueryResult.ProcessInformation.SystemMemory.BytesAllocated;
        }
    }

    Block->NpuDedicatedUsage = dedicatedUsage;
    Block->NpuSharedUsage = sharedUsage;
    Block->NpuCommitUsage = commitUsage;
    Block->NpuDedicatedCommitted = dedicatedCommitted;
    Block->NpuSharedCommitted = sharedCommitted;
}

VOID EtpNpuUpdateSystemSegmentInformation(
    VOID
    )
{
    ULONG i;
    ULONG j;
    PETP_NPU_ADAPTER gpuAdapter;
    D3DKMT_QUERYSTATISTICS queryStatistics;
    ULONG64 dedicatedUsage;
    ULONG64 sharedUsage;

    dedicatedUsage = 0;
    sharedUsage = 0;

    for (i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        gpuAdapter = EtpNpuAdapterList->Items[i];

        for (j = 0; j < gpuAdapter->SegmentCount; j++)
        {
            RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
            queryStatistics.Type = D3DKMT_QUERYSTATISTICS_SEGMENT;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            queryStatistics.QuerySegment.SegmentId = j;

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                ULONG64 bytesResident;
                ULONG aperture;

                if (EtWindowsVersion >= WINDOWS_8)
                {
                    bytesResident = queryStatistics.QueryResult.SegmentInformation.BytesResident;
                    aperture = queryStatistics.QueryResult.SegmentInformation.Aperture;
                }
                else
                {
                    PD3DKMT_QUERYSTATISTICS_SEGMENT_INFORMATION_V1 segmentInfo;

                    segmentInfo = (PD3DKMT_QUERYSTATISTICS_SEGMENT_INFORMATION_V1)&queryStatistics.QueryResult;
                    bytesResident = segmentInfo->BytesResident;
                    aperture = segmentInfo->Aperture;
                }

                if (aperture) // RtlCheckBit(&gpuAdapter->ApertureBitMap, j)
                    sharedUsage += bytesResident;
                else
                    dedicatedUsage += bytesResident;
            }
        }
    }

    EtNpuDedicatedUsage = dedicatedUsage;
    EtNpuSharedUsage = sharedUsage;
}

static VOID EtpNpuUpdateProcessNodeInformation(
    _Inout_ PET_PROCESS_BLOCK Block
    )
{
    ULONG64 totalRunningTime = 0;
    FLOAT maxUsage = 0.0f;
    BOOLEAN systemProcess = Block->ProcessItem->ProcessId == SYSTEM_PROCESS_ID;

    if (!systemProcess && !Block->ProcessItem->QueryHandle)
    {
        if (Block->NpuNodeSamples)
            RtlZeroMemory(Block->NpuNodeSamples, sizeof(ET_ACCELERATOR_NODE_SAMPLE) * EtNpuTotalNodeCount);
        Block->NpuRunningTime = 0;
        Block->NpuNodeUtilization = 0.0f;
        return;
    }

    if (!Block->NpuNodeSamples)
        Block->NpuNodeSamples = PhAllocateZero(sizeof(ET_ACCELERATOR_NODE_SAMPLE) * EtNpuTotalNodeCount);

    for (ULONG i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        PETP_NPU_ADAPTER gpuAdapter = EtpNpuAdapterList->Items[i];

        for (ULONG j = 0; j < gpuAdapter->NodeCount; j++)
        {
            ULONG nodeIndex = gpuAdapter->FirstNodeIndex + j;
            PET_ACCELERATOR_NODE_SAMPLE sample = &Block->NpuNodeSamples[nodeIndex];
            D3DKMT_QUERYSTATISTICS queryStatistics = { 0 };
            FLOAT usage = 0.0f;

            queryStatistics.Type = systemProcess ? D3DKMT_QUERYSTATISTICS_NODE : D3DKMT_QUERYSTATISTICS_PROCESS_NODE;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            if (systemProcess)
                queryStatistics.QueryNode.NodeId = j;
            else
            {
                queryStatistics.hProcess = Block->ProcessItem->QueryHandle;
                queryStatistics.QueryProcessNode.NodeId = j;
            }

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                ULONG64 runningTime = systemProcess ?
                    queryStatistics.QueryResult.NodeInformation.SystemInformation.RunningTime.QuadPart :
                    queryStatistics.QueryResult.ProcessNodeInformation.RunningTime.QuadPart;

                usage = EtUpdateAcceleratorNodeSample(sample, runningTime, PhQueryInterruptTimeUnbiased());
                totalRunningTime += runningTime;
            }
            else
            {
                sample->Timestamp = 0;
            }

            maxUsage = max(maxUsage, usage);
        }
    }

    Block->NpuRunningTime = totalRunningTime;
    Block->NpuNodeUtilization = maxUsage;
}

static FLOAT EtpNpuUpdateSystemNodeInformation(
    VOID
    )
{
    FLOAT maxUsage = 0.0f;

    for (ULONG i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        PETP_NPU_ADAPTER gpuAdapter = EtpNpuAdapterList->Items[i];

        for (ULONG j = 0; j < gpuAdapter->NodeCount; j++)
        {
            ULONG nodeIndex = gpuAdapter->FirstNodeIndex + j;
            PET_ACCELERATOR_NODE_SAMPLE sample = &EtNpuNodeSamples[nodeIndex];
            D3DKMT_QUERYSTATISTICS queryStatistics = { 0 };
            FLOAT usage = 0.0f;

            queryStatistics.Type = D3DKMT_QUERYSTATISTICS_NODE;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            queryStatistics.QueryNode.NodeId = j;

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                ULONG64 runningTime = queryStatistics.QueryResult.NodeInformation.GlobalInformation.RunningTime.QuadPart;

                usage = EtUpdateAcceleratorNodeSample(sample, runningTime, PhQueryInterruptTimeUnbiased());
            }
            else
            {
                sample->Timestamp = 0;
            }

            EtNpuNodesUsage[nodeIndex] = usage;
            maxUsage = max(maxUsage, usage);
        }
    }

    return maxUsage;
}

/**
 * Resets the running time deltas after the node running times of an adapter restarted.
 *
 * \param NpuAdapter The adapter whose node running times restarted.
 */
VOID EtpNpuResetAdapterNodeDeltas(
    _In_ PETP_NPU_ADAPTER NpuAdapter
    )
{
    PLIST_ENTRY listEntry;

    if (EtNpuNodeSamples)
    {
        for (ULONG i = 0; i < NpuAdapter->NodeCount; i++)
            EtNpuNodeSamples[NpuAdapter->FirstNodeIndex + i].Timestamp = 0;
    }

    listEntry = EtProcessBlockListHead.Flink;

    while (listEntry != &EtProcessBlockListHead)
    {
        PET_PROCESS_BLOCK block = CONTAINING_RECORD(listEntry, ET_PROCESS_BLOCK, ListEntry);

        if (block->NpuNodeSamples)
        {
            for (ULONG i = 0; i < NpuAdapter->NodeCount; i++)
                block->NpuNodeSamples[NpuAdapter->FirstNodeIndex + i].Timestamp = 0;
        }

        listEntry = listEntry->Flink;
    }
}

/**
 * Refreshes the LUID of adapters that were restarted.
 *
 * \remarks The kernel assigns a new LUID when the adapter is restarted (driver update,
 * disable/enable), and statistics queried with the previous LUID fail. The node and segment
 * counts are not refreshed, the per-node buffers are allocated during initialization. (#3115)
 */
VOID EtpNpuRefreshAdapterLuids(
    VOID
    )
{
    for (ULONG i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        PETP_NPU_ADAPTER npuAdapter = EtpNpuAdapterList->Items[i];
        D3DKMT_QUERYSTATISTICS queryStatistics;
        D3DKMT_HANDLE adapterHandle;
        LUID adapterLuid;

        if (!npuAdapter->DeviceInterface)
            continue;

        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_ADAPTER;
        queryStatistics.AdapterLuid = npuAdapter->AdapterLuid;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            continue;

        if (!NT_SUCCESS(EtOpenAdapterFromDeviceName(&adapterHandle, &adapterLuid, PhGetString(npuAdapter->DeviceInterface))))
            continue;

        EtCloseAdapterHandle(adapterHandle);

        if (!RtlIsEqualLuid(&npuAdapter->AdapterLuid, &adapterLuid))
        {
            WriteNoFence64((PLONG64)&npuAdapter->AdapterLuid, *(PLONG64)&adapterLuid);
            EtpNpuResetAdapterNodeDeltas(npuAdapter);
        }
    }
}

_Function_class_(PH_CALLBACK_FUNCTION)
VOID NTAPI EtNpuProcessesUpdatedCallback(
    _In_opt_ PVOID Parameter,
    _In_opt_ PVOID Context
    )
{
    PPH_PROVIDER_UPDATED_EVENT updateEvent = Parameter;
    ULONG runCount;
    FLOAT tempNpuUsage = 0;
    ULONG i;
    PLIST_ENTRY listEntry;
    FLOAT maxNodeValue = 0;
    PET_PROCESS_BLOCK maxNodeBlock = NULL;

    if (!updateEvent)
        return;

    runCount = updateEvent->RunCount;

    if (runCount < 2)
        return;

    EtpNpuRefreshAdapterLuids();

    if (EtNpuD3DEnabled)
    {
        FLOAT gpuTotal;
        ULONG64 dedicatedTotal;
        ULONG64 sharedTotal;

        gpuTotal = EtLookupTotalNpuUtilization();
        dedicatedTotal = EtLookupTotalNpuDedicated();
        sharedTotal = EtLookupTotalNpuShared();

        if (gpuTotal > 1)
            gpuTotal = 1;

        if (gpuTotal > tempNpuUsage)
            tempNpuUsage = gpuTotal;

        EtNpuNodeUsage = tempNpuUsage;
        EtNpuDedicatedUsage = dedicatedTotal;
        EtNpuSharedUsage = sharedTotal;
    }
    else
    {
        EtpNpuUpdateSystemSegmentInformation();
        EtNpuNodeUsage = EtpNpuUpdateSystemNodeInformation();
    }

    if (EtNpuSupported && EtpNpuAdapterList->Count)
    {
        FLOAT powerUsage;
        FLOAT temperature;
        ULONG64 fanRpm;

        powerUsage = 0.0f;
        temperature = 0.0f;
        fanRpm = 0;

        for (i = 0; i < EtpNpuAdapterList->Count; i++)
        {
            PETP_NPU_ADAPTER gpuAdapter;
            D3DKMT_HANDLE adapterHandle;
            D3DKMT_ADAPTER_PERFDATA adapterPerfData;

            gpuAdapter = EtpNpuAdapterList->Items[i];

            //
            // jxy-s: we open this frequently, consider opening this once in the list
            //
            if (!NT_SUCCESS(EtOpenAdapterFromDeviceName(&adapterHandle, NULL, PhGetString(gpuAdapter->DeviceInterface))))
                continue;

            RtlZeroMemory(&adapterPerfData, sizeof(D3DKMT_ADAPTER_PERFDATA));

            if (NT_SUCCESS(EtQueryAdapterInformation(
                adapterHandle,
                KMTQAITYPE_ADAPTERPERFDATA,
                &adapterPerfData,
                sizeof(D3DKMT_ADAPTER_PERFDATA)
                )))
            {
                //
                // Use the highest value since we show one graph for all and
                // adapters without sensors report zero. (#3115)
                //
                powerUsage = max(powerUsage, (((FLOAT)adapterPerfData.Power / 1000) * 100));
                temperature = max(temperature, (((FLOAT)adapterPerfData.Temperature / 1000) * 100));
                fanRpm = max(fanRpm, (ULONG64)adapterPerfData.FanRPM);
            }

            EtCloseAdapterHandle(adapterHandle);
        }

        EtNpuPowerUsage = powerUsage;
        EtNpuTemperature = temperature;
        EtNpuFanRpm = fanRpm;

        //
        // Update the limits if we see higher values
        //

        if (EtNpuPowerUsage > EtNpuPowerUsageLimit)
        {
            //
            // Possibly over-clocked power limit
            //
            EtNpuPowerUsageLimit = EtNpuPowerUsage;
        }

        if (EtNpuTemperature > EtNpuTemperatureLimit)
        {
            //
            // Damn that card is hawt
            //
            EtNpuTemperatureLimit = EtNpuTemperature;
        }

        if (EtNpuFanRpm > EtNpuFanRpmLimit)
        {
            //
            // Fan go brrrrrr
            //
            EtNpuFanRpmLimit = EtNpuFanRpm;
        }
    }

    // Update per-process statistics.
    // Note: no lock is needed because we only ever modify the list on this same thread.

    listEntry = EtProcessBlockListHead.Flink;

    while (listEntry != &EtProcessBlockListHead)
    {
        PET_PROCESS_BLOCK block;

        block = CONTAINING_RECORD(listEntry, ET_PROCESS_BLOCK, ListEntry);

        if (block->ProcessItem->State & PH_PROCESS_ITEM_REMOVED)
        {
            listEntry = listEntry->Flink;
            continue;
        }

        if (EtNpuD3DEnabled)
        {
            ULONG64 sharedUsage;
            ULONG64 dedicatedUsage;
            ULONG64 commitUsage;
            ULONG64 dedicatedCommitted;
            ULONG64 sharedCommitted;

            block->NpuNodeUtilization = EtLookupProcessNpuUtilization(block->ProcessItem->ProcessId);

            if (EtLookupProcessNpuMemoryCounters(
                block->ProcessItem->ProcessId,
                &sharedUsage,
                &dedicatedUsage,
                &commitUsage,
                &dedicatedCommitted,
                &sharedCommitted
                ))
            {
                block->NpuSharedUsage = sharedUsage;
                block->NpuDedicatedUsage = dedicatedUsage;
                block->NpuCommitUsage = commitUsage;
                block->NpuDedicatedCommitted = dedicatedCommitted;
                block->NpuSharedCommitted = sharedCommitted;
            }
            else
            {
                block->NpuSharedUsage = 0;
                block->NpuDedicatedUsage = 0;
                block->NpuCommitUsage = 0;
                block->NpuDedicatedCommitted = 0;
                block->NpuSharedCommitted = 0;
            }

            if (runCount != 0)
            {
                block->NpuCurrentUsage = block->NpuNodeUtilization;
                block->NpuCurrentMemUsage = (ULONG)(block->NpuDedicatedUsage / PAGE_SIZE);
                block->NpuCurrentMemSharedUsage = (ULONG)(block->NpuSharedUsage / PAGE_SIZE);
                block->NpuCurrentCommitUsage = (ULONG)(block->NpuCommitUsage / PAGE_SIZE);

                ET_CIRCULAR_BUFFER_ADD_FLOAT(&block->NpuHistory, block->NpuCurrentUsage);
                ET_CIRCULAR_BUFFER_ADD_ULONG(&block->NpuMemoryHistory, block->NpuCurrentMemUsage);
                ET_CIRCULAR_BUFFER_ADD_ULONG(&block->NpuMemorySharedHistory, block->NpuCurrentMemSharedUsage);
                ET_CIRCULAR_BUFFER_ADD_ULONG(&block->NpuCommittedHistory, block->NpuCurrentCommitUsage);
            }
        }
        else
        {
            EtpNpuUpdateProcessSegmentInformation(block);
            EtpNpuUpdateProcessNodeInformation(block);

            if (runCount != 0)
            {
                block->NpuCurrentUsage = block->NpuNodeUtilization;
                block->NpuCurrentMemUsage = (ULONG)(block->NpuDedicatedUsage / PAGE_SIZE);
                block->NpuCurrentMemSharedUsage = (ULONG)(block->NpuSharedUsage / PAGE_SIZE);
                block->NpuCurrentCommitUsage = (ULONG)(block->NpuCommitUsage / PAGE_SIZE);

                PhAddItemCircularBuffer_FLOAT(&block->NpuHistory, block->NpuCurrentUsage);
                PhAddItemCircularBuffer_ULONG(&block->NpuMemoryHistory, block->NpuCurrentMemUsage);
                PhAddItemCircularBuffer_ULONG(&block->NpuMemorySharedHistory, block->NpuCurrentMemSharedUsage);
                PhAddItemCircularBuffer_ULONG(&block->NpuCommittedHistory, block->NpuCurrentCommitUsage);
            }
        }

        if (maxNodeValue < block->NpuNodeUtilization)
        {
            maxNodeValue = block->NpuNodeUtilization;
            maxNodeBlock = block;
        }

        listEntry = listEntry->Flink;
    }

    // Update history buffers.

    if (runCount != 0)
    {
        PhAddItemCircularBuffer_FLOAT(&EtNpuNodeHistory, EtNpuNodeUsage);
        PhAddItemCircularBuffer_ULONG64(&EtNpuDedicatedHistory, EtNpuDedicatedUsage);
        PhAddItemCircularBuffer_ULONG64(&EtNpuSharedHistory, EtNpuSharedUsage);
        if (EtNpuSupported)
        {
            PhAddItemCircularBuffer_FLOAT(&EtNpuPowerUsageHistory, EtNpuPowerUsage);
            PhAddItemCircularBuffer_FLOAT(&EtNpuTemperatureHistory, EtNpuTemperature);
            PhAddItemCircularBuffer_ULONG64(&EtNpuFanRpmHistory, EtNpuFanRpm);
        }

        if (EtNpuD3DEnabled)
        {
            for (i = 0; i < EtNpuTotalNodeCount; i++)
            {
                FLOAT usage;

                usage = EtLookupTotalNpuEngineUtilization(i);

                if (usage > 1)
                    usage = 1;

                PhAddItemCircularBuffer_FLOAT(&EtNpuNodesHistory[i], usage);
            }
        }
        else
        {
            for (i = 0; i < EtNpuTotalNodeCount; i++)
                PhAddItemCircularBuffer_FLOAT(&EtNpuNodesHistory[i], EtNpuNodesUsage[i]);
        }

        if (maxNodeBlock)
        {
            PhAddItemCircularBuffer_ULONG(&EtMaxNpuNodeHistory, HandleToUlong(maxNodeBlock->ProcessItem->ProcessId));
            PhAddItemCircularBuffer_FLOAT(&EtMaxNpuNodeUsageHistory, maxNodeBlock->NpuNodeUtilization);
            PhReferenceProcessRecordForStatistics(maxNodeBlock->ProcessItem->Record);
        }
        else
        {
            PhAddItemCircularBuffer_ULONG(&EtMaxNpuNodeHistory, 0);
            PhAddItemCircularBuffer_FLOAT(&EtMaxNpuNodeUsageHistory, 0);
        }
    }
}

ULONG EtGetNpuAdapterCount(
    VOID
    )
{
    return EtpNpuAdapterList->Count;
}

ULONG EtGetNpuAdapterIndexFromNodeIndex(
    _In_ ULONG NodeIndex
    )
{
    ULONG i;
    PETP_NPU_ADAPTER gpuAdapter;

    for (i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        gpuAdapter = EtpNpuAdapterList->Items[i];

        if (NodeIndex >= gpuAdapter->FirstNodeIndex && NodeIndex < gpuAdapter->FirstNodeIndex + gpuAdapter->NodeCount)
            return i;
    }

    return ULONG_MAX;
}

PPH_STRING EtGetNpuAdapterNodeDescription(
    _In_ ULONG Index,
    _In_ ULONG NodeIndex
    )
{
    PETP_NPU_ADAPTER gpuAdapter;

    if (Index >= EtpNpuAdapterList->Count)
        return NULL;

    gpuAdapter = EtpNpuAdapterList->Items[Index];

    if (!gpuAdapter->NodeNameList)
        return NULL;

    return gpuAdapter->NodeNameList->Items[NodeIndex - gpuAdapter->FirstNodeIndex];
}

PPH_STRING EtGetNpuAdapterDescription(
    _In_ ULONG Index
    )
{
    PPH_STRING description;

    if (Index >= EtpNpuAdapterList->Count)
        return NULL;

    description = ((PETP_NPU_ADAPTER)EtpNpuAdapterList->Items[Index])->Description;

    if (description)
    {
        PhReferenceObject(description);
        return description;
    }
    else
    {
        return NULL;
    }
}

VOID EtQueryProcessNpuStatistics(
    _In_ HANDLE ProcessHandle,
    _Out_ PET_PROCESS_NPU_STATISTICS Statistics
    )
{
    ULONG i;
    ULONG j;
    PETP_NPU_ADAPTER gpuAdapter;
    D3DKMT_QUERYSTATISTICS queryStatistics;

    RtlZeroMemory(Statistics, sizeof(ET_PROCESS_NPU_STATISTICS));

    for (i = 0; i < EtpNpuAdapterList->Count; i++)
    {
        gpuAdapter = EtpNpuAdapterList->Items[i];

        Statistics->SegmentCount += gpuAdapter->SegmentCount;
        Statistics->NodeCount += gpuAdapter->NodeCount;

        for (j = 0; j < gpuAdapter->SegmentCount; j++)
        {
            RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
            queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_SEGMENT;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            queryStatistics.hProcess = ProcessHandle;
            queryStatistics.QueryProcessSegment.SegmentId = j;

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                ULONG64 bytesCommitted;

                if (EtWindowsVersion >= WINDOWS_8)
                    bytesCommitted = queryStatistics.QueryResult.ProcessSegmentInformation.BytesCommitted;
                else
                    bytesCommitted = (ULONG)queryStatistics.QueryResult.ProcessSegmentInformation.BytesCommitted;

                if (RtlCheckBit(&gpuAdapter->ApertureBitMap, j))
                    Statistics->SharedCommitted += bytesCommitted;
                else
                    Statistics->DedicatedCommitted += bytesCommitted;
            }
        }

        for (j = 0; j < gpuAdapter->NodeCount; j++)
        {
            RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
            queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_NODE;
            queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
            queryStatistics.hProcess = ProcessHandle;
            queryStatistics.QueryProcessNode.NodeId = j;

            if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
            {
                Statistics->RunningTime += queryStatistics.QueryResult.ProcessNodeInformation.RunningTime.QuadPart;
                Statistics->ContextSwitches += queryStatistics.QueryResult.ProcessNodeInformation.ContextSwitch;
            }
        }

        RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
        queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS;
        queryStatistics.AdapterLuid = gpuAdapter->AdapterLuid;
        queryStatistics.hProcess = ProcessHandle;

        if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
        {
            Statistics->BytesAllocated += queryStatistics.QueryResult.ProcessInformation.SystemMemory.BytesAllocated;
            Statistics->BytesReserved += queryStatistics.QueryResult.ProcessInformation.SystemMemory.BytesReserved;
            Statistics->WriteCombinedBytesAllocated += queryStatistics.QueryResult.ProcessInformation.SystemMemory.WriteCombinedBytesAllocated;
            Statistics->WriteCombinedBytesReserved += queryStatistics.QueryResult.ProcessInformation.SystemMemory.WriteCombinedBytesReserved;
            Statistics->CachedBytesAllocated += queryStatistics.QueryResult.ProcessInformation.SystemMemory.CachedBytesAllocated;
            Statistics->CachedBytesReserved += queryStatistics.QueryResult.ProcessInformation.SystemMemory.CachedBytesReserved;
            Statistics->SectionBytesAllocated += queryStatistics.QueryResult.ProcessInformation.SystemMemory.SectionBytesAllocated;
            Statistics->SectionBytesReserved += queryStatistics.QueryResult.ProcessInformation.SystemMemory.SectionBytesReserved;
        }
    }
}

D3DKMT_CLIENTHINT EtQueryProcessNpuClientHint(
    _In_ LUID AdapterLuid,
    _In_ HANDLE ProcessHandle
    )
{
    D3DKMT_QUERYSTATISTICS queryStatistics;

    RtlZeroMemory(&queryStatistics, sizeof(D3DKMT_QUERYSTATISTICS));
    queryStatistics.Type = D3DKMT_QUERYSTATISTICS_PROCESS_ADAPTER;
    queryStatistics.AdapterLuid = AdapterLuid;
    queryStatistics.hProcess = ProcessHandle;

    if (NT_SUCCESS(D3DKMTQueryStatistics(&queryStatistics)))
    {
        return queryStatistics.QueryResult.ProcessAdapterInformation.ClientHint;
    }

    return D3DKMT_CLIENTHINT_UNKNOWN;
}
