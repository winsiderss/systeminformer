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
#include <cpusensor.h>
#include <trace.h>

// Collector smn: the AMD system management network through each package's root complex, KphHwSmnRead once per package
// per update: Tctl and the populated CCD temperatures (Zen), or ReportedTempCtrl (family 15h models 60h to 7Fh); every
// PHP_HW_SMN_MEMORY_INTERVAL passes the memory controller's configuration rides in the same call.

#define PHP_HW_SMN_MAX_ROOTS 64
#define PHP_HW_SMN_AMD_VENDOR_ID 0x1022
#define PHP_HW_SMN_HYGON_VENDOR_ID 0x1D94
#define PHP_HW_SMN_HOST_BRIDGE_CLASS 0x0600
#define PHP_HW_SMN_STRIKE_LIMIT 3 // failures in a row that give an item up
#define PHP_HW_SMN_JUDGE_LIMIT 3 // undecoded answers in a row that give up
#define PHP_HW_SMN_MEMORY_INTERVAL 5 // passes between reads of the memory controller's configuration
#define PHP_HW_SMN_MAX_CHANNELS 12
#define PHP_HW_SMN_TEMPERATURE 0 // item index of Tctl or ReportedTempCtrl; then each CCD
#define PHP_HW_SMN_MEMORY (1 + PH_HW_MAX_CCD) // item index of the memory channel's DRAM_CONFIGURATION
#define PHP_HW_SMN_SVI_TFN (PHP_HW_SMN_MEMORY + 1) // item index of SVI0_TFN
#define PHP_HW_SMN_SVI_CORE (PHP_HW_SMN_MEMORY + 2) // item index of the core rail's SVI2 plane
#define PHP_HW_SMN_SVI_SOC (PHP_HW_SMN_MEMORY + 3) // item index of the SoC rail's SVI2 plane
#define PHP_HW_SMN_ITEMS (PHP_HW_SMN_SVI_SOC + 1)
#define PHP_HW_SMN_SECOND_TFN 0 // item index of the second root complex's SVI0_TFN
#define PHP_HW_SMN_SECOND_CORE 1 // item index of the second root complex's core rail plane
#define PHP_HW_SMN_SECOND_ITEMS 2
#define PHP_HW_SMN_CORE_RAIL_ID 0x53320000
#define PHP_HW_SMN_SOC_RAIL_ID 0x53320001
#define PHP_HW_SMN_SEARCH_REGISTERS 3 // UMC_CAP, BASE_ADDR_CS0, BASE_ADDR_CS2 of each channel
#define PHP_HW_SMN_TIMING_REGISTERS 20 // the most timing registers a layout reads
#define PHP_HW_SMN_PRIMARY_REGISTERS 7 // CONFIGURATION, DRAM_TIMING1, DRAM_TIMING2, the four refresh registers
#define PHP_HW_SMN_DDR4_TIMING_REGISTERS 13 // the DDR4 layout's timing registers
#define PHP_HW_SMN_DDR4_PRIMARY_REGISTERS 4 // DRAM_TIMING1, DRAM_TIMING2, the two refresh registers
#define PHP_HW_SMN_DIODES 32 // the readings of each side of the thermal diode arrays
#define PHP_HW_SMN_DIODE_MASK PHP_HW_SMN_DIODES // a pass's entry for a side's presence mask
#define PHP_HW_SMN_DIODE_ID 0x544D0000 // + side * PHP_HW_SMN_DIODES + reading
#define PHP_HW_SMN_MAX_EXTRA (PHP_HW_SMN_SEARCH_REGISTERS * PHP_HW_SMN_MAX_CHANNELS + 2 * PHP_HW_SMN_DIODES)
#define PHP_HW_SMN_MAX_CALL (PHP_HW_SMN_ITEMS + PHP_HW_SMN_MAX_EXTRA)

typedef enum _PHP_HW_SMN_CLASS
{
    PhpHwSmnNone,
    PhpHwSmnZen, // family 17h and later: THM_TCON_CUR_TMP, the CCD registers and the memory controller
    PhpHwSmn15h // family 15h models 60h to 7Fh: D0F0xBC_xD8200CA4
} PHP_HW_SMN_CLASS;

typedef enum _PHP_HW_SMN_DIODE_STATE
{
    PhpHwSmnDiodeUnread, // the presence mask is still to be read
    PhpHwSmnDiodeRead,
    PhpHwSmnDiodeEnded // no reading of the side this session
} PHP_HW_SMN_DIODE_STATE;

typedef struct _PHP_HW_SMN_ITEM
{
    ULONG Address; // 0 when not in the plan
    BOOLEAN Disabled;
    UCHAR Strikes;
    UCHAR Undecoded; // answers in a row that did not decode, while not judged
    PH_HW_BACKOFF Retry;
} PHP_HW_SMN_ITEM, *PPHP_HW_SMN_ITEM;

typedef struct _PHP_HW_SMN_PACKAGE
{
    ULONG Locator; // the root complex
    BOOLEAN HasRoot;
    ULONG RootCount; // the root complexes of the package
    ULONG SecondLocator; // the second root complex, when RootCount is above 1
    BOOLEAN ChannelSearch; // the memory channel is still to be found
    ULONG CcdUnjudged; // the CCD slots still to be judged, 1 << item
    BOOLEAN MemoryUnjudged; // no configuration of the channel has decoded yet
    BOOLEAN TimingsPending; // the timings are still to be read
    BOOLEAN MemoryValid; // MemoryClockMhz and MemoryDataRate hold the last decode
    BOOLEAN TimingsValid;
    ULONG MemoryChannel; // the UMC channel's SMN base
    FLOAT MemoryClockMhz;
    FLOAT MemoryDataRate;
    PH_HW_MEMORY_TIMINGS Timings;
    PHP_HW_SMN_ITEM Items[PHP_HW_SMN_ITEMS];
    PHP_HW_SMN_ITEM SecondItems[PHP_HW_SMN_SECOND_ITEMS];
    ULONG SviTfn[2]; // the last raw SVI0_TFN of each root complex
    ULONG CoreTelemetry; // the last raw core rail plane
    ULONG SocTelemetry; // the last raw SoC rail plane
    ULONG CoreRailIndex; // the named sensor; ULONG_MAX when not listed
    ULONG SocRailIndex; // the named sensor; ULONG_MAX when not listed
    ULONG CoreCurrentIndex; // the named sensor; ULONG_MAX when not listed
    ULONG SocCurrentIndex; // the named sensor; ULONG_MAX when not listed
    ULONG DiodeMask[2]; // the presence mask of each side, left then right
    PHP_HW_SMN_DIODE_STATE DiodeState[2];
    UCHAR DiodeNotReady[2]; // reads of the mask in a row that answered the all-ones value
    PHP_HW_SMN_ITEM Diodes[2][PHP_HW_SMN_DIODES];
    ULONG DiodeIndex[2][PHP_HW_SMN_DIODES]; // the named sensor; ULONG_MAX when not listed
} PHP_HW_SMN_PACKAGE, *PPHP_HW_SMN_PACKAGE;

typedef struct _PHP_HW_SMN_SVI_BOARD
{
    PCWSTR Manufacturer;
    PCWSTR Product;
    BOOLEAN Contains; // the strings contain the texts, case-sensitive; else they equal them, case ignored
    FLOAT CoreFactor; // amperes per unit of the core plane's raw current
    FLOAT SocFactor; // amperes per unit of the SoC plane's raw current
} PHP_HW_SMN_SVI_BOARD, *PPHP_HW_SMN_SVI_BOARD;
typedef const PHP_HW_SMN_SVI_BOARD* PCPHP_HW_SMN_SVI_BOARD;

// Boards whose SVI2 plane currents are shown, with the factor of each rail.
static CONST PHP_HW_SMN_SVI_BOARD PhpHwSmnSviBoards[] =
{
    { L"ASUSTeK COMPUTER INC.", L"CROSSHAIR VI HERO", FALSE, 265.0f / 255.0f, 92.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VI HERO (WI-FI AC)", FALSE, 265.0f / 255.0f, 92.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VI EXTREME", FALSE, 265.0f / 255.0f, 92.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VII HERO", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VII HERO (WI-FI)", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VIII HERO", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VIII HERO (WI-FI)", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VIII DARK HERO", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VIII FORMULA", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR VIII IMPACT", FALSE, 1.0f, 90.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG ZENITH EXTREME", FALSE, 272.0f / 255.0f, 94.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG ZENITH EXTREME ALPHA", FALSE, 272.0f / 255.0f, 94.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG ZENITH II EXTREME", FALSE, 1.0f, 120.0f / 255.0f },
    { L"ASUSTeK COMPUTER INC.", L"ROG ZENITH II EXTREME ALPHA", FALSE, 1.0f, 120.0f / 255.0f },
    { L"Micro-Star", L"MS-7C02", TRUE, 206.522f / 255.0f, 93.75f / 255.0f },
    { L"MSI", L"MS-7C02", TRUE, 206.522f / 255.0f, 93.75f / 255.0f },
    { L"Micro-Star", L"MEG X399", TRUE, 1.0f, 85.0f / 255.0f },
    { L"MSI", L"MEG X399", TRUE, 1.0f, 85.0f / 255.0f },
};

static PHP_HW_SMN_CLASS PhpHwSmnClass = PhpHwSmnNone;
static KPH_HW_SMN_IDENTITY PhpHwSmnRootIdentity;
static PH_CPU_IDENTITY PhpHwSmnIdentity;
static PPHP_HW_SMN_PACKAGE PhpHwSmnPackages = NULL; // per package
static ULONG PhpHwSmnRootCount = 0; // discovered
static ULONG PhpHwSmnCcdBase = 0;
static ULONG PhpHwSmnCcdCount = 0;
static BOOLEAN PhpHwSmnDiodes = FALSE; // the part has the thermal diode arrays
static ULONG PhpHwSmnDiodeMaskAddress[2]; // the presence mask of each side
static ULONG PhpHwSmnDiodeBase[2]; // reading 0 of each side; reading n at + 4 n
static ULONG PhpHwSmnDiodeFormat = 0; // the layout for PhAmdTmonToCelsius
static ULONG PhpHwSmnChannelCount = 0; // UMC channels to search; 0 without a known memory controller layout
static FLOAT PhpHwSmnTctlOffset = 0.0f;
static ULONG PhpHwSmnPasses = 0; // passes of the session
static PCPHP_HW_SMN_SVI_BOARD PhpHwSmnSviBoard = NULL; // the board's row; NULL when none matched

/**
 * Applies the failure policy to an item: a refused or misaligned address leaves
 * the plan at once; contention and the all-ones answer are no value, not a
 * failure; anything else strikes, and the strike limit gives the item up until
 * its back-off is due.
 *
 * \return TRUE when the value is usable.
 */
static BOOLEAN PhpHwSmnApplyStatus(
    _Inout_ PPHP_HW_SMN_ITEM Item,
    _In_ NTSTATUS Status
    )
{
    if (NT_SUCCESS(Status))
    {
        Item->Strikes = 0;
        return TRUE;
    }

    switch (Status)
    {
    case STATUS_RETRY: // the index moved
    case STATUS_DEVICE_NOT_READY: // the all-ones answer
        break;
    case STATUS_ACCESS_DENIED: // not permitted
    case STATUS_INVALID_PARAMETER: // not aligned
        Item->Disabled = TRUE;
        PhTraceInfo("Hardware sensor SMN 0x%08lx unavailable: 0x%lx", Item->Address, Status);
        break;
    default:
        if (++Item->Strikes >= PHP_HW_SMN_STRIKE_LIMIT)
        {
            Item->Strikes = 0;
            PhHwBackoffFail(&Item->Retry, PHP_HW_BACKOFF_NOW());
            PhTraceInfo("Hardware sensor SMN 0x%08lx gave up: 0x%lx", Item->Address, Status);
        }
        break;
    }

    return FALSE;
}

/**
 * Reads, in one call, the planned items of a package that a mask names and further addresses whose answers the
 * caller judges.
 *
 * \param Package The package.
 * \param ItemMask The items to read, 1 << index.
 * \param Extra The further addresses.
 * \param ExtraCount The number of further addresses.
 * \param Values Receives a value per item; a value is usable when its bit is set in the return.
 * \param ExtraValues Receives the answer of each further address; with a failed call, the call's status.
 * \param Status Receives the status of the call.
 * \return The bits of the items that gave a value.
 */
static ULONG PhpHwSmnReadPackage(
    _Inout_ PPHP_HW_SMN_PACKAGE Package,
    _In_ ULONG ItemMask,
    _In_reads_(ExtraCount) PCULONG Extra,
    _In_ ULONG ExtraCount,
    _Out_writes_(PHP_HW_SMN_ITEMS) PULONG Values,
    _Out_writes_(ExtraCount) PKPH_HW_VALUE32 ExtraValues,
    _Out_ PNTSTATUS Status
    )
{
    ULONG addresses[PHP_HW_SMN_MAX_CALL];
    ULONG items[PHP_HW_SMN_ITEMS];
    KPH_HW_VALUE32 values[PHP_HW_SMN_MAX_CALL];
    ULONG itemCount = 0;
    ULONG answered = 0;
    ULONG64 now = PHP_HW_BACKOFF_NOW();
    NTSTATUS status;

    memset(Values, 0, sizeof(ULONG) * PHP_HW_SMN_ITEMS);
    *Status = STATUS_SUCCESS;

    for (ULONG i = 0; i < PHP_HW_SMN_ITEMS; i++)
    {
        PPHP_HW_SMN_ITEM item = &Package->Items[i];

        if (!(ItemMask & (1UL << i)) || !item->Address || item->Disabled || !PhHwBackoffDue(&item->Retry, now))
            continue;

        addresses[itemCount] = Package->Items[i].Address;
        items[itemCount] = i;
        itemCount++;
    }

    for (ULONG i = 0; i < ExtraCount; i++)
    {
        addresses[itemCount + i] = Extra[i];
        ExtraValues[i].Status = STATUS_RETRY;
        ExtraValues[i].Value = 0;
    }

    if (!itemCount && !ExtraCount)
        return 0;

    status = KphHwSmnRead(Package->Locator, addresses, itemCount + ExtraCount, values);
    *Status = status;

    // Contention backs the whole family off; any other failed call is each item's status.
    if (status == STATUS_RETRY)
        return 0;

    for (ULONG i = 0; i < itemCount; i++)
    {
        NTSTATUS itemStatus = status;

        if (NT_SUCCESS(status))
            itemStatus = values[i].Status;

        if (!PhpHwSmnApplyStatus(&Package->Items[items[i]], itemStatus))
            continue;

        Values[items[i]] = values[i].Value;
        answered |= 1UL << items[i];
    }

    for (ULONG i = 0; i < ExtraCount; i++)
    {
        ExtraValues[i].Status = NT_SUCCESS(status) ? values[itemCount + i].Status : status;
        ExtraValues[i].Value = values[itemCount + i].Value;
    }

    return answered;
}

/**
 * Reads, in one call through the package's second root complex, its planned items that a mask names, with the failure
 * policy of PhpHwSmnReadPackage.
 *
 * \param Package The package.
 * \param ItemMask The items to read, 1 << index.
 * \param Values Receives a value per item; a value is usable when its bit is set in the return.
 * \param Status Receives the status of the call.
 * \return The bits of the items that gave a value.
 */
static ULONG PhpHwSmnReadSecondRoot(
    _Inout_ PPHP_HW_SMN_PACKAGE Package,
    _In_ ULONG ItemMask,
    _Out_writes_(PHP_HW_SMN_SECOND_ITEMS) PULONG Values,
    _Out_ PNTSTATUS Status
    )
{
    ULONG addresses[PHP_HW_SMN_SECOND_ITEMS];
    ULONG items[PHP_HW_SMN_SECOND_ITEMS];
    KPH_HW_VALUE32 values[PHP_HW_SMN_SECOND_ITEMS];
    ULONG itemCount = 0;
    ULONG answered = 0;
    ULONG64 now = PHP_HW_BACKOFF_NOW();
    NTSTATUS status;

    memset(Values, 0, sizeof(ULONG) * PHP_HW_SMN_SECOND_ITEMS);
    *Status = STATUS_SUCCESS;

    for (ULONG i = 0; i < PHP_HW_SMN_SECOND_ITEMS; i++)
    {
        PPHP_HW_SMN_ITEM item = &Package->SecondItems[i];

        if (!(ItemMask & (1UL << i)) || !item->Address || item->Disabled || !PhHwBackoffDue(&item->Retry, now))
            continue;

        addresses[itemCount] = item->Address;
        items[itemCount] = i;
        itemCount++;
    }

    if (!itemCount)
        return 0;

    status = KphHwSmnRead(Package->SecondLocator, addresses, itemCount, values);
    *Status = status;

    if (status == STATUS_RETRY)
        return 0;

    for (ULONG i = 0; i < itemCount; i++)
    {
        NTSTATUS itemStatus = status;

        if (NT_SUCCESS(status))
            itemStatus = values[i].Status;

        if (!PhpHwSmnApplyStatus(&Package->SecondItems[items[i]], itemStatus))
            continue;

        Values[items[i]] = values[i].Value;
        answered |= 1UL << items[i];
    }

    return answered;
}

/**
 * Determines whether a package's SVI2 plane of a rail is read this pass: when the SMU cannot show the rail, or when
 * that is not settled and the rail's sensor is listed. A rail the SMU shows has its listed sensor set not valid.
 *
 * \param PackageIndex The package.
 * \param RailId PhHwSmuIdCoreRail or PhHwSmuIdSocRail.
 * \param SensorIndex The rail's named sensor; ULONG_MAX when not listed.
 * \return TRUE when the plane is read.
 */
static BOOLEAN PhpHwSmnSviWanted(
    _In_ ULONG PackageIndex,
    _In_ ULONG RailId,
    _In_ ULONG SensorIndex
    )
{
    BOOLEAN has;

    if (!PhpHwSmuQueryRail(PackageIndex, RailId, &has))
        return SensorIndex != ULONG_MAX;

    if (has)
    {
        if (SensorIndex != ULONG_MAX)
            PhpHwSetNamedSensor(SensorIndex, FALSE, 0.0f);

        return FALSE;
    }

    return TRUE;
}

/**
 * Publishes a rail's volts from its SVI2 plane, and its amperes on a board with a factor: a plane that decodes lists
 * the rail's sensors the first time and sets them; one that does not sets the listed ones not valid.
 *
 * \param PackageIndex The package.
 * \param Item The plane's item.
 * \param Answered TRUE when the plane and its root complex's SVI0_TFN gave a value.
 * \param SviTfn The SVI0_TFN value.
 * \param Telemetry The plane's value.
 * \param Id The rail's named sensor id.
 * \param Name The rail's named sensor name.
 * \param Factor The board's amperes per unit of the plane's raw current; 0 for no current.
 * \param SensorIndex The rail's voltage sensor; ULONG_MAX when not listed.
 * \param CurrentIndex The rail's current sensor; ULONG_MAX when not listed.
 */
static VOID PhpHwSmnSviPublish(
    _In_ ULONG PackageIndex,
    _Inout_ PPHP_HW_SMN_ITEM Item,
    _In_ BOOLEAN Answered,
    _In_ ULONG SviTfn,
    _In_ ULONG Telemetry,
    _In_ ULONG Id,
    _In_ PCWSTR Name,
    _In_ FLOAT Factor,
    _Inout_ PULONG SensorIndex,
    _Inout_ PULONG CurrentIndex
    )
{
    FLOAT volts;
    FLOAT amperes;

    if (Answered && PhAmdSviTelemetryToVolts(SviTfn, Item->Address, Telemetry, &volts))
    {
        PhHwBackoffReset(&Item->Retry);

        if (*SensorIndex == ULONG_MAX)
            *SensorIndex = PhpHwAddNamedSensor(PhHwNamedSensorSmuVoltage, PackageIndex, Id, Name);

        PhpHwSetNamedSensor(*SensorIndex, TRUE, volts);

        if (Factor != 0.0f && PhAmdSviTelemetryToAmperes(Telemetry, Factor, &amperes))
        {
            if (*CurrentIndex == ULONG_MAX)
                *CurrentIndex = PhpHwAddNamedSensor(PhHwNamedSensorSmuCurrent, PackageIndex, Id, Name);

            PhpHwSetNamedSensor(*CurrentIndex, TRUE, amperes);
        }
    }
    else
    {
        if (*SensorIndex != ULONG_MAX)
            PhpHwSetNamedSensor(*SensorIndex, FALSE, 0.0f);
        if (*CurrentIndex != ULONG_MAX)
            PhpHwSetNamedSensor(*CurrentIndex, FALSE, 0.0f);
    }
}

/**
 * Finds the board's row of SVI2 plane current factors.
 *
 * \return The row, or NULL when none matches.
 */
static PCPHP_HW_SMN_SVI_BOARD PhpHwSmnSviMatchBoard(
    VOID
    )
{
    PPH_STRING manufacturer;
    PPH_STRING product;
    PCPHP_HW_SMN_SVI_BOARD found = NULL;

    if (!PhpHwQueryBaseboard(&manufacturer, &product))
        return NULL;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSmnSviBoards) && !found; i++)
    {
        PCPHP_HW_SMN_SVI_BOARD row = &PhpHwSmnSviBoards[i];

        if (row->Contains)
        {
            if (
                PhFindStringInStringRefZ(&manufacturer->sr, row->Manufacturer, FALSE) != SIZE_MAX &&
                PhFindStringInStringRefZ(&product->sr, row->Product, FALSE) != SIZE_MAX
                )
            {
                found = row;
            }
        }
        else if (PhEqualString2(manufacturer, row->Manufacturer, TRUE) && PhEqualString2(product, row->Product, TRUE))
        {
            found = row;
        }
    }

    PhDereferenceObject(manufacturer);
    PhDereferenceObject(product);

    return found;
}

/**
 * Lists the channel search's addresses: UMC_CAP, BASE_ADDR_CS0 and BASE_ADDR_CS2 of each channel.
 *
 * \return The number of addresses.
 */
static ULONG PhpHwSmnSearchAddresses(
    _Out_writes_(PHP_HW_SMN_MAX_EXTRA) PULONG Addresses
    )
{
    for (ULONG i = 0; i < PhpHwSmnChannelCount; i++)
    {
        ULONG channel = PH_AMD_SMN_UMC_BASE + (i << PH_AMD_SMN_UMC_CHANNEL_SHIFT);

        Addresses[i * 3 + 0] = channel + PH_AMD_UMC_CAP;
        Addresses[i * 3 + 1] = channel + PH_AMD_UMC_BASE_ADDR_CS0;
        Addresses[i * 3 + 2] = channel + PH_AMD_UMC_BASE_ADDR_CS2;
    }

    return PhpHwSmnChannelCount * 3;
}

/**
 * Takes the first enabled channel with a DIMM from the channel search's answers. A channel not fully answered with
 * contention or the all-ones value leaves the search for a later pass; a refused one, or none active, ends it.
 */
static VOID PhpHwSmnTakeChannel(
    _Inout_ PPHP_HW_SMN_PACKAGE Package,
    _In_reads_(PhpHwSmnChannelCount * 3) PKPH_HW_VALUE32 Values
    )
{
    for (ULONG i = 0; i < PhpHwSmnChannelCount; i++)
    {
        PKPH_HW_VALUE32 channel = &Values[i * 3];

        for (ULONG j = 0; j < 3; j++)
        {
            if (channel[j].Status == STATUS_RETRY || channel[j].Status == STATUS_DEVICE_NOT_READY)
                return;
            if (!NT_SUCCESS(channel[j].Status))
            {
                Package->ChannelSearch = FALSE;
                return;
            }
        }

        if (!(channel[0].Value & (1UL << 19)) && ((channel[1].Value | channel[2].Value) & 1))
        {
            Package->MemoryChannel = PH_AMD_SMN_UMC_BASE + (i << PH_AMD_SMN_UMC_CHANNEL_SHIFT);
            Package->Items[PHP_HW_SMN_MEMORY].Address = Package->MemoryChannel + PH_AMD_UMC_DRAM_CONFIGURATION;
            Package->MemoryUnjudged = TRUE;
            Package->ChannelSearch = FALSE;
            Package->TimingsPending = TRUE;
            return;
        }
    }

    Package->ChannelSearch = FALSE;
}

/**
 * Lists the timing registers of the package's channel, by its layout.
 *
 * \return The number of addresses.
 */
static ULONG PhpHwSmnTimingAddresses(
    _In_ PPHP_HW_SMN_PACKAGE Package,
    _Out_writes_(PHP_HW_SMN_TIMING_REGISTERS) PULONG Addresses
    )
{
    if (!PhAmdUmcIsDdr5Layout(&PhpHwSmnIdentity))
    {
        Addresses[0] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING1;
        Addresses[1] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING2;
        Addresses[2] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING_RFC;
        Addresses[3] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING_RFC + 4;
        Addresses[4] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING3;
        Addresses[5] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING4;
        Addresses[6] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING5;
        Addresses[7] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING6;
        Addresses[8] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING8;
        Addresses[9] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING9;
        Addresses[10] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING10;
        Addresses[11] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING12;
        Addresses[12] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING21;
        return PHP_HW_SMN_DDR4_TIMING_REGISTERS;
    }

    Addresses[0] = Package->MemoryChannel + PH_AMD_UMC_CONFIGURATION;
    Addresses[1] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING1;
    Addresses[2] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING2;

    for (ULONG i = 0; i < 4; i++)
        Addresses[3 + i] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING_RFC + i * 4;

    Addresses[7] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING3;
    Addresses[8] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING4;
    Addresses[9] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING5;
    Addresses[10] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING6;
    Addresses[11] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING8;
    Addresses[12] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING9;
    Addresses[13] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING10;
    Addresses[14] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING12;
    Addresses[15] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING21;

    for (ULONG i = 0; i < 4; i++)
        Addresses[16 + i] = Package->MemoryChannel + PH_AMD_UMC_DRAM_TIMING_RFCSB + i * 4;

    return PHP_HW_SMN_TIMING_REGISTERS;
}

/**
 * A field of a timing register.
 *
 * \return The field, or 0 when the register was not read.
 */
static ULONG PhpHwSmnTimingField(
    _In_ PKPH_HW_VALUE32 Value,
    _In_ ULONG Shift,
    _In_ ULONG Mask
    )
{
    if (!NT_SUCCESS(Value->Status))
        return 0;

    return (Value->Value >> Shift) & Mask;
}

/**
 * Decodes the timings of a channel. A register not answered leaves them for a
 * later read; a secondary register that failed leaves its fields 0.
 *
 * \param Count The number of registers PhpHwSmnTimingAddresses listed.
 */
static VOID PhpHwSmnDecodeTimings(
    _Inout_ PPHP_HW_SMN_PACKAGE Package,
    _In_ ULONG DramConfiguration,
    _In_ ULONG Count,
    _In_reads_(Count) PKPH_HW_VALUE32 Values
    )
{
    BOOLEAN ddr5 = PhAmdUmcIsDdr5Layout(&PhpHwSmnIdentity);
    ULONG primary = PHP_HW_SMN_PRIMARY_REGISTERS;
    ULONG refresh = 0;
    ULONG refreshIndex = ULONG_MAX;
    PULONG secondary;

    if (!ddr5)
        primary = PHP_HW_SMN_DDR4_PRIMARY_REGISTERS;

    for (ULONG i = 0; i < Count; i++)
    {
        if (Values[i].Status == STATUS_RETRY || Values[i].Status == STATUS_DEVICE_NOT_READY)
            return;
        if (i < primary && !NT_SUCCESS(Values[i].Status))
        {
            Package->TimingsPending = FALSE;
            return;
        }
    }

    Package->TimingsPending = FALSE;

    if (!ddr5)
    {
        // An unused refresh register reads the reset value 21060138h.
        ULONG refreshValue = Values[2].Value;

        if (refreshValue == 0x21060138)
            refreshValue = Values[3].Value;

        memset(&Package->Timings, 0, sizeof(PH_HW_MEMORY_TIMINGS));
        Package->Timings.CasLatency = Values[0].Value & 0x3F;
        Package->Timings.RowActive = (Values[0].Value >> 8) & 0x7F;
        Package->Timings.RasToCasDelay = (Values[0].Value >> 16) & 0x3F;
        Package->Timings.RowCycle = Values[1].Value & 0xFF;
        Package->Timings.RowPrecharge = (Values[1].Value >> 16) & 0x3F;
        Package->Timings.CommandRate = (DramConfiguration & (1UL << 10)) ? 2 : 1;
        Package->Timings.GearDownValid = TRUE;
        Package->Timings.GearDown = !!(DramConfiguration & (1UL << 11));

        secondary = Package->Timings.Secondary;
        secondary[PhHwMemoryTimingRcdWrite] = (Values[0].Value >> 24) & 0x3F;
        secondary[PhHwMemoryTimingRrdS] = PhpHwSmnTimingField(&Values[4], 0, 0x1F);
        secondary[PhHwMemoryTimingRrdL] = PhpHwSmnTimingField(&Values[4], 8, 0x1F);
        secondary[PhHwMemoryTimingRtp] = PhpHwSmnTimingField(&Values[4], 24, 0x1F);
        secondary[PhHwMemoryTimingFaw] = PhpHwSmnTimingField(&Values[5], 0, 0x7F);
        secondary[PhHwMemoryTimingCwl] = PhpHwSmnTimingField(&Values[6], 0, 0x3F);
        secondary[PhHwMemoryTimingWtrS] = PhpHwSmnTimingField(&Values[6], 8, 0x1F);
        secondary[PhHwMemoryTimingWtrL] = PhpHwSmnTimingField(&Values[6], 16, 0x7F);
        secondary[PhHwMemoryTimingWr] = PhpHwSmnTimingField(&Values[7], 0, 0x7F);
        secondary[PhHwMemoryTimingRdRdDd] = PhpHwSmnTimingField(&Values[8], 0, 0xF);
        secondary[PhHwMemoryTimingRdRdSd] = PhpHwSmnTimingField(&Values[8], 8, 0xF);
        secondary[PhHwMemoryTimingRdRdSc] = PhpHwSmnTimingField(&Values[8], 16, 0xF);
        secondary[PhHwMemoryTimingRdRdDlr] = PhpHwSmnTimingField(&Values[8], 20, 0xF);
        secondary[PhHwMemoryTimingRdRdScL] = PhpHwSmnTimingField(&Values[8], 24, 0xF);
        secondary[PhHwMemoryTimingWrWrDd] = PhpHwSmnTimingField(&Values[9], 0, 0xF);
        secondary[PhHwMemoryTimingWrWrSd] = PhpHwSmnTimingField(&Values[9], 8, 0xF);
        secondary[PhHwMemoryTimingWrWrSc] = PhpHwSmnTimingField(&Values[9], 16, 0xF);
        secondary[PhHwMemoryTimingWrWrDlr] = PhpHwSmnTimingField(&Values[9], 20, 0xF);
        secondary[PhHwMemoryTimingWrWrScL] = PhpHwSmnTimingField(&Values[9], 24, 0x3F);
        secondary[PhHwMemoryTimingWrRd] = PhpHwSmnTimingField(&Values[10], 0, 0xF);
        secondary[PhHwMemoryTimingRdWr] = PhpHwSmnTimingField(&Values[10], 8, 0x1F);
        secondary[PhHwMemoryTimingWrRdDlr] = PhpHwSmnTimingField(&Values[10], 16, 0x1F);
        secondary[PhHwMemoryTimingRefi] = PhpHwSmnTimingField(&Values[11], 0, 0xFFFF);
        secondary[PhHwMemoryTimingXp] = PhpHwSmnTimingField(&Values[12], 0, 0x3F);
        secondary[PhHwMemoryTimingCpded] = PhpHwSmnTimingField(&Values[12], 16, 0xF);
        secondary[PhHwMemoryTimingCke] = PhpHwSmnTimingField(&Values[12], 24, 0x1F);

        if (refreshValue != 0x21060138)
        {
            Package->Timings.RefreshCycle = refreshValue & 0x7FF;
            secondary[PhHwMemoryTimingRfc2] = (refreshValue >> 11) & 0x7FF;
            secondary[PhHwMemoryTimingRfc4] = (refreshValue >> 22) & 0x3FF;
        }

        Package->TimingsValid = Package->Timings.CasLatency != 0;
        return;
    }

    if ((Values[0].Value & 0x7) != 1)
        return;

    // An unused refresh register reads zero or the reset value 00C00138h.
    for (ULONG i = 0; i < 4; i++)
    {
        if (Values[3 + i].Value && Values[3 + i].Value != 0x00C00138)
        {
            refresh = Values[3 + i].Value & 0xFFFF;
            refreshIndex = i;
            break;
        }
    }

    memset(&Package->Timings, 0, sizeof(PH_HW_MEMORY_TIMINGS));
    Package->Timings.CasLatency = Values[1].Value & 0x3F;
    Package->Timings.RasToCasDelay = (Values[1].Value >> 16) & 0x3F;
    Package->Timings.RowActive = (Values[1].Value >> 8) & 0x7F;
    Package->Timings.RowPrecharge = (Values[2].Value >> 16) & 0x3F;
    Package->Timings.RowCycle = Values[2].Value & 0xFF;
    Package->Timings.RefreshCycle = refresh;
    Package->Timings.CommandRate = (DramConfiguration & (1UL << 17)) ? 2 : 1;
    Package->Timings.GearDownValid = TRUE;
    Package->Timings.GearDown = !!(DramConfiguration & (1UL << 18));

    secondary = Package->Timings.Secondary;
    secondary[PhHwMemoryTimingRcdWrite] = (Values[1].Value >> 24) & 0x3F;
    secondary[PhHwMemoryTimingRrdS] = PhpHwSmnTimingField(&Values[7], 0, 0x1F);
    secondary[PhHwMemoryTimingRrdL] = PhpHwSmnTimingField(&Values[7], 8, 0x1F);
    secondary[PhHwMemoryTimingRtp] = PhpHwSmnTimingField(&Values[7], 24, 0x1F);
    secondary[PhHwMemoryTimingFaw] = PhpHwSmnTimingField(&Values[8], 0, 0xFF);
    secondary[PhHwMemoryTimingCwl] = PhpHwSmnTimingField(&Values[9], 0, 0x3F);
    secondary[PhHwMemoryTimingWtrS] = PhpHwSmnTimingField(&Values[9], 8, 0x1F);
    secondary[PhHwMemoryTimingWtrL] = PhpHwSmnTimingField(&Values[9], 16, 0x7F);
    secondary[PhHwMemoryTimingWr] = PhpHwSmnTimingField(&Values[10], 0, 0xFF);
    secondary[PhHwMemoryTimingRdRdDd] = PhpHwSmnTimingField(&Values[11], 0, 0xF);
    secondary[PhHwMemoryTimingRdRdSd] = PhpHwSmnTimingField(&Values[11], 8, 0xF);
    secondary[PhHwMemoryTimingRdRdSc] = PhpHwSmnTimingField(&Values[11], 16, 0xF);
    secondary[PhHwMemoryTimingRdRdScL] = PhpHwSmnTimingField(&Values[11], 24, 0x3F);
    secondary[PhHwMemoryTimingWrWrDd] = PhpHwSmnTimingField(&Values[12], 0, 0xF);
    secondary[PhHwMemoryTimingWrWrSd] = PhpHwSmnTimingField(&Values[12], 8, 0xF);
    secondary[PhHwMemoryTimingWrWrSc] = PhpHwSmnTimingField(&Values[12], 16, 0xF);
    secondary[PhHwMemoryTimingWrWrScL] = PhpHwSmnTimingField(&Values[12], 24, 0x3F);
    secondary[PhHwMemoryTimingWrRd] = PhpHwSmnTimingField(&Values[13], 0, 0xF);
    secondary[PhHwMemoryTimingRdWr] = PhpHwSmnTimingField(&Values[13], 8, 0x3F);
    secondary[PhHwMemoryTimingRefi] = PhpHwSmnTimingField(&Values[14], 0, 0xFFFF);
    secondary[PhHwMemoryTimingXp] = PhpHwSmnTimingField(&Values[15], 0, 0x3F);
    secondary[PhHwMemoryTimingCpded] = PhpHwSmnTimingField(&Values[15], 16, 0x1F);
    secondary[PhHwMemoryTimingCke] = PhpHwSmnTimingField(&Values[15], 24, 0x1F);

    if (refreshIndex != ULONG_MAX)
    {
        secondary[PhHwMemoryTimingRfc2] = (Values[3 + refreshIndex].Value >> 16) & 0xFFFF;
        secondary[PhHwMemoryTimingRfcSb] = PhpHwSmnTimingField(&Values[16 + refreshIndex], 0, 0x7FF);
    }

    Package->TimingsValid = Package->Timings.CasLatency != 0;
}

/**
 * Reads a package's planned items, with the memory controller's turn when it
 * is due: its configuration (and the timings still pending), or the
 * channel search while no channel is known. A CCD slot or a configuration not
 * judged yet that does not decode on PHP_HW_SMN_JUDGE_LIMIT answers in a row
 * gives up.
 *
 * \param Package The package.
 * \param ItemMask The items to read besides the memory controller's: the temperatures and the planes the pass asks for.
 * \param Memory The memory controller's turn.
 * \param Further Further addresses whose answers the caller judges.
 * \param FurtherCount The number of further addresses.
 * \param FurtherValues Receives the answer of each further address; see
 * PhpHwSmnReadPackage.
 * \param Values Receives a value per item; see PhpHwSmnReadPackage.
 * \param Status Receives the status of the call.
 * \return The bits of the items that gave a value.
 */
static ULONG PhpHwSmnReadWithMemory(
    _Inout_ PPHP_HW_SMN_PACKAGE Package,
    _In_ ULONG ItemMask,
    _In_ BOOLEAN Memory,
    _In_reads_opt_(FurtherCount) PCULONG Further,
    _In_ ULONG FurtherCount,
    _Out_writes_opt_(FurtherCount) PKPH_HW_VALUE32 FurtherValues,
    _Out_writes_(PHP_HW_SMN_ITEMS) PULONG Values,
    _Out_ PNTSTATUS Status
    )
{
    PPHP_HW_SMN_ITEM memoryItem = &Package->Items[PHP_HW_SMN_MEMORY];
    ULONG64 now = PHP_HW_BACKOFF_NOW();
    ULONG extra[PHP_HW_SMN_MAX_EXTRA];
    KPH_HW_VALUE32 extraValues[PHP_HW_SMN_MAX_EXTRA];
    ULONG extraCount = 0;
    BOOLEAN search = FALSE;
    BOOLEAN timings = FALSE;
    ULONG answered;
    FLOAT mhz;
    FLOAT dataRate;
    FLOAT celsius;

    if (Memory && Package->ChannelSearch)
    {
        extraCount = PhpHwSmnSearchAddresses(extra);
        search = TRUE;
    }
    else if (Memory && memoryItem->Address && !memoryItem->Disabled && PhHwBackoffDue(&memoryItem->Retry, now))
    {
        ItemMask |= 1UL << PHP_HW_SMN_MEMORY;

        if (Package->TimingsPending)
        {
            extraCount = PhpHwSmnTimingAddresses(Package, extra);
            timings = TRUE;
        }
    }

    for (ULONG i = 0; i < FurtherCount; i++)
        extra[extraCount + i] = Further[i];

    answered = PhpHwSmnReadPackage(Package, ItemMask, extra, extraCount + FurtherCount, Values, extraValues, Status);

    for (ULONG i = 0; i < FurtherCount; i++)
        FurtherValues[i] = extraValues[extraCount + i];

    if (*Status == STATUS_RETRY)
        return 0;

    for (ULONG j = 0; j < PhpHwSmnCcdCount; j++)
    {
        PPHP_HW_SMN_ITEM item = &Package->Items[1 + j];

        if (!(Package->CcdUnjudged & answered & (1UL << (1 + j))))
            continue;

        if (PhAmdTccdToCelsius(Values[1 + j], &celsius))
        {
            Package->CcdUnjudged &= ~(1UL << (1 + j));
            item->Undecoded = 0;
        }
        else if (++item->Undecoded >= PHP_HW_SMN_JUDGE_LIMIT)
        {
            item->Undecoded = 0;
            PhHwBackoffFail(&item->Retry, now);
        }
    }

    if (search)
        PhpHwSmnTakeChannel(Package, extraValues);

    if (answered & (1UL << PHP_HW_SMN_MEMORY))
    {
        if (PhAmdDramConfigurationToMhz(Values[PHP_HW_SMN_MEMORY], &PhpHwSmnIdentity, &mhz, &dataRate))
        {
            Package->MemoryUnjudged = FALSE;
            memoryItem->Undecoded = 0;
            PhHwBackoffReset(&memoryItem->Retry);
            Package->MemoryClockMhz = mhz;
            Package->MemoryDataRate = dataRate;
            Package->MemoryValid = TRUE;

            if (timings)
                PhpHwSmnDecodeTimings(Package, Values[PHP_HW_SMN_MEMORY], extraCount, extraValues);
        }
        else if (Package->MemoryUnjudged && ++memoryItem->Undecoded >= PHP_HW_SMN_JUDGE_LIMIT)
        {
            memoryItem->Undecoded = 0;
            PhHwBackoffFail(&memoryItem->Retry, now);
        }
    }

    if (memoryItem->Disabled || !PhHwBackoffDue(&memoryItem->Retry, now))
    {
        // The timings are read again with the configuration.
        if (Package->TimingsValid && !memoryItem->Disabled)
            Package->TimingsPending = TRUE;

        Package->MemoryValid = FALSE;
        Package->TimingsValid = FALSE;
    }

    return answered;
}

/**
 * Splits the root complexes evenly over the packages in bus order; when they do not split evenly, the first package
 * takes the first.
 */
static VOID PhpHwSmnAssignRootComplexes(
    VOID
    )
{
    ULONG roots[PHP_HW_SMN_MAX_ROOTS];

    PhpHwSmnRootCount = PhpHwEnumeratePciFunctions(
        PHP_HW_SMN_AMD_VENDOR_ID,
        PHP_HW_SMN_HYGON_VENDOR_ID,
        PHP_HW_SMN_HOST_BRIDGE_CLASS,
        NULL,
        0,
        TRUE,
        roots,
        RTL_NUMBER_OF(roots)
        );

    if (!PhpHwSmnRootCount)
        return;

    if (PhpHwSmnRootCount % PhpHwPackageCount == 0)
    {
        ULONG step = PhpHwSmnRootCount / PhpHwPackageCount;

        for (ULONG i = 0; i < PhpHwPackageCount; i++)
        {
            PhpHwSmnPackages[i].HasRoot = TRUE;
            PhpHwSmnPackages[i].Locator = roots[i * step];
            PhpHwSmnPackages[i].RootCount = step;

            if (step > 1)
                PhpHwSmnPackages[i].SecondLocator = roots[i * step + 1];
        }
    }
    else
    {
        PhpHwSmnPackages[0].HasRoot = TRUE;
        PhpHwSmnPackages[0].Locator = roots[0];
        PhpHwSmnPackages[0].RootCount = 1;
    }
}

/**
 * Identifies the root complex of the first package and plans every package: the temperatures, the CCD slots that are
 * populated and the memory channel. Called once a session.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED for a machine or processor the collector does not serve, or the
 * status of the identify call.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwSmnProbe(
    VOID
    )
{
    NTSTATUS status;
    PPH_STRING brand;
    BOOLEAN planes;
    BOOLEAN board = FALSE;

    if (PhpHwQueryMachine() == IMAGE_FILE_MACHINE_ARM64 || !PhpHwPackageCount)
        return STATUS_NOT_SUPPORTED;

    PhpHwSmnPackages = PhAllocateZero(sizeof(PHP_HW_SMN_PACKAGE) * PhpHwPackageCount);
    PhpHwSmnPasses = 0;

    for (ULONG i = 0; i < PhpHwPackageCount; i++)
    {
        PhpHwSmnPackages[i].CoreRailIndex = ULONG_MAX;
        PhpHwSmnPackages[i].SocRailIndex = ULONG_MAX;
        PhpHwSmnPackages[i].CoreCurrentIndex = ULONG_MAX;
        PhpHwSmnPackages[i].SocCurrentIndex = ULONG_MAX;

        for (ULONG side = 0; side < 2; side++)
        {
            for (ULONG n = 0; n < PHP_HW_SMN_DIODES; n++)
                PhpHwSmnPackages[i].DiodeIndex[side][n] = ULONG_MAX;
        }
    }

    PhpHwSmnAssignRootComplexes();

    if (!PhpHwSmnPackages[0].HasRoot)
        return STATUS_NOT_SUPPORTED;

    // The identity of the processor comes from the script, so this family does not depend on cpu.
    status = KphHwSmnIdentify(PhpHwSmnPackages[0].Locator, &PhpHwSmnRootIdentity);

    if (!NT_SUCCESS(status))
        return status;

    memset(&PhpHwSmnIdentity, 0, sizeof(PH_CPU_IDENTITY));

    if (PhpHwSmnRootIdentity.Vendor == PHP_HW_SMN_HYGON_VENDOR_ID)
        memcpy(PhpHwSmnIdentity.Vendor, "HygonGenuine", 12);
    else
        memcpy(PhpHwSmnIdentity.Vendor, "AuthenticAMD", 12);
    PhpHwSmnIdentity.DisplayFamily = (USHORT)PhpHwSmnRootIdentity.Family;
    PhpHwSmnIdentity.DisplayModel = (UCHAR)PhpHwSmnRootIdentity.Model;
    PhpHwSmnIdentity.Stepping = (UCHAR)PhpHwSmnRootIdentity.Stepping;

    if (PhpHwSmnIdentity.DisplayFamily >= 0x17)
        PhpHwSmnClass = PhpHwSmnZen;
    else if (PhpHwSmnIdentity.DisplayFamily == 0x15 && PhpHwSmnIdentity.DisplayModel >= 0x60 && PhpHwSmnIdentity.DisplayModel <= 0x7F)
        PhpHwSmnClass = PhpHwSmn15h;
    else
        return STATUS_NOT_SUPPORTED;

    if (PhpHwSmnClass == PhpHwSmnZen)
    {
        if (!PhAmdTccdAddressRange(&PhpHwSmnIdentity, &PhpHwSmnCcdBase, &PhpHwSmnCcdCount))
        {
            PhpHwSmnCcdBase = 0;
            PhpHwSmnCcdCount = 0;
        }

        PhpHwSmnDiodes = PhAmdTmonAddressRange(
            &PhpHwSmnIdentity,
            &PhpHwSmnDiodeMaskAddress[0],
            &PhpHwSmnDiodeMaskAddress[1],
            &PhpHwSmnDiodeBase[0],
            &PhpHwSmnDiodeBase[1],
            &PhpHwSmnDiodeFormat
            );

        if (!PhAmdUmcChannelCount(&PhpHwSmnIdentity, &PhpHwSmnChannelCount))
            PhpHwSmnChannelCount = 0;

        PhpHwSmnCcdCount = min(PhpHwSmnCcdCount, PH_HW_MAX_CCD);
        PhpHwSmnChannelCount = min(PhpHwSmnChannelCount, PHP_HW_SMN_MAX_CHANNELS);

        if (brand = PhpHwQueryProcessorName())
        {
            PhpHwSmnTctlOffset = PhAmdTctlOffset(&PhpHwSmnIdentity, &brand->sr);
            PhDereferenceObject(brand);
        }
    }

    // Roots that do not divide evenly by the packages leave unknown which root is which node.
    planes = PhpHwSmnClass == PhpHwSmnZen && !(PhpHwSmnRootCount > 1 && PhpHwSmnRootCount % PhpHwPackageCount);

    // The probe reads every CCD slot and searches the memory channels in one call; a slot whose valid bit is clear is
    // not populated. A found channel's configuration and timings are a second call.
    for (ULONG i = 0; i < PhpHwPackageCount; i++)
    {
        PPHP_HW_SMN_PACKAGE package = &PhpHwSmnPackages[i];
        ULONG values[PHP_HW_SMN_ITEMS];
        ULONG coreAddress;
        ULONG socAddress;
        BOOLEAN coreOnSecondRoot;

        if (!package->HasRoot)
            continue;

        if (PhpHwSmnClass == PhpHwSmnZen)
        {
            package->Items[PHP_HW_SMN_TEMPERATURE].Address = PH_AMD_SMN_THM_TCON_CUR_TMP;

            for (ULONG j = 0; j < PhpHwSmnCcdCount; j++)
            {
                package->Items[1 + j].Address = PhpHwSmnCcdBase + j * 4;
                package->CcdUnjudged |= 1UL << (1 + j);
            }

            package->ChannelSearch = PhpHwSmnChannelCount != 0;
        }
        else
        {
            package->Items[PHP_HW_SMN_TEMPERATURE].Address = PH_AMD_D0F0XBC_REPORTED_TEMP_CTRL;
        }

        if (planes && PhAmdSviPlaneAddresses(&PhpHwSmnIdentity, package->RootCount, &coreAddress, &socAddress, &coreOnSecondRoot))
        {
            package->Items[PHP_HW_SMN_SVI_TFN].Address = PH_AMD_SMN_SVI_TFN;
            package->Items[PHP_HW_SMN_SVI_SOC].Address = socAddress;

            if (coreOnSecondRoot)
            {
                package->SecondItems[PHP_HW_SMN_SECOND_TFN].Address = PH_AMD_SMN_SVI_TFN;
                package->SecondItems[PHP_HW_SMN_SECOND_CORE].Address = coreAddress;
            }
            else
            {
                package->Items[PHP_HW_SMN_SVI_CORE].Address = coreAddress;
            }

            if (!board)
            {
                PhpHwSmnSviBoard = PhpHwSmnSviMatchBoard();
                board = TRUE;
            }
        }

        PhpHwSmnReadWithMemory(package, (1UL << PHP_HW_SMN_MEMORY) - 1, TRUE, NULL, 0, NULL, values, &status);

        if (package->Items[PHP_HW_SMN_MEMORY].Address)
            PhpHwSmnReadWithMemory(package, 0, TRUE, NULL, 0, NULL, values, &status);
    }

    return STATUS_SUCCESS;
}

/**
 * Reads and publishes the temperatures of every package, one call a package; every PHP_HW_SMN_MEMORY_INTERVAL passes
 * the memory controller rides in it.
 *
 * \return STATUS_RETRY when every call met contention, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwSmnPass(
    VOID
    )
{
    BOOLEAN answered = FALSE;
    BOOLEAN retried = FALSE;
    BOOLEAN memory;

    memory = ++PhpHwSmnPasses % PHP_HW_SMN_MEMORY_INTERVAL == 0;

    for (ULONG i = 0; i < PhpHwPackageCount; i++)
    {
        PPHP_HW_SMN_PACKAGE package = &PhpHwSmnPackages[i];
        PPH_HW_PACKAGE_SENSOR sensor = &PhpHwPackageSensors[i];
        PPHP_HW_SMN_ITEM memoryItem = &package->Items[PHP_HW_SMN_MEMORY];
        PPHP_HW_SMN_ITEM secondCore = &package->SecondItems[PHP_HW_SMN_SECOND_CORE];
        ULONG values[PHP_HW_SMN_ITEMS];
        ULONG secondValues[PHP_HW_SMN_SECOND_ITEMS];
        ULONG owned = 0;
        ULONG valid = 0;
        ULONG ccdValidMask = 0;
        ULONG coreBits = (1UL << PHP_HW_SMN_SVI_TFN) | (1UL << PHP_HW_SMN_SVI_CORE);
        ULONG socBits = (1UL << PHP_HW_SMN_SVI_TFN) | (1UL << PHP_HW_SMN_SVI_SOC);
        ULONG sviMask = 0;
        ULONG secondMask = 0;
        ULONG secondGot = 0;
        FLOAT coreFactor = 0.0f;
        FLOAT socFactor = 0.0f;
        ULONG diodes[2 * PHP_HW_SMN_DIODES];
        KPH_HW_VALUE32 diodeValues[2 * PHP_HW_SMN_DIODES];
        UCHAR diodeSide[2 * PHP_HW_SMN_DIODES];
        UCHAR diodeReading[2 * PHP_HW_SMN_DIODES]; // PHP_HW_SMN_DIODE_MASK for the side's mask
        ULONG diodeAsked[2] = { 0 };
        ULONG diodeCount = 0;
        BOOLEAN diodesOpen = FALSE;
        ULONG got;
        NTSTATUS status;
        NTSTATUS secondStatus;
        FLOAT celsius;

        if (!package->HasRoot)
            continue;

        for (ULONG j = 0; j < PHP_HW_SMN_MEMORY; j++)
        {
            if (package->Items[j].Address && !package->Items[j].Disabled)
                owned |= j ? PH_HW_CAP_CCD_TEMP : PH_HW_CAP_PACKAGE_TEMP;
        }

        if (package->ChannelSearch || (memoryItem->Address && !memoryItem->Disabled))
            owned |= PH_HW_CAP_MEMORY_CLOCK | PH_HW_CAP_MEMORY_TIMINGS;

        if (package->Items[PHP_HW_SMN_SVI_CORE].Address && PhpHwSmnSviWanted(i, PhHwSmuIdCoreRail, package->CoreRailIndex))
            sviMask |= coreBits;
        if (secondCore->Address && PhpHwSmnSviWanted(i, PhHwSmuIdCoreRail, package->CoreRailIndex))
            secondMask = (1UL << PHP_HW_SMN_SECOND_TFN) | (1UL << PHP_HW_SMN_SECOND_CORE);
        if (package->Items[PHP_HW_SMN_SVI_SOC].Address && PhpHwSmnSviWanted(i, PhHwSmuIdSocRail, package->SocRailIndex))
            sviMask |= socBits;

        for (ULONG side = 0; PhpHwSmnDiodes && side < 2; side++)
        {
            ULONG64 now = PHP_HW_BACKOFF_NOW();

            if (package->DiodeState[side] == PhpHwSmnDiodeUnread)
            {
                diodes[diodeCount] = PhpHwSmnDiodeMaskAddress[side];
                diodeSide[diodeCount] = (UCHAR)side;
                diodeReading[diodeCount] = PHP_HW_SMN_DIODE_MASK;
                diodeCount++;
                diodesOpen = TRUE;
            }
            else if (package->DiodeState[side] == PhpHwSmnDiodeRead)
            {
                diodesOpen = TRUE;

                for (ULONG n = 0; n < PHP_HW_SMN_DIODES; n++)
                {
                    PPHP_HW_SMN_ITEM item = &package->Diodes[side][n];

                    if (!(package->DiodeMask[side] & (1UL << n)) || item->Disabled ||
                        !PhHwBackoffDue(&item->Retry, now))
                    {
                        continue;
                    }

                    diodes[diodeCount] = item->Address;
                    diodeSide[diodeCount] = (UCHAR)side;
                    diodeReading[diodeCount] = (UCHAR)n;
                    diodeCount++;
                    diodeAsked[side] |= 1UL << n;
                }
            }
        }

        if (!owned && !sviMask && !secondMask && !diodesOpen)
            continue;

        got = PhpHwSmnReadWithMemory(
            package,
            ((1UL << PHP_HW_SMN_MEMORY) - 1) | sviMask,
            memory,
            diodes,
            diodeCount,
            diodeValues,
            values,
            &status
            );

        if (status == STATUS_RETRY)
            retried = TRUE;
        else
            answered = TRUE;

        if (secondMask)
        {
            secondGot = PhpHwSmnReadSecondRoot(package, secondMask, secondValues, &secondStatus);

            if (secondStatus == STATUS_RETRY)
                retried = TRUE;
            else
                answered = TRUE;
        }

        for (ULONG k = 0; status != STATUS_RETRY && k < diodeCount; k++)
        {
            ULONG side = diodeSide[k];
            ULONG n = diodeReading[k];
            PKPH_HW_VALUE32 answer = &diodeValues[k];

            if (n == PHP_HW_SMN_DIODE_MASK)
            {
                if (answer->Status == STATUS_RETRY)
                    continue;

                if (answer->Status == STATUS_DEVICE_NOT_READY)
                {
                    if (++package->DiodeNotReady[side] >= PHP_HW_SMN_JUDGE_LIMIT)
                        package->DiodeState[side] = PhpHwSmnDiodeEnded;
                }
                else if (!NT_SUCCESS(answer->Status) || !answer->Value)
                {
                    package->DiodeState[side] = PhpHwSmnDiodeEnded;
                }
                else
                {
                    package->DiodeMask[side] = answer->Value;
                    package->DiodeState[side] = PhpHwSmnDiodeRead;

                    for (ULONG j = 0; j < PHP_HW_SMN_DIODES; j++)
                    {
                        if (answer->Value & (1UL << j))
                            package->Diodes[side][j].Address = PhpHwSmnDiodeBase[side] + j * 4;
                    }
                }
            }
            else
            {
                PPHP_HW_SMN_ITEM item = &package->Diodes[side][n];
                PULONG index = &package->DiodeIndex[side][n];

                if (PhpHwSmnApplyStatus(item, answer->Status) &&
                    PhAmdTmonToCelsius(answer->Value, PhpHwSmnDiodeFormat, &celsius))
                {
                    PhHwBackoffReset(&item->Retry);

                    if (*index == ULONG_MAX)
                    {
                        PH_FORMAT format[2];
                        WCHAR name[PH_HW_NAMED_SENSOR_NAME_LENGTH];
                        PWSTR prefix = L"Thermal diode L";

                        if (side)
                            prefix = L"Thermal diode R";

                        PhInitFormatS(&format[0], prefix);
                        PhInitFormatU(&format[1], n);
                        PhFormatToBuffer(format, RTL_NUMBER_OF(format), name, sizeof(name), NULL);
                        *index = PhpHwAddNamedSensor(
                            PhHwNamedSensorSmuTemperature,
                            i,
                            PHP_HW_SMN_DIODE_ID + side * PHP_HW_SMN_DIODES + n,
                            name
                            );
                    }

                    PhpHwSetNamedSensor(*index, TRUE, celsius);
                }
                else
                {
                    PhpHwSetNamedSensor(*index, FALSE, 0.0f);
                }
            }
        }

        // No value for a reading not asked, or for any after contention.
        for (ULONG side = 0; PhpHwSmnDiodes && side < 2; side++)
        {
            for (ULONG n = 0; n < PHP_HW_SMN_DIODES; n++)
            {
                if (status == STATUS_RETRY || !(diodeAsked[side] & (1UL << n)))
                    PhpHwSetNamedSensor(package->DiodeIndex[side][n], FALSE, 0.0f);
            }
        }

        if (got & (1UL << PHP_HW_SMN_SVI_TFN))
            package->SviTfn[0] = values[PHP_HW_SMN_SVI_TFN];
        if (got & (1UL << PHP_HW_SMN_SVI_CORE))
            package->CoreTelemetry = values[PHP_HW_SMN_SVI_CORE];
        if (got & (1UL << PHP_HW_SMN_SVI_SOC))
            package->SocTelemetry = values[PHP_HW_SMN_SVI_SOC];
        if (secondGot & (1UL << PHP_HW_SMN_SECOND_TFN))
            package->SviTfn[1] = secondValues[PHP_HW_SMN_SECOND_TFN];
        if (secondGot & (1UL << PHP_HW_SMN_SECOND_CORE))
            package->CoreTelemetry = secondValues[PHP_HW_SMN_SECOND_CORE];

        if (PhpHwSmnSviBoard)
        {
            coreFactor = PhpHwSmnSviBoard->CoreFactor;
            socFactor = PhpHwSmnSviBoard->SocFactor;
        }

        if (sviMask & (1UL << PHP_HW_SMN_SVI_CORE))
        {
            PhpHwSmnSviPublish(
                i,
                &package->Items[PHP_HW_SMN_SVI_CORE],
                (got & coreBits) == coreBits,
                values[PHP_HW_SMN_SVI_TFN],
                values[PHP_HW_SMN_SVI_CORE],
                PHP_HW_SMN_CORE_RAIL_ID,
                L"Core rail",
                coreFactor,
                &package->CoreRailIndex,
                &package->CoreCurrentIndex
                );
        }

        if (secondMask)
        {
            PhpHwSmnSviPublish(
                i,
                secondCore,
                secondGot == secondMask,
                secondValues[PHP_HW_SMN_SECOND_TFN],
                secondValues[PHP_HW_SMN_SECOND_CORE],
                PHP_HW_SMN_CORE_RAIL_ID,
                L"Core rail",
                coreFactor,
                &package->CoreRailIndex,
                &package->CoreCurrentIndex
                );
        }

        if (sviMask & (1UL << PHP_HW_SMN_SVI_SOC))
        {
            PhpHwSmnSviPublish(
                i,
                &package->Items[PHP_HW_SMN_SVI_SOC],
                (got & socBits) == socBits,
                values[PHP_HW_SMN_SVI_TFN],
                values[PHP_HW_SMN_SVI_SOC],
                PHP_HW_SMN_SOC_RAIL_ID,
                L"SoC rail",
                socFactor,
                &package->SocRailIndex,
                &package->SocCurrentIndex
                );
        }

        if (got & (1UL << PHP_HW_SMN_TEMPERATURE))
        {
            BOOLEAN decoded = PhpHwSmnClass == PhpHwSmnZen ?
                PhAmdTctlToCelsius(values[PHP_HW_SMN_TEMPERATURE], &celsius) :
                PhAmdReportedTempCtrlToCelsius(values[PHP_HW_SMN_TEMPERATURE], &PhpHwSmnIdentity, &celsius);

            if (decoded)
            {
                PhHwBackoffReset(&package->Items[PHP_HW_SMN_TEMPERATURE].Retry);
                sensor->Temperature = celsius - PhpHwSmnTctlOffset;
                valid |= PH_HW_CAP_PACKAGE_TEMP;
            }
        }

        for (ULONG j = 0; j < PhpHwSmnCcdCount; j++)
        {
            if (!(got & (1UL << (1 + j))) || !PhAmdTccdToCelsius(values[1 + j], &celsius))
                continue;

            PhHwBackoffReset(&package->Items[1 + j].Retry);
            sensor->CcdTemperature[j] = celsius;

            if (!ccdValidMask || celsius > sensor->MaxCoreTemperature)
                sensor->MaxCoreTemperature = celsius;

            ccdValidMask |= 1UL << j;
            valid |= PH_HW_CAP_CCD_TEMP;
        }

        sensor->CcdValidMask = ccdValidMask;

        // The SMU's or HSMP's memory clock of its last pass takes the UMC's place; the UMC's last decode stands between turns.
        if (PhpHwSmuQueryMemoryClock(i, &celsius) || PhpHwHsmpQueryMemoryClock(i, &celsius))
        {
            sensor->MemoryClockMhz = celsius;
            sensor->MemoryDataRate = celsius * 2.0f;
            owned |= PH_HW_CAP_MEMORY_CLOCK;
            valid |= PH_HW_CAP_MEMORY_CLOCK;
        }
        else if (package->MemoryValid)
        {
            sensor->MemoryClockMhz = package->MemoryClockMhz;
            sensor->MemoryDataRate = package->MemoryDataRate;
            valid |= PH_HW_CAP_MEMORY_CLOCK;
        }

        if (package->TimingsValid)
        {
            sensor->MemoryTimings = package->Timings;
            valid |= PH_HW_CAP_MEMORY_TIMINGS;
        }

        // Only the bits this collector owns are replaced; the others belong to cpu.
        WriteULongRelease(&sensor->Valid, (ReadULongAcquire(&sensor->Valid) & ~owned) | (valid & owned));
    }

    return retried && !answered ? STATUS_RETRY : STATUS_SUCCESS;
}

/**
 * Retrieves the root complex this session assigned to a package, for smu and hsmp.
 *
 * \param Package The package.
 * \param Locator Receives the root complex.
 * \return TRUE when the package has one.
 */
_Success_(return)
BOOLEAN PhpHwSmnQueryRoot(
    _In_ ULONG Package,
    _Out_ PULONG Locator
    )
{
    if (!PhpHwSmnPackages || Package >= PhpHwPackageCount || !PhpHwSmnPackages[Package].HasRoot)
        return FALSE;

    *Locator = PhpHwSmnPackages[Package].Locator;
    return TRUE;
}

/**
 * Ends the session: the plan and the root complexes are found again at the next probe.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwSmnEnd(
    VOID
    )
{
    if (PhpHwSmnPackages)
    {
        PhFree(PhpHwSmnPackages);
        PhpHwSmnPackages = NULL;
    }

    PhpHwSmnClass = PhpHwSmnNone;
    PhpHwSmnRootCount = 0;
    PhpHwSmnCcdBase = 0;
    PhpHwSmnCcdCount = 0;
    PhpHwSmnDiodes = FALSE;
    memset(PhpHwSmnDiodeMaskAddress, 0, sizeof(PhpHwSmnDiodeMaskAddress));
    memset(PhpHwSmnDiodeBase, 0, sizeof(PhpHwSmnDiodeBase));
    PhpHwSmnDiodeFormat = 0;
    PhpHwSmnChannelCount = 0;
    PhpHwSmnTctlOffset = 0.0f;
    PhpHwSmnPasses = 0;
    PhpHwSmnSviBoard = NULL;
}

/**
 * Describes for the report whether the SMU shows a package's rail.
 *
 * \return "has the rail", "has not" or "pending".
 */
static PCWSTR PhpHwSmnSviSmuState(
    _In_ ULONG PackageIndex,
    _In_ ULONG RailId
    )
{
    BOOLEAN has;

    if (!PhpHwSmuQueryRail(PackageIndex, RailId, &has))
        return L"pending";

    return has ? L"has the rail" : L"has not";
}

static CONST PCWSTR PhpHwSmnTimingNames[] =
{
    L"tRCDWR", L"tCWL", L"tRTP", L"tWR", L"tRRDS", L"tRRDL", L"tFAW", L"tWTRS", L"tWTRL", L"tRFC2", L"tRFC4",
    L"tRFCsb", L"tREFI", L"tXP", L"tCKE", L"tCPDED", L"tRDRDSC", L"tRDRDSCL", L"tRDRDDLR", L"tRDRDSD", L"tRDRDDD",
    L"tWRWRSC", L"tWRWRSCL", L"tWRWRDLR", L"tWRWRSD", L"tWRWRDD", L"tRDWRSC", L"tRDWRSCL", L"tRDWRDLR", L"tRDWRSD",
    L"tRDWRDD", L"tWRRDSC", L"tWRRDSCL", L"tWRRDDLR", L"tWRRDSD", L"tWRRDDD", L"tRDWR", L"tWRRD", L"tWRPRE",
    L"tXPDLL", L"tRDPDEN", L"tWRPDEN", L"tPRPDEN", L"tXSR", L"tXSDLL", L"tRFCpb"
};
C_ASSERT(RTL_NUMBER_OF(PhpHwSmnTimingNames) == PhHwMemoryTimingMaximum);

/**
 * Writes the collector's section of the hardware report: the root complexes, the identity, the memory channel and
 * each item's state.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwSmnDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    if (PhpHwSmnClass == PhpHwSmnNone)
    {
        PhAppendFormatStringBuilder(Builder, L"  Root complexes: %lu found\n", PhpHwSmnRootCount);
        return;
    }

    PhAppendFormatStringBuilder(
        Builder,
        L"  Root complexes: %lu found; %04x:%04x, family 0x%lx model 0x%lx stepping 0x%lx\n"
        L"  CCD registers: %lu from 0x%08lx; Tctl offset %.0f\n",
        PhpHwSmnRootCount,
        PhpHwSmnRootIdentity.Vendor,
        PhpHwSmnRootIdentity.Device,
        PhpHwSmnRootIdentity.Family,
        PhpHwSmnRootIdentity.Model,
        PhpHwSmnRootIdentity.Stepping,
        PhpHwSmnCcdCount,
        PhpHwSmnCcdBase,
        PhpHwSmnTctlOffset
        );

    for (ULONG i = 0; i < PhpHwPackageCount; i++)
    {
        PPHP_HW_SMN_PACKAGE package = &PhpHwSmnPackages[i];

        if (!package->HasRoot)
        {
            PhAppendFormatStringBuilder(Builder, L"  Package %lu: no root complex\n", i);
            continue;
        }

        PhAppendFormatStringBuilder(Builder, L"  Package %lu: root complex 0x%06lx\n", i, package->Locator);

        if (package->Items[PHP_HW_SMN_MEMORY].Address)
        {
            PCWSTR timings;

            if (package->TimingsValid)
                timings = L"read";
            else if (package->TimingsPending)
                timings = L"pending";
            else
                timings = L"none";

            PhAppendFormatStringBuilder(
                Builder,
                L"    Memory channel 0x%08lx: %.0f MHz, %.0f MT/s, timings %s\n",
                package->MemoryChannel,
                package->MemoryClockMhz,
                package->MemoryDataRate,
                timings
                );

            if (package->TimingsValid)
            {
                PCWSTR separator = L"    Memory timings: ";
                BOOLEAN any = FALSE;

                for (ULONG j = 0; j < PhHwMemoryTimingMaximum; j++)
                {
                    if (!package->Timings.Secondary[j])
                        continue;

                    PhAppendFormatStringBuilder(Builder, L"%s%s %lu", separator, PhpHwSmnTimingNames[j], package->Timings.Secondary[j]);
                    separator = L", ";
                    any = TRUE;
                }

                if (any)
                    PhAppendStringBuilder2(Builder, L"\n");
            }
        }
        else if (PhpHwSmnChannelCount)
        {
            if (package->ChannelSearch)
                PhAppendStringBuilder2(Builder, L"    Memory channel: searching\n");
            else
                PhAppendStringBuilder2(Builder, L"    Memory channel: none active\n");
        }

        for (ULONG j = 0; j <= PHP_HW_SMN_MEMORY; j++)
        {
            PCWSTR state = L"read";

            if (!package->Items[j].Address)
                continue;

            if (package->Items[j].Disabled)
                state = L"left out";

            PhAppendFormatStringBuilder(
                Builder,
                L"    SMN 0x%08lx: %s\n",
                package->Items[j].Address,
                state
                );
        }

        if (package->Items[PHP_HW_SMN_SVI_SOC].Address)
        {
            BOOLEAN second = package->SecondItems[PHP_HW_SMN_SECOND_CORE].Address != 0;
            ULONG coreLocator = second ? package->SecondLocator : package->Locator;
            ULONG coreAddress = second ? package->SecondItems[PHP_HW_SMN_SECOND_CORE].Address : package->Items[PHP_HW_SMN_SVI_CORE].Address;
            ULONG coreTfn = package->SviTfn[second ? 1 : 0];

            PhAppendFormatStringBuilder(
                Builder,
                L"    SVI2 core rail: root complex 0x%06lx, SMN 0x%08lx 0x%08lx, SVI0_TFN 0x%08lx, SMU %s\n"
                L"    SVI2 SoC rail: root complex 0x%06lx, SMN 0x%08lx 0x%08lx, SVI0_TFN 0x%08lx, SMU %s\n",
                coreLocator,
                coreAddress,
                package->CoreTelemetry,
                coreTfn,
                PhpHwSmnSviSmuState(i, PhHwSmuIdCoreRail),
                package->Locator,
                package->Items[PHP_HW_SMN_SVI_SOC].Address,
                package->SocTelemetry,
                package->SviTfn[0],
                PhpHwSmnSviSmuState(i, PhHwSmuIdSocRail)
                );

            if (PhpHwSmnSviBoard)
            {
                PhAppendFormatStringBuilder(
                    Builder,
                    L"    SVI2 board: %s %s, core x%.4f, SoC x%.4f\n",
                    PhpHwSmnSviBoard->Manufacturer,
                    PhpHwSmnSviBoard->Product,
                    PhpHwSmnSviBoard->CoreFactor,
                    PhpHwSmnSviBoard->SocFactor
                    );
            }
            else
            {
                PhAppendStringBuilder2(Builder, L"    SVI2 board: no row matched\n");
            }
        }

        if (PhpHwSmnDiodes && package->DiodeState[0] != PhpHwSmnDiodeUnread &&
            package->DiodeState[1] != PhpHwSmnDiodeUnread)
        {
            ULONG masks[2] = { 0 };

            for (ULONG side = 0; side < 2; side++)
            {
                if (package->DiodeState[side] == PhpHwSmnDiodeRead)
                    masks[side] = package->DiodeMask[side];
            }

            PhAppendFormatStringBuilder(Builder, L"    Thermal diodes: left 0x%08lx, right 0x%08lx\n", masks[0], masks[1]);
        }
    }
}
