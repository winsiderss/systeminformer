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
#include <hidsdi.h>
#include <hidclass.h>

//
// Voltage rails that MSI boards measure in their USB lighting controller, as a
// hardware sensor source. A controller with feature report F0h is only read.
// One without it is asked with a single constant output report, FAh, and
// answers with an input report.
//

#define MH_INTERVAL_MS 5000
#define MH_FIND_INTERVAL_MS 60000
#define MH_REQUEST_LIMIT_MS 500
#define MH_CANCEL_LIMIT_MS 1000
#define MH_MUTEX_LIMIT_MS 100
#define MH_FAILURE_LIMIT 3

#define MH_WORDS_MAX 5
#define MH_RAW_MIN 11
#define MH_RAW_MAX 65534
#define MH_VENDOR_MSI 0x1462
#define MH_VENDOR_MYSTIC 0x0DB0
#define MH_PRODUCT_MYSTIC 0x0076
#define MH_BOARD_MYSTIC_FIRST 0x7E12
#define MH_REPORT_FEATURE 0xF0
#define MH_REPORT_OUTPUT 0xFA

typedef enum _MH_TRANSPORT
{
    MhTransportNone,
    MhTransportFeature,
    MhTransportOutput
} MH_TRANSPORT;

typedef enum _MH_REQUEST_KIND
{
    MhRequestFeature,
    MhRequestFlush,
    MhRequestWrite,
    MhRequestRead
} MH_REQUEST_KIND;

// The device writes to this until the request completes.
typedef struct _MH_REQUEST
{
    HANDLE Event;
    IO_STATUS_BLOCK IoStatusBlock;
    UCHAR Buffer[ANYSIZE_ARRAY];
} MH_REQUEST, *PMH_REQUEST;

typedef struct _MH_CONTEXT
{
    PH_QUEUED_LOCK Lock;
    USHORT Board;
    BOOLEAN RocketLake;
    BOOLEAN Stuck; // a request never completed; the device is left alone
    BOOLEAN FeatureSeen; // a collection listed F0h; never written to
    PCMH_LAYOUT Layout;
    MH_TRANSPORT Transport;
    HANDLE Handle;
    ULONG FeatureLength;
    ULONG Failures; // in a row
    NTSTATUS LastStatus;
    ULONG64 NextFindTime;
    ULONG64 LastPollTime;
    BOOLEAN Valid[MH_RAILS_MAX];
    FLOAT Value[MH_RAILS_MAX];
} MH_CONTEXT, *PMH_CONTEXT;

typedef struct _MH_COLLECTION
{
    PPH_STRING Path;
    BOOLEAN Feature; // lists feature report F0h
    BOOLEAN Output; // lists output report FAh, with 64 byte reports
    ULONG FeatureLength;
} MH_COLLECTION, *PMH_COLLECTION;

typedef struct _MH_BOARD
{
    USHORT Board; // the MS number
    PCMH_LAYOUT Layout;
    const PCWSTR* Words; // the product contains one of these, or NULL
} MH_BOARD, *PMH_BOARD;

// GUID_DEVCLASS_HIDCLASS
static CONST GUID MsiHidClass = { 0x745a17a0, 0x74d3, 0x11d0, { 0xb6, 0xfe, 0x00, 0xa0, 0xc9, 0x0f, 0x57, 0xda } };

static CONST UCHAR MsiHidRequestFrame[MH_FRAME_LENGTH] =
{
    [0] = MH_REPORT_OUTPUT,
    [1] = 0xA0,
    [2] = 0x01,
    [9] = 0x01,
    [10] = 0xFC
};

static PMH_CONTEXT MsiHidContext = NULL;
static PPH_HW_SENSOR_SOURCE_REGISTRATION MsiHidRegistration = NULL;

static CONST MH_LAYOUT MsiHidAmd800 =
{
    3,
    {
        { 17, 0, 1.0f, L"Chipset Core" },
        { 23, 0, 1.0f, L"CPU +1.8V" },
        { 25, 0, 1.0f, L"VDD MISC" },
    }
};

static CONST MH_LAYOUT MsiHidAmd600 =
{
    3,
    {
        { 11, 0, 1.0f, L"VDD MISC" },
        { 13, 0, 1.0f, L"CPU +1.8V" },
        { 15, 0, 1.0f, L"Chipset Core" },
    }
};

static CONST MH_LAYOUT MsiHidAmd500 =
{
    1,
    {
        { 11, 0, 1.0f, L"CPU VDDP" },
    }
};

static CONST MH_LAYOUT MsiHidAmd500Core =
{
    2,
    {
        { 11, 0, 1.0f, L"CPU VDDP" },
        { 13, 0, 1.0f, L"Chipset Core" },
    }
};

static CONST MH_LAYOUT MsiHidAmd500Soc =
{
    1,
    {
        { 11, 0, 1.0f, L"Chipset SoC" },
    }
};

static CONST MH_LAYOUT MsiHidAmdSoc =
{
    3,
    {
        { 11, 0, 1.0f, L"Chipset SoC" },
        { 13, 0, 1.0f, L"CPU +1.8V" },
        { 15, 0, 1.0f, L"Chipset CLDO" },
    }
};

static CONST MH_LAYOUT MsiHidAmdX570 =
{
    3,
    {
        { 11, 0, 2.0f, L"CPU +1.8V" },
        { 13, 0, 1.0f, L"Chipset SoC" },
        { 15, 0, 1.0f, L"Chipset CLDO" },
    }
};

static CONST MH_LAYOUT MsiHidIntel800 =
{
    3,
    {
        { 11, 0, 1.0f, L"CPU IO" },
        { 13, 0, 1.0f, L"VCC SA" },
        { 15, 0, 1.0f, L"VNNAON" },
    }
};

static CONST MH_LAYOUT MsiHidIntel700 =
{
    1,
    {
        { 15, 0, 1.0f, L"CPU E-Core L2" },
    }
};

static CONST MH_LAYOUT MsiHidIntel700High =
{
    1,
    {
        { 27, 0, 1.0f, L"CPU E-Core L2" },
    }
};

static CONST MH_LAYOUT MsiHidIntel500 =
{
    1,
    {
        { 15, 0, 5.0f, L"+5V" },
    }
};

static CONST MH_LAYOUT MsiHidIntel500Half =
{
    1,
    {
        { 15, 0, 2.5f, L"+5V" },
    }
};

static CONST MH_LAYOUT MsiHidIntel400 =
{
    3,
    {
        { 11, 0, 1.0f, L"CPU VCCIO" },
        { 13, 0, 1.0f, L"CPU VCCSA" },
        { 15, MH_RAIL_ROCKET_LAKE, 1.0f, L"CPU IO 2" },
    }
};

static CONST MH_LAYOUT MsiHidIntel400Io2 =
{
    1,
    {
        { 15, MH_RAIL_ROCKET_LAKE, 1.0f, L"CPU IO 2" },
    }
};

static CONST PCWSTR MsiHidAmd800Words[MH_WORDS_MAX] = { L"X870", L"B850", L"B840", L"B650E" };
static CONST PCWSTR MsiHidAmd600Words[MH_WORDS_MAX] = { L"X670", L"B650" };
static CONST PCWSTR MsiHidIntel800Words[MH_WORDS_MAX] = { L"Z890", L"B860", L"H810", L"Z990", L"Z970" };
static CONST PCWSTR MsiHidMaxWords[MH_WORDS_MAX] = { L"MAX" };
static CONST PCWSTR MsiHidGamingPlusWords[MH_WORDS_MAX] = { L"GAMING PLUS" };
static CONST PCWSTR MsiHidIntel700Words[MH_WORDS_MAX] = { L"Z790", L"B760" };
static CONST PCWSTR MsiHidIntel500Words[MH_WORDS_MAX] = { L"Z590", L"B560", L"H510" };
static CONST PCWSTR MsiHidIntel400Words[MH_WORDS_MAX] = { L"Z490", L"B460" };

static CONST MH_BOARD MsiHidBoards[] =
{
    { 0x7E47, &MsiHidAmd800, NULL },
    { 0x7E48, &MsiHidAmd800, NULL },
    { 0x7E49, &MsiHidAmd800, NULL },
    { 0x7E51, &MsiHidAmd800, NULL },
    { 0x7E56, &MsiHidAmd800, NULL },
    { 0x7E57, &MsiHidAmd800, NULL },
    { 0x7E59, &MsiHidAmd800, NULL },
    { 0x7E61, &MsiHidAmd800, NULL },
    { 0x7E62, &MsiHidAmd800, NULL },
    { 0x7E66, &MsiHidAmd800, NULL },
    { 0x7E70, &MsiHidAmd800, NULL },
    { 0x7E71, &MsiHidAmd800, NULL },
    { 0x7E73, &MsiHidAmd800, NULL },
    { 0x7E77, &MsiHidAmd800, NULL },
    { 0x7E79, &MsiHidAmd800, NULL },
    { 0x7E80, &MsiHidAmd800, NULL },
    { 0x7E81, &MsiHidAmd800, NULL },
    { 0x7E83, &MsiHidAmd800, NULL },
    { 0x7E84, &MsiHidAmd800, NULL },
    { 0x7E85, &MsiHidAmd800, NULL },
    { 0x7E89, &MsiHidAmd800, NULL },
    { 0x7E91, &MsiHidAmd800, NULL },
    { 0x7F10, &MsiHidAmd800, NULL },
    { 0x7E50, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E53, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E75, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E76, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E78, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E82, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E86, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E87, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E88, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E90, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E92, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E93, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E95, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E97, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7E98, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7F02, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7F04, &MsiHidAmd800, MsiHidAmd800Words },
    { 0x7D67, &MsiHidAmd600, NULL },
    { 0x7D73, &MsiHidAmd600, NULL },
    { 0x7D75, &MsiHidAmd600, NULL },
    { 0x7D76, &MsiHidAmd600, NULL },
    { 0x7E12, &MsiHidAmd600, NULL },
    { 0x7E16, &MsiHidAmd600, NULL },
    { 0x7E96, &MsiHidAmd600, NULL },
    { 0x7D68, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D69, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D70, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D74, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D77, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D78, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7D79, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7E24, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7E26, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7E27, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7E37, &MsiHidAmd600, MsiHidAmd600Words },
    { 0x7C56, &MsiHidAmd500, NULL },
    { 0x7C90, &MsiHidAmd500, NULL },
    { 0x7C91, &MsiHidAmd500, NULL },
    { 0x7C92, &MsiHidAmd500, NULL },
    { 0x7C95, &MsiHidAmd500, NULL },
    { 0x7D13, &MsiHidAmd500, NULL },
    { 0x7D51, &MsiHidAmd500, NULL },
    { 0x7D53, &MsiHidAmd500, NULL },
    { 0x7C94, &MsiHidAmd500Core, NULL },
    { 0x7D50, &MsiHidAmd500Soc, NULL },
    { 0x7D52, &MsiHidAmd500Soc, NULL },
    { 0x7D55, &MsiHidAmd500Soc, NULL },
    { 0x7C59, &MsiHidAmdSoc, NULL },
    { 0x7C60, &MsiHidAmdSoc, NULL },
    { 0x7D54, &MsiHidAmdSoc, NULL },
    { 0x7B93, &MsiHidAmdX570, NULL },
    { 0x7E19, &MsiHidIntel800, NULL },
    { 0x7E20, &MsiHidIntel800, NULL },
    { 0x7E21, &MsiHidIntel800, NULL },
    { 0x7E22, &MsiHidIntel800, NULL },
    { 0x7E33, &MsiHidIntel800, NULL },
    { 0x7E99, &MsiHidIntel800, NULL },
    { 0x7F11, &MsiHidIntel800, NULL },
    { 0x7F21, &MsiHidIntel800, NULL },
    { 0x7E17, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E18, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E32, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E34, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E39, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E40, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E41, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E42, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E43, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E63, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E67, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E69, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F05, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F06, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F08, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F09, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F14, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F15, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F16, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F18, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F20, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F22, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F23, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7F24, &MsiHidIntel800, MsiHidIntel800Words },
    { 0x7E23, &MsiHidIntel700, NULL },
    { 0x7E25, &MsiHidIntel700, NULL },
    { 0x7D86, &MsiHidIntel700, MsiHidMaxWords },
    { 0x7D89, &MsiHidIntel700, MsiHidMaxWords },
    { 0x7E07, &MsiHidIntel700, MsiHidMaxWords },
    { 0x7E06, &MsiHidIntel700, MsiHidGamingPlusWords },
    { 0x7E09, &MsiHidIntel700, MsiHidIntel700Words },
    { 0x7E10, &MsiHidIntel700, MsiHidIntel700Words },
    { 0x7D85, &MsiHidIntel700High, MsiHidMaxWords },
    { 0x7D05, &MsiHidIntel500, NULL },
    { 0x7D06, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D07, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D08, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D09, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D10, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D11, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D15, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D17, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D18, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D19, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D20, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D21, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D22, &MsiHidIntel500, MsiHidIntel500Words },
    { 0x7D04, &MsiHidIntel500Half, NULL },
    { 0x7D38, &MsiHidIntel500Half, NULL },
    { 0x7C71, &MsiHidIntel400, NULL },
    { 0x7C73, &MsiHidIntel400Io2, MsiHidIntel400Words },
    { 0x7C75, &MsiHidIntel400Io2, MsiHidIntel400Words },
    { 0x7C76, &MsiHidIntel400Io2, MsiHidIntel400Words },
    { 0x7C79, &MsiHidIntel400Io2, MsiHidIntel400Words },
    { 0x7C80, &MsiHidIntel400Io2, MsiHidIntel400Words },
};

/**
 * Finds the rails of a board.
 *
 * \param Manufacturer The baseboard's manufacturer.
 * \param Product The baseboard's product, with the MS number in it.
 * \param Board Receives the MS number.
 * \param Layout Receives the rails.
 * \return TRUE when the board is listed, otherwise FALSE.
 */
_Success_(return)
BOOLEAN MsiHidFindBoard(
    _In_opt_ PCPH_STRINGREF Manufacturer,
    _In_opt_ PCPH_STRINGREF Product,
    _Out_ PUSHORT Board,
    _Outptr_ PCMH_LAYOUT* Layout
    )
{
    static CONST PH_STRINGREF manufacturer = PH_STRINGREF_INIT(L"Micro-Star International");
    static CONST PH_STRINGREF prefix = PH_STRINGREF_INIT(L"MS-");
    ULONG_PTR index;
    ULONG_PTR count;
    USHORT number = 0;

    *Board = 0;
    *Layout = NULL;

    if (!Manufacturer || !Product || !PhStartsWithStringRef(Manufacturer, &manufacturer, TRUE))
        return FALSE;

    index = PhFindStringInStringRef(Product, &prefix, TRUE);

    if (index == SIZE_MAX)
        return FALSE;

    index += prefix.Length / sizeof(WCHAR);
    count = Product->Length / sizeof(WCHAR);

    if (count - index < 4)
        return FALSE;

    for (ULONG i = 0; i < 4; i++)
    {
        WCHAR c = Product->Buffer[index + i];

        if (c >= L'0' && c <= L'9')
            number = (number << 4) | (c - L'0');
        else if (c >= L'A' && c <= L'F')
            number = (number << 4) | (c - L'A' + 10);
        else if (c >= L'a' && c <= L'f')
            number = (number << 4) | (c - L'a' + 10);
        else
            return FALSE;
    }

    if (count - index > 4 && iswalnum(Product->Buffer[index + 4]))
        return FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(MsiHidBoards); i++)
    {
        const MH_BOARD* board = &MsiHidBoards[i];
        BOOLEAN matches = !board->Words;

        if (board->Board != number)
            continue;

        for (ULONG w = 0; !matches && w < MH_WORDS_MAX && board->Words[w]; w++)
        {
            PH_STRINGREF word;

            PhInitializeStringRefLongHint(&word, board->Words[w]);
            matches = PhFindStringInStringRef(Product, &word, TRUE) != SIZE_MAX;
        }

        if (!matches)
            return FALSE;

        *Board = number;
        *Layout = board->Layout;
        return TRUE;
    }

    return FALSE;
}

/**
 * Whether a USB device is a board's lighting controller.
 *
 * \param Board The board's MS number.
 * \param VendorId The device's vendor ID.
 * \param ProductId The device's product ID.
 * \return TRUE when it is, otherwise FALSE.
 */
BOOLEAN MsiHidIsBoardDevice(
    _In_ USHORT Board,
    _In_ USHORT VendorId,
    _In_ USHORT ProductId
    )
{
    if (VendorId == MH_VENDOR_MSI)
        return ProductId == Board;

    return VendorId == MH_VENDOR_MYSTIC && ProductId == MH_PRODUCT_MYSTIC && Board >= MH_BOARD_MYSTIC_FIRST;
}

/**
 * Whether a report is the controller's voltage frame.
 *
 * \param Frame The report, its ID first.
 * \param Length The report's length in bytes.
 * \param ReportId The ID it was asked for with.
 * \return TRUE when it is, otherwise FALSE.
 */
BOOLEAN MsiHidIsFrame(
    _In_reads_bytes_(Length) PUCHAR Frame,
    _In_ ULONG Length,
    _In_ UCHAR ReportId
    )
{
    if (Length != MH_FRAME_LENGTH)
        return FALSE;
    if (Frame[0] != ReportId || Frame[1] != 0xA0 || Frame[9] != 0x01 || Frame[10] != 0xFC)
        return FALSE;

    return ReportId != MH_REPORT_OUTPUT || Frame[2] == 0x01;
}

/**
 * Decodes one rail of a voltage frame.
 *
 * \param Frame The frame.
 * \param Rail The rail.
 * \param Volts Receives the voltage.
 * \return TRUE when the frame has a value for the rail, otherwise FALSE.
 */
_Success_(return)
BOOLEAN MsiHidDecodeRail(
    _In_reads_bytes_(MH_FRAME_LENGTH) PUCHAR Frame,
    _In_ PCMH_RAIL Rail,
    _Out_ PFLOAT Volts
    )
{
    ULONG raw = Frame[Rail->Offset] | (Frame[Rail->Offset + 1] << 8);

    *Volts = 0;

    if (raw < MH_RAW_MIN || raw > MH_RAW_MAX)
        return FALSE;

    *Volts = (FLOAT)raw / 1000.0f * Rail->Factor;
    return TRUE;
}

static BOOLEAN MsiHidIsRocketLake(
    VOID
    )
{
#if defined(_M_IX86) || defined(_M_X64)
    INT cpuInfo[4];

    __cpuid(cpuInfo, 1);

    return (cpuInfo[0] & 0x0FFF0FF0) == 0x000A0670;
#else
    return FALSE;
#endif
}

/**
 * Sends one request to the device and waits for it until the deadline.
 *
 * \param Context The context.
 * \param Kind The request.
 * \param Buffer The request's data, replaced by the device's for a feature or
 * an input report.
 * \param Length The length of the buffer in bytes.
 * \param ReturnLength Receives the number of bytes the device returned.
 * \param Deadline The tick count to cancel the request at.
 * \return Successful or errant status.
 * \remarks A request that outlives its cancel sets Context->Stuck. Its memory
 * and the device's handle must then never be freed or closed.
 */
static NTSTATUS MsiHidRequest(
    _Inout_ PMH_CONTEXT Context,
    _In_ MH_REQUEST_KIND Kind,
    _Inout_updates_bytes_opt_(Length) PUCHAR Buffer,
    _In_ ULONG Length,
    _Out_opt_ PULONG ReturnLength,
    _In_ ULONG64 Deadline
    )
{
    NTSTATUS status;
    PMH_REQUEST request;
    LARGE_INTEGER offset;
    LARGE_INTEGER timeout;
    ULONG64 now;

    if (ReturnLength)
        *ReturnLength = 0;

    now = NtGetTickCount64();

    if (now >= Deadline)
        return STATUS_IO_TIMEOUT;

    request = PhAllocateZero(UFIELD_OFFSET(MH_REQUEST, Buffer) + Length);

    if (!NT_SUCCESS(status = NtCreateEvent(&request->Event, EVENT_ALL_ACCESS, NULL, NotificationEvent, FALSE)))
    {
        PhFree(request);
        return status;
    }

    if (Buffer)
        memcpy(request->Buffer, Buffer, Length);

    offset.QuadPart = 0;

    switch (Kind)
    {
    case MhRequestFeature:
        status = NtDeviceIoControlFile(
            Context->Handle,
            request->Event,
            NULL,
            NULL,
            &request->IoStatusBlock,
            IOCTL_HID_GET_FEATURE,
            request->Buffer,
            Length,
            request->Buffer,
            Length
            );
        break;
    case MhRequestFlush:
        status = NtDeviceIoControlFile(
            Context->Handle,
            request->Event,
            NULL,
            NULL,
            &request->IoStatusBlock,
            IOCTL_HID_FLUSH_QUEUE,
            NULL,
            0,
            NULL,
            0
            );
        break;
    case MhRequestWrite:
        status = NtWriteFile(
            Context->Handle,
            request->Event,
            NULL,
            NULL,
            &request->IoStatusBlock,
            request->Buffer,
            Length,
            &offset,
            NULL
            );
        break;
    case MhRequestRead:
        status = NtReadFile(
            Context->Handle,
            request->Event,
            NULL,
            NULL,
            &request->IoStatusBlock,
            request->Buffer,
            Length,
            &offset,
            NULL
            );
        break;
    DEFAULT_UNREACHABLE;
    }

    if (status == STATUS_PENDING)
    {
        status = NtWaitForSingleObject(
            request->Event,
            FALSE,
            PhTimeoutFromMilliseconds(&timeout, (ULONG)(Deadline - now))
            );

        if (status != STATUS_WAIT_0)
        {
            IO_STATUS_BLOCK cancelStatusBlock;

            NtCancelIoFileEx(Context->Handle, &request->IoStatusBlock, &cancelStatusBlock);

            status = NtWaitForSingleObject(
                request->Event,
                FALSE,
                PhTimeoutFromMilliseconds(&timeout, MH_CANCEL_LIMIT_MS)
                );
        }

        if (status != STATUS_WAIT_0)
        {
            Context->Stuck = TRUE;
            return STATUS_IO_TIMEOUT;
        }

        status = request->IoStatusBlock.Status;
    }

    if (NT_SUCCESS(status))
    {
        ULONG returned = (ULONG)min(request->IoStatusBlock.Information, Length);

        if (Buffer && (Kind == MhRequestFeature || Kind == MhRequestRead))
            memcpy(Buffer, request->Buffer, returned);
        if (ReturnLength)
            *ReturnLength = returned;
    }

    NtClose(request->Event);
    PhFree(request);

    return status;
}

/**
 * Whether a collection lists a report.
 *
 * \param PreparsedData The collection's preparsed data.
 * \param ReportType The report's type.
 * \param ReportId The report's ID.
 * \param ValueCount The number of value caps of that type.
 * \param ButtonCount The number of button caps of that type.
 * \param Listed Receives whether it does.
 * \return TRUE when the caps could be read, otherwise FALSE.
 */
_Success_(return)
static BOOLEAN MsiHidListsReport(
    _In_ PHIDP_PREPARSED_DATA PreparsedData,
    _In_ HIDP_REPORT_TYPE ReportType,
    _In_ UCHAR ReportId,
    _In_ USHORT ValueCount,
    _In_ USHORT ButtonCount,
    _Out_ PBOOLEAN Listed
    )
{
    BOOLEAN read = TRUE;

    *Listed = FALSE;

    if (ValueCount)
    {
        PHIDP_VALUE_CAPS caps = PhAllocateZero(ValueCount * sizeof(HIDP_VALUE_CAPS));

        read = HidP_GetValueCaps(ReportType, caps, &ValueCount, PreparsedData) == HIDP_STATUS_SUCCESS;

        for (USHORT i = 0; read && i < ValueCount; i++)
        {
            if (caps[i].ReportID == ReportId)
                *Listed = TRUE;
        }

        PhFree(caps);
    }

    if (read && ButtonCount)
    {
        PHIDP_BUTTON_CAPS caps = PhAllocateZero(ButtonCount * sizeof(HIDP_BUTTON_CAPS));

        read = HidP_GetButtonCaps(ReportType, caps, &ButtonCount, PreparsedData) == HIDP_STATUS_SUCCESS;

        for (USHORT i = 0; read && i < ButtonCount; i++)
        {
            if (caps[i].ReportID == ReportId)
                *Listed = TRUE;
        }

        PhFree(caps);
    }

    return read;
}

static NTSTATUS MsiHidOpen(
    _Out_ PHANDLE Handle,
    _In_ PPH_STRING Path,
    _In_ ACCESS_MASK DesiredAccess,
    _In_ ULONG CreateOptions
    )
{
    return PhCreateFile(
        Handle,
        &Path->sr,
        DesiredAccess | SYNCHRONIZE,
        FILE_ATTRIBUTE_NORMAL,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        FILE_OPEN,
        FILE_NON_DIRECTORY_FILE | CreateOptions
        );
}

/**
 * Reads which reports a collection lists.
 *
 * \param Collection The collection, with its path.
 * \return Successful or errant status.
 */
static NTSTATUS MsiHidQueryCollection(
    _Inout_ PMH_COLLECTION Collection
    )
{
    NTSTATUS status;
    HANDLE handle;
    PHIDP_PREPARSED_DATA preparsedData;
    HIDP_CAPS caps;
    BOOLEAN output = FALSE;

    if (!NT_SUCCESS(status = MsiHidOpen(&handle, Collection->Path, FILE_READ_ATTRIBUTES, FILE_SYNCHRONOUS_IO_NONALERT)))
        return status;

    if (!HidD_GetPreparsedData(handle, &preparsedData))
    {
        NtClose(handle);
        return STATUS_UNSUCCESSFUL;
    }

    // The lengths are the longest of each type's reports, so a feature
    // length says nothing about report F0h.
    status = HidP_GetCaps(preparsedData, &caps);

    if (status == HIDP_STATUS_SUCCESS)
    {
        if (
            MsiHidListsReport(
                preparsedData,
                HidP_Feature,
                MH_REPORT_FEATURE,
                caps.NumberFeatureValueCaps,
                caps.NumberFeatureButtonCaps,
                &Collection->Feature
                ) &&
            MsiHidListsReport(
                preparsedData,
                HidP_Output,
                MH_REPORT_OUTPUT,
                caps.NumberOutputValueCaps,
                caps.NumberOutputButtonCaps,
                &output
                )
            )
        {
            Collection->FeatureLength = caps.FeatureReportByteLength;
            Collection->Output =
                output &&
                caps.OutputReportByteLength == MH_FRAME_LENGTH &&
                caps.InputReportByteLength == MH_FRAME_LENGTH;
            status = STATUS_SUCCESS;
        }
        else
        {
            status = STATUS_UNSUCCESSFUL;
        }
    }

    HidD_FreePreparsedData(preparsedData);
    NtClose(handle);

    return status;
}

/**
 * Whether an interface is a collection of the board's controller.
 *
 * \param Board The MS number.
 * \param Object The interface.
 * \param Secondary Receives whether it is on the controller's second USB
 * interface, which is not used for readings.
 * \return TRUE when it is, otherwise FALSE.
 */
static BOOLEAN MsiHidIsBoardInterface(
    _In_ USHORT Board,
    _In_ const DEV_OBJECT* Object,
    _Out_ PBOOLEAN Secondary
    )
{
    static CONST PH_STRINGREF secondInterface = PH_STRINGREF_INIT(L"&mi_01");
    USHORT vendorId = 0;
    USHORT productId = 0;
    PH_STRINGREF path;

    *Secondary = FALSE;

    for (ULONG i = 0; i < Object->cPropertyCount; i++)
    {
        const DEVPROPERTY* property = &Object->pProperties[i];

        if (property->Type != DEVPROP_TYPE_UINT16 || property->BufferSize != sizeof(USHORT))
            continue;

        if (property->CompKey.Key.pid == DEVPKEY_DeviceInterface_HID_VendorId.pid)
            vendorId = *(PUSHORT)property->Buffer;
        else if (property->CompKey.Key.pid == DEVPKEY_DeviceInterface_HID_ProductId.pid)
            productId = *(PUSHORT)property->Buffer;
    }

    if (!MsiHidIsBoardDevice(Board, vendorId, productId))
        return FALSE;

    PhInitializeStringRefLongHint(&path, Object->pszObjectId);

    if (vendorId == MH_VENDOR_MYSTIC && PhFindStringInStringRef(&path, &secondInterface, TRUE) != SIZE_MAX)
        *Secondary = TRUE;

    return TRUE;
}

/**
 * Whether an interface is enabled.
 *
 * \param Object The interface.
 * \param Present Receives whether its device is present. An interface that a
 * device left behind on another port is not enabled and its device not present.
 * \return TRUE when it is enabled, otherwise FALSE.
 */
static BOOLEAN MsiHidIsInterfaceEnabled(
    _In_ const DEV_OBJECT* Object,
    _Out_ PBOOLEAN Present
    )
{
    DEVINST deviceInstance;

    *Present = TRUE;

    for (ULONG i = 0; i < Object->cPropertyCount; i++)
    {
        const DEVPROPERTY* property = &Object->pProperties[i];

        if (property->Type == DEVPROP_TYPE_BOOLEAN && property->BufferSize == sizeof(DEVPROP_BOOLEAN))
        {
            if (*(PDEVPROP_BOOLEAN)property->Buffer != DEVPROP_FALSE)
            {
                *Present = TRUE;
                return TRUE;
            }
        }
        else if (property->Type == DEVPROP_TYPE_STRING)
        {
            *Present = CM_Locate_DevNodeW(&deviceInstance, (DEVINSTID_W)property->Buffer, CM_LOCATE_DEVNODE_NORMAL) != CR_NO_SUCH_DEVNODE;
        }
    }

    return FALSE;
}

/**
 * Finds the board's controller and opens the collection to read.
 *
 * \param Context The context. On success its handle and transport are set.
 * \return Successful or errant status.
 */
static NTSTATUS MsiHidFind(
    _Inout_ PMH_CONTEXT Context
    )
{
    NTSTATUS status = STATUS_NO_SUCH_DEVICE;
    ULONG deviceCount = 0;
    const DEV_OBJECT* deviceObjects = NULL;
    BOOLEAN readAll = TRUE;
    MH_COLLECTION found;
    const DEVPROPCOMPKEY requestedProperties[] =
    {
        { DEVPKEY_DeviceInterface_HID_VendorId, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_DeviceInterface_HID_ProductId, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_DeviceInterface_Enabled, DEVPROP_STORE_SYSTEM, NULL },
        { DEVPKEY_Device_InstanceId, DEVPROP_STORE_SYSTEM, NULL },
    };
    const DEVPROP_FILTER_EXPRESSION deviceFilter[] =
    {
        { DEVPROP_OPERATOR_EQUALS, {{ DEVPKEY_DeviceInterface_ClassGuid, DEVPROP_STORE_SYSTEM, NULL }, DEVPROP_TYPE_GUID, sizeof(GUID), (PVOID)&GUID_DEVINTERFACE_HID } }
    };

    if (HR_FAILED(PhDevGetObjects(
        DevObjectTypeDeviceInterface,
        DevQueryFlagNone,
        RTL_NUMBER_OF(requestedProperties),
        requestedProperties,
        RTL_NUMBER_OF(deviceFilter),
        deviceFilter,
        &deviceCount,
        &deviceObjects
        )))
    {
        return STATUS_UNSUCCESSFUL;
    }

    memset(&found, 0, sizeof(MH_COLLECTION));

    for (ULONG i = 0; i < deviceCount && !found.Feature; i++)
    {
        MH_COLLECTION collection;
        NTSTATUS queryStatus;
        BOOLEAN secondary;
        BOOLEAN present;

        if (!MsiHidIsBoardInterface(Context->Board, &deviceObjects[i], &secondary))
            continue;

        if (!MsiHidIsInterfaceEnabled(&deviceObjects[i], &present))
        {
            if (present)
            {
                readAll = FALSE;
                status = STATUS_DEVICE_NOT_READY;
            }

            continue;
        }

        memset(&collection, 0, sizeof(MH_COLLECTION));
        collection.Path = PhCreateString((PWSTR)deviceObjects[i].pszObjectId);

        // \\?\ for an NT path, as FindDiskDrives does.
        if (collection.Path->Length >= 2 * sizeof(WCHAR) && collection.Path->Buffer[1] == OBJ_NAME_PATH_SEPARATOR)
            collection.Path->Buffer[1] = L'?';

        queryStatus = MsiHidQueryCollection(&collection);

        if (collection.Feature)
            Context->FeatureSeen = TRUE;

        if (!NT_SUCCESS(queryStatus))
        {
            readAll = FALSE;
            status = queryStatus;
        }
        else if (!secondary && (collection.Feature || (collection.Output && !found.Output)))
        {
            PhMoveReference(&found.Path, collection.Path);
            found.Feature = collection.Feature;
            found.Output = collection.Output;
            found.FeatureLength = collection.FeatureLength;
            continue;
        }

        PhDereferenceObject(collection.Path);
    }

    PhDevFreeObjects(deviceCount, deviceObjects);

    if (found.Feature)
    {
        status = MsiHidOpen(&Context->Handle, found.Path, FILE_READ_DATA, 0);

        if (NT_SUCCESS(status))
        {
            Context->Transport = MhTransportFeature;
            Context->FeatureLength = max(found.FeatureLength, MH_FRAME_LENGTH);
        }
    }
    else if (found.Output && readAll && !Context->FeatureSeen)
    {
        // Nothing is written if a collection lists F0h, or did before, or
        // could not be read.
        status = MsiHidOpen(&Context->Handle, found.Path, FILE_READ_DATA | FILE_WRITE_DATA, 0);

        if (NT_SUCCESS(status))
            Context->Transport = MhTransportOutput;
    }

    if (!NT_SUCCESS(status))
        Context->Handle = NULL;

    PhClearReference(&found.Path);

    return status;
}

static NTSTATUS MsiHidReadFeature(
    _Inout_ PMH_CONTEXT Context,
    _Out_writes_bytes_(MH_FRAME_LENGTH) PUCHAR Frame
    )
{
    NTSTATUS status;
    PUCHAR buffer;
    ULONG returned;

    memset(Frame, 0, MH_FRAME_LENGTH);

    buffer = PhAllocateZero(Context->FeatureLength);
    buffer[0] = MH_REPORT_FEATURE;

    status = MsiHidRequest(
        Context,
        MhRequestFeature,
        buffer,
        Context->FeatureLength,
        &returned,
        NtGetTickCount64() + MH_REQUEST_LIMIT_MS
        );

    if (NT_SUCCESS(status))
    {
        if (returned >= MH_FRAME_LENGTH && MsiHidIsFrame(buffer, MH_FRAME_LENGTH, MH_REPORT_FEATURE))
            memcpy(Frame, buffer, MH_FRAME_LENGTH);
        else
            status = STATUS_INVALID_DEVICE_STATE;
    }

    PhFree(buffer);

    return status;
}

/**
 * Asks for the frame with the output report. Called with the SMBus held.
 */
static NTSTATUS MsiHidReadOutput(
    _Inout_ PMH_CONTEXT Context,
    _Out_writes_bytes_(MH_FRAME_LENGTH) PUCHAR Frame
    )
{
    NTSTATUS status;
    UCHAR buffer[MH_FRAME_LENGTH];
    ULONG returned;
    ULONG64 deadline;

    memset(Frame, 0, MH_FRAME_LENGTH);

    deadline = NtGetTickCount64() + MH_REQUEST_LIMIT_MS;

    if (!NT_SUCCESS(status = MsiHidRequest(Context, MhRequestFlush, NULL, 0, NULL, deadline)))
        return status;

    memcpy(buffer, MsiHidRequestFrame, MH_FRAME_LENGTH);

    if (!NT_SUCCESS(status = MsiHidRequest(Context, MhRequestWrite, buffer, MH_FRAME_LENGTH, NULL, deadline)))
        return status;

    // The answers to other programs' requests arrive here too.
    while (NT_SUCCESS(status = MsiHidRequest(Context, MhRequestRead, buffer, MH_FRAME_LENGTH, &returned, deadline)))
    {
        if (MsiHidIsFrame(buffer, returned, MH_REPORT_OUTPUT))
        {
            memcpy(Frame, buffer, MH_FRAME_LENGTH);
            break;
        }
    }

    return status;
}

/**
 * Reads the rails. No value outlives a read that fails.
 */
static VOID MsiHidPoll(
    _Inout_ PMH_CONTEXT Context,
    _In_ ULONG64 Now
    )
{
    NTSTATUS status;
    UCHAR frame[MH_FRAME_LENGTH];

    memset(Context->Valid, 0, sizeof(Context->Valid));

    if (Context->Transport == MhTransportFeature)
    {
        status = MsiHidReadFeature(Context, frame);
    }
    else
    {
        status = KphHwAcquireSmbus(MH_MUTEX_LIMIT_MS);

        // Another tool holds the bus; tried again at the next callback.
        if (status == STATUS_RETRY)
        {
            Context->LastStatus = status;
            Context->LastPollTime = 0;
            return;
        }

        if (NT_SUCCESS(status))
        {
            status = MsiHidReadOutput(Context, frame);
            KphHwReleaseSmbus();
        }
    }

    Context->LastStatus = status;
    Context->LastPollTime = Now;

    if (NT_SUCCESS(status))
    {
        Context->Failures = 0;

        for (ULONG i = 0; i < Context->Layout->Count; i++)
        {
            PCMH_RAIL rail = &Context->Layout->Rails[i];

            if ((rail->Flags & MH_RAIL_ROCKET_LAKE) && !Context->RocketLake)
                continue;

            Context->Valid[i] = MsiHidDecodeRail(frame, rail, &Context->Value[i]);
        }

        return;
    }

    Context->Failures++;

    if (Context->Stuck)
        return;

    if (
        Context->Failures >= MH_FAILURE_LIMIT ||
        status == STATUS_DEVICE_NOT_CONNECTED ||
        status == STATUS_NO_SUCH_DEVICE ||
        status == STATUS_DELETE_PENDING
        )
    {
        NtClose(Context->Handle);
        Context->Handle = NULL;
        Context->Transport = MhTransportNone;
        Context->NextFindTime = Now + MH_FIND_INTERVAL_MS;
    }
}

_Function_class_(PH_HW_SENSOR_SOURCE_CALLBACK)
static VOID NTAPI MsiHidSourceCallback(
    _In_ PPH_HW_SENSOR_REPORT_FUNCTION Report,
    _In_ PVOID ReportContext,
    _In_opt_ PVOID Context
    )
{
    PMH_CONTEXT context = Context;
    PH_HW_SENSOR_REPORT report;
    ULONG64 now;

    if (!context)
        return;

    now = NtGetTickCount64();

    PhAcquireQueuedLockExclusive(&context->Lock);

    if (!context->Stuck)
    {
        if (!context->Handle && now >= context->NextFindTime)
        {
            context->LastStatus = MsiHidFind(context);
            context->Failures = 0;
            context->LastPollTime = 0;
            context->NextFindTime = now + MH_FIND_INTERVAL_MS;
        }

        if (context->Handle && (!context->LastPollTime || now - context->LastPollTime >= MH_INTERVAL_MS))
            MsiHidPoll(context, now);
    }

    PhReleaseQueuedLockExclusive(&context->Lock);

    PhAcquireQueuedLockShared(&context->Lock);

    for (ULONG i = 0; i < context->Layout->Count; i++)
    {
        PCMH_RAIL rail = &context->Layout->Rails[i];

        if (!context->Valid[i])
            continue;

        memset(&report, 0, sizeof(PH_HW_SENSOR_REPORT));
        report.Size = sizeof(PH_HW_SENSOR_REPORT);
        report.Flags = PH_HW_SENSOR_REPORT_HISTORY;
        report.Type = PhHwSensorTypeVoltage;
        report.ComponentName = L"MSI voltage controller";
        report.SensorName = rail->Label;
        report.SensorId = rail->Offset;
        report.Value = context->Value[i];
        report.ComponentClass = &MsiHidClass;

        Report(ReportContext, &report);
    }

    PhReleaseQueuedLockShared(&context->Lock);
}

_Function_class_(PH_HW_SENSOR_SOURCE_DIAGNOSTICS_CALLBACK)
static VOID NTAPI MsiHidSourceDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_opt_ PVOID Context
    )
{
    static CONST PCWSTR transports[] = { L"none", L"feature", L"output" };
    PMH_CONTEXT context = Context;

    if (!context)
        return;

    PhAcquireQueuedLockShared(&context->Lock);

    PhAppendFormatStringBuilder(
        Builder,
        L"Board MS-%04X: transport %s, status 0x%08lx, failures %lu, stuck %lu\n",
        context->Board,
        transports[context->Transport],
        context->LastStatus,
        context->Failures,
        (ULONG)context->Stuck
        );

    PhReleaseQueuedLockShared(&context->Lock);
}

/**
 * Registers the source on a listed board. Called on plugin load.
 */
VOID MsiHidInitialize(
    VOID
    )
{
    PPH_STRING manufacturer;
    PPH_STRING product;
    PCPH_STRINGREF manufacturerRef = NULL;
    PCPH_STRINGREF productRef = NULL;
    USHORT board;
    PCMH_LAYOUT layout;
    PH_HW_SENSOR_SOURCE source;

    if (MsiHidContext)
        return;

    HardwareDevicesQueryBaseboard(&manufacturer, &product);

    if (manufacturer)
        manufacturerRef = &manufacturer->sr;
    if (product)
        productRef = &product->sr;

    if (MsiHidFindBoard(manufacturerRef, productRef, &board, &layout))
    {
        MsiHidContext = PhAllocateZero(sizeof(MH_CONTEXT));
        PhInitializeQueuedLock(&MsiHidContext->Lock);
        MsiHidContext->Board = board;
        MsiHidContext->Layout = layout;
        MsiHidContext->RocketLake = MsiHidIsRocketLake();
        MsiHidContext->LastStatus = STATUS_PENDING;
    }

    PhClearReference(&manufacturer);
    PhClearReference(&product);

    if (!MsiHidContext)
        return;

    memset(&source, 0, sizeof(PH_HW_SENSOR_SOURCE));
    source.Size = sizeof(PH_HW_SENSOR_SOURCE);
    source.Callback = MsiHidSourceCallback;
    source.Context = MsiHidContext;
    source.Diagnostics = MsiHidSourceDiagnostics;

    if (!NT_SUCCESS(PhRegisterHardwareSensorSource(PluginInstance, &source, &MsiHidRegistration)))
    {
        MsiHidRegistration = NULL;
        MsiHidUninitialize();
    }
}

/**
 * Unregisters the source and closes the controller. Called on plugin unload.
 */
VOID MsiHidUninitialize(
    VOID
    )
{
    PMH_CONTEXT context = MsiHidContext;

    // Unregistering waits for a callback in progress.
    if (MsiHidRegistration)
    {
        PhUnregisterHardwareSensorSource(MsiHidRegistration);
        MsiHidRegistration = NULL;
    }

    if (!context)
        return;

    // Closing the handle would wait for a request that is stuck.
    if (context->Handle && !context->Stuck)
        NtClose(context->Handle);

    PhFree(context);
    MsiHidContext = NULL;
}
