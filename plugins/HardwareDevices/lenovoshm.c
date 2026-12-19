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

#include "devices.h"

//
// The sensor window a Lenovo ThinkStation P3's embedded controller publishes
// in shared memory, as a hardware sensor source: its temperatures and fan
// speeds through the lenovoshm script every LS_INTERVAL_MS while the driver is
// connected. A machine the script does not list, or without its functions,
// ends the source for the session; LS_STRIKE_LIMIT failures in a row other
// than contention or missing hardware data back it off, and it is read again
// when the delay has passed.
//

#define LS_INTERVAL_MS 2000
#define LS_STRIKE_LIMIT 3
// Polls between tries while there is no hardware data yet.
#define LS_NOINTERFACE_POLLS 10
#define LS_TEMPS 5
#define LS_FANS 10

typedef struct _LS_MODEL
{
    PCWSTR Name;
    const PCWSTR* Temps; // NULL entries are named by number
    const PCWSTR* Fans;
} LS_MODEL;

static CONST PCWSTR LenovoShmGen2Temps[LS_TEMPS] = { L"Ambient", L"VCC_IA VR", L"Diode 2", L"CPU", L"PCH" };
static CONST PCWSTR LenovoShmGen1Temps[LS_TEMPS] = { NULL, L"System", NULL, L"CPU", L"PCH" };
static CONST PCWSTR LenovoShmTempNumbers[LS_TEMPS] =
{
    L"Temperature #1", L"Temperature #2", L"Temperature #3", L"Temperature #4", L"Temperature #5",
};
static CONST PCWSTR LenovoShmGen2Fans[LS_FANS] =
{
    L"Front Fan", NULL, NULL, NULL, L"Side Fan", L"CPU Fan", L"Rear Fan", NULL, NULL, NULL,
};
static CONST PCWSTR LenovoShmGen1Fans[LS_FANS] = { NULL };
static CONST PCWSTR LenovoShmFanNumbers[LS_FANS] =
{
    L"Fan #1", L"Fan #2", L"Fan #3", L"Fan #4", L"Fan #5", L"Fan #6", L"Fan #7", L"Fan #8", L"Fan #9", L"Fan #10",
};

// In the script's model order.
static CONST LS_MODEL LenovoShmModels[] =
{
    { L"ThinkStation P3 Tower Gen 2", LenovoShmGen2Temps, LenovoShmGen2Fans },
    { L"ThinkStation P3 Tower", LenovoShmGen1Temps, LenovoShmGen1Fans },
};

typedef struct _LS_CONTEXT
{
    PH_QUEUED_LOCK Lock;
    BOOLEAN Unsupported;
    BOOLEAN Valid;
    UCHAR Strikes;
    UCHAR Backoff; // polls left before the next try after STATUS_NOINTERFACE
    PH_HW_BACKOFF Retry; // armed when the source gave up
    ULONG Model;
    ULONG64 LastPollTime;
    HD_WAKE Wake;
    NTSTATUS LastStatus;
    LONG Temps[LS_TEMPS];
    LONG Fans[LS_FANS];
} LS_CONTEXT, *PLS_CONTEXT;

static PLS_CONTEXT LenovoShmContext = NULL;
static PPH_HW_SENSOR_SOURCE_REGISTRATION LenovoShmRegistration = NULL;
// GUID_DEVCLASS_SYSTEM
static CONST GUID LenovoShmClass = { 0x4d36e97d, 0xe325, 0x11ce, { 0xbf, 0xc1, 0x08, 0x00, 0x2b, 0xe1, 0x03, 0x18 } };

/**
 * Reads the window and keeps the values when the reply has the expected shape.
 */
static VOID LenovoShmPoll(
    _Inout_ PLS_CONTEXT Context,
    _In_ ULONG64 Now
    )
{
    LONG buffer[1 + LS_TEMPS + LS_FANS];
    ULONG returnLength = 0;
    NTSTATUS status;

    status = KphHwLenovoShmRead(buffer, sizeof(buffer), &returnLength);

    PhAcquireQueuedLockExclusive(&Context->Lock);

    Context->Valid = FALSE;

    if (NT_SUCCESS(status) && (returnLength != sizeof(buffer) || (ULONG)buffer[0] >= RTL_NUMBER_OF(LenovoShmModels)))
        status = STATUS_INFO_LENGTH_MISMATCH;

    if (NT_SUCCESS(status))
    {
        Context->Model = (ULONG)buffer[0];
        memcpy(Context->Temps, &buffer[1], sizeof(Context->Temps));
        memcpy(Context->Fans, &buffer[1 + LS_TEMPS], sizeof(Context->Fans));
        Context->Valid = TRUE;
        Context->Strikes = 0;
        PhHwBackoffReset(&Context->Retry);
    }
    else if (status == STATUS_NOINTERFACE)
    {
        // A later activation can supply the data.
        Context->Backoff = LS_NOINTERFACE_POLLS - 1;
    }
    else if (status == STATUS_NOT_SUPPORTED)
    {
        Context->Unsupported = TRUE;
    }
    else if (status != STATUS_RETRY && status != STATUS_DEVICE_BUSY && ++Context->Strikes >= LS_STRIKE_LIMIT)
    {
        Context->Strikes = 0;
        PhHwBackoffFail(&Context->Retry, Now);
    }

    Context->LastStatus = status;

    PhReleaseQueuedLockExclusive(&Context->Lock);
}

_Function_class_(PH_HW_SENSOR_SOURCE_CALLBACK)
static VOID NTAPI LenovoShmSourceCallback(
    _In_ PPH_HW_SENSOR_REPORT_FUNCTION Report,
    _In_ PVOID ReportContext,
    _In_opt_ PVOID Context
    )
{
    PLS_CONTEXT context = Context;
    PH_HW_SENSOR_REPORT report;
    const LS_MODEL* model;
    ULONG64 now;

    if (!context)
        return;

    now = NtGetTickCount64();

    if (HardwareDeviceWoke(&context->Wake, now))
    {
        PhAcquireQueuedLockExclusive(&context->Lock);
        context->Unsupported = FALSE;
        context->Strikes = 0;
        context->Backoff = 0;
        PhHwBackoffReset(&context->Retry);
        PhReleaseQueuedLockExclusive(&context->Lock);
    }

    if (context->Unsupported || KsiLevel() != KphLevelMax || !PhHwBackoffDue(&context->Retry, now))
        return;

    if (!context->LastPollTime || now - context->LastPollTime >= LS_INTERVAL_MS)
    {
        context->LastPollTime = now;

        if (context->Backoff)
            context->Backoff--;
        else
            LenovoShmPoll(context, now);
    }

    PhAcquireQueuedLockShared(&context->Lock);

    if (context->Valid)
    {
        model = &LenovoShmModels[context->Model];

        memset(&report, 0, sizeof(PH_HW_SENSOR_REPORT));
        report.Size = sizeof(PH_HW_SENSOR_REPORT);
        report.Flags = PH_HW_SENSOR_REPORT_HISTORY;
        report.ComponentId = 0;
        report.ComponentName = model->Name;
        report.ComponentClass = &LenovoShmClass;

        for (ULONG i = 0; i < LS_TEMPS; i++)
        {
            if (context->Temps[i] < 0)
                continue;

            report.Type = PhHwSensorTypeTemperature;
            report.SensorName = model->Temps[i] ? model->Temps[i] : LenovoShmTempNumbers[i];
            report.SensorId = i;
            report.Value = (FLOAT)context->Temps[i];
            Report(ReportContext, &report);
        }

        for (ULONG i = 0; i < LS_FANS; i++)
        {
            if (context->Fans[i] < 0)
                continue;

            report.Type = PhHwSensorTypeFan;
            report.SensorName = model->Fans[i] ? model->Fans[i] : LenovoShmFanNumbers[i];
            report.SensorId = i;
            report.Value = (FLOAT)context->Fans[i];
            Report(ReportContext, &report);
        }
    }

    PhReleaseQueuedLockShared(&context->Lock);
}

_Function_class_(PH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK)
static VOID NTAPI LenovoShmSourceDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_opt_ PVOID Context
    )
{
    PLS_CONTEXT context = Context;
    PCWSTR ended = L"";

    if (!context)
        return;

    PhAcquireQueuedLockShared(&context->Lock);

    if (context->Unsupported)
        ended = L" (stopped)";

    if (!context->LastPollTime)
        PhAppendStringBuilder2(Builder, L"ThinkStation sensor window: not read (no driver)\n");
    else if (context->Valid)
        PhAppendFormatStringBuilder(Builder, L"ThinkStation sensor window: %s, status 0x%08lx\n", LenovoShmModels[context->Model].Name, context->LastStatus);
    else
        PhAppendFormatStringBuilder(Builder, L"ThinkStation sensor window: status 0x%08lx%s\n", context->LastStatus, ended);

    PhReleaseQueuedLockShared(&context->Lock);
}

/**
 * Registers the sensor window source. Called on plugin load.
 */
VOID LenovoShmInitialize(
    VOID
    )
{
    PH_HW_SENSOR_SOURCE source;

    if (LenovoShmContext)
        return;

    LenovoShmContext = PhAllocateZero(sizeof(LS_CONTEXT));
    PhInitializeQueuedLock(&LenovoShmContext->Lock);

    memset(&source, 0, sizeof(PH_HW_SENSOR_SOURCE));
    source.Size = sizeof(PH_HW_SENSOR_SOURCE);
    source.Callback = LenovoShmSourceCallback;
    source.Context = LenovoShmContext;
    source.Diagnostics = LenovoShmSourceDiagnostics;

    if (!NT_SUCCESS(PhRegisterHardwareSensorSource(PluginInstance, &source, &LenovoShmRegistration)))
    {
        LenovoShmRegistration = NULL;
        LenovoShmUninitialize();
    }
}

/**
 * Unregisters the source. Called on plugin unload.
 */
VOID LenovoShmUninitialize(
    VOID
    )
{
    // Unregistering waits for a callback in progress.
    if (LenovoShmRegistration)
    {
        PhUnregisterHardwareSensorSource(LenovoShmRegistration);
        LenovoShmRegistration = NULL;
    }

    if (LenovoShmContext)
    {
        PhFree(LenovoShmContext);
        LenovoShmContext = NULL;
    }
}
