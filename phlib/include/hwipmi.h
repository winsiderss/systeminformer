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

#ifndef _PH_HWIPMI_H
#define _PH_HWIPMI_H

#include <hwsmu.h>

EXTERN_C_START

typedef struct _PH_HW_IPMI_SENSOR
{
    UCHAR Lun; // the owner LUN
    UCHAR Number;
    UCHAR Unit; // the base unit
    UCHAR Format; // the analog data format: 0 unsigned, 1 ones' complement, 2 two's complement
    UCHAR Linearization;
    SHORT M;
    SHORT B;
    CHAR BExponent;
    CHAR RExponent;
    WCHAR Name[20];
} PH_HW_IPMI_SENSOR, *PPH_HW_IPMI_SENSOR;

PHLIBAPI
_Success_(return)
BOOLEAN
NTAPI
PhHwIpmiDecodeSensor(
    _In_reads_bytes_(Length) PCUCHAR Record,
    _In_ ULONG Length,
    _Out_ PPH_HW_IPMI_SENSOR Sensor
    );

PHLIBAPI
_Success_(return)
BOOLEAN
NTAPI
PhHwIpmiConvert(
    _In_ const PH_HW_IPMI_SENSOR* Sensor,
    _In_ UCHAR Raw,
    _Out_ PFLOAT Value
    );

PHLIBAPI
PH_HW_NAMED_SENSOR_KIND
NTAPI
PhHwIpmiKind(
    _In_ UCHAR Unit
    );

EXTERN_C_END

#endif
