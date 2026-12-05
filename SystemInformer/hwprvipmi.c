/*
 * Copyright (c) 2022 Winsider Seminars & Solutions, Inc.  All rights reserved.
 *
 * This file is part of System Informer.
 *
 * Authors:
 *
 *     jxy-s   2026
 *
 */

#include <hwprvp.h>
#include <kphhw.h>
#include <hwipmi.h>

// Collector ipmi: the BMC's threshold sensors through the system IPMI driver.
// The BMC is identified and its sensor data records listed once a session, as
// many requests a pass as fit in PHP_HW_IPMI_SLICE; each kept record is a named
// sensor.

#define PHP_HW_IPMI_ID 0x49504D00 // + owner LUN * 256 + sensor number
#define PHP_HW_IPMI_SLICE (PHP_HW_SECOND / 10) // a pass, from its first request
#define PHP_HW_IPMI_PIECE 16 // bytes a partial record read
#define PHP_HW_IPMI_RECORD_MAX 64 // a sensor record's bytes read in pieces
#define PHP_HW_IPMI_ANSWER 300 // bytes an answer may carry
#define PHP_HW_IPMI_NO_RECORD 0xFFFF // the next record ID after the last
#define PHP_HW_IPMI_STRIKE_LIMIT 3 // failed passes in a row before giving up

typedef enum _PHP_HW_IPMI_PHASE
{
    PhpHwIpmiPhaseIdentify,
    PhpHwIpmiPhaseInfo,
    PhpHwIpmiPhaseReserve,
    PhpHwIpmiPhaseList,
    PhpHwIpmiPhaseRead
} PHP_HW_IPMI_PHASE;

typedef struct _PHP_HW_IPMI_ENTRY
{
    PH_HW_IPMI_SENSOR Sensor;
    ULONG Index; // the named sensor
    UCHAR Raw; // the last reading
    UCHAR Code; // the last completion code
} PHP_HW_IPMI_ENTRY, *PPHP_HW_IPMI_ENTRY;

static KPH_HW_IPMI PhpHwIpmi;
static NTSTATUS PhpHwIpmiStatus = STATUS_NOT_SUPPORTED; // the last call's
static PHP_HW_IPMI_PHASE PhpHwIpmiPhase = PhpHwIpmiPhaseIdentify;
static BOOLEAN PhpHwIpmiIdentified = FALSE;
static UCHAR PhpHwIpmiVersion = 0; // Get Device ID [4], BCD
static BOOLEAN PhpHwIpmiDevice = FALSE; // device SDRs, not the repository
static BOOLEAN PhpHwIpmiSwitched = FALSE; // info answered C1h: the other source
static USHORT PhpHwIpmiReservation = 0;
static BOOLEAN PhpHwIpmiPieces = FALSE; // a whole read failed: pieces from then
static BOOLEAN PhpHwIpmiRetried = FALSE; // the record is read again, reserved
static USHORT PhpHwIpmiRecordId = 0;
static USHORT PhpHwIpmiNextId = 0;
static UCHAR PhpHwIpmiRecord[PHP_HW_IPMI_RECORD_MAX];
static ULONG PhpHwIpmiRecordOffset = 0;
static ULONG PhpHwIpmiRecordWant = 0; // 0 until the record's header is read
static ULONG PhpHwIpmiRecords = 0; // records walked
static PULONG PhpHwIpmiSeen = NULL; // a bit a record ID, while listing
static BOOLEAN PhpHwIpmiEnded = FALSE; // the listing ended on a failure
static USHORT PhpHwIpmiEndedAt = 0;
static UCHAR PhpHwIpmiEndedCode = 0;
static PPHP_HW_IPMI_ENTRY PhpHwIpmiSensors = NULL;
static ULONG PhpHwIpmiSensorCount = 0;
static ULONG PhpHwIpmiSensorCapacity = 0;
static UCHAR PhpHwIpmiStrikes = 0;
static ULONG PhpHwIpmiCursor = 0; // the sensor read next
static ULONG64 PhpHwIpmiSweepStart = 0;
static ULONG64 PhpHwIpmiSweep = 0; // the last whole sweep

/**
 * Sends one request to the BMC.
 *
 * \return The route's status.
 */
static NTSTATUS PhpHwIpmiSend(
    _In_ UCHAR Lun,
    _In_ UCHAR NetFn,
    _In_ UCHAR Command,
    _In_reads_bytes_opt_(DataLength) PCUCHAR Data,
    _In_ ULONG DataLength,
    _Out_ PUCHAR CompletionCode,
    _Out_writes_bytes_to_(PHP_HW_IPMI_ANSWER, *Length) PUCHAR Answer,
    _Out_ PULONG Length
    )
{
    PhpHwIpmiStatus = KphHwIpmiRequest(
        &PhpHwIpmi,
        NetFn,
        Lun,
        Command,
        Data,
        DataLength,
        CompletionCode,
        Answer,
        PHP_HW_IPMI_ANSWER,
        Length
        );

    return PhpHwIpmiStatus;
}

/**
 * Whether a completion code says the BMC could not take the request now: node
 * busy (C0h) or a timeout while processing (C3h).
 */
static BOOLEAN PhpHwIpmiBusy(
    _In_ UCHAR CompletionCode
    )
{
    return CompletionCode == 0xC0 || CompletionCode == 0xC3;
}

/**
 * Ends the listing: the sensors found so far stay.
 */
static VOID PhpHwIpmiEndList(
    _In_ BOOLEAN Failed,
    _In_ UCHAR CompletionCode
    )
{
    if (Failed)
    {
        PhpHwIpmiEnded = TRUE;
        PhpHwIpmiEndedAt = PhpHwIpmiRecordId;
        PhpHwIpmiEndedCode = CompletionCode;
    }

    if (PhpHwIpmiSeen)
    {
        PhFree(PhpHwIpmiSeen);
        PhpHwIpmiSeen = NULL;
    }

    PhpHwIpmiPhase = PhpHwIpmiPhaseRead;
}

/**
 * Keeps a record that decodes as a sensor SI shows: a table entry and a named
 * sensor without a value.
 */
static VOID PhpHwIpmiKeep(
    _In_reads_bytes_(Length) PCUCHAR Record,
    _In_ ULONG Length
    )
{
    PH_HW_IPMI_SENSOR sensor;
    PPHP_HW_IPMI_ENTRY entry;
    ULONG id;

    if (!PhHwIpmiDecodeSensor(Record, Length, &sensor))
        return;

    if (PhpHwIpmiSensorCount == PhpHwIpmiSensorCapacity)
    {
        PhpHwIpmiSensorCapacity = PhpHwIpmiSensorCapacity ? PhpHwIpmiSensorCapacity * 2 : 16;
        PhpHwIpmiSensors = PhReAllocate(PhpHwIpmiSensors, sizeof(PHP_HW_IPMI_ENTRY) * PhpHwIpmiSensorCapacity);
    }

    entry = &PhpHwIpmiSensors[PhpHwIpmiSensorCount++];
    entry->Sensor = sensor;
    entry->Raw = 0;
    entry->Code = 0;
    id = PHP_HW_IPMI_ID + sensor.Lun * 256 + sensor.Number;
    entry->Index = PhpHwAddNamedSensor(PhHwIpmiKind(sensor.Unit), 0, id, sensor.Name);
}

/**
 * Moves the listing past the record read: to the next ID, or to its end at
 * FFFFh or at an ID seen before.
 */
static VOID PhpHwIpmiAdvance(
    _In_ USHORT OwnId
    )
{
    PhpHwIpmiSeen[PhpHwIpmiRecordId / 32] |= 1UL << (PhpHwIpmiRecordId % 32);
    PhpHwIpmiSeen[OwnId / 32] |= 1UL << (OwnId % 32);
    PhpHwIpmiRecords++;
    PhpHwIpmiRetried = FALSE;
    PhpHwIpmiRecordOffset = 0;
    PhpHwIpmiRecordWant = 0;

    if (PhpHwIpmiNextId == PHP_HW_IPMI_NO_RECORD ||
        (PhpHwIpmiSeen[PhpHwIpmiNextId / 32] & (1UL << (PhpHwIpmiNextId % 32))))
    {
        PhpHwIpmiEndList(FALSE, 0);
        return;
    }

    PhpHwIpmiRecordId = PhpHwIpmiNextId;
}

/**
 * Reads the record at the listing's ID: whole until a whole read fails, then in
 * pieces; a piece refused for a cancelled reservation or a changed record
 * reserves again and reads the record again from its start, once. A piece the
 * route fails is asked again.
 *
 * \return The route's status; STATUS_DEVICE_BUSY when the BMC could not take
 * the piece now.
 */
static NTSTATUS PhpHwIpmiListStep(
    VOID
    )
{
    NTSTATUS status;
    UCHAR data[6];
    UCHAR code;
    UCHAR answer[PHP_HW_IPMI_ANSWER];
    ULONG length;
    ULONG copy;
    USHORT ownId;
    UCHAR netFn = 0x0A;
    UCHAR command = 0x23;

    if (!PhpHwIpmiSeen)
        PhpHwIpmiSeen = PhAllocateZero(0x10000 / 8);

    data[0] = (UCHAR)PhpHwIpmiReservation;
    data[1] = (UCHAR)(PhpHwIpmiReservation >> 8);
    data[2] = (UCHAR)PhpHwIpmiRecordId;
    data[3] = (UCHAR)(PhpHwIpmiRecordId >> 8);

    if (!PhpHwIpmiPieces)
    {
        data[4] = 0;
        data[5] = 0xFF;
    }
    else
    {
        data[4] = (UCHAR)PhpHwIpmiRecordOffset;
        data[5] = PHP_HW_IPMI_PIECE;

        if (PhpHwIpmiRecordWant && PhpHwIpmiRecordWant - PhpHwIpmiRecordOffset < PHP_HW_IPMI_PIECE)
            data[5] = (UCHAR)(PhpHwIpmiRecordWant - PhpHwIpmiRecordOffset);
    }

    if (PhpHwIpmiDevice)
    {
        netFn = 0x04;
        command = 0x21;
    }

    status = PhpHwIpmiSend(0, netFn, command, data, sizeof(data), &code, answer, &length);

    // another tool held the bus: the record is asked again
    if (status == STATUS_RETRY)
        return status;

    if (!PhpHwIpmiPieces)
    {
        if (!NT_SUCCESS(status) || code != 0 || length < 2)
        {
            PhpHwIpmiPieces = TRUE;
            return status;
        }

        PhpHwIpmiNextId = answer[0] | (answer[1] << 8);
        PhpHwIpmiKeep(&answer[2], length - 2);
        ownId = PhpHwIpmiRecordId;

        if (length >= 4)
            ownId = answer[2] | (answer[3] << 8);

        PhpHwIpmiAdvance(ownId);

        return status;
    }

    if (!NT_SUCCESS(status))
        return status;

    if (PhpHwIpmiBusy(code))
        return STATUS_DEVICE_BUSY;

    if (code == 0xC5 || (PhpHwIpmiDevice && code == 0x80))
    {
        if (PhpHwIpmiRetried)
        {
            PhpHwIpmiEndList(TRUE, code);
            return status;
        }

        PhpHwIpmiRetried = TRUE;
        PhpHwIpmiRecordOffset = 0;
        PhpHwIpmiRecordWant = 0;
        PhpHwIpmiPhase = PhpHwIpmiPhaseReserve;

        return status;
    }

    if (code != 0 || length <= 2)
    {
        PhpHwIpmiEndList(TRUE, code);
        return status;
    }

    if (PhpHwIpmiRecordOffset == 0)
        PhpHwIpmiNextId = answer[0] | (answer[1] << 8);

    copy = min(length - 2, PHP_HW_IPMI_RECORD_MAX - PhpHwIpmiRecordOffset);
    memcpy(&PhpHwIpmiRecord[PhpHwIpmiRecordOffset], &answer[2], copy);
    PhpHwIpmiRecordOffset += copy;

    if (!PhpHwIpmiRecordWant)
    {
        if (PhpHwIpmiRecordOffset < 5)
        {
            PhpHwIpmiEndList(TRUE, code);
            return status;
        }

        // a record that is not a full sensor record is left after its header
        if (PhpHwIpmiRecord[3] != 0x01)
        {
            PhpHwIpmiAdvance(PhpHwIpmiRecord[0] | (PhpHwIpmiRecord[1] << 8));
            return status;
        }

        PhpHwIpmiRecordWant = min(5 + PhpHwIpmiRecord[4], PHP_HW_IPMI_RECORD_MAX);
    }

    if (PhpHwIpmiRecordOffset >= PhpHwIpmiRecordWant)
    {
        PhpHwIpmiKeep(PhpHwIpmiRecord, PhpHwIpmiRecordWant);
        PhpHwIpmiAdvance(PhpHwIpmiRecord[0] | (PhpHwIpmiRecord[1] << 8));
    }

    return status;
}

/**
 * Sends the request the phase wants: Get Device ID, the records' info, a
 * reservation or a record read.
 *
 * \return The route's status; STATUS_DEVICE_BUSY when the BMC is updating or
 * initializing, or could not take the request now.
 */
static NTSTATUS PhpHwIpmiStep(
    VOID
    )
{
    NTSTATUS status;
    UCHAR code;
    UCHAR answer[PHP_HW_IPMI_ANSWER];
    ULONG length;
    UCHAR netFn = 0x0A;

    if (PhpHwIpmiDevice)
        netFn = 0x04;

    switch (PhpHwIpmiPhase)
    {
    case PhpHwIpmiPhaseIdentify:
        if (!NT_SUCCESS(status = PhpHwIpmiSend(0, 0x06, 0x01, NULL, 0, &code, answer, &length)))
            return status;

        if (PhpHwIpmiBusy(code))
            return STATUS_DEVICE_BUSY;

        if (code != 0 || length < 6)
        {
            PhpHwIpmiEndList(TRUE, code);
            return status;
        }

        if (answer[2] & 0x80)
            return STATUS_DEVICE_BUSY;

        PhpHwIpmiIdentified = TRUE;
        PhpHwIpmiVersion = answer[4];
        PhpHwIpmiDevice = (answer[1] & 0x80) && !(answer[5] & 0x02) && (answer[5] & 0x01);
        PhpHwIpmiPhase = PhpHwIpmiPhaseInfo;
        return status;
    case PhpHwIpmiPhaseInfo:
        if (!NT_SUCCESS(status = PhpHwIpmiSend(0, netFn, 0x20, NULL, 0, &code, answer, &length)))
            return status;

        if (PhpHwIpmiBusy(code))
            return STATUS_DEVICE_BUSY;

        if (code == 0xC1 && !PhpHwIpmiSwitched)
        {
            PhpHwIpmiSwitched = TRUE;
            PhpHwIpmiDevice = !PhpHwIpmiDevice;
            return status;
        }

        if (code != 0)
        {
            PhpHwIpmiEndList(TRUE, code);
            return status;
        }

        // the device's SDRs are always reserved; the repository when its info
        // says it can be
        if (PhpHwIpmiDevice || (length >= 14 && (answer[13] & 0x02)))
            PhpHwIpmiPhase = PhpHwIpmiPhaseReserve;
        else
            PhpHwIpmiPhase = PhpHwIpmiPhaseList;

        return status;
    case PhpHwIpmiPhaseReserve:
        if (!NT_SUCCESS(status = PhpHwIpmiSend(0, netFn, 0x22, NULL, 0, &code, answer, &length)))
            return status;

        if (PhpHwIpmiBusy(code))
            return STATUS_DEVICE_BUSY;

        if (code == 0 && length >= 2)
            PhpHwIpmiReservation = answer[0] | (answer[1] << 8);
        else
            PhpHwIpmiReservation = 0;

        PhpHwIpmiPhase = PhpHwIpmiPhaseList;
        return status;
    case PhpHwIpmiPhaseList:
        return PhpHwIpmiListStep();
    }

    return STATUS_SUCCESS;
}

/**
 * Reads the sensor at the cursor at its owner LUN and moves the cursor on. A
 * reading is a value when the BMC answered it, it is available and its scanning
 * is on; any other answer leaves the sensor without one.
 *
 * \return The route's status.
 */
static NTSTATUS PhpHwIpmiRead(
    VOID
    )
{
    PPHP_HW_IPMI_ENTRY entry = &PhpHwIpmiSensors[PhpHwIpmiCursor];
    NTSTATUS status;
    UCHAR code;
    UCHAR answer[PHP_HW_IPMI_ANSWER];
    ULONG length;
    FLOAT value = 0.0f;
    BOOLEAN valid = FALSE;

    if (PhpHwIpmiCursor == 0)
        PhpHwIpmiSweepStart = PhpHwQueryTime();

    status = PhpHwIpmiSend(entry->Sensor.Lun, 0x04, 0x2D, &entry->Sensor.Number, 1, &code, answer, &length);

    if (!NT_SUCCESS(status))
        return status;

    entry->Code = code;

    if (code == 0 && length >= 1)
        entry->Raw = answer[0];

    if (code == 0 && length >= 2 && !(answer[1] & 0x20) && (answer[1] & 0x40))
        valid = PhHwIpmiConvert(&entry->Sensor, answer[0], &value);

    PhpHwSetNamedSensor(entry->Index, valid, value);

    if (++PhpHwIpmiCursor == PhpHwIpmiSensorCount)
    {
        PhpHwIpmiCursor = 0;
        PhpHwIpmiSweep = PhpHwQueryTime() - PhpHwIpmiSweepStart;
    }

    return status;
}

/**
 * Opens a route to the BMC.
 *
 * \return The open's status; STATUS_NOT_SUPPORTED without a route.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwIpmiProbe(
    VOID
    )
{
    PhpHwIpmiStatus = KphHwIpmiOpen(&PhpHwIpmi);

    return PhpHwIpmiStatus;
}

/**
 * Identifies the BMC, lists its records and reads its sensors in turn, sending
 * requests until PHP_HW_IPMI_SLICE has passed since the first or every sensor
 * was read once. A request the route fails ends the pass and is a strike; three
 * in a row give the sensors up. A BMC updating, initializing or too busy for
 * the request, or another tool holding the bus, ends the pass with no strike;
 * the request is asked again from the next.
 *
 * \return STATUS_NOT_SUPPORTED once the sensors gave up, else STATUS_SUCCESS or
 * the failed request's status.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwIpmiPass(
    VOID
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    ULONG64 start = PhpHwQueryTime();
    ULONG capabilities = 0;
    ULONG first = ULONG_MAX; // the cursor this pass's reading began at

    while (TRUE)
    {
        if (PhpHwIpmiPhase != PhpHwIpmiPhaseRead)
        {
            status = PhpHwIpmiStep();
        }
        else
        {
            if (!PhpHwIpmiSensorCount || PhpHwIpmiCursor == first)
                break;

            if (first == ULONG_MAX)
                first = PhpHwIpmiCursor;

            status = PhpHwIpmiRead();
        }

        if (!NT_SUCCESS(status) || PhpHwQueryTime() - start >= PHP_HW_IPMI_SLICE)
            break;
    }

    if (NT_SUCCESS(status) || status == STATUS_DEVICE_BUSY || status == STATUS_RETRY)
    {
        PhpHwIpmiStrikes = 0;
    }
    else if (++PhpHwIpmiStrikes >= PHP_HW_IPMI_STRIKE_LIMIT)
    {
        for (ULONG i = 0; i < PhpHwIpmiSensorCount; i++)
            PhpHwSetNamedSensor(PhpHwIpmiSensors[i].Index, FALSE, 0.0f);

        PhpHwFamilies[PhpHwFamilyIpmi].Capabilities = 0;
        PhpHwFamilies[PhpHwFamilyIpmi].GaveUp = TRUE;
        return STATUS_NOT_SUPPORTED;
    }

    for (ULONG i = 0; i < PhpHwIpmiSensorCount; i++)
    {
        switch (PhHwIpmiKind(PhpHwIpmiSensors[i].Sensor.Unit))
        {
        case PhHwNamedSensorAcpiPower:
            capabilities |= PH_HW_CAP_ACPI_POWER;
            break;
        case PhHwNamedSensorFanSpeed:
            capabilities |= PH_HW_CAP_FAN_SPEED;
            break;
        default:
            capabilities |= PH_HW_CAP_ACPI_TEMP;
            break;
        }
    }

    PhpHwFamilies[PhpHwFamilyIpmi].Capabilities = capabilities;

    if (status == STATUS_DEVICE_BUSY)
        return STATUS_SUCCESS;

    return status;
}

/**
 * Ends the session: the sensors have no value, the table goes and the route is
 * closed.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwIpmiEnd(
    VOID
    )
{
    for (ULONG i = 0; i < PhpHwIpmiSensorCount; i++)
        PhpHwSetNamedSensor(PhpHwIpmiSensors[i].Index, FALSE, 0.0f);

    if (PhpHwIpmiSensors)
    {
        PhFree(PhpHwIpmiSensors);
        PhpHwIpmiSensors = NULL;
    }

    if (PhpHwIpmiSeen)
    {
        PhFree(PhpHwIpmiSeen);
        PhpHwIpmiSeen = NULL;
    }

    if (PhpHwIpmi.Block || PhpHwIpmi.Device || PhpHwIpmi.Route == KphHwIpmiRouteScript)
        KphHwIpmiClose(&PhpHwIpmi);

    PhpHwIpmiSensorCount = 0;
    PhpHwIpmiSensorCapacity = 0;
    PhpHwIpmiStatus = STATUS_NOT_SUPPORTED;
    PhpHwIpmiPhase = PhpHwIpmiPhaseIdentify;
    PhpHwIpmiIdentified = FALSE;
    PhpHwIpmiVersion = 0;
    PhpHwIpmiDevice = FALSE;
    PhpHwIpmiSwitched = FALSE;
    PhpHwIpmiReservation = 0;
    PhpHwIpmiPieces = FALSE;
    PhpHwIpmiRetried = FALSE;
    PhpHwIpmiRecordId = 0;
    PhpHwIpmiNextId = 0;
    PhpHwIpmiRecordOffset = 0;
    PhpHwIpmiRecordWant = 0;
    PhpHwIpmiRecords = 0;
    PhpHwIpmiEnded = FALSE;
    PhpHwIpmiEndedAt = 0;
    PhpHwIpmiEndedCode = 0;
    PhpHwIpmiStrikes = 0;
    PhpHwIpmiCursor = 0;
    PhpHwIpmiSweepStart = 0;
    PhpHwIpmiSweep = 0;
}

/**
 * Writes the collector's section of the hardware report: the route, the BMC's
 * version, the records' source, the records walked, the sensors kept and the
 * last request's status; where the listing ended early, the record and code;
 * each sensor's last answer and the last whole sweep's time. Before the BMC is
 * identified, the status of the open or the last request.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwIpmiDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR source = L"repository";

    if (!PhpHwIpmiIdentified)
    {
        PhAppendFormatStringBuilder(Builder, L"  IPMI: not identified, status 0x%08lx\n", PhpHwIpmiStatus);
        return;
    }

    if (PhpHwIpmiDevice)
        source = L"device SDRs";

    if (PhpHwIpmi.Route == KphHwIpmiRouteScript)
    {
        PhAppendFormatStringBuilder(
            Builder,
            L"  IPMI: ports %04lX %04lX, ",
            (ULONG)PhpHwIpmi.DataPort,
            (ULONG)PhpHwIpmi.CommandPort
            );
    }
    else if (PhpHwIpmi.Route == KphHwIpmiRouteVendor)
    {
        PhAppendStringBuilder2(Builder, L"  IPMI: vendor driver, ");
    }
    else
    {
        PhAppendStringBuilder2(Builder, L"  IPMI: Windows driver, ");
    }

    PhAppendFormatStringBuilder(
        Builder,
        L"version %lu.%lu, %s, %lu records, %lu sensors, status 0x%08lx\n",
        PhpHwIpmiVersion & 0xF,
        PhpHwIpmiVersion >> 4,
        source,
        PhpHwIpmiRecords,
        PhpHwIpmiSensorCount,
        PhpHwIpmiStatus
        );

    if (PhpHwIpmiEnded)
    {
        PhAppendFormatStringBuilder(
            Builder,
            L"  IPMI listing ended at record %04lX, completion code %02lX\n",
            PhpHwIpmiEndedAt,
            PhpHwIpmiEndedCode
            );
    }

    for (ULONG i = 0; i < PhpHwIpmiSensorCount; i++)
    {
        PPHP_HW_IPMI_ENTRY entry = &PhpHwIpmiSensors[i];

        PhAppendFormatStringBuilder(
            Builder,
            L"  IPMI sensor %02lX LUN %lu %s: raw %lu, completion code %02lX\n",
            entry->Sensor.Number,
            entry->Sensor.Lun,
            entry->Sensor.Name,
            entry->Raw,
            entry->Code
            );
    }

    if (PhpHwIpmiSensorCount)
    {
        ULONG milliseconds = (ULONG)(PhpHwIpmiSweep / (PHP_HW_SECOND / 1000));

        PhAppendFormatStringBuilder(Builder, L"  IPMI sweep: %lu ms\n", milliseconds);
    }
}
