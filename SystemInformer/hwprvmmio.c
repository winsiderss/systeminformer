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

// Collector mmio: the memory windows of the Intel host bridge (MCHBAR) and the processor thermal device (BAR0), one
// KphHwPciMmioRead per window that has registers left per update. Every register of the table is offered to every
// window; the items' statuses prune it, and a register one window answers is not asked of a later one. A server's
// memory controller functions (one a package, in bus order) add their controllers' free-running read and write
// counters, each package's own bandwidth.

#define PHP_HW_MMIO_INTEL_VENDOR_ID 0x8086
#define PHP_HW_MMIO_HOST_BRIDGE_CLASS 0x0600
#define PHP_HW_MMIO_SIGNAL_PROCESSING_CLASS 0x1180
#define PHP_HW_MMIO_MAX_CANDIDATES 16
#define PHP_HW_MMIO_MAX_WINDOWS (PHP_HW_MMIO_MAX_CANDIDATES * 2)
#define PHP_HW_MMIO_STRIKE_LIMIT 3 // failures in a row of a register or a call
#define PHP_HW_MMIO_MC_DEVICE_ID 0x3451 // Ice Lake-SP/D memory controller function
#define PHP_HW_MMIO_MC_FIRST_WINDOW 3 // the pcimmio window of controller 0
#define PHP_HW_MMIO_MC_CONTROLLERS 4
#define PHP_HW_MMIO_MC_READS 0x2290 // 48-bit free-running counters, 64 bytes a count
#define PHP_HW_MMIO_MC_WRITES 0x2298
#define PHP_HW_MMIO_MC_COUNTER_MASK 0xFFFFFFFFFFFFULL
#define PHP_HW_MMIO_RAPL_LIMITED_ID 1 // named residency sensor id of PACKAGE_RAPL_PERF_STATUS; LPIT S0ix is 0
#define PHP_HW_MMIO_GT_CLOCK_ID 0x47540000 // named sensor id of the MCHBAR graphics clock
#define PHP_HW_MMIO_GT_VOLTAGE_ID 0x47560000 // named sensor id of the 7070h graphics voltage
#define PHP_HW_MMIO_VDDQ_TX_ID 0x56510000 // named sensor id of the MC_BIOS_DATA VDDQ TX voltage
#define PHP_HW_MMIO_SA_VOLTAGE_ID 0x53560000 // named sensor id of the SA_PERF_STATUS system agent voltage
#define PHP_HW_MMIO_D2D_CLOCK_ID 0x44320000 // named sensor id of the 5940h die-to-die clock
#define PHP_HW_MMIO_NGU_CLOCK_ID 0x4E470000 // named sensor id of the 5940h NGU clock
#define PHP_HW_MMIO_PACKAGE_TEMP_ID 0x4D500000 // named sensor id of the package temperature beside the MSR's
#define PHP_HW_MMIO_SA_TEMP_ID 0x53410000 // named sensor id of the system agent temperature
#define PHP_HW_MMIO_EDRAM_TEMP_ID 0x45440000 // named sensor id of the EDRAM temperature
#define PHP_HW_MMIO_CAMERA_TEMP_ID 0x43550000 // named sensor id of the camera unit temperature
#define PHP_HW_MMIO_PCH_ID_BASE 0x50430000 // named sensor ids of the older PCH's memory temperatures: + index
#define PHP_HW_MMIO_PCH_TEMPS 4 // the memory controller, then DIMMs 0 to 2
#define PHP_HW_MMIO_PCH_THERMOMETER_GATED 0x3B32 // its thermometer byte gates the reported byte
#define PHP_HW_MMIO_MEMORY_TEMP_ID 0x4D540000 // named sensor ids of the memory temperatures: + index
#define PHP_HW_MMIO_RANK_TEMPS 3 // channel rank maxima, then two DIMMs of two channels
#define PHP_HW_MMIO_MEMORY_TEMPS (PHP_HW_MMIO_RANK_TEMPS + 4)
#define PHP_HW_MMIO_LIMIT_FIRST_ID 0x4D4C0000 // named sensor ids of the dynamic PL1 and PL2: + index
#define PHP_HW_MMIO_IMC_COUNT_BYTES 64 // bytes per IMC data read/write count
#define PHP_HW_MMIO_IMC_BYTES_PER_TRANSFER_BOUND 32 // twice the 16 bytes per transfer of two 64-bit client channels
#define PHP_HW_MMIO_IMC_DATA_RATE_BOUND 12000.0f // MT/s when the data rate is unknown
#define PHP_HW_MMIO_IMC_DATA_RATE_BOUND_32 4800.0f // MT/s when unknown, parts with 32-bit counters (DDR3/DDR4)
#define PHP_HW_MMIO_IMC_MAX_INTERVAL 10.0f // seconds; a longer interval is a gap
#define PHP_HW_MMIO_BUS_KHZ_MIN 4001 // the bus clock in BCLK_FREQ, kHz
#define PHP_HW_MMIO_BUS_KHZ_MAX 800000
#define PHP_HW_MMIO_BUS_KHZ_MAX_HIGH 199999 // in BCLK_FREQ bits 63:32

typedef enum _PHP_HW_MMIO_REG
{
    PhpHwMmioPackageTemperature,
    PhpHwMmioPp0Temperature,
    PhpHwMmioPp1Temperature,
    PhpHwMmioPowerLimit1,
    PhpHwMmioPowerLimit2,
    PhpHwMmioRaplPerfStatus,
    PhpHwMmioMcBiosData,
    PhpHwMmioSaPerfStatus,
    PhpHwMmioBclkFreq,
    PhpHwMmioMemssBiosData,
    PhpHwMmioImcReads32,
    PhpHwMmioImcWrites32,
    PhpHwMmioImc0Reads,
    PhpHwMmioImc0Writes,
    PhpHwMmioImc0ReadsAlt,
    PhpHwMmioImc0WritesAlt,
    PhpHwMmioImc1Reads,
    PhpHwMmioImc1Writes,
    PhpHwMmioImc1ReadsAlt,
    PhpHwMmioImc1WritesAlt,
    PhpHwMmioGtPerfStatus,
    PhpHwMmioGtPerfStatusLp, // Apollo Lake, Gemini Lake: GT_PERF_STATUS at 7070h, in place of PhpHwMmioGtPerfStatus
    PhpHwMmioSaTemperature,
    PhpHwMmioRankTemperature,
    PhpHwMmioDimmTemperature0,
    PhpHwMmioDimmTemperature1,
    PhpHwMmioEdramTemperature,
    PhpHwMmioSocTemperature, // Atom: in place of the 5978h block and 5C00h
    PhpHwMmioSaPerfStatusHigh, // SA_PERF_STATUS bits 63:32
    PhpHwMmioD2dNguRatio,
    PhpHwMmioPchTemp, // the PCH thermal function's TEMP
    PhpHwMmioPchThermometer, // the older PCH thermal function's thermometer read byte
    PhpHwMmioPchDimms, // the older PCH thermal function's DIMM temperatures
    PhpHwMmioPchReported, // the older PCH thermal function's PCH and memory controller temperatures
    PhpHwMmioBclkFreqHigh, // BCLK_FREQ bits 63:32
    PhpHwMmioPowerUnit, // probe only from here
    PhpHwMmioTemperatureTarget,
    PhpHwMmioRpStateCap,
    PhpHwMmioFreqInfo,
    PhpHwMmioPchTsel, // the PCH thermal function's TSEL
    PhpHwMmioMaximum
} PHP_HW_MMIO_REG;

C_ASSERT(PhpHwMmioMaximum <= 64);

typedef struct _PHP_HW_MMIO_REG_INFO
{
    ULONG Offset;
    ULONG Width;
    CHAR Imc; // 'R' data reads, 'W' data writes, 0 otherwise
} PHP_HW_MMIO_REG_INFO;

static CONST PHP_HW_MMIO_REG_INFO PhpHwMmioRegInfo[PhpHwMmioMaximum] =
{
    { PH_INTEL_MCHBAR_PKG_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_PP0_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_PP1_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_PKG_POWER_LIMIT, 4, 0 },
    { PH_INTEL_MCHBAR_PKG_POWER_LIMIT + 4, 4, 0 },
    { PH_INTEL_MCHBAR_RAPL_PERF_STATUS, 4, 0 },
    { PH_INTEL_MCHBAR_MC_BIOS_DATA, 4, 0 },
    { PH_INTEL_MCHBAR_SA_PERF_STATUS, 4, 0 },
    { PH_INTEL_MCHBAR_BCLK_FREQ, 4, 0 },
    { PH_INTEL_MCHBAR_MEMSS_BIOS_DATA, 4, 0 },
    { PH_INTEL_MCHBAR_IMC_DATA_READS, 4, 'R' },
    { PH_INTEL_MCHBAR_IMC_DATA_WRITES, 4, 'W' },
    { PH_INTEL_MCHBAR_IMC_READS, 8, 'R' },
    { PH_INTEL_MCHBAR_IMC_WRITES, 8, 'W' },
    { PH_INTEL_MCHBAR_IMC_READS_ALT, 8, 'R' },
    { PH_INTEL_MCHBAR_IMC_WRITES_ALT, 8, 'W' },
    { PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_IMC_READS, 8, 'R' },
    { PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_IMC_WRITES, 8, 'W' },
    { PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_IMC_READS_ALT, 8, 'R' },
    { PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_IMC_WRITES_ALT, 8, 'W' },
    { PH_INTEL_MCHBAR_GT_PERF_STATUS, 4, 0 },
    { PH_INTEL_MCHBAR_GT_PERF_STATUS_LP, 4, 0 },
    { PH_INTEL_MCHBAR_SA_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_CHANNEL_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_DIMM_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_DIMM_TEMPERATURE + 4, 4, 0 },
    { PH_INTEL_MCHBAR_EDRAM_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_SOC_TEMPERATURE, 4, 0 },
    { PH_INTEL_MCHBAR_SA_PERF_STATUS + 4, 4, 0 },
    { PH_INTEL_MCHBAR_D2D_NGU_RATIO, 4, 0 },
    { PH_INTEL_PCH_THERMAL_TEMP, 2, 0 },
    { PH_INTEL_PCH_THERMAL_TSTR, 1, 0 },
    { PH_INTEL_PCH_THERMAL_DTV, 4, 0 },
    { PH_INTEL_PCH_THERMAL_ITV, 4, 0 },
    { PH_INTEL_MCHBAR_BCLK_FREQ + 4, 4, 0 },
    { PH_INTEL_MCHBAR_PKG_POWER_UNIT, 4, 0 },
    { PH_INTEL_MCHBAR_TEMPERATURE_TARGET, 4, 0 },
    { PH_INTEL_MCHBAR_RP_STATE_CAP, 4, 0 },
    { PH_INTEL_MCHBAR_FREQ_INFO_REC, 4, 0 },
    { PH_INTEL_PCH_THERMAL_TSEL, 1, 0 },
};

// MCHBAR memory controller register layouts.
typedef enum _PHP_HW_MMIO_TIMINGS_FORMAT
{
    PhpHwMmioTimingsNone,
    PhpHwMmioTimingsSnb, // Sandy Bridge, Ivy Bridge
    PhpHwMmioTimingsHsw, // Haswell, Broadwell
    PhpHwMmioTimingsSkl, // Skylake through Comet Lake
    PhpHwMmioTimingsIcl, // Ice Lake, Rocket Lake
    PhpHwMmioTimingsTglU, // Tiger Lake U
    PhpHwMmioTimingsTglH, // Tiger Lake H
    PhpHwMmioTimingsAdl, // Alder Lake, Raptor Lake
    PhpHwMmioTimingsMtl, // Meteor, Arrow Lake
    PhpHwMmioTimingsLnl, // Lunar Lake: the Meteor Lake layout without SC_GS_CFG
    PhpHwMmioTimingsPtl // Panther, Wildcat Lake: TC_PRE, TC_CAS and TC_ACT of the Meteor Lake layout, all that is published
} PHP_HW_MMIO_TIMINGS_FORMAT;

#define PHP_HW_MMIO_TIMINGS_REGISTERS 17 // the slots of PHP_HW_MMIO_TIMING_SLOT, by format
#define PHP_HW_MMIO_TIMINGS_PWRDN 9 // TC_PWRDN's slot
#define PHP_HW_MMIO_TIMINGS_CHANNELS 4
#define PHP_HW_MMIO_CONFIG_REGISTERS (2 + 2 * 3 + 3 + PH_INTEL_MCHBAR_DUNITS + PH_INTEL_MCHBAR_QCLK_POINTS)

/**
 * A timing register of a format: its offset from the channel base (0 past the
 * first slot when the format has none), its width, and whether the channel is
 * decoded without it. The slots, in order: TC_PRE, SC_GS_CFG, TC_RFTP, TC_ODT
 * (TC_CAS on Meteor and Lunar Lake), TC_ACT, TC_RDRD, TC_RDWR, TC_WRRD,
 * TC_WRWR, TC_PWRDN, SC_GS_CFG's high half, TC_SRFTP, TC_SREXITTP, the high
 * halves of TC_ACT, TC_RFTP and TC_SREXITTP, and the register at 488h.
 */
typedef struct _PHP_HW_MMIO_TIMING_SLOT
{
    USHORT Offset;
    UCHAR Width;
    BOOLEAN Required;
} PHP_HW_MMIO_TIMING_SLOT;

typedef struct _PHP_HW_MMIO_TIMING_FIELD
{
    UCHAR Entry; // PH_HW_MEMORY_TIMING
    UCHAR Slot;
    UCHAR High;
    UCHAR Low;
} PHP_HW_MMIO_TIMING_FIELD;
typedef const PHP_HW_MMIO_TIMING_FIELD* PCPHP_HW_MMIO_TIMING_FIELD;

typedef struct _PHP_HW_MMIO_MEMORY_CONFIG
{
    ULONG Valid; // bit 0 MemConfig, bits 1-6 Mad, bits 7-10 Drp0, bit 11 QclkPoint
    ULONG MemConfig; // MEMSS_PMA_CR_MEM_CONFIG
    ULONG Mad[2][3]; // per IMC: MAD_INTER_CHANNEL, MAD_DIMM_CH0, MAD_DIMM_CH1
    ULONG Drp0[PH_INTEL_MCHBAR_DUNITS]; // Apollo Lake, Gemini Lake
    ULONG QclkPoint; // the fastest of MEMSS_PMA_CR_QCLK_POINT0-3 (Panther, Wildcat Lake)
} PHP_HW_MMIO_MEMORY_CONFIG;

typedef struct _PHP_HW_MMIO_REGISTER
{
    BOOLEAN Disabled; // not asked of this window
    UCHAR Strikes;
} PHP_HW_MMIO_REGISTER, *PPHP_HW_MMIO_REGISTER;

typedef struct _PHP_HW_MMIO_WINDOW
{
    ULONG Locator;
    ULONG Window; // KPH_HW_WINDOW_MCHBAR or KPH_HW_WINDOW_BAR0
    USHORT Device;
    BOOLEAN Disabled; // the whole window
    UCHAR Strikes; // failed calls in a row
    PH_HW_BACKOFF Retry;
    ULONG64 Valid; // 1 << PHP_HW_MMIO_REG answered this pass
    ULONG64 LastValid;
    ULONG64 Value[PhpHwMmioMaximum];
    ULONG64 LastValue[PhpHwMmioMaximum];
    PHP_HW_MMIO_REGISTER Registers[PhpHwMmioMaximum];
} PHP_HW_MMIO_WINDOW, *PPHP_HW_MMIO_WINDOW;

// A server memory controller function: its controllers' counters of the last two passes.
typedef struct _PHP_HW_MMIO_MC
{
    ULONG Locator;
    ULONG Windows; // bit per controller the function has
    ULONG Controllers; // bit per controller still read
    ULONG Valid; // bit per controller read this pass
    ULONG LastValid;
    UCHAR Strikes[PHP_HW_MMIO_MC_CONTROLLERS];
    ULONG64 Reads[PHP_HW_MMIO_MC_CONTROLLERS];
    ULONG64 Writes[PHP_HW_MMIO_MC_CONTROLLERS];
    ULONG64 LastReads[PHP_HW_MMIO_MC_CONTROLLERS];
    ULONG64 LastWrites[PHP_HW_MMIO_MC_CONTROLLERS];
} PHP_HW_MMIO_MC, *PPHP_HW_MMIO_MC;

static PH_CPU_IDENTITY PhpHwMmioIdentity;
static PPHP_HW_MMIO_MC PhpHwMmioMcs = NULL; // one a package, or none
static ULONG PhpHwMmioMcCount = 0;
static ULONG PhpHwMmioCandidateCount = 0;
static ULONG PhpHwMmioWindowCount = 0;
static PPHP_HW_MMIO_WINDOW PhpHwMmioWindows = NULL; // PHP_HW_MMIO_MAX_WINDOWS
static ULONG PhpHwMmioOwned = 0; // the capabilities the active registers own
static BOOLEAN PhpHwMmioOwnedStale = TRUE; // a register or window was disabled since PhpHwMmioOwned
static BOOLEAN PhpHwMmioChipset = FALSE; // the PCH thermal function gave the chipset temperature
static FLOAT PhpHwMmioUnitWatts = 0.0f; // watts a power limit increment
static ULONG PhpHwMmioLimitIndex[2] = { ULONG_MAX, ULONG_MAX }; // the named PL1 and PL2 sensors
static ULONG PhpHwMmioRaplLimitedIndex = ULONG_MAX; // the named residency sensor
static ULONG PhpHwMmioGtIndex = ULONG_MAX; // the named graphics clock
static ULONG PhpHwMmioGtVoltageIndex = ULONG_MAX; // the named 7070h graphics voltage
static ULONG PhpHwMmioVddqIndex = ULONG_MAX; // the named VDDQ TX voltage
static ULONG PhpHwMmioSaVoltageIndex = ULONG_MAX; // the named system agent voltage
static ULONG PhpHwMmioSaVoltageShift = 0; // the voltage's first bit in SA_PERF_STATUS bits 63:32; 0 for none
static ULONG PhpHwMmioD2dIndex = ULONG_MAX; // the named die-to-die clock
static ULONG PhpHwMmioNguIndex = ULONG_MAX; // the named NGU clock

// Family 6 models whose 5940h carries the D2D and NGU ratios.
static CONST UCHAR PhpHwMmioD2dNguModels[] =
{
    0xCC, 0xD5, 0xE5,
};

// Family 6 models whose SA_PERF_STATUS carries the system agent voltage in bits 55:40.
static CONST UCHAR PhpHwMmioSaVoltageModels[] =
{
    0x66, 0x67, 0x6A, 0x6C, 0x7D, 0x7E, 0x8C, 0x8D, 0x8F, 0x95, 0x97, 0x9A, 0x9D, 0xA7, 0xA8, 0xAA, 0xAC, 0xAD, 0xAE,
    0xB7, 0xBA, 0xBE, 0xBF, 0xCF, 0xD7,
};

// Family 6 models whose SA_PERF_STATUS carries the system agent voltage in bits 61:46.
static CONST UCHAR PhpHwMmioSaVoltageHighModels[] =
{
    0xB5, 0xBC, 0xBD, 0xC5, 0xC6, 0xCA, 0xCC, 0xD5, 0xE5,
};

// Family 6 models whose BCLK_FREQ carries the processor's bus clock in bits 63:32, not 31:0.
static CONST UCHAR PhpHwMmioBusClockHighModels[] =
{
    0xB5, 0xC5, 0xC6,
};

// Family 6 models whose MC_BIOS_DATA carries the VDDQ TX voltage, bits 26:17 in 5 mV.
static CONST UCHAR PhpHwMmioVddqModels[] =
{
    0x8F, 0x95, 0x97, 0x9A, 0xB7, 0xBA, 0xBE, 0xBF, 0xCF, 0xD7,
};
static ULONG PhpHwMmioPackageIndex = ULONG_MAX; // the named package temperature
static ULONG PhpHwMmioSaIndex = ULONG_MAX; // the named system agent temperature
static ULONG PhpHwMmioEdramIndex = ULONG_MAX; // the named EDRAM temperature
static ULONG PhpHwMmioCameraIndex = ULONG_MAX; // the named camera unit temperature
// the older PCH's named memory controller and DIMM temperatures
static ULONG PhpHwMmioPchIndex[PHP_HW_MMIO_PCH_TEMPS] = { ULONG_MAX, ULONG_MAX, ULONG_MAX, ULONG_MAX };
// the named memory temperatures
static ULONG PhpHwMmioMemoryIndex[PHP_HW_MMIO_MEMORY_TEMPS] = { ULONG_MAX, ULONG_MAX, ULONG_MAX, ULONG_MAX, ULONG_MAX, ULONG_MAX, ULONG_MAX };
static ULONG PhpHwMmioSmbiosDataRate = 0; // the SMBIOS configured speed, MT/s; 0 when unknown
static ULONG PhpHwMmioGtCaps = 0; // RP_STATE_CAP at the probe, for the report
static ULONG PhpHwMmioGtRpe = 0; // FREQ_INFO_REC at the probe, for the report
static ULONG PhpHwMmioGtPerfStatusLast = 0; // GT_PERF_STATUS, for the report
static ULONG PhpHwMmioGtPerfStatusPeak = 0; // the GT_PERF_STATUS with the highest decoded clock, for the report
static BOOLEAN PhpHwMmioDataRateRejected = FALSE; // the decoded data rate disagreed with SMBIOS
static BOOLEAN PhpHwMmioHostBridge = FALSE; // the first candidate is the host bridge
static PHP_HW_MMIO_TIMINGS_FORMAT PhpHwMmioTimingsFormat = PhpHwMmioTimingsNone;
static BOOLEAN PhpHwMmioTimingsValid = FALSE;
static PH_HW_MEMORY_TIMINGS PhpHwMmioTimings;
static PHP_HW_MMIO_MEMORY_CONFIG PhpHwMmioMemoryConfig;
static ULONG64 PhpHwMmioSampleTime = 0;
static ULONG64 PhpHwMmioLastSampleTime = 0;

static BOOLEAN PhpHwMmioProbeOnly(
    _In_ PHP_HW_MMIO_REG Reg
    )
{
    return Reg >= PhpHwMmioPowerUnit;
}

/**
 * Applies the session failure policy to a register of a window: a refused one leaves the window at once; an asleep
 * device is no value, not a failure; anything else strikes.
 *
 * \return TRUE when the value is usable.
 */
static BOOLEAN PhpHwMmioApplyStatus(
    _Inout_ PPHP_HW_MMIO_WINDOW Window,
    _In_ PHP_HW_MMIO_REG Reg,
    _In_ NTSTATUS Status
    )
{
    PPHP_HW_MMIO_REGISTER reg = &Window->Registers[Reg];

    if (NT_SUCCESS(Status))
    {
        reg->Strikes = 0;
        return TRUE;
    }

    switch (Status)
    {
    case STATUS_RETRY:
    case STATUS_DEVICE_NOT_READY: // asleep, or all ones
    case STATUS_DEVICE_POWERED_OFF:
    case STATUS_CANCELLED:
        break;
    case STATUS_ACCESS_DENIED: // not permitted
        reg->Disabled = TRUE;
        PhpHwMmioOwnedStale = TRUE;
        break;
    default:
        if (++reg->Strikes >= PHP_HW_MMIO_STRIKE_LIMIT)
        {
            reg->Disabled = TRUE;
            PhpHwMmioOwnedStale = TRUE;
            PhTraceInfo("Hardware sensor window 0x%lx:%lu offset 0x%lx unavailable: 0x%lx", Window->Locator, Window->Window, PhpHwMmioRegInfo[Reg].Offset, Status);
        }
        break;
    }

    return FALSE;
}

/**
 * Reads the registers a window still has, in one call.
 *
 * \param Window The window.
 * \param Probe Read the probe-only registers too.
 * \return The status of the call; STATUS_SUCCESS when the window had nothing to read.
 */
static NTSTATUS PhpHwMmioReadWindow(
    _Inout_ PPHP_HW_MMIO_WINDOW Window,
    _In_ BOOLEAN Probe
    )
{
    KPH_HW_WINDOW_ITEM items[PhpHwMmioMaximum];
    KPH_HW_VALUE64 values[PhpHwMmioMaximum];
    PHP_HW_MMIO_REG regs[PhpHwMmioMaximum];
    ULONG count = 0;
    NTSTATUS status;

    Window->LastValid = Window->Valid;
    memcpy(Window->LastValue, Window->Value, sizeof(Window->Value));
    Window->Valid = 0;

    if (Window->Disabled || !PhHwBackoffDue(&Window->Retry, PHP_HW_BACKOFF_NOW()))
        return STATUS_SUCCESS;

    for (PHP_HW_MMIO_REG reg = 0; reg < PhpHwMmioMaximum; reg++)
    {
        if (Window->Registers[reg].Disabled || (!Probe && PhpHwMmioProbeOnly(reg)))
            continue;

        items[count].Offset = PhpHwMmioRegInfo[reg].Offset;
        items[count].Width = PhpHwMmioRegInfo[reg].Width;
        regs[count] = reg;
        count++;
    }

    if (!count)
        return STATUS_SUCCESS;

    status = KphHwPciMmioRead(Window->Locator, Window->Window, items, count, values);

    // Contention backs the whole family off; a refused window leaves the plan;
    // any other failure strikes, and the strike limit gives the window up.
    if (status == STATUS_RETRY || status == STATUS_DEVICE_NOT_READY || status == STATUS_DEVICE_POWERED_OFF)
        return status;

    if (status == STATUS_ACCESS_DENIED || status == STATUS_NOT_SUPPORTED)
    {
        Window->Disabled = TRUE;
        PhpHwMmioOwnedStale = TRUE;
        PhTraceInfo("Hardware sensor window 0x%lx:%lu unavailable: 0x%lx", Window->Locator, Window->Window, status);
        return status;
    }

    if (!NT_SUCCESS(status))
    {
        if (++Window->Strikes >= PHP_HW_MMIO_STRIKE_LIMIT)
        {
            Window->Strikes = 0;
            PhHwBackoffFail(&Window->Retry, PHP_HW_BACKOFF_NOW());
            PhTraceInfo("Hardware sensor window 0x%lx:%lu gave up: 0x%lx", Window->Locator, Window->Window, status);
        }

        return status;
    }

    Window->Strikes = 0;

    for (ULONG i = 0; i < count; i++)
    {
        if (!PhpHwMmioApplyStatus(Window, regs[i], values[i].Status))
            continue;

        Window->Value[regs[i]] = values[i].Value;
        Window->Valid |= 1ULL << regs[i];
    }

    if (Window->Valid)
        PhHwBackoffReset(&Window->Retry);

    return status;
}

/**
 * Retrieves a register from the first window that answered it this pass.
 */
_Success_(return)
static BOOLEAN PhpHwMmioValue(
    _In_ PHP_HW_MMIO_REG Reg,
    _Out_ PULONG Value
    )
{
    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        if (PhpHwMmioWindows[i].Valid & (1ULL << Reg))
        {
            *Value = (ULONG)PhpHwMmioWindows[i].Value[Reg];
            return TRUE;
        }
    }

    return FALSE;
}

/**
 * Decodes a memory temperature: a channel rank maximum, then the DIMMs of channel 0 and channel 1.
 */
_Success_(return)
static BOOLEAN PhpHwMmioMemoryTemperature(
    _In_ ULONG Index,
    _Out_ PFLOAT Celsius
    )
{
    PHP_HW_MMIO_REG reg = PhpHwMmioRankTemperature;
    ULONG byte = Index;
    ULONG value;

    if (Index >= PHP_HW_MMIO_RANK_TEMPS)
    {
        reg = (PHP_HW_MMIO_REG)(PhpHwMmioDimmTemperature0 + (Index - PHP_HW_MMIO_RANK_TEMPS) / 2);
        byte = (Index - PHP_HW_MMIO_RANK_TEMPS) % 2;
    }

    if (!PhpHwMmioValue(reg, &value))
        return FALSE;

    return PhIntelMmioTemperatureToCelsius((value >> (byte * 8)) & 0xFF, Celsius);
}

/**
 * Takes a register out of every window.
 */
static VOID PhpHwMmioDisable(
    _In_ PHP_HW_MMIO_REG Reg
    )
{
    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
        PhpHwMmioWindows[i].Registers[Reg].Disabled = TRUE;

    PhpHwMmioOwnedStale = TRUE;
}

/**
 * Determines whether a window still reads a register.
 */
static BOOLEAN PhpHwMmioActive(
    _In_ PHP_HW_MMIO_REG Reg
    )
{
    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        if (!PhpHwMmioWindows[i].Disabled && !PhpHwMmioWindows[i].Registers[Reg].Disabled)
            return TRUE;
    }

    return FALSE;
}

/**
 * Determines whether a register is still planned and gave no value at the last
 * read.
 */
static BOOLEAN PhpHwMmioSilent(
    _In_ PHP_HW_MMIO_REG Reg
    )
{
    ULONG value;

    return PhpHwMmioActive(Reg) && !PhpHwMmioValue(Reg, &value);
}

/**
 * Determines whether the processor's bus clock is in BCLK_FREQ bits 63:32.
 */
static BOOLEAN PhpHwMmioBusClockHigh(
    VOID
    )
{
    if (PhpHwMmioIdentity.DisplayFamily != 0x06)
        return FALSE;

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioBusClockHighModels); i++)
    {
        if (PhpHwMmioIdentity.DisplayModel == PhpHwMmioBusClockHighModels[i])
            return TRUE;
    }

    return FALSE;
}

/**
 * Decodes an MMIO power limit dword (limit [14:0], enable bit 15).
 *
 * \return The limit in watts, or 0 when disabled or the unit is unknown.
 */
static FLOAT PhpHwMmioDecodePowerLimit(
    _In_ PHP_HW_MMIO_REG Reg
    )
{
    FLOAT unit = PhpHwMmioUnitWatts > 0.0f ? PhpHwMmioUnitWatts : PhpHwCpuQueryPowerUnit();
    ULONG value;

    if (unit <= 0.0f || !PhpHwMmioValue(Reg, &value) || !(value & 0x8000))
        return 0.0f;

    return (FLOAT)(value & 0x7FFF) * unit;
}

/**
 * Converts the PACKAGE_RAPL_PERF_STATUS delta (1/1024 s units) to the percent of the interval RAPL limited the package.
 */
_Success_(return)
static BOOLEAN PhpHwMmioDecodeRaplLimited(
    _Out_ PFLOAT Percent
    )
{
    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        PPHP_HW_MMIO_WINDOW window = &PhpHwMmioWindows[i];
        FLOAT seconds;
        FLOAT percent;

        if (!(window->Valid & window->LastValid & (1ULL << PhpHwMmioRaplPerfStatus)))
            continue;
        if (!PhpHwMmioLastSampleTime || PhpHwMmioSampleTime <= PhpHwMmioLastSampleTime)
            return FALSE;

        seconds = (FLOAT)(PhpHwMmioSampleTime - PhpHwMmioLastSampleTime) / (FLOAT)PHP_HW_SECOND;
        percent = (FLOAT)(ULONG)(window->Value[PhpHwMmioRaplPerfStatus] - window->LastValue[PhpHwMmioRaplPerfStatus]) / 1024.0f / seconds * 100.0f;

        if (percent > 100.5f)
            return FALSE;

        *Percent = min(percent, 100.0f);
        return TRUE;
    }

    return FALSE;
}

/**
 * Decodes the memory clock of the MCHBAR clock registers; a data rate within 7% of half or twice the SMBIOS configured
 * speed is a wrong unit and is rejected.
 */
_Success_(return)
static BOOLEAN PhpHwMmioDecodeMemoryClock(
    _Out_ PFLOAT MemoryClockMhz,
    _Out_ PFLOAT DataRate,
    _Out_ PULONG Gear
    )
{
    ULONG data;
    ULONG saPerfStatus;
    ULONG bclk;
    ULONG memss;
    BOOLEAN dataValid = PhpHwMmioValue(PhpHwMmioMcBiosData, &data);
    BOOLEAN saPerfStatusValid = PhpHwMmioValue(PhpHwMmioSaPerfStatus, &saPerfStatus);
    BOOLEAN bclkValid = PhpHwMmioValue(PhpHwMmioBclkFreq, &bclk);
    BOOLEAN memssValid = PhpHwMmioValue(PhpHwMmioMemssBiosData, &memss);
    PULONG dataValue = NULL;
    PULONG saPerfStatusValue = NULL;
    PULONG bclkValue = NULL;
    PULONG memssValue = NULL;
    FLOAT mhz;
    FLOAT dataRate;
    ULONG gear;

    if (dataValid)
        dataValue = &data;
    if (saPerfStatusValid)
        saPerfStatusValue = &saPerfStatus;
    if (bclkValid)
        bclkValue = &bclk;
    // No BIOS_DATA is published for Panther and Wildcat Lake; a QCLK_POINT register has its fields.
    if (!memssValid && (PhpHwMmioMemoryConfig.Valid & 0x800))
    {
        memss = PhpHwMmioMemoryConfig.QclkPoint;
        memssValid = TRUE;
    }

    if (memssValid)
        memssValue = &memss;

    if (!PhIntelMchbarToMemoryClock(
        &PhpHwMmioIdentity,
        NULL,
        dataValue,
        saPerfStatusValue,
        bclkValue,
        memssValue,
        &mhz,
        &dataRate,
        &gear
        ))
    {
        return FALSE;
    }

    if (PhpHwMmioSmbiosDataRate)
    {
        FLOAT ratio = dataRate / (FLOAT)PhpHwMmioSmbiosDataRate;

        if ((ratio >= 0.5f * 0.93f && ratio <= 0.5f * 1.07f) || (ratio >= 2.0f * 0.93f && ratio <= 2.0f * 1.07f))
        {
            if (!PhpHwMmioDataRateRejected)
                PhTraceWarning("Hardware sensors: memory data rate %lu MT/s disagrees with SMBIOS %lu MT/s", (ULONG)dataRate, PhpHwMmioSmbiosDataRate);

            PhpHwMmioDataRateRejected = TRUE;
            return FALSE;
        }
    }

    *MemoryClockMhz = mhz;
    *DataRate = dataRate;
    *Gear = gear;
    return TRUE;
}

/**
 * Converts the IMC data read and write count deltas to MB/s (10^6 bytes).
 *
 * \param DataRate The data rate in MT/s, or 0 when unknown.
 * \return FALSE for the pass when an interval or a counter delta is implausible.
 */
_Success_(return)
static BOOLEAN PhpHwMmioDecodeBandwidth(
    _In_ FLOAT DataRate,
    _Out_ PFLOAT ReadBandwidth,
    _Out_ PFLOAT WriteBandwidth
    )
{
    FLOAT readBandwidth = 0.0f;
    FLOAT writeBandwidth = 0.0f;
    BOOLEAN valid = FALSE;
    FLOAT seconds;

    if (!PhpHwMmioLastSampleTime || PhpHwMmioSampleTime <= PhpHwMmioLastSampleTime)
        return FALSE;

    seconds = (FLOAT)(PhpHwMmioSampleTime - PhpHwMmioLastSampleTime) / (FLOAT)PHP_HW_SECOND;

    // The first sample after a gap is dropped.
    if (seconds > PHP_HW_MMIO_IMC_MAX_INTERVAL)
        return FALSE;

    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        PPHP_HW_MMIO_WINDOW window = &PhpHwMmioWindows[i];
        ULONG64 reads = 0;
        ULONG64 writes = 0;
        BOOLEAN counted = FALSE;

        for (PHP_HW_MMIO_REG reg = 0; reg < PhpHwMmioMaximum; reg++)
        {
            FLOAT ceiling;
            ULONG64 delta;

            if (!PhpHwMmioRegInfo[reg].Imc || !(window->Valid & window->LastValid & (1ULL << reg)))
                continue;

            delta = window->Value[reg] - window->LastValue[reg];

            if (PhpHwMmioRegInfo[reg].Width == 4)
            {
                // 32-bit counters are DDR3 and DDR4 parts; one that could wrap twice in the interval is no value.
                ceiling = (DataRate > 0.0f ? DataRate : PHP_HW_MMIO_IMC_DATA_RATE_BOUND_32) * 1000000.0f * PHP_HW_MMIO_IMC_BYTES_PER_TRANSFER_BOUND;

                if (seconds >= 4294967296.0f * PHP_HW_MMIO_IMC_COUNT_BYTES / ceiling)
                    return FALSE;

                delta = (ULONG)delta;
            }
            else
            {
                ceiling = (DataRate > 0.0f ? DataRate : PHP_HW_MMIO_IMC_DATA_RATE_BOUND) * 1000000.0f * PHP_HW_MMIO_IMC_BYTES_PER_TRANSFER_BOUND;
            }

            if ((FLOAT)delta * PHP_HW_MMIO_IMC_COUNT_BYTES / seconds > ceiling)
                return FALSE;

            if (PhpHwMmioRegInfo[reg].Imc == 'R')
                reads += delta;
            else
                writes += delta;

            counted = TRUE;
        }

        if (!counted)
            continue;

        readBandwidth += (FLOAT)reads * PHP_HW_MMIO_IMC_COUNT_BYTES / seconds / 1000000.0f;
        writeBandwidth += (FLOAT)writes * PHP_HW_MMIO_IMC_COUNT_BYTES / seconds / 1000000.0f;
        valid = TRUE;
    }

    if (!valid)
        return FALSE;

    *ReadBandwidth = readBandwidth;
    *WriteBandwidth = writeBandwidth;
    return TRUE;
}

/**
 * Finds the memory controller functions: kept only when there is one a package and each has a controller window.
 *
 * \return TRUE when an identify met contention; nothing is kept then.
 */
static BOOLEAN PhpHwMmioProbeMcs(
    VOID
    )
{
    static CONST USHORT deviceIds[] = { PHP_HW_MMIO_MC_DEVICE_ID };
    ULONG locators[PHP_HW_MMIO_MAX_CANDIDATES];
    ULONG count;
    BOOLEAN contended = FALSE;

    count = PhpHwEnumeratePciFunctions(
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_ANY_CLASS_CODE,
        deviceIds,
        RTL_NUMBER_OF(deviceIds),
        FALSE,
        locators,
        RTL_NUMBER_OF(locators)
        );

    if (count == 0 || count != PhpHwPackageCount)
        return FALSE;

    // Bus order is package order.
    for (ULONG i = 1; i < count; i++)
    {
        for (ULONG j = i; j > 0 && locators[j - 1] > locators[j]; j--)
        {
            ULONG locator = locators[j];

            locators[j] = locators[j - 1];
            locators[j - 1] = locator;
        }
    }

    PhpHwMmioMcs = PhAllocateZero(sizeof(PHP_HW_MMIO_MC) * count);

    for (ULONG i = 0; i < count; i++)
    {
        KPH_HW_PCI_MMIO device;
        NTSTATUS status;

        status = KphHwPciMmioIdentify(locators[i], &device);

        if (!NT_SUCCESS(status))
        {
            contended = status == STATUS_RETRY;
            break;
        }

        PhpHwMmioMcs[i].Locator = locators[i];
        PhpHwMmioMcs[i].Windows = (device.Windows >> (PHP_HW_MMIO_MC_FIRST_WINDOW - 1)) & ((1UL << PHP_HW_MMIO_MC_CONTROLLERS) - 1);
        PhpHwMmioMcs[i].Controllers = PhpHwMmioMcs[i].Windows;

        if (!PhpHwMmioMcs[i].Controllers)
            break;

        PhpHwMmioMcCount++;
    }

    if (PhpHwMmioMcCount != count)
    {
        PhFree(PhpHwMmioMcs);
        PhpHwMmioMcs = NULL;
        PhpHwMmioMcCount = 0;
    }

    return contended;
}

/**
 * Reads each kept controller's read and write counters, one call a controller.
 *
 * \return TRUE when a call met contention.
 */
static BOOLEAN PhpHwMmioReadMcs(
    VOID
    )
{
    static CONST KPH_HW_WINDOW_ITEM items[2] = { { PHP_HW_MMIO_MC_READS, 8 }, { PHP_HW_MMIO_MC_WRITES, 8 } };
    BOOLEAN retried = FALSE;

    for (ULONG i = 0; i < PhpHwMmioMcCount; i++)
    {
        PPHP_HW_MMIO_MC mc = &PhpHwMmioMcs[i];

        mc->LastValid = mc->Valid;
        mc->Valid = 0;
        memcpy(mc->LastReads, mc->Reads, sizeof(mc->Reads));
        memcpy(mc->LastWrites, mc->Writes, sizeof(mc->Writes));

        for (ULONG c = 0; c < PHP_HW_MMIO_MC_CONTROLLERS; c++)
        {
            KPH_HW_VALUE64 values[2];
            NTSTATUS status;

            if (!(mc->Controllers & (1UL << c)))
                continue;

            status = KphHwPciMmioRead(mc->Locator, PHP_HW_MMIO_MC_FIRST_WINDOW + c, items, 2, values);

            if (NT_SUCCESS(status) && NT_SUCCESS(values[0].Status) && NT_SUCCESS(values[1].Status))
            {
                mc->Strikes[c] = 0;
                mc->Reads[c] = values[0].Value & PHP_HW_MMIO_MC_COUNTER_MASK;
                mc->Writes[c] = values[1].Value & PHP_HW_MMIO_MC_COUNTER_MASK;
                mc->Valid |= 1UL << c;
                continue;
            }

            if (NT_SUCCESS(status))
                status = NT_SUCCESS(values[0].Status) ? values[1].Status : values[0].Status;

            if (status == STATUS_RETRY)
            {
                retried = TRUE;
            }
            else if (status == STATUS_DEVICE_NOT_READY || status == STATUS_DEVICE_POWERED_OFF)
            {
                NOTHING;
            }
            else if (status == STATUS_ACCESS_DENIED || ++mc->Strikes[c] >= PHP_HW_MMIO_STRIKE_LIMIT)
            {
                mc->Controllers &= ~(1UL << c);
                PhTraceInfo("Hardware sensor memory controller 0x%lx:%lu unavailable: 0x%lx", mc->Locator, c, status);
            }
        }
    }

    return retried;
}

/**
 * Publishes each package's bandwidth from its controllers read both this pass and the last.
 *
 * \param Seconds The time between the passes.
 */
static VOID PhpHwMmioPublishMcs(
    _In_ FLOAT Seconds
    )
{
    for (ULONG i = 0; i < PhpHwMmioMcCount; i++)
    {
        PPHP_HW_MMIO_MC mc = &PhpHwMmioMcs[i];
        PPH_HW_PACKAGE_SENSOR sensor = &PhpHwPackageSensors[i];
        ULONG both = mc->Valid & mc->LastValid & mc->Controllers;
        ULONG64 reads = 0;
        ULONG64 writes = 0;
        ULONG valid = 0;

        for (ULONG c = 0; c < PHP_HW_MMIO_MC_CONTROLLERS; c++)
        {
            if (!(both & (1UL << c)))
                continue;

            reads += (mc->Reads[c] - mc->LastReads[c]) & PHP_HW_MMIO_MC_COUNTER_MASK;
            writes += (mc->Writes[c] - mc->LastWrites[c]) & PHP_HW_MMIO_MC_COUNTER_MASK;
        }

        // Every controller the function has, or no value: a partial sum is not the package's bandwidth.
        if (both && both == mc->Windows && Seconds > 0.0f && Seconds <= PHP_HW_MMIO_IMC_MAX_INTERVAL)
        {
            sensor->MemoryReadBandwidth = (FLOAT)reads * PHP_HW_MMIO_IMC_COUNT_BYTES / Seconds / 1000000.0f;
            sensor->MemoryWriteBandwidth = (FLOAT)writes * PHP_HW_MMIO_IMC_COUNT_BYTES / Seconds / 1000000.0f;
            valid = PH_HW_CAP_MEMORY_BANDWIDTH;
        }

        WriteULongRelease(&sensor->Valid, (ReadULongAcquire(&sensor->Valid) & ~PH_HW_CAP_MEMORY_BANDWIDTH) | valid);
    }
}

/**
 * Decodes the current render clock of GT_PERF_STATUS: [15:8] in 50 MHz steps before Skylake, unslice ratio [16:8]
 * from Skylake, unslice ratio [19:11] from Ice Lake, both in 50/3 MHz steps. A GT in RC6 reads 0.
 */
static FLOAT PhpHwMmioDecodeGtClock(
    _In_ ULONG GtPerfStatus
    )
{
    static CONST UCHAR legacyModels[] = { 0x2A, 0x3A, 0x3C, 0x45, 0x46, 0x3D, 0x47 }; // SNB..BDW client, the rows that read it
    static CONST UCHAR gen11Models[] = { 0x7D, 0x7E, 0x9D, 0x8C, 0x8D, 0xA7, 0xD7, 0x97, 0x9A, 0xB7, 0xBA, 0xBF, 0xBE, 0x96, 0x9C }; // ICL..RPL, ADL-N, Elkhart and Jasper Lake

    if (PhpHwMmioIdentity.DisplayFamily == 0x06)
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(legacyModels); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == legacyModels[i])
                return (FLOAT)((GtPerfStatus >> 8) & 0xFF) * 50.0f;
        }

        for (ULONG i = 0; i < RTL_NUMBER_OF(gen11Models); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == gen11Models[i])
                return (FLOAT)((GtPerfStatus >> 11) & 0x1FF) * 50.0f / 3.0f;
        }
    }

    return (FLOAT)((GtPerfStatus >> 8) & 0x1FF) * 50.0f / 3.0f;
}

/**
 * The GT_PERF_STATUS of the part: the client register, else the Apollo and Gemini Lake one at 7070h.
 */
static PHP_HW_MMIO_REG PhpHwMmioGtPerfStatusRegister(
    VOID
    )
{
    return PhpHwMmioActive(PhpHwMmioGtPerfStatus) ? PhpHwMmioGtPerfStatus : PhpHwMmioGtPerfStatusLp;
}

// Each format's secondary timings: entry, slot, bits within the slot.
static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsSnb[] =
{
    { PhHwMemoryTimingCwl, 0, 15, 12 },
    { PhHwMemoryTimingRtp, 1, 7, 4 },
    { PhHwMemoryTimingRrdL, 1, 3, 0 },
    { PhHwMemoryTimingFaw, 1, 23, 16 },
    { PhHwMemoryTimingWr, 1, 28, 24 },
    { PhHwMemoryTimingWtrL, 1, 15, 12 },
    { PhHwMemoryTimingCke, 1, 11, 8 },
    { PhHwMemoryTimingRefi, 2, 15, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsHsw[] =
{
    { PhHwMemoryTimingCwl, 3, 9, 5 },
    { PhHwMemoryTimingRtp, 0, 19, 16 },
    { PhHwMemoryTimingWrPre, 0, 25, 20 },
    { PhHwMemoryTimingRrdL, 0, 29, 26 },
    { PhHwMemoryTimingFaw, 1, 11, 4 },
    { PhHwMemoryTimingRefi, 2, 15, 0 },
    { PhHwMemoryTimingRdRdScL, 1, 14, 12 },
    { PhHwMemoryTimingRdRdSd, 1, 18, 15 },
    { PhHwMemoryTimingRdRdDd, 1, 22, 19 },
    { PhHwMemoryTimingWrRdScL, 7, 5, 0 },
    { PhHwMemoryTimingWrRdSd, 7, 9, 6 },
    { PhHwMemoryTimingWrRdDd, 7, 13, 10 },
    { PhHwMemoryTimingWrWrScL, 7, 16, 14 },
    { PhHwMemoryTimingWrWrSd, 7, 20, 17 },
    { PhHwMemoryTimingWrWrDd, 7, 24, 21 },
    { PhHwMemoryTimingRdWrScL, 6, 18, 14 },
    { PhHwMemoryTimingRdWrSd, 6, 23, 19 },
    { PhHwMemoryTimingRdWrDd, 6, 28, 24 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsSkl[] =
{
    { PhHwMemoryTimingCwl, 3, 25, 21 },
    { PhHwMemoryTimingRtp, 0, 19, 16 },
    { PhHwMemoryTimingWrPre, 0, 30, 24 },
    { PhHwMemoryTimingFaw, 4, 5, 0 },
    { PhHwMemoryTimingCpded, 1, 14, 12 },
    { PhHwMemoryTimingRefi, 2, 15, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
    { PhHwMemoryTimingRdRdScL, 5, 5, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 13, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 21, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 29, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 5, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 13, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 21, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 29, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 5, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 13, 8 },
    { PhHwMemoryTimingWrRdSd, 7, 21, 16 },
    { PhHwMemoryTimingWrRdDd, 7, 29, 24 },
    { PhHwMemoryTimingWrWrScL, 8, 5, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 13, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 21, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 29, 24 },
    { PhHwMemoryTimingRrdL, 4, 11, 8 },
    { PhHwMemoryTimingRrdS, 4, 15, 12 },
    { PhHwMemoryTimingCke, 9, 3, 0 },
    { PhHwMemoryTimingXp, 9, 7, 4 },
    { PhHwMemoryTimingXpDll, 9, 13, 8 },
    { PhHwMemoryTimingRdPden, 9, 22, 16 },
    { PhHwMemoryTimingWrPden, 9, 30, 24 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsCml[] =
{
    { PhHwMemoryTimingCwl, 3, 25, 21 },
    { PhHwMemoryTimingRtp, 0, 19, 16 },
    { PhHwMemoryTimingWrPre, 0, 30, 24 },
    { PhHwMemoryTimingFaw, 4, 5, 0 },
    { PhHwMemoryTimingCpded, 1, 14, 12 },
    { PhHwMemoryTimingRefi, 2, 15, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
    { PhHwMemoryTimingRdRdScL, 5, 5, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 13, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 21, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 29, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 5, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 13, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 21, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 29, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 5, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 13, 8 },
    { PhHwMemoryTimingWrRdSd, 7, 21, 16 },
    { PhHwMemoryTimingWrRdDd, 7, 29, 24 },
    { PhHwMemoryTimingWrWrScL, 8, 5, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 13, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 21, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 29, 24 },
    { PhHwMemoryTimingRrdL, 4, 12, 8 },
    { PhHwMemoryTimingRrdS, 4, 17, 13 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsIcl[] =
{
    { PhHwMemoryTimingRtp, 0, 20, 16 },
    { PhHwMemoryTimingWrPre, 0, 31, 24 },
    { PhHwMemoryTimingRcdWrite, 4, 26, 21 },
    { PhHwMemoryTimingFaw, 4, 6, 0 },
    { PhHwMemoryTimingRrdL, 4, 12, 8 },
    { PhHwMemoryTimingRrdS, 4, 17, 13 },
    { PhHwMemoryTimingRdRdScL, 5, 5, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 13, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 21, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 29, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 5, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 13, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 21, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 29, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 7, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 14, 8 },
    { PhHwMemoryTimingWrRdSd, 7, 21, 16 },
    { PhHwMemoryTimingWrRdDd, 7, 29, 24 },
    { PhHwMemoryTimingWrWrScL, 8, 5, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 13, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 21, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 29, 24 },
    { PhHwMemoryTimingCke, 9, 4, 0 },
    { PhHwMemoryTimingXp, 9, 12, 8 },
    { PhHwMemoryTimingXpDll, 9, 21, 16 },
    { PhHwMemoryTimingRdPden, 9, 30, 24 },
    { PhHwMemoryTimingWrPden, 9, 39, 32 },
    { PhHwMemoryTimingPrPden, 9, 23, 22 },
    { PhHwMemoryTimingCpded, 1, 14, 12 },
    { PhHwMemoryTimingCwl, 3, 27, 22 },
    { PhHwMemoryTimingRefi, 2, 15, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
    { PhHwMemoryTimingXsr, 12, 9, 0 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsTglU[] =
{
    { PhHwMemoryTimingRtp, 0, 16, 11 },
    { PhHwMemoryTimingWrPre, 0, 29, 21 },
    { PhHwMemoryTimingFaw, 4, 7, 0 },
    { PhHwMemoryTimingRrdL, 4, 13, 8 },
    { PhHwMemoryTimingRrdS, 4, 19, 14 },
    { PhHwMemoryTimingRdRdScL, 5, 5, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 13, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 22, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 30, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 6, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 14, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 22, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 30, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 7, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 15, 8 },
    { PhHwMemoryTimingWrRdSd, 7, 21, 16 },
    { PhHwMemoryTimingWrRdDd, 7, 29, 24 },
    { PhHwMemoryTimingWrWrScL, 8, 5, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 13, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 21, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 30, 24 },
    { PhHwMemoryTimingCke, 9, 5, 0 },
    { PhHwMemoryTimingXp, 9, 13, 8 },
    { PhHwMemoryTimingXpDll, 9, 21, 16 },
    { PhHwMemoryTimingRdPden, 9, 30, 24 },
    { PhHwMemoryTimingWrPden, 9, 40, 32 },
    { PhHwMemoryTimingPrPden, 9, 60, 56 },
    { PhHwMemoryTimingCpded, 1, 14, 12 },
    { PhHwMemoryTimingCwl, 3, 29, 23 },
    { PhHwMemoryTimingRefi, 2, 16, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
    { PhHwMemoryTimingXsr, 12, 11, 0 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsTglH[] =
{
    { PhHwMemoryTimingRtp, 0, 16, 11 },
    { PhHwMemoryTimingWrPre, 0, 29, 21 },
    { PhHwMemoryTimingFaw, 4, 7, 0 },
    { PhHwMemoryTimingRrdL, 4, 13, 8 },
    { PhHwMemoryTimingRrdS, 4, 19, 14 },
    { PhHwMemoryTimingRdRdScL, 5, 5, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 13, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 22, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 30, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 6, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 14, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 22, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 30, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 7, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 15, 8 },
    { PhHwMemoryTimingWrRdSd, 7, 21, 16 },
    { PhHwMemoryTimingWrRdDd, 7, 29, 24 },
    { PhHwMemoryTimingWrWrScL, 8, 6, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 13, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 21, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 30, 24 },
    { PhHwMemoryTimingCke, 9, 5, 0 },
    { PhHwMemoryTimingXp, 9, 13, 8 },
    { PhHwMemoryTimingXpDll, 9, 21, 16 },
    { PhHwMemoryTimingRdPden, 9, 30, 24 },
    { PhHwMemoryTimingWrPden, 9, 40, 32 },
    { PhHwMemoryTimingPrPden, 9, 62, 58 },
    { PhHwMemoryTimingCpded, 10, 28, 24 },
    { PhHwMemoryTimingCwl, 3, 29, 23 },
    { PhHwMemoryTimingRefi, 2, 16, 0 },
    { PhHwMemoryTimingXsDll, 11, 11, 0 },
    { PhHwMemoryTimingXsr, 12, 11, 0 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsAdl[] =
{
    { PhHwMemoryTimingRtp, 0, 19, 13 },
    { PhHwMemoryTimingWrPre, 0, 41, 32 },
    { PhHwMemoryTimingRcdWrite, 0, 31, 24 },
    { PhHwMemoryTimingFaw, 4, 8, 0 },
    { PhHwMemoryTimingRrdL, 4, 14, 9 },
    { PhHwMemoryTimingRrdS, 4, 21, 15 },
    { PhHwMemoryTimingRdRdScL, 5, 6, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 14, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 23, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 31, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 7, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 15, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 23, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 31, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 8, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 17, 9 },
    { PhHwMemoryTimingWrRdSd, 7, 24, 18 },
    { PhHwMemoryTimingWrRdDd, 7, 31, 25 },
    { PhHwMemoryTimingWrWrScL, 8, 6, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 14, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 22, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 31, 24 },
    { PhHwMemoryTimingCke, 9, 6, 0 },
    { PhHwMemoryTimingXp, 9, 13, 7 },
    { PhHwMemoryTimingXpDll, 9, 20, 14 },
    { PhHwMemoryTimingRdPden, 9, 28, 21 },
    { PhHwMemoryTimingWrPden, 9, 41, 32 },
    { PhHwMemoryTimingPrPden, 9, 63, 59 },
    { PhHwMemoryTimingCpded, 10, 28, 24 },
    { PhHwMemoryTimingCwl, 3, 31, 24 },
    { PhHwMemoryTimingRefi, 2, 17, 0 },
    { PhHwMemoryTimingRfcPb, 16, 20, 10 },
    { PhHwMemoryTimingXsDll, 11, 12, 0 },
    { PhHwMemoryTimingXsr, 12, 12, 0 },
};

static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsMtl[] =
{
    { PhHwMemoryTimingRtp, 0, 26, 20 },
    { PhHwMemoryTimingWrPre, 0, 42, 33 },
    { PhHwMemoryTimingRcdWrite, 13, 7, 0 },
    { PhHwMemoryTimingFaw, 4, 8, 0 },
    { PhHwMemoryTimingRrdL, 4, 14, 9 },
    { PhHwMemoryTimingRrdS, 4, 21, 15 },
    { PhHwMemoryTimingRdRdScL, 5, 6, 0 },
    { PhHwMemoryTimingRdRdSc, 5, 14, 8 },
    { PhHwMemoryTimingRdRdSd, 5, 23, 16 },
    { PhHwMemoryTimingRdRdDd, 5, 31, 24 },
    { PhHwMemoryTimingRdWrScL, 6, 7, 0 },
    { PhHwMemoryTimingRdWrSc, 6, 15, 8 },
    { PhHwMemoryTimingRdWrSd, 6, 23, 16 },
    { PhHwMemoryTimingRdWrDd, 6, 31, 24 },
    { PhHwMemoryTimingWrRdScL, 7, 8, 0 },
    { PhHwMemoryTimingWrRdSc, 7, 17, 9 },
    { PhHwMemoryTimingWrRdSd, 7, 24, 18 },
    { PhHwMemoryTimingWrRdDd, 7, 31, 25 },
    { PhHwMemoryTimingWrWrScL, 8, 6, 0 },
    { PhHwMemoryTimingWrWrSc, 8, 14, 8 },
    { PhHwMemoryTimingWrWrSd, 8, 22, 16 },
    { PhHwMemoryTimingWrWrDd, 8, 31, 24 },
    { PhHwMemoryTimingCke, 9, 6, 0 },
    { PhHwMemoryTimingXp, 9, 13, 7 },
    { PhHwMemoryTimingRdPden, 9, 26, 19 },
    { PhHwMemoryTimingWrPden, 9, 36, 27 },
    { PhHwMemoryTimingPrPden, 9, 63, 59 },
    { PhHwMemoryTimingCpded, 9, 18, 14 },
    { PhHwMemoryTimingCwl, 3, 31, 24 },
    { PhHwMemoryTimingRefi, 2, 17, 0 },
    { PhHwMemoryTimingRfcPb, 14, 18, 8 },
    { PhHwMemoryTimingXsDll, 15, 31, 19 },
    { PhHwMemoryTimingXsr, 12, 12, 0 },
};

// Meteor Lake's fields of the three registers published for Panther and Wildcat Lake.
static CONST PHP_HW_MMIO_TIMING_FIELD PhpHwMmioTimingFieldsPtl[] =
{
    { PhHwMemoryTimingRtp, 0, 26, 20 },
    { PhHwMemoryTimingWrPre, 0, 42, 33 },
    { PhHwMemoryTimingRcdWrite, 13, 7, 0 },
    { PhHwMemoryTimingFaw, 4, 8, 0 },
    { PhHwMemoryTimingRrdL, 4, 14, 9 },
    { PhHwMemoryTimingRrdS, 4, 21, 15 },
    { PhHwMemoryTimingCwl, 3, 31, 24 },
};

static CONST PCWSTR PhpHwMmioTimingNames[] =
{
    L"tRCDWR", L"tCWL", L"tRTP", L"tWR", L"tRRD_S", L"tRRD_L", L"tFAW", L"tWTR_S", L"tWTR_L", L"tRFC2", L"tRFC4",
    L"tRFCsb", L"tREFI", L"tXP", L"tCKE", L"tCPDED", L"tRDRD_dg", L"tRDRD_sg", L"tRDRDDLR", L"tRDRD_dr", L"tRDRD_dd",
    L"tWRWR_dg", L"tWRWR_sg", L"tWRWRDLR", L"tWRWR_dr", L"tWRWR_dd", L"tRDWR_dg", L"tRDWR_sg", L"tRDWRDLR", L"tRDWR_dr",
    L"tRDWR_dd", L"tWRRD_dg", L"tWRRD_sg", L"tWRRDDLR", L"tWRRD_dr", L"tWRRD_dd", L"tRDWR", L"tWRRD", L"tWRPRE",
    L"tXPDLL", L"tRDPDEN", L"tWRPDEN", L"tPRPDEN", L"tXSR", L"tXSDLL", L"tRFCpb"
};
C_ASSERT(RTL_NUMBER_OF(PhpHwMmioTimingNames) == PhHwMemoryTimingMaximum);

/**
 * Determines the memory controller register layout of the processor model.
 */
static PHP_HW_MMIO_TIMINGS_FORMAT PhpHwMmioQueryTimingsFormat(
    VOID
    )
{
    if (PhpHwMmioIdentity.DisplayFamily != 0x06)
        return PhpHwMmioTimingsNone;

    switch (PhpHwMmioIdentity.DisplayModel)
    {
    case 0x2a:
    case 0x3a:
        return PhpHwMmioTimingsSnb;
    case 0x3c:
    case 0x45:
    case 0x46:
    case 0x3d:
    case 0x47:
        return PhpHwMmioTimingsHsw;
    case 0x4e:
    case 0x5e:
    case 0x8e:
    case 0x9e:
    case 0xa5:
    case 0xa6:
        return PhpHwMmioTimingsSkl;
    case 0x7d:
    case 0x7e:
    case 0xa7:
        return PhpHwMmioTimingsIcl;
    case 0x8c:
        return PhpHwMmioTimingsTglU;
    case 0x8d:
        return PhpHwMmioTimingsTglH;
    case 0x97:
    case 0x9a:
    case 0xb7:
    case 0xba:
    case 0xbf:
    case 0xbe:
    case 0xd7:
        return PhpHwMmioTimingsAdl;
    case 0xaa:
    case 0xac:
    case 0xb5:
    case 0xc5:
    case 0xc6:
        return PhpHwMmioTimingsMtl;
    case 0xbd:
        return PhpHwMmioTimingsLnl;
    case 0xcc:
    case 0xd5:
        return PhpHwMmioTimingsPtl;
    }

    return PhpHwMmioTimingsNone;
}

/**
 * Determines whether the Skylake format's host bridge is a Comet Lake one
 * (9Bxxh), whose TC_ACT places tRRD elsewhere and whose TC_PWRDN is not read.
 */
static BOOLEAN PhpHwMmioTimingsCometLake(
    _In_ PHP_HW_MMIO_TIMINGS_FORMAT Format,
    _In_ USHORT Device
    )
{
    return Format == PhpHwMmioTimingsSkl && (Device & 0xFF00) == 0x9B00;
}

/**
 * Determines whether a Comet Lake host bridge has the Ice Lake register layout:
 * the U processors with LPDDR4, whose MAD_INTER_CHANNEL has a DDR_TYPE [2:0] of 3.
 */
static BOOLEAN PhpHwMmioTimingsCometLakeLpddr4(
    _In_ PHP_HW_MMIO_TIMINGS_FORMAT Format,
    _In_ USHORT Device
    )
{
    if (!PhpHwMmioTimingsCometLake(Format, Device))
        return FALSE;
    if (!(PhpHwMmioMemoryConfig.Valid & 0x2))
        return FALSE;

    return (PhpHwMmioMemoryConfig.Mad[0][0] & 0x7) == 0x3;
}

/**
 * Decodes the timings of one channel; Registers holds the slots of
 * PHP_HW_MMIO_TIMING_SLOT in the layout of the format (unused or failed
 * entries are zero).
 *
 * \param Device The host bridge's device ID.
 * \return FALSE when the values are implausible, as on an unpopulated channel.
 */
_Success_(return)
static BOOLEAN PhpHwMmioDecodeTimings(
    _In_ PHP_HW_MMIO_TIMINGS_FORMAT Format,
    _In_ USHORT Device,
    _In_reads_(PHP_HW_MMIO_TIMINGS_REGISTERS) PCULONG64 Registers,
    _Out_ PPH_HW_MEMORY_TIMINGS Timings
    )
{
    ULONG64 pre = Registers[0];
    ULONG64 config = Registers[1];
    ULONG64 refresh = Registers[2];
    ULONG64 odt = Registers[3];
    ULONG64 act = Registers[4];
    PH_HW_MEMORY_TIMINGS timings;
    ULONG stretch;
    BOOLEAN doubled = FALSE;
    PCPHP_HW_MMIO_TIMING_FIELD fields = NULL;
    ULONG fieldCount = 0;

    memset(&timings, 0, sizeof(PH_HW_MEMORY_TIMINGS));

    switch (Format)
    {
    case PhpHwMmioTimingsSnb:
        timings.RasToCasDelay = (ULONG)(pre & 0xF);
        timings.RowPrecharge = (ULONG)((pre >> 4) & 0xF);
        timings.CasLatency = (ULONG)((pre >> 8) & 0xF);
        timings.RowActive = (ULONG)((pre >> 16) & 0xFF);
        timings.RefreshCycle = (ULONG)((refresh >> 16) & 0x1FF);
        stretch = (ULONG)((config >> 30) & 0x3);
        timings.CommandRate = stretch <= 1 ? 1 : stretch;
        break;
    case PhpHwMmioTimingsHsw:
        timings.RasToCasDelay = (ULONG)(pre & 0x1F);
        timings.RowPrecharge = (ULONG)((pre >> 5) & 0x1F);
        timings.RowActive = (ULONG)((pre >> 10) & 0x3F);
        timings.CasLatency = (ULONG)(odt & 0x1F);
        timings.RefreshCycle = (ULONG)((refresh >> 16) & 0x1FF);
        stretch = (ULONG)((config >> 30) & 0x3);
        timings.CommandRate = stretch <= 1 ? 1 : stretch;
        break;
    case PhpHwMmioTimingsSkl:
        if ((config & 0x3) == 0x3) // SC_GS_CFG DRAM type: 0 DDR4, 1 DDR3, 2 LPDDR3
            return FALSE;

        timings.RowPrecharge = (ULONG)(pre & 0x3F);
        timings.RasToCasDelay = timings.RowPrecharge;
        timings.RowActive = (ULONG)((pre >> 8) & 0x7F);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x1F);
        timings.RefreshCycle = (ULONG)((refresh >> 16) & 0x3FF);
        stretch = (ULONG)((config >> 2) & 0x3);
        timings.CommandRate = stretch == 3 ? 1 : stretch + 1;
        break;
    case PhpHwMmioTimingsIcl:
        timings.RowPrecharge = (ULONG)(pre & 0x3F);
        timings.RasToCasDelay = timings.RowPrecharge;
        timings.RowActive = (ULONG)((pre >> 9) & 0x7F);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x3F);
        timings.RefreshCycle = (ULONG)((refresh >> 16) & 0x3FF);
        stretch = (ULONG)((config >> 3) & 0x3);
        timings.CommandRate = stretch == 3 ? 1 : stretch + 1;
        break;
    case PhpHwMmioTimingsTglU:
    case PhpHwMmioTimingsTglH:
        timings.RowPrecharge = (ULONG)(pre & 0x7F);
        timings.RowActive = (ULONG)((pre >> 33) & 0xFF);
        timings.RasToCasDelay = (ULONG)((pre >> 41) & 0x7F);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x7F);
        timings.RefreshCycle = (ULONG)((refresh >> 17) & 0xFFF);
        stretch = (ULONG)((config >> 3) & 0x3);
        timings.CommandRate = stretch == 3 ? 1 : stretch + 1;
        break;
    case PhpHwMmioTimingsAdl:
        timings.RowPrecharge = (ULONG)(pre & 0xFF);
        timings.RowActive = (ULONG)((pre >> 42) & 0x1FF);
        timings.RasToCasDelay = (ULONG)((pre >> 51) & 0xFF);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x7F);
        timings.RefreshCycle = (ULONG)((refresh >> 18) & 0x1FFF);
        stretch = (ULONG)((config >> 3) & 0x3);
        timings.CommandRate = stretch == 3 ? 1 : stretch + 1;

        // SC_GS_CFG's no-divide bit of gear 4 (16, in gear 4: 15) or of gear 2 (30, in gear 2: 31).
        if (config & (1ULL << 15))
            doubled = !!(config & (1ULL << 16));
        else if (config & (1ULL << 31))
            doubled = !!(config & (1ULL << 30));
        break;
    case PhpHwMmioTimingsMtl:
    case PhpHwMmioTimingsLnl:
        timings.RowPrecharge = (ULONG)(pre & 0xFF);
        timings.RowActive = (ULONG)((pre >> 45) & 0x1FF);
        timings.RasToCasDelay = (ULONG)((act >> 22) & 0xFF);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x7F);
        timings.RefreshCycle = (ULONG)((refresh >> 18) & 0x1FFF);

        if (Format == PhpHwMmioTimingsMtl)
            timings.CommandRate = (config & (1ULL << 3)) ? 2 : 1;

        // SC_GS_CFG's no-divide bit of gear 2 (30) or of gear 4 (16).
        if (Format == PhpHwMmioTimingsMtl)
        {
            if (config & (1ULL << 31))
                doubled = !!(config & (1ULL << 16));
            else
                doubled = !!(config & (1ULL << 30));
        }
        break;
    case PhpHwMmioTimingsPtl:
        timings.RowPrecharge = (ULONG)(pre & 0xFF);
        timings.RowActive = (ULONG)((pre >> 45) & 0x1FF);
        timings.RasToCasDelay = (ULONG)((act >> 22) & 0xFF);
        timings.CasLatency = (ULONG)((odt >> 16) & 0x7F);
        break;
    default:
        return FALSE;
    }

    if (doubled)
    {
        timings.RasToCasDelay *= 2;
        timings.RowPrecharge *= 2;
        timings.RowActive *= 2;
        timings.RefreshCycle *= 2;
    }

    // An unpopulated channel can keep plausible reset values; the TGL TC_PRE default decodes to 8-8-28.
    if ((Format == PhpHwMmioTimingsTglU || Format == PhpHwMmioTimingsTglH) && pre == 0x103803083008)
        return FALSE;

    if (
        (timings.RefreshCycle == 0 && Format != PhpHwMmioTimingsPtl) ||
        timings.CasLatency < 4 || timings.CasLatency > 120 ||
        timings.RasToCasDelay < 4 || timings.RasToCasDelay > 200 ||
        timings.RowPrecharge < 4 || timings.RowPrecharge > 200 ||
        timings.RowActive < timings.RasToCasDelay
        )
    {
        return FALSE;
    }

    switch (Format)
    {
    case PhpHwMmioTimingsSnb:
        fields = PhpHwMmioTimingFieldsSnb;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsSnb);
        break;
    case PhpHwMmioTimingsHsw:
        fields = PhpHwMmioTimingFieldsHsw;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsHsw);
        break;
    case PhpHwMmioTimingsSkl:
        fields = PhpHwMmioTimingFieldsSkl;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsSkl);

        if (PhpHwMmioTimingsCometLake(Format, Device))
        {
            fields = PhpHwMmioTimingFieldsCml;
            fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsCml);
        }
        break;
    case PhpHwMmioTimingsIcl:
        fields = PhpHwMmioTimingFieldsIcl;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsIcl);
        break;
    case PhpHwMmioTimingsTglU:
        fields = PhpHwMmioTimingFieldsTglU;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsTglU);
        break;
    case PhpHwMmioTimingsTglH:
        fields = PhpHwMmioTimingFieldsTglH;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsTglH);
        break;
    case PhpHwMmioTimingsAdl:
        fields = PhpHwMmioTimingFieldsAdl;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsAdl);
        break;
    case PhpHwMmioTimingsMtl:
    case PhpHwMmioTimingsLnl:
        fields = PhpHwMmioTimingFieldsMtl;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsMtl);
        break;
    case PhpHwMmioTimingsPtl:
        fields = PhpHwMmioTimingFieldsPtl;
        fieldCount = RTL_NUMBER_OF(PhpHwMmioTimingFieldsPtl);
        break;
    }

    for (ULONG i = 0; i < fieldCount; i++)
    {
        ULONG64 value = Registers[fields[i].Slot] >> fields[i].Low;
        ULONG width = fields[i].High - fields[i].Low + 1;

        timings.Secondary[fields[i].Entry] = (ULONG)(value & ((1ULL << width) - 1));
    }

    if (doubled)
    {
        for (ULONG i = 0; i < PhHwMemoryTimingMaximum; i++)
        {
            if (i != PhHwMemoryTimingCwl)
                timings.Secondary[i] *= 2;
        }
    }

    *Timings = timings;
    return TRUE;
}

/**
 * Reads, in one call through the host bridge's MCHBAR, the timing registers of every channel and keeps those of the
 * first populated one.
 */
static VOID PhpHwMmioReadTimings(
    _In_ PPHP_HW_MMIO_WINDOW Window
    )
{
    static CONST PHP_HW_MMIO_TIMING_SLOT slots[][PHP_HW_MMIO_TIMINGS_REGISTERS] =
    {
        { 0 }, // None
        { // Snb: TC_DBP, TC_RAP, TC_RFTP, TC_SRFTP
            { 0x000, 4, TRUE }, { 0x004, 4, TRUE }, { 0x298, 4, TRUE }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
            { 0 }, { 0x2a4, 4, FALSE }
        },
        { // Hsw: TC_BANK, TC_BANK_RANK_A, TC_RFTP, TC_BANK_RANK_D, _C, _B
            { 0x000, 4, TRUE }, { 0x004, 4, TRUE }, { 0x298, 4, TRUE }, { 0x014, 4, TRUE }, { 0 }, { 0 },
            { 0x00c, 4, FALSE }, { 0x008, 4, FALSE }
        },
        { // Skl
            { 0x000, 4, TRUE }, { 0x01c, 4, TRUE }, { 0x23c, 4, TRUE }, { 0x070, 4, TRUE }, { 0x004, 4, FALSE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x008, 4, FALSE },
            { 0 }, { 0x240, 4, FALSE }
        },
        { // Icl
            { 0x000, 4, TRUE }, { 0x088, 4, TRUE }, { 0x23c, 4, TRUE }, { 0x070, 4, TRUE }, { 0x004, 4, FALSE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0 }, { 0x240, 4, FALSE }, { 0x2c4, 4, FALSE }
        },
        { // TglU
            { 0x000, 8, TRUE }, { 0x088, 4, TRUE }, { 0x23c, 4, TRUE }, { 0x070, 4, TRUE }, { 0x008, 4, FALSE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0 }, { 0x240, 4, FALSE }, { 0x2c0, 4, FALSE }
        },
        { // TglH
            { 0x000, 8, TRUE }, { 0x088, 4, TRUE }, { 0x43c, 4, TRUE }, { 0x070, 4, TRUE }, { 0x008, 4, FALSE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0x08c, 4, FALSE }, { 0x440, 4, FALSE }, { 0x4c0, 4, FALSE }
        },
        { // Adl
            { 0x000, 8, TRUE }, { 0x088, 4, TRUE }, { 0x43c, 4, TRUE }, { 0x070, 4, TRUE }, { 0x008, 4, FALSE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0x08c, 4, FALSE }, { 0x440, 4, FALSE }, { 0x4c0, 4, FALSE }, { 0 }, { 0 }, { 0 }, { 0x488, 4, FALSE }
        },
        { // Mtl
            { 0x000, 8, TRUE }, { 0x088, 4, TRUE }, { 0x4a0, 4, TRUE }, { 0x070, 4, TRUE }, { 0x138, 4, TRUE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0 }, { 0 }, { 0x4c0, 4, FALSE }, { 0x13c, 4, FALSE }, { 0x4a4, 4, FALSE }, { 0x4c4, 4, FALSE }
        },
        { // Lnl
            { 0x000, 8, TRUE }, { 0 }, { 0x4a0, 4, TRUE }, { 0x070, 4, TRUE }, { 0x138, 4, TRUE },
            { 0x00c, 4, FALSE }, { 0x010, 4, FALSE }, { 0x014, 4, FALSE }, { 0x018, 4, FALSE }, { 0x050, 8, FALSE },
            { 0 }, { 0 }, { 0x4c0, 4, FALSE }, { 0x13c, 4, FALSE }, { 0x4a4, 4, FALSE }, { 0x4c4, 4, FALSE }
        },
        { // Ptl: TC_PRE, TC_CAS, TC_ACT
            { 0x000, 8, TRUE }, { 0 }, { 0 }, { 0x070, 4, TRUE }, { 0x138, 4, TRUE },
            { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
            { 0 }, { 0 }, { 0 }, { 0x13c, 4, FALSE }
        },
    };
    PHP_HW_MMIO_TIMINGS_FORMAT format = PhpHwMmioTimingsFormat;
    KPH_HW_WINDOW_ITEM items[PHP_HW_MMIO_TIMINGS_CHANNELS * PHP_HW_MMIO_TIMINGS_REGISTERS];
    KPH_HW_VALUE64 values[PHP_HW_MMIO_TIMINGS_CHANNELS * PHP_HW_MMIO_TIMINGS_REGISTERS];
    ULONG channels[PHP_HW_MMIO_TIMINGS_CHANNELS];
    ULONG channelCount;
    ULONG count = 0;
    ULONG base;
    ULONG stride;
    BOOLEAN cometLake;

    C_ASSERT(RTL_NUMBER_OF(slots) == PhpHwMmioTimingsPtl + 1);

    if (format == PhpHwMmioTimingsNone)
        return;

    if (format >= PhpHwMmioTimingsTglH)
    {
        base = 0xE000;
        stride = 0x800;
    }
    else
    {
        base = 0x4000;
        stride = 0x400;
    }

    // Channels 0 and 1 of the first controller, then of the second at +10000h.
    channels[0] = base;
    channels[1] = base + stride;
    channels[2] = 0x10000 + base;
    channels[3] = 0x10000 + base + stride;
    channelCount = format >= PhpHwMmioTimingsTglU ? 4 : 2;
    cometLake = PhpHwMmioTimingsCometLake(format, Window->Device);

    for (ULONG i = 0; i < channelCount; i++)
    {
        // A register the layout does not use (offset 0 past TC_PRE) is not asked for.
        for (ULONG j = 0; j < PHP_HW_MMIO_TIMINGS_REGISTERS; j++)
        {
            if (j && !slots[format][j].Offset)
                continue;
            if (cometLake && j == PHP_HW_MMIO_TIMINGS_PWRDN)
                continue;

            items[count].Offset = channels[i] + slots[format][j].Offset;
            items[count].Width = slots[format][j].Width;
            count++;
        }
    }

    if (!NT_SUCCESS(KphHwPciMmioRead(Window->Locator, Window->Window, items, count, values)))
        return;

    for (ULONG i = 0, e = 0; i < channelCount; i++)
    {
        ULONG64 registers[PHP_HW_MMIO_TIMINGS_REGISTERS] = { 0 };
        BOOLEAN valid = TRUE;

        for (ULONG j = 0; j < PHP_HW_MMIO_TIMINGS_REGISTERS; j++)
        {
            if (j && !slots[format][j].Offset)
                continue;
            if (cometLake && j == PHP_HW_MMIO_TIMINGS_PWRDN)
                continue;

            if (NT_SUCCESS(values[e].Status))
                registers[j] = values[e].Value;
            else if (slots[format][j].Required)
                valid = FALSE;

            e++;
        }

        if (valid && PhpHwMmioDecodeTimings(format, Window->Device, registers, &PhpHwMmioTimings))
        {
            PhpHwMmioTimingsValid = TRUE;
            break;
        }
    }
}

/**
 * Reads, in one call through the host bridge's MCHBAR, MEMSS_PMA_CR_MEM_CONFIG and the MAD registers; the counters of
 * an IMC that MEM_CONFIG shows disabled leave the plan.
 */
static VOID PhpHwMmioReadMemoryConfig(
    _In_ PPHP_HW_MMIO_WINDOW Window
    )
{
    static CONST PHP_HW_MMIO_REG imcRegisters[2][4] =
    {
        { PhpHwMmioImc0Reads, PhpHwMmioImc0Writes, PhpHwMmioImc0ReadsAlt, PhpHwMmioImc0WritesAlt },
        { PhpHwMmioImc1Reads, PhpHwMmioImc1Writes, PhpHwMmioImc1ReadsAlt, PhpHwMmioImc1WritesAlt },
    };
    KPH_HW_WINDOW_ITEM items[PHP_HW_MMIO_CONFIG_REGISTERS];
    KPH_HW_VALUE64 values[PHP_HW_MMIO_CONFIG_REGISTERS];
    PHP_HW_MMIO_MEMORY_CONFIG* config = &PhpHwMmioMemoryConfig;

    items[0].Offset = PH_INTEL_MCHBAR_MEMSS_MEM_CONFIG;
    items[1].Offset = PH_INTEL_MCHBAR_MEMSS_MEM_CONFIG_NVL;

    for (ULONG i = 0; i < 2; i++)
    {
        items[2 + i * 3].Offset = i * PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_MAD_INTER_CHANNEL;
        items[3 + i * 3].Offset = i * PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_MAD_DIMM;
        items[4 + i * 3].Offset = i * PH_INTEL_MCHBAR_IMC_STRIDE + PH_INTEL_MCHBAR_MAD_DIMM + 4;
    }

    // A part permits the MAD registers of one layout; DRP0 only on Apollo and Gemini Lake.
    items[8].Offset = PH_INTEL_MCHBAR_MAD_INTER_CHANNEL_ICL;
    items[9].Offset = PH_INTEL_MCHBAR_MAD_DIMM_ICL;
    items[10].Offset = PH_INTEL_MCHBAR_MAD_DIMM_ICL + 4;

    for (ULONG i = 0; i < PH_INTEL_MCHBAR_DUNITS; i++)
        items[11 + i].Offset = PH_INTEL_MCHBAR_DUNIT_DRP0 + i * PH_INTEL_MCHBAR_DUNIT_STRIDE;

    for (ULONG i = 0; i < PH_INTEL_MCHBAR_QCLK_POINTS; i++)
        items[11 + PH_INTEL_MCHBAR_DUNITS + i].Offset = PH_INTEL_MCHBAR_MEMSS_QCLK_POINT + i * 4;

    for (ULONG i = 0; i < RTL_NUMBER_OF(items); i++)
        items[i].Width = 4;

    if (!NT_SUCCESS(KphHwPciMmioRead(Window->Locator, Window->Window, items, RTL_NUMBER_OF(items), values)))
        return;

    // A part permits one of the two MEM_CONFIG offsets.
    for (ULONG i = 0; i < 2; i++)
    {
        if (NT_SUCCESS(values[i].Status) && !(config->Valid & 0x1))
        {
            config->MemConfig = (ULONG)values[i].Value;
            config->Valid |= 0x1;
        }
    }

    for (ULONG i = 0; i < 2 * 3; i++)
    {
        if (NT_SUCCESS(values[2 + i].Status))
        {
            config->Mad[i / 3][i % 3] = (ULONG)values[2 + i].Value;
            config->Valid |= 0x2UL << i;
        }
    }

    for (ULONG i = 0; i < 3; i++)
    {
        if (NT_SUCCESS(values[8 + i].Status) && !(config->Valid & (0x2UL << i)))
        {
            config->Mad[0][i] = (ULONG)values[8 + i].Value;
            config->Valid |= 0x2UL << i;
        }
    }

    for (ULONG i = 0; i < PH_INTEL_MCHBAR_DUNITS; i++)
    {
        if (NT_SUCCESS(values[11 + i].Status))
        {
            config->Drp0[i] = (ULONG)values[11 + i].Value;
            config->Valid |= 0x80UL << i;
        }
    }

    // The clock each operating point trained to: ratio [7:0], gear 4 [8]. No register published says which
    // point runs, so the fastest stands for the memory clock.
    for (ULONG i = 0; i < PH_INTEL_MCHBAR_QCLK_POINTS; i++)
    {
        PKPH_HW_VALUE64 value = &values[11 + PH_INTEL_MCHBAR_DUNITS + i];
        ULONG point = (ULONG)value->Value & 0x1FF;
        ULONG rate = (point & 0xFF) << (point >> 8);
        ULONG fastest = (config->QclkPoint & 0xFF) << (config->QclkPoint >> 8);

        if (NT_SUCCESS(value->Status) && rate > fastest)
        {
            config->QclkPoint = point;
            config->Valid |= 0x800;
        }
    }

    // MC0_EN [0], MC1_EN [1]; neither set is not a configuration.
    if ((config->Valid & 0x1) && (config->MemConfig & 0x3))
    {
        for (ULONG i = 0; i < 2; i++)
        {
            if (config->MemConfig & (1UL << i))
                continue;

            for (ULONG j = 0; j < RTL_NUMBER_OF(imcRegisters[i]); j++)
                PhpHwMmioDisable(imcRegisters[i][j]);
        }
    }
}

/**
 * Finds the windows of the Intel host bridge and the signal processing
 * functions and reads each register once. Called once a session. A register is
 * taken out of the plan only on a value that says it is not there.
 *
 * \return STATUS_SUCCESS, STATUS_NOT_SUPPORTED without an Intel processor or a
 * window, the status of the identify calls when every one was not shipped, or
 * the status of an identify that failed.
 */
_Function_class_(PHP_HW_FAMILY_PROBE)
NTSTATUS NTAPI PhpHwMmioProbe(
    VOID
    )
{
    ULONG candidates[PHP_HW_MMIO_MAX_CANDIDATES];
    NTSTATUS lastStatus = STATUS_NOT_SUPPORTED;
    ULONG value;
    FLOAT celsius;

    if (!PhpHwPackageCount)
        return STATUS_NOT_SUPPORTED;

    if (PhpHwCpuPending())
        return STATUS_RETRY;

    // The script gates the controllers by model; they need no processor identity here.
    if (PhpHwMmioProbeMcs())
    {
        PhpHwMmioEnd();
        return STATUS_RETRY;
    }

    // The windows need the processor identity of cpu: their decoders depend on the model.
    if (!PhpHwCpuQueryIntel(&PhpHwMmioIdentity))
        return PhpHwMmioMcCount ? STATUS_SUCCESS : STATUS_NOT_SUPPORTED;

    // The host bridge first; the processor thermal device mirrors part of its MCHBAR.
    PhpHwMmioCandidateCount = PhpHwEnumeratePciFunctions(
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_MMIO_HOST_BRIDGE_CLASS,
        NULL,
        0,
        TRUE,
        candidates,
        1
        );
    PhpHwMmioHostBridge = PhpHwMmioCandidateCount != 0;
    PhpHwMmioCandidateCount += PhpHwEnumeratePciFunctions(
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_MMIO_INTEL_VENDOR_ID,
        PHP_HW_MMIO_SIGNAL_PROCESSING_CLASS,
        NULL,
        0,
        FALSE,
        &candidates[PhpHwMmioCandidateCount],
        PHP_HW_MMIO_MAX_CANDIDATES - PhpHwMmioCandidateCount
        );

    PhpHwMmioWindows = PhAllocateZero(sizeof(PHP_HW_MMIO_WINDOW) * PHP_HW_MMIO_MAX_WINDOWS);
    PhpHwMmioWindowCount = 0;
    PhpHwMmioOwnedStale = TRUE;

    for (ULONG i = 0; i < PhpHwMmioCandidateCount; i++)
    {
        KPH_HW_PCI_MMIO device;
        NTSTATUS status;

        status = KphHwPciMmioIdentify(candidates[i], &device);

        if (status == STATUS_RETRY)
        {
            PhpHwMmioEnd();
            return status;
        }

        if (!NT_SUCCESS(status))
        {
            if (PhpHwStatusNotShipped(status))
                lastStatus = status;
            else if (status != STATUS_NOT_SUPPORTED && status != STATUS_NOT_FOUND && status != STATUS_ACCESS_DENIED)
                return status;

            continue;
        }

        for (ULONG window = KPH_HW_WINDOW_MCHBAR; window <= KPH_HW_WINDOW_BAR0; window++)
        {
            PPHP_HW_MMIO_WINDOW entry;

            if (!(device.Windows & (1UL << (window - 1))))
                continue;

            entry = &PhpHwMmioWindows[PhpHwMmioWindowCount];
            entry->Locator = candidates[i];
            entry->Window = window;
            entry->Device = device.Device;

            // A register an earlier window answered is not asked of this one.
            for (PHP_HW_MMIO_REG reg = 0; reg < PhpHwMmioMaximum; reg++)
            {
                for (ULONG j = 0; j < PhpHwMmioWindowCount; j++)
                {
                    if (PhpHwMmioWindows[j].Valid & (1ULL << reg))
                        entry->Registers[reg].Disabled = TRUE;
                }
            }

            if (!PhpHwMmioBusClockHigh())
                entry->Registers[PhpHwMmioBclkFreqHigh].Disabled = TRUE;

            PhpHwMmioWindowCount++;
            PhpHwMmioReadWindow(entry, TRUE);
        }
    }

    if (!PhpHwMmioWindowCount)
        return PhpHwMmioMcCount ? STATUS_SUCCESS : lastStatus;

    // The memory configuration and the timings are read once, through the host bridge's MCHBAR.
    PhpHwMmioTimingsFormat = PhpHwMmioQueryTimingsFormat();

    if (PhpHwMmioHostBridge && PhpHwMmioWindows[0].Locator == candidates[0] && PhpHwMmioWindows[0].Window == KPH_HW_WINDOW_MCHBAR)
    {
        PhpHwMmioReadMemoryConfig(&PhpHwMmioWindows[0]);

        if (PhpHwMmioTimingsCometLakeLpddr4(PhpHwMmioTimingsFormat, PhpHwMmioWindows[0].Device))
            PhpHwMmioTimingsFormat = PhpHwMmioTimingsIcl;

        PhpHwMmioReadTimings(&PhpHwMmioWindows[0]);
    }

    // The MMIO TjMax stands in for the processor's register only.
    if (!PhpHwCpuThermalPlanned() && PhpHwMmioValue(PhpHwMmioTemperatureTarget, &value))
    {
        ULONG tjMax = PhIntelTemperatureTargetTjMax(value);

        if (tjMax && PhpHwPackageSensors[0].TjMax <= 0.0f)
            PhpHwPackageSensors[0].TjMax = (FLOAT)tjMax;
    }

    if (PhpHwMmioValue(PhpHwMmioPackageTemperature, &value) && !PhIntelMmioTemperatureToCelsius(value, &celsius))
        PhpHwMmioDisable(PhpHwMmioPackageTemperature);

    // Beside the processor's registers the MMIO package temperature is a sensor of its own.
    if (PhpHwCpuThermalPlanned() && PhpHwMmioActive(PhpHwMmioPackageTemperature))
        PhpHwMmioPackageIndex = PhpHwAddNamedSensor(PhHwNamedSensorPmtTemperature, 0, PHP_HW_MMIO_PACKAGE_TEMP_ID, L"Package (MMIO)");

    if (PhpHwMmioValue(PhpHwMmioPp0Temperature, &value) && !PhIntelMmioTemperatureToCelsius(value, &celsius))
        PhpHwMmioDisable(PhpHwMmioPp0Temperature);
    if (PhpHwMmioValue(PhpHwMmioPp1Temperature, &value) && !PhIntelMmioTemperatureToCelsius(value, &celsius))
        PhpHwMmioDisable(PhpHwMmioPp1Temperature);
    if (PhpHwMmioValue(PhpHwMmioSaTemperature, &value) && !PhIntelMmioTemperatureToCelsius(value, &celsius))
        PhpHwMmioDisable(PhpHwMmioSaTemperature);
    if (PhpHwMmioValue(PhpHwMmioEdramTemperature, &value) && !PhIntelMmioTemperatureToCelsius(value, &celsius))
        PhpHwMmioDisable(PhpHwMmioEdramTemperature);

    if (PhpHwMmioValue(PhpHwMmioSocTemperature, &value))
    {
        BOOLEAN agent = PhIntelMmioTemperatureToCelsius(value >> 24, &celsius);
        BOOLEAN camera = PhIntelMmioTemperatureToCelsius(value >> 16, &celsius);

        if (agent && !PhpHwMmioActive(PhpHwMmioSaTemperature))
            PhpHwMmioSaIndex = PhpHwAddNamedSensor(PhHwNamedSensorPmtTemperature, 0, PHP_HW_MMIO_SA_TEMP_ID, L"System agent (MMIO)");
        if (camera)
            PhpHwMmioCameraIndex = PhpHwAddNamedSensor(PhHwNamedSensorPmtTemperature, 0, PHP_HW_MMIO_CAMERA_TEMP_ID, L"Camera unit");

        if (!agent && !camera && !PhIntelMmioTemperatureToCelsius(value, &celsius) &&
            !PhIntelMmioTemperatureToCelsius(value >> 8, &celsius))
        {
            PhpHwMmioDisable(PhpHwMmioSocTemperature);
        }
    }

    if (PhpHwMmioActive(PhpHwMmioSaTemperature))
        PhpHwMmioSaIndex = PhpHwAddNamedSensor(PhHwNamedSensorPmtTemperature, 0, PHP_HW_MMIO_SA_TEMP_ID, L"System agent (MMIO)");
    if (PhpHwMmioActive(PhpHwMmioEdramTemperature))
        PhpHwMmioEdramIndex = PhpHwAddNamedSensor(PhHwNamedSensorPmtTemperature, 0, PHP_HW_MMIO_EDRAM_TEMP_ID, L"EDRAM");

    // A channel's rank maximum is listed from 10 C; a register none of whose bytes is listed leaves the plan.
    for (ULONG i = 0; i < PHP_HW_MMIO_MEMORY_TEMPS; i++)
    {
        PPH_STRING name;

        if (!PhpHwMmioMemoryTemperature(i, &celsius) || (i < PHP_HW_MMIO_RANK_TEMPS && celsius < 10.0f))
            continue;

        if (i < PHP_HW_MMIO_RANK_TEMPS)
            name = PhFormatString(L"Channel %lu rank maximum", i);
        else
            name = PhFormatString(L"Channel %lu DIMM %lu", (i - PHP_HW_MMIO_RANK_TEMPS) / 2, (i - PHP_HW_MMIO_RANK_TEMPS) % 2);

        PhpHwMmioMemoryIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorDimmTemperature, 0, PHP_HW_MMIO_MEMORY_TEMP_ID + i, name->Buffer);
        PhDereferenceObject(name);
    }

    if (PhpHwMmioMemoryIndex[0] == ULONG_MAX && PhpHwMmioMemoryIndex[1] == ULONG_MAX && PhpHwMmioMemoryIndex[2] == ULONG_MAX)
        PhpHwMmioDisable(PhpHwMmioRankTemperature);
    if (PhpHwMmioMemoryIndex[3] == ULONG_MAX && PhpHwMmioMemoryIndex[4] == ULONG_MAX)
        PhpHwMmioDisable(PhpHwMmioDimmTemperature0);
    if (PhpHwMmioMemoryIndex[5] == ULONG_MAX && PhpHwMmioMemoryIndex[6] == ULONG_MAX)
        PhpHwMmioDisable(PhpHwMmioDimmTemperature1);

    // The power unit is constant; the limits change at runtime (DTT).
    if (PhpHwMmioValue(PhpHwMmioPowerUnit, &value))
        PhpHwMmioUnitWatts = PhRaplPowerUnitWatts(value, &PhpHwMmioIdentity);

    if (PhpHwMmioUnitWatts <= 0.0f && PhpHwCpuQueryPowerUnit() <= 0.0f)
    {
        PhpHwMmioDisable(PhpHwMmioPowerLimit1);
        PhpHwMmioDisable(PhpHwMmioPowerLimit2);
    }

    if (PhpHwMmioDecodePowerLimit(PhpHwMmioPowerLimit1) > 0.0f)
        PhpHwMmioLimitIndex[0] = PhpHwAddNamedSensor(PhHwNamedSensorPowerLimit, 0, PHP_HW_MMIO_LIMIT_FIRST_ID, L"PL1 (dynamic)");
    if (PhpHwMmioDecodePowerLimit(PhpHwMmioPowerLimit2) > 0.0f)
        PhpHwMmioLimitIndex[1] = PhpHwAddNamedSensor(PhHwNamedSensorPowerLimit, 0, PHP_HW_MMIO_LIMIT_FIRST_ID + 1, L"PL2 (dynamic)");

    if (PhpHwMmioActive(PhpHwMmioRaplPerfStatus))
        PhpHwMmioRaplLimitedIndex = PhpHwAddNamedSensor(PhHwNamedSensorPlatformResidency, 0, PHP_HW_MMIO_RAPL_LIMITED_ID, L"Power limited (RAPL)");

    // The memory clock registers stay only when they decode, and agree with SMBIOS.
    {
        PHP_HW_MEMORY_DEVICES devices;
        FLOAT mhz;
        FLOAT dataRate;
        ULONG gear;

        PhpHwQueryMemoryDevices(&devices);
        PhpHwMmioSmbiosDataRate = devices.ConfiguredSpeed;
        PhpHwFreeMemoryDevices(&devices);

        if (!PhpHwMmioDecodeMemoryClock(&mhz, &dataRate, &gear) &&
            (PhpHwMmioDataRateRejected ||
            (!PhpHwMmioSilent(PhpHwMmioMcBiosData) && !PhpHwMmioSilent(PhpHwMmioSaPerfStatus) &&
            !PhpHwMmioSilent(PhpHwMmioBclkFreq) && !PhpHwMmioSilent(PhpHwMmioMemssBiosData))))
        {
            PhpHwMmioDisable(PhpHwMmioMcBiosData);
            PhpHwMmioDisable(PhpHwMmioSaPerfStatus);
            PhpHwMmioDisable(PhpHwMmioMemssBiosData);
        }
    }

    // RP_STATE_CAP RP0 of 0 or FFh: no integrated graphics (dGPU-only SKU or iGPU disabled).
    if (PhpHwMmioValue(PhpHwMmioRpStateCap, &value) && (value & 0xFF) && (value & 0xFF) != 0xFF)
    {
        PhpHwMmioGtCaps = value;

        if (PhpHwMmioValue(PhpHwMmioFreqInfo, &value))
            PhpHwMmioGtRpe = value;
    }
    else if (!PhpHwMmioSilent(PhpHwMmioRpStateCap))
    {
        PhpHwMmioDisable(PhpHwMmioGtPerfStatus);
    }

    if (PhpHwMmioActive(PhpHwMmioGtPerfStatusRegister()))
        PhpHwMmioGtIndex = PhpHwAddNamedSensor(PhHwNamedSensorUncoreClock, 0, PHP_HW_MMIO_GT_CLOCK_ID, L"Graphics");

    // Only the 7070h layout carries the voltage, in bits 7:0 in 1/128 V.
    if (PhpHwMmioValue(PhpHwMmioGtPerfStatusLp, &value) && (value & 0xFF))
        PhpHwMmioGtVoltageIndex = PhpHwAddNamedSensor(PhHwNamedSensorSmuVoltage, 0, PHP_HW_MMIO_GT_VOLTAGE_ID, L"Graphics");

    // The system agent voltage in 1/8192 V: SA_PERF_STATUS bits 55:40 or 61:46 by model.
    if (PhpHwMmioIdentity.DisplayFamily == 0x06)
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioSaVoltageModels); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == PhpHwMmioSaVoltageModels[i])
                PhpHwMmioSaVoltageShift = 8;
        }

        for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioSaVoltageHighModels); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == PhpHwMmioSaVoltageHighModels[i])
                PhpHwMmioSaVoltageShift = 14;
        }
    }

    if (PhpHwMmioSaVoltageShift && PhpHwMmioValue(PhpHwMmioSaPerfStatusHigh, &value) && ((value >> PhpHwMmioSaVoltageShift) & 0xFFFF))
        PhpHwMmioSaVoltageIndex = PhpHwAddNamedSensor(PhHwNamedSensorSmuVoltage, 0, PHP_HW_MMIO_SA_VOLTAGE_ID, L"System agent");
    else
        PhpHwMmioDisable(PhpHwMmioSaPerfStatusHigh);

    if (PhpHwMmioIdentity.DisplayFamily == 0x06 && PhpHwMmioValue(PhpHwMmioD2dNguRatio, &value))
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioD2dNguModels); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == PhpHwMmioD2dNguModels[i])
            {
                if ((value >> 24) & 0xFF)
                    PhpHwMmioD2dIndex = PhpHwAddNamedSensor(PhHwNamedSensorUncoreClock, 0, PHP_HW_MMIO_D2D_CLOCK_ID, L"D2D");
                if ((value >> 8) & 0xFF)
                    PhpHwMmioNguIndex = PhpHwAddNamedSensor(PhHwNamedSensorUncoreClock, 0, PHP_HW_MMIO_NGU_CLOCK_ID, L"NGU");
            }
        }
    }

    if (PhpHwMmioD2dIndex == ULONG_MAX && PhpHwMmioNguIndex == ULONG_MAX)
        PhpHwMmioDisable(PhpHwMmioD2dNguRatio);

    if (PhpHwMmioIdentity.DisplayFamily == 0x06 && PhpHwMmioValue(PhpHwMmioMcBiosData, &value) && ((value >> 17) & 0x3FF))
    {
        for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioVddqModels); i++)
        {
            if (PhpHwMmioIdentity.DisplayModel == PhpHwMmioVddqModels[i])
                PhpHwMmioVddqIndex = PhpHwAddNamedSensor(PhHwNamedSensorSmuVoltage, 0, PHP_HW_MMIO_VDDQ_TX_ID, L"Memory VDDQ TX");
        }
    }

    // Firmware enables the PCH sensor (TSEL.ETS); it is never enabled here.
    if (
        (PhpHwMmioValue(PhpHwMmioPchTsel, &value) && !(value & 0x1)) ||
        (PhpHwMmioValue(PhpHwMmioPchTemp, &value) && !PhIntelPchTemperatureToCelsius((USHORT)value, &celsius))
        )
    {
        PhpHwMmioDisable(PhpHwMmioPchTemp);
    }

    // Deltas start at the first pass.
    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
        PhpHwMmioWindows[i].Valid = 0;

    return STATUS_SUCCESS;
}

/**
 * Reads every window that has registers left and publishes package 0's MMIO values.
 *
 * \return STATUS_RETRY when every call met contention, else STATUS_SUCCESS.
 */
_Function_class_(PHP_HW_FAMILY_PASS)
NTSTATUS NTAPI PhpHwMmioPass(
    VOID
    )
{
    PPH_HW_PACKAGE_SENSOR sensor = &PhpHwPackageSensors[0];
    BOOLEAN answered = FALSE;
    BOOLEAN retried = FALSE;
    ULONG owned = 0;
    ULONG valid = 0;
    ULONG value;
    FLOAT celsius;
    FLOAT percent = 0.0f;
    BOOLEAN pchSensors = FALSE;

    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        NTSTATUS status = PhpHwMmioReadWindow(&PhpHwMmioWindows[i], FALSE);

        if (status == STATUS_RETRY)
            retried = TRUE;
        else
            answered = TRUE;
    }

    if (PhpHwMmioReadMcs())
        retried = TRUE;
    else if (PhpHwMmioMcCount)
        answered = TRUE;

    PhpHwMmioLastSampleTime = PhpHwMmioSampleTime;
    PhpHwMmioSampleTime = PhpHwQueryTime();

    if (PhpHwMmioMcCount)
    {
        FLOAT seconds = 0.0f;

        if (PhpHwMmioLastSampleTime && PhpHwMmioSampleTime > PhpHwMmioLastSampleTime)
            seconds = (FLOAT)(PhpHwMmioSampleTime - PhpHwMmioLastSampleTime) / (FLOAT)PHP_HW_SECOND;

        PhpHwMmioPublishMcs(seconds);
    }

    if (PhpHwMmioOwnedStale)
    {
        PhpHwMmioOwned = 0;

        if (PhpHwMmioActive(PhpHwMmioPackageTemperature) && PhpHwMmioPackageIndex == ULONG_MAX)
            PhpHwMmioOwned |= PH_HW_CAP_PACKAGE_TEMP;
        if (PhpHwMmioActive(PhpHwMmioPp0Temperature) || PhpHwMmioActive(PhpHwMmioSocTemperature))
            PhpHwMmioOwned |= PH_HW_CAP_CORES_TEMP;
        if (PhpHwMmioActive(PhpHwMmioPp1Temperature) || PhpHwMmioActive(PhpHwMmioSocTemperature))
            PhpHwMmioOwned |= PH_HW_CAP_GRAPHICS_TEMP;
        if (PhpHwMmioActive(PhpHwMmioMcBiosData) || PhpHwMmioActive(PhpHwMmioSaPerfStatus) || PhpHwMmioActive(PhpHwMmioMemssBiosData))
            PhpHwMmioOwned |= PH_HW_CAP_MEMORY_CLOCK;

        for (PHP_HW_MMIO_REG reg = 0; reg < PhpHwMmioMaximum; reg++)
        {
            if (PhpHwMmioRegInfo[reg].Imc && PhpHwMmioActive(reg))
                PhpHwMmioOwned |= PH_HW_CAP_MEMORY_BANDWIDTH;
        }

        PhpHwMmioOwnedStale = FALSE;
    }

    owned = PhpHwMmioOwned;

    // The timings are the probe's.
    if (PhpHwMmioTimingsValid)
    {
        sensor->MemoryTimings = PhpHwMmioTimings;
        owned |= PH_HW_CAP_MEMORY_TIMINGS;
        valid |= PH_HW_CAP_MEMORY_TIMINGS;
    }

    {
        FLOAT mhz;
        FLOAT dataRate;
        FLOAT readBandwidth;
        FLOAT writeBandwidth;
        ULONG gear;

        if (PhpHwMmioDecodeMemoryClock(&mhz, &dataRate, &gear))
        {
            sensor->MemoryClockMhz = mhz;
            sensor->MemoryDataRate = dataRate;
            sensor->MemoryGear = gear;
            valid |= PH_HW_CAP_MEMORY_CLOCK;
        }
        else
        {
            dataRate = 0.0f;
        }

        if (PhpHwMmioDecodeBandwidth(dataRate, &readBandwidth, &writeBandwidth))
        {
            sensor->MemoryReadBandwidth = readBandwidth;
            sensor->MemoryWriteBandwidth = writeBandwidth;
            valid |= PH_HW_CAP_MEMORY_BANDWIDTH;
        }
    }

    if (PhpHwMmioSaVoltageIndex != ULONG_MAX)
    {
        FLOAT saVoltage = 0.0f;
        BOOLEAN saVoltageValid = FALSE;

        if (PhpHwMmioValue(PhpHwMmioSaPerfStatusHigh, &value) && ((value >> PhpHwMmioSaVoltageShift) & 0xFFFF))
        {
            saVoltage = (FLOAT)((value >> PhpHwMmioSaVoltageShift) & 0xFFFF) / 8192.0f;
            saVoltageValid = TRUE;
        }

        PhpHwSetNamedSensor(PhpHwMmioSaVoltageIndex, saVoltageValid, saVoltage);
    }

    if (PhpHwMmioD2dIndex != ULONG_MAX || PhpHwMmioNguIndex != ULONG_MAX)
    {
        ULONG d2dRatio = 0;
        ULONG nguRatio = 0;

        if (PhpHwMmioValue(PhpHwMmioD2dNguRatio, &value))
        {
            d2dRatio = (value >> 24) & 0xFF;
            nguRatio = (value >> 8) & 0xFF;
        }

        PhpHwSetNamedSensor(PhpHwMmioD2dIndex, !!d2dRatio, (FLOAT)(d2dRatio * 50));
        PhpHwSetNamedSensor(PhpHwMmioNguIndex, !!nguRatio, (FLOAT)(nguRatio * 50));
    }

    if (PhpHwMmioVddqIndex != ULONG_MAX)
    {
        FLOAT vddq = 0.0f;
        BOOLEAN vddqValid = FALSE;

        if (PhpHwMmioValue(PhpHwMmioMcBiosData, &value) && ((value >> 17) & 0x3FF))
        {
            vddq = (FLOAT)((value >> 17) & 0x3FF) / 200.0f;
            vddqValid = TRUE;
        }

        PhpHwSetNamedSensor(PhpHwMmioVddqIndex, vddqValid, vddq);
    }

    if (PhpHwMmioGtVoltageIndex != ULONG_MAX)
    {
        FLOAT gtVoltage = 0.0f;
        BOOLEAN gtVoltageValid = FALSE;

        if (PhpHwMmioValue(PhpHwMmioGtPerfStatusLp, &value) && (value & 0xFF))
        {
            gtVoltage = (FLOAT)(value & 0xFF) / 128.0f;
            gtVoltageValid = TRUE;
        }

        PhpHwSetNamedSensor(PhpHwMmioGtVoltageIndex, gtVoltageValid, gtVoltage);
    }

    if (PhpHwMmioGtIndex != ULONG_MAX)
    {
        BOOLEAN gtValid = PhpHwMmioValue(PhpHwMmioGtPerfStatusRegister(), &value);
        FLOAT mhz = 0.0f;

        if (gtValid)
        {
            PhpHwMmioGtPerfStatusLast = value;
            mhz = PhpHwMmioDecodeGtClock(value);

            if (mhz >= PhpHwMmioDecodeGtClock(PhpHwMmioGtPerfStatusPeak))
                PhpHwMmioGtPerfStatusPeak = value;

            // RP0 bounds the render clock; above it the decode is wrong for the part.
            if (PhpHwMmioGtCaps && mhz > (FLOAT)((PhpHwMmioGtCaps & 0xFF) * 50))
                gtValid = FALSE;
        }

        PhpHwSetNamedSensor(PhpHwMmioGtIndex, gtValid, mhz);
    }

    for (ULONG i = 0; i < PHP_HW_MMIO_MEMORY_TEMPS; i++)
    {
        FLOAT memoryCelsius = 0.0f;
        BOOLEAN memoryValid;

        if (PhpHwMmioMemoryIndex[i] == ULONG_MAX)
            continue;

        memoryValid = PhpHwMmioMemoryTemperature(i, &memoryCelsius);
        PhpHwSetNamedSensor(PhpHwMmioMemoryIndex[i], memoryValid, memoryCelsius);
    }

    if (PhpHwMmioCameraIndex != ULONG_MAX)
    {
        FLOAT cameraCelsius = 0.0f;
        BOOLEAN cameraValid;

        cameraValid = PhpHwMmioValue(PhpHwMmioSocTemperature, &value) && PhIntelMmioTemperatureToCelsius(value >> 16, &cameraCelsius);
        PhpHwSetNamedSensor(PhpHwMmioCameraIndex, cameraValid, cameraCelsius);
    }

    if (PhpHwMmioEdramIndex != ULONG_MAX)
    {
        FLOAT edramCelsius = 0.0f;
        BOOLEAN edramValid;

        edramValid = PhpHwMmioValue(PhpHwMmioEdramTemperature, &value) && PhIntelMmioTemperatureToCelsius(value, &edramCelsius);
        PhpHwSetNamedSensor(PhpHwMmioEdramIndex, edramValid, edramCelsius);
    }

    if (PhpHwMmioSaIndex != ULONG_MAX)
    {
        FLOAT saCelsius = 0.0f;
        BOOLEAN saValid;

        saValid = PhpHwMmioValue(PhpHwMmioSaTemperature, &value) && PhIntelMmioTemperatureToCelsius(value, &saCelsius);
        if (!saValid && PhpHwMmioValue(PhpHwMmioSocTemperature, &value))
            saValid = PhIntelMmioTemperatureToCelsius(value >> 24, &saCelsius);
        PhpHwSetNamedSensor(PhpHwMmioSaIndex, saValid, saCelsius);
    }

    if (PhpHwMmioPackageIndex != ULONG_MAX)
    {
        FLOAT packageCelsius = 0.0f;
        BOOLEAN packageValid;

        packageValid = PhpHwMmioValue(PhpHwMmioPackageTemperature, &value) && PhIntelMmioTemperatureToCelsius(value, &packageCelsius);
        PhpHwSetNamedSensor(PhpHwMmioPackageIndex, packageValid, packageCelsius);
    }
    else if (PhpHwMmioValue(PhpHwMmioPackageTemperature, &value) && PhIntelMmioTemperatureToCelsius(value, &celsius))
    {
        sensor->Temperature = celsius;
        valid |= PH_HW_CAP_PACKAGE_TEMP;
    }

    if (PhpHwMmioValue(PhpHwMmioPp0Temperature, &value) && PhIntelMmioTemperatureToCelsius(value, &celsius))
    {
        sensor->CoresTemperature = celsius;
        valid |= PH_HW_CAP_CORES_TEMP;
    }

    if (PhpHwMmioValue(PhpHwMmioPp1Temperature, &value) && PhIntelMmioTemperatureToCelsius(value, &celsius))
    {
        sensor->GraphicsTemperature = celsius;
        valid |= PH_HW_CAP_GRAPHICS_TEMP;
    }

    if (PhpHwMmioValue(PhpHwMmioSocTemperature, &value))
    {
        if (!(valid & PH_HW_CAP_CORES_TEMP) && PhIntelMmioTemperatureToCelsius(value, &celsius))
        {
            sensor->CoresTemperature = celsius;
            valid |= PH_HW_CAP_CORES_TEMP;
        }

        if (!(valid & PH_HW_CAP_GRAPHICS_TEMP) && PhIntelMmioTemperatureToCelsius(value >> 8, &celsius))
        {
            sensor->GraphicsTemperature = celsius;
            valid |= PH_HW_CAP_GRAPHICS_TEMP;
        }
    }

    // The chipset temperature's first source; without it, platform's PWRM.
    if (PhpHwMmioActive(PhpHwMmioPchTemp))
    {
        PhpHwMmioChipset = TRUE;

        if (PhpHwMmioValue(PhpHwMmioPchTemp, &value) && PhIntelPchTemperatureToCelsius((USHORT)value, &celsius))
        {
            PhpHwChipsetTemperature = celsius;
            PhpHwChipsetTemperatureValid = TRUE;
        }
        else
        {
            PhpHwChipsetTemperatureValid = FALSE;
        }
    }
    else if (PhpHwMmioActive(PhpHwMmioPchReported))
    {
        BOOLEAN pchValid = FALSE;

        PhpHwMmioChipset = TRUE;

        for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
        {
            PPHP_HW_MMIO_WINDOW window = &PhpHwMmioWindows[i];
            BOOLEAN read;
            UCHAR reported;
            UCHAR thermometer;

            if (!(window->Valid & (1ULL << PhpHwMmioPchReported)))
                continue;

            read = !!(window->Valid & (1ULL << PhpHwMmioPchThermometer));
            reported = (UCHAR)window->Value[PhpHwMmioPchReported];
            thermometer = (UCHAR)window->Value[PhpHwMmioPchThermometer];

            if (window->Device == PHP_HW_MMIO_PCH_THERMOMETER_GATED)
                pchValid = read && !(thermometer & 0x80) && PhIntelPchReportedTemperatureToCelsius(reported, &celsius);
            else if (reported == 0x00 || reported == 0xFF)
                pchValid = read && PhIntelPchThermometerToCelsius(thermometer, &celsius);
            else
                pchValid = PhIntelPchReportedTemperatureToCelsius(reported, &celsius);

            break;
        }

        if (pchValid)
            PhpHwChipsetTemperature = celsius;

        PhpHwChipsetTemperatureValid = pchValid;
    }
    else if (PhpHwMmioChipset)
    {
        // The register left the plan: what it last gave is not current.
        PhpHwChipsetTemperatureValid = FALSE;
        PhpHwMmioChipset = FALSE;
    }

    // The memory controller is byte 1 of the reported register; DIMMs 0 to 2 are bytes 0 to 2 of their register.
    for (ULONG i = 0; i < PHP_HW_MMIO_PCH_TEMPS; i++)
    {
        PHP_HW_MMIO_REG reg = i == 0 ? PhpHwMmioPchReported : PhpHwMmioPchDimms;
        ULONG shift = i == 0 ? 8 : (i - 1) * 8;
        FLOAT pchCelsius = 0.0f;
        BOOLEAN pchValid;

        pchValid = PhpHwMmioValue(reg, &value) && PhIntelPchReportedTemperatureToCelsius((UCHAR)(value >> shift), &pchCelsius);

        if (pchValid && PhpHwMmioPchIndex[i] == ULONG_MAX)
        {
            PPH_STRING name;

            if (i == 0)
                name = PhCreateString(L"Chipset memory controller");
            else
                name = PhFormatString(L"Chipset DIMM %lu", i - 1);

            PhpHwMmioPchIndex[i] = PhpHwAddNamedSensor(PhHwNamedSensorAcpiTemperature, 0, PHP_HW_MMIO_PCH_ID_BASE + i, name->Buffer);
            PhDereferenceObject(name);
        }

        if (PhpHwMmioPchIndex[i] == ULONG_MAX)
            continue;

        PhpHwSetNamedSensor(PhpHwMmioPchIndex[i], pchValid, pchCelsius);

        if (PhpHwMmioActive(reg))
            pchSensors = TRUE;
    }

    for (ULONG i = 0; i < RTL_NUMBER_OF(PhpHwMmioLimitIndex); i++)
    {
        FLOAT limit;

        if (PhpHwMmioLimitIndex[i] == ULONG_MAX)
            continue;

        limit = PhpHwMmioDecodePowerLimit(PhpHwMmioPowerLimit1 + i);
        PhpHwSetNamedSensor(PhpHwMmioLimitIndex[i], limit > 0.0f, limit);
    }

    if (PhpHwMmioRaplLimitedIndex != ULONG_MAX)
    {
        BOOLEAN limited = PhpHwMmioDecodeRaplLimited(&percent);

        PhpHwSetNamedSensor(PhpHwMmioRaplLimitedIndex, limited, percent);
    }

    PhpHwFamilies[PhpHwFamilyMmio].Capabilities =
        ((PhpHwMmioActive(PhpHwMmioPchTemp) || PhpHwMmioActive(PhpHwMmioPchReported)) ? PH_HW_CAP_CHIPSET_TEMP : 0) |
        (pchSensors ? PH_HW_CAP_ACPI_TEMP : 0) |
        ((PhpHwMmioRaplLimitedIndex != ULONG_MAX && PhpHwMmioActive(PhpHwMmioRaplPerfStatus)) ? PH_HW_CAP_RESIDENCY : 0) |
        ((PhpHwMmioGtIndex != ULONG_MAX && PhpHwMmioActive(PhpHwMmioGtPerfStatusRegister())) ? PH_HW_CAP_UNCORE_CLOCK : 0) |
        (PhpHwMmioActive(PhpHwMmioD2dNguRatio) ? PH_HW_CAP_UNCORE_CLOCK : 0) |
        (((PhpHwMmioLimitIndex[0] != ULONG_MAX && PhpHwMmioActive(PhpHwMmioPowerLimit1)) ||
          (PhpHwMmioLimitIndex[1] != ULONG_MAX && PhpHwMmioActive(PhpHwMmioPowerLimit2))) ? PH_HW_CAP_PLATFORM_LIMITS : 0);

    // Only the bits this collector owns are replaced.
    WriteULongRelease(&sensor->Valid, (ReadULongAcquire(&sensor->Valid) & ~owned) | (valid & owned));

    return retried && !answered ? STATUS_RETRY : STATUS_SUCCESS;
}

/**
 * Retrieves the processor's bus clock from BCLK_FREQ as the last pass read it, for cpu.
 *
 * \param Khz Receives the bus clock in kHz.
 * \return TRUE when the family runs and the register answered the last pass with a value in range.
 */
_Success_(return)
BOOLEAN PhpHwMmioBusClockKhz(
    _Out_ PULONG Khz
    )
{
    ULONG value;

    if (!PhpHwMmioWindows || PhpHwFamilies[PhpHwFamilyMmio].Absent)
        return FALSE;

    if (PhpHwMmioBusClockHigh())
    {
        if (!PhpHwMmioValue(PhpHwMmioBclkFreqHigh, &value) || value < PHP_HW_MMIO_BUS_KHZ_MIN || value > PHP_HW_MMIO_BUS_KHZ_MAX_HIGH)
            return FALSE;
    }
    else if (!PhpHwMmioValue(PhpHwMmioBclkFreq, &value) || value < PHP_HW_MMIO_BUS_KHZ_MIN || value > PHP_HW_MMIO_BUS_KHZ_MAX)
    {
        return FALSE;
    }

    *Khz = value;
    return TRUE;
}

/**
 * Determines whether the PCH thermal function's window is the chipset temperature's source, for platform.
 */
BOOLEAN PhpHwMmioChipsetPlanned(
    VOID
    )
{
    return PhpHwMmioWindows && (PhpHwMmioActive(PhpHwMmioPchTemp) || PhpHwMmioActive(PhpHwMmioPchReported));
}

/**
 * Ends the session: the windows are found again at the next probe.
 */
_Function_class_(PHP_HW_FAMILY_END)
VOID NTAPI PhpHwMmioEnd(
    VOID
    )
{
    if (PhpHwMmioWindows)
    {
        PhFree(PhpHwMmioWindows);
        PhpHwMmioWindows = NULL;
    }

    if (PhpHwMmioMcs)
    {
        PhFree(PhpHwMmioMcs);
        PhpHwMmioMcs = NULL;
    }

    PhpHwMmioMcCount = 0;
    PhpHwMmioCandidateCount = 0;
    PhpHwMmioWindowCount = 0;
    PhpHwMmioOwned = 0;
    PhpHwMmioOwnedStale = TRUE;
    PhpHwMmioChipset = FALSE;
    PhpHwMmioUnitWatts = 0.0f;
    PhpHwMmioLimitIndex[0] = ULONG_MAX;
    PhpHwMmioLimitIndex[1] = ULONG_MAX;
    PhpHwMmioRaplLimitedIndex = ULONG_MAX;
    PhpHwMmioGtIndex = ULONG_MAX;
    PhpHwMmioGtVoltageIndex = ULONG_MAX;
    PhpHwMmioVddqIndex = ULONG_MAX;
    PhpHwMmioSaVoltageIndex = ULONG_MAX;
    PhpHwMmioSaVoltageShift = 0;
    PhpHwMmioD2dIndex = ULONG_MAX;
    PhpHwMmioNguIndex = ULONG_MAX;
    PhpHwMmioPackageIndex = ULONG_MAX;
    PhpHwMmioSaIndex = ULONG_MAX;
    PhpHwMmioEdramIndex = ULONG_MAX;
    PhpHwMmioCameraIndex = ULONG_MAX;
    for (ULONG i = 0; i < PHP_HW_MMIO_PCH_TEMPS; i++)
        PhpHwMmioPchIndex[i] = ULONG_MAX;
    for (ULONG i = 0; i < PHP_HW_MMIO_MEMORY_TEMPS; i++)
        PhpHwMmioMemoryIndex[i] = ULONG_MAX;
    PhpHwMmioSmbiosDataRate = 0;
    PhpHwMmioGtCaps = 0;
    PhpHwMmioGtRpe = 0;
    PhpHwMmioGtPerfStatusLast = 0;
    PhpHwMmioGtPerfStatusPeak = 0;
    PhpHwMmioDataRateRejected = FALSE;
    PhpHwMmioHostBridge = FALSE;
    PhpHwMmioTimingsFormat = PhpHwMmioTimingsNone;
    PhpHwMmioTimingsValid = FALSE;
    memset(&PhpHwMmioMemoryConfig, 0, sizeof(PhpHwMmioMemoryConfig));
    PhpHwMmioSampleTime = 0;
    PhpHwMmioLastSampleTime = 0;
}

/**
 * Writes the collector's section of the hardware report: the candidates, the windows and each register's state.
 *
 * \param Builder The report.
 */
_Function_class_(PHP_HW_FAMILY_DIAGNOSTICS)
VOID NTAPI PhpHwMmioDiagnostics(
    _Inout_ PPH_STRING_BUILDER Builder
    )
{
    PCWSTR timings = L"none";
    PCWSTR rejected = L"";

    if (PhpHwMmioTimingsValid)
        timings = L"read";
    if (PhpHwMmioDataRateRejected)
        rejected = L", the decoded data rate disagreed";

    PhAppendFormatStringBuilder(Builder, L"  Candidates: %lu; windows: %lu; power unit %g W\n", PhpHwMmioCandidateCount, PhpHwMmioWindowCount, PhpHwMmioUnitWatts);

    for (ULONG i = 0; i < PhpHwMmioMcCount; i++)
        PhAppendFormatStringBuilder(Builder, L"  Memory controller function 0x%lx (package %lu): controllers 0x%lx\n", PhpHwMmioMcs[i].Locator, i, PhpHwMmioMcs[i].Controllers);

    if (PhpHwMmioWindowCount)
    {
        static CONST PCWSTR formatNames[] = { L"none", L"SNB", L"HSW", L"SKL", L"ICL", L"TGL-U", L"TGL-H", L"ADL", L"MTL", L"LNL", L"PTL" };

        if (PhpHwMmioMemoryConfig.Valid)
        {
            PhAppendFormatStringBuilder(
                Builder,
                L"  Memory configuration: valid 0x%lx, MEM_CONFIG 0x%08lx, MAD 0x%08lx 0x%08lx 0x%08lx / 0x%08lx 0x%08lx 0x%08lx, QCLK point 0x%03lx; ",
                PhpHwMmioMemoryConfig.Valid,
                PhpHwMmioMemoryConfig.MemConfig,
                PhpHwMmioMemoryConfig.Mad[0][0],
                PhpHwMmioMemoryConfig.Mad[0][1],
                PhpHwMmioMemoryConfig.Mad[0][2],
                PhpHwMmioMemoryConfig.Mad[1][0],
                PhpHwMmioMemoryConfig.Mad[1][1],
                PhpHwMmioMemoryConfig.Mad[1][2],
                PhpHwMmioMemoryConfig.QclkPoint
                );
        }
        else
        {
            PhAppendStringBuilder2(Builder, L"  Memory configuration: none; ");
        }

        PhAppendFormatStringBuilder(
            Builder,
            L"timings format %s, %s\n",
            formatNames[PhpHwMmioTimingsFormat],
            timings
            );

        if (PhpHwMmioTimingsValid)
        {
            PCWSTR separator = L"  Memory timings: ";
            BOOLEAN any = FALSE;

            for (ULONG i = 0; i < PhHwMemoryTimingMaximum; i++)
            {
                if (!PhpHwMmioTimings.Secondary[i])
                    continue;

                PhAppendFormatStringBuilder(Builder, L"%s%s %lu", separator, PhpHwMmioTimingNames[i], PhpHwMmioTimings.Secondary[i]);
                separator = L", ";
                any = TRUE;
            }

            if (any)
                PhAppendStringBuilder2(Builder, L"\n");
        }

        PhAppendFormatStringBuilder(
            Builder,
            L"  Memory: SMBIOS %lu MT/s%s; GT: RP_STATE_CAP 0x%08lx, FREQ_INFO_REC 0x%08lx, GT_PERF_STATUS 0x%08lx, peak 0x%08lx\n",
            PhpHwMmioSmbiosDataRate,
            rejected,
            PhpHwMmioGtCaps,
            PhpHwMmioGtRpe,
            PhpHwMmioGtPerfStatusLast,
            PhpHwMmioGtPerfStatusPeak
            );
    }

    for (ULONG i = 0; i < PhpHwMmioWindowCount; i++)
    {
        PPHP_HW_MMIO_WINDOW window = &PhpHwMmioWindows[i];
        PCWSTR name = L"BAR0";
        PCWSTR state = L"read";

        if (window->Window == KPH_HW_WINDOW_MCHBAR)
            name = L"MCHBAR";
        if (window->Disabled)
            state = L"left out";

        PhAppendFormatStringBuilder(
            Builder,
            L"  Window %s of 0x%06lx (%04x): %s\n",
            name,
            window->Locator,
            window->Device,
            state
            );

        for (PHP_HW_MMIO_REG reg = 0; reg < PhpHwMmioMaximum; reg++)
        {
            PCWSTR registerState;

            if (window->Registers[reg].Disabled)
                registerState = L"left out";
            else if (PhpHwMmioProbeOnly(reg))
                registerState = L"probe";
            else
                registerState = L"read";

            PhAppendFormatStringBuilder(
                Builder,
                L"    Offset 0x%05lx: %s\n",
                PhpHwMmioRegInfo[reg].Offset,
                registerState
                );
        }
    }
}
