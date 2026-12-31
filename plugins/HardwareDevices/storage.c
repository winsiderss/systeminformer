/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     dmex    2015-2026
 *
 */

#include "devices.h"
#include <ntdddisk.h>
#define PHNT_DEVICE_MAP 1

/**
 * Queries the DOS mount points for a given disk device number.
 *
 * \param DeviceNumber The disk device number.
 * \return A string containing the DOS mount points.
 */
PPH_STRING DiskDriveQueryDosMountPoints(
    _In_ ULONG DeviceNumber
    )
{
    WCHAR deviceNameBuffer[7] = L"\\??\\ :";
    PH_STRINGREF deviceName;
    PH_STRING_BUILDER stringBuilder;

    PhInitializeStringBuilder(&stringBuilder, DOS_MAX_PATH_LENGTH);

#ifdef PHNT_DEVICE_MAP
    ULONG deviceMap = 0;
    PhGetProcessDeviceMap(NtCurrentProcess(), &deviceMap);
#endif

    for (ULONG i = 0; i < 0x1A; i++)
    {
        HANDLE deviceHandle;

#ifdef PHNT_DEVICE_MAP
        if (deviceMap)
        {
            if (!(deviceMap & (0x1 << i)))
                continue;
        }
#endif
        deviceNameBuffer[4] = (WCHAR)('A' + i);
        deviceName.Buffer = deviceNameBuffer;
        deviceName.Length = 6 * sizeof(WCHAR);

        if (NT_SUCCESS(PhCreateFile(
            &deviceHandle,
            &deviceName,
            FILE_READ_ATTRIBUTES | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            )))
        {
            ULONG deviceNumber = ULONG_MAX; // Note: Do not initialize to zero.
            DEVICE_TYPE deviceType = 0;

            if (NT_SUCCESS(DiskDriveQueryDeviceTypeAndNumber(
                deviceHandle,
                &deviceNumber,
                &deviceType
                )))
            {
                // Note: The device number is not locally unique. If there are bug reports about incorrect mount points
                // for disks then remove the check for FILE_DEVICE_CD_ROM and replace it with deviceType==FILE_DEVICE_DISK (dmex)
                if (deviceNumber == DeviceNumber && deviceType != FILE_DEVICE_CD_ROM)
                {
                    PH_FORMAT format[2];
                    SIZE_T returnLength;
                    WCHAR formatBuffer[0x100];

                    PhInitFormatC(&format[0], deviceNameBuffer[4]);
                    PhInitFormatS(&format[1], L": ");

                    if (PhFormatToBuffer(format, RTL_NUMBER_OF(format), formatBuffer, sizeof(formatBuffer), &returnLength))
                    {
                        PhAppendStringBuilderEx(&stringBuilder, formatBuffer, returnLength - sizeof(UNICODE_NULL));
                    }
                    else
                    {
                        PhAppendFormatStringBuilder(&stringBuilder, L"%c: ", deviceName.Buffer[4]);
                    }
                }
            }

            NtClose(deviceHandle);
        }
    }

    if (stringBuilder.String->Length != 0)
        PhRemoveEndStringBuilder(&stringBuilder, 1);

    return PhFinalStringBuilderString(&stringBuilder);
}

/**
 * Queries the mount point handles for a given disk device number.
 *
 * \param DeviceNumber The disk device number.
 * \return A list of disk handle entries.
 */
PPH_LIST DiskDriveQueryMountPointHandles(
    _In_ ULONG DeviceNumber
    )
{
    WCHAR deviceNameBuffer[7] = L"\\??\\?:";
    PH_STRINGREF deviceName;
    PPH_LIST deviceList;

#ifdef PHNT_DEVICE_MAP
    ULONG deviceMap = 0;
    PhGetProcessDeviceMap(NtCurrentProcess(), &deviceMap);
#endif

    deviceList = PhCreateList(2);

    for (ULONG i = 0; i < 26; i++)
    {
        NTSTATUS status;
        HANDLE deviceHandle = NULL;

#ifdef PHNT_DEVICE_MAP
        if (deviceMap)
        {
            if (!(deviceMap & (0x1 << i)))
                continue;
        }
#endif
        deviceNameBuffer[4] = (WCHAR)('A' + i);
        deviceName.Buffer = deviceNameBuffer;
        deviceName.Length = 6 * sizeof(WCHAR);

        status = PhCreateFile(
            &deviceHandle,
            &deviceName,
            PhGetOwnTokenAttributes().Elevated ? FILE_GENERIC_READ : FILE_READ_ATTRIBUTES | FILE_TRAVERSE | SYNCHRONIZE,
            FILE_ATTRIBUTE_NORMAL,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            FILE_OPEN,
            FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
            );

        if (status == STATUS_ACCESS_DENIED)
        {
            status = PhCreateFile(
                &deviceHandle,
                &deviceName,
                FILE_READ_ATTRIBUTES | SYNCHRONIZE,
                FILE_ATTRIBUTE_NORMAL,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                FILE_OPEN,
                FILE_NON_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT
                );
        }

        if (NT_SUCCESS(status))
        {
            ULONG deviceNumber = ULONG_MAX;
            DEVICE_TYPE deviceType = 0;

            if (NT_SUCCESS(DiskDriveQueryDeviceTypeAndNumber(
                deviceHandle,
                &deviceNumber,
                &deviceType
                )))
            {
                // Note: The device number is not locally unique. If there are bug reports about incorrect mount points
                // for disks then remove the check for FILE_DEVICE_CD_ROM and replace it with deviceType==FILE_DEVICE_DISK (dmex)
                if (deviceNumber == DeviceNumber && deviceType != FILE_DEVICE_CD_ROM)
                {
                    PDISK_HANDLE_ENTRY entry;

                    entry = PhAllocateZero(sizeof(DISK_HANDLE_ENTRY));
                    entry->DeviceLetter = deviceNameBuffer[4];
                    entry->DeviceHandle = deviceHandle;

                    PhAddItemList(deviceList, entry);
                }
                else
                {
                    NtClose(deviceHandle);
                }
            }
            else
            {
                NtClose(deviceHandle);
            }
        }
    }

    return deviceList;
}

/**
 * Closes the mount point handles.
 *
 * \param MountPointHandles A list of mount point handles.
 */
VOID DiskDriveCloseMountPointHandles(
    _In_ PPH_LIST MountPointHandles
    )
{
    for (ULONG i = 0; i < MountPointHandles->Count; i++)
    {
        PDISK_HANDLE_ENTRY entry = MountPointHandles->Items[i];

        if (entry->DeviceHandle)
        {
            NtClose(entry->DeviceHandle);
            entry->DeviceHandle = NULL;
        }

        PhFree(entry);
    }

    PhDereferenceObject(MountPointHandles);
}

/**
 * Converts one of the offset-addressed strings in a storage device descriptor.
 *
 * The descriptor comes from the device stack and its offsets are not guaranteed
 * to be inside the bytes the IOCTL actually returned, so the offset is validated
 * and a terminator is required within the remaining span. (dmex)
 *
 * \param Descriptor The device descriptor.
 * \param BufferLength The number of bytes the IOCTL returned.
 * \param Offset The descriptor-relative offset of the string, or zero.
 * \return A trimmed string, or an empty string when the offset is absent or invalid.
 */
PPH_STRING DiskDriveQueryDescriptorString(
    _In_reads_bytes_(BufferLength) PSTORAGE_DEVICE_DESCRIPTOR Descriptor,
    _In_ ULONG BufferLength,
    _In_ ULONG Offset
    )
{
    PPH_STRING string;
    PPH_STRING trimmed;
    PSTR start;
    SIZE_T length;

    if (Offset == 0 || Offset >= BufferLength)
        return PhReferenceEmptyString();

    start = PTR_ADD_OFFSET(Descriptor, Offset);
    length = BufferLength - Offset;

    if (!memchr(start, ANSI_NULL, length))
        return PhReferenceEmptyString();

    string = PhConvertUtf8ToUtf16(start);
    trimmed = PhTrimStringZ(&string->sr, 0, L" \t\r\n");
    PhDereferenceObject(string);

    return trimmed;
}

/**
 * Queries device information.
 *
 * \param DeviceHandle A handle to the device.
 * \param DiskVendor A pointer to a variable that receives the disk vendor.
 * \param DiskModel A pointer to a variable that receives the disk model.
 * \param DiskRevision A pointer to a variable that receives the disk revision.
 * \param DiskSerial A pointer to a variable that receives the disk serial.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryDeviceInformation(
    _In_ HANDLE DeviceHandle,
    _Out_opt_ PPH_STRING* DiskVendor,
    _Out_opt_ PPH_STRING* DiskModel,
    _Out_opt_ PPH_STRING* DiskRevision,
    _Out_opt_ PPH_STRING* DiskSerial
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    ULONG returnLength;
    STORAGE_PROPERTY_QUERY query;
    PSTORAGE_DESCRIPTOR_HEADER buffer;
    PSTORAGE_DEVICE_DESCRIPTOR deviceDescriptor;

    query.QueryType = PropertyStandardQuery;
    query.PropertyId = StorageDeviceProperty;

    bufferLength = sizeof(STORAGE_DESCRIPTOR_HEADER);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    returnLength = 0;

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        &query,
        sizeof(STORAGE_PROPERTY_QUERY),
        buffer,
        bufferLength,
        &returnLength
        );

    if (!NT_SUCCESS(status))
    {
        PhFree(buffer);
        return status;
    }

    if (returnLength < sizeof(STORAGE_DESCRIPTOR_HEADER))
    {
        PhFree(buffer);
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    bufferLength = buffer->Size;
    PhFree(buffer);

    // The device reports the descriptor size; it must at least cover the fields
    // read below. (dmex)
    if (bufferLength < sizeof(STORAGE_DEVICE_DESCRIPTOR))
        return STATUS_INFO_LENGTH_MISMATCH;

    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    returnLength = 0;

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        &query,
        sizeof(STORAGE_PROPERTY_QUERY),
        buffer,
        bufferLength,
        &returnLength
        );

    if (!NT_SUCCESS(status))
    {
        PhFree(buffer);
        return status;
    }

    // The bytes actually returned are authoritative for the offset checks below,
    // not the size the device declared. (dmex)
    if (returnLength < sizeof(STORAGE_DEVICE_DESCRIPTOR) || returnLength > bufferLength)
    {
        PhFree(buffer);
        return STATUS_INFO_LENGTH_MISMATCH;
    }

    deviceDescriptor = (PSTORAGE_DEVICE_DESCRIPTOR)buffer;

    if (DiskVendor)
        *DiskVendor = DiskDriveQueryDescriptorString(deviceDescriptor, returnLength, deviceDescriptor->VendorIdOffset);

    if (DiskModel)
        *DiskModel = DiskDriveQueryDescriptorString(deviceDescriptor, returnLength, deviceDescriptor->ProductIdOffset);

    if (DiskRevision)
        *DiskRevision = DiskDriveQueryDescriptorString(deviceDescriptor, returnLength, deviceDescriptor->ProductRevisionOffset);

    if (DiskSerial)
        *DiskSerial = DiskDriveQueryDescriptorString(deviceDescriptor, returnLength, deviceDescriptor->SerialNumberOffset);

    PhFree(buffer);

    return status;
}

/**
 * Queries the device type and number.
 *
 * \param DeviceHandle A handle to the device.
 * \param DeviceNumber A pointer to a variable that receives the device number.
 * \param DeviceType A pointer to a variable that receives the device type.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryDeviceTypeAndNumber(
    _In_ HANDLE DeviceHandle,
    _Out_opt_ PULONG DeviceNumber,
    _Out_opt_ DEVICE_TYPE* DeviceType
    )
{
    NTSTATUS status;
    STORAGE_DEVICE_NUMBER result;

    RtlZeroMemory(&result, sizeof(STORAGE_DEVICE_NUMBER));

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_GET_DEVICE_NUMBER,
        NULL,
        0,
        &result,
        sizeof(STORAGE_DEVICE_NUMBER),
        NULL
        );

    if (NT_SUCCESS(status))
    {
        if (DeviceType)
        {
            *DeviceType = result.DeviceType;
        }

        if (DeviceNumber)
        {
            *DeviceNumber = result.DeviceNumber;
        }
    }

    return status;
}

/**
 * Queries the disk performance statistics.
 *
 * \param DeviceHandle A handle to the device.
 * \param Info A pointer to a variable that receives the disk performance statistics.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryStatistics(
    _In_ HANDLE DeviceHandle,
    _Out_ PDISK_PERFORMANCE Info
    )
{
    NTSTATUS status;
    DISK_PERFORMANCE result;

    RtlZeroMemory(&result, sizeof(DISK_PERFORMANCE));

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_DISK_PERFORMANCE, // IOCTL_DISK_GET_PERFORMANCE_INFO (ntdddisk.h)
        NULL,
        0,
        &result,
        sizeof(DISK_PERFORMANCE),
        NULL
        );

    if (NT_SUCCESS(status))
    {
        *Info = result;
    }

    return status;
}

DEFINE_GUID(DiskPerfGuid, 0xBDD865D1, 0xD7C1, 0x11D0, 0xA5, 0x01, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0x10);
static typeof(&WmiOpenBlock) WmiOpenBlock_I = NULL;
static typeof(&WmiQueryAllDataW) WmiQueryAllDataW_I = NULL;
static typeof(&WmiCloseBlock) WmiCloseBlock_I = NULL;
static PH_INITONCE Advapi32InitOnce = PH_INITONCE_INIT;
static PVOID Advapi32BaseAddress = NULL;

/**
 * Initializes the Advapi32 function imports.
 *
 * \return TRUE if successful, FALSE otherwise.
 */
static BOOLEAN DiskDriveInitializeAdvapi32FunctionImports(
    VOID
    )
{
    if (PhBeginInitOnce(&Advapi32InitOnce))
    {
        if (Advapi32BaseAddress = PhLoadLibrary(L"advapi32.dll"))
        {
            WmiOpenBlock_I = PhGetProcedureAddress(Advapi32BaseAddress, "WmiOpenBlock", 0);
            WmiQueryAllDataW_I = PhGetProcedureAddress(Advapi32BaseAddress, "WmiQueryAllDataW", 0);
            WmiCloseBlock_I = PhGetProcedureAddress(Advapi32BaseAddress, "WmiCloseBlock", 0);
        }

        PhEndInitOnce(&Advapi32InitOnce);
    }

    if (
        Advapi32BaseAddress &&
        WmiOpenBlock_I &&
        WmiQueryAllDataW_I &&
        WmiCloseBlock_I
        )
    {
        return TRUE;
    }

    return FALSE;
}

/**
 * Queries the disk performance statistics using WMI.
 *
 * \param DeviceHandle A handle to the device.
 * \param Info A pointer to a variable that receives the disk performance statistics.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryStatisticsWmi(
    _In_ HANDLE DeviceHandle,
    _Out_ PDISK_PERFORMANCE Info
    )
{
    NTSTATUS status;
    ULONG deviceNumber;
    HANDLE dataBlockHandle;
    ULONG bufferLength;
    ULONG wmiStatus;
    PWNODE_ALL_DATA allData;
    PDISK_PERFORMANCE result;

    deviceNumber = ULONG_MAX;
    dataBlockHandle = NULL;
    bufferLength = 0;
    allData = NULL;
    result = NULL;

    RtlZeroMemory(Info, sizeof(DISK_PERFORMANCE));

    if (!DiskDriveInitializeAdvapi32FunctionImports())
        return STATUS_PROCEDURE_NOT_FOUND;

    status = DiskDriveQueryDeviceTypeAndNumber(
        DeviceHandle,
        &deviceNumber,
        NULL
        );

    if (!NT_SUCCESS(status))
        return status;

    wmiStatus = WmiOpenBlock_I(
        &DiskPerfGuid,
        GENERIC_READ,
        &dataBlockHandle
        );

    if (wmiStatus != ERROR_SUCCESS)
        return PhDosErrorToNtStatus(wmiStatus);

    wmiStatus = WmiQueryAllDataW_I(
        dataBlockHandle,
        &bufferLength,
        NULL
        );

    if (wmiStatus != ERROR_MORE_DATA && wmiStatus != ERROR_INSUFFICIENT_BUFFER)
    {
        status = PhDosErrorToNtStatus(wmiStatus);
        goto CleanupExit;
    }

    allData = PhAllocateZero(bufferLength);

    wmiStatus = WmiQueryAllDataW_I(
        dataBlockHandle,
        &bufferLength,
        allData
        );

    if (wmiStatus != ERROR_SUCCESS)
    {
        status = PhDosErrorToNtStatus(wmiStatus);
        goto CleanupExit;
    }

    if (bufferLength < sizeof(WNODE_ALL_DATA) ||
        !(allData->WnodeHeader.Flags & WNODE_FLAG_ALL_DATA) ||
        allData->WnodeHeader.BufferSize > bufferLength)
    {
        status = STATUS_INFO_LENGTH_MISMATCH;
        goto CleanupExit;
    }

    status = STATUS_WMI_INSTANCE_NOT_FOUND;

    // Every offset and length below is provider supplied, so all arithmetic is
    // overflow checked and every read is bounded by the returned buffer length.
    {
        BOOLEAN fixedInstanceSize = FlagOn(allData->WnodeHeader.Flags, WNODE_FLAG_FIXED_INSTANCE_SIZE);
        ULONG instanceCount = allData->InstanceCount;
        ULONG i = 0;

        while (i < instanceCount)
        {
            ULONG instanceOffset;
            ULONG instanceLength;
            ULONG instanceEnd;
            PDISK_PERFORMANCE instanceData;

            if (fixedInstanceSize)
            {
                ULONG relativeOffset;

                if (!NT_SUCCESS(RtlULongMult(allData->FixedInstanceSize, i, &relativeOffset)))
                    break;
                if (!NT_SUCCESS(RtlULongAdd(allData->DataBlockOffset, relativeOffset, &instanceOffset)))
                    break;

                instanceLength = allData->FixedInstanceSize;
            }
            else
            {
                ULONG arrayOffset;
                ULONG arrayEnd;

                // The OffsetInstanceDataAndLength array must hold entry i.
                if (!NT_SUCCESS(RtlULongMult(i, sizeof(OFFSETINSTANCEDATAANDLENGTH), &arrayOffset)))
                    break;
                if (!NT_SUCCESS(RtlULongAdd(FIELD_OFFSET(WNODE_ALL_DATA, OffsetInstanceDataAndLength), arrayOffset, &arrayEnd)))
                    break;
                if (!NT_SUCCESS(RtlULongAdd(arrayEnd, sizeof(OFFSETINSTANCEDATAANDLENGTH), &arrayEnd)))
                    break;
                if (arrayEnd > bufferLength)
                    break;

                instanceOffset = allData->OffsetInstanceDataAndLength[i].OffsetInstanceData;
                instanceLength = allData->OffsetInstanceDataAndLength[i].LengthInstanceData;
            }

            i++;

            if (instanceLength < sizeof(DISK_PERFORMANCE))
                continue;
            if (!NT_SUCCESS(RtlULongAdd(instanceOffset, sizeof(DISK_PERFORMANCE), &instanceEnd)))
                continue;
            if (instanceEnd > bufferLength)
                continue;

            instanceData = PTR_ADD_OFFSET(allData, instanceOffset);

            if (instanceData->StorageDeviceNumber != deviceNumber)
                continue;

            result = instanceData;
            status = STATUS_SUCCESS;
            break;
        }
    }

    if (NT_SUCCESS(status))
    {
        *Info = *result;
    }

CleanupExit:

    if (allData)
        PhFree(allData);

    if (dataBlockHandle)
        WmiCloseBlock_I(dataBlockHandle);

    return status;
}

/**
 * Queries the disk geometry and capacity.
 *
 * \param DeviceHandle A handle to the device.
 * \return A string containing the disk capacity.
 */
PPH_STRING DiskDriveQueryGeometry(
    _In_ HANDLE DeviceHandle
    )
{
    {
        DISK_GEOMETRY_EX result;

        RtlZeroMemory(&result, sizeof(DISK_GEOMETRY_EX));

        if (NT_SUCCESS(PhDeviceIoControlFile(
            DeviceHandle,
            IOCTL_DISK_GET_DRIVE_GEOMETRY_EX,
            NULL,
            0,
            &result,
            sizeof(DISK_GEOMETRY_EX),
            NULL
            )))
        {
            ULONG64 formattedSize = result.Geometry.Cylinders.QuadPart * result.Geometry.TracksPerCylinder * result.Geometry.SectorsPerTrack * result.Geometry.BytesPerSector;
            ULONG64 capacitySize = result.DiskSize.QuadPart;

            return PhFormatSize(capacitySize, ULONG_MAX);
        }
    }

    {
        DISK_GEOMETRY result;

        RtlZeroMemory(&result, sizeof(DISK_GEOMETRY));

        if (NT_SUCCESS(PhDeviceIoControlFile(
            DeviceHandle,
            IOCTL_DISK_GET_DRIVE_GEOMETRY,
            NULL,
            0,
            &result,
            sizeof(DISK_GEOMETRY),
            NULL
            )))
        {
            return PhFormatSize(result.Cylinders.QuadPart * result.TracksPerCylinder * result.SectorsPerTrack * result.BytesPerSector, ULONG_MAX);
        }
    }

    {
        GET_LENGTH_INFORMATION result;

        RtlZeroMemory(&result, sizeof(GET_LENGTH_INFORMATION));

        if (NT_SUCCESS(PhDeviceIoControlFile(
            DeviceHandle,
            IOCTL_DISK_GET_LENGTH_INFO, // requires FILE_GENERIC_READ (dmex)
            NULL,
            0,
            &result,
            sizeof(GET_LENGTH_INFORMATION),
            NULL
            )))
        {
            return PhFormatSize(result.Length.QuadPart, ULONG_MAX);
        }
    }

    {
        STORAGE_READ_CAPACITY result;

        RtlZeroMemory(&result, sizeof(STORAGE_READ_CAPACITY));
        result.Version = sizeof(STORAGE_READ_CAPACITY);

        if (NT_SUCCESS(PhDeviceIoControlFile(
            DeviceHandle,
            IOCTL_STORAGE_READ_CAPACITY, // requires FILE_GENERIC_READ (dmex)
            NULL,
            0,
            &result,
            sizeof(STORAGE_READ_CAPACITY),
            NULL
            )))
        {
            if (RTL_CONTAINS_FIELD(&result, result.Size, DiskLength))
            {
                return PhFormatSize(result.DiskLength.QuadPart, ULONG_MAX);
            }
        }
    }

    return PhReferenceEmptyString();
}

/**
 * Queries for imminent disk failure and SMART attributes.
 *
 * \param DeviceHandle A handle to the device.
 * \param DiskSmartAttributes A pointer to a variable that receives the SMART attributes list.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryImminentFailure(
    _In_ HANDLE DeviceHandle,
    _Out_ PPH_LIST* DiskSmartAttributes
    )
{
    NTSTATUS status;
    STORAGE_PREDICT_FAILURE storagePredictFailure;

    RtlZeroMemory(&storagePredictFailure, sizeof(STORAGE_PREDICT_FAILURE));

    // * IOCTL_STORAGE_PREDICT_FAILURE returns an opaque 512-byte vendor-specific information block, which
    //      in all cases contains SMART attribute information (2 bytes header + 12 bytes each attribute).
    // * This works without admin rights but doesn't support other features like logs and self-tests.
    // * It works for (S)ATA devices but not for USB.

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_PREDICT_FAILURE,
        NULL,
        0,
        &storagePredictFailure,
        sizeof(STORAGE_PREDICT_FAILURE),
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PPH_LIST diskAttributeList;
        //USHORT structureVersion = (USHORT)(storagePredictFailure.VendorSpecific[0] * 256 + storagePredictFailure.VendorSpecific[1]);
        //USHORT majorVersion = HIBYTE(structureVersion);
        //USHORT minorVersion = LOBYTE(structureVersion);
        //TODO: include storagePredictFailure.PredictFailure;

        diskAttributeList = PhCreateList(30);

        //An attribute is a one-byte value ranging from 1 to 253 (FDh).
        //The initial default value is 100 (64h).
        //The value and the intertretation of the value are vendor-specific.
        //Attribute values are read-only to the host.
        //A device may report up to 30 attributes to the host.
        //Values of 00h, FEh and FFh are invalid.
        //When attribute values are updated by the device depends on the specific attribute. Some are updated as
        //the disk operates, some are only updated during SMART self-tests, or at special events like power-on or
        //unloading the heads of a disk drive, etc

        //Each attribute may have an associated threshold. When the value exceeds the threshold, the attribute
        //triggers a SMART 'threshold exceeded' event. This event indicates that either the disk is expected to fail
        //in less than 24 hours or it has exceeded its design or usage lifetime.
        //When an attribute value is greater than or equal to the threshold, the threshold is considered to be
        //exceeded. A flag is set indicating that failure is likely.
        //There is no standard way for a host to read or change attribute thresholds.
        //See the SMART(RETURN STATUS) command for information about how a device reports that a
        //threshold has been exceeded.
        // TODO: Query thresholds.

        for (UCHAR i = 0; i < 30; ++i)
        {
            PSMART_ATTRIBUTE attribute = PTR_ADD_OFFSET(storagePredictFailure.VendorSpecific, i * sizeof(SMART_ATTRIBUTE) + SMART_HEADER_SIZE);

            // Attribute values 0x00, 0xFE, 0xFF are invalid.
            // There is no requirement that attributes be in any particular order.
            if (
                attribute->Id != 0x00 &&
                attribute->Id != 0xFE &&
                attribute->Id != 0xFF
                )
            {
                PSMART_ATTRIBUTES info;

                info = PhAllocateZero(sizeof(SMART_ATTRIBUTES));
                info->AttributeId = attribute->Id;
                info->CurrentValue = attribute->CurrentValue;
                info->WorstValue = attribute->WorstValue;

                // TODO: These flag offsets might be off-by-one.
                info->Advisory = (attribute->Flags & 0x1) == 0x0;
                info->FailureImminent = (attribute->Flags & 0x1) == 0x1;
                info->OnlineDataCollection = (attribute->Flags & 0x2) == 0x2;
                info->Performance = (attribute->Flags & 0x3) == 0x3;
                info->ErrorRate = (attribute->Flags & 0x4) == 0x4;
                info->EventCount = (attribute->Flags & 0x5) == 0x5;
                info->SelfPreserving = (attribute->Flags & 0x6) == 0x6;

                info->RawValue = MAKELONG(
                    MAKEWORD(attribute->RawValue[0], attribute->RawValue[1]),
                    MAKEWORD(attribute->RawValue[2], attribute->RawValue[3])
                    );
                // Missing 2 raw values.

                PhAddItemList(diskAttributeList, info);
            }
        }

        *DiskSmartAttributes = diskAttributeList;
    }

    return status;
}

/**
 * Queries the NVMe health information log.
 *
 * \param DeviceHandle A handle to the device.
 * \param HealthInfo A pointer to a variable that receives the NVMe health information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryNvmeHealthInfo(
    _In_ HANDLE DeviceHandle,
    _Out_ PNVME_HEALTH_INFO_LOG HealthInfo
    )
{
    NTSTATUS status = 0;
    ULONG returnedLength = 0;
    PSTORAGE_PROPERTY_QUERY query = NULL;
    PSTORAGE_PROTOCOL_SPECIFIC_DATA protocolData = NULL;
    BYTE buffer[FIELD_OFFSET(STORAGE_PROPERTY_QUERY, AdditionalParameters) + sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA) + sizeof(NVME_HEALTH_INFO_LOG)];

    RtlZeroMemory(buffer, sizeof(buffer));

    query = (PSTORAGE_PROPERTY_QUERY)buffer;
    query->PropertyId = StorageDeviceProtocolSpecificProperty;
    query->QueryType = PropertyStandardQuery;

    protocolData = (PSTORAGE_PROTOCOL_SPECIFIC_DATA)query->AdditionalParameters;
    protocolData->ProtocolType = ProtocolTypeNvme;
    protocolData->DataType = NVMeDataTypeLogPage;
    protocolData->ProtocolDataRequestValue = NVME_LOG_PAGE_HEALTH_INFO;
    protocolData->ProtocolDataRequestSubValue = 0;  // This will be passed as the lower 32 bit of log page offset if controller supports extended data for the Get Log Page.
    protocolData->ProtocolDataRequestSubValue2 = 0; // This will be passed as the higher 32 bit of log page offset if controller supports extended data for the Get Log Page.
    protocolData->ProtocolDataRequestSubValue3 = 0; // This will be passed as Log Specific Identifier in CDW11.
    protocolData->ProtocolDataRequestSubValue4 = 0; // This will map to STORAGE_PROTOCOL_DATA_SUBVALUE_GET_LOG_PAGE definition, then user can pass Retain Asynchronous Event, Log Specific Field.
    protocolData->ProtocolDataOffset = sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA);
    protocolData->ProtocolDataLength = sizeof(NVME_HEALTH_INFO_LOG);

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        buffer,
        sizeof(buffer),
        buffer,
        sizeof(buffer),
        &returnedLength
        );

    if (!NT_SUCCESS(status))
        return status;

    if (returnedLength < sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR))
        return STATUS_UNSUCCESSFUL;

    PSTORAGE_PROTOCOL_DATA_DESCRIPTOR protocolDataDescr = (PSTORAGE_PROTOCOL_DATA_DESCRIPTOR)buffer;

    if (protocolDataDescr->Version != sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR) ||
        protocolDataDescr->Size != sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR))
        return STATUS_UNSUCCESSFUL;

    protocolData = &protocolDataDescr->ProtocolSpecificData;

    if (protocolData->ProtocolDataOffset < sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA) ||
        protocolData->ProtocolDataLength < sizeof(NVME_HEALTH_INFO_LOG))
        return STATUS_UNSUCCESSFUL;

    // ProtocolDataOffset is relative to ProtocolSpecificData and is driver supplied;
    // the log must lie wholly inside the bytes that were returned.
    {
        ULONG logOffset;
        ULONG logEnd;

        if (!NT_SUCCESS(RtlULongAdd(FIELD_OFFSET(STORAGE_PROTOCOL_DATA_DESCRIPTOR, ProtocolSpecificData), protocolData->ProtocolDataOffset, &logOffset)))
            return STATUS_UNSUCCESSFUL;
        if (!NT_SUCCESS(RtlULongAdd(logOffset, sizeof(NVME_HEALTH_INFO_LOG), &logEnd)))
            return STATUS_UNSUCCESSFUL;
        if (logEnd > min(returnedLength, (ULONG)sizeof(buffer)))
            return STATUS_UNSUCCESSFUL;
    }

    *HealthInfo = *(PNVME_HEALTH_INFO_LOG)PTR_ADD_OFFSET(protocolData, protocolData->ProtocolDataOffset);
    return STATUS_SUCCESS;
}

/**
 * Queries NVMe protocol specific data (log page or identify data).
 *
 * \param DeviceHandle A handle to the device.
 * \param DataType The NVMe data type (NVMeDataTypeLogPage or NVMeDataTypeIdentify).
 * \param RequestValue The log page identifier or identify CNS value.
 * \param RequestSubValue The log page offset or identify namespace identifier.
 * \param DataLength The number of bytes requested.
 * \param Buffer A pointer to a variable that receives the allocated data. Free with PhFree.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryNvmeProtocolData(
    _In_ HANDLE DeviceHandle,
    _In_ ULONG DataType,
    _In_ ULONG RequestValue,
    _In_ ULONG RequestSubValue,
    _In_ ULONG DataLength,
    _Out_ PVOID* Buffer
    )
{
    NTSTATUS status;
    ULONG returnedLength = 0;
    ULONG bufferLength;
    PVOID buffer;
    PSTORAGE_PROPERTY_QUERY query;
    PSTORAGE_PROTOCOL_SPECIFIC_DATA protocolData;
    PSTORAGE_PROTOCOL_DATA_DESCRIPTOR protocolDataDescr;
    ULONG dataOffset;
    ULONG dataEnd;
    PVOID data;

    if (DataLength == 0 || DataLength > PAGE_SIZE * 16)
        return STATUS_INVALID_PARAMETER;

    bufferLength = FIELD_OFFSET(STORAGE_PROPERTY_QUERY, AdditionalParameters) + sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA) + DataLength;
    bufferLength = max(bufferLength, (ULONG)(sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR) + DataLength));
    buffer = PhAllocateZero(bufferLength);

    query = (PSTORAGE_PROPERTY_QUERY)buffer;
    query->PropertyId = StorageDeviceProtocolSpecificProperty;
    query->QueryType = PropertyStandardQuery;

    protocolData = (PSTORAGE_PROTOCOL_SPECIFIC_DATA)query->AdditionalParameters;
    protocolData->ProtocolType = ProtocolTypeNvme;
    protocolData->DataType = DataType;
    protocolData->ProtocolDataRequestValue = RequestValue;
    protocolData->ProtocolDataRequestSubValue = RequestSubValue;
    protocolData->ProtocolDataOffset = sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA);
    protocolData->ProtocolDataLength = DataLength;

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_STORAGE_QUERY_PROPERTY,
        buffer,
        bufferLength,
        buffer,
        bufferLength,
        &returnedLength
        );

    if (!NT_SUCCESS(status))
        goto CleanupExit;

    status = STATUS_UNSUCCESSFUL;

    if (returnedLength < sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR))
        goto CleanupExit;

    protocolDataDescr = (PSTORAGE_PROTOCOL_DATA_DESCRIPTOR)buffer;

    if (protocolDataDescr->Version != sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR) ||
        protocolDataDescr->Size != sizeof(STORAGE_PROTOCOL_DATA_DESCRIPTOR))
        goto CleanupExit;

    protocolData = &protocolDataDescr->ProtocolSpecificData;

    if (protocolData->ProtocolDataOffset < sizeof(STORAGE_PROTOCOL_SPECIFIC_DATA) ||
        protocolData->ProtocolDataLength < DataLength)
        goto CleanupExit;

    // ProtocolDataOffset is driver supplied; the data must lie wholly inside the returned bytes.
    if (!NT_SUCCESS(RtlULongAdd(FIELD_OFFSET(STORAGE_PROTOCOL_DATA_DESCRIPTOR, ProtocolSpecificData), protocolData->ProtocolDataOffset, &dataOffset)))
        goto CleanupExit;
    if (!NT_SUCCESS(RtlULongAdd(dataOffset, DataLength, &dataEnd)))
        goto CleanupExit;
    if (dataEnd > min(returnedLength, bufferLength))
        goto CleanupExit;

    data = PhAllocate(DataLength);
    RtlCopyMemory(data, PTR_ADD_OFFSET(buffer, dataOffset), DataLength);
    *Buffer = data;
    status = STATUS_SUCCESS;

CleanupExit:
    PhFree(buffer);
    return status;
}

/**
 * Queries the NVMe error information log.
 *
 * \param DeviceHandle A handle to the device.
 * \param Entries A pointer to a variable that receives the allocated error log entries. Free with PhFree.
 * \param NumberOfEntries A pointer to a variable that receives the number of entries.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryNvmeErrorInfoLog(
    _In_ HANDLE DeviceHandle,
    _Out_ PNVME_ERROR_INFO_LOG* Entries,
    _Out_ PULONG NumberOfEntries
    )
{
    NTSTATUS status;
    PNVME_IDENTIFY_CONTROLLER_DATA identify;
    ULONG numberOfEntries = 1;
    PVOID entries;

    // ELPE is a 0's based value of the maximum number of error log entries.
    if (NT_SUCCESS(DiskDriveQueryNvmeProtocolData(
        DeviceHandle,
        NVMeDataTypeIdentify,
        NVME_IDENTIFY_CNS_CONTROLLER,
        0,
        sizeof(NVME_IDENTIFY_CONTROLLER_DATA),
        (PVOID*)&identify
        )))
    {
        numberOfEntries = (ULONG)identify->ELPE + 1;
        PhFree(identify);
    }

    status = DiskDriveQueryNvmeProtocolData(
        DeviceHandle,
        NVMeDataTypeLogPage,
        NVME_LOG_PAGE_ERROR_INFO,
        0,
        numberOfEntries * sizeof(NVME_ERROR_INFO_LOG),
        &entries
        );

    if (!NT_SUCCESS(status) && numberOfEntries > 1)
    {
        numberOfEntries = 1;

        status = DiskDriveQueryNvmeProtocolData(
            DeviceHandle,
            NVMeDataTypeLogPage,
            NVME_LOG_PAGE_ERROR_INFO,
            0,
            sizeof(NVME_ERROR_INFO_LOG),
            &entries
            );
    }

    if (NT_SUCCESS(status))
    {
        *Entries = entries;
        *NumberOfEntries = numberOfEntries;
    }

    return status;
}

/**
 * Queries the file system statistics.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param FileSystemType A pointer to a variable that receives the file system type.
 * \param FileSystemStatistics A pointer to a variable that receives the file system statistics.
 * \return TRUE if successful, FALSE otherwise.
 */
_Success_(return)
BOOLEAN DiskDriveQueryFileSystemInfo(
    _In_ HANDLE DosDeviceHandle,
    _Out_ USHORT* FileSystemType,
    _Out_ PVOID* FileSystemStatistics
    )
{
    ULONG bufferLength;
    PFILESYSTEM_STATISTICS buffer;

    bufferLength = sizeof(FILESYSTEM_STATISTICS);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    if (NT_SUCCESS(PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_FILESYSTEM_GET_STATISTICS,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        )))
    {
        PhFree(buffer);
        return FALSE;
    }

    switch (buffer->FileSystemType)
    {
    case FILESYSTEM_STATISTICS_TYPE_NTFS:
    case FILESYSTEM_STATISTICS_TYPE_REFS: // ReFS uses the same statistics as NTFS.
        {
            bufferLength = sizeof(NTFS_FILESYSTEM_STATISTICS) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    case FILESYSTEM_STATISTICS_TYPE_FAT:
        {
            bufferLength = sizeof(FAT_FILESYSTEM_STATISTICS) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    case FILESYSTEM_STATISTICS_TYPE_EXFAT:
        {
            bufferLength = sizeof(EXFAT_FILESYSTEM_STATISTICS) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    }

    if (NT_SUCCESS(PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_FILESYSTEM_GET_STATISTICS,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        )))
    {
        *FileSystemType = buffer->FileSystemType;
        *FileSystemStatistics = buffer;
        return TRUE;
    }

    PhFree(buffer);
    return FALSE;
}

/**
 * Queries the extended file system statistics.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param FileSystemType A pointer to a variable that receives the file system type.
 * \param FileSystemStatistics A pointer to a variable that receives the file system statistics.
 * \return TRUE if successful, FALSE otherwise.
 */
_Success_(return)
BOOLEAN DiskDriveQueryFileSystemInfoEx(
    _In_ HANDLE DosDeviceHandle,
    _Out_ PUSHORT FileSystemType,
    _Out_ PVOID* FileSystemStatistics
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    PNTFS_FILESYSTEM_STATISTICS_EX buffer;

    bufferLength = sizeof(NTFS_FILESYSTEM_STATISTICS_EX);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    status = PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_FILESYSTEM_GET_STATISTICS_EX,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        );

    if (status != STATUS_BUFFER_OVERFLOW)
    {
        PhFree(buffer);
        return FALSE;
    }

    switch (buffer->FileSystemStatistics.FileSystemType)
    {
    case FILESYSTEM_STATISTICS_TYPE_NTFS:
    case FILESYSTEM_STATISTICS_TYPE_REFS:
        {
            bufferLength = sizeof(NTFS_FILESYSTEM_STATISTICS_EX) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    case FILESYSTEM_STATISTICS_TYPE_FAT:
        {
            bufferLength = sizeof(FAT_FILESYSTEM_STATISTICS_EX) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    case FILESYSTEM_STATISTICS_TYPE_EXFAT:
        {
            bufferLength = sizeof(EXFAT_FILESYSTEM_STATISTICS_EX) * PhGetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
            buffer = PhReAllocate(buffer, bufferLength);
            RtlZeroMemory(buffer, bufferLength);
        }
        break;
    }

    status = PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_FILESYSTEM_GET_STATISTICS_EX,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        *FileSystemType = buffer->FileSystemStatistics.FileSystemType;
        *FileSystemStatistics = buffer;
        return TRUE;
    }

    PhFree(buffer);
    return FALSE;
}

/**
 * Queries the NTFS volume information.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param VolumeInfo A pointer to a variable that receives the volume information.
 * \return TRUE if successful, FALSE otherwise.
 */
_Success_(return)
BOOLEAN DiskDriveQueryNtfsVolumeInfo(
    _In_ HANDLE DosDeviceHandle,
    _Out_ PNTFS_VOLUME_INFO VolumeInfo
    )
{
    NTFS_VOLUME_INFO result;

    RtlZeroMemory(&result, sizeof(NTFS_VOLUME_INFO));

    if (NT_SUCCESS(PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_GET_NTFS_VOLUME_DATA,
        NULL,
        0,
        &result,
        sizeof(NTFS_VOLUME_INFO),
        NULL
        )))
    {
        *VolumeInfo = result;
        return TRUE;
    }

    return FALSE;
}

/**
 * Queries the ReFS volume information.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param VolumeInfo A pointer to a variable that receives the volume information.
 * \return TRUE if successful, FALSE otherwise.
 */
_Success_(return)
BOOLEAN DiskDriveQueryRefsVolumeInfo(
    _In_ HANDLE DosDeviceHandle,
    _Out_ PREFS_VOLUME_DATA_BUFFER VolumeInfo
    )
{
    REFS_VOLUME_DATA_BUFFER result;

    RtlZeroMemory(&result, sizeof(REFS_VOLUME_DATA_BUFFER));

    if (NT_SUCCESS(PhDeviceIoControlFile(
        DosDeviceHandle,
        FSCTL_GET_REFS_VOLUME_DATA, // FSCTL_QUERY_REFS_VOLUME_COUNTER_INFO
        NULL,
        0,
        &result,
        sizeof(REFS_VOLUME_DATA_BUFFER),
        NULL
        )))
    {
        *VolumeInfo = result;
        return TRUE;
    }

    return FALSE;
}

/**
 * Queries the volume information.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param VolumeInfo A pointer to a variable that receives the volume information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryVolumeInformation(
    _In_ HANDLE DosDeviceHandle,
    _Out_ PFILE_FS_VOLUME_INFORMATION* VolumeInfo
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    IO_STATUS_BLOCK isb;
    PFILE_FS_VOLUME_INFORMATION buffer;

    bufferLength = sizeof(FILE_FS_VOLUME_INFORMATION);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    status = NtQueryVolumeInformationFile(
        DosDeviceHandle,
        &isb,
        buffer,
        bufferLength,
        FileFsVolumeInformation
        );

    if (status == STATUS_BUFFER_OVERFLOW)
    {
        bufferLength = sizeof(FILE_FS_VOLUME_INFORMATION) + buffer->VolumeLabelLength;
        buffer = PhReAllocate(buffer, bufferLength);
        RtlZeroMemory(buffer, bufferLength);

        status = NtQueryVolumeInformationFile(
            DosDeviceHandle,
            &isb,
            buffer,
            bufferLength,
            FileFsVolumeInformation
            );
    }

    if (NT_SUCCESS(status))
    {
        *VolumeInfo = buffer;
        return status;
    }

    PhFree(buffer);
    return status;
}

/**
 * Queries the volume attributes.
 *
 * \param DosDeviceHandle A handle to the DOS device.
 * \param AttributeInfo A pointer to a variable that receives the attribute information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryVolumeAttributes(
    _In_ HANDLE DosDeviceHandle,
    _Out_ PFILE_FS_ATTRIBUTE_INFORMATION* AttributeInfo
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    IO_STATUS_BLOCK isb;
    PFILE_FS_ATTRIBUTE_INFORMATION buffer;

    bufferLength = sizeof(FILE_FS_ATTRIBUTE_INFORMATION);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    status = NtQueryVolumeInformationFile(
        DosDeviceHandle,
        &isb,
        buffer,
        bufferLength,
        FileFsAttributeInformation
        );

    if (status == STATUS_BUFFER_OVERFLOW)
    {
        bufferLength = sizeof(FILE_FS_ATTRIBUTE_INFORMATION) + buffer->FileSystemNameLength;
        buffer = PhReAllocate(buffer, bufferLength);
        RtlZeroMemory(buffer, bufferLength);

        status = NtQueryVolumeInformationFile(
            DosDeviceHandle,
            &isb,
            buffer,
            bufferLength,
            FileFsAttributeInformation
            );
    }

    if (NT_SUCCESS(status))
    {
        *AttributeInfo = buffer;
        return status;
    }

    PhFree(buffer);
    return status;
}

/**
 * Gets the text representation of a SMART attribute ID.
 *
 * \param AttributeId The SMART attribute ID.
 * \return The text representation.
 */
PCWSTR SmartAttributeGetText(
    _In_ SMART_ATTRIBUTE_ID AttributeId
    )
{
    switch (AttributeId)
    {
    case SMART_ATTRIBUTE_ID_READ_ERROR_RATE:
        return L"Read error rate";
    case SMART_ATTRIBUTE_ID_THROUGHPUT_PERFORMANCE:
        return L"Throughput performance";
    case SMART_ATTRIBUTE_ID_SPIN_UP_TIME:
        return L"Spin up time";
    case SMART_ATTRIBUTE_ID_START_STOP_COUNT:
        return L"Start stop count";
    case SMART_ATTRIBUTE_ID_REALLOCATED_SECTORS_COUNT:
        return L"Reallocated sensors count";
    case SMART_ATTRIBUTE_ID_READ_CHANNEL_MARGIN:
        return L"Read channel margin";
    case SMART_ATTRIBUTE_ID_SEEK_ERROR_RATE:
        return L"Seek error rate";
    case SMART_ATTRIBUTE_ID_SEEK_TIME_PERFORMANCE:
        return L"Seek time performance";
    case SMART_ATTRIBUTE_ID_POWER_ON_HOURS:
        return L"Power on hours";
    case SMART_ATTRIBUTE_ID_SPIN_RETRY_COUNT:
        return L"Spin retry count";
    case SMART_ATTRIBUTE_ID_CALIBRATION_RETRY_COUNT:
        return L"Calibration retry count";
    case SMART_ATTRIBUTE_ID_POWER_CYCLE_COUNT:
        return L"Power cycle count";
    case SMART_ATTRIBUTE_ID_SOFT_READ_ERROR_RATE:
        return L"Soft read error rate";
    case SMART_ATTRIBUTE_ID_CURRENT_HELIUM_LEVEL:
        return L"Current helium level";
    case SMART_ATTRIBUTE_ID_HELIUM_CONDITION_LOWER:
        return L"Helium condition lower";
    case SMART_ATTRIBUTE_ID_HELIUM_CONDITION_UPPER:
        return L"Helium condition upper";
    case SMART_ATTRIBUTE_ID_AVAILABLE_RESERVED_SPACE:
        return L"Available reserved space";
    case SMART_ATTRIBUTE_ID_SSD_PROGRAM_FAIL_COUNT:
        return L"SSD program fail count";
    case SMART_ATTRIBUTE_ID_SSD_ERASE_FAIL_COUNT:
        return L"SSD erase fail count";
    case SMART_ATTRIBUTE_ID_SSD_WEAR_LEVELING_COUNT:
        return L"SSD wear leveling count";
    case SMART_ATTRIBUTE_ID_UNEXPECTED_POWER_LOSS:
        return L"Unexpected power loss";
    case SMART_ATTRIBUTE_ID_POWER_LOSS_PROTECTION_FAILURE:
        return L"Power loss protection failure";
    case SMART_ATTRIBUTE_ID_ERASE_FAIL_COUNT:
        return L"Erase fail count";
    case SMART_ATTRIBUTE_ID_WEAR_RANGE_DELTA:
        return L"Wear range delta";
    case SMART_ATTRIBUTE_ID_USED_RESERVED_BLOCK_COUNT:
        return L"Used reserved block count";
    case SMART_ATTRIBUTE_ID_USED_RESERVED_BLOCK_TOTAL:
        return L"Used reserved block total";
    case SMART_ATTRIBUTE_ID_UNUSED_RESERVED_BLOCK_TOTAL:
        return L"Unused reserved block total";
    case SMART_ATTRIBUTE_ID_SSD_PROGRAM_FAIL_COUNT_TOTAL:
        return L"SSD program fail count total";
    case SMART_ATTRIBUTE_ID_ERASE_FAIL_COUNT_SAMSUNG:
        return L"Erase fail count (Samsung)";
    case SMART_ATTRIBUTE_ID_SATA_DOWNSHIFT_ERROR_COUNT:
        return L"SATA downshift error count";
    case SMART_ATTRIBUTE_ID_END_TO_END_ERROR:
        return L"End to end error";
    case SMART_ATTRIBUTE_ID_HEAD_STABILITY:
        return L"Head stability";
    case SMART_ATTRIBUTE_ID_INDUCED_OP_VIBRATION_DETECTION:
        return L"Induced OP-vibration detection";
    case SMART_ATTRIBUTE_ID_REPORTED_UNCORRECTABLE_ERRORS:
        return L"Reported uncorrectable errors";
    case SMART_ATTRIBUTE_ID_COMMAND_TIMEOUT:
        return L"Command timeout";
    case SMART_ATTRIBUTE_ID_HIGH_FLY_WRITES:
        return L"High fly writes";
    case SMART_ATTRIBUTE_ID_TEMPERATURE_DIFFERENCE_FROM_100:
        return L"Airflow temperature";
    case SMART_ATTRIBUTE_ID_GSENSE_ERROR_RATE:
        return L"GSense error rate";
    case SMART_ATTRIBUTE_ID_POWER_OFF_RETRACT_COUNT:
        return L"Power off retract count";
    case SMART_ATTRIBUTE_ID_LOAD_CYCLE_COUNT:
        return L"Load cycle count";
    case SMART_ATTRIBUTE_ID_TEMPERATURE:
        return L"Temperature";
    case SMART_ATTRIBUTE_ID_HARDWARE_ECC_RECOVERED:
        return L"Hardware ECC recovered";
    case SMART_ATTRIBUTE_ID_REALLOCATION_EVENT_COUNT:
        return L"Reallocation event count";
    case SMART_ATTRIBUTE_ID_CURRENT_PENDING_SECTOR_COUNT:
        return L"Current pending sector count";
    case SMART_ATTRIBUTE_ID_UNCORRECTABLE_SECTOR_COUNT:
        return L"Uncorrectable sector count";
    case SMART_ATTRIBUTE_ID_ULTRADMA_CRC_ERROR_COUNT:
        return L"UltraDMA CRC error count";
    case SMART_ATTRIBUTE_ID_MULTI_ZONE_ERROR_RATE:
        return L"Multi zone error rate";
    case SMART_ATTRIBUTE_ID_OFFTRACK_SOFT_READ_ERROR_RATE:
        return L"Offtrack soft read error rate";
    case SMART_ATTRIBUTE_ID_DATA_ADDRESS_MARK_ERRORS:
        return L"Data address mark errors";
    case SMART_ATTRIBUTE_ID_RUN_OUT_CANCEL:
        return L"Run out cancel";
    case SMART_ATTRIBUTE_ID_SOFT_ECC_CORRECTION:
        return L"Soft ECC correction";
    case SMART_ATTRIBUTE_ID_THERMAL_ASPERITY_RATE_TAR:
        return L"Thermal asperity rate";
    case SMART_ATTRIBUTE_ID_FLYING_HEIGHT:
        return L"Flying height";
    case SMART_ATTRIBUTE_ID_SPIN_HIGH_CURRENT:
        return L"Spin high current";
    case SMART_ATTRIBUTE_ID_SPIN_BUZZ:
        return L"Spin buzz";
    case SMART_ATTRIBUTE_ID_OFFLINE_SEEK_PERFORMANCE:
        return L"Offline seek performance";
    case SMART_ATTRIBUTE_ID_VIBRATION_DURING_WRITE:
        return L"Vibration during write";
    case SMART_ATTRIBUTE_ID_SHOCK_DURING_WRITE:
        return L"Shock during write";
    case SMART_ATTRIBUTE_ID_DISK_SHIFT:
        return L"Disk shift";
    case SMART_ATTRIBUTE_ID_GSENSE_ERROR_RATE_ALT:
        return L"GSense error rate";
    case SMART_ATTRIBUTE_ID_LOADED_HOURS:
        return L"Loaded hours";
    case SMART_ATTRIBUTE_ID_LOAD_UNLOAD_RETRY_COUNT:
        return L"Load/unload retry count";
    case SMART_ATTRIBUTE_ID_LOAD_FRICTION:
        return L"Load friction count";
    case SMART_ATTRIBUTE_ID_LOAD_UNLOAD_CYCLE_COUNT:
        return L"Load/unload cycle count";
    case SMART_ATTRIBUTE_ID_LOAD_IN_TIME:
        return L"Load in time";
    case SMART_ATTRIBUTE_ID_TORQUE_AMPLIFICATION_COUNT:
        return L"Torque amplification count";
    case SMART_ATTRIBUTE_ID_POWER_OFF_RETRACT_CYCLE:
        return L"Power off retract cycle";
    case SMART_ATTRIBUTE_ID_GMR_HEAD_AMPLITUDE:
        return L"GMR head amplitude";
    case SMART_ATTRIBUTE_ID_DRIVE_TEMPERATURE:
        return L"Drive temperature";
    case SMART_ATTRIBUTE_ID_ENDURANCE_REMAINING:
        return L"Endurance remaining";
    case SMART_ATTRIBUTE_ID_SSD_MEDIA_WEAROUT_INDICATOR:
        return L"SSD media wearout indicator";
    case SMART_ATTRIBUTE_ID_SSD_ERASE_COUNT:
        return L"SSD erase count";
    case SMART_ATTRIBUTE_ID_GOOD_BLOCK_COUNT_AND_SYSTEM_BLOCK_COUNT:
        return L"Good block count and system(free) block count";
    case SMART_ATTRIBUTE_ID_HEAD_FLYING_HOURS:
        return L"Head flying hours";
    case SMART_ATTRIBUTE_ID_TOTAL_HOST_WRITES:
        return L"Total host writes";
    case SMART_ATTRIBUTE_ID_TOTAL_HOST_READS:
        return L"Total host reads";
    case SMART_ATTRIBUTE_ID_TOTAL_HOST_WRITES_EXPANDED:
        return L"Total host writes expanded";
    case SMART_ATTRIBUTE_ID_TOTAL_HOST_READS_EXPANDED:
        return L"Total host reads expanded";
    case SMART_ATTRIBUTE_ID_REMAINING_RATED_WRITE_ENDURANCE:
        return L"Remaining rated write endurance";
    case SMART_ATTRIBUTE_ID_CUMULATIVE_HOST_SECTORS_WRITTEN:
        return L"Cumulative host sectors written";
    case SMART_ATTRIBUTE_ID_HOST_PROGRAM_PAGE_COUNT:
        return L"Host program page count";
    case SMART_ATTRIBUTE_ID_BACKGROUND_PROGRAM_PAGE_COUNT:
        return L"Background program page count";
    case SMART_ATTRIBUTE_ID_NAND_WRITES:
        return L"NAND writes";
    case SMART_ATTRIBUTE_ID_READ_ERROR_RETRY_RATE:
        return L"Read error retry rate";
    case SMART_ATTRIBUTE_ID_MIN_SPARES_REMAINING:
        return L"Minimum spares remaining";
    case SMART_ATTRIBUTE_ID_NEWLY_ADDED_BAD_FLASH_BLOCK:
        return L"Newly added bad flash block";
    case SMART_ATTRIBUTE_ID_FREE_FALL_PROTECTION:
        return L"Free fall protection";
    }

    return L"Unknown";
}

/**
 * Queries the unique ID and partition IDs of a disk.
 *
 * \param DeviceHandle A handle to the device.
 * \param UniqueId A pointer to a variable that receives the unique ID.
 * \param PartitionId A pointer to a variable that receives the partition IDs.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryUniqueId(
    _In_ HANDLE DeviceHandle,
    _Out_ PPH_STRING* UniqueId,
    _Out_ PPH_STRING* PartitionId
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    PDRIVE_LAYOUT_INFORMATION_EX buffer;

    bufferLength = sizeof(DRIVE_LAYOUT_INFORMATION_EX[10]);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_DISK_GET_DRIVE_LAYOUT_EX,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PH_STRING_BUILDER stringBuilder;

        if (buffer->PartitionStyle != PARTITION_STYLE_GPT)
            *UniqueId = PhReferenceEmptyString();
        else
            *UniqueId = PhFormatGuid(&buffer->Gpt.DiskId); // DISKPART> UNIQUEID DISK

        PhInitializeStringBuilder(&stringBuilder, 0x100);

        for (ULONG i = 0; i < buffer->PartitionCount; i++)
        {
            PARTITION_INFORMATION_EX entry = buffer->PartitionEntry[i];
            PPH_STRING id;

            if (entry.PartitionStyle == PARTITION_STYLE_GPT)
            {
                if (id = PhFormatGuid(&entry.Gpt.PartitionId))
                {
                    PhAppendStringBuilder(&stringBuilder, &id->sr);
                    PhAppendFormatStringBuilder(&stringBuilder, L", ");
                }
            }
        }

        if (PhEndsWithStringRef2(&stringBuilder.String->sr, L", ", FALSE))
            PhRemoveEndStringBuilder(&stringBuilder, 2);

        *PartitionId = PhFinalStringBuilderString(&stringBuilder);
    }

    PhFree(buffer);

    return status;
}

/**
 * Queries the partition list of a disk.
 *
 * \param DeviceHandle A handle to the device.
 * \param Partitions A pointer to a variable that receives the partition list.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryPartitionList(
    _In_ HANDLE DeviceHandle,
    _Out_ PPH_LIST *Partitions
    )
{
    NTSTATUS status;
    ULONG bufferLength;
    PDRIVE_LAYOUT_INFORMATION_EX buffer;

    bufferLength = sizeof(DRIVE_LAYOUT_INFORMATION_EX[10]);
    buffer = PhAllocate(bufferLength);
    RtlZeroMemory(buffer, bufferLength);

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_DISK_GET_DRIVE_LAYOUT_EX,
        NULL,
        0,
        buffer,
        bufferLength,
        NULL
        );

    if (NT_SUCCESS(status))
    {
        PPH_LIST guidArray;

        guidArray = PhCreateList(1);

        for (ULONG i = 0; i < buffer->PartitionCount; i++)
        {
            PARTITION_INFORMATION_EX entry = buffer->PartitionEntry[i];

            if (entry.PartitionStyle == PARTITION_STYLE_GPT)
            {
                PhAddItemList(guidArray, PhFormatGuid(&entry.Gpt.PartitionId));
            }
        }

        *Partitions = guidArray;
    }

    PhFree(buffer);

    return status;
}

/**
 * Queries partition information.
 *
 * \param DeviceHandle A handle to the device.
 * \param PartitionInfo A pointer to a variable that receives the partition information.
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveQueryPartitionInfo(
    _In_ HANDLE DeviceHandle,
    _Out_ PARTITION_INFORMATION_EX* PartitionInfo
    )
{
    NTSTATUS status;

    status = PhDeviceIoControlFile(
        DeviceHandle,
        IOCTL_DISK_GET_PARTITION_INFO_EX,
        NULL,
        0,
        PartitionInfo,
        sizeof(PARTITION_INFORMATION_EX),
        NULL
        );

    return status;
}

//BOOLEAN DiskDriveQueryAdapterInformation(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    ULONG bufferLength;
//    STORAGE_PROPERTY_QUERY query;
//    PSTORAGE_ADAPTER_DESCRIPTOR buffer;
//
//    query.QueryType = PropertyStandardQuery;
//    query.PropertyId = StorageAdapterProperty;
//
//    bufferLength = sizeof(STORAGE_ADAPTER_DESCRIPTOR);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    bufferLength = buffer->Size;
//    buffer = PhReAllocate(buffer, bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    PSTORAGE_ADAPTER_DESCRIPTOR storageDescriptor = (PSTORAGE_ADAPTER_DESCRIPTOR)buffer;
//
//    if (buffer)
//    {
//        PhFree(buffer);
//    }
//
//    return TRUE;
//}
//
//BOOLEAN DiskDriveQueryCache(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    ULONG bufferLength;
//    STORAGE_PROPERTY_QUERY query;
//    PSTORAGE_WRITE_CACHE_PROPERTY buffer;
//
//    query.QueryType = PropertyStandardQuery;
//    query.PropertyId = StorageDeviceWriteCacheProperty;
//
//    bufferLength = sizeof(STORAGE_WRITE_CACHE_PROPERTY);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    bufferLength = buffer->Size;
//    buffer = PhReAllocate(buffer, bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    PSTORAGE_WRITE_CACHE_PROPERTY storageDescriptor = (PSTORAGE_WRITE_CACHE_PROPERTY)buffer;
//
//    if (buffer)
//    {
//        PhFree(buffer);
//    }
//
//    return TRUE;
//}
//
//BOOLEAN DiskDriveQueryPower(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    ULONG bufferLength;
//    STORAGE_PROPERTY_QUERY query;
//    PDEVICE_POWER_DESCRIPTOR buffer;
//
//    query.QueryType = PropertyStandardQuery;
//    query.PropertyId = StorageDevicePowerProperty;
//
//    bufferLength = sizeof(DEVICE_POWER_DESCRIPTOR);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    bufferLength = buffer->Size;
//    buffer = PhReAllocate(buffer, bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    PDEVICE_POWER_DESCRIPTOR storageDescriptor = (PDEVICE_POWER_DESCRIPTOR)buffer;
//
//    if (buffer)
//    {
//        PhFree(buffer);
//    }
//
//    return TRUE;
//}
//
//BOOLEAN DiskDriveQueryTemperature(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    ULONG bufferLength;
//    STORAGE_PROPERTY_QUERY query;
//    PSTORAGE_TEMPERATURE_DATA_DESCRIPTOR buffer;
//
//    query.QueryType = PropertyStandardQuery;
//    query.PropertyId = StorageAdapterTemperatureProperty; // StorageDeviceTemperatureProperty
//
//    bufferLength = sizeof(STORAGE_TEMPERATURE_DATA_DESCRIPTOR);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    bufferLength = buffer->Size;
//    buffer = PhReAllocate(buffer, bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_QUERY_PROPERTY,
//        &query,
//        sizeof(query),
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    PSTORAGE_TEMPERATURE_DATA_DESCRIPTOR storageDescriptor = (PSTORAGE_TEMPERATURE_DATA_DESCRIPTOR)buffer;
//
//    if (buffer)
//    {
//        PhFree(buffer);
//    }
//
//    return TRUE;
//}
//
//BOOLEAN DiskDriveQueryTxfsVolumeInfo(
//    _In_ HANDLE DosDeviceHandle
//    )
//{
//    ULONG bufferLength;
//    PTXFS_LIST_TRANSACTIONS buffer;
//
//    bufferLength = sizeof(TXFS_LIST_TRANSACTIONS);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    //HANDLE deviceHandle = CreateFile(
//    //    L"C:\\",
//    //    GENERIC_READ,
//    //    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
//    //    NULL,
//    //    OPEN_EXISTING,
//    //    FILE_FLAG_BACKUP_SEMANTICS,
//    //    NULL
//    //    );
//
//    PhDeviceIoControlFile(
//        DosDeviceHandle,
//        FSCTL_TXFS_LIST_TRANSACTIONS,
//        NULL,
//        0,
//        buffer,
//        bufferLength,
//        NULL
//        );
//
//    bufferLength = (ULONG)buffer->BufferSizeRequired;
//    buffer = PhReAllocate(buffer, bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    PhDeviceIoControlFile(
//        DosDeviceHandle,
//        FSCTL_TXFS_LIST_TRANSACTIONS,
//        NULL,
//        0,
//        buffer,
//        bufferLength,
//        NULL
//        );
//
//    for (ULONG i = 0; i < buffer->NumberOfTransactions; i++)
//    {
//        //PTXFS_LIST_TRANSACTIONS_ENTRY entry = (PTXFS_LIST_TRANSACTIONS_ENTRY)(buffer + i * sizeof(TXFS_LIST_TRANSACTIONS));
//        //PPH_STRING txGuid = PhFormatGuid(&entry->TransactionId);
//        //entry->TransactionState;
//        //Resource Manager Identifier :     17DC1CDD-9C6C-11E5-BBC2-F5C37BC15998
//    }
//
//    return FALSE;
//}
//
//BOOLEAN DiskDriveQueryBootSectorFsCount(
//    _In_ HANDLE DosDeviceHandle
//    )
//{
//    BOOT_AREA_INFO result;
//
//    RtlZeroMemory(&result, sizeof(BOOT_AREA_INFO));
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DosDeviceHandle,
//        FSCTL_GET_BOOT_AREA_INFO,
//        NULL,
//        0,
//        &result,
//        sizeof(result),
//        NULL
//        )))
//    {
//        return FALSE;
//    }
//
//    for (ULONG i = 0; i < result.BootSectorCount; i++)
//    {
//        // https://msdn.microsoft.com/en-us/library/windows/desktop/dd442654.aspx
//        typedef struct _FILE_SYSTEM_RECOGNITION_STRUCTURE
//        {
//            UCHAR Jmp[3];
//            UCHAR FsName[8];
//            UCHAR MustBeZero[5];
//            ULONG Identifier;
//            USHORT Length;
//            USHORT Checksum;
//        } FILE_SYSTEM_RECOGNITION_STRUCTURE;
//
//#include <pshpack1.h>
//        typedef struct _BOOT_SECTOR
//        {
//            UCHAR Jmp[3];
//            UCHAR Format[8];
//            USHORT BytesPerSector;
//            UCHAR SectorsPerCluster;
//            USHORT ReservedSectorCount;
//            UCHAR Mbz1;
//            USHORT Mbz2;
//            USHORT Reserved1;
//            UCHAR MediaType;
//            USHORT Mbz3;
//            USHORT SectorsPerTrack;
//            USHORT NumberOfHeads;
//            ULONG PartitionOffset;
//            ULONG Reserved2[2];
//            ULONGLONG TotalSectors;
//            ULONGLONG MftStartLcn;
//            ULONGLONG Mft2StartLcn;
//            ULONG ClustersPerFileRecord;
//            ULONG ClustersPerIndexBlock;
//            ULONGLONG VolumeSerialNumber;
//            UCHAR Code[0x1AE];  // 430
//            USHORT BootSignature;
//        } BOOT_SECTOR, *PBOOT_SECTOR;
//#include <poppack.h>
//
//        BOOT_SECTOR sector;
//        IO_STATUS_BLOCK isb;
//
//        RtlZeroMemory(&sector, sizeof(BOOT_SECTOR));
//
//        // There are 2 boot sectors on NTFS partitions, we can't access the second one.
//        // To read or write to the last few sectors of a volume (where the second boot sector is located),
//        // you must call FSCTL_ALLOW_EXTENDED_DASD_IO, which instructs the file system to not perform any boundary checks,
//        // which doesn't work for some reason.
//        if (!NT_SUCCESS(NtReadFile(
//            DosDeviceHandle,
//            NULL,
//            NULL,
//            NULL,
//            &isb,
//            &sector,
//            sizeof(BOOT_SECTOR),
//            &result.BootSectors[i].Offset,
//            NULL
//            )))
//        {
//
//        }
//    }
//
//    return FALSE;
//}
//
//_Success_(return)
//BOOLEAN DiskDriveQueryVolumeDirty(
//    _In_ HANDLE DosDeviceHandle,
//    _Out_ PBOOLEAN IsDirty
//    )
//{
//    ULONG result;
//
//    RtlZeroMemory(&result, sizeof(ULONG));
//
//    if (NT_SUCCESS(PhDeviceIoControlFile(
//        DosDeviceHandle,
//        FSCTL_IS_VOLUME_DIRTY,
//        NULL,
//        0,
//        &result,
//        sizeof(result),
//        NULL
//        )))
//    {
//        if (result & VOLUME_IS_DIRTY)
//        {
//            *IsDirty = TRUE;
//        }
//        else
//        {
//            *IsDirty = FALSE;
//        }
//
//        return TRUE;
//    }
//
//    return FALSE;
//}
//
//_Success_(return)
//BOOLEAN DiskDriveQueryVolumeFreeSpace(
//    _In_ HANDLE DosDeviceHandle,
//    _Out_ ULONG64* TotalLength,
//    _Out_ ULONG64* FreeLength
//    )
//{
//    IO_STATUS_BLOCK isb;
//    FILE_FS_FULL_SIZE_INFORMATION result;
//
//    RtlZeroMemory(&result, sizeof(FILE_FS_FULL_SIZE_INFORMATION));
//
//    if (NT_SUCCESS(NtQueryVolumeInformationFile(
//        DosDeviceHandle,
//        &isb,
//        &result,
//        sizeof(FILE_FS_FULL_SIZE_INFORMATION),
//        FileFsFullSizeInformation
//        )))
//    {
//        *TotalLength = result.TotalAllocationUnits.QuadPart * result.SectorsPerAllocationUnit * result.BytesPerSector;
//        *FreeLength = result.ActualAvailableAllocationUnits.QuadPart * result.SectorsPerAllocationUnit * result.BytesPerSector;
//        return TRUE;
//    }
//
//    return FALSE;
//}
//
//BOOLEAN DiskDriveFlushCache(
//    _In_ HANDLE DosDeviceHandle
//    )
//{
//    IO_STATUS_BLOCK isb;
//
//    //  NtFlushBuffersFile
//    //
//    //  If a volume handle is specified:
//    //      - Write all modified data for all files on the volume from the Windows
//    //        in-memory cache.
//    //      - Commit all pending metadata changes for all files on the volume from
//    //        the Windows in-memory cache.
//    //      - Send a SYNC command to the underlying storage device to commit all
//    //        written data in the devices cache to persistent storage.
//    //
//
//    if (NT_SUCCESS(NtFlushBuffersFile(DosDeviceHandle, &isb)))
//        return TRUE;
//
//    return FALSE;
//}
//
//NTSTATUS DiskDriveQueryCacheInformation(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    NTSTATUS status;
//    DISK_CACHE_INFORMATION result;
//
//    RtlZeroMemory(&result, sizeof(DISK_CACHE_INFORMATION));
//
//    status = PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_DISK_GET_CACHE_INFORMATION, // requires admin
//        NULL,
//        0,
//        &result,
//        sizeof(result),
//        NULL
//        );
//
//    return status;
//}
//
//NTSTATUS DiskDriveQueryAttributes(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    NTSTATUS status;
//    GET_DISK_ATTRIBUTES result;
//
//    RtlZeroMemory(&result, sizeof(GET_DISK_ATTRIBUTES));
//
//    status = PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_DISK_GET_DISK_ATTRIBUTES,
//        NULL,
//        0,
//        &result,
//        sizeof(result),
//        NULL
//        );
//
//    return status;
//}
//
//BOOLEAN DiskDriveQueryBcProperties(
//    _In_ HANDLE DeviceHandle
//    )
//{
//    ULONG bufferLength;
//    PSTORAGE_GET_BC_PROPERTIES_OUTPUT buffer;
//
//    bufferLength = sizeof(STORAGE_GET_BC_PROPERTIES_OUTPUT);
//    buffer = PhAllocate(bufferLength);
//    RtlZeroMemory(buffer, bufferLength);
//
//    if (!NT_SUCCESS(PhDeviceIoControlFile(
//        DeviceHandle,
//        IOCTL_STORAGE_GET_BC_PROPERTIES,
//        NULL,
//        0,
//        buffer,
//        bufferLength,
//        NULL
//        )))
//    {
//        PhFree(buffer);
//        return FALSE;
//    }
//
//    PSTORAGE_GET_BC_PROPERTIES_OUTPUT storageDescriptor = (PSTORAGE_GET_BC_PROPERTIES_OUTPUT)buffer;
//
//    if (buffer)
//    {
//        PhFree(buffer);
//    }
//
//    return TRUE;
//}

/**
 * Enables disk performance statistics.
 *
 * \return NTSTATUS Successful or errant status.
 */
NTSTATUS DiskDriveEnableStatistics(
    VOID
    )
{
    static CONST PH_STRINGREF keyName = PH_STRINGREF_INIT(L"System\\CurrentControlSet\\Services\\Partmgr");
    static ULONG keyValue = TRUE;
    NTSTATUS status;
    HANDLE keyHandle;

    status = PhOpenKey(
        &keyHandle,
        KEY_READ,
        PH_KEY_LOCAL_MACHINE,
        &keyName,
        0
        );

    if (NT_SUCCESS(status))
    {
        PhSetValueKeyZ(keyHandle, L"EnableCounterForIoctl", REG_DWORD, &keyValue, sizeof(ULONG));
        NtClose(keyHandle);
    }

    return status;
}
