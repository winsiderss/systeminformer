/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     wj32    2016
 *     dmex    2015-2026
 *
 */

#include "devices.h"

/**
 * Deletes a network adapter entry and releases its resources.
 *
 * \param Object Network adapter entry object.
 * \param Flags Object deletion flags.
 */
_Function_class_(PH_TYPE_DELETE_PROCEDURE)
VOID NetworkEntryDeleteProcedure(
    _In_ PVOID Object,
    _In_ ULONG Flags
    )
{
    PDV_NETADAPTER_ENTRY entry = Object;

    PhAcquireQueuedLockExclusive(&NetworkDevicesListLock);
    PhRemoveItemList(NetworkDevicesList, PhFindItemList(NetworkDevicesList, entry));
    PhReleaseQueuedLockExclusive(&NetworkDevicesListLock);

    DeleteNetAdapterId(&entry->AdapterId);
    PhClearReference(&entry->AdapterName);
    PhClearReference(&entry->AdapterAlias);

    PhDeleteCircularBuffer_ULONG64(&entry->InboundBuffer);
    PhDeleteCircularBuffer_ULONG64(&entry->OutboundBuffer);
}

/**
 * Initializes the network adapter device list and object type.
 */
VOID NetworkDevicesInitialize(
    VOID
    )
{
    NetworkDevicesList = PhCreateList(1);
    NetworkDeviceEntryType = PhCreateObjectType(L"NetworkDeviceEntry", 0, NetworkEntryDeleteProcedure);
}

/**
 * Refreshes all tracked network adapters and samples traffic counters.
 *
 * \param RunCount Current provider update count.
 */
VOID NetworkDevicesUpdate(
    _In_ ULONG RunCount,
    _In_ PPH_PROVIDER_ELAPSED Elapsed
    )
{
    PhAcquireQueuedLockShared(&NetworkDevicesListLock);

    for (ULONG i = 0; i < NetworkDevicesList->Count; i++)
    {
        HANDLE deviceHandle = NULL;
        PDV_NETADAPTER_ENTRY entry;
        ULONG64 networkInOctets = 0;
        ULONG64 networkOutOctets = 0;

        entry = PhReferenceObjectUnsafe(NetworkDevicesList->Items[i]);

        if (!entry)
            continue;

        if (NetAdapterEnableNdis)
        {
            if (NT_SUCCESS(PhCreateFile(
                &deviceHandle,
                &entry->AdapterId.InterfacePath->sr,
                FILE_GENERIC_READ,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                )))
            {
                if (!entry->CheckedDeviceSupport)
                {
                    // Check the network adapter supports the OIDs we're going to be using.
                    if (NetworkAdapterQuerySupported(deviceHandle))
                    {
                        entry->DeviceSupported = TRUE;
                    }

                    entry->CheckedDeviceSupport = TRUE;
                }

                if (!entry->DeviceSupported)
                {
                    // Device is faulty. Close the handle so we can fallback to GetIfEntry.
                    NtClose(deviceHandle);
                    deviceHandle = NULL;
                }
            }
        }

        if (deviceHandle)
        {
            NDIS_STATISTICS_INFO interfaceStats;
            NDIS_LINK_STATE interfaceState;

            if (NT_SUCCESS(NetworkAdapterQueryStatistics(deviceHandle, &interfaceStats)))
            {
                if (FlagOn(interfaceStats.SupportedStatistics, NDIS_STATISTICS_FLAGS_VALID_BYTES_RCV))
                    networkInOctets = interfaceStats.ifHCInOctets;
                else
                    networkInOctets = NetworkAdapterQueryValue(deviceHandle, OID_GEN_BYTES_RCV);

                if (FlagOn(interfaceStats.SupportedStatistics, NDIS_STATISTICS_FLAGS_VALID_BYTES_XMIT))
                    networkOutOctets = interfaceStats.ifHCOutOctets;
                else
                    networkOutOctets = NetworkAdapterQueryValue(deviceHandle, OID_GEN_BYTES_XMIT);
            }
            else
            {
                networkInOctets = NetworkAdapterQueryValue(deviceHandle, OID_GEN_BYTES_RCV);
                networkOutOctets = NetworkAdapterQueryValue(deviceHandle, OID_GEN_BYTES_XMIT);
            }

            if (NT_SUCCESS(NetworkAdapterQueryLinkState(deviceHandle, &interfaceState)))
            {
                entry->DevicePresent = interfaceState.MediaConnectState == MediaConnectStateConnected;
            }
            else
            {
                entry->DevicePresent = FALSE;
            }

            NtClose(deviceHandle);
        }
        else
        {
            MIB_IF_ROW2 interfaceRow;

            if (NT_SUCCESS(NetworkAdapterQueryInterfaceRow(&entry->AdapterId, MibIfEntryNormal, &interfaceRow)))
            {
                networkInOctets = interfaceRow.InOctets;
                networkOutOctets = interfaceRow.OutOctets;

                // HACK: Pull the Adapter name from the current query. (dmex)
                if (!entry->AdapterName && PhCountStringZ(interfaceRow.Description) > 0)
                    entry->AdapterName = PhCreateString(interfaceRow.Description);

                // HACK: Hide the device when it's not operational. (dmex)
                if (interfaceRow.OperStatus == IfOperStatusUp)
                    entry->DevicePresent = TRUE;
                else
                    entry->DevicePresent = FALSE;
            }
            else
            {
                entry->DevicePresent = FALSE;
            }
        }

        if (!entry->DevicePresent)
        {
            entry->NetworkReceiveRaw = 0;
            entry->NetworkSendRaw = 0;
            PhInitializeDelta(&entry->NetworkSendDelta);
            PhInitializeDelta(&entry->NetworkReceiveDelta);
            // Re-arm the first sample, otherwise the counters of the device we reconnect to are
            // reported as a single tick's delta. (dmex)
            entry->HaveFirstSample = FALSE;
        }
        else
        {
            //if (entry->NetworkReceiveRaw < networkInOctets)
            entry->NetworkReceiveRaw = networkInOctets;
            //if (entry->NetworkSendRaw < networkOutOctets)
            entry->NetworkSendRaw = networkOutOctets;

            // Clamped: the adapter counters restart when the device is reset. (dmex)
            PhUpdateDeltaClamped(&entry->NetworkSendDelta, entry->NetworkSendRaw);
            PhUpdateDeltaClamped(&entry->NetworkReceiveDelta, entry->NetworkReceiveRaw);
        }

        // Note: the DevicePresent check keeps the first sample armed across the ticks where the
        // device is missing, so the counters of the device we reconnect to are not reported as a
        // single tick's delta. (dmex)

        if (entry->DevicePresent && !entry->HaveFirstSample)
        {
            entry->NetworkSendDelta.Delta = 0;
            entry->NetworkReceiveDelta.Delta = 0;
            entry->HaveFirstSample = TRUE;
        }

        if (RunCount != 0)
        {
            entry->CurrentNetworkSend = 0;
            entry->CurrentNetworkReceive = 0;

            PhMultiplyDivide64(entry->NetworkSendDelta.Delta, Elapsed->Frequency, Elapsed->Ticks, &entry->CurrentNetworkSend);
            PhMultiplyDivide64(entry->NetworkReceiveDelta.Delta, Elapsed->Frequency, Elapsed->Ticks, &entry->CurrentNetworkReceive);

            PhAddItemCircularBuffer_ULONG64(&entry->OutboundBuffer, entry->CurrentNetworkSend);
            PhAddItemCircularBuffer_ULONG64(&entry->InboundBuffer, entry->CurrentNetworkReceive);
        }

        PhDereferenceObjectDeferDelete(entry);
    }

    PhReleaseQueuedLockShared(&NetworkDevicesListLock);
}

/**
 * Updates cached display information for a network adapter entry.
 *
 * \param DeviceHandle Optional adapter device handle.
 * \param AdapterEntry Target network adapter entry.
 */
VOID NetworkDeviceUpdateDeviceInfo(
    _In_opt_ HANDLE DeviceHandle,
    _In_ PDV_NETADAPTER_ENTRY AdapterEntry
    )
{
    if (PhIsNullOrEmptyString(AdapterEntry->AdapterAlias))
    {
        PhMoveReference(&AdapterEntry->AdapterAlias, NetworkAdapterGetInterfaceAliasFromLuid(&AdapterEntry->AdapterId));
    }

    if (PhIsNullOrEmptyString(AdapterEntry->AdapterName))
    {
        HANDLE deviceHandle = NULL;

        if (DeviceHandle)
        {
            deviceHandle = DeviceHandle;
        }
        else
        {
            if (NetAdapterEnableNdis)
            {
                if (NT_SUCCESS(PhCreateFile(
                    &deviceHandle,
                    &AdapterEntry->AdapterId.InterfacePath->sr,
                    FILE_GENERIC_READ,
                    FILE_ATTRIBUTE_NORMAL,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    FILE_OPEN,
                    FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                    )))
                {
                    if (!AdapterEntry->CheckedDeviceSupport)
                    {
                        // Check the network adapter supports the OIDs we're going to be using.
                        if (NetworkAdapterQuerySupported(deviceHandle))
                        {
                            AdapterEntry->DeviceSupported = TRUE;
                        }

                        AdapterEntry->CheckedDeviceSupport = TRUE;
                    }

                    if (!AdapterEntry->DeviceSupported)
                    {
                        // Device is faulty. Close the handle so we can fallback to GetIfEntry.
                        NtClose(deviceHandle);
                        deviceHandle = NULL;
                    }
                }
            }
        }

        if (deviceHandle)
        {
            if (PhIsNullOrEmptyString(AdapterEntry->AdapterName))
            {
                PhMoveReference(&AdapterEntry->AdapterName, NetworkAdapterQueryName(deviceHandle));
            }

            if (PhIsNullOrEmptyString(AdapterEntry->AdapterName))
            {
                PhMoveReference(&AdapterEntry->AdapterName, NetworkAdapterQueryNameFromInterfaceGuid(&AdapterEntry->AdapterId.InterfaceGuid));
            }

            if (!DeviceHandle && deviceHandle)
            {
                NtClose(deviceHandle);
            }
        }
        else
        {
            MIB_IF_ROW2 interfaceRow;

            if (PhIsNullOrEmptyString(AdapterEntry->AdapterName))
            {
                PhMoveReference(&AdapterEntry->AdapterName, NetworkAdapterQueryNameFromInterfaceGuid(&AdapterEntry->AdapterId.InterfaceGuid));
            }

            if (PhIsNullOrEmptyString(AdapterEntry->AdapterName))
            {
                if (NT_SUCCESS(NetworkAdapterQueryInterfaceRow(&AdapterEntry->AdapterId, MibIfEntryNormalWithoutStatistics, &interfaceRow)))
                {
                    if (PhIsNullOrEmptyString(AdapterEntry->AdapterName) && PhCountStringZ(interfaceRow.Description) > 0)
                    {
                        PhMoveReference(&AdapterEntry->AdapterName, PhCreateString(interfaceRow.Description));
                    }
                }
            }
        }
    }
}

/**
 * Initializes a network adapter identifier.
 *
 * \param Id Destination identifier.
 * \param InterfaceIndex Interface index.
 * \param InterfaceLuid Interface LUID.
 * \param InterfaceGuidString Interface GUID string.
 */
VOID InitializeNetAdapterId(
    _Out_ PDV_NETADAPTER_ID Id,
    _In_ NET_IFINDEX InterfaceIndex,
    _In_ IF_LUID InterfaceLuid,
    _In_ PPH_STRING InterfaceGuidString
    )
{
    Id->InterfaceIndex = InterfaceIndex;
    Id->InterfaceLuid = InterfaceLuid;
    PhSetReference(&Id->InterfaceGuidString, InterfaceGuidString);
    Id->InterfacePath = PhConcatStringRef2(&PhNtDevicePathPrefix, &InterfaceGuidString->sr); // PhNtDosDevicesPrefix

    if (NT_SUCCESS(PhStringToGuid(&InterfaceGuidString->sr, &Id->InterfaceGuid)))
    {
        NOTHING;
    }
}

/**
 * Copies a network adapter identifier.
 *
 * \param Destination Destination identifier.
 * \param Source Source identifier.
 */
VOID CopyNetAdapterId(
    _Out_ PDV_NETADAPTER_ID Destination,
    _In_ PDV_NETADAPTER_ID Source
    )
{
    InitializeNetAdapterId(
        Destination,
        Source->InterfaceIndex,
        Source->InterfaceLuid,
        Source->InterfaceGuidString
        );
}

/**
 * Releases references held by a network adapter identifier.
 *
 * \param Id Identifier to release.
 */
VOID DeleteNetAdapterId(
    _Inout_ PDV_NETADAPTER_ID Id
    )
{
    PhClearReference(&Id->InterfaceGuidString);
    PhClearReference(&Id->InterfacePath);
}

/**
 * Compares two network adapter identifiers.
 *
 * \param Id1 First identifier.
 * \param Id2 Second identifier.
 * \return TRUE if both identifiers refer to the same adapter.
 */
BOOLEAN EquivalentNetAdapterId(
    _In_ PDV_NETADAPTER_ID Id1,
    _In_ PDV_NETADAPTER_ID Id2
    )
{
    if (Id1->InterfaceLuid.Value == Id2->InterfaceLuid.Value)
        return TRUE;

    return FALSE;
}

/**
 * Creates and registers a network adapter entry.
 *
 * \param Id Network adapter identifier.
 * \return Newly created network adapter entry.
 */
PDV_NETADAPTER_ENTRY CreateNetAdapterEntry(
    _In_ PDV_NETADAPTER_ID Id
    )
{
    PDV_NETADAPTER_ENTRY entry;
    ULONG sampleCount;

    entry = PhCreateObjectZero(sizeof(DV_NETADAPTER_ENTRY), NetworkDeviceEntryType);
    CopyNetAdapterId(&entry->AdapterId, Id);

    sampleCount = PhGetIntegerSetting(SETTING_SAMPLE_COUNT);
    PhInitializeCircularBuffer_ULONG64(&entry->InboundBuffer, sampleCount);
    PhInitializeCircularBuffer_ULONG64(&entry->OutboundBuffer, sampleCount);

    PhAcquireQueuedLockExclusive(&NetworkDevicesListLock);
    PhAddItemList(NetworkDevicesList, entry);
    PhReleaseQueuedLockExclusive(&NetworkDevicesListLock);

    return entry;
}
