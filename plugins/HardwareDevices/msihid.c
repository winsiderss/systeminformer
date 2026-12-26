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
// Voltage rails that MSI boards measure in their USB lighting controller.
//

#define MH_WORDS_MAX 5
#define MH_RAW_MIN 11
#define MH_RAW_MAX 65534
#define MH_VENDOR_MSI 0x1462
#define MH_VENDOR_MYSTIC 0x0DB0
#define MH_PRODUCT_MYSTIC 0x0076
#define MH_BOARD_MYSTIC_FIRST 0x7E12
#define MH_REPORT_FEATURE 0xF0
#define MH_REPORT_OUTPUT 0xFA

typedef struct _MH_BOARD
{
    USHORT Board; // the MS number
    PCMH_LAYOUT Layout;
    const PCWSTR* Words; // the product contains one of these, or NULL
} MH_BOARD, *PMH_BOARD;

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
