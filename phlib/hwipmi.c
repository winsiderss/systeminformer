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

#include <ph.h>
#include <hwipmi.h>
#include <math.h>

#define PH_HW_IPMI_NAME_OFFSET 47 // byte 48, the ID string's type and length

static SHORT PhpHwIpmiTenBits(
    _In_ UCHAR Low,
    _In_ UCHAR High
    )
{
    SHORT value = (SHORT)(Low | ((High & 0xC0) << 2));

    if (value & 0x200)
        value -= 0x400;

    return value;
}

static CHAR PhpHwIpmiFourBits(
    _In_ UCHAR Value
    )
{
    CHAR value = (CHAR)(Value & 0xF);

    if (value & 0x8)
        value -= 0x10;

    return value;
}

/**
 * Decodes a full sensor record of the BMC's sensor data records.
 *
 * \param Record The record from its record ID on; byte n of the record's
 * table is Record[n - 1].
 * \param Length The bytes of the record read; an ID string cut short by it is
 * taken as far as it goes.
 * \param Sensor Receives the sensor.
 * \return TRUE for a threshold sensor of the BMC with a linear or linearized
 * analog reading in degrees, volts, amperes, watts or RPM; FALSE for any other
 * record or one shorter than 48 bytes.
 */
BOOLEAN NTAPI PhHwIpmiDecodeSensor(
    _In_reads_bytes_(Length) PCUCHAR Record,
    _In_ ULONG Length,
    _Out_ PPH_HW_IPMI_SENSOR Sensor
    )
{
    UCHAR unit;
    UCHAR format;
    UCHAR type;
    ULONG count;
    ULONG available;
    ULONG at = 0;

    if (Length < 48)
        return FALSE;
    if (Record[3] != 0x01 || Record[5] != 0x20 || Record[13] != 0x01)
        return FALSE;

    format = Record[20] >> 6;

    if (format > 2 || (Record[20] & 0x3F) || (Record[23] & 0x7F) > 0x0B)
        return FALSE;

    unit = Record[21];

    if (PhHwIpmiKind(unit) == PhHwNamedSensorMaximum)
        return FALSE;

    memset(Sensor, 0, sizeof(PH_HW_IPMI_SENSOR));
    Sensor->Lun = Record[6] & 0x3;
    Sensor->Number = Record[7];
    Sensor->Unit = unit;
    Sensor->Format = format;
    Sensor->Linearization = Record[23] & 0x7F;
    Sensor->M = PhpHwIpmiTenBits(Record[24], Record[25]);
    Sensor->B = PhpHwIpmiTenBits(Record[26], Record[27]);
    Sensor->RExponent = PhpHwIpmiFourBits(Record[29] >> 4);
    Sensor->BExponent = PhpHwIpmiFourBits(Record[29]);

    type = Record[PH_HW_IPMI_NAME_OFFSET] >> 6;
    count = Record[PH_HW_IPMI_NAME_OFFSET] & 0x1F;
    available = min(count, Length - PH_HW_IPMI_NAME_OFFSET - 1);

    if (type == 3 && count != 0x1F)
    {
        for (ULONG i = 0; i < available && at < RTL_NUMBER_OF(Sensor->Name) - 1; i++)
            Sensor->Name[at++] = Record[PH_HW_IPMI_NAME_OFFSET + 1 + i];
    }
    else if (type == 2 && count != 0x1F)
    {
        // six bits a character, from the low bits of the first byte up
        for (ULONG bit = 0; bit + 6 <= available * 8 && at < RTL_NUMBER_OF(Sensor->Name) - 1; bit += 6)
        {
            ULONG byte = bit / 8;
            ULONG word = Record[PH_HW_IPMI_NAME_OFFSET + 1 + byte];

            if (byte + 1 < available)
                word |= (ULONG)Record[PH_HW_IPMI_NAME_OFFSET + 2 + byte] << 8;

            Sensor->Name[at++] = (WCHAR)(((word >> (bit % 8)) & 0x3F) + 0x20);
        }
    }
    else if (type == 1 && count != 0x1F)
    {
        static CONST WCHAR digits[] = L"0123456789 -.:,_";

        for (ULONG i = 0; i < available * 2 && at < RTL_NUMBER_OF(Sensor->Name) - 1; i++)
        {
            UCHAR value = Record[PH_HW_IPMI_NAME_OFFSET + 1 + i / 2];

            if (i % 2)
                value >>= 4;

            Sensor->Name[at++] = digits[value & 0xF];
        }
    }

    while (at && Sensor->Name[at - 1] == L' ')
        at--;

    Sensor->Name[at] = UNICODE_NULL;

    if (!at)
        _snwprintf_s(Sensor->Name, RTL_NUMBER_OF(Sensor->Name), _TRUNCATE, L"Sensor %02Xh", Sensor->Number);

    return TRUE;
}

/**
 * Converts a sensor's raw reading by its record's factors and linearization,
 * temperatures to degrees Celsius.
 *
 * \param Sensor The sensor.
 * \param Raw The raw reading.
 * \param Value Receives the value.
 * \return TRUE when the value is finite.
 */
BOOLEAN NTAPI PhHwIpmiConvert(
    _In_ const PH_HW_IPMI_SENSOR* Sensor,
    _In_ UCHAR Raw,
    _Out_ PFLOAT Value
    )
{
    LONG raw = Raw;
    DOUBLE value;

    if (Sensor->Format == 1 && (Raw & 0x80))
        raw -= 255;
    else if (Sensor->Format == 2 && (Raw & 0x80))
        raw -= 256;

    value = ((DOUBLE)Sensor->M * raw + (DOUBLE)Sensor->B * pow(10.0, Sensor->BExponent)) * pow(10.0, Sensor->RExponent);

    switch (Sensor->Linearization)
    {
    case 1:
        value = log(value);
        break;
    case 2:
        value = log10(value);
        break;
    case 3:
        value = log2(value);
        break;
    case 4:
        value = exp(value);
        break;
    case 5:
        value = pow(10.0, value);
        break;
    case 6:
        value = pow(2.0, value);
        break;
    case 7:
        value = 1.0 / value;
        break;
    case 8:
        value = value * value;
        break;
    case 9:
        value = value * value * value;
        break;
    case 0xA:
        value = sqrt(value);
        break;
    case 0xB:
        value = cbrt(value);
        break;
    }

    if (Sensor->Unit == 2)
        value = (value - 32.0) * 5.0 / 9.0;
    else if (Sensor->Unit == 3)
        value -= 273.15;

    if (!isfinite(value) || !isfinite((FLOAT)value))
        return FALSE;

    *Value = (FLOAT)value;

    return TRUE;
}

/**
 * The named sensor kind of an IPMI base unit.
 *
 * \param Unit The base unit.
 * \return The kind; PhHwNamedSensorMaximum for a unit SI has no kind for.
 */
PH_HW_NAMED_SENSOR_KIND NTAPI PhHwIpmiKind(
    _In_ UCHAR Unit
    )
{
    switch (Unit)
    {
    case 1: // degrees Celsius
    case 2: // degrees Fahrenheit
    case 3: // kelvin
        return PhHwNamedSensorAcpiTemperature;
    case 4:
        return PhHwNamedSensorAcpiVoltage;
    case 5:
        return PhHwNamedSensorAcpiCurrent;
    case 6:
        return PhHwNamedSensorAcpiPower;
    case 18:
        return PhHwNamedSensorFanSpeed;
    default:
        return PhHwNamedSensorMaximum;
    }
}
