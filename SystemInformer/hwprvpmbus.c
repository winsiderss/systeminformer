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
#include <math.h>

// PMBus voltage regulator controllers: the families SI decodes and how each one's readings decode. LINEAR11 is a 5-bit
// signed exponent over an 11-bit signed mantissa; LINEAR16 (VOUT) an unsigned mantissa with VOUT_MODE's exponent;
// DIRECT is (Y x 10^-R - b) / m; a VID is a code of the scheme the family names.

typedef enum _PHP_HW_PMBUS_VID
{
    PhpHwPmbusVidNone,
    PhpHwPmbusVidVr12, // 250 mV + 5 mV a step from code 1
    PhpHwPmbusVidVr13, // 500 mV + 10 mV a step from code 1
    PhpHwPmbusVidImvp9, // 200 mV + 10 mV a step from code 1
    PhpHwPmbusVidAmd625 // 1550 mV - 6.25 mV a step from code 0 to D8h
} PHP_HW_PMBUS_VID;

/**
 * The value of a LINEAR11 reading.
 */
static DOUBLE PhpHwPmbusLinear11(
    _In_ USHORT Raw
    )
{
    LONG exponent = (SHORT)Raw >> 11;
    LONG mantissa = ((LONG)(Raw & 0x7FF) ^ 0x400) - 0x400;

    return ldexp((DOUBLE)mantissa, exponent);
}

/**
 * The volts of a VID code under a scheme; FALSE when the code is outside it.
 */
static BOOLEAN PhpHwPmbusVidVolts(
    _In_ PHP_HW_PMBUS_VID Scheme,
    _In_ USHORT Code,
    _Out_ PDOUBLE Volts
    )
{
    switch (Scheme)
    {
    case PhpHwPmbusVidVr12:
        if (Code < 1)
            return FALSE;
        *Volts = (250.0 + (Code - 1) * 5.0) / 1000.0;
        return TRUE;
    case PhpHwPmbusVidVr13:
        if (Code < 1)
            return FALSE;
        *Volts = (500.0 + (Code - 1) * 10.0) / 1000.0;
        return TRUE;
    case PhpHwPmbusVidImvp9:
        if (Code < 1)
            return FALSE;
        *Volts = (200.0 + (Code - 1) * 10.0) / 1000.0;
        return TRUE;
    case PhpHwPmbusVidAmd625:
        if (Code > 0xD8)
            return FALSE;
        *Volts = (1550.0 - Code * 6.25) / 1000.0;
        return TRUE;
    }

    return FALSE;
}

/**
 * The VID scheme a family's VOUT_MODE parameter (bits 4:0) names.
 */
static PHP_HW_PMBUS_VID PhpHwPmbusVidScheme(
    _In_ PHP_HW_PMBUS_FAMILY Family,
    _In_ UCHAR Parameter
    )
{
    switch (Family)
    {
    case PhpHwPmbusFamilyInfineonXdpe122:
        switch (Parameter)
        {
        case 0x01:
            return PhpHwPmbusVidVr12;
        case 0x02:
            return PhpHwPmbusVidVr13;
        case 0x03:
            return PhpHwPmbusVidImvp9;
        case 0x10:
            return PhpHwPmbusVidAmd625;
        }
        break;
    case PhpHwPmbusFamilyTiVid:
        switch (Parameter)
        {
        case 0x02:
        case 0x04:
            return PhpHwPmbusVidVr13;
        case 0x01:
        case 0x05:
        case 0x07:
            return PhpHwPmbusVidVr12;
        }
        break;
    }

    return PhpHwPmbusVidNone;
}

/**
 * Decodes a reading of a PMBus controller.
 *
 * \param Family The controller's family.
 * \param Quantity What the reading is.
 * \param VoutMode The page's VOUT_MODE, for an output voltage.
 * \param Raw The reading's word.
 * \param Value Receives volts, amperes, watts or degrees C.
 * \return TRUE when the family's reading of the quantity decodes.
 */
_Success_(return)
BOOLEAN PhpHwPmbusDecode(
    _In_ PHP_HW_PMBUS_FAMILY Family,
    _In_ PHP_HW_PMBUS_QUANTITY Quantity,
    _In_ UCHAR VoutMode,
    _In_ USHORT Raw,
    _Out_ PDOUBLE Value
    )
{
    static CONST CHAR directR[PhpHwPmbusQuantityMaximum] = { 2, 3, 2, 1, 0, 0, 0 }; // Renesas: VIN, VOUT, IIN, IOUT, PIN, POUT, temperature

    switch (Family)
    {
    case PhpHwPmbusFamilyRenesasRaa:
        *Value = (SHORT)Raw * pow(10.0, -directR[Quantity]);
        return TRUE;
    case PhpHwPmbusFamilyMps:
        if (Quantity != PhpHwPmbusVin)
            return FALSE;
        *Value = PhpHwPmbusLinear11(Raw);
        return TRUE;
    case PhpHwPmbusFamilyInfineonXdpe122:
    case PhpHwPmbusFamilyTiVid:
    case PhpHwPmbusFamilyTiLinear:
    case PhpHwPmbusFamilyIr35221:
    case PhpHwPmbusFamilyGeneric:
        break;
    default:
        return FALSE;
    }

    if (Quantity != PhpHwPmbusVout)
    {
        *Value = PhpHwPmbusLinear11(Raw);
        return TRUE;
    }

    switch (VoutMode >> 5)
    {
    case 0:
        *Value = ldexp((DOUBLE)Raw, (LONG)((VoutMode & 0x1F) ^ 0x10) - 0x10);
        return TRUE;
    case 1:
        return PhpHwPmbusVidVolts(PhpHwPmbusVidScheme(Family, VoutMode & 0x1F), Raw, Value);
    }

    return FALSE;
}

/**
 * Identifies a PMBus controller from what it answers; only families whose answers are known are identified here.
 *
 * \param Revision PMBUS_REVISION (98h).
 * \param MfrId The MFR_ID (99h) block.
 * \param MfrIdLength The block's length.
 * \param Model The MFR_MODEL (9Ah) block.
 * \param ModelLength The block's length.
 * \param DeviceId The IC_DEVICE_ID (ADh) block.
 * \param DeviceIdLength The block's length.
 * \return The family, or PhpHwPmbusFamilyNone.
 */
PHP_HW_PMBUS_FAMILY PhpHwPmbusIdentify(
    _In_ UCHAR Revision,
    _In_reads_bytes_(MfrIdLength) PCUCHAR MfrId,
    _In_ ULONG MfrIdLength,
    _In_reads_bytes_(ModelLength) PCUCHAR Model,
    _In_ ULONG ModelLength,
    _In_reads_bytes_(DeviceIdLength) PCUCHAR DeviceId,
    _In_ ULONG DeviceIdLength
    )
{
    static CONST struct
    {
        UCHAR Revision; // 0 any
        UCHAR Length;
        UCHAR Id[6];
        PHP_HW_PMBUS_FAMILY Family;
    } devices[] =
    {
        { 0x33, 1, { 0x81 }, PhpHwPmbusFamilyTiVid }, // TPS53681
        { 0x33, 5, { 'T', 'I', 'S', 'h', 'P' }, PhpHwPmbusFamilyTiLinear }, // TPS53685
        { 0, 5, { 'T', 'I', 0x53, 0x67, 0x60 }, PhpHwPmbusFamilyTiLinear }, // TPS53676
        { 0, 5, { 'T', 'I', 0x53, 0x6C, 0x70 }, PhpHwPmbusFamilyTiLinear }, // TPS536C7
    };
    ULONG length = DeviceIdLength;

    if (MfrIdLength == 2 && MfrId[0] == 'R' && MfrId[1] == 'I' && ModelLength == 2 && Model[0] == 0x6C && Model[1] == 0)
        return PhpHwPmbusFamilyIr35221;

    if (length && DeviceId[length - 1] == 0)
        length--;

    for (ULONG i = 0; i < RTL_NUMBER_OF(devices); i++)
    {
        if (devices[i].Revision && devices[i].Revision != Revision)
            continue;
        if (length == devices[i].Length && memcmp(DeviceId, devices[i].Id, length) == 0)
            return devices[i].Family;
    }

    return PhpHwPmbusFamilyNone;
}

/**
 * Identifies a PMBus controller's family by words, where a word of a block
 * is the block's count and first byte.
 *
 * \param Revision PMBUS_REVISION (98h).
 * \param MfrId The MFR_ID (99h) word, 0 when not read.
 * \param Model The MFR_MODEL (9Ah) word, 0 when not read.
 * \param DeviceId The IC_DEVICE_ID (ADh) word, 0 when not read.
 * \return The family, or PhpHwPmbusFamilyNone.
 */
static PHP_HW_PMBUS_FAMILY PhpHwPmbusIdentifyWords(
    _In_ UCHAR Revision,
    _In_ USHORT MfrId,
    _In_ USHORT Model,
    _In_ USHORT DeviceId
    )
{
    if (MfrId == 0x5202 && Model == 0x6C02)
        return PhpHwPmbusFamilyIr35221;

    if (Revision == 0x33 && (DeviceId == 0x8101 || DeviceId == 0x8102))
        return PhpHwPmbusFamilyTiVid;

    return PhpHwPmbusFamilyNone;
}

/**
 * Whether a controller no family names is a generic regulator: its
 * PMBUS_REVISION is 12h or 33h and neither its MFR_ID nor its MFR_MODEL block
 * is as long as the revision.
 *
 * \param Revision PMBUS_REVISION (98h).
 * \param MfrIdCount The length of the MFR_ID (99h) block, 0 when not read.
 * \param ModelCount The length of the MFR_MODEL (9Ah) block, 0 when not read.
 * \return TRUE for a generic regulator.
 */
BOOLEAN PhpHwPmbusGeneric(
    _In_ UCHAR Revision,
    _In_ ULONG MfrIdCount,
    _In_ ULONG ModelCount
    )
{
    return (Revision == 0x12 || Revision == 0x33) && MfrIdCount != Revision && ModelCount != Revision;
}

// Collector vrm: PMBus controllers found on an SMBus host's port 0 by what they answer (the script permits only its
// identification range), each page's output voltage, temperature and output power read in one paged read an update.

#define PHP_HW_VRM_MAX_HOSTS 4
#define PHP_HW_VRM_MAX 8 // controllers
#define PHP_HW_VRM_PAGES 2
#define PHP_HW_VRM_READINGS 9
#define PHP_HW_VRM_NAMED_READINGS 3 // a named family's readings shown as they decode; the rest are checked
#define PHP_HW_VRM_ABSENT_PASSES 3 // misses before a reading is not asked
#define PHP_HW_VRM_DENIED_PASSES 3 // refused passes in a row that end it
#define PHP_HW_VRM_MODE_INTERVAL 30 // passes between reads of a page's VOUT_MODE once it is known
#define PHP_HW_VRM_PROBE_TRIES 3 // identifications of an address whose blocks were not all attempted
#define PHP_HW_VRM_ID_BASE 0x56520000 // named sensor ids: + controller << 8 + page << 4 + quantity
#define PHP_HW_VRM_SLOTS 2 // Super I/O configuration ports

typedef struct _PHP_HW_VRM
{
    UCHAR Address;
    PHP_HW_PMBUS_FAMILY Family;
    UCHAR Revision;
    UCHAR Rails; // generic: 0 not decided, 1 or 2
    UCHAR Denied; // generic: passes in a row the script refused
    ULONG Named[PHP_HW_VRM_PAGES][PHP_HW_VRM_READINGS];
    UCHAR Misses[PHP_HW_VRM_PAGES][PHP_HW_VRM_READINGS]; // checked readings
    BOOLEAN Absent[PHP_HW_VRM_PAGES][PHP_HW_VRM_READINGS]; // checked readings; generic, 20h at 0
    BOOLEAN Seen[PHP_HW_VRM_PAGES][PHP_HW_VRM_READINGS]; // checked readings
    BOOLEAN ModeKnown[PHP_HW_VRM_PAGES];
    UCHAR Mode[PHP_HW_VRM_PAGES]; // VOUT_MODE
    UCHAR Strikes; // reads in a row in which it was asked and nothing of it answered
    BOOLEAN Ended;
    BOOLEAN GivenUp; // not asked until Retry is due
    BOOLEAN Answered; // an item of it succeeded once
    BOOLEAN Returning; // due after a give-up: its items come last until one succeeds
    PH_HW_BACKOFF Retry;
} PHP_HW_VRM, *PPHP_HW_VRM;

static CONST struct
{
    UCHAR Command;
    PHP_HW_PMBUS_QUANTITY Quantity;
    PH_HW_NAMED_SENSOR_KIND Kind;
    PCWSTR Name;
} PhpHwVrmReadings[PHP_HW_VRM_READINGS] =
{
    { 0x8B, PhpHwPmbusVout, PhHwNamedSensorAcpiVoltage, L"voltage" },
    { 0x8D, PhpHwPmbusTemperature, PhHwNamedSensorAcpiTemperature, L"temperature" },
    { 0x96, PhpHwPmbusPout, PhHwNamedSensorAcpiPower, L"power" },
    { 0x8C, PhpHwPmbusIout, PhHwNamedSensorAcpiCurrent, L"current" },
    { 0x88, PhpHwPmbusVin, PhHwNamedSensorAcpiVoltage, L"input voltage" },
    { 0x89, PhpHwPmbusIin, PhHwNamedSensorAcpiCurrent, L"input current" },
    { 0x97, PhpHwPmbusPin, PhHwNamedSensorAcpiPower, L"input power" },
    { 0x8E, PhpHwPmbusTemperature, PhHwNamedSensorAcpiTemperature, L"temperature 2" },
    { 0x8F, PhpHwPmbusTemperature, PhHwNamedSensorAcpiTemperature, L"temperature 3" },
};

static CONST UCHAR PhpHwVrmAddresses[] =
{
    0x20, 0x2B, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77,
};
// Boards whose VRM telemetry is read elsewhere (the board's embedded controller): no discovery on them.
static CONST struct
{
    PCWSTR Manufacturer;
    PCWSTR Product;
} PhpHwVrmBoardRows[] =
{
    { L"ASUSTeK COMPUTER INC.", L"ROG CROSSHAIR X870E APEX" },
};

static PHP_HW_VRM PhpHwVrms[PHP_HW_VRM_MAX];
static BOOLEAN PhpHwVrmRowBoard = FALSE; // the board has a row: discovery does not run
static ULONG PhpHwVrmCount = 0;
static ULONG PhpHwVrmHost = 0;
static BOOLEAN PhpHwVrmChipBus = FALSE; // the controllers are on a Super I/O chip's bus
static ULONG PhpHwVrmChipSlot = 0;
static KPH_HW_SUPERIO_BUS PhpHwVrmChip;
static BOOLEAN PhpHwVrmChipKnown = FALSE; // the slot being probed has answered its identification
static BOOLEAN PhpHwVrmChipFailed = FALSE; // the chip bus probe met a failure that says nothing about the machine
static ULONG PhpHwVrmUnidentified = 0; // devices that answered and were not identified
static NTSTATUS PhpHwVrmStatus = STATUS_NOT_SUPPORTED; // the last read, for the report
static ULONG PhpHwVrmPasses = 0;
static BOOLEAN PhpHwVrmEnded = FALSE;
static ULONG PhpHwVrmHosts[PHP_HW_VRM_MAX_HOSTS];
static ULONG PhpHwVrmHostCount = 0;
static BOOLEAN PhpHwVrmProbing = FALSE; // another tool held the bus: the probe goes on from the host and address below
static ULONG PhpHwVrmProbeHost = 0;
static ULONG PhpHwVrmProbeAddress = 0;
static ULONG PhpHwVrmProbeTries = 0; // identifications of that address whose blocks were not all attempted
static BOOLEAN PhpHwVrmProbeIdentified = FALSE; // the probe's host was identified
static ULONG PhpHwVrmRefusal = ULONG_MAX; // the board's refused SMBus addresses
static struct
{
    ULONG Host;
    UCHAR Address;
    PH_HW_BACKOFF Retry;
} PhpHwVrmWaiting[PHP_HW_VRM_MAX_HOSTS * RTL_NUMBER_OF(PhpHwVrmAddresses)]; // PCI addresses whose identification failed
static ULONG PhpHwVrmWaitingCount = 0;

/**
 * Lists a controller's sensors: its nine readings on each page, or on each of
 * a generic one's rails, the rail not numbered when it has one.
 */
static VOID PhpHwVrmList(
    _In_ ULONG Index
    )
{
    PPHP_HW_VRM vrm = &PhpHwVrms[Index];
    ULONG pages = PHP_HW_VRM_PAGES;
    ULONG readings = PHP_HW_VRM_READINGS;

    if (vrm->Family == PhpHwPmbusFamilyGeneric)
        pages = vrm->Rails;

    for (ULONG page = 0; page < pages; page++)
    {
        for (ULONG q = 0; q < readings; q++)
        {
            PPH_STRING name;

            if (pages == 1)
                name = PhFormatString(L"VR %02Xh %s", vrm->Address, PhpHwVrmReadings[q].Name);
            else
                name = PhFormatString(L"VR %02Xh rail %lu %s", vrm->Address, page + 1, PhpHwVrmReadings[q].Name);

            vrm->Named[page][q] = PhpHwAddNamedSensor(PhpHwVrmReadings[q].Kind, 0, PHP_HW_VRM_ID_BASE + (Index << 8) + (page << 4) + q, name->Buffer);
            PhDereferenceObject(name);
        }
    }
}

/**
 * Whether the board has a row: its VRM telemetry is read elsewhere.
 */
static BOOLEAN PhpHwVrmBoardHasRow(
    VOID
    )
{
    PPH_STRING manufacturer;
    PPH_STRING product;
    BOOLEAN found = FALSE;

    if (!PhpHwQueryBaseboard(&manufacturer, &product))
        return FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwVrmBoardRows) && !found; i++)
    {
        found = PhEqualString2(manufacturer, PhpHwVrmBoardRows[i].Manufacturer, TRUE) &&
            PhEqualString2(product, PhpHwVrmBoardRows[i].Product, TRUE);
    }

    PhDereferenceObject(manufacturer);
    PhDereferenceObject(product);

    return found;
}

/**
 * Adds the controller a successful identification names and lists its sensors;
 * a device that names no family SI decodes is counted unidentified.
 *
 * \param Host The SMBus host's location.
 * \param Address The device's address.
 * \param Identity What the device answered.
 * \return TRUE when a controller was added.
 */
static BOOLEAN PhpHwVrmAdd(
    _In_ ULONG Host,
    _In_ UCHAR Address,
    _In_ PKPH_HW_PMBUS_IDENTITY Identity
    )
{
    PHP_HW_PMBUS_FAMILY family;
    PPHP_HW_VRM vrm;

    family = PhpHwPmbusIdentify(
        Identity->Revision,
        Identity->MfrId,
        Identity->MfrIdLength,
        Identity->Model,
        Identity->ModelLength,
        Identity->DeviceId,
        Identity->DeviceIdLength
        );

    if (family == PhpHwPmbusFamilyNone && PhpHwPmbusGeneric(Identity->Revision, Identity->MfrIdLength, Identity->ModelLength))
        family = PhpHwPmbusFamilyGeneric;

    if (family == PhpHwPmbusFamilyNone || family == PhpHwPmbusFamilyMps)
    {
        PhpHwVrmUnidentified++;
        return FALSE;
    }

    vrm = &PhpHwVrms[PhpHwVrmCount];
    memset(vrm, 0, sizeof(PHP_HW_VRM));
    vrm->Address = Address;
    vrm->Family = family;
    vrm->Revision = Identity->Revision;

    for (ULONG page = 0; page < PHP_HW_VRM_PAGES; page++)
    {
        for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
            vrm->Named[page][q] = ULONG_MAX;
    }

    if (family == PhpHwPmbusFamilyGeneric && Identity->Revision == 0x12)
        vrm->Rails = 1;

    PhpHwVrmHost = Host;

    if (family != PhpHwPmbusFamilyGeneric || vrm->Rails == 1)
        PhpHwVrmList(PhpHwVrmCount);

    PhpHwVrmCount++;
    return TRUE;
}

/**
 * Whether an identification's failure is final: nothing there, an address
 * refused, or a status that says nothing will change.
 */
static BOOLEAN PhpHwVrmIdentifyFinal(
    _In_ NTSTATUS Status
    )
{
    return Status == STATUS_NO_SUCH_DEVICE || Status == STATUS_ACCESS_DENIED || Status == STATUS_NOT_SUPPORTED ||
        Status == STATUS_INFO_LENGTH_MISMATCH || PhpHwStatusNotShipped(Status);
}

/**
 * Keeps an address whose identification failed, to be identified again when
 * its back-off is due.
 */
static VOID PhpHwVrmWait(
    _In_ ULONG Host,
    _In_ UCHAR Address
    )
{
    NT_ASSERT(PhpHwVrmWaitingCount < RTL_NUMBER_OF(PhpHwVrmWaiting));

    PhpHwVrmWaiting[PhpHwVrmWaitingCount].Host = Host;
    PhpHwVrmWaiting[PhpHwVrmWaitingCount].Address = Address;
    PhHwBackoffReset(&PhpHwVrmWaiting[PhpHwVrmWaitingCount].Retry);
    PhHwBackoffFail(&PhpHwVrmWaiting[PhpHwVrmWaitingCount].Retry, PHP_HW_BACKOFF_NOW());
    PhpHwVrmWaitingCount++;
}

/**
 * Drops the waiting addresses of every host but the one the controllers are
 * on, and all of them once nothing more can be listed.
 */
static VOID PhpHwVrmKeepWaiting(
    VOID
    )
{
    ULONG kept = 0;

    if (PhpHwVrmCount == PHP_HW_VRM_MAX)
    {
        PhpHwVrmWaitingCount = 0;
        return;
    }

    for (ULONG i = 0; i < PhpHwVrmWaitingCount; i++)
    {
        if (PhpHwVrmWaiting[i].Host == PhpHwVrmHost)
            PhpHwVrmWaiting[kept++] = PhpHwVrmWaiting[i];
    }

    PhpHwVrmWaitingCount = kept;
}

/**
 * Asks the addresses from the probe's host and address on: each SMBus host's port 0 at every address of the range,
 * a device kept only when its answers identify a family SI decodes; the first host with one is the host. Another tool
 * holding the bus stops it there.
 */
static VOID PhpHwVrmProbeAddresses(
    VOID
    )
{
    PhpHwVrmProbing = FALSE;

    while (PhpHwVrmProbeHost < PhpHwVrmHostCount)
    {
        ULONG host = PhpHwVrmHosts[PhpHwVrmProbeHost];

        if (!PhpHwVrmProbeIdentified)
        {
            KPH_HW_SMBUS_HOST identity;
            NTSTATUS status;

            status = KphHwSmbusIdentify(host, &identity);

            if (status == STATUS_RETRY)
            {
                PhpHwVrmProbing = TRUE;
                return;
            }

            if (!NT_SUCCESS(status))
            {
                PhpHwVrmProbeHost++;
                PhpHwVrmProbeAddress = 0;
                continue;
            }

            PhpHwVrmProbeIdentified = TRUE;
        }

        for (; PhpHwVrmProbeAddress < RTL_NUMBER_OF(PhpHwVrmAddresses) && PhpHwVrmCount < PHP_HW_VRM_MAX; PhpHwVrmProbeAddress++)
        {
            ULONG i = PhpHwVrmProbeAddress;
            KPH_HW_PMBUS_IDENTITY identity;
            NTSTATUS status;

            if (PhpHwSmbusAddressRefused(PhpHwVrmRefusal, PhpHwVrmAddresses[i]))
                continue;

            status = KphHwPmbusIdentify(host, 0, PhpHwVrmAddresses[i], &identity);

            if (status == STATUS_RETRY)
            {
                PhpHwVrmProbing = TRUE;
                return;
            }

            if (status == STATUS_CANCELLED)
            {
                if (++PhpHwVrmProbeTries < PHP_HW_VRM_PROBE_TRIES)
                {
                    PhpHwVrmProbing = TRUE;
                    return;
                }

                PhpHwVrmProbeTries = 0;
                PhpHwVrmWait(host, PhpHwVrmAddresses[i]);
                continue;
            }

            PhpHwVrmProbeTries = 0;

            if (!NT_SUCCESS(status))
            {
                if (!PhpHwVrmIdentifyFinal(status))
                    PhpHwVrmWait(host, PhpHwVrmAddresses[i]);

                continue;
            }

            PhpHwVrmAdd(host, PhpHwVrmAddresses[i], &identity);
        }

        if (PhpHwVrmCount)
        {
            PhpHwVrmKeepWaiting();
            break;
        }

        PhpHwVrmProbeHost++;
        PhpHwVrmProbeAddress = 0;
        PhpHwVrmProbeIdentified = FALSE;
    }

    if (PhpHwVrmCount)
        return;

    while (PhpHwVrmProbeHost < PhpHwVrmHostCount + PHP_HW_VRM_SLOTS)
    {
        ULONG slot = PhpHwVrmProbeHost - PhpHwVrmHostCount;

        if (!PhpHwVrmChipKnown)
        {
            NTSTATUS status;

            status = KphHwSuperIoBusIdentify(slot, &PhpHwVrmChip);

            if (status == STATUS_RETRY)
            {
                PhpHwVrmProbing = TRUE;
                return;
            }

            if (!NT_SUCCESS(status))
            {
                if (status != STATUS_NOT_SUPPORTED && !PhpHwStatusNotShipped(status))
                    PhpHwVrmChipFailed = TRUE;

                PhpHwVrmProbeHost++;
                PhpHwVrmProbeAddress = 0;
                continue;
            }

            PhpHwVrmChipKnown = TRUE;
        }

        for (; PhpHwVrmChip.Kind == KPH_HW_SUPERIO_BUS_MASTER && PhpHwVrmProbeAddress < PhpHwVrmChip.Count &&
            PhpHwVrmCount < PHP_HW_VRM_MAX; PhpHwVrmProbeAddress++)
        {
            static CONST UCHAR commands[4] = { 0x98, 0x99, 0x9A, 0xAD };
            UCHAR address = PhpHwVrmChip.Addresses[PhpHwVrmProbeAddress];
            KPH_HW_SMBUS_ITEM items[4];
            KPH_HW_VALUE32 values[4];
            USHORT words[4] = { 0 };
            BOOLEAN contended = FALSE;
            BOOLEAN cancelled = FALSE;
            PHP_HW_PMBUS_FAMILY family;
            PPHP_HW_VRM vrm;
            NTSTATUS status;

            for (ULONG i = 0; i < 4; i++)
            {
                items[i].Address = address;
                items[i].Command = commands[i];
                items[i].Protocol = i ? KPH_HW_SMBUS_WORD : KPH_HW_SMBUS_BYTE;
                items[i].Page = 0;
            }

            status = KphHwSuperIoBusRead(slot, items, 4, values);

            if (status == STATUS_RETRY || (NT_SUCCESS(status) && values[0].Status == STATUS_RETRY))
            {
                PhpHwVrmProbing = TRUE;
                return;
            }

            if (!NT_SUCCESS(status) || !NT_SUCCESS(values[0].Status))
            {
                if (status != STATUS_NO_SUCH_DEVICE && values[0].Status != STATUS_NO_SUCH_DEVICE)
                    PhpHwVrmChipFailed = TRUE;

                continue;
            }

            for (ULONG i = 1; i < 4; i++)
            {
                if (values[i].Status == STATUS_RETRY)
                    contended = TRUE;
                else if (values[i].Status == STATUS_CANCELLED)
                    cancelled = TRUE;
                else if (NT_SUCCESS(values[i].Status))
                    words[i] = (USHORT)values[i].Value;
            }

            if (contended)
            {
                PhpHwVrmProbing = TRUE;
                return;
            }

            if (cancelled)
            {
                if (++PhpHwVrmProbeTries < PHP_HW_VRM_PROBE_TRIES)
                {
                    PhpHwVrmProbing = TRUE;
                    return;
                }

                PhpHwVrmProbeTries = 0;
                PhpHwVrmUnidentified++;
                PhpHwVrmChipFailed = TRUE;
                continue;
            }

            PhpHwVrmProbeTries = 0;
            family = PhpHwPmbusIdentifyWords((UCHAR)values[0].Value, words[1], words[2], words[3]);

            if (family == PhpHwPmbusFamilyNone && PhpHwPmbusGeneric((UCHAR)values[0].Value, words[1] & 0xFF, words[2] & 0xFF))
                family = PhpHwPmbusFamilyGeneric;

            if (family == PhpHwPmbusFamilyNone)
            {
                PhpHwVrmUnidentified++;
                continue;
            }

            vrm = &PhpHwVrms[PhpHwVrmCount];
            memset(vrm, 0, sizeof(PHP_HW_VRM));
            vrm->Address = address;
            vrm->Family = family;
            vrm->Revision = (UCHAR)values[0].Value;

            for (ULONG page = 0; page < PHP_HW_VRM_PAGES; page++)
            {
                for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
                    vrm->Named[page][q] = ULONG_MAX;
            }

            if (family == PhpHwPmbusFamilyGeneric && vrm->Revision == 0x12)
                vrm->Rails = 1;

            PhpHwVrmChipBus = TRUE;
            PhpHwVrmChipSlot = slot;

            if (family != PhpHwPmbusFamilyGeneric || vrm->Rails == 1)
                PhpHwVrmList(PhpHwVrmCount);

            PhpHwVrmCount++;
        }

        if (PhpHwVrmChip.Kind == KPH_HW_SUPERIO_BUS_REQUEST)
        {
            for (; PhpHwVrmProbeAddress < PhpHwVrmChip.Count && PhpHwVrmCount < PHP_HW_VRM_MAX; PhpHwVrmProbeAddress++)
            {
                UCHAR address = PhpHwVrmChip.Addresses[PhpHwVrmProbeAddress];
                KPH_HW_PMBUS_IDENTITY identity;
                PHP_HW_PMBUS_FAMILY family;
                PPHP_HW_VRM vrm;
                NTSTATUS status;

                status = KphHwSuperIoBusPmbusIdentify(slot, address, &identity);

                if (status == STATUS_RETRY)
                {
                    PhpHwVrmProbing = TRUE;
                    return;
                }

                if (status == STATUS_CANCELLED)
                {
                    if (++PhpHwVrmProbeTries < PHP_HW_VRM_PROBE_TRIES)
                    {
                        PhpHwVrmProbing = TRUE;
                        return;
                    }

                    PhpHwVrmProbeTries = 0;
                    PhpHwVrmUnidentified++;
                    PhpHwVrmChipFailed = TRUE;
                    continue;
                }

                PhpHwVrmProbeTries = 0;

                if (!NT_SUCCESS(status))
                {
                    PhpHwVrmChipFailed = TRUE;
                    continue;
                }

                family = PhpHwPmbusIdentify(
                    identity.Revision,
                    identity.MfrId,
                    identity.MfrIdLength,
                    identity.Model,
                    identity.ModelLength,
                    identity.DeviceId,
                    identity.DeviceIdLength
                    );

                if (family == PhpHwPmbusFamilyNone && PhpHwPmbusGeneric(identity.Revision, identity.MfrIdLength, identity.ModelLength))
                    family = PhpHwPmbusFamilyGeneric;

                if (family == PhpHwPmbusFamilyNone || family == PhpHwPmbusFamilyMps)
                {
                    PhpHwVrmUnidentified++;
                    continue;
                }

                vrm = &PhpHwVrms[PhpHwVrmCount];
                memset(vrm, 0, sizeof(PHP_HW_VRM));
                vrm->Address = address;
                vrm->Family = family;
                vrm->Revision = identity.Revision;

                for (ULONG page = 0; page < PHP_HW_VRM_PAGES; page++)
                {
                    for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
                        vrm->Named[page][q] = ULONG_MAX;
                }

                if (family == PhpHwPmbusFamilyGeneric && identity.Revision == 0x12)
                    vrm->Rails = 1;

                PhpHwVrmChipBus = TRUE;
                PhpHwVrmChipSlot = slot;

                if (family != PhpHwPmbusFamilyGeneric || vrm->Rails == 1)
                    PhpHwVrmList(PhpHwVrmCount);

                PhpHwVrmCount++;
            }
        }

        if (PhpHwVrmCount)
        {
            PhpHwVrmWaitingCount = 0;
            break;
        }

        PhpHwVrmChipKnown = FALSE;
        PhpHwVrmProbeAddress = 0;
        PhpHwVrmProbeHost++;
    }
}

/**
 * Finds the PMBus controllers once a session on a board without a row.
 *
 * \return STATUS_SUCCESS (also when another tool held the bus: the pass goes on with the probe, and when an address
 * waits to be identified again), or STATUS_NOT_SUPPORTED when none is found or the board has a row.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwVrmProbe(
    VOID
    )
{
    PhpHwVrmCount = 0;
    PhpHwVrmWaitingCount = 0;
    PhpHwVrmUnidentified = 0;
    PhpHwVrmRowBoard = PhpHwVrmBoardHasRow();

    if (PhpHwVrmRowBoard)
        return STATUS_NOT_SUPPORTED;

    PhpHwVrmHostCount = PhpHwEnumeratePciFunctions(
        PHP_HW_ANY_VENDOR_ID,
        PHP_HW_ANY_VENDOR_ID,
        0x0C05,
        NULL,
        0,
        FALSE,
        PhpHwVrmHosts,
        RTL_NUMBER_OF(PhpHwVrmHosts)
        );
    PhpHwVrmProbeHost = 0;
    PhpHwVrmProbeAddress = 0;
    PhpHwVrmProbeTries = 0;
    PhpHwVrmProbeIdentified = FALSE;
    PhpHwVrmRefusal = PhpHwSmbusBoardRefusal();
    PhpHwVrmChipBus = FALSE;
    PhpHwVrmChipKnown = FALSE;
    PhpHwVrmChipFailed = FALSE;
    PhpHwVrmProbeAddresses();

    if (PhpHwVrmProbing)
        return STATUS_SUCCESS;

    if (!PhpHwVrmCount && PhpHwVrmChipFailed)
    {
        PhpHwFamilies[PhpHwFamilyVrm].GaveUp = TRUE;
        PhpHwVrmWaitingCount = 0;
    }

    return PhpHwVrmCount || PhpHwVrmWaitingCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Whether a generic regulator's decoded reading is one it would give.
 *
 * \param Quantity What the reading is.
 * \param Raw The reading's word; FFFFh is what an unanswered read looks like.
 * \param Value The decoded value.
 * \param Seen A valid value was read before: a current or power of 0 is then
 * a value.
 * \return TRUE when the reading is shown.
 */
static BOOLEAN PhpHwVrmGenericValue(
    _In_ PHP_HW_PMBUS_QUANTITY Quantity,
    _In_ USHORT Raw,
    _In_ DOUBLE Value,
    _In_ BOOLEAN Seen
    )
{
    if (Raw == 0xFFFF)
        return FALSE;

    switch (Quantity)
    {
    case PhpHwPmbusVout:
        return Raw != 0 && Raw < 0xFF00;
    case PhpHwPmbusVin:
        return Raw != 0 && Raw != 0x7FFF && Value >= 0;
    case PhpHwPmbusTemperature:
        return Raw != 0 && Raw != 0x7FFF;
    }

    return Value >= 0 && (Value != 0 || Seen);
}

/**
 * Gives a controller up after a limit: its sensors have no value, and it is
 * read again when its back-off is due.
 */
static VOID PhpHwVrmGiveUp(
    _In_ PPHP_HW_VRM Vrm,
    _In_ ULONG64 Now
    )
{
    Vrm->GivenUp = TRUE;
    Vrm->Returning = FALSE;

    for (ULONG page = 0; page < PHP_HW_VRM_PAGES; page++)
    {
        for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
            PhpHwSetNamedSensor(Vrm->Named[page][q], FALSE, 0.0f);
    }

    PhHwBackoffFail(&Vrm->Retry, Now);
}

/**
 * Identifies the waiting address that is due first, if any: one a pass.
 *
 * \param Now PHP_HW_BACKOFF_NOW().
 * \return TRUE when a controller was added.
 */
static BOOLEAN PhpHwVrmAskWaiting(
    _In_ ULONG64 Now
    )
{
    KPH_HW_PMBUS_IDENTITY identity;
    ULONG index = ULONG_MAX;
    ULONG host;
    UCHAR address;
    NTSTATUS status;

    for (ULONG i = 0; i < PhpHwVrmWaitingCount; i++)
    {
        if (PhHwBackoffDue(&PhpHwVrmWaiting[i].Retry, Now) &&
            (index == ULONG_MAX || PhpHwVrmWaiting[i].Retry.Due < PhpHwVrmWaiting[index].Retry.Due))
            index = i;
    }

    if (index == ULONG_MAX)
        return FALSE;

    host = PhpHwVrmWaiting[index].Host;
    address = PhpHwVrmWaiting[index].Address;
    status = KphHwPmbusIdentify(host, 0, address, &identity);

    // another tool held the bus: no failure, asked again after the same delay
    if (status == STATUS_RETRY)
    {
        PhpHwVrmWaiting[index].Retry.Due = Now + PhpHwVrmWaiting[index].Retry.Delay;
        return FALSE;
    }

    if (!NT_SUCCESS(status) && !PhpHwVrmIdentifyFinal(status))
    {
        PhHwBackoffFail(&PhpHwVrmWaiting[index].Retry, Now);
        return FALSE;
    }

    PhpHwVrmWaitingCount--;
    memmove(&PhpHwVrmWaiting[index], &PhpHwVrmWaiting[index + 1], (PhpHwVrmWaitingCount - index) * sizeof(PhpHwVrmWaiting[0]));

    if (!NT_SUCCESS(status) || !PhpHwVrmAdd(host, address, &identity))
        return FALSE;

    PhpHwVrmKeepWaiting();
    return TRUE;
}

/**
 * Reads every controller's pages in one paged read and publishes what decodes. Three failed reads in a row give a
 * controller up until its back-off is due; another tool holding the bus is a retry.
 *
 * \return STATUS_RETRY when another tool held the bus, STATUS_NOT_SUPPORTED once ended, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwVrmPass(
    VOID
    )
{
    KPH_HW_SMBUS_ITEM items[PHP_HW_VRM_MAX * PHP_HW_VRM_PAGES * (PHP_HW_VRM_READINGS + 1)];
    KPH_HW_VALUE32 values[RTL_NUMBER_OF(items)];
    BOOLEAN asked[PHP_HW_VRM_MAX];
    ULONG pages[PHP_HW_VRM_MAX];
    ULONG readings[PHP_HW_VRM_MAX];
    ULONG firsts[PHP_HW_VRM_MAX];
    ULONG counts[PHP_HW_VRM_MAX];
    ULONG count = 0;
    ULONG capabilities = 0;
    BOOLEAN read = FALSE;
    BOOLEAN ended = TRUE;
    BOOLEAN modePass;
    ULONG64 now;

    if (PhpHwVrmProbing)
    {
        PhpHwVrmProbeAddresses();

        if (PhpHwVrmProbing)
            return STATUS_RETRY;
    }

    if (!PhpHwVrmCount && PhpHwVrmChipFailed)
    {
        PhpHwFamilies[PhpHwFamilyVrm].GaveUp = TRUE;
        PhpHwVrmWaitingCount = 0;
        return STATUS_NOT_SUPPORTED;
    }

    if ((PhpHwVrmEnded || !PhpHwVrmCount) && !PhpHwVrmWaitingCount)
        return STATUS_NOT_SUPPORTED;

    modePass = PhpHwVrmPasses++ % PHP_HW_VRM_MODE_INTERVAL == 0;
    now = PHP_HW_BACKOFF_NOW();

    // A controller due after a give-up is asked after every other one: a
    // time-out ends the script's call, and it must not take the others' values.
    for (ULONG n = 0; n < PhpHwVrmCount * 2; n++)
    {
        ULONG i = n % PhpHwVrmCount;
        PPHP_HW_VRM vrm = &PhpHwVrms[i];

        if (n < PhpHwVrmCount)
        {
            if (vrm->GivenUp && PhHwBackoffDue(&vrm->Retry, now))
            {
                vrm->GivenUp = FALSE;
                vrm->Returning = TRUE;
                vrm->Strikes = 0;
                vrm->Denied = 0;
            }

            asked[i] = !vrm->Ended && !vrm->GivenUp;
            pages[i] = PHP_HW_VRM_PAGES;
            readings[i] = PHP_HW_VRM_READINGS;
            firsts[i] = 0;
            counts[i] = 0;

            if (vrm->Family == PhpHwPmbusFamilyGeneric && vrm->Rails)
                pages[i] = vrm->Rails;
        }

        if (!asked[i] || vrm->Returning != (n >= PhpHwVrmCount))
            continue;

        firsts[i] = count;

        for (ULONG page = 0; asked[i] && page < pages[i]; page++)
        {
            if ((modePass || !vrm->ModeKnown[page]) && !vrm->Absent[page][0])
            {
                items[count].Address = vrm->Address;
                items[count].Command = 0x20; // VOUT_MODE
                items[count].Protocol = KPH_HW_SMBUS_PAGED_BYTE;
                items[count].Page = (UCHAR)page;
                count++;
            }

            for (ULONG q = 0; q < readings[i]; q++)
            {
                if (vrm->Absent[page][q])
                    continue;

                items[count].Address = vrm->Address;
                items[count].Command = PhpHwVrmReadings[q].Command;
                items[count].Protocol = KPH_HW_SMBUS_PAGED_WORD;
                items[count].Page = (UCHAR)page;
                count++;
            }
        }

        counts[i] = count - firsts[i];
    }

    if (count)
    {
        if (PhpHwVrmChipBus)
            PhpHwVrmStatus = KphHwSuperIoBusRead(PhpHwVrmChipSlot, items, count, values);
        else
            PhpHwVrmStatus = KphHwSmbusRead(PhpHwVrmHost, 0, items, count, values);

        read = NT_SUCCESS(PhpHwVrmStatus);
    }

    if (count && PhpHwVrmStatus == STATUS_RETRY)
    {
        for (ULONG i = 0; i < PhpHwVrmCount; i++)
        {
            for (ULONG page = 0; page < PHP_HW_VRM_PAGES; page++)
            {
                for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
                    PhpHwSetNamedSensor(PhpHwVrms[i].Named[page][q], FALSE, 0.0f);
            }
        }

        return STATUS_RETRY;
    }

    for (ULONG i = 0; i < PhpHwVrmCount; i++)
    {
        PPHP_HW_VRM vrm = &PhpHwVrms[i];
        BOOLEAN generic = vrm->Family == PhpHwPmbusFamilyGeneric;
        ULONG at = firsts[i];
        ULONG first = at;
        ULONG second = at; // the first item of page 1
        BOOLEAN succeeded = FALSE; // an item of it succeeded in this read

        for (ULONG item = first; read && item < first + counts[i]; item++)
            succeeded = succeeded || NT_SUCCESS(values[item].Status);

        if (succeeded)
        {
            vrm->Answered = TRUE;
            vrm->Returning = FALSE;
        }

        for (ULONG page = 0; asked[i] && page < pages[i]; page++)
        {
            if (page == 1)
                second = at;

            if ((modePass || !vrm->ModeKnown[page]) && !vrm->Absent[page][0])
            {
                vrm->ModeKnown[page] = read && NT_SUCCESS(values[at].Status);

                if (vrm->ModeKnown[page])
                    vrm->Mode[page] = (UCHAR)values[at].Value;

                at++;
            }

            for (ULONG q = 0; q < readings[i]; q++)
            {
                DOUBLE value = 0;
                USHORT raw;
                NTSTATUS status;
                BOOLEAN valid;
                FLOAT published = 0.0f;

                if (vrm->Absent[page][q])
                    continue;

                raw = (USHORT)values[at].Value;
                status = values[at].Status;
                at++;
                valid = read && NT_SUCCESS(status) && (q != 0 || vrm->ModeKnown[page]) &&
                    PhpHwPmbusDecode(vrm->Family, PhpHwVrmReadings[q].Quantity, vrm->Mode[page], raw, &value);

                if (generic || q >= PHP_HW_VRM_NAMED_READINGS)
                {
                    valid = valid && PhpHwVrmGenericValue(PhpHwVrmReadings[q].Quantity, raw, value, vrm->Seen[page][q]);

                    if (valid)
                    {
                        vrm->Seen[page][q] = TRUE;
                        vrm->Misses[page][q] = 0;
                    }
                    else if (!vrm->Seen[page][q] && read && ((NT_SUCCESS(status) && raw == 0xFFFF) ||
                        (succeeded && !NT_SUCCESS(status) && status != STATUS_RETRY && status != STATUS_DEVICE_BUSY &&
                        status != STATUS_CANCELLED && status != STATUS_ACCESS_DENIED)))
                    {
                        if (++vrm->Misses[page][q] >= PHP_HW_VRM_ABSENT_PASSES)
                            vrm->Absent[page][q] = TRUE;
                    }
                }

                if (valid)
                    published = (FLOAT)value;

                PhpHwSetNamedSensor(vrm->Named[page][q], valid, published);

                if (valid && (PhpHwVrmReadings[q].Kind == PhHwNamedSensorAcpiPower || PhpHwVrmReadings[q].Kind == PhHwNamedSensorAcpiCurrent))
                    capabilities |= PH_HW_CAP_ACPI_POWER;
                else if (valid)
                    capabilities |= PH_HW_CAP_ACPI_TEMP;
            }

            // an output voltage outside linear mode is not decoded: neither it
            // nor its mode is asked again
            if (generic && vrm->ModeKnown[page] && (vrm->Mode[page] >> 5) != 0)
                vrm->Absent[page][0] = TRUE;
        }

        if (pages[i] < 2)
            second = at;

        // A controller strikes when its items were reached and none answered: contention is an answer, and an item
        // cancelled after another's failure was not reached. A read that failed counts against every one asked.
        if (asked[i])
        {
            BOOLEAN answered = FALSE;
            BOOLEAN reached = !read;
            BOOLEAN refused = read;

            for (ULONG item = first; read && item < at; item++)
            {
                NTSTATUS status = values[item].Status;

                if (NT_SUCCESS(status) || status == STATUS_RETRY || status == STATUS_DEVICE_BUSY)
                    answered = TRUE;
                if (status != STATUS_CANCELLED)
                    reached = TRUE;
                if (status != STATUS_CANCELLED && status != STATUS_ACCESS_DENIED)
                    refused = FALSE;
            }

            // the script refuses while it counts its identifications; a
            // refusal that lasts is its verdict that this is no regulator;
            // one that answered before is asked again when due
            if (generic && refused && reached)
            {
                if (++vrm->Denied >= PHP_HW_VRM_DENIED_PASSES)
                {
                    if (vrm->Answered)
                        PhpHwVrmGiveUp(vrm, now);
                    else
                        vrm->Ended = TRUE;
                }
            }
            else
            {
                if (generic)
                    vrm->Denied = 0;

                if (answered)
                {
                    vrm->Strikes = 0;

                    if (succeeded)
                    {
                        PhHwBackoffReset(&vrm->Retry);
                        PhHwBackoffReset(&PhpHwFamilies[PhpHwFamilyVrm].Backoff);
                    }
                }
                else if (reached && ++vrm->Strikes >= 3)
                {
                    PhpHwVrmGiveUp(vrm, now);
                }
            }
        }

        if (generic && asked[i] && read && !vrm->Rails)
        {
            BOOLEAN zero = FALSE;
            BOOLEAN one = FALSE;
            BOOLEAN oneRefused = second < at;
            BOOLEAN oneAbsent = TRUE;

            for (ULONG item = first; item < second; item++)
                zero = zero || NT_SUCCESS(values[item].Status);

            for (ULONG item = second; item < at; item++)
            {
                one = one || NT_SUCCESS(values[item].Status);
                oneRefused = oneRefused && values[item].Status == STATUS_ACCESS_DENIED;
            }

            for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
                oneAbsent = oneAbsent && vrm->Absent[1][q];

            if (one)
                vrm->Rails = 2;
            else if (zero && (oneRefused || oneAbsent))
                vrm->Rails = 1;

            if (vrm->Rails)
                PhpHwVrmList(i);
        }

        if (generic && asked[i] && !vrm->Ended)
        {
            ULONG rails = PHP_HW_VRM_PAGES;
            BOOLEAN absent = TRUE;

            if (vrm->Rails)
                rails = vrm->Rails;

            for (ULONG page = 0; page < rails; page++)
            {
                for (ULONG q = 0; q < PHP_HW_VRM_READINGS; q++)
                    absent = absent && vrm->Absent[page][q];
            }

            if (absent)
                vrm->Ended = TRUE;
        }

        if (!vrm->Ended)
            ended = FALSE;
    }

    if (!PhpHwVrmChipBus && PhpHwVrmCount < PHP_HW_VRM_MAX && PhpHwVrmAskWaiting(now))
        ended = FALSE;

    PhpHwVrmEnded = ended && !PhpHwVrmWaitingCount;
    PhpHwFamilies[PhpHwFamilyVrm].Capabilities = PhpHwVrmEnded ? 0 : capabilities;

    return PhpHwVrmEnded ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}

/**
 * Ends the session: the controllers are found again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwVrmEnd(
    VOID
    )
{
    PhpHwVrmStatus = STATUS_NOT_SUPPORTED;
    PhpHwVrmCount = 0;
    PhpHwVrmWaitingCount = 0;
    PhpHwVrmPasses = 0;
    PhpHwVrmEnded = FALSE;
    PhpHwVrmProbing = FALSE;
    PhpHwVrmChipBus = FALSE;
}

/**
 * Writes the VRM source's section of the hardware report.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwVrmDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR ended = L"";
    PCWSTR rowBoard = L"";

    if (PhpHwVrmEnded)
        ended = L", ended";
    if (PhpHwVrmRowBoard)
        rowBoard = L", the board's row (no discovery)";

    PhAppendFormatStringBuilder(
        Builder,
        L"  VR controllers: last read 0x%08lx, %lu found, %lu unidentified%s%s",
        PhpHwVrmStatus,
        PhpHwVrmCount,
        PhpHwVrmUnidentified,
        ended,
        rowBoard
        );

    if (PhpHwVrmChipBus)
        PhAppendFormatStringBuilder(Builder, L", on the Super I/O chip at slot %lu", PhpHwVrmChipSlot);

    PhAppendStringBuilder2(Builder, L"\n");

    for (ULONG i = 0; i < PhpHwVrmCount; i++)
    {
        PCWSTR controllerEnded = L"";

        if (PhpHwVrms[i].Ended)
            controllerEnded = L", ended";

        if (PhpHwVrms[i].Family == PhpHwPmbusFamilyGeneric)
        {
            PhAppendFormatStringBuilder(
                Builder,
                L"    %02Xh: family %d, revision %02Xh, %lu rail(s)%s",
                PhpHwVrms[i].Address,
                PhpHwVrms[i].Family,
                PhpHwVrms[i].Revision,
                (ULONG)PhpHwVrms[i].Rails,
                controllerEnded
                );
        }
        else
        {
            PhAppendFormatStringBuilder(
                Builder,
                L"    %02Xh: family %d%s",
                PhpHwVrms[i].Address,
                PhpHwVrms[i].Family,
                controllerEnded
                );
        }

        if (PhpHwVrms[i].GivenUp)
            PhAppendFormatStringBuilder(Builder, L", given up for %lu s", PhpHwVrms[i].Retry.Delay / 1000);

        PhAppendStringBuilder2(Builder, L"\n");
    }

    for (ULONG i = 0; i < PhpHwVrmWaitingCount; i++)
    {
        PhAppendFormatStringBuilder(
            Builder,
            L"    %02Xh at host %04lXh: identification failed, waiting %lu s\n",
            PhpHwVrmWaiting[i].Address,
            PhpHwVrmWaiting[i].Host,
            PhpHwVrmWaiting[i].Retry.Delay / 1000
            );
    }
}

// Collector sch5027: an SCH5027 hardware monitor on an Intel SMBus host at 2Ch-2Eh, accepted on its company and stepping
// when its configuration says it is monitoring; voltages, temperatures and fans read in one SMBus read an update (the
// high bytes before the low-bit registers, which latch when the high bytes are read).

#define PHP_HW_SCH5027_ID_BASE 0x53430000 // named sensor ids: + kind << 8 + index
#define PHP_HW_SCH5027_ITEMS 24

static CONST UCHAR PhpHwSch5027Commands[PHP_HW_SCH5027_ITEMS] =
{
    0x20, 0x21, 0x22, 0x23, 0x24, 0x99, 0x9A, // in0-in6
    0x25, 0x26, 0x27, // temperatures 1-3
    0x84, 0x85, 0x86, 0x87, 0x88, 0x89, // low bits
    0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, // fans 1-4, low byte first
};
static CONST USHORT PhpHwSch5027Nominal[7] = { 5000, 2250, 3300, 1125, 1125, 3300, 3300 }; // mV at full scale
static CONST UCHAR PhpHwSch5027InLsb[7] = { 3, 4, 4, 3, 2, 0, 0 }; // low-bit register (84h + n) of in0-in6
static CONST UCHAR PhpHwSch5027InShift[7] = { 4, 4, 0, 0, 0, 0, 4 };
static CONST UCHAR PhpHwSch5027TempLsb[3] = { 1, 2, 1 };
static CONST UCHAR PhpHwSch5027TempShift[3] = { 4, 4, 0 };

static ULONG PhpHwSch5027Host = 0;
static UCHAR PhpHwSch5027Address = 0;
static ULONG PhpHwSch5027Named[7 + 3 + 4];
static UCHAR PhpHwSch5027Fans = 0; // bit n: fan n + 1 has its input
static NTSTATUS PhpHwSch5027Status = STATUS_NOT_SUPPORTED; // the last read, for the report
static UCHAR PhpHwSch5027Strikes = 0;
static BOOLEAN PhpHwSch5027Ended = FALSE;
static BOOLEAN PhpHwSch5027Found = FALSE;
static ULONG PhpHwSch5027Hosts[PHP_HW_VRM_MAX_HOSTS];
static ULONG PhpHwSch5027HostCount = 0;
static BOOLEAN PhpHwSch5027Probing = FALSE; // another tool held the bus: the probe goes on from the host below
static ULONG PhpHwSch5027ProbeHost = 0;
static BOOLEAN PhpHwSch5027ProbeIdentified = FALSE; // the probe's host was identified
static ULONG PhpHwSch5027Refusal = ULONG_MAX; // the board's refused SMBus addresses

/**
 * Asks the hosts from the probe's host on: each Intel SMBus host's port 0 at 2Ch-2Eh for the identification and
 * configuration bytes, the chip accepted only on company 5Ch and stepping 69h and when started and ready, and its
 * sensors listed. Fan 3 has its input by configuration, fan 4 only at 2Eh (elsewhere its pin selects the address).
 * Another tool holding the bus stops it there.
 */
static VOID PhpHwSch5027ProbeHosts(
    VOID
    )
{
    static CONST UCHAR addresses[3] = { 0x2C, 0x2D, 0x2E };
    static CONST UCHAR commands[5] = { 0x3D, 0x3E, 0x3F, 0x40, 0x7F }; // device, company, stepping, CONFIG, CONFIG2
    UCHAR asked[3];
    ULONG askedCount = 0;

    PhpHwSch5027Probing = FALSE;

    for (ULONG a = 0; a < RTL_NUMBER_OF(addresses); a++)
    {
        if (!PhpHwSmbusAddressRefused(PhpHwSch5027Refusal, addresses[a]))
            asked[askedCount++] = addresses[a];
    }

    if (!askedCount)
        return;

    for (; PhpHwSch5027ProbeHost < PhpHwSch5027HostCount && !PhpHwSch5027Found; PhpHwSch5027ProbeHost++)
    {
        ULONG h = PhpHwSch5027ProbeHost;
        KPH_HW_SMBUS_ITEM items[RTL_NUMBER_OF(addresses) * RTL_NUMBER_OF(commands)];
        KPH_HW_VALUE32 values[RTL_NUMBER_OF(addresses) * RTL_NUMBER_OF(commands)];
        NTSTATUS status;

        if (!PhpHwSch5027ProbeIdentified)
        {
            KPH_HW_SMBUS_HOST identity;

            status = KphHwSmbusIdentify(PhpHwSch5027Hosts[h], &identity);

            if (status == STATUS_RETRY)
            {
                PhpHwSch5027Probing = TRUE;
                return;
            }

            if (!NT_SUCCESS(status))
                continue;

            PhpHwSch5027ProbeIdentified = TRUE;
        }

        for (ULONG i = 0; i < askedCount * RTL_NUMBER_OF(commands); i++)
        {
            items[i].Address = asked[i / RTL_NUMBER_OF(commands)];
            items[i].Command = commands[i % RTL_NUMBER_OF(commands)];
            items[i].Protocol = KPH_HW_SMBUS_BYTE;
            items[i].Page = 0;
        }

        status = KphHwSmbusRead(PhpHwSch5027Hosts[h], 0, items, askedCount * RTL_NUMBER_OF(commands), values);

        // Another tool on the bus at an item leaves the rest unread: the host is asked again.
        for (ULONG i = 0; NT_SUCCESS(status) && i < askedCount * RTL_NUMBER_OF(commands); i++)
        {
            if (values[i].Status == STATUS_RETRY)
                status = STATUS_RETRY;
        }

        if (status == STATUS_RETRY)
        {
            PhpHwSch5027Probing = TRUE;
            return;
        }

        PhpHwSch5027ProbeIdentified = FALSE;

        if (!NT_SUCCESS(status))
            continue;

        for (ULONG a = 0; a < askedCount && !PhpHwSch5027Found; a++)
        {
            PKPH_HW_VALUE32 id = &values[a * RTL_NUMBER_OF(commands)];

            if (!NT_SUCCESS(id[1].Status) || !NT_SUCCESS(id[2].Status) || id[1].Value != 0x5C || id[2].Value != 0x69)
                continue;

            // CONFIG bit 0 is started and bit 2 ready: a monitor the firmware left stopped converts nothing.
            if (!NT_SUCCESS(id[3].Status) || (id[3].Value & 0x05) != 0x05)
                continue;

            PhpHwSch5027Fans = 0x03;

            if (NT_SUCCESS(id[4].Status) && (id[4].Value & 0x04))
                PhpHwSch5027Fans |= 0x04;
            if (asked[a] == 0x2E)
                PhpHwSch5027Fans |= 0x08;

            PhpHwSch5027Host = PhpHwSch5027Hosts[h];
            PhpHwSch5027Address = asked[a];
            PhpHwSch5027Found = TRUE;
        }
    }

    if (!PhpHwSch5027Found)
        return;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSch5027Named); i++)
    {
        PH_HW_NAMED_SENSOR_KIND kind;
        PPH_STRING name;
        ULONG index;

        if (i >= 10 && !(PhpHwSch5027Fans & (1 << (i - 10))))
        {
            PhpHwSch5027Named[i] = ULONG_MAX;
            continue;
        }

        if (i < 7)
        {
            kind = PhHwNamedSensorAcpiVoltage;
            index = i;
            name = PhFormatString(L"SCH5027 in%lu", index);
        }
        else if (i < 10)
        {
            kind = PhHwNamedSensorAcpiTemperature;
            index = i - 7;
            name = PhFormatString(L"SCH5027 temperature %lu", index + 1);
        }
        else
        {
            kind = PhHwNamedSensorFanSpeed;
            index = i - 10;
            name = PhFormatString(L"SCH5027 fan %lu", index + 1);
        }

        PhpHwSch5027Named[i] = PhpHwAddNamedSensor(kind, 0, PHP_HW_SCH5027_ID_BASE + ((ULONG)kind << 8) + index, name->Buffer);
        PhDereferenceObject(name);
    }
}

/**
 * Finds an SCH5027 once a session.
 *
 * \return STATUS_SUCCESS (also when another tool held the bus: the pass goes on with the probe), or
 * STATUS_NOT_SUPPORTED when there is none.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwSch5027Probe(
    VOID
    )
{
    PhpHwSch5027Found = FALSE;
    PhpHwSch5027HostCount = PhpHwEnumeratePciFunctions(0x8086, 0x8086, 0x0C05, NULL, 0, FALSE, PhpHwSch5027Hosts, RTL_NUMBER_OF(PhpHwSch5027Hosts));
    PhpHwSch5027ProbeHost = 0;
    PhpHwSch5027ProbeIdentified = FALSE;
    PhpHwSch5027Refusal = PhpHwSmbusBoardRefusal();
    PhpHwSch5027ProbeHosts();

    if (PhpHwSch5027Probing)
        return STATUS_SUCCESS;

    return PhpHwSch5027Found ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;
}

/**
 * Reads and publishes the monitor: a voltage is its 12-bit reading of the input's nominal full scale, a temperature
 * the 12-bit two's complement degrees C (-128 no value), a fan 5400000 / count RPM (0 and FFFFh no value). Three
 * failed reads in a row end the source; another tool holding the bus is a retry.
 *
 * \return STATUS_RETRY when another tool held the bus, STATUS_NOT_SUPPORTED once ended, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwSch5027Pass(
    VOID
    )
{
    KPH_HW_SMBUS_ITEM items[PHP_HW_SCH5027_ITEMS];
    KPH_HW_VALUE32 values[PHP_HW_SCH5027_ITEMS];
    ULONG capabilities = 0;
    BOOLEAN read;
    BOOLEAN contended = FALSE;

    if (PhpHwSch5027Probing)
    {
        PhpHwSch5027ProbeHosts();

        if (PhpHwSch5027Probing)
            return STATUS_RETRY;
    }

    if (PhpHwSch5027Ended || !PhpHwSch5027Found)
        return STATUS_NOT_SUPPORTED;

    for (ULONG i = 0; i < PHP_HW_SCH5027_ITEMS; i++)
    {
        items[i].Address = PhpHwSch5027Address;
        items[i].Command = PhpHwSch5027Commands[i];
        items[i].Protocol = KPH_HW_SMBUS_BYTE;
        items[i].Page = 0;
    }

    PhpHwSch5027Status = KphHwSmbusRead(PhpHwSch5027Host, 0, items, PHP_HW_SCH5027_ITEMS, values);

    if (PhpHwSch5027Status == STATUS_RETRY)
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwSch5027Named); i++)
            PhpHwSetNamedSensor(PhpHwSch5027Named[i], FALSE, 0.0f);

        return STATUS_RETRY;
    }

    read = NT_SUCCESS(PhpHwSch5027Status);

    for (ULONG i = 0; i < PHP_HW_SCH5027_ITEMS; i++)
    {
        if (read && !NT_SUCCESS(values[i].Status))
        {
            read = FALSE;
            contended = values[i].Status == STATUS_RETRY || values[i].Status == STATUS_DEVICE_BUSY;
        }
    }

    if (read)
        PhpHwSch5027Strikes = 0;
    else if (!contended && ++PhpHwSch5027Strikes >= 3)
        PhpHwSch5027Ended = TRUE;

    for (ULONG i = 0; i < 7; i++)
    {
        ULONG reading = read ? ((values[i].Value & 0xFF) << 8) | ((values[10 + PhpHwSch5027InLsb[i]].Value << PhpHwSch5027InShift[i]) & 0xF0) : 0;

        FLOAT volts = 0.0f;

        if (read)
            volts = (FLOAT)reading * PhpHwSch5027Nominal[i] / 49152.0f / 1000.0f;

        PhpHwSetNamedSensor(PhpHwSch5027Named[i], read, volts);
    }

    for (ULONG i = 0; i < 3; i++)
    {
        SHORT reading = read ? (SHORT)(((values[7 + i].Value & 0xFF) << 8) | ((values[10 + PhpHwSch5027TempLsb[i]].Value << PhpHwSch5027TempShift[i]) & 0xF0)) : 0;
        BOOLEAN valid = read && (values[7 + i].Value & 0xFF) != 0x80;
        FLOAT celsius = 0.0f;

        if (valid)
            celsius = reading / 256.0f;

        PhpHwSetNamedSensor(PhpHwSch5027Named[7 + i], valid, celsius);
    }

    for (ULONG i = 0; i < 4; i++)
    {
        ULONG count = read ? (values[16 + i * 2].Value & 0xFF) | ((values[17 + i * 2].Value & 0xFF) << 8) : 0;
        BOOLEAN valid = read && (PhpHwSch5027Fans & (1 << i)) && count != 0 && count != 0xFFFF;
        FLOAT rpm = 0.0f;

        if (valid)
            rpm = 5400000.0f / count;

        PhpHwSetNamedSensor(PhpHwSch5027Named[10 + i], valid, rpm);

        if (valid)
            capabilities |= PH_HW_CAP_FAN_SPEED;
    }

    if (read)
        capabilities |= PH_HW_CAP_ACPI_TEMP;

    PhpHwFamilies[PhpHwFamilySch5027].Capabilities = PhpHwSch5027Ended ? 0 : capabilities;

    return PhpHwSch5027Ended ? STATUS_NOT_SUPPORTED : STATUS_SUCCESS;
}

/**
 * Ends the session: the monitor is found again at the next.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwSch5027End(
    VOID
    )
{
    PhpHwSch5027Status = STATUS_NOT_SUPPORTED;
    PhpHwSch5027Found = FALSE;
    PhpHwSch5027Strikes = 0;
    PhpHwSch5027Ended = FALSE;
    PhpHwSch5027Probing = FALSE;
}

/**
 * Writes the SCH5027 source's section of the hardware report.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwSch5027Diagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR found = L"not found";
    PCWSTR ended = L"";

    if (PhpHwSch5027Found)
        found = L"found";
    if (PhpHwSch5027Ended)
        ended = L", ended";

    PhAppendFormatStringBuilder(
        Builder,
        L"  SCH5027: last read 0x%08lx, %s%s\n",
        PhpHwSch5027Status,
        found,
        ended
        );
}
