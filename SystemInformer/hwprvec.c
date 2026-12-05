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
#include <trace.h>

// Collector crosec: the Chrome EC memory map of the Framework boards crosec.lua lists: its temperatures and fans,
// one KphHwCrosEcRead of the listed sensors' bytes every update.

#define PHP_HW_CROSEC_READ 0x20 // 00h-1Fh: temperatures, fans, second temperature bank
#define PHP_HW_CROSEC_FAN 0x10 // FAN 0-3, u16 LE
#define PHP_HW_CROSEC_TEMP_B 0x18 // TEMP_SENSOR_B 16-23
#define PHP_HW_CROSEC_TEMPS 16 // the first bank; the second has 8
#define PHP_HW_CROSEC_FANS 4
#define PHP_HW_CROSEC_SENSORS (PHP_HW_CROSEC_TEMPS + PHP_HW_CROSEC_FANS + 8) // temperatures 0-15, fans, temperatures 16-23
#define PHP_HW_CROSEC_TEMP_INVALID 0xFC // FCh not calibrated, FDh not powered, FEh error: listed, not a reading
#define PHP_HW_CROSEC_TEMP_ABSENT 0xFF
#define PHP_HW_CROSEC_ID_BASE 0x45430000 // named sensor ids of the EC, apart from the ACPI devices
#define PHP_HW_CROSEC_STRIKE_LIMIT 3 // failed reads in a row before the EC gives up

static KPH_HW_CROSEC_IDENTITY PhpHwCrosEcIdentity;
static NTSTATUS PhpHwCrosEcIdentifyStatus = STATUS_NOT_SUPPORTED; // STATUS_NOT_SUPPORTED when not probed
static NTSTATUS PhpHwCrosEcStatus = STATUS_NOT_SUPPORTED; // the last read, for the report
static ULONG PhpHwCrosEcNamedIndex[PHP_HW_CROSEC_SENSORS]; // ULONG_MAX when not listed
static ULONG PhpHwCrosEcOffsets[PHP_HW_CROSEC_READ]; // the bytes the listed sensors need
static ULONG PhpHwCrosEcOffsetCount = 0;
static UCHAR PhpHwCrosEcStrikes = 0;
static BOOLEAN PhpHwCrosEcEnded = FALSE;
static BOOLEAN PhpHwCrosEcListed = FALSE; // the identify and the probe read succeeded
static BOOLEAN PhpHwCrosEcProbedThisUpdate = FALSE; // a failed probe is tried again from the next pass

static BOOLEAN PhpHwCrosEcIsFan(
    _In_ ULONG Sensor
    )
{
    return Sensor >= PHP_HW_CROSEC_TEMPS && Sensor < PHP_HW_CROSEC_TEMPS + PHP_HW_CROSEC_FANS;
}

/**
 * \return The map offset of a sensor's (first) byte.
 */
static ULONG PhpHwCrosEcOffset(
    _In_ ULONG Sensor
    )
{
    if (PhpHwCrosEcIsFan(Sensor))
        return PHP_HW_CROSEC_FAN + (Sensor - PHP_HW_CROSEC_TEMPS) * 2;
    if (Sensor < PHP_HW_CROSEC_TEMPS)
        return Sensor;

    return PHP_HW_CROSEC_TEMP_B + Sensor - PHP_HW_CROSEC_TEMPS - PHP_HW_CROSEC_FANS;
}

/**
 * Reads map bytes; FALSE with the status when the call or any byte failed.
 */
static BOOLEAN PhpHwCrosEcRead(
    _In_reads_(Count) PCULONG Offsets,
    _In_ ULONG Count,
    _Out_writes_(Count) PUCHAR Bytes,
    _Out_ PNTSTATUS Status
    )
{
    KPH_HW_VALUE32 values[PHP_HW_CROSEC_READ];
    NTSTATUS status;

    status = KphHwCrosEcRead(Offsets, Count, values);

    for (ULONG i = 0; NT_SUCCESS(status) && i < Count; i++)
    {
        status = values[i].Status;
        Bytes[i] = (UCHAR)values[i].Value;
    }

    *Status = status;
    return NT_SUCCESS(status);
}

/**
 * Identifies the EC and lists the temperatures and fans that read: the map version gates the second temperature bank.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED without a map to read, or a failed call's status.
 */
static NTSTATUS PhpHwCrosEcList(
    VOID
    )
{
    ULONG offsets[PHP_HW_CROSEC_READ];
    UCHAR bytes[PHP_HW_CROSEC_READ];
    ULONG count;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwCrosEcNamedIndex); i++)
        PhpHwCrosEcNamedIndex[i] = ULONG_MAX;

    PhpHwCrosEcIdentifyStatus = KphHwCrosEcIdentify(&PhpHwCrosEcIdentity);

    if (!NT_SUCCESS(PhpHwCrosEcIdentifyStatus))
    {
        PhTraceInfo("Hardware sensors: Chrome EC not identified: 0x%lx", PhpHwCrosEcIdentifyStatus);

        // No row for the board, or no map at its port.
        if (PhpHwCrosEcIdentifyStatus == STATUS_NOT_FOUND)
            return STATUS_NOT_SUPPORTED;

        return PhpHwCrosEcIdentifyStatus;
    }

    if (!PhpHwCrosEcIdentity.ThermalVersion)
        return STATUS_NOT_SUPPORTED;

    count = PhpHwCrosEcIdentity.ThermalVersion < 2 ? PHP_HW_CROSEC_TEMP_B : PHP_HW_CROSEC_READ;

    for (ULONG i = 0; i < count; i++)
        offsets[i] = i;

    if (!PhpHwCrosEcRead(offsets, count, bytes, &PhpHwCrosEcStatus))
        return PhpHwCrosEcStatus;

    for (ULONG i = 0; i < PHP_HW_CROSEC_SENSORS; i++)
    {
        ULONG offset = PhpHwCrosEcOffset(i);
        PPH_STRING name;

        if (offset >= count)
            continue;

        if (PhpHwCrosEcIsFan(i))
        {
            if ((USHORT)(bytes[offset] | (bytes[offset + 1] << 8)) == 0xFFFF)
                continue;

            name = PhFormatString(L"EC fan %lu", i - PHP_HW_CROSEC_TEMPS + 1);
            PhpHwCrosEcNamedIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorFanSpeed, 0, PHP_HW_CROSEC_ID_BASE + i, name->Buffer);
            PhpHwCrosEcOffsets[PhpHwCrosEcOffsetCount++] = offset;
            PhpHwCrosEcOffsets[PhpHwCrosEcOffsetCount++] = offset + 1;
        }
        else
        {
            ULONG ordinal;

            if (bytes[offset] == PHP_HW_CROSEC_TEMP_ABSENT)
                continue;

            if (i < PHP_HW_CROSEC_TEMPS)
                ordinal = i + 1;
            else
                ordinal = i - PHP_HW_CROSEC_FANS + 1;

            name = PhFormatString(L"EC temperature %lu", ordinal);
            PhpHwCrosEcNamedIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorAcpiTemperature, 0, PHP_HW_CROSEC_ID_BASE + i, name->Buffer);
            PhpHwCrosEcOffsets[PhpHwCrosEcOffsetCount++] = offset;
        }

        PhDereferenceObject(name);
    }

    PhpHwCrosEcListed = TRUE;

    return PhpHwCrosEcOffsetCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Identifies the EC once a session and lists its sensors; a call that fails for another reason than a missing row or
 * map is made again from the next pass.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED without a map to read, or the failed call's status.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwCrosEcProbe(
    VOID
    )
{
    NTSTATUS status = PhpHwCrosEcList();

    PhpHwCrosEcProbedThisUpdate = TRUE;

    return status == STATUS_NOT_SUPPORTED || PhpHwStatusNotShipped(status) ? status : STATUS_SUCCESS;
}

/**
 * Publishes the EC temperatures (byte + 200 K; FCh-FFh are not readings) and fans (u16 LE RPM; FFFEh stalled) from one
 * read of the listed bytes. Contention is no value; three failed reads in a row give the EC up.
 *
 * \return STATUS_RETRY when the read met contention, STATUS_NOT_SUPPORTED once the EC gave up, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwCrosEcPass(
    VOID
    )
{
    UCHAR bytes[PHP_HW_CROSEC_READ];
    UCHAR map[PHP_HW_CROSEC_READ];
    ULONG capabilities = 0;
    BOOLEAN read;

    if (PhpHwCrosEcEnded)
        return STATUS_NOT_SUPPORTED;

    if (!PhpHwCrosEcListed)
    {
        NTSTATUS status = STATUS_RETRY;

        if (!PhpHwCrosEcProbedThisUpdate)
            status = PhpHwCrosEcList();

        PhpHwCrosEcProbedThisUpdate = FALSE;

        if (status == STATUS_NOT_SUPPORTED)
            return STATUS_NOT_SUPPORTED;

        if (!PhpHwCrosEcListed)
        {
            if (status != STATUS_RETRY && status != STATUS_DEVICE_BUSY && ++PhpHwCrosEcStrikes >= PHP_HW_CROSEC_STRIKE_LIMIT)
            {
                PhpHwFamilies[PhpHwFamilyCrosEc].GaveUp = TRUE;
                return STATUS_NOT_SUPPORTED;
            }

            return STATUS_RETRY;
        }

        PhpHwCrosEcStrikes = 0;
    }

    PhpHwCrosEcProbedThisUpdate = FALSE;
    read = PhpHwCrosEcRead(PhpHwCrosEcOffsets, PhpHwCrosEcOffsetCount, bytes, &PhpHwCrosEcStatus);

    if (read)
    {
        PhpHwCrosEcStrikes = 0;
        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyCrosEc].Backoff);

        for (ULONG i = 0; i < PhpHwCrosEcOffsetCount; i++)
            map[PhpHwCrosEcOffsets[i]] = bytes[i];
    }
    else if (PhpHwCrosEcStatus != STATUS_RETRY && PhpHwCrosEcStatus != STATUS_DEVICE_BUSY && ++PhpHwCrosEcStrikes >= PHP_HW_CROSEC_STRIKE_LIMIT)
    {
        PhTraceInfo("Hardware sensors: Chrome EC unavailable: 0x%lx", PhpHwCrosEcStatus);
        PhpHwCrosEcEnded = TRUE;
        PhpHwFamilies[PhpHwFamilyCrosEc].GaveUp = TRUE;
    }

    for (ULONG i = 0; i < PHP_HW_CROSEC_SENSORS; i++)
    {
        ULONG offset = PhpHwCrosEcOffset(i);
        BOOLEAN valid = FALSE;
        FLOAT value = 0.0f;

        if (PhpHwCrosEcNamedIndex[i] == ULONG_MAX)
            continue;

        if (read && PhpHwCrosEcIsFan(i))
        {
            USHORT rpm = (USHORT)(map[offset] | (map[offset + 1] << 8));

            if (rpm == 0xFFFE)
                rpm = 0;

            valid = rpm != 0xFFFF;
            value = (FLOAT)rpm;
        }
        else if (read)
        {
            valid = map[offset] < PHP_HW_CROSEC_TEMP_INVALID;
            value = (FLOAT)map[offset] + 200.0f - 273.15f;
        }

        PhpHwSetNamedSensor(PhpHwCrosEcNamedIndex[i], valid, value);

        if (!PhpHwCrosEcEnded)
            capabilities |= PhpHwCrosEcIsFan(i) ? PH_HW_CAP_FAN_SPEED : PH_HW_CAP_ACPI_TEMP;
    }

    PhpHwFamilies[PhpHwFamilyCrosEc].Capabilities = capabilities;

    if (PhpHwCrosEcEnded)
        return STATUS_NOT_SUPPORTED;

    return !read && PhpHwCrosEcStatus == STATUS_RETRY ? STATUS_RETRY : STATUS_SUCCESS;
}

/**
 * Ends the session: the EC is identified again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwCrosEcEnd(
    VOID
    )
{
    PhpHwCrosEcIdentifyStatus = STATUS_NOT_SUPPORTED;
    PhpHwCrosEcStatus = STATUS_NOT_SUPPORTED;
    PhpHwCrosEcOffsetCount = 0;
    PhpHwCrosEcStrikes = 0;
    PhpHwCrosEcEnded = FALSE;
    PhpHwCrosEcListed = FALSE;
    PhpHwCrosEcProbedThisUpdate = FALSE;
    memset(&PhpHwCrosEcIdentity, 0, sizeof(PhpHwCrosEcIdentity));
}

/**
 * Writes the collector's section of the hardware report: the identify and the last read.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwCrosEcDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR ended = L"";

    if (PhpHwCrosEcIdentifyStatus == STATUS_NOT_SUPPORTED)
    {
        PhAppendStringBuilder2(Builder, L"  EC: not identified\n");
        return;
    }

    if (PhpHwCrosEcEnded)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  EC: identify 0x%08lx, ID version %u, thermal version %u; last read 0x%08lx; %lu bytes an update%s\n",
        PhpHwCrosEcIdentifyStatus,
        PhpHwCrosEcIdentity.IdVersion,
        PhpHwCrosEcIdentity.ThermalVersion,
        PhpHwCrosEcStatus,
        PhpHwCrosEcOffsetCount,
        ended
        );
}

#define PHP_HW_BOARDEC_SENSORS 32
#define PHP_HW_BOARDEC_ID_BASE 0x42454300 // named sensor ids of the board EC, apart from the Chrome EC's
#define PHP_HW_BOARDEC_STRIKE_LIMIT 3
#define PHP_HW_BOARDEC_FLOW_SCALE 1.44f // litres per hour a count
#define PHP_HW_BOARDEC_COUNTER_INTERVAL 30 // passes between reads of the counters

static KPH_HW_EC_SENSOR PhpHwBoardEcSensors[PHP_HW_BOARDEC_SENSORS];
static ULONG PhpHwBoardEcCount = 0;
static ULONG PhpHwBoardEcNamedIndex[PHP_HW_BOARDEC_SENSORS]; // ULONG_MAX when not presented
static KPH_HW_EC_REGISTER PhpHwBoardEcRegisters[PHP_HW_BOARDEC_SENSORS * 4]; // each presented sensor's bytes
static ULONG PhpHwBoardEcRegisterCount = 0; // the counters' bytes follow these
static ULONG PhpHwBoardEcCounterRegisterCount = 0;
static ULONG PhpHwBoardEcCounterWait = 0; // passes until the counters are read again
static ULONG PhpHwBoardEcCounterLast[PHP_HW_BOARDEC_SENSORS]; // the last accepted count
static BOOLEAN PhpHwBoardEcCounterKnown[PHP_HW_BOARDEC_SENSORS];
static BOOLEAN PhpHwBoardEcCounterTorn = FALSE; // the last counter read was refused as torn
static ULONG PhpHwBoardEcEnergyIndex = ULONG_MAX; // ULONG_MAX when the row lacks the uptime or a sum
static ULONG PhpHwBoardEcAverageVoltage = ULONG_MAX; // ULONG_MAX when the row lacks the uptime or the sum
static ULONG PhpHwBoardEcAverageCurrent = ULONG_MAX;
static ULONG PhpHwBoardEcAverageTemperature = ULONG_MAX;
static ULONG PhpHwBoardEcAveragePower = ULONG_MAX; // ULONG_MAX when the row lacks the uptime or either sum
static ULONG PhpHwBoardEcCoreVoltage = ULONG_MAX; // the first core voltage's sensor, ULONG_MAX when none
static ULONG PhpHwBoardEcCoreCurrent = ULONG_MAX; // the first core current's sensor, ULONG_MAX when none
static ULONG PhpHwBoardEcPowerIndex = ULONG_MAX; // ULONG_MAX when the row lacks either
static KPH_HW_EC_IDENTITY PhpHwBoardEcIdentity;
static NTSTATUS PhpHwBoardEcListStatus = STATUS_NOT_SUPPORTED; // STATUS_NOT_SUPPORTED when not probed
static NTSTATUS PhpHwBoardEcStatus = STATUS_NOT_SUPPORTED; // the last read, for the report
static UCHAR PhpHwBoardEcStrikes = 0;
static BOOLEAN PhpHwBoardEcEnded = FALSE;
static BOOLEAN PhpHwBoardEcListed = FALSE;

static BOOLEAN PhpHwBoardEcIsCounter(
    _In_ PKPH_HW_EC_SENSOR Sensor
    )
{
    return Sensor->Size == 4 && (Sensor->Kind == KphHwEcDuration || Sensor->Kind == KphHwEcVoltageSum ||
        Sensor->Kind == KphHwEcCurrentSum || Sensor->Kind == KphHwEcTemperatureSum);
}

/**
 * Lists the board EC's sensors the script has a row for and names those SI presents: temperatures, voltages, fans,
 * flows.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED on a board without a row or EC, or a failed call's status.
 */
static NTSTATUS PhpHwBoardEcList(
    VOID
    )
{
    NTSTATUS status;
    BOOLEAN duration = FALSE;
    BOOLEAN voltageSum = FALSE;
    BOOLEAN currentSum = FALSE;
    BOOLEAN temperatureSum = FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwBoardEcNamedIndex); i++)
        PhpHwBoardEcNamedIndex[i] = ULONG_MAX;

    PhpHwBoardEcEnergyIndex = ULONG_MAX;
    PhpHwBoardEcAverageVoltage = ULONG_MAX;
    PhpHwBoardEcAverageCurrent = ULONG_MAX;
    PhpHwBoardEcAverageTemperature = ULONG_MAX;
    PhpHwBoardEcAveragePower = ULONG_MAX;
    PhpHwBoardEcCoreVoltage = ULONG_MAX;
    PhpHwBoardEcCoreCurrent = ULONG_MAX;
    PhpHwBoardEcPowerIndex = ULONG_MAX;
    PhpHwBoardEcRegisterCount = 0;
    PhpHwBoardEcCounterRegisterCount = 0;
    status = KphHwEcSensors(PhpHwBoardEcSensors, RTL_NUMBER_OF(PhpHwBoardEcSensors), &PhpHwBoardEcCount);

    if (NT_SUCCESS(status))
        status = KphHwEcIdentify(0, &PhpHwBoardEcIdentity);

    PhpHwBoardEcListStatus = status;

    if (!NT_SUCCESS(status))
    {
        PhTraceInfo("Hardware sensors: board EC not listed: 0x%lx", status);

        if (status == STATUS_NOT_FOUND)
            return STATUS_NOT_SUPPORTED;

        return status;
    }

    for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
    {
        PKPH_HW_EC_SENSOR sensor = &PhpHwBoardEcSensors[i];
        PH_HW_NAMED_SENSOR_KIND kind;
        PPH_STRING name;

        if (sensor->Kind == KphHwEcCoreVoltage)
        {
            if (PhpHwBoardEcCoreVoltage == ULONG_MAX)
                PhpHwBoardEcCoreVoltage = i;

            sensor->Kind = KphHwEcVoltage;
        }
        else if (sensor->Kind == KphHwEcCoreCurrent)
        {
            if (PhpHwBoardEcCoreCurrent == ULONG_MAX)
                PhpHwBoardEcCoreCurrent = i;

            sensor->Kind = KphHwEcCurrent;
        }

        if (sensor->Kind == KphHwEcTemperature && (sensor->Size == 1 || sensor->Size == 2))
            kind = PhHwNamedSensorAcpiTemperature;
        else if (sensor->Kind == KphHwEcVoltage && sensor->Size == 2)
            kind = PhHwNamedSensorAcpiVoltage;
        else if (sensor->Kind == KphHwEcFan && sensor->Size == 2)
            kind = PhHwNamedSensorFanSpeed;
        else if (sensor->Kind == KphHwEcFlow && sensor->Size == 2)
            kind = PhHwNamedSensorFlow;
        else if (sensor->Kind == KphHwEcPower && sensor->Size == 2)
            kind = PhHwNamedSensorAcpiPower;
        else if (sensor->Kind == KphHwEcCurrent && (sensor->Size == 1 || sensor->Size == 2))
            kind = PhHwNamedSensorAcpiCurrent;
        else
            continue;

        name = PhConvertUtf8ToUtf16(sensor->Label);
        PhpHwBoardEcNamedIndex[i] = PhpHwAddNamedSensor(kind, 0, PHP_HW_BOARDEC_ID_BASE + i, name->Buffer);
        PhDereferenceObject(name);

        for (UCHAR b = 0; b < sensor->Size; b++)
        {
            PhpHwBoardEcRegisters[PhpHwBoardEcRegisterCount].Bank = KPH_HW_EC_PLACE(sensor->Bank, sensor->Place, sensor->Selector);
            PhpHwBoardEcRegisters[PhpHwBoardEcRegisterCount].Register = sensor->Register + b;
            PhpHwBoardEcRegisterCount++;
        }
    }

    for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
    {
        PKPH_HW_EC_SENSOR sensor = &PhpHwBoardEcSensors[i];
        PPH_STRING name;

        if (!PhpHwBoardEcIsCounter(sensor))
            continue;

        if (sensor->Kind == KphHwEcVoltageSum)
        {
            voltageSum = TRUE;
        }
        else if (sensor->Kind == KphHwEcCurrentSum)
        {
            currentSum = TRUE;
        }
        else if (sensor->Kind == KphHwEcTemperatureSum)
        {
            temperatureSum = TRUE;
        }
        else
        {
            duration = TRUE;
            name = PhConvertUtf8ToUtf16(sensor->Label);
            PhpHwBoardEcNamedIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorDuration, 0, PHP_HW_BOARDEC_ID_BASE + i, name->Buffer);
            PhDereferenceObject(name);
        }

        for (UCHAR b = 0; b < sensor->Size; b++)
        {
            ULONG at = PhpHwBoardEcRegisterCount + PhpHwBoardEcCounterRegisterCount;

            PhpHwBoardEcRegisters[at].Bank = KPH_HW_EC_PLACE(sensor->Bank, sensor->Place, sensor->Selector);
            PhpHwBoardEcRegisters[at].Register = sensor->Register + b;
            PhpHwBoardEcCounterRegisterCount++;
        }
    }

    if (duration && voltageSum && currentSum)
        PhpHwBoardEcEnergyIndex = PhpHwAddNamedSensor(PhHwNamedSensorEnergy, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS, L"Accumulated CPU Energy");

    if (duration && voltageSum)
        PhpHwBoardEcAverageVoltage = PhpHwAddNamedSensor(PhHwNamedSensorAcpiVoltage, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS + 1, L"Average CPU Voltage");
    if (duration && currentSum)
        PhpHwBoardEcAverageCurrent = PhpHwAddNamedSensor(PhHwNamedSensorAcpiCurrent, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS + 2, L"Average CPU Current");
    if (duration && temperatureSum)
        PhpHwBoardEcAverageTemperature = PhpHwAddNamedSensor(PhHwNamedSensorAcpiTemperature, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS + 3, L"Average CPU Temperature");
    if (duration && voltageSum && currentSum)
        PhpHwBoardEcAveragePower = PhpHwAddNamedSensor(PhHwNamedSensorAcpiPower, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS + 4, L"Average CPU Power");

    if (PhpHwBoardEcCoreVoltage != ULONG_MAX && PhpHwBoardEcCoreCurrent != ULONG_MAX &&
        PhpHwBoardEcNamedIndex[PhpHwBoardEcCoreVoltage] != ULONG_MAX &&
        PhpHwBoardEcNamedIndex[PhpHwBoardEcCoreCurrent] != ULONG_MAX)
    {
        PhpHwBoardEcPowerIndex = PhpHwAddNamedSensor(PhHwNamedSensorAcpiPower, 0, PHP_HW_BOARDEC_ID_BASE + PHP_HW_BOARDEC_SENSORS + 5, L"CPU Core Power");
    }

    PhpHwBoardEcListed = TRUE;

    return PhpHwBoardEcRegisterCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Lists the board EC's sensors once a session.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED without a row, or the failed call's status.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwBoardEcProbe(
    VOID
    )
{
    NTSTATUS status = PhpHwBoardEcList();

    return status == STATUS_NOT_SUPPORTED || PhpHwStatusNotShipped(status) ? status : STATUS_SUCCESS;
}

/**
 * Publishes the board EC's sensors from one read of their bytes: a temperature is a signed byte of degrees C (-62,
 * -60 and -40 mark an unconnected probe), a voltage mV, a power W, a current A, a fan RPM and a flow in counts of
 * PHP_HW_BOARDEC_FLOW_SCALE L/h, big-endian
 * unless the sensor's form says little-endian, a voltage or power scaled by the form's 2^-n, a temperature the
 * form marks unsigned has no reading at 125 and above, a voltage in counts of 3.128 mV none at 8000h, a ten-bit
 * voltage the word's high ten bits over 320, or over 317.0577 with none when the first byte is FFh, and a
 * reciprocal fan 478000 over the word, none from 1 to 28h. Contention is no value; three failed reads in a row give
 * the EC up. A two-byte temperature is an unsigned word. A four-byte counter is read once in
 * PHP_HW_BOARDEC_COUNTER_INTERVAL passes; the uptime counts two seconds, and with the voltage and current sums gives
 * the energy in Wh as voltage sum x current sum / (uptime x 180000). A core voltage and core current decode as a
 * voltage and a current, and their product is the core power while the current is not 0. The sums over the uptime
 * give the average CPU voltage (voltage sum / (100 x uptime)), current, temperature and power (their product).
 *
 * \return STATUS_RETRY when the read met contention, STATUS_NOT_SUPPORTED once the EC gave up, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwBoardEcPass(
    VOID
    )
{
    KPH_HW_VALUE32 values[RTL_NUMBER_OF(PhpHwBoardEcRegisters)];
    ULONG capabilities = 0;
    ULONG at = 0;
    ULONG registerCount;
    BOOLEAN counterPass = FALSE;
    BOOLEAN read;
    NTSTATUS itemStatus = STATUS_SUCCESS;
    FLOAT coreVoltage = 0.0f;
    FLOAT coreCurrent = 0.0f;
    BOOLEAN coreVoltageValid = FALSE;
    BOOLEAN coreCurrentValid = FALSE;

    if (PhpHwBoardEcEnded)
        return STATUS_NOT_SUPPORTED;

    if (!PhpHwBoardEcListed)
    {
        NTSTATUS status = PhpHwBoardEcList();

        if (status == STATUS_NOT_SUPPORTED)
            return STATUS_NOT_SUPPORTED;
        if (status == STATUS_RETRY || status == STATUS_DEVICE_BUSY)
            return STATUS_RETRY;
        if (!PhpHwBoardEcListed)
        {
            if (++PhpHwBoardEcStrikes < PHP_HW_BOARDEC_STRIKE_LIMIT)
                return STATUS_RETRY;

            PhpHwFamilies[PhpHwFamilyBoardEc].GaveUp = TRUE;
            return STATUS_NOT_SUPPORTED;
        }

        PhpHwBoardEcStrikes = 0;
    }

    registerCount = PhpHwBoardEcRegisterCount;

    if (PhpHwBoardEcCounterWait)
    {
        PhpHwBoardEcCounterWait--;
    }
    else if (PhpHwBoardEcCounterRegisterCount)
    {
        counterPass = TRUE;
        registerCount += PhpHwBoardEcCounterRegisterCount;
    }

    PhpHwBoardEcStatus = KphHwEcRead(0, PhpHwBoardEcRegisters, registerCount, values);
    read = NT_SUCCESS(PhpHwBoardEcStatus);

    // a read that ran fails with its first failed byte
    for (ULONG i = 0; read && NT_SUCCESS(itemStatus) && i < registerCount; i++)
        itemStatus = values[i].Status;

    if (read && NT_SUCCESS(itemStatus))
    {
        PhpHwBoardEcStrikes = 0;
        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyBoardEc].Backoff);
    }
    else
    {
        NTSTATUS failure = PhpHwBoardEcStatus;

        if (read)
            failure = itemStatus;

        if (failure != STATUS_RETRY && failure != STATUS_DEVICE_BUSY && ++PhpHwBoardEcStrikes >= PHP_HW_BOARDEC_STRIKE_LIMIT)
        {
            PhTraceInfo("Hardware sensors: board EC unavailable: 0x%lx", failure);
            PhpHwBoardEcEnded = TRUE;
            PhpHwFamilies[PhpHwFamilyBoardEc].GaveUp = TRUE;
        }
    }

    for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
    {
        PKPH_HW_EC_SENSOR sensor = &PhpHwBoardEcSensors[i];
        BOOLEAN valid = read && !PhpHwBoardEcEnded;
        ULONG raw = 0;
        FLOAT value = 0.0f;

        if (PhpHwBoardEcNamedIndex[i] == ULONG_MAX || sensor->Kind == KphHwEcDuration)
            continue;

        for (UCHAR b = 0; b < sensor->Size; b++, at++)
        {
            ULONG byte = read ? (values[at].Value & 0xFF) : 0;

            if (read && !NT_SUCCESS(values[at].Status))
                valid = FALSE;

            if (sensor->Form & KPH_HW_EC_LITTLE_ENDIAN)
                raw |= byte << (b * 8);
            else
                raw = (raw << 8) | byte;
        }

        if (sensor->Kind == KphHwEcTemperature && (sensor->Form & KPH_HW_EC_UNSIGNED))
        {
            valid = valid && raw < 125;
            value = (FLOAT)raw;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcTemperature && sensor->Size == 2)
        {
            value = (FLOAT)raw;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcTemperature)
        {
            SCHAR degrees = (SCHAR)raw;

            valid = valid && degrees != -62 && degrees != -60 && degrees != -40;
            value = (FLOAT)degrees;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcVoltage && (sensor->Form & KPH_HW_EC_COUNTS_3128))
        {
            valid = valid && raw != 0x8000;
            value = (FLOAT)raw * 0.003128f;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcVoltage && (sensor->Form & KPH_HW_EC_STEP_6250))
        {
            valid = valid && raw != 0x8000;
            value = (FLOAT)raw * 0.00625f;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcVoltage && (sensor->Form & KPH_HW_EC_TEN_BIT))
        {
            if (sensor->Form & KPH_HW_EC_TEN_BIT_317)
            {
                valid = valid && (raw >> 8) != 0xFF;
                value = (FLOAT)(raw >> 6) / 317.0577f;
            }
            else
            {
                value = (FLOAT)(raw >> 6) / 320.0f;
            }

            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcVoltage)
        {
            value = ldexpf((FLOAT)raw, -(sensor->Form & KPH_HW_EC_SHIFT_MASK)) / 1000.0f;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcPower)
        {
            value = ldexpf((FLOAT)raw, -(sensor->Form & KPH_HW_EC_SHIFT_MASK));
            capabilities |= PH_HW_CAP_ACPI_POWER;
        }
        else if (sensor->Kind == KphHwEcCurrent)
        {
            value = (FLOAT)raw;
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        }
        else if (sensor->Kind == KphHwEcFan && (sensor->Form & KPH_HW_EC_RECIPROCAL))
        {
            valid = valid && (raw == 0 || raw > 0x28);

            if (raw != 0)
                value = (FLOAT)(478000 / raw);

            capabilities |= PH_HW_CAP_FAN_SPEED;
        }
        else if (sensor->Kind == KphHwEcFlow)
        {
            value = (FLOAT)raw * PHP_HW_BOARDEC_FLOW_SCALE;
            capabilities |= PH_HW_CAP_FAN_SPEED;
        }
        else
        {
            value = (FLOAT)raw;
            capabilities |= PH_HW_CAP_FAN_SPEED;
        }

        if (i == PhpHwBoardEcCoreVoltage)
        {
            coreVoltage = value;
            coreVoltageValid = valid;
        }
        else if (i == PhpHwBoardEcCoreCurrent)
        {
            coreCurrent = value;
            coreCurrentValid = valid;
        }

        PhpHwSetNamedSensor(PhpHwBoardEcNamedIndex[i], valid, value);
    }

    if (PhpHwBoardEcPowerIndex != ULONG_MAX)
    {
        if (!PhpHwBoardEcEnded && coreVoltageValid && coreCurrentValid && coreCurrent != 0.0f)
        {
            PhpHwSetNamedSensor(PhpHwBoardEcPowerIndex, TRUE, coreVoltage * coreCurrent);
            capabilities |= PH_HW_CAP_ACPI_POWER;
        }
        else
        {
            PhpHwSetNamedSensor(PhpHwBoardEcPowerIndex, FALSE, 0.0f);
        }
    }

    if (counterPass && read && NT_SUCCESS(itemStatus))
    {
        ULONG counts[PHP_HW_BOARDEC_SENSORS] = { 0 };
        ULONG uptime = 0;
        ULONG voltageSum = 0;
        ULONG currentSum = 0;
        ULONG temperatureSum = 0;
        BOOLEAN torn = FALSE;

        for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
        {
            if (!PhpHwBoardEcIsCounter(&PhpHwBoardEcSensors[i]))
                continue;

            for (UCHAR b = 0; b < 4; b++, at++)
                counts[i] = (counts[i] << 8) | (values[at].Value & 0xFF);

            // A carry while the bytes are read, high first, reads low.
            if (counts[i] && PhpHwBoardEcCounterKnown[i] && counts[i] < PhpHwBoardEcCounterLast[i])
                torn = TRUE;
        }

        // A count that reads low at two reads in a row has restarted.
        if (torn && PhpHwBoardEcCounterTorn)
            torn = FALSE;

        PhpHwBoardEcCounterTorn = torn;

        for (ULONG i = 0; !torn && i < PhpHwBoardEcCount; i++)
        {
            if (!PhpHwBoardEcIsCounter(&PhpHwBoardEcSensors[i]))
                continue;

            PhpHwBoardEcCounterKnown[i] = !!counts[i];

            if (counts[i])
                PhpHwBoardEcCounterLast[i] = counts[i];

            if (PhpHwBoardEcSensors[i].Kind == KphHwEcVoltageSum)
            {
                voltageSum = counts[i];
            }
            else if (PhpHwBoardEcSensors[i].Kind == KphHwEcCurrentSum)
            {
                currentSum = counts[i];
            }
            else if (PhpHwBoardEcSensors[i].Kind == KphHwEcTemperatureSum)
            {
                temperatureSum = counts[i];
            }
            else if (counts[i])
            {
                uptime = counts[i];
                PhpHwSetNamedSensor(PhpHwBoardEcNamedIndex[i], TRUE, (FLOAT)(counts[i] / 1800.0));
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcNamedIndex[i], FALSE, 0.0f);
            }
        }

        if (!torn && PhpHwBoardEcEnergyIndex != ULONG_MAX)
        {
            if (uptime && voltageSum && currentSum)
            {
                FLOAT energy = (FLOAT)((DOUBLE)voltageSum * currentSum / ((DOUBLE)uptime * 180000.0));

                PhpHwSetNamedSensor(PhpHwBoardEcEnergyIndex, TRUE, energy);
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcEnergyIndex, FALSE, 0.0f);
            }
        }

        if (!torn && PhpHwBoardEcAverageVoltage != ULONG_MAX)
        {
            if (uptime && voltageSum)
            {
                FLOAT average = (FLOAT)((DOUBLE)voltageSum / ((DOUBLE)uptime * 100.0));

                PhpHwSetNamedSensor(PhpHwBoardEcAverageVoltage, TRUE, average);
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcAverageVoltage, FALSE, 0.0f);
            }
        }

        if (!torn && PhpHwBoardEcAverageCurrent != ULONG_MAX)
        {
            if (uptime && currentSum)
            {
                FLOAT average = (FLOAT)((DOUBLE)currentSum / (DOUBLE)uptime);

                PhpHwSetNamedSensor(PhpHwBoardEcAverageCurrent, TRUE, average);
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcAverageCurrent, FALSE, 0.0f);
            }
        }

        if (!torn && PhpHwBoardEcAverageTemperature != ULONG_MAX)
        {
            if (uptime && temperatureSum)
            {
                FLOAT average = (FLOAT)((DOUBLE)temperatureSum / (DOUBLE)uptime);

                PhpHwSetNamedSensor(PhpHwBoardEcAverageTemperature, TRUE, average);
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcAverageTemperature, FALSE, 0.0f);
            }
        }

        if (!torn && PhpHwBoardEcAveragePower != ULONG_MAX)
        {
            if (uptime && voltageSum && currentSum)
            {
                FLOAT average = (FLOAT)((DOUBLE)voltageSum * currentSum / ((DOUBLE)uptime * uptime * 100.0));

                PhpHwSetNamedSensor(PhpHwBoardEcAveragePower, TRUE, average);
            }
            else
            {
                PhpHwSetNamedSensor(PhpHwBoardEcAveragePower, FALSE, 0.0f);
            }
        }

        if (!torn)
            PhpHwBoardEcCounterWait = PHP_HW_BOARDEC_COUNTER_INTERVAL - 1;
    }

    for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
    {
        if (PhpHwBoardEcNamedIndex[i] == ULONG_MAX || PhpHwBoardEcSensors[i].Kind != KphHwEcDuration)
            continue;

        if (PhpHwBoardEcEnded)
            PhpHwSetNamedSensor(PhpHwBoardEcNamedIndex[i], FALSE, 0.0f);
        else if (PhpHwBoardEcCounterKnown[i])
            capabilities |= PH_HW_CAP_ACPI_POWER;
    }

    if (PhpHwBoardEcEnded && PhpHwBoardEcEnergyIndex != ULONG_MAX)
        PhpHwSetNamedSensor(PhpHwBoardEcEnergyIndex, FALSE, 0.0f);

    if (PhpHwBoardEcEnded)
    {
        if (PhpHwBoardEcAverageVoltage != ULONG_MAX)
            PhpHwSetNamedSensor(PhpHwBoardEcAverageVoltage, FALSE, 0.0f);
        if (PhpHwBoardEcAverageCurrent != ULONG_MAX)
            PhpHwSetNamedSensor(PhpHwBoardEcAverageCurrent, FALSE, 0.0f);
        if (PhpHwBoardEcAverageTemperature != ULONG_MAX)
            PhpHwSetNamedSensor(PhpHwBoardEcAverageTemperature, FALSE, 0.0f);
        if (PhpHwBoardEcAveragePower != ULONG_MAX)
            PhpHwSetNamedSensor(PhpHwBoardEcAveragePower, FALSE, 0.0f);
    }
    else
    {
        BOOLEAN uptimeKnown = FALSE;
        BOOLEAN voltageSumKnown = FALSE;
        BOOLEAN currentSumKnown = FALSE;
        BOOLEAN temperatureSumKnown = FALSE;

        for (ULONG i = 0; i < PhpHwBoardEcCount; i++)
        {
            if (!PhpHwBoardEcIsCounter(&PhpHwBoardEcSensors[i]) || !PhpHwBoardEcCounterKnown[i])
                continue;

            if (PhpHwBoardEcSensors[i].Kind == KphHwEcVoltageSum)
                voltageSumKnown = TRUE;
            else if (PhpHwBoardEcSensors[i].Kind == KphHwEcCurrentSum)
                currentSumKnown = TRUE;
            else if (PhpHwBoardEcSensors[i].Kind == KphHwEcTemperatureSum)
                temperatureSumKnown = TRUE;
            else
                uptimeKnown = TRUE;
        }

        if (PhpHwBoardEcAverageVoltage != ULONG_MAX && uptimeKnown && voltageSumKnown)
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        if (PhpHwBoardEcAverageCurrent != ULONG_MAX && uptimeKnown && currentSumKnown)
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        if (PhpHwBoardEcAverageTemperature != ULONG_MAX && uptimeKnown && temperatureSumKnown)
            capabilities |= PH_HW_CAP_ACPI_TEMP;
        if (PhpHwBoardEcAveragePower != ULONG_MAX && uptimeKnown && voltageSumKnown && currentSumKnown)
            capabilities |= PH_HW_CAP_ACPI_POWER;
    }

    PhpHwFamilies[PhpHwFamilyBoardEc].Capabilities = PhpHwBoardEcEnded ? 0 : capabilities;

    if (PhpHwBoardEcEnded)
        return STATUS_NOT_SUPPORTED;

    if (!read && (PhpHwBoardEcStatus == STATUS_RETRY || PhpHwBoardEcStatus == STATUS_DEVICE_BUSY))
        return STATUS_RETRY;

    return STATUS_SUCCESS;
}

/**
 * Ends the session: the board EC is finished when it was listed, and listed
 * again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwBoardEcEnd(
    VOID
    )
{
    if (PhpHwBoardEcListed)
        KphHwEcFinish();

    PhpHwBoardEcListStatus = STATUS_NOT_SUPPORTED;
    PhpHwBoardEcStatus = STATUS_NOT_SUPPORTED;
    PhpHwBoardEcCount = 0;
    PhpHwBoardEcRegisterCount = 0;
    PhpHwBoardEcCounterRegisterCount = 0;
    PhpHwBoardEcCounterWait = 0;
    memset(PhpHwBoardEcCounterLast, 0, sizeof(PhpHwBoardEcCounterLast));
    memset(PhpHwBoardEcCounterKnown, 0, sizeof(PhpHwBoardEcCounterKnown));
    PhpHwBoardEcCounterTorn = FALSE;
    PhpHwBoardEcStrikes = 0;
    PhpHwBoardEcEnded = FALSE;
    PhpHwBoardEcListed = FALSE;
    memset(&PhpHwBoardEcIdentity, 0, sizeof(PhpHwBoardEcIdentity));
}

/**
 * Writes the board EC's section of the hardware report: the list, the controller and the last read.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwBoardEcDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR globalLock = L"";
    PCWSTR banked = L"";
    PCWSTR ended = L"";

    if (PhpHwBoardEcListStatus == STATUS_NOT_SUPPORTED)
    {
        PhAppendStringBuilder2(Builder, L"  Board EC: not listed\n");
        return;
    }

    if (PhpHwBoardEcIdentity.Flags & KPH_HW_EC_GLOBAL_LOCK)
        globalLock = L", Global Lock";
    if (PhpHwBoardEcIdentity.Flags & KPH_HW_EC_BANKED)
        banked = L", banked";
    if (PhpHwBoardEcEnded)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  Board EC: list 0x%08lx, %lu sensors, ports %02lx/%02lx%s%s; last read 0x%08lx; %lu bytes an update%s\n",
        PhpHwBoardEcListStatus,
        PhpHwBoardEcCount,
        PhpHwBoardEcIdentity.DataPort,
        PhpHwBoardEcIdentity.CommandPort,
        globalLock,
        banked,
        PhpHwBoardEcStatus,
        PhpHwBoardEcRegisterCount,
        ended
        );
}

#define PHP_HW_GIGABYTE_ID_BASE 0x47420000 // named sensor ids of the Gigabyte firmware temperatures

static ULONG PhpHwGigabyteNamedIndex[KPH_HW_GIGABYTE_SENSORS]; // ULONG_MAX when not listed
static NTSTATUS PhpHwGigabyteStatus = STATUS_NOT_SUPPORTED; // the last read, for the report; not probed until set
static ULONG PhpHwGigabyteCount = 0;
static UCHAR PhpHwGigabyteStrikes = 0;
static BOOLEAN PhpHwGigabyteEnded = FALSE;

/**
 * Reads the Gigabyte firmware temperatures once a session and lists the sensors that are there (a value other than 0).
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED on another vendor's board or without the method, or a failed call's
 * status.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwGigabyteProbe(
    VOID
    )
{
    KPH_HW_VALUE32 values[KPH_HW_GIGABYTE_SENSORS];
    NTSTATUS status;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwGigabyteNamedIndex); i++)
        PhpHwGigabyteNamedIndex[i] = ULONG_MAX;

    PhpHwGigabyteCount = 0;
    status = KphHwGigabyteRead(values);
    PhpHwGigabyteStatus = status;

    if (status == STATUS_NOT_SUPPORTED || status == STATUS_NOT_FOUND)
        return STATUS_NOT_SUPPORTED;

    if (!NT_SUCCESS(status))
        return status;

    for (ULONG i = 0; i < KPH_HW_GIGABYTE_SENSORS; i++)
    {
        PPH_STRING name;

        if (!NT_SUCCESS(values[i].Status) || (values[i].Value & 0xFF) == 0)
            continue;

        name = PhFormatString(L"Board temperature %lu", i + 1);
        PhpHwGigabyteNamedIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorAcpiTemperature, 0, PHP_HW_GIGABYTE_ID_BASE + i, name->Buffer);
        PhDereferenceObject(name);
        PhpHwGigabyteCount++;
    }

    return PhpHwGigabyteCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Publishes the listed temperatures from one read: the low byte is signed degrees C, 0 no value. Contention is no
 * value; three failed reads in a row give the source up.
 *
 * \return STATUS_NOT_SUPPORTED once the source gave up, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwGigabytePass(
    VOID
    )
{
    KPH_HW_VALUE32 values[KPH_HW_GIGABYTE_SENSORS];
    BOOLEAN read;

    if (PhpHwGigabyteEnded || !PhpHwGigabyteCount)
        return STATUS_NOT_SUPPORTED;

    PhpHwGigabyteStatus = KphHwGigabyteRead(values);
    read = NT_SUCCESS(PhpHwGigabyteStatus);

    if (read)
    {
        PhpHwGigabyteStrikes = 0;
        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyGigabyte].Backoff);
    }
    else if (PhpHwGigabyteStatus != STATUS_RETRY && PhpHwGigabyteStatus != STATUS_DEVICE_BUSY && ++PhpHwGigabyteStrikes >= 3)
    {
        PhpHwGigabyteEnded = TRUE;
        PhpHwFamilies[PhpHwFamilyGigabyte].GaveUp = TRUE;
    }

    for (ULONG i = 0; i < KPH_HW_GIGABYTE_SENSORS; i++)
    {
        SCHAR degrees;

        if (PhpHwGigabyteNamedIndex[i] == ULONG_MAX)
            continue;

        degrees = read && NT_SUCCESS(values[i].Status) ? (SCHAR)(values[i].Value & 0xFF) : 0;
        PhpHwSetNamedSensor(PhpHwGigabyteNamedIndex[i], degrees != 0, (FLOAT)degrees);
    }

    PhpHwFamilies[PhpHwFamilyGigabyte].Capabilities = PhpHwGigabyteEnded ? 0 : PH_HW_CAP_ACPI_TEMP;

    return PhpHwGigabyteEnded ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}

/**
 * Ends the session: the temperatures are listed again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwGigabyteEnd(
    VOID
    )
{
    PhpHwGigabyteStatus = STATUS_NOT_SUPPORTED;
    PhpHwGigabyteCount = 0;
    PhpHwGigabyteStrikes = 0;
    PhpHwGigabyteEnded = FALSE;
}

/**
 * Writes the Gigabyte source's section of the hardware report.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwGigabyteDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR ended = L"";

    if (PhpHwGigabyteEnded)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  Firmware temperatures: last read 0x%08lx, %lu listed%s\n",
        PhpHwGigabyteStatus,
        PhpHwGigabyteCount,
        ended
        );
}

#define PHP_HW_ALIENWARE_ID_BASE 0x41570000 // named sensor ids: + kind << 8 + the firmware's id

static KPH_HW_ALIENWARE_IDENTITY PhpHwAlienwareIdentity;
static KPH_HW_ALIENWARE_SENSOR PhpHwAlienwareSensors[2 * KPH_HW_ALIENWARE_RESOURCES];
static ULONG PhpHwAlienwareNamedIndex[2 * KPH_HW_ALIENWARE_RESOURCES];
static NTSTATUS PhpHwAlienwareStatus = STATUS_NOT_SUPPORTED; // the last call, for the report; not probed until set
static ULONG PhpHwAlienwareCount = 0;
static UCHAR PhpHwAlienwareStrikes = 0;
static BOOLEAN PhpHwAlienwareEnded = FALSE;

/**
 * The name of an Alienware temperature sensor or fan by its firmware id.
 *
 * \param Kind KPH_HW_ALIENWARE_TEMPERATURE or KPH_HW_ALIENWARE_FAN.
 * \param Id The firmware's id.
 * \param Ordinal The sensor's place among its kind, from 1, for an id without a name.
 * \return The name.
 */
static PPH_STRING PhpHwAlienwareName(
    _In_ UCHAR Kind,
    _In_ UCHAR Id,
    _In_ ULONG Ordinal
    )
{
    static CONST PCWSTR fans[] =
    {
        L"CPU fan", L"GPU fan", L"PCI fan", L"Mid fan", L"Top fan", L"Side fan", L"U.2 fan", L"U.2 fan 2",
        L"Front fan", L"CPU fan 2", L"GPU fan 2", L"Top fan 2", L"Top fan 3", L"Front fan 2", L"Bottom fan",
        L"Bottom fan 2",
    };

    if (Kind == KPH_HW_ALIENWARE_TEMPERATURE)
    {
        switch (Id)
        {
        case 0x01:
            return PhCreateString(L"CPU");
        case 0x03:
            return PhCreateString(L"Front");
        case 0x06:
            return PhCreateString(L"GPU");
        }

        return PhFormatString(L"Temperature %lu", Ordinal);
    }

    if (Id >= 0x32 && Id < 0x32 + RTL_NUMBER_OF(fans))
        return PhCreateString(fans[Id - 0x32]);

    return PhFormatString(L"Fan %lu", Ordinal);
}

/**
 * Lists the Alienware firmware's temperature sensors and fans once a session.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED on a machine the script does not list or without the method, or
 * a failed call's status.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwAlienwareProbe(
    VOID
    )
{
    NTSTATUS status;

    PhpHwAlienwareCount = 0;
    status = KphHwAlienwareIdentify(&PhpHwAlienwareIdentity);
    PhpHwAlienwareStatus = status;

    if (status == STATUS_NOT_SUPPORTED || status == STATUS_NOT_FOUND)
        return STATUS_NOT_SUPPORTED;

    if (!NT_SUCCESS(status))
        return status;

    for (ULONG i = 0; i < PhpHwAlienwareIdentity.TemperatureCount; i++)
    {
        PhpHwAlienwareSensors[PhpHwAlienwareCount].Kind = KPH_HW_ALIENWARE_TEMPERATURE;
        PhpHwAlienwareSensors[PhpHwAlienwareCount].Id = PhpHwAlienwareIdentity.Temperatures[i];
        PhpHwAlienwareCount++;
    }

    for (ULONG i = 0; i < PhpHwAlienwareIdentity.FanCount; i++)
    {
        PhpHwAlienwareSensors[PhpHwAlienwareCount].Kind = KPH_HW_ALIENWARE_FAN;
        PhpHwAlienwareSensors[PhpHwAlienwareCount].Id = PhpHwAlienwareIdentity.Fans[i];
        PhpHwAlienwareCount++;
    }

    for (ULONG i = 0; i < PhpHwAlienwareCount; i++)
    {
        PKPH_HW_ALIENWARE_SENSOR sensor = &PhpHwAlienwareSensors[i];
        BOOLEAN temperature = sensor->Kind == KPH_HW_ALIENWARE_TEMPERATURE;
        ULONG ordinal = temperature ? i + 1 : i - PhpHwAlienwareIdentity.TemperatureCount + 1;
        PPH_STRING name = PhpHwAlienwareName(sensor->Kind, sensor->Id, ordinal);
        PH_HW_NAMED_SENSOR_KIND kind = PhHwNamedSensorFanSpeed;

        if (temperature)
            kind = PhHwNamedSensorAcpiTemperature;

        PhpHwAlienwareNamedIndex[i] = PhpHwAddNamedSensor(
            kind,
            0,
            PHP_HW_ALIENWARE_ID_BASE + ((ULONG)sensor->Kind << 8) + sensor->Id,
            name->Buffer
            );
        PhDereferenceObject(name);
    }

    return PhpHwAlienwareCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Publishes the listed sensors from one read: a sensor the firmware refuses has no value. Contention is no value;
 * three failed reads in a row give the source up.
 *
 * \return STATUS_NOT_SUPPORTED once the source gave up, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwAlienwarePass(
    VOID
    )
{
    KPH_HW_VALUE32 values[2 * KPH_HW_ALIENWARE_RESOURCES];
    ULONG capabilities = 0;
    BOOLEAN read;

    if (PhpHwAlienwareEnded || !PhpHwAlienwareCount)
        return STATUS_NOT_SUPPORTED;

    PhpHwAlienwareStatus = KphHwAlienwareRead(PhpHwAlienwareSensors, PhpHwAlienwareCount, values);
    read = NT_SUCCESS(PhpHwAlienwareStatus);

    if (read)
    {
        PhpHwAlienwareStrikes = 0;
        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyAlienware].Backoff);
    }
    else if (PhpHwAlienwareStatus != STATUS_RETRY && PhpHwAlienwareStatus != STATUS_DEVICE_BUSY && ++PhpHwAlienwareStrikes >= 3)
    {
        PhpHwAlienwareEnded = TRUE;
        PhpHwFamilies[PhpHwFamilyAlienware].GaveUp = TRUE;
    }

    for (ULONG i = 0; i < PhpHwAlienwareCount; i++)
    {
        BOOLEAN valid = read && NT_SUCCESS(values[i].Status);
        FLOAT value = 0.0f;

        if (valid)
            value = (FLOAT)values[i].Value;

        PhpHwSetNamedSensor(PhpHwAlienwareNamedIndex[i], valid, value);

        if (valid)
            capabilities |= PhpHwAlienwareSensors[i].Kind == KPH_HW_ALIENWARE_FAN ? PH_HW_CAP_FAN_SPEED : PH_HW_CAP_ACPI_TEMP;
    }

    PhpHwFamilies[PhpHwFamilyAlienware].Capabilities = PhpHwAlienwareEnded ? 0 : capabilities;

    return PhpHwAlienwareEnded ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}

/**
 * Ends the session: the sensors are listed again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwAlienwareEnd(
    VOID
    )
{
    PhpHwAlienwareStatus = STATUS_NOT_SUPPORTED;
    PhpHwAlienwareCount = 0;
    PhpHwAlienwareStrikes = 0;
    PhpHwAlienwareEnded = FALSE;
}

/**
 * Writes the Alienware source's section of the hardware report.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwAlienwareDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR ended = L"";

    if (PhpHwAlienwareEnded)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  Firmware thermal: last call 0x%08lx, %lu listed%s\n",
        PhpHwAlienwareStatus,
        PhpHwAlienwareCount,
        ended
        );
}

#define PHP_HW_HP_ID_BASE 0x48500000 // named sensor ids: + kind << 8 + the instance

static KPH_HW_HP_ITEM PhpHwHpItems[KPH_HW_HP_SENSORS];
static ULONG PhpHwHpNamedIndex[KPH_HW_HP_SENSORS];
static NTSTATUS PhpHwHpStatus = STATUS_NOT_SUPPORTED; // the last call, for the report; not probed until set
static ULONG PhpHwHpCount = 0;
static UCHAR PhpHwHpStrikes = 0;
static BOOLEAN PhpHwHpEnded = FALSE;

/**
 * Lists the HP firmware's temperature, voltage and fan sensors once a session; currents are left out (no named sensor
 * kind for a board current).
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED without the block or its sensors, or a failed call's status.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwHpProbe(
    VOID
    )
{
    KPH_HW_HP_SENSOR sensors[KPH_HW_HP_SENSORS];
    NTSTATUS status;
    ULONG count = 0;

    PhpHwHpCount = 0;
    status = KphHwHpIdentify(sensors, RTL_NUMBER_OF(sensors), &count);
    PhpHwHpStatus = status;

    if (status == STATUS_NOT_SUPPORTED || status == STATUS_NOT_FOUND)
        return STATUS_NOT_SUPPORTED;

    if (!NT_SUCCESS(status))
        return status;

    for (ULONG i = 0; i < count; i++)
    {
        PH_HW_NAMED_SENSOR_KIND kind;
        WCHAR name[KPH_HW_HP_NAME_LENGTH];
        ULONG j;

        switch (sensors[i].Kind)
        {
        case KphHwHpTemperature:
            kind = PhHwNamedSensorAcpiTemperature;
            break;
        case KphHwHpVoltage:
            kind = PhHwNamedSensorAcpiVoltage;
            break;
        case KphHwHpFan:
            kind = PhHwNamedSensorFanSpeed;
            break;
        default:
            continue;
        }

        for (j = 0; j < RTL_NUMBER_OF(name) - 1 && sensors[i].Name[j]; j++)
            name[j] = (WCHAR)(UCHAR)sensors[i].Name[j];

        name[j] = UNICODE_NULL;

        PhpHwHpItems[PhpHwHpCount].Kind = sensors[i].Kind;
        PhpHwHpItems[PhpHwHpCount].Instance = sensors[i].Instance;
        PhpHwHpNamedIndex[PhpHwHpCount] = PhpHwAddNamedSensor(
            kind,
            0,
            PHP_HW_HP_ID_BASE + ((ULONG)sensors[i].Kind << 8) + sensors[i].Instance,
            name
            );
        PhpHwHpCount++;
    }

    return PhpHwHpCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Publishes the listed sensors from one read: temperatures in degrees C, voltages in volts, fans in RPM; a sensor the
 * firmware fails has no value. Contention is no value; three failed reads in a row give the source up.
 *
 * \return STATUS_NOT_SUPPORTED once the source gave up, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwHpPass(
    VOID
    )
{
    KPH_HW_VALUE32 values[KPH_HW_HP_SENSORS];
    ULONG capabilities = 0;
    BOOLEAN read;

    if (PhpHwHpEnded || !PhpHwHpCount)
        return STATUS_NOT_SUPPORTED;

    PhpHwHpStatus = KphHwHpRead(PhpHwHpItems, PhpHwHpCount, values);
    read = NT_SUCCESS(PhpHwHpStatus);

    if (read)
    {
        PhpHwHpStrikes = 0;
        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyHp].Backoff);
    }
    else if (PhpHwHpStatus != STATUS_RETRY && PhpHwHpStatus != STATUS_DEVICE_BUSY && ++PhpHwHpStrikes >= 3)
    {
        PhpHwHpEnded = TRUE;
        PhpHwFamilies[PhpHwFamilyHp].GaveUp = TRUE;
    }

    for (ULONG i = 0; i < PhpHwHpCount; i++)
    {
        BOOLEAN valid = read && NT_SUCCESS(values[i].Status);
        FLOAT value = 0.0f;

        if (valid)
        {
            value = (FLOAT)(LONG)values[i].Value;

            if (PhpHwHpItems[i].Kind == KphHwHpFan)
                capabilities |= PH_HW_CAP_FAN_SPEED;
            else
            {
                value /= 1000.0f;
                capabilities |= PH_HW_CAP_ACPI_TEMP;
            }
        }

        PhpHwSetNamedSensor(PhpHwHpNamedIndex[i], valid, value);
    }

    PhpHwFamilies[PhpHwFamilyHp].Capabilities = PhpHwHpEnded ? 0 : capabilities;

    return PhpHwHpEnded ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}

/**
 * Ends the session: the sensors are listed again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwHpEnd(
    VOID
    )
{
    PhpHwHpStatus = STATUS_NOT_SUPPORTED;
    PhpHwHpCount = 0;
    PhpHwHpStrikes = 0;
    PhpHwHpEnded = FALSE;
}

/**
 * Writes the HP source's section of the hardware report.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwHpDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR ended = L"";

    if (PhpHwHpEnded)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  Firmware sensors: last call 0x%08lx, %lu listed%s\n",
        PhpHwHpStatus,
        PhpHwHpCount,
        ended
        );
}
