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
#include <hwdimm.h>
#include <trace.h>

// Collector smbus: the memory modules' thermal sensors on the first SMBus host that has them, and their DDR5 PMICs
// and temperature sensors, one KphHwSmbusRead every 3 seconds (the family's interval) for each group of modules.

#define PHP_HW_SMBUS_MAX_HOSTS 8
#define PHP_HW_SMBUS_STRIKE_LIMIT 2 // consecutive timed-out or not-ready reads that end the SMBus
#define PHP_HW_DIMM_COUNT 8 // SPD 50h-57h, TSOD 18h-1Fh
#define PHP_HW_DIMM_GROUP_MAX 4 // groups of eight module sockets behind a bus switch
#define PHP_HW_DIMM_MAX (PHP_HW_DIMM_GROUP_MAX * PHP_HW_DIMM_COUNT)
#define PHP_HW_DIMM_FAILURE_LIMIT 3 // consecutive reads without a value that drop a module
#define PHP_HW_SPD_NVM_BYTES 14 // SPD bytes 2, 3, 20-21, 30-39 of NVM page 0
#define PHP_HW_TSOD_ADDRESS 0x18
#define PHP_HW_SPD_ADDRESS 0x50
#define PHP_HW_SMBUS_BYTE 0
#define PHP_HW_SMBUS_WORD 1
#define PHP_HW_SMBUS_HUB_PAGE 5
#define PHP_HW_DIMM_MIN_CELSIUS -20.0f
#define PHP_HW_DIMM_MAX_CELSIUS 120.0f
#define PHP_HW_PMIC_ADDRESS 0x48
#define PHP_HW_DIMM_SENSORS 2 // a DDR5 module's temperature sensors TS0 and TS1
#define PHP_HW_PMIC_RAIL_VPP 2 // rails are VDD, VDDQ, VPP
#define PHP_HW_PMIC_TELEMETRY 7 // SWA, SWB, SWC, power mode, telemetry mode, temperature, status
#define PHP_HW_PMIC_PROBE_ITEMS (PH_HW_PMIC_REPORT_REGISTERS + 1) // the report registers, then the ADC select again
#define PHP_HW_PMIC_JUDGE_PASSES 20 // passes between readings of the ADC select and value, a minute at 3 s
#define PHP_HW_PMIC_JUDGE_ITEMS 3 // the ADC select, its value, the select again
#define PHP_HW_SMBUS_MAX_ITEMS (PHP_HW_DIMM_COUNT * PHP_HW_PMIC_PROBE_ITEMS)

typedef enum _PHP_HW_DIMM_TYPE
{
    PhpHwDimmNone,
    PhpHwDimmTsod, // JC-42.4 thermal sensor (DDR3/DDR4)
    PhpHwDimmSpd5118 // SPD5118 hub thermal sensor (DDR5)
} PHP_HW_DIMM_TYPE;

typedef enum _PHP_HW_SMBUS_RESULT
{
    PhpHwSmbusOk,
    PhpHwSmbusAbsent, // no acknowledge: an empty slot
    PhpHwSmbusBusy, // another agent holds the host or the bus, or the item was not attempted
    PhpHwSmbusNotReady, // the host stopped decoding or moved
    PhpHwSmbusTimeout, // the transaction was killed; the device is dropped at once
    PhpHwSmbusRefused // the device is dropped at once
} PHP_HW_SMBUS_RESULT;

typedef enum _PHP_HW_DIMM_PROBE
{
    PhpHwDimmProbeFound,
    PhpHwDimmProbeNone, // no thermal sensor, or the host is refused: the next host
    PhpHwDimmProbeNotReady, // the host stopped decoding or moved: the next host, and a failure
    PhpHwDimmProbeRetry, // a transaction timed out: a strike, probed again
    PhpHwDimmProbeContended // another agent held the bus or the host: probed again
} PHP_HW_DIMM_PROBE;

typedef struct _PHP_HW_DIMM
{
    PHP_HW_DIMM_TYPE Type;
    BOOLEAN Disabled;
    UCHAR Failures;
    BOOLEAN Pmic; // the PMIC answered the probe; its telemetry is read with the temperature
    BOOLEAN PmicDisabled;
    UCHAR PmicFailures;
    PH_HW_BACKOFF Retry; // armed when the module gave up
    PH_HW_BACKOFF PmicRetry;
    ULONG Index; // in the named-sensor store
    ULONG VoltageIndex[PH_HW_PMIC_RAILS];
    ULONG PmicIndex[PH_HW_PMIC_SENSORS]; // ULONG_MAX until the sensor's first reading
    BOOLEAN Sensors[PHP_HW_DIMM_SENSORS]; // the temperature sensor answered the probe
    ULONG SensorIndex[PHP_HW_DIMM_SENSORS];
    FLOAT Voltages[PH_HW_PMIC_RAILS]; // the set points; 0 for none
    WCHAR Slot[PH_HW_NAMED_SENSOR_NAME_LENGTH]; // the slot's name, for the PMIC sensors
    BOOLEAN PmicTelemetryRead; // PmicTelemetry and PmicTelemetryStatus hold the last read, for the report
    UCHAR PmicTelemetry[PHP_HW_PMIC_TELEMETRY];
    NTSTATUS PmicTelemetryStatus;
} PHP_HW_DIMM, *PPHP_HW_DIMM;

// The SPD of a slot as probed, for the report.
typedef struct _PHP_HW_SPD_REPORT
{
    BOOLEAN Ddr4Read; // DramType and Ddr4Thermal hold SPD bytes 2 and 14
    BOOLEAN HubRead; // Mr11 holds the SPD5118 register
    BOOLEAN Mr18Read;
    BOOLEAN Locked; // an SPD5118 hub left on a non-zero page; nothing of it is readable
    BOOLEAN NvmRead; // Nvm holds the NVM page 0 bytes
    UCHAR DramType;
    UCHAR Ddr4Thermal;
    UCHAR Mr11;
    UCHAR Mr18;
    UCHAR Nvm[PHP_HW_SPD_NVM_BYTES];
} PHP_HW_SPD_REPORT, *PPHP_HW_SPD_REPORT;

typedef struct _PHP_HW_DIMM_PROBE_STATE
{
    BOOLEAN Busy; // a transaction timed out
    BOOLEAN Contended; // another agent held the host or the bus
    BOOLEAN NotReady; // the host stopped decoding or moved: the host is passed over
} PHP_HW_DIMM_PROBE_STATE, *PPHP_HW_DIMM_PROBE_STATE;

typedef const PHP_HW_DIMM_PROBE_STATE* PCPHP_HW_DIMM_PROBE_STATE;

// What the groups' reads of one pass showed.
typedef struct _PHP_HW_SMBUS_PASS
{
    BOOLEAN Read; // a group had a module to read
    BOOLEAN Judge; // the ADC selects are read this pass
    BOOLEAN Answered;
    BOOLEAN Busy; // a read timed out or the host was not ready: a strike
    BOOLEAN Waiting; // a dropped module waits for its back-off
} PHP_HW_SMBUS_PASS, *PPHP_HW_SMBUS_PASS;

static ULONG PhpHwSmbusHosts[PHP_HW_SMBUS_MAX_HOSTS];
static ULONG PhpHwSmbusHostCount = 0;
static ULONG PhpHwSmbusHost = ULONG_MAX; // the host with the modules
static ULONG PhpHwSmbusProbeHost = ULONG_MAX; // the host the probe goes on with; ULONG_MAX when it is done
static BOOLEAN PhpHwSmbusProbeIdentified = FALSE; // the probe host answered identify
static BOOLEAN PhpHwSmbusProbedThisUpdate = FALSE; // the probe's answers stand until the next update
static BOOLEAN PhpHwSmbusEnded = FALSE;
static BOOLEAN PhpHwSmbusProbeFailed = FALSE; // the probe left a host for a failure, not for what it is
static UCHAR PhpHwSmbusStrikes = 0;
static UCHAR PhpHwSmbusTimedOutSpd[PHP_HW_DIMM_GROUP_MAX]; // slots never asked again, by group
static UCHAR PhpHwSmbusTimedOutTsod[PHP_HW_DIMM_GROUP_MAX];
static ULONG PhpHwSmbusRefusal = ULONG_MAX; // the board's refused SMBus addresses
static KPH_HW_SMBUS_HOST PhpHwSmbusIdentity;
static PHP_HW_DIMM PhpHwDimms[PHP_HW_DIMM_MAX]; // by group index * PHP_HW_DIMM_COUNT + slot
static PHP_HW_SPD_REPORT PhpHwSpdReports[PHP_HW_DIMM_MAX];
static UCHAR PhpHwSmbusTimedOutPmic[PHP_HW_DIMM_GROUP_MAX];
static USHORT PhpHwSmbusTimedOutSensor[PHP_HW_DIMM_GROUP_MAX]; // bit slot * 2 + sensor
static ULONG PhpHwPmicReportMask = 0; // the modules whose PMIC was read for the report
static NTSTATUS PhpHwPmicReportStatus[PHP_HW_DIMM_MAX];
static UCHAR PhpHwPmicReportRegisters[PHP_HW_DIMM_MAX][PH_HW_PMIC_REPORT_REGISTERS];
static ULONG PhpHwPmicPasses = 0;
static ULONG PhpHwSpdReportHost = ULONG_MAX;
static KPH_HW_SMBUS_ITEM PhpHwSmbusItems[PHP_HW_SMBUS_MAX_ITEMS];
static KPH_HW_VALUE32 PhpHwSmbusValues[PHP_HW_SMBUS_MAX_ITEMS];

typedef enum _PHP_HW_SMBUS_BOARD_TEXT
{
    PhpHwSmbusBoardName, // the board's manufacturer, a space, its product
    PhpHwSmbusComputerName, // the system's manufacturer, a space, its product
    PhpHwSmbusBoardMaker // First in the board's manufacturer, Second in its product
} PHP_HW_SMBUS_BOARD_TEXT;

typedef enum _PHP_HW_SMBUS_REFUSAL
{
    PhpHwSmbusRefuse4C,
    PhpHwSmbusRefuse2D60,
    PhpHwSmbusRefuse18,
    PhpHwSmbusRefuseOutside50,
    PhpHwSmbusRefuse2E,
    PhpHwSmbusRefuseAll,
    PhpHwSmbusRefuse70,
    PhpHwSmbusRefuse70Up,
    PhpHwSmbusRefuse21,
    PhpHwSmbusRefuse2129,
    PhpHwSmbusRefuse1E,
    PhpHwSmbusRefuse21Only,
    PhpHwSmbusRefuse2E48,
    PhpHwSmbusRefuse2E2F,
    PhpHwSmbusRefuse74,
    PhpHwSmbusRefuse61,
    PhpHwSmbusRefuse36,
    PhpHwSmbusRefuseMaximum
} PHP_HW_SMBUS_REFUSAL;

// Address ranges, inclusive; a range whose last address is 0 ends the list.
static CONST UCHAR PhpHwSmbusRefusedRanges[PhpHwSmbusRefuseMaximum][5][2] =
{
    { { 0x4C, 0x4C } },
    { { 0x2D, 0x2D }, { 0x60, 0x62 } },
    { { 0x18, 0x18 }, { 0x1A, 0x1A }, { 0x4C, 0x4F }, { 0x60, 0x62 }, { 0x6E, 0x70 } },
    { { 0x00, 0x4F }, { 0x59, 0x7F } },
    { { 0x2E, 0x2E } },
    { { 0x00, 0x7F } },
    { { 0x70, 0x70 } },
    { { 0x70, 0x7F } },
    { { 0x21, 0x23 } },
    { { 0x21, 0x23 }, { 0x29, 0x29 } },
    { { 0x1E, 0x1F }, { 0x21, 0x21 } },
    { { 0x21, 0x21 } },
    { { 0x2E, 0x2E }, { 0x48, 0x48 } },
    { { 0x2E, 0x2F } },
    { { 0x74, 0x74 } },
    { { 0x61, 0x62 } },
    { { 0x36, 0x36 }, { 0x4F, 0x4F } },
};

// Boards whose SMBus addresses are refused. Tests are case-sensitive substrings; the last row that matches wins.
static CONST struct
{
    PHP_HW_SMBUS_BOARD_TEXT Text;
    PCWSTR First;
    PCWSTR Second;
    PHP_HW_SMBUS_REFUSAL Refusal;
} PhpHwSmbusRefusalRows[] =
{
    { PhpHwSmbusBoardName, L"D955XBK", NULL, PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardName, L"D975XBX", NULL, PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardName, L"DX38BT", NULL, PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardName, L"DX48BT", NULL, PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardName, L"DX58SO", NULL, PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardName, L"Intel", L"DP67", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DH67", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DH61", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DB65", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DQ67", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DZ68", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DZ77", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DZ75", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DH77", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DB75", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"DQ77", PhpHwSmbusRefuse2D60 },
    { PhpHwSmbusBoardName, L"Intel", L"D5400XS", PhpHwSmbusRefuse18 },
    { PhpHwSmbusBoardName, L"DFI", L"LP", PhpHwSmbusRefuseOutside50 },
    { PhpHwSmbusBoardName, L"DFI", L"INF", PhpHwSmbusRefuseOutside50 },
    { PhpHwSmbusComputerName, L"Dell XPS710", NULL, PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardName, L"PowerEdge 2650", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusBoardName, L"RIOWORKS HDAMA_I", NULL, PhpHwSmbusRefuse70 },
    { PhpHwSmbusComputerName, L"FUJITSU", NULL, PhpHwSmbusRefuse70Up },
    { PhpHwSmbusBoardMaker, L"MSI", L"X99", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"MSI", L"Z170", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"MSI", L"H170", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"MSI", L"B150", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"MSI", L"X399", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"X99", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"Z170", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"H170", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"B150", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"X399", PhpHwSmbusRefuse21 },
    { PhpHwSmbusBoardMaker, L"MSI", L"MS-7978", PhpHwSmbusRefuse2129 },
    { PhpHwSmbusBoardMaker, L"MSI", L"MS-7984", PhpHwSmbusRefuse2129 },
    { PhpHwSmbusBoardMaker, L"MSI", L"MS-7A12", PhpHwSmbusRefuse2129 },
    { PhpHwSmbusBoardMaker, L"MSI", L"Z270", PhpHwSmbusRefuse1E },
    { PhpHwSmbusBoardMaker, L"MSI", L"H270", PhpHwSmbusRefuse1E },
    { PhpHwSmbusBoardMaker, L"MSI", L"B250", PhpHwSmbusRefuse1E },
    { PhpHwSmbusBoardMaker, L"Micro-Star", L"X370", PhpHwSmbusRefuse21Only },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"A1S", PhpHwSmbusRefuse2E48 },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"B1S", PhpHwSmbusRefuse2E48 },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X10SE", PhpHwSmbusRefuse2E48 },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X10SL", PhpHwSmbusRefuse2E48 },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X10SR", PhpHwSmbusRefuse2E48 },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X8DT3", PhpHwSmbusRefuse2E2F },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X8DTE", PhpHwSmbusRefuse2E2F },
    { PhpHwSmbusBoardMaker, L"Supermicro", L"X8DTG", PhpHwSmbusRefuse2E2F },
    { PhpHwSmbusComputerName, L"HP Z800", NULL, PhpHwSmbusRefuse2E2F },
    { PhpHwSmbusComputerName, L"HUAWEI", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusComputerName, L"TIMI RedmiBook 16", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusComputerName, L"LENOVO 81CG", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusComputerName, L"HP ENVY Laptop 13-aq1xxx", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusComputerName, L"Razer Blade Stealth 13", NULL, PhpHwSmbusRefuseAll },
    { PhpHwSmbusBoardMaker, L"Gigabyte", L"Z490", PhpHwSmbusRefuse74 },
    { PhpHwSmbusBoardMaker, L"Gigabyte", L"B460", PhpHwSmbusRefuse74 },
    { PhpHwSmbusBoardMaker, L"Gigabyte", L"H470", PhpHwSmbusRefuse74 },
    { PhpHwSmbusBoardMaker, L"Gigabyte", L"H410", PhpHwSmbusRefuse74 },
    { PhpHwSmbusBoardMaker, L"EKF Elektronik", L"SC5", PhpHwSmbusRefuse61 },
    { PhpHwSmbusBoardMaker, L"BIOSTAR", L"Z590", PhpHwSmbusRefuse36 },
    { PhpHwSmbusBoardMaker, L"ASUS", L"P5E", PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardMaker, L"ASUS", L"Rampage Formula", PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardMaker, L"ASUS", L"P4C800", PhpHwSmbusRefuse4C },
    { PhpHwSmbusBoardMaker, L"Colorful", L"BATTLE-AX B850M-PLUS", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"CVN B850", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"CVN X870", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"iGame X870", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"CVN Z790D5", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"iGame Z790D5 VULCAN", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"iGame Z790D5 Neptune", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"iGame Z890", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"Colorful", L"iGame B860M ULTRA", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"BATTLE-AX B850M-PLUS", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"CVN B850", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"CVN X870", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"iGame X870", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"CVN Z790D5", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"iGame Z790D5 VULCAN", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"iGame Z790D5 Neptune", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"iGame Z890", PhpHwSmbusRefuse2E },
    { PhpHwSmbusBoardMaker, L"COLORFUL", L"iGame B860M ULTRA", PhpHwSmbusRefuse2E },
};

static BOOLEAN PhpHwSmbusTextHas(
    _In_opt_ PPH_STRING Text,
    _In_ PCWSTR SubString
    )
{
    return Text && PhFindStringInStringRefZ(&Text->sr, SubString, FALSE) != SIZE_MAX;
}

/**
 * Finds the SMBus refusal of this machine from its SMBIOS board and system strings.
 *
 * \return The refusal, or ULONG_MAX when no row matches.
 */
ULONG PhpHwSmbusBoardRefusal(
    VOID
    )
{
    static CONST PH_STRINGREF space = PH_STRINGREF_INIT(L" ");
    PPH_STRING boardMaker = NULL;
    PPH_STRING boardProduct = NULL;
    PPH_STRING systemMaker = NULL;
    PPH_STRING systemProduct = NULL;
    PPH_STRING systemFamily = NULL;
    PPH_STRING boardName = NULL;
    PPH_STRING computerName = NULL;
    ULONG refusal = ULONG_MAX;

    if (PhpHwQueryBaseboard(&boardMaker, &boardProduct))
        boardName = PhConcatStringRef3(&boardMaker->sr, &space, &boardProduct->sr);

    if (PhpHwQuerySystem(&systemMaker, &systemProduct, &systemFamily))
    {
        if (systemProduct)
            computerName = PhConcatStringRef3(&systemMaker->sr, &space, &systemProduct->sr);
        else
            computerName = PhReferenceObject(systemMaker);
    }

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSmbusRefusalRows); i++)
    {
        BOOLEAN match;

        switch (PhpHwSmbusRefusalRows[i].Text)
        {
        case PhpHwSmbusBoardName:
            match = PhpHwSmbusTextHas(boardName, PhpHwSmbusRefusalRows[i].First) &&
                (!PhpHwSmbusRefusalRows[i].Second || PhpHwSmbusTextHas(boardName, PhpHwSmbusRefusalRows[i].Second));
            break;
        case PhpHwSmbusComputerName:
            match = PhpHwSmbusTextHas(computerName, PhpHwSmbusRefusalRows[i].First);
            break;
        default:
            match = PhpHwSmbusTextHas(boardMaker, PhpHwSmbusRefusalRows[i].First) &&
                PhpHwSmbusTextHas(boardProduct, PhpHwSmbusRefusalRows[i].Second);
            break;
        }

        if (match)
            refusal = PhpHwSmbusRefusalRows[i].Refusal;
    }

    PhClearReference(&boardMaker);
    PhClearReference(&boardProduct);
    PhClearReference(&systemMaker);
    PhClearReference(&systemProduct);
    PhClearReference(&systemFamily);
    PhClearReference(&boardName);
    PhClearReference(&computerName);

    return refusal;
}

/**
 * Whether a refusal from PhpHwSmbusBoardRefusal() covers an address.
 *
 * \param Refusal The refusal, or ULONG_MAX for none.
 * \param Address The 7-bit address.
 * \return TRUE when the address must not be asked.
 */
BOOLEAN PhpHwSmbusAddressRefused(
    _In_ ULONG Refusal,
    _In_ UCHAR Address
    )
{
    if (Refusal >= PhpHwSmbusRefuseMaximum)
        return FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSmbusRefusedRanges[0]) && PhpHwSmbusRefusedRanges[Refusal][i][1]; i++)
    {
        if (Address >= PhpHwSmbusRefusedRanges[Refusal][i][0] && Address <= PhpHwSmbusRefusedRanges[Refusal][i][1])
            return TRUE;
    }

    return FALSE;
}

static PHP_HW_SMBUS_RESULT PhpHwSmbusClassify(
    _In_ NTSTATUS Status
    )
{
    if (NT_SUCCESS(Status))
        return PhpHwSmbusOk;

    switch (Status)
    {
    case STATUS_NO_SUCH_DEVICE:
        return PhpHwSmbusAbsent;
    case STATUS_RETRY:
    case STATUS_CANCELLED:
    case STATUS_INSUFFICIENT_RESOURCES:
    case STATUS_NO_MEMORY:
        return PhpHwSmbusBusy;
    case STATUS_DEVICE_NOT_READY:
        return PhpHwSmbusNotReady;
    case STATUS_IO_TIMEOUT:
        return PhpHwSmbusTimeout;
    }

    return PhpHwSmbusRefused;
}

static VOID PhpHwSmbusItem(
    _In_ ULONG Index,
    _In_ UCHAR Address,
    _In_ UCHAR Command,
    _In_ UCHAR Protocol
    )
{
    PhpHwSmbusItems[Index].Address = Address;
    PhpHwSmbusItems[Index].Command = Command;
    PhpHwSmbusItems[Index].Protocol = Protocol;
    PhpHwSmbusItems[Index].Page = 0;
}

/**
 * The number of groups of module sockets on the host identified last: one without a bus switch.
 */
static ULONG PhpHwSmbusGroupCount(
    VOID
    )
{
    if (!PhpHwSmbusIdentity.Groups)
        return 1;

    return min(PhpHwSmbusIdentity.Groups, PHP_HW_DIMM_GROUP_MAX);
}

/**
 * Reads the first Count items on a host; a call that fails gives its status to every item.
 *
 * \param Locator The host.
 * \param Group The group index; the bus switch's group Group + 1 on a host with groups.
 * \param Count The number of items.
 * \return The call's status.
 */
static NTSTATUS PhpHwSmbusSend(
    _In_ ULONG Locator,
    _In_ ULONG Group,
    _In_ ULONG Count
    )
{
    ULONG port = 0;
    NTSTATUS status;

    if (PhpHwSmbusIdentity.Groups)
        port = KPH_HW_SMBUS_PORT_GROUP(0, Group + 1);

    status = KphHwSmbusRead(Locator, port, PhpHwSmbusItems, Count, PhpHwSmbusValues);

    for (ULONG i = 0; !NT_SUCCESS(status) && i < Count; i++)
    {
        PhpHwSmbusValues[i].Status = status;
        PhpHwSmbusValues[i].Value = 0;
    }

    return status;
}

static BOOLEAN PhpHwDimmCelsiusValid(
    _In_ FLOAT Celsius
    )
{
    return Celsius >= PHP_HW_DIMM_MIN_CELSIUS && Celsius <= PHP_HW_DIMM_MAX_CELSIUS;
}

// An SPD5118 temperature word is a reading unless a reserved bit (15:13) is set.
static BOOLEAN PhpHwDimmSpd5118Valid(
    _In_ USHORT Value
    )
{
    return !(Value & 0xE000);
}

// TS0 at 10h + slot, TS1 at 30h + slot.
static UCHAR PhpHwDimmSensorAddress(
    _In_range_(0, PHP_HW_DIMM_COUNT - 1) ULONG Slot,
    _In_range_(0, PHP_HW_DIMM_SENSORS - 1) ULONG Sensor
    )
{
    return (UCHAR)((Sensor ? 0x30 : 0x10) + Slot);
}

static UCHAR PhpHwDimmAddress(
    _In_ PHP_HW_DIMM_TYPE Type,
    _In_range_(0, PHP_HW_DIMM_COUNT - 1) ULONG Slot
    )
{
    return (UCHAR)((Type == PhpHwDimmTsod ? PHP_HW_TSOD_ADDRESS : PHP_HW_SPD_ADDRESS) + Slot);
}

/**
 * Applies the status of one probe item; a timed-out address is recorded in *TimedOut.
 */
static BOOLEAN PhpHwSmbusProbeItem(
    _In_ ULONG Index,
    _In_range_(0, PHP_HW_DIMM_COUNT - 1) ULONG Slot,
    _Inout_ PUCHAR TimedOut,
    _Inout_ PPHP_HW_DIMM_PROBE_STATE State
    )
{
    switch (PhpHwSmbusClassify(PhpHwSmbusValues[Index].Status))
    {
    case PhpHwSmbusOk:
        return TRUE;
    case PhpHwSmbusBusy:
        State->Contended = TRUE;
        break;
    case PhpHwSmbusNotReady:
        State->NotReady = TRUE;
        break;
    case PhpHwSmbusTimeout:
        *TimedOut |= (UCHAR)(1 << Slot);
        State->Busy = TRUE;
        break;
    }

    return FALSE;
}

static BOOLEAN PhpHwDimmProbeStopped(
    _In_ PCPHP_HW_DIMM_PROBE_STATE State
    )
{
    return State->Busy || State->Contended || State->NotReady;
}

static PHP_HW_DIMM_PROBE PhpHwDimmProbeOutcome(
    _In_ PCPHP_HW_DIMM_PROBE_STATE State
    )
{
    if (State->NotReady)
        return PhpHwDimmProbeNotReady;
    if (State->Busy)
        return PhpHwDimmProbeRetry;

    return PhpHwDimmProbeContended;
}

static UCHAR PhpHwPmicRegister(
    _In_reads_(PH_HW_PMIC_REPORT_REGISTERS) PCUCHAR Registers,
    _In_ UCHAR Command
    )
{
    for (ULONG i = 0; i < PH_HW_PMIC_REPORT_REGISTERS; i++)
    {
        if (PhHwPmicCommands[i] == Command)
            return Registers[i];
    }

    return 0;
}

/**
 * Decodes a PMIC's set points into the module's voltages; 0 for a set point on the other range.
 */
static VOID PhpHwPmicSetPoints(
    _In_reads_(PH_HW_PMIC_REPORT_REGISTERS) PCUCHAR Registers,
    _In_ BOOLEAN HighVoltage,
    _Inout_ PPHP_HW_DIMM Dimm
    )
{
    static CONST FLOAT bases[PH_HW_PMIC_RAILS] = { 0.8f, 0.8f, 1.5f }; // VDD, VDDQ, VPP
    static CONST UCHAR setPoints[PH_HW_PMIC_RAILS] = { 0x21, 0x25, 0x27 }; // SWA, SWB, SWC

    for (ULONG rail = 0; rail < PH_HW_PMIC_RAILS; rail++)
    {
        UCHAR vid = PhpHwPmicRegister(Registers, setPoints[rail]);

        if (!PhHwPmicDefaultRange(Registers, setPoints[rail]))
        {
            Dimm->Voltages[rail] = 0.0f;
            continue;
        }

        // JEDEC set point: [7:1] in 5 mV steps above the rail base; VPP has no high-voltage mode.
        if (HighVoltage && rail != PHP_HW_PMIC_RAIL_VPP)
            Dimm->Voltages[rail] = bases[rail] + (FLOAT)vid * 0.005f;
        else
            Dimm->Voltages[rail] = bases[rail] + (FLOAT)((vid >> 1) & 0x7F) * 0.005f;
    }
}

/**
 * Reads the DDR5 PMIC registers of the slots whose SPD5118 hub answered, and their set points, in one call. A PMIC
 * that times out, is not ready or refuses has no set points or telemetry for the session.
 *
 * \return FALSE when another agent held the bus; the probe is made again.
 */
static BOOLEAN PhpHwProbePmics(
    _In_ ULONG Locator,
    _In_ ULONG Group
    )
{
    PPHP_HW_DIMM dimms = &PhpHwDimms[Group * PHP_HW_DIMM_COUNT];
    ULONG slots[PHP_HW_DIMM_COUNT];
    ULONG count = 0;
    BOOLEAN contended = FALSE;

    for (ULONG slot = 0; slot < PHP_HW_DIMM_COUNT; slot++)
    {
        dimms[slot].Pmic = FALSE;

        if (dimms[slot].Type != PhpHwDimmSpd5118 || (PhpHwSmbusTimedOutPmic[Group] & (1 << slot)))
            continue;
        if (PhpHwSmbusAddressRefused(PhpHwSmbusRefusal, (UCHAR)(PHP_HW_PMIC_ADDRESS + slot)))
            continue;

        for (ULONG j = 0; j < PH_HW_PMIC_REPORT_REGISTERS; j++)
            PhpHwSmbusItem(count * PHP_HW_PMIC_PROBE_ITEMS + j, (UCHAR)(PHP_HW_PMIC_ADDRESS + slot), PhHwPmicCommands[j], PHP_HW_SMBUS_BYTE);

        PhpHwSmbusItem(count * PHP_HW_PMIC_PROBE_ITEMS + PH_HW_PMIC_REPORT_REGISTERS, (UCHAR)(PHP_HW_PMIC_ADDRESS + slot), 0x30, PHP_HW_SMBUS_BYTE);
        slots[count++] = slot;
    }

    if (!count)
        return TRUE;

    PhpHwSmbusSend(Locator, Group, count * PHP_HW_PMIC_PROBE_ITEMS);

    for (ULONG i = 0; i < count; i++)
    {
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[i * PHP_HW_PMIC_PROBE_ITEMS];
        PPHP_HW_DIMM dimm = &dimms[slots[i]];
        ULONG index = Group * PHP_HW_DIMM_COUNT + slots[i];
        UCHAR registers[PH_HW_PMIC_REPORT_REGISTERS];
        NTSTATUS status = STATUS_SUCCESS;
        BOOLEAN timedOut = FALSE;
        BOOLEAN busy = FALSE;
        BOOLEAN highVoltage;

        for (ULONG j = 0; j < PH_HW_PMIC_REPORT_REGISTERS; j++)
        {
            switch (PhpHwSmbusClassify(value[j].Status))
            {
            case PhpHwSmbusBusy:
                busy = TRUE;
                break;
            case PhpHwSmbusTimeout:
                timedOut = TRUE;
                break;
            }

            if (NT_SUCCESS(status) && !NT_SUCCESS(value[j].Status))
                status = value[j].Status;

            registers[j] = (UCHAR)value[j].Value;
        }

        if (timedOut)
        {
            // A PMIC that hangs the bus is never asked again this session.
            PhpHwSmbusTimedOutPmic[Group] |= (UCHAR)(1 << slots[i]);
            status = STATUS_IO_TIMEOUT;
        }
        else if (busy)
        {
            // Contention does not use up the set points.
            contended = TRUE;
            continue;
        }

        memcpy(PhpHwPmicReportRegisters[index], registers, sizeof(registers));
        PhpHwPmicReportMask |= 1UL << index;
        PhpHwPmicReportStatus[index] = status;

        if (!NT_SUCCESS(status))
        {
            PhTraceInfo("Hardware sensors: PMIC 0x%02X: 0x%lx", PHP_HW_PMIC_ADDRESS + slots[i], status);
            continue;
        }

        // An ADC select that moved between its two reads does not pair with the value read between them.
        if (!NT_SUCCESS(value[PH_HW_PMIC_REPORT_REGISTERS].Status) ||
            (UCHAR)value[PH_HW_PMIC_REPORT_REGISTERS].Value != PhpHwPmicRegister(registers, 0x30))
        {
            for (ULONG j = 0; j < PH_HW_PMIC_REPORT_REGISTERS; j++)
            {
                if (PhHwPmicCommands[j] == 0x30)
                    registers[j] &= 0x7F;
            }
        }

        highVoltage = PhHwPmicHighVoltage(registers);
        PhpHwPmicSetPoints(registers, highVoltage, dimm);
        dimm->Pmic = TRUE;
    }

    return !contended;
}

/**
 * Finds the temperature sensors beside the SPD5118 hubs, in one call: each
 * slot's hub page entry, then byte 0 of each sensor, which reads 51h. A sensor
 * that times out is never asked again this session.
 *
 * \return FALSE when another agent held the bus; the probe is made again.
 */
static BOOLEAN PhpHwProbeDimmTemperatureSensors(
    _In_ ULONG Locator,
    _In_ ULONG Group
    )
{
    PPHP_HW_DIMM dimms = &PhpHwDimms[Group * PHP_HW_DIMM_COUNT];
    ULONG slots[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG sensors[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG positions[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG pages[PHP_HW_DIMM_COUNT];
    ULONG pageCount = 0;
    ULONG count = 0;
    ULONG items = 0;
    BOOLEAN contended = FALSE;

    for (ULONG slot = 0; slot < PHP_HW_DIMM_COUNT; slot++)
    {
        BOOLEAN paged = FALSE;

        for (ULONG sensor = 0; sensor < PHP_HW_DIMM_SENSORS; sensor++)
        {
            UCHAR address = PhpHwDimmSensorAddress(slot, sensor);

            dimms[slot].Sensors[sensor] = FALSE;

            if (dimms[slot].Type != PhpHwDimmSpd5118)
                continue;
            if (PhpHwSmbusTimedOutSensor[Group] & (1 << (slot * PHP_HW_DIMM_SENSORS + sensor)))
                continue;
            if (PhpHwSmbusAddressRefused(PhpHwSmbusRefusal, address))
                continue;

            // The hub page entry first, so the gate reads a moved hub's type.
            if (!paged)
            {
                pages[pageCount++] = items;
                PhpHwSmbusItem(items++, (UCHAR)(PHP_HW_SPD_ADDRESS + slot), 0x0B, PHP_HW_SMBUS_HUB_PAGE);
                paged = TRUE;
            }

            positions[count] = items;
            slots[count] = slot;
            sensors[count++] = sensor;
            PhpHwSmbusItem(items++, address, 0x00, PHP_HW_SMBUS_BYTE);
        }
    }

    if (!count)
        return TRUE;

    PhpHwSmbusSend(Locator, Group, items);

    for (ULONG i = 0; i < pageCount; i++)
    {
        if (PhpHwSmbusClassify(PhpHwSmbusValues[pages[i]].Status) == PhpHwSmbusBusy)
            contended = TRUE;
    }

    for (ULONG i = 0; i < count; i++)
    {
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[positions[i]];

        switch (PhpHwSmbusClassify(value->Status))
        {
        case PhpHwSmbusOk:
            dimms[slots[i]].Sensors[sensors[i]] = (UCHAR)value->Value == 0x51;
            break;
        case PhpHwSmbusBusy:
            contended = TRUE;
            break;
        case PhpHwSmbusTimeout:
            PhpHwSmbusTimedOutSensor[Group] |= (USHORT)(1 << (slots[i] * PHP_HW_DIMM_SENSORS + sensors[i]));
            break;
        }
    }

    return !contended;
}

/**
 * Finds the modules' thermal sensors on a host and records what was read of each SPD for the report.
 *
 * \param Locator The host.
 * \param Group The group index.
 * \param Reports Receives what was read of each SPD of the group.
 * \return The outcome.
 */
static PHP_HW_DIMM_PROBE PhpHwProbeDimmSensorsOnHost(
    _In_ ULONG Locator,
    _In_ ULONG Group,
    _Inout_updates_(PHP_HW_DIMM_COUNT) PPHP_HW_SPD_REPORT Reports
    )
{
    static CONST UCHAR tsodCommands[5] = { 0x00, 0x01, 0x06, 0x07, 0x05 }; // CAP, CONFIG, MANID, DEVID, TEMP
    static CONST UCHAR nvmBytes[PHP_HW_SPD_NVM_BYTES] = { 2, 3, 20, 21, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39 };
    PPHP_HW_DIMM dimms = &PhpHwDimms[Group * PHP_HW_DIMM_COUNT];
    ULONG slots[PHP_HW_DIMM_COUNT];
    BOOLEAN present[PHP_HW_DIMM_COUNT] = { 0 };
    BOOLEAN ddr5[PHP_HW_DIMM_COUNT] = { 0 };
    BOOLEAN noTsod[PHP_HW_DIMM_COUNT] = { 0 };
    USHORT identity[PHP_HW_DIMM_COUNT] = { 0 };
    PHP_HW_DIMM_PROBE_STATE state = { 0 };
    BOOLEAN spdAnswered = FALSE;
    BOOLEAN found = FALSE;
    ULONG count;

    for (ULONG i = 0; i < PHP_HW_DIMM_COUNT; i++)
    {
        dimms[i].Type = PhpHwDimmNone;
        dimms[i].Pmic = FALSE;
        dimms[i].Sensors[0] = FALSE;
        dimms[i].Sensors[1] = FALSE;
    }

    // An SPD5118 hub reads 51h, 18h from MR0:MR1; a DDR3/DDR4 EEPROM answers with SPD bytes 0 and 1.
    count = 0;

    for (ULONG i = 0; i < PHP_HW_DIMM_COUNT; i++)
    {
        if (PhpHwSmbusTimedOutSpd[Group] & (1 << i))
            continue;
        if (PhpHwSmbusAddressRefused(PhpHwSmbusRefusal, (UCHAR)(PHP_HW_SPD_ADDRESS + i)))
            continue;

        PhpHwSmbusItem(count, (UCHAR)(PHP_HW_SPD_ADDRESS + i), 0x00, PHP_HW_SMBUS_WORD);
        slots[count++] = i;
    }

    if (count)
        PhpHwSmbusSend(Locator, Group, count);

    for (ULONG i = 0; i < count; i++)
    {
        if (PhpHwSmbusProbeItem(i, slots[i], &PhpHwSmbusTimedOutSpd[Group], &state))
        {
            present[slots[i]] = TRUE;
            identity[slots[i]] = (USHORT)PhpHwSmbusValues[i].Value;
            ddr5[slots[i]] = PhpHwSmbusValues[i].Value == 0x1851;
            spdAnswered = TRUE;
        }
        else if (PhpHwSmbusClassify(PhpHwSmbusValues[i].Status) == PhpHwSmbusAbsent)
        {
            spdAnswered = TRUE;
        }
    }

    if (PhpHwDimmProbeStopped(&state))
        return PhpHwDimmProbeOutcome(&state);

    // A zero identity is an SPD5118 hub left on a non-zero NVM page when MR3:MR4 is zero too (MR11[2:0] the page):
    // the page entry moves it to page 0; one it cannot move, and a TSOD, are not read. A DDR4 SPD says in byte 14
    // bit 7 whether it has a thermal sensor; the byte is trusted only when byte 2 says DDR4, as the bus may be on
    // page 1.
    count = 0;

    for (ULONG i = 0; i < PHP_HW_DIMM_COUNT; i++)
    {
        UCHAR address = (UCHAR)(PHP_HW_SPD_ADDRESS + i);

        if (!present[i] || ddr5[i])
            continue;

        if (!identity[i])
        {
            PhpHwSmbusItem(count * 2 + 0, address, 0x03, PHP_HW_SMBUS_WORD);
            PhpHwSmbusItem(count * 2 + 1, address, 0x0B, PHP_HW_SMBUS_HUB_PAGE);
        }
        else
        {
            PhpHwSmbusItem(count * 2 + 0, address, 0x02, PHP_HW_SMBUS_BYTE);
            PhpHwSmbusItem(count * 2 + 1, address, 0x0E, PHP_HW_SMBUS_BYTE);
        }

        slots[count++] = i;
    }

    if (count)
    {
        PhpHwSmbusSend(Locator, Group, count * 2);

        for (ULONG i = 0; i < count; i++)
        {
            PPHP_HW_SPD_REPORT report = &Reports[slots[i]];
            BOOLEAN valid = PhpHwSmbusProbeItem(i * 2, slots[i], &PhpHwSmbusTimedOutSpd[Group], &state);
            ULONG first = PhpHwSmbusValues[i * 2].Value;
            ULONG second = PhpHwSmbusValues[i * 2 + 1].Value;

            if (!PhpHwSmbusProbeItem(i * 2 + 1, slots[i], &PhpHwSmbusTimedOutSpd[Group], &state) || !valid)
                continue;

            if (!identity[slots[i]])
            {
                report->HubRead = TRUE;
                report->Mr11 = (UCHAR)(second >> 8);

                if (second & 0x10000)
                {
                    ddr5[slots[i]] = TRUE;
                    report->Locked = FALSE;
                }
                else
                {
                    report->Locked = !first && (second & 0x07);
                }

                noTsod[slots[i]] = report->Locked;
            }
            else
            {
                report->Ddr4Read = TRUE;
                report->DramType = (UCHAR)first;
                report->Ddr4Thermal = (UCHAR)second;
                noTsod[slots[i]] = (report->DramType == 0x0C || report->DramType == 0x0E) && !(report->Ddr4Thermal & 0x80);
            }
        }

        if (PhpHwDimmProbeStopped(&state))
            return PhpHwDimmProbeOutcome(&state);
    }

    // DDR5: MR5 bit 1 is the thermal sensor capability, MR26 bit 0 disables the sensor, MR49:MR50 is the temperature;
    // MR11 is the NVM page and addressing mode, MR18 bit 5 I3C mode.
    count = 0;

    for (ULONG i = 0; i < PHP_HW_DIMM_COUNT; i++)
    {
        UCHAR address = (UCHAR)(PHP_HW_SPD_ADDRESS + i);

        if (!ddr5[i])
            continue;

        PhpHwSmbusItem(count * 5 + 0, address, 0x05, PHP_HW_SMBUS_BYTE);
        PhpHwSmbusItem(count * 5 + 1, address, 0x1A, PHP_HW_SMBUS_BYTE);
        PhpHwSmbusItem(count * 5 + 2, address, 0x31, PHP_HW_SMBUS_WORD);
        PhpHwSmbusItem(count * 5 + 3, address, 0x0B, PHP_HW_SMBUS_HUB_PAGE);
        PhpHwSmbusItem(count * 5 + 4, address, 0x12, PHP_HW_SMBUS_BYTE);
        slots[count++] = i;
    }

    if (count)
    {
        ULONG nvmCount = 0;
        ULONG nvmSlots[PHP_HW_DIMM_COUNT];

        PhpHwSmbusSend(Locator, Group, count * 5);

        for (ULONG i = 0; i < count; i++)
        {
            PKPH_HW_VALUE32 value = &PhpHwSmbusValues[i * 5];
            PPHP_HW_SPD_REPORT report = &Reports[slots[i]];
            BOOLEAN valid = TRUE;

            for (ULONG j = 0; j < 5; j++)
            {
                if (!PhpHwSmbusProbeItem(i * 5 + j, slots[i], &PhpHwSmbusTimedOutSpd[Group], &state))
                    valid = FALSE;
            }

            if (!valid)
                continue;

            report->HubRead = TRUE;
            report->Mr18Read = TRUE;
            report->Mr11 = (UCHAR)value[3].Value;
            report->Mr18 = (UCHAR)value[4].Value;

            if (
                (value[0].Value & 0x02) &&
                !(value[1].Value & 0x01) &&
                PhpHwDimmSpd5118Valid((USHORT)value[2].Value)
                )
            {
                dimms[slots[i]].Type = PhpHwDimmSpd5118;
                found = TRUE;
            }

            // NVM page 0 is SPD bytes 0-127 at commands 80h-FFh, only with one-byte addressing (MR11[3] clear).
            if (!(report->Mr11 & 0x0F) && !(report->Mr18 & 0x20))
                nvmSlots[nvmCount++] = slots[i];
        }

        if (PhpHwDimmProbeStopped(&state))
            return PhpHwDimmProbeOutcome(&state);

        for (ULONG i = 0; i < nvmCount; i++)
        {
            for (ULONG j = 0; j < PHP_HW_SPD_NVM_BYTES; j++)
                PhpHwSmbusItem(i * PHP_HW_SPD_NVM_BYTES + j, (UCHAR)(PHP_HW_SPD_ADDRESS + nvmSlots[i]), (UCHAR)(0x80 + nvmBytes[j]), PHP_HW_SMBUS_BYTE);
        }

        if (nvmCount)
        {
            PhpHwSmbusSend(Locator, Group, nvmCount * PHP_HW_SPD_NVM_BYTES);

            for (ULONG i = 0; i < nvmCount; i++)
            {
                PPHP_HW_SPD_REPORT report = &Reports[nvmSlots[i]];
                BOOLEAN valid = TRUE;

                for (ULONG j = 0; j < PHP_HW_SPD_NVM_BYTES; j++)
                {
                    if (!PhpHwSmbusProbeItem(i * PHP_HW_SPD_NVM_BYTES + j, nvmSlots[i], &PhpHwSmbusTimedOutSpd[Group], &state))
                        valid = FALSE;

                    report->Nvm[j] = (UCHAR)PhpHwSmbusValues[i * PHP_HW_SPD_NVM_BYTES + j].Value;
                }

                report->NvmRead = valid;
            }

            if (PhpHwDimmProbeStopped(&state))
                return PhpHwDimmProbeOutcome(&state);
        }

        if (found && !PhpHwProbePmics(Locator, Group))
        {
            state.Contended = TRUE;
            return PhpHwDimmProbeOutcome(&state);
        }

        if (found && !PhpHwProbeDimmTemperatureSensors(Locator, Group))
        {
            state.Contended = TRUE;
            return PhpHwDimmProbeOutcome(&state);
        }
    }

    // DDR3/DDR4: a JC-42.4 sensor at 18h + slot; CAP [15:8] and CONFIG [15:11] are reserved zero.
    // Without an SPD answer every slot is tried.
    count = 0;

    for (ULONG i = 0; i < PHP_HW_DIMM_COUNT; i++)
    {
        if (ddr5[i] || noTsod[i] || (spdAnswered && !present[i]) || (PhpHwSmbusTimedOutTsod[Group] & (1 << i)))
            continue;
        if (PhpHwSmbusAddressRefused(PhpHwSmbusRefusal, (UCHAR)(PHP_HW_TSOD_ADDRESS + i)))
            continue;

        for (ULONG j = 0; j < RTL_NUMBER_OF(tsodCommands); j++)
            PhpHwSmbusItem(count * 5 + j, (UCHAR)(PHP_HW_TSOD_ADDRESS + i), tsodCommands[j], PHP_HW_SMBUS_WORD);

        slots[count++] = i;
    }

    if (count)
    {
        PhpHwSmbusSend(Locator, Group, count * 5);

        for (ULONG i = 0; i < count; i++)
        {
            PKPH_HW_VALUE32 value = &PhpHwSmbusValues[i * 5];
            BOOLEAN valid = TRUE;
            USHORT manufacturer;

            for (ULONG j = 0; j < 5; j++)
            {
                if (!PhpHwSmbusProbeItem(i * 5 + j, slots[i], &PhpHwSmbusTimedOutTsod[Group], &state))
                    valid = FALSE;
            }

            manufacturer = _byteswap_ushort((USHORT)value[2].Value);

            if (
                valid &&
                !(_byteswap_ushort((USHORT)value[0].Value) & 0xFF00) &&
                !(_byteswap_ushort((USHORT)value[1].Value) & 0xF800) &&
                manufacturer != 0 && manufacturer != 0xFFFF &&
                PhpHwDimmCelsiusValid(PhHwTsodToCelsius((USHORT)value[4].Value))
                )
            {
                dimms[slots[i]].Type = PhpHwDimmTsod;
                found = TRUE;
            }
        }

        if (PhpHwDimmProbeStopped(&state))
            return PhpHwDimmProbeOutcome(&state);
    }

    return found ? PhpHwDimmProbeFound : PhpHwDimmProbeNone;
}

/**
 * Lists the found modules as named sensors. SMBIOS locators label them only when the populated memory device count
 * matches the sensor count.
 */
static VOID PhpHwSmbusNameDimms(
    VOID
    )
{
    PHP_HW_MEMORY_DEVICES devices;
    ULONG dimmCount = 0;
    ULONG index = 0;

    for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
    {
        if (PhpHwDimms[i].Type != PhpHwDimmNone)
            dimmCount++;
    }

    // The populated memory devices are taken in the 50h + slot order (A1, A2, B1, B2).
    PhpHwQueryMemoryDevices(&devices);

    // Boards that repeat the device locator per channel ("DIMM 1") are told apart by the bank locator.
    for (ULONG i = 0; i < PHP_HW_MEMORY_DEVICE_MAX; i++)
    {
        for (ULONG j = i + 1; j < PHP_HW_MEMORY_DEVICE_MAX && devices.Locators[i]; j++)
        {
            if (!devices.Locators[j] || !PhEqualString(devices.Locators[i], devices.Locators[j], TRUE))
                continue;

            for (ULONG k = 0; k < PHP_HW_MEMORY_DEVICE_MAX; k++)
            {
                if (devices.Locators[k] && devices.Banks[k] && devices.Banks[k]->Length)
                    PhMoveReference(&devices.Locators[k], PhFormatString(L"%s %s", devices.Banks[k]->Buffer, devices.Locators[k]->Buffer));
            }

            i = PHP_HW_MEMORY_DEVICE_MAX;
            break;
        }
    }

    for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
    {
        static CONST PCWSTR rails[PH_HW_PMIC_RAILS] = { L"VDD", L"VDDQ", L"VPP" };
        PPHP_HW_DIMM dimm = &PhpHwDimms[i];
        PPH_STRING slot;
        PPH_STRING name;

        dimm->Disabled = FALSE;
        dimm->Failures = 0;
        dimm->PmicDisabled = FALSE;
        dimm->PmicFailures = 0;
        PhHwBackoffReset(&dimm->Retry);
        PhHwBackoffReset(&dimm->PmicRetry);
        dimm->Index = ULONG_MAX;

        for (ULONG j = 0; j < PH_HW_PMIC_RAILS; j++)
            dimm->VoltageIndex[j] = ULONG_MAX;
        for (ULONG j = 0; j < PH_HW_PMIC_SENSORS; j++)
            dimm->PmicIndex[j] = ULONG_MAX;
        for (ULONG j = 0; j < PHP_HW_DIMM_SENSORS; j++)
            dimm->SensorIndex[j] = ULONG_MAX;

        if (dimm->Type == PhpHwDimmNone)
            continue;

        // The memory devices' order against the groups is not known.
        if (!PhpHwSmbusIdentity.Groups && devices.Count == dimmCount && index < PHP_HW_MEMORY_DEVICE_MAX &&
            devices.Locators[index] && devices.Locators[index]->Length)
            slot = PhReferenceObject(devices.Locators[index]);
        else
            slot = PhFormatString(L"DIMM %lu", i);

        index++;

        name = PhFormatString(L"%s (0x%02X)", slot->Buffer, PhpHwDimmAddress(dimm->Type, i % PHP_HW_DIMM_COUNT));
        dimm->Index = PhpHwAddNamedSensor(PhHwNamedSensorDimmTemperature, 0, i, name->Buffer);
        PhDereferenceObject(name);

        for (ULONG j = 0; j < PHP_HW_DIMM_SENSORS; j++)
        {
            ULONG id = PHP_HW_DIMM_MAX + i * PHP_HW_DIMM_SENSORS + j;

            if (!dimm->Sensors[j])
                continue;

            name = PhFormatString(L"%s TS%lu (0x%02X)", slot->Buffer, j, PhpHwDimmSensorAddress(i % PHP_HW_DIMM_COUNT, j));
            dimm->SensorIndex[j] = PhpHwAddNamedSensor(PhHwNamedSensorDimmTemperature, 0, id, name->Buffer);
            PhDereferenceObject(name);
        }

        for (ULONG rail = 0; dimm->Pmic && rail < PH_HW_PMIC_RAILS; rail++)
        {
            if (dimm->Voltages[rail] == 0.0f)
                continue;

            name = PhFormatString(L"%s %s", slot->Buffer, rails[rail]);
            dimm->VoltageIndex[rail] = PhpHwAddNamedSensor(PhHwNamedSensorDimmVoltage, 0, i * PH_HW_PMIC_RAILS + rail, name->Buffer);
            PhpHwSetNamedSensor(dimm->VoltageIndex[rail], TRUE, dimm->Voltages[rail]);
            PhDereferenceObject(name);
        }

        PhCopyStringZ(slot->Buffer, RTL_NUMBER_OF(dimm->Slot) - 1, dimm->Slot, RTL_NUMBER_OF(dimm->Slot), NULL);
        PhDereferenceObject(slot);
    }

    PhpHwFreeMemoryDevices(&devices);
}

/**
 * Lists a PMIC sensor of a slot on its first reading.
 *
 * \param Dimm The slot.
 * \param Sensor The PH_HW_PMIC_SENSOR_* index.
 */
static VOID PhpHwListPmicSensor(
    _Inout_ PPHP_HW_DIMM Dimm,
    _In_ ULONG Sensor
    )
{
    static CONST PCWSTR rails[PH_HW_PMIC_RAILS] = { L"VDD", L"VDDQ", L"VPP" };
    static CONST PCWSTR flags[] = { L"high temperature", L"under voltage", L"over voltage" };
    ULONG i = (ULONG)(Dimm - PhpHwDimms);
    PH_HW_NAMED_SENSOR_KIND kind;
    ULONG id;
    PPH_STRING name;

    if (Sensor < PH_HW_PMIC_SENSOR_POWER)
    {
        kind = PhHwNamedSensorDimmCurrent;
        id = i * PH_HW_PMIC_RAILS + Sensor;
        name = PhFormatString(L"%s %s", Dimm->Slot, rails[Sensor]);
    }
    else if (Sensor < PH_HW_PMIC_SENSOR_POWER + PH_HW_PMIC_RAILS)
    {
        kind = PhHwNamedSensorDimmPower;
        id = i * (PH_HW_PMIC_RAILS + 1) + Sensor - PH_HW_PMIC_SENSOR_POWER;
        name = PhFormatString(L"%s %s", Dimm->Slot, rails[Sensor - PH_HW_PMIC_SENSOR_POWER]);
    }
    else if (Sensor < PH_HW_PMIC_SENSOR_TEMPERATURE)
    {
        kind = PhHwNamedSensorDimmPower;
        id = i * (PH_HW_PMIC_RAILS + 1) + PH_HW_PMIC_RAILS;
        name = PhFormatString(L"%s total", Dimm->Slot);
    }
    else if (Sensor == PH_HW_PMIC_SENSOR_TEMPERATURE)
    {
        kind = PhHwNamedSensorDimmPmicTemperature;
        id = i;
        name = PhFormatString(L"%s PMIC (coarse)", Dimm->Slot);
    }
    else
    {
        kind = PhHwNamedSensorDimmPmicFlag;
        id = i * RTL_NUMBER_OF(flags) + Sensor - PH_HW_PMIC_SENSOR_HIGH_TEMPERATURE;
        name = PhFormatString(L"%s PMIC %s", Dimm->Slot, flags[Sensor - PH_HW_PMIC_SENSOR_HIGH_TEMPERATURE]);
    }

    Dimm->PmicIndex[Sensor] = PhpHwAddNamedSensor(kind, 0, id, name->Buffer);
    PhDereferenceObject(name);
}

/**
 * Sets the PMIC telemetry of a slot; without values every one has no value. A sensor is listed on its first reading.
 */
static VOID PhpHwSetPmicSensors(
    _Inout_ PPHP_HW_DIMM Dimm,
    _In_reads_opt_(PH_HW_PMIC_SENSORS) PCBOOLEAN Valid,
    _In_reads_opt_(PH_HW_PMIC_SENSORS) PCFLOAT Values
    )
{
    for (ULONG i = 0; Dimm->Pmic && i < PH_HW_PMIC_SENSORS; i++)
    {
        BOOLEAN valid = Valid && Values && Valid[i];
        FLOAT value = 0.0f;

        if (valid && Dimm->PmicIndex[i] == ULONG_MAX)
            PhpHwListPmicSensor(Dimm, i);

        if (Values)
            value = Values[i];

        PhpHwSetNamedSensor(Dimm->PmicIndex[i], valid, value);
    }
}

/**
 * Drops a module: its temperatures, set points and PMIC telemetry have no value.
 */
static VOID PhpHwSmbusDropDimm(
    _In_ PPHP_HW_DIMM Dimm
    )
{
    Dimm->Disabled = TRUE;
    PhpHwSetNamedSensor(Dimm->Index, FALSE, 0.0f);

    for (ULONG j = 0; j < PHP_HW_DIMM_SENSORS; j++)
        PhpHwSetNamedSensor(Dimm->SensorIndex[j], FALSE, 0.0f);

    for (ULONG rail = 0; Dimm->Pmic && rail < PH_HW_PMIC_RAILS; rail++)
        PhpHwSetNamedSensor(Dimm->VoltageIndex[rail], FALSE, 0.0f);

    PhpHwSetPmicSensors(Dimm, NULL, NULL);
}

/**
 * Drops a module that failed: it is read again when its back-off is due.
 */
static VOID PhpHwSmbusGiveUpDimm(
    _In_ PPHP_HW_DIMM Dimm,
    _In_ ULONG Slot,
    _In_ NTSTATUS Status,
    _In_ ULONG64 Now
    )
{
    PhTraceInfo("Hardware sensors: DIMM %lu unavailable: 0x%lx", Slot, Status);
    PhpHwSmbusDropDimm(Dimm);
    PhHwBackoffFail(&Dimm->Retry, Now);
}

/**
 * Ends the SMBus: every module's sensor has no value. The pass then gives the
 * family up, and the hosts are probed again when its back-off is due.
 */
static VOID PhpHwSmbusEnd(
    VOID
    )
{
    for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
    {
        if (PhpHwDimms[i].Type != PhpHwDimmNone)
            PhpHwSmbusDropDimm(&PhpHwDimms[i]);

        PhpHwDimms[i].Disabled = TRUE;
    }

    PhpHwSmbusEnded = TRUE;
}

/**
 * Counts a timed-out or not-ready read; PHP_HW_SMBUS_STRIKE_LIMIT in a row end the SMBus.
 */
static VOID PhpHwSmbusStrike(
    VOID
    )
{
    if (++PhpHwSmbusStrikes >= PHP_HW_SMBUS_STRIKE_LIMIT)
    {
        PhTraceInfo("Hardware sensors: SMBus unavailable after %lu failed reads", (ULONG)PhpHwSmbusStrikes);
        PhpHwSmbusEnd();
    }
}

/**
 * Probes the hosts in order, from where the last probe stopped, until one has modules' thermal sensors.
 *
 * \return The status of the last call, STATUS_RETRY when the probe met contention.
 */
static NTSTATUS PhpHwSmbusProbeHosts(
    VOID
    )
{
    NTSTATUS status = STATUS_NOT_SUPPORTED;

    while (PhpHwSmbusProbeHost < PhpHwSmbusHostCount)
    {
        ULONG locator = PhpHwSmbusHosts[PhpHwSmbusProbeHost];
        PHP_HW_SPD_REPORT reports[PHP_HW_DIMM_MAX];
        PHP_HW_DIMM_PROBE probe = PhpHwDimmProbeNone;

        if (!PhpHwSmbusProbeIdentified)
        {
            status = KphHwSmbusIdentify(locator, &PhpHwSmbusIdentity);

            if (status == STATUS_RETRY)
                return status;

            if (!NT_SUCCESS(status))
            {
                PhpHwSmbusProbeFailed = TRUE;
                PhpHwSmbusProbeHost++;
                continue;
            }

            PhpHwSmbusProbeIdentified = TRUE;
        }

        memset(reports, 0, sizeof(reports));

        // No module of another host's groups stays.
        for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
            PhpHwDimms[i].Type = PhpHwDimmNone;

        for (ULONG group = 0; group < PhpHwSmbusGroupCount(); group++)
        {
            PHP_HW_DIMM_PROBE groupProbe;

            groupProbe = PhpHwProbeDimmSensorsOnHost(locator, group, &reports[group * PHP_HW_DIMM_COUNT]);

            if (groupProbe != PhpHwDimmProbeNone)
                probe = groupProbe;
            if (probe != PhpHwDimmProbeNone && probe != PhpHwDimmProbeFound)
                break;
        }

        // A host without SPD answers keeps what an earlier host showed (a locked hub, say).
        for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
        {
            if (reports[i].Ddr4Read || reports[i].HubRead)
            {
                memcpy(PhpHwSpdReports, reports, sizeof(PhpHwSpdReports));
                PhpHwSpdReportHost = PhpHwSmbusProbeHost;
                break;
            }
        }

        switch (probe)
        {
        case PhpHwDimmProbeRetry:
        case PhpHwDimmProbeContended:
            // Nothing is kept from a partial probe; it is repeated in full. Contention is not a strike.
            for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
                PhpHwDimms[i].Type = PhpHwDimmNone;

            if (probe == PhpHwDimmProbeRetry)
                PhpHwSmbusStrike();

            return probe == PhpHwDimmProbeRetry ? STATUS_IO_TIMEOUT : STATUS_RETRY;
        case PhpHwDimmProbeFound:
            PhpHwSmbusHost = PhpHwSmbusProbeHost;
            PhpHwSmbusProbeHost = ULONG_MAX;
            PhpHwSmbusStrikes = 0;
            PhpHwSmbusNameDimms();
            return STATUS_SUCCESS;
        }

        // A clean answer without sensors, or a host that is not ready: the next host starts afresh.
        if (probe == PhpHwDimmProbeNotReady)
            PhpHwSmbusProbeFailed = TRUE;

        PhpHwSmbusProbeHost++;
        PhpHwSmbusProbeIdentified = FALSE;
        PhpHwSmbusStrikes = 0;
        memset(PhpHwSmbusTimedOutSpd, 0, sizeof(PhpHwSmbusTimedOutSpd));
        memset(PhpHwSmbusTimedOutTsod, 0, sizeof(PhpHwSmbusTimedOutTsod));
        memset(PhpHwSmbusTimedOutPmic, 0, sizeof(PhpHwSmbusTimedOutPmic));
        memset(PhpHwSmbusTimedOutSensor, 0, sizeof(PhpHwSmbusTimedOutSensor));
        status = STATUS_SUCCESS;
    }

    PhpHwSmbusProbeHost = ULONG_MAX;

    // No host has modules: identity when every host answered cleanly.
    if (PhpHwSmbusProbeFailed)
        PhpHwFamilies[PhpHwFamilySmbus].GaveUp = TRUE;

    return status;
}

/**
 * Lists the SMBus hosts and probes them for the modules' thermal sensors. Called once a session.
 *
 * \return STATUS_SUCCESS with modules or a probe to go on with, STATUS_NOT_SUPPORTED without, or the first host's
 * identify status when no host answered.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwSmbusProbe(
    VOID
    )
{
    NTSTATUS status;

    PhpHwSmbusHostCount = PhpHwEnumeratePciFunctions(
        PHP_HW_ANY_VENDOR_ID,
        PHP_HW_ANY_VENDOR_ID,
        0x0C05,
        NULL,
        0,
        FALSE,
        PhpHwSmbusHosts,
        PHP_HW_SMBUS_MAX_HOSTS
        );

    if (!PhpHwSmbusHostCount)
        return STATUS_NOT_SUPPORTED;

    PhpHwSmbusProbeHost = 0;
    PhpHwSmbusProbeFailed = FALSE;
    PhpHwSmbusProbedThisUpdate = TRUE;
    PhpHwSmbusRefusal = PhpHwSmbusBoardRefusal();
    status = PhpHwSmbusProbeHosts();

    if (PhpHwSmbusHost != ULONG_MAX || PhpHwSmbusProbeHost != ULONG_MAX)
        return STATUS_SUCCESS;

    return NT_SUCCESS(status) ? STATUS_NOT_SUPPORTED : status;
}

/**
 * Reads a group's modules' temperature and PMIC telemetry in one call: an SPD5118 hub's page (MR11) and MR49:MR50,
 * its temperature sensors' word 31h, a TSOD's TEMP, a PMIC's SWA, SWB, SWC, power and telemetry modes and
 * temperature.
 *
 * \param Group The group index.
 * \param Pass Receives what the read showed.
 * \return STATUS_RETRY when the call met contention, else STATUS_SUCCESS.
 */
static NTSTATUS PhpHwSmbusReadGroup(
    _In_ ULONG Group,
    _Inout_ PPHP_HW_SMBUS_PASS Pass
    )
{
    static CONST UCHAR pmicCommands[PHP_HW_PMIC_TELEMETRY] = { 0x0C, 0x0E, 0x0F, 0x1A, 0x1B, 0x33, 0x09 };
    ULONG slots[PHP_HW_DIMM_COUNT];
    ULONG firsts[PHP_HW_DIMM_COUNT];
    ULONG pmicSlots[PHP_HW_DIMM_COUNT];
    ULONG pmicFirst;
    ULONG pmicCount = 0;
    ULONG judgeSlots[PHP_HW_DIMM_COUNT];
    ULONG judgeFirst;
    ULONG judgeCount = 0;
    ULONG sensorSlots[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG sensorNumbers[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG sensorItems[PHP_HW_DIMM_COUNT * PHP_HW_DIMM_SENSORS];
    ULONG sensorCount = 0;
    BOOLEAN answered = FALSE;
    BOOLEAN busy = FALSE;
    BOOLEAN waiting = FALSE;
    ULONG count = 0;
    ULONG items = 0;
    ULONG64 now = PHP_HW_BACKOFF_NOW();
    ULONG first = Group * PHP_HW_DIMM_COUNT;
    NTSTATUS status;

    for (ULONG i = first; i < first + PHP_HW_DIMM_COUNT; i++)
    {
        PPHP_HW_DIMM dimm = &PhpHwDimms[i];
        UCHAR address;

        if (dimm->Type == PhpHwDimmNone)
            continue;

        if (dimm->Disabled && PhHwBackoffDue(&dimm->Retry, now))
        {
            dimm->Disabled = FALSE;
            dimm->Failures = 0;
        }

        if (dimm->Disabled)
        {
            waiting = TRUE;
            continue;
        }

        address = PhpHwDimmAddress(dimm->Type, i % PHP_HW_DIMM_COUNT);
        firsts[count] = items;
        slots[count++] = i;

        if (dimm->Type == PhpHwDimmSpd5118)
        {
            PhpHwSmbusItem(items++, address, 0x0B, PHP_HW_SMBUS_HUB_PAGE);
            PhpHwSmbusItem(items++, address, 0x31, PHP_HW_SMBUS_WORD);
        }
        else
        {
            PhpHwSmbusItem(items++, address, 0x05, PHP_HW_SMBUS_WORD);
        }

        for (ULONG j = 0; j < PHP_HW_DIMM_SENSORS; j++)
        {
            if (!dimm->Sensors[j])
                continue;

            sensorSlots[sensorCount] = i;
            sensorNumbers[sensorCount] = j;
            sensorItems[sensorCount++] = items;
            PhpHwSmbusItem(items++, PhpHwDimmSensorAddress(i % PHP_HW_DIMM_COUNT, j), 0x31, PHP_HW_SMBUS_WORD);
        }
    }

    if (!count)
    {
        Pass->Waiting |= waiting;
        return STATUS_SUCCESS;
    }

    if (!Pass->Read)
    {
        Pass->Read = TRUE;
        Pass->Judge = ++PhpHwPmicPasses % PHP_HW_PMIC_JUDGE_PASSES == 0;
    }

    pmicFirst = items;

    for (ULONG i = first; i < first + PHP_HW_DIMM_COUNT; i++)
    {
        PPHP_HW_DIMM dimm = &PhpHwDimms[i];

        if (dimm->PmicDisabled && PhHwBackoffDue(&dimm->PmicRetry, now))
        {
            dimm->PmicDisabled = FALSE;
            dimm->PmicFailures = 0;
        }

        if (!dimm->Pmic || dimm->PmicDisabled || dimm->Type == PhpHwDimmNone || dimm->Disabled)
            continue;

        for (ULONG j = 0; j < PHP_HW_PMIC_TELEMETRY; j++)
            PhpHwSmbusItem(items++, (UCHAR)(PHP_HW_PMIC_ADDRESS + i % PHP_HW_DIMM_COUNT), pmicCommands[j], PHP_HW_SMBUS_BYTE);

        pmicSlots[pmicCount++] = i;
    }

    judgeFirst = items;

    // Another agent moves the ADC select, so its hint at a set point encoding is taken again now and then.
    if (Pass->Judge)
    {
        for (ULONG i = 0; i < pmicCount; i++)
        {
            PCUCHAR registers = PhpHwPmicReportRegisters[pmicSlots[i]];
            UCHAR address = (UCHAR)(PHP_HW_PMIC_ADDRESS + pmicSlots[i] % PHP_HW_DIMM_COUNT);

            if (PhpHwPmicRegister(registers, 0x3C) == 0x8A && PhpHwPmicRegister(registers, 0x3D) == 0x8C)
                continue;

            PhpHwSmbusItem(items++, address, 0x30, PHP_HW_SMBUS_BYTE);
            PhpHwSmbusItem(items++, address, 0x31, PHP_HW_SMBUS_BYTE);
            PhpHwSmbusItem(items++, address, 0x30, PHP_HW_SMBUS_BYTE);
            judgeSlots[judgeCount++] = pmicSlots[i];
        }
    }

    status = PhpHwSmbusSend(PhpHwSmbusHosts[PhpHwSmbusHost], Group, items);

    for (ULONG i = 0; i < count; i++)
    {
        PPHP_HW_DIMM dimm = &PhpHwDimms[slots[i]];
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[firsts[i]];
        BOOLEAN valid = FALSE;
        FLOAT celsius = 0.0f;

        if (dimm->Type == PhpHwDimmSpd5118)
        {
            // A hub the page entry could not move off a non-zero NVM page (MR11[2:0]) does not read its other
            // registers: no value this pass, and a failed read.
            if (PhpHwSmbusClassify(value->Status) == PhpHwSmbusOk && (value->Value & 0x07))
            {
                answered = TRUE;
                PhpHwSetNamedSensor(dimm->Index, FALSE, 0.0f);

                if (++dimm->Failures >= PHP_HW_DIMM_FAILURE_LIMIT)
                    PhpHwSmbusGiveUpDimm(dimm, slots[i], value->Status, now);

                continue;
            }

            value++;
        }

        switch (PhpHwSmbusClassify(value->Status))
        {
        case PhpHwSmbusOk:
            answered = TRUE;
            if (dimm->Type == PhpHwDimmSpd5118)
            {
                celsius = PhHwSpd5118ToCelsius((USHORT)value->Value);
                valid = PhpHwDimmSpd5118Valid((USHORT)value->Value);
            }
            else
            {
                celsius = PhHwTsodToCelsius((USHORT)value->Value);
                valid = (USHORT)value->Value != 0xFFFF;
            }
            break;
        case PhpHwSmbusAbsent:
            answered = TRUE;
            break;
        case PhpHwSmbusBusy:
            // Contention, or an item not attempted: no value this pass, nothing counted.
            PhpHwSetNamedSensor(dimm->Index, FALSE, 0.0f);
            continue;
        case PhpHwSmbusNotReady:
            busy = TRUE;
            break;
        case PhpHwSmbusTimeout:
            // A device that hangs the bus is dropped at once.
            busy = TRUE;
            dimm->Disabled = TRUE;
            break;
        case PhpHwSmbusRefused:
            dimm->Disabled = TRUE;
            break;
        }

        // A sensor that stops acknowledging, is not ready or reads no value is dropped after PHP_HW_DIMM_FAILURE_LIMIT reads.
        if (valid)
        {
            // The set points are the probe's: a module back from its back-off has them again.
            for (ULONG rail = 0; dimm->Retry.Delay && dimm->Pmic && rail < PH_HW_PMIC_RAILS; rail++)
            {
                if (dimm->VoltageIndex[rail] != ULONG_MAX)
                    PhpHwSetNamedSensor(dimm->VoltageIndex[rail], TRUE, dimm->Voltages[rail]);
            }

            dimm->Failures = 0;
            PhHwBackoffReset(&dimm->Retry);
            PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilySmbus].Backoff);
        }
        else if (!dimm->Disabled && ++dimm->Failures >= PHP_HW_DIMM_FAILURE_LIMIT)
        {
            dimm->Disabled = TRUE;
        }

        if (dimm->Disabled)
        {
            PhpHwSmbusGiveUpDimm(dimm, slots[i], value->Status, now);
            continue;
        }

        PhpHwSetNamedSensor(dimm->Index, valid, celsius);
    }

    // A sensor counts nothing against its module; a timeout drops it.
    for (ULONG i = 0; i < sensorCount; i++)
    {
        PPHP_HW_DIMM dimm = &PhpHwDimms[sensorSlots[i]];
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[sensorItems[i]];
        ULONG sensor = sensorNumbers[i];
        BOOLEAN valid = FALSE;
        FLOAT celsius = 0.0f;

        if (dimm->Disabled)
            continue;

        switch (PhpHwSmbusClassify(value->Status))
        {
        case PhpHwSmbusOk:
            celsius = PhHwSpd5118ToCelsius((USHORT)value->Value);
            valid = PhpHwDimmSpd5118Valid((USHORT)value->Value);
            break;
        case PhpHwSmbusTimeout:
            PhTraceInfo("Hardware sensors: DIMM %lu TS%lu unavailable: 0x%lx", sensorSlots[i], sensor, value->Status);
            dimm->Sensors[sensor] = FALSE;
            break;
        }

        PhpHwSetNamedSensor(dimm->SensorIndex[sensor], valid, celsius);
    }

    for (ULONG i = 0; i < pmicCount; i++)
    {
        static CONST UCHAR severity[] = { 0, 1, 2, 3, 5, 4 }; // by PHP_HW_SMBUS_RESULT: Ok, Absent, Busy, NotReady, Timeout, Refused
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[pmicFirst + i * PHP_HW_PMIC_TELEMETRY];
        PPHP_HW_DIMM dimm = &PhpHwDimms[pmicSlots[i]];
        PHP_HW_SMBUS_RESULT result = PhpHwSmbusOk;
        NTSTATUS pmicStatus = STATUS_SUCCESS;
        BOOLEAN valid[PH_HW_PMIC_SENSORS];
        FLOAT values[PH_HW_PMIC_SENSORS];
        UCHAR powerDown;

        C_ASSERT(RTL_NUMBER_OF(severity) == PhpHwSmbusRefused + 1);

        // A module dropped in this pass takes its PMIC with it.
        if (dimm->Disabled)
            continue;

        // The most severe result decides.
        for (ULONG j = 0; j < PHP_HW_PMIC_TELEMETRY; j++)
        {
            PHP_HW_SMBUS_RESULT itemResult = PhpHwSmbusClassify(value[j].Status);

            if (severity[itemResult] > severity[result])
            {
                result = itemResult;
                pmicStatus = value[j].Status;
            }

            dimm->PmicTelemetry[j] = (UCHAR)value[j].Value;
        }

        dimm->PmicTelemetryRead = TRUE;
        dimm->PmicTelemetryStatus = pmicStatus;

        switch (result)
        {
        case PhpHwSmbusOk:
        case PhpHwSmbusAbsent:
            answered = TRUE;
            break;
        case PhpHwSmbusBusy:
            // Contention, or an item not attempted: no value this pass, nothing counted.
            PhpHwSetPmicSensors(dimm, NULL, NULL);
            continue;
        case PhpHwSmbusNotReady:
            busy = TRUE;
            break;
        case PhpHwSmbusTimeout:
            busy = TRUE;
            dimm->PmicDisabled = TRUE;
            break;
        case PhpHwSmbusRefused:
            dimm->PmicDisabled = TRUE;
            break;
        }

        if (result == PhpHwSmbusOk)
        {
            dimm->PmicFailures = 0;
            PhHwBackoffReset(&dimm->PmicRetry);
        }
        else if (!dimm->PmicDisabled && ++dimm->PmicFailures >= PHP_HW_DIMM_FAILURE_LIMIT)
        {
            dimm->PmicDisabled = TRUE;
        }

        if (dimm->PmicDisabled)
        {
            PhTraceInfo("Hardware sensors: DIMM %lu PMIC unavailable: 0x%lx", pmicSlots[i], pmicStatus);
            PhHwBackoffFail(&dimm->PmicRetry, now);
        }

        if (result != PhpHwSmbusOk)
        {
            PhpHwSetPmicSensors(dimm, NULL, NULL);
            continue;
        }

        // The power-down log holds for the session: the probe's read serves.
        powerDown = PhpHwPmicRegister(PhpHwPmicReportRegisters[pmicSlots[i]], 0x06);

        PhHwDecodePmicTelemetry(
            (UCHAR)value[0].Value,
            (UCHAR)value[1].Value,
            (UCHAR)value[2].Value,
            (UCHAR)value[3].Value,
            (UCHAR)value[4].Value,
            (UCHAR)value[5].Value,
            (UCHAR)value[6].Value,
            powerDown,
            valid,
            values
            );
        PhpHwSetPmicSensors(dimm, valid, values);
    }

    // Only a select read the same on both sides of its value counts; a failed read counts for nothing, and no hint
    // keeps the last decision.
    for (ULONG i = 0; i < judgeCount; i++)
    {
        PKPH_HW_VALUE32 value = &PhpHwSmbusValues[judgeFirst + i * PHP_HW_PMIC_JUDGE_ITEMS];
        PPHP_HW_DIMM dimm = &PhpHwDimms[judgeSlots[i]];
        UCHAR registers[PH_HW_PMIC_REPORT_REGISTERS];
        FLOAT voltages[PH_HW_PMIC_RAILS];

        if (dimm->Disabled)
            continue;

        if (!NT_SUCCESS(value[0].Status) || !NT_SUCCESS(value[1].Status) || !NT_SUCCESS(value[2].Status) ||
            (UCHAR)value[0].Value != (UCHAR)value[2].Value)
            continue;

        memcpy(registers, PhpHwPmicReportRegisters[judgeSlots[i]], sizeof(registers));

        for (ULONG j = 0; j < PH_HW_PMIC_REPORT_REGISTERS; j++)
        {
            if (PhHwPmicCommands[j] == 0x30)
                registers[j] = (UCHAR)value[0].Value;
            else if (PhHwPmicCommands[j] == 0x31)
                registers[j] = (UCHAR)value[1].Value;
        }

        if (!PhHwPmicAdcHint(registers))
            continue;

        memcpy(PhpHwPmicReportRegisters[judgeSlots[i]], registers, sizeof(registers));
        memcpy(voltages, dimm->Voltages, sizeof(voltages));
        PhpHwPmicSetPoints(registers, PhHwPmicHighVoltage(registers), dimm);

        for (ULONG rail = 0; rail < PH_HW_PMIC_RAILS; rail++)
        {
            FLOAT voltage = dimm->Voltages[rail];

            if (dimm->VoltageIndex[rail] != ULONG_MAX && voltage != voltages[rail])
                PhpHwSetNamedSensor(dimm->VoltageIndex[rail], TRUE, voltage);
        }
    }

    Pass->Answered |= answered;
    Pass->Busy |= busy;

    return status == STATUS_RETRY ? STATUS_RETRY : STATUS_SUCCESS;
}

/**
 * Reads every group's modules, one call a group; a group without a module to read is not called.
 *
 * \return STATUS_RETRY when a call met contention, else STATUS_SUCCESS.
 */
static NTSTATUS PhpHwSmbusRead(
    VOID
    )
{
    PHP_HW_SMBUS_PASS pass = { 0 };
    NTSTATUS status = STATUS_SUCCESS;

    for (ULONG group = 0; group < PhpHwSmbusGroupCount(); group++)
    {
        if (PhpHwSmbusReadGroup(group, &pass) == STATUS_RETRY)
            status = STATUS_RETRY;
    }

    if (!pass.Read)
    {
        if (!pass.Waiting)
            PhpHwSmbusEnd();

        return STATUS_SUCCESS;
    }

    if (pass.Busy)
        PhpHwSmbusStrike();
    else if (pass.Answered)
        PhpHwSmbusStrikes = 0;

    return status;
}

/**
 * Goes on with a probe that met contention, from the next update; reads the modules once they are found.
 *
 * \return STATUS_RETRY when the pass met contention, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwSmbusPass(
    VOID
    )
{
    NTSTATUS status = STATUS_SUCCESS;
    ULONG capabilities = 0;

    if (!PhpHwSmbusEnded && PhpHwSmbusHost == ULONG_MAX && PhpHwSmbusProbeHost != ULONG_MAX && !PhpHwSmbusProbedThisUpdate)
        status = PhpHwSmbusProbeHosts();

    if (!PhpHwSmbusEnded && PhpHwSmbusHost != ULONG_MAX)
        status = PhpHwSmbusRead();

    for (ULONG i = 0; !PhpHwSmbusEnded && i < PHP_HW_DIMM_MAX; i++)
    {
        PPHP_HW_DIMM dimm = &PhpHwDimms[i];

        if (dimm->Type == PhpHwDimmNone || dimm->Disabled)
            continue;

        capabilities |= PH_HW_CAP_DIMM_TEMP;

        if (dimm->Pmic)
            capabilities |= PH_HW_CAP_DIMM_VOLTAGE;
        if (dimm->Pmic && !dimm->PmicDisabled)
            capabilities |= PH_HW_CAP_DIMM_PMIC;
    }

    PhpHwSmbusProbedThisUpdate = FALSE;
    PhpHwFamilies[PhpHwFamilySmbus].Capabilities = capabilities;

    // An ended bus, or a probe that left every host for a failure, gives up.
    if (PhpHwSmbusEnded)
        PhpHwFamilies[PhpHwFamilySmbus].GaveUp = TRUE;

    if (PhpHwFamilies[PhpHwFamilySmbus].GaveUp)
        return STATUS_NOT_SUPPORTED;

    return status == STATUS_RETRY ? STATUS_RETRY : STATUS_SUCCESS;
}

/**
 * Ends the session: the hosts are listed and probed again at the next probe.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwSmbusEndSession(
    VOID
    )
{
    PhpHwSmbusHostCount = 0;
    PhpHwSmbusHost = ULONG_MAX;
    PhpHwSmbusProbeHost = ULONG_MAX;
    PhpHwSmbusProbeIdentified = FALSE;
    PhpHwSmbusProbedThisUpdate = FALSE;
    PhpHwSmbusEnded = FALSE;
    PhpHwSmbusProbeFailed = FALSE;
    PhpHwSmbusStrikes = 0;
    memset(PhpHwSmbusTimedOutSpd, 0, sizeof(PhpHwSmbusTimedOutSpd));
    memset(PhpHwSmbusTimedOutTsod, 0, sizeof(PhpHwSmbusTimedOutTsod));
    memset(PhpHwSmbusTimedOutPmic, 0, sizeof(PhpHwSmbusTimedOutPmic));
    memset(PhpHwSmbusTimedOutSensor, 0, sizeof(PhpHwSmbusTimedOutSensor));
    PhpHwPmicReportMask = 0;
    PhpHwPmicPasses = 0;
    PhpHwSpdReportHost = ULONG_MAX;
    memset(&PhpHwSmbusIdentity, 0, sizeof(PhpHwSmbusIdentity));
    memset(PhpHwDimms, 0, sizeof(PhpHwDimms));
    memset(PhpHwSpdReports, 0, sizeof(PhpHwSpdReports));
}

/**
 * Writes an SPD5118's NVM page 0 bytes and their decode.
 */
static VOID PhpHwAppendSpd5118Nvm(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_reads_(PHP_HW_SPD_NVM_BYTES) PCUCHAR Nvm
    )
{
    static CONST PCWSTR moduleTypes[16] =
    {
        NULL, L"RDIMM", L"UDIMM", L"SODIMM", L"LRDIMM", L"CUDIMM", L"CSODIMM", L"MRDIMM",
        L"CAMM2", NULL, L"DDIMM", L"Solder down", NULL, NULL, NULL, NULL
    };
    USHORT timings[5];
    USHORT cycle = Nvm[2] | (Nvm[3] << 8);
    PCWSTR moduleType = moduleTypes[Nvm[1] & 0x0F];
    PCWSTR key = L"";
    PCWSTR separator = L"";
    PCWSTR typeName = L"";

    for (ULONG i = 0; i < RTL_NUMBER_OF(timings); i++)
        timings[i] = Nvm[4 + i * 2] | (Nvm[5 + i * 2] << 8);

    if (Nvm[0] == 0x12)
        key = L" (DDR5)";
    else if (Nvm[0] == 0x13)
        key = L" (LPDDR5)";

    if (moduleType)
    {
        separator = L" ";
        typeName = moduleType;
    }

    PhAppendFormatStringBuilder(
        Builder,
        L"\n    SPD NVM: key 0x%02x%s, module type 0x%02x%s%s, tCKAVGmin %u ps",
        Nvm[0],
        key,
        Nvm[1],
        separator,
        typeName,
        cycle
        );

    if (cycle)
        PhAppendFormatStringBuilder(Builder, L" (%.0f MT/s)", 2000000.0 / cycle);

    PhAppendFormatStringBuilder(
        Builder,
        L", tAA %u ps, tRCD %u ps, tRP %u ps, tRAS %u ps, tRC %u ps",
        timings[0],
        timings[1],
        timings[2],
        timings[3],
        timings[4]
        );
}

static BOOLEAN PhpHwOddParity(
    _In_ UCHAR Value
    )
{
    Value ^= Value >> 4;
    Value ^= Value >> 2;
    Value ^= Value >> 1;

    return !!(Value & 1);
}

/**
 * Writes the PMIC5100 registers of a slot and their decode.
 */
static VOID PhpHwAppendPmic(
    _Inout_ PPH_STRING_BUILDER Builder,
    _In_reads_(PH_HW_PMIC_REPORT_REGISTERS) PCUCHAR Registers
    )
{
    static CONST struct
    {
        UCHAR Bank;
        UCHAR Id;
        PCWSTR Name;
    } vendors[] =
    {
        { 0x8A, 0x8C, L"Richtek" },
        { 0x04, 0x23, L"Renesas" },
        { 0x80, 0xB3, L"Renesas (IDT)" },
        { 0x0B, 0x2A, L"Monolithic Power Systems" },
        { 0x86, 0x32, L"Montage" },
        { 0x0B, 0x10, L"Anpec" },
        { 0x80, 0x97, L"Texas Instruments" },
        { 0x86, 0x9D, L"Rambus" },
    };
    UCHAR bank = PhpHwPmicRegister(Registers, 0x3C);
    UCHAR id = PhpHwPmicRegister(Registers, 0x3D);
    UCHAR revision = PhpHwPmicRegister(Registers, 0x3B);
    PCWSTR vendor = NULL;
    PCWSTR mode = L"secure";
    PCWSTR bus = L"I2C";
    PCWSTR meter = L"current meter";
    PCWSTR highVoltage = L"no";

    PhAppendStringBuilder2(Builder, L"\n    PMIC");

    for (ULONG i = 0; i < PH_HW_PMIC_REPORT_REGISTERS; i++)
    {
        if (!i || PhHwPmicCommands[i] != PhHwPmicCommands[i - 1] + 1)
            PhAppendFormatStringBuilder(Builder, L" %02Xh:", PhHwPmicCommands[i]);

        PhAppendFormatStringBuilder(Builder, L" %02x", Registers[i]);
    }

    // JEP106 bank and id, each with odd parity in bit 7.
    if (PhpHwOddParity(bank) && PhpHwOddParity(id) && (id & 0x7F) && (id & 0x7F) != 0x7F)
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(vendors); i++)
        {
            if (vendors[i].Bank == bank && vendors[i].Id == id)
            {
                vendor = vendors[i].Name;
                break;
            }
        }

        if (!vendor)
            vendor = L"unknown";
    }
    else
    {
        vendor = L"invalid";
    }

    if (PhpHwPmicRegister(Registers, 0x2F) & 0x04)
        mode = L"programmable";
    if (PhpHwPmicRegister(Registers, 0x32) & 0x40)
        bus = L"I3C";
    if ((PhpHwPmicRegister(Registers, 0x1B) & 0x40) && (PhpHwPmicRegister(Registers, 0x1A) & 0x02))
        meter = L"total power meter";
    else if (PhpHwPmicRegister(Registers, 0x1B) & 0x40)
        meter = L"power meter";
    if (PhHwPmicHighVoltage(Registers))
        highVoltage = L"yes";

    PhAppendFormatStringBuilder(
        Builder,
        L"\n    PMIC vendor %s (0x%02x 0x%02x), revision %u.%u, %s mode, %s, %s, high voltage %s",
        vendor,
        bank,
        id,
        ((revision >> 4) & 0x3) + 1,
        (revision >> 1) & 0x7,
        mode,
        bus,
        meter,
        highVoltage
        );
}

/**
 * Writes the collector's section of the hardware report: the hosts, the host with the modules, and what was read of
 * each SPD.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwSmbusDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    static CONST PCWSTR dimmTypes[] = { L"none", L"TSOD", L"SPD5118" };

    PhAppendFormatStringBuilder(Builder, L"  Hosts: %lu, DIMMs on ", PhpHwSmbusHostCount);

    if (PhpHwSmbusHost != ULONG_MAX)
    {
        PCWSTR ended = L"";

        if (PhpHwSmbusEnded)
            ended = L", ended";

        PhAppendFormatStringBuilder(
            Builder,
            L"host %lu (0x%05lx, %04x:%04x revision 0x%02lx, kind %lu, base 0x%04lx)%s\n",
            PhpHwSmbusHost,
            PhpHwSmbusHosts[PhpHwSmbusHost],
            PhpHwSmbusIdentity.Vendor,
            PhpHwSmbusIdentity.Device,
            PhpHwSmbusIdentity.Revision,
            PhpHwSmbusIdentity.Kind,
            PhpHwSmbusIdentity.Base,
            ended
            );
    }
    else
    {
        PhAppendStringBuilder2(Builder, L"none\n");
    }

    if (PhpHwSpdReportHost != ULONG_MAX)
        PhAppendFormatStringBuilder(Builder, L"  SPD probe: host %lu\n", PhpHwSpdReportHost);

    for (ULONG i = 0; i < PHP_HW_DIMM_MAX; i++)
    {
        PPHP_HW_SPD_REPORT report = &PhpHwSpdReports[i];
        PHP_HW_DIMM_TYPE type = PhpHwDimms[i].Type;
        PCWSTR typeName = dimmTypes[0];

        if (type == PhpHwDimmNone && !(PhpHwPmicReportMask & (1UL << i)) && !report->Ddr4Read && !report->HubRead)
            continue;

        if (type < RTL_NUMBER_OF(dimmTypes))
            typeName = dimmTypes[type];

        PhAppendFormatStringBuilder(Builder, L"  Slot %lu: %s", i, typeName);

        if (report->Ddr4Read)
            PhAppendFormatStringBuilder(Builder, L", SPD byte 2 0x%02x, byte 14 0x%02x", report->DramType, report->Ddr4Thermal);

        if (report->HubRead)
        {
            PhAppendFormatStringBuilder(Builder, L", MR11 0x%02x", report->Mr11);

            if (report->Mr18Read)
                PhAppendFormatStringBuilder(Builder, L", MR18 0x%02x", report->Mr18);

            if (report->Locked)
                PhAppendFormatStringBuilder(Builder, L" (hub on page %u, locked)", report->Mr11 & 0x07);
            if (report->Mr11 & 0x08)
                PhAppendStringBuilder2(Builder, L" (2-byte addressing)");
            if (report->Mr18 & 0x20)
                PhAppendStringBuilder2(Builder, L" (I3C)");
        }

        if (report->NvmRead)
            PhpHwAppendSpd5118Nvm(Builder, report->Nvm);

        if (PhpHwPmicReportMask & (1UL << i))
        {
            if (NT_SUCCESS(PhpHwPmicReportStatus[i]))
                PhpHwAppendPmic(Builder, PhpHwPmicReportRegisters[i]);
            else
                PhAppendFormatStringBuilder(Builder, L"\n    PMIC 0x%08lx", PhpHwPmicReportStatus[i]);
        }

        if (PhpHwDimms[i].PmicTelemetryRead)
        {
            PUCHAR telemetry = PhpHwDimms[i].PmicTelemetry;
            PCWSTR meterOff = L"";

            if (NT_SUCCESS(PhpHwDimms[i].PmicTelemetryStatus) && !telemetry[0])
                meterOff = L", meter off";

            // A zero SWA (0Ch) is the meter off: no current or power has a value.
            PhAppendFormatStringBuilder(
                Builder,
                L"\n    PMIC telemetry: status 0x%08lx, 0Ch %02x 0Eh %02x 0Fh %02x 1Ah %02x 1Bh %02x 33h %02x%s",
                PhpHwDimms[i].PmicTelemetryStatus,
                telemetry[0],
                telemetry[1],
                telemetry[2],
                telemetry[3],
                telemetry[4],
                telemetry[5],
                meterOff
                );
        }

        PhAppendCharStringBuilder(Builder, L'\n');

        if (PhpHwDimms[i].Sensors[0] || PhpHwDimms[i].Sensors[1])
        {
            PhAppendStringBuilder2(Builder, L"    Temperature sensors:");

            for (ULONG j = 0; j < PHP_HW_DIMM_SENSORS; j++)
            {
                if (PhpHwDimms[i].Sensors[j])
                    PhAppendFormatStringBuilder(Builder, L" TS%lu (0x%02X)", j, PhpHwDimmSensorAddress(i % PHP_HW_DIMM_COUNT, j));
            }

            PhAppendCharStringBuilder(Builder, L'\n');
        }
    }
}
